"""PC128 cartridge mapping and CD90-640 disk services."""

from hashlib import sha256

CONTROLLER_HASH = "742cf0541e5caf683a8cc8609632b1fd1b2db58c55998b02f165c374447a3e2b"


class Cartridge:
    def __init__(self, data, kind):
        if kind == "cart":
            if not 33 <= len(data) <= 65536 or len(data) > 16384 and len(data) % 16384:
                raise ValueError("Dimensione della cartuccia non valida")
        elif kind not in ("flash", "cpu") or len(data) != 524288:
            raise ValueError("BigRom richiede 512 KiB e ordine flash o cpu")
        self.kind = kind
        self.digest = sha256(data).hexdigest()
        self.banks = (len(data) + 16383) // 16384
        self.data = data.ljust(self.banks * 16384, b"\xff")
        self.bank = 0

    def read(self, address, effects, legacy=None):
        bank = self.bank if legacy is None else legacy
        index = address & 16383 if self.kind == "flash" else address - 0xB000
        if (
            self.kind == "cart"
            and self.banks > 1
            and legacy is None
            and 0xBFFC <= address <= 0xBFFF
        ):
            index = 0x3FFC + (address & 3)
            if effects:
                self.bank = (address & 3) % self.banks
        return self.data[bank * 16384 + index]


def decode_sap(data):
    count, remainder = divmod(len(data) - 66, 262)
    if (
        remainder
        or count not in (640, 1280)
        or not data.startswith(b"\x01SYSTEME D'ARCHIVAGE PUKALL S.A.P.")
    ):
        raise ValueError("Formato SAP non valido o non supportato")
    result = bytearray(count * 256)
    seen = set()
    for pos in range(66, len(data), 262):
        header = data[pos : pos + 4]
        track, sector = header[2:]
        index = track * 16 + sector - 1
        if (
            header[:2] != bytes(2)
            or not 1 <= sector <= 16
            or index >= count
            or index in seen
        ):
            raise ValueError("Settore SAP protetto, duplicato o non valido")
        seen.add(index)
        block = bytes(b ^ 179 for b in data[pos + 4 : pos + 260])
        crc = 65535
        for byte in header + block:
            crc ^= byte
            for _ in range(8):
                crc = (crc >> 1) ^ (0x8408 if crc & 1 else 0)
        if crc != int.from_bytes(data[pos + 260 : pos + 262], "big"):
            raise ValueError("CRC SAP errato")
        result[index * 256 : (index + 1) * 256] = block
    return result


class Disk:
    def __init__(self, data, controller, writable):
        if sha256(controller).hexdigest() != CONTROLLER_HASH:
            raise ValueError("Controller cd90-640.rom non riconosciuto")
        if data.startswith(b"\x01SYSTEME D'ARCHIVAGE"):
            data = decode_sap(data)
        if len(data) not in (163840, 327680, 655360, 1310720):
            raise ValueError("Atteso FD da 160, 320, 640 o 1280 KiB oppure SAP")
        self.data = bytearray(data)
        self.side = min(len(data), 327680)
        self.expansion = controller[:4] + b"\x39" + controller[5:]
        self.writable = writable
        self.dirty = False

    def service(self, bus, cpu):
        # Parametri DKCO del monitor MO. Il controller torna al chiamante con RTS.
        command, drive, hi, lo, sector, _, _, msb, lsb = map(
            bus.peek, range(0x2048, 0x2051)
        )
        track = hi * 256 + lo
        pointer = msb * 256 + lsb
        offset = drive * self.side + track * 4096 + (sector - 1) * 256
        error = 0
        if drive * self.side >= len(self.data):
            error = 52
        elif command == 1:
            bus.write(0x204B, 0)
        elif track * 4096 >= self.side or not 1 <= sector <= 16:
            error = 8
        elif command == 2:
            for i in range(256):
                bus.write(pointer + i, self.data[offset + i])
        elif command == 8:
            if self.writable:
                for i in range(256):
                    self.data[offset + i] = bus.read(pointer + i)
                self.dirty = True
            else:
                error = 1
        elif command not in (4, 16):
            error = 8
        bus.write(0x204E, error)
        cpu.cc = (cpu.cc & 254) | int(bool(error))


def blank_disk():
    data = bytearray([229]) * 327680
    data[81920:86016] = b"\xff" * 4096
    data[82176] = 0
    data[82217:82219] = b"\xfe\xfe"
    data[82337:82432] = b"\xfe" * 95
    return bytes(data)


def diagnostic():
    code = bytearray.fromhex("10 ce 5f ff")

    def store(value, port):
        code.extend([134, value, 183, 167, port])

    store(4, 206)
    store(0, 219)
    for i in range(16):
        store(i * 16 + 15 - i, 218)
        store(i * 3 & 15, 218)
    for value, port in [(123, 220), (1, 192), (4, 194), (1, 192)]:
        store(value, port)
    code.extend(
        bytes.fromhex(
            "8e 00 00 4f a7 80 4c 8c 1f 40 26 f8 b6 a7 cc 84 0f b7 a7 dd 20 f6"
        )
    )
    bank = bytearray([255]) * 16384
    bank[12288 : 12288 + len(code)] = code
    bank[-2:] = b"\xf0\x00"
    return bytes(bank) * 4
