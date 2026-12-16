## Cosa cambia nella v0.4.2

- **Video Windows:** il fotogramma è composto fuori schermo e mostrato in un solo passaggio, eliminando il riempimento nero fra i ridisegni.
- **Icona Windows:** il file `.exe` e la finestra mostrano il logo della scheda del sito.
- **Prova consigliata:** apri la stessa ROM della v0.4.1 e confronta l’immagine a finestra ferma, con e senza filtro CRT. Se vedi ancora lampeggi, indica ROM, visualizzazione e versione di Windows.

## Scarica Flo-EMU per Windows

**Flo-EMU-Windows-x64.exe** è il desktop nativo per Windows 10/11 a 64 bit: non serve installare Python, Visual Studio, un compilatore C++ o FFmpeg. Il file non è firmato digitalmente.

**Flo-EMU-Windows-x64-Completo.zip** contiene lo stesso eseguibile, il file HTML offline, istruzioni e licenze. La versione browser è anche disponibile come download separato. Sorgenti e test del desktop sono in C++; le versioni storiche non sono state modificate.

## Desktop C++

- PC128, supporto sperimentale MO6/MO5NR, demo senza ROM, firmware su uno o due chip, diagnostica e BIN.
- Cassette K7/K5/WAV, registrazione K7, esportazione K7/WAV, cartucce standard e BigRom, floppy FD/SAP con controller CD90-640, creazione di floppy vuoti.
- Audio WinMM, tastiera e joystick virtuali, gamepad fisici XInput/WinMM configurabili su due porte, incolla nella tastiera emulata.
- Schermo intero, filtro CRT regolabile, catture PNG, GIF e registrazioni WebM con audio.
- File .state compatibili con le versioni precedenti, anche protetti con password, slot locali e ritorno di 5 o 50 fotogrammi.
- Debugger Motorola 6809E (F12), disassemblato, passo singolo, accesso alla memoria e cinque laboratori.

Da **Visualizza → Audio** puoi abilitare l’altoparlante; **F11** attiva lo schermo intero. Per caricare uno stato associato a supporti, monta gli stessi ROM, cartuccia e floppy prima del ripristino.

Le ROM commerciali e DCMOTO non sono inclusi. Per gli altri modelli Thomson puoi aprire una tua copia di DCMOTO e selezionare il modello nella sua finestra. MO6/MO5NR e la compatibilità con programmi e periferiche reali non sono garantiti. I test automatizzati verificano il segnale audio e il mapping gamepad, non l’ascolto o un controller fisico.
