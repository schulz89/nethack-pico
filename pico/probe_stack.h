#ifndef NH_PROBE_STACK_H
#define NH_PROBE_STACK_H

#include <stddef.h>

void probe_mark_stack(void);
size_t probe_stack_used(void);
size_t probe_stack_reserved(void);

#endif
