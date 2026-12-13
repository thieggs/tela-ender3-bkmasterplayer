#!/usr/bin/env bash
# Instala (ou atualiza) a ponte USB da tela: Linux com systemd.
# Uso: bash pc/instalar.sh [--porta /dev/serial/by-path/...] [--chave <64 letras>]
# Sem as opções, pergunta a conta e acha a porta tirando e pondo o cabo da tela.
# Rodar de novo atualiza a ponte e mantém a configuração.
set -euo pipefail
aqui="$(cd "$(dirname "$0")" && pwd)"
dest="${XDG_DATA_HOME:-$HOME/.local/share}/tela-knob"
units="${XDG_CONFIG_HOME:-$HOME/.config}/systemd/user"

mkdir -p "$dest" "$units"
if [ ! -x "$dest/venv/bin/python" ]; then
  python3 -m venv "$dest/venv" || { echo "Falta o venv do Python. No Debian/Ubuntu: sudo apt install python3-venv"; exit 1; }
fi
"$dest/venv/bin/pip" install -q --upgrade pyserial websocket-client
install -m 644 "$aqui/ponte_usb.py" "$dest/ponte_usb.py"
"$dest/venv/bin/python" "$dest/ponte_usb.py" --configurar --se-faltar "$@"

sed "s|@DEST@|$dest|g" "$aqui/tela-knob-ponte.service" > "$units/tela-knob-ponte.service"
systemctl --user daemon-reload
systemctl --user enable tela-knob-ponte.service >/dev/null
systemctl --user restart tela-knob-ponte.service

if ! id -nG | grep -qwE "dialout|uucp"; then
  echo "Atenção: seu usuário não está no grupo da porta USB. Rode: sudo usermod -aG dialout \$USER (no Arch: uucp) e entre de novo."
fi
echo "Ponte instalada e rodando. Ver: systemctl --user status tela-knob-ponte   Log: journalctl --user -u tela-knob-ponte -f"
