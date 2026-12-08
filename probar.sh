#!/bin/bash
# Compila el analizador y lo corre con todos los archivos de la carpeta pruebas/
gcc analizador.c -o analizador || exit 1
for archivo in pruebas/*.txt; do
    echo "=============================="
    echo "Archivo: $archivo"
    ./analizador "$archivo"
done
