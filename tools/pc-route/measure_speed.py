"""Measures how fast the Guardian actually moves, next to the frame rate being held.

Read-only: uses D1 Reimagined's position reader (lab/tower-route/combat2.py, which reads the
running game's memory) and the runtime's log. It sends no input. Someone has to be moving the
Guardian in a straight line (hold W) for the numbers to mean anything.

    python -I tools/pc-route/measure_speed.py [seconds]

Prints one line per second: the rate the guard holds, and the distance covered in that second.
At the end: the median speed of the seconds in which the Guardian was clearly moving, per rate.
"""
import importlib.util, math, os, re, statistics, sys, time

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
UP = os.path.join(ROOT, 'third_party', 'd1reimagined-source')
os.environ.setdefault('D1_ROOT', os.path.join(ROOT, 'gamedata', 'd1r-root'))
os.environ.setdefault('D1_SHADPS4', os.path.join(ROOT, 'build', 'shadps4'))
os.environ.setdefault('D1_WORKSPACE', os.path.join(ROOT, 'gamedata', 'd1r-workspace'))
os.environ.setdefault('D1_STAGING', os.path.join(ROOT, 'gamedata', 'd1r-workspace', 'cfw-staging'))
os.environ.setdefault('D1_FIXTURES', os.path.join(UP, 'ps4', 'fixtures', '56578'))
os.environ.setdefault('D1_EBOOT', os.path.join(ROOT, 'gamedata', 'd1r-workspace', 'eboot.elf'))
LOG = os.path.join(ROOT, 'build', 'shadps4', 'user', 'log', 'shad_log.txt')
route = os.path.join(UP, 'lab', 'tower-route')
sys.path.insert(0, route)
os.chdir(route)
spec = importlib.util.spec_from_file_location('combat2', os.path.join(route, 'combat2.py'))
combat2 = importlib.util.module_from_spec(spec)
spec.loader.exec_module(combat2)


def open_client():
    """Upstream's open_client with one difference: the process name is matched without regard to
    case (this build's image is listed as shadps4.exe; upstream looks for "shadPS4")."""
    import subprocess
    g = combat2.g
    out = subprocess.run(['tasklist', '/FI', 'IMAGENAME eq shadps4.exe', '/FO', 'CSV', '/NH'],
                         capture_output=True, text=True).stdout
    pids = [int(l.split('","')[1]) for l in out.splitlines() if l.lower().startswith('"shadps4')]
    if len(pids) != 1:
        sys.exit('expected one game process, found %s' % pids)
    p = g.Proc(pids[0])
    log = open(LOG, 'rb').read(2_000_000).decode('utf-8', 'replace')
    m = re.findall(r'Loading module eboot\.bin to (0x[0-9a-f]+)', log)
    if len(m) == 1:
        return p, int(m[0], 16)
    # The quiet log leaves that line out. The image has loaded at 0x5140000..0x52d0000 in this
    # project's sessions; try 64 KiB steps around that and keep the base that passes upstream's
    # own control (the orbit handler's vtable slot points into the image's code).
    found = []
    for base in range(0x4800000, 0x6000000, 0x10000):
        try:
            slot0 = p.u(base + g.ORBIT_VTABLE, 'Q'); shifted = p.u(base + g.ORBIT_VTABLE + 0x1000, 'Q')
        except OSError:
            continue
        if base <= slot0 < base + 0x18D8000 and slot0 != shifted:
            found.append(base)
    if len(found) > 1:
        # Several steps pass; the image's base is where Windows says their memory was reserved.
        import ctypes
        from ctypes import wintypes

        class MBI(ctypes.Structure):
            _fields_ = [('BaseAddress', ctypes.c_void_p), ('AllocationBase', ctypes.c_void_p),
                        ('AllocationProtect', wintypes.DWORD), ('PartitionId', wintypes.WORD),
                        ('RegionSize', ctypes.c_size_t), ('State', wintypes.DWORD),
                        ('Protect', wintypes.DWORD), ('Type', wintypes.DWORD)]
        k32 = ctypes.WinDLL('kernel32', use_last_error=True)
        k32.OpenProcess.restype = wintypes.HANDLE
        k32.VirtualQueryEx.argtypes = [wintypes.HANDLE, ctypes.c_void_p, ctypes.POINTER(MBI), ctypes.c_size_t]
        h = k32.OpenProcess(0x0400 | 0x0010, False, pids[0])  # query information, read memory
        bases = set()
        for b in found:
            info = MBI()
            if k32.VirtualQueryEx(h, ctypes.c_void_p(b), ctypes.byref(info), ctypes.sizeof(info)):
                bases.add(info.AllocationBase)
        k32.CloseHandle(h)
        found = [b for b in found if b in bases] or found
    if len(found) != 1:
        sys.exit('could not place the game image (candidates: %s)' % [hex(b) for b in found])
    print('game image at %#x' % found[0])
    return p, found[0]


combat2.g.open_client = open_client


def held_rate():
    """The last rate the guard reported holding (or trying), from the runtime's log."""
    rate = None
    try:
        with open(LOG, 'rb') as f:
            f.seek(0, 2)
            f.seek(max(0, f.tell() - 200_000))
            text = f.read().decode('utf-8', 'replace')
    except OSError:
        return None
    for m in re.finditer(r'D1_FPS[^\n]*?(?:holding|trying|clock) (\d+)', text):
        rate = int(m.group(1))
    return rate


def main():
    seconds = int(sys.argv[1]) if len(sys.argv) > 1 else 60
    world = combat2.World()
    last = None
    per_rate = {}
    for i in range(seconds):
        t0 = time.perf_counter()
        try:
            st = world.me()
        except Exception as e:  # the unit changes on death or a load
            world = combat2.World(); st = None; print('  (reader restarted: %s)' % e)
        pos = st[0] if st else None
        rate = held_rate()
        if pos and last:
            dt = t0 - last[0]
            flat = math.dist(pos[:2], last[1][:2])
            speed = flat / dt
            print('t=%3d s  rate %s  moved %5.2f m  -> %5.2f m/s' % (i, rate, flat, speed))
            if speed > 1.0:
                per_rate.setdefault(rate, []).append(speed)
        last = (t0, pos) if pos else None
        time.sleep(max(0.0, 1.0 - (time.perf_counter() - t0)))
    print('--- moving seconds only')
    for rate in sorted(per_rate, key=lambda r: r or 0):
        v = per_rate[rate]
        print('rate %s: median %.2f m/s, max %.2f (n=%d)' % (rate, statistics.median(v), max(v), len(v)))


main()
