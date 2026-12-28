# Línea de comandos

`DiskSense.Cli` funciona en la terminal y no necesita Qt. La orden va primero, después la carpeta y al final las opciones:

```sh
DiskSense.Cli cleanup ~/Descargas --older-than=30
```

## Qué hace hoy

| Orden | Qué hace |
|---|---|
| `scan CARPETA` | Cuenta los archivos. Ver [escaneo](escaneo.md). |
| `cleanup CARPETA` | Enseña los restos que encuentra, sin tocarlos. Ver [limpieza](limpieza.md). |
| `dedupe CARPETA` | Dice que la búsqueda no está terminada y acaba con 1. Ver [duplicados](duplicados.md). |
| `export json ARCHIVO` o `export csv ARCHIVO` | Dice que no hay ningún escaneo guardado y acaba con 1. Ver [índice](indice.md). |
| `--version` | Escribe la versión. |

Sin órdenes, enseña la ayuda. Una orden que falla acaba con el código 1 y explica por qué en la salida de errores.

El nombre de un archivo puede llevar caracteres que la terminal toma por órdenes, como la de borrar la pantalla. Salen como `?`.

## Qué está apagado

`dedupe --action`, `cleanup --simulate=0`, `cleanup --undo-quarantine` y `secure-delete` acaban con 1 sin tocar nada.

## Qué falta

- `similar` y `treemap` solo contestan que no están hechas, y acaban con 0.
- Una opción mal escrita no se avisa: se ignora.
- No hay `--help`, aunque la ayuda sale igual, con el código 1.
