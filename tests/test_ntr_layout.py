"""Check the native kit's memory layout without game sources or a ROM."""
from pathlib import Path
import importlib.util
import shutil
import subprocess
import sys
import tempfile
import unittest

path = Path(__file__).resolve().parents[1] / "tools/mac/ntr_layout.py"
spec = importlib.util.spec_from_file_location("ntr_layout", path)
layout = importlib.util.module_from_spec(spec)
spec.loader.exec_module(layout)


class NativeLayout(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.root = Path(tmp.name)
        self.src = self.root / "libraries/sim/src/sim_vars.c"
        self.src.parent.mkdir(parents=True)
        headers = self.root / "include/nitro/hw/X86"
        headers.mkdir(parents=True)
        regs = {
            "G2": {"BG0CNT": 8},
            "G3X": {"TOON_TABLE_0": 0x380, "TOON_TABLE_0_H": 0x382,
                    "TOON_TABLE_15": 0x3bc, "VECMTX_RESULT_8": 0x6a0},
            "SND": {"SOUND0CNT": 0x400, "SOUNDCNT": 0x500},
            "GXS": {"DB_DISPCNT": 0x1000},
            "G2S": {"DB_BG0CNT": 0x1008},
            "GX": {}, "MI": {}, "OS": {},
        }
        source = "REGType16v s_reg_PAD_KEYINPUT;\n"
        for module, entries in regs.items():
            header = headers / ("ioreg_%s.h" % module)
            header.write_text("".join("#define REG_%s_OFFSET %#x\n" % item for item in entries.items()))
            source += "".join("REGType32v s_reg_%s_%s;\n" % (module, key) for key in entries)
        arrays = "u8 s_HW_DB_BG_VRAM[0x20000];\nu8 s_HW_DB_OBJ_VRAM[0x20000];\n"
        self.src.write_text(source + arrays)
        self.header = headers / "mmap_global.h"
        self.header.write_text(arrays.replace("u8 ", "extern u8 "))

    def test_repeated_build_and_header_sizes(self):
        original = self.src.read_text()
        source, asm = layout.prepare(self.root, apple=True)
        self.assertEqual((source, asm), layout.prepare(self.root, apple=True))
        self.assertEqual(original, self.src.read_text())
        for text in (source, self.header.read_text()):
            self.assertIn("s_HW_DB_BG_VRAM[0x80000]", text)
            self.assertIn("s_HW_DB_OBJ_VRAM[0x40000]", text)
        self.assertIn("s_reg_PAD_KEYINPUT", source)
        self.assertNotIn("s_reg_SND_SOUND0CNT", source)
        self.assertIn("_s_reg_SND_SOUND0CNT:", asm)

    def test_incompatible_input(self):
        self.src.write_text(self.src.read_text().replace("s_reg_SND_SOUND0CNT", "unknown"))
        with self.assertRaisesRegex(ValueError, "SOUND0CNT"):
            layout.prepare(self.root, apple=False)

    @unittest.skipUnless(sys.platform in ("darwin", "linux") and shutil.which("cc"), "needs host assembler")
    def test_linked_offsets(self):
        source, asm = layout.prepare(self.root, apple=sys.platform == "darwin")
        (self.root / "io.s").write_text(asm)
        (self.root / "check.c").write_text("""
typedef unsigned char u8;
typedef volatile unsigned short REGType16v;
""" + source + """
_Static_assert(sizeof s_HW_DB_BG_VRAM == 0x80000, "background clear");
_Static_assert(sizeof s_HW_DB_OBJ_VRAM == 0x40000, "sprite clear");
#include <stdint.h>
#include <assert.h>
extern char s_reg_SND_SOUND0CNT[], s_reg_SND_SOUNDCNT[], s_reg_GXS_DB_DISPCNT[], s_reg_G2S_DB_BG0CNT[];
extern char s_reg_G3X_TOON_TABLE_0[], s_reg_G3X_TOON_TABLE_0_H[], s_reg_G3X_TOON_TABLE_15[];
#define OFFSET(a, b) ((uintptr_t)(b) - (uintptr_t)(a))
int main(void) {
    assert(OFFSET(s_reg_SND_SOUND0CNT, s_reg_SND_SOUNDCNT) == 16 * 16);
    assert(OFFSET(s_reg_SND_SOUND0CNT, s_reg_GXS_DB_DISPCNT) == 0xc00);
    assert(OFFSET(s_reg_GXS_DB_DISPCNT, s_reg_G2S_DB_BG0CNT) == 8);
    assert(OFFSET(s_reg_G3X_TOON_TABLE_0, s_reg_G3X_TOON_TABLE_0_H) == 2);
    assert(OFFSET(s_reg_G3X_TOON_TABLE_0, s_reg_G3X_TOON_TABLE_15) == 15 * 4);
}
""")
        subprocess.run(["cc", "io.s", "check.c", "-o", "check"], cwd=self.root, check=True)
        subprocess.run(["./check"], cwd=self.root, check=True)


if __name__ == "__main__":
    unittest.main()
