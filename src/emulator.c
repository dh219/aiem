#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86emu/x86emu.h>
#include "emulator.h"
#include "cpu.h"
#include "memory.h"
#include "video.h"

// Create new emulator instance
emulator_t* emulator_create(void) {
    emulator_t* emu = (emulator_t*)malloc(sizeof(emulator_t));
    if (!emu) {
        return NULL;
    }
    
    memset(emu, 0, sizeof(emulator_t));
    emu->running = 1;
    
    // Initialize memory subsystem first
    memory_init(emu);
    
    return emu;
}

// Destroy emulator instance
void emulator_destroy(emulator_t* emu) {
    if (!emu) return;
    
    // Clean up libx86emu instance
    if (emu->x86_state) {
        x86emu_done((x86emu_t*)emu->x86_state);
        emu->x86_state = NULL;
    }
    
    // Clean up other subsystems
    video_cleanup(emu);
    memory_cleanup(emu);
    
    // Free emulator structure
    free(emu);
}

// Load BIOS into emulator
int emulator_load_bios(emulator_t* emu, const char* filename) {
    return memory_load_bios(emu, filename);
}

// Main emulation loop
void emulator_run(emulator_t* emu) {
    uint32_t last_time = SDL_GetTicks();
    uint32_t frame_count = 0;
    uint32_t total_cycles = 0;
    
    printf("Starting emulation loop...\n");
    printf("Emulating 4.77MHz CPU (approx 79500 cycles per frame at 60Hz)\n");
    
    while (emu->running) {
        // Update video/input (handles SDL events)
        video_update(emu);
        
        // Execute CPU cycles for one frame
        // 4.77MHz / 60Hz = ~79500 cycles per frame
//        int cycles = cpu_execute(emu, 79500);
        int cycles = cpu_single_step(emu);
        total_cycles += cycles;
        
        // Frame rate and timing control
        frame_count++;
        uint32_t current_time = SDL_GetTicks();
        if (current_time - last_time >= 1000) {
            float fps = frame_count;
            float mhz = (float)total_cycles / 1000000.0f;
            printf("FPS: %.1f, CPU: %.2f MHz\n", fps, mhz);
            frame_count = 0;
            total_cycles = 0;
            last_time = current_time;
        }
        
        // Small delay to yield CPU
        SDL_Delay(1);
    }
}

