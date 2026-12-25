# Flo-EMU desktop C++

L'eseguibile rilasciato è portatile. Questa guida riguarda solo chi vuole compilarlo. Vedi le [note della release](RELEASE.md) per controlli, supporti e limiti.

## Windows x64, Visual Studio e vcpkg

```powershell
vcpkg install libvpx:x64-windows-static opus:x64-windows-static
cmake -S native -B build -A x64 "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake" -DVCPKG_TARGET_TRIPLET=x64-windows-static
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
.\build\Release\Flo-EMU.exe --smoke-test
```

Per una compilazione sperimentale senza WebM usa `-DFLO_ENABLE_WEBM=OFF`. Il pacchetto ufficiale include sempre entrambi i codificatori. Vedi [notices](notices) per le relative licenze. Lo smoke test avvia la finestra e verifica fotogrammi, modalità CRT, stati, debugger, laboratori e input virtuale; non richiede ROM o periferiche fisiche.

## Test del motore su Linux

Installa CMake, un compilatore C++17, pkg-config e gli header OpenSSL, libvpx e libopus. Configura da questa radice con `cmake -S native -B build -DCMAKE_BUILD_TYPE=Release`, compila e lancia `ctest --test-dir build --output-on-failure`.

I test sono eseguibili C++. CTest verifica CPU, cassette, salvataggi, grafica, controller e registrazione senza avviare un interprete.

**Opzioni → Recenti (Windows):** conserva localmente fino a sei sessioni
di firmware/distinti sistemi o Demo, con data/ora dell'apertura e miniatura
reale dell'area video emulata. Riapri avvia nuovamente il firmware originale
(previa verifica SHA-256 per le ROM esterne): non ripristina RAM, supporti
o stati. Le miniature e i metadati sono nel file locale
`%LOCALAPPDATA%/Flo-EMU/recent-v1.bin`; nessuna ROM e copiata. Si puo
rimuovere una voce oppure svuotare l'elenco senza eliminare ROM o salvataggi.
L'avvio predefinito resta PC128 OPEN integrata.

**Cassette recenti:** il pannello Recenti offre due raccolte separate (fino a sei
Cassette e sei Firmware). Si apre sulla lista Cassette quando non e vuota.
Ogni cassetta conserva il percorso originale, lo SHA-256, il metodo di caricamento
e il firmware/modello con cui era stata aperta. L'anteprima e un fotogramma reale
dell'emulatore, non una schermata del desktop. Riapri verifica entrambi i file e
ricarica la cassetta dall'inizio con il caricamento rapido o sequenziale normale;
non ripristina lo stato di gioco. File mancanti/modificati non vengono avviati.
Il vecchio formato FLR1 delle voci Firmware viene letto e migrato a FLR2, senza
copiare ROM o cassette nel file di cronologia.

**SN76489AN (v0.4.4):** Opzioni → SN76489AN, seleziona $A7FE oppure $A7FF e abilita Audio da Visualizza. La periferica parte disattivata; il test CTest `psg-expansion` verifica il modello digitale con impulsi sintetici, senza programmi commerciali. Vedi [rapporto](../docs/release-0.4.4.md).
