# Herramientas

Tres pestañas que se apoyan en otros programas o en el reloj.

## Qué hace hoy

- **Disk Health.** Pregunta a `smartctl`, del paquete `smartmontools`, por el estado de cada disco, y enseña el modelo, las horas de uso, la temperatura y si el propio disco se da por sano.
- **Automation.** Apunta una carpeta y cada cuántos minutos hay que repetirla. Cuando toca, escribe en un archivo JSON todo lo que haya en el [índice](indice.md).
- **Remote Scan.** Se conecta a otro equipo con `ssh`, ejecuta allí `find` y dice cuántos archivos hay y cuánto suman.

## Qué falta

- Disk Health solo encuentra los discos que se llaman `/dev/sda`, `/dev/sdb` y así. Un disco NVMe no sale. `smartctl` pide permisos de administrador, y la pestaña no lo avisa.
- Automation no escanea la carpeta apuntada, y olvida las tareas al cerrar la ventana.
- En Remote Scan, un fallo de conexión se ve como «Files: 0». No escribas en «Path» una ruta con comillas simples: puede ejecutar otra orden en el equipo remoto.
