# Come contribuire a Flo-EMU

## Segnalare un problema

Cerca prima tra le [segnalazioni aperte](https://github.com/Alexander291938937/Flo-EMU/issues). Se non trovi lo stesso problema, descrivi una sequenza breve che lo riproduca partendo da una nuova scheda.

Indica il modello, il browser, il sistema operativo e se usi GitHub Pages o una copia locale. Per un problema di caricamento aggiungi formato, dimensione del file e modalità di avvio. Riporta il messaggio di errore esatto. Non pubblicare password, ROM o stati di memoria.

## Motore Python

Dalla radice esegui `python -m pip install .` e poi `python examples/somma.py`. Il risultato atteso è 42. Descrivi il programma usato e indica i valori attesi di PC, cicli e registri.

## Versione web

La copia pubblica contiene il file HTML già pronto. Apri `index.html` in un browser recente oppure esegui dalla radice del repository, con Python 3 installato, il comando seguente.

```sh
python -m http.server 8000 --bind 127.0.0.1
```

Visita [localhost:8000](http://localhost:8000/). Se modifichi gli script o gli stili incorporati, aggiorna i relativi hash SHA-256 nella Content Security Policy del documento. Anche spazi e ritorni a capo cambiano il risultato. Controlla la console dopo il ricaricamento.

## Verifiche prima di una pull request

- [ ] Aprire la demo senza firmware e alternare Piatto e Vintage.
- [ ] Verificare che il PC128 sia selezionato al primo accesso e che MO6 si apra in una seconda scheda.
- [ ] Esportare e riaprire uno stato della demo, anche con password se la modifica interessa i salvataggi.
- [ ] Controllare i comandi su uno schermo stretto se cambia l’interfaccia.

Nella pull request descrivi il comportamento precedente, quello atteso e le prove eseguite. Per i cambiamenti grafici puoi allegare una schermata della demo senza ROM.
