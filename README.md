# Flo-EMU - Florenzi Emulator

Emulatore dell'**Olivetti Prodest PC128**, desktop nativo C++ per Windows x64 e applicazione HTML autonoma. **v0.4.4 (anteprima)** aggiunge la scheda opzionale SN76489AN ($A7FE/$A7FF) e mantiene PC128 OPEN, un firmware indipendente in sviluppo: non occorre scaricare DCMOTO o una ROM commerciale per provare l'avvio e i programmi supportati.

[Scarica v0.4.4](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.4) | [Apri nel browser](https://alexander291938937.github.io/Flo-EMU/) | [Note di release e test](docs/release-0.4.4.md) | [Compila dai sorgenti](native/README.md) | [Changelog](CHANGELOG.md)

> Compatibilita' sperimentale: PC128 OPEN non e' ancora completamente equivalente alla ROM originale. 2.276 cassette sono accettate dal trasporto, ma non sono stati collaudati tutti i giochi fino alla fine.

## Primo avvio
1. Windows: scarica `Flo-EMU-Windows-x64.exe` dalla release, aprilo; non servono Python, compilatori o FFmpeg. HTML: apri il sito o `Flo-EMU.html` offline.
2. PC128 OPEN parte automaticamente. Puoi usare BASIC, Monitor o caricare un K7 con **Cassetta > Avvia BIN da cassetta** / **Apri nastro**.
3. Per abilitare l'audio usa **Visualizza > Audio** oppure **Attiva audio** nel browser. Il caricamento accelerato sospende temporaneamente l'audio.
4. **Opzioni > Recenti** conserva cassette e firmware con miniature reali; seleziona un elemento per avviarlo nuovamente. Per riprendere la stessa partita usa **Stati**.
5. Puoi caricare una ROM PC128 storica da una tua copia autorizzata oppure scegliere la demo Tramonto.

## Funzionalita'
- CPU 6809E, video PC128, bordi SYSTEM2, profilo EF9369 gamma 2,8 e lineare, CRT e PNG.
- K7/K5/WAV, caricamento accelerato sincronizzato al motore, registrazione cassetta, cartucce/BigRom, floppy FD/SAP con firmware CD90-640 fornito dall'utente.
- Tastiera, joystick, gamepad fisici nel desktop, debugger F12, schermo intero F11, laboratori, GIF/WebM, stati e ripristino.
- EXE e HTML con lo stesso firmware OPEN; supporto sperimentale di altre ROM e modelli. Nessun dato di gioco o ROM originale incluso.

## Verifiche e sviluppo
Vedi [risultati misurati e limiti](docs/release-0.4.4.md), [guida browser](docs/browser.md) e [sorgente C++](native/). I test di integrazione sono in `tests/`. Il sito e' l'HTML autonomo distribuito tramite GitHub Pages; non richiede backend o API esterne per emulare. Conserva i file originali e non confondere l'avvio riuscito con la parita' completa dell'hardware.

[Release precedenti](https://github.com/Alexander291938937/Flo-EMU/releases) | [Contribuire](CONTRIBUTING.md) | [MIT Flo-EMU](LICENSE) | [MIT PC128 OPEN](LICENSE-PC128-OPEN)