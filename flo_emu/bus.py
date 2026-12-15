"""PC128 address space, keyboard matrix and frame timing."""

from .output import Sound

FRAME = 312 * 64


class Port:
    def __init__(self):
        self.control = self.ddr = self.latch = self.pending = 0

    @property
    def pins(self):
        return self.ddr & self.latch

    def read(self, external, effects):
        if not self.control & 4:
            return self.ddr
        if effects:
            self.pending = 0
        return self.pins | (external & ~self.ddr)

    def write(self, value):
        if self.control & 4:
            self.latch = value
        else:
            self.ddr = value


class Bus:
    firq = False

    def __init__(self, firmware):
        self.firmware = firmware
        self.model = "pc128"
        self.recorder = None
        self.sound = Sound()
        self.demo_mode = 123
        self.cartridge = self.disk = None
        self.tape_data = b""
        self.direct_hash = ""
        self.ram = bytearray(128 * 1024)
        self.port_a, self.port_b, self.game_a, self.game_b = self.ports = [
            Port() for _ in range(4)
        ]
        self.keys = [0] * 9
        self.directions = self.buttons = 255
        self.cycles = self.frames = self.phase = 0
        self.palette = bytearray(32)
        self.index = self.sys1 = self.sys2 = self.cart = self.legacy = self.page = 0
        self.mode = self.pen = 0
        self.wave = b""
        self.playing = False
        self.position = self.signal = 0

    @property
    def irq(self):
        return self.port_b.pending and self.port_b.control & 1

    def idle(self):
        self.cycles += 1
        if self.sound.enabled:
            self.sound.tick(self)
        if self.recorder:
            self.recorder.sample(self.cycles, self.port_a.pins & 64)
        self.phase += 1
        if self.phase == FRAME:
            self.phase = 0
            self.frames += 1
            self.port_b.pending = 128
        if self.playing:
            pulse = self.position * (4 if self.firmware else 2) // 833
            self.position += 1
            self.playing = pulse < len(self.wave)
            self.signal = self.wave[pulse] if self.playing else 0
        else:
            self.signal = 0

    def ram_offset(self, address):
        if address < 0x2000:
            return address if self.port_a.pins & 1 else address + 8192
        if address < 0x6000:
            return 0x4000 + (address & 0x3FFF)
        page = self.page & 7 if self.sys1 & 16 else 0
        return page * 16384 + (address & 0x3FFF)

    @property
    def legacy_cart(self):
        return (
            not self.sys1 & 64
            and self.legacy & 4
            and self.cartridge
            and self.cartridge.banks == 4
        )

    def cart_offset(self, address, writing=False):
        if self.sys1 & 64:
            if not self.cart & 32 or writing and not self.cart & 64:
                return None
            bank = self.cart & 7
        else:
            if (
                self.legacy_cart
                or not self.legacy & 4
                or writing
                and not self.legacy & 8
            ):
                return None
            bank = 4 | (self.legacy & 3)
        return bank * 16384 + (address & 0x3FFF)

    def port_read(self, addr, effects):
        if addr in (0xC0, 0xC1, 0xC2, 0xC3, 0xCC, 0xCD, 0xCE, 0xCF):
            port = self.ports[(addr & 1) + (2 if addr >= 0xCC else 0)]
            if addr & 2:
                return port.control | port.pending
            external = self.directions if addr == 0xCC else self.buttons
            if addr == 0xC0:
                external = 0x7D | (self.signal << 7)
            elif addr == 0xC1:
                pins = port.pins
                row = (
                    (pins >> 1) & 7
                    if self.model == "mo5nr"
                    or (self.port_a.pins | ~self.port_a.ddr) & 8
                    else 8
                )
                external = 0 if self.keys[row] & (1 << ((pins >> 4) & 7)) else 128
            return port.read(external, effects)
        if addr == 0xDA:
            value = self.palette[self.index]
            if effects:
                self.index = (self.index + 1) & 31
            return value
        if addr == 0xDB:
            return self.index
        if addr in (0xDC, 0xDD):
            return 0
        if addr == 0xE7:
            tick = (self.phase - (47 * 64 + 7)) % FRAME
            active = tick < 199 * 64 + 40
            return (
                (128 if active else 0)
                | (64 if active and not self.pen else 0)
                | (32 if tick % 64 <= 40 else 0)
                | self.pen
            )
        if 0xE4 <= addr <= 0xE6:
            return (
                0
                if self.pen
                else (self.sys2 & 240, self.page & 31, self.cart)[addr - 0xE4]
            )
        return 255

    def port_write(self, addr, value):
        if addr in (0xC0, 0xC1, 0xC2, 0xC3, 0xCC, 0xCD, 0xCE, 0xCF):
            port = self.ports[(addr & 1) + (2 if addr >= 0xCC else 0)]
            if addr & 2:
                port.control = value & 63
            else:
                port.write(value)
        elif addr == 0xCB:
            self.legacy = value
        elif addr == 0xDA:
            self.palette[self.index] = value
            self.index = (self.index + 1) & 31
        elif addr == 0xDB:
            self.index = value & 31
        elif addr == 0xDC:
            self.mode = value & 127
        elif addr == 0xDD:
            self.sys2 = value
        elif addr == 0xE4:
            self.pen = value & 1
        elif addr == 0xE5 and self.sys1 & 16:
            self.page = value
        elif addr == 0xE6:
            self.cart = value
        elif addr == 0xE7:
            self.sys1 = value

    def peek(self, address, effects=False):
        if address < 0xA000:
            return self.ram[self.ram_offset(address)]
        if address < 0xB000:
            if self.disk and address < 0xA7C0:
                return self.disk.expansion[address - 0xA000]
            if 0xA7C0 <= address <= 0xA7FF:
                return self.port_read(address & 255, effects)
            return 255
        base = 0x4000 if (self.port_a.pins | ~self.port_a.ddr) & 32 else 0
        if address >= 0xF000:
            return self.firmware[base + address - 0xC000] if self.firmware else 255
        offset = self.cart_offset(address)
        if offset is not None:
            return self.ram[offset]
        if self.legacy_cart:
            return self.cartridge.read(address, effects, self.legacy & 3)
        if self.cartridge and not self.sys2 & 32:
            return self.cartridge.read(address, effects)
        if self.firmware and self.sys2 & 32:
            if self.sys2 & 16:
                return self.firmware[0x8000 + base + address - 0xB000]
            if address >= 0xC000:
                return self.firmware[base + address - 0xC000]
        return 255

    def read(self, address):
        result = self.peek(address & 65535, True)
        self.idle()
        return result

    def write(self, address, value):
        address &= 65535
        value &= 255
        if address < 0xA000:
            self.ram[self.ram_offset(address)] = value
        elif 0xA7C0 <= address <= 0xA7FF:
            self.port_write(address & 255, value)
        elif 0xB000 <= address < 0xF000:
            offset = self.cart_offset(address, True)
            if offset is not None:
                self.ram[offset] = value
            elif (
                self.cartridge
                and self.cartridge.kind == "cart"
                and not self.legacy_cart
                and not self.sys2 & 32
                and address <= 0xCFFF
            ):
                self.cartridge.bank = (address & 3) % self.cartridge.banks
        elif address >= 0xFFE0 and self.cartridge and self.cartridge.kind != "cart":
            self.cartridge.bank = address - 0xFFE0
        self.idle()
