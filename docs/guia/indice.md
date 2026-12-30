# Índice

El índice es la lista de archivos que ha encontrado el [escaneo](escaneo.md), con una entrada por ruta. De ahí salen, entre otras cosas, el mapa y las exportaciones.

## Qué hace hoy

Se guarda en el disco, y los dos programas usan el mismo: lo que escanea la consola lo ve la ventana, también otro día. Si un archivo se vuelve a escanear, su entrada se cambia por la nueva. Escanear otra carpeta no quita lo que ya había de las anteriores.

De cada archivo se apuntan la ruta, el tamaño, las fechas, los atributos, el disco en el que está con su número dentro de él y la firma. Lo que hay dentro del archivo no se guarda.

### Dónde está

| Sistema | Archivo |
|---|---|
| Linux | `~/.local/share/disksense64/index.sqlite` |
| Linux, si la variable `XDG_DATA_HOME` tiene una ruta | `$XDG_DATA_HOME/disksense64/index.sqlite` |
| Windows | `%LOCALAPPDATA%\DiskSense64\index.sqlite` |

Es una base de datos de [SQLite](https://www.sqlite.org/), así que se puede abrir con cualquier programa que las lea. Los nombres de los archivos dicen mucho de una persona: en Linux se crea con permiso solo para su dueño.

### Cuánto ocupa

Unos 230 MB por cada millón de archivos, con rutas de 50 letras. Con rutas más largas ocupa más, porque cada una está dos veces: en la lista y en el orden que permite encontrarla. Cuando se quitan entradas el archivo no encoge, pero ese sitio se aprovecha para las siguientes.

### Cómo borrarlo

Cierra antes los dos programas. En Linux:

```sh
rm ~/.local/share/disksense64/index.sqlite*
```

El asterisco se lleva también `index.sqlite-journal`, si lo hay. Es donde SQLite apunta cómo deshacer lo que está guardando, y solo se queda ahí cuando el programa se corta a mitad.

Se borra la lista, no los archivos que nombra. El siguiente escaneo la empieza de nuevo.

### Si no se puede guardar

El escaneo sigue, y el programa usa lo que ha encontrado hasta que se cierra. En la terminal sale el motivo, detrás de `The index cannot be saved in` y el nombre del archivo:

| Lo que dice | Qué pasa |
|---|---|
| `database or disk is full` | No queda sitio en el disco. |
| `attempt to write a readonly database` | No hay permiso para escribir en el archivo o en su carpeta. |
| `unable to open database file` | No hay permiso para abrir el archivo. |
| `database is locked` | Otro programa lleva más de 30 segundos guardando en él. |
| `file is not a database` o `database disk image is malformed` | El archivo está dañado. No se toca: hay que borrarlo y volver a escanear. |
| `another version of DiskSense64 wrote it` | Es de una versión más nueva del programa. Tampoco se toca. |

## Qué falta

- La búsqueda de duplicados y la de los archivos más grandes todavía no lo usan. Tampoco se puede buscar un archivo por su nombre, aunque el índice ya sabe hacerlo.
- Un archivo que ya no existe sigue en el índice. El índice sabe retirar lo que un escaneo entero ya no encuentra, pero los dos programas aún no le dicen cuándo empieza ni cuándo acaba cada uno.
- Si no se puede guardar, la consola escribe el motivo pero acaba con 0, y la ventana no lo enseña: hay que abrirla desde una terminal para verlo.
