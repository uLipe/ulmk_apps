/* SPDX-License-Identifier: MIT */
#include <assert.h>
#include <stdint.h>
#include "freertos_priv.h"

static QueueHandle_t queue;
static SemaphoreHandle_t sem;
static TaskHandle_t task;
static const char *expected;
static uint32_t sample = 42u;
static uint32_t sleep_ms;

/*
 * Script: s signal, p poll, t timeout, w wake without a state change.
 * During an indefinite wait a peer may enqueue (+), dequeue (-), give
 * a semaphore (g) or notify the task (n).
 */
uint32_t mock_syscall(uint32_t nr, uintptr_t notif, uintptr_t mask,
		      uintptr_t bits, uintptr_t ms)
{
	static uint32_t next_id;
	uint32_t value;
	char action;

	switch (nr) {
	case ULMK_SYS_NOTIF_CREATE:
		return ++next_id;
	case ULMK_SYS_NOTIF_DESTROY:
		assert(notif == next_id);
		return ULMK_OK;
	case ULMK_SYS_SLEEP:
		sleep_ms = (uint32_t)notif;
		return ULMK_OK;
	case ULMK_SYS_THREAD_SELF:
	case ULMK_SYS_THREAD_SPAWN:
		return 7u;
	}
	assert(notif == next_id);
	assert(mask == (task ? 2u : 1u));
	assert(expected && *expected);
	action = *expected++;
	switch (nr) {
	case ULMK_SYS_NOTIF_POLL:
		assert(action == 'p');
		return 0u;
	case ULMK_SYS_NOTIF_SIGNAL:
		assert(action == 's');
		return ULMK_OK;
	case ULMK_SYS_NOTIF_WAIT_TIMEOUT:
		assert(ms == 30u); /* 3 ticks at 100 Hz */
		assert(action == 't' || action == 'w');
		if (action == 't') {
			return ULMK_ETIMEOUT;
		}
		break;
	case ULMK_SYS_NOTIF_WAIT:
		if (action == '+') {
			assert(xQueueSend(queue, &sample, 0) == pdPASS);
		} else if (action == '-') {
			assert(xQueueReceive(queue, &value, 0) == pdPASS);
			assert(value == 1u);
		} else if (action == 'n') {
			assert(xTaskNotifyGive(task) == pdPASS);
		} else {
			assert(action == 'g');
			assert(xSemaphoreGive(sem) == pdTRUE);
		}
		break;
	default:
		assert(0);
	}
	*(uint32_t *)bits = (uint32_t)mask;
	return ULMK_OK;
}

static void test_empty(void)
{
	uint32_t value = 7u;

	expected = "";
	assert(xQueueReceive(queue, &value, 0) == errQUEUE_EMPTY);
	expected = "wpt";
	assert(xQueueReceive(queue, &value, 3) == errQUEUE_EMPTY);
	assert(!*expected && value == 7u);
	expected = "+sps";
	assert(xQueueReceive(queue, &value, portMAX_DELAY) == pdPASS);
	assert(!*expected && value == sample);
}

static void test_full(void)
{
	uint32_t one = 1u;
	uint32_t two = 2u;
	uint32_t value;

	expected = "ss";
	assert(xQueueSend(queue, &one, 0) == pdPASS);
	assert(xQueueSend(queue, &two, 0) == pdPASS);
	assert(!*expected);
	assert(xQueueSend(queue, &sample, 0) == errQUEUE_FULL);
	expected = "wpt";
	assert(xQueueSendToFront(queue, &sample, 3) == errQUEUE_FULL);
	assert(!*expected && uxQueueMessagesWaiting(queue) == 2u);
	expected = "-spsss";
	assert(xQueueSendToFront(queue, &sample, portMAX_DELAY) == pdPASS);
	assert(xQueueReceive(queue, &value, 0) == pdPASS && value == sample);
	assert(xQueueReceive(queue, &value, 0) == pdPASS && value == two);
	assert(!*expected);
}

/* doc:start binary */
static void test_binary_semaphore(void)
{
	sem = xSemaphoreCreateBinary();
	assert(sem);
	assert(xSemaphoreTake(sem, 0) == pdFALSE);
	expected = "wpt";
	assert(xSemaphoreTake(sem, 3) == pdFALSE && !*expected);
	expected = "gsp";
	assert(xSemaphoreTake(sem, portMAX_DELAY) == pdTRUE && !*expected);
	assert(xSemaphoreTake(sem, 0) == pdFALSE);
	expected = "s";
	assert(xSemaphoreGive(sem) == pdTRUE && !*expected);
	assert(xSemaphoreGive(sem) == pdFALSE);
	vSemaphoreDelete(sem);
	assert(xSemaphoreTake(sem, 0) == pdFALSE);
}
/* doc:end binary */

static void test_overwrite(void)
{
	uint32_t value = 0u;

	assert(xQueueOverwrite(queue, &sample) == pdFAIL);
	vQueueDelete(queue);
	assert(xQueueSend(queue, &sample, 0) == errQUEUE_FULL);
	queue = xQueueCreate(1u, sizeof(sample));
	assert(queue);
	expected = "sss";
	assert(xQueueOverwrite(queue, &value) == pdPASS);
	assert(xQueueOverwrite(queue, &sample) == pdPASS);
	assert(uxQueueMessagesWaiting(queue) == 1u);
	assert(xQueueReceive(queue, &value, 0) == pdPASS);
	assert(!*expected && value == sample);
	vQueueDelete(queue);
}

static void unused_entry(void *arg)
{
	(void)arg;
	assert(0);
}

static void test_task_notifications(void)
{
	uint32_t value;

	vTaskDelay(0u);
	assert(sleep_ms == 1u);
	vTaskDelay(3u);
	assert(sleep_ms == 30u);
	vTaskDelay(portMAX_DELAY);
	assert(sleep_ms == UINT32_MAX);

	assert(xTaskCreate(unused_entry, NULL, 128u, NULL, 1u, &task) == pdPASS);
	assert(xTaskNotifyWait(0, 0, &value, 0) == pdFALSE);
	expected = "t";
	assert(xTaskNotifyWait(0, 0, &value, 3) == pdFALSE && !*expected);
	expected = "nsp";
	assert(xTaskNotifyWait(0, 1u, &value, portMAX_DELAY) == pdTRUE);
	assert(value == 1u && !*expected);
	expected = "wpt";
	assert(ulTaskNotifyTake(pdTRUE, 3) == 0u && !*expected);
	expected = "nsp";
	assert(ulTaskNotifyTake(pdTRUE, portMAX_DELAY) == 1u && !*expected);
	expected = "sp";
	assert(xTaskNotify(task, 3u, eSetBits) == pdPASS);
	assert(xTaskNotifyWait(1u, 0, &value, 0) == pdTRUE);
	assert(value == 2u && !*expected);
	assert(ulTaskNotifyTake(pdFALSE, 0) == 2u);
	assert(ulTaskNotifyTake(pdTRUE, 0) == 1u);
}

static void on_expiry(TimerHandle_t timer)
{
	uint32_t *calls = pvTimerGetTimerID(timer);

	(*calls)++;
}

static void test_timers(void)
{
	uint32_t once = 0u;
	uint32_t periodic = 0u;
	TimerHandle_t a;
	TimerHandle_t b;

	a = xTimerCreate(NULL, 3u, pdFALSE, &once, on_expiry);
	b = xTimerCreate(NULL, 3u, pdTRUE, &periodic, on_expiry);
	assert(a && b && xTimerStart(a, 0) && xTimerStart(b, 0));
	fr_timers_on_tick(2u);
	assert(!once && !periodic);
	fr_timers_on_tick(3u);
	assert(once == 1u && periodic == 1u);
	fr_timers_on_tick(6u);
	assert(once == 1u && periodic == 2u);
	assert(xTimerDelete(a, 0) && xTimerStop(b, 0));
	fr_timers_on_tick(9u);
	assert(once == 1u && periodic == 2u);
	assert(xTimerDelete(b, 0));
}

int main(void)
{
	assert(fr_ticks_to_ms(0) == 0u);
	assert(fr_ticks_to_ms(portMAX_DELAY) == portMAX_DELAY);
	queue = xQueueCreate(2u, sizeof(sample));
	assert(queue);
	test_empty();
	test_full();
	test_overwrite();
	test_binary_semaphore();
	test_task_notifications();
	test_timers();
	return 0;
}
