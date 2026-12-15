"""Programma 6809 della demo, sincronizzato con il periodo video."""

from .bus import FRAME
from functools import lru_cache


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
        274,
        549,
        1078,
        1880,
        2904,
        3960,
        4007,
        4056,
        4092,
        257,
        291,
        582,
        872,
        1451,
        2541,
        4078,
    )
    for i, c in enumerate(colors):
        bus.palette[i * 2 : i * 2 + 2] = bytes([(c & 240) | (c >> 8), c & 15])
    if bus.demo_mode == 123:
        for frame in range(2):
            for plane, data in enumerate(sunset(frame)):
                start = (2 + frame) * 16384 + plane * 8192
                bus.ram[start : start + 8000] = data

    bus.mode = bus.demo_mode
    if bus.mode != 123:
        for page in (2, 3):
            for y in range(200):
                for x in range(40):
                    offset = page * 16384 + 40 * y + x
                    bus.ram[offset] = (x * 7 + y + page * 8) & 255
                    bus.ram[offset + 8192] = ((x // 3) << 4) | (y // 14)


def noise(x, y):
    v = ((x + 185) * 1664525) ^ ((y + 83) * 335447)
    v = ((v ^ (v >> 12)) * 73244475) & 0xFFFFFFFF
    return (v ^ (v >> 16)) & 255


def ridge(x, heights):
    i, k = divmod(x, 8)
    return (heights[i] * (8 - k) + heights[i + 1] * k) // 8


@lru_cache(maxsize=2)
def sunset(frame):
    """Tramonto della versione web in due piani da 8 KiB."""
    pixels = bytearray(32000)

    def pine(cx, base, h, color):
        for j in range(h):
            y = base - h + j
            if not 0 <= y < 200:
                continue
            w = 0 if j * 10 > h * 9 else j * (13 - (j * 24 // h & 3)) // 100
            for x in range(max(0, cx - w), min(160, cx + w + 1)):
                if x != cx and abs(x - cx) == w and noise(x, y) < 70:
                    continue
                pixels[y * 160 + x] = color

    for x in range(160):
        far = (
            ridge(
                x,
                [
                    74,
                    66,
                    79,
                    72,
                    49,
                    63,
                    76,
                    71,
                    82,
                    92,
                    95,
                    89,
                    84,
                    71,
                    65,
                    56,
                    70,
                    53,
                    66,
                    74,
                    78,
                ],
            )
            + noise(x, 11) % 4
            - 2
        )
        near = (
            ridge(
                x,
                [
                    67,
                    78,
                    79,
                    91,
                    85,
                    80,
                    89,
                    98,
                    105,
                    110,
                    111,
                    102,
                    96,
                    98,
                    92,
                    82,
                    72,
                    79,
                    83,
                    75,
                    74,
                ],
            )
            + noise(x, 22) % 3
        )
        shore = int(114 - abs(x - 80) * 0.26) + noise(x, 0) % 5
        dx = abs(x - 81)
        for y in range(200):
            t = y - 114
            if t >= 0:
                wave = noise((x + (noise(frame, y) & 7)) >> 2, y + frame)
                color = 13 if t < 17 else 12 if t < 38 else 11 if t < 60 else 10
                if wave < 45 and t > 5:
                    color -= 1
                if dx < 10 + noise(y, frame) % 17 - t // 9 and wave < 196:
                    color = 7 if t < 20 else 6 if t < 48 else 5
                elif wave > 231:
                    color = 14 if t < 55 else 12
                if dx > 47 - t * 0.08 + noise(y, 7) % 8 and t < 21:
                    color = 10
                if dx > 77 - t * 0.56 + noise(y, 5) % 4:
                    color = 9
            elif y >= shore:
                color = 10
            elif y >= near:
                color = 11 if 92 < x < 118 or 32 < x < 53 else 1
            elif y >= far:
                color = 3 if x % 16 < 8 else 2
                if far < 71 and y - far < 4 + noise(x, 6) % 10:
                    color += 2
            elif 4 * dx**2 + (y - 79) ** 2 <= 1521:
                color = 8 if y < 60 else 7 if y < 72 else 6 if y < 84 else 5
                if y > 69 and y % 6 < (3 if y > 88 else 2 if y > 79 else 1):
                    color = 4
            else:
                level = y + (2 if (x ^ y) & 1 else -1)
                color = 1 + sum(level >= cut for cut in (14, 30, 46, 62, 77, 94))
                if y < 43 and noise(x, y) < 3:
                    color = 14 if noise(x + frame, y) < 128 else 15
                    if 1 < y < 36 and 2 < x < 157 and noise(x, y) == 0:
                        pixels[y * 160 + x - 1] = pixels[(y - 1) * 160 + x] = 3
            pixels[y * 160 + x] = color
        if shore < 107:
            pine(x, shore + 4, 5 + noise(x, 2) % 10, 10)
    for tree in [
        (4, 158, 130),
        (14, 158, 101),
        (22, 166, 83),
        (30, 177, 54),
        (141, 173, 92),
        (153, 167, 134),
        (132, 177, 57),
        (159, 169, 94),
        (7, 188, 119),
        (40, 197, 47),
        (121, 199, 53),
    ]:
        pine(*tree, 9)
    return tuple(
        bytes((a << 4) | b for a, b in zip(pixels[k::4], pixels[k + 1 :: 4]))
        for k in (0, 2)
    )
