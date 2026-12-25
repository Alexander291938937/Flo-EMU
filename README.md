# Flo-EMU · Florenzi Emulator

Emulatore dell'**Olivetti Prodest PC128**, desktop nativo C++ per Windows x64 e applicazione HTML autonoma. **Web v0.4.5** presenta la nuova interfaccia PC128 Olivetti Prodest (FLO-EMU Edition); il firmware indipendente integrato e l'EXE Windows v0.4.4 con scheda SN76489AN opzionale restano invariati.

[**Apri nel browser**](https://alexander291938937.github.io/Flo-EMU/) · [Scarica HTML v0.4.5](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.5) · [Scarica Windows v0.4.4](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.4) · [Note web](docs/release-0.4.5.md) · [Changelog](CHANGELOG.md)

## Anteprime del sito web

![Flo-EMU Web v0.4.5 su desktop](docs/previews/web-desktop.png)

| Mobile | Audio e SN76489AN |
| --- | --- |
| [![Vista smartphone](docs/previews/web-mobile.png)](docs/previews/web-mobile.png) | [![Pannello audio](docs/previews/web-audio.png)](docs/previews/web-audio.png) |

[▶ Guarda la dimostrazione (15 s, MP4 senza audio)](docs/previews/flo-emu-web-tour.mp4) · [Vista tablet](docs/previews/web-tablet.png) · [Recenti](docs/previews/web-recenti.png) · [Joystick mobile](docs/previews/web-mobile-joystick.png)

[Guida browser](docs/browser.md) · [Compila dai sorgenti](native/README.md)

> Compatibilita' sperimentale: PC128 OPEN non e' ancora completamente equivalente alla ROM originale. 2.276 cassette sono accettate dal trasporto, ma non sono stati collaudati tutti i giochi fino alla fine.

## Primo avvio
1. Windows: scarica `Flo-EMU-Windows-x64.exe` dalla release **v0.4.4**, aprilo; non servono Python, compilatori o FFmpeg. HTML: apri il sito o `Flo-EMU.html` v0.4.5 offline.
2. PC128 Flo-EMU Edition (firmware OPEN) parte automaticamente. Puoi usare BASIC, Monitor o caricare un K7 con **Cassetta > Avvia BIN da cassetta** / **Apri nastro**.
3. Per abilitare l'audio usa **Visualizza > Audio** oppure **Attiva audio** nel browser. Il caricamento accelerato sospende temporaneamente l'audio.
4. **Opzioni > Recenti** conserva cassette e firmware con miniature reali; seleziona un elemento per avviarlo nuovamente. Per riprendere la stessa partita usa **Stati**.
5. Puoi caricare una ROM PC128 storica da una tua copia autorizzata oppure scegliere la demo Tramonto.

## Funzionalita'
- CPU 6809E, video PC128, bordi SYSTEM2, profilo EF9369 gamma 2,8 e lineare, CRT e PNG.
- K7/K5/WAV, caricamento accelerato sincronizzato al motore, registrazione cassetta, cartucce/BigRom, floppy FD/SAP con firmware CD90-640 fornito dall'utente.
- Tastiera, joystick, gamepad fisici nel desktop, debugger F12, schermo intero F11, laboratori, GIF/WebM, stati e ripristino.
- EXE e HTML con lo stesso firmware OPEN; supporto sperimentale di altre ROM e modelli. Nessun dato di gioco o ROM originale incluso.

## Verifiche e sviluppo
Vedi [collaudo web v0.4.5](docs/release-0.4.5.md), [risultati del motore e limiti v0.4.4](docs/release-0.4.4.md), [guida browser](docs/browser.md) e [sorgente C++](native/). I test di integrazione sono in `tests/`. Il sito e' l'HTML autonomo distribuito tramite GitHub Pages; non richiede backend o API esterne per emulare. Conserva i file originali e non confondere l'avvio riuscito con la parita' completa dell'hardware.

[Release precedenti](https://github.com/Alexander291938937/Flo-EMU/releases) | [Contribuire](CONTRIBUTING.md) | [MIT Flo-EMU](LICENSE) | [MIT PC128 OPEN](LICENSE-PC128-OPEN)
