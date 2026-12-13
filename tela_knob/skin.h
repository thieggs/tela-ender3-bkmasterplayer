// Arquivo de personalização (.bktela.json, README > Personalizar com arquivo): o relógio e a
// tela de música desenhados por uma lista de elementos que o app manda. Os editores (web em
// editor/render.js e o do app) desenham com as mesmas contas, todas inteiras, e os testes
// (testes/teste_skin.sh) conferem que os três saem iguais, pixel a pixel.
// Usa a [tela] do U8g2, o texto.h e o relogio.h, que o .ino (ou o teste) inclui antes.
#pragma once
#include <vector>

// O que a tela mostra agora (o .ino preenche; o teste no PC usa testes/amostra.json).
struct Estado {
  struct tm hora;
  unsigned long ms;  // millis(): gira o disco e rola o texto
  bool tocando;
  String titulo, artista, frase;  // frase: a linha da letra agora
  long pos, dur;                  // ms
  float vol;                      // 0..1
  int batTela, batCel;            // %, -1 = sem
  const char *lyr;                // "sync", "plain", "wait" ou "none"
  bool mostraVolume;              // girou o knob agora há pouco
  uint8_t letra;                  // ajuste "Letra": 0 automática, 1 grande, 2 pequena
  uint8_t msPorPx;                // ajuste "Rolagem"
  uint8_t semLetra;               // ajuste "Sem letra": 0 aviso, 1 barras, 2 golfinho
  const char *vz = "";            // espectro do som (16 dígitos hex, graves primeiro); "" = sem
};

// ---- Peças que a tela padrão também usa ----

// Baterias com a borda direita em [direita] e a base em [base]: a da tela (pilha) e a do
// celular. Devolve a largura usada (0 sem nenhuma).
int bateriasEm(int direita, int base, int tb, int tc) {
  tela.setFont(u8g2_font_4x6_tf);
  int x = direita;
  char s[12];
  if (tb >= 0) {
    snprintf(s, sizeof s, "%d", tb);
    x -= tela.getUTF8Width(s);
    tela.drawUTF8(x, base, s);
    x -= 10;
    tela.drawFrame(x, base - 5, 8, 5);
    tela.drawBox(x + 8, base - 4, 1, 3);
    tela.drawBox(x + 1, base - 4, (6 * tb + 50) / 100, 3);
  }
  if (tc >= 0) {
    snprintf(s, sizeof s, "%d", tc);
    if (x < direita) x -= 3;
    x -= tela.getUTF8Width(s);
    tela.drawUTF8(x, base, s);
    x -= 5;
    tela.drawFrame(x, base - 6, 4, 6);
    tela.drawPixel(x + 1, base - 2);
  }
  return direita - x;
}

// Disquinho que gira enquanto toca, devagar como um LP (a tela borra o que corre).
void discoEm(int cx, int cy, int r, bool gira, unsigned long ms) {
  static const int8_t risco[8][2] = {{0, -2}, {1, -1}, {2, 0}, {1, 1}, {0, 2}, {-1, 1}, {-2, 0}, {-1, -1}};
  const int8_t *d = risco[gira ? ms / 250 % 8 : 0];
  tela.drawDisc(cx, cy, r);
  tela.setDrawColor(0);
  tela.drawPixel(cx, cy);
  tela.drawLine(cx + d[0] * (r - 1) / 4, cy + d[1] * (r - 1) / 4, cx + d[0] * (r - 1) / 2, cy + d[1] * (r - 1) / 2);
  tela.setDrawColor(1);
}

// Golfinho de 16x12 subindo, no alto e descendo (XBM: bit 0 = pixel da esquerda).
const uint8_t GOLFINHO[3][24] = {
    {0x00, 0xc0, 0x00, 0x70, 0x30, 0x78, 0x60, 0x7f, 0xc0, 0x7f, 0xe0, 0x3f,
     0xf0, 0x1f, 0xf8, 0x17, 0xfc, 0x10, 0x7d, 0x00, 0x0e, 0x00, 0x05, 0x00},
    {0x00, 0x00, 0x00, 0x00, 0x80, 0x01, 0xc0, 0x01, 0xf1, 0x1f, 0xfb, 0x7f,
     0xfe, 0xff, 0xf3, 0x3f, 0x01, 0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00},
    {0x05, 0x00, 0x0e, 0x00, 0x7d, 0x0c, 0xf8, 0x0d, 0xf0, 0x1f, 0xe0, 0x3f,
     0xc0, 0x7f, 0x80, 0x7f, 0x00, 0x7d, 0x00, 0x79, 0x00, 0x70, 0x00, 0xc0}};

// Onda da água (0 a 2 px abaixo da superfície) na coluna [c].
int ondaEm(int c, long t) {
  int q = (int)((c + t / 50) % 12);
  return (q < 6 ? q : 12 - q) / 3;
}

// Um dígito hexadecimal do espectro (0 a 15; outra coisa vale 0).
int nivelHex(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0; }

// Música sem letra (ajuste "Sem letra"): barras de som ou um golfinho pulando nas ondas.
// As barras seguem o espectro que o app mede no som que toca ([e.vz]); sem ele (app antigo,
// música tocando em outro aparelho), e o golfinho sempre, andam com a posição da música e
// param na pausa. Só pontos e caixas: valem na cor do elemento, como o resto.
void semLetraEm(const Estado &e, int x, int y, int w, int h) {
  long t = e.pos;
  if (e.semLetra == 1) {
    int n = w / 6, x0 = x + (w - n * 6 + 2) / 2;
    long k = t / 120;
    bool real = strlen(e.vz) == 16;
    for (int i = 0; i < n; i++) {
      // Duas ondas triangulares de velocidades diferentes por barra: sobe e desce sem padrão.
      int a = (int)((k * (i * 7 % 5 + 2) + i * 11) % 32), b = (int)((k * (i * 3 % 4 + 1) + i * 5) % 22);
      a = a < 16 ? a : 31 - a;
      b = b < 11 ? b : 21 - b;
      int alto = !e.tocando ? 1 : real ? 1 + nivelHex(e.vz[i * 16 / n]) * (h - 2) / 15 : 1 + (a + b) * (h - 2) / 25;
      tela.drawBox(x0 + i * 6, y + h - alto, 4, alto);
    }
    return;
  }
  int agua = y + h - 4, vao = w - 16;
  if (vao < 1 || h < 16) return;
  // Pulos inteiros na largura: some embaixo d'água na volta, sem pular de lado.
  int pulos = vao / 48 ? vao / 48 : 1, L = vao / pulos;
  int s = (int)(t / 30 % (pulos * L)), p = s % L;
  int topo = agua - (h - 5) * 4 * p * (L - p) / (L * L);  // no alto, 1 px abaixo da caixa
  const uint8_t *g = GOLFINHO[p * 3 / L];
  for (int c = 0; c < w; c++) tela.drawPixel(x + c, agua + ondaEm(c, t));
  for (int j = 0; j < 12; j++)
    for (int i = 0; i < 16; i++)
      if ((g[j * 2 + i / 8] >> (i % 8) & 1) && topo + j < agua + ondaEm(s + i, t)) tela.drawPixel(x + s + i, topo + j);
}

// Quantas linhas da fonte atual cabem em [h] px, até [teto].
int linhasQueCabem(int h, int teto) {
  int alto = tela.getMaxCharHeight() + 1;
  int n = (h + alto / 2) / alto;
  return n < 1 ? 1 : n > teto ? teto : n;
}

// A letra (ou o volume, se girou o knob) centralizada na caixa: só a frase atual, inteira,
// na fonte grande; não coube, na pequena (ou sempre uma delas, pelo ajuste "Letra").
// Quebrada só quando muda: a tela redesenha 10 vezes por segundo.
void letraNaCaixa(const Estado &e, int x, int y, int w, int h) {
  tela.setFont(u8g2_font_6x10_tf);
  char s[24];
  if (e.mostraVolume) {
    snprintf(s, sizeof s, "Volume %d%%", (int)(e.vol * 100 + 0.5f));
    int bw = w - 8 < 100 ? w - 8 : 100;
    tela.drawUTF8(x + (w - tela.getUTF8Width(s)) / 2, y + 11, s);
    tela.drawFrame(x + (w - bw) / 2, y + 17, bw, 8);
    tela.drawBox(x + (w - bw) / 2, y + 17, (int)(e.vol * bw), 8);
    return;
  }
  if (strcmp(e.lyr, "sync")) {
    if (e.semLetra && strcmp(e.lyr, "wait")) {  // "none" e "plain": não há frase para mostrar
      semLetraEm(e, x, y, w, h);
      return;
    }
    const char *m = !strcmp(e.lyr, "plain") ? "letra sem sincronia" : !strcmp(e.lyr, "wait") ? "buscando letra..." : "sem letra";
    tela.drawUTF8(x + (w - tela.getUTF8Width(m)) / 2, y + (h - 2) / 2, m);
    return;
  }
  static String quebrada;
  static String linhas[4];
  static int n = 0, largura = 0, altura = 0;
  static const uint8_t *f = nullptr;
  static uint8_t modo = 0;
  const String texto = e.frase.length() ? e.frase : String("~ ~ ~");
  if (texto != quebrada || !f || modo != e.letra || largura != w || altura != h) {
    quebrada = texto;
    modo = e.letra;
    largura = w;
    altura = h;
    Alfabeto a = alfabeto(texto);
    const uint8_t *grande = fonte(a, true), *pequena = fonte(a, false);
    f = modo == 2 ? pequena : grande;
    tela.setFont(f);
    n = quebra(texto, linhas, 4, w);
    if (modo == 0 && n > linhasQueCabem(h, 3) && pequena != grande) {
      f = pequena;
      tela.setFont(f);
      n = quebra(texto, linhas, 4, w);
    }
    int teto = linhasQueCabem(h, f == grande ? 3 : 4);
    if (n > teto) n = teto;
  }
  tela.setFont(f);
  int alto = tela.getMaxCharHeight() + 1;
  int bloco = (n - 1) * alto + tela.getAscent() - tela.getDescent();
  int topo = y + (h - bloco) / 2 + tela.getAscent();
  for (int k = 0; k < n; k++)
    tela.drawUTF8(x + (w - tela.getUTF8Width(linhas[k].c_str())) / 2, topo + k * alto, linhas[k].c_str());
}

// ---- O arquivo ----

struct ImagemSkin {
  uint8_t w = 0, h = 0;
  std::vector<uint8_t> bits;  // XBM: linhas de (w + 7) / 8 bytes, bit 0 = pixel da esquerda
};
ImagemSkin imagensSkin[4];
JsonDocument skin;  // "relogio" e "player" do arquivo ativo (as imagens ficam acima); vazio = os da tela

struct FonteSkin {
  const char *nome;
  const uint8_t *f;
};
const FonteSkin FONTES_SKIN[] = {
  {"4x6", u8g2_font_4x6_tf},          {"5x7", u8g2_font_5x7_tf},
  {"6x10", u8g2_font_6x10_tf},        {"7x13b", u8g2_font_7x13B_tf},
  {"7seg", u8g2_font_7Segments_26x42_mn}, {"lisa18", u8g2_font_logisoso18_tn},
  {"lisa24", u8g2_font_logisoso24_tn}, {"lisa28", u8g2_font_logisoso28_tn},
  {"lisa32", u8g2_font_logisoso32_tn}, {"lisa42", u8g2_font_logisoso42_tn},
};

const uint8_t *fonteSkin(const char *nome) {
  for (const FonteSkin &f : FONTES_SKIN)
    if (nome && !strcmp(nome, f.nome)) return f.f;
  return u8g2_font_6x10_tf;
}

bool base64(const char *s, std::vector<uint8_t> &out) {
  out.clear();
  uint32_t acc = 0;
  int bits = 0;
  for (; *s && *s != '='; s++) {
    char c = *s;
    int v = c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
          : c == '+' ? 62 : c == '/' ? 63 : -1;
    if (v < 0) return false;
    acc = (acc << 6) | v;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out.push_back((acc >> bits) & 0xFF);
    }
  }
  return true;
}

// Chegou um arquivo (ou null: volta aos da tela). Imagem inválida fica vazia, no lugar dela.
void recebeSkin(JsonVariantConst v) {
  skin.clear();
  for (ImagemSkin &im : imagensSkin) im = ImagemSkin();
  if (!v.is<JsonObjectConst>()) return;
  int i = 0;
  for (JsonObjectConst o : v["img"].as<JsonArrayConst>()) {
    if (i == 4) break;
    ImagemSkin &im = imagensSkin[i++];
    int w = o["w"] | 0, h = o["h"] | 0;
    if (w < 1 || w > 128 || h < 1 || h > 64 || !base64(o["b"] | "", im.bits) || (int)im.bits.size() != (w + 7) / 8 * h) {
      im = ImagemSkin();
      continue;
    }
    im.w = w;
    im.h = h;
  }
  if (v["relogio"].is<JsonArrayConst>()) skin["relogio"] = v["relogio"];
  if (v["player"].is<JsonArrayConst>()) skin["player"] = v["player"];
}

// sen(i * 6°) * 1000, i = 0..15; o resto da volta sai daqui (inteiro: os editores dão igual).
const int16_t SEN_QUARTO[] = {0, 105, 208, 309, 407, 500, 588, 669, 743, 809, 866, 914, 951, 978, 995, 1000};
int sen60(int i) {
  i = ((i % 60) + 60) % 60;
  return i <= 15 ? SEN_QUARTO[i] : i <= 30 ? SEN_QUARTO[30 - i] : i <= 45 ? -SEN_QUARTO[i - 30] : -SEN_QUARTO[60 - i];
}
// l * v / 1000, arredondado para longe do zero.
int escala(int l, int v) { return (l * v + (v >= 0 ? 500 : -500)) / 1000; }

// Linha com ponta negativa: o U8g2 dá a volta nos números; não desenha.
void linhaSkin(int x1, int y1, int x2, int y2) {
  if (x1 >= 0 && y1 >= 0 && x2 >= 0 && y2 >= 0) tela.drawLine(x1, y1, x2, y2);
}

// Ponteiro na posição [p] de 60 (0 = 12 h), com [l] px e [grosso] linhas lado a lado.
void ponteiroSkin(int cx, int cy, int p, int l, int grosso) {
  int s = sen60(p), c = sen60(p + 15);
  int px = cx + escala(l, s), py = cy - escala(l, c);
  int ux = escala(1, c), uy = escala(1, s);  // de lado
  for (int k = 0; k < grosso; k++) {
    int o = k - grosso / 2;
    linhaSkin(cx + o * ux, cy + o * uy, px + o * ux, py + o * uy);
  }
}

String tempoSkin(long ms) {
  long s = ms / 1000;
  char b[12];
  snprintf(b, sizeof b, "%ld:%02ld", s / 60, s % 60);
  return b;
}

// [t] com os marcadores trocados: {HH} {H} {MM} {SS} {dd} {d} {mm} {aaaa} {dia} {DIA} {mes}
// {titulo} {artista} {pos} {dur} {rest} {vol} {bat} {cel}. Desconhecido fica como está.
String textoSkin(const char *t, const Estado &e) {
  String out;
  char b[12];
  while (*t) {
    const char *fim = *t == '{' ? strchr(t, '}') : nullptr;
    if (!fim || fim - t > 9) {
      out += *t++;
      continue;
    }
    char k[10];
    memcpy(k, t + 1, fim - t - 1);
    k[fim - t - 1] = 0;
    const struct tm &h = e.hora;
    b[0] = 0;
    if (!strcmp(k, "HH")) snprintf(b, sizeof b, "%02d", h.tm_hour);
    else if (!strcmp(k, "H")) snprintf(b, sizeof b, "%d", h.tm_hour);
    else if (!strcmp(k, "MM")) snprintf(b, sizeof b, "%02d", h.tm_min);
    else if (!strcmp(k, "SS")) snprintf(b, sizeof b, "%02d", h.tm_sec);
    else if (!strcmp(k, "dd")) snprintf(b, sizeof b, "%02d", h.tm_mday);
    else if (!strcmp(k, "d")) snprintf(b, sizeof b, "%d", h.tm_mday);
    else if (!strcmp(k, "mm")) snprintf(b, sizeof b, "%02d", h.tm_mon + 1);
    else if (!strcmp(k, "aaaa")) snprintf(b, sizeof b, "%d", h.tm_year + 1900);
    else if (!strcmp(k, "dia")) out += DIAS[h.tm_wday % 7];
    else if (!strcmp(k, "DIA")) out += DIAS_LONGOS[h.tm_wday % 7];
    else if (!strcmp(k, "mes")) out += MESES[h.tm_mon % 12];
    else if (!strcmp(k, "titulo")) out += e.titulo;
    else if (!strcmp(k, "artista")) out += e.artista;
    else if (!strcmp(k, "pos")) out += tempoSkin(e.pos);
    else if (!strcmp(k, "dur")) out += tempoSkin(e.dur);
    else if (!strcmp(k, "rest")) out += "-" + tempoSkin(e.dur > e.pos ? e.dur - e.pos : 0);
    else if (!strcmp(k, "vol")) snprintf(b, sizeof b, "%d", (int)(e.vol * 100 + 0.5f));
    else if (!strcmp(k, "bat")) { if (e.batTela >= 0) snprintf(b, sizeof b, "%d", e.batTela); }
    else if (!strcmp(k, "cel")) { if (e.batCel >= 0) snprintf(b, sizeof b, "%d", e.batCel); }
    else {
      out += *t++;  // não é marcador: segue a partir do "{"
      continue;
    }
    out += b;
    t = fim + 1;
  }
  return out;
}

int numero(JsonObjectConst o, const char *k, int padrao) { return o[k].is<int>() ? o[k].as<int>() : padrao; }
bool eh(JsonObjectConst o, const char *k, const char *v) { return !strcmp(o[k] | "", v); }

// Texto com marcadores. Com "w": alinha dentro dessa largura e, se não couber, rola nela.
// Sem "w": "al" diz se [x] é a esquerda, o centro ou a direita do texto.
void textoEm(JsonObjectConst o, const Estado &e) {
  String s = textoSkin(o["t"] | "", e);
  Alfabeto a = alfabeto(s);
  tela.setFont(a == LATINO ? fonteSkin(o["f"]) : fonte(a, true));  // a do arquivo não tem essas letras
  int x = numero(o, "x", 0), y = numero(o, "y", 10), w = numero(o, "w", 0);
  int larg = tela.getUTF8Width(s.c_str());
  int ajuste = eh(o, "al", "c") ? 1 : eh(o, "al", "d") ? 2 : 0;
  if (w > 0 && larg > w) {
    int ciclo = larg + 30;
    int d = (int)((e.ms / e.msPorPx) % ciclo);
    tela.setClipWindow(x < 0 ? 0 : x, 0, x + w, 64);
    tela.drawUTF8(x - d, y, s.c_str());
    tela.drawUTF8(x - d + ciclo, y, s.c_str());
    tela.setMaxClipWindow();
    return;
  }
  if (w > 0) x += ajuste == 1 ? (w - larg) / 2 : ajuste == 2 ? w - larg : 0;
  else x -= ajuste == 1 ? larg / 2 : ajuste == 2 ? larg : 0;
  tela.drawUTF8(x, y, s.c_str());
}

// Formas não vão para trás do 0 (o U8g2 daria a volta); círculos ficam inteiros do lado de cá.
int positivo(int v) { return v < 0 ? 0 : v; }

void elementoSkin(JsonObjectConst o, const Estado &e) {
  const char *se = o["se"] | "";
  if ((!strcmp(se, "tocando") && !e.tocando) || (!strcmp(se, "pausado") && e.tocando) ||
      (!strcmp(se, "par") && e.hora.tm_sec % 2) || (!strcmp(se, "impar") && !(e.hora.tm_sec % 2)))
    return;
  int cor = numero(o, "cor", 1);
  tela.setDrawColor(cor < 0 || cor > 2 ? 1 : cor);
  int x = positivo(numero(o, "x", 0)), y = positivo(numero(o, "y", 0));
  int w = positivo(numero(o, "w", 0)), h = positivo(numero(o, "h", 0));
  int r = numero(o, "r", 3);
  r = r < 1 ? 1 : r > 64 ? 64 : r;
  const char *tipo = o["e"] | "";
  if (!strcmp(tipo, "texto")) {
    textoEm(o, e);
  } else if (!strcmp(tipo, "letra")) {
    letraNaCaixa(e, x, y, w ? w : 128, h ? h : 36);
  } else if (!strcmp(tipo, "barra")) {
    int cheio = eh(o, "de", "seg")   ? (e.hora.tm_sec + 1) * w / 60
              : eh(o, "de", "vol")   ? (int)(e.vol * w)
              : e.dur > 0            ? (int)((long long)w * (e.pos < e.dur ? e.pos : e.dur) / e.dur)
                                     : 0;
    if (numero(o, "borda", 1)) tela.drawFrame(x, y, w, h);
    tela.drawBox(x, y, cheio, h);
  } else if (!strcmp(tipo, "disco")) {
    discoEm(x < r ? r : x, y < r ? r : y, r, e.tocando, e.ms);
  } else if (!strcmp(tipo, "baterias")) {
    bateriasEm(numero(o, "x", 128), y, e.batTela, e.batCel);
  } else if (!strcmp(tipo, "ponteiros") || !strcmp(tipo, "marcas")) {
    if (r < 4) r = 4;
    int cx = x < r ? r : x, cy = y < r ? r : y;
    if (!strcmp(tipo, "marcas")) {
      for (int p = 0; p < 60; p += 5) {
        int de = p % 15 ? r - 3 : r - 6, s = sen60(p), c = sen60(p + 15);
        linhaSkin(cx + escala(de, s), cy - escala(de, c), cx + escala(r - 1, s), cy - escala(r - 1, c));
      }
    } else {
      const struct tm &t = e.hora;
      ponteiroSkin(cx, cy, (t.tm_hour % 12) * 5 + t.tm_min / 12, r / 2, 3);
      ponteiroSkin(cx, cy, t.tm_min, r * 3 / 4, 2);
      ponteiroSkin(cx, cy, t.tm_sec, r - 2, 1);
    }
  } else if (!strcmp(tipo, "linha")) {
    linhaSkin(x, y, positivo(numero(o, "x2", 0)), positivo(numero(o, "y2", 0)));
  } else if (!strcmp(tipo, "caixa")) {
    if (numero(o, "cheia", 0)) tela.drawBox(x, y, w, h);
    else tela.drawFrame(x, y, w, h);
  } else if (!strcmp(tipo, "circulo")) {
    if (numero(o, "cheio", 0)) tela.drawDisc(x < r ? r : x, y < r ? r : y, r);
    else tela.drawCircle(x < r ? r : x, y < r ? r : y, r);
  } else if (!strcmp(tipo, "imagem")) {
    int i = numero(o, "i", 0);
    if (i >= 0 && i < 4 && imagensSkin[i].w) tela.drawXBM(x, y, imagensSkin[i].w, imagensSkin[i].h, imagensSkin[i].bits.data());
  }
  tela.setDrawColor(1);
}

// Desenha uma tela do arquivo ("relogio" ou "player"). Fonte e imagem transparentes: só o
// que é aceso conta, para dar para pôr texto em cima de imagem (e o cor 2, que inverte).
void desenhaSkin(JsonArrayConst elementos, const Estado &e) {
  tela.setFontMode(1);
  tela.setBitmapMode(1);
  for (JsonObjectConst o : elementos) elementoSkin(o, e);
  tela.setDrawColor(1);
  tela.setFontMode(0);
  tela.setBitmapMode(0);
  tela.setMaxClipWindow();
}
