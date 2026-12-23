"""Fix split Ultra Sun dialogue corners in the 1.9.1 GLES presentation shaders."""
import hashlib
from pathlib import Path
import re
import sys

# The external Android kit ships GLSL inside the shared library. Only replace
# known shader strings, keeping their offsets and byte counts intact.
SHADERS = (
    "936eac5b03a681480d9386c59acf66204225cbd5435ed2c2f48f742ec25c59d1",
    "879c123b1a4907d4e5cf9a2aa7f5f5973b3de4bfb4d7e62b4624cc712be9404f",
)

# The 428x240 wide texture includes padding. Its gold stripe starts six
# texels in, but the upper left and lower right tiles start three in.
# Sample the intact corner across the same row, before scaling. Require
# both steps and dark margins so we leave unrelated screens alone.
CORNERS = b"""
float dx = gl_FragCoord.x - float(area.x);
vec2 pos = vec2(dx, float(area.y + area.w) - gl_FragCoord.y) / vec2(area.zw);
if (screen.x * 240 == screen.y * 428 &&
    ((pos.x < 0.042 && pos.y > 0.804 && pos.y < 0.86) ||
     (pos.x > 0.958 && pos.y > 0.94 && pos.y < 0.996))) {
    int k = screen.y / 240;
    int r = screen.x - 1;
    if (k > 0 && fetch(ivec2(3,202)*k).r > 0.25 &&
        fetch(ivec2(r-3*k,229*k)).r > 0.25 &&
        fetch(ivec2(3,215)*k).r < 0.06 &&
        fetch(ivec2(r-3*k,215*k)).r < 0.06 &&
        fetch(ivec2(6,215)*k).r > 0.25 &&
        fetch(ivec2(r-6*k,215*k)).r > 0.25)
        dx = float(area.z) - dx;
}
"""


def patch(data):
    result = bytearray(data)
    found = []
    for marker in re.finditer(rb'uniform int smooth_scale;', data):
        start = data.rfind(b'#version', 0, marker.start())
        main = data.find(b'void main() {', marker.end())
        end = data.find(b'\n}', main) + 2
        source = data[start:end]
        digest = hashlib.sha256(source).hexdigest()
        if digest not in SHADERS:
            continue
        found.append(digest)
        source = source.replace(b'gl_FragCoord.x - float(area.x)', b'dx')
        source = source.replace(b'void main() {', b'void main() {' + CORNERS)
        source = re.sub(rb'(?m)^ +|//[^\n]*', b'', source)
        if len(source) > end - start:
            raise ValueError("Dialogue shader exceeds kit storage")
        result[start:end] = source.ljust(end - start)
    if tuple(found) != SHADERS:
        print("3DS: unknown GLES shaders, leaving kit unchanged (no dialogue fix)", file=sys.stderr)
        return data
    return bytes(result)


if __name__ == '__main__':
    Path(sys.argv[2]).write_bytes(patch(Path(sys.argv[1]).read_bytes()))
