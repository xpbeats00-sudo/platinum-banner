"""Tests for tools/validate_executable.py. All inputs are synthetic files
generated here; no game data is used or required."""
import hashlib
import json
import os
import struct
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
import validate_executable as ve  # noqa: E402


def make_elf(payload=b"\x90" * 64, e_type=0xFE10, machine=62, truncate_segment=False, label=b""):
    """Minimal 64-bit little-endian ELF with one PT_LOAD segment."""
    ehsize, phentsize = 0x40, 56
    body = payload + label
    seg_off = ehsize + phentsize
    filesz = len(body) + (1000 if truncate_segment else 0)
    ident = b"\x7fELF" + bytes([2, 1, 1, 9]) + bytes(8)
    header = ident + struct.pack("<HHIQQQIHHHHHH", e_type, machine, 1, 0x400000 + seg_off,
                                 ehsize, 0, 0, ehsize, phentsize, 1, 0, 0, 0)
    ph = struct.pack("<IIQQQQQQ", 1, 5, seg_off, 0x400000 + seg_off, 0, filesz, filesz, 0x1000)
    return header + ph + body


def make_sfo(entries):
    keys, data, index = b"", b"", []
    for key, value in entries:
        raw = (value.encode() + b"\0") if isinstance(value, str) else struct.pack("<I", value)
        fmt = 0x0204 if isinstance(value, str) else 0x0404
        index.append((len(keys), fmt, len(raw), len(raw), len(data)))
        keys += key.encode() + b"\0"
        data += raw
    key_table = 20 + 16 * len(index)
    data_table = key_table + len(keys)
    out = struct.pack("<4sIIII", b"\x00PSF", 0x101, key_table, data_table, len(index))
    for k_off, fmt, length, max_len, d_off in index:
        out += struct.pack("<HHIII", k_off, fmt, length, max_len, d_off)
    return out + keys + data


class ValidateExecutableTests(unittest.TestCase):
    def setUp(self):
        self.dir = tempfile.TemporaryDirectory()
        self.addCleanup(self.dir.cleanup)

    def write(self, name, data):
        path = os.path.join(self.dir.name, name)
        with open(path, "wb") as f:
            f.write(data)
        return path

    def registry_for(self, data, role_key="eboot"):
        reg = {"builds": {"test-build": {
            "build_label": "12345.01.02.03.0405.evil", "title_id": "CUSA00000",
            f"{role_key}_sha256": hashlib.sha256(data).hexdigest(), f"{role_key}_bytes": len(data)}}}
        return self.write("builds.json", json.dumps(reg).encode())

    def test_identify_kinds(self):
        self.assertEqual(ve.identify(b"\x7fELF" + bytes(60)), "elf")
        self.assertEqual(ve.identify(b"\x4f\x15\x3d\x1d" + bytes(60)), "ps4-self")
        self.assertEqual(ve.identify(b"\x7fCNT" + bytes(60)), "ps4-install-pkg")
        self.assertEqual(ve.identify(b"\x00PSF" + bytes(60)), "param-sfo")
        self.assertEqual(ve.identify(struct.pack("<HH", 0x18, 7) + bytes(60)), "tiger-content-package")
        self.assertEqual(ve.identify(b"MZ" + bytes(62)), "unknown")
        self.assertEqual(ve.identify(b""), "unknown")

    def test_elf_is_parsed_and_matched_against_registry(self):
        elf = make_elf(label=b" 12345.01.02.03.0405.evil ")
        path = self.write("eboot.elf", elf)
        known = ve.load_registry(self.registry_for(elf))
        rec = ve.inspect(path, known)
        self.assertEqual(rec["kind"], "elf")
        self.assertEqual(rec["sha256"], hashlib.sha256(elf).hexdigest())
        self.assertEqual(rec["elf"]["machine"], "x86-64")
        self.assertEqual(rec["elf"]["type"], "ET_SCE_DYNEXEC")
        self.assertEqual(len(rec["elf"]["segments"]), 1)
        self.assertTrue(rec["analysis_ready"])
        self.assertEqual(rec["build_labels_found"], ["12345.01.02.03.0405.evil"])
        self.assertTrue(rec["verdict"].startswith("MATCH"))

    def test_altered_file_of_same_size_is_not_a_match(self):
        elf = make_elf()
        known = ve.load_registry(self.registry_for(elf))
        altered = bytearray(elf)
        altered[-1] ^= 1
        rec = ve.inspect(self.write("eboot.elf", bytes(altered)), known)
        self.assertTrue(rec["verdict"].startswith("NOT A MATCH"))
        self.assertEqual(len(rec["size_matches"]), 1)

    def test_truncated_or_foreign_elf_is_not_analysis_ready(self):
        rec = ve.inspect(self.write("cut.elf", make_elf(truncate_segment=True)), [])
        self.assertFalse(rec["analysis_ready"])
        rec = ve.inspect(self.write("arm.elf", make_elf(machine=183)), [])
        self.assertFalse(rec["analysis_ready"])
        self.assertEqual(rec["elf"]["machine"], "AArch64")

    def test_containers_are_never_analysis_ready(self):
        for name, data in (("eboot.bin", b"\x4f\x15\x3d\x1d" + bytes(100)),
                           ("game.pkg", b"\x7fCNT" + bytes(100)),
                           ("content.pkg", struct.pack("<HH", 0x18, 7) + bytes(100)),
                           ("random.bin", bytes(range(200)))):
            rec = ve.inspect(self.write(name, data), [])
            self.assertFalse(rec["analysis_ready"], name)
            self.assertTrue(rec["verdict"].startswith("NOT A MATCH"), name)

    def test_self_container_can_match_launch_image_hash_without_being_analysis_ready(self):
        data = b"\x4f\x15\x3d\x1d" + bytes(300)
        known = ve.load_registry(self.registry_for(data, role_key="launch"))
        rec = ve.inspect(self.write("eboot.bin", data), known)
        self.assertTrue(rec["verdict"].startswith("MATCH"))
        self.assertIn("launch image", rec["verdict"])
        self.assertFalse(rec["analysis_ready"])

    def test_param_sfo_fields(self):
        sfo = make_sfo([("APP_VER", "01.00"), ("CATEGORY", "gd"), ("PARENTAL_LEVEL", 5),
                        ("TITLE_ID", "CUSA00000"), ("VERSION", "01.33")])
        rec = ve.inspect(self.write("param.sfo", sfo), [])
        self.assertEqual(rec["kind"], "param-sfo")
        self.assertEqual(rec["sfo"]["TITLE_ID"], "CUSA00000")
        self.assertEqual(rec["sfo"]["VERSION"], "01.33")
        self.assertEqual(rec["sfo"]["PARENTAL_LEVEL"], 5)

    def test_main_exit_codes_and_input_is_untouched(self):
        elf = make_elf()
        path = self.write("eboot.elf", elf)
        reg = self.registry_for(elf)
        self.assertEqual(ve.main([path, "--registry", reg]), 0)
        self.assertEqual(ve.main([self.write("other.bin", b"xyz"), "--registry", reg]), 2)
        self.assertEqual(ve.main([os.path.join(self.dir.name, "absent.bin"), "--registry", reg]), 2)
        self.assertEqual(ve.main([]), 64)
        with open(path, "rb") as f:
            self.assertEqual(f.read(), elf)

    def test_real_registry_loads_pinned_images(self):
        if not os.path.isfile(ve.DEFAULT_REGISTRY):
            self.skipTest("upstream submodule not checked out")
        known = ve.load_registry(ve.DEFAULT_REGISTRY)
        hashes = {k["sha256"] for k in known}
        self.assertIn("672f03411c0503dfbcda804cbb9fb27cdd9a8d73a8bcb71bf0c4f688073b0833", hashes)
        self.assertIn("ebee5df27aca00057f223b96edab461917e1a7e837b4017b7d6d84b0ae7a2a02", hashes)


if __name__ == "__main__":
    unittest.main()
