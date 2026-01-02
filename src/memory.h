#ifndef MEMORY_H
#define MEMORY_H

#include <stdint.h>
#include "emulator.h"

// Memory map constants
#define INTERRUPT_VECTOR_TABLE 0x00000000  // IVT starts at 0
#define BIOS_DATA_AREA         0x00000400  // BIOS data area
#define VIDEO_BIOS_DATA        0x00000480  // Video BIOS data
#define EBDA_START             0x0009FC00  // Extended BIOS Data Area

// Memory functions
void memory_init(emulator_t* emu);
void memory_cleanup(emulator_t* emu);
uint8_t memory_read_byte(emulator_t* emu, uint32_t address);
uint16_t memory_read_word(emulator_t* emu, uint32_t address);
void memory_write_byte(emulator_t* emu, uint32_t address, uint8_t value);
void memory_write_word(emulator_t* emu, uint32_t address, uint16_t value);
uint32_t linear_address(uint16_t segment, uint16_t offset);

// BIOS functions
int memory_load_bios(emulator_t* emu, const char* filename);
void memory_map_bios(emulator_t* emu);

#endif // MEMORY_H