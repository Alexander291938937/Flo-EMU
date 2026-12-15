"""Strumenti della finestra desktop."""

from collections import deque
from pathlib import Path
import subprocess
import sys
import tkinter as tk
from tkinter import ttk, filedialog, simpledialog
from . import labs, media, output, state
from .profiles import CONTACTS, PROFILES


class DesktopTools:
    def setup_tools(self, menus):
        self.queue = deque()
        self.history = deque(maxlen=100)
        self.previous = None
        self.speaker = self.pad = self.movie = None
        self.fx = tk.BooleanVar()
        self.values = [
            tk.IntVar(value=n) for n in (60, 10, 20, 10, 45, 10, 25, 0, 1, 2)
        ]
        self.autoplay = False
        self.quick = None
        self.keyboard_window = None
        self.bookmark = Path.home() / ".flo-emu-rom"
        self.root.bind("<Control-v>", lambda e: self.action(self.paste))
        self.root.bind("<F12>", lambda e: self.action(self.debug))

        def group(title, options):
            menu = tk.Menu(menus, tearoff=False)
            menus.add_cascade(label=title, menu=menu)
            for name, fn in options:
                menu.add_command(label=name, command=lambda f=fn: self.action(f))

        group(
            "Strumenti",
            [
                (
                    "Nuova finestra",
                    self.new_window,
                ),
                ("Ricorda percorso ROM", self.remember),
                ("Dimentica ROM", lambda: self.bookmark.unlink(missing_ok=True)),
                ("BASIC 1.0", lambda: self.basic(2)),
                ("Incolla testo (Ctrl+V)", self.paste),
                ("Tastiera e joystick", self.keyboard),
                ("Laboratori", lambda: labs.open_labs(self)),
                ("Debug 6809 (F12)", self.debug),
                ("Salvataggio rapido in memoria", self.snapshot),
                ("Ripristina salvataggio rapido", self.recall),
                ("Salva stato locale", lambda: self.slot(True)),
                ("Ripristina stato locale", lambda: self.slot(False)),
                ("Indietro di 5 frame", self.back),
                ("Indietro di un secondo", lambda: self.back(50)),
                ("DCMOTO esterno (Windows)", self.external),
            ],
        )
        group(
            "Audio e video",
            [
                ("Attiva / disattiva audio", self.sound),
                ("Collega / scollega gamepad", self.gamepad),
                ("Piatto / CRT", self.filter),
                ("Regolazioni", self.settings),
                ("Registra GIF", lambda: self.record_video(".gif")),
                ("Registra WebM", lambda: self.record_video(".webm")),
                ("Termina registrazione", self.finish),
            ],
        )
        group(
            "Demo",
            [
                (f"Modo {mode}", lambda m=mode: self.demo(m))
                for mode in (123, 0, 33, 36, 37, 38, 42)
            ]
            + [
                ("Avvia ROM diagnostica", lambda: self.replace(media.diagnostic())),
                (
                    "Esporta ROM diagnostica",
                    lambda: self.store(".rom", media.diagnostic()),
                ),
                ("Crea cassetta di prova", lambda: self.store(".k7", sample())),
            ],
        )
        if not self.pc._rom and self.bookmark.is_file():
            try:
                path = Path(self.bookmark.read_text(encoding="utf8"))
                if path.is_file():
                    self.replace(path)
            except (OSError, ValueError, RuntimeError):
                pass

    def external(self):
        if sys.platform != "win32":
            raise ValueError("Il collegamento a DCMOTO richiede Windows")
        subprocess.Popen([sys.executable, str(Path(__file__).with_name("dcmoto.py"))])

    def remember(self):
        if not getattr(self, "rom_paths", None) or len(self.rom_paths) != 1:
            raise ValueError("Apri prima una ROM da un singolo file")
        self.bookmark.write_text(str(self.rom_paths[0]), encoding="utf8")
        self.console.announce("Percorso ROM memorizzato")

    def demo(self, mode):
        if self.replace(None):
            self.pc.set_demo(mode)

    def store(self, ext, data):
        path = filedialog.asksaveasfilename(
            defaultextension=ext, filetypes=[(ext, "*" + ext)]
        )
        if path:
            Path(path).write_bytes(data)

    def export_tape(self):
        path = filedialog.asksaveasfilename(
            defaultextension=".k7", filetypes=[("Cassetta", "*.k7")]
        )
        if path:
            self.pc.export_k7(path)

    def snapshot(self):
        self.quick = self.pc.save_state()

    def recall(self):
        if not self.quick:
            raise ValueError("Nessun salvataggio rapido")
        self.pc.load_state(self.quick)
        self.cancel_input()

    def slot(self, save):
        import hashlib

        folder = Path.home() / ".flo-emu"
        folder.mkdir(exist_ok=True)
        path = folder / (
            hashlib.sha256(state.identity(self.pc._bus)).hexdigest() + ".state"
        )
        if save:
            temp = path.with_suffix(".tmp")
            self.pc.save_state(temp)
            temp.replace(path)
            self.console.announce("Stato salvato sul computer")
        else:
            if not path.exists():
                raise ValueError("Nessuno stato locale per questa configurazione")
            self.pc.load_state(path)
            self.console.announce("Stato locale ripristinato")
            self.cancel_input()

    def back(self, frames=5):
        bus = self.pc._bus
        if (
            not self.history
            or self.previous != (bus, id(bus.wave))
            or bus.recorder
            or bus.disk
        ):
            raise ValueError(
                "Cronologia non disponibile con floppy, registratore attivo o dopo reset"
            )
        self.running = False
        self.cancel_input()
        target = bus.frames - frames
        while len(self.history) > 1 and self.history[-1][0] > target:
            self.history.pop()
        state.transfer(bus, self.pc._cpu, self.history.pop()[1], True)
        bus.keys[:] = bytes(len(bus.keys))
        self.pc.audio(False)

    def sound(self):
        if self.speaker:
            self.speaker.channel.stop()
            self.speaker = None
        else:
            self.speaker = output.Speaker()

    def gamepad(self):
        self.pad = None if self.pad else output.Gamepad()
        self.pc.joystick(port=2)

    def filter(self):
        if not self.fx.get():
            output.image(self.pc.rgb())
        self.fx.set(not self.fx.get())

    def settings(self):
        win = tk.Toplevel(self.root)
        win.title("Flo-EMU | Video, audio e gamepad")
        win.configure(background="#eeede6", padx=14, pady=10)
        for idx, (title, maximum) in enumerate(
            zip(
                (
                    "Linee CRT",
                    "Curvatura",
                    "Bagliore",
                    "Maschera",
                    "Volume",
                    "Nastro",
                    "Zona morta",
                    "Pulsante A",
                    "Pulsante B",
                    "Porta gamepad",
                ),
                (200, 40, 100, 100, 100, 100, 95, 31, 31, 2),
            )
        ):
            ttk.Label(win, text=title).grid(row=idx, column=0, padx=10)
            tk.Scale(
                win,
                variable=self.values[idx],
                orient="horizontal",
                from_=int(idx == 9),
                to=maximum,
                length=250,
                bg="#eeede6",
                fg="#232b27",
                troughcolor="#c5ccbf",
                highlightthickness=0,
                activebackground="#bcf6cb",
            ).grid(row=idx, column=1)
        ttk.Button(win, text="Applica", command=lambda: self.action(win.destroy)).grid(
            row=10, column=1, pady=8
        )

    def record_video(self, ext):
        if self.movie:
            raise ValueError("Termina la registrazione in corso")
        path = filedialog.asksaveasfilename(
            defaultextension=ext, filetypes=[(ext, "*" + ext)]
        )
        if path:
            self.movie = output.Recording(path)

    def finish(self):
        movie, self.movie = self.movie, None
        if movie:
            movie.finish()

    def keyboard(self):
        if self.keyboard_window and self.keyboard_window.winfo_exists():
            self.keyboard_window.lift()
            return
        win = self.keyboard_window = tk.Toplevel(self.root)
        win.title("Tastiera | " + PROFILES[self.pc.model]["short"])
        ttk.Button(win, text="Joystick", command=self.joystick_window).pack(pady=5)
        labs.matrix(win, self.pc.model, self.pc.key)

    def new_window(self):
        subprocess.Popen([sys.executable, "-m", "flo_emu"])

    def joystick_window(self):
        if getattr(self, "joystick_win", None) and self.joystick_win.winfo_exists():
            self.joystick_win.lift()
            return
        win = self.joystick_win = tk.Toplevel(self.root)
        win.title("Flo-EMU | Joystick")
        win.configure(bg="#242c29")
        tk.Label(
            win,
            text="Joystick   /   Porta 1",
            font=("Segoe UI", 14, "bold"),
            bg="#242c29",
            fg="#bcf6cb",
        ).pack(anchor="w", padx=20, pady=14)
        joy = tk.Frame(win, bg="#242c29")
        joy.pack(padx=18, pady=4)
        for text, button, row, col in [
            ("Su", "up", 0, 1),
            ("Sinistra", "left", 1, 0),
            ("Destra", "right", 1, 2),
            ("Gi\u00f9", "down", 2, 1),
            ("A", "fire", 1, 5),
            ("B", "second", 1, 4),
        ]:
            key = tk.Button(
                joy,
                text=text,
                width=8,
                height=2,
                relief="flat",
                font=("Segoe UI", 10, "bold"),
                fg="#232b27",
                bg="#bcf6cb" if col > 3 else "#faf9f2",
            )
            key.grid(row=row, column=col, padx=(18 if col == 4 else 3, 3), pady=3)
            key.bind(
                "<ButtonPress-1>", lambda e, b=button: self.pc.joystick(**{b: True})
            )
            key.bind("<ButtonRelease-1>", lambda e: self.pc.joystick())
        tk.Checkbutton(
            win,
            variable=self.joy,
            command=self.clear_keys,
            text="Usa frecce, Spazio e Ctrl sul monitor",
            bg="#242c29",
            fg="#faf9f2",
            selectcolor="#36413c",
            activebackground="#242c29",
            activeforeground="#bcf6cb",
        ).pack(pady=14)
        win.bind(
            "<FocusOut>", lambda e: self.pc.joystick() if not self.pc._closed else None
        )

    def mapping(self, char):
        char = {" ": "Spazio", "\n": "Invio"}.get(char, char.upper())
        for r, row in enumerate(CONTACTS[self.pc.model]):
            for c, label in enumerate(row):
                if label and char in label.split():
                    return (r, c), label.split().index(char) == 1
        raise ValueError(f"Tasto assente nella matrice: {char!r}")

    def paste(self):
        try:
            self.type_text(self.root.clipboard_get())
        except tk.TclError:
            raise ValueError("Appunti senza testo")

    def type_text(self, text):
        if len(text) > 8192:
            raise ValueError("Massimo 8192 caratteri")
        for coord, shift in [
            self.mapping(ch) for ch in text.replace("\r\n", "\n").replace("\r", "\n")
        ]:
            self.queue.extend([(coord, shift)] * 5 + [(None, False)] * 4)
        self.running = True

    def advance(self):
        pc = self.pc
        bus = pc._bus
        if self.previous != (bus, id(bus.wave)) or bus.disk or bus.recorder:
            self.history.clear()
            self.previous = (bus, id(bus.wave))
        elif bus.frames % 5 == 0:
            data = bytearray(1024 + 131072)
            state.transfer(bus, pc._cpu, data, False)
            self.history.append((bus.frames, data))
        if self.autoplay and not self.queue:
            self.autoplay = False
            pc.play()
        if self.queue:
            coord, shift = self.queue.popleft()
            bus.keys[:] = bytes(len(bus.keys))
            if coord:
                pc.key(*coord)
                if shift:
                    pc.key(0, 7)
        _, _, _, _, volume, tape, dead, a, b, port = [v.get() for v in self.values]
        if self.pad:
            try:
                pc.joystick(port=port, **self.pad.sample(dead / 100, a, b))
            except ValueError:
                self.gamepad()
                raise
        bus.sound.volume = volume / 100
        bus.sound.tape = tape / 100
        bus.sound.enabled = bool(self.speaker or self.movie)
        pc.run_frames()
        pcm = bus.sound.drain()
        if self.speaker:
            self.speaker.submit(pcm)
        if self.movie and self.movie.add(pc.rgb(), pcm):
            self.finish()

    def debug(self):
        self.running = False
        win = tk.Toplevel(self.root)
        win.title("Flo-EMU | Debug Motorola 6809")
        win.configure(background="#eeede6", padx=12, pady=12)
        addr = tk.StringVar(value="3000")
        value = tk.StringVar(value="00")
        regs = tk.StringVar()
        ttk.Label(
            win,
            textvariable=regs,
            font=("Consolas", 11),
            background="#242c29",
            foreground="#bcf6cb",
            padding=14,
        ).pack(fill="x")
        bar = ttk.Frame(win)
        bar.pack(pady=10)

        def run(action):
            self.running = False
            start = labs.hex_value(addr.get())
            if action == "Passo":
                self.pc.step()
            if action == "Scrivi":
                self.pc.write(start, labs.hex_value(value.get(), 255))
            if action == "Fino a PC":
                self.pc.run_until(start)
            s = self.pc.registers()
            lines = [
                "  ".join(f"{key.upper()}={s[key]:04X}" for key in group)
                for group in (("pc", "s", "u", "x", "y"), ("a", "b", "d", "cc", "dp"))
            ]
            for i in range(start, min(65536, start + 128), 16):
                data = self.pc.memory(i, min(65536 - i, 16))
                lines.append(f"{i:04X}   " + bytes(data).hex(" ").upper())
            regs.set("\n".join(lines))

        for label, var in [("Indirizzo $", addr), ("Byte $", value)]:
            ttk.Label(bar, text=label).pack(side="left")
            ttk.Entry(bar, width=6, textvariable=var).pack(side="left")
        for label in ["Leggi", "Scrivi", "Passo", "Fino a PC"]:
            ttk.Button(
                bar, text=label, command=lambda key=label: self.action(lambda: run(key))
            ).pack(side="left")
        run("Leggi")


def sample():
    def block(kind, payload):
        return (
            b"\x01" * 10
            + b"<Z"
            + bytes([kind, (len(payload) + 2) & 255])
            + payload
            + bytes([(-sum(payload)) & 255])
        )

    code = media.diagnostic()[12288:].split(b"\x20\xf6", 1)[0] + b"\x20\xf6"
    data = b"\0" + len(code).to_bytes(2, "big") + b"\x20\0" + code + b"\xff\0\0\x20\0"
    return block(0, b"SPETTRO BIN\x02\0\0") + block(1, data) + block(255, b"")
