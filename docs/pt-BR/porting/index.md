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
| Avançar a interface | `board_timer_now_ms()` fornece o [relógio do LVGL](../../../lvgl_benchmark/src/port_tick.c). |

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

## Associe um nome a um servidor

O **gerenciador de dispositivos** (DM) funciona como um catálogo de serviços.
As operações genéricas ficam em `ulmk/components/ulmk_device_manager`. O
[componente de classes](../../../ulmk_device_classes/CMakeLists.txt) deste
repositório define o significado de cada operação. O BSP fornece o adaptador
entre esse contrato e o driver. Código portátil pode incluir cabeçalhos de
serviços e configuração. Deixe o acesso a registradores e as demonstrações
específicas do kit em `ulmk_boards`.

1. Nos programas gráficos, a root chama `board_devices_register()`.
   Outros BSPs podem oferecer funções individuais `board_devices_register_*`.
   Inicialize o catálogo com `ulmk_dev_manager_init()` uma única vez.
2. Inicie cada instância do driver e seu adaptador `*_dm` a partir da root.
   Dê ao adaptador um endpoint próprio e use o identificador real da thread
   servidora. Registre caminho, endpoint, identificador, classe e instância
   com `ulmk_dev_register`. `ulmk_dev_serve()` pode despachar as operações
   do adaptador nessa thread.
3. `ulmk_open()` consulta o caminho e envia um pedido de abertura ao servidor.
   As leituras, escritas e operações de controle seguintes usam o identificador
   devolvido. Confira cada resultado e chame `ulmk_close()` ao terminar.
   O cliente envia mensagens; o driver não roda na pilha do cliente.

O [caso do DM](../../../silicon/silicon_device_manager/src/root_thread.c)
cria seus próprios servidores de eco, vídeo e entrada. Acompanhe `test_echo`
desde `start_server` até o registro, a abertura e o fechamento do dispositivo.
O eco de 8 bytes cabe na mensagem. O de 48 bytes exercita
uma transferência maior, em que uma concessão de acesso (*grant*) permite
que a outra thread use a memória. Mantenha a região válida enquanto estiver
em uso. A concessão pode ser revogada. Copiar um endereço, por si só, não
concede acesso. Esse caso verifica o formato das mensagens, não um painel físico.

## Escolha a classe pelos dados trocados

| Classe e caminho típico | Contrato |
| --- | --- |
| [Vídeo](../../../ulmk_device_classes/include/ulmk_device_display.h) `1`, `/dev/dispN` | Consulte largura, altura, bits por pixel, stride em bytes e número de buffers. Obtenha os buffers por índice, ligue a saída e apresente um quadro. |
| [Entrada](../../../ulmk_device_classes/include/ulmk_device_input.h) `2`, `/dev/inputN` | A leitura não bloqueante devolve um evento de 8 bytes (`x`, `y`, estado e preenchimento), zero se não houver evento ou erro negativo. Espera e submissão são opcionais. |
| [CAN](../../../ulmk_device_classes/include/ulmk_device_can.h) `3`, `/dev/canN` | Envie ou receba identificador, código de comprimento e até oito bytes de dados. |
| [PWM](../../../ulmk_device_classes/include/ulmk_device_pwm.h) `4`, `/dev/pwmN` | Configure canal, frequência em Hz e ciclo ativo em milésimos. Habilite a saída separadamente. |
| [ADC](../../../ulmk_device_classes/include/ulmk_device_adc.h) `5`, `/dev/adcN` | Configure e selecione um canal. A função de leitura espera uma amostra completa de 16 bits e devolve `ULMK_OK` em caso de sucesso. |
| [GPIO](../../../ulmk_device_classes/include/ulmk_device_gpio.h) `6`, `/dev/gpioN` | Configure direção e polarização, escreva um par pino/valor ou leia um pino. |

## Confira a imagem na memória

A [integração de vídeo do LVGL](../../../lvgl_benchmark/src/port_disp.c)
usa dois buffers RGB565 no modo DIRECT. Reserve `2 × stride × altura`
bytes para as imagens e uma área separada para o [heap do LVGL](../../../lvgl_benchmark/lv_conf.h).
A thread de renderização precisa de acesso às duas regiões. A integração
converte as coordenadas inclusivas do LVGL em largura e altura. Só o último
envio apresenta o quadro. Ele inclui as alterações do quadro anterior porque
o modo DIRECT as copia para o outro buffer. Apagar a tela limpa esse histórico.
A função de apresentação envia um cabeçalho de 8 bytes com o endereço de
32 bits do buffer e a contagem de retângulos. Se a lista não couber na
mensagem, a função pede a exibição do quadro inteiro com contagem zero.
O adaptador cuida da manutenção do cache e da apresentação.

**Exercício.** Com limite de 20 bytes na mensagem e 8 bytes por retângulo,
o que acontece com dois retângulos? O pedido exigiria 24 bytes. Espere
apenas o cabeçalho de quadro inteiro. Confira `ulmk_disp_write_present`
antes de acrescentar suporte a listas maiores.

A seguir: [Escolha as verificações para o porte](../reference/index.md).
