// Porcentagem de uma bateria de lítio (LiPo ou 18650, 1 célula) pela tensão.
// Separado do .ino para o teste no PC (testes/teste_bateria.sh).
#pragma once

// Curva de descarga típica, sem carga pesada: tensão (mV) -> %.
// shortcut: curva genérica; se a % pular muito, meça a sua bateria e ajuste.
static const int CURVA_LIPO[][2] = {
  {4200, 100}, {4100, 90}, {4000, 78}, {3900, 63}, {3800, 42},
  {3750, 27},  {3700, 15}, {3600, 5},  {3300, 0},
};

inline int porcentoLipo(float mv) {
  const int n = sizeof CURVA_LIPO / sizeof CURVA_LIPO[0];
  if (mv >= CURVA_LIPO[0][0]) return 100;
  for (int i = 1; i < n; i++) {
    if (mv >= CURVA_LIPO[i][0]) {
      const int *alto = CURVA_LIPO[i - 1], *baixo = CURVA_LIPO[i];
      return baixo[1] + (int)((mv - baixo[0]) * (alto[1] - baixo[1]) / (alto[0] - baixo[0]));
    }
  }
  return 0;
}
