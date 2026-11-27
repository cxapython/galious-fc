#!/usr/bin/env python3
"""Read the pinned ROM and print RE1 numeric anchors, not ROM data dumps."""
import argparse
import json
from pathlib import Path
import sys

from inspect_rom import BANK_COUNT, BANK_SIZE, HEADER, read_pinned


def inspect_values(path):
    image, digest = read_pinned(path)

    def at(bank, address, count=1):
        offset = address - (0xC000 if bank == 7 else 0x8000)
        if not 0 <= bank < BANK_COUNT or not 0 <= offset < offset + count <= BANK_SIZE:
            raise ValueError("value read crosses a PRG bank")
        start = len(HEADER) + bank * BANK_SIZE + offset
        return image[start:start + count]

    def immediate(bank, address, opcode=0xA9):
        op, value = at(bank, address, 2)
        if op != opcode:
            raise ValueError(f"unexpected opcode at B{bank}:${address:04X}")
        return value

    def addr(bank, address):
        return f"B{bank}:${address:04X}"

    bosses = []
    for spawn in (0x95FF, 0x977B, 0x9905, 0x9AB4, 0x9C15):
        # Layer records start with position, then object ID and parameter.
        object_id = at(6, spawn + 2)[0]
        hp = 0x8F3A + object_id
        handler = int.from_bytes(at(5, 0x8AE2 + 2 * (object_id - 1), 2), "little")
        bosses.append({"spawn": addr(6, spawn), "object_id": object_id, "hp_at": addr(6, hp),
                       "hp": at(6, hp)[0], "handler": addr(5, handler)})
    return {
        "sha256": digest,
        "ascent_steps_B5_80F6": list(at(5, 0x80F6, 2)),
        "ascent_px_B5_8448": -immediate(5, 0x8448),
        "apex_dy_B5_84E0": [p if p < 128 else p - 256 for p in at(5, 0x84E0, 16)],
        "sword_cooldown_B7_EF9A": immediate(7, 0xEF9A),
        "sword_display_threshold_B7_EF88": immediate(7, 0xEF88, 0xE0),
        "sword_hit_updates_B7_EFB4": immediate(7, 0xEFB4),
        "contact_invulnerability_B7_E88B": immediate(7, 0xE88B),
        "target_stun": {"sword": immediate(7, 0xE9DB), "projectile": immediate(7, 0xEB1E),
                        "special": immediate(7, 0xEB94)},
        "bosses": bosses,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path, help="explicit external [f1] image")
    args = parser.parse_args()
    try:
        print(json.dumps(inspect_values(args.rom), indent=2))
    except (OSError, ValueError) as exc:
        print(f"value probe: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
