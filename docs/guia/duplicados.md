# Duplicados

Son archivos con el mismo contenido repetido en varios sitios. La idea es encontrarlos y quedarse con uno.

## Qué hace hoy

«Find Duplicates», en la pestaña «Deduplication», y `DiskSense.Cli dedupe CARPETA` avisan de que la búsqueda no está terminada. Falta el primer paso, que junta los archivos del mismo tamaño, así que no encuentran ninguno aunque los haya.

## Qué está apagado

«Apply Action» en la ventana y `dedupe --action` en la consola, también con la variable `DISKSENSE_ALLOW_DELETE=1`, que es la que permite borrar. El programa toma por copias los archivos que tienen la misma firma, sin comparar su contenido, y hoy todos los de menos de 16 KiB tienen la misma. En cuanto la búsqueda funcione, mandaría a la papelera archivos distintos.

## Qué falta

- Juntar los archivos por tamaño y comparar su contenido entero antes de decir que son iguales.
- Enseñar los grupos y dejar elegir qué copia se conserva.
- Buscar solo en la carpeta que se indica. Ahora mira todo el [índice](indice.md).
- «Min size (KB)» cuenta bytes.
