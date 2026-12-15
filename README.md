# Florenzi 128 · PC128 Studio

[![Pubblicazione su GitHub Pages](https://github.com/Alexander291938937/Florenzi-128-PC128-Studio/actions/workflows/pages.yml/badge.svg?branch=main)](https://github.com/Alexander291938937/Florenzi-128-PC128-Studio/actions/workflows/pages.yml) [![Licenza MIT](https://img.shields.io/badge/licenza-MIT-31594b)](LICENSE) ![Versione beta](https://img.shields.io/badge/versione-beta-b63d20)

**L’Olivetti Prodest PC128 nel browser.** Scrivi un programma in BASIC, carica una cassetta o esplora il funzionamento della CPU. Florenzi 128 riunisce emulatore, periferiche e laboratorio in un unico file HTML.

**[Apri Florenzi 128](https://alexander291938937.github.io/Florenzi-128-PC128-Studio/)** · [Guida all’uso](docs/guida.md) · [Segnala un problema](https://github.com/Alexander291938937/Florenzi-128-PC128-Studio/issues/new/choose)

[![La demo Tramonto sul monitor del PC128 con il pannello di avvio e la visualizzazione Vintage](docs/florenzi-128.png)](https://alexander291938937.github.io/Florenzi-128-PC128-Studio/)

## Primo avvio

**Per provare l’interfaccia** apri il sito e scegli **Prova la demo senza ROM**. Passa da **Vintage** a **Piatto** per confrontare le due modalità video.

**Per usare il PC128** seleziona **Apri ROM PC128**, scegli il tuo file `pc128.rom` estratto dall’archivio e avvia **BASIC 128**. Fai clic sul monitor, digita il comando seguente e premi Invio.

```basic
PRINT "CIAO PC128"
```

Per l’uso offline puoi [scaricare index.html](https://github.com/Alexander291938937/Florenzi-128-PC128-Studio/blob/main/index.html) con **Download raw file** e aprirlo nel browser. Il file locale e il sito possono avere archivi separati. Esporta lo stato prima di passare dall’uno all’altro.

## Sistemi disponibili

| Sistema | Ambiente | Requisiti e limiti |
| --- | --- | --- |
| [Olivetti Prodest PC128](https://alexander291938937.github.io/Florenzi-128-PC128-Studio/) | Browser · predefinito | ROM PC128 per BASIC 128 e BASIC 1.0 |
| [Thomson MO6](https://alexander291938937.github.io/Florenzi-128-PC128-Studio/?model=mo6) | Browser | ROM MO6, tre revisioni riconosciute |
| [Thomson MO5NR](https://alexander291938937.github.io/Florenzi-128-PC128-Studio/?model=mo5nr) | Browser · sperimentale | BASIC locale, senza rete Nanoréseau |
| Altri profili DCMOTO | Windows · applicazione esterna | Python 3 e DCMOTO 2026.01.01 · [Istruzioni](docs/guida.md#dcmoto-per-windows) |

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

La compatibilità è in beta e varia in base alla ROM, al supporto e al programma. La [guida](docs/guida.md) spiega come ripristinare una sessione, gestire i file e riconoscere gli errori più comuni.

## Florenzi 128 per Python

La [libreria Python](python/README.md) consente di controllare il PC128 da script, caricare cassette K7, eseguire istruzioni 6809 e ispezionare memoria e registri. Usa il motore della versione web tramite Node.js. Per iniziare prova [il programma di esempio](python/examples/somma.py) senza ROM.

## Codice e contributi

La versione web è contenuta in [index.html](index.html). Per provarla localmente basta un browser recente. Il [workflow di GitHub Pages](.github/workflows/pages.yml) pubblica le modifiche apportate a `main`.

Per proporre una modifica o documentare un problema riproducibile, consulta [Come contribuire](CONTRIBUTING.md). Evita di allegare ROM, immagini disco o salvataggi contenenti programmi di terzi.

## Licenza e risorse

Il codice di Florenzi 128 è distribuito con [licenza MIT](LICENSE). Il repository non include ROM di sistema, software commerciale o l’eseguibile di [DCMOTO](https://dcmoto.pages-perso.free.fr/). Usa copie che sei autorizzato a utilizzare.
