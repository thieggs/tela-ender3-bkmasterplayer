// Desenha os temas do relógio (tela_knob/relogio.h) no PC com o U8g2 de verdade, a cada
// minuto do dia e com datas de texto largo: confere que nada encosta na borda (sairia
// cortado) nem pisa nas baterias. Com uma pasta, salva lá um .pbm de cada tema.
// Rode: testes/teste_relogio.sh [pasta]
#include <cmath>
#include <cstdint>
#include <cstdio>
extern "C" {
#include "u8g2.h"
}

// O pouco da tela do U8g2 (C++) que o relogio.h usa, sobre o U8g2 em C.
struct Tela {
  u8g2_t u;
  Tela() { u8g2_Setup_st7920_s_128x64_f(&u, &u8g2_cb_r0, u8x8_dummy_cb, u8x8_dummy_cb); }
  void setFont(const uint8_t *f) { u8g2_SetFont(&u, f); }
  int getStrWidth(const char *s) { return u8g2_GetStrWidth(&u, s); }
  int getUTF8Width(const char *s) { return u8g2_GetUTF8Width(&u, s); }
  void drawStr(int x, int y, const char *s) { u8g2_DrawStr(&u, x, y, s); }
  void drawUTF8(int x, int y, const char *s) { u8g2_DrawUTF8(&u, x, y, s); }
  void drawGlyph(int x, int y, uint16_t g) { u8g2_DrawGlyph(&u, x, y, g); }
  void drawBox(int x, int y, int w, int h) { u8g2_DrawBox(&u, x, y, w, h); }
  void drawHLine(int x, int y, int w) { u8g2_DrawHLine(&u, x, y, w); }
  void drawLine(int a, int b, int c, int d) { u8g2_DrawLine(&u, a, b, c, d); }
  void drawCircle(int x, int y, int r) { u8g2_DrawCircle(&u, x, y, r, U8G2_DRAW_ALL); }
  void drawDisc(int x, int y, int r) { u8g2_DrawDisc(&u, x, y, r, U8G2_DRAW_ALL); }
  void drawTriangle(int a, int b, int c, int d, int e, int f) { u8g2_DrawTriangle(&u, a, b, c, d, e, f); }
} tela;

#include "../tela_knob/relogio.h"

bool aceso(int x, int y) { return u8g2_GetBufferPtr(&tela.u)[y * 16 + x / 8] & (0x80 >> (x % 8)); }

int main(int argc, char **argv) {
  const int B = 42;  // baterias mais largas: "100" e "100"
  int falhas = 0;
  for (int tema = 0; tema < N_TEMAS; tema++) {
    int borda = 0, pisou = 0;
    for (int m = 0; m < 24 * 60; m++) {
      struct tm t = {};
      t.tm_hour = m / 60;
      t.tm_min = m % 60;
      t.tm_sec = m % 2 ? 59 : 0;  // dois pontos acesos e apagados, barra cheia e vazia
      t.tm_wday = m % 7;
      t.tm_mon = m % 12;
      t.tm_mday = 10 + m % 22;
      u8g2_ClearBuffer(&tela.u);
      relogio(tema, t, B);
      for (int y = 0; y < 64; y++)
        if (y < 46 || y > 50) borda += aceso(0, y) + aceso(127, y);  // 46-50: a barra dos segundos vai de ponta a ponta
      for (int y = 55; y < 64; y++)
        for (int x = 128 - B; x < 128; x++) pisou += aceso(x, y);
    }
    bool ok = !borda && !pisou;
    falhas += !ok;
    printf("%s %s: %d px na borda, %d px nas baterias\n", ok ? "ok  " : "ERRO", TEMAS[tema], borda, pisou);
    if (argc > 1) {  // 21:47:36, sábado, 13 de dezembro
      struct tm t = {};
      t.tm_hour = 21, t.tm_min = 47, t.tm_sec = 36, t.tm_wday = 6, t.tm_mday = 13, t.tm_mon = 11;
      u8g2_ClearBuffer(&tela.u);
      relogio(tema, t, 34);
      char nome[256];
      snprintf(nome, sizeof nome, "%s/relogio_%d.pbm", argv[1], tema);
      FILE *f = fopen(nome, "wb");
      fprintf(f, "P4\n128 64\n");
      fwrite(u8g2_GetBufferPtr(&tela.u), 1, 128 * 64 / 8, f);
      fclose(f);
    }
  }
  printf("%d erro(s)\n", falhas);
  return falhas != 0;
}
