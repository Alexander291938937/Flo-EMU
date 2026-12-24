# Flo-EMU v0.4.3 - PC128 OPEN (anteprima)

Prima versione con firmware PC128 OPEN indipendente integrato nell'EXE Windows e nel singolo HTML. Il progetto non dipende da DCMOTO per l'avvio predefinito. Il firmware OPEN e' un'implementazione in sviluppo, NON una copia della ROM storica o un sostituto completamente equivalente.

## Novita
- Firmware OPEN da 64 KiB a quattro banchi, integrato e identico nei due frontend (SHA-256 `301aa85569e11c6b198a57e0de0a4fb335651f1683b2cef060c069b0c5965406`). BASIC, monitor e menu K7; real32 e variabili tipizzate parzialmente supportati; FRM0, FRM1 e JOYS verificati rispetto alla ROM originale.
- Caricamento rapido dei BIN semplici; caricamento sequenziale accelerato per i multistadio. Il nastro non avanza quando il PIA disattiva il motore, evitando di perdere sincronismo tra titolo e livello. Supporto anche ai segmenti opachi identificabili tra blocchi standard, senza ignorare CRC errati.
- Opzioni > Recenti: due elenchi (cassette e firmware, massimo sei ciascuno), miniature reali, selezione per riavviare il programma. Nel desktop rimangono i percorsi e gli hash; nel browser le cassette compatibili sono conservate localmente. Non e' un salvataggio della partita: usa Stati per quello.
- Bordi emulati dal registro SYSTEM2 ($A7DD), profilo gamma EF9369 2,8 oppure lineare. Rendering Win32 e web, controlli tastiera/joystick, cattura PNG, debugger e registrazioni mantenuti. I cambi colore del bordo durante il singolo fotogramma non sono ancora riprodotti in modo completo.
- Audio: da Visualizza > Audio in Windows, Attiva audio nel browser. Il caricamento accelerato sospende l'uscita finche' il motore legge; la velocita' normale torna quando si ferma.

## Collaudo misurato
| Verifica | Esito |
| --- | --- |
| ROM OPEN: suite BASIC/monitor | 50/50 PASS, piu' fixture PA3 |
| Confronto servizi FRM0/1 e JOYS | 84/84 risultati coincidenti nei casi provati |
| Corpus K7 locale (file distinti) | 2.276/2.276 accettati e verificati a livello di trasporto; NON 2.276 giochi verificati |
| Turrican 3 (cassetta locale) | Titolo, sosta, secondo stadio e mondo 1; nessuna modifica al gioco |
| Windows | Tre smoke test silenziosi, incluso avvio integrato e Recenti |
| HTML offline | Edge isolato, chiusura/riapertura, Boulder Dash e Hurrican riaperti da Recenti, comandi verificati |

## Limiti noti
La parita' funzionale con il PC128 originale non e' raggiunta: restano servizi Monitor, tipi/istruzioni BASIC e compatibilita' di giochi e periferiche da completare. Spy vs Spy e La Miniera di Diamanti non sono stati completati nei test. Le cassette possono essere leggibili senza avviarsi: occorre distinguere formato, firmware e core emulato. Nessun test conclusivo su hardware fisico o riproduzione audio SN76489 esterna. Non tutti i K7 conservano forme d'onda o formati proprietari. E' una pre-release di compatibilita', non una certificazione.

## Download
- `Flo-EMU-Windows-x64.exe`: eseguibile portatile Windows x64, non firmato.
- `Flo-EMU.html`: singolo file offline con ROM OPEN integrata.
- `Flo-EMU-Windows-x64-Completo.zip`: entrambi i programmi, documentazione e licenze.
- `SHA256SUMS.txt`: checksum degli asset.

Licenza MIT per Flo-EMU; il firmware OPEN ha la propria licenza MIT. Le ROM originali, le cassette commerciali e DCMOTO non sono incluse. Per usare il firmware storico, seleziona Apri ROM e fornisci una copia autorizzata. I marchi dei rispettivi titolari sono usati a scopo descrittivo.