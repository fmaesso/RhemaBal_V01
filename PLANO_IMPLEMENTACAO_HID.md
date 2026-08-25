# Plano de implementação — modo HID NK700 no RhemaBal_V01A

Plano de modificação **em fases** do firmware atual para que ele opere também como
dispositivo USB HID compatível com o software oficial Teknikao NK700, conforme a
especificação de protocolo em [PLANO_EMULACAO_NK700.md](PLANO_EMULACAO_NK700.md).

Escrito em 25/08/2026, a partir da análise do código em `main`, commit `9601dfe`.

> **Regra que rege todo este plano.** Não se modifica nada nos cálculos, na
> disposição de memória, nos nomes de variáveis, nomes de arquivos, estruturas de
> memória ou configurações existentes. Toda a lógica nova entra em **arquivos
> novos** e em **pontos de desvio (branch) condicionados ao modo**. O caminho
> atual (CDC + string `HBI:`/`HBG:`) permanece bit a bit idêntico quando
> `MODE_PIN` está em alto.

---

## 1. Achados da análise do código atual

O que já existe e favorece a implementação:

| Achado | Onde | Consequência |
|---|---|---|
| **`MODE_PIN` já existe e já está configurado** | [main.h:133](Core/Inc/main.h:133) define `MODE_PIN_Pin` = `LL_GPIO_PIN_10`, `MODE_PIN_GPIO_Port` = `GPIOB`; [gpio.c:140](Core/Src/gpio.c:140) inicializa como `LL_GPIO_MODE_INPUT` com `LL_GPIO_PULL_UP` | **Nada a mudar no CubeMX.** Pull-up interno já garante nível alto (modo atual) quando o pino está solto. Basta ler com `LL_GPIO_IsInputPinSet()` |
| **USB já enumera em Full Speed** | [usb_otg.c:42](Core/Src/usb_otg.c:42) `PCD_SPEED_FULL`, `USB_OTG_EMBEDDED_PHY`; `.ioc` linha 723 `Device_Only_FS` | Requisito §1 do plano (`bcdUSB 0x0110`, full speed) **já é atendido no fio**. O `_USBD_USE_HS = true` do AL94 seleciona só a instância periférica `USB_OTG_HS`, não a velocidade |
| **Todos os dados do frame já existem calculados** | [balance.c:142](Core/Src/balance.c:142) `SendBalDados()` | `Bal.AmpliValidoSmt[CANAL1]` → `A`, `Bal.FaseValidaSmt[CANAL1]` → `B`, `Bal.AmpliValidoSmt[CANAL2]` → `C`, `Bal.FaseValidaSmt[CANAL2]` → `D`, `Bal.RPMMedia` → `E`. **Zero cálculo novo** |
| **RPM instantâneo e contador de voltas já existem** | `Bal.RPM.RPMCalc` e `Bal.RPM.ContadorVoltas` em [rhemabal.h:168](Core/Inc/rhemabal.h:168), atualizados por `CalcRPM()` em [fasectl.c](Core/Src/fasectl.c) | Base pronta para a cadência "por revolução" da §8 |
| **Base de tempo periódica já existe** | `TimerTask()` em [rhemabal.c:86](Core/Src/rhemabal.c:86), com `BitTempo10ms`, `BitTempo100ms`, `BitTempo1s` | Ponto de engate do heartbeat de 2192 ms |
| **`SWAP_CHANNEL` sinaliza os dois planos válidos** | `Bal.MudaCanal == SWAP_CHANNEL` | Condição natural para emitir o frame completo `A..S` em vez de só `G` |

O que **falta** e é o trabalho real:

| Lacuna | Detalhe | Impacto |
|---|---|---|
| **A classe HID_CUSTOM não existe no projeto** | `Class/` contém só `CDC_ACM`, `MSC`, `COMPOSITE`. Mas [usbd_composite.c](Middlewares/Third_Party/AL94_USB_Composite/COMPOSITE/Class/COMPOSITE/Src/usbd_composite.c) já tem **13 blocos** `#if (USBD_USE_HID_CUSTOM == 1)` chamando `USBD_HID_CUSTOM.*` e `CUSTOM_HID_ITF_NBR` | Os ganchos estão prontos; só falta trazer os fontes da classe do pacote AL94 1.0.3 e ligar a flag. **Maior item de risco do projeto** |
| **Descritores são constantes de compilação** | [usbd_desc.c:66-74](Middlewares/Third_Party/AL94_USB_Composite/COMPOSITE/App/usbd_desc.c:66) — VID `1155` (0x0483), PID `21156`, `bcdUSB 0x0200`, `bDeviceClass 0xEF`, serial derivado do UID | Precisam virar **duais, escolhidos em runtime** conforme `MODE_PIN`. Alvo HID: VID `0x04D8`, PID `0xF1A5`, `bcdUSB 0x0110`, `bDeviceClass 0x00`, **`iSerialNumber = 0`** |
| **Report descriptor de 36 bytes** | §3 do plano de emulação | Precisa ser emitido byte a byte, sem Report ID |
| **Máquina de estados de transmissão** | §9 do plano de emulação | PARADO / ACELERANDO / MEDINDO, com cadências distintas |

---

## 2. Decisão de arquitetura a confirmar antes da Fase 1

**Em modo HID, o dispositivo deve expor apenas a interface HID, ou manter também CDC e MSC?**

- **Clone estrito (recomendado).** Em modo HID enumera **só HID**: 1 interface,
  `bDeviceClass 0x00`, 2 endpoints. É o que a §1/§2 do plano de emulação
  descreve, e a §11.5 avisa que o software oficial pode ser exigente com
  descritores. Custo: sem CDC nem cartão SD enquanto estiver em modo HID.
- **Composto (HID + CDC + MSC).** Mantém console e pendrive disponíveis em modo
  HID. Provavelmente funciona, porque o `hidapi` acha o aparelho por VID/PID +
  usage page. Mas força `bDeviceClass 0xEF` (IAD) e diverge do clone.

**Recomendação: clone estrito.** O objetivo declarado é ser reconhecido pelo
software oficial; o modo normal (`MODE_PIN` alto) continua com CDC+MSC intactos
para desenvolvimento. O plano abaixo assume clone estrito — se a decisão for
composto, só a Fase 1 muda.

---

## 3. Fases

Cada fase é um commit fechado, com critério de aceite verificável.

### Fase 0 — Preparação · `Haiku 4.5`

Branch de trabalho, cabeçalho novo `Core/Inc/nk700_hid.h` com o enum de modo, e
leitura de `MODE_PIN` gravada em uma variável global de modo, lida **uma vez no
boot**.

- Ler `MODE_PIN` em [main.c](Core/Src/main.c) logo após `MX_GPIO_Init()` e
  **antes** de `MX_USB_DEVICE_Init()` — os descritores são escolhidos na
  enumeração, então a decisão precisa estar tomada antes.
- Nível **baixo → modo HID**; alto (padrão, pull-up) → modo atual.
- Nenhuma mudança funcional ainda; o firmware compila e se comporta como hoje.

**Aceite:** firmware roda idêntico ao atual; a variável de modo reflete o pino.

---

### Fase 1 — Enumeração USB · ⚠️ `Opus 5` — ✅ **implementada**

A fase mais delicada. Descritores e classe HID de interface única.

> **Desvio de arquitetura em relação ao plano original.** A versão inicial deste
> plano previa trazer `Class/HID_CUSTOM` do pacote AL94 e ligar
> `_USBD_USE_HID_CUSTOM`. Durante a implementação isso se mostrou a rota errada
> para clone estrito, por três motivos:
>
> 1. O composite do AL94 monta o conjunto de interfaces em **tempo de
>    compilação**. Ligar a flag daria CDC+MSC+HID — três interfaces e
>    `bDeviceClass 0xEF` — que é exatamente o oposto do clone.
> 2. A classe HID_CUSTOM do AL94 é cabeada para relatórios de **2 bytes**
>    (`CUSTOM_HID_EPIN_SIZE 0x02`, report descriptor de 33 bytes). O NK700 usa 64
>    bytes e 36. Seria reescrita, não reuso.
> 3. `usb_device.c` e `usbd_desc.c` são **somente-leitura**, gerenciados pelo
>    pack e regerados pelo CubeMX. Editá-los seria perdido na próxima geração.
>
> **Rota adotada:** classe HID autônoma própria, com conjunto próprio de
> descritores de dispositivo, registrada **no lugar** do composite quando
> `MODE_PIN` está em baixo. Resultado: **zero modificação em código gerado ou de
> terceiros**. Todo o modo HID vive em `Core/`.

Implementado:

1. `Core/Inc/usbd_nk700_hid.h` + `Core/Src/usbd_nk700_hid.c` — classe
   `USBD_ClassTypeDef` autônoma e descritores `USBD_NK700_Desc`.
2. Report descriptor com os **36 bytes exatos** da §3, travado por
   `_Static_assert`.
3. Configuration descriptor de 41 bytes: `bNumInterfaces = 1`,
   `bDeviceClass = 0x00`, `bmAttributes 0x80`, `bMaxPower 0x32` (100 mA).
4. Device descriptor: VID `0x04D8`, PID `0xF1A5`, `bcdUSB 0x0110`,
   `iSerialNumber = 0`, strings `Teknikao` / `Balanceador NK700`.
5. Endpoints `0x81` IN e `0x01` OUT, Interrupt, 64 bytes, `bInterval 0x0A`.
   O OUT é aberto e mantido armado, mas o conteúdo é descartado (§11.1).
6. `nk700_usb_device_init()` em `Core/Src/nk700_hid.c` faz o desvio: modo padrão
   delega para `MX_USB_DEVICE_Init()` intocado; modo HID monta a pilha à mão.

**Detalhe que não é óbvio:** `USBD_COMPOSITE_Mount_Class()` continua sendo
chamada mesmo no modo HID. Não é para registrar o composite — é porque é ela
quem atribui os números de endpoint que `USBD_LL_Init()` usa para dimensionar as
FIFOs de transmissão. Sem a chamada, essas variáveis ficariam em zero e o
dimensionamento sobrescreveria a FIFO do EP0. Efeito colateral aproveitado: o
EP1 IN, que o MSC receberia, ganha 128 bytes de FIFO — folgado para os 64 bytes
do relatório HID.

**Aceite:** com `MODE_PIN` em baixo, o `diagnostico.py` lista `04D8:F1A5`,
`Balanceador NK700`, usage `FF00:0001`, e o report descriptor lido bate byte a
byte com a §3. Com `MODE_PIN` em alto, a enumeração atual não muda em nada.

**Status:** compila limpo com `-Wall`; **validação em hardware pendente.**

**Campos ainda não verificados (§11.5), ajustáveis se o software recusar:**
`bcdDevice` = `0x0100`, `bcdHID` = `0x0111`, `bCountryCode` = `0x00`.

---

### Fase 2 — Heartbeat `G0.0` · `Sonnet 5`

Só o estado PARADO da §9: emitir `G0.0␍` + 59 bytes `0x00` a cada **2192 ms**,
com os 64 bytes zerados a cada frame (§7).

- Timer novo derivado de `TimerTask()`, sem tocar nos bits de tempo existentes.
- Transmissão pelo endpoint IN via a API da classe HID.

**Aceite:** `hid_monitor.py` mostra `G0.0` com delta de ~2192 ms, indistinguível
do log original.

---

### Fase 3 — Formatador de campos · `Sonnet 5`

Módulo novo e puro (sem estado, testável isoladamente) que produz as strings da §5:

- `A`, `C` — 2 casas se `< 100`, 1 casa se `≥ 100` (limite de 5 caracteres).
- `B`, `D` — inteiro, sem zeros à esquerda, faixa 0–360 (360 é emitido, não normalizado).
- `E`, `G` — sempre 1 casa decimal, inclusive `0.0`.
- Separador decimal **ponto**, terminador **`0x0D`**, **nunca `0x0A`**.
- Bloco `S` emitido literalmente: `53 37 48 4F 01 01 08 0D` (§6).

Monta o frame completo `A..B..C..D..E..S` em buffer de 64 bytes zerado.

**Aceite:** frame estático com valores fixos reproduz a estrutura ASCII do log
original; comparação byte a byte contra as amostras da §4.1 passa.

---

### Fase 4 — Cadência por revolução · ⚠️ `Opus 5`

O ponto central da §8, e o que mexe perto de código sensível a tempo.

- Frame completo a cada **4 revoluções** → `240000 / RPM` ms.
- Frame `G` girando a cada **2 revoluções** → `120000 / RPM` ms.
- Divisores 4 e 2 como **constantes ajustáveis** (§11.2 avisa que o 2 só está
  sólido a 434 RPM).
- Engate no contador de voltas já existente (`Bal.RPM.ContadorVoltas`), **sem
  alterar** `CalcRPM()` nem a ISR de fase — apenas leitura.

**Aceite:** a coluna `(+ N ms)` do `hid_monitor.py` bate com `240000/RPM` em pelo
menos 3 patamares de rotação, com erro < 1%.

> **Risco.** Qualquer coisa que aumente latência em ISR pode degradar a aquisição
> do ADC. A emissão HID deve ficar no laço principal, não em interrupção.

---

### Fase 5 — Máquina de estados e ligação aos dados reais · `Sonnet 5`

- Implementar PARADO / ACELERANDO / MEDINDO com as transições da §9.
- Campo `E` do frame completo **espelha o último RPM emitido em `G`**.
- Tempo de assentamento ACELERANDO → MEDINDO como constante ajustável (§11.3).
- Desvio em [balance.c](Core/Src/balance.c) `SendBalDados()`: em modo HID, monta
  e envia o frame NK700 em vez da string `HBI:`/`HBG:`. **Sem tocar em nenhum
  cálculo** — só na formatação e no transporte de saída.
- Em modo HID, o caminho de comandos (`UsbCmd.Ok` / `ExecCmd`) fica inerte pelo
  USB, já que o host não envia nada (§11.1). A UART4 continua funcionando.

**Aceite:** com o eixo girando de verdade, a sequência de frames reproduz o
padrão dos logs originais, incluindo a transição parado → acelerando → medindo.

---

### Fase 6 — Validação contra o software oficial · ⚠️ `Opus 5`

- Rodar o `usb_sniffer.py` **elevado**, iniciar a captura **antes** de abrir o
  software oficial, para cobrir o instante da conexão — a ressalva que sobrou da
  §11.1.
- Confirmar que o software reconhece o aparelho e exibe amplitude, fase e RPM.
- Se recusar: os suspeitos, em ordem, são descritor (§11.5 — campos
  `bcdDevice`, `bDeviceSubClass`, `bcdHID`, `bCountryCode` não foram capturados) e
  o instante de conexão, **não** o protocolo de dados.

**Aceite:** software oficial NK700 opera com o STM32H723 como se fosse o aparelho
Teknikao.

---

### Fase 7 — Fechamento · `Haiku 4.5`

Documentação do modo HID no README, limpeza de código morto de depuração,
commit final e tag de versão.

---

## 4. Resumo dos modelos por fase

| Fase | Assunto | Modelo | Por quê |
|---|---|---|---|
| 0 | Preparação, leitura do pino | `Haiku 4.5` | Mecânico, baixo risco |
| **1** | **Enumeração USB e descritores** | ⚠️ **`Opus 5`** | Cirurgia no stack USB, classe ausente, alto risco |
| 2 | Heartbeat `G0.0` | `Sonnet 5` | Lógica contida, critério claro |
| 3 | Formatador de campos | `Sonnet 5` | Regras precisas mas locais |
| **4** | **Cadência por revolução** | ⚠️ **`Opus 5`** | Timing crítico, perto de ISR e da aquisição |
| 5 | Máquina de estados e dados reais | `Sonnet 5` | Integração guiada por especificação pronta |
| **6** | **Validação contra o software oficial** | ⚠️ **`Opus 5`** | Depuração aberta, sem roteiro |
| 7 | Fechamento | `Haiku 4.5` | Documentação e limpeza |

As fases marcadas com ⚠️ exigem **troca de modelo antes de começar**. O aviso será
dado explicitamente no início de cada uma delas.
