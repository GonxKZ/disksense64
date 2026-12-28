# Imágenes parecidas

La idea es encontrar fotos que se ven casi igual aunque sus archivos sean distintos, por ejemplo la misma con otro tamaño.

## Qué hace hoy

Nada que tenga que ver con imágenes. «Start Detection», en la pestaña «Similarity Detection», lanza un [escaneo](escaneo.md) corriente, y ninguna de las opciones de la pestaña está conectada. En la consola, `similar` contesta que no está hecha.

## Qué falta

Está escrita la función que compara dos huellas de imagen, en `libs/phash`, pero no la usa ningún programa. Falta abrir las imágenes, calcular sus huellas y enseñar los grupos.
