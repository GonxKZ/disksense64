# 1. El índice se guarda en SQLite

Aceptada el 28 de diciembre de 2026. El código está en [`core/index`](../../core/index) y la guía de uso, en [Índice](../guia/indice.md).

El índice es la lista de los archivos que encuentra el escaneo, con el tamaño, las fechas y la firma de cada uno. De ella salen el mapa y las exportaciones, y la necesitan las búsquedas de duplicados, de archivos grandes y de nombres. Estaba solo en memoria: la consola escaneaba, terminaba y la orden siguiente ya no veía nada.

## Por qué no se recuperó el índice original

El proyecto tenía uno propio, de tipo LSM: junta los cambios en memoria y los vuelca en archivos que después habría que fundir. Se compiló tal cual y se probó en procesos sueltos:

| Lo que se hizo | Lo que pasó |
|---|---|
| Apuntar dos vídeos de 40 MiB | No terminaba. Contaba el tamaño de los vídeos como si fuera el de sus fichas, pasaba de 64 MiB, y al ir a guardar esperaba un cerrojo que tenía él mismo |
| Escanear dos veces cinco documentos | Diez fichas. Al completar la búsqueda de duplicados, que estaba a medias, tomó cada documento por una copia de sí mismo y los cinco acabaron en la papelera |
| Escanear una segunda carpeta | El programa se caía |
| Apuntar un archivo y quitarlo | Seguía en la lista |
| Escanear veinte archivos y abrir el índice en otro proceso | Ninguna ficha. En el archivo no estaban las rutas, solo las posiciones de memoria donde habían estado |
| Cerrarlo mientras fundía archivos | Diez segundos de espera |
| Guardar en una carpeta sin permiso | Ni avisaba ni conservaba lo que tenía en memoria |

Se podían arreglar uno a uno, pero lo que quedaba por escribir era lo difícil: un formato de archivo que se pueda leer, recuperarse de un corte a mitad de guardar, fundir los archivos, buscar por tamaño, por nombre y por fecha, y que la consola y la ventana escriban a la vez sin estropearse. SQLite hace todo eso, lo mantiene otra gente y es de dominio público.

El proyecto también tenía a medias un historial de escaneos en SQLite, que no usaba nadie. De ahí vienen las dos tablas, la de escaneos y la de archivos. Lo que cambia es que no necesita Qt, que las relaciones entre tablas se comprueban de verdad y que hay una ficha por ruta en lugar de una copia de todas en cada escaneo.

## Qué se decidió

**Un archivo y dos tablas.** `files` tiene una fila por ruta y `scans`, una por escaneo. Cada archivo apunta el último escaneo que había empezado cuando se guardó. Cuando uno termina, se retiran los archivos de su carpeta que llevan un número anterior: son los que ya no ha encontrado. Si se canceló no se retira ninguno, y si algo no se pudo leer, se queda lo que cuelga de ahí. Como los números solo suben, dos programas pueden escanear a la vez sin quitarse los archivos el uno al otro.

**Las rutas son bytes.** Linux admite en un nombre cualquier byte menos la barra y el cero. Guardarlas como texto estropearía las que no son UTF-8. El número de disco y el de inodo van enteros, con sus 64 bits.

**Se guarda en grupos de 5000 cambios.** Cada vez que se guarda hay que esperar al disco, así que de uno en uno costaría mucho más. Si el programa muere, se pierde como mucho el grupo que estaba esperando, y el archivo queda como estaba antes de ese grupo.

**Si no se puede escribir, sigue en memoria.** Con el disco lleno es cuando más falta hace ver qué lo llena. El índice copia a la memoria lo que tenía y continúa ahí, y cada operación que debía guardar devuelve el motivo. Si el disco tampoco deja leer, sigue solo con lo que venga después, lo dice en el motivo y no da por completo el escaneo que estaba en marcha.

**Solo lo lee su dueño.** Los nombres de los archivos dicen mucho de una persona. En Linux la carpeta de datos se crea con ese permiso, y el archivo también, por si la carpeta ya estaba y era de todos.

**El modo normal de SQLite, y no WAL.** WAL es el modo en el que se puede leer mientras otro escribe. A cambio [necesita memoria compartida entre los procesos](https://www.sqlite.org/wal.html), así que no funciona en una carpeta de red, y para leer hay que poder escribir en la carpeta. Aquí se escribe a ratos cortos y el que lee espera.

**Una sola conexión con un cerrojo.** Se puede llamar desde cualquier hilo. Las consultas largas apuntan primero qué fichas van a dar, con 8 bytes por cada una, y luego las leen de 256 en 256 soltando el cerrojo entre medias. Así un listado de un millón no se carga entero en memoria ni para el escaneo, y quien recibe las fichas puede usar el índice.

**El SQLite del sistema, si está.** En Linux lo actualiza la distribución. Donde no lo hay, la receta de compilación baja una versión fija y comprueba su huella. Lo cuenta [`third_party/sqlite/NOTICE.md`](../../third_party/sqlite/NOTICE.md).

## Qué se descartó

- **Volcar la lista entera en un archivo propio.** Es lo más corto de escribir, pero habría que leerlo y escribirlo entero para cambiar una ficha, y dos programas a la vez se pisarían.
- **Un almacén de clave y valor.** Guarda bien, pero solo busca por la clave. Para buscar un nombre u ordenar por tamaño habría que leerlo todo y hacerlo a mano.
- **Un índice más, por tamaño.** Con él, los cien archivos más grandes salen al momento. Pero los tamaños llegan revueltos, y al guardar cada grupo había que cambiar casi todas las páginas de ese índice: con 400.000 fichas, el primer escaneo escribía 445 MB en el disco en lugar de 100. Sin él hay que leer todas las fichas para encontrarlos, y eso gasta al menos quince veces menos procesador que guardarlas.
- **Guardar aparte las carpetas y los nombres.** Repite menos texto: en un ensayo con un millón de fichas ocupaba un 40 % menos. Pero no iba más deprisa, y quitar o buscar una ruta pasaba a tocar dos tablas.
- **Un índice de texto para buscar nombres** (FTS5, de grupos de tres letras). En el mismo ensayo multiplicaba por cuatro lo que tardaba el primer escaneo en guardarse. Buscar pasaba de leer todos los nombres a leer solo los que tienen esas letras, en más de veinte veces menos tiempo. Si algún día hace falta, se añade sin cambiar cómo se pregunta.

## Qué se pierde

- Los programas dependen de otra biblioteca. Al compilar para Windows va dentro del ejecutable.
- El índice ocupa sitio en el disco, y más cuanto más largas son las rutas: cada una está dos veces, en la fila y en el índice que las ordena.
- Si la carpeta personal está en un servidor NFS cuyos bloqueos no funcionan, [dos programas a la vez pueden estropear el archivo](https://www.sqlite.org/faq.html#q5).
- En Linux, un proceso pierde sus bloqueos sobre un archivo [en cuanto uno de sus hilos lo abre y lo cierra por su cuenta](https://www.sqlite.org/howtocorrupt.html#_posix_advisory_locks_canceled_by_a_separate_thread_doing_close_). Quien lea archivos en un hilo mientras otro guarda en el índice tiene que saltarse el del propio índice.
- Los archivos `sstable_*` que hubiera dejado el índice original no se leen, porque no contienen las rutas. Tampoco se borran.
- No se guardan la huella visual, las dimensiones ni la duración de fotos y vídeos: ningún escaneo las rellena todavía.
