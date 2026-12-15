"""Finestra desktop di Flo-EMU."""

import tkinter as tk
from tkinter import filedialog, messagebox, simpledialog, ttk
from pathlib import Path
from time import perf_counter
from . import PC128, EmulatorError, __version__

ROWS = [
    "n m comma bracketleft space x z Shift_L",
    "BackSpace Insert minus Right Down Left Up Home",
    "j k l ntilde b v c Caps_Lock",
    "h g f d s a Escape F1",
    "u i o p period plus Return F2",
    "y t r e w q Control_L F3",
    "7 8 9 0 apostrophe bracketright dead_acute F4",
    "6 5 4 3 2 1 Pause F5",
    "greater numbersign ccedilla questiondown exclamdown",
]
KEYS = {key: (r, c) for r, row in enumerate(ROWS) for c, key in enumerate(row.split())}
KEYS.update(Shift_R=(0, 7), Control_R=(5, 6), KP_Enter=(4, 6), Delete=(1, 0))


from .controls import DesktopTools, PROFILES, media, output


class Desktop(DesktopTools):
    def __init__(self, root, pc=None):
        self.root = root
        self.pc = pc if pc is not None else PC128()
        self.held = {}
        self.key_frames = 0
        self.running = True
        self.busy = False
        self.source = "Demo" if pc is None else "PC128"
        self.last = 0
        self.title = tk.StringVar()
        self.status = tk.StringVar()
        root.title("Flo-EMU | Florenzi Emulator " + __version__)
        root.configure(bg="#182421")
        root.resizable(False, False)
        bar = tk.Frame(root, bg="#182421")
        bar.pack(fill="x", padx=16, pady=12)
        tk.Label(
            bar,
            text="///  Flo-EMU",
            font=("Segoe UI", 17, "bold"),
            fg="#b8f5cb",
            bg="#182421",
        ).pack(side="left")
        tk.Label(
            bar,
            textvariable=self.title,
            font=("Segoe UI", 10),
            fg="#ddd9cd",
            bg="#182421",
        ).pack(side="right")
        self.screen = tk.Label(root, bg="black", borderwidth=0)
        self.screen.pack(padx=16)
        actions = tk.Frame(root, bg="#182421")
        actions.pack(fill="x", padx=16, pady=12)

        def button(title, func):
            widget = ttk.Button(actions, text=title, command=lambda: self.action(func))
            widget.pack(side="left", padx=2)
            return widget

        button("Apri ROM", self.open_rom)
        button("BASIC 128", self.basic)
        self.pause = button("Pausa", self.toggle)
        button("Un frame", self.single)
        button("Reset", self.restart)
        button("Apri stato", self.restore)
        button("Salva stato", self.save)
        tk.Label(
            root,
            textvariable=self.status,
            font=("Consolas", 10),
            anchor="w",
            bg="#101916",
            fg="#b8f5cb",
            padx=16,
            pady=8,
        ).pack(fill="x")
        self.joy = tk.BooleanVar(value=True)
        menus = tk.Menu(root)

        def menu(title, items):
            group = tk.Menu(menus, tearoff=False)
            menus.add_cascade(label=title, menu=group)
            for name, callback in items:
                group.add_command(
                    label=name, command=lambda fn=callback: self.action(fn)
                )

        menu(
            "Sistema",
            [
                ("Apri ROM di sistema", self.open_rom),
                ("Demo", lambda: self.replace(None)),
                ("Espelli supporti e riavvia", lambda: self.pc.eject()),
                ("Esci", self.close),
            ],
        )
        menu(
            "Cassetta",
            [
                ("Avvia BIN da K7", lambda: self.k7(True)),
                ("Inserisci K7 / WAV", lambda: self.k7(False)),
                ("Play", lambda: self.pc.play()),
                ("Registra", lambda: self.pc.record()),
                ("Esporta K7", self.export_tape),
                ("Avvia nastro BASIC 1.0", self.run_tape),
                ("Stop", self.stop_tape),
                ("Riavvolgi", lambda: self.stop_tape(True)),
            ],
        )
        menu(
            "Cartuccia",
            [
                (title, lambda k=kind: self.cart(k))
                for title, kind in [
                    ("Standard", "cart"),
                    ("BigRom - Flash", "flash"),
                    ("BigRom - CPU", "cpu"),
                ]
            ],
        )
        menu(
            "Floppy",
            [
                ("Apri FD / SAP", self.disk),
                ("Esporta FD", self.export),
                ("Crea disco vuoto", lambda: self.store(".fd", media.blank_disk())),
                ("DIR (dal BASIC)", lambda: self.type_text("DIR\n")),
            ],
        )
        menu(
            "Stato",
            [
                ("Apri", self.restore),
                ("Salva", self.save),
                ("Salva con password", lambda: self.save(True)),
            ],
        )
        controls = tk.Menu(menus, tearoff=False)
        menus.add_cascade(label="Controlli", menu=controls)
        controls.add_checkbutton(
            label="Joystick con frecce e Spazio",
            variable=self.joy,
            command=self.clear_keys,
        )
        controls.add_command(
            label="Cattura PNG", command=lambda: self.action(self.capture)
        )
        controls.add_command(label="Schermo intero (F11)", command=self.fullscreen)
        root.bind("<F11>", self.fullscreen)
        self.setup_tools(menus)
        root.config(menu=menus)
        root.bind("<KeyPress>", self.press)
        root.bind("<KeyRelease>", self.release)
        root.bind("<FocusOut>", lambda event: self.clear_keys())
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.screen.bind("<Button-1>", lambda event: root.focus_set())
        self.draw()
        root.after(10, self.tick)

    def clear_keys(self):
        for coord in self.held.values():
            self.pc.key(*coord, False)
        if self.held:
            self.pc.key(0, 7, False)
        self.held.clear()
        if not self.pc._closed:
            self.pc.joystick()

    def capture(self):
        path = filedialog.asksaveasfilename(
            defaultextension=".png", filetypes=[("Immagine", "*.png")]
        )
        if path:
            self.image.write(path, format="png")

    def fullscreen(self, event=None):
        self.root.attributes("-fullscreen", not self.root.attributes("-fullscreen"))
        return "break"

    def update_joystick(self):
        if self.joy.get():
            keys = self.held.values()
            self.pc.joystick(
                up=(1, 6) in keys,
                down=(1, 4) in keys,
                left=(1, 5) in keys,
                right=(1, 3) in keys,
                fire=(0, 4) in keys,
                second=(5, 6) in keys,
            )

    def press(self, event):
        if self.busy or event.keycode in self.held:
            return
        key = event.keysym.lower() if len(event.keysym) == 1 else event.keysym
        if (
            event.char
            and event.char.isprintable()
            and not event.char.isalnum()
            and event.char != " "
        ):
            try:
                coord, shift = self.mapping(event.char)
            except ValueError:
                pass
            else:
                self.held[event.keycode] = coord
                self.pc.key(0, 7, shift)
                self.pc.key(*coord)
                return "break"
        if event.state & 1 and event.char in "&%$#" + chr(34) + "!/()=" and event.char:
            key = dict(zip("&%$#" + chr(34) + "!/()=", "6543217890"))[event.char]
        if len(key) == 1 and key.isalnum():
            try:
                coord = self.mapping(key)[0]
            except ValueError:
                return
        elif key in KEYS:
            coord = KEYS[key]
        else:
            return
        if coord:
            self.held[event.keycode] = coord
            self.pc.key(*coord)
            self.update_joystick()
            return "break"

    def release(self, event):
        coord = self.held.pop(event.keycode, None)
        if coord:
            self.pc.key(*coord, False)
            self.pc.key(0, 7, (0, 7) in self.held.values())
            self.update_joystick()

    def action(self, func):
        if self.busy:
            return
        self.busy = True

        self.clear_keys()
        try:
            func()
            if not self.pc._closed and self.root.winfo_exists():
                self.root.focus_set()
                self.draw()
        except (OSError, ValueError, RuntimeError, EmulatorError) as exc:
            messagebox.showerror("Flo-EMU", str(exc), parent=self.root)
        finally:
            self.busy = False

    def stop_tape(self, rewind=False):
        if self.autoplay:
            self.cancel_input()
            self.pc._bus.keys[:] = [0] * 9
        if rewind:
            self.pc.rewind()
        else:
            self.pc.stop()

    def run_tape(self):
        if not self.pc._rom or not self.pc._bus.wave:
            raise ValueError("Apri la ROM e inserisci una cassetta")
        self.pc.rewind()
        self.basic(2)
        self.queue.extend(
            [(None, False)] * 85 + [((7, 4), False)] * 8 + [(None, False)] * 97
        )
        self.key_frames = 0
        self.autoplay = True
        self.type_text('RUN"CASS:"\n')

    def cancel_input(self):
        self.autoplay = False
        self.key_frames = 0
        self.queue.clear()

    def basic(self, number=1):
        self.cancel_input()
        self.basic_col = 6 - number
        if not self.pc._rom:
            self.open_rom()
        if self.pc._rom:
            self.pc.reset()
            self.key_frames = 96
            self.running = True

    def restart(self):
        self.cancel_input()
        self.pc.reset()

    def toggle(self):
        self.running = not self.running

    def single(self):
        self.running = False
        self.advance()

    def confirm(self):
        if self.pc._bus.recorder and not messagebox.askyesno(
            "Registrazione in corso", "Scartare la registrazione in corso?"
        ):
            return False
        return not self.pc.disk_dirty or messagebox.askyesno(
            "Floppy modificato", "Scartare le modifiche al floppy?"
        )

    def close(self):
        if self.confirm():
            self.finish()
            self.clear_keys()
            self.pc.close()
            self.root.destroy()

    def replace(self, path):
        if not self.confirm():
            return
        pc = PC128(path)
        self.pc.close()
        self.pc = pc
        self.cancel_input()
        if self.keyboard_window and self.keyboard_window.winfo_exists():
            self.keyboard_window.destroy()
        self.rom_paths = (
            list(path)
            if isinstance(path, (tuple, list))
            else [path] if path and not isinstance(path, bytes) else []
        )
        self.source = (
            Path(self.rom_paths[0]).name
            if self.rom_paths
            else ("Diagnostica" if path else "Demo")
        )
        self.running = True
        return True

    def choose(self, title, pattern):
        return filedialog.askopenfilename(
            parent=self.root, title=title, filetypes=[(title, pattern), ("Tutti", "*")]
        )

    def open_rom(self):
        path = filedialog.askopenfilenames(
            title="ROM PC128, MO6 o MO5NR (1 o 2 file)",
            filetypes=[("Firmware", "*.rom *.bin"), ("Tutti", "*")],
        )
        if len(path) > 2:
            raise ValueError("Seleziona una ROM o due chip")
        if len(path) == 1:
            path = path[0]
        if path:
            self.replace(path)

    def k7(self, direct):
        path = self.choose("Cassetta", "*.k7 *.k5 *.wav")
        if path:
            self.pc.load_k7(path, direct=direct)
            self.cancel_input()
            self.source = Path(path).name
            self.running = True

    def cart(self, kind):
        if not self.pc._rom:
            self.open_rom()
            if not self.pc._rom:
                return
        path = self.choose("Cartuccia", "*.rom *.bin *.bigrom *.m5")
        if path:
            self.pc.load_cartridge(path, kind)
            self.cancel_input()
            self.source = Path(path).name
            self.running = True

    def disk(self):
        controller = self.choose("Controller cd90-640.rom", "*.rom")
        if not controller:
            return
        path = self.choose("Floppy", "*.fd *.sap")
        if path:
            writable = messagebox.askyesno(
                "Floppy",
                "Abilitare la scrittura in memoria? Usa Esporta FD per salvare.",
            )
            self.pc.load_disk(path, controller, writable=writable)
            self.basic()
            self.source = Path(path).name
            self.running = True

    def export(self):
        path = filedialog.asksaveasfilename(
            defaultextension=".fd", filetypes=[("Floppy", "*.fd")]
        )
        if path:
            self.pc.export_fd(path)

    def save(self, secure=False):
        password = None
        if secure:
            password = simpledialog.askstring(
                "Proteggi stato", "Password di almeno 8 caratteri", show="*"
            )
            if password is None:
                return
            if password != simpledialog.askstring(
                "Proteggi stato", "Ripeti la password", show="*"
            ):
                raise ValueError("Le password non coincidono")
        path = filedialog.asksaveasfilename(
            defaultextension=".state", filetypes=[("Stato", "*.state")]
        )
        if path:
            self.pc.save_state(path, password=password)

    def restore(self):
        path = self.choose("Stato", "*.state *.state.txt")
        if not path:
            return
        password = None
        with open(path, "rb") as stream:
            if stream.read(6) == b"PC128E":
                password = simpledialog.askstring("Stato cifrato", "Password", show="*")
                if password is None:
                    return
        self.pc.load_state(path, password=password)
        self.cancel_input()
        self.source = Path(path).name
        self.running = True

    def draw(self):
        self.title.set(PROFILES[self.pc.model]["title"].upper())
        data = b"P6\n640 200\n255\n" + self.pc.rgb()
        if self.fx.get():
            lines, curve, glow, mask = [v.get() for v in self.values[:4]]
            data = b"P6\n640 400\n255\n" + output.crt(
                data[-384000:], lines, curve / 100, glow / 100, mask / 100
            )
            self.image = tk.PhotoImage(data=data, format="PPM")
        else:
            self.image = tk.PhotoImage(data=data, format="PPM").zoom(1, 2)
        self.screen.configure(image=self.image)
        self.pause.configure(text="Pausa" if self.running else "Riprendi")
        regs = self.pc.registers()
        self.status.set(
            f"{self.source[:28]:28}   PC ${regs['pc']:04X}   Frame {regs['frames']}   {regs['cycles']} cicli"
        )
        bus = self.pc._bus
        flags = (
            (" REC" if self.movie else "")
            + (" AUDIO" if self.speaker else "")
            + (" PAD" if self.pad else "")
            + (
                " K7 REC"
                if bus.recorder
                else " PLAY" if bus.playing else " K7" if bus.wave else ""
            )
        )
        self.status.set(self.status.get() + flags)
        self.last = perf_counter()

    def tick(self):
        start = perf_counter()
        if self.running and not self.busy:
            try:
                if self.key_frames:
                    self.pc.key(7, self.basic_col, 1 < self.key_frames <= 11)
                    self.key_frames -= 1
                self.advance()
                if perf_counter() - self.last > 0.03:
                    self.draw()
            except (ValueError, OSError, RuntimeError, EmulatorError) as exc:
                self.running = False
                self.draw()
                self.status.set(str(exc))
        self.root.after(
            max(1, 20 - int((perf_counter() - start) * 1000)) if self.running else 50,
            self.tick,
        )


def main():
    root = tk.Tk()
    Desktop(root)
    root.mainloop()


if __name__ == "__main__":
    main()
