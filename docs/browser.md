# Flo-EMU Web

[Apri nel browser](https://alexander291938937.github.io/Flo-EMU/) · [Guida](guida.md)

![Demo Tramonto](flo-emu.png)

## Primo avvio

**Per provare l’interfaccia** apri il sito e scegli **Prova la demo senza ROM**. Passa da **Vintage** a **Piatto** per confrontare le due modalità video.

**Per usare il PC128** seleziona **Apri ROM PC128**, scegli il tuo file `pc128.rom` estratto dall’archivio e avvia **BASIC 128**. Fai clic sul monitor, digita il comando seguente e premi Invio.

```basic
PRINT "CIAO PC128"
```

Per l’uso offline puoi [scaricare index.html](https://github.com/Alexander291938937/Flo-EMU/blob/main/index.html) con **Download raw file** e aprirlo nel browser. Il file locale e il sito possono avere archivi separati. Esporta lo stato prima di passare dall’uno all’altro.

## Sistemi disponibili

| Sistema | Ambiente | Requisiti e limiti |
| --- | --- | --- |
| [Olivetti Prodest PC128](https://alexander291938937.github.io/Flo-EMU/) | Browser · predefinito | ROM PC128 per BASIC 128 e BASIC 1.0 |
| [Thomson MO6](https://alexander291938937.github.io/Flo-EMU/?model=mo6) | Browser | ROM MO6, tre revisioni riconosciute |
| [Thomson MO5NR](https://alexander291938937.github.io/Flo-EMU/?model=mo5nr) | Browser · sperimentale | BASIC locale, senza rete Nanoréseau |
| Altri profili DCMOTO | Windows · applicazione esterna | Python 3 e DCMOTO 2026.01.01 · [Istruzioni](guida.md#dcmoto-per-windows) |

Il menu **Cambia sistema o apri un altro emulatore** consente di aprire un secondo modello in una nuova scheda senza interrompere la sessione corrente.

## Funzioni

| Area | Cosa puoi fare |
| --- | --- |
| Tastiera e joystick | Usare i tasti fisici, la tastiera touch, il gamepad o i controlli sullo schermo. Incollare un listato BASIC. |
| Registratore | Aprire K7, K5 e WAV compatibili, riavvolgere, registrare ed esportare in K7. |
| Floppy | Montare FD e SAP, elencare i file ed esportare in FD con il controller CD90-640. |
| Stati | Salvare nel browser, tornare indietro di un secondo o esportare un file `.state` con password facoltativa. |
| Video e acquisizione | Regolare l’effetto CRT, catturare un PNG e registrare GIF o WebM nei browser compatibili. |
| Laboratorio | Esaminare memoria, registri I/O, matrice della tastiera e bus. Eseguire i programmi di prova della CPU passo per passo. |

La compatibilità è in beta e varia in base alla ROM, al supporto e al programma. La [guida](guida.md) spiega come ripristinare una sessione, gestire i file e riconoscere gli errori più comuni.

