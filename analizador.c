#include <stdio.h>
#include <string.h>
#include <stdarg.h>

static int errores = 0;
static int en_comentario = 0;      /* 1 si estamos dentro de un bloque slash-asterisco */
static int linea_comentario = 0;   /* linea donde se abrio */

static void error(int linea, const char *fmt, ...) {
    va_list ap;
    errores++;
    printf("  [Error] Linea %d: ", linea);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

/* Copia la linea en dst, sin comentarios y con cadenas reemplazadas por 0 */
static void limpiar(const char *src, char *dst, int linea) {
    int i = 0, j = 0;
    while (src[i] && src[i] != '\n' && src[i] != '\r') {
        if (en_comentario) {
            if (src[i] == '*' && src[i + 1] == '/') {
                en_comentario = 0;
                i += 2;
                dst[j++] = ' ';
            } else {
                i++;
            }
            continue;
        }
        if (src[i] == '/' && src[i + 1] == '/') break;
        if (src[i] == '/' && src[i + 1] == '*') {
            en_comentario = 1;
            linea_comentario = linea;
            i += 2;
            continue;
        }
        if (src[i] == '"' || src[i] == '\'') {
            char comilla = src[i++];
            int cerrada = 0;
            while (src[i] && src[i] != '\n' && src[i] != '\r') {
                if (src[i] == '\\' && src[i + 1]) { i += 2; continue; }
                if (src[i] == comilla) { cerrada = 1; i++; break; }
                i++;
            }
            if (!cerrada) {
                if (comilla == '"') error(linea, "cadena de texto sin cerrar (falta \")");
                else error(linea, "caracter sin cerrar (falta ')");
            }
            dst[j++] = '0';
            continue;
        }
        dst[j++] = src[i++];
    }
    dst[j] = '\0';
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Uso: %s archivo.txt [-d]\n", argv[0]);
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) {
        printf("No se pudo abrir el archivo '%s'\n", argv[1]);
        return 1;
    }

    int depurar = (argc > 2 && strcmp(argv[2], "-d") == 0);

    char linea_raw[1024];
    char limpia[1024];
    int linea = 0;

    while (fgets(linea_raw, sizeof(linea_raw), f)) {
        linea++;
        limpiar(linea_raw, limpia, linea);
        if (depurar) printf("%d: [%s]\n", linea, limpia);
    }

    fclose(f);

    if (en_comentario)
        error(linea_comentario, "comentario /* abierto aqui nunca se cierra (falta */)");

    printf("\n");
    if (errores == 0) {
        printf("Codigo CORRECTO. Fin de recorrido (%d lineas analizadas).\n", linea);
        return 0;
    }
    printf("Codigo INCORRECTO: %d error(es) encontrado(s).\n", errores);
    return 2;
}
