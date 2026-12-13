// Texto na tela: qual fonte cada alfabeto usa e a quebra de linha. As fontes
// "_tf" só têm o latino: letra em russo, japonês ou coreano sumia.
// Separado do .ino para o teste no PC (testes/teste_texto.sh). Usa a `tela` e a
// String do Arduino, que o .ino (ou o teste) declara antes de incluir.
#pragma once

enum Alfabeto { LATINO, CIRILICO, JAPONES, COREANO };

// O alfabeto que o texto pede: coreano > japonês (kana e kanji) > cirílico > latino.
Alfabeto alfabeto(const String &s) {
  Alfabeto a = LATINO;
  for (unsigned i = 0; i < s.length();) {
    uint8_t c = s[i];
    if (c < 0x80) {
      i++;
      continue;
    }
    int resto = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1;
    uint32_t cp = c & (0x3F >> resto);
    for (int k = 1; k <= resto && i + k < s.length(); k++) cp = (cp << 6) | (s[i + k] & 0x3F);
    i += resto + 1;
    if ((cp >= 0xAC00 && cp <= 0xD7AF) || (cp >= 0x1100 && cp <= 0x11FF) || (cp >= 0x3130 && cp <= 0x318F)) return COREANO;
    if ((cp >= 0x3000 && cp <= 0x9FFF) || (cp >= 0xFF00 && cp <= 0xFFEF)) a = JAPONES;
    else if (cp >= 0x0400 && cp <= 0x04FF && a == LATINO) a = CIRILICO;
  }
  return a;
}

// Japonês e coreano só têm um tamanho (10 e 11 px), que serve de grande e de pequena.
// shortcut: chinês simplificado sem kanji japonês igual e outros alfabetos (grego, árabe…)
// ficam em branco; a fonte chinesa completa tem 200 KB, ponha se fizer falta.
const uint8_t *fonte(Alfabeto a, bool grande) {
  switch (a) {
    case CIRILICO: return grande ? u8g2_font_6x12_t_cyrillic : u8g2_font_5x7_t_cyrillic;
    case JAPONES: return u8g2_font_b10_t_japanese2;
    case COREANO: return u8g2_font_gulim11_t_korean2;
    default: return grande ? u8g2_font_6x10_tf : u8g2_font_5x7_tf;
  }
}

// Quantos bytes do começo de [s] cabem em [largura] px, sem cortar uma letra (UTF-8) no meio.
int cabeAte(const String &s, int largura = 128) {
  int w = 0;
  unsigned i = 0;
  while (i < s.length()) {
    unsigned fim = i + 1;
    while (fim < s.length() && (s[fim] & 0xC0) == 0x80) fim++;
    w += tela.getUTF8Width(s.substring(i, fim).c_str());
    if (w > largura) return i ? i : fim;  // ao menos uma letra, senão não anda
    i = fim;
  }
  return i;
}

// Quebra [s] em até [max] linhas que cabem em [largura] px (na fonte atual): pelos espaços
// e, numa palavra maior que a linha (japonês não tem espaço), entre as letras.
int quebra(const String &s, String linhas[], int max, int largura = 128) {
  int n = 0;
  String atual;
  int i = 0;
  while (i <= (int)s.length() && n < max) {
    int fim = s.indexOf(' ', i);
    if (fim < 0) fim = s.length();
    String palavra = s.substring(i, fim);
    i = fim + 1;
    String teste = atual.length() ? atual + " " + palavra : palavra;
    if (tela.getUTF8Width(teste.c_str()) <= largura) {
      atual = teste;
      continue;
    }
    if (atual.length()) linhas[n++] = atual;
    while (n < max && tela.getUTF8Width(palavra.c_str()) > largura) {
      int corte = cabeAte(palavra, largura);
      linhas[n++] = palavra.substring(0, corte);
      palavra = palavra.substring(corte);
    }
    atual = palavra;
  }
  if (n < max && atual.length()) linhas[n++] = atual;
  return n;
}
