# 5. Leve uma aplicação para outra plataforma

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/porting/index.md)

O mesmo código imprime rodadas em um sistema e fica em silêncio em outro.
Comece pela menor pergunta possível: uma thread de usuário consegue imprimir
alguma coisa? Acrescente um serviço por vez. O contrato da placa permite que
a aplicação peça um resultado sem conhecer os registradores do periférico.
O acordo vale para o código-fonte; recompile para cada alvo.

## Garanta a saída de texto e a temporização

Comece com `silicon_baseline`. Ele inicia o perfil `console` com
`ulmk_device_manager_init(info)`, cria uma thread de usuário e imprime uma
saudação seguida de `SILICON_BASELINE: PASS`. Não depende do temporizador
da placa. Quando isso funcionar, use a raiz do `ping_pong` para verificar
a inicialização dos dois serviços juntos.

| Necessidade da aplicação | O que o BSP deve fornecer |
| --- | --- |
| Iniciar os serviços pela root | `ping_pong` usa `board_services_init(info)`. Imagens com perfil de dispositivos usam `ulmk_device_manager_init(info)` no lugar dela. |
| Imprimir | `board_console_puts` e `board_console_putc` enviam texto ao servidor de console. O LVGL e a malha de IPC também usam `board_console_printf`. |
| Esperar | `board_timer_start(info)` prepara o relógio; `board_timer_sleep_us(us)` bloqueia quem chamou. A unidade do argumento não garante resolução de microssegundos. |
| Medir um intervalo | `board_timer_now_ticks()` lê um contador contínuo; `board_timer_ticks_to_ns(delta)` converte a diferença com base na frequência desse contador. |
| Avançar a interface | Na Linum o relógio do LVGL pede milissegundos à raiz por IPC. Só a raiz lê TIM2. |

Imprimir e dormir não bastam para saber se o relógio serve para medições.
No `qemu_tc3xx` do tutorial, por exemplo, a espera funciona, mas a leitura
de ticks devolve zero. No RISC-V virt, a fonte é o `mtime` do CLINT. O
programa de estresse também precisa das frequências, de símbolos do linker
e de `ulmk_board_hil_mark`. Confira no caso escolhido se há outras funções,
fontes de interrupção ou regiões de memória necessárias.

Se o temporizador usar um comparador de hardware, inicie o servidor a partir
da root. O cliente envia a duração e bloqueia. O servidor arma o comparador,
espera a notificação de interrupção, limpa a condição no dispositivo,
confirma o atendimento da interrupção e responde. A notificação transporta
bits de evento, não o pedido inteiro. Se a espera do kernel já tiver a
resolução necessária, use-a diretamente. Nenhuma das opções exige espera ativa.

## Selecione os dispositivos da imagem

Mantenha `../ulmk_userspace_drivers` ao lado de `ulmk_apps`. Ele fornece um
único componente externo para descoberta, clientes tipados e servidores.
Os testes de silício selecionam `base`, exceto `silicon_baseline` e
`silicon_irq_stress`, que selecionam `console` para deixar o temporizador livre.
O BSP da ESP32-P4 foi retirado; os exemplos gráficos usam a Linum com SDRAM.

1. Declare `REQUIRES ulmk_userspace_drivers` e defina o perfil. Os nomes
   correspondem a nós de `/ulmk-devices` no DTS da placa:

<!-- example: display_hello/CMakeLists.txt -->
```cmake
ulmk_component_register(
	NAME         display_hello
	ENABLED      OFF
	SOURCES
		src/root_thread.c
	REQUIRES     ulmk_userspace_drivers
	ROOT_THREAD
)
set_property(GLOBAL PROPERTY ULMK_DEVICES_display_hello screen0)
```

2. Chame `ulmk_device_manager_init(info)` uma vez na raiz. Confira `ULMK_OK`
   antes de iniciar as threads. Não repita uma partida parcial nem inicialize
   o painel separadamente.
3. Cada consumidor chama `ulmk_device_open(path, &dev)` com sua própria
   referência. Para PURE, a consulta ao registro estático não faz IPC. Verifique
   o retorno antes de usar o cliente tipado, que chama o endpoint real do
   servidor. Veja `<ulmk_device.h>`, `<ulmk/screen.h>` e `<ulmk/input.h>`.

| Aplicação | Perfil e uso |
|---|---|
| `display_hello` | `screen0`: abra `/dev/screen0`, mapeie a SDRAM, preencha o buffer de fundo e apresente o quadro. |
| `display_touch` | `input0`: leia eventos de toque em `/dev/input0` sem iniciar a tela. |
| `lvgl_benchmark` | `screen0 input0`: dê à thread de renderização `ULMK_CAP_MAP_SHARED` e o recurso SDRAM na criação. Ela não precisa de acesso a registradores. |

## Confira a imagem na memória

Mapeie a SDRAM uma vez com `ulmk_screen_map` **na thread que desenha**.
Confira se o retorno é `ULMK_OK` antes de usar qualquer framebuffer. O
mapeamento também cobre o heap do LVGL. Abrir um caminho não concede
acesso. Mantenha os dois buffers RGB565 separados do heap. Desenhe só no
buffer que não está em exibição.

<!-- example: lvgl_benchmark/src/port_disp.c#map -->
```c
int port_disp_map(void)
{
	int rc = ulmk_device_open("/dev/screen0", &screen);

	return rc == ULMK_OK ? ulmk_screen_map(&screen, &buffers) : rc;
}
```

No modo DIRECT, só o último envio apresenta o quadro. Passe as áreas
alteradas do quadro atual e do anterior a `ulmk_screen_present_rects()`
porque o LVGL copia as mudanças anteriores para o outro buffer. Converta
limites inclusivos em dimensões: `x2 - x1 + 1` e `y2 - y1 + 1`. Uma área
inválida ou mais de 32 áreas em um quadro exigem atualização integral nesse
quadro e no seguinte. O servidor cuida do cache e da troca sincronizada.
Em caso de erro, pare de desenhar: pode não ser possível saber qual buffer
o painel está lendo.

## Teste o DM genérico de forma independente

Compile `silicon_device_manager` como raiz de uma imagem própria. Ele usa o
protocolo personalizado opcional e o registro dinâmico em
`ulmk_userspace_drivers/manager/`. Seus servidores simulados implementam
eco, vídeo e entrada. O eco de 8 bytes cabe na mensagem; a transferência de
48 bytes exercita uma concessão de memória. A aprovação não valida o
hardware físico.

A seguir: [Escolha as verificações para o porte](../reference/index.md).

## Referência

- [silicon_baseline](../../../silicon/silicon_baseline/src/root_thread.c) · [raiz do ping_pong](../../../ping_pong/src/root_thread.c)
- [Relógio do LVGL](../../../lvgl_benchmark/src/port_tick.c) · [estresse](../../../silicon/silicon_stress/src/root_thread.c)
- [display_hello](../../../display_hello/src/root_thread.c) · [display_touch](../../../display_touch/src/root_thread.c) · [lvgl_benchmark](../../../lvgl_benchmark/src/root_thread.c)
- [Registro](../../../display_hello/CMakeLists.txt) · [lv_conf.h](../../../lvgl_benchmark/lv_conf.h) · [envio DIRECT](../../../lvgl_benchmark/src/port_disp.c)
- [silicon_device_manager](../../../silicon/silicon_device_manager/CMakeLists.txt) · [servidores simulados](../../../silicon/silicon_device_manager/src/root_thread.c)

