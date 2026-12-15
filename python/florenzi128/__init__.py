"""Controllo del PC128 senza interfaccia grafica."""
import base64
import json
from pathlib import Path
import shutil
import subprocess
import threading


class EmulatorError(RuntimeError):
    """Errore del motore di emulazione."""


def _integer(value, maximum):
    if type(value) is not int or not 0 <= value <= maximum:
        raise ValueError(f"Atteso un intero tra 0 e {maximum}")
    return value


def _image(source, limit):
    if isinstance(source, (bytes, bytearray)):
        data = source
    else:
        with Path(source).open("rb") as stream:
            data = stream.read(limit + 1)
    if not 0 < len(data) <= limit:
        raise ValueError(f"Immagine vuota o superiore a {limit} byte")
    return base64.b64encode(data).decode("ascii")


class PC128:
    """Una macchina indipendente. Usa un blocco with per chiudere Node."""

    def __init__(self, rom=None):
        data = None if rom is None else _image(rom, 65536)
        node = shutil.which("node")
        if not node:
            raise EmulatorError("Installa Node.js 22 o successivo e aggiungilo al PATH")
        self._lock = threading.Lock()
        self._process = subprocess.Popen(
            [node, str(Path(__file__).with_name("bridge.mjs"))],
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8",
            creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0),
        )
        try:
            self._call("init", data=data)
        except BaseException:
            self.close()
            raise

    def _call(self, command, **params):
        with self._lock:
            process = self._process
            if process.poll() is not None:
                raise EmulatorError("Motore chiuso")
            process.stdin.write(json.dumps(dict(command=command, **params)) + "\n")
            process.stdin.flush()
            line = process.stdout.readline()
            if not line:
                raise EmulatorError("Motore interrotto. Verifica la versione di Node.js")
            reply = json.loads(line)
            if "error" in reply:
                raise EmulatorError(reply["error"])
            return reply["result"]

    def close(self):
        with self._lock:
            process = self._process
            try:
                process.stdin.close()
                process.wait(timeout=2)
            except (subprocess.TimeoutExpired, BrokenPipeError):
                process.kill()
                process.wait()
            finally:
                process.stdout.close()

    def __enter__(self):
        return self

    def __exit__(self, *exc):
        self.close()

    def registers(self):
        return self._call("registers")

    def step(self, count=1):
        """Esegui passi CPU, inclusi eventuali cicli di attesa."""
        return self._call("step", count=_integer(count, 10_000_000))

    def run_frames(self, count=1):
        return self._call("frames", count=_integer(count, 10_000))

    def load_program(self, source, address=0x3000):
        """Copia codice 6809 grezzo nella RAM utente e imposta PC."""
        if _integer(address, 0x9FFF) < 0x2000:
            raise ValueError("Il programma deve iniziare da 0x2000 o oltre")
        return self._call("program", address=address, data=_image(source, 0xA000 - address))

    def run_until(self, address, max_steps=100_000):
        """Fermati prima dell'istruzione indicata, con un limite di passi."""
        return self._call("until", address=_integer(address, 65535),
                          count=_integer(max_steps, 10_000_000))

    def peek(self, address):
        """Ispeziona un byte senza alterare le periferiche."""
        return self._call("peek", address=_integer(address, 65535))

    def memory(self, address, length):
        """Restituisce bytes senza effetti sul bus."""
        address = _integer(address, 65535)
        data = self._call("memory", address=address, count=_integer(length, 65536-address))
        return base64.b64decode(data)

    def read(self, address):
        return self._call("read", address=_integer(address, 65535))

    def write(self, address, value):
        self._call("write", address=_integer(address, 65535), value=_integer(value, 255))

    def key(self, row, column, pressed=True):
        """Imposta un contatto della matrice PC128."""
        if not isinstance(pressed, bool):
            raise TypeError("pressed deve essere un booleano")
        self._call("key", address=_integer(row, 8), count=_integer(column, 7), value=pressed)

    def load_k7(self, source, *, direct=False):
        """Monta il nastro o avvia un BIN compatibile in una nuova sessione."""
        if not isinstance(direct, bool):
            raise TypeError("direct deve essere un booleano")
        return self._call("mount", data=_image(source, 1_000_000), direct=direct)

    def play(self):
        return self._call("play")

    def stop(self):
        return self._call("stop")

    def rewind(self):
        return self._call("rewind")

    def reset(self):
        return self._call("reset")
