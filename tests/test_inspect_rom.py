"""Synthetic inputs only; no ROM needed for CTest."""
import hashlib
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import inspect_rom as rom


class TestInspectRom(unittest.TestCase):
    def test_pinned_hash_and_bounded_size(self):
        with TemporaryDirectory() as td:
            path = Path(td) / "synthetic.bin"
            path.write_bytes(b"\x00" * rom.FILE_SIZE)
            with self.assertRaisesRegex(ValueError, "unsupported SHA-256"):
                rom.analyze(path)
            path.write_bytes(b"\x00" * (rom.FILE_SIZE + 1))
            with self.assertRaisesRegex(ValueError, "expected exactly"):
                rom.analyze(path)

    def test_synthetic_layout_uses_test_hash_only(self):
        payload = bytearray(rom.FILE_SIZE)
        payload[:len(rom.HEADER)] = rom.HEADER
        payload[16:16 + 26] = b"alpha beta gamma delta end"
        payload[-6:] = bytes.fromhex("23c1 56c4 89c7")
        with TemporaryDirectory() as td:
            path = Path(td) / "synthetic.bin"
            path.write_bytes(payload)
            with patch.object(rom, "SHA256", hashlib.sha256(payload).hexdigest()):
                result = rom.analyze(path)
            self.assertEqual(result["cpu_vectors"], {"nmi": "0xC123", "reset": "0xC456", "irq_brk": "0xC789"})
            self.assertEqual(len(result["banks"]), 8)
            self.assertEqual(result["banks"][-1]["file_offset"], "0x1C010")
            self.assertEqual(result["banks"][-1]["cpu_address"], "0xC000")
            self.assertEqual(result["banks"][0]["space_and_word_like_ascii_spans"][0]["length"], 26)
            self.assertEqual(path.read_bytes(), payload)


if __name__ == "__main__":
    unittest.main()
