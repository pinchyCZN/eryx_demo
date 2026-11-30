/*
 * OURS. Data watchpoints on the demo's thread, through the CPU's debug
 * registers: which instructions read or write an address.
 * tools/README-agent.txt 3.1.
 */
#ifndef WATCH_H
#define WATCH_H

/* Records the demo's thread and installs the exception handler. */
void watch_init(void);

/* ERYX_SHIM_WATCH: watches armed before the load (shim.c, first ShowWindow). */
void watch_arm_env(void);

/* WATCH add|del|clear|list|hits ...: replies as agent verbs do. */
int  watch_execute(const char *line, char *reply);

#endif
