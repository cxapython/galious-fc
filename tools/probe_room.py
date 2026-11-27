#!/usr/bin/env python3
"""Validate one pinned ROM room in memory; print only bounded metadata."""
import argparse
import hashlib
import json
from pathlib import Path
import sys

from inspect_rom import BANK_SIZE, HEADER, read_pinned

BANK = 3
ID = 0x12
POINTERS = 0x8001
DEFS = 0x8A72
ATTRS = 0x8E82
WINDOW = 0x8000
DECODE_LIMIT = 48
EXPECTED_ROOM = "37023d46b7826be878a4e8e15c7437c31e64fc0c8c9e06e3dc5bdf4a06564cc9"
EXPECTED_DEFS = "47ae25cb2d358f9df0cf4600c59317958cd96eede15c418758f88272c7abf1a3"


def read_at(bank, addr, count):
    off = addr - WINDOW
    if count < 0 or off < 0 or off + count > len(bank):
        raise ValueError("room read crosses PRG bank boundary")
    return bank[off:off + count]


def decode_layout(bank, addr):
    cells = bytearray()
    start = addr
    while len(cells) < DECODE_LIMIT:
        op = read_at(bank, addr, 1)[0]
        addr += 1
        if op < 0x80:
            cells.append(op)
        elif op < 0xF0:
            count = op & 0x7F
            value = read_at(bank, addr, 1)[0]
            addr += 1
            if count == 0 or value >= 0x80 or len(cells) + count > DECODE_LIMIT:
                raise ValueError("invalid room repetition")
            cells.extend(bytes((value,)) * count)
        else:
            source = (op & 15) * 8
            if source + 8 > len(cells) or len(cells) + 8 > DECODE_LIMIT:
                raise ValueError("unverified room backreference")
            cells.extend(cells[source:source + 8])
    return bytes(cells), addr - start


def inspect_room(path):
    image, digest = read_pinned(path)
    start = len(HEADER) + BANK * BANK_SIZE
    bank = image[start:start + BANK_SIZE]
    addr = int.from_bytes(read_at(bank, POINTERS + 2 * ID, 2), "little")
    if not POINTERS < addr < DEFS:
        raise ValueError("sample address outside layout region")
    cells, stream_bytes = decode_layout(bank[:DEFS - WINDOW], addr)
    room = hashlib.sha256(cells).hexdigest()
    if room != EXPECTED_ROOM:
        raise ValueError("decoded room does not match observation")
    proof = hashlib.sha256()
    for index in sorted(set(cells)):
        offset = DEFS + index * 16
        if offset + 16 > ATTRS:
            raise ValueError("definition outside verified table")
        proof.update(hashlib.sha256(read_at(bank, offset, 16)).digest())
        proof.update(read_at(bank, ATTRS + index, 1))
    if proof.hexdigest() != EXPECTED_DEFS:
        raise ValueError("decoded tile/attribute definitions do not match observation")
    return {
        "schema": "fc-j-f1-single-room/1",
        "sha256": digest, "bank": BANK, "logical_room": f"0x{ID:02x}",
        "layout_cpu_address": f"0x{addr:04x}", "encoded_bytes": stream_bytes,
        "layout_shape": [8, 6], "distinct_metatiles": len(set(cells)),
        "layout_observation_match": True, "tile_definition_observation_match": True,
        "collision_rules_verified": False, "exits_verified": False, "assets_written": 0,
    }


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("rom", type=Path, help="explicit external path to the pinned FC ROM")
    args = p.parse_args()
    try:
        print(json.dumps(inspect_room(args.rom), indent=2))
    except (OSError, ValueError) as exc:
        print(f"room probe: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
