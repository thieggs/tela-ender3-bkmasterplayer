# Tela da Ender 3 como central de música do PC

Reaproveita o kit de tela da Ender 3 V1 (LCD 12864 com controlador ST7920 + knob com botão) num ESP8266 para controlar o player [**BKmasterplayer**](https://github.com/thieggs/bkmasterplayer) no PC.

Também tem a [versão do carro](#versão-do-carro-esp32--bluetooth): a mesma tela num ESP32 com bateria, ligada ao celular por Bluetooth.

## O que faz

- Mostra **título e artista** (rolam se forem longos).
- Mostra a **letra sincronizada**: a frase atual inteira, em até 3 linhas (ou 4 numa fonte menor, quando a frase é longa).
- Mostra a **barra de progresso** com o tempo (ex.: `1:42/5:55`); aparece `||` quando pausado.
- A troca de linha da letra é feita pela própria tela na hora certa: o PC manda a linha atual, as duas seguintes e quando a próxima começa.
- O volume controlado é o **do player**, não o volume geral do sistema.
- Um **disquinho** gira no canto da barra enquanto toca.
- **Personalizável** pelo app (Configurações > Tela com knob) ou pelo menu do botão: veja [Personalizar](#personalizar). Relógio e tela de música do seu jeito, com imagens, por [arquivo](#personalizar-com-arquivo).
- Letra e título em **russo, japonês e coreano** também aparecem: a tela troca de fonte sozinha (o japonês, sem espaços, quebra entre as letras). Chinês simplificado sem kanji japonês igual, grego, árabe e outros alfabetos ainda ficam em branco.
- **Relógio:** depois de 10 s sem música tocando (dá para mudar), a tela vira um relógio com a data, em 4 temas: Digital (7 segmentos), Moderno, Analógico (ponteiros) e Segundos. A música tocou, ou mexeu no knob, volta o player. A hora vem do app (BKmasterplayer com o relógio da tela) e, pela USB, também da ponte, então funciona mesmo com o app fechado. Avisos que precisam ser lidos (chave errada, app desatualizado) continuam na tela.

### Controles do knob

| Ação | Função |
|------|--------|
| Girar | Volume do player (2% por "tec"). Aparece `Volume 80%` com barra por 1,5 s |
| 1 clique | Play/pausa |
| 2 cliques | Próxima |
| 3 cliques | Anterior |
| Segurar 2 s | Menu (ver [Personalizar](#personalizar)) |

O que cada clique faz dá para trocar: pausar, próxima, anterior, mudo, mostrar o relógio, nada ou o menu rápido.

**Menu rápido** (escolha ele num dos cliques, ex.: 2 cliques): por cima da letra aparecem 5 botões, `-`, anterior, pausar, próxima e `+`, e embaixo o que o clique faz. Gire para escolher e clique. O `+` ("mais disso, sempre") e o `-` ("nunca mais esse tipo") são os do aleatório smart do app, na música que está tocando; de novo, tira a marca. A marca que a música já tem aparece com moldura. Fecha sozinho depois de 4 s parado.

**Toca-discos** (no menu de segurar o botão): o knob gira o disco do player, como o dedo no disco de vinil do app, com os mesmos ajustes (Configurações > Personalização gráfica: "Som do disco girando", "Música por volta do disco", "Rolamento do disco"…): o som acompanha o giro, com o tom subindo e descendo, e toca de trás para frente girando ao contrário. Uma volta do knob é uma volta do disco. Parou de girar, o disco é solto: desliza até a velocidade normal e a música segue de onde ele parou. Clique pausa; segure para sair. Precisa do BKmasterplayer 1.8.11 ou mais novo.

### Personalizar

As escolhas ficam guardadas no **BKmasterplayer**, não na tela: ela manda a lista das opções quando conecta e recebe as escolhas junto com a música. Trocou no app, chega na tela na hora. No celular vale para a tela do carro; no PC, para a tela da Ender 3. Precisa do BKmasterplayer 1.8.6 ou mais novo; com um mais velho, a tela usa os padrões.

Dá para mudar no app (**Configurações > Tela com knob**; as opções aparecem depois que a tela ligou uma vez) ou na própria tela: **segure o botão 2 s**, gire para escolher e clique. O menu fecha sozinho depois de 30 s parado.

| Grupo | Opção | Valores (padrão primeiro) |
|-------|-------|---------------------------|
| Cliques | 1, 2 e 3 cliques | Pausar / Próxima / Anterior, Mudo, Relógio, Nada, Menu rápido |
| Knob | Inverter giro | sim, não |
| Knob | Volume por tec | 2%, 1%, 5% |
| Tela | Disquinho | sim, não |
| Tela | Letra | automática, grande (até 3 linhas), pequena (até 4) |
| Tela | Sem letra | aviso, barras, golfinho: o que aparece no lugar da letra quando a música não tem letra (ou só tem sem sincronia). As barras seguem o som de verdade: o app mede o espectro do que toca nele e manda enquanto a tela mostra as barras (precisa do BKmasterplayer com essa versão, e de reinstalar a ponte USB com `pc/instalar.sh`). Sem isso, e no golfinho, andam com a música e param na pausa. |
| Tela | Tempo | decorrido (`1:42/5:55`), restante (`-4:13`) |
| Tela | Rolagem | normal, devagar, rápida |
| Tela | Baterias | sim, não (versão do carro) |
| Tela | Cores | normais, invertidas (fundo aceso) |
| Tela | Girar 180° | não, sim (tela montada de cabeça para baixo) |
| Relógio | Tema | Digital, Moderno, Analógico, Segundos |
| Relógio | Aparece após | 10 s, 30 s, 1 min, 5 min, nunca |

O menu também tem o **Toca-discos** e, no ESP8266, **Conexão (USB/WiFi)**, para configurar de novo. O menu rápido precisa do BKmasterplayer 1.8.9 ou mais novo na tela do carro, e o toca-discos, do 1.8.11 em todas. Mudou na tela sem estar conectada? Vale até ela ligar no app, que manda as escolhas dele.

Quer um relógio ou uma tela de música do seu jeito, com imagens? Veja [Personalizar com arquivo](#personalizar-com-arquivo).

## Personalizar com arquivo

Um arquivo `.bktela.json` redesenha o **relógio** e/ou a **tela de música** com textos, formas, barras, ponteiros, a letra da música e até 4 imagens, e pode trazer uma **predefinição** (ajustes da tabela acima que ele liga). O app guarda quantos arquivos você quiser; a tela guarda só o que está em uso, que o app manda sempre que ela conecta.

**Fazer um:**

- **[Editor no navegador](https://thieggs.github.io/tela-ender3-bkmasterplayer/editor/)**: mais espaço, bom no computador. Prévia igual à tela (pixel a pixel), arrastar para mover, importar imagem (vira preto e branco, com pontilhado para fotos), exemplos e ajuda. Clique em **Baixar arquivo**.
- **No app**: Configurações > Tela com knob > **Criar no app** (ou **Editar** num arquivo). A prévia usa a música que está tocando; se o arquivo está em uso, cada mudança chega na tela.
- **À mão**, no formato abaixo. Os exemplos estão em [`exemplos/`](exemplos/) (e no app, em **Exemplos**).

**Usar:** no app, **Configurações > Tela com knob > Adicionar arquivo** (ou **Colar texto copiado**) e toque nele. **Padrão** volta ao desenho de fábrica. Pelo menu ⋮ de cada um: editar, exportar (para guardar ou mandar para alguém) e apagar.

Precisa do firmware desta versão na tela (grave pelo PlatformIO ou pela Arduino IDE), do BKmasterplayer 1.8.7 ou mais novo e, na Ender 3 pela USB, da ponte nova: rode `bash pc/instalar.sh` de novo (a antiga não repassa o arquivo).

### O formato

```json
{"bk":1, "nome":"Faixa", "aj":{"tema":2}, "img":[{"w":8,"h":8,"b":"..."}],
 "relogio":[{"e":"texto","t":"{HH}:{MM}","f":"lisa32","x":4,"y":50}], "player":[...]}
```

| Campo | O que é |
|-------|---------|
| `bk` | sempre `1` |
| `nome` | o nome que aparece no app |
| `aj` | predefinição: chave → número do valor, na ordem da lista da tela a partir de 0 (os editores mostram os nomes). Chaves: `c1` `c2` `c3` `inv` `vol` `disco` `letra` `tempo` `rolar` `bat` `cores` `girar` `tema` `rel` |
| `img` | até 4 imagens de até 128×64: `w`, `h` e `b`, o XBM em base64 (linhas de `(w+7)/8` bytes; o bit 0 é o pixel da esquerda; 1 acende) |
| `relogio` | elementos do relógio; sem ele, o tema do relógio |
| `player` | elementos da tela de música; sem ela, a de fábrica |

Até **6000 bytes** (o que cabe na memória do ESP8266). A tela tem 128×64: `x` de 0 a 127 da esquerda, `y` de 0 a 63 de cima. Os elementos são desenhados na ordem: o último fica por cima. Campo que falta fica no padrão; elemento desconhecido é pulado.

| Elemento (`e`) | Campos (padrão) |
|----------------|-----------------|
| `texto` | `t` texto com marcadores; `f` fonte (`6x10`); `x` (0), `y` linha de base (10); `w` largura: alinha dentro dela e **rola** se não couber; `al` `e`/`c`/`d`: sem `w`, diz se `x` é o começo, o meio ou o fim |
| `letra` | a frase atual da letra (ou o volume, ao girar o knob) centralizada na caixa `x` `y` `w` (128) `h` (36); sem letra, mostra o que o ajuste "Sem letra" escolher (`anim`) |
| `barra` | `x` `y` `w` `h`; `de` `musica` (andamento) / `seg` (segundos do minuto) / `vol`; `borda` 1/0 |
| `disco` | disquinho que gira tocando: centro `x` `y`, raio `r` (3) |
| `baterias` | a da tela e a do celular: `x` borda direita (128), `y` linha de base |
| `ponteiros` / `marcas` | relógio de ponteiros (hora, minuto, segundo) / as marcas das horas: centro `x` `y`, raio `r` (mín. 4) |
| `linha` | de `x`,`y` a `x2`,`y2` |
| `caixa` | `x` `y` `w` `h`; `cheia` 0/1 |
| `circulo` | centro `x` `y`, raio `r`; `cheio` 0/1 |
| `imagem` | a imagem `i` (0 a 3) em `x` `y` |

Todos aceitam `cor` (1 acende, 0 apaga, 2 inverte o que está embaixo) e `se` (`tocando`, `pausado`, `par` ou `impar`: só aparece nesse caso; par/ímpar pisca com os segundos). Formas não passam para trás do 0 e círculos ficam inteiros na tela.

**Marcadores** do texto: `{HH}` `{H}` hora (com zero e sem), `{MM}` minutos, `{SS}` segundos, `{dd}` `{d}` dia, `{mm}` mês, `{aaaa}` ano, `{dia}` (sáb), `{DIA}` (sábado), `{mes}` (dez), `{titulo}`, `{artista}`, `{pos}` (1:23), `{dur}` (5:55), `{rest}` (-4:32), `{vol}`, `{bat}`, `{cel}` (em %). Outro `{...}` fica como está.

**Fontes**: `4x6`, `5x7`, `6x10`, `7x13b` (negrito), todas com acentos; `7seg` (42 px, de relógio digital) e `lisa18`, `lisa24`, `lisa28`, `lisa32`, `lisa42` (números grandes) só têm números e sinais como `:` e `-`. Texto em russo, japonês ou coreano usa a fonte da tela para esse alfabeto.

O desenho é o mesmo nos três lugares: `tela_knob/skin.h` no firmware, `editor/render.js` no navegador e `screen_render.dart` no app. Os testes desenham os exemplos e casos difíceis e comparam pixel a pixel.

### Mensagens que a tela pode mostrar

| Mensagem | Quando aparece |
|----------|----------------|
| Esperando a ponte USB no PC | Ponte não está rodando no PC |
| Abra o BKmasterplayer no PC | App fechado, sem login ou com o Connect desligado |
| A chave do Connect não bateu | Usuário/senha da chave não são os do app |
| Entre de novo na conta no PC | O app precisa de login de novo |
| Atualize o BKmasterplayer | Versão do app sem o modo da tela |
| Conectando no WiFi `<rede>` | Tentando conectar na rede |
| Procurando o player `<ip>` | Procurando o player no endereço indicado |

## Como fala com o PC

Dois modos, escolhidos no primeiro boot:

| Modo | Como funciona |
|------|---------------|
| **USB (recomendado)** | O mesmo cabo que alimenta o ESP leva os dados. No PC roda uma "ponte" (script Python, serviço do systemd do usuário) que faz o login no Connect do BKmasterplayer e repassa as mensagens. Na tela não se digita nada. |
| **WiFi** | O ESP fala direto com o Connect do app pela rede (WebSocket, porta 47800). |

> **Requisito:** [BKmasterplayer](https://github.com/thieggs/bkmasterplayer) **v1.8.4 ou mais novo**, que tem o "modo da tela" no Connect (conexão `?lite=1`). Versões antigas fazem a tela mostrar "Atualize o BKmasterplayer".

### Espectro das barras

Com a tela mostrando as barras de "Sem letra", a tela manda `{"t":"cmd","c":"vz"}` a cada 1 s; o app responde com `{"t":"vz","v":"<16 dígitos hex>"}` a cada 100 ms, por 1,5 s depois de cada pedido (16 faixas de 50 Hz a 16 kHz, graves primeiro, 0 a f), só quando a música está tocando nesse aparelho. A ponte USB repassa o `vz`; no Bluetooth ele vai numa fila de prioridade mais baixa, atrás do estado e dos arquivos.

## Peças

- Kit de tela da Ender 3 V1 (LCD12864 + knob), com o cabo flat de 10 vias original.
- ESP8266: NodeMCU 1.0 ou Wemos/LOLIN D1 mini (mesmos pinos D0–D8).
- Cabo USB.

## Ligação

Conector EXP3 da tela, pinagem do Marlin (`pins_CREALITY_V4.h` / `pins_MELZI_CREALITY.h`, `CR10_STOCKDISPLAY`).

### Vista do conector (2 x 5)

```
            ímpares          pares
          +-----------------------------+
  pino 1  |  (1)                  (2)   |  pino 2
  pino 3  |  (3)                  (4)   |  pino 4
  pino 5 >|  (5)                  (6)   |  pino 6     <- chave (entalhe) do lado dos ímpares, junto do 5
  pino 7  |  (7)                  (8)   |  pino 8
  pino 9  |  (9)                  (10)  |  pino 10
          +-----------------------------+
```

### Tabela de ligação

| Pino da tela | Cabo cinza (listra vermelha = fio 1) | Cabo arco-íris | Função | ESP8266 |
|:---:|---|---|---|---|
| 1 | 1º fio (vermelho) | marrom | buzzer | D6 (reservado, fica quieto) |
| 2 | 2º | vermelho | clique do knob | D3 |
| 3 | 3º | laranja | knob A | D1 |
| 4 | 4º | amarelo | sem uso | não ligar |
| 5 | 5º | verde | knob B | D2 |
| 6 | 6º | azul | clock da tela | D5 |
| 7 | 7º | roxo | CS da tela | D0 |
| 8 | 8º | cinza | dados da tela | D7 |
| 9 | 9º | branco | GND | GND |
| 10 | 10º | preto | 5V | VIN (5V) |

### Cuidados

- **Dá para não soldar na tela:** corte uma ponta do cabo flat original e solde no ESP. No cabo flat, fio N = pino N.
- **Atenção no arco-íris:** preto = 5V e branco = GND. Vermelho é o clique, não alimentação.
- O Marlin chama o clock de `LCD_D4` e o dado de `LCD_EN` (nomes confusos). A tabela usa a função real.
- **Antes de ligar no ESP8266:**
  1. Com tudo desligado, multímetro em continuidade: o pino do meio do knob tem que apitar com o fio 9 (GND). Isso confirma a contagem.
  2. Alimente só os fios 10 (5V) e 9 (GND) e meça os fios 2, 3 e 5 contra o GND:
     - se der **~5V**, NÃO ligue no ESP8266 (ele não aguenta 5V). Precisa de divisor de tensão;
     - se der **~0 V ou ~3 V**, pode ligar.
- **D3 = GPIO0:** segurar o botão do knob enquanto o ESP LIGA coloca o ESP em modo de gravação. Por isso o "configurar de novo" é feito segurando com a tela já ligada.

## Gravar o firmware

### PlatformIO (VSCode)

1. Abra a pasta do projeto (tem `platformio.ini` na raiz; código em `tela_knob/`).
2. Plugue o ESP e clique em **Upload**.

O Upload grava o ambiente `esp8266`. Para a versão do carro, troque para `env:esp32` na barra de baixo do VSCode antes do Upload (ou `pio run -e esp32 -t upload`).

As bibliotecas baixam sozinhas (U8g2, WebSockets do Markus Sattler / links2004, ArduinoJson 7).

- Se a ponte USB estiver instalada, o Upload para a ponte antes de gravar, grava na porta configurada dela e religa a ponte no fim (script `scripts/pio_ponte.py`).
- Erro de gravação com placa CH340 genérica? Baixe `upload_speed` no `platformio.ini` de `460800` para `115200`.

### Arduino IDE

1. Abra `tela_knob/tela_knob.ino`.
2. Instale o core ESP8266 (URL do gerenciador de placas):
   ```
   https://arduino.esp8266.com/stable/package_esp8266com_index.json
   ```
3. Instale as bibliotecas **U8g2**, **WebSockets** (Markus Sattler) e **ArduinoJson**.
4. Placa: `NodeMCU 1.0` ou `LOLIN(WEMOS) D1 mini`.
5. Com a ponte instalada, pare ela antes de gravar:
   ```bash
   systemctl --user stop tela-knob-ponte
   # ... grave ...
   systemctl --user start tela-knob-ponte
   ```

Versão do carro no Arduino IDE: core **esp32** (Espressif, já vem no gerenciador de placas), placa `LOLIN D32` e as bibliotecas **U8g2**, **ArduinoJson** e **NimBLE-Arduino**.

> Se tiver uma impressora 3D ligada na USB do mesmo PC, cuidado para não gravar na porta dela.

## Primeiro boot (sem configuração)

1. A tela pergunta **"Como falar com o PC?"**: `USB (cabo no PC)` ou `WiFi`. Gire o knob para escolher e clique para confirmar.
2. **USB:** pronto, mais nada na tela. Instale a ponte no PC (seção abaixo).
3. **WiFi:**
   - Escolha a rede numa lista (a mais forte primeiro), ou `(digitar o nome)` para rede oculta, ou `(procurar de novo)`.
   - Digite a senha do WiFi na "roleta": gire para escolher a letra e clique para colocar. `OK` confirma, `<-` apaga, `sp` é espaço.
   - A rede tem que ser **2,4 GHz** (ESP8266 não vê 5 GHz).
   - Conectou? A tela mostra `Termine no celular ou no PC, abrindo: http://IP-da-tela`.
   - Na página, informe:
     - usuário e senha da conta do BKmasterplayer (os mesmos do login no app);
     - o PC: escolha na lista dos BKmasterplayer achados na rede (eles se anunciam a cada 15 s) ou digite o IP.
   - A tela gera a chave do Connect (~30 s, com barra de progresso) e reinicia já conectada.

**Privacidade:** a senha da conta não fica guardada. A tela guarda só a chave derivada dela (PBKDF2, igual ao app). A página só existe durante a configuração e é HTTP na rede local.

**Configurar de novo:** segure o botão do knob por 2 s, escolha `Conexão (USB/WiFi)` e depois `Sim, configurar`.

## Sem knob / configuração fixa

1. Copie `tela_knob/config.exemplo.h` para `tela_knob/config.h`.
2. Descomente um modo:
   - `TELA_MODO_USB`; ou
   - `TELA_MODO_WIFI` com `TELA_WIFI_SSID`, `TELA_WIFI_SENHA`, `TELA_PC_HOST`, `TELA_PC_PORTA` e `TELA_CHAVE`.
3. Com isso, a tela pula o menu.

A chave sai de:

```bash
python3 pc/ponte_usb.py --gerar-chave
```

> O `config.h` está no `.gitignore`. Não publique seus dados.
>
> Sem `config.h` (padrão), a tela pergunta no primeiro boot.

## Ponte USB no PC (Linux com systemd)

```bash
bash pc/instalar.sh
```

O instalador:

- cria um ambiente Python em `~/.local/share/tela-knob` (pyserial + websocket-client);
- pede usuário e senha da conta (só a chave é salva, em `~/.config/tela-knob/config.json`, permissão 600);
- descobre a porta da tela pedindo para você desconectar e conectar o cabo;
- instala e liga o serviço `tela-knob-ponte` (sobe sozinho com o usuário).

**Pré-requisitos e dicas:**

- Debian/Ubuntu sem venv: `sudo apt install python3-venv`.
- Seu usuário precisa estar no grupo `dialout` (ou `uucp` no Arch) para usar a porta USB:
  ```bash
  sudo usermod -aG dialout $USER
  ```
  Depois, entre de novo na sessão.
- A porta é guardada pelo caminho físico (`/dev/serial/by-path/...`). Se mudar a tela de porta USB, rode:
  ```bash
  python3 ~/.local/share/tela-knob/ponte_usb.py --configurar
  ```
  (ou rode o instalador com `--porta /dev/...`).
- Rodar o instalador de novo atualiza a ponte e mantém a configuração.

**Comandos úteis:**

```bash
systemctl --user status tela-knob-ponte     # ver se está rodando
journalctl --user -u tela-knob-ponte -f     # ver o log
```

**Em outros sistemas:**

```bash
pip install pyserial websocket-client
python3 pc/ponte_usb.py --configurar
python3 pc/ponte_usb.py
```

Sem serviço automático nesse caso. No Windows, passe a porta à mão: `python pc/ponte_usb.py --configurar --porta COM3`.

## Versão do carro (ESP32 + Bluetooth)

A mesma tela, agora num ESP32 com bateria, ligada por Bluetooth ao BKmasterplayer do celular (**Android**, versão com "Tela do carro" em Configurações > Tela com knob). Mostra música, letra e progresso como a do PC e, no canto direito, a bateria da tela (ícone de pilha) e a do celular (ícone de celular). O knob funciona igual.

### Peças

- ESP32 numa placa **com carregador de bateria**. Referência: **LOLIN D32** (carrega pela USB e já liga a bateria no GPIO35 por um divisor). FireBeetle, TTGO e parecidas também servem.
- Bateria de lítio de 1 célula (LiPo ou 18650) no conector da placa.
- **Step-up para 5V** (ex.: MT3608 regulado em 5,0V, ou um módulo "boost 5V" pronto): a tela precisa de 5V, e a bateria dá 3,7V.
- Uma chave liga/desliga na bateria: sem ela, com o carro desligado, a tela gasta a bateria até acabar.

### Ligação (ESP32)

| Pino EXP3 | Sinal | ESP32 |
|-----------|-------|-------|
| 10 | 5V | saída do step-up 5V |
| 9 | GND | GND |
| 6 | clock | GPIO18 |
| 8 | dados | GPIO23 |
| 7 | CS | GPIO5 |
| 3 | EN1 | GPIO32 |
| 5 | EN2 | GPIO33 |
| 2 | clique | GPIO25 |
| 1 | buzzer | GPIO26 (reservado) |
| 4 | — | não ligar |

O step-up entra no **BAT** da placa (depois da chave) e no GND. Valem os mesmos [cuidados](#cuidados) da versão do PC: meça EN1, EN2 e o clique antes de ligar (o ESP32 também não aguenta 5V nos pinos).

**Bateria em outra placa:** a leitura é no GPIO35. Se a sua placa não tem divisor ligado nele, ponha dois resistores de 100k: BAT → 100k → GPIO35 → 100k → GND. Se a % não bater com o multímetro, ajuste `DIVISOR_BATERIA` no topo do `tela_knob.ino`. Sem bateria ligada, o ícone some.

### Usar

1. Grave com o ambiente `env:esp32` (ver [Gravar o firmware](#gravar-o-firmware)).
2. Ligue a tela: aparece "Abra o BKmasterplayer no celular".
3. No celular: **Configurações > Tela com knob > Tela do carro**, toque e escolha a "Tela BK" da lista (o app pede Bluetooth e localização para procurar).

Pronto: daí em diante o celular conecta sozinho sempre que a tela liga, com o app aberto ou tocando em segundo plano. A tela não tem menu nem configuração; segurar o botão não faz nada nela.

A tela só aceita os comandos do knob (pausa, próxima, anterior e volume). Ela não tem pareamento: com o celular longe, outro aparelho por perto consegue conectar nela e mudar o que aparece, mas não mexe no celular.

## Ajustes

Ajustes ficam no topo do `tela_knob/tela_knob.ino`:

| Constante | Valor padrão | Quando mexer |
|-----------|--------------|--------------|
| `PASSOS_POR_DETENTE` | `4` | Volume pulando de 4 em 4, ou sem mexer → ajuste |
| `INVERTE_KNOB` | `true` | Padrão de "Inverter giro" (o menu e o app trocam) |
| `JANELA_CLIQUES` | `400` (ms) | Tempo para juntar 1, 2 ou 3 cliques |
| `SEGURAR_MENU` | `2000` (ms) | Tempo de segurar para abrir o menu |
| `ESPERA_MENU` | `30000` (ms) | Menu parado esse tempo fecha sozinho |
| `CLOCK_TELA` | `1000000` | Tela com lixo → `600000` |

Os outros (passo do volume, relógio, cliques…) estão em [Personalizar](#personalizar).

**Buzzer no D6:** fica reservado e quieto. Pelo jeito que o Marlin usa, deve ser ativo (HIGH apita). Exemplo de bipe:

```cpp
digitalWrite(PINO_BUZZER, HIGH); delay(30); digitalWrite(PINO_BUZZER, LOW);
```

Se só fizer "tic", é passivo. Use:

```cpp
tone(PINO_BUZZER, 2000, 30);
```

## Testes

```bash
bash testes/teste_chave.sh
```
Compila no PC as contas do login da tela (`tela_knob/chave.h`) com o BearSSL (o mesmo do ESP) e confere com valores do próprio app.

```bash
bash testes/teste_texto.sh
```
Compila no PC a escolha de fonte e a quebra de linha (`tela_knob/texto.h`) com as fontes do U8g2 e confere português, russo, japonês e coreano: cada linha cabe, nenhuma letra é cortada no meio e a fonte tem todas as letras. Usa o U8g2 que o PlatformIO baixou (rode um build antes) ou baixa do GitHub.

```bash
bash testes/teste_bateria.sh
```
Confere a conta da % da bateria da versão do carro (`tela_knob/bateria.h`).

```bash
bash testes/teste_relogio.sh [pasta]
```
Desenha os 4 temas do relógio (`tela_knob/relogio.h`) no PC, a cada minuto do dia e com as datas mais largas, e confere que nada sai cortado nem pisa nas baterias. Com uma pasta, salva lá uma imagem `.pbm` de cada tema.

```bash
bash testes/teste_skin.sh [--gravar]
node testes/teste_editor.mjs
```
Desenha cada arquivo de [`exemplos/`](exemplos/) e os casos difíceis de `testes/casos.bktela.json` com o `skin.h` e o U8g2 de verdade e confere com `testes/quadros/` (com `--gravar`, grava de novo, quando o desenho muda de propósito). Usa o U8g2 e o ArduinoJson que o PlatformIO baixou (rode um build antes, ou `pio pkg install -e esp8266`). O segundo faz o mesmo com o editor web (`editor/render.js`); o app tem o dele (`test/screen_render_test.dart`). `teste_skin.sh --fontes editor/fontes.json` refaz os pixels das fontes que os editores usam.

```bash
python3 -m unittest discover -s pc
```
Testa a ponte contra um player falso. Precisa de `pyserial websocket-client websockets`.

O GitHub roda todos estes a cada push (`.github/workflows/testes.yml`).

## Problemas comuns

| O que aparece | O que fazer |
|---------------|-------------|
| Esperando a ponte USB no PC | Ponte não está rodando: `systemctl --user status tela-knob-ponte` |
| Abra o BKmasterplayer no PC | App fechado, sem login, ou com o Connect desligado. No WiFi, verifique se o firewall não bloqueia a porta TCP 47800 |
| A chave do Connect não bateu | Usuário/senha usados na chave não são os do login do app. USB: rode `--configurar` de novo. WiFi: segure 2 s > Conexão e configure de novo |
| Entre de novo na conta no PC | O app precisa de login de novo |
| Atualize o BKmasterplayer | Versão do app sem o modo da tela |
| Conectando no WiFi parado | Rede 5 GHz ou senha errada. Segure 2 s > Conexão para configurar de novo |
| Tela com lixo | Baixe `CLOCK_TELA` |
| Volume no sentido errado | Use `INVERTE_KNOB` |

## Estrutura

```
tela_knob/                  firmware (tela_knob.ino, chave.h, texto.h, relogio.h, skin.h, bateria.h, config.exemplo.h)
editor/                     editor web dos arquivos de personalização (index.html, editor.js, render.js, fontes.json)
exemplos/                   arquivos de personalização prontos (.bktela.json)
pc/                         ponte USB (ponte_usb.py, instalar.sh,
                            tela-knob-ponte.service, test_ponte.py)
scripts/pio_ponte.py        hook do PlatformIO
testes/                     testes das contas do login, do texto, do relógio, da bateria e dos arquivos
platformio.ini
```
