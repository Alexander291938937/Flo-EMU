"""Interazioni della console Tk, senza ROM, file utente o periferiche."""

import unittest
from unittest.mock import patch


class ConsoleTests(unittest.TestCase):
    def setUp(self):
        try:
            import tkinter as tk
        except ImportError:
            self.skipTest("Tkinter assente")
        try:
            self.root = tk.Tk()
        except tk.TclError:
            self.skipTest("Display non disponibile")
        self.addCleanup(self.root.destroy)
        self.root.withdraw()
        from flo_emu.__main__ import Desktop

        with patch("flo_emu.controls.Path.home") as home:
            home.return_value.__truediv__.return_value.is_file.return_value = False
            self.desktop = Desktop(self.root)
        self.ui = self.desktop.console
        self.addCleanup(self.desktop.pc.close)

    def invoke(self, name):
        i = next(i for i, b in enumerate(self.ui.buttons) if b[-1] == name)
        self.ui.invoke(i)

    def test_controls(self):
        self.invoke("Pausa")
        self.assertFalse(self.desktop.running)
        self.invoke("Riprendi")
        self.assertTrue(self.desktop.running)
        self.invoke("Piatto")
        self.assertFalse(self.desktop.fx.get())
        self.invoke("Registratore")
        self.assertEqual((self.ui.tab, self.ui.medium), (1, 0))
        self.invoke("Floppy")
        self.assertEqual(self.ui.medium, 1)
        self.invoke("ROM / BigRom")
        self.assertEqual(self.ui.medium, 2)
        self.invoke("Stati")
        self.assertEqual(self.ui.tab, 2)
        self.invoke("Opzioni")
        self.invoke("Comandi")
        self.assertEqual((self.ui.tab, self.ui.option), (3, 2))
        self.invoke("Avvio")
        self.assertEqual(self.ui.tab, 0)

    def test_display_sizes(self):
        from types import SimpleNamespace

        for width, height in [(820, 570), (1160, 800), (1370, 885)]:
            self.ui.resize(SimpleNamespace(width=width, height=height))
            for i, (x, y, w, h, *_) in enumerate(self.ui.buttons):
                a, b = self.ui.xy(x + w / 2, y + h / 2)
                self.assertEqual(i, self.ui.locate(SimpleNamespace(x=a, y=b)))
