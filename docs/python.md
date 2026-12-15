# Flo-EMU per Python

[Scarica Flo-EMU](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.3.1) · [API](#api) · [Guida browser](guida.md)

## Aprire la finestra

1. Installa Python 3.10 o successivo con Tkinter. Verifica la disponibilità con `python -m tkinter`. Su Linux può servire il pacchetto di sistema `python3-tk`.
2. Scarica **Flo-EMU-Desktop-0.3.1.zip** dalla release ed estrai la cartella intera. Su Windows apri **Flo-EMU.pyw** con un doppio clic. Da terminale, nella cartella estratta, esegui `python -m flo_emu`.
3. Compare una demo animata a 16 colori. **Pausa** e **Opzioni → Un fotogramma** permettono di fermarla e avanzare di un fotogramma. In basso leggi PC, fotogrammi e cicli.
4. Scegli **Apri ROM** e seleziona il file estratto `pc128.rom` da 65.536 byte. Premi **BASIC 128** per riavviare e selezionare automaticamente il BASIC. Attendi il prompt prima di usare la tastiera.
5. Fai clic sul monitor e prova `PRINT 21+21`, seguito da Invio. Il risultato atteso è 42. Usa Shift per i simboli della matrice PC128. Home corrisponde a BASIC, Esc a RAZ e Backspace a EFF.

Il pulsante **Riavvia PC128** riavvia la macchina. **Supporti → ROM / BigRom → Espelli supporti e riavvia** rimuove anche i supporti. Per cambiare ROM usa **Cambia sistema**. **Avvio → Ricorda ROM** salva il percorso di un singolo file in `~/.flo-emu-rom`. **Dimentica ROM** cancella il riferimento.

## La console desktop

La finestra si adatta alle dimensioni dello schermo. Premi **Tab** o **Maiusc+Tab** per spostarti tra i pulsanti, poi **Invio** per attivare il comando. Un clic sul monitor restituisce la tastiera al computer emulato.

| Scheda | Operazioni |
| --- | --- |
| Avvio | Carica una ROM, scegli il BASIC oppure esplora le scene della demo. |
| Supporti | Premi sulla cassetta per aprire un nastro. Seleziona Floppy per i dischi o ROM / BigRom per le cartucce. |
| Stati | Salva sul computer, torna indietro o esporta un file trasferibile. |
| Opzioni | Regola video, audio e comandi. Cattura foto e video o apri il debugger. |

**Altri comandi** o **F10** apre i menu completi. I riferimenti ai menu Sistema, Cassetta, Cartuccia, Floppy, Stato, Controlli, Strumenti, Audio e video e Demo nella guida indicano questo elenco. **Cambia sistema** permette anche di aprire una seconda finestra. **Guida** apre la documentazione online nel browser.

Con Pillow installato il monitor parte in modalità **Vintage**. Usa **Piatto** per disattivare il filtro. Senza Pillow la finestra parte in modalità piatta. Sotto il monitor trovi pausa, audio, tastiera, joystick e schermo intero. Premi **F11** per entrare e **Esc** per uscire.

## Installare la libreria

Per usare Flo-EMU nei tuoi progetti, installa il wheel o usa `python -m pip install .` dalla radice dei sorgenti. Poi puoi avviare la finestra con `python -m flo_emu` anche da un'altra cartella. Per gli script basta la libreria standard. L'interfaccia importa Tkinter solo all'avvio della finestra.

```sh
python -m pip install https://github.com/Alexander291938937/Flo-EMU/releases/download/v0.3.1/flo_emu-0.3.1-py3-none-any.whl
python -m flo_emu
```

Per gli esempi con file locali, esegui lo script dalla cartella che contiene i tuoi file o indica i percorsi completi.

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

Usa la ROM PC128 da 64 KiB riconosciuta da Flo-EMU. L’avvio diretto sostituisce la sessione con un BIN compatibile su nastro MO. Per i nastri dati usa `pc.load_k7(percorso)` e `pc.play()` quando il programma è pronto a leggere. Il tempo emulato avanza solo chiamando le funzioni di esecuzione o di accesso al bus.

Usa **Avvio → Apri nastro**. Scegli **Sì** per avviare subito un BIN oppure **No** per montare la cassetta. Nel menu **Cassetta** scegli **Avvia BIN da K7** per il caricamento rapido. Attendi che il firmware completi l'avvio. Per i nastri dati scegli **Inserisci K7 / WAV** e poi **Play** quando il programma chiede la lettura. Usa **Stop** e **Riavvolgi** per tornare all'inizio.

## Cartucce e BigRom

Apri la ROM di sistema. Dal menu **Cartuccia** scegli il formato indicato da chi ha creato l'immagine. Il caricamento riavvia la macchina.

| Formato | Parametro kind | Dimensione e ordine |
| --- | --- | --- |
| Standard | `cart` | Fino a 16 KiB o multipli di 16 KiB fino a 64 KiB |
| BigRom Flash | `flash` | 512 KiB, ordine del chip fisico |
| BigRom CPU | `cpu` | 512 KiB, ogni banco inizia a $B000 |

I due tipi di BigRom hanno la stessa dimensione. Se una cartuccia valida mostra dati errati, verifica l'ordine. Per controllare il banco 17 su un'immagine in ordine CPU puoi usare questo esempio.

```python
from flo_emu import PC128

with PC128("pc128.rom") as pc:
    pc.load_cartridge("raccolta.bin", kind="cpu")
    pc.write(0xFFF1, 0)
    print(pc.memory(0xB000, 16).hex())
```

Il selettore usa l'indirizzo di scrittura da $FFE0 a $FFFF per scegliere il banco da 0 a 31. Il BASIC o la RAM possono coprire la finestra di lettura.

## Floppy FD e SAP

1. Apri **pc128.rom**, poi **Supporti → Floppy → Apri floppy FD / SAP**. Seleziona prima `cd90-640.rom` da 1.984 byte, poi l'immagine del disco.
2. Scegli se consentire scritture nella copia in memoria. Attendi il prompt di BASIC 128 e digita `DIR` seguito da Invio.
3. Per conservare le modifiche scegli **Floppy → Esporta FD** e salva una nuova copia. Rimonta quella copia per riprendere uno stato associato al disco modificato.

Sono previsti FD da 160, 320, 640 e 1280 KiB e SAP standard a doppia densità da 40 o 80 tracce. Il controller gestisce le operazioni a settori del monitor DKCO. Programmi che controllano direttamente l'hardware del lettore possono risultare incompatibili.

```python
from flo_emu import PC128

with PC128("pc128.rom") as pc:
    pc.load_disk("lavoro.sap", "cd90-640.rom", writable=True)
    pc.run_frames(100)
    pc.export_fd("copia.fd")
```

Caricare un disco sostituisce la cartuccia e viceversa. `pc.disk_dirty` indica se il disco ha scritture da esportare. `pc.eject()` espelle i supporti e riavvia.

## Salvataggi .state

Nella scheda **Stati**, **Salva stato** e **Ripristina stato** usano la memoria locale. Scegli **Esporta .state** o **Apri .state** per selezionare un file. Per trasferire una sessione tra Python e browser usa lo stesso modello PC128, la stessa ROM e gli stessi file di cartuccia o floppy. I nuovi stati includono la cassetta. Gli stati precedenti possono richiedere il montaggio dello stesso nastro. Per uno stato della demo apri prima la demo.

```python
from flo_emu import PC128

with PC128() as pc:
    pc.run_frames(3)
    pc.save_state("prova.state")
    pc.run_frames(5)
    print(pc.load_state("prova.state"))
```

`pc.save_state()` restituisce anche i byte utilizzabili con `pc.load_state(dati)`. I file PC128S sono compatibili con il formato web.

Per **Stato → Salva con password** e per aprire un file cifrato installa `python -m pip install "cryptography>=42"` nello stesso ambiente. Usa almeno otto caratteri. Da script passa `password=...` a entrambi i metodi. La password non viene memorizzata. Se la dimentichi non è possibile recuperare il contenuto.

## Video da script

`pc.rgb()` restituisce 640 × 200 pixel RGB, con tre byte per pixel. La finestra raddoppia l'altezza a 400 pixel. Per salvare un'immagine PPM con la libreria standard puoi usare

```python
from pathlib import Path
from flo_emu import PC128

with PC128() as pc:
    Path("demo.ppm").write_bytes(b"P6\n640 200\n255\n" + pc.rgb())
```

## Installare le funzioni multimediali

Dalla cartella estratta che contiene `pyproject.toml`, esegui il comando seguente con lo stesso Python che avvia la finestra.

```sh
python -m pip install ".[desktop]"
python -m flo_emu
```

Per tenere le dipendenze separate su Windows puoi prima creare un ambiente con `python -m venv .venv` ed eseguire `.venv\Scripts\python -m pip install ".[desktop]"`. Il file Flo-EMU.pyw usa automaticamente questo ambiente, se presente. L'installazione degli extra può scaricare pacchetti Python con componenti compilati. Il motore 6809, i supporti, i laboratori e gli stati senza password funzionano con la libreria standard. Per la finestra serve Tkinter.

| Nel menu Audio e video | Uso |
| --- | --- |
| Attiva audio | Abilita l'uscita mono tramite pygame-ce. In Regolazioni imposta volume e livello del nastro. |
| Collega gamepad | Legge il primo dispositivo rilevato da pygame-ce. Scegli porta, zona morta e indici dei pulsanti in Regolazioni. La porta 2 è quella iniziale per lasciare la prima alla tastiera. |
| Piatto / CRT | Pillow applica curvatura, linee, bagliore e maschera. Ripeti il comando per tornare alla modalità piatta. |
| Registra GIF o WebM | Scegli il file e avvia l'emulazione. Usa Termina registrazione prima di aprirlo. GIF richiede Pillow, WebM anche PyAV con VP8 e Opus. |

La GIF campiona un fotogramma su cinque per un massimo di 20 secondi emulati. Il WebM registra fino a 120 secondi emulati con audio. Entrambi usano l'immagine senza CRT. Per catturare anche il filtro scegli **Controlli → Cattura PNG**. F11 attiva o disattiva lo schermo intero.

## Modelli, tastiera e joystick

Apri una ROM riconosciuta o seleziona insieme i due chip da 32 KiB. La finestra identifica il modello dalla firma del contenuto. **Strumenti → Nuova finestra** apre un processo indipendente. Puoi usare `PC128("mo6.rom", model="mo6")` per richiedere un modello specifico. I nomi ammessi sono `pc128`, `mo6`, `mo5nr`. I profili Thomson condividono il motore PC128 e hanno matrici differenti. MO5NR non emula la rete Nanoréseau. Per gli altri modelli **DCMOTO esterno** su Windows richiede una copia personale di DCMOTO 2026.01.01. Salva i dati fuori dalla sua cartella temporanea.

Con BASIC pronto usa **Ctrl+V** per digitare fino a 8192 caratteri dagli appunti. Includi un ritorno a capo per eseguire l'ultima riga. I caratteri sono convertiti sulla matrice del modello, con lettere maiuscole. **Strumenti → Tastiera e joystick** mostra i contatti e i pulsanti. Disattiva il joystick da tastiera in **Controlli** quando usi solo le frecce di BASIC.

```python
from flo_emu import PC128

with PC128() as pc:
    pc.joystick(port=1, right=True, fire=True)
    pc.joystick(port=2, up=True, second=True)
    pc.audio(True)
    pc.run_frames(5)
    pcm = pc.audio()  # svuota il buffer mono a 48 kHz, interi a 16 bit
    pc.joystick(port=1)
    pc.joystick(port=2)
```

Leggi spesso i campioni perché il buffer trattiene al massimo un secondo.

## Registratore e prove senza ROM

- In **Demo** puoi creare un nastro BIN di prova, avviare la ROM diagnostica ed esplorare sette modalità video. Prova **Cassetta → Avvia BIN da K7** con il nastro generato.
- Per un programma BASIC apri la ROM, usa **Inserisci K7 / WAV**, poi **Avvia nastro BASIC 1.0**. Il comando riavvia BASIC 1.0 e digita `RUN"CASS:"`. Per un nastro dati usa Play dal programma che lo deve leggere. Riavvolgi ferma il nastro e torna all'inizio.
- Per acquisire una cassetta scegli **Registra**, esegui il salvataggio su nastro dal programma emulato, attendi il completamento, quindi scegli **Stop** ed **Esporta K7**. Da script usa `pc.record()`, esegui il programma, poi `pc.stop()` e `pc.export_k7("copia.k7")`. Occorrono blocchi MO completi con checksum valido.
- L'importazione WAV accetta PCM mono o stereo a 8 o 16 bit da 11025 a 192000 Hz, fino a 32 MB. Legge il primo canale. Segnali rumorosi, protetti o fuori velocità possono fallire.

## Ripristino e strumenti di sviluppo

In **Strumenti**, il salvataggio rapido dura fino alla chiusura della finestra. **Salva stato locale** sostituisce la copia della configurazione corrente in `~/.flo-emu/`. È in chiaro e può contenere dati personali. Se cambi ROM o supporto, rimonta i file originali prima del ripristino. Usa il menu **Stato** per scegliere un percorso o impostare una password.

**Indietro di un secondo** torna indietro di circa 50 fotogrammi, entro la cronologia disponibile. Puoi anche arretrare di cinque fotogrammi. La cronologia conserva fino a 100 campioni ed è disabilitata con floppy inserito o registratore attivo.

**F12** mette in pausa la macchina. Digita un indirizzo esadecimale e scegli **Leggi** per vedere la memoria. **Scrivi** modifica un byte sul bus. **Passo** esegue un'istruzione. **Fino a PC** cerca l'indirizzo indicato entro 100.000 passi. Premi **Riprendi** nella finestra principale per continuare.

**Laboratorio** contiene cinque schede. Cerca un indirizzo nella mappa della memoria, esamina i registri I/O e scegli un tasto per vedere riga e colonna. Nel laboratorio Bus confronta Leggi e Ispeziona sulla palette, poi cambia banco BigRom. Nel laboratorio CPU seleziona Somma e avanza con Passo fino a vedere il risultato a $2100. Queste prove usano macchine separate dalla sessione principale.

## Limiti della beta

Il video viene ricostruito alla fine del fotogramma. Gli effetti che cambiano durante la scansione possono differire dal browser. Audio, velocità e sincronizzazione dipendono dal computer. I test su PC128 non garantiscono il funzionamento di tutti i programmi, periferiche fisiche o firmware Thomson. Le funzioni touch e di archiviazione del browser hanno comandi desktop dedicati. Esegui `python -m unittest discover -s tests` dai sorgenti per ripetere le prove senza firmware.

## API

| Metodo | Comportamento |
| --- | --- |
| `PC128(rom=None)` | Avvia il programma dimostrativo o il firmware fornito. Usa `with` oppure `close()` per chiudere la sessione. |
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

ROM, binari e nastri accettano percorsi o dati `bytes`. Gli errori del motore sollevano `flo_emu.EmulatorError`. Le sessioni sono indipendenti. Le immagini e gli stati incompatibili possono sollevare `ValueError`.

