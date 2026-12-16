"""Cross-check native WAV encoding, WAV import and PA6 recording with Python."""
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import wave

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from flo_emu import tape

K7 = b"\x01" * 10 + b"<Z\x01\x04\x01\x02\xfd"


def run(binary, command, source, target, fast=False):
    args = [str(binary), command, str(source), str(target)]
    if fast:
        args.append("fast")
    subprocess.run(args, check=True, timeout=15)


def make_wav(path, rate, width, channels, fast):
    signal = tape.pulses(tape.blocks(K7), fast)
    # Match the carrier periods across a range of rates; no proprietary ROM.
    denominator = 4_000_000 if fast else 2_000_000
    pcm = bytearray()
    for i, level in enumerate(signal):
        frames = (i + 1) * 833 * rate // denominator - i * 833 * rate // denominator
        value = (bytes((225 if level else 25,)) if width == 1
                 else struct.pack("<h", 24000 if level else -24000))
        silence = bytes((128,)) if width == 1 else b"\0\0"
        pcm.extend((value + silence * (channels - 1)) * frames)
    with wave.open(str(path), "wb") as w:
        w.setparams((channels, width, rate, 0, "NONE", ""))
        w.writeframes(pcm)


def check_all(binary):
    with tempfile.TemporaryDirectory() as temp:
        temp = Path(temp)
        k7, wav, result = (temp / n for n in ("sample.k7", "sample.wav", "decoded.k7"))
        k7.write_bytes(K7)
        for fast in (False, True):
            for rate, width, channels in ((48000, 1, 1), (44100, 2, 2), (96000, 2, 1)):
                make_wav(wav, rate, width, channels, fast)
                assert tape.from_wav(wav.read_bytes()) == K7
                run(binary, "import", wav, result)
                assert result.read_bytes() == K7, (rate, width, channels, fast)
            run(binary, "record", k7, result, fast)
            assert result.read_bytes() == K7
            run(binary, "export", k7, wav, fast)
            assert tape.from_wav(wav.read_bytes()) == K7
            run(binary, "import", wav, result)
            assert result.read_bytes() == K7
            truncated = wav.read_bytes()[:50]
            wav.write_bytes(truncated)
            run(binary, "reject", wav, result)

        # v0.3.1 K7 parser recognizes extended block lengths when the first
        # header is kind 0, size 15. Native audio preserves those lengths.
        extended = b"\x01" * 10 + b"<Z\x00\x0f" + bytes(range(1, 15)) + b"\x97"
        assert len(tape.blocks(extended)[0]) == 19
        k7.write_bytes(extended)
        for fast in (False, True):
            run(binary, "record", k7, result, fast)
            assert result.read_bytes() == extended
            run(binary, "export", k7, wav, fast)
            run(binary, "import", wav, result)
            assert result.read_bytes() == extended


if __name__ == "__main__":
    check_all(Path(sys.argv[1]).resolve())
    print("WAV PCM import/export and PA6 K7 recording match Python")
