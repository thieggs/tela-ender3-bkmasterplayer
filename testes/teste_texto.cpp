// Confere tela_knob/texto.h no PC, com as fontes de verdade do U8g2:
// alfabeto de cada texto, se a fonte tem as letras e se a quebra de linha
// cabe na tela, não corta letra no meio e não perde nada. Rode: testes/teste_texto.sh
#include <cstdint>
#include <cstdio>
#include <string>
extern "C" {
#include "u8g2.h"
}

// O pouco da String do Arduino que o texto.h usa.
struct String {
  std::string s;
  String() {}
  String(const char *c) : s(c) {}
  String(const std::string &x) : s(x) {}
  unsigned length() const { return s.size(); }
  char operator[](unsigned i) const { return s[i]; }
  String substring(unsigned a) const { return a < s.size() ? s.substr(a) : ""; }
  String substring(unsigned a, unsigned b) const { return a < s.size() ? s.substr(a, b - a) : ""; }
  int indexOf(char c, unsigned de) const {
    auto p = s.find(c, de);
    return p == std::string::npos ? -1 : (int)p;
  }
  const char *c_str() const { return s.c_str(); }
  String operator+(const String &o) const { return s + o.s; }
  String operator+(const char *o) const { return s + o; }
};

struct Tela {
  u8g2_t u;
  Tela() { u8g2_Setup_null(&u, &u8g2_cb_r0, u8x8_dummy_cb, u8x8_dummy_cb); }  // só mede
  void setFont(const uint8_t *f) { u8g2_SetFont(&u, f); }
  int getUTF8Width(const char *t) { return u8g2_GetUTF8Width(&u, t); }
} tela;

#include "../tela_knob/texto.h"

int falhas = 0;
void confere(bool ok, const char *o_que) {
  if (!ok) falhas++;
  printf("%s %s\n", ok ? "ok  " : "ERRO", o_que);
}

// Letras do texto que a fonte não tem (sairiam em branco).
int faltam(const char *t) {
  int n = 0;
  for (const uint8_t *p = (const uint8_t *)t; *p;) {
    uint32_t cp = *p;
    int resto = *p >= 0xF0 ? 3 : *p >= 0xE0 ? 2 : *p >= 0xC0 ? 1 : 0;
    if (resto) cp &= 0x3F >> resto;
    p++;
    for (int k = 0; k < resto && *p; k++) cp = (cp << 6) | (*p++ & 0x3F);
    if (cp != ' ' && !u8g2_IsGlyph(&tela.u, cp)) {
      printf("     sem a letra U+%04X\n", cp);
      n++;
    }
  }
  return n;
}

// Quebra em até 8 linhas e confere: cabe, não corta UTF-8, junta de volta no texto.
void quebraCerto(const char *t, Alfabeto a, const char *nome) {
  tela.setFont(fonte(a, true));
  String linhas[8];
  int n = quebra(String(t), linhas, 8);
  std::string junto, junto_sem_espaco, original = t, original_sem_espaco;
  bool cabe = n > 0, inteira = true;
  for (int k = 0; k < n; k++) {
    cabe = cabe && tela.getUTF8Width(linhas[k].c_str()) <= 128 && linhas[k].length() > 0;
    inteira = inteira && (uint8_t(linhas[k].s[0]) & 0xC0) != 0x80;
    junto_sem_espaco += linhas[k].s;
    printf("     | %s\n", linhas[k].c_str());
  }
  for (char c : original)
    if (c != ' ') original_sem_espaco += c;
  std::string j;
  for (char c : junto_sem_espaco)
    if (c != ' ') j += c;
  confere(cabe, (std::string(nome) + ": cada linha cabe em 128 px").c_str());
  confere(inteira, (std::string(nome) + ": nenhuma linha começa no meio de uma letra").c_str());
  confere(j == original_sem_espaco, (std::string(nome) + ": nada se perde").c_str());
  confere(faltam(t) == 0, (std::string(nome) + ": a fonte tem todas as letras").c_str());
}

int main() {
  confere(alfabeto("Eu sei que vou te amar, coração") == LATINO, "português é latino");
  confere(alfabeto("Я тебя люблю") == CIRILICO, "russo é cirílico");
  confere(alfabeto("君の名は") == JAPONES, "japonês");
  confere(alfabeto("Love 愛してる forever") == JAPONES, "inglês com japonês: japonês");
  confere(alfabeto("사랑해 baby") == COREANO, "coreano");
  confere(alfabeto("") == LATINO, "vazio");

  quebraCerto("Eu sei que vou te amar por toda a minha vida eu vou te amar em cada despedida", LATINO, "português");
  quebraCerto("Я так хочу, чтобы лето не кончалось, чтобы оно за мною мчалось", CIRILICO, "russo");
  quebraCerto("君の名前を呼んだら世界がきらきら輝いて見えたんだよずっと永遠に", JAPONES, "japonês");
  quebraCerto("夢 心 涙 空 僕 光 星 夜 想 恋 未来 抱きしめて 会いたい 届けたい 約束 季節 桜", JAPONES, "kanji comuns de letra");
  quebraCerto("너를 사랑해 오늘도 내일도 영원히 함께 있고 싶어 보고 싶다", COREANO, "coreano");

  // Uma palavra enorme sem espaço não trava e respeita o máximo de linhas.
  tela.setFont(fonte(LATINO, true));
  String linhas[3];
  std::string enorme(300, 'a');
  int n = quebra(String(enorme), linhas, 3);
  confere(n == 3, "palavra de 300 letras: para em 3 linhas");
  return falhas ? 1 : 0;
}
