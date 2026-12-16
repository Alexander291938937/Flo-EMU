"""Reject a release that depends on an installed Python/compiler runtime."""
from pathlib import Path
import struct
import sys

data = Path(sys.argv[1]).read_bytes()


def get(fmt, offset):
    return struct.unpack_from("<" + fmt, data, offset)


if data[:2] != b"MZ":
    raise SystemExit("Not a Windows executable")
pe, = get("I", 0x3C)
if data[pe:pe + 4] != b"PE\0\0":
    raise SystemExit("Invalid PE signature")
target, nsections, _, _, _, optsize, _ = get("HHIIIHH", pe + 4)
opt = pe + 24
if target != 0x8664 or get("H", opt)[0] != 0x20B or get("H", opt + 68)[0] != 2:
    raise SystemExit("Expected a Windows x64 GUI executable")
sections = []
for i in range(nsections):
    size, base, size_disk, start = get("IIII", opt + optsize + i * 40 + 8)
    sections.append((base, max(size, size_disk), start))


def disk(rva):
    for base, size, offset in sections:
        if base <= rva < base + size:
            return offset + rva - base
    raise SystemExit(f"Unmapped PE RVA: {rva:#x}")


imports = set()
for table, index, stride, name_index in (("normal", 1, 20, 3), ("delay", 13, 32, 1)):
    rva, size = get("II", opt + 112 + index * 8)
    if not rva or not size:
        continue
    base = disk(rva)
    for off in range(base, base + size, stride):
        row = get("I" * (stride // 4), off)
        if not any(row):
            break
        if table == "delay" and not row[0] & 1:
            raise SystemExit("Unexpected delay import descriptor")
        start = disk(row[name_index])
        imports.add(data[start:data.index(0, start)].decode("ascii").lower())

system = {
    "advapi32.dll", "bcrypt.dll", "comdlg32.dll", "gdi32.dll", "kernel32.dll",
    "ntdll.dll", "ole32.dll", "oleaut32.dll", "psapi.dll", "shell32.dll",
    "shlwapi.dll", "ucrtbase.dll", "user32.dll", "version.dll", "winmm.dll",
}
extra = sorted(i for i in imports if i not in system and not i.startswith("api-ms-win-"))
if extra:
    raise SystemExit("Non-system DLL imports: " + ", ".join(extra))
print("Only Windows system DLLs:", ", ".join(sorted(imports)))
