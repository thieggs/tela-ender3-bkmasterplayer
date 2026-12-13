#!/usr/bin/env bash
# Compila tela_knob/chave.h no PC com o BearSSL (o mesmo do ESP) e confere com o app.
# Uso: testes/teste_chave.sh [pasta do BearSSL já compilado]
set -euo pipefail
aqui="$(cd "$(dirname "$0")" && pwd)"
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
bearssl="${1:-}"
if [ -z "$bearssl" ]; then
  git clone -q https://www.bearssl.org/git/BearSSL "$tmp/BearSSL"
  make -s -C "$tmp/BearSSL" lib -j"$(nproc)" >/dev/null
  bearssl="$tmp/BearSSL"
fi
# No ESP o cabeçalho é <bearssl/bearssl_hmac.h>: imita a mesma pasta.
mkdir -p "$tmp/inc" && ln -s "$bearssl/inc" "$tmp/inc/bearssl"
g++ -std=c++17 -Wall -I"$tmp/inc" -I"$bearssl/inc" "$aqui/teste_chave.cpp" "$bearssl/build/libbearssl.a" -o "$tmp/teste"
"$tmp/teste"
