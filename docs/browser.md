# Flo-EMU Web

[Apri nel browser](https://alexander291938937.github.io/Flo-EMU/) · [Guida](guida.md)

![PC128 Flo-EMU Edition web](previews/web-desktop.png)

## Primo avvio

Il profilo PC128 Olivetti Prodest (FLO-EMU Edition) avvia automaticamente il firmware OPEN integrato. E' una ROM indipendente sperimentale: puoi sostituirla con una tua ROM autorizzata, oppure usare la demo Tramonto. Per l'audio premi **Attiva audio**. Apri un K7 da **Apri nastro** e ritrovalo in **Opzioni > Recenti**; usa Stati per riprendere la stessa partita. Il file HTML offline ha il proprio archivio locale.

[Rapporto completo web v0.4.5](release-0.4.5.md) · [Rapporto del motore v0.4.4](release-0.4.4.md).

## Scheda audio opzionale

In **Opzioni → Audio → Scheda audio SN76489AN** scegli $A7FE o $A7FF in base al programma, poi premi **Attiva audio**. La scheda parte disattivata. Il DAC originale resta disponibile. Gli stati conservano anche i registri del chip; durante la lettura accelerata l’uscita rimane sospesa. Per sentire il rumore del nastro disattiva temporaneamente il caricamento accelerato automatico e regola Ascolto nastro.

## Cassette BIN multistadio

La modalità **Automatico · BIN o BASIC** usa il caricamento sequenziale per i BIN con ulteriori blocchi dopo il primo fine file, tramite il firmware selezionato. Con PC128 OPEN si usa il caricatore indipendente; con la ROM storica si usa il percorso del BASIC 1.0. Il registratore rimane armato in Play: il nastro avanza solo quando il programma attiva il motore. I BIN semplici mantengono l’avvio rapido.

**Caricamento accelerato automatico** (attivo di default) esegue più fotogrammi emulati per aggiornamento dello schermo solamente a motore acceso, senza modificare la frequenza della CPU emulata o la sequenza dei bit. L’audio viene sospeso durante l’accelerazione e la cronologia di rewind riparte alla velocità normale; la registrazione GIF/WebM e su cassetta rimane a velocità normale. L’accelerazione dipende dalle prestazioni del computer e non equivale a un’iniezione istantanea dei blocchi. Il registratore mostra se il motore è fermo con PLAY armato, se sta leggendo e la percentuale del nastro fisico sintetizzato consumata.

## Palette video

Nel pannello video, scegli **EF9369 · gamma 2,8** per la curva analogica del
chip Thomson, oppure **Lineare** per la resa storica. La conversione riguarda
soltanto l’uscita RGB, compresi bordo, PNG/GIF/WebM e composito diagnostico;
i dati grezzi, la palette hardware e i salvataggi non cambiano.
Riferimento: [EF9369, scheda tecnica originale, p. 7](https://filedn.eu/l8fxcG16N8iQwXfMASdK9c4/DAI/doctechnique/Scans_Docs_De_PJ/Thomson_EF9369_Single_Chip_Color_Palette.pdf#page=7).

## Firmware indipendenti / OPEN ROM

Il modello PC128 avvia automaticamente il firmware OPEN integrato, senza file esterni. Per sostituirlo con una tua ROM di sistema autorizzata da 64 KiB, usa **Avvio → Apri ROM PC128**. L’identificazione delle OPEN ROM
usa il formato a quattro banchi PC128OPN, non un hash fisso. Il menu mostra
**Avvia BASIC 128**, **Avvia monitor OPEN** e il caricatore K7 sperimentale.
Con ROM sconosciute non uniformi e vettori di reset plausibili, il browser
chiede una conferma e lascia usare il menu nativo della ROM. Non viene eseguito
automaticamente alcun comando di caricamento del BASIC originale. Le ROM storiche non sono incluse nella distribuzione. Il BASIC 128 di PC128 OPEN è ancora parziale; la compatibilità di firmware, caricatore K7,
ABI e programmi legacy non è garantita. Consulta i [risultati e i limiti della v0.4.3](release-0.4.3.md).

## Sistemi disponibili

| Sistema | Ambiente | Requisiti e limiti |
| --- | --- | --- |
| [Olivetti Prodest PC128](https://alexander291938937.github.io/Flo-EMU/) | Browser · predefinito | PC128 OPEN integrato; BASIC 128 parziale. ROM storica facoltativa, non inclusa. |
| [Thomson MO6](https://alexander291938937.github.io/Flo-EMU/?model=mo6) | Browser | ROM MO6, tre revisioni riconosciute |
| [Thomson MO5NR](https://alexander291938937.github.io/Flo-EMU/?model=mo5nr) | Browser · sperimentale | BASIC locale, senza rete Nanoréseau |
| Altri profili DCMOTO | Windows · applicazione esterna | Desktop C++ e una copia di DCMOTO per Windows · [Istruzioni](guida.md#dcmoto-per-windows) |

Il menu **Cambia sistema** consente di aprire un secondo modello in una nuova scheda senza interrompere la sessione corrente.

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

