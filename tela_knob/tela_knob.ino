// Tela da Ender 3 (LCD12864 / ST7920 + knob) como central de música do PC, com o BKmasterplayer.
// Fala com o player pela USB (com a ponte do PC, pasta pc/) ou pelo WiFi (Connect do app, modo lite).
//
// Primeiro boot (sem configuração): a tela pergunta USB ou WiFi. No WiFi, o knob escolhe a rede e
// digita a senha; a conta e o PC vão numa página que a tela mostra o endereço.
// Segure o botão 3 s (com a tela ligada) para configurar de novo.
// Para pular o menu (ex.: montar sem knob), copie config.exemplo.h para config.h.
//
// Ligação (placa "NodeMCU 1.0" ou "LOLIN(WEMOS) D1 mini"), conector EXP3 da tela,
// pinagem do Marlin (pins_CREALITY_V4.h / pins_MELZI_CREALITY.h, CR10_STOCKDISPLAY):
//   pino 10  5V                     -> VIN (5V)
//   pino 9   GND                    -> GND
//   pino 6   clock (Marlin: LCD_D4) -> D5
//   pino 8   dados (Marlin: LCD_EN) -> D7
//   pino 7   CS    (Marlin: LCD_RS) -> D0
//   pino 3   BTN_EN1                -> D1
//   pino 5   BTN_EN2                -> D2
//   pino 2   BTN_ENC (clique)       -> D3
//   pino 1   buzzer                 -> D6 (reservado, fica quieto)
//   pino 4: não ligar.
// ANTES de ligar no ESP: com a tela no 5V, meça EN1, EN2 e BTN contra o GND.
// Se der ~5V, a tela puxa esses pinos para 5V e o ESP8266 não aguenta: precisa de divisor.
//
// Bibliotecas: U8g2, WebSockets (Markus Sattler), ArduinoJson 7. Core: ESP8266.

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <EEPROM.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>
#include <U8g2lib.h>
#include "chave.h"
#if __has_include("config.h")
#include "config.h"
#endif
#ifndef TELA_PC_PORTA
#define TELA_PC_PORTA 47800
#endif

// ---- Calibração (ajuste na bancada) ----
const int PASSOS_POR_DETENTE = 4;              // pulsos do encoder por "tec" do knob
const bool INVERTE_KNOB = true;                // assim o kit da Ender 3 sobe o volume girando para a direita; sentido errado? troque
const float PASSO_VOLUME = 0.02;               // 2% por tec
const unsigned long JANELA_CLIQUES = 400;      // ms para juntar 1, 2 ou 3 cliques
const unsigned long SEGURAR_CONFIGURAR = 3000; // ms segurando o botão para configurar de novo
const uint32_t CLOCK_TELA = 1000000;           // tela com lixo? baixe para 600000

const int PINO_A = D1, PINO_B = D2, PINO_BOTAO = D3;
// Buzzer da tela (ativo, como o Marlin usa): HIGH apita, LOW cala.
// Ex.: digitalWrite(PINO_BUZZER, HIGH); delay(30); digitalWrite(PINO_BUZZER, LOW);
const int PINO_BUZZER = D6;

const uint16_t PORTA_ANUNCIO = 47801;  // o BKmasterplayer se anuncia na rede por aqui

U8G2_ST7920_128X64_F_HW_SPI tela(U8G2_R0, /*cs=*/D0, /*reset=*/U8X8_PIN_NONE);
WebSocketsClient ws;

// ---- Configuração (guardada na EEPROM) ----
enum Modo : uint8_t { SEM_CONFIG = 0, MODO_USB = 1, MODO_WIFI = 2 };
struct Config {
  uint32_t marca;
  uint8_t modo;
  char ssid[33];
  char senhaWifi[65];
  char host[40];
  uint16_t porta;
  char chave[65];  // vazia no WiFi: falta a página da conta
};
const uint32_t MARCA = 0x7E1A0002;
Config cfg;
bool cfgFixa = false;  // veio do config.h: o menu não aparece

// ---- O que veio do PC ----
enum Fase { DESCONECTADO, MANDEI_PROVA, LOGADO, COM_ESTADO };
Fase fase = DESCONECTADO;
String aviso;  // por que não está tocando nada (aparece na tela)
bool tocando = false;
long pos = 0, dur = 0, t2 = -1;  // ms; t2 = quando a próxima linha da letra começa
unsigned long posEm = 0;         // millis() em que [pos] valia
float vol = 1;
String titulo, artista, lyr, ly, ly2;
String meuNonce, nonceDeles;
unsigned long linhaUsbEm = 0;  // última mensagem da ponte USB

unsigned long volMexidoEm = 0;  // knob girou: mostra o volume e ignora o do PC um pouco
bool volMexido = false;
int cliques = 0;
unsigned long cliqueEm = 0;

// ---- Knob ----
volatile int passos = 0;
volatile uint8_t ultimoAB = 0;
enum Botao { NADA, CLIQUE, LONGO };

// Players achados na rede (página de configuração do WiFi).
struct Achado {
  String nome, host;
  uint16_t porta;
};
Achado achados[6];
int nAchados = 0;

const char ROLETA[] = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .-_@!#$%&*+=?/:;,'\"()[]{}<>\\|~^`";

void IRAM_ATTR aoGirar() {
  static const int8_t tabela[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
  uint8_t ab = (digitalRead(PINO_A) << 1) | digitalRead(PINO_B);
  passos += tabela[(ultimoAB << 2) | ab];
  ultimoAB = ab;
}

// Tecs do knob desde a última chamada (positivo = horário).
int giros() {
  noInterrupts();
  int tecs = passos / PASSOS_POR_DETENTE;
  passos -= tecs * PASSOS_POR_DETENTE;
  interrupts();
  return INVERTE_KNOB ? -tecs : tecs;
}

// Clique (ao soltar) ou segurou por SEGURAR_CONFIGURAR (uma vez; o soltar depois não conta).
Botao botao() {
  static bool antes = HIGH, longo = false;
  static unsigned long mudouEm = 0, apertouEm = 0;
  bool b = digitalRead(PINO_BOTAO);
  if (b != antes && millis() - mudouEm > 30) {  // 30 ms contra o tremido do contato
    mudouEm = millis();
    antes = b;
    if (b == LOW) {
      apertouEm = millis();
      longo = false;
    } else if (!longo) {
      return CLIQUE;
    }
  }
  if (antes == LOW && !longo && millis() - apertouEm > SEGURAR_CONFIGURAR) {
    longo = true;
    return LONGO;
  }
  return NADA;
}

// ---- Desenho ----
void centro(const String &s, int y) {
  tela.drawUTF8((128 - tela.getUTF8Width(s.c_str())) / 2, y, s.c_str());
}

// Linhas separadas por \n, centralizadas na tela.
void escreveLinhas(const String &a) {
  tela.setFont(u8g2_font_6x10_tf);
  String linhas[5];
  int n = 0, i = 0;
  while (n < 5) {
    int fim = a.indexOf('\n', i);
    linhas[n++] = a.substring(i, fim < 0 ? a.length() : fim);
    if (fim < 0) break;
    i = fim + 1;
  }
  for (int k = 0; k < n; k++) centro(linhas[k], 41 - n * 6 + k * 12);
}

void mensagem(const String &a) {
  tela.clearBuffer();
  escreveLinhas(a);
  tela.sendBuffer();
}

// Quebra [s] em até [max] linhas que cabem na largura (na fonte atual), pelos espaços.
int quebra(const String &s, String linhas[], int max) {
  int n = 0;
  String atual;
  int i = 0;
  while (i <= (int)s.length() && n < max) {
    int fim = s.indexOf(' ', i);
    if (fim < 0) fim = s.length();
    String palavra = s.substring(i, fim);
    String teste = atual.length() ? atual + " " + palavra : palavra;
    if (!atual.length() || tela.getUTF8Width(teste.c_str()) <= 128) {
      atual = teste;
    } else {
      linhas[n++] = atual;
      atual = palavra;
    }
    i = fim + 1;
  }
  if (n < max && atual.length()) linhas[n++] = atual;
  return n;
}

// Texto que não cabe rola para a esquerda.
void rolando(const String &s, int y) {
  int w = tela.getUTF8Width(s.c_str());
  if (w <= 128) {
    tela.drawUTF8(0, y, s.c_str());
    return;
  }
  int ciclo = w + 30;
  int x = -(int)((millis() / 40) % ciclo);  // 25 px/s
  tela.drawUTF8(x, y, s.c_str());
  tela.drawUTF8(x + ciclo, y, s.c_str());
}

String tempo(long ms) {
  long s = ms / 1000;
  char b[12];
  snprintf(b, sizeof b, "%ld:%02ld", s / 60, s % 60);
  return b;
}

// ---- Menus pelo knob (só no primeiro boot ou ao configurar de novo) ----
// Lista: gira para escolher, clique confirma. Devolve o índice.
int escolher(const String &titulo, const String opcoes[], int n) {
  int sel = 0;
  bool mudou = true;
  for (;;) {
    int g = giros();
    if (g) {
      sel = ((sel + g) % n + n) % n;
      mudou = true;
    }
    if (botao() == CLIQUE) return sel;
    if (mudou) {
      mudou = false;
      tela.clearBuffer();
      tela.setFont(u8g2_font_6x10_tf);
      centro(titulo, 8);
      tela.drawHLine(0, 11, 128);
      int topo = constrain(sel - 1, 0, max(0, n - 4));
      for (int i = 0; i < 4 && topo + i < n; i++) {
        int y = 13 + i * 13;
        if (topo + i == sel) {
          tela.drawBox(0, y, 128, 12);
          tela.setDrawColor(0);
        }
        tela.drawUTF8(3, y + 9, opcoes[topo + i].c_str());
        tela.setDrawColor(1);
      }
      tela.sendBuffer();
    }
    yield();
  }
}

void desenhaRoleta(const String &titulo, const String &texto, int sel, int n) {
  tela.clearBuffer();
  tela.setFont(u8g2_font_6x10_tf);
  centro(titulo, 8);
  String vis = texto.length() > 19 ? texto.substring(texto.length() - 19) : texto;
  tela.drawFrame(0, 12, 128, 14);
  tela.drawStr(3, 22, (vis + "_").c_str());
  // 9 casas de 14 px; a do meio é a escolhida. 0 = OK, 1 = apagar, depois as letras.
  for (int k = -4; k <= 4; k++) {
    int i = ((sel + k) % n + n) % n;
    char c[3] = {0, 0, 0};
    if (i == 0) strcpy(c, "OK");
    else if (i == 1) strcpy(c, "<-");
    else if (ROLETA[i - 2] == ' ') strcpy(c, "sp");
    else c[0] = ROLETA[i - 2];
    int x = 64 + k * 14 - 7;
    if (k == 0) {
      tela.drawBox(x, 30, 14, 14);
      tela.setDrawColor(0);
    }
    tela.drawStr(x + (14 - tela.getStrWidth(c)) / 2, 41, c);
    tela.setDrawColor(1);
  }
  tela.setFont(u8g2_font_5x7_tf);
  centro(sel == 0 ? "clique: confirmar" : sel == 1 ? "clique: apagar" : "gire e clique na letra", 58);
  tela.sendBuffer();
}

// Roleta de letras: gira escolhe, clique põe; "OK" confirma e "<-" apaga.
String digitar(const String &titulo, String texto) {
  const int n = 2 + (int)strlen(ROLETA);
  int sel = 2;  // começa no "a"
  bool mudou = true;
  for (;;) {
    int g = giros();
    if (g) {
      sel = ((sel + g) % n + n) % n;
      mudou = true;
    }
    if (botao() == CLIQUE) {
      if (sel == 0) return texto;
      if (sel == 1) {
        if (texto.length()) texto.remove(texto.length() - 1);
      } else if (texto.length() < 63) {
        texto += ROLETA[sel - 2];
      }
      mudou = true;
    }
    if (mudou) {
      mudou = false;
      desenhaRoleta(titulo, texto, sel, n);
    }
    yield();
  }
}

// ---- Configuração ----
Config configNova(uint8_t modo) {
  Config c;
  memset(&c, 0, sizeof c);
  c.marca = MARCA;
  c.modo = modo;
  return c;
}

void carregaConfig() {
  EEPROM.get(0, cfg);
  if (cfg.marca != MARCA) memset(&cfg, 0, sizeof cfg);
  cfg.ssid[sizeof cfg.ssid - 1] = cfg.senhaWifi[sizeof cfg.senhaWifi - 1] = 0;
  cfg.host[sizeof cfg.host - 1] = cfg.chave[sizeof cfg.chave - 1] = 0;
#if defined(TELA_MODO_USB)
  cfg = configNova(MODO_USB);
  cfgFixa = true;
#elif defined(TELA_MODO_WIFI)
  static_assert(sizeof(TELA_CHAVE) == 65, "TELA_CHAVE: cole a saida de python3 pc/ponte_usb.py --gerar-chave (64 letras)");
  cfg = configNova(MODO_WIFI);
  strlcpy(cfg.ssid, TELA_WIFI_SSID, sizeof cfg.ssid);
  strlcpy(cfg.senhaWifi, TELA_WIFI_SENHA, sizeof cfg.senhaWifi);
  strlcpy(cfg.host, TELA_PC_HOST, sizeof cfg.host);
  cfg.porta = TELA_PC_PORTA;
  strlcpy(cfg.chave, TELA_CHAVE, sizeof cfg.chave);
  cfgFixa = true;
#endif
}

void salvaConfig() {
  cfg.marca = MARCA;
  EEPROM.put(0, cfg);
  EEPROM.commit();
}

void perguntaReconfigurar() {
  if (cfgFixa) {
    mensagem("Configuração fixa\nno config.h");
    delay(2500);
    return;
  }
  const String op[] = {"Não, voltar", "Sim, configurar"};
  if (escolher("Configurar de novo?", op, 2) != 1) return;
  memset(&cfg, 0, sizeof cfg);
  EEPROM.put(0, cfg);
  EEPROM.commit();
  ESP.restart();
}

bool conectaWifi(const String &ssid, const String &senha) {
  WiFi.begin(ssid, senha);
  unsigned long t0 = millis();
  while (millis() - t0 < 20000) {
    wl_status_t s = WiFi.status();
    if (s == WL_CONNECTED) return true;
    if (s == WL_WRONG_PASSWORD) return false;
    delay(100);
  }
  return false;
}

// Knob: escolhe a rede e digita a senha. Sai conectado, com o WiFi salvo (falta a conta).
void configuraWifi() {
  WiFi.mode(WIFI_STA);
  for (;;) {
    mensagem("Procurando redes\nWiFi...");
    int n = min((int)WiFi.scanNetworks(), 64);
    const int MAX = 12;
    String nomes[MAX + 2];
    bool aberta[MAX];
    bool usada[64] = {false};
    int k = 0;
    while (k < MAX) {  // a mais forte primeiro, sem repetir nome
      int melhor = -1;
      for (int i = 0; i < n; i++)
        if (!usada[i] && WiFi.SSID(i).length() && (melhor < 0 || WiFi.RSSI(i) > WiFi.RSSI(melhor))) melhor = i;
      if (melhor < 0) break;
      usada[melhor] = true;
      bool repetida = false;
      for (int j = 0; j < k; j++) repetida |= nomes[j] == WiFi.SSID(melhor);
      if (repetida) continue;
      aberta[k] = WiFi.encryptionType(melhor) == ENC_TYPE_NONE;
      nomes[k++] = WiFi.SSID(melhor);
    }
    WiFi.scanDelete();
    nomes[k] = "(digitar o nome)";
    nomes[k + 1] = "(procurar de novo)";
    int e = escolher("Rede WiFi", nomes, k + 2);
    if (e == k + 1) continue;
    String ssid = e == k ? digitar("Nome da rede", "") : nomes[e];
    if (!ssid.length()) continue;
    String senha;
    for (;;) {
      if (e == k || !aberta[e]) senha = digitar("Senha do WiFi", senha);
      mensagem("Conectando em\n" + ssid);
      if (conectaWifi(ssid, senha)) {
        cfg = configNova(MODO_WIFI);
        strlcpy(cfg.ssid, ssid.c_str(), sizeof cfg.ssid);
        strlcpy(cfg.senhaWifi, senha.c_str(), sizeof cfg.senhaWifi);
        salvaConfig();
        return;
      }
      const String op[] = {"Digitar a senha", "Escolher outra rede"};
      if (escolher("Não conectou", op, 2) == 1) break;
    }
  }
}

void configuraPeloKnob() {
  const String modos[] = {"USB (cabo no PC)", "WiFi"};
  if (escolher("Como falar com o PC?", modos, 2) == 0) {
    cfg = configNova(MODO_USB);
    salvaConfig();
    return;
  }
  configuraWifi();
}

// O BKmasterplayer se anuncia por UDP a cada 15 s: guarda nome e endereço para a página.
void ouveAnuncios(WiFiUDP &udp) {
  if (udp.parsePacket() <= 0) return;
  char buf[384];
  int lidos = udp.read(buf, sizeof buf - 1);
  if (lidos <= 0) return;
  buf[lidos] = 0;
  JsonDocument doc;
  if (deserializeJson(doc, buf) || (doc["bk"] | 0) != 1 || strcmp(doc["t"] | "", "a")) return;
  uint16_t porta = doc["port"] | 0;
  if (!porta) return;
  String host = udp.remoteIP().toString();
  int i = 0;
  while (i < nAchados && !(achados[i].host == host && achados[i].porta == porta)) i++;
  if (i == nAchados) {
    if (nAchados == 6) return;
    nAchados++;
  }
  achados[i] = {String(doc["n"] | "?"), host, porta};
}

String html(const String &s) {
  String o;
  for (char c : s) {
    if (c == '&') o += "&amp;";
    else if (c == '<') o += "&lt;";
    else if (c == '>') o += "&gt;";
    else if (c == '"') o += "&quot;";
    else o += c;
  }
  return o;
}

const char PAGINA_TOPO[] PROGMEM = R"(<!doctype html><html lang="pt-br"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1"><title>Tela da Ender</title>
<style>body{font-family:sans-serif;max-width:26rem;margin:2rem auto;padding:0 1rem;line-height:1.4}
label{display:block;margin-top:1rem}input,select,button{width:100%;padding:.6rem;font-size:1rem;box-sizing:border-box}
button{margin-top:1.5rem}small{color:#555}</style>
<h1>Tela da Ender</h1>)";

String paginaConta() {
  String p = FPSTR(PAGINA_TOPO);
  p += F("<p>Conta do BKmasterplayer e o PC que a tela vai controlar.</p><form method=post action=/salvar>"
         "<label>Usuário<input name=usuario autocomplete=username required></label>"
         "<label>Senha<input name=senha type=password autocomplete=current-password required></label>"
         "<small>A senha não fica na tela: ela só gera a chave do Connect.</small><label>PC<select name=pc>");
  for (int i = 0; i < nAchados; i++) {
    String v = achados[i].host + ":" + achados[i].porta;
    p += "<option value=\"" + html(v) + "\">" + html(achados[i].nome) + " (" + html(achados[i].host) + ")</option>";
  }
  if (!nAchados) p += F("<option value=\"\">nenhum achado ainda</option>");
  p += F("</select></label><label>ou o IP do PC<input name=ip placeholder=192.168.0.10></label>"
         "<small>O PC não aparece? Abra o BKmasterplayer nele e <a href=/>recarregue</a> em 15 s.</small>"
         "<button>Salvar</button></form>");
  return p;
}

// "host" ou "host:porta" vindo da página.
bool leEndereco(const String &s, String &host, uint16_t &porta) {
  int dois = s.lastIndexOf(':');
  host = dois < 0 ? s : s.substring(0, dois);
  long p = dois < 0 ? TELA_PC_PORTA : s.substring(dois + 1).toInt();
  if (!host.length() || host.length() >= sizeof cfg.host || p < 1 || p > 65535) return false;
  for (char c : host)
    if (!isalnum(c) && c != '.' && c != '-') return false;
  porta = p;
  return true;
}

void progressoChave(long i) {
  tela.clearBuffer();
  escreveLinhas("Gerando a chave\ndo Connect...\n");
  tela.drawFrame(14, 50, 100, 8);
  tela.drawBox(14, 50, (int)(i / 1000), 8);
  tela.sendBuffer();
  yield();
}

// WiFi já salvo, falta a conta: mostra o endereço da página e espera. Termina reiniciando.
void configuraPelaPagina() {
  WiFi.mode(WIFI_STA);
  if (WiFi.status() != WL_CONNECTED) WiFi.begin(cfg.ssid, cfg.senhaWifi);
  ESP8266WebServer web(80);
  WiFiUDP udp;
  String usuario, senha, host;
  uint16_t porta = 0;
  bool pronto = false, servindo = false;
  web.on("/", HTTP_GET, [&]() { web.send(200, "text/html; charset=utf-8", paginaConta()); });
  web.on("/salvar", HTTP_POST, [&]() {
    String end = web.arg("ip");
    end.trim();
    if (!end.length()) end = web.arg("pc");
    if (!web.arg("usuario").length() || !web.arg("senha").length() || !leEndereco(end, host, porta)) {
      web.send(400, "text/html; charset=utf-8",
               String(FPSTR(PAGINA_TOPO)) + F("<p>Preencha usuário, senha e o PC (ou um IP válido).</p><p><a href=/>Voltar</a></p>"));
      return;
    }
    usuario = web.arg("usuario");
    senha = web.arg("senha");
    web.send(200, "text/html; charset=utf-8",
             String(FPSTR(PAGINA_TOPO)) + F("<p>Pronto! A tela está gerando a chave (uns 30 s) e reinicia sozinha. Pode fechar esta página.</p>"));
    pronto = true;
  });
  unsigned long desenhouEm = 0;
  while (!pronto) {
    if (WiFi.status() == WL_CONNECTED && !servindo) {
      web.begin();
      udp.begin(PORTA_ANUNCIO);
      servindo = true;
    }
    if (servindo) {
      web.handleClient();
      ouveAnuncios(udp);
    }
    if (botao() == LONGO) perguntaReconfigurar();
    if (millis() - desenhouEm > 500) {
      desenhouEm = millis();
      tela.clearBuffer();
      if (WiFi.status() == WL_CONNECTED)
        escreveLinhas("Termine no celular\nou no PC, abrindo:\n\nhttp://" + WiFi.localIP().toString());
      else
        escreveLinhas(String("Conectando no WiFi\n") + cfg.ssid);
      tela.setFont(u8g2_font_4x6_tf);
      centro("segure o botão: configurar", 63);
      tela.sendBuffer();
    }
    yield();
  }
  delay(300);  // deixa a resposta chegar no navegador
  web.stop();
  system_update_cpu_freq(SYS_CPU_160MHZ);  // a chave sai na metade do tempo
  char k[65];
  chaveConnect(usuario.c_str(), senha.c_str(), k, progressoChave);
  strlcpy(cfg.chave, k, sizeof cfg.chave);
  strlcpy(cfg.host, host.c_str(), sizeof cfg.host);
  cfg.porta = porta;
  salvaConfig();
  mensagem("Pronto!\nReiniciando...");
  delay(1000);
  ESP.restart();
}

// ---- Conversa com o player (igual pela USB e pelo WiFi) ----
void manda(JsonDocument &doc) {
  if (cfg.modo == MODO_USB) {
    serializeJson(doc, Serial);
    Serial.print('\n');
  } else {
    String s;
    serializeJson(doc, s);
    ws.sendTXT(s);
  }
}

void comando(const char *c) {
  if (fase != COM_ESTADO) return;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = c;
  manda(doc);
}

long posAgora() {
  if (!tocando) return pos;
  long p = pos + (long)(millis() - posEm);
  return dur > 0 && p > dur ? dur : p;
}

void aoEstado(JsonDocument &doc) {
  if (!doc["lyr"].is<const char *>()) {  // app sem o modo da tela
    aviso = "Atualize o\nBKmasterplayer";
    fase = DESCONECTADO;
    return;
  }
  bool pl = doc["pl"];
  long nova = doc["pos"];
  // Só reacerta o relógio se ele desviou (pulo, pausa, outra música): assim uma
  // mensagem que saiu um pouco antes da troca de linha não desfaz a troca.
  if (fase != COM_ESTADO || pl != tocando || labs(nova - posAgora()) > 300) {
    pos = nova;
    posEm = millis();
  }
  tocando = pl;
  dur = doc["dur"];
  if (millis() - volMexidoEm > 1500) vol = doc["vol"] | 1.0f;
  titulo = doc["ti"] | "";
  artista = doc["ar"] | "";
  lyr = doc["lyr"] | "";
  ly = doc["ly"] | "";
  ly2 = doc["ly2"] | "";
  t2 = doc["t2"] | -1L;
  aviso = "";
  fase = COM_ESTADO;
}

String avisoDoErro(const char *e) {
  if (!strcmp(e, "chave")) return "A chave do Connect\nnão bateu";
  if (!strcmp(e, "relogin")) return "Entre de novo na\nconta no PC";
  if (!strcmp(e, "antigo")) return "Atualize o\nBKmasterplayer";
  return "Abra o BKmasterplayer\nno PC";
}

void aoMensagem(JsonDocument &doc) {
  const char *t = doc["t"] | "";
  if (!strcmp(t, "state")) {
    if (cfg.modo == MODO_USB || fase >= LOGADO) aoEstado(doc);
  } else if (!strcmp(t, "link")) {  // da ponte USB, a cada 2 s
    const char *e = doc["e"] | "";
    if (*e) {
      fase = DESCONECTADO;
      aviso = avisoDoErro(e);
    } else if (fase == DESCONECTADO) {
      aviso = "";
    }
  } else if (!strcmp(t, "challenge")) {  // login do WiFi (a ponte USB faz o dela)
    nonceDeles = doc["n"] | "";
    uint8_t r[16];
    for (auto &x : r) x = (uint8_t)ESP.random();
    char nonce[33], h[65];
    paraHex(r, sizeof r, nonce);
    meuNonce = nonce;
    provaConnect(cfg.chave, "client", nonceDeles.c_str(), nonce, h);
    JsonDocument resp;
    resp["t"] = "auth";
    resp["n"] = meuNonce;
    resp["h"] = h;
    manda(resp);
    fase = MANDEI_PROVA;
  } else if (!strcmp(t, "hello")) {
    // Confere que do outro lado está mesmo o player da sua conta.
    char h[65];
    provaConnect(cfg.chave, "server", meuNonce.c_str(), nonceDeles.c_str(), h);
    if (!strcmp(h, doc["h"] | "")) {
      fase = LOGADO;
      aviso = "";
    } else {
      aviso = "O PC não provou\nser da sua conta";
      fase = DESCONECTADO;
      ws.disconnect();
    }
  } else if (!strcmp(t, "error")) {
    aviso = avisoDoErro(doc["e"] | "");
  }
}

void aoWs(WStype_t tipo, uint8_t *dados, size_t n) {
  if (tipo == WStype_DISCONNECTED) {
    if (fase == MANDEI_PROVA) aviso = avisoDoErro("chave");
    else if (fase != DESCONECTADO) aviso = "";  // caiu: volta a procurar
    fase = DESCONECTADO;
    return;
  }
  if (tipo != WStype_TEXT) return;
  JsonDocument doc;
  if (!deserializeJson(doc, dados, n)) aoMensagem(doc);
}

// Uma mensagem JSON por linha. Sem estado, pede de novo de tempos em tempos
// (a ponte reconecta no player, que manda o estado atual).
void leUsb() {
  static String linha;
  static unsigned long oiEm = 0;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n') {
      if (linha.length() < 2048) linha += c;
      continue;
    }
    JsonDocument doc;
    if (!deserializeJson(doc, linha)) {
      linhaUsbEm = millis();
      aoMensagem(doc);
    }
    linha = "";
  }
  if (fase != DESCONECTADO && millis() - linhaUsbEm > 6000) {  // a ponte parou
    fase = DESCONECTADO;
    aviso = "";
  }
  if (fase != COM_ESTADO && (!oiEm || millis() - oiEm > 3000)) {
    oiEm = millis();
    Serial.print("{\"t\":\"oi\"}\n");
  }
}

void lerKnob() {
  int tecs = giros();
  if (!tecs || fase != COM_ESTADO) return;
  vol = constrain(vol + tecs * PASSO_VOLUME, 0.0f, 1.0f);
  volMexidoEm = millis();
  volMexido = true;
}

void mandaVolume() {
  static unsigned long mandouEm = 0;
  if (!volMexido || millis() - mandouEm < 60) return;  // no máximo ~16 por segundo
  mandouEm = millis();
  volMexido = false;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = "vol";
  doc["v"] = vol;
  manda(doc);
}

// ---- Tela tocando (128x64) ----
void desenhaAviso() {
  String a = aviso;
  if (!a.length()) {
    if (cfg.modo == MODO_USB)
      a = millis() - linhaUsbEm < 6000 && linhaUsbEm ? "Falando com o PC..." : "Esperando a ponte\nUSB no PC";
    else if (WiFi.status() != WL_CONNECTED)
      a = String("Conectando no WiFi\n") + cfg.ssid;
    else
      a = String("Procurando o player\n") + cfg.host;
  }
  escreveLinhas(a);
  tela.setFont(u8g2_font_4x6_tf);
  centro("segure o botão: configurar", 63);
}

void desenhaLetra() {
  if (millis() - volMexidoEm < 1500) {
    tela.setFont(u8g2_font_6x10_tf);
    centro(String("Volume ") + (int)(vol * 100 + 0.5f) + "%", 32);
    tela.drawFrame(14, 38, 100, 8);
    tela.drawBox(14, 38, (int)(vol * 100), 8);
    return;
  }
  if (lyr != "sync") {
    tela.setFont(u8g2_font_6x10_tf);
    centro(lyr == "plain" ? "letra sem sincronia" : lyr == "wait" ? "buscando letra..." : "sem letra", 38);
    return;
  }
  // A própria tela troca de linha na hora (t2); o PC só manda o trecho seguinte.
  bool passou = t2 >= 0 && posAgora() >= t2;
  const String &agora = passou ? ly2 : ly;
  const String texto = agora.length() ? agora : String("~ ~ ~");
  // Só a frase atual, inteira: até 3 linhas na fonte normal, senão até 4 na menor.
  String linhas[4];
  tela.setFont(u8g2_font_6x10_tf);
  int alto = 11;
  int n = quebra(texto, linhas, 4);
  if (n > 3) {
    tela.setFont(u8g2_font_5x7_tf);
    alto = 8;
    n = quebra(texto, linhas, 4);
  }
  // Centraliza no espaço entre o artista (y 21) e a barra (y 56).
  int bloco = (n - 1) * alto + tela.getAscent() - tela.getDescent();
  int y = 21 + (36 - bloco) / 2 + tela.getAscent();
  for (int k = 0; k < n; k++) centro(linhas[k], y + k * alto);
}

void desenha() {
  tela.clearBuffer();
  if (fase != COM_ESTADO) {
    desenhaAviso();
  } else if (titulo.isEmpty()) {
    escreveLinhas("Nada tocando");
  } else {
    tela.setFont(u8g2_font_6x10_tf);
    rolando(titulo, 8);
    tela.setFont(u8g2_font_5x7_tf);
    rolando(artista, 17);
    tela.drawHLine(0, 20, 128);
    desenhaLetra();
    // Barra de progresso + tempo.
    tela.setFont(u8g2_font_4x6_tf);
    String t = String(tocando ? "" : "|| ") + tempo(posAgora()) + "/" + tempo(dur);
    int w = tela.getUTF8Width(t.c_str());
    int largura = 128 - w - 3;
    tela.drawFrame(0, 57, largura, 6);
    if (dur > 0) tela.drawBox(0, 57, (int)((long long)largura * posAgora() / dur), 6);
    tela.drawUTF8(128 - w, 63, t.c_str());
  }
  tela.sendBuffer();
}

void setup() {
  pinMode(PINO_A, INPUT_PULLUP);
  pinMode(PINO_B, INPUT_PULLUP);
  pinMode(PINO_BOTAO, INPUT_PULLUP);
  ultimoAB = (digitalRead(PINO_A) << 1) | digitalRead(PINO_B);
  attachInterrupt(digitalPinToInterrupt(PINO_A), aoGirar, CHANGE);
  attachInterrupt(digitalPinToInterrupt(PINO_B), aoGirar, CHANGE);

  tela.setBusClock(CLOCK_TELA);
  tela.begin();
  // Depois do begin: o SPI toma o D6 como MISO, que a tela não usa.
  pinMode(PINO_BUZZER, OUTPUT);
  digitalWrite(PINO_BUZZER, LOW);

  WiFi.persistent(false);  // a config é nossa (EEPROM): "configurar de novo" esquece o WiFi de verdade
  EEPROM.begin(sizeof(Config));
  carregaConfig();
  if (cfg.modo == SEM_CONFIG) configuraPeloKnob();
  if (cfg.modo == MODO_WIFI && !cfg.chave[0]) configuraPelaPagina();  // não volta: reinicia

  if (cfg.modo == MODO_USB) {
    WiFi.mode(WIFI_OFF);
    Serial.setRxBufferSize(1024);
    Serial.begin(115200);
  } else {
    WiFi.mode(WIFI_STA);
    WiFi.begin(cfg.ssid, cfg.senhaWifi);
    ws.begin(cfg.host, cfg.porta, "/connect?cid=tela-ender&cn=Tela%20da%20Ender&lite=1");
    ws.onEvent(aoWs);
    ws.setReconnectInterval(5000);
  }
}

void loop() {
  if (cfg.modo == MODO_USB) leUsb();
  else ws.loop();

  Botao b = botao();
  if (b == LONGO) {
    perguntaReconfigurar();
  } else if (b == CLIQUE) {
    cliques++;
    cliqueEm = millis();
  }
  if (cliques && millis() - cliqueEm > JANELA_CLIQUES) {  // 1 clique pausa, 2 próxima, 3 anterior
    comando(cliques == 1 ? "toggle" : cliques == 2 ? "next" : "previous");
    cliques = 0;
  }
  lerKnob();
  mandaVolume();

  static unsigned long desenhouEm = 0;
  if (millis() - desenhouEm >= 100) {  // ~10 quadros/s: a tela é lenta e cada quadro leva ~30 ms
    desenhouEm = millis();
    desenha();
  }
}
