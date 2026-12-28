# 3. De uma linha de texto à tela

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/user-guide/index.md)

Uma tela apagada dá ainda menos pistas que um terminal em silêncio. O
programa iniciou? Conseguiu falar com a tela? O sensor de toque devolve
alguma coisa? Responda a essas perguntas separadamente antes de rodar uma
interface inteira. Deixe o console serial à vista durante o processo.

## Escolha um programa por vez

O primeiro exemplo usava um emulador. Estes precisam de uma plataforma com
serviços de vídeo e entrada. O pacote de suporte à placa (**BSP**) publica
nomes para esses serviços. Abrir `/dev/disp0` é pedir uma conexão com a
primeira tela, como consultar um contato para saber como falar com alguém.
Esses nomes pertencem ao sistema embarcado, não ao `/dev` do host.

Para os comandos a seguir, mantenha `ulmk_boards` ao lado de `ulmk` e
`ulmk_apps`. Execute no host a partir de `ulmk/`. Os comandos **só compilam**.
Antes de passar ao próximo exemplo, use o ELF gerado e siga as instruções
de gravação e de console serial do BSP escolhido. Uma nova compilação para
o mesmo alvo substitui o arquivo. Sem o kit, acompanhe os fontes pelos
links e tente prever a saída.

## Mostre uma cor uniforme

```bash
python3 tools/dev.py build --board ../ulmk_boards/esp32p4_ev_function \
  --clean --no-components --component display_hello
```

Use `../build/ulipe-riscv-esp32p4_ev_function/ulmk`. Em
[display_hello](../../../display_hello/src/root_thread.c), a root inicia
os serviços, registra os dispositivos, abre `/dev/disp0` e liga a tela.
Depois pede as dimensões e o primeiro **framebuffer**, a memória que
guarda uma imagem. Preenche `largura × altura` pixels consecutivos de
16 bits com `0x001F` e pede ao driver que exiba a imagem.

Espere `display_hello: PASS` e uma tela azul em um painel RGB565 sem
espaçamento extra entre linhas. Depois, o programa fica em um laço de
espera. `PASS` confirma que os pedidos deram certo; é preciso olhar para o
painel para saber o que apareceu. Se a imagem sair inclinada, compare a
distância em bytes entre inícios de linha (*stride*) com `2 × largura`.
O exemplo lê o stride, mas não pula os bytes de preenchimento.

## Isole a entrada por toque

```bash
python3 tools/dev.py build --board ../ulmk_boards/esp32p4_ev_function \
  --clean --no-components --component display_touch
```

Após o registro, [display_touch](../../../display_touch/src/root_thread.c)
abre apenas `/dev/input0`. Procure `display_touch: ready`. Toque na
superfície e levante o dedo. O primeiro evento completo informa o estado
inicial; depois, só as mudanças geram `press` ou `release`. Manter o dedo
parado não deve encher o console de mensagens. A cada leitura, a thread
dorme 20 ms. O programa não desenha nem imprime coordenadas. Uma leitura
sem evento é diferente de um evento informando que o dedo saiu da tela.

## Junte as duas partes com o LVGL

```bash
git -C ../ulmk_apps submodule update --init -- deps/lvgl
python3 tools/dev.py build --board ../ulmk_boards/witte_linum \
  --clean --no-components --component lvgl_benchmark
```

Aqui, o ELF fica em `../build/ulipe-arm-witte_linum/ulmk`. A
[root do benchmark](../../../lvgl_benchmark/src/root_thread.c) abre **os dois**
caminhos, mesmo quando ninguém vai tocar na tela. Ela cria uma thread de
renderização com 128 KiB de pilha. Essa thread chama `board_devices_map_fb()`
porque o acesso à memória pela root, por si só, não se estende a outra thread.

Acompanhe as mensagens no [laço das cenas](../../../lvgl_benchmark/src/app_benchmark.c):

- `lvgl benchmark boot` vem antes do registro. Uma falha nessa etapa aponta
  para a inicialização ou a disponibilidade dos dispositivos, antes de desenhar.
- `lvgl init ok` antecede a configuração da tela. `lvgl DIRECT … via /dev/disp0`
  indica que o código obteve dois buffers. Deve aparecer uma abertura seguida
  das cenas.
- `lvgl bench DONE scenes=…` resume as cenas válidas, a média de quadros por
  segundo e os tempos de renderização e envio. O laço de eventos continua.
  Não interprete `avg_cpu` como uso da CPU: a [função que informa o tempo ocioso](../../../lvgl_benchmark/src/port_tick.c)
  devolve sempre 100% nesta versão.

**Exercício.** A tela azul apareceu, mas o LVGL imprimiu
`open /dev/input0 failed`. Qual exemplo rodar agora? Use `display_touch`
para isolar o registro e a entrada antes de investigar a renderização. Se
faltou `lvgl.h`, confira a [dependência incluída no projeto](../../../deps/README.pt-BR.md).

A seguir: [Acompanhe o pedido no código](../developer-guide/index.md).
