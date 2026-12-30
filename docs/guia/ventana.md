# Ventana

`DiskSense.Gui` reúne las funciones en once pestañas. Al arrancar, una bienvenida ofrece escanear una carpeta.

## Qué hace hoy

Los textos salen en español si el sistema está en español, y si no, en inglés. El idioma se cambia en «File > Settings…» (en español, «Archivo > Ajustes…»). Estas guías nombran los botones y las pestañas en inglés.

| Pestaña | En español | Para qué es |
|---|---|---|
| Dashboard | Inicio | Datos del equipo, los escaneos hechos desde que se abrió la ventana y accesos rápidos |
| Deduplication | Duplicados | Cómo va el escaneo, [duplicados](duplicados.md) y [vigilancia](vigilancia.md) |
| Visualization | Mapas y gráficos | [Mapas y gráficos](mapas-y-graficos.md) |
| Residue Detection | Limpieza | [Limpieza](limpieza.md) |
| Similarity Detection | Parecidos | Todavía nada: [imágenes parecidas](imagenes-parecidas.md) |
| Disk Health | Salud del disco | [Herramientas](herramientas.md) |
| Security Scan | Seguridad | Todavía nada: [YARA](yara.md) |
| Top N Files | Archivos más grandes | [Resultados](resultados.md) |
| Automation | Automatización | Todavía nada: [herramientas](herramientas.md) |
| Remote Scan | Otro equipo | [Herramientas](herramientas.md) |
| Trends | Evolución | [Resultados](resultados.md) |

### Escanear

Se empieza desde la bienvenida, el menú «File», la barra, «Dashboard» o «Deduplication». Sea cual sea, la pestaña «Deduplication» enseña cómo va y cómo ha terminado: «Finished», «Cancelled» o «Failed», con los archivos que ha encontrado y lo que ocupan. La línea de abajo dice lo mismo desde cualquier pestaña.

Si la carpeta no existe o no se puede abrir, el escaneo termina en «Failed» y dice el motivo. «Analyze», «Analyze Top Files» y «Generate Visualization» también lo dicen.

Solo hay un escaneo a la vez. «Cancel Scan» lo para, y se puede pedir otro sin esperar a que pare. Lo que ya había leído se queda en el [índice](indice.md). La ventana se puede cerrar en cualquier momento: antes de salir cancela lo que esté haciendo.

### Ajustes

| Ajuste | Qué cambia |
|---|---|
| Language | El idioma, al volver a abrir el programa |
| Directory | La carpeta donde empiezan los diálogos |
| Excluded directories | Carpetas en las que un escaneo no entra |
| File types | Solo entran los archivos con esas terminaciones. Vacío, todos |
| Minimum size y Maximum size | Solo entran los archivos entre esos dos tamaños |

Los cuatro últimos cuentan para los escaneos que se empiecen después de guardar. Si han podido dejar fuera algún archivo de la carpeta, el resultado acaba en «without what the settings leave out». La línea de «Trends» también sube o baja al cambiarlos, aunque en la carpeta no haya cambiado nada. Las demás funciones que leen una carpeta por su cuenta, como «Analyze» o «Analyze Top Files», no los miran.

Si no se pueden guardar, por ejemplo porque el disco está lleno, el diálogo lo dice y sigue abierto.

### Modo seguro

El cartel de arriba dice si el programa puede borrar archivos para siempre. Solo puede si se arranca con la variable `DISKSENSE_ALLOW_DELETE=1`.

## Qué está apagado

«Apply Action», «Apply Cleanup», «Undo Cleanup…» y, en el menú «Tools», «Restore from Trash…» y «Secure Delete File…» están en gris. Con el ratón encima dicen por qué.

## Qué falta

- El idioma no cambia hasta volver a abrir el programa, y los botones de los diálogos del propio Qt, como «Cancel», salen siempre en inglés.
- Con el escritorio en claro, los menús, las tablas y los ajustes salen con letra clara sobre fondo claro, y casi no se leen.
- «Analyze», en «Residue Detection», no se puede cancelar a mitad. Si se cierra la ventana mientras busca, espera a que acabe.

## Añadir una pestaña o un diálogo

Cada pestaña es una carpeta de `apps/DiskSense.Gui/tabs/`, y cada diálogo, una de `apps/DiskSense.Gui/dialogs/`. La carpeta se añade sola a la ventana: no hay ninguna lista que cambiar. Lleva dentro tres cosas:

1. Su receta, `CMakeLists.txt`, con sus archivos y las bibliotecas que usa:

   ```cmake
   disksense_add_window_folder(SOURCES notes_tab.cpp LIBRARIES gui_services)
   ```

2. El código, que se apunta con una línea. El número es su sitio, de izquierda a derecha:

   ```cpp
   static const Registered<TabEntry> registered({"notes", 85, title, create});
   ```

   Un diálogo dice además en qué menú sale. Con `offReason` queda en gris y enseña ese motivo. Los campos están explicados en `window/registry.h`.

3. Sus textos en español, `notes_es.ts`. Mientras falte alguno, la prueba `translations_gui_notes` falla y da la orden de `lupdate` que los añade a ese archivo. Después hay que traducirlos en él.

Su prueba va en `tests/gui/notes/`. `checkTab`, de `tests/gui/support/page_check.h`, recorre la pestaña y falla si un control no tiene nombre, no se llega a él con el tabulador o no hace nada, y si queda un texto sin traducir.

El disco y el índice se leen siempre en segundo plano, con `services.tasks`, para que la ventana siga respondiendo. Lo demás que comparten las pestañas está en `services/services.h`.
