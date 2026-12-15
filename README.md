# Flo-EMU · Florenzi Emulator

**Emulatore dell’Olivetti Prodest PC128 in Python puro** per chi sviluppa programmi 6809, debugger e strumenti di analisi. Controlla la CPU da uno script, leggi la memoria e riproduci una sequenza di tasti. Il motore gira nello stesso processo Python e usa solo la libreria standard.

[Scarica v0.2.0](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.2.0) · [API Python](docs/python.md) · [Apri nel browser](https://alexander291938937.github.io/Flo-EMU/) · [Novità](CHANGELOG.md)

## Installazione

Servono Python 3.10 o successivo e pip. Per installare la versione 0.2.0 dalla release esegui

```sh
python -m pip install https://github.com/Alexander291938937/Flo-EMU/releases/download/v0.2.0/flo_emu-0.2.0-py3-none-any.whl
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

La versione Python 0.2.0 è sperimentale e funziona senza interfaccia grafica. I fotogrammi misurano il tempo emulato. La velocità dipende dal computer. I test di compatibilità riguardano il PC128 e un insieme limitato di programmi.

## Versione browser

Per usare lo schermo, l’audio, i floppy, le cartucce, i salvataggi e i laboratori, [avvia Flo-EMU Web](https://alexander291938937.github.io/Flo-EMU/). La demo si apre anche senza firmware. Per l’uso offline scarica il file HTML dalla release.

[Modelli e funzioni web](docs/browser.md) · [Guida browser](docs/guida.md) · [Come contribuire](CONTRIBUTING.md) · [Licenza MIT](LICENSE)

Le ROM e le immagini dei programmi sono fornite dall’utente.
