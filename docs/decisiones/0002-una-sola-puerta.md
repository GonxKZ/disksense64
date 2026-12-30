# 2. Una sola puerta para tocar los archivos

Aceptada el 30 de diciembre de 2026. El código está en [`core/actions`](../../core/actions) y lo que garantiza cada operación, en [`actions.h`](../../core/actions/actions.h).

DiskSense64 encuentra lo que ocupa sitio y ofrece quitarlo. Para eso mueve, sustituye y borra archivos que no son suyos, y un fallo ahí no se arregla con una versión nueva.

## Por qué hacía falta

Cada función movía los archivos a su manera, y ninguna lo hacía bien. Se probaron una a una, siempre en carpetas de ensayo:

| Lo que se hizo | Lo que pasó |
|---|---|
| Restaurar de la papelera un archivo cuando ya había otro en su sitio | El nuevo desaparecía, y el programa decía que todo había ido bien |
| Tirar 3200 archivos con nombres repetidos desde 8 hilos | Se perdían 68 |
| Tirar y restaurar un archivo cuyo nombre tenía un salto de línea y `Path=` | Volvía a la ruta que dijera el nombre, y pisaba lo que hubiera en ella |
| Tirar un archivo de otro disco | No se podía |
| Tirar un archivo sin la variable `HOME` | El programa se caía |
| Deshacer una limpieza después de haber escrito una versión nueva | La versión nueva se perdía |

Arreglar cada sitio por separado dejaría el mismo problema para la función siguiente.

## Qué se decidió

**Cinco operaciones y ninguna más.** Mandar a la papelera, apartar en una cuarentena, sustituir por un enlace duro, restaurar y borrar. Los duplicados, la limpieza y la ventana las llaman; no mueven nada por su cuenta. La prueba [`tests/repo/file_ops`](../../tests/repo/file_ops) busca en el código de los dos programas las llamadas que mueven, borran, enlazan o vacían archivos y falla si aparece una fuera de ahí. Las que quedan por pasar están contadas en tres listas que solo pueden encoger.

**Se actúa sobre el archivo que se analizó.** Entre el escaneo y el clic pueden pasar horas. Cada archivo llega con su disco, su número, su tamaño y su fecha, y si algo no coincide se deja y se dice por qué. Se mira antes de moverlo y otra vez después, cuando ya nadie lo alcanza por su nombre: si en ese instante era otro, vuelve a su sitio.

**Si sobra porque está repetido, se vuelve a comparar.** Justo antes de quitarlo se lee entero junto al que se queda. Dos huellas iguales de hace una hora no dicen cómo están ahora.

**Mover no sustituye.** En Linux se usa `renameat2` con `RENAME_NOREPLACE`, que falla si el sitio está ocupado. Mirar antes y mover después deja un hueco por el que se cuela otro programa. Los discos que no lo admiten, como los de red, necesitan varios pasos, y en ninguno se pierde lo que otro programa guarde en ese momento con el mismo nombre.

**Entre dos discos, primero se copia.** La copia se escribe con un nombre provisional, se espera a que el disco la tenga, se compara byte a byte y solo entonces se quita el original. Una carpeta con archivos dentro no pasa de un disco a otro.

**Antes de tocar nada, se apunta.** Cada operación tiene su diario, un archivo de texto que solo puede leer su dueño, en `~/.local/share/disksense64/journal`. Dice qué se va a hacer con cada archivo y se espera a que esté en el disco antes de empezar. Si no se puede escribir, no se hace nada. Con el diario se deshace la operación entera, sin pisar nada, y se sabe en qué quedó si el programa se cortó: al volver a abrirlo, cada archivo acaba en su sitio o donde iba, y el diario dice en cuál.

**Un resultado por archivo.** Hecho, omitido con su motivo o error. Uno que falla no para a los demás.

Dos pruebas paran el programa justo antes de cada llamada al sistema que cambia algo, en todas las operaciones y al deshacerlas. [`test_cut.cpp`](../../tests/unit/actions/test_cut.cpp) lo mata ahí, y también mientras se recupera. [`test_intruder.cpp`](../../tests/unit/actions/test_intruder.cpp) guarda en ese instante otro archivo con el mismo nombre y lo deja seguir. En ningún caso puede faltar un archivo.

## Qué se descartó

- **Un diario único para todo.** Dos programas abiertos a la vez tendrían que turnarse para escribir, y una línea estropeada afectaría a todas las operaciones.
- **Guardarlo en el índice, que ya es una base de datos.** El índice se puede borrar y rehacer con otro escaneo. El diario no se puede rehacer.
- **Usar la papelera de las bibliotecas del escritorio.** La consola no depende de ninguna, y ninguna dice qué estaba haciendo si se corta a la mitad.
- **Copiar siempre, también dentro del mismo disco.** Mover es instantáneo y no necesita sitio, y quien limpia suele tener el disco lleno.

## Qué se pierde

- Con el disco lleno del todo no se hace nada, porque el diario no cabe. Hay que liberar unos kilobytes a mano.
- Esperar al disco cuesta tiempo. Se hace una vez por cada 64 archivos, no por cada uno.
- El diario conserva los nombres de los archivos borrados. Se puede vaciar la carpeta a mano, y con eso se pierde la posibilidad de deshacer.
- En los discos FAT y exFAT, y en algunos de red, el número de un archivo puede cambiar sin que nadie lo toque. Entonces se omite, aunque sea el mismo.
- Si se va la luz, la papelera puede quedarse sin la ficha que dice de dónde venía un archivo. El archivo sigue ahí y el diario lo sabe.
- En los discos que no saben intercambiar dos archivos de una vez, el nombre de uno que se sustituye por un enlace deja de existir durante un instante.
