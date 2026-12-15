"""Flo-EMU: emulazione PC128 per Python."""

from pathlib import Path
from hashlib import sha256
from threading import RLock
from functools import wraps
from . import demo, tape
from .bus import Bus
from .cpu import Cpu6809

__version__ = "0.2.0"
ROM_SHA256 = "73bd613fe171d6486a1a0ae50d526a643c0201a904081d215cd4646876a0e038"


class EmulatorError(RuntimeError):
    """Errore del motore di emulazione."""


def _integer(value, maximum):
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError(f"Atteso un intero tra 0 e {maximum}")
    return value


def _image(source, limit):
    if isinstance(source, (bytes, bytearray)):
        data = bytes(source)
    else:
        with Path(source).open("rb") as stream:
            data = stream.read(limit + 1)
    if not 0 < len(data) <= limit:
        raise ValueError(f"Immagine vuota o superiore a {limit} byte")
    return data


def _active(method):
    @wraps(method)
    def call(self, *args, **kwargs):
        with self._lock:
            if self._closed:
                raise EmulatorError("Motore chiuso")
            try:
                return method(self, *args, **kwargs)
            except EmulatorError:
                raise
            except RuntimeError as exc:
                raise EmulatorError(str(exc)) from exc

    return call


class PC128:
    """Macchina indipendente con tempo controllato dallo script."""

    def __init__(self, rom=None):
        self._lock = RLock()
        self._closed = False
        self._rom = None if rom is None else _image(rom, 65536)
        if self._rom and sha256(self._rom).hexdigest() != ROM_SHA256:
            raise EmulatorError("ROM PC128 non riconosciuta")
        self._bus, self._cpu = self._create()

    def _create(self, direct=False):
        bus = Bus(self._rom)
        cpu = Cpu6809(bus)
        if not self._rom and not direct:
            demo.setup(bus, cpu)
        return bus, cpu

    def close(self):
        with self._lock:
            self._closed = True
            self._bus = self._cpu = None

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    @_active
    def registers(self):
        cpu = self._cpu
        result = {
            name: getattr(cpu, name)
            for name in ("a", "b", "d", "x", "y", "u", "s", "dp", "pc", "cc", "state")
        }
        result.update(cycles=self._bus.cycles, frames=self._bus.frames)
        return result

    @_active
    def step(self, count=1):
        for _ in range(_integer(count, 10_000_000)):
            self._cpu.step()
        return self.registers()

    @_active
    def run_frames(self, count=1):
        target = self._bus.frames + _integer(count, 10_000)
        while self._bus.frames < target:
            self._cpu.step()
        return self.registers()

    @_active
    def run_until(self, address, max_steps=100_000):
        _integer(address, 65535)
        for _ in range(_integer(max_steps, 10_000_000)):
            if self._cpu.pc == address:
                break
            self._cpu.step()
        if self._cpu.pc != address:
            raise EmulatorError("Limite di passi raggiunto")
        return self.registers()

    @_active
    def peek(self, address):
        return self._bus.peek(_integer(address, 65535))

    @_active
    def memory(self, address, length):
        _integer(address, 65535)
        end = address + _integer(length, 65536 - address)
        return bytes(self._bus.peek(i) for i in range(address, end))

    @_active
    def read(self, address):
        return self._bus.read(_integer(address, 65535))

    @_active
    def write(self, address, value):
        self._bus.write(_integer(address, 65535), _integer(value, 255))

    @_active
    def load_program(self, source, address=0x3000):
        if _integer(address, 0x9FFF) < 0x2000:
            raise ValueError("Indirizzo fuori RAM utente")
        for index, value in enumerate(_image(source, 0xA000 - address)):
            self._bus.write(address + index, value)
        self._cpu.pc = address
        self._cpu.wait = "running"
        return self.registers()

    @_active
    def key(self, row, column, pressed=True):
        _integer(row, 8)
        mask = 1 << _integer(column, 7)
        if type(pressed) is not bool:
            raise TypeError("pressed deve essere un booleano")
        if row == 8 and column >= 5:
            return
        if pressed:
            self._bus.keys[row] |= mask
        else:
            self._bus.keys[row] &= ~mask

    @_active
    def load_k7(self, source, *, direct=False):
        if type(direct) is not bool:
            raise TypeError("direct deve essere un booleano")
        data = _image(source, 1_000_000)
        try:
            parts = tape.blocks(data)
            if direct:
                chunks, entry = tape.binary(parts)
            wave = tape.pulses(parts, bool(self._rom))
        except ValueError as exc:
            raise EmulatorError(str(exc)) from exc
        if direct:
            bus, cpu = self._create(direct=True)
            if self._rom:
                # Seleziona BASIC 1.0 nel menu del firmware con il tasto 2.
                while bus.frames < 165:
                    bus.keys[7] = 16 if 83 <= bus.frames < 89 else 0
                    frame = bus.frames
                    while bus.frames == frame:
                        cpu.step()
                cpu.dp = 32
                cpu.cc = 80
            cpu.s = 0x5FFF
            for address, block in chunks:
                for index, value in enumerate(block):
                    bus.write(address + index, value)
            cpu.pc = entry
            bus.frames = 0
            self._bus, self._cpu = bus, cpu
        self._bus.wave = wave
        return self.rewind()

    @_active
    def play(self):
        if not self._bus.wave:
            raise EmulatorError("Nessuna cassetta inserita")
        self._bus.playing = True
        return self.registers()

    @_active
    def stop(self):
        if not self._bus.wave:
            raise EmulatorError("Nessuna cassetta inserita")
        self._bus.playing = False
        return self.registers()

    @_active
    def rewind(self):
        self.stop()
        self._bus.position = 0
        return self.registers()

    @_active
    def reset(self):
        wave = self._bus.wave
        self._bus, self._cpu = self._create()
        self._bus.wave = wave
        return self.registers()
