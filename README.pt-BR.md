# ulmk_apps

[![Read this documentation in English](docs/assets/icons/en.svg)](README.md)

Como uma parte do programa pode esperar por outra sem ocupar a CPU?
Em `ping_pong`, uma thread envia um número e a
outra o devolve. Dá para acompanhar as rodadas pelo terminal, mudar o ritmo
e descobrir onde cada uma espera.

**[Veja a primeira rodada](docs/pt-BR/getting-started/index.md)** com
Python 3.8+, Docker e uma cópia do [ulmk](https://github.com/uLipe/ulmk) ao lado
deste repositório. Não é preciso ter placa nem biblioteca gráfica.

A raiz inicia os serviços da placa e chama `ping_pong_init(info)` uma vez.
Antes de qualquer uma das duas threads rodar, a função cria o ponto de encontro:

<!-- example: ping_pong/src/ping_pong.c#endpoint -->
```c
	if (g_init_attempted) {
		return ULMK_TID_INVALID;
	}
	g_init_attempted = 1;

	g_ep = ulmk_ep_create();
	if (g_ep == ULMK_EP_INVALID) {
		return ULMK_TID_INVALID;
	}
```

Se a criação falhar, nenhuma das duas inicia. A raiz da demo ignora o
retorno; na sua raiz, informe a falha de partida em vez de tentar de novo.
No QEMU, `ping_pong: round 1` seguido de `ping_pong: round 2` indica
progresso, mas não garante que o eco esteja correto.

## Antes de desenhar o primeiro pixel

Para os gráficos, acrescente `ulmk_boards`, `ulmk_userspace_drivers` e,
para o benchmark, o submódulo LVGL. Depois que a raiz inicia o perfil de
dispositivos, a thread de renderização abre a tela via SCREEN e mapeia os buffers:

<!-- example: lvgl_benchmark/src/port_disp.c#map -->
```c
int port_disp_map(void)
{
	int rc = ulmk_device_open("/dev/screen0", &screen);

	return rc == ULMK_OK ? ulmk_screen_map(&screen, &buffers) : rc;
}
```

<!-- example: lvgl_benchmark/src/root_thread.c#draw -->
```c
static void lvgl_bench_thread(void *arg)
{
	(void)arg;
	board_console_puts("lvgl_bench running\r\n");
	/* Both buffers and the LVGL allocator live in this one window. */
	if (port_disp_map() != ULMK_OK) {
		board_console_puts("lvgl: SDRAM map failed\r\n");
		ulmk_thread_exit();
	}
	app_benchmark_run();
	ulmk_thread_exit();
}
```

Com sucesso, o benchmark pode iniciar o LVGL; qualquer uma das falhas
encerra a thread antes da primeira escrita. [Desenhe um quadro azul sem LVGL](docs/pt-BR/user-guide/index.md#mostre-uma-cor-uniforme)
para verificar a tela separadamente.

## Leia os exemplos em sequência

1. [Visão geral](docs/pt-BR/overview/index.md) — quem inicia a aplicação?
2. [Primeiros passos](docs/pt-BR/getting-started/index.md) — compile, rode e altere o `ping_pong`.
3. [Guia de uso](docs/pt-BR/user-guide/index.md) — desenhe, leia o toque e rode o LVGL na Witte Linum.
4. [Guia de desenvolvimento](docs/pt-BR/developer-guide/index.md) — acompanhe uma mensagem e defina a resposta.
5. [Porte](docs/pt-BR/porting/index.md) — selecione um perfil de dispositivos e use clientes tipados de `ulmk_userspace_drivers`.
6. [Referência](docs/pt-BR/reference/index.md) — escolha o que verificar e interprete os tempos.

Já tem código para reaproveitar? Consulte o [subconjunto da API do FreeRTOS](freertos/README.pt-BR.md)
e a [dependência do LVGL](deps/README.pt-BR.md).

## Referência

[Ping e Pong](ping_pong/src/ping_pong.c) · [Mapeamento da tela](lvgl_benchmark/src/port_disp.c) · [Thread de renderização](lvgl_benchmark/src/root_thread.c)
