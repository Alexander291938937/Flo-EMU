"""Round-trip two-way compatibility of native and Python PC128S/PC128E."""
from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from flo_emu import PC128

K7 = bytes((1, 1, 0x3c, 0x5a, 1, 4, 1, 2, 253))
CART = bytes(range(100))


def run(binary, command, source, target, password=None):
    args = [str(binary), command, str(source), str(target)]
    if password is not None:
        args.append(password)
    subprocess.run(args, check=True)


def parity(binary, password):
    with tempfile.TemporaryDirectory() as temp, PC128() as source, PC128() as other:
        temp = Path(temp)
        py, cpp, back, bad = (temp / f"{n}.state" for n in ("py", "cpp", "back", "bad"))
        for pc in (source, other):
            pc.load_cartridge(CART)
        source.load_k7(K7)
        source.play()
        source.audio()
        source.run_frames()
        py.write_bytes(source.save_state(password=password))
        run(binary, "copy", py, back, password)
        other.load_state(back.read_bytes(), password=password)
        assert other.registers() == source.registers()
        assert other.rgb() == source.rgb()
        assert other._bus.position == source._bus.position and other._bus.playing
        assert other._bus.sound.phase == source._bus.sound.phase
        assert other._bus.sound.dc == source._bus.sound.dc
        run(binary, "save", "-", cpp, password)
        other.load_state(cpp.read_bytes(), password=password)
        assert other.registers() == source.registers()
        assert other.rgb() == source.rgb()
        altered = bytearray(py.read_bytes())
        altered[10000] ^= 0x20
        bad.write_bytes(altered)
        run(binary, "reject", bad, "-", password)
        if password is not None:
            run(binary, "reject", cpp, "-", "not-the-right-password")
            run(binary, "reject", cpp, "-")


if __name__ == "__main__":
    binary = Path(sys.argv[1]).resolve()
    parity(binary, None)
    try:
        from cryptography.hazmat.primitives.ciphers.aead import AESGCM
    except ImportError:
        print("cryptography unavailable: checked unencrypted PC128S only")
    else:
        parity(binary, "demo-pass-123")
        print("PC128S and PC128E compatibility verified")
