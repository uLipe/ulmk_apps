# 6. Escolha uma verificação e leia o relatório

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/reference/index.md)

Comece pela pergunta que você quer responder. O sistema consegue imprimir?
Um cliente bloqueado volta a executar? Quanto tempo ele espera? Um **gate**
é a execução de um programa em uma configuração, com um critério de aprovação
específico. A aprovação vale para essa combinação, não para toda compilação
do kernel.

## Teste FreeRTOS e LVGL sem uma placa

Em `ulmk_apps/`, com `ulmk/`, `ulmk_boards/` e `ulmk_userspace_drivers/` ao lado, a imagem de
desenvolvimento disponível e o submódulo LVGL inicializado, execute:

```bash
docker run --rm -v "$PWD:/workspace/ulmk_apps:ro" \
  -v "$PWD/../ulmk_boards:/workspace/ulmk_boards:ro" \
  -v "$PWD/../ulmk_userspace_drivers:/workspace/ulmk_userspace_drivers:ro" \
  -v "$PWD/../ulmk:/workspace/ulmk:ro" -w /workspace/ulmk_apps/tests \
  ulipe-microkernel:dev make gen_config run
```

O teste do [FreeRTOS](../../../tests/queue.c) simula notificações e prazos
esgotados. Os [testes gráficos](../../../tests/Makefile) geram os recursos da
Linum pelo DTS e verificam a partida do painel e a apresentação:
buffers alternados, áreas do quadro atual e do anterior, atualização integral
e limpeza da tela. Os executáveis rodam em `/tmp` no contêiner. Não comprovam
coerência de cache, entrega de IRQs nem saída do painel em hardware.
Teste o [DM genérico separadamente](../porting/index.md#teste-o-dm-genérico-de-forma-independente).

## Encontre o caso

A [coleção](../../../silicon/CMakeLists.txt) registra cada subdiretório pelo
nome do componente. Cada um fornece uma thread inicial; compile um por
imagem. Em um sistema novo, comece por baseline, depois e2e e unit, e só
então passe a estresse e temporização. É uma ordem de diagnóstico, não uma
dependência entre os programas.

| Componente e fonte | Pergunta que o caso responde |
| --- | --- |
| [silicon_baseline](../../../silicon/silicon_baseline/src/root_thread.c) | A root inicia o console e uma thread filha imprime uma saudação sem depender do temporizador? |
| [silicon_e2e](../../../silicon/silicon_e2e/src/root_thread.c) | Um conjunto representativo de chamadas públicas funciona em conjunto no espaço de usuário? |
| [silicon_unit](../../../silicon/silicon_unit/src/root_thread.c) | As chamadas de thread, IPC, notificação, memória, heap, IRQ e capability tratam entradas normais e inválidas sem derrubar o kernel? |
| [silicon_stress](../../../silicon/silicon_stress/src/root_thread.c) | Qual é o consumo de memória, o tempo de troca de contexto e de chamadas de sistema e a vazão de IPC? A espera, o esgotamento do heap e o isolamento funcionam? |
| [silicon_wcet](../../../silicon/silicon_wcet/src/root_thread.c) | Os caminhos selecionados do kernel atendem ao critério de amostragem abaixo? |
| [silicon_cap_neg](../../../silicon/silicon_cap_neg/src/root_thread.c) | As operações sem autorização são negadas e as permitidas funcionam? As verificações de recursos dependem da configuração. |
| [silicon_destroy_waiters](../../../silicon/silicon_destroy_waiters/src/root_thread.c) | Destruir um endpoint ou uma notificação libera as threads que aguardavam ali? |
| [silicon_fault_policy](../../../silicon/silicon_fault_policy/src/root_thread.c) | Uma escrita proibida encerra a thread infratora, mesmo se ela for um driver com todas as capabilities? |
| [silicon_ipc_pi](../../../silicon/silicon_ipc_pi/src/root_thread.c) | O servidor herda a prioridade mais alta do cliente e recupera a própria depois de responder? |
| [silicon_irq_stress](../../../silicon/silicon_irq_stress/src/root_thread.c) | O sistema lida com interrupções repetidas, confirmações fora de ordem, troca de vínculo e esgotamento dos vínculos? |
| [silicon_kill_rendezvous](../../../silicon/silicon_kill_rendezvous/src/root_thread.c) | O que ocorre ao encerrar o servidor antes da resposta, encerrar um cliente na fila ou substituir um servidor que esperava pedidos? |
| [silicon_mem_grant](../../../silicon/silicon_mem_grant/src/root_thread.c) | Outra thread lê e escreve na região concedida? A revogação alcança as concessões seguintes e remove o acesso? |
| [silicon_pool_exhaust](../../../silicon/silicon_pool_exhaust/src/root_thread.c) | Após pressionar e liberar os recursos, é possível voltar a alocar threads, endpoints e notificações? |
| [silicon_recv_or_notif_race](../../../silicon/silicon_recv_or_notif_race/src/root_thread.c) | Ao esperar por mensagem ou bits de evento, o receptor deixa o estado consistente quando os dois disputam a espera? |
| [silicon_device_manager](../../../silicon/silicon_device_manager/src/root_thread.c) | Registro, abertura, transferências curtas e maiores, controle e fechamento funcionam com os servidores de eco, vídeo e entrada do próprio caso? |
| [silicon_smp_smoke](../../../silicon/silicon_smp_smoke/src/root_thread.c) | Em cada CPU secundária, funcionam a afinidade, o despertar por interrupção, a revogação e o encerramento remotos? |
| [silicon_smp_ipc](../../../silicon/silicon_smp_ipc/src/root_thread.c) | Cada par de CPUs troca respostas nos dois sentidos? Como se distribuem os tempos de ida e volta com e sem disputa? |

Procure o nome do componente em maiúsculas seguido de `: PASS` ou `: FAIL`.
Por exemplo, `silicon_unit` imprime `pass=N fail=M` antes de `SILICON_UNIT: PASS`
ou `SILICON_UNIT: FAIL`. Uma mensagem de partida, uma verificação intermediária,
um prazo esgotado ou `SKIP` não indicam aprovação. Guarde o relatório com
o alvo e as opções de compilação.

## Escolha a configuração

Execute no host a partir de `ulmk/`. **UP** significa uma CPU ativa. **SMP**
habilita várias CPUs. No RISC-V virt, a proteção padrão usa PMP; `--enable-mmu`
seleciona a tradução de endereços por páginas Sv32 nos alvos compatíveis.

```bash
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt --list
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt --case silicon_unit
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt --enable-smp --enable-mmu
python3 tools/dev.py tests silicon --board boards/qemu_riscv_virt_smp4 \
  --enable-smp --case silicon_smp_smoke
```

`--list` mostra os casos encontrados, não quais serão executados. No QEMU,
o script compila cada caso aplicável separadamente, procura os dois marcadores
finais e dá, por padrão, 90 segundos por caso (`--timeout`). Os dois casos
`silicon_smp_*` exigem SMP. O script pula `silicon_device_manager` por
política, embora o caso tenha servidores de teste. Também pula `silicon_smp_ipc`,
que exige temporizador físico; `sdk_suite/smp_ipc_mesh`, no `ulmk`, cobre
a malha no QEMU. O RISC-V virt usa MSIP do CLINT para o caso de IRQ.
Estresse e WCET usam `-icount shift=0` para reduzir a influência do relógio
do host. No QEMU, WCET só roda em UP porque o contador virtual é compartilhado
entre as CPUs.

Com a placa no circuito (*hardware-in-the-loop*, HIL), a execução também
verifica a imagem no kit. Com `ulmk_boards` ao lado dos outros repositórios,
consulte a lista do TC275 Lite sem acessar o hardware:

```bash
bash ../ulmk_boards/tc275_lite/scripts/hil-silicon-regression.sh --list
```

São 15 gates em UP e 17 em SMP, com WCET nos dois modos. Para um caso
isolado, o primeiro comando abaixo gera o ELF. O segundo **grava o kit**
e confere o resultado. Use-o apenas com a sonda configurada conforme o BSP.

```bash
python3 tools/dev.py build --board ../ulmk_boards/tc275_lite \
  --clean --no-components --component silicon_unit
bash ../ulmk_boards/tc275_lite/scripts/hil-silicon-unit.sh \
  ../build/ulipe-tricore-tc275_lite/ulmk
```

## Interprete o critério de WCET

O tempo de execução no pior caso (WCET) responde quanto uma operação poderia
demorar nas piores condições admitidas. O máximo amostrado só informa o que
aconteceu naquelas execuções. O [programa de WCET](../../../silicon/silicon_wcet/src/root_thread.c)
verifica regressões na variação observada. **Não demonstra um limite de
tempo nem mede a complexidade do algoritmo.**

O `dev.py` ativa `ULMK_CONFIG_SYSCALL_WCET=1` para esse caso. Cada thread que
mede associa uma área própria de registro com `ulmk_wcet_bind`. Em
`unit=cpu_cycles slot=kern_pure`, a amostra é `end - begin - blocked` dentro
do roteador de chamadas de sistema. A troca de contexto na saída da chamada
fica fora desse intervalo. `blk` é a pausa média registrada dentro do
intervalo e aparece, quando diferente de zero, nas linhas que a coletam.
Não é a espera do cliente pela resposta. No QEMU com contagem de instruções,
não interprete os valores como custos em ciclos do processador físico.

As linhas comuns seguem `nome mínimo/média/máximo [blk=média] o1=0|1`.
O número nominal de amostras é oito. `o1=1` indica que os dois extremos
distam da média inteira no máximo `max(piso, trunc(média × 10 / 100))`.
O piso padrão é de 2 ticks; `ULMK_BOARD_WCET_FLOOR_TICKS` pode alterá-lo.
Confira `floor=` na saída. Com média zero, o máximo não pode ultrapassar
o piso. Uma linha reprovada conta contra o resultado final. Há três exceções
de leitura:

- `mem_map_size_o1` imprime **três médias**, para 64, 256 e 1.024 bytes.
  As últimas duas são comparadas com a primeira usando a tolerância desta.
- `irq_bind` repete uma única amostra e exige uma diferença positiva. Isso
  evita percorrer posições dinâmicas de interrupção no TC275. Não informa
  a dispersão.
- `thread_exit 0/0/0 o1=1` apenas reserva a linha. A thread não retorna
  para coletar uma amostra.

## Meça a conversa inteira

Para a latência de ponta a ponta, use `silicon_smp_ipc` com 2 a 4 CPUs
ativas. Após 16 rodadas por ligação em cada sentido, a CPU0 mede chamadas
locais e remotas, sem disputa e com carga gerada pela última CPU. Cada série
descarta 8 chamadas de aquecimento e guarda 128 amostras. `ipc_ticks` informa
`min`, `p50`, `p99`, `max` e as chamadas concorrentes (`bg`). Converta para
microssegundos com `ticks × 1000000 / hz` usando a frequência da partida.
O caso confere progresso, respostas válidas, mínimo diferente de zero e
disputa efetiva sob carga. Não impõe um limite fixo para o p99.

**Exercício.** Com média 100 e piso 2, `91/100/111` reprova: o limite superior
é 110. E `90/100/110`, provaria tempo constante? Não. Passa na regra de
amostragem. Para afirmar algo sobre complexidade, é preciso explicar como
o trabalho cresce com o tamanho da entrada.

A seguir: [Volte à troca de mensagens](../developer-guide/index.md) e
identifique quais esperas entram na medição de ponta a ponta.

## Termos e manutenção

No repositório vizinho `ulmk`, consulte `ulmk/docs/pt-BR/glossary/index.md`
para os termos comuns e `ulmk/docs/pt-BR/editorial/index.md` para revisar
as duas versões com `tools/docs.py`.
