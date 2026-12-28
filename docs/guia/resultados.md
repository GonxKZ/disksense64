# Resultados

Lo escaneado se puede guardar en un archivo, ordenar por tamaño y seguir en el tiempo.

## Qué hace hoy

- **Exportar.** En la ventana, «File > Export Results…» escribe la ruta y el tamaño de todo lo que hay en el [índice](indice.md). Si el nombre acaba en `.json` escribe JSON, y si no, CSV.
- **Archivos más grandes.** «Analyze Top Files», en la pestaña «Top N Files», ordena por tamaño los archivos de una carpeta y enseña los mil primeros.
- **Tendencias.** Después de cada escaneo de «Scan Directory» o «Start Scan» se apunta cuánto suma el índice. «Refresh Trends», en la pestaña «Trends», dibuja esos totales con una línea.

## Qué falta

- `export` en la consola no tiene nada que exportar, porque el índice no se guarda.
- Si un nombre tiene bytes que no son UTF-8, se exporta con «�» en su lugar.
- Si el disco se llena mientras se exporta, el programa dice igualmente que ha ido bien.
- «Trends» suma todas las carpetas escaneadas desde que se abrió la ventana. Si se escanea una y luego otra, la línea sube aunque el disco no haya crecido. El dibujo no lleva fechas ni tamaños.
- La ventana no responde mientras busca los archivos más grandes.
- No se puede buscar un archivo por su nombre.
