#!/usr/bin/env python3
"""Audit all FC map pages from a pinned external ROM; never execute its code.

Default output is an index/digests for documentation. --private-json also
includes decoded map cells and must be redirected outside Git.
"""
import argparse
import hashlib
import json
from pathlib import Path
import sys

from inspect_rom import BANK_COUNT, BANK_SIZE, HEADER, read_pinned

CELL_COLUMNS, CELL_ROWS = 8, 6
PAGE_W, PAGE_H, HUD_H = 256, 192, 48
WORLD_COUNT = 6


class Prg:
    def __init__(self, image):
        self.image = image

    def at(self, bank, address, count):
        offset = address - (0xC000 if bank == 7 else 0x8000)
        if not 0 <= bank < BANK_COUNT or not 0 <= offset <= offset + count <= BANK_SIZE:
            raise ValueError(f"out of bank: B{bank}:${address:04X}+{count}")
        start = len(HEADER) + bank * BANK_SIZE + offset
        return self.image[start:start + count]

    def byte(self, bank, address):
        return self.at(bank, address, 1)[0]

    def word(self, bank, address):
        return int.from_bytes(self.at(bank, address, 2), "little")

    def stream(self, bank, address, end, limit):
        for i in range(limit):
            value = self.byte(bank, address+i)
            if value >= end:
                return
            yield value
        raise ValueError(f"unterminated stream: B{bank}:${address:04X}")


def decode_cells(prg, address, end):
    """B7:$CAC0–CB27. The original returns immediately after cell 48."""
    start = address
    cells = []

    def take():
        nonlocal address
        if address >= end or address - start > 2 * CELL_COLUMNS * CELL_ROWS:
            raise ValueError(f"page stream crosses bound at B3:${address:04X}")
        value = prg.byte(3, address)
        address += 1
        return value

    total = CELL_COLUMNS * CELL_ROWS
    while len(cells) < total:
        op = take()
        if op < 0x80:
            cells.append(op)
        elif op < 0xF0:
            cells.extend([take()] * min(op & 0x7F, total - len(cells)))
        else:
            source = (op & 15) * 8
            for i in range(min(8, total - len(cells))):
                if source+i >= len(cells):
                    raise ValueError(f"uninitialized backreference at B3:${address-1:04X}")
                cells.append(cells[source+i])
    return cells, address-start


def collision_grid(tiles, thresholds, flags, replacement, overlays):
    # B7:$CC98 uses a 16x16 replacement pattern for each occupied quadrant.
    # B7:$CB97 tests only the upper-left 8x8 tile in each resulting quadrant.
    grid = []
    for y in range(2*CELL_ROWS):
        row = []
        for x in range(2*CELL_COLUMNS):
            meta = tiles[y//2 * CELL_COLUMNS + x//2]
            tile = meta[(y%2)*8 + (x%2)*2]
            pattern = overlays.get((x, y), 0)
            if pattern:
                tile = (replacement + 4*(pattern-1)) & 255
            index = next((i for i, upper in enumerate(thresholds) if tile < upper), None)
            if index is None:
                raise ValueError(f"unclassified leading tile ${tile:02X}")
            row.append(flags[index])
        grid.append(row)
    return grid


def page_edges(cells, cols, rows, by_sector):
    """Geometric boundary candidates, not a claim of hero reachability."""
    result = []
    for row in range(rows):
        for col in range(cols):
            a = cells[row][col]
            if a == 255:
                continue
            p = by_sector[a]["collision"]
            for dx, dy in ((1, 0), (0, 1)):
                nx, ny = col+dx, row+dy
                if nx >= cols or ny >= rows or cells[ny][nx] == 255:
                    continue
                q = by_sector[cells[ny][nx]]["collision"]
                side = [(r[-1], s[0]) for r, s in zip(p, q)] if dx else list(zip(p[-1], q[0]))
                # Bit 7 obstructs the sampled collision point; $08 is the
                # ladder signature used by B5:$83E1. Jump/shaft/item/script
                # gates can further restrict an apparently open edge.
                opening = [i for i, (u, v) in enumerate(side) if (u|v)&128 == 0]
                ladders = [i for i, uv in enumerate(side) if 8 in uv and i in opening]
                result.append({"from": [col, row], "to": [nx, ny], "opening_16px": opening,
                               "ladder_16px": ladders, "transfer": "scroll" if dx else "row-cut-candidate"})
    return result


def door_spans(line, column, pages):
    """Inclusive anchors matching B5:$8771/$8829, before state/item gates."""
    for cell_y in range(PAGE_H//16):
        y = HUD_H + 17 + cell_y*16  # raw probes are Y-17, X ±12
        if y >= HUD_H+PAGE_H:
            break
        start = None
        for local_x in range(PAGE_W+1):
            found = False
            if local_x < PAGE_W:
                def probe(dx):
                    target, offset = divmod(column*PAGE_W+local_x+dx, PAGE_W)
                    if not 0 <= target < len(line) or line[target] == 255:
                        return 0xE8  # outside mapped strip cannot form a door
                    return pages[line[target]]["collision"][cell_y][offset//16]
                found = (probe(-12) | probe(12)) == 0x20
            if found and start is None:
                start = local_x
            if not found and start is not None:
                yield [start, local_x-1, y, min(y+15, HUD_H+PAGE_H-1)]
                start = None


def world_map(prg, world):
    d = prg.word(7, 0xC2C7+2*world)
    index, layouts, definitions, attrs, classes, overlays, doors, palette, entry = (
        prg.word(6, d+2*i) for i in range(9))
    cols, rows = prg.at(6, index, 2)
    if not (1 <= cols <= 32 and 1 <= rows <= 16 and cols*rows < 256):
        raise ValueError("unexpected region dimensions")
    maps = []
    for selector, address in enumerate([index+2] + [prg.word(7, 0xC344+6*world+i*2) for i in range(3)]):
        cells = [list(prg.at(6, address+j*cols, cols)) for j in range(rows)]
        # B7:$E68C sets $A5=height for the out-of-band boss row.
        # Column 4 in W5 is the final rescue location (B7:$FC75).
        arena = list(prg.at(6, address+rows*cols, 5 if world == 5 else 3)) if world else []
        maps.append({"selector": selector, "address": address, "sectors": cells, "arena_row": arena})
    all_sectors = sorted(set(x for a in maps for row in a["sectors"]+[a["arena_row"]] for x in row) - {255})
    tiles = [prg.at(3, i, 16) for i in range(definitions, attrs, 16)]
    thresholds = list(prg.at(6, classes, 16))
    if 255 not in thresholds:
        raise ValueError("no collision threshold terminator")
    thresholds = thresholds[:thresholds.index(255)+1]
    if thresholds != sorted(thresholds):
        raise ValueError("unsorted collision thresholds")
    flags = prg.at(7, 0xCD96, 16)
    result = {}
    for sector in all_sectors:
        layout_id = sector & 0x7F  # 8-bit ASL at B7:$CACC, $FF is a separate blank case.
        address = prg.word(3, layouts+layout_id*2)
        if not layouts < address < definitions:
            raise ValueError(f"layout pointer outside region {world}: {sector:02X} at {address:04X}")
        cells, size = decode_cells(prg, address, definitions)
        if any(t >= len(tiles) for t in cells):
            raise ValueError("metatile index outside region table")
        replacements = {}
        overlay = None
        offscreen_replacements = []
        if sector < 128:
            overlay = prg.word(6, overlays+2*sector)
            for packed in prg.stream(6, overlay, 0xFC, 256):
                xy = (packed >> 4, packed & 15)
                if xy[1] >= CELL_ROWS*2:
                    # $CC82 never reads beyond the 48 visible metatiles.
                    offscreen_replacements.append(list(xy))
                    continue
                # $CC7E ORs an idempotent bit into the chosen quadrant.
                replacements[xy] = 1
        result[sector] = {"layout_id": layout_id, "address": address, "encoded_bytes": size,
                          "layout_sha256": hashlib.sha256(bytes(cells)).hexdigest(),
                          "overlay_at": overlay, "offscreen_replacements": offscreen_replacements,
                          "replacements": [[*k, v] for k, v in sorted(replacements.items())],
                          "cells": cells,
                          "collision": collision_grid([tiles[i] for i in cells], thresholds, flags,
                                                      thresholds[2], replacements)}
    for a in maps:
        a["edges"] = page_edges(a["sectors"], cols, rows, result)
    # $D9C4 copies subpixel,x-lo,x-hi,subpixel,y,row. Record both playfield y
    # and frame y so caller does not mistake the 48px HUD for map area.
    exf, exl, exh, eyf, ey, erow = prg.at(6, entry, 6)
    door_table = prg.word(7, 0xFB5C+2*world)
    door_list = []
    for slot, sector in enumerate(prg.stream(6, doors, 255, 24)):
        service = door_table+slot*5
        door_list.append({"slot": slot, "sector": sector, "service_at": service,
                          "service": list(prg.at(3, service, 5)),
                          "locations": [
                              [selector, col, row]
                              for selector, a in enumerate(maps)
                              for row, line in enumerate(a["sectors"]+[a["arena_row"]])
                              for col, actual in enumerate(line) if actual == sector]})
        door_list[-1]["probe_spans"] = [
            [selector, col, row, *span]
            for selector, col, row in door_list[-1]["locations"]
            for span in door_spans((maps[selector]["sectors"]+[maps[selector]["arena_row"]])[row], col, result)
        ]
    actors = []
    actor_table = prg.word(6, 0x8E30+2*world)
    for row in range(rows + bool(world)):
        start = prg.word(6, actor_table+2*row)
        for i in range(256):
            address = start+4*i
            # B6:$9603 is the next region's pointer table, not a W1 actor.
            if world == 1 and row == rows and address == prg.word(6, 0x8E34):
                break
            if prg.byte(6, address) == 255:
                break
            x16, y, raw, arg = prg.at(6, address, 4)
            if x16//16 >= cols:
                raise ValueError(f"object x outside region {world} row {row} B6:${address:04X}, {x16}")
            actor = raw & 127
            hp_at, damage_at = 0x8F3A+actor, 0xE902+actor
            actors.append({"row": row, "column": x16//16, "address": address, "ordinal": i+1,
                           "x": x16*16, "screen_y_operand": y, "id": actor,
                           "flags": raw & 128, "parameter": arg,
                           "hp": prg.byte(6, hp_at), "hp_at": hp_at,
                           "damage_operand": int.from_bytes(prg.at(7, damage_at, 1), "little", signed=True),
                           "damage_at": damage_at})
        else:
            raise ValueError("unterminated actor stream")
    return {"world": world, "descriptor": d, "dimensions": [cols, rows], "maps": maps,
            "sectors": result, "object_row_table": actor_table, "objects": actors,
            "door_selectors_at": doors, "doors": door_list, "palette_at": palette,
            "entry": {"at": entry, "x": exh*256+exl, "row": erow, "frame_y": HUD_H+ey,
                      "subpixel": [exf, eyf]}}


def inspect_map(path):
    data, digest = read_pinned(path)
    prg = Prg(data)
    worlds = [world_map(prg, i) for i in range(WORLD_COUNT)]
    for world in worlds:
        i = world["world"]
        if i:
            lo, hi = prg.at(7, 0xD7A6+2*i, 2)
            y, row = prg.at(7, 0xD7B2+2*i, 2)
            world["return_to_castle"] = {"x": hi*256+lo, "row": row, "frame_y": y+HUD_H,
                "sector": worlds[0]["maps"][0]["sectors"][row][hi],
                "x_at": 0xD7A6+2*i, "y_at": 0xD7B2+2*i}
    return {"schema": "fc-j-f1-map-audit/2", "sha256": digest, "regions": worlds}


def index_only(audit):
    for world in audit["regions"]:
        world["object_records"] = len(world.pop("objects"))
        for variant in world["maps"]:
            variant["mapped_slots"] = sum(v != 255 for row in variant.pop("sectors") for v in row)
            variant["neighbor_pairs"] = len(variant.pop("edges"))
            variant["extra_row_pages"] = len(variant.pop("arena_row"))
        for door in world["doors"]:
            door["probe_span_count"] = len(door.pop("probe_spans"))
            del door["locations"], door["service"]
        for sector in world["sectors"].values():
            for key in ("cells", "collision", "replacements", "offscreen_replacements"):
                del sector[key]
    return audit


def private_markdown(audit):
    def hx(values):
        return " ".join(f"{v:02X}" for v in values)

    lines = ["# FC 原版地图：本机解码数据（不入库）", "", f"SHA-256: `{audit['sha256']}`", ""]
    for w in audit["regions"]:
        lines += ["## 城堡" if w["world"] == 0 else f"## 世界 {w['world']}",
                  "", f"描述符：`B6:${w['descriptor']:04X}`。页号为十六进制，`FF` 为空。", ""]
        for m in w["maps"]:
            lines += [f"### 矩阵 {m['selector']} — `B6:${m['address']:04X}`", "", "```text"]
            lines += [hx(row) for row in m["sectors"]+([m["arena_row"]] if m["arena_row"] else [])]
            lines += ["```", "", "同行/跨行候选边（16 px 采样，非可达性证明）：", "", "```text"]
            for edge in m["edges"]:
                lines.append(f"{edge['from']} → {edge['to']}  {edge['transfer']}  "
                             f"open={edge['opening_16px']} ladder={edge['ladder_16px']}")
            lines += ["```", ""]
        for n, page in w["sectors"].items():
            lines += [f"### 页 `${n:02X}` — 布局 `B3:${page['address']:04X}`", "", "```text"]
            lines += [hx(page["cells"][i:i+8]) for i in range(0, 48, 8)]
            lines += ["", "16×12 碰撞标志（含覆盖）："] + [hx(row) for row in page["collision"]]
            lines += ["```", ""]
        lines += ["### 门服务与碰撞探针", "", "矩阵、列、行、页内 x 下/上界、画面 y 下/上界；均含端点。", "", "```text"]
        for d in w["doors"]:
            lines.append(f"slot={d['slot']} page=${d['sector']:02X} B3:${d['service_at']:04X}: "
                         f"{hx(d['service'])} locations={d['locations']} probes={d['probe_spans']}")
        lines += ["```", "", "### 对象记录", "", "```text"]
        for a in w["objects"]:
            lines.append(f"B6:${a['address']:04X} row={a['row']} col={a['column']} "
                         f"x={a['x']} y={a['screen_y_operand']} id=${a['id']:02X} "
                         f"flag=${a['flags']:02X} arg=${a['parameter']:02X} "
                         f"hp={a['hp']} contactOperand={a['damage_operand']}")
        lines += ["```", ""]
    return "\n".join(lines)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("rom", type=Path, help="explicit external [f1] ROM path")
    formats = p.add_mutually_exclusive_group()
    formats.add_argument("--private-json", action="store_true", help="include private map cells for local comparison")
    formats.add_argument("--private-markdown", action="store_true", help="expand the complete map into local Markdown")
    args = p.parse_args()
    try:
        result = inspect_map(args.rom)
        if args.private_markdown:
            print(private_markdown(result))
        else:
            print(json.dumps(result if args.private_json else index_only(result), indent=2))
    except (OSError, ValueError) as exc:
        print(f"FC map audit: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
