# Versioni di Flo-EMU

## 0.2.0 · Python puro

- Motore PC128 in Python 3.10+ con CPU 6809E, memoria, I/O, tastiera e cassette K7.
- Installazione dalla radice e pacchetto wheel senza dipendenze di esecuzione.
- Nuovo import `flo_emu` e compatibilità con `florenzi128`.
- Versione web in un unico HTML con il nuovo nome Flo-EMU.

Per migrare, disinstalla il vecchio pacchetto `florenzi128` prima di installare `flo-emu`. Gli script possono continuare a usare la classe PC128. Il motore Python riproduce il tempo di esecuzione della demo senza generare immagini o audio.

## 0.1.0 · Florenzi 128

Prima API Python con processo Node.js e motore JavaScript. [Sorgenti storici](https://github.com/Alexander291938937/Flo-EMU/tree/v0.1.0/python).
