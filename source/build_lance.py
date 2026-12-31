"""Rebuild the modified Sunbreak Lance Forge plugin used by mods/riseLance_unbound_edition."""

import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
SOURCE = ROOT
GENERATED = ROOT / "generated"
BUILD = ROOT / "build"
OUTPUT = BUILD / "rise_lance_preview.nro"
ELF = BUILD / "rise_lance_preview.elf"


def page_aligned(length: int) -> int:
    return (length + 4095) & ~4095


def elf_to_nro(elf: bytes) -> bytes:
    header = struct.unpack_from("<16sHHIIIIIHHHHHH", elf)
    if not header[0].startswith(b"\x7fELF\x01\x01\x01") or header[2] != 40:
        raise ValueError("expected little-endian ARM ELF32")
    segments = []
    for index in range(header[10]):
        offset = header[5] + index * header[9]
        kind, start, address, _, stored, mapped, flags, _ = struct.unpack_from("<8I", elf, offset)
        if kind == 1:
            if stored > mapped or start + stored > len(elf):
                raise ValueError("invalid ELF load segment extent")
            segments.append((address, start, stored, mapped, flags))
    segments.sort()
    if [segment[4] for segment in segments] != [5, 4, 6]:
        raise ValueError("expected executable, read-only and writable load segments")
    image = bytearray()
    locations = []
    for address, start, stored, mapped, _ in segments:
        if address != len(image):
            raise ValueError("load segments must be contiguous after page alignment")
        padding = page_aligned(stored) - stored
        image.extend(elf[start:start + stored])
        image.extend(bytes(padding))
        locations.extend((address, stored + padding))
    module_offset, = struct.unpack_from("<I", image, 4)
    if module_offset < 0x80 or image[module_offset:module_offset + 4] != b"MOD0":
        raise ValueError("invalid NRO module record")
    writable_size = segments[-1][3]
    bss_size = page_aligned(writable_size) - locations[-1]
    struct.pack_into("<4sIII6III", image, 0x10, b"NRO0", 0, len(image), 0, *locations, bss_size, 0)
    image[0x40:0x60] = b"MHGU.Lance.P13.zrguard226".ljust(32, b"\0")
    return bytes(image)


def build() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    zig = r"C:\gu\.tools\zig\ziglang\zig.exe"
    obj_c = BUILD / "style.o"
    obj_s = BUILD / "nro_start.o"
    common = ["--target=arm-freestanding-eabi", "-mcpu=cortex_a57", "-marm"]
    verbose_logs = "--logs" in sys.argv[1:]
    log_flags = ["-DLANCE_VERBOSE_LOGS=1"] if verbose_logs else []
    subprocess.run([
        zig, "cc", *common, "-mfpu=neon", "-mfloat-abi=softfp",
        *log_flags,
        "-std=c11", "-O2", "-fPIC", "-ffreestanding", "-fno-math-errno", "-fno-builtin",
        "-fno-tree-vectorize", "-fno-tree-slp-vectorize",
        "-fno-stack-protector", "-fno-unwind-tables", "-fno-asynchronous-unwind-tables",
        "-fvisibility=hidden", "-mtp=soft", "-g0", "-ffunction-sections", "-fdata-sections",
        "-Wall", "-Wextra", "-Wno-missing-field-initializers", "-Werror",
        "-I", str(SOURCE), "-I", str(GENERATED), "-c",
        str(SOURCE / "style.c"), "-o", str(obj_c),
    ], check=True)
    subprocess.run([zig, "cc", *common, "-g0", "-c", str(SOURCE / "nro_start.S"), "-o", str(obj_s)], check=True)
    subprocess.run([
        zig, "ld.lld", "-m", "armelf", "-T", str(SOURCE / "nro.ld"),
        "-shared", "--gc-sections", "--hash-style=both",
        "--version-script=" + str(SOURCE / "exports.map"),
        "--build-id=none", "-z", "noexecstack", "-z", "max-page-size=0x1000",
        str(obj_s), str(obj_c), "-o", str(ELF),
    ], check=True)
    OUTPUT.write_bytes(elf_to_nro(ELF.read_bytes()))
    mode = "verbose logs" if verbose_logs else "release logs off"
    print(f"wrote {OUTPUT} ({OUTPUT.stat().st_size} bytes, {mode})")


if __name__ == "__main__":
    try:
        build()
    except subprocess.CalledProcessError as exc:
        print(f"build failed: command exited {exc.returncode}", file=sys.stderr)
        raise
