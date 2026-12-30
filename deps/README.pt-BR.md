# De onde vem o LVGL do exemplo gráfico

[![Read this documentation in English](../docs/assets/icons/en.svg)](README.md)

O benchmark precisa de uma biblioteca gráfica para organizar os elementos
da tela e pintar os pixels. A [configuração de submódulos](../.gitmodules)
aponta para o LVGL. O Git registra uma revisão específica, não uma cópia dos
arquivos. Para o `ping_pong` você não precisa dessa dependência.

## Obtenha a versão usada pelo exemplo

O contêiner de desenvolvimento monta os diretórios das aplicações e da placa
separadamente. Um link simbólico para o diretório `deps` de uma placa pode
funcionar no host e quebrar no contêiner. Mesmo que sua placa tenha o LVGL,
o benchmark procura a biblioteca em `ulmk_apps/deps/lvgl`. Na máquina
anfitriã, a partir de `ulmk_apps/`, execute:

```sh
git submodule update --init -- deps/lvgl
git submodule status -- deps/lvgl
```

Se o CMake informar `LVGL submodule missing`, confira se existe o arquivo
`deps/lvgl/lvgl.h`. Um `-` no início da saída do segundo comando indica que
o submódulo não foi inicializado; `+` indica que a revisão local difere da
registrada pelo projeto. A versão prevista é a 9.5.0. Consulte `lv_version.h`
e `LICENCE.txt` no submódulo para verificar a versão e a licença.

## Encontre o trecho que você quer mudar

O [arquivo de compilação do benchmark](../lvgl_benchmark/CMakeLists.txt)
seleciona os fontes da biblioteca, exclui os drivers originais e alguns
codecs opcionais e usa uma [implementação local do benchmark](../lvgl_benchmark/demos/lv_demo_benchmark.c)
no lugar do arquivo original. Para ajustar a profundidade de cor e o heap,
comece por [lv_conf.h](../lvgl_benchmark/lv_conf.h). A integração com
[vídeo](../lvgl_benchmark/src/port_disp.c), [entrada](../lvgl_benchmark/src/port_indev.c)
e [relógio](../lvgl_benchmark/src/port_tick.c) fica fora da biblioteca.

**Exercício.** Onde procurar se o toque aparecer nas coordenadas erradas?
Compare as coordenadas de `touch_poll()` com a posição do ponteiro no LVGL.
Confira se o retorno é `1` antes de usar `x` e `y`.

A seguir: [Rode os exemplos de vídeo e toque](../docs/pt-BR/user-guide/index.md).
