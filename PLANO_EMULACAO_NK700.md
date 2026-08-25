# Plano: emular o Teknikao NK700 (USB HID) num STM32H723

Especificação de **dados, estrutura de frames e temporização** que o firmware do
STM32H723 deve reproduzir para que o software oficial NK700 o reconheça como se
fosse a unidade de medição Teknikao.

Escrito em 25/08/2026. Derivado de captura real do aparelho original.
Revisado em 25/08/2026: captura de barramento USB (não só do que o
`hid_monitor.py` mandava) durante uma sessão real do software oficial NK700
resolveu a lacuna 11.1 — ver essa seção e a nova linha em "Origem dos dados".

> **Escopo deste documento.** Aqui só há *o que* deve ser emitido, *com que
> formato* e *em que instante*. Não há código, nem rotinas, nem qualquer
> suposição sobre como o firmware atual do STM32H723 está organizado. A
> implementação é decidida por quem for aplicar este plano.

## Origem dos dados

| Fonte | O que forneceu |
|---|---|
| `hid_log_20260824_164637.txt` | 368 frames, eixo a ~433 RPM e parado |
| `hid_log_20260824_173136.txt` | 80 frames, 4 patamares de RPM (434 / 527 / 602 / 648) |
| Leitura direta do descritor via `hidapi` | Report descriptor real, 36 bytes |
| USB Device Tree Viewer (registrado no CLAUDE.md) | Descritores de device/interface/endpoint |
| `usb_sniff_20260825_113658.pcap` (via `usb_sniffer.py`, USBPcap+tshark) | Barramento USB inteiro, ~58 s, **com o software oficial NK700 rodando** — resolve a lacuna 11.1 |

Total analisado: **448 frames** de protocolo (387 do tipo `G`, 61 do tipo
completo) + **2410 frames de barramento USB bruto** da captura com o software
oficial (ver §11.1).

---

## 1. Identidade USB

O software oficial localiza o aparelho por VID/PID. Estes valores precisam ser
replicados exatamente, ou o software não o enxerga.

| Campo | Valor | Observação |
|---|---|---|
| `idVendor` | `0x04D8` | Microchip Technology |
| `idProduct` | `0xF1A5` | — |
| `bcdUSB` | `0x0110` | USB 1.1, **full speed** — o H723 deve enumerar em FS, não HS |
| `iManufacturer` → string | `Teknikao` | ASCII, sem acento |
| `iProduct` → string | `Balanceador NK700` | ASCII, sem acento |
| `iSerialNumber` | `0x00` | **Sem número de série.** Não inventar um |
| `bMaxPower` | 100 mA (`0x32`) | Bus powered |
| `bDeviceClass` | `0x00` | Classe definida na interface |

## 2. Interface e endpoints

| Campo | Valor |
|---|---|
| `bInterfaceClass` | `0x03` (HID) |
| `bInterfaceSubClass` | `0x00` (nenhum — não é boot device) |
| `bInterfaceProtocol` | `0x00` (nenhum) |
| `bNumEndpoints` | 2 |
| Endpoint IN | `0x81`, Interrupt, `wMaxPacketSize` 64, `bInterval` `0x0A` |
| Endpoint OUT | `0x01`, Interrupt, `wMaxPacketSize` 64, `bInterval` `0x0A` |

Usage exposto ao Windows: **Usage Page `0xFF00`, Usage `0x01`** (vendor-defined).
É por esse par que o `hidapi` e o software identificam a coleção correta.

## 3. Report descriptor — 36 bytes, exatos

Lidos do aparelho original:

```
06 00 FF 09 01 A1 01 19 01 29 08 15 80 25 7F 75 08
95 40 81 02 19 01 29 08 15 80 25 7F 75 08 95 40 91
02 C0
```

Decodificado:

| Bytes | Item | Significado |
|---|---|---|
| `06 00 FF` | Usage Page | Vendor-Defined `0xFF00` |
| `09 01` | Usage | `0x01` |
| `A1 01` | Collection | Application |
| `19 01` / `29 08` | Usage Min / Max | 1 a 8 |
| `15 80` / `25 7F` | Logical Min / Max | **−128 a 127 (com sinal)** |
| `75 08` | Report Size | 8 bits |
| `95 40` | Report Count | 64 |
| `81 02` | **Input** | Data, Var, Abs — 64 bytes |
| `19 01` / `29 08` / `15 80` / `25 7F` / `75 08` / `95 40` | (repetidos) | idem para saída |
| `91 02` | **Output** | Data, Var, Abs — 64 bytes |
| `C0` | End Collection | — |

Consequências:

- **Não há Report IDs.** O primeiro byte do relatório já é dado útil.
- IN e OUT têm 64 bytes cada.
- O `Logical Minimum` é `0x80` (−128), ou seja, o campo é declarado com sinal.
  Isso não afeta o conteúdo — o payload é ASCII — mas faz parte do clone fiel.

> **Divergência corrigida:** o CLAUDE.md registra `wDescriptorLength = 0x0020`
> (32 bytes). A leitura direta do aparelho devolveu **36 bytes** (`0x0024`).
> Vale o valor lido do aparelho.

---

## 4. Estrutura dos frames

Todo relatório IN tem **exatamente 64 bytes**. O conteúdo é **texto ASCII**, não
binário. Cada campo é `<letra maiúscula><valor decimal em ASCII>` terminado por
**`0x0D` (CR)**.

- **Não existe `0x0A` (LF) em lugar nenhum.** Verificado nos 448 frames.
- O separador e o terminador são o mesmo byte: `0x0D`.
- O restante dos 64 bytes é preenchido com `0x00`.

Existem **dois tipos de frame**, distinguidos pelo primeiro byte.

### 4.1 Frame completo de medição — começa com `'A'` (`0x41`)

Sequência fixa de 6 campos, sempre nesta ordem:

| Ordem | Tag | Byte | Grandeza |
|---|---|---|---|
| 1 | `A` | `0x41` | Amplitude do plano A |
| 2 | `B` | `0x42` | Fase do plano A |
| 3 | `C` | `0x43` | Amplitude do plano B |
| 4 | `D` | `0x44` | Fase do plano B |
| 5 | `E` | `0x45` | RPM |
| 6 | `S` | `0x53` | Bloco constante (ver §6) |

Exemplo real (frame de 16:34:43.110, log 1), com offsets absolutos:

```
off  hex                                  ascii
 0   41 32 35 2E 34 37 0D                 A 2 5 . 4 7 CR      -> A = 25.47
 7   42 33 31 33 0D                       B 3 1 3 CR          -> B = 313
12   43 31 34 2E 39 37 0D                 C 1 4 . 9 7 CR      -> C = 14.97
19   44 32 37 30 0D                       D 2 7 0 CR          -> D = 270
24   45 34 33 33 2E 34 0D                 E 4 3 3 . 4 CR      -> E = 433.4
31   53 37 48 4F 01 01 08 0D              S 7 H O . . . CR    -> constante
39   00 00 ... 00  (25 bytes)             preenchimento
```

Como os campos têm largura variável, os offsets se deslocam. O comprimento do
conteúdo observado ficou entre **35 e 39 bytes**; o **máximo teórico é 39**
(5+3+5+3+5 caracteres de valor + 5 tags + 5 CR + bloco `S` de 8). Sempre cabe
folgado nos 64 bytes.

### 4.2 Frame de tacômetro — começa com `'G'` (`0x47`)

Um único campo: RPM instantâneo.

```
off  hex                          ascii
 0   47 34 33 34 2E 31 0D         G 4 3 4 . 1 CR   -> 434.1 RPM
 7   00 00 ... 00  (57 bytes)     preenchimento

off  hex                          ascii
 0   47 30 2E 30 0D               G 0 . 0 CR       -> eixo parado
 5   00 00 ... 00  (59 bytes)     preenchimento
```

O valor de `G` usa exatamente o mesmo formato do campo `E`.

---

## 5. Regras de formatação dos valores

Todas verificadas contra os 448 frames, sem exceção.

| Tag(s) | Regra | Largura | Faixa observada |
|---|---|---|---|
| `A`, `C` | **2 casas decimais se valor < 100; 1 casa decimal se ≥ 100** | 4 a 5 chars | 3,88 a 106,90 |
| `B`, `D` | Inteiro, **sem zeros à esquerda**, sem sinal | 1 a 3 chars | 3 a 360 |
| `E`, `G` | **Sempre 1 casa decimal**, inclusive `0.0` | 3 a 5 chars | 0,0 a 649,8 |

Pontos que importam na hora de gerar as strings:

- **Separador decimal é o ponto `.` (`0x2E`)**, nunca vírgula. (O log RTF do
  software oficial mostra vírgula, mas isso é formatação de tela do PC — no fio
  é ponto.)
- A regra de amplitude existe para **limitar o campo a 5 caracteres**: `25.47`,
  `9.10`, `97.96`, `106.9`, `101.9`. Um valor ≥ 100 perde uma casa decimal.
- Fase é inteira e inclui os extremos: `3`, `7`, `10`, `360` aparecem. A faixa
  é 0–360 (360 é emitido, não normalizado para 0).
- Nenhum campo é alinhado ou preenchido com espaços/zeros. `B7` e `B313` são
  ambos válidos, com 2 e 4 bytes respectivamente.

## 6. Bloco `S` — constante literal

Presente em **todos os 61** frames completos, com **uma única variante**:

```
53 37 48 4F 01 01 08 0D
'S' '7' 'H' 'O' 0x01 0x01 0x08 CR
```

Note que os três bytes após `"S7HO"` são **binários**, não ASCII: `0x01 0x01
0x08`. Provavelmente versão ou flags de status; o significado não foi
determinado. Como é invariante, deve ser emitido **literalmente, byte a byte**.

Não aparece nos frames `G`.

## 7. Preenchimento dos 64 bytes

O aparelho original mantém um buffer de 64 bytes **persistente** e sobrescreve
apenas o início a cada frame, deixando lixo do frame anterior na cauda. Isso
aparece no log como:

```
G433.6␀360␍C7.09␍D163␍E433.8␍S7HO...   <- cauda é resto do frame completo anterior
```

**Recomendação para a emulação: zerar os 64 bytes inteiros a cada frame.**

Justificativa: nos primeiros frames após a conexão, quando o buffer do aparelho
original ainda estava limpo, ele emitiu `G0.0␍` seguido de 59 bytes `0x00` — e o
software oficial funciona nessa condição. Frames completos com cauda zerada
também ocorrem em maioria. Ou seja, **o software tolera cauda limpa**, e zerar
elimina ambiguidade de parsing. A cauda suja é artefato, não protocolo.

---

## 8. Temporização — a taxa é por revolução, não por relógio

Este é o ponto central e foi verificado em 4 patamares de RPM.

### 8.1 Frame completo: **a cada 4 revoluções do eixo**

```
período_ms = 240000 / RPM
```

| RPM medido | Período medido | Previsto (240000/RPM) | Revoluções |
|---|---|---|---|
| 434,0 | 552 ms | 553 ms | 3,99 |
| 434,6 | 552 ms | 552 ms | 4,00 |
| 526,6 | 456 ms | 456 ms | 4,00 |
| 602,4 | 400 ms | 398 ms | 4,02 |
| 648,2 | 368 ms | 370 ms | 3,98 |

Erro abaixo de 1% em todos os casos. O valor 4 é constante de firmware — é a
janela de média síncrona do balanceador.

### 8.2 Frame `G` com eixo girando: **a cada 2 revoluções**

```
período_ms = 120000 / RPM
```

Confirmado no patamar de 434 RPM nos **dois** logs: 22 amostras, 280 ms medianos
contra 276 ms previstos → **2,03 revoluções**.

> **Ressalva.** Nos patamares de 527/602/648 RPM os frames `G` foram esparsos
> (n=4 cada) e os intervalos deram 9 a 11 revoluções, contaminados pelas
> transições de rotação. A regra de 2 revoluções está sólida só a 434 RPM.
> Ver §11.

### 8.3 Frame `G` com eixo parado: **período fixo de 2192 ms**

Único tempo verdadeiramente fixo do protocolo. 332 amostras, mediana **2192 ms**
(valores alternando entre 2184 e 2192). Emitido continuamente enquanto o eixo
estiver parado, com o valor `G0.0`.

### 8.4 Quantização de 8 ms — ignorar

96% dos intervalos medidos são múltiplos exatos de 8 ms. Isso é artefato do lado
do host (polling do Windows/hidapi sobre um endpoint com `bInterval` 10 ms), não
comportamento do aparelho. **Não tentar reproduzir.**

## 9. Máquina de estados de transmissão

| Estado | Condição de entrada | O que emite | Período |
|---|---|---|---|
| **PARADO** | RPM = 0 | `G0.0␍` | 2192 ms fixo |
| **ACELERANDO** | RPM passa a ≠ 0 | `G<rpm>␍` | 120000 / RPM (2 rev) |
| **MEDINDO** | medição estabilizada | `A..B..C..D..E..S␍` | 240000 / RPM (4 rev) |

Transições observadas nos logs:

- **PARADO → ACELERANDO:** imediata, assim que o sensor óptico acusa rotação. O
  primeiro valor de `G` já vem próximo do RPM real (ex.: `G280.3` subindo para
  `G443.9` em 464 ms).
- **ACELERANDO → MEDINDO:** houve um intervalo de **4 a 12 segundos** entre o
  primeiro `G` com RPM ≠ 0 e o primeiro frame completo. Esse tempo **não foi
  caracterizado com precisão** (ver §11); tratar como constante ajustável.
- **MEDINDO → PARADO:** ao parar o eixo, volta a emitir `G0.0` e assume o
  período de 2192 ms em poucos segundos.
- Durante **MEDINDO**, frames `G` avulsos ainda aparecem intercalados,
  tipicamente quando o sensor óptico dá uma leitura espúria (ex.: um `G0.0`
  isolado 32–48 ms depois de um frame válido, seguido de retomada normal).

O campo `E` do frame completo **espelha o último valor de RPM emitido em `G`**.
Verificado em todas as transições dos logs.

## 10. Faixas plausíveis para dados sintéticos

Caso o firmware precise gerar valores de teste antes de ter sensores reais:

| Grandeza | Faixa observada | Comportamento no log |
|---|---|---|
| Amplitude A (`A`) | 9,10 a 85,74 | varia muito frame a frame, sem suavização |
| Amplitude B (`C`) | 3,88 a 106,90 | idem |
| Fase A (`B`) | 3 a 360 | percorre toda a volta, sem continuidade óbvia |
| Fase B (`D`) | 7 a 360 | idem |
| RPM (`E`, `G`) | 0,0 a 649,8 | ruído de ±1,5 RPM em torno do patamar |

O ruído de RPM em regime é pequeno: no patamar de 602, os valores foram 600,7 a
603,4. Amplitude e fase, ao contrário, saltam bastante entre frames consecutivos
— não são suavizadas pelo aparelho.

---

## 11. Lacunas conhecidas e riscos

Ordenadas por impacto sobre o sucesso da emulação.

### 11.1 RESOLVIDA — o software oficial não manda nada ao aparelho

Esta era a lacuna crítica: os primeiros 448 frames vieram do `hid_monitor.py`
em modo somente leitura, que só prova que o *aparelho* transmite sozinho —
nunca provou o que o *software oficial* faz no sentido host → device.

**Como foi fechada.** Construímos `usb_sniffer.py`
(`C:\Users\ferna\Desktop\HidMonitor\usb_sniffer.py`), que captura o barramento
USB inteiro com `USBPcapCMD.exe` e decodifica com `tshark` — um driver de
filtro abaixo de toda a pilha, que enxerga qualquer transferência de qualquer
programa, não só o que o nosso próprio Python manda. Com ele, capturamos
`usb_sniff_20260825_113658.pcap`: **~58 segundos com o software oficial NK700
aberto e uma medição real em andamento** (RPM caindo de 648,0 para 540,6 ao
longo da captura — a roda estava girando e desacelerando de verdade, não é
captura ociosa).

**Resultado, verificado de duas formas independentes** (pelo script e por uma
varredura direta do `.pcap` sem depender dos filtros do script):

- 2410 frames de barramento no total, 10 dispositivos USB diferentes no mesmo
  hub (mouse, teclado sem fio, controlador de LED, o NK700, etc.).
- O NK700 (`device_address=8` nesta sessão) mandou **160 transferências
  Interrupt IN** — só leitura espontânea, no formato já documentado.
- **Zero transferências host → device reais**, de qualquer tipo (Interrupt,
  Control, Bulk), qualquer tamanho, em **qualquer um dos 10 dispositivos** —
  não só o NK700. Os únicos quadros de Controle presentes (60 no total, 6 por
  dispositivo) são **sintéticos**: o `--inject-descriptors` do USBPcap injeta
  um "retrato" dos descritores de dispositivos já conectados, marcado com
  `IRP ID = 0x0000000000000000`; os 60 quadros de Controle têm esse marcador
  zerado, ou seja, nenhum deles é tráfego real que passou pelo fio.
- Em particular, checamos especificamente **relatórios do tipo Feature**
  (`SET_REPORT`/`SET_FEATURE` via transferência de Controle no EP0) — o único
  canal HID que não passa pela interrupt OUT documentada no descritor. Também
  zero.

**Conclusão prática: o firmware do STM32H723 não precisa processar nada que
chegue pelo endpoint OUT.** Ele só precisa transmitir pelo endpoint IN, na
estrutura e temporização das seções 4 a 9. O endpoint OUT ainda deve **existir**
no descritor (§2) — removê-lo mudaria a enumeração USB — mas o firmware não
precisa ler nem reagir a nada que chegue nele.

**Ressalva pequena que sobra.** A captura começou com a medição *já em
andamento* (RPM em 648 já no primeiro frame, t=0,9 s) — ou seja, **o instante
de abrir o software / o software se conectar ao aparelho não está coberto**.
Não dá pra descartar 100% um comando único de handshake/inicialização nesse
momento específico. Para fechar isso por completo: rodar
`usb_sniffer.py --duracao 120` (elevado) e só *depois* abrir o software oficial
e clicar em conectar/iniciar, capturando a abertura inteira. Risco baixo — se
existisse um handshake obrigatório, seria estranho o resto do plano (releitura
constante, sem qualquer resposta de status) funcionar tão bem só com
transmissão espontânea — mas fica registrado como pendência de baixo custo
para fechar antes de considerar o protocolo 100% coberto.

### 11.2 Cadência dos frames `G` com eixo girando

Sólida a 434 RPM (2 revoluções); não confirmada nos demais patamares. Se o
software usar os `G` para atualizar o mostrador de RPM, um período errado causa
mostrador lento ou nervoso, mas provavelmente não impede o reconhecimento.
Recomenda-se deixar o divisor (2) como constante ajustável.

### 11.3 Tempo de assentamento ACELERANDO → MEDINDO

Observado entre 4 e 12 s, mas ambas as medições foram poluídas por lacunas
grandes no log (6632 ms e 4144 ms) que podem ter sido do operador, do aparelho
ou do host. Não confiável. Deixar como constante ajustável e verificar contra o
software.

### 11.4 Significado do bloco `S`

`"S7HO" + 0x01 0x01 0x08` é constante nas 61 amostras, mas todas vêm de um único
aparelho, numa única versão de firmware, em uma única condição de operação. É
possível que os bytes binários codifiquem estado (canal ativo, faixa, unidade) e
que o software reaja a variações. Com os dados disponíveis, emitir literalmente
é a única opção defensável.

### 11.5 Descritores não verificados byte a byte

Device descriptor, configuration descriptor e string descriptors vieram da
leitura do USB Device Tree Viewer registrada no CLAUDE.md, não de um dump binário
bruto. Os campos da §1 e §2 estão corretos, mas campos não listados
(`bcdDevice`, `bDeviceSubClass`, `bcdHID`, `bCountryCode`) não foram capturados.
Se o software for exigente, vale dumpar tudo com USBPcap durante a enumeração.

---

## 12. Ordem sugerida de implementação

Com a §11.1 resolvida, o firmware é **só transmissor** — não precisa de
nenhuma lógica de recepção/parsing no endpoint OUT (só precisa continuar
existindo no descritor, §2). Isso simplifica a ordem:

1. **Enumeração.** Descritores da §1, §2 e §3. Critério de sucesso: `python
   diagnostico.py` lista o STM32 como `04D8:F1A5`, `Balanceador NK700`, usage
   `FF00:0001`, e o report descriptor lido bate byte a byte com a §3.
2. **Frame `G0.0` parado.** Só o heartbeat de 2192 ms. Critério: o
   `hid_monitor.py` mostra `G0.0` com delta de ~2192 ms, indistinguível do log
   original.
3. **Frame completo estático.** Emitir valores fixos com o bloco `S` correto, a
   4 revoluções de um RPM simulado. Critério: o ASCII no `hid_monitor.py` é
   idêntico em estrutura ao log original.
4. **Máquina de estados da §9** com RPM simulado variável.
5. **Teste contra o software oficial NK700.** Com a §11.1 resolvida, a
   expectativa é reconhecimento direto, sem handshake a implementar. Se o
   software recusar o aparelho mesmo assim, o primeiro suspeito volta a ser
   descritor (§11.5) ou o instante de conexão (ressalva da §11.1), não o
   protocolo de dados em si.
6. **Ligar os sensores reais.**

## 13. Como validar cada etapa

O `hid_monitor.py` deste repositório já serve de bancada:

- **Comparação de estrutura:** a coluna ASCII do log deve reproduzir os padrões
  `A25.47.B313.C14.97.D270.E433.4.S7HO...` e `G434.1...`.
- **Comparação de temporização:** a coluna `(+ N ms)` deve bater com
  `240000/RPM` para frames completos e 2192 ms para `G0.0` parado.
- **Comparação byte a byte:** gravar CSV (`timestamp_unix;hex`) e comparar com os
  logs originais em `C:\Users\ferna\OneDrive\Documentos\`.
- **Regressão de formato:** os logs originais dos dois arquivos citados na seção
  "Origem dos dados" servem de referência fixa.
- **Validação contra o software oficial (etapa 5):** usar `usb_sniffer.py`
  (elevado) em vez do `hid_monitor.py` para essa etapa — ele captura o
  barramento inteiro, então mostra tanto os frames que o STM32 emulado manda
  quanto qualquer coisa que o software oficial mande de volta, fechando o
  ciclo de verificação da §11.1 com o hardware novo.

Manter o modo **somente leitura** do `hid_monitor.py` ligado durante os testes,
salvo quando o objetivo for exatamente exercitar o endpoint OUT.
