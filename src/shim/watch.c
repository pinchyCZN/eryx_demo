/*
 * OURS. Data watchpoints: the four x86 debug registers DR0 - DR3 set on
 * the demo's own thread, and a vectored exception handler that records
 * every hit - the address of the instruction after the access and the
 * frame - per watch. The handler never reads the watched memory itself:
 * that read would trap again, recursively, until the stack ran out.
 *
 *   WATCH add addr=X [len=1|2|4] [w]   a slot; w: writes only, else
 *                                      reads and writes
 *   WATCH del slot=N, WATCH clear      free one, or all
 *   WATCH list                         slots, with hit counts
 *   WATCH hits [slot=N]                every distinct instruction that
 *                                      hit, with its count and the first
 *                                      and last frame
 *
 * A data breakpoint traps AFTER the access, so the address recorded
 * is the next instruction's; the client names it. The debug registers
 * are per thread: only the demo's thread is watched, so the pipe
 * thread's READ never hits. A thread cannot set its own context
 * reliably, so a short-lived helper thread suspends the demo's
 * thread, sets the registers and resumes it, while the demo's thread
 * - the one running the verb - waits for the helper.
 *
 * x86 data breakpoints are 1, 2 or 4 bytes, aligned to their length.
 */
#include <windows.h>
#include <stdio.h>
#include <string.h>

#include "../agent/agent_core.h"
#include "shim.h"
#include "watch.h"

#define WATCH_SLOTS  4
#define SITES_MAX    64

typedef struct Site {
	DWORD    eip;
	unsigned count;
	unsigned first;
	unsigned last;
} Site;

typedef struct Watch {
	int      used;
	DWORD    addr;
	int      len;
	int      writesOnly;
	unsigned hits;
	int      sites;
	int      dropped;
	Site     site[SITES_MAX];
} Watch;

static Watch          g_watch[WATCH_SLOTS];
static DWORD          g_demoThread;
static CRITICAL_SECTION g_lock;

/* OURS. DR7 for the slots in use: local enable, R/W and LEN fields. */
static DWORD dr7_value(void)
{
	DWORD dr7 = 0;
	DWORD rw;
	DWORD ln;
	int   i;

	for (i = 0; i < WATCH_SLOTS; i++) {
		if (!g_watch[i].used) {
			continue;
		}
		rw = g_watch[i].writesOnly ? 1u : 3u;
		ln = g_watch[i].len == 1 ? 0u : g_watch[i].len == 2 ? 1u : 3u;
		dr7 |= 1u << (i * 2);
		dr7 |= ((ln << 2) | rw) << (16 + i * 4);
	}
	return dr7;
}

/* OURS. The helper thread: suspend the demo's thread, load the registers, resume it. */
static DWORD WINAPI apply_thread(void *param)
{
	HANDLE  t;
	CONTEXT c;
	DWORD   ok = 0;

	(void)param;
	t = OpenThread(THREAD_GET_CONTEXT | THREAD_SET_CONTEXT | THREAD_SUSPEND_RESUME, FALSE,
	               g_demoThread);
	if (t == NULL) {
		return 0;
	}
	if (SuspendThread(t) != (DWORD)-1) {
		memset(&c, 0, sizeof c);
		c.ContextFlags = CONTEXT_DEBUG_REGISTERS;
		if (GetThreadContext(t, &c)) {
			c.Dr0 = g_watch[0].used ? g_watch[0].addr : 0;
			c.Dr1 = g_watch[1].used ? g_watch[1].addr : 0;
			c.Dr2 = g_watch[2].used ? g_watch[2].addr : 0;
			c.Dr3 = g_watch[3].used ? g_watch[3].addr : 0;
			c.Dr6 = 0;
			c.Dr7 = dr7_value();
			ok = SetThreadContext(t, &c) ? 1 : 0;
		}
		ResumeThread(t);
	}
	CloseHandle(t);
	return ok;
}

/* OURS. Loads the slots into the demo thread's debug registers; 1 on success. */
static int apply(void)
{
	HANDLE h = CreateThread(NULL, 0, apply_thread, NULL, 0, NULL);
	DWORD  ok = 0;

	if (h == NULL) {
		return 0;
	}
	WaitForSingleObject(h, INFINITE);
	GetExitCodeThread(h, &ok);
	CloseHandle(h);
	return ok != 0;
}

/* OURS. Counts one hit of slot i at eip. */
static void record(int i, DWORD eip)
{
	Watch   *w = &g_watch[i];
	unsigned f = Agent_Frames();
	int      k;

	w->hits++;
	for (k = 0; k < w->sites; k++) {
		if (w->site[k].eip == eip) {
			w->site[k].count++;
			w->site[k].last = f;
			return;
		}
	}
	if (w->sites == SITES_MAX) {
		w->dropped++;
		return;
	}
	w->site[w->sites].eip = eip;
	w->site[w->sites].count = 1;
	w->site[w->sites].first = f;
	w->site[w->sites].last = f;
	w->sites++;
}

/* OURS. The single-step exception a data breakpoint raises: record it and carry on. */
static LONG CALLBACK on_exception(EXCEPTION_POINTERS *e)
{
	DWORD dr6;
	int   i;

	if (e->ExceptionRecord->ExceptionCode != EXCEPTION_SINGLE_STEP
	    || GetCurrentThreadId() != g_demoThread) {
		return EXCEPTION_CONTINUE_SEARCH;
	}
	dr6 = e->ContextRecord->Dr6;
	if ((dr6 & 0xf) == 0) {
		return EXCEPTION_CONTINUE_SEARCH;
	}
	EnterCriticalSection(&g_lock);
	for (i = 0; i < WATCH_SLOTS; i++) {
		if ((dr6 & (1u << i)) && g_watch[i].used) {
			record(i, e->ContextRecord->Eip);
		}
	}
	LeaveCriticalSection(&g_lock);
	e->ContextRecord->Dr6 = 0;
	return EXCEPTION_CONTINUE_EXECUTION;
}

/* OURS */
void watch_init(void)
{
	static int done;

	if (done) {
		return;
	}
	done = 1;
	g_demoThread = GetCurrentThreadId();
	InitializeCriticalSection(&g_lock);
	AddVectoredExceptionHandler(1, on_exception);
}

/*
 * OURS. ERYX_SHIM_WATCH=ADDR[:LEN][w],... - watches armed before the
 * load, so its reads are caught too. shim.c calls this from the demo
 * thread when the window first shows, before GL_Init loads anything.
 */
void watch_arm_env(void)
{
	char  spec[512];
	char *p;
	char *tok;
	char *colon;
	int   i = 0;

	if (GetEnvironmentVariableA("ERYX_SHIM_WATCH", spec, sizeof spec) == 0) {
		return;
	}
	watch_init();
	for (tok = strtok(spec, ","); tok != NULL && i < WATCH_SLOTS; tok = strtok(NULL, ",")) {
		memset(&g_watch[i], 0, sizeof g_watch[i]);
		g_watch[i].addr = strtoul(tok, &p, 16);
		g_watch[i].len = 4;
		colon = strchr(tok, ':');
		if (colon != NULL) {
			g_watch[i].len = (int)strtoul(colon + 1, &p, 10);
		}
		g_watch[i].writesOnly = strchr(tok, 'w') != NULL;
		g_watch[i].used = 1;
		i++;
	}
	shim_log("watch: ERYX_SHIM_WATCH armed %d slot(s): %s", i, apply() ? "ok" : "FAILED");
}

/* OURS. WATCH add addr=X [len=N] [w]. */
static int cmd_add(const char *line, char *reply)
{
	unsigned long addr = 0;
	unsigned long len = 4;
	int           i;

	if (!Agent_ArgU32(line, "addr", &addr)) {
		Agent_Say(reply, "ERR WATCH add needs addr=X\n");
		return 1;
	}
	Agent_ArgU32(line, "len", &len);
	if ((len != 1 && len != 2 && len != 4) || (addr & (len - 1)) != 0) {
		Agent_Say(reply, "ERR len=1, 2 or 4, and addr aligned to it\n");
		return 1;
	}
	for (i = 0; i < WATCH_SLOTS && g_watch[i].used; i++) {
	}
	if (i == WATCH_SLOTS) {
		Agent_Say(reply, "ERR all %d watch slots in use\n", WATCH_SLOTS);
		return 1;
	}
	memset(&g_watch[i], 0, sizeof g_watch[i]);
	g_watch[i].used = 1;
	g_watch[i].addr = addr;
	g_watch[i].len = (int)len;
	g_watch[i].writesOnly = Agent_ArgFlag(line, "w");
	if (!apply()) {
		g_watch[i].used = 0;
		Agent_Say(reply, "ERR could not set the debug registers\n");
		return 1;
	}
	Agent_Say(reply, "OK WATCH slot=%d addr=%08lx len=%lu %s\n", i, addr, len,
	          g_watch[i].writesOnly ? "w" : "rw");
	return 1;
}

/* OURS. WATCH list, or WATCH hits [slot=N]. */
static int cmd_report(const char *line, char *reply, int sites)
{
	unsigned long only = WATCH_SLOTS;
	int           i;
	int           k;
	int           lines = 0;

	Agent_ArgU32(line, "slot", &only);
	EnterCriticalSection(&g_lock);
	for (i = 0; i < WATCH_SLOTS; i++) {
		if (g_watch[i].used && (only == WATCH_SLOTS || only == (unsigned long)i)) {
			lines++;
			if (sites) {
				lines += g_watch[i].sites;
			}
		}
	}
	Agent_Say(reply, "OK WATCH lines=%d\n", lines);
	for (i = 0; i < WATCH_SLOTS; i++) {
		Watch *w = &g_watch[i];

		if (!w->used || (only != WATCH_SLOTS && only != (unsigned long)i)) {
			continue;
		}
		Agent_Say(reply, "slot=%d addr=%08lx len=%d %s hits=%u sites=%d dropped=%d\n", i,
		          w->addr, w->len, w->writesOnly ? "w" : "rw", w->hits, w->sites, w->dropped);
		for (k = 0; sites && k < w->sites; k++) {
			Agent_Say(reply, "  ra=%08lx n=%u frames=%u-%u\n", w->site[k].eip,
			          w->site[k].count, w->site[k].first, w->site[k].last);
		}
	}
	LeaveCriticalSection(&g_lock);
	return 1;
}

/* OURS. WATCH del slot=N, or WATCH clear. */
static int cmd_free(const char *line, char *reply, int all)
{
	unsigned long slot = WATCH_SLOTS;
	int           i;

	if (!all && (!Agent_ArgU32(line, "slot", &slot) || slot >= WATCH_SLOTS)) {
		Agent_Say(reply, "ERR WATCH del needs slot=0..%d\n", WATCH_SLOTS - 1);
		return 1;
	}
	for (i = 0; i < WATCH_SLOTS; i++) {
		if (all || (unsigned long)i == slot) {
			g_watch[i].used = 0;
		}
	}
	apply();
	Agent_Say(reply, "OK WATCH %s\n", all ? "clear" : "del");
	return 1;
}

/* OURS */
int watch_execute(const char *line, char *reply)
{
	const char *sub = line + 5;

	while (*sub == ' ') {
		sub++;
	}
	if (strncmp(sub, "add", 3) == 0) {
		return cmd_add(line, reply);
	} else if (strncmp(sub, "del", 3) == 0) {
		return cmd_free(line, reply, 0);
	} else if (strncmp(sub, "clear", 5) == 0) {
		return cmd_free(line, reply, 1);
	} else if (strncmp(sub, "list", 4) == 0) {
		return cmd_report(line, reply, 0);
	} else if (strncmp(sub, "hits", 4) == 0) {
		return cmd_report(line, reply, 1);
	}
	Agent_Say(reply, "ERR WATCH add|del|clear|list|hits\n");
	return 1;
}
