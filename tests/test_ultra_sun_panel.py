"""Run the Ultra Sun layout detector without an Android SDK or the external kit."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class UltraSunPanelTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("javac"), "requires a JDK")
    def test_screen_transitions(self):
        with tempfile.TemporaryDirectory() as out:
            subprocess.run(["javac", "--release", "11", "-d", out,
                            ROOT / "tools/android/n3ds/airx/Panel.java",
                            ROOT / "tests/android/UltraSunPanelTest.java"], check=True)
            subprocess.run(["java", "-ea", "-cp", out,
                            "io.github.mamesj.omeganx.UltraSunPanelTest"], check=True)


if __name__ == "__main__":
    unittest.main()
