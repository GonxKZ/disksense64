# Ventana

`DiskSense.Gui` reúne las funciones en once pestañas. Al arrancar, un asistente pregunta qué carpeta escanear.

## Qué hace hoy

| Pestaña | Para qué es |
|---|---|
| Dashboard | Datos del equipo y accesos rápidos |
| Deduplication | [Duplicados](duplicados.md) y [vigilancia](vigilancia.md) |
| Visualization | [Mapas y gráficos](mapas-y-graficos.md) |
| Residue Detection | [Limpieza](limpieza.md) |
| Similarity Detection | [Imágenes parecidas](imagenes-parecidas.md) |
| Disk Health, Automation y Remote Scan | [Herramientas](herramientas.md) |
| Security Scan | [YARA](yara.md) |
| Top N Files y Trends | [Resultados](resultados.md) |

## Qué está apagado

«Apply Action», «Apply Cleanup», «Undo Cleanup…» y, en el menú «Tools», «Restore from Trash…» y «Secure Delete File…» están en gris. Con el ratón encima dicen por qué.

## Qué falta

- En «Dashboard», las cifras de «Quick Statistics» y la lista de «Recent Scans» son de muestra. No salen de ningún escaneo y no cambian nunca.
- También en «Dashboard», los botones «Settings» y «Export Results» solo enseñan un mensaje. Los que funcionan están en el menú «File».
- «Settings» guarda los ajustes, pero ninguno cambia nada: ni el idioma, ni el tema, ni las carpetas excluidas.
- El final de un escaneo solo se nota en la barra de abajo, que pasa de «Scanning…» a «Ready». El mensaje de comienzo sale en otra pestaña, la siguiente a la que se está mirando.
- Los escaneos que lanzan el asistente y «Dashboard» no dibujan el mapa ni cuentan para «Trends».
- La interfaz mezcla textos en español y en inglés.
- Con el escritorio en claro, el asistente, los menús, las tablas y los ajustes salen con letra clara sobre fondo claro, y casi no se leen.
