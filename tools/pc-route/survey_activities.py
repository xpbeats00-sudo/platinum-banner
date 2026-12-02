#!/usr/bin/env python3
"""Activity survey, stage 1 (data): what the stand-in services have for each of the game's activities.

Reads D1 Reimagined's generated tables for build 56578 (third_party/d1reimagined-source/ps4/
fixtures/56578) and reports, per activity and per family:
  * world      - whether a world (map + start point) is known: cross-checked against a live
                 capture, generated from the client's data only, or missing;
  * scripts    - whether a restored mission script exists for it, only a start-only stub, or
                 nothing (the scripts themselves are a separate input that is not in this
                 repository or on this machine);
  * served     - whether the session this project launches today serves it at all;
  * seen       - whether upstream reports having seen it run in the game (docs/STATUS.md at the
                 pinned commit; hand-maintained list below, with the claim's wording).

This is NOT an in-game result. It says what could be attempted, not what works.

Usage: python -I tools/pc-route/survey_activities.py [--csv OUT.csv] [--md OUT.md]
"""
import collections
import csv
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
FIX = os.path.join(ROOT, "third_party", "d1reimagined-source", "ps4", "fixtures", "56578")

# Upstream's own in-game claims for build 56578 (docs/STATUS.md at 834bbbb), by activity index.
SEEN_UPSTREAM = {
    164: "each half plays with the restored scripts; no single start-to-finish run",
    165: "plays and ends, then Tower North",
    166: "first objective and ending work; middle not played through",
    167: "played start to finish from a step schedule (lab remap)",
    168: "starts; first encounter does not trigger",
    186: "both cinematics played (lab remap)",
    0: "Tower North loads populated; vendors open",
}
# Seen on this machine (docs/PC_ROUTE.md).
SEEN_HERE = {
    410: "boot world; orbit reached",
}


def family(kind):
    k = kind.upper()
    if "RAID" in k:
        return "Raid"
    if "NIGHTFALL" in k or "STRIKE" in k:
        return "Strike"
    if "ARENA" in k:
        return "Arena"
    if "CINEMATIC" in k:
        return "Cinematic"
    if "STORY" in k or "QUEST" in k:
        return "Story / quest"
    if "EXPLORE" in k:
        return "Patrol"
    if "SOCIAL" in k:
        return "Social space"
    if "CREDITS" in k or kind.strip() == "-":
        return "Other"
    return "Crucible"


def read_activities():
    rows = []
    with open(os.path.join(FIX, "worlds", "activities.tsv"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#") or line.startswith("index\t"):
                continue
            p = line.rstrip("\n").split("\t")
            if len(p) < 11 or not p[0].isdigit():
                continue
            rows.append(dict(index=int(p[0]), hash=p[1], name=p[2], type=p[3], world=p[4], status=p[10]))
    return rows


def read_scripts():
    """index -> 'script' | 'stub'. A '# Name (TYPE, ...; no script: ...)' comment precedes its row."""
    out = {}
    note = ""
    with open(os.path.join(FIX, "scripts", "activities.txt"), encoding="utf-8") as f:
        for line in f:
            if line.startswith("#"):
                note = line
                continue
            m = re.match(r"(\d+) ", line)
            if m:
                out[int(m.group(1))] = "stub" if "no script" in note else "script"
                note = ""
    return out


def read_served_now():
    served = set()
    with open(os.path.join(FIX, "mission", "world-table.txt"), encoding="utf-8") as f:
        for line in f:
            m = re.match(r"\s*(\d+)\s", line)
            if m:
                served.add(int(m.group(1)))
    return served


def main(argv):
    csv_out = md_out = None
    it = iter(argv)
    for a in it:
        if a == "--csv":
            csv_out = next(it)
        elif a == "--md":
            md_out = next(it)
    acts = read_activities()
    scripts = read_scripts()
    served = read_served_now()
    for a in acts:
        a["family"] = family(a["type"])
        a["world_state"] = {"cross-checked": "cross-checked", "generated": "generated"}.get(a["status"], "missing")
        a["script"] = scripts.get(a["index"], "none")
        a["served_now"] = a["index"] in served
        a["seen"] = SEEN_HERE.get(a["index"]) or SEEN_UPSTREAM.get(a["index"]) or ""
        a["seen_by"] = "here" if a["index"] in SEEN_HERE else ("upstream" if a["index"] in SEEN_UPSTREAM else "")

    fams = collections.OrderedDict()
    for a in acts:
        d = fams.setdefault(a["family"], collections.Counter())
        d["total"] += 1
        d["world_" + a["world_state"]] += 1
        d["script_" + a["script"]] += 1
        d["served_now"] += a["served_now"]
        d["seen"] += bool(a["seen"])
    order = ["Story / quest", "Cinematic", "Strike", "Raid", "Arena", "Patrol", "Social space", "Crucible", "Other"]

    lines = []
    lines.append("| Family | Activities | World: checked against live capture | World: generated only | World: missing | "
                 "Restored script | Stub only | Served by today's session | Seen running |")
    lines.append("|---|---|---|---|---|---|---|---|---|")
    tot = collections.Counter()
    for fam in order:
        d = fams.get(fam)
        if not d:
            continue
        tot.update(d)
        lines.append(f"| {fam} | {d['total']} | {d['world_cross-checked']} | {d['world_generated']} | {d['world_missing']} | "
                     f"{d['script_script']} | {d['script_stub']} | {d['served_now']} | {d['seen']} |")
    lines.append(f"| **All** | **{tot['total']}** | {tot['world_cross-checked']} | {tot['world_generated']} | {tot['world_missing']} | "
                 f"{tot['script_script']} | {tot['script_stub']} | {tot['served_now']} | {tot['seen']} |")
    table = "\n".join(lines)
    print(table)
    print()
    for a in acts:
        if a["seen"]:
            print(f"  seen ({a['seen_by']}): {a['index']} {a['name']} [{a['world']}] - {a['seen']}")

    if csv_out:
        with open(csv_out, "w", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            w.writerow(["index", "hash", "name", "type", "family", "world", "world_state", "script", "served_now", "seen_by", "seen"])
            for a in acts:
                w.writerow([a["index"], a["hash"], a["name"], a["type"], a["family"], a["world"], a["world_state"], a["script"],
                            int(a["served_now"]), a["seen_by"], a["seen"]])
        print(f"\nwrote {csv_out} ({len(acts)} rows)")
    if md_out:
        with open(md_out, "w", encoding="utf-8") as f:
            f.write(table + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
