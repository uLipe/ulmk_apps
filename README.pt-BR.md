# ulmk_apps

[![Read this documentation in English](docs/assets/icons/en.svg)](README.md)

Como uma parte do programa pode esperar por outra sem ocupar a CPU?
Em [ping_pong](ping_pong/src/ping_pong.c), uma thread envia um número e a
outra o devolve. Dá para acompanhar as rodadas pelo terminal, mudar o ritmo
e descobrir onde cada uma espera.

**[Veja a primeira rodada](docs/pt-BR/getting-started/index.md)** com
Python, Docker e uma cópia do [ulmk](https://github.com/uLipe/ulmk) ao lado
deste repositório.

## Leia os exemplos em sequência

1. [Visão geral](docs/pt-BR/overview/index.md) — quem inicia a aplicação?
2. [Primeiros passos](docs/pt-BR/getting-started/index.md) — compile, rode e altere o `ping_pong`.
3. [Guia de uso](docs/pt-BR/user-guide/index.md) — desenhe, leia o toque e rode o LVGL na Witte Linum.
4. [Guia de desenvolvimento](docs/pt-BR/developer-guide/index.md) — acompanhe uma mensagem e defina a resposta.
5. [Porte](docs/pt-BR/porting/index.md) — selecione um perfil de dispositivos e use clientes tipados de `ulmk_userspace_drivers`.
6. [Referência](docs/pt-BR/reference/index.md) — escolha o que verificar e interprete os tempos.

Já tem código para reaproveitar? Consulte o [subconjunto da API do FreeRTOS](freertos/README.pt-BR.md)
e os [fontes do LVGL incluídos aqui](deps/README.pt-BR.md).
