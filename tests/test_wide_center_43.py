from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class WideCenter43Tests(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++") and shutil.which("sdl2-config"), "C++ and SDL required")
    def test_center_only_43_high_res_3d(self):
        with tempfile.TemporaryDirectory() as folder:
            exe = Path(folder) / "wide-center-43"
            flags = subprocess.check_output(["sdl2-config", "--cflags", "--libs"], text=True).split()
            subprocess.run(
                [
                    "c++",
                    "-std=c++17",
                    "-I" + str(ROOT / "frontend"),
                    str(ROOT / "tests/test_wide_center_43.cpp"),
                    "-o",
                    str(exe),
                ]
                + flags,
                check=True,
            )
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()
