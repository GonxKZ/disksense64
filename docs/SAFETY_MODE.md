# Modo seguro

DiskSense64 se abre con el modo seguro puesto. Mientras lo está, nada se borra para siempre.

Hoy, además, los dos programas solo analizan. Las acciones que mueven, devuelven o borran archivos están apagadas en la ventana y en la consola, con el modo seguro o sin él. Cuáles son y por qué lo cuentan las guías de [limpieza](guia/limpieza.md) y de [duplicados](guia/duplicados.md).

## Qué lo quita

La variable de entorno `DISKSENSE_ALLOW_DELETE`, si vale `1`, `yes` o `true`, en mayúsculas o en minúsculas. Vacía o con cualquier otro texto, como `0`, `no` o `todavía no`, el modo seguro sigue puesto.

Vale para la sesión en la que se pone. No hay ningún ajuste que lo deje quitado.

## Qué cambia

| Código | Con el modo seguro | Sin él |
|---|---|---|
| Borrar, en [`core/actions`](../core/actions/actions.h) | No borra nada, y cada archivo sale omitido con ese motivo | Borra archivos, enlaces y carpetas vacías |
| Papelera, cuarentena, enlace duro y restaurar, en `core/actions` | Funcionan, porque se pueden deshacer | Igual |
| Limpieza, en `core/cleanup` | Aparta los archivos en una cuarentena y deja las carpetas vacías | Borra las dos cosas, salvo que se pida la cuarentena |
| Borrado seguro, en `core/cleanup` | Da un error y no abre el archivo | Escribe encima del archivo y lo borra |
| Duplicados, en `core/ops` | Solo calcula cuánto se ahorraría | Manda las copias a la papelera, si se elige esa acción |

Las operaciones de `core/actions` simulan mientras no se les pida lo contrario, también sin el modo seguro.

Por qué viene puesto lo cuenta la [decisión 3](decisiones/0003-modo-seguro-por-defecto.md).
