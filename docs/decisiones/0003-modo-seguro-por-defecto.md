# 3. El modo seguro viene puesto

Aceptada el 30 de diciembre de 2026. El código está en [`core/safety`](../../core/safety) y lo que cambia al usar el programa, en [Modo seguro](../SAFETY_MODE.md).

Mientras el modo seguro está puesto, nada se borra para siempre. Lo que se quita va a la papelera o a una cuarentena, y se puede deshacer.

## Por qué viene puesto

Quien abre el programa por primera vez no sabe todavía qué propone quitar ni si acierta. Un duplicado puede ser la copia de seguridad, y un archivo temporal, el trabajo sin guardar de otro programa. Si se equivoca la persona o se equivoca el programa, tiene que haber vuelta atrás sin haber hecho nada antes para tenerla.

## Qué se decidió

**Solo lo quita una variable de entorno.** `DISKSENSE_ALLOW_DELETE` tiene que valer `1`, `yes` o `true`, en mayúsculas o en minúsculas. Cualquier otro texto lo deja puesto. Antes bastaba con que empezara por «t» o por «y», así que `todavía no` daba permiso para borrar.

**No es un ajuste de la ventana.** Una casilla se marca una vez para salir del paso y se queda marcada para siempre. La variable hay que ponerla al abrir el programa y dura lo que dura esa sesión.

**Solo hace falta para borrar.** Mandar a la papelera, apartar, enlazar y restaurar se pueden deshacer, y funcionan con el modo seguro puesto. Lo que sí hay que pedir siempre es que no sea una simulación.

**Lo comprueba quien borra.** `actions::erase` lo mira ella misma. Así no depende de que se acuerden la ventana, la consola y lo que venga después.

## Qué se descartó

- **Preguntar cada vez en lugar de tener un modo.** La pregunta se acaba aceptando sin leerla, y desde una orden no hay a quién preguntar.
- **Admitir más respuestas,** como `y`, `on` o `sí`. Cada una que se añade es otra forma de dar permiso sin querer, y las tres que hay son las que usa cualquier programa.
- **Una opción de la consola, `--allow-delete`.** Se quedaría escrita en guiones y en el historial de órdenes, y se repetiría sin pensar.

## Qué se pierde

- La papelera y la cuarentena ocupan el mismo disco que se quería vaciar. El sitio se recupera al vaciarlas.
- Quien quiera borrar de verdad tiene que salir del programa y volver a abrirlo con la variable.
