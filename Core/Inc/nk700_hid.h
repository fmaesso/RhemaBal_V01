/*
 * nk700_hid.h
 *
 * Modo de operação USB: HID NK700 vs CDC+MSC padrão.
 * Lido do pino MODE_PIN (PB10) no boot.
 *
 * MODE_PIN baixo (0)  → modo HID (clone estrito NK700)
 * MODE_PIN alto  (1)  → modo CDC+MSC (padrão, pull-up interno)
 *
 *  Created on: Aug 25, 2026
 *      Author: fmaes
 */

#ifndef INC_NK700_HID_H_
#define INC_NK700_HID_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/**
 * Modo de operação USB
 */
typedef enum {
	USB_MODE_CDC_MSC = 0,  /* Padrão: CDC ACM + MSC */
	USB_MODE_HID_NK700 = 1 /* Clone estrito NK700 */
} usb_mode_t;

/**
 * Variável global de modo, lida do MODE_PIN no boot
 */
extern usb_mode_t g_usb_mode;

/**
 * Inicializa o modo a partir do pino MODE_PIN
 * Deve ser chamada após MX_GPIO_Init() e antes de MX_USB_DEVICE_Init()
 */
void nk700_hid_init(void);

/**
 * Inicializa a pilha USB conforme o modo lido por nk700_hid_init():
 *
 *  - USB_MODE_CDC_MSC   → delega para MX_USB_DEVICE_Init() (composite intocado)
 *  - USB_MODE_HID_NK700 → registra a classe HID autônoma, interface única
 *
 * Substitui a chamada direta a MX_USB_DEVICE_Init() em main.c. Existe para que
 * nenhum arquivo gerado pelo CubeMX precise ser modificado.
 */
void nk700_usb_device_init(void);

/**
 * Fase 2 — tarefa periódica do modo HID NK700.
 *
 * Chamada a partir de TimerTask() (Core/Src/rhemabal.c), no bloco de 10 ms
 * que já existe. Não faz nada se g_usb_mode != USB_MODE_HID_NK700.
 *
 * Responsabilidade: iniciar o balanceamento e manter o heartbeat G — G0.0
 * periódico fixo com o eixo parado (§8.3), G<rpm> só quando o valor
 * calculado mudar de fato com o eixo girando (§8.2). O frame completo
 * continua responsabilidade exclusiva de nk700_hid_on_bal_data(), por
 * evento; as duas funções não compartilham estado.
 *
 *  - Auto-start: na primeira vez que a USB estiver configurada, emula o
 *    recebimento do comando "HBT;100" (chama ExecCmd literalmente), porque
 *    o modo HID não tem canal de comando de onde esse start viria (§11.1:
 *    o software oficial nunca escreve no endpoint OUT).
 *  - Heartbeat G contínuo (parado ou girando): fecha a janela de silêncio
 *    entre "eixo começou a girar" e "primeiro frame completo pronto" —
 *    confirmado por log real (26/08/2026): o aparelho original nunca fica
 *    mais de ~1 s mudo, e um clone que fica mudo por vários segundos nessa
 *    janela faz o software oficial soltar um aviso genérico de inatividade.
 *  - Girando, manda só quando o RPM muda (não por tempo fixo): a fonte,
 *    Bal.RPM.RPMCalc, só é recalculada 1x/s — mandar mais rápido que isso
 *    só repetiria o mesmo número, o que o aparelho original nunca faz
 *    (confirmado pelo mesmo log).
 *  - Endpoint ocupado no instante do heartbeat → o tick é descartado, sem
 *    retentativa.
 */
void nk700_hid_task(void);

/**
 * Fase 2 — chamada de dentro de SendBalDados() (Core/Src/balance.c) quando
 * g_usb_mode == USB_MODE_HID_NK700, no lugar do envio HBI:/HBG: por
 * printf/CDC. Dona exclusiva do frame completo A..B..C..D..E..S (§4.1): não
 * recalcula nada, só lê Bal.AmpliValidoSmt[]/FaseValidaSmt[]/RPMMedia (já
 * calculados por RunBalanco()) e entrega no endpoint IN, esperando por um
 * teto curto se o endpoint estiver ocupado.
 *
 * @param i  mesmo parâmetro recebido por SendBalDados(); não é usado aqui
 *           porque em modo HID o firmware roda sempre com RodandoModo == 3
 *           (auto-start acima), então só o caminho de 2 canais é possível.
 */
void nk700_hid_on_bal_data(uint8_t i);

#ifdef __cplusplus
}
#endif

#endif /* INC_NK700_HID_H_ */
