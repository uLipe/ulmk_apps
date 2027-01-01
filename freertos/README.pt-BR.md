# Reaproveite tarefas do FreeRTOS no ulmk

[![Read this documentation in English](../docs/assets/icons/en.svg)](README.md)

Imagine que uma tarefa produza uma amostra e outra espere por ela. Talvez
você possa manter as chamadas de semáforo que já usa. Esta biblioteca em
espaço de usuário, sob licença MIT, implementa parte da API do FreeRTOS
V10+ com threads e chamadas de sistema do ulmk. Ela não inclui o kernel
do FreeRTOS nem um segundo escalonador. Confira os cabeçalhos públicos
antes de contar com uma função.

## Comece pela root da aplicação

1. Declare `REQUIRES freertos` no registro da aplicação. Uma demo de placa
   que também inicia o perfil de dispositivos, como `freertos_sem_demo` na
   TC275 Lite, acrescenta `ulmk_userspace_drivers` à mesma lista de
   `REQUIRES`. Só a aplicação fornece `ROOT_THREAD`. Nessa thread,
   inicialize os serviços da placa e chame `freertos_ulmk_init()` uma vez
   antes de criar objetos ou tarefas.
2. Use `ULMK_PRIVATE`, de `<ulmk/linker.h>`, para os dados estáticos
   inicializados com zero que as tarefas usam, como o identificador do
   semáforo. A `.bss` comum de uma biblioteca pode cair na memória do
   kernel e causar uma falha de proteção.
3. Crie um semáforo binário e confira se o resultado é diferente de `NULL`.
   Ele começa vazio. Crie as duas tarefas e confira se `xTaskCreate()`
   devolveu `pdPASS`. Quem cria precisa de privilégio de driver e de
   `ULMK_CAP_SPAWN`. As tarefas rodam como `ULMK_PRIV_DRIVER` na CPU0.
4. `vTaskStartScheduler()` e `vTaskEndScheduler()` só alteram o estado
   informado pela camada de compatibilidade. O escalonador do ulmk já
   está ativo. Termine a inicialização com `ulmk_thread_exit()`; não espere
   que a chamada de início do escalonador bloqueie.

## Acompanhe as chamadas

| API | Implementação e consequências |
| --- | --- |
| Tarefas e esperas | Cada tarefa vira uma thread. A exclusão encerra a própria thread ou outra; suspensão e retomada usam chamadas do kernel. Uma prioridade maior no FreeRTOS vira um número menor no ulmk. A pilha é dada em palavras de 32 bits, com mínimo de 512 bytes. `vTaskDelay` usa `ulmk_sleep_ms` e pede 1 ms mesmo para zero ticks. |
| Notificações de tarefa | Cada tarefa tem uma notificação, um indicador de pendência e um valor. Só há suporte ao índice zero. |
| Semáforos e mutexes | Um contador e uma notificação do kernel permitem bloquear quem espera. O mutex registra o dono, mas não oferece herança de prioridade. |
| Filas | Os itens são copiados para um buffer circular. Notificações acordam quem espera. Excluir a fila não recupera os bytes reservados para os itens. |
| Temporizadores de software | Crie e depois inicie. Na configuração padrão de 1.000 Hz, a thread de tick pede uma espera de 1 ms, incrementa o contador lido por `xTaskGetTickCount()` e chama em sequência as funções dos temporizadores vencidos. Uma função demorada atrasa o próximo tick e as demais funções. |

A configuração padrão permite 8 tarefas, 8 vagas para semáforos e mutexes,
4 filas que dividem 512 bytes e 4 temporizadores. Os limites de recursos do
kernel também se aplicam. Não há uma camada de porte de arquitetura,
`taskENTER_CRITICAL` ou funções `FromISR`. Em SMP, não conte com a
segurança das esperas em filas e semáforos quando vários produtores atuam
ao mesmo tempo.

Para filas e semáforos, acordar significa **verificar de novo**. Com zero
ticks, a chamada não bloqueia; com `portMAX_DELAY`, espera sem prazo. Uma
espera finita converte ticks em milissegundos a cada tentativa. A 100 Hz,
três ticks pedem 30 ms. Se a fila continuar vazia ao acordar, a próxima
espera pede outros 30 ms. Esse limite não vale para a operação inteira. Os
testes com mocks verificam essa diferença e o bit separado das notificações
de tarefa.

## Acompanhe um semáforo binário

No host, a partir de `ulmk/` e com o repositório de placas ao lado, compile
a demonstração do TC275 Lite. O `REQUIRES` dela lista
`freertos ulmk_userspace_drivers` porque a imagem inicia o perfil `base`.

```bash
python3 tools/dev.py build --board ../ulmk_boards/tc275_lite --clean \
  --no-components --component freertos_sem_demo
```

Depois de carregar o ELF conforme as instruções do BSP, espere ver
`freertos: Task A` e depois `freertos: Task B got sem` no console serial.
A libera o semáforo e pede uma espera de 500 ms. B espera com `portMAX_DELAY`.
**Exercício:** e se A liberar duas vezes antes de B tomar o semáforo?
O semáforo binário guarda só uma sinalização. Confira o retorno da segunda
liberação. Se precisar contar cada ocorrência, use um semáforo de contagem.

A seguir: [Compare o semáforo com uma troca de pedido e resposta](../docs/pt-BR/developer-guide/index.md).

## Referência

- [Biblioteca](CMakeLists.txt) · [Cabeçalhos públicos](include/FreeRTOS.h) · [Padrões](include/FreeRTOSConfig.h)
- [Tarefas](src/freertos_task.c) · [Notificações](include/task.h) · [Semáforos](src/freertos_semphr.c)
- [Filas](src/freertos_queue.c) · [Temporizadores](src/freertos_timers.c) · [Thread de tick](src/freertos_init.c)
- [Testes com mocks](../tests/queue.c)

