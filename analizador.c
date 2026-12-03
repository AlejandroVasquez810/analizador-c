#include <stdio.h>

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
        printf("%d: %s", linea, linea_raw);
    }

    fclose(f);
    return 0;
}
