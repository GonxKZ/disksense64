# Vigilancia

Sirve para que el [índice](indice.md) siga los cambios de una carpeta sin volver a escanearla.

## Qué hace hoy

Con «Live monitor changes» marcado, en la pestaña «Deduplication», al terminar el siguiente escaneo la ventana empieza a vigilar la carpeta escrita en «Directory». En Linux usa inotify, el aviso de cambios del propio sistema. Los archivos que aparecen y desaparecen salen en el panel de esa pestaña.

## Qué falta

- Vigila la carpeta escrita, que puede no ser la que se ha escaneado. Si el campo está vacío, no vigila ninguna y no lo dice.
- Quitar la marca no detiene la vigilancia.
- Un archivo nuevo entra en el índice con tamaño 0, y no se entera de los que cambian de tamaño.
