"""Programma 6809 della demo, sincronizzato con il periodo video."""

from .bus import FRAME


def setup(bus, cpu):
    cpu.pc = 8192
    cpu.dp = 95
    code = bytearray()
    cycles = 0

    def emit(cost, *data):
        nonlocal cycles
        code.extend(data)
        cycles += cost

    def pad(target):
        while target - cycles >= 13:
            emit(11, 0x3D)
        if (target - cycles) & 1:
            emit(3, 0x20, 0)
        while cycles < target:
            emit(2, 0x12)

    emit(25, 12, 0, 150, 0, 132, 8, 72, 72, 72, 138, 128, 183, 167, 221)
    emit(22, 150, 0, 68, 68, 68, 68, 139, 64, 198, 0, 31, 1)
    for row in range(156):
        pad(64 + row * 128)
        emit(11, 166, 128, 183, 167, 205)
    pad(FRAME - 5)
    delta = -(len(code) + 3)
    emit(5, 22, (delta >> 8) & 255, delta & 255)
    for index, value in enumerate(code):
        bus.write(8192 + index, value)
    for page, frequency in enumerate(
        [5, 8, 10, 12, 9, 8, 6, 8, 5, 8, 10, 15, 12, 10, 8, 6]
    ):
        for row in range(156):
            ramp = 78 - abs(row * frequency % 156 - 78)
            bus.write(16384 + page * 256 + row, 16 + ramp * 31 // 78)
    bus.write(0xA7CD, 63)
    bus.write(0xA7CF, 4)
    bus.write(0xA7DC, 123)
    bus.write(0xA7DD, 128)
    bus.write(0xA7E4, 1)
    while bus.phase:
        bus.idle()
    bus.frames = 0
    while not bus.frames:
        cpu.step()

    # Paesaggio a 16 colori nelle due pagine alternate dal programma demo.
    colors = (
        0x211,
        0x423,
        0x536,
        0x659,
        0x86C,
        0xA7E,
        0xB9F,
        0xCEF,
        0x222,
        0x432,
        0x653,
        0x984,
        0xBA7,
        0xED9,
        0xFFD,
        0xFFF,
    )
    for i, c in enumerate(colors):
        bus.palette[2 * i : 2 * i + 2] = c.to_bytes(2, "little")
    for frame in range(2):
        for y in range(200):
            for x in range(160):
                color = min(6, y // 15)
                if (x - 82) ** 2 + ((y - 86) * 0.6) ** 2 < 21**2:
                    color = 7
                ridge = abs(x - 80) // 2 + abs((x % 31) - 15)
                if y > 119 - ridge:
                    color = 2
                if y > 126 - abs(x - 76) // 2 - abs((x % 21) - 10):
                    color = 0
                if y >= 123:
                    ripple = (y * 43 + x // 4 + frame * 7) % 17
                    color = 9 + (200 - y) // 19
                    if abs(x - 82) < (y - 108) // 5 + ripple and ripple < 8:
                        color = 7 if ripple < 4 else 6
                pos = (
                    (2 + frame) * 16384 + y * 40 + x // 4 + (8192 if x % 4 >= 2 else 0)
                )
                bus.ram[pos] |= color << (4 if x % 2 == 0 else 0)

    bus.mode = bus.demo_mode
    if bus.mode != 123:
        for page in (2, 3):
            for y in range(200):
                for x in range(40):
                    offset = page * 16384 + 40 * y + x
                    bus.ram[offset] = (x * 7 + y + page * 8) & 255
                    bus.ram[offset + 8192] = ((x // 3) << 4) | (y // 14)
