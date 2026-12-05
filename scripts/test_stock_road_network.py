"""Synthetic boundary cases for the stock road audit; no copyrighted fixtures."""
import struct
import os
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

from audit_stock_road_network import RECORD_OFFSET, audit, main


def fixture():
    block = bytearray(RECORD_OFFSET + 15 * 16)
    struct.pack_into(">I6h", block, 0, 6, 1, 3, 6, 8, 11, 13)
    struct.pack_into(">I", block, 0x404, 15)
    for chain, (a, b) in enumerate((((0, 0), (10, 0)), ((10, 0), (5, 10)), ((5, 10), (0, 0)))):
        base = RECORD_OFFSET + chain * 80
        for offset, link in ((0, ((chain - 1) % 3) * 2 + 1), (64, ((chain + 1) % 3) * 2)):
            struct.pack_into(">BB4h", block, base + offset, 5, 0, link, -1, -1, -1)
        for offset, kind, point in ((16, 2, a), (32, 4, tuple((x + y) / 2 for x, y in zip(a, b))),
                                    (48, 3, b)):
            struct.pack_into(">BBHBBBB2f", block, base + offset, kind, 0, 0, 40, 40, 0, 0, *point)
    return block


class RoadAuditTests(unittest.TestCase):
    def test_connected_loop(self):
        result = audit(fixture())
        self.assertEqual(result["components"], [[0, 1, 2]])
        self.assertEqual(result["candidate_loop_entry_endpoints"], [0, 2, 4])
        self.assertEqual(result["maximum_link_center_gap"], 0)
        self.assertEqual(result["candidate_loop_spawn_kind_rejected_curves"], [1, 6, 11])
        self.assertAlmostEqual(result["candidate_loop_junctions"][0]["tangent_angle_degrees"],
                               116.565051177)

    def test_two_chain_loop(self):
        block = fixture()[:RECORD_OFFSET + 160]
        struct.pack_into(">I", block, 0, 4)
        struct.pack_into(">I", block, 0x404, 10)
        struct.pack_into(">h", block, RECORD_OFFSET + 2, 3)
        struct.pack_into(">h", block, RECORD_OFFSET + 144 + 2, 0)
        struct.pack_into(">2f", block, RECORD_OFFSET + 112 + 8, 5, 2)
        struct.pack_into(">2f", block, RECORD_OFFSET + 128 + 8, 0, 0)
        result = audit(block)
        self.assertEqual(result["candidate_loop_entry_endpoints"], [0, 2])
        self.assertEqual(result["maximum_link_center_gap"], 0)

    def test_reversed_chain_swaps_widths_and_retains_heading(self):
        block = fixture()
        for offset, target in ((0, 4), (144, 5), (160, 0), (224, 3)):
            struct.pack_into(">h", block, RECORD_OFFSET + offset + 2, target)
        struct.pack_into(">2f", block, RECORD_OFFSET + 176 + 8, 0, 0)
        struct.pack_into(">2f", block, RECORD_OFFSET + 208 + 8, 5, 10)
        block[RECORD_OFFSET + 180:RECORD_OFFSET + 182] = bytes((11, 22))
        block[RECORD_OFFSET + 212:RECORD_OFFSET + 214] = bytes((33, 44))
        result = audit(block)
        self.assertEqual(result["candidate_loop_entry_endpoints"], [0, 2, 5])
        self.assertEqual(result["candidate_loop_junctions"][1]["travel_side_width_byte_deltas"], [4, -7])
        self.assertEqual(result["candidate_loop_junctions"][2]["travel_side_width_byte_deltas"], [18, 29])
        for before, after in zip(audit(fixture())["candidate_loop_junctions"], result["candidate_loop_junctions"]):
            self.assertAlmostEqual(before["tangent_angle_degrees"], after["tangent_angle_degrees"])

    def test_rejects_malformed_data(self):
        mutations = [
            (0, ">I", 513), (0x404, ">I", 999), (4, ">h", -1),
            (RECORD_OFFSET, ">B", 4), (RECORD_OFFSET + 2, ">h", 99),
            (RECORD_OFFSET + 2, ">h", 1),
            (RECORD_OFFSET + 16 + 8, ">f", float("nan")),
            (RECORD_OFFSET + 32, ">B", 1),
        ]
        for offset, format_, value in mutations:
            with self.subTest(offset=offset, value=value):
                block = fixture()
                struct.pack_into(format_, block, offset, value)
                with self.assertRaises(ValueError):
                    audit(block)
        with self.assertRaises(ValueError):
            audit(fixture()[:-1])

    def test_retains_blocked_road_and_zero_width_exclusions(self):
        for offset, value in ((RECORD_OFFSET + 32 + 3, 2), (RECORD_OFFSET + 16 + 4, 0)):
            block = fixture()
            block[offset] = value
            result = audit(block)
            self.assertEqual(result["candidate_loop_entry_endpoints"], [])
            self.assertEqual(len(result["restricted_chains"]), 1)

    def test_cli_rejects_wrong_rom_before_writing_report(self):
        with tempfile.TemporaryDirectory() as temporary:
            rom, output = Path(temporary) / "wrong.z64", Path(temporary) / "report.json"
            rom.write_bytes(b"\x80\x37\x12\x40")
            for size in (4, 0x2000000):
                with rom.open("r+b") as stream:
                    stream.truncate(size)
                with patch.object(sys, "argv", ["audit", str(rom), "--output", str(output)]):
                    with self.assertRaises(ValueError):
                        main()
                self.assertFalse(output.exists())

    def test_cli_cannot_overwrite_rom_or_alias(self):
        with tempfile.TemporaryDirectory() as temporary:
            rom = Path(temporary) / "private.z64"
            original = b"Private input must remain unchanged"
            rom.write_bytes(original)
            candidates = [rom, Path(temporary) / "." / rom.name]
            alias = Path(temporary) / "alias.json"
            try:
                os.link(rom, alias)
                candidates.append(alias)
            except OSError:
                pass
            for output in candidates:
                with self.subTest(output=output), patch.object(sys, "argv", [
                        "audit", str(rom), "--output", str(output)]):
                    with self.assertRaisesRegex(ValueError, "must not replace the input ROM"):
                        main()
                    self.assertEqual(rom.read_bytes(), original)


if __name__ == "__main__":
    unittest.main()
