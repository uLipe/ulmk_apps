# 4. O que volta na resposta?

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/developer-guide/index.md)

O console mostra `round 1`. Isso quer dizer que Pong recebeu um 1? Tente
acompanhar o valor sem rodar o programa. Você vai encontrar dois números:
um conta as chamadas e o outro viaja na mensagem.

## Dê às threads um ponto de encontro

`ping_pong_init` cria `g_ep` antes de iniciar Pong e depois Ping. Ambos
usam `ULMK_PRIV_USER` e pilhas de 1.024 bytes. Pong tem prioridade 8 e
Ping, 11. Quanto menor o número, maior a prioridade. O que mantém os dois
em sincronia é a troca de pedidos e respostas, não a prioridade.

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

`ULMK_PRIVATE` coloca `g_ep` e a variável que evita uma segunda inicialização
no domínio de memória do componente. Essa variável registra a tentativa,
não o sucesso da inicialização. Privado do componente
não significa exclusivo de uma thread. As duas precisam do identificador
do endpoint, mas cada uma pode guardar sua mensagem na própria pilha.
Passar um identificador também não substitui uma autorização quando ela é
necessária. Um servidor em várias CPUs usa `ulmk_ep_grant()` para isso.

## Acompanhe a primeira troca

![Ping espera, chama Pong e fica bloqueado; Pong recebe, espera e responde, liberando Ping para imprimir](../../assets/diagrams/ping-pong.pt-BR.png)

[Fonte Draw.io](../../assets/diagrams/ping-pong.pt-BR.drawio)

<!-- example: ping_pong/src/ping_pong.c#exchange -->
```c
static void pong_entry(void *arg)
{
	ulmk_msg_t msg;
	ulmk_msg_t reply;
	ulmk_tid_t sender;

	(void)arg;

	for (;;) {
		ulmk_ep_recv(g_ep, &msg, &sender);

		board_timer_sleep_us(PING_PERIOD_US);

		reply.label = PING_PONG_LABEL;
		reply.words[0] = msg.words[0];
		ulmk_ep_reply(sender, &reply);
	}
}

static void ping_entry(void *arg)
{
	ulmk_msg_t msg;
	uint32_t seq = 0u;

	(void)arg;

	for (;;) {
		board_timer_sleep_us(PING_PERIOD_US);
		msg.label = PING_PONG_LABEL;
		msg.words[0] = seq++;
		ulmk_ep_call(g_ep, &msg);

		/* Count iterations, not the zero-based sequence echoed by Pong. */
		print_round(seq);
		board_timer_sleep_us(PING_PERIOD_US);
	}
}
```

1. `pong_entry` espera em `ulmk_ep_recv(g_ep, &msg, &sender)`. Quando a
   recepção dá certo, entrega o pedido e o identificador da thread que o fez.
2. Em `ping_entry`, `seq` começa em zero. Após a espera, Ping atribui
   `PING_PONG_LABEL` (1) a `msg.label` e `seq++` a `words[0]`. É o valor
   **anterior**, 0, que entra no pedido. O contador local passa a valer 1.
3. `ulmk_ep_call(g_ep, &msg)` bloqueia Ping. Receber a mensagem não basta
   para liberá-lo. Pong pode dormir enquanto Ping aguarda a resposta.
4. Pong copia o número para a resposta e chama `ulmk_ep_reply(sender, &reply)`.
   O destino é quem fez o pedido, não `g_ep`. Em caso de sucesso, a resposta
   substitui o conteúdo de `msg` em Ping. Ping imprime **`seq`**, não
   `msg.words[0]`.

A linha conta iterações. O exemplo não confere o retorno da chamada nem o
valor devolvido. Uma primeira melhoria útil é tornar essa diferença visível.

## Confira o protocolo de eco

Declare uma variável local `uint32_t sent` em `ping_entry`. Guarde nela o
número enviado antes de incrementar o contador. Inicialize a mensagem, faça
a chamada e confira o código de retorno **antes** de ler a resposta. Em caso
de sucesso, compare o rótulo e `words[0]` com os valores esperados. Conte a
rodada apenas se os dois coincidirem. Se não houver como prosseguir, informe
qual operação falhou e encerre a thread.

No servidor, confira a recepção antes de usar `sender`, inicialize a resposta
e defina como responder a um rótulo desconhecido. Descartar uma chamada
válida em silêncio deixa o cliente esperando. Confira também o retorno de
`ulmk_ep_reply`. Se o cliente tiver prazo, `ulmk_ep_call_timeout` recebe um
limite positivo em milissegundos. Trate `ULMK_ETIMEOUT` separadamente:
esgotar o prazo não prova que o servidor deixou de executar o pedido.

**Exercício.** Mude apenas o número devolvido por Pong para `msg.words[0] + 1u`.
Preveja a saída original e depois acrescente a conferência acima. O contador
original continuaria avançando. A versão com a conferência deve rejeitar
a primeira resposta. Restaure o eco ao terminar.

## Siga uma espera sem ocupar a CPU

No máximo uma das duas threads pede uma espera temporizada por vez. As duas
podem ficar bloqueadas ao mesmo tempo: enquanto Pong dorme, Ping aguarda a
resposta. Nenhuma precisa consultar o relógio em um laço até vencer o prazo.

No alvo do tutorial, `board_timer_start` inicia o tick, a batida periódica do
kernel. `board_timer_sleep_us` arredonda os microssegundos para cima em
milissegundos (mínimo de um) e chama `ulmk_sleep_ms`. O kernel converte o
intervalo em ticks, acrescenta um tick para compensar o primeiro intervalo
parcial e retira a thread da fila de prontas. Uma roda de temporizadores
agrupa os vencimentos por tick. Ao vencer o prazo, a thread volta a ficar
pronta. O escalonador decide quando ela vai executar. Esse caminho dispensa
um servidor dedicado de temporização.

Compare com o laço do LVGL: `lv_timer_handler()` executa o trabalho pendente
e sugere a próxima espera. Zero manda repetir logo; sem temporizador
pendente ou com espera acima de 10 ms, a thread dorme 5 ms. O callback do
relógio pede à raiz o tempo em milissegundos por IPC. Só a raiz lê TIM2. O
serviço precisa amostrar o contador de 32 bits antes de cada volta completa
(cerca de 17,9 segundos a 240 MHz). Consultar o relógio não é dormir.

## Defina a entrada do seu componente

Use este registro como modelo:

<!-- example: ping_pong/CMakeLists.txt -->
```cmake
ulmk_component_register(
    NAME         ping_pong
    ENABLED      OFF
    SOURCES
        src/root_thread.c
        src/ping_pong.c
    INCLUDE_DIRS include
    ROOT_THREAD
)
```

Crie um diretório com `CMakeLists.txt` próprio, um `NAME` exclusivo,
`ENABLED OFF`, `SOURCES` e, se preciso, `INCLUDE_DIRS` ou `REQUIRES`. Use
`ROOT_THREAD` apenas se o componente fornecer `ulmk_root_thread`. Nessa
thread, inicie os serviços, confira a criação dos endpoints e das threads
e depois bloqueie ou encerre. Trate tanto identificadores inválidos quanto
erros de permissão. Não guarde ponteiros para a pilha da root.

No host, em `ulmk/`, rode `python3 tools/dev.py components list` e troque
`ping_pong` pelo novo nome nos [comandos de compilação](../getting-started/index.md).
Para reaproveitar uma aplicação baseada em tarefas, veja antes a
[camada de compatibilidade com FreeRTOS](../../../freertos/README.pt-BR.md).

A seguir: [Forneça os serviços que a aplicação espera](../porting/index.md).

## Referência

- [Ping e Pong](../../../ping_pong/src/ping_pong.c) · [Inicializador](../../../ping_pong/include/ping_pong.h) · [Registro](../../../ping_pong/CMakeLists.txt)
- [Servidores SMP de IPC](../../../silicon/silicon_smp_ipc/src/root_thread.c)
- [Cenas do LVGL](../../../lvgl_benchmark/src/app_benchmark.c) · [Relógio](../../../lvgl_benchmark/src/port_tick.c)

