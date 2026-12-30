# 3. De uma linha de texto à tela

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/user-guide/index.md)

Uma tela apagada dá ainda menos pistas que um terminal em silêncio. O
programa iniciou? Conseguiu falar com a tela? O sensor de toque devolve
alguma coisa? Responda a essas perguntas separadamente antes de rodar uma
interface inteira. Mantenha o console RTT à vista.

## Escolha um programa por vez

Estes exemplos usam a **Witte Linum**. Execute os comandos em `ulmk/`, com
`ulmk_boards` e `ulmk_apps` ao lado. Siga o guia do BSP da Linum para as
dependências, a gravação e o canal 0 do RTT via J-Link. Os comandos **só
compilam**; cada um substitui `../build/ulipe-arm-witte_linum/ulmk`. Grave o
ELF correspondente antes de recompilar. Os sinais abaixo são critérios para
verificar na placa, não resultados de uma execução em hardware.

## Mostre uma cor uniforme

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_hello
```

[display_hello](../../../display_hello/src/root_thread.c) chama
`board_panel_init(info, BOARD_PANEL_DISPLAY)` para iniciar a tela e a luz de
fundo sem toque. A raiz mapeia a SDRAM com `display_fb_base()`. Como o LTDC
começa lendo o buffer 0, o programa preenche `display_fb(1u)` com
`DISPLAY_W × DISPLAY_H` pixels azuis RGB565 (`0x001F`). Antes de sair,
chama `display_present(pixels)`.

Procure `display_hello: PASS` **e** uma tela azul. A mensagem confirma as
chamadas, não a imagem física. Se o mapeamento falhar, rode `board_sdram_smoke`
no mesmo kit antes de investigar a renderização.

## Isole a entrada por toque

```bash
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component display_touch
```

[display_touch](../../../display_touch/src/root_thread.c) seleciona apenas
`BOARD_PANEL_TOUCH`. A tela e a luz de fundo ficam desligadas. Depois de
`display_touch: ready`, toque no painel e solte. Espere o estado inicial e,
depois, `press` e `release` só nas mudanças. Sem toque, o cliente bloqueia em
`touch_wait(0u, 0u)` até a próxima borda de descida. Durante o toque, dorme
20 ms entre chamadas de `touch_poll()` porque a interrupção não indica a
soltura. Um resultado negativo indica erro, não soltura.

## Junte as duas partes com o LVGL

```bash
git -C ../ulmk_apps submodule update --init -- deps/lvgl
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component lvgl_benchmark
```

A [raiz do benchmark](../../../lvgl_benchmark/src/root_thread.c) solicita
`BOARD_PANEL_DISPLAY | BOARD_PANEL_TOUCH` e atende pedidos de relógio por IPC.
A thread de renderização nasce com 128 KiB de pilha e permissão para mapear
a SDRAM, não os registradores do controlador. Ela mapeia os dois buffers e
o heap do LVGL em uma janela antes de iniciar o LVGL.

Acompanhe o [laço das cenas](../../../lvgl_benchmark/src/app_benchmark.c):

- `lvgl benchmark boot` aparece depois da partida bem-sucedida do painel.
- `lvgl init ok` antecede a configuração das interfaces de tela e entrada.
  Espere uma abertura seguida das cenas.
- `lvgl bench DONE scenes=…` resume as cenas válidas, a média de quadros por
  segundo e os tempos de renderização e envio. O laço de eventos continua.
  Não interprete `avg_cpu` como uso da CPU: a [função que informa o tempo ocioso](../../../lvgl_benchmark/src/port_tick.c)
  devolve sempre 100% nesta versão.

**Exercício.** Se a tela azul funcionar mas a partida conjunta falhar, rode
`display_touch` para isolar DMA, I2C e o sensor antes de depurar o LVGL.
Se faltou `lvgl.h`, confira a [dependência incluída no projeto](../../../deps/README.pt-BR.md).

A seguir: [Acompanhe o pedido no código](../developer-guide/index.md).
