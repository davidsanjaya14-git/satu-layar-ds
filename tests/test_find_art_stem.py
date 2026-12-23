from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class FindArtStemTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'), 'C++ compiler required')
    def test_art_stem_handles_gb_and_short_paths_and_jpeg(self):
        launcher_h = (ROOT / 'frontend/launcher.h').read_text()
        stem_fn = launcher_h[launcher_h.index('inline std::string ArtStem('):launcher_h.index('inline void FindArt(')]
        self.assertIn('base + ".jpeg"', launcher_h)
        self.assertIn('g.code + ".jpeg"', launcher_h)

        harness = (
            '#include <cassert>\n'
            '#include <string>\n'
            + stem_fn
            + 'int main() {\n'
            '    assert(ArtStem("/roms/Red.gb") == "/roms/Red");\n'
            '    assert(ArtStem("/roms/Crystal.gbc") == "/roms/Crystal");\n'
            '    assert(ArtStem("/roms/Platinum.nds") == "/roms/Platinum");\n'
            '    assert(ArtStem("C:\\\\dir.v1\\\\Gold.gb") == "C:\\\\dir.v1\\\\Gold");\n'
            '    assert(ArtStem("C:\\\\dir.v1\\\\noext") == "C:\\\\dir.v1\\\\noext");\n'
            '    assert(ArtStem("") == "");\n'
            '    assert(ArtStem("a") == "a");\n'
            '    return 0;\n'
            '}\n'
        )
        with tempfile.TemporaryDirectory() as td:
            src = Path(td) / 'test.cpp'
            exe = Path(td) / 'test'
            src.write_text(harness)
            subprocess.run(['c++', '-std=c++20', str(src), '-o', str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == '__main__':
    unittest.main()
