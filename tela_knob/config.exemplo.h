// Configuração fixa (opcional). Sem ela, a tela pergunta tudo no primeiro boot pelo knob.
// Para pular o menu (ex.: montar sem knob): copie este arquivo para config.h (mesma pasta)
// e descomente UM dos modos. O config.h não vai para o git: não publique seus dados.

// Pela USB (precisa da ponte no PC, pasta pc/):
// #define TELA_MODO_USB

// Pelo WiFi:
// #define TELA_MODO_WIFI
// #define TELA_WIFI_SSID "nome-da-rede"
// #define TELA_WIFI_SENHA "senha-da-rede"
// #define TELA_PC_HOST "192.168.0.10"   // IP do PC com o BKmasterplayer
// #define TELA_PC_PORTA 47800
// #define TELA_CHAVE "saida de: python3 pc/ponte_usb.py --gerar-chave"
