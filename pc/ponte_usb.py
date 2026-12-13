#!/usr/bin/env python3
"""Ponte USB da tela da Ender 3: liga o ESP8266 (na USB) ao BKmasterplayer deste PC.

A tela manda os comandos do knob e recebe o estado do player, uma mensagem JSON por linha.
Quem faz o login no Connect do player é esta ponte, com a chave salva em
~/.config/tela-knob/config.json (a senha da conta não é salva).

    ponte_usb.py                 roda a ponte (o serviço do systemd chama assim)
    ponte_usb.py --configurar    pede a conta e a porta USB da tela, e salva
    ponte_usb.py --gerar-chave   só mostra a chave, para o config.h do modo WiFi fixo
"""
import argparse
import calendar
import getpass
import glob
import hashlib
import hmac
import json
import os
import re
import secrets
import sys
import threading
import time
from pathlib import Path

CONFIG = Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "tela-knob" / "config.json"
PORTA_PLAYER = 47800


def log(msg):
    print(msg, flush=True)


def chave(usuario: str, senha: str) -> str:
    """Chave do Connect, igual a deriveConnectKey (connect_auth.dart do BKmasterplayer)."""
    sal = f"bkmasterplayer-connect|{usuario.strip().lower()}".encode()
    return hashlib.pbkdf2_hmac("sha256", senha.encode(), sal, 100_000, 32).hex()


def prova(chave_hex: str, quem: str, a: str, b: str) -> str:
    """Prova de quem tem a chave, igual a connectProof (connect_auth.dart)."""
    return hmac.new(chave_hex.encode(), f"bk-connect-v2|{quem}|{a}|{b}".encode(), hashlib.sha256).hexdigest()


class Recusado(Exception):
    """Sem player: 'chave' (não bateu), 'relogin' (app pede login) ou 'player' (fora do ar)."""


def abre_player(cfg):
    import websocket  # só a ponte precisa: o --gerar-chave roda sem dependências

    url = (f"ws://{cfg.get('host', '127.0.0.1')}:{cfg.get('porta_player', PORTA_PLAYER)}"
           "/connect?cid=tela-usb&cn=Tela%20USB&lite=1")
    try:
        ws = websocket.create_connection(url, timeout=5)
    except Exception:
        raise Recusado("player") from None
    try:
        desafio = json.loads(ws.recv())
        if desafio.get("t") == "error":
            raise Recusado("relogin" if desafio.get("e") == "relogin" else "player")
        deles = str(desafio.get("n", ""))
        meu = secrets.token_hex(16)
        ws.send(json.dumps({"t": "auth", "n": meu, "h": prova(cfg["chave"], "client", deles, meu)}))
        try:
            hello = json.loads(ws.recv() or "{}")
        except websocket.WebSocketConnectionClosedException:
            hello = {}  # o player fecha quando a prova não bate
        if not hmac.compare_digest(str(hello.get("h", "")), prova(cfg["chave"], "server", meu, deles)):
            raise Recusado("chave")
        ws.settimeout(None)
        return ws
    except Recusado:
        ws.close()
        raise
    except Exception:
        ws.close()
        raise Recusado("player") from None


def ponte(ser, cfg):
    """Liga a tela (já aberta em [ser]) ao player até a USB cair (aí levanta a exceção dela)."""
    trava = threading.Lock()
    parar = threading.Event()
    estado = {"ws": None, "erro": "player", "reaberto": 0.0}

    def escreve(texto: str):
        dados = texto.encode() + b"\n"
        # O ESP8266 guarda só 1 KB da USB enquanto desenha: o arquivo da tela (até 6 KB) vai aos poucos.
        passo = 512 if len(dados) > 1024 else len(dados)
        with trava:
            for i in range(0, len(dados), passo):
                if i:
                    time.sleep(0.05)
                ser.write(dados[i : i + passo])

    def player():  # conecta no player e repassa os estados (e o arquivo de personalização) para a tela
        while not parar.is_set():
            try:
                ws = abre_player(cfg)
            except Recusado as r:
                if estado["erro"] != str(r):
                    log(f"player: {r}")
                estado["erro"] = str(r)
                # Chave errada: devagar, senão o app bloqueia este IP por tentativas demais.
                parar.wait(60 if estado["erro"] == "chave" else 3)
                continue
            if estado["erro"]:
                log("player: conectado")
            estado.update(ws=ws, erro="")
            try:
                while True:
                    msg = ws.recv()
                    if not msg:
                        break
                    m = json.loads(msg)
                    if m.get("t") not in ("state", "skin", "vz"):
                        continue  # a fila e o resto não interessam à tela (vz: as barras, que a tela pediu)
                    if m["t"] == "state" and "lyr" not in m:
                        if estado["erro"] != "antigo":
                            log("player: BKmasterplayer sem o modo da tela (lite); atualize o app")
                        estado["erro"] = "antigo"
                        continue
                    escreve(msg)
            except Exception:
                pass
            finally:
                estado["ws"] = None
                ws.close()
            parar.wait(1)

    t = threading.Thread(target=player, daemon=True)
    t.start()
    buf, link_em = b"", 0.0
    try:
        while True:
            buf += ser.read(ser.in_waiting or 1)  # espera até o timeout da porta
            while b"\n" in buf:
                linha, buf = buf.split(b"\n", 1)
                try:
                    m = json.loads(linha)
                except ValueError:
                    continue  # lixo do boot do ESP
                ws = estado["ws"]
                if not isinstance(m, dict) or not ws:
                    continue
                if m.get("t") == "cmd":
                    try:
                        ws.send(linha.decode())
                    except Exception:
                        pass
                elif m.get("t") == "oi" and not estado["erro"] and time.monotonic() - estado["reaberto"] > 5:
                    # A tela (re)ligou sem estado: reconecta para o player mandar o atual.
                    estado["reaberto"] = time.monotonic()
                    ws.close()
            if len(buf) > 4096:
                buf = b""
            if time.monotonic() - link_em >= 2:
                link_em = time.monotonic()
                # hora: local, em s desde 1970, para o relógio da tela parada (ela não tem relógio).
                link = {"t": "link", "hora": calendar.timegm(time.localtime())}
                escreve(json.dumps({**link, **({"e": estado["erro"]} if estado["erro"] else {})}))
    finally:
        parar.set()
        if estado["ws"]:
            estado["ws"].close()
        t.join(timeout=5)


def roda(cfg):
    import serial

    log(f"ponte: tela em {cfg['porta']}, player em {cfg.get('host', '127.0.0.1')}:{cfg.get('porta_player', PORTA_PLAYER)}")
    avisou = False
    while True:
        ser = serial.Serial()
        ser.port, ser.baudrate, ser.timeout = cfg["porta"], 115200, 0.5
        ser.dtr = ser.rts = False  # não reinicia o ESP ao abrir, quando o adaptador deixa
        try:
            ser.open()
        except (serial.SerialException, OSError) as e:
            if not avisou:
                log(f"tela fora da USB ({e})")
                avisou = True
            time.sleep(3)
            continue
        log("tela conectada")
        avisou = False
        try:
            ponte(ser, cfg)
        except (serial.SerialException, OSError) as e:
            log(f"tela saiu da USB ({e})")
        finally:
            ser.close()
        time.sleep(1)


def carrega():
    try:
        return json.loads(CONFIG.read_text())
    except (OSError, ValueError):
        return {}


def salva(cfg):
    CONFIG.parent.mkdir(parents=True, exist_ok=True)
    fd = os.open(CONFIG, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600)
    with os.fdopen(fd, "w") as f:
        json.dump(cfg, f, indent=2)
    os.chmod(CONFIG, 0o600)
    log(f"Configuração salva em {CONFIG}")


def pede_chave():
    print("Conta do BKmasterplayer (a mesma do login no app). A senha não é salva, só a chave.")
    return chave(input("Usuário: "), getpass.getpass("Senha: "))


def portas():
    return set(glob.glob("/dev/serial/by-path/*") + glob.glob("/dev/ttyUSB*") + glob.glob("/dev/ttyACM*"))


def acha_porta():
    """Acha a porta da tela tirando e pondo o cabo (não mexe em outras portas, como a de uma impressora)."""
    input("Desconecte a tela (o ESP) da USB e aperte Enter... ")
    antes = portas()
    input("Agora conecte a tela e aperte Enter... ")
    novas = []
    for _ in range(20):
        novas = sorted(portas() - antes)
        if novas:
            break
        time.sleep(0.5)
    # O caminho físico (by-path) não muda se outro aparelho USB igual for ligado.
    escolha = [p for p in novas if "/by-path/" in p and "usbv2" not in p] or [p for p in novas if "/by-path/" in p] or novas
    if not escolha:
        return input("Não achei a porta nova. Digite o caminho (ex.: /dev/ttyUSB0): ").strip()
    log(f"Tela em {escolha[0]}")
    return escolha[0]


def configurar(args):
    cfg = carrega()
    if args.se_faltar and cfg.get("chave") and cfg.get("porta") and not (args.chave or args.porta):
        log(f"Configuração mantida ({CONFIG}).")
        return
    if args.chave and not re.fullmatch(r"[0-9a-f]{64}", args.chave):
        sys.exit("--chave: são 64 letras de 0-9 e a-f (saída do --gerar-chave)")
    cfg["chave"] = args.chave or pede_chave()
    cfg["porta"] = args.porta or acha_porta()
    salva(cfg)


def main():
    p = argparse.ArgumentParser(description="Ponte USB da tela da Ender 3 para o BKmasterplayer.")
    p.add_argument("--configurar", action="store_true", help="pede a conta e a porta da tela e salva")
    p.add_argument("--chave", help="com --configurar: usa esta chave em vez de pedir a conta")
    p.add_argument("--porta", help="com --configurar: usa esta porta em vez de descobrir")
    p.add_argument("--se-faltar", action="store_true", help=argparse.SUPPRESS)
    p.add_argument("--gerar-chave", action="store_true", help="mostra a chave para o config.h (modo WiFi fixo)")
    a = p.parse_args()
    if a.gerar_chave:
        print(f'#define TELA_CHAVE "{pede_chave()}"')
    elif a.configurar:
        configurar(a)
    else:
        cfg = carrega()
        if not cfg.get("chave") or not cfg.get("porta"):
            sys.exit(f"Falta configurar: {sys.argv[0]} --configurar")
        roda(cfg)


if __name__ == "__main__":
    main()
