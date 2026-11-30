#include "profile.h"

namespace Profile {

/* OURS. The host's clock in seconds, or 0 when nothing is profiled. */
double (*clock)(void);
double        ms[SLOTS];
unsigned long count[COUNTS];

}
