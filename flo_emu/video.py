"""RGB snapshot of the active 640 x 200 area of the PC128."""

from functools import lru_cache


@lru_cache(maxsize=32)
def renderer(mode, palette):
    colors = [
        bytes(((low & 15) * 17, (low >> 4) * 17, (high & 15) * 17))
        for low, high in zip(palette[::2], palette[1::2])
    ]

    @lru_cache(maxsize=4096)
    def group(a, b):
        if mode == 123:
            return b"".join(colors[i] * 4 for i in (a >> 4, a & 15, b >> 4, b & 15))
        if mode == 42:
            return b"".join(
                colors[(byte >> bit) & 1] for byte in (a, b) for bit in range(7, -1, -1)
            )
        pixels = bytearray()
        for bit in range(7, -1, -1):
            form, attr = (a >> bit) & 1, (b >> bit) & 1
            if mode == 33:
                index = 2 * form + attr
            elif mode == 36:
                index = form
            elif mode == 37:
                index = attr * 2
            elif mode == 38:
                index = form or attr * 2
            else:
                index = b >> 4 if form else b & 15
            pixels.extend(colors[index] * 2)
        return bytes(pixels)

    return group


def rgb(bus):
    group = renderer(bus.mode, bytes(bus.palette))
    pos = (bus.sys2 >> 6) * 16384
    a = bus.ram[pos : pos + 8000]
    b = bus.ram[pos + 8192 : pos + 16192]
    return b"".join(map(group, a, b))


def preview(bus):
    active = rgb(bus)
    out = bytearray(b"\0\0\0\xff" * (704 * 220))
    for channel in range(3):
        for row in range(200):
            start = ((row + 10) * 704 + 32) * 4 + channel
            out[start : start + 2560 : 4] = active[
                row * 1920 + channel : (row + 1) * 1920 : 3
            ]
    return out
