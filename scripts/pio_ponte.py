# PlatformIO: no Upload, grava na porta da tela (a da ponte USB) e solta a ponte enquanto grava.
# Sem a ponte instalada, não faz nada: o PlatformIO acha a porta sozinho.
import atexit
import json
import os
import subprocess
from pathlib import Path

Import("env")  # noqa: F821 (vem do PlatformIO)

SERVICO = "tela-knob-ponte.service"
CONFIG = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "tela-knob" / "config.json"


def systemctl(*args):
    try:
        return subprocess.run(["systemctl", "--user", *args, SERVICO], capture_output=True).returncode
    except FileNotFoundError:
        return 1


def antes_de_gravar(source, target, env):
    if systemctl("is-active", "--quiet") == 0:
        systemctl("stop")
        atexit.register(systemctl, "start")  # religa no fim, mesmo se a gravação falhar
        print("Ponte USB parada para gravar; ela volta sozinha no fim.")


# Grava na porta da tela, e não numa impressora que esteja na USB.
if not env.GetProjectOption("upload_port", ""):
    try:
        env.Replace(UPLOAD_PORT=json.loads(CONFIG.read_text())["porta"])
    except (OSError, ValueError, KeyError):
        pass
env.AddPreAction("upload", antes_de_gravar)
