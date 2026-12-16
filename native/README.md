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
