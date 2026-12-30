# 5. Leve uma aplicação para outra plataforma

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/porting/index.md)

O mesmo código imprime rodadas em um sistema e fica em silêncio em outro.
Comece pela menor pergunta possível: uma thread de usuário consegue imprimir
alguma coisa? Acrescente um serviço por vez. O contrato da placa permite que
a aplicação peça um resultado sem conhecer os registradores do periférico.
O acordo vale para o código-fonte; recompile para cada alvo.

## Garanta a saída de texto e a temporização

Comece com [silicon_baseline](../../../silicon/silicon_baseline/src/root_thread.c).
Ele chama `board_console_start(info)` diretamente, cria uma thread de usuário
e imprime uma saudação seguida de `SILICON_BASELINE: PASS`. Não depende do
temporizador da placa. Quando isso funcionar, use a [root do ping_pong](../../../ping_pong/src/root_thread.c)
para verificar a inicialização dos dois serviços juntos.

| Necessidade da aplicação | O que o BSP deve fornecer |
| --- | --- |
| Iniciar os serviços pela root | `board_services_init(info)` prepara o console e a temporização antes de os clientes rodarem. |
| Imprimir | `board_console_puts` e `board_console_putc` enviam texto ao servidor de console. O LVGL e a malha de IPC também usam `board_console_printf`. |
| Esperar | `board_timer_start(info)` prepara o relógio; `board_timer_sleep_us(us)` bloqueia quem chamou. A unidade do argumento não garante resolução de microssegundos. |
| Medir um intervalo | `board_timer_now_ticks()` lê um contador contínuo; `board_timer_ticks_to_ns(delta)` converte a diferença com base na frequência desse contador. |
| Avançar a interface | Na Linum o [relógio do LVGL](../../../lvgl_benchmark/src/port_tick.c) pede milissegundos à raiz por IPC. Só a raiz lê TIM2. |

Imprimir e dormir não bastam para saber se o relógio serve para medições.
No `qemu_tc3xx` do tutorial, por exemplo, a espera funciona, mas a leitura
de ticks devolve zero. No RISC-V virt, a fonte é o `mtime` do CLINT. O
[programa de estresse](../../../silicon/silicon_stress/src/root_thread.c)
também precisa das frequências, de símbolos do linker e de `ulmk_board_hil_mark`.
Confira no caso escolhido se há outras funções, fontes de interrupção ou
regiões de memória necessárias.

Se o temporizador usar um comparador de hardware, inicie o servidor a partir
da root. O cliente envia a duração e bloqueia. O servidor arma o comparador,
espera a notificação de interrupção, limpa a condição no dispositivo,
confirma o atendimento da interrupção e responde. A notificação transporta
bits de evento, não o pedido inteiro. Se a espera do kernel já tiver a
resolução necessária, use-a diretamente. Nenhuma das opções exige espera ativa.

## Migre dos caminhos de dispositivo para IPC nativo

TC275 Lite e Witte Linum não registram mais drivers físicos no Device Manager
(DM). Não há opção de compatibilidade. O BSP da ESP32-P4 foi retirado; os
exemplos gráficos agora usam a Linum com SDRAM.

1. Remova `ulmk_device_manager` e `ulmk_device_classes` do `REQUIRES` do
   componente nativo, como em [display_hello](../../../display_hello/CMakeLists.txt).
   Elimine o registro de `board_devices`, `ulmk_open()` e os handles `ulmk_dev_t`.
   Inclua só cabeçalhos públicos dos serviços e drivers. Faça um build limpo
   com o BSP correspondente. Não importe codecs privados nem HAL do fabricante.
2. No TC275, retire o sufixo `_dm` das demos de ADC, CAN, PWM e GPIO. Chame
   `board_services_start(info)` uma vez na raiz. A função já inicia o GPIO.
   Inicie os controladores opcionais com `adc_init`, `can_init` ou `pwm_init`
   e verifique `ULMK_TID_INVALID` antes de iniciar clientes. Confira o status
   de cada operação, por exemplo `adc_read(0u, &raw)` antes de usar `raw`.
3. Na Linum, use `board_panel_init(info, flags)` **no lugar** da inicialização
   geral de serviços. Selecione só a cadeia necessária na tabela. Confira
   `ULMK_OK` antes de iniciar as threads. Não repita uma partida parcial. Os
   clientes continuam usando IPC; o MMIO fica no servidor do controlador.

| Aplicação | Flags e operações nativas |
|---|---|
| [display_hello](../../../display_hello/src/root_thread.c) | `BOARD_PANEL_DISPLAY` verifica a SDRAM e inicia tela e luz de fundo por PWM. Use `display_fb_base()`, `display_fb(1u)` e `display_present()`. |
| [display_touch](../../../display_touch/src/root_thread.c) | `BOARD_PANEL_TOUCH` inicia a cadeia DMA, I2C e toque. `touch_poll()` retorna `1` com coordenadas, `0` ao soltar ou erro negativo. Use `touch_wait` para uma borda e confira o resultado de `touch_read_xy` para ler coordenadas. |
| [lvgl_benchmark](../../../lvgl_benchmark/src/root_thread.c) | Combine as flags em uma chamada. Dê à thread de renderização `ULMK_CAP_MAP_SHARED` e o recurso SDRAM na criação. Ela não precisa de acesso a registradores. |

## Confira a imagem na memória

Mapeie a SDRAM uma vez com `display_fb_base()` **na thread que desenha**.
Confira se o retorno é `NULL` antes de usar qualquer framebuffer. O mapeamento
também cobre o [heap do LVGL](../../../lvgl_benchmark/lv_conf.h). Obter um
endereço com `display_fb()` não concede acesso. Mantenha os dois buffers
RGB565 separados do heap. Desenhe só no buffer que não está em exibição.

No [modo DIRECT](../../../lvgl_benchmark/src/port_disp.c), só o último envio
apresenta o quadro. Passe as áreas alteradas do quadro atual e do anterior
a `display_present_rects()` porque o LVGL copia as mudanças anteriores
para o outro buffer. Converta limites inclusivos em dimensões: `x2 - x1 + 1`
e `y2 - y1 + 1`. Uma área inválida ou mais de 32 áreas em um quadro exigem
`display_present()` de quadro inteiro nesse quadro e no seguinte. O servidor
cuida do cache e da troca sincronizada. Em caso de erro, pare de desenhar:
pode não ser possível saber qual buffer o painel está lendo.

## Teste o DM genérico de forma independente

`ulmk/components/ulmk_device_manager` continua oferecendo um registro para
consumidores independentes. Os [contratos de classe](../../../ulmk_device_classes/CMakeLists.txt)
de [vídeo](../../../ulmk_device_classes/include/ulmk_device_display.h),
[entrada](../../../ulmk_device_classes/include/ulmk_device_input.h),
[CAN](../../../ulmk_device_classes/include/ulmk_device_can.h),
[PWM](../../../ulmk_device_classes/include/ulmk_device_pwm.h),
[ADC](../../../ulmk_device_classes/include/ulmk_device_adc.h) e
[GPIO](../../../ulmk_device_classes/include/ulmk_device_gpio.h) não criam nem
publicam dispositivos do BSP.

Compile [silicon_device_manager](../../../silicon/silicon_device_manager/CMakeLists.txt)
como raiz de uma imagem própria. Ele exige explicitamente os dois componentes.
Seus [servidores simulados](../../../silicon/silicon_device_manager/src/root_thread.c)
implementam eco, vídeo e entrada. O eco de 8 bytes cabe na mensagem; a
transferência de 48 bytes exercita uma concessão de memória. A aprovação
não valida o hardware físico.

A seguir: [Escolha as verificações para o porte](../reference/index.md).
