# 1. Quem inicia a aplicação?

[![Read this documentation in English](../../assets/icons/en.svg)](../../en/overview/index.md)

Imagine que você só possa imprimir o recibo de um pedido depois que alguém
confirmar o recebimento. Uma variável compartilhada poderia indicar que a
confirmação chegou. Mas quem ficaria conferindo essa variável? O que a CPU
poderia fazer nesse intervalo?

Aqui, o pedido é um número e o recibo é uma linha no terminal. Uma **thread**
(um fluxo de execução que o sistema pode agendar separadamente) pede a outra
que devolva o número. A primeira pode parar de executar até receber a resposta.
Enquanto isso, o kernel pode dar a vez a outras threads ou deixar a CPU em
repouso. Essa troca de mensagens é uma forma de comunicação entre processos,
ou **IPC**.

## Comece pela primeira thread

Abra a [rotina de partida completa](../../../ping_pong/src/root_thread.c).
A aplicação não tem `main()`. O microkernel inicia uma única thread
privilegiada em espaço de usuário, em `ulmk_root_thread(info)`. O argumento
descreve o sistema na partida. Leia as três chamadas em ordem:

1. `board_services_init(info)` prepara a saída de texto e as esperas temporizadas.
2. `ping_pong_init(info)` cria o ponto de encontro entre pedidos e receptor
   (o **endpoint**) e inicia os dois participantes.
3. `ulmk_thread_exit()` encerra apenas a thread inicial, também chamada de
   *root*. As que ela criou continuam ativas. Por isso o programa continua
   imprimindo depois da inicialização.

As duas threads usam a API pública. Uma **chamada de sistema** pede ao kernel
que faça algo, como suspender a execução por um intervalo. Uma **capability**
é uma autorização para uma operação específica. A thread que cria as outras
pode ter permissões que elas não precisam para executar o trabalho normal.

## Escolha o que entra no executável

O [arquivo de compilação da raiz](../../../CMakeLists.txt) descobre os
diretórios com `CMakeLists.txt` próprio. Com isso, cada **componente** fica
disponível para seleção. A compilação do kernel reúne os escolhidos em um
único executável (ELF). Selecione uma aplicação com `ROOT_THREAD` por imagem.
Bibliotecas podem acompanhá-la sem definir outra entrada.

Compare [ping_pong](../../../ping_pong/CMakeLists.txt) com
[freertos](../../../freertos/CMakeLists.txt). O primeiro fornece um programa;
o segundo oferece funções de tarefas e filas para um programa usar. A
[coleção silicon](../../../silicon/CMakeLists.txt) desce mais um nível:
cada subdiretório contém um programa independente que verifica um aspecto
do sistema.

## Mapa do sistema

Exemplo de organização. A lista de serviços e as regiões de memória dependem da configuração.

![Como as aplicações chegam ao kernel e aos serviços da placa](../../assets/diagrams/apps_architecture.pt-BR.png)

[Fonte Draw.io](../../assets/diagrams/apps_architecture.pt-BR.drawio)

## Decida onde fazer a alteração

Quer mudar o número devolvido? A mudança fica aqui. Quer mudar a forma como
o controlador envia pixels à tela? Isso cabe ao driver. O que une os dois é
um acordo sobre o significado de cada pedido. Na Linum, [display_hello](../../../display_hello/src/root_thread.c)
mapeia a memória compartilhada e pinta um buffer. O cliente público
`display_present()` pede ao servidor que o exiba. A aplicação não precisa
dos registradores do controlador nem de um cadastro de dispositivos.

**Exercício.** Bastaria selecionar `ping_pong` e `display_hello` para rodar os
dois juntos? Confira o [segundo registro](../../../display_hello/CMakeLists.txt).
Os dois querem assumir a partida. Para combinar os comportamentos, uma única
root teria de iniciar ambos. Uma biblioteca não traz esse conflito.

A seguir: [Veja a primeira rodada no QEMU](../getting-started/index.md).
