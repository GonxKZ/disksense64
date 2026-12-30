# Línea de comandos

`DiskSense.Cli` funciona en la terminal y no necesita Qt. Primero va la orden y detrás la carpeta o el archivo. Las opciones van donde se quiera:

```sh
DiskSense.Cli cleanup ~/Descargas --older-than=30
```

`DiskSense.Cli --help` enseña las órdenes. `--help` detrás de una de ellas enseña sus opciones.

## Qué hace hoy

| Orden | Qué hace |
|---|---|
| `scan CARPETA` | Cuenta los archivos y suma sus tamaños. Ver [escaneo](escaneo.md). |
| `cleanup CARPETA` | Enseña los restos que encuentra, sin tocarlos. Ver [limpieza](limpieza.md). |
| `export FORMATO ARCHIVO` | Escribe los archivos de los escaneos guardados. El formato es `json` o `csv`. En [índice](indice.md) está qué se guarda. |
| `dedupe CARPETA` | Dice que la búsqueda no está terminada. Ver [duplicados](duplicados.md). |
| `secure-delete ARCHIVO` | Dice que está apagada. Ver [limpieza](limpieza.md). |
| `--version` | Escribe la versión. |

Lo que no entiende es un error y no llega a empezar: una opción que no existe, un número con letras, un argumento de más. Si el nombre de la carpeta empieza por un guion, va detrás de dos: `DiskSense.Cli scan -- -copia`.

El nombre de un archivo puede llevar caracteres que la terminal toma por órdenes, como la de borrar la pantalla. Salen como `?`.

### Códigos de salida

| Código | Qué significa |
|---|---|
| 0 | Ha hecho lo que se le pide. |
| 1 | No ha podido. |
| 2 | La orden está mal escrita, y no ha hecho nada. |
| 3 | Ha terminado, pero no ha podido leer una parte. |

La salida de errores dice por qué.

### Para otros programas

Con `--json`, la orden escribe un documento JSON en la salida estándar y manda los mensajes a la de errores. Con `--quiet` no hay mensajes: quedan lo que se pide y los errores.

```sh
DiskSense.Cli scan ~/Descargas --json
DiskSense.Cli cleanup ~/Descargas --json --quiet > restos.json
```

| Orden | Qué lleva el documento |
|---|---|
| `scan` | `folder`, `files`, `bytes` y `milliseconds` |
| `cleanup` | `folder`, `simulated`, `bytes` y `candidates`: de cada resto, `path`, `type`, que es `file` o `folder`, y `size` |
| `export` | `path`, `format` y `files` |

`files` cuenta archivos, y `bytes` y `size` son bytes. Si una ruta tiene bytes que no son texto, el documento la repite, exacta, en `folder_base64` o en `path_base64`. El formato está en [Exportar](#exportar). Si algo falla no hay documento, solo el mensaje.

### Exportar

`export json` escribe una lista con `path` y `size` de cada archivo. `export csv` escribe lo mismo en columnas, con una fila por archivo. Si el destino ya existe, el archivo nuevo ocupa su sitio cuando está entero, así que un disco lleno no estropea el anterior. Si se corta el programa a medias, el anterior tampoco cambia, y al lado queda un `.disksense-….part` que se puede borrar.

Con `-` en lugar del destino, la lista sale por la salida estándar:

```sh
DiskSense.Cli export csv - > archivos.csv
```

En Linux un nombre puede llevar bytes que no son texto, y ni JSON ni CSV los admiten. En `path` salen como `�`, y `path_base64` lleva la ruta exacta escrita en Base64, un formato que pasa cualquier byte a letras y números. En JSON ese campo está solo cuando hace falta. En CSV la columna está siempre, y vacía si `path` ya es exacta.

## Qué está apagado

`dedupe --action`, `cleanup --simulate=0`, `cleanup --quarantine`, `cleanup --undo-quarantine` y `secure-delete` acaban con 1 sin tocar nada, también con la variable `DISKSENSE_ALLOW_DELETE=1`. Las demás opciones de esas órdenes ya se comprueban: `--min-size`, el tamaño mínimo en `dedupe`, y `--passes`, `--verify` y `--pattern`, las pasadas, la comprobación y lo que se escribe encima en `secure-delete`.

## Qué falta

- Ninguna orden acaba todavía con 3. Si `scan` no puede leer una carpeta de dentro, escribe un aviso, sigue con las demás y acaba con 0. `cleanup` se la salta sin avisar y también acaba con 0.
- `scan` escribe esos avisos también con `--quiet`.
