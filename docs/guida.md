[← Flo-EMU](../README.md) · [Apri l’emulatore](https://alexander291938937.github.io/Flo-EMU/)

# Guida all’uso

## Orientarsi nella console

Il pannello a destra del monitor si sposta sotto lo schermo sui telefoni. La barra sotto il monitor contiene pausa, audio, tastiera, joystick e schermo intero. Premi di nuovo **Tastiera** o **Joystick** per chiudere i comandi sullo schermo.

| Scheda | Operazioni |
| --- | --- |
| **Avvio** | Apri la ROM, scegli BASIC, riavvia il computer o prova la demo. |
| **Supporti** | Carica e controlla cassette, floppy e cartucce. Per una BigRom scegli **ROM / BigRom** e indica l'ordinamento dei banchi. |
| **Stati** | Salva, ripristina o trasferisci una sessione. Puoi anche tornare indietro di un secondo. |
| **Opzioni** | Regola video, audio e comandi. Apri **Catture e debug** per foto, registrazioni e debugger. |

Usa **Cambia sistema** accanto al nome del computer per scegliere un altro modello. **Laboratorio** nella barra superiore apre le cinque schede didattiche. Seleziona **Emulatore** per tornare alla console.

## ROM e avvio

Il PC128 è il modello iniziale e avvia automaticamente PC128 OPEN, firmware indipendente in anteprima. I risultati e i limiti sono nella [scheda v0.4.3](release-0.4.3.md). Per sostituire il firmware integrato con una tua ROM autorizzata, segui la procedura qui sotto. Nel pannello **Avvio** usa **Apri ROM PC128** e seleziona `pc128.rom` da 64 KiB. Se il firmware è suddiviso in due parti da 32 KiB, apri **Gestisci ROM e cartucce**, scegli **Sistema** e seleziona insieme le due parti. Estrai prima gli eventuali archivi ZIP.

Il browser conserva una copia locale della ROM per il modello selezionato. Per rimuoverla apri **Gestisci ROM e cartucce**, scegli **Sistema** e premi **Rimuovi ROM di sistema**. La navigazione privata e la cancellazione dei dati del sito possono eliminare anche i salvataggi locali.

## Tastiera e controlli

Dopo aver avviato BASIC, fai clic o tocca il monitor per indirizzare i tasti all’emulatore. Su telefono apri **Tastiera** sotto lo schermo. Le schede **ABC**, **123 / F** e **Simboli** permettono di raggiungere lettere, tasti funzione e punteggiatura.

Per provare un listato, apri **Opzioni → Comandi → Incolla testo**, inserisci queste righe e premi **Digita**. Conferma l’ultima riga con Invio se necessario.

```basic
10 FOR I=1 TO 5
20 PRINT I
30 NEXT I
RUN
```

Il programma stampa i numeri da 1 a 5. Per un gioco con joystick apri **Joystick** sotto il monitor e controlla le assegnazioni in **Opzioni → Comandi → Joystick e gamepad**.

## Cassette

1. Scegli **Avvio → Apri nastro** e seleziona un file K7, K5 o WAV compatibile.
2. Alla prima richiesta, conferma per tentare il caricamento immediato. Scegli **Annulla** per inserire il nastro e decidere quando avviare la lettura.
3. Per ripartire dall’inizio premi **Stop**, **Riavvolgi** e **Play**.

L’avvio rapido è adatto ai binari compatibili. Per un nastro dati avvia il programma che deve leggerlo e scegli la modalità manuale. Un file WAV deve contenere un segnale di cassetta riconoscibile.

## Audio e scheda SN76489AN
La scheda è disattivata di default. In Windows scegli **Opzioni → SN76489AN: $A7FF** (oppure $A7FE) e **Visualizza → Audio**. Nel browser scegli **Opzioni → Audio → Scheda audio SN76489AN** e **Attiva audio**. L'indirizzo deve corrispondere al programma. Per ascoltare il nastro disattiva temporaneamente il caricamento accelerato; quando il motore legge velocemente l'audio viene sospeso anche se attivo.

## Dischi

Apri **Supporti → Floppy**, carica il firmware del controller `cd90-640.rom` e inserisci un’immagine FD o SAP. **Elenca file** permette di esaminarne il contenuto. Se modifichi il disco, usa **Esporta FD** e rimonta la copia esportata prima di salvare lo stato. Conserva l’originale separatamente.

## Stati e trasferimento

| Comando | Risultato |
| --- | --- |
| **Salva stato** | Aggiorna il salvataggio locale della configurazione corrente. |
| **Ripristina stato** | Cerca uno stato compatibile nel browser e riprende l’esecuzione. |
| **Esporta .state** | Crea un file trasferibile senza password. |
| **Esporta con password** | Crea un file cifrato con AES-256-GCM. La password non è recuperabile dal sito. |
| **Apri .state** | Legge il file selezionato e chiede la password se necessario. Puoi anche trascinare il file sulla pagina. |

Per trasferire una sessione su un altro dispositivo, esporta lo stato, apri lo stesso modello e carica la stessa ROM sul nuovo dispositivo. Se usavi cartucce o dischi, rimonta le stesse immagini. Infine apri il salvataggio.

I nuovi stati includono la cassetta inserita. Gli stati precedenti possono richiedere di riaprire il nastro e usare la stessa modalità di avvio. Il file può contenere programmi e dati presenti in memoria. Tienilo privato. La protezione con password riguarda solo il file esportato con l’apposito comando.

## DCMOTO per Windows

I profili del gruppo **DCMOTO per Windows** richiedono un emulatore esterno. Installa o prepara la tua copia di DCMOTO, quindi:

1. Scarica e apri il [desktop Flo-EMU per Windows](https://github.com/Alexander291938937/Flo-EMU/releases/latest/download/Flo-EMU-Windows-x64.exe).
2. Scegli **Avvio → Avvia DCMOTO esterno** e seleziona l’eseguibile di DCMOTO.
3. Nella finestra di DCMOTO scegli il modello che ti serve.

Il browser non può aprire direttamente un eseguibile locale. Gli stati Flo-EMU e quelli nativi di DCMOTO hanno formati diversi.

## Risoluzione dei problemi

| Sintomo | Verifica |
| --- | --- |
| La ROM viene rifiutata | Controlla il modello selezionato, la dimensione e l’estrazione dello ZIP. |
| La tastiera non risponde | Controlla la pausa e fai clic sul monitor per riportare lì il cursore. |
| Il nastro non parte | Controlla la modalità di lettura e prova a riavvolgere prima di premere Play. |
| Lo stato è incompatibile | Verifica modello, ROM e supporti. La sola estensione non identifica il formato di un altro emulatore. |
| Il browser ha aggiunto `.txt` | Il lettore riconosce anche `.state.txt` se il contenuto binario originale è intatto. |
| Manca l’audio | Premi **Attiva audio** e verifica il volume nel pannello di controllo. |

Se il problema persiste, [apri una segnalazione](https://github.com/Alexander291938937/Flo-EMU/issues/new/choose) indicando i passaggi per riprodurlo.
