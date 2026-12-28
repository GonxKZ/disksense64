# Limpieza

Busca restos que dejan otros programas. Aquí están también la papelera y el borrado seguro, que escribe encima de un archivo antes de quitarlo para que no se pueda recuperar.

## Qué hace hoy

«Analyze», en la pestaña «Residue Detection», y `DiskSense.Cli cleanup CARPETA` enseñan los archivos `.tmp` y `.log` y las carpetas vacías, con lo que ocupan. No cambian nada. Se puede elegir qué buscar:

| Ventana | Consola | Qué hace |
|---|---|---|
| Extensions | `--extensions=.tmp,.bak` | Busca otras extensiones |
| Older than (days) | `--older-than=30` | Solo los archivos con más días sin cambios |
| Remove Empty Directories, sin marcar | `--remove-empty-dirs=0` | Deja fuera las carpetas vacías |

## Qué está apagado

Lo que mueve, devuelve o borra archivos, también con la variable `DISKSENSE_ALLOW_DELETE=1`, que es la que permite borrar:

| Ventana | Consola | Por qué |
|---|---|---|
| Apply Cleanup | `cleanup --simulate=0` | Se lleva archivos que otro programa está usando, y la ventana lo hace aunque «Simulation Mode» esté marcado |
| Undo Cleanup… | `cleanup --undo-quarantine` | Al devolver un archivo, pisa el que haya ahora en su sitio |
| Restore from Trash… | | Lo mismo |
| Secure Delete File… | `secure-delete` | Si el archivo es un enlace, vacía aquel al que apunta. La ventana no pide confirmarlo |

## Qué falta

- Corregir esas cuatro acciones y volver a encenderlas.
- El número de días no cuenta para las carpetas vacías: salen siempre.
