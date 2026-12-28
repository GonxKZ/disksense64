# Índice

El índice es la lista de archivos que ha encontrado el [escaneo](escaneo.md), con una entrada por ruta. Lo leen la búsqueda de duplicados, el mapa, las tendencias, los informes programados y las exportaciones.

## Qué hace hoy

Está en la memoria del programa. La ventana junta en él todo lo que se escanea hasta que se cierra. Si un archivo se vuelve a escanear, su entrada se cambia por la nueva.

## Qué falta

- No se guarda en el disco. En la consola cada orden empieza con el índice vacío: `export` termina con «Nothing to export» y `dedupe` no ve lo que ha encontrado `scan`.
- Un archivo que ya no existe sigue en el índice hasta que se cierra la ventana.
