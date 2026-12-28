# Desarrollo

Todo se compila desde el `CMakeLists.txt` de la raíz con las configuraciones de `CMakePresets.json`, que CMake llama *presets*. Hacen falta CMake 3.25 y un compilador que entienda C++20.

| Preset | Qué compila |
|---|---|
| `cli` | La consola. No busca Qt. |
| `gui` | La consola y la ventana. |
| `release` | Los dos programas como se repartirían: optimizados y con las protecciones del compilador. |
| `asan` | Los dos, con AddressSanitizer y UndefinedBehaviorSanitizer, que paran el programa si usa mal la memoria o hace algo que C++ deja sin definir. |
| `tsan` | La consola, con ThreadSanitizer, que avisa si dos hilos se pisan. |
| `coverage` | Los dos, contando qué líneas ejecutan las pruebas. |
| `windows` | La consola y sus pruebas para Windows, con el compilador MinGW-w64 de Linux. |

Las órdenes son las mismas con todos:

```sh
cmake --preset gui
cmake --build --preset gui
ctest --preset gui
```

`windows` no tiene la tercera, porque Linux no puede ejecutar esas pruebas.

El CI instala más paquetes de los que pide el README. Están todos en una lista:

```sh
xargs --arg-file=.github/apt-packages.txt sudo apt-get install --yes
```

## Antes de subir un cambio

El CI rechaza cualquier aviso del compilador, el código que no sigue `.clang-format` y lo que encuentran las reglas de `.clang-tidy`:

```sh
cmake --preset gui -DENABLE_WERROR=ON
cmake --build --preset gui
run-clang-tidy-21 -p build/gui -quiet "$PWD/(apps|benchmarks|core|libs|modules|platform|tests)/"
uvx --from clang-format==21.1.8 git-clang-format --extensions c,cpp,h origin/master
```

`run-clang-tidy-21` está en el paquete `clang-tidy-21`. `git-clang-format` solo toca las líneas que han cambiado desde `origin/master`.

El CI ejecuta también las órdenes del README en un Ubuntu vacío. Si ahí falta un paquete, falla.

## Seguridad

`security.yml` forma parte del CI. Se ejecuta además cada lunes, porque puede salir un aviso sin que aquí cambie nada. Busca:

- Contraseñas y claves en toda la historia, con gitleaks.
- Errores de seguridad en el código de los dos programas, con CodeQL.
- Avisos publicados sobre el código copiado de otros proyectos, con osv-scanner, que lo reconoce por su contenido.
- Errores en los propios workflows y avisos de las acciones que usan, con actionlint y zizmor.

No mira las bibliotecas del sistema, como Qt: su versión no se elige aquí, y la distribución las pone al día.

## Añadir código

- Una carpeta con su `CMakeLists.txt` dentro de `core/`, `third_party/`, `benchmarks/`, `tests/unit/`, `tests/cli/`, `tests/gui/` o `tests/repo/` entra sola en la compilación.
- Un archivo nuevo tiene que estar en la receta de su carpeta. Si no, falla la prueba `check_sources`. Las dos listas de `tests/repo/sources/` nombran el código que ya no usa ningún programa y que se va a retirar.
- Cada biblioteca ajena va en su carpeta de `third_party/`, con un `NOTICE.md` que dice su versión, de dónde sale, su licencia y quién la usa. La prueba `check_notices` falla si falta algo o si la licencia no está entre las que admite.

## Pruebas

Una prueba se añade con `disksense_add_test`, que está en `cmake/testing.cmake`. Las nuevas usan [doctest](../third_party/doctest/NOTICE.md).

Cada una se ejecuta con una carpeta personal vacía para ella sola, en `build/<preset>/sandbox/<prueba>`, así que nunca lee ni cambia los datos de quien la lanza. Sus etiquetas son los nombres de las carpetas en las que está: `ctest --preset gui -L cli` ejecuta las de `tests/cli/`.

`assert` comprueba también en las pruebas optimizadas, donde el compilador suele quitarlo. `test_assertions` falla si deja de hacerlo.

La cobertura se resume con `gcovr`:

```sh
gcovr --root . --filter '(apps|core|libs|modules|platform)/' build/coverage
```

ThreadSanitizer necesita que las direcciones de memoria no cambien al azar en cada arranque, que es como protege Linux a los programas. Lo arregla él solo, salvo dentro de un contenedor. Ahí hay que darle permiso con `docker run --security-opt seccomp=unconfined`: sin esa opción, de 40 intentos arrancó 3, y los demás acabaron con «incompatible memory layout».
