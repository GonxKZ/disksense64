# YARA

YARA es un programa que busca archivos sospechosos con reglas escritas en un archivo de texto. La pestaña «Security Scan» quiere hacer lo mismo desde la ventana.

## Qué hace hoy

Pide un archivo de reglas y una carpeta, pero no lee las reglas. Busca las palabras `virus`, `malware` y `trojan` al principio de cada archivo de esa carpeta, sin entrar en las subcarpetas. No sirve para saber si un archivo es peligroso: un texto que explica cómo evitar un virus da un aviso, y un archivo que cumple la regla no da ninguno.

## Qué falta

- Usar la biblioteca de YARA de verdad.
- Decir en qué archivo está cada coincidencia. Ahora el aviso no lo dice, y su texto puede salir ilegible.
