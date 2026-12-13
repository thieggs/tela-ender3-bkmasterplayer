// Confere tela_knob/chave.h contra os valores do próprio app (connect_auth.dart).
// Rode com testes/teste_chave.sh.
#include <cstdio>
#include <cstring>
#include "../tela_knob/chave.h"

static int falhas = 0;
static void confere(const char *nome, const char *obtido, const char *esperado) {
  bool ok = strcmp(obtido, esperado) == 0;
  printf("%s %s\n", ok ? "ok   " : "FALHA", nome);
  if (!ok) printf("  obtido   %s\n  esperado %s\n", obtido, esperado), falhas++;
}

int main() {
  char out[65];
  // Espaços e maiúsculas no usuário, acentos (UTF-8) na senha.
  chaveConnect("  Fulano ", "senha çã 123", out, nullptr);
  confere("chave", out, "c139504b6263e41f585bf08526b29cf4cf36017d5626a78b3b56c6397b2956c9");
  const char *k = "c139504b6263e41f585bf08526b29cf4cf36017d5626a78b3b56c6397b2956c9";
  provaConnect(k, "client", "00112233445566778899aabbccddeeff", "ffeeddccbbaa99887766554433221100", out);
  confere("prova do cliente", out, "c0a1ccea91a35f7a151ba7ba1bf7a24342a9e68d3d41c9b6c91e8e98022e2100");
  provaConnect(k, "server", "ffeeddccbbaa99887766554433221100", "00112233445566778899aabbccddeeff", out);
  confere("prova do player", out, "16d2436e083a331bb5202ff80f207788c627333e9dfaa48eb897434be53c27e3");
  return falhas != 0;
}
