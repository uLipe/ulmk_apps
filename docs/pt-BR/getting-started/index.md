# 2. Veja a primeira rodada no QEMU

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/getting-started/index.md)

A primeira meta é ver duas linhas seguidas e depois fazer a segunda aparecer
mais cedo. Você não precisa de hardware. O QEMU executa o programa embarcado
e mostra a saída do console no seu terminal.

## Coloque os dois projetos lado a lado

Use Python 3.8 ou mais recente e Docker em execução, com permissão de uso
para a sua conta. Mantenha este diretório com o nome `ulmk_apps` ao lado
do [ulmk](https://github.com/uLipe/ulmk), não dentro dele. No repositório
do kernel fica o `tools/dev.py`, que roda o compilador e o QEMU em um
contêiner. Na primeira execução, o script monta a imagem. Reserve tempo
para os downloads e a compilação.

Comece em `ulmk_apps/` no **host**, fora do contêiner. Execute o bloco uma
vez e fique em `ulmk/` para os demais comandos do livro:

```bash
cd ../ulmk
python3 tools/dev.py components list
```

Procure `ping_pong` na lista. Se não aparecer, confira se, a partir daqui,
existe `../ulmk_apps/ping_pong/CMakeLists.txt`. O script localiza o projeto
vizinho pelo nome e o monta em `/ulmk_apps` apenas para leitura. Edite os
fontes no host.

## Compile e execute

```bash
python3 tools/dev.py build --board boards/qemu_tc3xx --clean \
  --no-components --component ping_pong
python3 tools/dev.py build qemu --board boards/qemu_tc3xx
```

O primeiro comando limpa o diretório de compilação do alvo escolhido,
ignora a seleção de componentes salva e escolhe apenas `ping_pong`.
Espere aparecer `Build OK`. No host, o arquivo fica em
`../build/ulipe-tricore-qemu_tc3xx/ulmk`. O segundo comando roda esse
executável. Se já houver um ELF, `build qemu` pode pular a compilação
inteira, mesmo depois que você editar um arquivo.

![Terminal mostrando rodadas sucessivas de ping_pong enquanto as duas threads se revezam](../../assets/animations/ping-pong.gif)

[Transcrição](../../assets/animations/ping-pong.txt) · Trecho real com pausas editadas.

Entre as mensagens de inicialização, procure estas linhas:

```text
ping_pong: round 1
ping_pong: round 2
ping_pong: round 3
```

O programa se repete indefinidamente. No terminal interativo do QEMU,
pressione **Ctrl+A**, solte e depois pressione **X** para sair da sessão
`-nographic`. Se o script receber as interrupções diretamente, **Ctrl+C**
encerra a execução. Não há uma linha final com `PASS`.

## Entenda a pausa

Em `ping_entry` e `pong_entry`, cada
espera pede um segundo. Ping espera antes de fazer o pedido e Pong espera
antes de responder. Ping imprime quando a chamada retorna. São duas esperas
até a primeira linha. Só que Ping também espera **depois** de imprimir,
antes de voltar ao início do laço. Por isso há três esperas entre as linhas
seguintes. São intervalos pedidos no sistema emulado, não tempos cronometrados
no host.

## Faça uma previsão e mude um valor

Em `../ulmk_apps/ping_pong/src/ping_pong.c`, localize o período em microssegundos:

<!-- example: ping_pong/src/ping_pong.c#period -->
```c
#define PING_PERIOD_US		1000000u
```

Troque `1000000u` por `250000u`.
O que deve mudar? Repita **os dois comandos** de compilação e execução.
Agora as esperas somam cerca de 500 ms até a primeira linha e 750 ms entre
as seguintes. A contagem deve continuar começando em 1. Ao terminar, restaure
o valor e recompile se quiser a imagem original.

Se aparecer outro programa, confira o nome do alvo nos dois comandos e a
última compilação bem-sucedida. Se vir apenas uma rodada, dê tempo para as
três esperas antes de concluir que o programa travou.

A seguir: [Escolha um exemplo gráfico](../user-guide/index.md).

## Referência

[Registro do componente](../../../ping_pong/CMakeLists.txt) · [Período e threads](../../../ping_pong/src/ping_pong.c)
