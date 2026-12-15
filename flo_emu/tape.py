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
