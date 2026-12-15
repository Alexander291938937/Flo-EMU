if __name__ == "__main__":
    # Flo-EMU - Windows, Python 3, DCMOTO 2026.01.01
    import ctypes as c, subprocess, time, tempfile, shutil, pathlib
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox

    models = {
        632: "PC128 Olivetti",
        621: "MO5 v1.0",
        622: "MO5 v1.1",
        623: "MO5 v2.1",
        624: "MO5 QW",
        625: "MO5E",
        626: "MO5E DE",
        627: "MO5 OS9",
        633: "MO5 N",
        628: "MO5NR",
        629: "MO6 serie U",
        630: "MO6 serie V",
        631: "MO6 serie W",
        634: "MO6 OS9",
        635: "T9000",
        636: "TO7",
        637: "TO7 QW",
        638: "TO7 DE",
        639: "TO7/70",
        640: "TO7/70 DE",
        642: "TO9",
        643: "TO9 DE",
        644: "TO8",
        645: "TO8D",
        646: "TO8 proto#14",
        647: "TO9+",
        648: "TO9+ OS9",
    }
    selected = 632
    u = c.windll.user32
    cb = c.WINFUNCTYPE(c.c_int, c.c_void_p, c.c_void_p)

    def enum(parent=0):
        a = []

        def add(h, l):
            pid = c.c_uint()
            u.GetWindowThreadProcessId(h, c.byref(pid))
            if pid.value == p.pid:
                b = c.create_unicode_buffer(256)
                u.GetClassNameW(h, b, 256)
                cl = b.value
                u.SendMessageW(h, 13, 256, b)
                a.append((h, cl, b.value, u.GetDlgCtrlID(h)))
            return 1

        u.EnumChildWindows(parent, cb(add), 0)
        return a

    def wait_for(test):
        for _ in range(120):
            if p.poll() is not None:
                raise RuntimeError("DCMOTO chiuso")
            for h, k, t, i in enum():
                if test(h, k, t):
                    return h
            time.sleep(0.1)
        raise RuntimeError("Finestra non trovata. Verifica la versione di DCMOTO.")

    def launch(source, model):
        global p
        with tempfile.TemporaryDirectory(prefix="Flo-EMU-") as d:
            exe = shutil.copy(source, d)
            p = subprocess.Popen([exe], cwd=d)
            try:
                h = wait_for(
                    lambda h, k, t: k == "DCMOTO"
                    or k == "#32770"
                    and u.GetDlgItem(h, 840)
                )
                if u.GetDlgItem(h, 840):
                    u.PostMessageW(h, 16, 0, 0)
                main = wait_for(
                    lambda h, k, t: k == "DCMOTO"
                    and "2026.01.01" in t
                    and u.IsWindowEnabled(h)
                )
                time.sleep(0.4)
                u.PostMessageW(main, 273, 9102, 0)
                dlg = wait_for(lambda h, k, t: k == "#32770" and u.GetDlgItem(h, 632))
                button = next(
                    (
                        h
                        for h, k, t, i in enum(dlg)
                        if i == model and t.strip() == models[model]
                    ),
                    0,
                )
                if not button:
                    raise RuntimeError("Modello non disponibile in questa versione")
                u.SendMessageW(button, 245, 0, 0)
                if not u.SendMessageW(button, 240, 0, 0):
                    raise RuntimeError("Selezione non riuscita")
                u.PostMessageW(u.GetDlgItem(dlg, 1), 245, 0, 0)
            except Exception as e:
                messagebox.showwarning(
                    "Flo-EMU", str(e) + "\nSeleziona il modello manualmente in Options."
                )
            finally:
                p.wait()

    if __name__ == "__main__":
        root = tk.Tk()
        root.title("Flo-EMU - DCMOTO per Windows")
        tk.Label(
            root, text="Scegli il computer da avviare", font=("Segoe UI", 13)
        ).pack(pady=12)
        box = ttk.Combobox(
            root, values=list(models.values()), state="readonly", width=34
        )
        box.current(list(models).index(selected))
        box.pack(padx=30)
        tk.Label(
            root,
            text="Seleziona il tuo DCMOTO 2026.01.01 e conferma il riavvio.\nSessione temporanea. Salva i file fuori dalla cartella temporanea.",
        ).pack(padx=20, pady=12)

        def start():
            path = filedialog.askopenfilename(
                title="Seleziona la tua copia di DCMOTO",
                filetypes=[("DCMOTO", "dcmoto*.exe")],
            )
            if path:
                root.withdraw()
                try:
                    launch(path, list(models)[box.current()])
                except Exception as e:
                    messagebox.showerror("Flo-EMU", str(e))
                root.destroy()

        ttk.Button(root, text="Scegli DCMOTO e avvia", command=start).pack(pady=14)
        root.mainloop()
