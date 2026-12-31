"""Compiles src/shaders/glow.hlsl to src/generated/GlowShaders.inc, with the compiler that is a part of Windows (d3dcompiler_47.dll).

    python tools/make_shaders.py

Only needed after a change of that file.
"""

import ctypes
from pathlib import Path

PROJECT = Path(__file__).resolve().parent.parent
SOURCE = PROJECT / "src/shaders/glow.hlsl"
TARGET = PROJECT / "src/generated/GlowShaders.inc"
SHADERS = (("kCornerShader", b"cornerOf", b"vs_3_0"), ("kHaloShader", b"halo", b"ps_3_0"), ("kPoolShader", b"pool", b"ps_3_0"))
OPTIMISED, WITHOUT_COMMENTS = 1 << 15, 1


def content(blob):
    """The bytes of an ID3DBlob."""
    functions = ctypes.cast(ctypes.cast(blob, ctypes.POINTER(ctypes.c_void_p))[0], ctypes.POINTER(ctypes.c_void_p))
    pointer = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(functions[3])(blob)
    size = ctypes.WINFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p)(functions[4])(blob)
    return ctypes.string_at(pointer, size)


def compiled(source, function, target):
    compiler = ctypes.WinDLL("d3dcompiler_47.dll")
    code, problems, small = ctypes.c_void_p(), ctypes.c_void_p(), ctypes.c_void_p()
    if compiler.D3DCompile(source, ctypes.c_size_t(len(source)), None, None, None, function, target, OPTIMISED, 0, ctypes.byref(code), ctypes.byref(problems)):
        raise SystemExit(content(problems).decode())
    whole = content(code)
    compiler.D3DStripShader(whole, ctypes.c_size_t(len(whole)), WITHOUT_COMMENTS, ctypes.byref(small))
    return content(small) if small else whole


def main():
    source = SOURCE.read_bytes()
    lines = ["// Made by tools/make_shaders.py from src/shaders/glow.hlsl."]
    for name, function, target in SHADERS:
        code = compiled(source, function, target)
        words = [f"0x{int.from_bytes(code[i:i + 4], 'little'):08X}" for i in range(0, len(code), 4)]
        lines.append(f"constexpr DWORD {name}[] = {{")
        lines += ["    " + ", ".join(words[i:i + 12]) + "," for i in range(0, len(words), 12)]
        lines.append("};")
    TARGET.write_text("\n".join(lines) + "\n", encoding="utf-8")
    print(f"{TARGET}")


if __name__ == "__main__":
    main()
