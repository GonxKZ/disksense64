# Escaneo

El escaneo recorre una carpeta con todo lo que tiene dentro y apunta de cada archivo la ruta, el tamaño, las fechas y una firma, que es un resumen corto de su contenido. Lo que encuentra va al [índice](indice.md), de donde lo leen las demás funciones.

## Qué hace hoy

En la consola se lanza con `DiskSense.Cli scan CARPETA`, que al acabar dice cuántos archivos ha visto. En la ventana lo empiezan «Scan Directory», en la barra, y «Start Scan», en la pestaña «Deduplication». Los dos preguntan la carpeta. Si no puede abrir una subcarpeta, escribe un aviso en la terminal y sigue con las demás.

## Qué falta

- Entra siempre en las carpetas enlazadas. Lo que cuelga de un enlace se cuenta dos veces. Con un enlace que apunta a su propia carpeta la recorre cuarenta veces, y con dos no termina nunca.
- Si no puede consultar un archivo, deja sin mirar el resto de su carpeta.
- Una carpeta que no existe termina con «Processed 0 files» y sin error, igual que una vacía.
- El espacio que ocupa cada archivo en el disco es una estimación: redondea su tamaño a 4 KiB.
- Todos los archivos de menos de 16 KiB tienen la misma firma, así que con ella no se distinguen.
