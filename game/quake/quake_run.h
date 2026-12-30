#ifndef GLANCE_QUAKE_RUN_H
#define GLANCE_QUAKE_RUN_H

#include <stdbool.h>

bool glance_quake_run(void);
void *glance_quake_arena(int *bytes);
void glance_quake_wait_input(void);
_Noreturn void glance_quake_finish(const char *error);
_Noreturn void glance_quake_shutdown(void);

#endif
