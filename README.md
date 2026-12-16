# Flo-EMU · Florenzi Emulator

**Emulatore dell’Olivetti Prodest PC128.** Il desktop Windows nativo usa C++ per il motore 6809E, il bus e la finestra; restano disponibili la libreria Python e l’emulatore web.

[Release v0.4.0](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.0) · [API Python](docs/python.md) · [Apri nel browser](https://alexander291938937.github.io/Flo-EMU/) · [Novità](CHANGELOG.md)

## Avvio desktop

Scarica [Flo-EMU per Windows 64 bit](https://github.com/Alexander291938937/Flo-EMU/releases/download/v0.4.0/Flo-EMU-Windows-x64.exe) e apri il file. Non servono Python, Visual Studio, un compilatore o FFmpeg. La demo Tramonto funziona senza firmware; per BASIC apri la tua ROM PC128.

Il desktop include cassette K7/K5/WAV, cartucce, floppy, salvataggi protetti, audio, gamepad, filtro CRT, screenshot PNG, registrazioni GIF/WebM, debugger e laboratori. Per opzioni e limiti vedi le [note della release](native/RELEASE.md). Il [desktop Python precedente](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.3.1) rimane disponibile; per avviarlo servono Python 3.10+ e Tkinter.

## Installazione

Servono Python 3.10 o successivo e pip. Per installare la versione 0.3.1 dalla release esegui

```sh
python -m pip install https://github.com/Alexander291938937/Flo-EMU/releases/download/v0.3.1/flo_emu-0.3.1-py3-none-any.whl
```

Dalla cartella principale del repository usa `python -m pip install .`. Se hai installato la versione 0.1.0, rimuovila prima con `python -m pip uninstall florenzi128`. Il nuovo pacchetto accetta anche il vecchio import `from florenzi128 import PC128`.

## Esegui le prime tre istruzioni

Questo esempio funziona senza ROM. Carica 21 nell’accumulatore A, somma altri 21 e scrive il risultato in RAM.

```python
from flo_emu import PC128

with PC128() as pc:
    pc.load_program(bytes.fromhex("86 15 8B 15 B7 21 00"), address=0x3000)
    stato = pc.run_until(0x3007)
    print(stato["a"], pc.peek(0x2100))  # 42 42
```

Puoi anche eseguire [examples/somma.py](examples/somma.py). Per lavorare con il firmware usa `PC128("pc128.rom")`. Consulta la [guida Python](docs/python.md) per cassette K7, tastiera, cicli e accessi al bus.

## Sorgenti e compatibilità

| Componente | Funzioni |
| --- | --- |
| [CPU 6809E](flo_emu/cpu.py) | Istruzioni, registri, indirizzamento e interrupt |
| [Bus del PC128](flo_emu/bus.py) | RAM, ROM, porte I/O, matrice della tastiera e temporizzazione |
| [Cassette](flo_emu/tape.py) | Lettura dei blocchi MO, controllo dei dati e avvio dei BIN |
| [API](flo_emu/__init__.py) | Sessioni indipendenti, esecuzione per passi o fotogrammi e arresto a un indirizzo |
| [Desktop](flo_emu/console.py) | Tastiera, joystick, debug 6809, acquisizione video e ripristino locale |
| [Laboratori](flo_emu/labs.py) | Memoria, registri I/O, matrice della tastiera, bus e CPU |
| [Supporti](flo_emu/media.py) | Cartucce, BigRom, FD e SAP |
| [Stati](flo_emu/state.py) | Lettura e scrittura del formato Flo-EMU, protezione con password facoltativa |

Il PC128 resta la macchina principale. Il riconoscimento di ROM MO6 e MO5NR è sperimentale. Gli altri profili DCMOTO richiedono l'applicazione esterna per Windows.

La versione Python 0.3.1 è sperimentale. La finestra visualizza la memoria video al termine del fotogramma. La velocità dipende dal computer. I test di compatibilità riguardano il PC128 e un insieme limitato di programmi.

## Versione browser

[Avvia Flo-EMU Web](https://alexander291938937.github.io/Flo-EMU/). La demo si apre anche senza firmware. Per l’uso offline scarica il file HTML dalla release.

[Modelli e funzioni web](docs/browser.md) · [Guida browser](docs/guida.md) · [Come contribuire](CONTRIBUTING.md) · [Licenza MIT](LICENSE)

Le ROM e le immagini dei programmi sono fornite dall’utente.
