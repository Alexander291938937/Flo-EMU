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
