#!/usr/bin/env bash
# Compila tela_knob/bateria.h no PC e confere a % da bateria.
set -euo pipefail
aqui="$(cd "$(dirname "$0")" && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
g++ -std=c++17 -Wall -Wextra "$aqui/teste_bateria.cpp" -o "$tmp/teste"
"$tmp/teste"
