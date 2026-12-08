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
                               "return", "sizeof", "const", "static", "struct", "typedef",
                               "enum", "union", "goto", NULL};
static const char *CONOCIDOS[] = {"printf", "scanf", "puts", "gets", "fgets",
                                  "fprintf", "fscanf", "fopen", "fclose",
                                  "getchar", "putchar", "malloc", "calloc",
                                  "realloc", "free", "exit", "atoi", "abs",
                                  "sqrt", "pow", "strlen", "strcpy", "strcmp",
                                  "strcat", "NULL", "EOF", "stdin", "stdout",
                                  "stderr", "true", "false", NULL};

/* ---- Tabla de variables ---- */
#define MAX_VARS 512
typedef struct {
    char nombre[MAX_ID];
    int nivel;        /* en que nivel de llaves { } se declaro */
} Var;

static Var vars[MAX_VARS];
static int nvars = 0;
static int llaves = 0;             /* cuantas { estan abiertas ahora */

/* Banderas para saber si estamos declarando */
static int esperando_nombre = 0;   /* acabamos de ver un tipo: viene un nombre */
static int decl_activa = 0;        /* estamos dentro de una declaracion */
static int decl_prof = 0;          /* profundidad de la pila al empezar la declaracion */

static int hay_main = 0;           /* 1 si se encontro la funcion main */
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

/* Una variable declarada dentro de ( ) pertenece al bloque que sigue (parametros) */
static int nivel_actual(void) {
    int en_parentesis = (tope > 0 && pila[tope - 1].c == '(');
    return llaves + (en_parentesis ? 1 : 0);
}

/* Busca si la variable existe en cualquier nivel visible */
static int existe_var(const char *n) {
    for (int i = 0; i < nvars; i++)
        if (strcmp(vars[i].nombre, n) == 0) return 1;
    return 0;
}

/* Busca si ya existe una variable con ese nombre en ese mismo nivel */
static int existe_en_nivel(const char *n, int nivel) {
    for (int i = 0; i < nvars; i++)
        if (vars[i].nivel == nivel && strcmp(vars[i].nombre, n) == 0) return 1;
    return 0;
}

static void declarar(const char *n, int linea) {
    int nivel = nivel_actual();
    if (existe_en_nivel(n, nivel)) {
        error(linea, "'%s' ya fue declarada anteriormente", n);
        return;
    }
    if (nvars < MAX_VARS) {
        strncpy(vars[nvars].nombre, n, MAX_ID - 1);
        vars[nvars].nombre[MAX_ID - 1] = '\0';
        vars[nvars].nivel = nivel;
        nvars++;
    }
    if (depurar)
        printf("   linea %d: DECLARA %s (nivel %d)\n", linea, n, nivel);
}

/* Al cerrar una }, olvida las variables que eran de ese bloque */
static void olvidar_vars(void) {
    while (nvars > 0 && vars[nvars - 1].nivel > llaves) nvars--;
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
    if (c == '{') llaves++;
}

static void cerrar(char c, int linea) {
    if (tope == 0) {
        error(linea, "'%c' sin su '%c' correspondiente (falta abrir)", c, pareja(c));
        return;
    }
    Delim d = pila[--tope];
    if (d.c == '{') {
        llaves--;
        olvidar_vars();
    }
    if (d.c != pareja(c))
        error(linea, "se encontro '%c' pero se esperaba '%c' (para el '%c' abierto en linea %d)",
              c, cierre(d.c), d.c, d.linea);
}

/* Recorre una linea ya limpia: clasifica palabras, declaraciones y delimitadores */
static void analizar_linea(const char *s, int linea) {
    int i = 0, n = (int)strlen(s);
    int tras_acceso = 0;           /* 1 si viene despues de . o -> (campo de struct) */

    while (i < n) {
        char c = s[i];

        if (isspace((unsigned char)c)) { i++; continue; }

        /* identificadores y palabras reservadas */
        if (isalpha((unsigned char)c) || c == '_') {
            char id[MAX_ID];
            int k = 0;
            while (i < n && (isalnum((unsigned char)s[i]) || s[i] == '_')) {
                if (k < MAX_ID - 1) id[k++] = s[i];
                i++;
            }
            id[k] = '\0';

            /* la palabra siguiente es un '(' ? entonces es una llamada */
            int p = i;
            while (p < n && isspace((unsigned char)s[p])) p++;
            int es_llamada = (p < n && s[p] == '(');

            if (tras_acceso) {
                /* campo de una estructura: no se revisa */
            } else if (en_tabla(TIPOS, id)) {
                esperando_nombre = 1;
                decl_activa = 1;
                decl_prof = tope;
                if (depurar) printf("   linea %d: TIPO              %s\n", linea, id);
            } else if (en_tabla(CLAVES, id)) {
                if (depurar) printf("   linea %d: PALABRA RESERVADA %s\n", linea, id);
            } else if (en_tabla(CONOCIDOS, id)) {
                if (depurar) printf("   linea %d: FUNCION CONOCIDA  %s\n", linea, id);
            } else if (esperando_nombre) {
                if (strcmp(id, "main") == 0) hay_main = 1;
                declarar(id, linea);
                esperando_nombre = 0;
            } else if (!existe_var(id)) {
                if (es_llamada) error(linea, "funcion '%s' no declarada", id);
                else            error(linea, "variable '%s' no declarada", id);
            } else if (depurar) {
                printf("   linea %d: IDENTIFICADOR     %s\n", linea, id);
            }
            tras_acceso = 0;
            continue;
        }

        /* numeros: se leen completos (ej. 25, 2.5f, 0x1F) y se validan */
        if (isdigit((unsigned char)c)) {
            char num[MAX_ID];
            int k = 0, hex = 0, puntos = 0, malo = 0;
            if (c == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X')) hex = 1;
            while (i < n && (isalnum((unsigned char)s[i]) || s[i] == '.')) {
                if (k < MAX_ID - 1) num[k++] = s[i];
                i++;
            }
            num[k] = '\0';
            for (int q = 0; num[q]; q++) {
                if (num[q] == '.') puntos++;
                else if (isalpha((unsigned char)num[q]) && !hex &&
                         !strchr("fFlLuUeE", num[q])) malo = 1;
            }
            if (malo || puntos > 1 || (hex && puntos > 0))
                error(linea, "numero mal formado: '%s'", num);
            tras_acceso = 0;
            continue;
        }

        /* simbolos */
        switch (c) {
            case '(': case '{': case '[':
                abrir(c, linea);
                esperando_nombre = 0;
                if (c == '{') decl_activa = 0;
                break;
            case ')': case '}': case ']':
                cerrar(c, linea);
                esperando_nombre = 0;
                break;
            case ';':
                esperando_nombre = 0;
                decl_activa = 0;
                break;
            case '=':
                esperando_nombre = 0;
                break;
            case ',':
                /* int a, b;  -> despues de la coma viene otro nombre */
                if (decl_activa && tope == decl_prof) esperando_nombre = 1;
                break;
            case '.':
                tras_acceso = 1;
                i++;
                continue;
            case '-':
                if (s[i + 1] == '>') { tras_acceso = 1; i += 2; continue; }
                break;
            case '+': case '*': case '/': case '%': case '<': case '>':
            case '!': case '&': case '|': case '^': case '~': case '?':
            case ':':
                break;                      /* operadores validos */
            default:
                error(linea, "caracter no valido '%c'", c);
        }
        tras_acceso = 0;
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

/* Revisa una linea de directiva (#include, #define...). s apunta al '#' */
static void revisar_directiva(const char *s, int linea) {
    s++;                                         /* salta el '#' */
    while (isspace((unsigned char)*s)) s++;

    char dir[MAX_ID];
    int k = 0;
    while (isalpha((unsigned char)*s)) {
        if (k < MAX_ID - 1) dir[k++] = *s;
        s++;
    }
    dir[k] = '\0';
    while (isspace((unsigned char)*s)) s++;

    if (strcmp(dir, "include") == 0) {
        int ok = 0;
        if (*s == '<') {
            const char *fin = strchr(s, '>');
            ok = (fin != NULL && fin > s + 1);   /* <algo> con algo adentro */
        } else if (*s == '0') {
            ok = 1;                              /* "archivo.h" ya se limpio a 0 */
        }
        if (!ok)
            error(linea, "#include mal escrito (use <archivo.h> o \"archivo.h\")");
    } else if (strcmp(dir, "define") == 0) {
        if (isalpha((unsigned char)*s) || *s == '_') {
            char nombre[MAX_ID];
            k = 0;
            while (isalnum((unsigned char)*s) || *s == '_') {
                if (k < MAX_ID - 1) nombre[k++] = *s;
                s++;
            }
            nombre[k] = '\0';
            declarar(nombre, linea);             /* asi PI no sale como "no declarada" */
        } else {
            error(linea, "#define necesita un nombre");
        }
    } else if (strcmp(dir, "ifdef") == 0 || strcmp(dir, "ifndef") == 0 ||
               strcmp(dir, "endif") == 0 || strcmp(dir, "undef") == 0 ||
               strcmp(dir, "pragma") == 0) {
        /* directivas validas que no se revisan mas */
    } else {
        error(linea, "directiva de preprocesador desconocida: '#%s'", dir);
    }
}

/* Revisa si a una linea ya limpia le falta el ; al final */
static void revisar_punto_coma(const char *s, int linea) {
    int n = (int)strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) n--;
    if (n == 0) return;                          /* linea vacia */

    char ult = s[n - 1];
    if (strchr(";{},:([", ult)) return;          /* terminaciones validas */
    if (strchr("+-*/%=<>&|^!?", ult)) return;    /* la instruccion sigue abajo */
    if (tope > 0 && pila[tope - 1].c != '{') return;   /* dentro de ( o [ abiertos */

    /* primera palabra de la linea */
    char w[MAX_ID] = "";
    int i = 0, k = 0;
    while (isspace((unsigned char)s[i])) i++;
    while (isalnum((unsigned char)s[i]) || s[i] == '_') {
        if (k < MAX_ID - 1) w[k++] = s[i];
        i++;
    }
    w[k] = '\0';

    /* estas palabras abren un bloque o una condicion: no llevan ; */
    if (strcmp(w, "if") == 0 || strcmp(w, "for") == 0 ||
        strcmp(w, "while") == 0 || strcmp(w, "switch") == 0 ||
        strcmp(w, "else") == 0 || strcmp(w, "do") == 0 ||
        strcmp(w, "case") == 0 || strcmp(w, "default") == 0) return;

    /* encabezado de funcion:  int main()   (tipo + parentesis, sin '=') */
    if (en_tabla(TIPOS, w) && ult == ')' && strchr(s, '(') && !strchr(s, '=')) return;

    error(linea, "falta ';' al final de la instruccion");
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

        /* las lineas que empiezan con # son directivas del preprocesador */
        const char *t = limpia;
        while (isspace((unsigned char)*t)) t++;
        if (*t == '#') {
            revisar_directiva(t, linea);
            continue;
        }

        analizar_linea(limpia, linea);
        revisar_punto_coma(limpia, linea);
    }

    fclose(f);

    if (en_comentario)
        error(linea_comentario, "comentario /* abierto aqui nunca se cierra (falta */)");

    while (tope > 0) {
        Delim d = pila[--tope];
        error(d.linea, "'%c' abierto aqui nunca se cierra (falta '%c')", d.c, cierre(d.c));
    }

    if (!hay_main)
        error(linea, "no se encontro la funcion 'main'");

    printf("\n");
    if (errores == 0) {
        printf("Codigo CORRECTO. Fin de recorrido (%d lineas analizadas).\n", linea);
        return 0;
    }
    printf("Codigo INCORRECTO: %d error(es) encontrado(s).\n", errores);
    return 2;
}
