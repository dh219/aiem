#ifndef EMULATOR_H
#define EMULATOR_H

#include <stdint.h>
#include <SDL2/SDL.h>

// Memory constants for 64KB BIOS
#define MEMORY_SIZE         (1024 * 1024)      // 1MB for 286 real mode
#define BIOS_START_ADDR     0x000F0000         // 64KB BIOS at F0000-FFFFF
#define BIOS_SIZE           0x00010000         // 64KB BIOS
#define VIDEO_MEMORY_ADDR   0x000B8000         // CGA text buffer
#define VIDEO_MEMORY_SIZE   0x00008000         // 32KB video memory

// Video constants
#define SCREEN_WIDTH        640
#define SCREEN_HEIGHT       400
#define CHAR_WIDTH          8
#define CHAR_HEIGHT         16
#define TEXT_COLS           80
#define TEXT_ROWS           25

// Forward declaration
struct x86emu_s;

// Emulator structure
typedef struct {
    uint8_t* memory;           // Main system memory
    int running;               // Emulator running flag
    
    // Video state
    SDL_Window* window;
    SDL_Renderer* renderer;
    SDL_Texture* texture;
    uint8_t* vram;             // Video RAM pointer into memory
    
    // CPU state (libx86emu instance)
    struct x86emu_s* x86_state;
    
    // BIOS
    uint8_t* bios_rom;
    size_t bios_size;
} emulator_t;

// Function prototypes
emulator_t* emulator_create(void);
void emulator_destroy(emulator_t* emu);
int emulator_load_bios(emulator_t* emu, const char* filename);
void emulator_run(emulator_t* emu);
void emulator_step(emulator_t* emu);

#endif // EMULATOR_H