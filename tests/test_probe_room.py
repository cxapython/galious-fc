"""Only synthetic byte fixtures; the real ROM is never required by CTest."""
import hashlib
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory
import unittest
from unittest.mock import patch

TOOLS = Path(__file__).resolve().parents[1] / "tools"
sys.path.insert(0, str(TOOLS))
import inspect_rom as rom
import probe_room as probe


class TestRoomProbe(unittest.TestCase):
    def test_layout_grammar(self):
        data = bytes((1, 0x87, 2, 0xF0, 0xA0, 3))
        expected = bytes((1, *([2] * 7))) * 2 + bytes((3,)) * 32
        self.assertEqual(probe.decode_layout(data, 0x8000), (expected, 6))
        for data in (b"\x80\x01", b"\xB1\x00", b"\xF1", b"\x88", b"\xB0\xff"):
            with self.subTest(data=data), self.assertRaises(ValueError):
                probe.decode_layout(data, 0x8000)

    def test_all_output_is_metadata_and_input_is_read_only(self):
        image = bytearray(rom.FILE_SIZE)
        image[:len(rom.HEADER)] = rom.HEADER
        bank = len(rom.HEADER) + probe.BANK * rom.BANK_SIZE
        i = bank + probe.POINTERS - 0x8000 + 2 * probe.ID
        image[i:i + 2] = bytes((0x00, 0x81))
        image[bank + 0x100:bank + 0x102] = bytes((0xB0, 2))
        proof = hashlib.sha256(hashlib.sha256(bytes(16)).digest() + b"\x00").hexdigest()
        with TemporaryDirectory() as temp:
            path = Path(temp) / "synthetic.bin"
            path.write_bytes(image)
            digest = hashlib.sha256(image).hexdigest()
            with patch.object(rom, "SHA256", digest):
                with self.assertRaisesRegex(ValueError, "does not match"):
                    probe.inspect_room(path)
                with patch.object(probe, "EXPECTED_ROOM", hashlib.sha256(b"\x02" * 48).hexdigest()), \
                     patch.object(probe, "EXPECTED_DEFS", proof):
                    report = probe.inspect_room(path)
            self.assertEqual(report["layout_shape"], [8, 6])
            self.assertEqual(report["assets_written"], 0)
            self.assertNotIn("cells", report)
            self.assertNotIn("tiles", report)
            self.assertEqual(list(Path(temp).iterdir()), [path])
            self.assertEqual(path.read_bytes(), image)

    def test_cli_errors(self):
        with TemporaryDirectory() as temp:
            path = Path(temp) / "no-file.bin"
            for mode in ("missing", "wrong-hash", "oversized"):
                if mode != "missing":
                    path.write_bytes(bytes(rom.FILE_SIZE + (mode == "oversized")))
                p = subprocess.run([sys.executable, str(TOOLS / "probe_room.py"), str(path)],
                                   capture_output=True, text=True, check=False)
                self.assertEqual(p.returncode, 1)
                self.assertFalse(p.stdout)
                self.assertIn({"missing": "No such file", "wrong-hash": "unsupported SHA-256",
                               "oversized": "expected exactly"}[mode], p.stderr)


if __name__ == "__main__":
    unittest.main()
