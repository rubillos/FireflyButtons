"""Fix HomeSpan 2.1.8 permission JSON while retaining its internal NV flag."""

from pathlib import Path

ORIGINAL = "if(perms>=(1<<(i+1)))"
FIXED = "if((perms & 0x7F)>=(1<<(i+1)))"


def patched_source(source):
    if source.count(ORIGINAL) == 1 and FIXED not in source:
        return source.replace(ORIGINAL, FIXED, 1)
    if source.count(FIXED) == 1 and ORIGINAL not in source:
        return source
    raise RuntimeError("HomeSpan permission serializer changed; review the compatibility patch")


if "Import" in globals():
    Import("env")
    source_path = Path(env.subst("$PROJECT_LIBDEPS_DIR")) / env.subst("$PIOENV") / "HomeSpan/src/HomeSpan.cpp"
    original_source = source_path.read_text()
    fixed_source = patched_source(original_source)
    if fixed_source != original_source:
        source_path.write_text(fixed_source)
        print("Patched HomeSpan permission JSON: exclude internal NV flag from comma detection")
