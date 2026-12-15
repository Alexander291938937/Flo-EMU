"""Flo-EMU: emulazione PC128 per Python."""

from pathlib import Path
from hashlib import sha256
from threading import RLock
from functools import wraps
from . import demo, tape, media, state, video
from .bus import Bus
from .profiles import PROFILES, CONTACTS
from .cpu import Cpu6809

__version__ = "0.3.0"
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

    def __init__(self, rom=None, *, model=None):
        self._lock = RLock()
        self._closed = False
        if isinstance(rom, (tuple, list)) and len(rom) == 2:
            chips = [_image(part, 32768) for part in rom]
            rom = b"".join(chips)
            if sha256(rom).hexdigest() not in {
                h for p in PROFILES.values() for h in p["hashes"]
            }:
                rom = b"".join(reversed(chips))
        self._rom = None if rom is None else _image(rom, 65536)
        if model is not None and model not in PROFILES:
            raise ValueError("Modello sconosciuto")
        self.model = model or "pc128"
        self.demo_mode = 123
        if self._rom and self._rom != media.diagnostic():
            digest = sha256(self._rom).hexdigest()
            found = next(
                (
                    key
                    for key, profile in PROFILES.items()
                    if digest in profile["hashes"]
                ),
                None,
            )
            if not found or model and found != model:
                raise EmulatorError("ROM non riconosciuta per il modello selezionato")
            self.model = found
        self._bus, self._cpu = self._create()

    def _create(self, direct=False):
        bus = Bus(self._rom)
        bus.model = self.model
        bus.demo_mode = self.demo_mode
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
        if row >= len(CONTACTS[self.model]) or not CONTACTS[self.model][row][column]:
            return
        if pressed:
            self._bus.keys[row] |= mask
        else:
            self._bus.keys[row] &= ~mask

    @_active
    def load_k7(self, source, *, direct=False):
        if self._bus.recorder:
            raise EmulatorError("Ferma la registrazione")
        if type(direct) is not bool:
            raise TypeError("direct deve essere un booleano")
        data = _image(source, 32_000_000)
        if data.startswith(b"RIFF"):
            data = tape.from_wav(data)
        if len(data) > 1000000:
            raise ValueError("Cassetta oltre 1 MB")
        try:
            parts = tape.blocks(data)
            if direct:
                chunks, entry = tape.binary(parts)
            wave = tape.pulses(parts, bool(self._rom))
        except ValueError as exc:
            raise EmulatorError(str(exc)) from exc
        if direct:
            self._ensure_clean()
            bus, cpu = self._create(direct=True)
            bus.direct_hash = sha256(data).hexdigest()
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
        self._bus.tape_data = data
        self._bus.wave = wave
        return self.rewind()

    @_active
    def play(self):
        if self._bus.recorder:
            raise EmulatorError("Ferma la registrazione")
        if not self._bus.wave:
            raise EmulatorError("Nessuna cassetta inserita")
        self._bus.playing = True
        return self.registers()

    @_active
    def stop(self):
        if not self._bus.wave and not self._bus.recorder:
            raise EmulatorError("Nessuna cassetta inserita")
        if self._bus.recorder:
            recorder = self._bus.recorder
            self._bus.recorder = None
            self.load_k7(recorder.finish())
        self._bus.playing = False
        return self.registers()

    @_active
    def rewind(self):
        self.stop()
        self._bus.position = 0
        return self.registers()

    @_active
    def reset(self):
        if self._bus.recorder:
            raise EmulatorError("Ferma la registrazione")
        previous = self._bus
        self._bus, self._cpu = self._create()
        self._bus.wave = previous.wave
        self._bus.tape_data = previous.tape_data
        self._bus.cartridge = previous.cartridge
        if previous.cartridge:
            previous.cartridge.bank = 0
        self._bus.disk = previous.disk
        return self.registers()

    def _ensure_clean(self):
        if self._bus.recorder:
            raise EmulatorError("Ferma la registrazione")
        if self.disk_dirty:
            raise EmulatorError(
                "Esporta il floppy modificato prima di cambiare supporto"
            )

    @property
    def disk_dirty(self):
        return bool(self._bus and self._bus.disk and self._bus.disk.dirty)

    @_active
    def load_cartridge(self, source, kind="cart"):
        cart = media.Cartridge(_image(source, 524288), kind)
        self._ensure_clean()
        self._bus.disk = None
        self._bus.cartridge = cart
        return self.reset()

    @_active
    def load_disk(self, source, controller, *, writable=False):
        if type(writable) is not bool:
            raise TypeError("writable deve essere booleano")
        if not self._rom:
            raise EmulatorError("Apri prima pc128.rom")
        disk = media.Disk(_image(source, 1310720), _image(controller, 1984), writable)
        self._ensure_clean()
        self._bus.cartridge = None
        self._bus.disk = disk
        return self.reset()

    @_active
    def export_fd(self, path):
        if not self._bus.disk:
            raise EmulatorError("Nessun disco inserito")
        Path(path).write_bytes(self._bus.disk.data)
        self._bus.disk.dirty = False

    @_active
    def eject(self):
        self._ensure_clean()
        self._bus.cartridge = self._bus.disk = None
        self._bus.tape_data = self._bus.wave = b""
        return self.reset()

    @_active
    def rgb(self):
        """Area video 640 x 200, RGB a 8 bit per canale."""
        return video.rgb(self._bus)

    @_active
    def save_state(self, path=None, *, password=None):
        if self._bus.recorder:
            raise EmulatorError("Ferma la registrazione")
        data = state.encode(self._bus, self._cpu, password)
        if path is not None:
            Path(path).write_bytes(data)
        return data

    @_active
    def load_state(self, source, *, password=None):
        from copy import copy

        self._ensure_clean()
        bus, cpu = self._create(direct=True)
        bus.disk = self._bus.disk
        bus.cartridge = copy(self._bus.cartridge)
        bus.wave = self._bus.wave
        bus.tape_data = self._bus.tape_data
        state.decode(bus, cpu, _image(source, state.MAX_SIZE), password)
        self._bus, self._cpu = bus, cpu
        self.demo_mode = bus.demo_mode
        return self.registers()

    @_active
    def joystick(
        self,
        *,
        up=False,
        down=False,
        left=False,
        right=False,
        fire=False,
        second=False,
        port=1,
    ):
        """Imposta le linee attive basse del primo joystick."""
        directions = sum(
            mask
            for mask, active in ((1, up), (2, down), (4, left), (8, right))
            if active
        )
        if port not in (1, 2):
            raise ValueError("Porta 1 o 2")
        if port == 2:
            directions <<= 4
        mask = 15 if port == 1 else 240
        self._bus.directions = (self._bus.directions | mask) ^ directions
        buttons = (64 if fire else 0) | (4 if second else 0)
        self._bus.buttons = (self._bus.buttons | (68 if port == 1 else 136)) ^ (
            buttons if port == 1 else buttons << 1
        )

    @_active
    def record(self):
        if self._bus.recorder:
            raise EmulatorError("Registrazione in corso")
        self._bus.playing = False
        self._bus.recorder = tape.Recorder(bool(self._rom))

    @_active
    def export_k7(self, path):
        if self._bus.recorder:
            self.stop()
        if not self._bus.tape_data:
            raise EmulatorError("Nessuna cassetta")
        Path(path).write_bytes(self._bus.tape_data)

    @_active
    def audio(self, enabled=True):
        self._bus.sound.enabled = enabled
        return self._bus.sound.drain()

    @_active
    def set_demo(self, mode):
        if self._rom or mode not in (0, 33, 36, 37, 38, 42, 123):
            raise ValueError("Seleziona la demo e un modo video valido")
        self.demo_mode = mode
        return self.reset()
