# Flo-EMU v0.4.4 – SN76489AN opzionale (anteprima)

Il PC128 OPEN integrato di v0.4.3 rimane invariato bit per bit. La novità è una periferica audio indipendente nel motore di emulazione, sia Windows C++ sia HTML autonomo. Non occorre il computer fisico, una ROM commerciale o DCMOTO per provare la nuova periferica.

## Come si attiva

- Windows: **Opzioni → SN76489AN: $A7FF** (oppure $A7FE), quindi **Visualizza → Audio**.
- Browser: **Opzioni → Audio → Scheda audio SN76489AN**, seleziona il jumper e premi **Attiva audio**.
- Per un programma che scrive a $A7FF, seleziona $A7FF prima dell'avvio. Se scrive a $A7FE, scegli quello. Disattivata è l'impostazione di partenza; cambia indirizzo solo se richiesto dal software.
- La scheda è distinta dal DAC nativo e dal buzzer. La lettura accelerata della cassetta sospende l'uscita audio come in v0.4.3; termina automaticamente quando si ferma il motore.
- Il riavvio del computer emulato azzera il chip e conserva il jumper nell'attuale sessione. Gli stati e il rewind conservano configurazione, registri e fase del PSG. Gli stati legacy senza estensione sono letti con scheda disattivata.

## Implementazione

- Tre generatori a onda quadra, divisori a 10 bit, attenuazione a passi di 2 dB e mute per canale.
- Rumore periodico/bianco; tre frequenze fisse e quarta derivata dal terzo tono; registro a scorrimento e selezione latch/data.
- Clock di 3,576 MHz indicato nello schema della scheda di Dino Florenzi, diviso per 16 nel modello digitale. Comandi scritti sul solo indirizzo selezionato. Nessuna interferenza con la RAM, il Gate Array, la ROM o le porte PIA.
- I registri evolvono con il tempo emulato anche con l'uscita disattivata. Il mixer somma il segnale mono del PSG al DAC, buzzer e nastro, con il volume esistente.
- Estensione PSG nei byte riservati degli stati PC128S; quando assente rimangono a zero. La vecchia v0.4.3 non può ripristinare il PSG. Il checksum storico dei file senza PSG non cambia.

## Collaudo riproducibile, non musicale

`tests/psg_verify.cpp` e `tests/web-psg.mjs`: impostazioni disattivata, $A7FE/$A7FF, scritture all'indirizzo errato ignorate, registri dei tre toni, attenuazione/mute, rumore, reset, stato e fase dopo ripristino. Il test usa un singolo tono diagnostico, non un brano, e verifica 894 transizioni in un secondo (447 Hz, divisore 250) e 48.000 campioni PCM. Il vettore di stato deterministico è identico nei due motori. CTest mantiene le verifiche di CPU, stati, nastri, video e input. Per il web: `node tests/web-tape.mjs` e `node tests/web-psg.mjs`.

## Limiti

Modello digitale sperimentale: non emula il circuito analogico della scheda, il segnale READY o l'esatta risposta transitoria del chip; non certifica la corrispondenza sonora con hardware reale. Una sola scheda selezionabile, nessuna seconda scheda in parallelo e nessuna YM2413. Non è stato collaudato il port Turrican SN76489AN su questa versione, né l'altoparlante del PC dell'utente. Il firmware OPEN continua a essere parziale e il collaudo grafico privato non fa parte di questa release. Non sono inclusi giochi, brani, dump storici o file di DCMOTO.

## Riferimenti hardware

- [Descrizione e schema della scheda SN76489AN MO/TO, Dino Florenzi](https://github.com/dinoflorenzi/THOMSON-MO-TO-SOUNDCARD/wiki/SN76489AN-MOTO-SOUND-CARD): jumper e oscillatore.
- [Scheda tecnica Texas Instruments SN76489AN](https://www.jelora.fr/files/rDWXlCQjnyRiJPFD08KL2XjYW0OCmxwsIOBlr4rLhUdADcilSAw3GLIsX5ChyQU6/SN76489.pdf): registri, divisori e attenuazione.

Implementazione autonoma, licenza MIT. Per le funzioni preesistenti vedere [v0.4.3](release-0.4.3.md).
