# DiskSense64

[![CI](https://github.com/GonxKZ/disksense64/actions/workflows/ci.yml/badge.svg)](https://github.com/GonxKZ/disksense64/actions/workflows/ci.yml)

DiskSense64 enseña en qué se va el espacio de un disco. Son dos programas para Linux escritos en C++: `DiskSense.Cli`, para la terminal, y `DiskSense.Gui`, con ventana.

El proyecto está a medias. La página de cada función dice qué hace hoy, qué está apagado y qué le falta.

## Compilar

En Ubuntu 26.04, la consola y sus pruebas se compilan así. Las órdenes de `apt-get` necesitan permisos de administrador.

```sh
apt-get update
apt-get install --yes cmake g++ git ninja-build
git clone https://github.com/GonxKZ/disksense64.git
cd disksense64
cmake --preset cli
cmake --build --preset cli
ctest --preset cli
```

La ventana necesita además Qt 6, la biblioteca que dibuja los botones y los menús. Este otro grupo de órdenes compila los dos programas:

```sh
apt-get install --yes qt6-base-dev qt6-l10n-tools qt6-tools-dev
cmake --preset gui
cmake --build --preset gui
ctest --preset gui
```

## Usar

Hay un ejemplo por orden, y `--help` detrás de cualquiera enseña sus opciones. La que no está terminada, o está apagada porque puede perder archivos, lo dice y acaba con un error.

```sh
build/cli/bin/DiskSense.Cli scan ~/Descargas          # cuántos archivos hay y cuánto ocupan
build/cli/bin/DiskSense.Cli cleanup ~/Descargas       # temporales, registros y carpetas vacías
build/cli/bin/DiskSense.Cli export csv archivos.csv   # lo escaneado, para una hoja de cálculo
build/cli/bin/DiskSense.Cli dedupe ~/Descargas        # archivos repetidos
build/cli/bin/DiskSense.Cli secure-delete carta.txt   # borrado seguro
```

La ventana se abre así:

```sh
build/gui/bin/DiskSense.Gui
```

## Guía

- [Escaneo](docs/guia/escaneo.md) e [índice](docs/guia/indice.md): cómo se recorre una carpeta y dónde queda lo que se encuentra.
- [Línea de comandos](docs/guia/linea-de-comandos.md) y [ventana](docs/guia/ventana.md): las órdenes de un programa y las pestañas del otro.
- [Duplicados](docs/guia/duplicados.md): archivos repetidos.
- [Limpieza](docs/guia/limpieza.md): restos de otros programas, papelera y borrado seguro.
- [Resultados](docs/guia/resultados.md): exportar, archivos más grandes y evolución.
- [Mapas y gráficos](docs/guia/mapas-y-graficos.md): el disco dibujado.
- [Imágenes parecidas](docs/guia/imagenes-parecidas.md) y [YARA](docs/guia/yara.md): fotos casi iguales y archivos sospechosos.
- [Vigilancia](docs/guia/vigilancia.md): cambios en una carpeta.
- [Herramientas](docs/guia/herramientas.md): estado de los discos, escaneos programados y otros equipos.
- [Instalación](docs/guia/instalacion.md) y [Windows](docs/guia/windows.md).

Para cambiar el código, [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) trae las órdenes. Los cambios de cada versión están en [CHANGELOG.md](CHANGELOG.md).

## Licencia

[MIT](LICENSE). Cada biblioteca ajena conserva la suya, que está en el archivo `NOTICE.md` de su carpeta de [third_party](third_party).
