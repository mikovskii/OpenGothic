import contextlib
import io
import struct
import unittest

from check_assets import symbols, trace_calls


class AssetTests(unittest.TestCase):
    def test_instruction_boundaries(self):
        call = b"\x3d" + struct.pack("<I", 42)
        code = b"\xf5" + call + call
        out = io.StringIO()
        with contextlib.redirect_stdout(out):
            trace_calls(code, {0: b"INIT_MOD", 42: b"INIT_KMLIB"})
        self.assertEqual(out.getvalue(), "BL 0x6 INIT_MOD -> INIT_KMLIB\n")

    def test_truncated_operand(self):
        with self.assertRaises(ValueError):
            trace_calls(b"\x40\0", {})

    def test_bad_code_length(self):
        with self.assertRaises(ValueError):
            list(symbols(b"2" + struct.pack("<II", 0, 4), {}))


if __name__ == "__main__":
    unittest.main()
