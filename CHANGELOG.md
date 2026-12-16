# Versioni di Flo-EMU

## v0.4.1 · Distribuzione solo C++ e web

- Rimossi sorgenti, test e pacchetti Python dal ramo principale e dalla distribuzione corrente. I test eseguono ora codice nativo.
- Il sito non scarica più un avviatore separato per DCMOTO: indirizza al desktop C++ per avviare l’applicazione esterna.
- Le release già pubblicate restano intatte.

> **Nota per chi sviluppa e prova Flo-EMU su Windows:** durante l’emulazione lo schermo può sfarfallare. Questa versione resta disponibile; per l’uso su Windows è consigliata la [v0.4.2](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.2), che corregge il ridisegno.


## v0.4.0 · Desktop nativo C++

- Eseguibile Windows x64 portatile: CPU 6809E, bus PC128, finestra Win32 e rendering nativi.
- Audio, gamepad, CRT, PNG, GIF e WebM con traccia Opus; registrazione ed esportazione di cassette K7/WAV.
- Salvataggi compatibili con Python, cifratura, slot e ritorno nel tempo; debugger completo, tastiera virtuale e laboratori.
- Versione web offline e distribuzione Python di compatibilità disponibili nella stessa release.
- Test di avvio in una cartella Windows separata e verifica delle DLL importate, test incrociati C++/Python per CPU, cassette e stati.

> **Nota per chi sviluppa e prova Flo-EMU su Windows:** durante l’emulazione lo schermo può sfarfallare. Questa versione resta disponibile; per l’uso su Windows è consigliata la [v0.4.2](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.2), che corregge il ridisegno.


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
