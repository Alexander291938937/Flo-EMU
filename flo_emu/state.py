"""Lettura e scrittura del formato PC128S di Flo-EMU Web."""

from hashlib import sha256, pbkdf2_hmac
from os import urandom
from struct import pack_into, unpack_from
from . import tape, video

SIZE = 1024 + 131072 + 704 * 220 * 8
MAX_SIZE = SIZE + 1001000
WAITS = ("running", "sync", "cwai")


def identity(bus):
    firmware = sha256(bus.firmware).hexdigest() if bus.firmware else "ram"
    name = firmware if bus.firmware else f"demo.{bus.demo_mode}"
    if bus.direct_hash:
        name = "bin." + firmware + "." + bus.direct_hash
    elif bus.cartridge:
        name += "." + bus.cartridge.kind + "." + bus.cartridge.digest
    name += "." + (sha256(bus.tape_data).hexdigest() if bus.tape_data else "")
    if bus.disk:
        if bus.disk.dirty:
            raise ValueError("Esporta e rimonta il disco modificato")
        name += "." + sha256(bus.disk.data).hexdigest()
    data = name.encode()
    if len(data) > 255:
        data = b"sha256:" + sha256(data).hexdigest().encode()
    return data


class Fields:
    def __init__(self, data, loading):
        self.data = data
        self.pos = 0
        self.loading = loading

    def number(self, value=0, limit=255, minimum=0):
        if self.loading:
            value = unpack_from("<d", self.data, self.pos)[0]
            if not minimum <= value <= limit or not value.is_integer():
                raise ValueError(f"Stato non valido alla posizione {self.pos}")
        else:
            pack_into("<d", self.data, self.pos, value)
        self.pos += 8
        return int(value)

    def transfer(self, obj, names, limit=255):
        for name in names.split():
            value = self.number(getattr(obj, name), limit)
            if self.loading:
                setattr(obj, name, value)

    def raw(self, buffer):
        end = self.pos + len(buffer)
        if self.loading:
            buffer[:] = self.data[self.pos : end]
        else:
            self.data[self.pos : end] = bytes(buffer)
        self.pos = end


def transfer(bus, cpu, data, loading):
    fields = Fields(data, loading)
    num = fields.number
    fields.transfer(cpu, "a b cc dp")
    fields.transfer(cpu, "x y s u pc", 65535)
    fields.transfer(cpu, "irq firq nmiLine pendingNmi armed", 1)
    cpu.wait = WAITS[num(WAITS.index(cpu.wait), 2)]
    fields.transfer(bus, "cycles", 2**53 - 1)
    fields.transfer(bus, "legacy")
    fields.transfer(bus, "directions buttons")
    num(0, 1)
    fields.transfer(bus, "signal", 1)
    for port in bus.ports:
        fields.transfer(port, "ddr latch pending")
        fields.transfer(port, "control", 63)
        num(0, 1)
        num(0, 1)
        num(1, 1)
    fields.transfer(bus, "sys1 sys2 page cart mode")
    num()
    fields.transfer(bus, "index", 31)
    fields.transfer(bus, "phase", 19967)
    num(0, 63999)
    fields.transfer(bus, "pen", 1)
    num(0, 1)
    fields.raw(bus.palette)
    for i in range(0, 32, 2):
        num(bus.palette[i] + 256 * (bus.palette[i + 1] & 15), 4095)
    fields.raw(bus.keys)
    if bus.cartridge:
        fields.transfer(bus.cartridge, "bank", bus.cartridge.banks - 1)
    fields.transfer(bus, "frames", 2**53 - 1)
    num(-1, 19967, -1)
    num(0, 319)
    num(0, 199)
    fields.transfer(bus, "position", len(bus.wave) * 833 // 2 + 2)
    fields.transfer(bus, "playing", 1)
    import math

    for attr in ("phase", "total", "low", "dc"):
        if loading:
            value = unpack_from("<d", data, fields.pos)[0]
            if not math.isfinite(value) or abs(value) > 3000000:
                raise ValueError("Stato audio non valido")
            setattr(bus.sound, attr, value)
        else:
            pack_into("<d", data, fields.pos, getattr(bus.sound, attr))
        fields.pos += 8
    # Il formato web riserva il resto dei 1024 byte iniziali anche al filtro audio.
    if loading:
        bus.ram[:] = data[1024 : 1024 + 131072]
    else:
        data[1024 : 1024 + 131072] = bus.ram
        if len(data) >= SIZE:
            data[1024 + 131072 :] = video.preview(bus) * 2


def crypt(data, password, encrypt):
    if not password:
        raise ValueError("Inserisci la password del file")
    try:
        from cryptography.hazmat.primitives.ciphers.aead import AESGCM
        from cryptography.exceptions import InvalidTag
    except ImportError as exc:
        raise ValueError("Per i file cifrati installa cryptography con pip") from exc
    header = b"PC128E\x01" + urandom(28) if encrypt else data[:35]
    if len(header) != 35 or header[6] != 1:
        raise ValueError("Intestazione cifrata non valida")
    cipher = AESGCM(pbkdf2_hmac("sha256", password.encode(), header[7:23], 600000, 32))
    if encrypt:
        return header + cipher.encrypt(header[23:], data, header)
    try:
        return cipher.decrypt(header[23:], data[35:], header)
    except InvalidTag as exc:
        raise ValueError("Password errata o file danneggiato") from exc


def encode(bus, cpu, password):
    key = identity(bus)
    data = bytearray(SIZE)
    transfer(bus, cpu, data, False)
    payload = b"PC128S\x01" + bytes([len(key)]) + key + data
    result = payload + sha256(payload).digest()
    if bus.tape_data:
        result = result[:6] + b"\x02" + result[7:] + bus.tape_data
    if password is None:
        return result
    if len(password) < 8:
        raise ValueError("Usa almeno 8 caratteri")
    return crypt(result, password, True)


def decode(bus, cpu, data, password):
    if data.startswith(b"PC128E"):
        data = crypt(data, password, False)
    if len(data) < 8 or data[:6] != b"PC128S" or data[6] not in (1, 2):
        raise ValueError("Formato .state non riconosciuto")
    start = 8 + data[7]
    end = start + SIZE
    payload = data[:6] + b"\x01" + data[7:end]
    if sha256(payload).digest() != data[end : end + 32]:
        raise ValueError("Checksum .state errato")
    packed = data[end + 32 :]
    if bool(packed) != (data[6] == 2) or len(packed) > 1000000:
        raise ValueError("Nastro dello stato non valido")
    if packed:
        bus.wave = tape.pulses(tape.blocks(packed), bool(bus.firmware))
        bus.tape_data = packed
    key = data[8:start]
    if key.startswith(b"bin.") and bus.tape_data:
        bus.direct_hash = sha256(bus.tape_data).hexdigest()
    if key.startswith(b"demo.") and not bus.firmware:
        mode = int(key.split(b".")[1])
        if mode not in (0, 33, 36, 37, 38, 42, 123):
            raise ValueError("Modo demo non valido")
        bus.demo_mode = mode
    if identity(bus) != key:
        raise ValueError("Scegli la stessa ROM, cartuccia e disco dello stato")
    transfer(bus, cpu, data[start:end], True)
