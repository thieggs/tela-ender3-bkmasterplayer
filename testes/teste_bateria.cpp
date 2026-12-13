// Confere a conta da bateria (tela_knob/bateria.h). Rode: testes/teste_bateria.sh
#include <cstdio>
#include "../tela_knob/bateria.h"

int falhas = 0;
void confere(float mv, int esperado) {
  int r = porcentoLipo(mv);
  bool ok = r == esperado;
  if (!ok) falhas++;
  printf("%s %.0f mV -> %d%% (esperado %d%%)\n", ok ? "ok  " : "ERRO", mv, r, esperado);
}

int main() {
  confere(4350, 100);  // carregando: passa de 4,2 V
  confere(4200, 100);
  confere(4150, 95);   // no meio entre 4100 (90) e 4200 (100)
  confere(3850, 52);   // entre 3800 (42) e 3900 (63)
  confere(3700, 15);
  confere(3300, 0);
  confere(3000, 0);
  for (int mv = 3000; mv <= 4300; mv += 10) {  // nunca desce quando a tensão sobe
    if (porcentoLipo(mv + 10) < porcentoLipo(mv)) {
      printf("ERRO: caiu entre %d e %d mV\n", mv, mv + 10);
      falhas++;
    }
  }
  return falhas ? 1 : 0;
}
