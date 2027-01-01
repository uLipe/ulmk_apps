# De onde vem o LVGL do exemplo gráfico

[![Read this documentation in English](../docs/assets/icons/en.svg)](README.md)

O benchmark precisa de uma biblioteca gráfica para organizar os elementos
da tela e pintar os pixels. A configuração de submódulos em `.gitmodules`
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

O arquivo de compilação do benchmark seleciona os fontes da biblioteca,
exclui os drivers originais e alguns codecs opcionais e usa uma
implementação local do benchmark no lugar do arquivo original. Para
ajustar a profundidade de cor e o heap, comece por `lv_conf.h`. A
integração com vídeo, entrada e relógio fica fora da biblioteca.

O callback de entrada drena `ulmk_input_read()` até `ULMK_INPUT_SYNC`.
Só o retorno `1` torna `event` utilizável; X, Y e a tecla de toque precisam
ficar juntos até esse sync:

<!-- example: lvgl_benchmark/src/port_indev.c#pointer -->
```c
static ulmk_input_t input;

static void indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
	static lv_point_t point;
	static lv_indev_state_t state = LV_INDEV_STATE_RELEASED;
	ulmk_input_event_t event;
	lv_point_t next = point;
	lv_indev_state_t next_state = state;
	int rc;

	(void)indev;
	while ((rc = ulmk_input_read(&input, &event)) == 1) {
		if (event.type == ULMK_INPUT_SYNC) {
			point = next;
			state = next_state;
			break;
		}
		if (event.type == ULMK_INPUT_ABS && event.code == ULMK_INPUT_ABS_X) {
			next.x = event.value;
		} else if (event.type == ULMK_INPUT_ABS && event.code == ULMK_INPUT_ABS_Y) {
			next.y = event.value;
		} else if (event.type == ULMK_INPUT_KEY && event.code == ULMK_INPUT_KEY_TOUCH) {
			next_state = event.value ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
		}
	}
	if (rc < 0) {
		board_console_printf("lvgl: touch err=%d\r\n", rc);
	}
	data->point = point;
	data->state = state;
}
```

**Exercício.** Onde procurar se o toque aparecer nas coordenadas erradas?
Compare `event.value` de `ULMK_INPUT_ABS_X` e `ULMK_INPUT_ABS_Y` com a
posição do ponteiro no LVGL depois de `ULMK_INPUT_SYNC`. Confira se
`ulmk_input_read` devolveu `1` antes de usar `x` e `y`. Não existe
`touch_poll()`.

A seguir: [Rode os exemplos de vídeo e toque](../docs/pt-BR/user-guide/index.md).

## Referência

- [Submódulo](../.gitmodules) · [Compilação do benchmark](../lvgl_benchmark/CMakeLists.txt) · [lv_conf.h](../lvgl_benchmark/lv_conf.h)
- [Benchmark local](../lvgl_benchmark/demos/lv_demo_benchmark.c)
- [Vídeo](../lvgl_benchmark/src/port_disp.c) · [Entrada](../lvgl_benchmark/src/port_indev.c) · [Relógio](../lvgl_benchmark/src/port_tick.c)

