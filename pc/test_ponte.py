"""Testes da ponte: as contas batem com o app, e a ponte liga uma tela (pty) a um player falso.

    pip install pyserial websocket-client websockets
    python3 -m unittest discover -s pc
"""
import asyncio
import calendar
import json
import os
import pty
import select
import threading
import time
import unittest

import ponte_usb as p

K = "c139504b6263e41f585bf08526b29cf4cf36017d5626a78b3b56c6397b2956c9"


class Contas(unittest.TestCase):
    """Valores tirados do próprio app (connect_auth.dart)."""

    def test_chave_igual_ao_app(self):
        self.assertEqual(p.chave("  Fulano ", "senha çã 123"), K)

    def test_prova_igual_ao_app(self):
        a, b = "00112233445566778899aabbccddeeff", "ffeeddccbbaa99887766554433221100"
        self.assertEqual(p.prova(K, "client", a, b), "c0a1ccea91a35f7a151ba7ba1bf7a24342a9e68d3d41c9b6c91e8e98022e2100")
        self.assertEqual(p.prova(K, "server", b, a), "16d2436e083a331bb5202ff80f207788c627333e9dfaa48eb897434be53c27e3")


class PlayerFalso:
    """Connect com o mesmo desafio do app (connect_service.dart), no localhost."""

    def __init__(self, chave, extra=()):
        self.chave, self.cmds, self.conexoes, self.extra = chave, [], 0, extra

    async def atende(self, ws):
        self.conexoes += 1
        meu = "a" * 32
        await ws.send(json.dumps({"t": "challenge", "n": meu}))
        m = json.loads(await ws.recv())
        if m.get("h") != p.prova(self.chave, "client", meu, m.get("n", "")):
            await ws.close()
            return
        await ws.send(json.dumps({"t": "hello", "h": p.prova(self.chave, "server", m["n"], meu)}))
        await ws.send(json.dumps({"t": "queue", "items": []}))
        await ws.send(json.dumps({"t": "state", "ti": "Segunda", "lyr": "sync", "ly": "antes"}))
        for m in self.extra:
            await ws.send(json.dumps(m))
        async for msg in ws:
            self.cmds.append(json.loads(msg))

    def sobe(self):
        from websockets.asyncio.server import serve

        pronto = threading.Event()

        async def main():
            async with serve(self.atende, "127.0.0.1", 0) as srv:
                self.porta = next(iter(srv.sockets)).getsockname()[1]
                pronto.set()
                await asyncio.Future()

        threading.Thread(target=lambda: asyncio.run(main()), daemon=True).start()
        assert pronto.wait(5)
        return self


def tela_com_ponte(player, chave):
    """Um pty faz o papel da USB: devolve o lado da "tela"."""
    tela, usb = pty.openpty()
    cfg = {"chave": chave, "porta": os.ttyname(usb), "porta_player": player.porta}
    threading.Thread(target=p.roda, args=(cfg,), daemon=True).start()
    return tela


def espera_linha(fd, quer, segundos=10):
    buf, fim = b"", time.monotonic() + segundos
    while time.monotonic() < fim:
        if select.select([fd], [], [], 0.2)[0]:
            buf += os.read(fd, 4096)
        while b"\n" in buf:
            linha, buf = buf.split(b"\n", 1)
            try:
                m = json.loads(linha)
            except ValueError:
                continue
            if quer(m):
                return m
    raise AssertionError("a linha esperada não chegou")


class Ponte(unittest.TestCase):
    def test_estado_vai_para_a_tela_e_o_knob_para_o_player(self):
        player = PlayerFalso(K).sobe()
        tela = tela_com_ponte(player, K)
        estado = espera_linha(tela, lambda m: m.get("t") in ("state", "queue"))
        self.assertEqual(estado, {"t": "state", "ti": "Segunda", "lyr": "sync", "ly": "antes"})  # a fila não passa
        link = espera_linha(tela, lambda m: m.get("t") == "link")
        self.assertNotIn("e", link)
        self.assertLess(abs(link["hora"] - calendar.timegm(time.localtime())), 5)  # hora local
        os.write(tela, b'{"t":"cmd","c":"next"}\n')
        for _ in range(50):
            if player.cmds:
                break
            time.sleep(0.1)
        self.assertEqual(player.cmds, [{"t": "cmd", "c": "next"}])

    def test_tela_que_religou_recebe_o_estado_de_novo(self):
        player = PlayerFalso(K).sobe()
        tela = tela_com_ponte(player, K)
        espera_linha(tela, lambda m: m.get("t") == "state")
        time.sleep(5.1)  # a ponte só reabre uma vez a cada 5 s
        os.write(tela, b'{"t":"oi"}\n')
        espera_linha(tela, lambda m: m.get("t") == "state")
        self.assertEqual(player.conexoes, 2)

    def test_arquivo_da_tela_chega_inteiro(self):
        skin = {"t": "skin", "v": {"img": [{"w": 128, "h": 64, "b": "A" * 1368}], "relogio": [{"e": "texto", "t": "ação " * 600}]}}
        tela = tela_com_ponte(PlayerFalso(K, [skin]).sobe(), K)
        self.assertEqual(espera_linha(tela, lambda m: m.get("t") == "skin"), skin)

    def test_espectro_chega_na_tela(self):
        vz = {"t": "vz", "v": "0123456789abcdef"}
        tela = tela_com_ponte(PlayerFalso(K, [vz]).sobe(), K)
        self.assertEqual(espera_linha(tela, lambda m: m.get("t") == "vz"), vz)

    def test_chave_errada_avisa_a_tela(self):
        player = PlayerFalso("0" * 64).sobe()
        tela = tela_com_ponte(player, K)
        espera_linha(tela, lambda m: m.get("t") == "link" and m.get("e") == "chave")


if __name__ == "__main__":
    unittest.main()
