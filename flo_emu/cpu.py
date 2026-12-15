"""Motorola 6809E. Gli accessi al bus determinano i cicli di ogni istruzione."""

from types import SimpleNamespace

E, F, H, I, N, Z, V, C = (128, 64, 32, 16, 8, 4, 2, 1)
NZV = N | Z | V
NZVC = NZV | C
vectors = SimpleNamespace(
    swi3=65522, swi2=65524, firq=65526, irq=65528, swi=65530, nmi=65532, reset=65534
)


def signed8(n):
    return (n ^ 128) - 128


def nz8(n):
    return (N if n & 128 else 0) | (0 if n & 255 else Z)


def nz16(n):
    return (N if n & 32768 else 0) | (0 if n & 65535 else Z)


# Opcode documentati sulla pagina base, una riga per nibble alto.
baseCycles = bytes.fromhex(
    "06 00 00 06 06 00 06 06 06 06 06 00 06 06 03 06"
    "00 00 02 04 00 00 05 09 00 02 03 00 03 02 08 06"
    "03 03 03 03 03 03 03 03 03 03 03 03 03 03 03 03"
    "04 04 04 04 05 05 05 05 00 05 03 06 14 0b 00 13"
    "02 00 00 02 02 00 02 02 02 02 02 00 02 02 00 02"
    "02 00 00 02 02 00 02 02 02 02 02 00 02 02 00 02"
    "06 00 00 06 06 00 06 06 06 06 06 00 06 06 03 06"
    "07 00 00 07 07 00 07 07 07 07 07 00 07 07 04 07"
    "02 02 02 04 02 02 02 00 02 02 02 02 04 07 03 00"
    "04 04 04 06 04 04 04 04 04 04 04 04 06 07 05 05"
    "04 04 04 06 04 04 04 04 04 04 04 04 06 07 05 05"
    "05 05 05 07 05 05 05 05 05 05 05 05 07 08 06 06"
    "02 02 02 04 02 02 02 00 02 02 02 02 03 00 03 00"
    "04 04 04 06 04 04 04 04 04 04 04 04 05 05 05 05"
    "04 04 04 06 04 04 04 04 04 04 04 04 05 05 05 05"
    "05 05 05 07 05 05 05 05 05 05 05 05 06 06 06 06"
)
page10Cycles = bytearray(256)
page11Cycles = bytearray(256)
page10Cycles[33:48] = bytes([5]) * 15
page10Cycles[63] = page11Cycles[63] = 20
for mode in (0, 16, 32, 48):
    for table in (page10Cycles, page11Cycles):
        table[131 + mode] = table[140 + mode] = 1
    for op in (142, 206):
        page10Cycles[op + mode] = 1
        if mode:
            page10Cycles[op + mode + 1] = 1


class Cpu6809:

    def __init__(self, bus):
        self.bus = bus
        self.irq = self.firq = False
        self.strictIllegal = "hardware"
        self.reset()

    @property
    def d(self):
        return self.a << 8 | self.b

    @d.setter
    def d(self, value):
        self.a = value >> 8 & 255
        self.b = value & 255

    @property
    def state(self):
        return self.wait

    @property
    def nmiEnabled(self):
        return self.armed

    def setNmi(self, asserted):
        if (asserted and (not self.nmiLine)) and self.armed:
            self.pendingNmi = True
        self.nmiLine = asserted

    def reset(self):
        self.a = self.b = self.x = self.y = self.s = self.u = self.dp = 0
        self.cc = I | F
        self.nmiLine = self.pendingNmi = self.armed = False
        self.wait = "running"
        before = self.bus.cycles
        self.dead(3)
        self.vector(vectors.reset)
        return self.bus.cycles - before

    def fetch(self):
        n = self.bus.read(self.pc)
        self.pc = self.pc + 1 & 65535
        return n

    def word(self):
        return self.fetch() << 8 | self.fetch()

    def read16(self, a):
        return self.bus.read(a) << 8 | self.bus.read(a + 1 & 65535)

    def write16(self, a, value):
        self.bus.write(a, value >> 8)
        self.bus.write(a + 1 & 65535, value & 255)

    def dead(self, count=1):
        for _ in range(count):
            self.bus.read(65535)

    def prefetch(self):
        self.bus.read(self.pc)

    def vector(self, a):
        self.dead()
        self.pc = self.read16(a)
        self.dead()

    def interrupt(self, vector):
        if vector == vectors.nmi:
            self.pendingNmi = False
        if self.wait != "cwai":
            self.prefetch()
            self.prefetch()
            self.dead()
            fast = vector == vectors.firq
            self.cc = self.cc & ~E if fast else self.cc | E
            self.pushMask(129 if fast else 255, False)
        self.wait = "running"
        self.cc |= I if vector == vectors.irq else I | F
        self.vector(vector)

    def software(self, vector, entire):
        self.prefetch()
        self.dead()
        if entire:
            self.cc |= E
        self.pushMask(255, False)
        if vector == vectors.swi:
            self.cc |= F | I
        self.vector(vector)

    def step(self):
        if self.pc == 0xA004 and self.bus.disk and self.wait == "running":
            self.bus.disk.service(self.bus, self)
        before = self.bus.cycles
        irq = self.irq or self.bus.irq
        firq = self.firq or self.bus.firq
        vector = (
            vectors.nmi
            if self.pendingNmi
            else (
                vectors.firq
                if firq and (not self.cc & F)
                else vectors.irq if irq and (not self.cc & I) else 0
            )
        )
        if vector:
            self.interrupt(vector)
        elif self.wait != "running":
            if self.wait == "sync" and (irq or firq):
                self.wait = "running"
            self.bus.idle()
        else:
            self.start = self.pc
            first = self.fetch()
            page = first if first == 16 or first == 17 else 0
            op = self.fetch() if page else first
            self.code = page << 8 | op
            table = (
                baseCycles
                if page == 0
                else page10Cycles if page == 16 else page11Cycles
            )
            if table[op]:
                self.execute(page, op)
            elif self.strictIllegal == "hardware":
                self.undocumented(page, op)
            else:
                self.invalid()
        return self.bus.cycles - before

    def invalid(self, post=-1):
        if self.strictIllegal != "nop":
            raise RuntimeError(
                f"Opcode {self.code:04X} a {self.start:04X}, postbyte {post}"
            )
        self.dead()
        return -1

    def execute(self, page, op):
        if op >= 128:
            if not page and op == 141:
                self.relativeCall(False)
            else:
                self.operand(page, op)
            return
        if op < 16 or op >= 64:
            self.unary(op)
            return
        if op >= 32 and op <= 47:
            self.branch(op, page != 0)
            return
        if op >= 48 and op <= 51:
            ea = self.indexed()
            if ea < 0:
                return
            if op <= 49:
                self.cc = self.cc & ~Z | (Z if ea == 0 else 0)
                if op == 48:
                    self.x = ea
                else:
                    self.y = ea
            elif op == 50:
                self.s = ea
                self.armed = True
            else:
                self.u = ea
            self.dead()
            return
        if op >= 52 and op <= 55:
            mask = self.fetch()
            useU = not not op & 2
            self.dead(2)
            if op & 1:
                self.pullMask(mask, useU)
            else:
                self.bus.read(self.u if useU else self.s)
                self.pushMask(mask, useU)
            return
        match op:
            case 18:
                self.prefetch()
            case 19:
                self.prefetch()
                self.dead(2)
                self.wait = "sync"
            case 22:
                self.branch(32, True)
            case 23:
                self.relativeCall(True)
            case 25:
                self.daa()
                self.prefetch()
            case 26:
                self.cc |= self.fetch()
                self.prefetch()
            case 28:
                self.cc &= self.fetch()
                self.prefetch()
            case 29:
                self.d = signed8(self.b)
                self.cc = self.cc & ~(N | Z) | nz16(self.d)
                self.prefetch()
            case 30 | 31:
                self.transfer(op == 30)
            case 57:
                self.prefetch()
                self.pullMask(128, False)
            case 58:
                self.x = self.x + self.b & 65535
                self.prefetch()
                self.dead()
            case 59:
                self.prefetch()
                self.cc = self.pull(False)
                self.pullMask(254 if self.cc & E else 128, False)
            case 60:
                self.cc = self.cc & self.fetch() | E
                self.prefetch()
                self.dead()
                self.pushMask(255, False)
                self.wait = "cwai"
            case 61:
                self.d = self.a * self.b
                self.cc = (
                    self.cc & ~(Z | C)
                    | (Z if self.d == 0 else 0)
                    | (C if self.b & 128 else 0)
                )
                self.prefetch()
                self.dead(9)
            case 63:
                self.software(
                    (
                        vectors.swi
                        if not page
                        else vectors.swi2 if page == 16 else vectors.swi3
                    ),
                    True,
                )
            case _:
                self.invalid()

    def branch(self, op, long):
        delta = self.word() if long else signed8(self.fetch())
        different = (not not self.cc & N) != (not not self.cc & V)
        match op >> 1 & 7:
            case 0:
                take = True
            case 1:
                take = not self.cc & (C | Z)
            case 2:
                take = not self.cc & C
            case 3:
                take = not self.cc & Z
            case 4:
                take = not self.cc & V
            case 5:
                take = not self.cc & N
            case 6:
                take = not different
            case _:
                take = not different and (not self.cc & Z)
        self.dead()
        if take != (not not op & 1):
            self.pc = self.pc + delta & 65535
            if long:
                self.dead()

    def relativeCall(self, long):
        offset = self.word() if long else signed8(self.fetch())
        self.dead(4 if long else 3)
        self.pushWord(self.pc, False)
        self.pc = self.pc + offset & 65535

    def push(self, byte, useU):
        if useU:
            self.u = self.u - 1 & 65535
        else:
            self.s = self.s - 1 & 65535
        self.bus.write(self.u if useU else self.s, byte & 255)

    def pushWord(self, value, useU):
        self.push(value, useU)
        self.push(value >> 8, useU)

    def pull(self, useU):
        v = self.bus.read(self.u if useU else self.s)
        if useU:
            self.u = self.u + 1 & 65535
        else:
            self.s = self.s + 1 & 65535
        return v

    def pullWord(self, useU):
        return self.pull(useU) << 8 | self.pull(useU)

    def pushMask(self, mask, useU):
        if mask & 128:
            self.pushWord(self.pc, useU)
        if mask & 64:
            self.pushWord(self.s if useU else self.u, useU)
        if mask & 32:
            self.pushWord(self.y, useU)
        if mask & 16:
            self.pushWord(self.x, useU)
        if mask & 8:
            self.push(self.dp, useU)
        if mask & 4:
            self.push(self.b, useU)
        if mask & 2:
            self.push(self.a, useU)
        if mask & 1:
            self.push(self.cc, useU)

    def pullMask(self, mask, useU):
        if mask & 1:
            self.cc = self.pull(useU)
        if mask & 2:
            self.a = self.pull(useU)
        if mask & 4:
            self.b = self.pull(useU)
        if mask & 8:
            self.dp = self.pull(useU)
        if mask & 16:
            self.x = self.pullWord(useU)
        if mask & 32:
            self.y = self.pullWord(useU)
        if mask & 64:
            if useU:
                self.s = self.pullWord(True)
            else:
                self.u = self.pullWord(False)
        if mask & 128:
            self.pc = self.pullWord(useU)
        self.bus.read(self.u if useU else self.s)

    def getReg(self, id):
        match id:
            case 0:
                return self.d
            case 1:
                return self.x
            case 2:
                return self.y
            case 3:
                return self.u
            case 4:
                return self.s
            case 5:
                return self.pc
            case 8:
                return 65280 | self.a
            case 9:
                return 65280 | self.b
            case 10:
                return 65280 | self.cc
            case 11:
                return 65280 | self.dp
            case _:
                return 65535

    def setReg(self, id, value):
        value &= 65535
        match id:
            case 0:
                self.d = value
            case 1:
                self.x = value
            case 2:
                self.y = value
            case 3:
                self.u = value
            case 4:
                self.s = value
            case 5:
                self.pc = value
            case 8:
                self.a = value & 255
            case 9:
                self.b = value & 255
            case 10:
                self.cc = value & 255
            case 11:
                self.dp = value & 255

    def transfer(self, exchange):
        post = self.fetch()
        src = post >> 4
        dst = post & 15
        if self.strictIllegal != "hardware" and (
            ((((src ^ dst) & 8 or src > 11) or dst > 11) or src & 6 == 6)
            or dst & 6 == 6
        ):
            self.invalid(post)
            return
        a = self.getReg(src)
        b = self.getReg(dst)
        self.setReg(dst, a)
        if exchange:
            self.setReg(src, b)
        elif dst == 4:
            self.armed = True
        self.dead(6 if exchange else 4)

    def indexed(self):
        p = self.fetch()
        id = 1 + (p >> 5 & 3)
        base = self.getReg(id)
        if p < 128:
            offset = (p & 31) - ((p & 16) << 1)
            self.prefetch()
            self.dead()
            return base + offset & 65535
        mode = p & 15
        address = base
        match mode:
            case 0 | 1 | 2 | 3:
                amount = 1 + (mode & 1)
                if mode & 2:
                    address -= amount
                self.setReg(id, address if mode & 2 else base + amount)
                self.prefetch()
                self.dead(1 + amount)
            case 4:
                self.prefetch()
            case 5 | 6:
                address += signed8(self.b if mode == 5 else self.a)
                self.prefetch()
                self.dead()
            case 8:
                address += signed8(self.fetch())
                self.prefetch()
            case 9:
                address += self.word()
                self.dead(3)
            case 11:
                address += self.d
                self.prefetch()
                self.bus.read(self.pc + 1 & 65535)
                self.dead(3)
            case 12 | 13:
                offset = signed8(self.fetch()) if mode == 12 else self.word()
                address = self.pc + offset
                self.dead(1 if mode == 12 else 4)
            case 15:
                address = self.word()
                self.dead()
            case _:
                address = 0
        address &= 65535
        if p & 16:
            address = self.read16(address)
            self.dead()
        return address

    def address(self, mode):
        if mode == 2:
            return self.indexed()
        ea = self.dp << 8 | self.fetch() if mode == 1 else self.word()
        self.dead()
        return ea

    def daa(self):
        low = self.a & 15 > 9 or self.cc & H
        high = self.a > 153 or self.cc & C
        corrected = self.a + (6 if low else 0) + (96 if high else 0)
        self.a = corrected & 255
        self.cc = self.cc & ~NZV | nz8(self.a) | (C if corrected > 255 else 0)

    def arithmetic8(self, left, right, borrow, sub):
        sum = left - right - borrow if sub else left + right + borrow
        result = sum & 255
        overflow = (left ^ right if sub else ~(left ^ right)) & (left ^ result) & 128
        half = H if not sub and (left ^ right ^ result) & 16 else 0
        self.cc = (
            self.cc & ~(NZVC if sub else NZVC | H)
            | nz8(result)
            | (C if sum & 256 else 0)
            | (V if overflow else 0)
            | half
        )
        return result

    def arithmetic16(self, left, right, sub):
        sum = left - right if sub else left + right
        overflow = (left ^ right if sub else ~(left ^ right)) & (left ^ sum) & 32768
        self.cc = (
            self.cc & ~NZVC
            | nz16(sum)
            | (C if sum & 65536 else 0)
            | (V if overflow else 0)
        )
        self.prefetch()
        return sum & 65535

    def operand(self, page, op):
        mode = op >> 4 & 3
        low = op & 15
        groupB = not not op & 64
        ea = self.address(mode) if mode else 0
        if ea < 0:
            return
        if low == 13 and (not groupB):
            self.prefetch()
            self.dead()
            self.pushWord(self.pc, False)
            self.pc = ea
            return
        if low == 3 or low >= 12:
            if low == 3 or (low == 12 and (not groupB)):
                reg = (
                    (self.u if page == 17 else self.d)
                    if low == 3
                    else self.s if page == 17 else self.y if page == 16 else self.x
                )
                data = self.read16(ea) if mode else self.word()
                result = self.arithmetic16(reg, data, not groupB)
                if not page and low == 3:
                    self.d = result
            else:
                id = 0 if low < 14 else (3 if groupB else 1) + (1 if page == 16 else 0)
                if low & 1:
                    data = self.getReg(id)
                    self.write16(ea, data)
                else:
                    data = self.read16(ea) if mode else self.word()
                    self.setReg(id, data)
                    if id == 4:
                        self.armed = True
                self.cc = self.cc & ~NZV | nz16(data)
            return
        acc = self.b if groupB else self.a
        if low == 7:
            self.cc = self.cc & ~NZV | nz8(acc)
            self.bus.write(ea, acc)
            return
        byte = self.bus.read(ea) if mode else self.fetch()
        if (low <= 2 or low == 9) or low == 11:
            result = self.arithmetic8(
                acc, byte, self.cc & C if low == 2 or low == 9 else 0, low <= 2
            )
            if low == 1:
                return
        else:
            result = (
                byte
                if low == 6
                else acc ^ byte if low == 8 else acc | byte if low == 10 else acc & byte
            )
            self.cc = self.cc & ~NZV | nz8(result)
            if low == 5:
                return
        if groupB:
            self.b = result
        else:
            self.a = result

    def unary(self, op):
        form = op >> 4
        register = form == 4 or form == 5
        ea = 0 if register else self.address(1 if form == 0 else form - 4)
        if ea < 0:
            return
        kind = op & 15
        if kind == 14 and (not register):
            self.pc = ea
            return
        value = (self.a if form == 4 else self.b) if register else self.bus.read(ea)
        if kind == 2:
            kind = 3 if self.cc & C else 0
        result = value
        preserve = self.cc & ~NZVC
        match kind:
            case 0 | 1:
                result = -value & 255
                preserve |= (C if value else 0) | (V if value == 128 else 0)
            case 3:
                result = value ^ 255
                preserve |= C
            case 4 | 5 | 6 | 7:
                result = value >> 1 | (
                    (self.cc & C) << 7 if kind == 6 else value & 128 if kind == 7 else 0
                )
                preserve |= self.cc & V | value & C
            case 8 | 9:
                result = value << 1 & 255 | (self.cc & C if kind == 9 else 0)
                preserve |= value >> 7 | (V if (value ^ result) & 128 else 0)
            case 10 | 11:
                result = value - 1 & 255
                preserve |= (int(value != 0) if kind == 11 else self.cc & C) | (
                    V if value == 128 else 0
                )
            case 12:
                result = value + 1 & 255
                preserve |= self.cc & C | (V if value == 127 else 0)
            case 13:
                self.cc = self.cc & ~NZV | nz8(value)
                self.dead(1 if register else 2)
                return
            case 14 | 15:
                result = 0
                if kind == 14:
                    preserve |= self.cc & C
        self.cc = preserve | nz8(result)
        self.prefetch()
        if not register:
            self.bus.write(ea, result)
        elif form == 4:
            self.a = result
        else:
            self.b = result

    def undocumented(self, page, op):
        if not page and (op < 16 or (op >= 64 and op <= 127)):
            self.unary(op)
        elif op == 62:
            self.software(
                (
                    vectors.reset
                    if not page
                    else vectors.swi2 if page == 16 else vectors.firq
                ),
                False,
            )
        elif page == 16 and op == 32:
            self.branch(op, True)
        elif not page and op == 24:
            v = self.bus.read(self.pc)
            self.cc = ((self.cc & v) << 1 | (self.cc & Z) >> 1) & 255
        elif not page and op == 27:
            self.prefetch()
        elif not page and op == 56:
            self.bus.idle()
            self.cc &= self.fetch()
            self.prefetch()
        elif op == 135 or op == 199:
            self.fetch()
            self.cc = self.cc & ~NZV | nz8(self.a if op == 135 else self.b)
        elif op == 143 or op == 207:
            id = (1 if op == 143 else 3) + (1 if page == 16 else 0)
            word = self.getReg(id)
            self.fetch()
            self.bus.write(self.pc, word & 255)
            self.pc = self.pc + 1 & 65535
            self.cc = self.cc & ~NZV | nz16(word)
        elif page and op & 207 == 195:
            self.operand(page, op)
        else:
            self.invalid()
