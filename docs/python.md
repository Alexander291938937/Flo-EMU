# Flo-EMU per Python

[Installazione](../README.md)

## Primo programma senza ROM

Salva questo esempio in un file Python o esegui `python examples/somma.py` dalla radice del progetto.

```python
"""Esegue LDA #$15, ADDA #$15, STA $2100 senza firmware."""
from flo_emu import PC128

with PC128() as pc:
    pc.load_program(bytes.fromhex("86 15 8B 15 B7 21 00"), address=0x3000)
    regs = pc.run_until(0x3007)
    print(f"PC=${regs['pc']:04X}  A={regs['a']}  RAM[$2100]={pc.peek(0x2100)}")
    assert regs["a"] == pc.peek(0x2100) == 42
```

Il programma carica 21 nell’accumulatore A, aggiunge 21 e scrive 42 all’indirizzo $2100. L’esecuzione si ferma prima dell’istruzione a $3007.

## ROM e cassette

```python
from flo_emu import PC128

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
| `PC128(rom=None)` | Avvia il programma dimostrativo o il firmware fornito. Usa `with` oppure `close()` per terminare il processo. |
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

ROM, binari e nastri accettano percorsi o dati `bytes`. Gli errori del motore sollevano `flo_emu.EmulatorError`. Le sessioni sono indipendenti. Questa versione copre il PC128 con esecuzione senza interfaccia grafica.

