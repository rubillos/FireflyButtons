"""Compile the patched library's actual permission serializer and parse its JSON."""

import json
from pathlib import Path
import runpy
import subprocess
import tempfile

project = Path(__file__).resolve().parents[1]
patch = runpy.run_path(str(project / "tools/patch_homespan.py"))
source = (project / ".pio/libdeps/um_tinys3/HomeSpan/src/HomeSpan.cpp").read_text()
fixed = patch["patched_source"](source)
assert patch["patched_source"](fixed) == fixed
try:
    patch["patched_source"]("unexpected source")
except RuntimeError:
    pass
else:
    raise AssertionError("Unrecognized library source must fail rather than silently skip the fix")

start = fixed.index('  if(flags&GET_PERMS){')
end = fixed.index('\n  if(flags&GET_AID)', start)
serializer = fixed[start:end]
program = r'''
#include <iostream>
#include <cstdint>
int main() {
    auto &hapOut = std::cout;
    const char *permCodes[] = {"pr", "pw", "ev", "aa", "tw", "hd", "wr"};
    constexpr int GET_PERMS = 1;
    const int flags = GET_PERMS;
    for (int mask = 0; mask < 256; ++mask) {
        uint8_t perms = mask;
        hapOut << "{\"mask\":" << mask;
''' + serializer + r'''
        hapOut << "}\n";
    }
}
'''
with tempfile.TemporaryDirectory(prefix="firefly-permissions-") as temporary:
    source_path = Path(temporary) / "permissions.cpp"
    binary_path = Path(temporary) / "permissions"
    source_path.write_text(program)
    subprocess.run(["clang++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    str(source_path), "-o", str(binary_path)], check=True)
    output = subprocess.check_output([str(binary_path)], text=True)
    names = ["pr", "pw", "ev", "aa", "tw", "hd", "wr"]
    for mask, line in enumerate(output.splitlines()):
        decoded = json.loads(line)
        assert decoded["perms"] == [name for index, name in enumerate(names) if mask & (1 << index)]
    assert len(output.splitlines()) == 256
print("HomeSpan permission JSON passes for all 256 masks, including PR|EV|NV; patch is idempotent.")
