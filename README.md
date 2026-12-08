# Analizador tipo compilador en C

Proyecto de la materia **Lenguajes y Autómatas II** (evaluación del 2.º parcial).

Autor: alejandro_vasquez

## ¿Qué hace?

Es un programa escrito en C que **lee un archivo `.txt` con código en lenguaje C**,
lo recorre **línea por línea** y dice si el código está **correcto** o **incorrecto**.

- Si está bien, termina con: `Codigo CORRECTO. Fin de recorrido`.
- Si está mal, indica **la línea y cuál es el error**, por ejemplo:
  `Linea 4: falta ';' al final de la instruccion`.

## Errores que detecta

| Tipo | Ejemplo |
|---|---|
| Paréntesis, llaves o corchetes sin cerrar | `int main() {` (falta `}`) |
| Delimitadores sin abrir o mal cruzados | `int a[2);` |
| Cadena de texto o carácter sin cerrar | `char *s = "hola;` |
| Comentario `/* ... */` sin cerrar | `/* comentario` |
| Variable no declarada | `y = x + 2;` sin haber declarado `y` |
| Función no declarada | `calcular(x);` |
| Variable declarada dos veces | `int x = 1; int x = 2;` |
| Número mal formado | `12abc`, `1.2.3` |
| Carácter no válido | `@`, `$` |
| Falta el punto y coma | `int x = 5` |
| `#include` mal escrito o directiva desconocida | `#include stdio.h`, `#inclde` |
| Falta la función `main` | programa sin `main` |

## Cómo compilar y usar

```bash
gcc analizador.c -o analizador
./analizador pruebas/correcto.txt
```

Para ver cómo el programa clasifica cada palabra (tipos, palabras reservadas,
declaraciones...), agrega la opción `-d`:

```bash
./analizador pruebas/variables.txt -d
```

Para correr **todas** las pruebas de una vez:

```bash
./probar.sh
```

## Ejemplos

Código correcto (`pruebas/correcto.txt`):

```
Codigo CORRECTO. Fin de recorrido (5 lineas analizadas).
```

Código con errores (`pruebas/punto_coma.txt`):

```
  [Error] Linea 3: falta ';' al final de la instruccion
  [Error] Linea 5: falta ';' al final de la instruccion
  [Error] Linea 6: falta ';' al final de la instruccion
  [Error] Linea 7: falta ';' al final de la instruccion

Codigo INCORRECTO: 4 error(es) encontrado(s).
```

## ¿Cómo funciona?

Cada línea del archivo pasa por estas etapas:

1. **Lectura:** `fgets` lee una línea a la vez y se lleva la cuenta del número de línea.
2. **Limpieza (`limpiar`):** se quitan los comentarios (`//` y `/* */`) y cada cadena de
   texto se reemplaza por un `0`, para que su contenido no se confunda con código.
3. **Directivas:** las líneas que empiezan con `#` se revisan aparte (`revisar_directiva`).
4. **Análisis (`analizar_linea`):** se separa la línea en palabras, números y símbolos.
   - Las palabras se clasifican como tipo, palabra reservada, función conocida o identificador.
   - Después de un tipo (`int`), el siguiente nombre se guarda en la **tabla de variables**.
   - Si aparece un nombre que no está en la tabla, se reporta como no declarado.
   - Los números y símbolos se validan.
5. **Pila de delimitadores:** cada `(`, `{` o `[` se mete a una pila, y cada `)`, `}` o `]`
   saca el último y revisa que sean pareja.
6. **Punto y coma (`revisar_punto_coma`):** se revisa cómo termina la línea.
7. **Al final del archivo:** si quedó algo en la pila, un comentario abierto, o no hay `main`,
   se reporta.

La tabla de variables guarda el **nivel de llaves** donde se declaró cada una, así que al
cerrar un bloque `}` se "olvidan" las variables de ese bloque.

## Limitaciones

Es un analizador sencillo con fines didácticos, **no un compilador completo**:
no revisa tipos de datos, no analiza expresiones con una gramática completa ni genera código.

## Estructura del proyecto

```
analizador.c     código fuente
probar.sh        script que corre todas las pruebas
pruebas/         archivos .txt de ejemplo (correctos e incorrectos)
```

## Desarrollo

El proyecto se construyó paso a paso; el historial de commits muestra el avance
(lectura de archivo, recorrido por líneas, pila de delimitadores, tabla de variables, etc.).
