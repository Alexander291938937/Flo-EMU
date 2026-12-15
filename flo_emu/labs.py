"""Laboratori nativi e ispezione della sessione corrente."""

import tkinter as tk
from tkinter import ttk, messagebox
from .profiles import CONTACTS, REGIONS, REGISTERS, PROGRAMS
from .bus import Bus
from .media import Cartridge
from .cpu import Cpu6809


def hex_value(text, maximum=65535):
    n = int(text.strip().removeprefix("$"), 16)
    if not 0 <= n <= maximum:
        raise ValueError("Valore fuori intervallo")
    return n


def choices(parent, items, callback):
    row = ttk.Frame(parent)
    row.pack(fill="x", pady=6)
    for name in items:
        ttk.Button(row, text=name, command=lambda n=name: callback(n)).pack(side="left")


def output(parent):
    label = ttk.Label(parent, justify="left", font=("Consolas", 11), wraplength=725)
    label.pack(anchor="w", pady=10)
    return lambda text: label.configure(text=text)


def memory(tab):
    row = ttk.Frame(tab)
    row.pack(anchor="w")
    address = tk.StringVar(value="6000")
    page = tk.IntVar(value=2)
    plane = tk.IntVar(value=0)
    ttk.Label(row, text="Indirizzo HEX").pack(side="left")
    entry = ttk.Entry(row, textvariable=address, width=8)
    entry.pack(side="left")
    for title, var, maximum in [("Pagina RAM", page, 7), ("Piano video", plane, 1)]:
        ttk.Label(row, text=title).pack(side="left", padx=5)
        ttk.Spinbox(
            row,
            textvariable=var,
            from_=0,
            to=maximum,
            width=4,
            command=lambda: lookup(),
        ).pack(side="left")
    ttk.Button(row, text="Cerca", command=lambda: lookup()).pack(side="left")
    for start, end, name, _ in REGIONS:
        ttk.Button(
            tab,
            text=f"${start:04X} - ${end:04X}   {name}",
            command=lambda a=start: lookup(a),
        ).pack(fill="x")
    show = output(tab)

    def lookup(selected=None):
        if selected is not None:
            address.set(f"{selected:04X}")
        try:
            a = hex_value(address.get())
            if not 0 <= page.get() <= 7 or plane.get() not in (0, 1):
                raise ValueError()
        except (ValueError, tk.TclError):
            return show("Verifica indirizzo, pagina e piano.")
        _, _, title, details = next(r for r in REGIONS if r[0] <= a <= r[1])
        bus = Bus(None)
        bus.sys1 = 16
        bus.page = page.get()
        bus.port_a.ddr = 1
        bus.port_a.latch = plane.get()
        text = f"{title}\n{details}"
        if a < 40960:
            text += f"\nRAM fisica ${bus.ram_offset(a):05X}"
        if a in REGISTERS:
            text += "\n" + " | ".join(REGISTERS[a])
        show(text)

    entry.bind("<Return>", lambda e: lookup())
    lookup()


def registers(tab):
    grid = ttk.Frame(tab)
    grid.pack(fill="x")
    show = output(tab)

    def select(addr):
        name, read, write = REGISTERS[addr]
        show(f"${addr:04X}   {name}\n\nLettura  {read}\n\nScrittura  {write}")

    for i, (addr, (text, *_)) in enumerate(REGISTERS.items()):
        ttk.Button(
            grid,
            text=f"${addr:04X}   {text}",
            width=42,
            command=lambda a=addr: select(a),
        ).grid(row=i // 2, column=i % 2, sticky="ew")
    select(0xA7DA)


def matrix(parent, model, press=None):
    grid = ttk.Frame(parent)
    grid.pack(pady=5)
    show = output(parent)

    def select(r, c):
        show(
            f"Riga {r}   Colonna {c}   PA3 = {int(r!=8)}   PB6..PB1 = ${(c<<4)|((r&7)<<1):02X}   PB7 attivo basso"
        )

    for r, row in enumerate(CONTACTS[model]):
        for c, name in enumerate(row):
            if name is None:
                continue
            key = ttk.Button(
                grid, width=9, text=name, command=lambda i=r, j=c: select(i, j)
            )
            key.grid(row=r, column=c)
            if press:
                key.bind("<ButtonPress-1>", lambda e, i=r, j=c: press(i, j, True))
                key.bind("<ButtonRelease-1>", lambda e, i=r, j=c: press(i, j, False))
    select(3, 5)


def bus_lab(tab):
    instructions = {
        "Palette": "Leggi due volte e osserva l'indice.",
        "RAM": "Scrivi 05 e osserva la pagina a $6000.",
        "Standard": "Leggi $BFFE, poi ispeziona il banco.",
        "BigRom": "Scrivi a $FFF1 per il banco 17 o $FFFF per il 31.",
        "Tastiera": "Leggi PB7, poi scrivi $54 e rileggi.",
    }
    address = tk.StringVar()
    data = tk.StringVar()
    guide = tk.StringVar()
    history = []
    bus = None

    def prepare(name):
        nonlocal bus
        bus = Bus(None)
        history.clear()
        guide.set(instructions[name])
        a, v = 0xA7DA, 0x3A
        if name == "Palette":
            for port, val in [(219, 10), (218, 58), (218, 7), (219, 10)]:
                bus.write(0xA700 + port, val)
        elif name == "RAM":
            bus.write(0xA7E7, 16)
            for i in range(8):
                bus.write(0xA7E5, i)
                bus.write(0x6000, 128 + i)
            bus.write(0xA7E5, 2)
            a, v = 0xA7E5, 5
        elif name == "Tastiera":
            for i, val in enumerate([8, 127, 4, 4, 8, 86]):
                bus.write(0xA7C0 + i % 4, val)
            bus.keys[3] = 32
            a, v = 0xA7C1, 84
        else:
            big = name == "BigRom"
            bus.cartridge = Cartridge(
                b"".join(bytes([i]) * 16384 for i in range(32 if big else 4)),
                "flash" if big else "cart",
            )
            a, v = (0xFFF1 if big else 0xBFFE), 0
        address.set(f"{a:04X}")
        data.set(f"{v:02X}")
        action("Ispeziona")

    def action(name):
        try:
            a = hex_value(address.get())
            if name == "Scrivi":
                v = hex_value(data.get(), 255)
                bus.write(a, v)
            else:
                v = bus.read(a) if name == "Leggi" else bus.peek(a)
        except ValueError:
            return show("Indirizzo o byte non valido")
        history.insert(0, f"{bus.cycles:5}   {name:12} ${a:04X}   ${v:02X}")
        del history[8:]
        show(
            f"Banco {bus.cartridge.bank if bus.cartridge else '-'}    Indice palette {bus.index}    Pagina {bus.page}    $6000 = ${bus.peek(24576):02X}    PB7 = {bus.peek(0xa7c1)>>7}\n\nCicli   Operazione   Indirizzo  Byte\n"
            + "\n".join(history)
        )

    choices(tab, instructions, prepare)
    ttk.Label(tab, textvariable=guide).pack()
    for title, var in [("Indirizzo HEX", address), ("Byte HEX", data)]:
        ttk.Label(tab, text=title).pack(anchor="w")
        ttk.Entry(tab, textvariable=var).pack(anchor="w")
    choices(tab, ["Ispeziona", "Leggi", "Scrivi"], action)
    show = output(tab)
    prepare("Palette")


def cpu_lab(tab):
    cpu = None
    lines = {}

    def load(name):
        nonlocal cpu
        bus = Bus(None)
        cpu = Cpu6809(bus)
        cpu.pc = 8192
        bus.cycles = 0
        lines.clear()
        pos = 8192
        for code, op, note in PROGRAMS[name]:
            lines[pos] = (op, note)
            for value in code:
                bus.ram[bus.ram_offset(pos)] = value
                pos += 1
        current.set(name)
        run(0)

    def run(count):
        for _ in range(count):
            if cpu.wait != "running" or cpu.pc not in lines:
                break
            cpu.step()
        bus = cpu.bus
        trace = "\n".join(
            f"{'>' if pc==cpu.pc else ' '} ${pc:04X}   {op}"
            for pc, (op, _) in lines.items()
        )
        show(
            trace
            + "\n\n"
            + lines.get(cpu.pc, ("", "Fine della prova"))[1]
            + f"\n\nPC={cpu.pc:04X}   A={cpu.a:02X} B={cpu.b:02X} X={cpu.x:04X} S={cpu.s:04X} CC={cpu.cc:08b}   Cicli={bus.cycles}\nRAM $2100 = ${bus.peek(0x2100):02X}    BGR 5 = ${bus.palette[11]:X}{bus.palette[10]:02X}  Indice = ${bus.index:02X}"
        )

    current = tk.StringVar()
    choices(tab, PROGRAMS, load)
    choices(
        tab,
        ["Passo", "Esegui", "Reset"],
        lambda name: (
            load(current.get())
            if name == "Reset"
            else run(1 if name == "Passo" else 100)
        ),
    )
    show = output(tab)
    load("Somma")


def open_labs(desktop):
    window = tk.Toplevel(desktop.root)
    window.title("Flo-EMU | Laboratorio")
    book = ttk.Notebook(window)
    book.pack(fill="both", expand=True)
    for name, build in [
        ("Memoria", memory),
        ("Registri I/O", registers),
        ("Matrice tasti", lambda t: matrix(t, desktop.pc.model)),
        ("Bus", bus_lab),
        ("CPU", cpu_lab),
    ]:
        tab = ttk.Frame(book, padding=14)
        book.add(tab, text=name)
        build(tab)
    window.minsize(790, 520)
