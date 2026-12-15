"""Lettura di cassette MO e segmenti BIN."""

from struct import unpack_from


def blocks(data):
    offset = 0
    result = []
    extended = False
    while offset < len(data):
        if data.startswith(b"DCMO", offset):
            offset += 6 if data.startswith(b"DCMOT", offset) else 5
        if data[offset : offset + 1] == b"\xdc":
            offset += 1
        while offset < len(data) and data[offset] == 1:
            offset += 1
        if offset == len(data):
            break
        if offset + 4 > len(data) or data[offset : offset + 2] != b"<Z":
            raise ValueError("Blocco MO non valido")
        kind, size = data[offset + 2 : offset + 4]
        if not result:
            extended = kind == 0 and size == 15
        end = offset + 4 + (size or 256) - int(not extended)
        if (
            kind not in (0, 1, 255)
            or end > len(data)
            or end < offset + 5
            or len(result) >= 4096
        ):
            raise ValueError("Lunghezza o tipo di blocco K7 errati")
        block = data[offset:end]
        if sum(block[4:]) & 255:
            raise ValueError("Checksum K7 errato")
        result.append(block)
        offset = end
    if not result:
        raise ValueError("Nessun blocco MO")
    return result


def binary(parts):
    if parts[0][2] != 0 or parts[0][15:16] != b"\x02" or parts[-1][2] != 255:
        raise ValueError("Avvio diretto disponibile per BIN MO")
    payload = bytearray()
    for block in parts:
        if block[2] == 255:
            break
        if block[2] == 1:
            payload.extend(block[4:-1])
    chunks = []
    pos = 0
    while pos + 5 <= len(payload):
        kind, size, address = unpack_from(">BHH", payload, pos)
        pos += 5
        if (
            kind == 255
            and not size
            and any(a <= address < a + len(b) for a, b in chunks)
        ):
            return chunks, address
        if (
            kind
            or not size
            or pos + size > len(payload)
            or address < 8192
            or address + size > 40960
        ):
            break
        chunks.append((address, payload[pos : pos + size]))
        pos += size
    raise ValueError("Segmenti BIN non eseguibili nella RAM utente")


def pulses(parts, fast):
    sync = b"\x01" * (16 if fast else 10)
    wave = bytearray()
    level = 0
    for block in parts:
        gap = 300 if block[2] == 1 else 1200
        wave.extend(bytes((level, level, 1 - level, 1 - level)) * (gap // 2))
        for value in sync + block:
            for shift in range(7, -1, -1):
                wave.append(level)
                level ^= (value >> shift) & 1
                wave.append(level)
                level ^= 1
        if fast and block[2] != 1:
            wave.extend(bytes((level, level, 1 - level, 1 - level)) * 900)
        if len(wave) > 16_000_000:
            raise ValueError("Durata nastro eccessiva")
    return wave


class Recorder:
    """Decodifica fronti FM del segnale MO."""

    def __init__(self, fast=False):
        self.period = 416.5 if fast else 833
        self.last = 0
        self.level = 0
        self.shift = self.bits = 0
        self.half = False
        self.data = bytearray()
        self.block = bytearray()

    def sample(self, cycles, level):
        if level != self.level:
            self.edge((cycles - self.last) / self.period)
            self.level = level
            self.last = cycles

    def complete(self):
        if (
            self.bits == 7
            and len(self.block) >= 4
            and len(self.block) == 2 + (self.block[3] or 256)
        ):
            last = (-sum(self.block[4:])) & 255
            if self.shift & 127 == last >> 1 and self.half == bool(last & 1):
                self.edge(0.5 if self.half else 1)

    def edge(self, interval):
        if interval < 0.25:
            return
        if interval > 1.34:
            self.complete()
            self.half = False
            self.bits = self.shift = 0
            self.block.clear()
            return
        short = interval < 0.73
        if short and not self.half:
            self.half = True
            return
        self.half = False
        self.shift = ((self.shift << 1) | short) & 65535
        if not self.block:
            if self.shift == 0x3C5A:
                self.block.extend(b"<Z")
                self.bits = 0
            return
        self.bits += 1
        if self.bits < 8:
            return
        self.bits = 0
        self.block.append(self.shift & 255)
        if len(self.block) == 3 and self.block[2] not in (0, 1, 255):
            self.block.clear()
        if len(self.block) >= 4 and len(self.block) == 3 + (self.block[3] or 256):
            if sum(self.block[4:]) & 255:
                raise RuntimeError("Blocco audio danneggiato")
            self.data.extend(b"\x01" * 10 + self.block)
            self.block.clear()
            if len(self.data) > 1000000:
                raise RuntimeError("Registrazione oltre 1 MB")

    def finish(self):
        self.complete()
        if not self.data or self.block:
            raise RuntimeError("Nastro incompleto o segnale assente")
        return bytes(self.data)


def from_wav(data):
    import io, wave

    try:
        with wave.open(io.BytesIO(data), "rb") as wav:
            size, rate, channels = (
                wav.getsampwidth(),
                wav.getframerate(),
                wav.getnchannels(),
            )
            if (
                size not in (1, 2)
                or channels not in (1, 2)
                or not 11025 <= rate <= 192000
            ):
                raise ValueError("Atteso WAV PCM mono/stereo 8 o 16 bit")
            raw = wav.readframes(wav.getnframes())
    except (EOFError, wave.Error) as exc:
        raise ValueError("WAV non valido") from exc
    for fast in (False, True):
        reader = Recorder(fast)
        offset = envelope = last = 0
        high = False
        period = reader.period * rate / 1000000
        try:
            for i, pos in enumerate(range(0, len(raw) - size + 1, size * channels)):
                sample = (
                    (raw[pos] - 128) / 128
                    if size == 1
                    else unpack_from("<h", raw, pos)[0] / 32768
                )
                offset += (sample - offset) * 35 / rate
                signal = sample - offset
                envelope = max(abs(signal), envelope * (1 - 20 / rate))
                threshold = max(0.025, envelope * 0.32)
                if (
                    signal < -threshold if high else signal > threshold
                ) and i - last >= 0.25 * period:
                    reader.edge((i - last) / period)
                    high = not high
                    last = i
            return reader.finish()
        except RuntimeError:
            if fast:
                raise
