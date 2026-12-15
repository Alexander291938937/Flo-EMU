"""Console desktop scalabile, disegnata con Tk sulla griglia del monitor."""

import sys
import tkinter as tk
from tkinter import ttk
import webbrowser
from . import __version__, labs, media
from .profiles import PROFILES

INK = "#232b27"
PAPER = "#eeede6"
CREAM = "#faf9f2"
RED = "#ac361e"
MINT = "#bcf6cb"
DARK = "#242c29"
KEY = "#3d4b44"
DIM = "#c9d4cc"
BLACK = "#171e1b"
FONT = "Segoe UI" if sys.platform == "win32" else "DejaVu Sans"
GUIDE = "https://github.com/Alexander291938937/Flo-EMU/blob/main/docs/python.md"

# Icone su una griglia 24 x 24.
ICONS = {
    "cpu": [(5, 5, 19, 5, 19, 19, 5, 19, 5, 5), (9, 9, 15, 9, 15, 15, 9, 15, 9, 9)]
    + [
        (x, y, x + dx, y + dy)
        for k in (9, 15)
        for x, y, dx, dy in ((k, 5, 0, -3), (k, 19, 0, 3), (5, k, -3, 0), (19, k, 3, 0))
    ],
    "tape": [
        (2, 5, 22, 5, 22, 19, 2, 19, 2, 5),
        (6, 19, 7, 17, 17, 17, 18, 19),
        (8, 14, 16, 14),
        (6, 12, 8, 10, 10, 12, 8, 14, 6, 12),
        (14, 12, 16, 10, 18, 12, 16, 14, 14, 12),
    ],
    "disk": [
        (3, 3, 18, 3, 21, 6, 21, 21, 3, 21, 3, 3),
        (7, 3, 7, 10, 16, 10, 16, 3),
        (7, 21, 7, 14, 17, 14, 17, 21),
        (13, 6, 13, 7),
    ],
    "folder": [
        (3, 18, 3, 5, 10, 5, 12, 8, 21, 8, 21, 11),
        (3, 19, 6, 11, 22, 11, 19, 19, 3, 19),
    ],
    "state": [
        (3, 10, 5, 6, 9, 3, 15, 3, 20, 7, 21, 12, 19, 17, 15, 21, 9, 21, 5, 18),
        (3, 5, 3, 11, 9, 11),
        (12, 7, 12, 12, 16, 14),
    ],
    "options": [
        (3, 6, 21, 6),
        (3, 12, 21, 12),
        (3, 18, 21, 18),
        (8, 4, 8, 8),
        (16, 10, 16, 14),
        (8, 16, 8, 20),
    ],
    "full": [
        (3, 9, 3, 3, 9, 3),
        (15, 3, 21, 3, 21, 9),
        (21, 15, 21, 21, 15, 21),
        (9, 21, 3, 21, 3, 15),
    ],
    "sound": [
        (3, 9, 7, 9, 12, 5, 12, 19, 7, 15, 3, 15, 3, 9),
        (16, 9, 18, 12, 16, 15),
        (19, 6, 22, 12, 19, 18),
    ],
    "keys": [(2, 5, 22, 5, 22, 19, 2, 19, 2, 5), (8, 16, 16, 16)]
    + [(x, y, x + 1, y) for x in (6, 10, 14, 18) for y in (9, 12)],
    "joy": [
        (7, 6, 17, 6, 20, 8, 22, 18, 19, 19, 15, 15, 9, 15, 5, 19, 2, 18, 4, 8, 7, 6),
        (6, 10, 10, 10),
        (8, 8, 8, 12),
        (15, 11, 16, 11),
        (18, 9, 19, 9),
    ],
    "pause": [(8, 5, 8, 19), (16, 5, 16, 19)],
    "play": [(7, 4, 20, 12, 7, 20, 7, 4)],
    "lab": [
        (9, 3, 15, 3),
        (10, 3, 10, 10, 4, 21, 20, 21, 14, 10, 14, 3),
        (8, 14, 16, 14),
    ],
    "screen": [(2, 4, 22, 4, 22, 17, 2, 17, 2, 4), (8, 21, 16, 21), (12, 17, 12, 21)],
    "menu": [(3, y, 21, y) for y in (6, 12, 18)],
    "switch": [(3, 8, 20, 8, 16, 4), (21, 16, 4, 16, 8, 20)],
}


class Console:
    def __init__(self, desktop, menus):
        self.d = desktop
        root = desktop.root
        style = ttk.Style(root)
        if "clam" in style.theme_names():
            style.theme_use("clam")
        style.configure(".", background=PAPER, foreground=INK, font=(FONT, 10))
        style.configure(
            "TButton",
            background=CREAM,
            bordercolor="#bdbbb0",
            padding=(6, 6),
            font=(FONT, 10, "bold"),
        )
        style.map("TButton", background=[("pressed", MINT), ("active", "#def6e5")])
        style.configure("TNotebook", background=DARK, borderwidth=0)
        style.configure(
            "TNotebook.Tab",
            background=KEY,
            foreground=CREAM,
            padding=(14, 9),
            font=(FONT, 10, "bold"),
        )
        style.map(
            "TNotebook.Tab",
            background=[("selected", MINT)],
            foreground=[("selected", INK)],
        )
        style.configure("TEntry", fieldbackground=CREAM)
        root.option_add("*Toplevel.background", PAPER)
        self.menus = menus
        self.tab = self.medium = self.option = 0
        self.focus = -1
        self.target = None
        self.cache = None
        self.full = False
        self.feedback = ""
        self.feedback_timer = None
        self.s = 1
        self.x = self.y = 0
        self.c = tk.Canvas(root, bg=PAPER, highlightthickness=0, bd=0)
        self.c.pack(fill="both", expand=True)
        scale = min(
            1,
            (root.winfo_screenwidth() - 32) / 1160,
            (root.winfo_screenheight() - 100) / 800,
        )
        root.geometry(f"{int(1160*scale)}x{int(800*scale)}")
        root.minsize(min(800, int(1160 * scale)), min(552, int(800 * scale)))
        self.c.bind("<Configure>", self.resize)
        self.c.bind("<Motion>", self.motion)
        self.c.bind("<Leave>", lambda e: self.highlight(None))
        self.c.bind("<Button-1>", self.choose)
        root.bind("<Tab>", lambda e: self.navigate(1))
        root.bind("<Shift-Tab>", lambda e: self.navigate(-1))
        root.bind("<Escape>", self.escape)
        root.bind("<F10>", lambda e: self.popup(menus, 1000, 54))
        self.buttons = []
        self.photo = None
        self.image_key = None

    def resize(self, e):
        self.s = min(e.width / 1160, e.height / 800)
        self.x = (e.width - self.s * 1160) / 2
        self.y = (e.height - self.s * 800) / 2
        self.cache = None
        self.render()

    def xy(self, x, y):
        return round(self.x + self.s * x), round(self.y + self.s * y)

    def rect(self, x, y, w, h, fill, r=6):
        pts = [
            x + r,
            y,
            x + w - r,
            y,
            x + w,
            y,
            x + w,
            y + r,
            x + w,
            y + h - r,
            x + w,
            y + h,
            x + w - r,
            y + h,
            x + r,
            y + h,
            x,
            y + h,
            x,
            y + h - r,
            x,
            y + r,
            x,
            y,
        ]
        return self.c.create_polygon(
            *[v for i in range(0, len(pts), 2) for v in self.xy(*pts[i : i + 2])],
            smooth=True,
            fill=fill,
            outline="",
        )

    def label(
        self, x, y, text, size=15, color=INK, bold=False, anchor="w", mono=False, **kw
    ):
        return self.c.create_text(
            *self.xy(x, y),
            text=text,
            fill=color,
            anchor=anchor,
            font=(
                "Consolas" if mono else FONT,
                -max(9, round(size * self.s)),
                "bold" if bold else "normal",
            ),
            **kw,
        )

    def line(self, x, y, x2, y2, color, width=1):
        self.c.create_line(
            *self.xy(x, y), *self.xy(x2, y2), fill=color, width=max(1, self.s * width)
        )

    def icon(self, name, x, y, color, size=19):
        for path in ICONS[name]:
            points = [
                v
                for i in range(0, len(path), 2)
                for v in self.xy(
                    x + (path[i] - 12) * size / 24, y + (path[i + 1] - 12) * size / 24
                )
            ]
            self.c.create_line(
                *points,
                fill=color,
                width=max(1.2, self.s * 1.7),
                capstyle="round",
                joinstyle="round",
            )

    def button(
        self, x, y, w, h, text, fn, bg=KEY, fg=CREAM, ico=None, stack=False, size=14
    ):
        box = self.rect(x, y, w, h, bg, 5)
        if fn:
            self.buttons.append((x, y, w, h, fn, box, bg, text))
        else:
            fg = "#98a39c"
        cx = x + w / 2
        cy = y + h / 2
        if ico:
            self.icon(
                ico,
                cx if stack or not text else x + 19,
                cy - 11 if stack else cy,
                fg,
                22 if stack else 18,
            )
        if text:
            self.label(
                cx + (10 if ico and not stack else 0),
                cy + (14 if stack else 0),
                text,
                size,
                fg,
                True,
                "center",
            )
        return box

    def highlight(self, index):
        if self.target == index:
            return
        if self.target is not None:
            *_, box, bg, _ = self.buttons[self.target]
            self.c.itemconfigure(box, fill=bg, outline="")
        self.target = index
        if index is not None:
            *_, box, bg, _ = self.buttons[index]
            self.c.itemconfigure(
                box, outline="#de844a" if bg in (CREAM, PAPER, MINT) else MINT, width=2
            )
        self.c.configure(cursor="hand2" if index is not None else "")

    def locate(self, e):
        if self.full:
            return None
        a, b = (e.x - self.x) / self.s, (e.y - self.y) / self.s
        for i, (x, y, w, h, *_) in enumerate(self.buttons):
            if x <= a < x + w and y <= b < y + h:
                return i

    def motion(self, e):
        if self.focus < 0:
            self.highlight(self.locate(e))

    def choose(self, e):
        self.focus = -1
        self.d.root.focus_set()
        i = self.locate(e)
        if i is not None:
            self.invoke(i)
        else:
            self.highlight(None)

    def invoke(self, i):
        fn = self.buttons[i][4]
        self.focus = -1
        self.highlight(None)
        self.d.action(fn)

    def navigate(self, delta):
        if self.buttons and not self.full:
            self.focus = (
                (self.focus + delta) % len(self.buttons)
                if self.focus >= 0
                else (0 if delta > 0 else len(self.buttons) - 1)
            )
            self.highlight(self.focus)
        return "break"

    def escape(self, e):
        if self.full:
            self.d.fullscreen()
        elif self.focus >= 0:
            self.focus = -1
            self.highlight(None)
        else:
            return self.d.press(e)
        return "break"

    def popup(self, menu, x, y):
        ox, oy = self.xy(x, y)
        self.d.root.after_idle(
            menu.tk_popup, self.c.winfo_rootx() + ox, self.c.winfo_rooty() + oy
        )
        return "break"

    def select(self, tab, medium=None):
        self.tab = tab
        if medium is not None:
            self.medium = medium

    def open_tape(self):
        self.select(1, 0)
        self.d.k7(None)

    def change_model(self):
        d = self.d
        if hasattr(self, "model_menu"):
            self.model_menu.destroy()
        menu = self.model_menu = tk.Menu(d.root, tearoff=False)
        for label, fn in [
            ("Apri ROM PC128, MO6 o MO5NR\u2026", d.open_rom),
            ("Nuova finestra", d.new_window),
            ("DCMOTO esterno (Windows)", d.external),
            ("Demo senza ROM", lambda: d.replace(None)),
        ]:
            menu.add_command(label=label, command=lambda f=fn: d.action(f))
        self.popup(menu, 890, 121)

    def header(self):
        d = self.d
        self.rect(0, 0, 1160, 65, "#dbd8cb", 0)
        self.line(0, 64, 1160, 64, "#b6b4a9")
        for i in range(3):
            self.line(28 + i * 9, 43, 35 + i * 9, 21, RED, 6)
        self.label(70, 31, "Flo-", 27, INK, True)
        self.label(123, 31, "EMU", 26)
        for i in range(208, 607, 9):
            self.line(i, 24, i, 40, "#85867d", 3)
        self.icon("screen", 643, 32, RED)
        self.label(659, 32, "Emulatore", 15, RED, True)
        self.line(626, 63, 742, 63, RED, 3)
        for x, w, text, fn, ico in [
            (753, 135, "Laboratorio", lambda: labs.open_labs(d), "lab"),
            (896, 81, "Guida", lambda: webbrowser.open(GUIDE), None),
            (
                981,
                156,
                "Altri comandi",
                lambda: self.popup(self.menus, 956, 56),
                "menu",
            ),
        ]:
            self.button(x, 11, w, 42, text, fn, "#dbd8cb", INK, ico)
        self.label(26, 101, PROFILES[d.pc.model]["title"], 26, INK, True)
        self.button(
            958, 82, 176, 39, "Cambia sistema", self.change_model, CREAM, INK, "switch"
        )
        self.label(
            26,
            774,
            "FLO-EMU  /  PYTHON  " + __version__,
            13,
            "#5c635a",
            True,
            mono=True,
        )
        self.readout = self.label(1134, 774, "", 13, "#495248", True, "e", True)

    def monitor(self):
        d = self.d
        self.rect(26, 141, 676, 611, "#aeac9e", 16)
        self.rect(26, 138, 676, 610, "#d9d7ca", 16)
        self.rect(46, 161, 10, 10, "#d93117" if d.running else "#89877a", 5)
        self.label(
            66,
            166,
            "IN ESECUZIONE" if d.running else "IN PAUSA",
            14,
            INK,
            True,
            mono=True,
        )
        for x in range(415, 485, 6):
            self.line(x, 160, x, 172, "#787a70", 2)
        for i, name in enumerate(("Piatto", "Vintage")):
            selected = d.fx.get() == bool(i)
            self.button(
                511 + 87 * i,
                149,
                86,
                34,
                name,
                lambda k=i: self.set_look(k),
                DARK if selected else CREAM,
                MINT if selected else INK,
            )
        self.rect(42, 193, 644, 493, "#252723", 13)
        self.rect(51, 201, 626, 477, "#090a0d", 22 if d.fx.get() else 2)
        self.display = self.c.create_image(*self.xy(364, 439))
        for x, w, text, fn, ico, active in [
            (
                43,
                132,
                "Pausa" if d.running else "Riprendi",
                d.toggle,
                "pause" if d.running else "play",
                False,
            ),
            (
                182,
                154,
                "Disattiva audio" if d.speaker else "Attiva audio",
                d.sound,
                "sound",
                bool(d.speaker),
            ),
            (343, 136, "Tastiera", d.keyboard, "keys", False),
            (486, 140, "Joystick", d.joystick_window, "joy", False),
            (633, 52, "", d.fullscreen, "full", True),
        ]:
            self.rect(x, 700, w, 41, "#a3a195")
            self.button(
                x,
                698,
                w,
                41,
                text,
                fn,
                DARK if active else CREAM,
                MINT if active else INK,
                ico,
            )

    def set_look(self, k):
        if bool(k) != self.d.fx.get():
            self.d.filter()

    def row(self, y, items, primary=-1, h=42):
        w = (366 - 8 * (len(items) - 1)) / len(items)
        for i, (text, fn) in enumerate(items):
            accent = i == primary and fn
            self.button(
                746 + i * (w + 8),
                y,
                w,
                h,
                text,
                fn,
                MINT if accent else KEY,
                INK if accent else CREAM,
                size=14 if len(items) < 3 else 13,
            )

    def title(self, y, text):
        self.label(746, y, text, 20, CREAM, True)

    def note(self, y, text):
        self.label(746, y, text, 15, DIM, anchor="nw", width=round(363 * self.s))

    def panel(self):
        d = self.d
        self.rect(724, 138, 410, 614, DARK, 15)
        self.rect(724, 138, 410, 76, "#1b221f", 14)
        for i, (text, ico) in enumerate(
            [
                ("Avvio", "cpu"),
                ("Supporti", "tape"),
                ("Stati", "state"),
                ("Opzioni", "options"),
            ]
        ):
            selected = i == self.tab
            x = 726 + i * 101.5
            self.button(
                x,
                140,
                101,
                72,
                text,
                lambda k=i: self.select(k),
                "#314239" if selected else "#1b221f",
                MINT if selected else DIM,
                ico,
                True,
            )
            if selected:
                self.line(x, 213, x + 101, 213, MINT, 3)
        (self.start, self.supports, self.states, self.preferences)[self.tab]()
        self.rect(746, 685, 366, 46, BLACK)
        self.info = self.label(758, 708, "", 14, MINT, True)

    def start(self):
        d = self.d
        name = PROFILES[d.pc.model]["short"]
        if not d.pc._rom:
            self.title(251, "Avvia il computer")
            self.note(278, "Per avviare il " + name + " serve la ROM di sistema.")
            self.label(747, 329, "1.", 15, MINT, True, mono=True)
            self.label(774, 329, "Estrai la ROM dall\u2019archivio ZIP.", 15, CREAM)
            self.label(747, 360, "2.", 15, MINT, True, mono=True)
            self.label(
                774,
                360,
                "Seleziona il file " + PROFILES[d.pc.model]["file"] + ".",
                15,
                CREAM,
            )
            self.row(389, [("Apri ROM " + name, d.open_rom)], 0, 47)
            self.note(450, "Puoi anche selezionare due chip da 32 KiB.")
            self.row(487, [("Esplora la demo", lambda: self.show_menu("Demo", 487))])
        else:
            self.title(251, PROFILES[d.pc.model]["title"])
            self.note(281, "Scegli il BASIC oppure riavvia il sistema.")
            self.row(
                321,
                [("Avvia BASIC 128", d.basic), ("Avvia BASIC 1.0", lambda: d.basic(2))],
                0,
            )
            self.row(375, [("Riavvia " + name, d.restart)])
            self.row(429, [("Cambia ROM", d.open_rom), ("Ricorda ROM", d.remember)])
            self.row(487, [("Passa alla demo", lambda: d.replace(None))])
        self.line(746, 548, 1112, 548, "#4b5950")
        self.button(
            746,
            550,
            366,
            46,
            "Gestisci ROM e cartucce",
            lambda: self.select(1, 2),
            DARK,
        )
        self.label(1096, 573, "+", 21, MINT, True)
        self.line(746, 597, 1112, 597, "#4b5950")
        for i, (name, ico, fn) in enumerate(
            [
                ("Apri nastro", "folder", self.open_tape),
                ("Floppy", "disk", lambda: self.select(1, 1)),
                ("Registratore", "tape", lambda: self.select(1, 0)),
            ]
        ):
            self.button(
                746 + i * 124, 611, 118, 60, name, fn, "#37423c", MINT, ico, True, 13
            )

    def show_menu(self, name, y):
        for i in range(self.menus.index("end") + 1):
            if self.menus.entrycget(i, "label") == name:
                return self.popup(
                    self.menus.nametowidget(self.menus.entrycget(i, "menu")), 752, y
                )

    def supports(self):
        d = self.d
        bus = d.pc._bus
        self.row(
            236,
            [
                (name, lambda k=i: self.select(1, k))
                for i, name in enumerate(("Cassetta", "Floppy", "ROM / BigRom"))
            ],
            self.medium,
        )
        if self.medium == 0:
            self.title(313, "Registratore")
            self.time = self.label(1111, 313, "", 16, MINT, True, "e", True)
            self.button(746, 342, 366, 116, "", self.open_tape, "#494a44")
            self.rect(758, 352, 342, 32, "#f1ebdb", 2)
            self.rect(758, 381, 342, 4, "#be472b", 0)
            self.label(
                768,
                367,
                (
                    (d.tape_name or "Cassetta inserita")[:35]
                    if bus.wave
                    else "Apri cassetta K7 o WAV"
                ),
                15,
                INK,
                True,
                mono=True,
            )
            self.rect(809, 394, 240, 54, "#161a18", 27)
            for x in (837, 1021):
                for radius, color in [(21, "#ccc9bb"), (13, "#777773"), (7, "#232722")]:
                    self.c.create_oval(
                        *self.xy(x - radius, 421 - radius),
                        *self.xy(x + radius, 421 + radius),
                        fill=color,
                        outline="",
                    )
            self.row(
                471,
                [
                    (
                        "Riavvolgi",
                        (
                            (lambda: d.stop_tape(True))
                            if bus.wave and not bus.recorder
                            else None
                        ),
                    ),
                    ("Play", d.pc.play if bus.wave and not bus.recorder else None),
                    ("Stop", d.stop_tape if bus.wave or bus.recorder else None),
                ],
                1,
            )
            self.row(
                523,
                [
                    ("Registra", d.pc.record if not bus.recorder else None),
                    ("Esporta K7", d.export_tape if bus.wave or bus.recorder else None),
                ],
            )
            self.row(
                575, [("Avvia nastro BASIC 1.0", d.run_tape if bus.wave else None)]
            )
            self.note(
                632,
                (
                    "Premi sul nastro per sostituirlo."
                    if bus.wave
                    else "Premi sulla cassetta per scegliere il file."
                ),
            )
        elif self.medium == 1:
            self.title(317, "Floppy disk")
            self.note(
                352,
                "Seleziona il controller cd90-640.rom e poi l\u2019immagine FD o SAP.",
            )
            self.row(424, [("Apri floppy FD / SAP", d.disk)], 0)
            self.row(
                480,
                (
                    [("Elenca file", lambda: d.type_text("DIR\n"))]
                    if bus.disk
                    else [
                        ("Crea disco vuoto", lambda: d.store(".fd", media.blank_disk()))
                    ]
                ),
            )
            self.row(536, [("Esporta FD", d.export if bus.disk else None)])
            self.note(
                602,
                (
                    "Modifiche da esportare."
                    if d.pc.disk_dirty
                    else "Disco inserito." if bus.disk else "Lettore vuoto."
                ),
            )
        else:
            self.title(317, "ROM e cartucce")
            self.row(351, [("Apri ROM di sistema", d.open_rom)], 0)
            self.row(403, [("Cartuccia standard", lambda: d.cart("cart"))])
            self.note(474, "BigRom da 512 KiB \u00b7 Ordine dei banchi")
            self.row(
                508,
                [("Flash", lambda: d.cart("flash")), ("CPU", lambda: d.cart("cpu"))],
            )
            self.row(565, [("Espelli supporti e riavvia", d.eject)])
            self.row(
                620,
                [
                    (
                        "Dimentica percorso ROM",
                        lambda: d.bookmark.unlink(missing_ok=True),
                    )
                ],
            )

    def states(self):
        d = self.d
        self.title(251, "Stato della sessione")
        self.note(280, "Salva una copia sul computer per riprendere da qui.")
        self.row(
            337,
            [
                ("Salva stato", lambda: d.slot(True)),
                ("Ripristina stato", lambda: d.slot(False)),
            ],
            0,
        )
        self.row(
            389,
            [("Indietro di 1 s", lambda: d.back(50)), ("Indietro di 5 frame", d.back)],
        )
        self.title(473, "File .state")
        self.row(504, [("Apri .state", d.restore), ("Esporta .state", d.save)])
        self.row(556, [("Esporta con password", lambda: d.save(True))])
        self.note(
            621,
            "Per il ripristino usa la stessa ROM e gli stessi supporti della sessione salvata.",
        )

    def preferences(self):
        d = self.d
        self.row(
            236,
            [
                (text, lambda k=i: setattr(self, "option", k))
                for i, text in enumerate(("Video", "Audio", "Comandi"))
            ],
            self.option,
        )
        if self.option == 0:
            self.title(313, "Aspetto del monitor")
            self.row(
                346,
                [
                    ("Piatto", lambda: self.set_look(0)),
                    ("Vintage", lambda: self.set_look(1)),
                ],
                int(d.fx.get()),
            )
            self.row(
                399,
                [
                    ("Regolazioni CRT", d.settings),
                    ("Scene demo", lambda: self.show_menu("Demo", 399)),
                ],
            )
        elif self.option == 1:
            self.title(313, "Altoparlante")
            self.row(
                346, [("Disattiva audio" if d.speaker else "Attiva audio", d.sound)], 0
            )
            self.row(399, [("Volume e ascolto del nastro", d.settings)])
        else:
            self.title(313, "Tastiera e joystick")
            self.row(
                346,
                [("Incolla testo", d.paste), ("Configura tasti", d.joystick_window)],
            )
            self.row(
                399,
                [
                    ("Scollega gamepad" if d.pad else "Collega gamepad", d.gamepad),
                    ("Regolazioni", d.settings),
                ],
            )
        self.title(482, "Catture e debug")
        self.row(
            512,
            [
                ("Foto PNG", d.capture),
                ("Registra GIF", lambda: d.record_video(".gif")),
                ("Video WebM", lambda: d.record_video(".webm")),
            ],
        )
        self.row(565, [("Termina registrazione", d.finish if d.movie else None)])
        self.row(618, [("Un fotogramma", d.single), ("Debug \u00b7 F12", d.debug)])

    def announce(self, text):
        if self.feedback_timer:
            self.d.root.after_cancel(self.feedback_timer)
        self.feedback = text
        self.feedback_timer = self.d.root.after(3200, self.clear_feedback)

    def clear_feedback(self):
        self.feedback = ""
        self.feedback_timer = None
        self.render()

    def render(self):
        d = self.d
        if d.pc._closed or not hasattr(d, "image"):
            return
        bus = d.pc._bus
        key = (
            self.tab,
            self.medium,
            self.option,
            self.full,
            d.pc,
            d.running,
            d.fx.get(),
            bool(d.speaker),
            bool(d.pad),
            bool(d.movie),
            bool(bus.wave),
            bool(bus.disk),
            d.pc.disk_dirty,
            bool(bus.recorder),
            d.tape_name,
        )
        if key != self.cache:
            self.cache = key
            self.focus = -1
            self.target = None
            self.buttons.clear()
            self.c.delete("all")
            self.c.configure(bg="black" if self.full else PAPER, cursor="")
            if self.full:
                self.display = self.c.create_image(*self.xy(580, 400))
            else:
                self.header()
                self.monitor()
                self.panel()
        if not self.full:
            self.c.itemconfigure(self.readout, text=d.status.get())
            name = (
                d.source
                if d.source != "Demo"
                else "Demo \u00b7 "
                + (
                    "Tramonto"
                    if d.pc.demo_mode == 123
                    else "Modo " + str(d.pc.demo_mode)
                )
            )
            message = (
                "Registrazione nastro"
                if bus.recorder
                else (
                    "Nastro in lettura"
                    if bus.playing
                    else "Registrazione video" if d.movie else name
                )
            )
            message = self.feedback or message
            self.c.itemconfigure(
                self.info,
                text=(
                    message
                    if len(message) < 42
                    else message[:22] + "\u2026" + message[-17:]
                ),
            )
            if self.tab == 1 and self.medium == 0:
                secs = bus.position // 1000000
                self.c.itemconfigure(self.time, text=f"{secs//60:02}:{secs%60:02}")
        if self.full:
            width = max(1, min(self.c.winfo_width(), self.c.winfo_height() * 8 // 5))
            height = max(1, width * 5 // 8)
        else:
            width = max(10, round(620 * self.s))
            height = max(10, round(465 * self.s))
        if self.image_key != (d.image, width, height):
            self.image_key = (d.image, width, height)
            try:
                from PIL import Image, ImageTk

                im = Image.frombytes("RGB", d.frame_size, d.frame)
                im = im.resize(
                    (width, height),
                    (
                        Image.Resampling.BILINEAR
                        if d.fx.get()
                        else Image.Resampling.NEAREST
                    ),
                )
                self.photo = ImageTk.PhotoImage(im)
            except ImportError:
                # Ridimensionamento razionale senza librerie esterne.
                from fractions import Fraction

                sx = max(Fraction(1, 18), Fraction(width, 640).limit_denominator(18))
                sy = max(Fraction(1, 18), Fraction(height, 400).limit_denominator(18))
                self.photo = tk.PhotoImage(width=width, height=height)
                self.photo.tk.call(
                    str(self.photo),
                    "copy",
                    str(d.image),
                    "-zoom",
                    sx.numerator,
                    sy.numerator,
                    "-subsample",
                    sx.denominator,
                    sy.denominator,
                )
        self.c.itemconfigure(self.display, image=self.photo)
