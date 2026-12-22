"""Bake the two Direct3D 11 scenery programs into the Steam loader at build time."""
import ctypes as ct
from pathlib import Path
import sys

PTR = ct.c_void_p
SIZE = ct.c_size_t
UINT = ct.c_uint32


def take_blob(blob):
    """Read an ID3DBlob returned by D3DCompile and release its COM reference."""
    if not blob:
        return b""
    table = ct.cast(blob, ct.POINTER(ct.POINTER(PTR))).contents
    try:
        address = ct.WINFUNCTYPE(PTR, PTR)(table[3])(blob)
        size = ct.WINFUNCTYPE(SIZE, PTR)(table[4])(blob)
        return ct.string_at(address, size)
    finally:
        ct.WINFUNCTYPE(UINT, PTR)(table[2])(blob)


def compile_terrain(out):
    # LOAD_LIBRARY_SEARCH_SYSTEM32 only. The game never calls this compiler.
    dll = ct.WinDLL("d3dcompiler_47.dll", winmode=0x800)
    compile_shader = dll.D3DCompile
    compile_shader.argtypes = [
        ct.c_char_p, SIZE, ct.c_char_p, PTR, PTR, ct.c_char_p, ct.c_char_p,
        UINT, UINT, ct.POINTER(PTR), ct.POINTER(PTR),
    ]
    compile_shader.restype = ct.c_int32
    source = Path(__file__).with_name("terrain.hlsl").read_bytes()
    defines = (ct.c_char_p * 4)(b"PROP", b"1", None, None)
    world = (ct.c_char_p * 4)(b"WORLD", b"1", None, None)
    for name, macros in (("psp_terrain", None), ("psp_prop", defines), ("psp_world", world)):
        program, errors = PTR(), PTR()
        result = compile_shader(
            source, len(source), b"terrain.hlsl", macros, None,
            b"main", b"cs_5_0", 1 << 15, 0, ct.byref(program), ct.byref(errors),
        )
        code = take_blob(program)
        message = take_blob(errors).rstrip(b"\0").decode("utf8", "replace")
        if result < 0 or not code.startswith(b"DXBC"):
            raise RuntimeError(f"{name} compilation failed (HRESULT {result:#x}) {message}")
        if message:
            print(message, file=sys.stderr)
        (out / (name + ".cso")).write_bytes(code)


if __name__ == "__main__":
    compile_terrain(Path(sys.argv[1]))
