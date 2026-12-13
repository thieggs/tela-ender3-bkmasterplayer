// Contas do login do Connect do BKmasterplayer (app/lib/connect/connect_auth.dart).
// Só usa o BearSSL, para o mesmo código rodar no ESP e no teste do PC (testes/teste_chave.sh).
#pragma once
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <bearssl/bearssl_hmac.h>

static inline void paraHex(const uint8_t *b, size_t n, char *out) {  // out: 2n+1
  static const char d[] = "0123456789abcdef";
  for (size_t i = 0; i < n; i++) {
    out[2 * i] = d[b[i] >> 4];
    out[2 * i + 1] = d[b[i] & 15];
  }
  out[2 * n] = 0;
}

// Prova de quem tem a chave: HMAC-SHA256(chave em hex, "bk-connect-v2|quem|a|b"), em hex.
static inline void provaConnect(const char *chaveHex, const char *quem, const char *a, const char *b, char out[65]) {
  char msg[200];
  int n = snprintf(msg, sizeof msg, "bk-connect-v2|%s|%s|%s", quem, a, b);
  if (n < 0 || n >= (int)sizeof msg) n = 0;  // nonce absurdo: prova que não bate com nada
  br_hmac_key_context kc;
  br_hmac_key_init(&kc, &br_sha256_vtable, chaveHex, strlen(chaveHex));
  br_hmac_context hc;
  br_hmac_init(&hc, &kc, 0);
  br_hmac_update(&hc, msg, n);
  uint8_t h[32];
  br_hmac_out(&hc, h);
  paraHex(h, 32, out);
}

// Chave do Connect: PBKDF2-HMAC-SHA256(senha, "bkmasterplayer-connect|" + usuário aparado e
// minúsculo, 100000 voltas, 32 bytes), em hex. Lenta de propósito (~30 s no ESP): [progresso]
// é chamado a cada 2000 voltas para a tela andar e o watchdog não reiniciar o ESP.
static inline void chaveConnect(const char *usuario, const char *senha, char out[65], void (*progresso)(long)) {
  while (*usuario && isspace((unsigned char)*usuario)) usuario++;
  size_t nu = strlen(usuario);
  while (nu && isspace((unsigned char)usuario[nu - 1])) nu--;
  uint8_t sal[200];
  const char *prefixo = "bkmasterplayer-connect|";
  size_t ns = strlen(prefixo);
  if (nu > sizeof sal - ns - 4) nu = sizeof sal - ns - 4;
  memcpy(sal, prefixo, ns);
  for (size_t i = 0; i < nu; i++) sal[ns++] = (uint8_t)tolower((unsigned char)usuario[i]);  // só ASCII, como os nomes de usuário
  const uint8_t bloco1[4] = {0, 0, 0, 1};
  memcpy(sal + ns, bloco1, 4);
  ns += 4;

  br_hmac_key_context kc;
  br_hmac_key_init(&kc, &br_sha256_vtable, senha, strlen(senha));
  br_hmac_context hc;
  uint8_t u[32], t[32];
  br_hmac_init(&hc, &kc, 0);
  br_hmac_update(&hc, sal, ns);
  br_hmac_out(&hc, u);
  memcpy(t, u, 32);
  for (long i = 1; i < 100000; i++) {
    br_hmac_init(&hc, &kc, 0);
    br_hmac_update(&hc, u, 32);
    br_hmac_out(&hc, u);
    for (int j = 0; j < 32; j++) t[j] ^= u[j];
    if (progresso && i % 2000 == 0) progresso(i);
  }
  paraHex(t, 32, out);
}
