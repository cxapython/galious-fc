#!/usr/bin/env python3
"""Synthetic tests only; no user ROM is required or loaded."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from decode_fc_map import Prg, collision_grid, decode_cells, door_spans, page_edges
from inspect_rom import BANK_SIZE, HEADER


class MapDecoderTest(unittest.TestCase):
    def prg(self, stream):
        data = bytearray(len(HEADER) + BANK_SIZE*8)
        offset = len(HEADER) + 3*BANK_SIZE
        data[offset:offset+len(stream)] = stream
        return Prg(bytes(data))

    def test_layout_literal_run_and_row_copy(self):
        stream = bytes([*range(8), 0xf0, 0x90, 9, 0xa0, 10, 0x77])
        self.assertEqual(decode_cells(self.prg(stream), 0x8000, 0x8010),
                         (list(range(8))*2 + [9]*16 + [10]*16, 13))

    def test_bad_stream_bounds_and_backreference(self):
        with self.assertRaisesRegex(ValueError, 'uninitialized'):
            decode_cells(self.prg(b'\xf0'), 0x8000, 0x8010)
        with self.assertRaisesRegex(ValueError, 'crosses bound'):
            decode_cells(self.prg(b'\x90'), 0x8000, 0x8001)
        with self.assertRaisesRegex(ValueError, 'out of bank'):
            self.prg(b'').at(7, 0xffff, 2)

    def test_collision_uses_full_nibble_and_quadrant_overlay(self):
        tile = bytes([10,0,80,0,0,0,0,0, 20,0,90,0,0,0,0,0])
        flags = [0x28,0xe8,0x08,0xf8,0xa8,0x20,0xe1,0xe2,0x23,0x24]
        grid = collision_grid([tile]*48, list(range(16, 161, 16)), flags, 48, {(0, 0):1})
        self.assertEqual(grid[0][:4], [0xf8,0x20,0x28,0x20])
        self.assertEqual(grid[1][:2], [0xe8,0x20])

    def test_door_requires_both_probes_and_bounds(self):
        flags = [[0x28]*16 for _ in range(12)]
        flags[2][2:4] = [0x20]*2
        pages = {18:{'collision':flags}}
        self.assertEqual(list(door_spans([18], 0, pages)), [[44,51,97,112]])
        self.assertEqual(page_edges([[18,255]], 2, 1, pages), [])
        self.assertEqual(page_edges([[18,18]], 2, 1, pages)[0]['transfer'], 'scroll')


if __name__ == '__main__':
    unittest.main()
