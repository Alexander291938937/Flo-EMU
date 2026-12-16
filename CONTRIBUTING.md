# Come contribuire a Flo-EMU

## Segnalare un problema

Cerca prima tra le [segnalazioni aperte](https://github.com/Alexander291938937/Flo-EMU/issues). Indica modello, versione, sistema operativo e se usi il desktop oppure il browser. Descrivi i passaggi partendo da una nuova sessione e riporta il messaggio di errore esatto. Non pubblicare password, ROM o stati di memoria.

## Desktop e motore C++

Segui la [guida di compilazione](native/README.md), poi esegui i test con CTest. Per controllare una CPU o il bus descrivi il programma usato e indica i valori attesi di PC, cicli e registri. L’esempio Somma calcola 42 senza ROM.

## Versione web

Apri index.html in un browser recente oppure servilo da un server statico locale. Se modifichi gli script o gli stili incorporati, aggiorna i relativi hash SHA-256 nella Content Security Policy del documento. Anche spazi e ritorni a capo cambiano il risultato. Controlla la console dopo il ricaricamento.

## Verifiche prima di una pull request

- [ ] Aprire la demo senza firmware e alternare Piatto e Vintage.
- [ ] Verificare che il PC128 sia selezionato al primo accesso e che MO6 si apra in una seconda scheda.
- [ ] Esportare e riaprire uno stato della demo, anche con password se la modifica interessa i salvataggi.
- [ ] Controllare i comandi su uno schermo stretto se cambia l’interfaccia.

Nella pull request descrivi il comportamento precedente, quello atteso e le prove eseguite.
