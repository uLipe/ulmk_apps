# 3. De uma linha de texto à tela

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/user-guide/index.md)

Uma tela apagada dá ainda menos pistas que um terminal em silêncio. O
programa iniciou? Conseguiu falar com a tela? O sensor de toque devolve
alguma coisa? Responda a essas perguntas separadamente antes de rodar uma
interface inteira. Mantenha o console RTT à vista.

## Escolha um programa por vez

Estes exemplos usam a **Witte Linum**. Execute os comandos em `ulmk/`, com
`ulmk_boards`, `ulmk_apps` e `ulmk_userspace_drivers` ao lado.
Use Python 3 e Docker. Prepare os headers da placa e o RTT primeiro com
`../ulmk_boards/witte_linum/deps/fetch.sh`. Cada raiz chama
`ulmk_device_manager_init(info)` uma vez. Siga o guia do BSP da Linum para
gravação e o canal 0 do RTT via J-Link. Os comandos **só compilam**; cada
um substitui `../build/ulipe-arm-witte_linum/ulmk`. Grave o ELF correspondente
antes de recompilar. Os sinais abaixo são critérios para verificar na placa,
não resultados de uma execução em hardware.

## Mostre uma cor uniforme

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_hello
```

`display_hello` seleciona `screen0` e sua dependência de luz de fundo, sem
toque. Na raiz de `display_hello/src/root_thread.c` só ela escreve.
Abrir o caminho identifica o dispositivo; o mapeamento dá a esta thread
acesso a dois buffers RGB565. Um pixel ocupa dois bytes. Só o buffer de
**fundo** é seguro para pintar; o painel lê o outro.

<!-- example: display_hello/src/root_thread.c -->
```c
/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/screen.h>
#include "board_console.h"

#define RGB565_BLUE	0x001Fu

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_dev_t screen;
	ulmk_screen_buffers_t buffers;
	uint16_t *pixels;
	uint32_t i;
	int rc;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	board_console_puts("display_hello (ulmk_apps)\r\n");
	rc = ulmk_device_open("/dev/screen0", &screen);
	if (rc == ULMK_OK) {
		rc = ulmk_screen_map(&screen, &buffers);
	}
	if (rc != ULMK_OK) {
		board_console_printf("display map failed err=%d\r\n", rc);
		ulmk_thread_exit();
	}

	if (ulmk_screen_back(&screen, &buffers, &pixels) != ULMK_OK) {
		board_console_puts("display back buffer unavailable\r\n");
		ulmk_thread_exit();
	}
	for (i = 0u; i < buffers.frame_bytes / sizeof(*pixels); i++) {
		pixels[i] = RGB565_BLUE;
	}
	if (ulmk_screen_present(&screen) != ULMK_OK) {
		board_console_puts("disp present failed\r\n");
		ulmk_thread_exit();
	}
	board_console_puts("display_hello: PASS\r\n");
	ulmk_thread_exit();
}
```

Para um segundo quadro, mantenha o mapeamento e peça de novo o buffer de
fundo depois da apresentação. Nunca continue escrevendo pelo ponteiro
anterior. Serialize os escritores no quadro inteiro. Se a apresentação
falhar, pare de usar **os dois** buffers até reiniciar a tela. O exemplo
encerra; recarregue a imagem para tentar de novo.

Procure `display_hello: PASS` **e** um campo azul. A mensagem confirma as
chamadas, não o que apareceu no painel. `display map failed` cobre abertura
e mapeamento: confira o perfil e o caminho para `ULMK_ESRCH`, o suporte a
DIRECT RGB565 para `ULMK_ENOTSUP` e o acesso à memória compartilhada para
`ULMK_ENOMEM`. Rode `board_sdram_smoke` no mesmo kit antes de depurar a
renderização. Para conferir a ordem das cores, troque `0x001Fu` por
`0xF800u`, recompile e recarregue: espere vermelho com a mesma linha de
sucesso. Restaure o azul depois.

## Isole a entrada por toque

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_touch
```

`display_touch` seleciona apenas
`input0` e abre `/dev/input0`. A tela e a luz de fundo ficam desligadas.
Depois de `display_touch: ready`, toque no painel e solte. Espere o estado
inicial e, depois, `press` e `release` só nas mudanças. O cliente espera
entrada enquanto está solto e dorme 20 ms entre amostras enquanto pressiona.
Um erro não indica soltura. Use um `ulmk_input_t` zerado por consumidor.
`ulmk_input_read` devolve **um evento** (`1`), nenhuma mudança (`0`) ou
um erro (negativo). Só `1` torna `event` utilizável. Drene eventos até
`ULMK_INPUT_SYNC` antes de reportar uma mudança ou esperar de novo.

<!-- example: display_touch/src/root_thread.c -->
```c
/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <ulmk/microkernel.h>
#include <ulmk/input.h>
#include "board_console.h"

#define TOUCH_SAMPLE_MS	20u

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	ulmk_input_t input = {0};
	ulmk_input_event_t event;
	int rc;
	int state = -1;
	int last_state = -1;

	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	rc = ulmk_device_open("/dev/input0", &input.dev);
	if (rc != ULMK_OK) {
		board_console_printf("touch open err=%d\r\n", rc);
		ulmk_thread_exit();
	}
	board_console_puts("display_touch: ready\r\n");
	rc = ulmk_input_read(&input, &event);
	while (rc >= 0) {
		if (rc == 1 && event.type != ULMK_INPUT_SYNC) {
			if (event.type == ULMK_INPUT_KEY && event.code == ULMK_INPUT_KEY_TOUCH) {
				state = event.value;
			}
			rc = ulmk_input_read(&input, &event);
			continue;
		}
		if (state != last_state) {
			last_state = state;
			board_console_puts(state ? "press\r\n" : "release\r\n");
		}
		if (!state) {
			rc = ulmk_input_wait(&input, &event, 0u);
			if (rc != ULMK_ESRCH) {
				continue;
			}
			/* A short contact may already be gone after wakeup. */
		} else {
			rc = ulmk_sleep_ms(TOUCH_SAMPLE_MS);
			if (rc != ULMK_OK) {
				break;
			}
		}
		rc = ulmk_input_read(&input, &event);
	}
	board_console_printf("touch sample err=%d\r\n", rc);
	ulmk_thread_exit();
}
```

A espera com `0u` não tem prazo. O primeiro evento dela pertence ao mesmo
laço; não o descarte. Um toque curto pode já ter sumido ao acordar
(`ULMK_ESRCH`): amostre de novo. Outros erros encerram esta demo. Para
coordenadas, mantenha X, Y e a tecla de toque juntos como no
[callback do LVGL](../../../deps/README.pt-BR.md#encontre-o-trecho-que-você-quer-mudar).
Ao reutilizar um trabalhador para outro dispositivo, termine o trabalho
pendente e confira `ulmk_device_close(&input.dev)` antes de descartar o
estado.

## Junte as duas partes com o LVGL

```bash
git -C ../ulmk_apps submodule update --init -- deps/lvgl
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component lvgl_benchmark
```

A raiz do benchmark pede
`screen0 input0`. Ela atende o relógio por IPC.
A thread de renderização nasce com 128 KiB de pilha e permissão para mapear
a SDRAM, não os registradores do controlador. Ela mapeia os dois buffers e
o heap do LVGL em uma janela antes de iniciar o LVGL.

Acompanhe as mensagens de partida nesta ordem:

- `lvgl benchmark boot` aparece depois da partida bem-sucedida do painel.
- `lvgl init ok` antecede a configuração das interfaces de tela e entrada.
  Espere uma abertura seguida das cenas.
- `lvgl bench DONE scenes=…` resume as cenas válidas, a média de quadros por
  segundo e os tempos de renderização e envio. O laço de eventos continua.
  Não interprete `avg_cpu` como uso da CPU: o callback de ociosidade
  devolve sempre 100% nesta versão.

**Exercício.** Se a tela azul funcionar mas a partida conjunta falhar, rode
`display_touch` para isolar DMA, I2C e o sensor antes de depurar o LVGL.
Se faltou `lvgl.h`, confira a [dependência incluída no projeto](../../../deps/README.pt-BR.md).

A seguir: [Acompanhe o pedido no código](../developer-guide/index.md).

## Referência

- [display_hello](../../../display_hello/src/root_thread.c) · [display_touch](../../../display_touch/src/root_thread.c)
- [Raiz do benchmark](../../../lvgl_benchmark/src/root_thread.c) · [Cenas](../../../lvgl_benchmark/src/app_benchmark.c) · [Relógio e ociosidade](../../../lvgl_benchmark/src/port_tick.c)
