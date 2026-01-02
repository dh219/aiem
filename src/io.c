#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "emulator.h"
#include "video.h"

// Super simple I/O state
static struct {
    uint8_t cmos_index;
    uint8_t cmos_data[128];
    uint8_t kbd_status;
    uint8_t kbd_data;
    uint8_t pic1_data;
    uint8_t pic2_data;
} io_state;

// Initialize I/O
void io_init(void) {
    memset(&io_state, 0, sizeof(io_state));
    
    // Minimal CMOS defaults
    io_state.cmos_data[0x0E] = 0x00;
    io_state.cmos_data[0x0F] = 0x00;
    io_state.cmos_data[0x10] = 0x00;
    io_state.cmos_data[0x12] = 0x00;
    io_state.cmos_data[0x14] = 0x41; // Keyboard + 1 floppy
    io_state.cmos_data[0x15] = 0x80; // 640K low
    io_state.cmos_data[0x16] = 0x02; // 640K high
    
    // Keyboard ready
    io_state.kbd_status = 0x00;
    io_state.kbd_data = 0xAA;
    
    printf("I/O: Simple implementation initialized\n");
}

// I/O port reading - return safe defaults
uint8_t io_read_byte(emulator_t* emu, uint16_t port) {
    // Video ports
    if (port >= 0x3D0 && port <= 0x3DF) {
        return video_handle_port_read(emu, port);
    }
    
    printf("I/O READ: port %04X -> ", port);
    
    // Return safe values for BIOS
    uint8_t value = 0x00;
    
    switch (port) {
        // PIC
        case 0x20:
        case 0x21:
        case 0xA0:
        case 0xA1:
            value = 0x00;
            break;
            
        // PIT counters
        case 0x40:
        case 0x41:
        case 0x42:
            value = 0xFF; // Timer hasn't expired
            break;
            
        // CMOS
        case 0x70:
            value = io_state.cmos_index;
            break;
        case 0x71:
            if (io_state.cmos_index < 128) {
                value = io_state.cmos_data[io_state.cmos_index];
            }
            break;
            
        // Keyboard
        case 0x64:
            value = io_state.kbd_status;
            break;
        case 0x60:
            value = io_state.kbd_data;
            break;
            
        // PPI Port B
        case 0x61:
            value = 0x10; // Refresh detect toggling
            break;
            
        // DMA
        case 0x81: case 0x82: case 0x83: case 0x87:
        case 0x89: case 0x8A: case 0x8B: case 0x8F:
            value = 0x00;
            break;
            
        // Game port
        case 0x201:
            value = 0xFF; // No joystick
            break;
            
        // Default
        default:
            value = 0xFF; // Safe default
            break;
    }
    
    printf("%02X\n", value);
    return value;
}

// I/O port writing - just log
void io_write_byte(emulator_t* emu, uint16_t port, uint8_t value) {
    // Video ports
    if (port >= 0x3D0 && port <= 0x3DF) {
        video_handle_port_write(emu, port, value);
        return;
    }
    
    printf("I/O WRITE: port %04X = %02X\n", port, value);
    
    // Handle a few critical writes
    switch (port) {
        // CMOS index
        case 0x70:
            io_state.cmos_index = value & 0x7F;
            break;
            
        // CMOS data
        case 0x71:
            if (io_state.cmos_index < 128) {
                io_state.cmos_data[io_state.cmos_index] = value;
            }
            break;
            
        // Keyboard command
        case 0x64:
            if (value == 0xAA) { // Self-test
                io_state.kbd_status |= 0x01; // Output buffer full
                io_state.kbd_data = 0x55; // Self-test passed
            }
            break;
            
        // PIC data ports - store but don't process
        case 0x21:
            io_state.pic1_data = value;
            break;
        case 0xA1:
            io_state.pic2_data = value;
            break;
    }
}

uint16_t io_read_word(emulator_t* emu, uint16_t port) {
    uint8_t low = io_read_byte(emu, port);
    uint8_t high = io_read_byte(emu, port + 1);
    return (high << 8) | low;
}

void io_write_word(emulator_t* emu, uint16_t port, uint16_t value) {
    io_write_byte(emu, port, value & 0xFF);
    io_write_byte(emu, port + 1, (value >> 8) & 0xFF);
}