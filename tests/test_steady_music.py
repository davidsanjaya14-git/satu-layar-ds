from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class SteadyMusicTests(unittest.TestCase):
    @unittest.skipUnless(shutil.which('c++'), 'C++ compiler required')
    def test_busy_only_fast_keeps_live_battle_sfx(self):
        ff_music = (ROOT / 'frontend/ff_music.h').read_text()
        use_for = ff_music[ff_music.index('    static bool UseFor('):ff_music.index('    // The copy\'s console')]
        main_cpp = (ROOT / 'frontend/main.cpp').read_text()
        self.assertIn('FfMusic::UseFor(emuSpeed, emuBusyOnly, emuTapSlow)', main_cpp)
        self.assertIn('FfMusic::UseFor(speed, busyFast && !fastRequested, ffTapSlow)', main_cpp)

        harness = (
            '#include <cassert>\n'
            'struct FfMusic {\n'
            + use_for
            + '};\n'
            'int main() {\n'
            '    // Normal speed never replaces live audio with music-only copy.\n'
            '    assert(!FfMusic::UseFor(1, false, false));\n'
            '    assert(!FfMusic::UseFor(1, true, false));\n'
            '    // Automatic SPEED UP WAITS (busyOnlyFast) keeps live audio for cries and battle SFX (#353).\n'
            '    assert(!FfMusic::UseFor(4, true, false));\n'
            '    // User-requested fast forward uses steady music.\n'
            '    assert(FfMusic::UseFor(4, false, false));\n'
            '    // Direction tap brake while holding fast forward keeps steady music.\n'
            '    assert(FfMusic::UseFor(1, false, true));\n'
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
