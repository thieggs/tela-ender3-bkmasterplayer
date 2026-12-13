#!/usr/bin/env bash
# Compila tela_knob/skin.h (arquivo de personalização) no PC com o U8g2 e o ArduinoJson e confere.
# Uso: testes/teste_skin.sh [--gravar | --fontes editor/fontes.json]
set -euo pipefail
aqui="$(cd "$(dirname "$0")" && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
u8g2="$aqui/../.pio/libdeps/esp8266/U8g2"
if [ ! -d "$u8g2/src/clib" ]; then
  git clone -q --depth 1 https://github.com/olikraus/u8g2 "$tmp/u8g2"
  u8g2="$tmp/u8g2"
fi
c="$u8g2/src/clib"
gcc -O1 -c -I"$c" "$c"/u8g2_*.c "$c"/u8x8_*.c 2>/dev/null
mv ./*.o "$tmp/"
g++ -std=c++17 -Wall -Wextra -I"$c" -I"$aqui/../.pio/libdeps/esp8266/ArduinoJson/src" "$aqui/teste_skin.cpp" "$tmp"/*.o -o "$tmp/teste"
"$tmp/teste" "$aqui/.." "$@"
