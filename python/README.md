# Florenzi 128 per Python

Controlla l’Olivetti Prodest PC128 da script, debugger e strumenti di sviluppo. Ogni istanza usa un processo Node.js locale con il motore della versione web. Puoi eseguire codice 6809 senza aprire il browser, osservare il bus e leggere i registri.

**Versione 0.1.0 · sperimentale**. Richiede Python 3.10+ e Node.js 22+ con il comando `node` nel PATH. Il pacchetto contiene il motore JavaScript. ROM e cassette si caricano da file locali.

## Installazione

Con Git disponibile, esegui nel tuo ambiente Python

```sh
python -m pip install "git+https://github.com/Alexander291938937/Florenzi-128-PC128-Studio.git#subdirectory=python"
```

Dalla cartella principale del repository puoi usare anche `python -m pip install ./python`.

## Primo programma senza ROM

Salva questo esempio in un file Python o esegui `python python/examples/somma.py` dalla radice del progetto.

```python
"""Esegue LDA #$15, ADDA #$15, STA $2100 senza firmware."""
from florenzi128 import PC128

with PC128() as pc:
    pc.load_program(bytes.fromhex("86 15 8B 15 B7 21 00"), address=0x3000)
    regs = pc.run_until(0x3007)
    print(f"PC=${regs['pc']:04X}  A={regs['a']}  RAM[$2100]={pc.peek(0x2100)}")
    assert regs["a"] == pc.peek(0x2100) == 42
```

Il programma carica 21 nell’accumulatore A, aggiunge 21 e scrive 42 all’indirizzo $2100. L’esecuzione si ferma prima dell’istruzione a $3007.

## ROM e cassette

```python
from florenzi128 import PC128

with PC128("pc128.rom") as pc:
    pc.run_frames(50)
    print(pc.registers())
    pc.load_k7("programma.k7", direct=True)
    pc.run_frames(10)
    print(pc.memory(0x2000, 16).hex())
```

Usa la ROM PC128 da 64 KiB riconosciuta da Florenzi. L’avvio diretto sostituisce la sessione con un BIN compatibile su nastro MO. Per i nastri dati usa `pc.load_k7(percorso)` e `pc.play()` quando il programma è pronto a leggere. Il tempo emulato avanza solo chiamando le funzioni di esecuzione o di accesso al bus.

## API

| Metodo | Comportamento |
| --- | --- |
| `PC128(rom=None)` | Avvia la demo o il firmware fornito. Usa `with` oppure `close()` per terminare il processo. |
| `registers()` | Dizionario con a, b, d, x, y, s, u, pc, dp, cc, state, cycles e frames. |
| `step(count=1)`, `run_frames(count=1)` | Esegue passi CPU o fotogrammi e restituisce i registri. Per grandi quantità usa una sola chiamata. |
| `load_program(source, address=0x3000)` | Scrive byte grezzi tra $2000 e $9FFF e posiziona il PC. Usa una sessione appena avviata per evitare interferenze con programmi già in corso. |
| `run_until(address, max_steps=100000)` | Si ferma al PC indicato. Se raggiunge il limite solleva EmulatorError e conserva lo stato raggiunto. |
| `peek(address)`, `memory(address, length)` | Ispeziona un byte o un blocco di tipo bytes senza consumare cicli del bus. |
| `read(address)`, `write(address, value)` | Esegue un accesso sul bus, inclusi gli effetti sui registri I/O. |
| `key(row, column, pressed=True)` | Imposta un contatto della matrice. Righe 0–8 e colonne 0–7. Usa False per rilasciarlo. |
| `load_k7(source, direct=False)` | Monta una cassetta fino a 1 MB. |
| `play()`, `stop()`, `rewind()` | Avvia, ferma o riavvolge il nastro. |
| `reset()` | Riavvia la macchina e riporta il nastro all’inizio. |

ROM, binari e nastri accettano percorsi o dati `bytes`. Gli errori del motore sollevano `florenzi128.EmulatorError`. Le sessioni sono indipendenti. Questa versione copre il PC128 con esecuzione senza interfaccia grafica.

## Aggiornare il motore

Dalla radice del repository esegui `python python/sync_core.py` dopo aver aggiornato index.html. Lo script estrae il motore e le impronte delle ROM riconosciute. Dipende dai nomi interni del bundle HTML. Verifica gli identificatori se cambia la build, reinstalla il pacchetto e riesegui l’esempio.

[Licenza MIT](LICENSE)
