/* SPDX-License-Identifier: MIT */
/*
 * silicon_cap_neg — capability / privilege negative matrix (HIL).
 *
 * USER (IO=0, ULMK_CAP_NONE): privileged syscalls → ULMK_EPERM.
 * DRIVER without SPAWN/KILL/GRANT_CAP: those CAP gates → ULMK_EPERM;
 * seeded MAP_PERIPH|IRQ still work (positive control).
 *
 * HIL: SILICON_CAP_NEG: PASS  scratch 0xCA91  silicon_cap_neg_done().
 */

#include <stdint.h>
#include <stddef.h>
#include <ulmk/microkernel.h>
#include <ulmk_device.h>
#include <ulmk/linker.h>

#ifdef SILICON_BOOT_RESOURCES
#include <ulmk/resources.h>
#endif

#ifdef ULMK_RESOURCE_ID_ASCLIN0
#define PROBE_ID	ULMK_RESOURCE_ID_ASCLIN0
#elif defined(ULMK_RESOURCE_ID_CONSOLE)
#define PROBE_ID	ULMK_RESOURCE_ID_CONSOLE
#else
#define PROBE_ID	1u
#endif

void board_console_putc(char c);
void board_console_puts(const char *s);
void ulmk_board_hil_mark(uint32_t n);

/* QEMU boards may omit HIL scratch; silicon BSP provides a strong symbol. */
static ULMK_PRIVATE int g_pass;
static ULMK_PRIVATE int g_fail;
static ULMK_PRIVATE ulmk_notif_t g_done;
static ULMK_PRIVATE volatile int g_user_spawn_eperm;
static ULMK_PRIVATE volatile int g_user_kill_eperm;
static ULMK_PRIVATE volatile int g_user_sus_eperm;
static ULMK_PRIVATE volatile int g_user_irq_eperm;
static ULMK_PRIVATE volatile int g_user_heap_eperm;
static ULMK_PRIVATE volatile int g_user_mmap_eperm;
static ULMK_PRIVATE volatile int g_user_cap_eperm;
static ULMK_PRIVATE volatile int g_drv_spawn_eperm;
static ULMK_PRIVATE volatile int g_drv_kill_eperm;
static ULMK_PRIVATE volatile int g_drv_cap_eperm;
static ULMK_PRIVATE volatile int g_drv_irq_ok;
static ULMK_PRIVATE volatile int g_drv_mmap_ok;
static ULMK_PRIVATE ulmk_tid_t g_victim;

static void put_u32(uint32_t v)
{
	char buf[10];
	int  i = 0;

	if (v == 0u) {
		board_console_putc('0');
		return;
	}
	while (v) {
		buf[i++] = (char)('0' + (v % 10u));
		v /= 10u;
	}
	while (i--)
		board_console_putc(buf[i]);
}

static void progress(const char *section)
{
	board_console_puts("> ");
	board_console_puts(section);
	board_console_putc('\n');
}

static void check(const char *name, int ok)
{
	board_console_puts(ok ? ".ok " : ".FAIL ");
	board_console_puts(name);
	board_console_putc('\n');
	if (ok)
		g_pass++;
	else
		g_fail++;
}

#define CHECK(name, cond) check((name), (cond) ? 1 : 0)

static int is_eperm(int rc)
{
	return rc == ULMK_EPERM;
}

/*
 * SPAWN failures surface as the raw errno in the TID word (router returns
 * before ulmk_kern_thread_spawn).  ULMK_TID_INVALID (0) is a pool/attr fail.
 */
static int tid_is_eperm(ulmk_tid_t tid)
{
	return (int32_t)(uintptr_t)tid == ULMK_EPERM;
}

static ulmk_tid_t spawn(const char *name, void (*entry)(void *), void *arg,
			uint8_t prio, uint32_t caps, ulmk_privilege_t priv)
{
	ulmk_thread_attr_t a = {0};

	a.name       = name;
	a.entry      = entry;
	a.arg        = arg;
	a.priority   = prio;
	a.stack_size = 1024u;
	a.privilege  = priv;
	a.caps       = caps;
	a.cpu = 0u;
	return ulmk_thread_create(&a);
}

static void idle_victim(void *arg)
{
	(void)arg;
	for (;;)
		ulmk_thread_yield();
}

static void user_probe(void *arg)
{
	ulmk_thread_attr_t a = {0};
	ulmk_notif_t       n;
	void              *p;
	ulmk_tid_t         tid;

	(void)arg;

	a.name       = "x";
	a.entry      = idle_victim;
	a.arg        = NULL;
	a.priority   = 200u;
	a.stack_size = 512u;
	a.privilege  = ULMK_PRIV_USER;
	a.caps       = ULMK_CAP_INHERIT;
	a.cpu = 0u;
	tid = ulmk_thread_create(&a);
	g_user_spawn_eperm = tid_is_eperm(tid);

	g_user_kill_eperm = is_eperm(ulmk_thread_kill(g_victim));
	g_user_sus_eperm  = is_eperm(ulmk_thread_suspend(g_victim));

	n = ulmk_notif_create();
	g_user_irq_eperm = is_eperm(ulmk_irq_bind(5u, n, 0u));
	if (n != ULMK_NOTIF_INVALID)
		ulmk_notif_destroy(n);

	g_user_heap_eperm = (ulmk_malloc(64u) == NULL);

	p = ulmk_mem_map_resource(PROBE_ID, ULMK_PERM_READ);
	g_user_mmap_eperm = (p == NULL);

	g_user_cap_eperm = is_eperm(ulmk_cap_grant(g_victim, ULMK_CAP_SPAWN));

	ulmk_notif_signal(g_done, 0x1u);
	ulmk_thread_exit();
}

static void driver_probe(void *arg)
{
	const ulmk_boot_resource_t *own = arg;
	ulmk_thread_attr_t a = {0};
	ulmk_notif_t       n;
	void              *p;
	ulmk_tid_t         tid;

	a.name       = "y";
	a.entry      = idle_victim;
	a.arg        = NULL;
	a.priority   = 200u;
	a.stack_size = 512u;
	a.privilege  = ULMK_PRIV_USER;
	a.caps       = ULMK_CAP_INHERIT;
	a.cpu = 0u;
	tid = ulmk_thread_create(&a);
	g_drv_spawn_eperm = tid_is_eperm(tid);

	g_drv_kill_eperm = is_eperm(ulmk_thread_kill(g_victim));
	g_drv_cap_eperm  = is_eperm(ulmk_cap_grant(g_victim, ULMK_CAP_SPAWN));

	n = ulmk_notif_create();
	g_drv_irq_ok = (n != ULMK_NOTIF_INVALID) &&
		       (ulmk_irq_bind(6u, n, 0u) == ULMK_OK);
	if (n != ULMK_NOTIF_INVALID)
		ulmk_notif_destroy(n);

	p = ulmk_mem_map_resource(PROBE_ID, ULMK_PERM_READ);
	g_drv_mmap_ok = own && (uintptr_t)p == own->base &&
			ulmk_mem_unmap(p, own->size) == ULMK_OK;

	ulmk_notif_signal(g_done, 0x2u);
	ulmk_thread_exit();
}

void __attribute__((noinline)) silicon_cap_neg_done(void)
{
}

#if defined(ULMK_RESOURCE_ID_ASCLIN0) && defined(ULMK_RESOURCE_ID_P00)
#define MMIO_READY	(1u << 8)
#define MMIO_ALIVE	(1u << 9)
static ULMK_PRIVATE ulmk_notif_t g_step;

/* Read-only controls: ASCLIN0.CLC and P00.OUT have no FIFO side effects. */
static void mmio_probe(void *arg)
{
	volatile uint32_t *own;

	if (ulmk_mem_map_resource(ULMK_RESOURCE_ID_P00, ULMK_PERM_READ) ||
	    ulmk_mem_map(arg, ULMK_DT_P00_SIZE, ULMK_PERM_READ, ULMK_MMAP_PERIPH) ||
	    ulmk_mem_map((void *)ULMK_DT_ASCLIN0_BASE, ULMK_DT_ASCLIN0_SIZE,
			 ULMK_PERM_READ, ULMK_MMAP_SHARED)) {
		ulmk_thread_exit();
	}
	own = ulmk_mem_map_resource(PROBE_ID, ULMK_PERM_READ);
	if ((uintptr_t)own != ULMK_DT_ASCLIN0_BASE) {
		ulmk_thread_exit();
	}
	(void)*own;
	if (ulmk_notif_signal(g_done, MMIO_READY) != ULMK_OK) {
		ulmk_thread_exit();
	}
	(void)*(volatile uint32_t *)arg;
	if (ulmk_notif_signal(g_done, MMIO_ALIVE) != ULMK_OK) {
		ulmk_board_hil_mark(0xDEADu);
	}
	ulmk_thread_exit();
}

static void granted_reader(void *arg)
{
	volatile uint32_t *port = arg;
	uint32_t bits;

	if (ulmk_notif_wait(g_step, 1u, &bits) != ULMK_OK) {
		ulmk_thread_exit();
	}
	(void)*port;
	if (ulmk_notif_signal(g_done, MMIO_READY) != ULMK_OK ||
	    ulmk_notif_wait(g_step, 2u, &bits) != ULMK_OK) {
		ulmk_thread_exit();
	}
	/* The ID survives revoke, but access requires a fresh mapping. */
	(void)*port;
	if (ulmk_notif_signal(g_done, MMIO_ALIVE) != ULMK_OK) {
		ulmk_board_hil_mark(0xDEADu);
	}
	ulmk_thread_exit();
}

static void check_grant(void *port)
{
	ulmk_thread_attr_t a = {
		.name = "p00", .entry = granted_reader, .arg = port,
		.priority = 10u, .cpu = 1u, .stack_size = 2048u,
		.privilege = ULMK_PRIV_DRIVER, .caps = ULMK_CAP_MAP_PERIPH,
		.resource_mask = UINT64_C(1) << ULMK_RESOURCE_ID_P00,
	};
	uint32_t bits;
	ulmk_tid_t tid;

	g_step = ulmk_notif_create();
	CHECK("p00_step", g_step != ULMK_NOTIF_INVALID);
	if (g_step == ULMK_NOTIF_INVALID) {
		return;
	}
	tid = ulmk_thread_create(&a);
	CHECK("p00_grant", tid && !tid_is_eperm(tid) &&
	      ulmk_mem_grant(port, ULMK_DT_P00_SIZE, tid, ULMK_PERM_READ) == ULMK_OK &&
	      ulmk_notif_signal(g_step, 1u) == ULMK_OK &&
	      ulmk_notif_wait_timeout(g_done, MMIO_READY, &bits, 100u) == ULMK_OK);
	CHECK("p00_revoke", ulmk_mem_revoke(port, tid) == ULMK_OK &&
	      ulmk_notif_signal(g_step, 2u) == ULMK_OK &&
	      ulmk_notif_wait_timeout(g_done, MMIO_ALIVE, &bits, 50u) == ULMK_ETIMEOUT &&
	      ulmk_thread_priority_get(tid) == ULMK_ESRCH);
	CHECK("p00_cleanup", ulmk_notif_destroy(g_step) == ULMK_OK);
}

static void check_mmio(void)
{
	ulmk_thread_attr_t a = {
		.name = "asclin", .entry = mmio_probe, .priority = 10u,
		.stack_size = 2048u, .privilege = ULMK_PRIV_DRIVER,
		.caps = ULMK_CAP_MAP_PERIPH | ULMK_CAP_MAP_SHARED,
		.resource_mask = UINT64_C(1) << PROBE_ID,
	};
	uint32_t bits;
	ulmk_tid_t tid;

	CHECK("mmio_extent", !ulmk_mem_map((void *)ULMK_DT_P00_BASE,
					   ULMK_DT_P00_SIZE + 8u, ULMK_PERM_READ,
					   ULMK_MMAP_PERIPH));
	CHECK("mmio_nx", !ulmk_mem_map_resource(PROBE_ID, ULMK_PERM_READ | ULMK_PERM_EXEC));
	a.arg = ulmk_mem_map_resource(ULMK_RESOURCE_ID_P00, ULMK_PERM_READ);
	CHECK("p00_map", (uintptr_t)a.arg == ULMK_DT_P00_BASE);
	if ((uintptr_t)a.arg != ULMK_DT_P00_BASE) {
		return;
	}
	tid = ulmk_thread_create(&a);
	CHECK("p00_grant_denied", tid && !tid_is_eperm(tid) &&
	      ulmk_mem_grant(a.arg, ULMK_DT_P00_SIZE, tid, ULMK_PERM_READ) == ULMK_EPERM);
	(void)*(volatile uint32_t *)a.arg;
	CHECK("asclin_only", ulmk_notif_wait_timeout(g_done, MMIO_READY, &bits, 100u) ==
	      ULMK_OK);
	CHECK("p00_direct_fault", ulmk_notif_wait_timeout(g_done, MMIO_ALIVE, &bits, 50u) ==
	      ULMK_ETIMEOUT && ulmk_thread_priority_get(tid) == ULMK_ESRCH);
	check_grant(a.arg);
	CHECK("p00_unmap", ulmk_mem_unmap(a.arg, ULMK_DT_P00_SIZE) == ULMK_OK);
}
#endif

/* The parent received only resource 0. Its child cannot recover resource 1
 * even though both were available to root at boot. */
static void delegate_probe(void *arg)
{
	ulmk_thread_attr_t a = {
		.name = "leaf", .entry = idle_victim, .priority = 200u,
		.stack_size = 1024u, .privilege = ULMK_PRIV_USER,
		.caps = ULMK_CAP_MAP_SHARED, .resource_mask = UINT64_C(1),
	};
	ulmk_tid_t leaf;
	uint32_t result = 0x4u;

	(void)arg;
	leaf = ulmk_thread_create(&a);
	if (leaf != ULMK_TID_INVALID && !tid_is_eperm(leaf) &&
	    ulmk_thread_kill(leaf) == ULMK_OK) {
		result |= 0x8u;
	}
	a.resource_mask |= UINT64_C(2);
	if (ulmk_thread_create(&a) == ULMK_TID_INVALID) {
		result |= 0x10u;
	}
	if (ulmk_cap_grant(g_victim, ULMK_CAP_IRQ) == ULMK_EPERM) {
		result |= 0x20u;
	}
	if (ulmk_notif_signal(g_done, result) != ULMK_OK) {
		ulmk_board_hil_mark(0xDEADu);
	}
	ulmk_thread_exit();
}

static void check_delegation(void)
{
	ulmk_thread_attr_t a = {
		.name = "delegate", .entry = delegate_probe, .priority = 10u,
		.stack_size = 2048u, .privilege = ULMK_PRIV_DRIVER,
		.caps = ULMK_CAP_SPAWN | ULMK_CAP_KILL | ULMK_CAP_GRANT_CAP |
			ULMK_CAP_MAP_SHARED,
		.resource_mask = UINT64_C(1),
	};
	ulmk_tid_t tid;
	uint32_t bits;

	tid = ulmk_thread_create(&a);
	CHECK("delegate", tid != ULMK_TID_INVALID && !tid_is_eperm(tid) &&
	      ulmk_notif_wait_timeout(g_done, 0x3cu, &bits, 100u) == ULMK_OK &&
	      bits == 0x3cu);
}

void ulmk_root_thread(const ulmk_boot_info_t *info)
{
	uint32_t bits = 0u;
	const int has_pair = info && (info->resource_mask & 3u) == 3u;
	ulmk_thread_attr_t driver = {
		.name = "dprobe", .entry = driver_probe, .priority = 10u,
		.stack_size = 1024u, .privilege = ULMK_PRIV_DRIVER,
		.caps = ULMK_CAP_MAP_PERIPH | ULMK_CAP_IRQ,
		.resource_mask = UINT64_C(1) << PROBE_ID,
		.arg = (void *)ulmk_boot_resource(info, PROBE_ID),
	};
	ulmk_tid_t tid;

	ulmk_board_hil_mark(1u);
	if (ulmk_device_manager_init(info) != ULMK_OK) {
		ulmk_thread_exit();
	}
	ulmk_board_hil_mark(3u);

	board_console_puts("SILICON_CAP_NEG: begin\n");
	g_pass = 0;
	g_fail = 0;

	g_done = ulmk_notif_create();
	g_victim = spawn("victim", idle_victim, NULL, 200u, ULMK_CAP_NONE,
			 ULMK_PRIV_USER);
	CHECK("victim", g_victim != ULMK_TID_INVALID);

	progress("user/eperm");
	spawn("uprobe", user_probe, NULL, 10u, ULMK_CAP_NONE, ULMK_PRIV_USER);
	bits = 0u;
	ulmk_notif_wait(g_done, 0x1u, &bits);
	CHECK("u_spawn", g_user_spawn_eperm);
	CHECK("u_kill", g_user_kill_eperm);
	CHECK("u_sus", g_user_sus_eperm);
	CHECK("u_irq", g_user_irq_eperm);
	CHECK("u_heap", g_user_heap_eperm);
	CHECK("u_mmap", g_user_mmap_eperm);
	CHECK("u_cap", g_user_cap_eperm);

	progress("drv/cap");
	tid = ulmk_thread_create(&driver);
	CHECK("dprobe", tid && !tid_is_eperm(tid) &&
	      ulmk_notif_wait_timeout(g_done, 0x2u, &bits, 100u) == ULMK_OK);
	CHECK("d_spawn", g_drv_spawn_eperm);
	CHECK("d_kill", g_drv_kill_eperm);
	CHECK("d_cap", g_drv_cap_eperm);
	CHECK("d_irq_ok", g_drv_irq_ok);
	CHECK("d_mmap_ok", g_drv_mmap_ok);
#if defined(ULMK_RESOURCE_ID_ASCLIN0) && defined(ULMK_RESOURCE_ID_P00)
	check_mmio();
#endif

	progress("root/pos");
	CHECK("r_spawn",
	      spawn("ok", idle_victim, NULL, 200u, 0u, ULMK_PRIV_USER) !=
	      ULMK_TID_INVALID);
	CHECK("r_cap", ulmk_cap_grant(g_victim, ULMK_CAP_SPAWN) == ULMK_OK);
	/* Root runs as DRIVER: a KERNEL child would escape its privilege. */
	CHECK("r_priv_esc",
	      spawn("k", idle_victim, NULL, 200u, 0u, ULMK_PRIV_KERNEL) ==
	      ULMK_TID_INVALID);
	CHECK("r_grant_mask",
	      ulmk_cap_grant(g_victim, ULMK_CAP_NONE) == ULMK_EPERM);
	if (has_pair) {
		check_delegation();
	} else {
		board_console_puts("skip delegate: requires resources 0 and 1\n");
	}

	board_console_puts("SILICON_CAP_NEG: REPORT\n");
	board_console_puts("pass=");
	put_u32((uint32_t)g_pass);
	board_console_puts(" fail=");
	put_u32((uint32_t)g_fail);
	board_console_putc('\n');

	if (g_fail == 0) {
		ulmk_board_hil_mark(0xCA91u);
		board_console_puts("SILICON_CAP_NEG: PASS\n");
	} else {
		ulmk_board_hil_mark(0xDEADu);
		board_console_puts("SILICON_CAP_NEG: FAIL\n");
	}

	silicon_cap_neg_done();
	ulmk_thread_exit();
}
