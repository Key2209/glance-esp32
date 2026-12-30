from pathlib import Path
import sys
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "game"))
from install import check_backup


class GameInstallTest(unittest.TestCase):
    def setUp(self):
        self.table = bytes.fromhex(
            "aa50010200900000006000006e76730000000000000000000000000000000000"
            "aa50010100f00000001000007068795f696e6974000000000000000000000000"
            "aa5000000000010000008000666163746f727900000000000000000000000000"
        )
        self.data = bytearray(b"\xff") * (32 * 1024 * 1024)
        self.data[0x8000:0x8080] = self.table + bytes.fromhex(
            "ebebffffffffffffffffffffffffffff297fe080ae579ccf3d86f9cf52e8410e"
        )
        self.data[0x10000] = 0xE9
        self.data[0x10050:0x10057] = b"glance\0"

    def test_initial_install(self):
        self.data[0x9000] = 0
        self.data[0x810000] = 0
        self.data[0xffffff] = 0
        with patch.object(Path, "read_bytes", return_value=self.table):
            check_backup(self.data)

    def test_reject_other_boards_and_occupied_flash(self):
        with patch.object(Path, "read_bytes", return_value=self.table):
            for address in [0x8000, 0x8060, 0x10050, 0x100000F, 0x1010000, 0x180FFFF]:
                with self.subTest(address=hex(address)), self.assertRaises(SystemExit):
                    self.data[address] ^= 1
                    try:
                        check_backup(self.data)
                    finally:
                        self.data[address] ^= 1
            with self.assertRaises(SystemExit):
                check_backup(self.data[:0x10000])


if __name__ == "__main__":
    unittest.main()
