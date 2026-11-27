#!/usr/bin/env python3
"""Read the pinned ROM and print numerical anchors, not raw PRG banks."""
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
    # B6:$8E16–8E2D selects an object stream using world and zero-based
    # row. B6:$8E5B and $8F00–8F1B read position, ID, and argument.
    # Keep row pointer aliases: shared streams are not proof of a unique spawn.
    objects = []
    for world in range(6):
        ptr = lambda a: int.from_bytes(at(6, a, 2), "little")
        descriptor = int.from_bytes(at(7, 0xC2C7 + 2 * world, 2), "little")
        cols, rows = at(6, ptr(descriptor), 2)
        layer = ptr(0x8E30 + 2 * world)
        rooms = {}
        for y in range(rows):
            start = ptr(layer + 2 * y)
            for i in range(256):
                address = start + 4 * i
                x, = at(6, address)
                if x == 255:
                    break
                _, height, raw_id, argument = at(6, address, 4)
                obj = raw_id & 0x7F
                room = f"{chr(ord('A') + x // 32)}-{y+1}"
                if x // 32 >= cols:
                    raise ValueError("object outside region width")
                damage = int.from_bytes(at(7, 0xE902 + obj), "little", signed=True)
                rooms.setdefault(room, []).append({"record": addr(6, address), "x": (x * 8) % 256,
                    "y": height, "id": obj, "flagged": bool(raw_id & 128), "parameter": argument,
                    "hp": at(6, 0x8F3A + obj)[0], "hp_at": addr(6, 0x8F3A + obj),
                    "damage_operand": damage, "damage_at": addr(7, 0xE902 + obj)})
            else:
                raise ValueError("object stream missing terminator")
        objects.append({"world": world, "row_table": addr(6, layer), "rooms": rooms})
    defeat_seed = immediate(7, 0xD5E8)
    reward_compare = immediate(5, 0x8C6B, 0xC9)
    return {
        "sha256": digest,
        "boss_reward": {"seed_at": addr(7, 0xD5E8), "spawn_compare_at": addr(5, 0x8C6B),
                        "actor_updates": (defeat_seed - reward_compare) % 256},
        "collision_class_at": addr(7, 0xCD96),
        "collision_class_bits": list(at(7, 0xCD96, 4)),
        "world_objects": objects,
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
