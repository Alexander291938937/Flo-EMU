"""Profili hardware e programmi dimostrativi di Flo-EMU."""

PROFILES = {
    "mo5nr": {
        "file": "mo5nr.rom",
        "hashes": ["0971e6e33c2ec6547424323bfcf9467182edd751caa4f8818d387cc80b3bdb2d"],
        "short": "MO5NR",
        "title": "Thomson MO5NR",
    },
    "mo6": {
        "file": "mo6-v3.rom",
        "hashes": [
            "0260b41a21339eec156a941f6b24826891060c8b6402fcb66a4004d49138d8db",
            "9d387585f1df53207bafb7926053d3e541b8b8cc38aacab8fece92bc99ac95dd",
            "357135a8804f97148fcf30e6ea96c800005570bb0c6906b40d15ca9e30e4fc9b",
        ],
        "short": "MO6",
        "title": "Thomson MO6",
    },
    "pc128": {
        "file": "pc128.rom",
        "hashes": ["73bd613fe171d6486a1a0ae50d526a643c0201a904081d215cd4646876a0e038"],
        "short": "PC128",
        "title": "Olivetti Prodest PC128",
    },
}
CONTACTS = {
    "mo5nr": [
        ["N", ", <", ". >", "@ ^", "Spazio", "X", "W", "Shift"],
        ["EFF", "INS", "Home", "→", "↓", "←", "↑", "BASIC"],
        ["J", "K", "L", "M", "B", "V", "C", None],
        ["H", "G", "F", "D", "S", "Q", "RAZ", None],
        ["U", "I", "O", "P", "/ ?", "* :", "Invio", None],
        ["Y", "T", "R", "E", "Z", "A", "CNT", None],
        ["7 '", "8 (", "9 )", "0", "- =", "+ ;", "ACC", None],
        ["6 &", "5 %", "4 $", "3 #", '2 "', "1 !", "STOP", None],
    ],
    "mo6": [
        ["N", ", ?", "; .", "# @", "Spazio", "X", "W", "Shift"],
        ["EFF", "INS", "> <", "→", "↓", "←", "↑", "BASIC"],
        ["J", "K", "L", "M", "B", "V", "C", "Caps"],
        ["H", "G", "F", "D", "S", "Q", "RAZ", "F1 F6"],
        ["U", "I", "O", "P", ": /", "$ &", "Invio", "F2 F7"],
        ["Y", "T", "R", "E", "Z", "A", "CNT", "F3 F8"],
        ["7 è", "8 !", "9 ç", "0 à", "- \\", "= +", "ACC", "F4 F9"],
        ["6 _", "5 (", "4 '", '3 "', "2 é", "1 *", "STOP", "F5 F10"],
        ["[ {", "] }", ") °", "^ ¨", "ù %", None, None, None],
    ],
    "pc128": [
        ["N", "M", ", ;", "[ {", "Spazio", "X", "Z", "Shift"],
        ["EFF", "INS", "- _", "→", "↓", "←", "↑", "BASIC"],
        ["J", "K", "L", "Ñ", "B", "V", "C", "Caps"],
        ["H", "G", "F", "D", "S", "A", "RAZ", "F1 F6"],
        ["U", "I", "O", "P", ". :", "+ *", "Invio", "F2 F7"],
        ["Y", "T", "R", "E", "W", "Q", "CNT", "F3 F8"],
        ["7 /", "8 (", "9 )", "0 =", "' £", "] }", "ACC", "F4 F9"],
        ["6 &", "5 %", "4 $", "3 §", '2 "', "1 !", "STOP", "F5 F10"],
        ["> <", "# ↑", "ç ?", "¿ @", "¡ ¨", None, None, None],
    ],
}
REGISTERS = {
    42944: [
        "PIA · Porta A",
        "Pulsante penna su PA1 e ingresso nastro su PA7.",
        "PA0 piano video, PA2 mute, PA3 tastiera, PA4 LED, PA5 ROM, PA6 nastro.",
    ],
    42945: [
        "PIA · Porta B",
        "PB7 vale 0 quando il contatto selezionato è chiuso.",
        "PB0 buzzer, PB1–3 riga, PB4–6 colonna.",
    ],
    42946: [
        "PIA · CRA",
        "Controllo e flag della porta A.",
        "Il bit 2 seleziona DDRA (0) o dati A (1).",
    ],
    42947: [
        "PIA · CRB",
        "Controllo e flag della porta B.",
        "Il bit 2 seleziona DDRB (0) o dati B (1).",
    ],
    42955: [
        "Estensione MO5",
        "Valore di ritorno da verificare.",
        "Selezione compatibile MO5 per cartuccia o espansione RAM.",
    ],
    42956: [
        "Giochi · Porta A",
        "Direzioni joystick secondo la configurazione PIA.",
        "Uscite condivise con la stampante.",
    ],
    42957: [
        "Giochi · Porta B",
        "Pulsanti dei joystick secondo la direzione dei pin.",
        "Sei bit bassi per il DAC.",
    ],
    42958: [
        "Giochi · CRA",
        "Controllo e flag A.",
        "Selezione DDRA o porta dati A con il bit 2.",
    ],
    42959: [
        "Giochi · CRB",
        "Controllo e flag B.",
        "Selezione DDRB o porta dati B con il bit 2.",
    ],
    42970: [
        "Palette · Dati",
        "Restituisce un byte e incrementa l’indice modulo 32.",
        "Prima verde e rosso, poi blu. Ogni byte fa avanzare l’indice.",
    ],
    42971: [
        "Palette · Indice",
        "Indice del prossimo byte da leggere o scrivere.",
        "Imposta i cinque bit bassi. Il colore n inizia all’indice 2 × n.",
    ],
    42972: [
        "Modo video",
        "Nessun ritorno affidabile del modo corrente.",
        "Seleziona il formato dei pixel. Es. $21 per bitmap a quattro colori.",
    ],
    42973: [
        "Sistema 2",
        "I quattro bit alti sono osservabili su $A7E4 con penna disabilitata.",
        "Bit 7–6 pagina video, 5 ROM interna, 4 BASIC 128, 3–0 bordo.",
    ],
    42980: [
        "Penna ottica",
        "SYS2 alto oppure byte alto del contatore della penna.",
        "Il bit 0 commuta il significato delle letture del Gate Array.",
    ],
    42981: [
        "Pagina RAM",
        "Registro RAM basso o contatore basso con conferma dell’interrupt della penna.",
        "Con SYS1.4 attivo, i bit 2–0 selezionano la pagina RAM.",
    ],
    42982: [
        "Cartuccia",
        "Registro cartuccia o segnali temporali della penna.",
        "Con SYS1.6 attivo, il bit 5 seleziona RAM, il 6 abilita scrittura e 2–0 scelgono la pagina.",
    ],
    42983: [
        "Sistema 1",
        "Stato video e penna. Il valore letto può differire da quello scritto.",
        "Il bit 4 abilita la paginazione RAM e il bit 6 la gestione cartuccia tramite $A7E6.",
    ],
}
REGIONS = [
    (
        0,
        8191,
        "Memoria video",
        "Il bit PA0 seleziona il piano visibile alla CPU. Ogni piano occupa 8 KiB della pagina fisica 0.",
    ),
    (
        8192,
        24575,
        "RAM fissa",
        "La CPU vede sempre la pagina 1. Nella disposizione fisica adottata la metà alta della pagina viene prima "
        "di quella bassa.",
    ),
    (
        24576,
        40959,
        "RAM commutabile",
        "Con il bit 4 di SYS1 attivo, i tre bit bassi di $A7E5 selezionano una delle otto pagine. Cambia pagina "
        "per seguire lo stesso indirizzo in RAM.",
    ),
    (
        40960,
        42943,
        "ROM di espansione",
        "Finestra riservata alla ROM di un eventuale controller esterno. Il valore letto in assenza di periferica "
        "resta da misurare.",
    ),
    (
        42944,
        43007,
        "Registri I/O",
        "Le due PIA e il Gate Array condividono questa zona con eventuali espansioni. Una lettura CPU può cambiare "
        "lo stato interno.",
    ),
    (
        43008,
        45055,
        "Area non assegnata",
        "Il profilo di base non associa dispositivi a questo intervallo. Il livello del bus libero è ancora "
        "incerto.",
    ),
    (
        45056,
        61439,
        "BASIC / cartuccia",
        "La finestra può esporre BASIC, una cartuccia esterna o RAM. Nel profilo a quattro banchi le letture da "
        "$BFFC a $BFFF possono cambiare banco.",
    ),
    (
        61440,
        65535,
        "Monitor e vettori",
        "ROM di sistema selezionata tramite PA5. Gli ultimi due byte, $FFFE e $FFFF, contengono il vettore di "
        "reset del 6809E.",
    ),
]
PROGRAMS = {
    "Palette": [
        [[142, 167, 218], "LDX #$A7DA", "Punta al registro dati della palette."],
        [[134, 10], "LDA #$0A", "La voce 5 inizia al byte 10."],
        [[167, 1], "STA 1,X", "Imposta l’indice scrivendo a $A7DB."],
        [[204, 58, 7], "LDD #$3A07", "Prepara verde e rosso in A, blu in B."],
        [[167, 132], "STA ,X", "Invia il primo byte al Gate Array."],
        [[231, 132], "STB ,X", "Completa il colore e incrementa l’indice."],
        [[19], "SYNC", "Ferma il programma dopo la seconda scrittura."],
    ],
    "Somma": [
        [[79], "CLRA", "Azzera il totale in A."],
        [[198, 5], "LDB #5", "Inizia il conto alla rovescia da cinque."],
        [[247, 33, 1], "STB $2101", "Copia il contatore in una cella di appoggio."],
        [[187, 33, 1], "ADDA $2101", "Somma il contatore al totale in A."],
        [[90], "DECB", "Sottrae uno da B. Se B arriva a zero, si accende Z."],
        [[38, 247], "BNE $2003", "Se Z è spento, torna alla copia del contatore."],
        [[183, 33, 0], "STA $2100", "Scrive il totale in RAM."],
        [[19], "SYNC", "Attende un segnale di interrupt."],
    ],
    "Stack": [
        [
            [16, 206, 80, 0],
            "LDS #$5000",
            "Imposta lo stack di sistema e abilita il riconoscimento di NMI.",
        ],
        [[134, 21], "LDA #21", "Carica il valore da raddoppiare."],
        [
            [141, 4],
            "BSR $200C",
            "Salva sullo stack il ritorno a $2008 e salta alla subroutine.",
        ],
        [[183, 33, 0], "STA $2100", "Registra il valore restituito."],
        [[19], "SYNC", "Conclude la prova in attesa di un interrupt."],
        [[72], "ASLA", "Sposta A di un bit a sinistra."],
        [[57], "RTS", "Recupera dallo stack il PC di ritorno."],
    ],
}
