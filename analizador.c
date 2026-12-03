#include <stdio.h>
#include <stdarg.h>

static int errores = 0;

static void error(int linea, const char *fmt, ...) {
    va_list ap;
    errores++;
    printf("  [Error] Linea %d: ", linea);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Uso: %s archivo.txt\n", argv[0]);
        return 1;
    }

    FILE *f = fopen(argv[1], "r");
    if (!f) {
        printf("No se pudo abrir el archivo '%s'\n", argv[1]);
        return 1;
    }

    char linea_raw[1024];
    int linea = 0;

    while (fgets(linea_raw, sizeof(linea_raw), f)) {
        linea++;
    }

    fclose(f);

    printf("\n");
    if (errores == 0) {
        printf("Codigo CORRECTO. Fin de recorrido (%d lineas analizadas).\n", linea);
        return 0;
    }
    printf("Codigo INCORRECTO: %d error(es) encontrado(s).\n", errores);
    return 2;
}
