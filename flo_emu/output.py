"""Audio, effetti CRT e acquisizione. Le dipendenze multimediali sono opzionali."""

from array import array
from functools import lru_cache
import os


class Sound:
    def __init__(self):
        self.phase = self.total = self.low = 0
        self.dc = 0
        self.pcm = array("h")
        self.tape = 0.1
        self.volume = 0.45
        self.enabled = False

    def tick(self, bus):
        self.phase += 48000
        if self.phase < 1000000:
            return
        self.phase -= 1000000
        dac = 0 if bus.port_a.pins & 4 else bus.game_b.pins & 63
        level = dac * 0.018 + (bus.port_b.pins & 1) * 0.36 + bus.signal * self.tape
        self.dc += (level - self.dc) * 0.004
        if len(self.pcm) < 48000:
            self.pcm.append(
                max(-32768, min(32767, round((level - self.dc) * self.volume * 32767)))
            )

    def drain(self):
        data = self.pcm.tobytes()
        del self.pcm[:]
        return data


def pygame():
    os.environ["PYGAME_HIDE_SUPPORT_PROMPT"] = "1"
    try:
        import pygame as pg
    except ImportError as exc:
        raise ValueError("Installa pygame-ce per audio e gamepad") from exc
    return pg


class Speaker:
    def __init__(self):
        pg = pygame()
        try:
            pg.mixer.init(48000, -16, 1, 512)
            self.channel = pg.mixer.find_channel(True)
        except pg.error as exc:
            raise ValueError(str(exc)) from exc

    def submit(self, pcm):
        if pcm and self.channel.get_queue() is None:
            self.channel.queue(pygame().mixer.Sound(buffer=pcm))


class Gamepad:
    def __init__(self):
        pg = pygame()
        try:
            pg.display.init()
            pg.joystick.init()
            if not pg.joystick.get_count():
                raise ValueError("Nessun gamepad collegato")
            self.device = pg.joystick.Joystick(0)
        except pg.error as exc:
            raise ValueError(str(exc)) from exc

    def sample(self, deadzone, a, b):
        pg = pygame()
        try:
            pg.event.pump()
            pad = self.device
            x, y = (pad.get_axis(i) if pad.get_numaxes() > i else 0 for i in (0, 1))
            hx, hy = pad.get_hat(0) if pad.get_numhats() else (0, 0)
            return dict(
                left=x < -deadzone or hx < 0,
                right=x > deadzone or hx > 0,
                up=y < -deadzone or hy > 0,
                down=y > deadzone or hy < 0,
                fire=a < pad.get_numbuttons() and pad.get_button(a),
                second=b < pad.get_numbuttons() and pad.get_button(b),
            )
        except pg.error as exc:
            raise ValueError(str(exc)) from exc


def image(rgb):
    try:
        from PIL import Image
    except ImportError as exc:
        raise ValueError("Installa Pillow per CRT e acquisizione") from exc
    return Image.frombytes("RGB", (640, 200), rgb).resize(
        (640, 400), Image.Resampling.NEAREST
    )


@lru_cache(maxsize=3)
def mesh(curve):
    def warp(x, y):
        dx, dy = (x - 320) / 320, (y - 200) / 200
        return (
            320 + 320 * dx * (1 + curve * dy * dy),
            200 + 200 * dy * (1 + curve * dx * dx),
        )

    return [
        (
            (x, y, x + 20, y + 20),
            warp(x, y) + warp(x, y + 20) + warp(x + 20, y + 20) + warp(x + 20, y),
        )
        for y in range(0, 400, 20)
        for x in range(0, 640, 20)
    ]


@lru_cache(maxsize=4)
def pattern(lines, mask):
    from PIL import Image

    tile = bytes(
        int((255 - lines * (y % 2)) * (1 - mask if x % 3 != c else 1))
        for y in range(2)
        for x in range(640)
        for c in range(3)
    )
    return Image.frombytes("RGB", (640, 400), tile * 200)


def crt(rgb, lines, curve, glow, mask):
    frame = image(rgb)
    from PIL import Image, ImageChops, ImageFilter

    if glow:
        frame = Image.blend(
            frame,
            ImageChops.screen(frame, frame.filter(ImageFilter.GaussianBlur(2))),
            glow,
        )
    frame = ImageChops.multiply(frame, pattern(lines, mask))
    if curve:
        frame = frame.transform(
            frame.size, Image.Transform.MESH, mesh(curve), Image.Resampling.BILINEAR
        )
    return frame.tobytes()


class Recording:
    def __init__(self, path):
        self.path = path
        self.frames = []
        self.container = None
        self.count = 0
        self.samples = 0
        image(bytes(384000))
        if str(path).lower().endswith(".webm"):
            try:
                import av
            except ImportError as exc:
                raise ValueError("Installa av per registrare WebM") from exc
            self.container = av.open(path, "w", format="webm")
            self.video = self.container.add_stream("libvpx", rate=50)
            self.video.width, self.video.height = 640, 400
            self.video.pix_fmt = "yuv420p"
            self.audio = self.container.add_stream("libopus", rate=48000)
            self.audio.layout = "mono"

    def add(self, rgb, pcm):
        if self.container:
            import av
            from fractions import Fraction

            frame = av.VideoFrame.from_image(image(rgb))
            frame.pts = self.count
            for packet in self.video.encode(frame):
                self.container.mux(packet)
            if pcm:
                audio = av.AudioFrame(
                    format="s16", layout="mono", samples=len(pcm) // 2
                )
                audio.planes[0].update(pcm)
                audio.sample_rate = 48000
                audio.time_base = Fraction(1, 48000)
                audio.pts = self.samples
                self.samples += audio.samples
                for packet in self.audio.encode(audio):
                    self.container.mux(packet)
        elif self.count % 5 == 0:
            self.frames.append(image(rgb).quantize(colors=64))
        self.count += 1
        return self.count >= (6000 if self.container else 1000)

    def finish(self):
        if self.container:
            try:
                for stream in (self.video, self.audio):
                    for packet in stream.encode():
                        self.container.mux(packet)
            finally:
                self.container.close()
        elif self.frames:
            self.frames[0].save(
                self.path,
                format="GIF",
                save_all=True,
                append_images=self.frames[1:],
                duration=100,
                loop=0,
            )
