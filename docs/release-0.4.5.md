# Flo-EMU v0.4.5 – Web Edition (anteprima)

Aggiornamento visivo dell'emulatore HTML per desktop, tablet e smartphone. Il profilo predefinito si chiama **PC128 Olivetti Prodest (FLO-EMU Edition)**.

- Chassis grafite, pannelli avorio, accenti verde petrolio; gerarchia e controlli più chiari, monitor al centro.
- La ROM PC128 OPEN originale della v0.4.4 è conservata bit per bit (64 KiB, SHA-256 `301aa85569e11c6b198a57e0de0a4fb335651f1683b2cef060c069b0c5965406`), compresa la schermata di avvio scelta dall'autore.
- Nessun cambiamento al motore CPU, trasporto K7, cassette recenti, audio SN76489AN, salvataggi o debugger. Controlli accessibili, sito autonomo e offline.
- **Windows resta v0.4.4**: [scarica l'EXE portatile già collaudato](https://github.com/Alexander291938937/Flo-EMU/releases/tag/v0.4.4). La v0.4.5 distribuisce soltanto il nuovo HTML, non un nuovo EXE.

## Anteprime e video

![Interfaccia desktop](previews/web-desktop.png)

[Vista mobile](previews/web-mobile.png) · [Tablet](previews/web-tablet.png) · [Pannello audio](previews/web-audio.png) · [Recenti](previews/web-recenti.png) · [Joystick mobile](previews/web-mobile-joystick.png) · [Video dimostrativo (15 s, MP4 senza audio)](previews/flo-emu-web-tour.mp4)

Le immagini e il video sono acquisizioni reali del browser con il nuovo sito, usando la ROM integrata e comandi BASIC dimostrativi; nessun gioco commerciale, brano o dato privato.

## Collaudo

- Test JavaScript su cassette, sincronismo del motore, stati, palette e riconoscimento OPEN.
- Test SN76489AN con tono sintetico e quiete disattivata, eseguito anche sull'HTML autonomo in Chrome con uscita host muta.
- Test UI a 360×800, 768×1024 e 1440×1000: avvio, navigazione, BASIC, Recenti, impostazioni audio e tastiera, nessun overflow orizzontale o errore JavaScript.
- ROM identica e asset verificati. Non è stato svolto un nuovo collaudo sui giochi commerciali o sull'hardware fisico.

Compatibilità ancora sperimentale; vedi i [limiti della v0.4.4](release-0.4.4.md).
