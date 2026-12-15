"""Test senza ROM proprietarie. Eseguire python -m unittest discover -s tests."""

import io
import unittest
import wave
from flo_emu import PC128, media, tape


class Native(unittest.TestCase):
    def test_banks(self):
        for kind in ("flash", "cpu"):
            with PC128() as pc:
                pc.load_cartridge(b"".join(bytes([n]) * 4096 for n in range(128)), kind)
                for n in range(32):
                    pc.write(0xFFE0 + n, 0)
                    self.assertEqual(
                        pc.peek(0xB000), 4 * n + (3 if kind == "flash" else 0)
                    )
                saved = pc.save_state()
                pc.reset()
                pc.load_state(saved)
                self.assertEqual(pc._bus.cartridge.bank, 31)

    def test_restore(self):
        with PC128() as pc, PC128() as other:
            for mode in (0, 33, 36, 37, 38, 42, 123):
                pc.set_demo(mode)
                pc.run_frames(2)
                self.assertEqual(len(pc.rgb()), 384000)
                saved = pc.save_state()
                self.assertEqual(pc.registers(), other.load_state(saved))
                self.assertEqual(pc.rgb(), other.rgb())
                self.assertEqual(pc.run_frames(), other.run_frames())
                with self.assertRaises(ValueError):
                    other.load_state(saved[:-1])

    def test_io(self):
        with PC128() as pc:
            pc.joystick(left=True, fire=True)
            pc.joystick(port=2, down=True, second=True)
            self.assertEqual(pc._bus.directions, 255 ^ 36)
            self.assertEqual(pc._bus.buttons, 255 ^ 72)
            pc.audio()
            pc.run_frames()
            self.assertTrue(any(pc.audio()))
            self.assertEqual(len(media.blank_disk()), 327680)

    def test_tape(self):
        data = b"\x01" * 10 + b"<Z\x01\x04\x01\x02\xfd"
        for fast in (True, False):
            signal = tape.pulses(tape.blocks(data), fast)
            stream = io.BytesIO()
            with wave.open(stream, "wb") as w:
                w.setparams((1, 1, 48000, 0, "NONE", ""))
                w.writeframes(
                    bytes(
                        225 if x else 25
                        for x in signal
                        for _ in range(10 if fast else 20)
                    )
                )
            self.assertEqual(tape.from_wav(stream.getvalue()), data)
        with PC128() as pc:
            pc.load_k7(data)
            pc.play()
            pc.run_frames()
            saved = pc.save_state()
            pc.eject()
            pc.load_state(saved)
            self.assertTrue(pc._bus.playing)
            pc.rewind()
            self.assertEqual(pc._bus.position, 0)

    def test_diagnostic(self):
        with PC128(media.diagnostic()) as pc:
            pc.run_frames(8)
            self.assertGreater(len(set(pc.rgb())), 1)
