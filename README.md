# Flo-EMU · Florenzi Emulator

**Emulatore dell’Olivetti Prodest PC128 in Python puro** per chi sviluppa programmi 6809, debugger e strumenti di analisi. Controlla la CPU da uno script, leggi la memoria e riproduci una sequenza di tasti. Il motore gira nello stesso processo Python e usa solo la libreria standard.

[Scarica v0.3.1](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.3.1) · [API Python](docs/python.md) · [Apri nel browser](https://alexander291938937.github.io/Flo-EMU/) · [Novità](CHANGELOG.md)

![Console Python con la demo Tramonto e i comandi di avvio](docs/desktop.png)

## Avvio desktop

Scarica [Flo-EMU Desktop](https://github.com/Alexander291938937/Flo-EMU/releases/download/v0.3.1/Flo-EMU-Desktop-0.3.1.zip), estrai lo ZIP e apri **Flo-EMU.pyw** su Windows. In alternativa esegui `python -m flo_emu` dalla cartella estratta. Servono Python 3.10+ e Tkinter. Puoi provare la demo oppure aprire `pc128.rom` e scegliere **BASIC 128**.

La [guida Python](docs/python.md) spiega come usare cassette, cartucce standard e BigRom, floppy FD/SAP e salvataggi .state. Per audio, gamepad, filtri CRT, registrazioni e cifratura installa gli extra con `python -m pip install ".[desktop]"` dalla cartella estratta. Anche con gli extra, Flo-EMU gira senza browser e senza Node.js.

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
