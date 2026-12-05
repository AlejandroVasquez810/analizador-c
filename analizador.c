#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <ctype.h>

#define MAX_ID 64

/* ---- Tablas de palabras ---- */
static const char *TIPOS[] = {"int", "float", "double", "char", "long",
                              "short", "void", "unsigned", "signed", NULL};
static const char *CLAVES[] = {"if", "else", "for", "while", "do", "switch",
                               "case", "default", "break", "continue",
                               "return", "sizeof", "const", "static", NULL};
static const char *CONOCIDOS[] = {"printf", "scanf", "puts", "fgets", "fopen",
                                  "fclose", "malloc", "free", "exit", "strlen",
                                  "strcpy", "strcmp", "NULL", "EOF", NULL};

static int depurar = 0;            /* 1 si se uso la opcion -d */
static int errores = 0;
static int en_comentario = 0;      /* 1 si estamos dentro de un bloque slash-asterisco */
static int linea_comentario = 0;   /* linea donde se abrio */

/* ---- Pila de delimitadores ---- */
typedef struct {
    char c;       /* el simbolo: ( { [ */
    int linea;    /* en que linea se abrio */
} Delim;

static Delim pila[256];
static int tope = 0;               /* cuantos elementos hay en la pila */

/* Devuelve 1 si la palabra s esta en la tabla t */
static int en_tabla(const char *t[], const char *s) {
    for (int i = 0; t[i]; i++)
        if (strcmp(t[i], s) == 0) return 1;
    return 0;
}

static void error(int linea, const char *fmt, ...) {
    va_list ap;
    errores++;
    printf("  [Error] Linea %d: ", linea);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

static char pareja(char c) {       /* ) -> (   } -> {   ] -> [ */
    return c == ')' ? '(' : c == '}' ? '{' : '[';
}

static char cierre(char c) {       /* ( -> )   { -> }   [ -> ] */
    return c == '(' ? ')' : c == '{' ? '}' : ']';
}

static void abrir(char c, int linea) {
    if (tope < 256) {
        pila[tope].c = c;
        pila[tope].linea = linea;
        tope++;
    }
}

static void cerrar(char c, int linea) {
    if (tope == 0) {
        error(linea, "'%c' sin su '%c' correspondiente (falta abrir)", c, pareja(c));
        return;
    }
    Delim d = pila[--tope];
    if (d.c != pareja(c))
        error(linea, "se encontro '%c' pero se esperaba '%c' (para el '%c' abierto en linea %d)",
              c, cierre(d.c), d.c, d.linea);
}

/* Recorre una linea ya limpia: clasifica palabras y revisa delimitadores */
static void analizar_linea(const char *s, int linea) {
    int i = 0, n = (int)strlen(s);

    while (i < n) {
        char c = s[i];

        /* identificadores y palabras reservadas */
        if (isalpha((unsigned char)c) || c == '_') {
            char id[MAX_ID];
            int k = 0;
            while (i < n && (isalnum((unsigned char)s[i]) || s[i] == '_')) {
                if (k < MAX_ID - 1) id[k++] = s[i];
                i++;
            }
            id[k] = '\0';

            if (depurar) {
                const char *tipo = "IDENTIFICADOR";
                if (en_tabla(TIPOS, id))          tipo = "TIPO";
                else if (en_tabla(CLAVES, id))    tipo = "PALABRA RESERVADA";
                else if (en_tabla(CONOCIDOS, id)) tipo = "FUNCION CONOCIDA";
                printf("   linea %d: %-17s %s\n", linea, tipo, id);
            }
            continue;
        }

        /* delimitadores */
        if (c == '(' || c == '{' || c == '[') abrir(c, linea);
        else if (c == ')' || c == '}' || c == ']') cerrar(c, linea);
        i++;
    }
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

    depurar = (argc > 2 && strcmp(argv[2], "-d") == 0);

    char linea_raw[1024];
    char limpia[1024];
    int linea = 0;

    while (fgets(linea_raw, sizeof(linea_raw), f)) {
        linea++;
        limpiar(linea_raw, limpia, linea);
        if (depurar) printf("%d: [%s]\n", linea, limpia);
        analizar_linea(limpia, linea);
    }

    fclose(f);

    if (en_comentario)
        error(linea_comentario, "comentario /* abierto aqui nunca se cierra (falta */)");

    while (tope > 0) {
        Delim d = pila[--tope];
        error(d.linea, "'%c' abierto aqui nunca se cierra (falta '%c')", d.c, cierre(d.c));
    }

    printf("\n");
    if (errores == 0) {
        printf("Codigo CORRECTO. Fin de recorrido (%d lineas analizadas).\n", linea);
        return 0;
    }
    printf("Codigo INCORRECTO: %d error(es) encontrado(s).\n", errores);
    return 2;
}
