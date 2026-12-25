# Versioni di Flo-EMU

## v0.4.5 – Web Edition (anteprima)
- Design responsive curato su smartphone, tablet e desktop; profilo PC128 Olivetti Prodest (FLO-EMU Edition).
- ROM originale v0.4.4 e motori audio/video invariati. Windows resta v0.4.4.
- Anteprime reali e breve video dimostrativo silenzioso.
- [Rapporto web e collaudo](docs/release-0.4.5.md).

## v0.4.4 – SN76489AN opzionale (anteprima)
- Espansione audio PSG a tre toni e rumore, jumper $A7FE/$A7FF, disattivata per impostazione iniziale.
- Motori Windows e HTML; mixer mono, stati e rewind con fase del chip. ROM OPEN invariata.
- Test sintetici a 447 Hz, confronto registri dei due motori e verifiche di regressione.
- [Rapporto e limiti](docs/release-0.4.4.md).

## v0.4.3 - PC128 OPEN integrata (anteprima)

- ROM PC128 OPEN integrata in EXE/HTML, nuovi servizi Monitor FRM0/FRM1/JOYS e correzioni di tastiera e caricamento.
- Recenti con avvio reale K7 e miniature; supporto trasporto su 2.276/2.276 K7 locali. Non equivale a compatibilita universale.
- Vedi [rapporto dettagliato e limiti](docs/release-0.4.3.md).

- Corretta la gestione del motore della cassetta: nessun avanzamento mentre il PIA disattiva il motore, evitando la perdita dei blocchi successivi al titolo.
- Avvio sequenziale automatico dei BIN multistadio e selezione del comando di caricamento compatibile.
- Caricamento accelerato automatico, disattivabile: il motore viene eseguito più velocemente soltanto quando il nastro è realmente in lettura. Nessun salto di blocchi; ritorno automatico alla velocità normale sulle soste.
- Indicatore trasporto con stato motore e percentuale di nastro letta.
- Anche la versione HTML autonoma rispetta il motore della cassetta e avvia i BIN multistadio tramite BASIC 1.0; i BIN semplici conservano l’avvio diretto.
- Palette EF9369: conversione gamma 2,8 ricavata dalla documentazione Thomson, profilo hardware di default e opzione lineare storica, in desktop e web. Schermo, bordi e acquisizioni coerenti.
- Supporto OPEN ROM PC128 indipendenti con riconoscimento strutturale a quattro banchi e avvio sperimentale per firmware personalizzati; comandi appropriati al menu, senza fingere la presenza del BASIC 1.0 originale.
- Cornice video regolata dal registro SYSTEM2 ($A7DD) e dalla palette, con opzione nel menu Visualizza, CRT e PNG adattivi.
- Test di regressione sul motore, sul caricamento e sul bordo. Verifica del primo livello di Turrican 3 nel motore PC128; nessuna modifica alla cassetta.

## v0.4.2 · Video e icona Windows

- Corretto il passaggio al nero durante il ridisegno: la finestra Windows mostra il fotogramma già composto, anche con il filtro CRT.
- L’eseguibile e la finestra Windows usano la stessa icona del sito.

## v0.4.1 · Distribuzione solo C++ e web

- Rimossi sorgenti, test e pacchetti Python dal ramo principale e dalla distribuzione corrente. I test eseguono ora codice nativo.
- Il sito non scarica più un avviatore separato per DCMOTO: indirizza al desktop C++ per avviare l’applicazione esterna.
- Le release già pubblicate restano intatte.


## v0.4.0 · Desktop nativo C++

- Eseguibile Windows x64 portatile: CPU 6809E, bus PC128, finestra Win32 e rendering nativi.
- Audio, gamepad, CRT, PNG, GIF e WebM con traccia Opus; registrazione ed esportazione di cassette K7/WAV.
- Salvataggi compatibili con Python, cifratura, slot e ritorno nel tempo; debugger completo, tastiera virtuale e laboratori.
- Versione web offline e distribuzione Python di compatibilità disponibili nella stessa release.
- Test di avvio in una cartella Windows separata e verifica delle DLL importate, test incrociati C++/Python per CPU, cassette e stati.


## 0.3.1 · Console desktop

- Finestra Python ridimensionabile con le schede Avvio, Supporti, Stati e Opzioni.
- Demo Tramonto con la stessa grafica del sito e modalità Vintage iniziale quando è disponibile Pillow.
- Accesso diretto a joystick, tastiera e laboratori. F10 apre tutti i menu.
- Apertura guidata dei nastri e indicatore del tempo di lettura.

## 0.3.0 · Desktop e supporti PC128

- Finestra Tkinter, uscita RGB, tastiera e controllo dei fotogrammi.
- Cartucce standard e BigRom, floppy FD/SAP con controller CD90-640 e uscita FD.
- Salvataggi .state interoperabili con il PC128 web e cifratura facoltativa.
- Laboratori, debug 6809, ingresso WAV, registratore K7, joystick e riconoscimento sperimentale MO6 e MO5NR.
- Extra desktop per audio, gamepad, CRT, GIF, WebM e cifratura.
- [Guida desktop e API](docs/python.md).

## 0.2.0 · Python puro

- Motore PC128 in Python 3.10+ con CPU 6809E, memoria, I/O, tastiera e cassette K7.
- Installazione dalla radice e pacchetto wheel senza dipendenze di esecuzione.
- Nuovo import `flo_emu` e compatibilità con `florenzi128`.
- Versione web in un unico HTML con il nuovo nome Flo-EMU.

Per migrare, disinstalla il vecchio pacchetto `florenzi128` prima di installare `flo-emu`. Gli script possono continuare a usare la classe PC128. Il motore Python riproduce il tempo di esecuzione della demo senza generare immagini o audio.

## 0.1.0 · Florenzi 128

Prima API Python con processo Node.js e motore JavaScript. [Sorgenti storici](https://github.com/Alexander291938937/Flo-EMU/tree/v0.1.0/python).
