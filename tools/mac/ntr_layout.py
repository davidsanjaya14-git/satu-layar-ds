"""Give libsim's register symbols the spacing used by the DS SDK."""
from pathlib import Path
import re


# A block starts at its first DS address and extends up to (excluding) the last.
# Sound is on ARM7. Its addresses overlap ARM9's 3D registers, so give it
# separate storage through 0x1000, including writes past the last channel.
BLOCKS = (
    (0x000, 0x070, ("GX", "G2", "G3X")),
    (0x0b0, 0x0f0, ("MI",)),
    (0x100, 0x110, ("OS",)),
    (0x240, 0x250, ("GX",)),
    (0x330, 0x3c0, ("G3X",)),  # edge colors, fog and toon tables
    (0x640, 0x6a4, ("G3X",)),  # clip and vector matrices
    (0x400, 0x1000, ("SND",)),
    (0x1000, 0x1070, ("GXS", "G2S")),
)


def registers(include):
    result = {}
    for module in sorted({m for _, _, modules in BLOCKS for m in modules}):
        header = include / "nitro/hw/X86" / ("ioreg_%s.h" % module)
        for name, offset in re.findall(r"^#define\s+REG_(\w+)_OFFSET\s+(0x[\da-fA-F]+)", header.read_text(), re.M):
            result["s_reg_%s_%s" % (module, name)] = (module, int(offset, 16))
    return result


def layout(source, offsets, apple):
    # A separate assembly unit keeps the linker from sorting or discarding
    # individual registers. Overlapping word and halfword labels share bytes.
    prefix = "_" if apple else ""
    lines = [".section __DATA,__ntr_io" if apple else '.section .data.ntr_io,"aw"', ".p2align 4"]
    definition = re.compile(r"^[ \t]*REGType\d+v\s+(s_reg_\w+)\s*;", re.M)
    names = set(definition.findall(source))
    moved = set()
    for start, end, modules in BLOCKS:
        entries = sorted((offset, name) for name, (module, offset) in offsets.items()
                         if module in modules and start <= offset < end and name in names)
        pos = start
        for offset, name in entries:
            if offset > pos:
                lines.append(".space %d" % (offset - pos))
            lines.extend([".globl " + prefix + name, prefix + name + ":"])
            moved.add(name)
            pos = offset
        lines.extend([".space %d" % (end - pos), ".p2align 4"])
    if not apple:
        lines.append('.section .note.GNU-stack,"",%progbits')
    missing = {"s_reg_SND_SOUND0CNT", "s_reg_GXS_DB_DISPCNT", "s_reg_G3X_TOON_TABLE_15",
               "s_reg_G3X_VECMTX_RESULT_8", "s_reg_G2_BG0CNT", "s_reg_G2S_DB_BG0CNT"} - moved
    if missing:
        raise ValueError("unexpected libsim register layout: %s" % sorted(missing))

    def remove(match):
        return "" if match[1] in moved else match[0]

    source = definition.sub(remove, source)
    return source, "\n".join(lines) + "\n"


def size_vram(text):
    # HW_DB_BG_VRAM_SIZE uses the main engine's size. HW_DB_OBJ_VRAM_END
    # likewise permits a larger clear than the original 128 KiB array.
    for kind, size in (("BG", "0x80000"), ("OBJ", "0x40000")):
        name = "s_HW_DB_%s_VRAM" % kind
        text = re.sub(r"(\bu8\s+%s\s*\[)0x20000\]" % name, r"\g<1>" + size + "]", text)
        if not re.search(r"\bu8\s+%s\s*\[%s\]" % (name, size), text):
            raise ValueError("unexpected libsim array declaration: " + name)
    return text


def prepare(libntr, apple):
    root = Path(libntr)
    include = root / "include"
    source = (root / "libraries/sim/src/sim_vars.c").read_text()
    for rel in ("simulator/simvariables.h", "nitro/hw/X86/mmap_global.h", "twl/hw/X86/mmap_global.h"):
        header = include / rel
        if header.exists():
            old = header.read_text()
            new = size_vram(old)
            if new != old:
                header.write_text(new)
    source = re.sub(r"^u8 (s_HW_DB_(?:BG|OBJ)_VRAM\[)", r"_Alignas(4) u8 \1", size_vram(source), flags=re.M)
    return layout(source, registers(include), apple)
