// Confere o arquivo de personalização (tela_knob/skin.h) no PC, com o U8g2 e o ArduinoJson de
// verdade: marcadores, base64, a tabela do seno e cada exemplo de exemplos/ desenhado com cada
// estado de testes/amostra.json. Os quadros ficam em testes/quadros/: o editor web
// (testes/teste_editor.mjs) e o do app comparam os deles com estes, pixel a pixel.
// Rode: testes/teste_skin.sh             (compara com os quadros guardados)
//       testes/teste_skin.sh --gravar    (o skin.h mudou de propósito: grava de novo)
//       testes/teste_skin.sh --fontes editor/fontes.json   (os pixels das fontes, para os editores)
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <ArduinoJson.h>
extern "C" {
#include "u8g2.h"
}

// O pouco da String do Arduino que o texto.h e o skin.h usam.
struct String {
  std::string s;
  String() {}
  String(const char *c) : s(c ? c : "") {}
  String(const std::string &x) : s(x) {}
  unsigned length() const { return s.size(); }
  char operator[](unsigned i) const { return s[i]; }
  String substring(unsigned a) const { return a < s.size() ? s.substr(a) : ""; }
  String substring(unsigned a, unsigned b) const { return a < s.size() ? s.substr(a, b - a) : ""; }
  int indexOf(char c, unsigned de = 0) const {
    auto p = s.find(c, de);
    return p == std::string::npos ? -1 : (int)p;
  }
  const char *c_str() const { return s.c_str(); }
  String &operator+=(const String &o) { s += o.s; return *this; }
  String &operator+=(const char *o) { s += o; return *this; }
  String &operator+=(char c) { s += c; return *this; }
  bool operator==(const String &o) const { return s == o.s; }
  bool operator!=(const String &o) const { return s != o.s; }
};
String operator+(const String &a, const String &b) { return a.s + b.s; }
String operator+(const String &a, const char *b) { return a.s + b; }
String operator+(const char *a, const String &b) { return a + b.s; }

// A tela do U8g2 (C++) sobre o U8g2 em C, com o buffer de verdade da ST7920.
struct Tela {
  u8g2_t u;
  Tela() { u8g2_Setup_st7920_s_128x64_f(&u, &u8g2_cb_r0, u8x8_dummy_cb, u8x8_dummy_cb); }
  void setFont(const uint8_t *f) { u8g2_SetFont(&u, f); }
  void setDrawColor(int c) { u8g2_SetDrawColor(&u, c); }
  void setFontMode(int m) { u8g2_SetFontMode(&u, m); }
  void setBitmapMode(int m) { u8g2_SetBitmapMode(&u, m); }
  void setClipWindow(int a, int b, int c, int d) { u8g2_SetClipWindow(&u, a, b, c, d); }
  void setMaxClipWindow() { u8g2_SetMaxClipWindow(&u); }
  int getStrWidth(const char *s) { return u8g2_GetStrWidth(&u, s); }
  int getUTF8Width(const char *s) { return u8g2_GetUTF8Width(&u, s); }
  int getMaxCharHeight() { return u8g2_GetMaxCharHeight(&u); }
  int getAscent() { return u8g2_GetAscent(&u); }
  int getDescent() { return u8g2_GetDescent(&u); }
  void drawStr(int x, int y, const char *s) { u8g2_DrawStr(&u, x, y, s); }
  void drawUTF8(int x, int y, const char *s) { u8g2_DrawUTF8(&u, x, y, s); }
  void drawGlyph(int x, int y, uint16_t g) { u8g2_DrawGlyph(&u, x, y, g); }
  void drawPixel(int x, int y) { u8g2_DrawPixel(&u, x, y); }
  void drawBox(int x, int y, int w, int h) { u8g2_DrawBox(&u, x, y, w, h); }
  void drawFrame(int x, int y, int w, int h) { u8g2_DrawFrame(&u, x, y, w, h); }
  void drawHLine(int x, int y, int w) { u8g2_DrawHLine(&u, x, y, w); }
  void drawLine(int a, int b, int c, int d) { u8g2_DrawLine(&u, a, b, c, d); }
  void drawCircle(int x, int y, int r) { u8g2_DrawCircle(&u, x, y, r, U8G2_DRAW_ALL); }
  void drawDisc(int x, int y, int r) { u8g2_DrawDisc(&u, x, y, r, U8G2_DRAW_ALL); }
  void drawTriangle(int a, int b, int c, int d, int e, int f) { u8g2_DrawTriangle(&u, a, b, c, d, e, f); }
  void drawXBM(int x, int y, int w, int h, const uint8_t *b) { u8g2_DrawXBM(&u, x, y, w, h, b); }
} tela;

#include "../tela_knob/relogio.h"
#include "../tela_knob/texto.h"
#include "../tela_knob/skin.h"

namespace fs = std::filesystem;
int falhas = 0;
void confere(bool ok, const std::string &o_que) {
  if (!ok) falhas++;
  printf("%s %s\n", ok ? "ok  " : "ERRO", o_que.c_str());
}

std::string le(const fs::path &p) {
  std::ifstream f(p);
  std::stringstream s;
  s << f.rdbuf();
  return s.str();
}

Estado estadoDe(JsonObjectConst a) {
  Estado e;
  JsonArrayConst h = a["hora"];
  e.hora = {};
  e.hora.tm_year = h[0].as<int>() - 1900;
  e.hora.tm_mon = h[1].as<int>() - 1;
  e.hora.tm_mday = h[2];
  e.hora.tm_hour = h[3];
  e.hora.tm_min = h[4];
  e.hora.tm_sec = h[5];
  e.hora.tm_wday = h[6];
  e.ms = a["ms"];
  e.tocando = a["tocando"];
  e.titulo = String(a["titulo"] | "");
  e.artista = String(a["artista"] | "");
  e.frase = String(a["frase"] | "");
  e.pos = a["pos"];
  e.dur = a["dur"];
  e.vol = a["vol"];
  e.batTela = a["batTela"];
  e.batCel = a["batCel"];
  e.lyr = a["lyr"];
  e.mostraVolume = a["mostraVolume"];
  e.letra = a["letra"];
  e.msPorPx = a["msPorPx"];
  e.semLetra = a["semLetra"];
  e.vz = a["vz"] | "";
  return e;
}

std::string hexDoQuadro() {
  const uint8_t *b = u8g2_GetBufferPtr(&tela.u);
  std::string h;
  char d[3];
  for (int i = 0; i < 1024; i++) {
    snprintf(d, sizeof d, "%02x", b[i]);
    h += d;
  }
  return h;
}

// Os pixels de cada letra (32 a 255) de cada fonte do arquivo, para os editores desenharem
// igual: avanço, largura e deslocamento do U8g2 (contam na largura do texto) e os pontos acesos.
void gravaFontes(const char *saida) {
  std::string j = "{";
  for (const FonteSkin &f : FONTES_SKIN) {
    u8g2_SetFont(&tela.u, f.f);
    u8g2_SetFontMode(&tela.u, 1);
    char cab[128];
    snprintf(cab, sizeof cab, "%s\"%s\":{\"asc\":%d,\"desc\":%d,\"alto\":%d,\"g\":{", j.size() > 1 ? "," : "", f.nome,
             u8g2_GetAscent(&tela.u), u8g2_GetDescent(&tela.u), u8g2_GetMaxCharHeight(&tela.u));
    j += cab;
    bool primeira = true;
    for (int cp = 32; cp < 256; cp++) {
      if (!u8g2_IsGlyph(&tela.u, cp)) continue;
      int dx = u8g2_GetGlyphWidth(&tela.u, cp);
      int gw = tela.u.font_decode.glyph_width, gx = tela.u.glyph_x_offset;
      u8g2_ClearBuffer(&tela.u);
      u8g2_DrawGlyph(&tela.u, 40, 50, cp);
      int x0 = 128, y0 = 64, x1 = -1, y1 = -1;
      const uint8_t *b = u8g2_GetBufferPtr(&tela.u);
      auto aceso = [&](int x, int y) { return (b[y * 16 + x / 8] >> (7 - x % 8)) & 1; };
      for (int y = 0; y < 64; y++)
        for (int x = 0; x < 128; x++)
          if (aceso(x, y)) {
            x0 = std::min(x0, x), y0 = std::min(y0, y), x1 = std::max(x1, x), y1 = std::max(y1, y);
          }
      char g[96];
      snprintf(g, sizeof g, "%s\"%d\":[%d,%d,%d", primeira ? "" : ",", cp, dx, gw, gx);
      j += g;
      primeira = false;
      if (x1 >= 0) {  // linhas de cima para baixo, cada uma em hex de 4 em 4 pontos
        snprintf(g, sizeof g, ",%d,%d,%d,%d,\"", x0 - 40, y0 - 50, x1 - x0 + 1, y1 - y0 + 1);
        j += g;
        for (int y = y0; y <= y1; y++)
          for (int x = x0; x <= x1; x += 4) {
            int n = 0;
            for (int k = 0; k < 4; k++) n = n << 1 | (x + k <= x1 ? aceso(x + k, y) : 0);
            j += "0123456789abcdef"[n];
          }
        j += "\"";
      }
      j += "]";
    }
    j += "}}";
  }
  j += "}\n";
  std::ofstream(saida) << j;
  printf("fontes gravadas em %s (%zu bytes)\n", saida, j.size());
}

int main(int argc, char **argv) {
  fs::path raiz = argc > 1 ? argv[1] : ".";
  bool gravar = argc > 2 && !strcmp(argv[2], "--gravar");
  if (argc > 3 && !strcmp(argv[2], "--fontes")) {
    gravaFontes(argv[3]);
    return 0;
  }

  std::vector<uint8_t> b;
  confere(base64("AQID/w==", b) && b == std::vector<uint8_t>{1, 2, 3, 255}, "base64");
  confere(!base64("AQ*D", b), "base64 recusa letra estranha");
  confere(sen60(0) == 0 && sen60(15) == 1000 && sen60(30) == 0 && sen60(45) == -1000 && sen60(50) == -866, "seno");

  JsonDocument amostra;
  deserializeJson(amostra, le(raiz / "testes/amostra.json"));
  Estado e0 = estadoDe(amostra[0]);
  String t = textoSkin("{HH}:{MM}:{SS} {H} {dia} {DIA} {d} de {mes} {dd}/{mm}/{aaaa} {pos} {dur} {rest} {vol} {bat} {cel} {x} {artista} {", e0);
  confere(t == String("21:47:36 21 sáb sábado 12 de dez 12/12/2026 1:23 5:55 -4:32 80 80 55 {x} Queen {"),
          "marcadores: " + t.s);

  int quadros = 0;
  std::vector<fs::path> arquivos;
  for (auto &a : fs::directory_iterator(raiz / "exemplos")) arquivos.push_back(a.path());
  std::sort(arquivos.begin(), arquivos.end());
  arquivos.push_back(raiz / "testes/casos.bktela.json");  // os casos difíceis, só para teste
  for (const fs::path &p : arquivos) {
    JsonDocument doc;
    confere(!deserializeJson(doc, le(p)) && doc["bk"] == 1, p.filename().string() + ": lê");
    recebeSkin(doc.as<JsonVariantConst>());
    int imgs = 0;
    for (auto &im : imagensSkin) imgs += im.w > 0;
    confere(imgs == (int)doc["img"].size(), p.filename().string() + ": imagens");
    std::string nome = p.filename().string();
    nome = nome.substr(0, nome.find('.'));
    for (const char *qual : {"relogio", "player"}) {
      if (!skin[qual].is<JsonArrayConst>()) continue;
      for (size_t i = 0; i < amostra.size(); i++) {
        u8g2_ClearBuffer(&tela.u);
        desenhaSkin(skin[qual], estadoDe(amostra[i]));
        std::string h = hexDoQuadro();
        fs::path q = raiz / "testes/quadros" / (nome + "." + qual + "." + std::to_string(i) + ".hex");
        if (gravar) std::ofstream(q) << h << "\n";
        else confere(le(q) == h + "\n", q.filename().string());
        quadros++;
      }
    }
  }
  confere(quadros > 0, std::to_string(quadros) + " quadros " + (gravar ? "gravados" : "conferidos"));
  recebeSkin(JsonVariantConst());
  confere(!skin["relogio"].is<JsonArrayConst>(), "null volta para os da tela");
  printf("%d erro(s)\n", falhas);
  return falhas != 0;
}
