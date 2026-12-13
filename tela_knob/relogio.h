// Temas do relógio (128x64), escolhidos no menu (Tela e relógio > Relógio).
// Fora do .ino para desenhar no PC: testes/teste_relogio.sh confere e salva uma imagem de cada.
// Usa a [tela] do U8g2. [b] = largura das baterias, já desenhadas no canto de baixo à direita (base 62).
#include <math.h>
#include <time.h>

const char *const TEMAS[] = {"Digital", "Moderno", "Analógico", "Segundos"};
const int N_TEMAS = 4;
const char *const DIAS[] = {"dom", "seg", "ter", "qua", "qui", "sex", "sáb"};
const char *const DIAS_LONGOS[] = {"domingo", "segunda", "terça", "quarta", "quinta", "sexta", "sábado"};
const char *const MESES[] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};

// "sáb, 13 de dez" no meio do espaço à esquerda das baterias.
void relogioData(const struct tm &t, int b) {
  char d[20];
  snprintf(d, sizeof d, "%s, %d de %s", DIAS[t.tm_wday], t.tm_mday, MESES[t.tm_mon]);
  tela.setFont(u8g2_font_6x10_tf);
  tela.drawUTF8((128 - b - tela.getUTF8Width(d)) / 2, 62, d);
}

// Dígitos de 7 segmentos (26 px cada; a fonte avança 32, larga demais para "88:88"),
// dois pontos piscando e uma linha que enche a cada minuto.
void temaDigital(const struct tm &t, const char *hhmm) {
  tela.setFont(u8g2_font_7Segments_26x42_mn);
  const int x[] = {1, 29, 73, 101};
  for (int i = 0; i < 4; i++) tela.drawGlyph(x[i], 43, hhmm[i]);
  if (t.tm_sec % 2 == 0) {
    tela.drawBox(61, 13, 5, 5);
    tela.drawBox(61, 26, 5, 5);
  }
  tela.drawHLine(0, 47, (t.tm_sec + 1) * 128 / 60);
}

// Números lisos e grandes (logisoso: todo dígito tem 27 px, então não dançam).
void temaModerno(const struct tm &t, const char *hhmm) {
  tela.setFont(u8g2_font_logisoso42_tn);
  const int x[] = {2, 29, 71, 98};
  for (int i = 0; i < 4; i++) tela.drawGlyph(x[i], 43, hhmm[i]);
  if (t.tm_sec % 2 == 0) tela.drawGlyph(56, 43, ':');
  tela.drawBox(0, 48, (t.tm_sec + 1) * 128 / 60, 2);
}

// Hora com os segundos, tudo do mesmo tamanho (8 casas de 18/9 px = 126 px).
void temaSegundos(const struct tm &t) {
  char s[12];
  snprintf(s, sizeof s, "%02d:%02d:%02d", t.tm_hour, t.tm_min, t.tm_sec);
  tela.setFont(u8g2_font_logisoso28_tn);
  tela.drawStr(1, 38, s);
}

// Ponteiro do centro até [r], no ângulo [a] (radianos, 0 = 12 h). [meia] > 0: triângulo
// com base de 2 * meia px; 0: uma linha.
void ponteiro(int cx, int cy, float a, int r, int meia) {
  float s = sinf(a), c = cosf(a);
  int px = cx + (int)lroundf(r * s), py = cy - (int)lroundf(r * c);
  if (!meia) {
    tela.drawLine(cx, cy, px, py);
    return;
  }
  int dx = (int)lroundf(meia * c), dy = (int)lroundf(meia * s);
  tela.drawTriangle(cx - dx, cy - dy, cx + dx, cy + dy, px, py);
}

// Mostrador com ponteiros à esquerda; hora, dia e data à direita.
void temaAnalogico(const struct tm &t, const char *hhmm) {
  const int cx = 32, cy = 32, r = 31;
  tela.drawCircle(cx, cy, r);
  for (int h = 0; h < 12; h++) {  // marcas: maiores no 12, 3, 6 e 9
    float a = h * (float)M_PI / 6, s = sinf(a), c = cosf(a);
    int de = h % 3 ? r - 4 : r - 7;
    tela.drawLine(cx + (int)lroundf(de * s), cy - (int)lroundf(de * c),
                  cx + (int)lroundf((r - 2) * s), cy - (int)lroundf((r - 2) * c));
  }
  ponteiro(cx, cy, ((t.tm_hour % 12) + t.tm_min / 60.0f) * (float)M_PI / 6, 15, 2);
  ponteiro(cx, cy, (t.tm_min + t.tm_sec / 60.0f) * (float)M_PI / 30, 23, 1);
  ponteiro(cx, cy, t.tm_sec * (float)M_PI / 30, 26, 0);
  tela.drawDisc(cx, cy, 2);

  char s[8];
  snprintf(s, sizeof s, "%.2s:%.2s", hhmm, hhmm + 2);
  tela.setFont(u8g2_font_logisoso18_tn);
  tela.drawStr(97 - tela.getStrWidth(s) / 2, 21, s);
  char d[12];
  snprintf(d, sizeof d, "%d de %s", t.tm_mday, MESES[t.tm_mon]);
  tela.setFont(u8g2_font_6x10_tf);
  tela.drawUTF8(97 - tela.getUTF8Width(DIAS_LONGOS[t.tm_wday]) / 2, 35, DIAS_LONGOS[t.tm_wday]);
  tela.drawUTF8(97 - tela.getUTF8Width(d) / 2, 47, d);
}

void relogio(int tema, const struct tm &t, int b) {
  char hhmm[8];
  snprintf(hhmm, sizeof hhmm, "%02d%02d", t.tm_hour, t.tm_min);
  if (tema == 2) {
    temaAnalogico(t, hhmm);
    return;
  }
  if (tema == 1) temaModerno(t, hhmm);
  else if (tema == 3) temaSegundos(t);
  else temaDigital(t, hhmm);
  relogioData(t, b);
}
