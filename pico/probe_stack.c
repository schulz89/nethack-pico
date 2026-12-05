#include <stdint.h>

#include "hardware/sync.h"
#include "probe_stack.h"

#define STACK_MARK ((uint32_t) 0x9ea3706bu)

extern uint32_t __StackTop, __StackBottom;

size_t probe_stack_reserved(void)
{
    return (uintptr_t)&__StackTop - (uintptr_t)&__StackBottom;
}

void probe_mark_stack(void)
{
    uint32_t irq_state = save_and_disable_interrupts();
    uintptr_t sp;
    __asm volatile("mov %0, sp" : "=r"(sp));
    /* Leave the currently active frames and a small gap untouched. */
    for (uintptr_t p = (uintptr_t)&__StackBottom; p + 64 < sp; p += 4)
        *(volatile uint32_t *)p = STACK_MARK;
    restore_interrupts(irq_state);
}

size_t probe_stack_used(void)
{
    uintptr_t p = (uintptr_t)&__StackBottom;
    while (p < (uintptr_t)&__StackTop && *(volatile uint32_t *)p == STACK_MARK)
        p += 4;
    return (uintptr_t)&__StackTop - p;
}
