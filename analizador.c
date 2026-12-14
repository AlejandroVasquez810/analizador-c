/* ===================================================================
 * ANALIZADOR TIPO COMPILADOR (version corta y comentada)
 * Lee un .txt con codigo en C, lo recorre linea por linea y dice si
 * esta CORRECTO o INCORRECTO (con la linea y el error).
 * Uso:  gcc analizador.c -o analizador
 *       ./analizador archivo.txt
 * =================================================================== */
#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdarg.h>

/* ---------- 1. DATOS QUE USA EL PROGRAMA ---------- */

/* Listas de palabras que el analizador reconoce (terminan en NULL) */
static const char *TIPOS[]  = {"int", "float", "double", "char", "long", "short", "void", NULL};
static const char *CLAVES[] = {"if", "else", "for", "while", "do", "switch", "case", "default",
                               "break", "continue", "return", "sizeof", "struct", "const", NULL};
static const char *CONOCIDAS[] = {"printf", "scanf", "puts", "malloc", "free", "strlen",
                                  "strcpy", "strcmp", "exit", "NULL", NULL};

typedef struct { char c; int linea; } Delim;        /* un ( { [ guardado en la pila   */
typedef struct { char nombre[64]; int nivel; } Var; /* una variable de la tabla       */

static Delim pila[256];  static int tope = 0;       /* PILA de delimitadores abiertos */
static Var vars[512];    static int nvars = 0;      /* TABLA de variables declaradas  */
static int llaves = 0;                              /* cuantas { estan abiertas ahora */
static int errores = 0;                             /* contador de errores            */
static int en_comentario = 0, linea_com = 0;        /* dentro de un comentario (...)  */
static int hay_main = 0;                            /* ya se encontro la funcion main */
static int esperando_nombre = 0;                    /* acabamos de leer un tipo (int) */
static int decl = 0, decl_prof = 0;                 /* estamos declarando variables   */

/* ---------- 2. FUNCIONES AUXILIARES ---------- */

/* Devuelve 1 si la palabra esta en la lista */
static int en_lista(const char *lista[], const char *p) {
    for (int i = 0; lista[i]; i++)
        if (strcmp(lista[i], p) == 0) return 1;
    return 0;
}

/* Imprime un error con su linea y suma 1 al contador (acepta formato como printf) */
static void error(int linea, const char *fmt, ...) {
    va_list ap;
    errores++;
    printf("  [Error] Linea %d: ", linea);
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    printf("\n");
}

/* ---------- 3. TABLA DE VARIABLES ---------- */

/* Nivel de la variable: cuantas { hay abiertas. Los parametros (dentro de
 * un parentesis) cuentan como del bloque que viene despues. */
static int nivel_actual(void) {
    return llaves + (tope > 0 && pila[tope - 1].c == '(');
}

/* Busca una variable. Con nivel = -1 la busca en cualquier nivel */
static int existe(const char *n, int nivel) {
    for (int i = 0; i < nvars; i++)
        if (strcmp(vars[i].nombre, n) == 0 && (nivel < 0 || vars[i].nivel == nivel))
            return 1;
    return 0;
}

/* Guarda una variable nueva; si ya existe en ese nivel, es un error */
static void declarar(const char *n, int linea) {
    if (existe(n, nivel_actual())) {
        error(linea, "'%s' ya fue declarada anteriormente", n);
        return;
    }
    if (nvars < 512) {
        strncpy(vars[nvars].nombre, n, 63);
        vars[nvars++].nivel = nivel_actual();
    }
}

/* ---------- 4. PILA DE DELIMITADORES ( ) { } [ ] ---------- */
/* Al ver ( { [  se mete a la pila. Al ver ) } ]  se saca el ultimo y se
 * comprueba que sean pareja. Asi detecta lo que falta o esta mal cruzado. */
static void delimitador(char c, int linea) {
    if (strchr("({[", c)) {                               /* ABRE: meter a la pila */
        if (tope < 256) { pila[tope].c = c; pila[tope++].linea = linea; }
        if (c == '{') llaves++;
        return;
    }
    char par = (c == ')') ? '(' : (c == '}') ? '{' : '[';  /* CIERRA: su pareja */
    if (tope == 0) { error(linea, "'%c' sin abrir (sobra)", c); return; }
    Delim d = pila[--tope];
    if (d.c == '{') {                                      /* termino un bloque: */
        llaves--;                                          /* olvidar sus variables */
        while (nvars > 0 && vars[nvars - 1].nivel > llaves) nvars--;
    }
    if (d.c != par)
        error(linea, "'%c' no corresponde con el '%c' abierto en linea %d", c, d.c, d.linea);
}

/* ---------- 5. LIMPIEZA DE LA LINEA ---------- */
/* Quita los comentarios y cambia cada "cadena" por un 0, para que los
 * simbolos que hay dentro de ellos no se confundan con codigo. */
static void limpiar(const char *src, char *dst, int linea) {
    int i = 0, j = 0;
    while (src[i] && src[i] != '\n' && src[i] != '\r') {
        if (en_comentario) {                               /* buscando el fin  */
            if (src[i] == '*' && src[i + 1] == '/') { en_comentario = 0; i++; }
            i++;
        } else if (src[i] == '/' && src[i + 1] == '/') {   /* comentario de linea */
            break;
        } else if (src[i] == '/' && src[i + 1] == '*') {   /* abre comentario  */
            en_comentario = 1; linea_com = linea; i += 2;
        } else if (src[i] == '"' || src[i] == '\'') {      /* cadena o caracter */
            char q = src[i++];
            while (src[i] && src[i] != q && src[i] != '\n') i += (src[i] == '\\') ? 2 : 1;
            if (src[i] == q) i++;
            else error(linea, "cadena o caracter sin cerrar (falta %c)", q);
            dst[j++] = '0';
        } else {
            dst[j++] = src[i++];                           /* codigo normal    */
        }
    }
    dst[j] = '\0';
}

/* ---------- 6. ANALISIS DE UNA LINEA ---------- */
/* Separa la linea en palabras, numeros y simbolos, y revisa cada uno. */
static void analizar(const char *s, int linea) {
    int i = 0, n = strlen(s), acceso = 0;   /* acceso: viene despues de . o -> */
    while (i < n) {
        char c = s[i];
        if (isspace((unsigned char)c)) { i++; continue; }

        /* PALABRAS: tipo, palabra reservada, funcion conocida o nombre */
        if (isalpha((unsigned char)c) || c == '_') {
            char w[64]; int k = 0;
            while (i < n && (isalnum((unsigned char)s[i]) || s[i] == '_'))
                if (k < 63) w[k++] = s[i++]; else i++;
            w[k] = '\0';
            int p = i; while (p < n && isspace((unsigned char)s[p])) p++;
            int llamada = (s[p] == '(');                   /* ej: suma(  */

            if (acceso) { }                                /* campo de struct: ignorar */
            else if (en_lista(TIPOS, w)) { esperando_nombre = 1; decl = 1; decl_prof = tope; }
            else if (en_lista(CLAVES, w) || en_lista(CONOCIDAS, w)) { }
            else if (esperando_nombre) {                   /* nombre despues de un tipo */
                if (strcmp(w, "main") == 0) hay_main = 1;
                declarar(w, linea);
                esperando_nombre = 0;
            }
            else if (!existe(w, -1))                       /* nunca se declaro */
                error(linea, "%s '%s' no declarada", llamada ? "funcion" : "variable", w);
            acceso = 0;
            continue;
        }

        /* NUMEROS: se leen completos y se validan (12abc, 1.2.3 estan mal) */
        if (isdigit((unsigned char)c)) {
            char num[64]; int k = 0, hex = (c == '0' && (s[i + 1] == 'x' || s[i + 1] == 'X'));
            int puntos = 0, malo = 0;
            while (i < n && (isalnum((unsigned char)s[i]) || s[i] == '.'))
                if (k < 63) num[k++] = s[i++]; else i++;
            num[k] = '\0';
            for (int q = 0; num[q]; q++) {
                if (num[q] == '.') puntos++;
                else if (isalpha((unsigned char)num[q]) && !hex && !strchr("fFlLuUeE", num[q])) malo = 1;
            }
            if (malo || puntos > 1) error(linea, "numero mal formado '%s'", num);
            acceso = 0;
            continue;
        }

        /* SIMBOLOS */
        if (strchr("({[)}]", c)) { delimitador(c, linea); esperando_nombre = 0; if (c == '{') decl = 0; }
        else if (c == ';' || c == '=') { esperando_nombre = 0; if (c == ';') decl = 0; }
        else if (c == ',') { if (decl && tope == decl_prof) esperando_nombre = 1; } /* int a, b; */
        else if (c == '.') { acceso = 1; i++; continue; }
        else if (c == '-' && s[i + 1] == '>') { acceso = 1; i += 2; continue; }
        else if (!strchr("+-*/%<>!&|^~?:", c)) error(linea, "caracter no valido '%c'", c);
        acceso = 0;
        i++;
    }
}

/* ---------- 7. PUNTO Y COMA Y DIRECTIVAS ---------- */

/* Una instruccion normal debe terminar en ;  (salvo bloques, condiciones, etc.) */
static void punto_coma(const char *s, int linea) {
    int n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) n--;
    if (n == 0) return;                                    /* linea vacia */
    char ult = s[n - 1];
    if (strchr(";{},:([+-*/%=<>&|^!?", ult)) return;       /* final valido o sigue abajo */
    if (tope > 0 && pila[tope - 1].c != '{') return;       /* dentro de ( o [ abiertos */
    char w[64] = ""; int i = 0, k = 0;
    while (isspace((unsigned char)s[i])) i++;
    while (isalnum((unsigned char)s[i]) && k < 63) w[k++] = s[i++];
    if (strstr(" if for while switch else do case default ", w) && w[0]) return; /* condiciones */
    if (en_lista(TIPOS, w) && ult == ')' && !strchr(s, '=')) return;              /* int main() */
    error(linea, "falta ';' al final de la instruccion");
}

/* Lineas que empiezan con #: solo #include y #define son validas */
static void directiva(const char *s, int linea) {
    if (strncmp(s, "#include", 8) == 0) {
        const char *r = s + 8;
        while (isspace((unsigned char)*r)) r++;
        if (!((*r == '<' && strchr(r, '>')) || *r == '0'))
            error(linea, "#include mal escrito");
    } else if (strncmp(s, "#define", 7) == 0) {
        const char *r = s + 7;
        while (isspace((unsigned char)*r)) r++;
        char w[64]; int k = 0;
        while ((isalnum((unsigned char)r[k]) || r[k] == '_') && k < 63) { w[k] = r[k]; k++; }
        w[k] = '\0';
        if (k == 0) error(linea, "#define necesita un nombre");
        else declarar(w, linea);                           /* PI cuenta como declarada */
    } else {
        error(linea, "directiva desconocida");
    }
}

/* ---------- 8. PROGRAMA PRINCIPAL ---------- */
int main(int argc, char *argv[]) {
    if (argc < 2) { printf("Uso: %s archivo.txt\n", argv[0]); return 1; }
    FILE *f = fopen(argv[1], "r");
    if (!f) { printf("No se pudo abrir '%s'\n", argv[1]); return 1; }

    char raw[1024], limpia[1024];
    int linea = 0;
    while (fgets(raw, sizeof raw, f)) {                    /* recorrido linea por linea */
        linea++;
        limpiar(raw, limpia, linea);                       /* 1) quitar comentarios/cadenas */
        const char *t = limpia;
        while (isspace((unsigned char)*t)) t++;
        if (*t == '#') { directiva(t, linea); continue; }  /* 2) #include / #define */
        analizar(limpia, linea);                           /* 3) palabras, numeros, simbolos */
        punto_coma(limpia, linea);                         /* 4) falta el ; ? */
    }
    fclose(f);

    /* REVISION FINAL: lo que quedo abierto o falto */
    if (en_comentario) error(linea_com, "comentario /* sin cerrar");
    while (tope > 0) { Delim d = pila[--tope]; error(d.linea, "'%c' abierto aqui nunca se cierra", d.c); }
    if (!hay_main) error(linea, "no se encontro la funcion 'main'");

    printf("\n");
    if (errores == 0) { printf("Codigo CORRECTO. Fin de recorrido (%d lineas).\n", linea); return 0; }
    printf("Codigo INCORRECTO: %d error(es).\n", errores);
    return 2;
}
