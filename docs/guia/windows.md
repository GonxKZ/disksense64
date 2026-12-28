# Windows

## Qué hace hoy

La consola y sus pruebas se compilan para Windows desde Linux, con MinGW-w64:

```sh
apt-get install --yes g++-mingw-w64-x86-64
cmake --preset windows
cmake --build --preset windows
```

El programa queda en `build/windows/bin/DiskSense.Cli.exe`. Nadie lo ha ejecutado todavía en un Windows.

## Qué falta

- Ejecutar las pruebas en un Windows de verdad.
- Compilar con Visual Studio.
- Compilar la ventana.
