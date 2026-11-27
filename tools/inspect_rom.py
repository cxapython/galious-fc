#!/usr/bin/env python3
"""Read the pinned FC image and print metadata only. Never decode or export assets."""
import argparse
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import sys
import zlib

SHA256 = "4654fdacbdafdcc431d29d0c1ee64889c6dc5d2edc576c892eee32c206d13b9a"
HEADER = bytes.fromhex("4e45531a080021000000000000000000")
BANK_SIZE = 0x4000
PAGE_SIZE = 0x100
BANK_COUNT = 8
FILE_SIZE = len(HEADER) + BANK_COUNT * BANK_SIZE
ASCII_RUN = re.compile(rb"[ -~]{8,}")
ASCII_WORD = re.compile(rb"[A-Za-z]{3,}")


def address(bank, offset):
    return {
        "bank": bank,
        "bank_offset": f"0x{offset:04X}",
        "file_offset": f"0x{len(HEADER) + bank * BANK_SIZE + offset:05X}",
        "cpu_address": f"0x{(0xC000 if bank == BANK_COUNT - 1 else 0x8000) + offset:04X}",
    }


def survey_bank(bank_id, bank):
    low_pages, repeating_pages, ascii_spans = [], [], []
    for offset in range(0, len(bank), PAGE_SIZE):
        page = bank[offset:offset + PAGE_SIZE]
        low_bytes = sum(0 < byte < 0x40 for byte in page)
        distinct = len(set(page))
        if low_bytes >= 128 and distinct >= 12:
            low_pages.append({**address(bank_id, offset), "nonzero_below_0x40": low_bytes,
                              "distinct_bytes": distinct})

        # A candidate for a repeated pattern, not a decoder. Ignore flat 16-byte blocks.
        blocks = Counter(page[i:i + 16] for i in range(0, len(page), 16))
        repeats = sum(count - 1 for block, count in blocks.items() if len(set(block)) > 1)
        if repeats >= 4:
            repeating_pages.append({**address(bank_id, offset), "extra_block_occurrences": repeats})

    for match in ASCII_RUN.finditer(bank):
        words = ASCII_WORD.findall(match.group())
        if len(words) >= 3 and b" " in match.group():
            ascii_spans.append({**address(bank_id, match.start()), "length": len(match.group()),
                                "ascii_word_like_tokens": len(words)})

    counts = Counter(bank)
    return {
        **address(bank_id, 0),
        "prg_crc32": f"{zlib.crc32(bank):08X}",
        "zero_bytes": counts[0],
        "ff_bytes": counts[0xFF],
        "nonzero_low_byte_pages": sorted(low_pages, key=lambda p: -p["nonzero_below_0x40"])[:3],
        "repeating_aligned_block_pages": sorted(repeating_pages,
                                               key=lambda p: -p["extra_block_occurrences"])[:3],
        "space_and_word_like_ascii_spans": sorted(ascii_spans,
                                                 key=lambda p: -p["length"])[:3],
    }


def read_pinned(path):
    # Limit reads even if the wrong file is supplied; do not open anything writable.
    with path.open("rb") as source:
        image = source.read(FILE_SIZE + 1)
    if len(image) != FILE_SIZE:
        raise ValueError(f"expected exactly {FILE_SIZE} bytes")
    observed = hashlib.sha256(image).hexdigest()
    if observed != SHA256:
        raise ValueError(f"unsupported SHA-256: {observed}")
    if image[:len(HEADER)] != HEADER:
        raise ValueError("unexpected iNES header")
    return image, observed


def analyze(path):
    image, observed = read_pinned(path)
    prg = image[len(HEADER):]
    footer = prg[-6:]
    vectors = {key: f"0x{int.from_bytes(footer[i:i + 2], 'little'):04X}"
               for key, i in (("nmi", 0), ("reset", 2), ("irq_brk", 4))}
    return {
        "sha256": observed,
        "sha1": hashlib.sha1(image).hexdigest(),
        "md5": hashlib.md5(image).hexdigest(),
        "file_size": len(image),
        "ines1_header": HEADER.hex(),
        "mapper": 2,
        "prg_size": len(prg),
        "prg_sha1": hashlib.sha1(prg).hexdigest(),
        "prg_md5": hashlib.md5(prg).hexdigest(),
        "prg_crc32": f"{zlib.crc32(prg):08X}",
        "chr_rom_size": 0,
        "trainer": False,
        "mirroring": "vertical",
        "prg_bank_size": BANK_SIZE,
        "cpu_vectors": vectors,
        "banks": [survey_bank(n, prg[n * BANK_SIZE:(n + 1) * BANK_SIZE])
                  for n in range(BANK_COUNT)],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("rom", type=Path, help="external path to the pinned .nes")
    try:
        report = analyze(parser.parse_args().rom)
    except (OSError, ValueError) as error:
        print(f"inspect_rom: {error}", file=sys.stderr)
        return 1
    print(json.dumps(report, indent=2))
    return 0


if __name__ == "__main__":
    sys.exit(main())
