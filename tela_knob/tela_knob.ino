// Tela da Ender 3 (LCD12864 / ST7920 + knob) como central de música do PC, com o BKmasterplayer.
// Fala com o player pela USB (com a ponte do PC, pasta pc/) ou pelo WiFi (Connect do app, modo lite).
// No ESP32 vira a tela do carro: Bluetooth com o BKmasterplayer do celular (Android), mostrando
// a bateria dela e a do celular. Ligação do ESP32 no fim deste cabeçalho.
//
// Primeiro boot (sem configuração): a tela pergunta USB ou WiFi. No WiFi, o knob escolhe a rede e
// digita a senha; a conta e o PC vão numa página que a tela mostra o endereço.
// Segure o botão 2 s para o menu: ações dos cliques, knob, tela, tema do relógio e (no ESP8266)
// configurar a conexão de novo. Os ajustes moram no BKmasterplayer (Configurações > Tela com knob):
// a tela manda a lista das opções quando conecta e recebe as escolhas em todo estado ("aj").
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
//
// ESP32 (placa com carregador, ex.: LOLIN D32), mesmo conector EXP3:
//   pino 10  5V   -> saída de um step-up 5V ligado na bateria (a tela precisa de 5V)
//   pino 9   GND  -> GND
//   pino 6 clock -> GPIO18   pino 8 dados -> GPIO23   pino 7 CS -> GPIO5
//   pino 3 EN1   -> GPIO32   pino 5 EN2   -> GPIO33   pino 2 clique -> GPIO25
//   pino 1 buzzer -> GPIO26 (reservado)
//   Bateria: GPIO35 lê a tensão por um divisor 100k/100k (a LOLIN D32 já tem).
// Bibliotecas: U8g2, ArduinoJson 7, NimBLE-Arduino 2. Core: ESP32.

#if defined(ESP32)
#define TELA_BLE  // a tela do carro: só Bluetooth, sem WiFi
#include <NimBLEDevice.h>
#include <freertos/stream_buffer.h>
#include "bateria.h"
#else
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <EEPROM.h>
#include <WebSocketsClient.h>
#include "chave.h"
#if __has_include("config.h")
#include "config.h"
#endif
#ifndef TELA_PC_PORTA
#define TELA_PC_PORTA 47800
#endif
// Protótipos à mão: o gerador do .ino os poria também no ESP32, onde esses tipos não existem.
void ouveAnuncios(WiFiUDP &udp);
void aoWs(WStype_t tipo, uint8_t *dados, size_t n);
#endif
#include <time.h>
#include <ArduinoJson.h>
#include <U8g2lib.h>

// ---- Calibração (ajuste na bancada) ----
const int PASSOS_POR_DETENTE = 4;              // pulsos do encoder por "tec" do knob
const bool INVERTE_KNOB = true;                // padrão; o menu troca. Assim o kit da Ender 3 sobe o volume girando para a direita
const unsigned long JANELA_CLIQUES = 400;      // ms para juntar 1, 2 ou 3 cliques
const unsigned long SEGURAR_MENU = 2000;       // ms segurando o botão para abrir o menu
const unsigned long ESPERA_MENU = 30000;       // ms sem mexer até o menu fechar sozinho
const unsigned long ESPERA_RAPIDO = 4000;      // ms sem mexer até o menu rápido fechar
const uint32_t CLOCK_TELA = 1000000;           // tela com lixo? baixe para 600000

// Buzzer da tela (ativo, como o Marlin usa): HIGH apita, LOW cala.
// Ex.: digitalWrite(PINO_BUZZER, HIGH); delay(30); digitalWrite(PINO_BUZZER, LOW);
#ifdef TELA_BLE
const int PINO_A = 32, PINO_B = 33, PINO_BOTAO = 25, PINO_CS = 5;  // clock 18 e dados 23: SPI do ESP32
const int PINO_BUZZER = 26;
const int PINO_BATERIA = 35;           // LOLIN D32: o BAT já chega aqui por um divisor 100k/100k
const float DIVISOR_BATERIA = 2.0;     // (R1 + R2) / R2; % errada com o multímetro? ajuste aqui
#else
const int PINO_A = D1, PINO_B = D2, PINO_BOTAO = D3, PINO_CS = D0;
const int PINO_BUZZER = D6;

const uint16_t PORTA_ANUNCIO = 47801;  // o BKmasterplayer se anuncia na rede por aqui
WebSocketsClient ws;
#endif

U8G2_ST7920_128X64_F_HW_SPI tela(U8G2_R0, /*cs=*/PINO_CS, /*reset=*/U8X8_PIN_NONE);
#include "relogio.h"  // temas do relógio (testados no PC)
#include "texto.h"    // alfabeto, fonte e quebra de linha (testado no PC)
#include "skin.h"     // arquivo de personalização: relógio e player desenhados pelo app

// ---- Configuração (guardada na EEPROM) ----
enum Modo : uint8_t { SEM_CONFIG = 0, MODO_USB = 1, MODO_WIFI = 2, MODO_BLE = 3 };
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

// ---- Ajustes (menu do botão e app). Guardados no app, não aqui. ----
// Ação nova vai no fim: o app guarda o número de cada uma.
enum Acao : uint8_t { A_PAUSAR, A_PROXIMA, A_ANTERIOR, A_MUDO, A_RELOGIO, A_NADA, A_RAPIDO };
const char *const ACOES[] = {"Pausar", "Próxima", "Anterior", "Mudo", "Relógio", "Nada", "Menu rápido"};
const char *const SIM_NAO[] = {"não", "sim"};
const char *const PASSOS[] = {"1%", "2%", "5%"};
const float PASSO_VOLUME[] = {0.01, 0.02, 0.05};
const char *const ESPERAS[] = {"10 s", "30 s", "1 min", "5 min", "nunca"};
const unsigned long RELOGIO_APOS[] = {10000, 30000, 60000, 300000, 0};  // ms sem música; 0 = nunca
const char *const CORES[] = {"normais", "invertidas"};
const char *const TEMPOS[] = {"decorrido", "restante"};
const char *const ROLAGENS[] = {"devagar", "normal", "rápida"};
const uint8_t MS_POR_PX[] = {60, 40, 25};  // do texto que rola
const char *const LETRAS[] = {"automática", "grande", "pequena"};
const char *const SEM_LETRA[] = {"aviso", "barras", "golfinho"};  // música sem letra
struct Ajustes {
  uint8_t clique[3];  // ação de 1, 2 e 3 cliques
  uint8_t inverteKnob, passo, tema, relogioApos, disco, girar, cores, tempo, rolagem, letra, baterias, semLetra;
};
Ajustes aj;

// Cada linha do menu mexe num campo de [aj]. [chave] é o nome dele no JSON do app.
struct Item {
  const char *chave, *nome;
  const char *const *valores;
  uint8_t n;
  uint8_t *v;
  uint8_t padrao;
};
#define QTOS(a) (sizeof(a) / sizeof(a[0]))
#define ITEM(chave, nome, valores, campo, padrao) {chave, nome, valores, QTOS(valores), &aj.campo, padrao}
Item ITENS_CLIQUES[] = {ITEM("c1", "1 clique", ACOES, clique[0], A_PAUSAR),
                        ITEM("c2", "2 cliques", ACOES, clique[1], A_PROXIMA),
                        ITEM("c3", "3 cliques", ACOES, clique[2], A_ANTERIOR)};
Item ITENS_KNOB[] = {ITEM("inv", "Inverter giro", SIM_NAO, inverteKnob, INVERTE_KNOB),
                     ITEM("vol", "Volume por tec", PASSOS, passo, 1)};
Item ITENS_TELA[] = {ITEM("disco", "Disquinho", SIM_NAO, disco, 1),
                     ITEM("letra", "Letra", LETRAS, letra, 0),
                     ITEM("anim", "Sem letra", SEM_LETRA, semLetra, 0),
                     ITEM("tempo", "Tempo", TEMPOS, tempo, 0),
                     ITEM("rolar", "Rolagem", ROLAGENS, rolagem, 1),
                     ITEM("bat", "Baterias", SIM_NAO, baterias, 1),
                     ITEM("cores", "Cores", CORES, cores, 0),
                     ITEM("girar", "Girar 180°", SIM_NAO, girar, 0)};
Item ITENS_RELOGIO[] = {ITEM("tema", "Tema", TEMAS, tema, 0),
                        ITEM("rel", "Aparece após", ESPERAS, relogioApos, 0)};
struct Grupo {
  const char *nome;
  Item *itens;
  uint8_t n;
};
const Grupo GRUPOS[] = {{"Cliques", ITENS_CLIQUES, QTOS(ITENS_CLIQUES)},
                        {"Knob", ITENS_KNOB, QTOS(ITENS_KNOB)},
                        {"Tela", ITENS_TELA, QTOS(ITENS_TELA)},
                        {"Relógio", ITENS_RELOGIO, QTOS(ITENS_RELOGIO)}};

// ---- O que veio do PC ----
enum Fase { DESCONECTADO, MANDEI_PROVA, LOGADO, COM_ESTADO };
Fase fase = DESCONECTADO;
String aviso;  // por que não está tocando nada (aparece na tela)
bool tocando = false;
long pos = 0, dur = 0, t2 = -1;  // ms; t2 = quando a próxima linha da letra começa
unsigned long posEm = 0;         // millis() em que [pos] valia
float vol = 1;
String titulo, artista, lyr, ly, ly2;
char vz[17] = "";  // espectro do som ("Sem letra: barras"), que a tela pede ao app
unsigned long vzEm = 0, vzPedidoEm = 0;
int batCelular = -1;  // % da bateria do celular (só o app do celular manda)
// A tela não tem relógio: o app (no estado) e a ponte USB (no link) mandam a hora local.
uint32_t horaBase = 0;       // s desde 1970, já no fuso de quem mandou; 0 = ainda não sabe
unsigned long horaEm = 0;    // millis() em que [horaBase] valia
unsigned long musicaEm = 0;  // última vez que tocava (ou que mexeram no knob)
String meuNonce, nonceDeles;
unsigned long linhaUsbEm = 0;  // última mensagem da ponte USB

unsigned long volMexidoEm = 0;  // knob girou: mostra o volume e ignora o do PC um pouco
bool volMexido = false;
int cliques = 0;
unsigned long cliqueEm = 0;
bool relogioForcado = false;  // a ação "Relógio" dos cliques
int marca = 0;                // "mk" do app: a música tocando tem o + (1) ou o - (-1) do aleatório smart
unsigned long rapidoEm = 0;   // menu rápido aberto (última mexida); 0 = fechado
int rapidoSel = 2;            // - smart, anterior, pausar, próxima, + smart
String recado;                // aviso curto por cima da letra ("Marca tirada")
unsigned long recadoEm = 0;
bool discos = false;          // toca-discos (menu do botão)
unsigned long seekEm = 0;     // girou o disco aqui: ignora a posição do app um pouco
int discoTecs = 0;            // tecs do toca-discos ainda não mandados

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

// IRAM_ATTR só aqui: o gerador do .ino copiaria o da definição, e dois brigam no ESP32.
void IRAM_ATTR aoGirar();
void aoGirar() {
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
  return aj.inverteKnob ? -tecs : tecs;
}

// Clique (ao soltar) ou segurou por SEGURAR_MENU (uma vez; o soltar depois não conta).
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
  if (antes == LOW && !longo && millis() - apertouEm > SEGURAR_MENU) {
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


// Texto que não cabe em [largura] rola para a esquerda.
void rolando(const String &s, int y, int largura = 128, int x0 = 0) {
  int w = tela.getUTF8Width(s.c_str());
  if (w <= largura) {
    tela.drawUTF8(x0, y, s.c_str());
    return;
  }
  int ciclo = w + 30;
  int x = x0 - (int)((millis() / MS_POR_PX[aj.rolagem]) % ciclo);
  tela.setClipWindow(x0, 0, x0 + largura, 64);
  tela.drawUTF8(x, y, s.c_str());
  tela.drawUTF8(x + ciclo, y, s.c_str());
  tela.setMaxClipWindow();
}

// ---- Menus pelo knob ----
// Lista: gira para escolher, clique confirma. Devolve o índice, ou -1 depois de [espera] ms
// sem mexer (0: espera para sempre). "nome\tvalor" põe o valor na direita da linha.
int escolher(const String &titulo, const String opcoes[], int n, int sel = 0, unsigned long espera = 0) {
  bool mudou = true;
  unsigned long mexeuEm = millis();
  for (;;) {
    int g = giros();
    if (g) {
      sel = ((sel + g) % n + n) % n;
      mudou = true;
      mexeuEm = millis();
    }
    if (botao() == CLIQUE) return sel;
    if (espera && millis() - mexeuEm > espera) return -1;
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
        const String &o = opcoes[topo + i];
        int tab = o.indexOf('\t');
        tela.drawUTF8(3, y + 9, (tab < 0 ? o : o.substring(0, tab)).c_str());
        if (tab >= 0) tela.drawUTF8(125 - tela.getUTF8Width(o.c_str() + tab + 1), y + 9, o.c_str() + tab + 1);
        tela.setDrawColor(1);
      }
      tela.sendBuffer();
    }
    delay(1);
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

// ---- Configuração (ESP8266: USB ou WiFi) ----
#ifndef TELA_BLE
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
#endif

// ---- Ajustes e menu (segure o botão) ----
unsigned long mandeiAjustesEm = 0;

void aplicaAjustes() { tela.setDisplayRotation(aj.girar ? U8G2_R2 : U8G2_R0); }

void padroes() {
  for (const Grupo &g : GRUPOS)
    for (int i = 0; i < g.n; i++) *g.itens[i].v = g.itens[i].padrao;
  aplicaAjustes();
}

// "aj" do estado: o que o app guardou. Valor fora da lista fica como está.
void leAjustes(JsonObjectConst o) {
  // Logo depois do menu, os estados que chegaram durante ele ainda trazem os antigos.
  if (o.isNull() || (mandeiAjustesEm && millis() - mandeiAjustesEm < 3000)) return;
  for (const Grupo &g : GRUPOS)
    for (int i = 0; i < g.n; i++) {
      JsonVariantConst x = o[g.itens[i].chave];
      if (x.is<uint8_t>() && x.as<uint8_t>() < g.itens[i].n) *g.itens[i].v = x.as<uint8_t>();
    }
  aplicaAjustes();
}

// Mudou no menu do botão: o app guarda (e manda de volta nos próximos estados).
void mandaAjustes() {
  if (fase != COM_ESTADO) return;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = "ajustes";
  JsonObject v = doc["v"].to<JsonObject>();
  for (const Grupo &g : GRUPOS)
    for (int i = 0; i < g.n; i++) v[g.itens[i].chave] = *g.itens[i].v;
  manda(doc);
  mandeiAjustesEm = millis();
}

// As opções, para o app montar a página de personalizar (sem saber quais são).
void mandaMenu() {
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = "menu";
  JsonArray gs = doc["g"].to<JsonArray>();
  for (const Grupo &g : GRUPOS) {
    JsonObject jg = gs.add<JsonObject>();
    jg["n"] = g.nome;
    JsonArray is = jg["i"].to<JsonArray>();
    for (int i = 0; i < g.n; i++) {
      const Item &it = g.itens[i];
      JsonObject ji = is.add<JsonObject>();
      ji["k"] = it.chave;
      ji["n"] = it.nome;
      ji["p"] = it.padrao;
      JsonArray vs = ji["v"].to<JsonArray>();
      for (int j = 0; j < it.n; j++) vs.add(it.valores[j]);
    }
  }
  manda(doc);
}

// Uma tela de ajustes: cada linha mostra o valor; clique troca (dois valores) ou abre a lista.
// false se o menu fechou sozinho.
bool editaGrupo(const Grupo &g) {
  String op[10];  // grupos e listas têm no máximo 9 linhas
  for (int sel = 0;;) {
    for (int i = 0; i < g.n; i++) op[i] = String(g.itens[i].nome) + '\t' + g.itens[i].valores[*g.itens[i].v];
    op[g.n] = "Voltar";
    sel = escolher(g.nome, op, g.n + 1, sel, ESPERA_MENU);
    if (sel < 0) return false;
    if (sel == g.n) return true;
    Item &it = g.itens[sel];
    if (it.n == 2) {
      *it.v ^= 1;
    } else {
      String vals[10];
      for (int i = 0; i < it.n; i++) vals[i] = it.valores[i];
      int e = escolher(it.nome, vals, it.n, *it.v, ESPERA_MENU);
      if (e < 0) return false;
      *it.v = e;
    }
    aplicaAjustes();  // girar a tela já vale no menu
  }
}

void menu() {
  cliques = 0;
  const Ajustes antes = aj;
  String op[QTOS(GRUPOS) + 4];
  int n = 0;
  for (const Grupo &g : GRUPOS) op[n++] = g.nome;
  const int DISCOS = n;
  op[n++] = "Toca-discos";
#ifndef TELA_BLE
  op[n++] = "Conexão (USB/WiFi)";
#endif
  op[n++] = "Padrões de fábrica";
  op[n++] = "Sair";
  for (int sel = 0;;) {
    sel = escolher("Menu", op, n, sel, ESPERA_MENU);
    if (sel < 0 || sel == n - 1) break;
    if (sel < (int)QTOS(GRUPOS)) {
      if (!editaGrupo(GRUPOS[sel])) break;
    } else if (sel == DISCOS) {
      abreDiscos(true);
      break;
    } else if (sel == n - 2) {
      const String sn[] = {"Não", "Sim, tudo ao padrão"};
      int e = escolher("Padrões de fábrica?", sn, 2, 0, ESPERA_MENU);
      if (e < 0) break;
      if (e == 1) padroes();
    } else {
#ifndef TELA_BLE
      mandaAjustes();  // configurar de novo reinicia a tela
      perguntaReconfigurar();
#endif
    }
  }
  if (memcmp(&antes, &aj, sizeof aj)) mandaAjustes();
  relogioForcado = false;
  musicaEm = millis();  // volta para o player, não para o relógio
}

// ---- Bluetooth (ESP32) ----
#ifdef TELA_BLE
// O BKmasterplayer do celular conecta, escreve linhas de JSON (as mesmas da ponte USB)
// em PARA_TELA e recebe os comandos do knob por notificação em DA_TELA.
// shortcut: sem pareamento; com o celular longe, qualquer um perto pode conectar e
// escrever na tela (não tem como mexer no celular). Parear quando incomodar.
const char *UUID_SERVICO = "f11963f9-2711-46f1-a299-b37db28181e7";
const char *UUID_PARA_TELA = "ed34fc78-6c5d-405e-a812-ce3c999e41e5";
const char *UUID_DA_TELA = "53d448a0-173e-4aff-b788-619755f6cece";
NimBLECharacteristic *daTela;
StreamBufferHandle_t chegou;  // o que o celular escreveu, até o loop() ler
volatile bool bleLigado = false, bleCaiu = false;
volatile uint16_t bleMtu = 23;  // o celular pede 247

class AoConectar : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer *, NimBLEConnInfo &) override { bleLigado = true; }
  void onDisconnect(NimBLEServer *, NimBLEConnInfo &, int) override {
    bleLigado = false;
    bleCaiu = true;  // volta a anunciar sozinho
    bleMtu = 23;
  }
  void onMTUChange(uint16_t mtu, NimBLEConnInfo &) override { bleMtu = mtu; }
};

class AoEscrever : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *c, NimBLEConnInfo &) override {
    const NimBLEAttValue &v = c->getValue();
    xStreamBufferSend(chegou, v.data(), v.length(), 0);  // cheio: a linha quebra e é descartada
  }
};

void ligaBle() {
  chegou = xStreamBufferCreate(8192, 1);  // cabe um arquivo de personalização inteiro
  NimBLEDevice::init("Tela BK");
  NimBLEDevice::setMTU(247);
  NimBLEServer *servidor = NimBLEDevice::createServer();
  servidor->setCallbacks(new AoConectar());
  NimBLEService *servico = servidor->createService(UUID_SERVICO);
  servico->createCharacteristic(UUID_PARA_TELA, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR)
    ->setCallbacks(new AoEscrever());
  daTela = servico->createCharacteristic(UUID_DA_TELA, NIMBLE_PROPERTY::NOTIFY);
  NimBLEAdvertising *anuncio = NimBLEDevice::getAdvertising();
  anuncio->addServiceUUID(UUID_SERVICO);
  anuncio->setName("Tela BK");
  anuncio->start();
}

void mandaBle(const String &s) {
  if (!bleLigado) return;
  const size_t pedaco = bleMtu - 3;  // cabe numa notificação
  for (size_t i = 0; i < s.length(); i += pedaco)
    daTela->notify((const uint8_t *)s.c_str() + i, std::min(pedaco, s.length() - i));
}

// % da bateria da tela; -1 sem bateria (a leitura fica perto de 0 V).
int bateriaTela() {
  static float mv = 0;
  static unsigned long lidaEm = 0;
  if (!lidaEm || millis() - lidaEm > 1000) {
    lidaEm = millis();
    float agora = analogReadMilliVolts(PINO_BATERIA) * DIVISOR_BATERIA;
    mv = mv ? mv * 0.9f + agora * 0.1f : agora;  // média: o ADC do ESP32 oscila
  }
  return mv < 2500 ? -1 : porcentoLipo(mv);
}
#else
int bateriaTela() { return -1; }
#endif

// ---- Conversa com o player (igual pela USB e pelo WiFi) ----
void manda(JsonDocument &doc) {
#ifdef TELA_BLE
  String s;
  serializeJson(doc, s);
  mandaBle(s + '\n');
#else
  if (cfg.modo == MODO_USB) {
    serializeJson(doc, Serial);
    Serial.print('\n');
  } else {
    String s;
    serializeJson(doc, s);
    ws.sendTXT(s);
  }
#endif
}

void comando(const char *c) {
  if (fase != COM_ESTADO) return;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = c;
  manda(doc);
}

// O que 1, 2 ou 3 cliques fazem (menu > Cliques).
void acao(uint8_t a) {
  static float antesDoMudo = 0.5f;
  if (a == A_PAUSAR) comando("toggle");
  else if (a == A_PROXIMA) comando("next");
  else if (a == A_ANTERIOR) comando("previous");
  else if (a == A_RELOGIO) relogioForcado = !relogioForcado;
  else if (a == A_RAPIDO && fase == COM_ESTADO) {
    rapidoEm = millis();
    rapidoSel = 2;
  }
  else if (a == A_MUDO && fase == COM_ESTADO) {  // o volume vai pelo "vol" de sempre
    if (vol > 0) {
      antesDoMudo = vol;
      vol = 0;
    } else {
      vol = antesDoMudo;
    }
    volMexidoEm = millis();
    volMexido = true;
  }
}

long posAgora() {
  if (!tocando) return pos;
  long p = pos + (long)(millis() - posEm);
  return dur > 0 && p > dur ? dur : p;
}

void acertaHora(JsonDocument &doc) {
  if (!doc["hora"].is<uint32_t>()) return;
  horaBase = doc["hora"];
  horaEm = millis();
}

void aoEstado(JsonDocument &doc) {
  if (!doc["lyr"].is<const char *>()) {  // app sem o modo da tela
    aviso = "Atualize o\nBKmasterplayer";
    fase = DESCONECTADO;
    return;
  }
  acertaHora(doc);
  bool pl = doc["pl"];
  long nova = doc["pos"];
  // Só reacerta o relógio se ele desviou (pulo, pausa, outra música): assim uma
  // mensagem que saiu um pouco antes da troca de linha não desfaz a troca.
  bool adiantou = seekEm && millis() - seekEm < 1500;  // o app ainda não chegou lá
  if (!adiantou && (fase != COM_ESTADO || pl != tocando || labs(nova - posAgora()) > 300)) {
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
  batCelular = doc["bat"] | -1;
  if (!recadoEm || millis() - recadoEm > 1500) marca = doc["mk"] | 0;  // logo depois do clique, o estado pode ser de antes
  leAjustes(doc["aj"]);
  aviso = "";
  bool chegou = fase != COM_ESTADO;
  fase = COM_ESTADO;
  if (chegou) mandaMenu();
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
    if (cfg.modo != MODO_WIFI || fase >= LOGADO) aoEstado(doc);
  } else if (!strcmp(t, "link")) {  // da ponte USB, a cada 2 s
    acertaHora(doc);
    const char *e = doc["e"] | "";
    if (*e) {
      fase = DESCONECTADO;
      aviso = avisoDoErro(e);
    } else if (fase == DESCONECTADO) {
      aviso = "";
    }
#ifndef TELA_BLE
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
#endif
  } else if (!strcmp(t, "skin")) {  // arquivo de personalização ativo no app (null: nenhum)
    recebeSkin(doc["v"]);
  } else if (!strcmp(t, "vz")) {
    strlcpy(vz, doc["v"] | "", sizeof vz);
    vzEm = millis();
  } else if (!strcmp(t, "error")) {
    aviso = avisoDoErro(doc["e"] | "");
  }
}

// Uma mensagem JSON por linha (USB e Bluetooth).
void leLinha(String &linha, char c) {
  if (c != '\n') {
    if (linha.length() < 7168) linha += c;  // o arquivo de personalização tem até ~6 KB
    return;
  }
  JsonDocument doc;
  if (!deserializeJson(doc, linha)) {
    linhaUsbEm = millis();
    aoMensagem(doc);
  } else if (linha.length() > 1024) {
    fase = DESCONECTADO;  // chegou cortada (o arquivo da tela com o menu aberto): o "oi" pede de novo
  }
  linha = "";
}

#ifdef TELA_BLE
// Sem estado, pede de novo de tempos em tempos (o app responde com o atual).
void leBle() {
  static String linha;
  static unsigned long oiEm = 0;
  if (bleCaiu) {
    bleCaiu = false;
    fase = DESCONECTADO;
    aviso = "";
    linha = "";
  }
  uint8_t b[64];
  size_t n;
  while ((n = xStreamBufferReceive(chegou, b, sizeof b, 0)) > 0)
    for (size_t i = 0; i < n; i++) leLinha(linha, (char)b[i]);
  if (bleLigado && fase != COM_ESTADO && (!oiEm || millis() - oiEm > 3000)) {
    oiEm = millis();
    mandaBle("{\"t\":\"oi\"}\n");
  }
}
#else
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
  while (Serial.available()) leLinha(linha, Serial.read());
  if (fase != DESCONECTADO && millis() - linhaUsbEm > 6000) {  // a ponte parou
    fase = DESCONECTADO;
    aviso = "";
  }
  if (fase != COM_ESTADO && (!oiEm || millis() - oiEm > 3000)) {
    oiEm = millis();
    Serial.print("{\"t\":\"oi\"}\n");
  }
}
#endif

// Menu rápido: o clique faz o botão escolhido e fecha.
void executaRapido() {
  rapidoEm = 0;
  if (rapidoSel == 1) comando("previous");
  else if (rapidoSel == 2) comando("toggle");
  else if (rapidoSel == 3) comando("next");
  else marcaSmart(rapidoSel == 4);
}

// + ou - do aleatório smart na música tocando; de novo tira a marca (igual no app).
void marcaSmart(bool mais) {
  if (fase != COM_ESTADO) return;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = "marca";
  doc["more"] = mais;
  manda(doc);
  int m = mais ? 1 : -1;
  marca = marca == m ? 0 : m;  // o app faz igual; o próximo estado confirma
  recado = !marca ? "Marca tirada" : mais ? "Mais disso, sempre" : "Nunca mais esse tipo";
  recadoEm = millis();
}

// Toca-discos: o knob gira o disco do player (o app faz o som, com os ajustes do disco de
// vinil dele; parar de girar solta o disco). Ao abrir, o app começa a guardar o que toca.
void abreDiscos(bool on) {
  discos = on;
  discoTecs = 0;
  if (fase != COM_ESTADO) return;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = "disco";
  doc["on"] = on;
  manda(doc);
}

// Aqui o disco anda na hora (uma volta do knob, 20 tecs, é uma do disco: 1,8 s no padrão
// do app); a posição de verdade vem do app logo depois.
void arrasta(int tecs) {
  discoTecs += tecs;
  if (dur <= 0) return;
  pos = constrain(posAgora() + tecs * 90L, 0L, dur);
  posEm = seekEm = millis();
}

// Os tecs juntos a cada 50 ms, com o tempo medido aqui: é dele que sai a velocidade.
void mandaDisco() {
  static unsigned long mandouEm = 0;
  if (!discoTecs || millis() - mandouEm < 50) return;
  JsonDocument doc;
  doc["t"] = "cmd";
  doc["c"] = "disco";
  doc["d"] = discoTecs;
  doc["ms"] = min(millis() - mandouEm, 300UL);
  manda(doc);
  discoTecs = 0;
  mandouEm = millis();
}

void lerKnob() {
  int tecs = giros();
  if (tecs) {  // mexeu: sai do relógio
    musicaEm = millis();
    relogioForcado = false;
  }
  if (!tecs || fase != COM_ESTADO) return;
  if (discos) return arrasta(tecs);
  if (rapidoEm) {
    rapidoSel = constrain(rapidoSel + tecs, 0, 4);
    rapidoEm = millis();
    return;
  }
  vol = constrain(vol + tecs * PASSO_VOLUME[aj.passo], 0.0f, 1.0f);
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
// Baterias no canto direito, com a base da letra em [base]. Devolve a largura usada.
int desenhaBaterias(int base) { return aj.baterias ? bateriasEm(128, base, bateriaTela(), batCelular) : 0; }

// O que a tela mostra agora, para o skin.h (tela padrão e arquivo de personalização).
Estado estadoAgora() {
  Estado e;
  time_t agora = horaBase + (millis() - horaEm) / 1000;
  gmtime_r(&agora, &e.hora);  // gmtime: a hora já veio no fuso daqui
  e.ms = millis();
  e.tocando = tocando;
  e.titulo = titulo;
  e.artista = artista;
  // A própria tela troca de linha na hora (t2); o PC só manda o trecho seguinte.
  e.frase = t2 >= 0 && posAgora() >= t2 ? ly2 : ly;
  e.pos = posAgora();
  e.dur = dur;
  e.vol = vol;
  e.batTela = aj.baterias ? bateriaTela() : -1;
  e.batCel = aj.baterias ? batCelular : -1;
  e.lyr = lyr.c_str();
  e.mostraVolume = millis() - volMexidoEm < 1500;
  e.letra = aj.letra;
  e.msPorPx = MS_POR_PX[aj.rolagem];
  e.semLetra = aj.semLetra;
  e.vz = vzEm && millis() - vzEm < 500 ? vz : "";  // o app manda a cada 100 ms
  return e;
}

void desenhaAviso() {
  String a = aviso;
  if (!a.length()) {
#ifdef TELA_BLE
    a = bleLigado ? "Falando com o\ncelular..." : "Abra o BKmasterplayer\nno celular";
#else
    if (cfg.modo == MODO_USB)
      a = millis() - linhaUsbEm < 6000 && linhaUsbEm ? "Falando com o PC..." : "Esperando a ponte\nUSB no PC";
    else if (WiFi.status() != WL_CONNECTED)
      a = String("Conectando no WiFi\n") + cfg.ssid;
    else
      a = String("Procurando o player\n") + cfg.host;
#endif
  }
  escreveLinhas(a);
  tela.setFont(u8g2_font_4x6_tf);
#ifdef TELA_BLE
  centro("app: Config > Tela com knob", 63);
#else
  centro("segure o botão: menu", 63);
#endif
  desenhaBaterias(6);
}

// Relógio: depois do tempo do menu sem música (ou pelo clique de "Relógio"), se já sabe a
// hora e não há aviso que precise ser lido (chave errada, app velho…).
// "Abra o BKmasterplayer" não é um desses.
bool mostraRelogio() {
  unsigned long apos = RELOGIO_APOS[aj.relogioApos];
  if (!horaBase || (!relogioForcado && (!apos || millis() - musicaEm < apos))) return false;
  return fase == COM_ESTADO || !aviso.length() || aviso == avisoDoErro("player");
}

void desenhaRelogio() {
  Estado e = estadoAgora();
  if (skin["relogio"].is<JsonArrayConst>()) desenhaSkin(skin["relogio"], e);
  else relogio(aj.tema, e.hora, desenhaBaterias(62));
}

// Ícone [i] do menu rápido, centrado em (cx, cy).
void iconeRapido(int i, int cx, int cy) {
  if (i == 0 || i == 4) {  // - e +
    tela.drawBox(cx - 4, cy - 1, 9, 2);
    if (i == 4) tela.drawBox(cx - 1, cy - 4, 2, 9);
  } else if (i == 1) {  // anterior
    tela.drawBox(cx - 5, cy - 4, 2, 9);
    tela.drawTriangle(cx + 4, cy - 4, cx + 4, cy + 4, cx - 2, cy);
  } else if (i == 3) {  // próxima
    tela.drawTriangle(cx - 4, cy - 4, cx - 4, cy + 4, cx + 2, cy);
    tela.drawBox(cx + 3, cy - 4, 2, 9);
  } else if (tocando) {  // pausar
    tela.drawBox(cx - 4, cy - 4, 3, 9);
    tela.drawBox(cx + 1, cy - 4, 3, 9);
  } else {  // tocar
    tela.drawTriangle(cx - 3, cy - 5, cx - 3, cy + 5, cx + 4, cy);
  }
}

// Por cima da letra: os 5 botões e, embaixo, o que o clique faz. Marcada: com moldura.
void desenhaRapido() {
  tela.setDrawColor(0);
  tela.drawBox(0, 21, 128, 35);
  tela.setDrawColor(1);
  for (int i = 0; i < 5; i++) {
    int x = 5 + i * 24;
    if (i == rapidoSel) {
      tela.drawBox(x, 23, 22, 18);
      tela.setDrawColor(0);
    } else if ((i == 0 && marca < 0) || (i == 4 && marca > 0)) {
      tela.drawFrame(x, 23, 22, 18);
    }
    iconeRapido(i, x + 11, 32);
    tela.setDrawColor(1);
  }
  const char *nome[] = {marca < 0 ? "Tirar o -" : "Nunca mais esse tipo", "Anterior", tocando ? "Pausar" : "Tocar",
                        "Próxima", marca > 0 ? "Tirar o +" : "Mais disso, sempre"};
  tela.setFont(u8g2_font_6x10_tf);
  centro(nome[rapidoSel], 52);
}

void desenhaRecado() {
  tela.setDrawColor(0);
  tela.drawBox(0, 21, 128, 35);
  tela.setDrawColor(1);
  tela.setFont(u8g2_font_6x10_tf);
  centro(recado, 42);
}

// Toca-discos (de brincadeira): o disco gira com a música e com o knob.
void desenhaDiscos() {
  long p = posAgora();
  int a = (int)(p / 30 % 60);  // 33 rpm: uma volta a cada 1,8 s
  const int cx = 31, cy = 32;
  tela.drawDisc(cx, cy, 30);
  tela.setDrawColor(0);
  for (int r = 14; r <= 26; r += 4) tela.drawCircle(cx, cy, r);  // sulcos
  tela.drawDisc(cx, cy, 9);                                      // rótulo
  linhaSkin(cx + escala(11, sen60(a)), cy - escala(11, sen60(a + 15)), cx + escala(28, sen60(a)), cy - escala(28, sen60(a + 15)));
  tela.setDrawColor(1);
  tela.drawDisc(cx, cy, 1);  // o pino
  linhaSkin(cx + escala(4, sen60(a)), cy - escala(4, sen60(a + 15)), cx + escala(8, sen60(a)), cy - escala(8, sen60(a + 15)));

  const int x0 = 66, w = 62;
  if (fase != COM_ESTADO) {
    tela.setFont(u8g2_font_5x7_tf);
    tela.drawUTF8(x0, 34, "sem música");
  } else {
    tela.setFont(fonte(alfabeto(titulo), false));
    rolando(titulo, 8, w, x0);
    tela.setFont(u8g2_font_7x13B_tf);
    String t = tempoSkin(p);
    tela.drawUTF8(x0 + (w - tela.getUTF8Width(t.c_str())) / 2, 29, t.c_str());
    tela.setFont(u8g2_font_5x7_tf);
    t = "de " + tempoSkin(dur);
    tela.drawUTF8(x0 + (w - tela.getUTF8Width(t.c_str())) / 2, 38, t.c_str());
    tela.drawFrame(x0, 42, w, 5);
    if (dur > 0) tela.drawBox(x0, 42, (int)((long long)w * p / dur), 5);
  }
  tela.setFont(u8g2_font_4x6_tf);
  tela.drawUTF8(x0, 56, tocando ? "clique: pausa" : "clique: tocar");
  tela.drawUTF8(x0, 63, "segure: sair");
}

void desenha() {
  tela.clearBuffer();
  if (discos) {
    desenhaDiscos();
  } else if (mostraRelogio()) {
    desenhaRelogio();
  } else if (fase != COM_ESTADO) {
    desenhaAviso();
  } else if (titulo.isEmpty()) {
    escreveLinhas("Nada tocando");
  } else if (skin["player"].is<JsonArrayConst>()) {
    desenhaSkin(skin["player"], estadoAgora());
  } else {
    Estado e = estadoAgora();
    tela.setFont(fonte(alfabeto(titulo), true));
    rolando(titulo, 8);
    int baterias = desenhaBaterias(17);
    tela.setFont(fonte(alfabeto(artista), false));
    // Fonte de 10 px ou mais (japonês, coreano): desce 1 px para não comer o título.
    rolando(artista, tela.getMaxCharHeight() > 8 ? 18 : 17, baterias ? 128 - baterias - 4 : 128);
    tela.drawHLine(0, 20, 128);
    letraNaCaixa(e, 0, 21, 128, 36);
    // Barra de progresso + tempo.
    tela.setFont(u8g2_font_4x6_tf);
    String t = String(tocando ? "" : "|| ") +
               (aj.tempo ? "-" + tempoSkin(max(0L, dur - posAgora())) : tempoSkin(posAgora()) + "/" + tempoSkin(dur));
    int w = tela.getUTF8Width(t.c_str());
    int x0 = 0;
    if (aj.disco) {
      discoEm(3, 60, 3, tocando, millis());
      x0 = 9;
    }
    int largura = 128 - w - 3 - x0;
    tela.drawFrame(x0, 57, largura, 6);
    if (dur > 0) tela.drawBox(x0, 57, (int)((long long)largura * posAgora() / dur), 6);
    tela.drawUTF8(128 - w, 63, t.c_str());
  }
  if (!discos && fase == COM_ESTADO) {
    if (rapidoEm) desenhaRapido();
    else if (recadoEm && millis() - recadoEm < 1500) desenhaRecado();
  }
  if (aj.cores) {  // inverte tudo: fundo aceso
    tela.setDrawColor(2);
    tela.drawBox(0, 0, 128, 64);
    tela.setDrawColor(1);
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
  padroes();  // até o app mandar os dele

#ifdef TELA_BLE
  cfg.modo = MODO_BLE;
  ligaBle();
#else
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
#endif
}

void loop() {
#ifdef TELA_BLE
  leBle();
#else
  if (cfg.modo == MODO_USB) leUsb();
  else ws.loop();
#endif

  Botao b = botao();
  if (b == LONGO) {
    if (discos) abreDiscos(false);  // segurar sai do toca-discos
    else menu();
  } else if (b == CLIQUE) {
    if (discos) comando("toggle");  // a mão no disco
    else if (rapidoEm) executaRapido();
    else cliques++;
    cliqueEm = musicaEm = millis();
  }
  if (rapidoEm && (fase != COM_ESTADO || millis() - rapidoEm > ESPERA_RAPIDO)) rapidoEm = 0;
  if ((fase == COM_ESTADO && tocando) || discos) musicaEm = millis();
  if (cliques && millis() - cliqueEm > JANELA_CLIQUES) {
    acao(aj.clique[min(cliques, 3) - 1]);
    cliques = 0;
  }
  lerKnob();
  mandaVolume();
  // Barras do "Sem letra": o app manda o espectro por 1,5 s a cada pedido. Pedido, e não
  // sempre: com o menu aberto a tela não lê a USB, e o que sobra corta as linhas.
  if (aj.semLetra == 1 && tocando && lyr != "sync" && lyr != "wait" && millis() - vzPedidoEm > 1000) {
    vzPedidoEm = millis();
    comando("vz");
  }
  mandaDisco();

  static unsigned long desenhouEm = 0;
  if (millis() - desenhouEm >= 100) {  // ~10 quadros/s: a tela é lenta e cada quadro leva ~30 ms
    desenhouEm = millis();
    desenha();
  }
}
