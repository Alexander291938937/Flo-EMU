"""Compare the C++ and Python CPU using deterministic synthetic 6809 programs."""
from pathlib import Path
import random
import subprocess
import sys
import zlib

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from flo_emu.bus import Bus
from flo_emu.cpu import Cpu6809


def reference(case):
    page, op, *rest = case
    p0, p1, p2, seed = rest
    bus = Bus(None)
    cpu = Cpu6809(bus)
    cpu.pc, cpu.dp = 0x3000, 0x21
    cpu.x, cpu.y, cpu.u, cpu.s = 0x3400, 0x3500, 0x4600, 0x4500
    cpu.a, cpu.b, cpu.cc = (seed * 23 + 17) & 255, (seed * 39 + 13) & 255, seed * 37 & 255
    cpu.armed = True
    program = ([page] if page else []) + [op, p0, p1, p2]
    for i, b in enumerate(program):
        bus.write(0x3000+i, b)
    for i in range(512):
        bus.write(0x2100+i, (i*7+seed)&255)
        bus.write(0x4400+i, (i*17+seed)&255)
    before = bus.cycles
    try:
        cpu.step()
        failed = 0
    except RuntimeError:
        failed = 1
    return (failed, cpu.a, cpu.b, cpu.x, cpu.y, cpu.u, cpu.s, cpu.dp, cpu.pc, cpu.cc,
            ('running','sync','cwai').index(cpu.wait), int(cpu.armed), bus.cycles-before, zlib.crc32(bus.ram))


def main():
    rng = random.Random(6809)
    cases = [(page, op, *(rng.randrange(256) for _ in range(4)))
             for page in (0, 16, 17) for op in range(256)]
    cases += [(0, 0xA6, post, 0x10, 0x01, post) for post in range(256)]
    data = ''.join(' '.join(map(str, c)) + '\n' for c in cases)
    run = subprocess.run([sys.argv[1]], input=data, text=True, capture_output=True, check=True)
    lines = run.stdout.splitlines()
    if len(cases) != len(lines):
        raise SystemExit("Numero di risultati inatteso")
    for case, line in zip(cases, lines):
        expected = reference(case)
        actual = tuple(map(int, line.split()))
        if expected != actual:
            raise SystemExit(f"{case}: Python {expected}, C++ {actual}")
    print(f"{len(cases)} casi: registri, RAM e cicli identici")


if __name__ == '__main__':
    main()
