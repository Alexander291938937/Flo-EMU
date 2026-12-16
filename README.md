# Flo-EMU · Florenzi Emulator

Emulatore dell’**Olivetti Prodest PC128**, disponibile come desktop nativo in C++ per Windows e come applicazione web. La demo **Tramonto** funziona senza ROM.

[Release corrente](https://github.com/Alexander291938937/Flo-EMU/releases/latest) · [Avvia nel browser](https://alexander291938937.github.io/Flo-EMU/) · [Compila dai sorgenti](native/README.md) · [Novità](CHANGELOG.md)

## Desktop Windows

Scarica [Flo-EMU-Windows-x64.exe](https://github.com/Alexander291938937/Flo-EMU/releases/latest/download/Flo-EMU-Windows-x64.exe) e aprilo su Windows a 64 bit. L’eseguibile è portatile: non richiede un compilatore, Visual Studio, Python o FFmpeg.

Supporta cassette K7/K5/WAV, cartucce standard e BigRom, floppy FD/SAP con firmware CD90-640, audio, gamepad, CRT, screenshot PNG, registrazioni GIF/WebM, salvataggi .state, debugger 6809E e laboratori. F11 attiva lo schermo intero e F12 il debugger. Per BASIC carica la tua ROM PC128.

## Browser

Usa [Flo-EMU Web](https://alexander291938937.github.io/Flo-EMU/) o scarica il file HTML offline dalla release. Vedi la [guida browser](docs/guida.md) e i [modelli supportati](docs/browser.md).

## Sviluppo

Il [sorgente C++](native/) include CPU 6809E, bus PC128, supporti, salvataggi e frontend Win32. I test sono eseguibili nativi tramite CTest. L’[esempio Somma](examples/somma.cpp) esegue un piccolo programma 6809E senza bisogno di firmware.

Le [release precedenti](https://github.com/Alexander291938937/Flo-EMU/releases) restano disponibili per chi usa una versione storica. Le ROM e le immagini dei programmi sono fornite dall’utente.

[Contribuire](CONTRIBUTING.md) · [Licenza MIT](LICENSE)
