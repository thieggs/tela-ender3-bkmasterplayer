#!/usr/bin/env bash
# Compila tela_knob/relogio.h no PC com o U8g2 e confere os temas do relógio.
# Uso: testes/teste_relogio.sh [pasta para salvar as imagens]
set -euo pipefail
aqui="$(cd "$(dirname "$0")" && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
u8g2="$aqui/../.pio/libdeps/esp8266/U8g2"
# As mesmas bibliotecas do firmware: outra versão do U8g2 pode desenhar diferente.
[ -d "$u8g2/src/clib" ] || { echo "Falta o U8g2 do PlatformIO: rode antes  pio pkg install -e esp8266"; exit 1; }
c="$u8g2/src/clib"
gcc -O1 -c -I"$c" "$c"/u8g2_*.c "$c"/u8x8_*.c 2>/dev/null
mv ./*.o "$tmp/"
g++ -std=c++17 -Wall -Wextra -I"$c" "$aqui/teste_relogio.cpp" "$tmp"/*.o -o "$tmp/teste"
"$tmp/teste" "$@"
