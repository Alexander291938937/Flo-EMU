# Flo-EMU C++ (anteprima)

Il motore nativo porta direttamente il codice 6809E e PC128 di `flo_emu/`; la cartella Python rimane intatta. L'eseguibile Win32 contiene la demo e non richiede un interprete. Per funzionalità incluse e limitazioni vedi [le note dell'anteprima](RELEASE.md).

## Compilazione e test

Servono CMake e un compilatore C++17. Su Windows usa un terminale con Visual Studio Build Tools:

```sh
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Su Linux servono inoltre gli header di OpenSSL per leggere e scrivere gli stati; su Windows si usa la crittografia del sistema.

Con Visual Studio, apri `build/Release/Flo-EMU.exe`. Il flag `--smoke-test` apre la finestra, disegna otto fotogrammi e verifica il debugger, il salvataggio e il motore prima di uscire. Su Linux si costruisce solo `flo_verify`: `build/flo_verify --benchmark` misura separatamente emulazione e conversione RGB, senza attesa del fotogramma o presentazione a schermo.
