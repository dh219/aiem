#ifndef IO_H
#define IO_H

#include <stdint.h>
#include "emulator.h"

// Initialize I/O system
void io_init(void);

// I/O port functions
uint8_t io_read_byte(emulator_t* emu, uint16_t port);
uint16_t io_read_word(emulator_t* emu, uint16_t port);
void io_write_byte(emulator_t* emu, uint16_t port, uint8_t value);
void io_write_word(emulator_t* emu, uint16_t port, uint16_t value);

#endif // IO_H