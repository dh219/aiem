#ifndef DEBUG_H
#define DEBUG_H

#include "emulator.h"

// Forward declaration
struct x86emu_s;

void debug_disasm_instruction(emulator_t* emu, uint32_t address);
void debug_trace_execution(emulator_t* emu, struct x86emu_s* x86);

#endif