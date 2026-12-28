# Instalación

## Qué hace hoy

No hay instalador ni paquetes: los programas se compilan como cuenta el [README](../../README.md#compilar) y se usan desde `build/gui/bin`. Se pueden copiar a otra carpeta, siempre que el equipo tenga Qt 6 para la ventana.

Guardan sus datos en `~/.local/share/disksense64`, o en `$XDG_DATA_HOME/disksense64` si esa variable existe. Los ajustes de la ventana van en `~/.config/DiskSense`. Para quitarlo todo basta con borrar esas dos carpetas y la del código.

## Qué falta

Un paquete para Linux con los programas, sus textos y el acceso del menú.
