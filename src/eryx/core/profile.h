/*
 * OURS. Frame profiling for --capture --profile (docs/subsystems/port.txt
 * 3.2): milliseconds per slot on the host's clock, and gl1's counts.
 * With no clock set, a Scope costs one test.
 */
#ifndef ERYX_PROFILE_H
#define ERYX_PROFILE_H

namespace Profile {

enum {
	END,        /* gl1::End, the flushes it makes included */
	FLUSH,      /* gl1's flush: uniforms, upload and draw */
	CUBES,      /* Map_DrawCubes */
	OBJECTS,    /* Map_DrawObjects */
	ID0,        /* Obj_DrawById, by id: ID0 + id */
	SLOTS = ID0 + 26
};

/* Vertices given, glEnd calls, vertices drawn, draws, what flushed each, and shapes recorded. */
enum {
	VERTICES, ENDS, DRAWN, DRAWS, BY_KEY, BY_MATRICES, BY_SUBMIT, RECORDS, COUNTS
};

extern double (*clock)(void);
extern double ms[SLOTS];
extern unsigned long count[COUNTS];

/* OURS. Adds the time from here to the end of the block to a slot. */
struct Scope {
	int    slot;
	double from;

	explicit Scope(int s) : slot(s), from(clock != 0 ? clock() : 0.0) {}
	~Scope()
	{
		if (clock != 0) {
			ms[slot] += (clock() - from) * 1000.0;
		}
	}
};

}

#endif
