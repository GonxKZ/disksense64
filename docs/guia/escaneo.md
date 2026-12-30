# Escaneo

El escaneo recorre una carpeta con todo lo que tiene dentro y apunta de cada archivo la ruta, el tamaño, las fechas y una firma, que es un resumen corto de su contenido. Lo que encuentra va al [índice](indice.md), de donde lo leen las demás funciones. Solo lee: no cambia ningún archivo y, en Linux, tampoco la fecha del último acceso de los tuyos.

## Qué hace hoy

En la consola se lanza con `DiskSense.Cli scan CARPETA`, que al acabar dice cuántos archivos ha visto. En la ventana lo empiezan «Scan Directory», en la barra, y «Start Scan», en la pestaña «Deduplication». Los dos preguntan la carpeta.

### Qué recorre

| Qué encuentra | Qué hace |
|---|---|
| Un enlace a otra carpeta o a otro archivo | No lo sigue, así que no sale de la carpeta ni da vueltas. Si la carpeta elegida es un enlace, sí entra en ella. |
| Un archivo con varios nombres, que son los enlaces duros | Cuenta una vez por cada nombre. |
| Otro disco montado dentro, o una carpeta de red | No entra. Para verlo hay que elegir esa carpeta. |
| `/proc` y `/sys` | No entra. Ahí Linux enseña cómo está el equipo, y no hay nada que ocupe disco. |
| Una tubería o un dispositivo | Lo pasa por alto. |
| Los archivos del propio programa, en `~/.local/share/disksense64` | Los cuenta, pero no los abre, así que no llevan firma. |

En Linux da igual lo larga que sea la ruta, lo honda que esté la carpeta y qué caracteres lleve el nombre.

### Lo que no se puede leer

Escribe un aviso en la terminal con la ruta y el motivo, y sigue con todo lo demás:

```text
Warning: Could not read /etc/shadow: Permission denied
```

Ese archivo no cuenta en el total. Lo que alguien borra mientras se escanea no da aviso, porque ya no está.

### La firma

Sale del tamaño, los primeros 16 KiB y los últimos 16 KiB, con [BLAKE3](https://github.com/BLAKE3-team/BLAKE3). Leer solo eso cuesta lo mismo en una película que en una foto.

- Dos firmas distintas son de dos archivos distintos.
- Dos firmas iguales pueden ser de archivos que cambian solo por el medio. Para saber si son copias hay que leerlos enteros.

En un archivo de hasta 32 KiB la firma ya cubre todo el contenido.

### Cuánto tarda

`benchmarks/scan` crea una carpeta con 100.000 archivos y mide el tiempo de procesador que cuesta cada uno, sin firma y con ella, y a qué velocidad se resume el contenido:

```sh
cmake --preset release
cmake --build --preset release --target scan_benchmark
build/release/bin/scan_benchmark
```

## Qué falta

- El escaneo ya sabe si ha terminado, si alguien lo ha cancelado y qué no ha podido leer, pero los programas todavía no lo enseñan. La consola acaba con 0 aunque falte algo, y en la ventana los avisos solo se ven si se abre desde una terminal.
- No se puede pedir en los programas que siga los enlaces ni que entre en otros discos. El código tiene las dos opciones.
