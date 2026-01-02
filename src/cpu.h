#ifndef CPU_H
#define CPU_H

#include <stdint.h>
#include <x86emu/x86emu.h>
#include "emulator.h"

// CPU interface
void cpu_init(emulator_t* emu);
void cpu_reset(emulator_t* emu);
int cpu_execute(emulator_t* emu, unsigned cycles);
int cpu_single_step(emulator_t* emu);
void cpu_interrupt(emulator_t* emu, uint8_t int_num);
uint8_t cpu_read_byte(emulator_t* emu, uint32_t address);
uint16_t cpu_read_word(emulator_t* emu, uint32_t address);
void cpu_write_byte(emulator_t* emu, uint32_t address, uint8_t value);
void cpu_write_word(emulator_t* emu, uint32_t address, uint16_t value);

// libx86emu callback functions
unsigned cpu_memio_handler(x86emu_t* emu, uint32_t addr, uint32_t* val, unsigned type);
int cpu_intr_handler(x86emu_t* emu, uint8_t num, unsigned type);

#endif // CPU_H