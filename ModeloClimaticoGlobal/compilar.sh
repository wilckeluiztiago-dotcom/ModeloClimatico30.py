#!/bin/bash
# Compilar o código modular (inclui types.h via diretiva de include)
g++ -shared -fPIC -O3 -I src/ -o src/libgcm.so src/gcm_modular.cpp
echo "Compilação Modular concluída: src/libgcm.so gerado com arquitetura de componentes."
