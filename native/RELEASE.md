Seconda anteprima nativa di Flo-EMU per Windows x64. Scarica e apri **Flo-EMU-Windows-x64.exe**: non serve installare Python. L’eseguibile non è firmato.

- **Audio:** attivalo dal menu **Visualizza → Audio**. Riproduce DAC, buzzer e segnale del nastro.
- **Salvataggi:** il menu **Stati** apre e salva i file `.state`, anche con password. Per uno stato con ROM, cartuccia o floppy, monta prima gli stessi supporti. **F9** salva in memoria e **F10** ripristina.
- **Debugger 6809E:** **F12** mostra registri, disassemblato e memoria. Puoi leggere e scrivere byte, avanzare di un’istruzione o eseguire fino a un indirizzo.

Come nell’anteprima precedente, include la demo Tramonto senza ROM, ROM PC128 (MO6/MO5NR sperimentali), BIN, cassette K7/K5, cartucce, BigRom, floppy FD/SAP con firmware CD90-640, tastiera e joystick su tastierino numerico. **F11** attiva lo schermo intero e **Pausa** ferma l’emulazione. Le ROM non sono incluse.

Non sostituisce v0.3.1: non include ancora gamepad fisici, cassette WAV, registrazioni, laboratori o filtro CRT. L’API Python e la versione web restano disponibili. La compatibilità con programmi e periferiche reali non è stata verificata integralmente.
