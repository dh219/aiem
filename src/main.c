#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>
#include "emulator.h"
#include "cpu.h"
#include "memory.h"
#include "video.h"
#include "io.h"

// Global emulator instance for signal handling
static emulator_t* global_emu = NULL;

// Signal handler for clean shutdown
void signal_handler(int sig) {
    if (global_emu) {
        global_emu->running = 0;
        printf("\nReceived signal %d, shutting down...\n", sig);
    }
}

// Dump first 1KB of memory for debugging
void dump_low_memory(emulator_t* emu) {
    printf("\n=== Low Memory Dump (first 256 bytes) ===\n");
    for (int i = 0; i < 256; i += 16) {
        printf("%04X: ", i);
        for (int j = 0; j < 16; j++) {
            printf("%02X ", emu->memory[i + j]);
        }
        printf(" ");
        for (int j = 0; j < 16; j++) {
            uint8_t c = emu->memory[i + j];
            printf("%c", (c >= 32 && c < 127) ? c : '.');
        }
        printf("\n");
    }
    
    // Show interrupt vector table
    printf("\n=== Interrupt Vector Table (first 5 vectors) ===\n");
    for (int i = 0; i < 5; i++) {
        uint32_t addr = i * 4;
        uint16_t ip = *(uint16_t*)(emu->memory + addr);
        uint16_t cs = *(uint16_t*)(emu->memory + addr + 2);
        printf("INT %02X: %04X:%04X\n", i, cs, ip);
    }
}

int main(int argc, char* argv[]) {
    emulator_t* emu;
    
    printf("PC/286 Emulator Starting...\n");
    
    // Register signal handlers
    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);
    
    // Create emulator
    emu = emulator_create();
    if (!emu) {
        fprintf(stderr, "Failed to create emulator\n");
        return 1;
    }
    
    global_emu = emu;
    
    // Load BIOS
    const char* bios_filename = "bios.bin";
    if (argc > 1) {
        bios_filename = argv[1];
    }
    
    if (!emulator_load_bios(emu, bios_filename)) {
        fprintf(stderr, "Failed to load BIOS from %s\n", bios_filename);
        emulator_destroy(emu);
        return 1;
    }
    
    printf("BIOS loaded successfully (%zu bytes)\n", emu->bios_size);
    printf("Initializing subsystems...\n");
    
    // Initialize I/O system first
    io_init();
    
    // Initialize video
    if (!video_init(emu)) {
        fprintf(stderr, "Failed to initialize video\n");
        emulator_destroy(emu);
        return 1;
    }
    
    // Initialize CPU
    cpu_init(emu);
    
    printf("\n=== Starting BIOS Execution ===\n");
    printf("Critical ports implemented:\n");
    printf("  - 8259 PIC (20-21, A0-A1)\n");
    printf("  - 8253/8254 PIT (40-43)\n");
    printf("  - 8042 Keyboard controller (60,64)\n");
    printf("  - CMOS/RTC (70-71)\n");
    printf("  - PPI Port B (61)\n");
    printf("  - DMA Page registers (81-8F)\n");
    printf("\nPress ESC in window or Ctrl+C to exit\n");
    
    // Wait a moment for user to read
    sleep(1);
    
    // Main emulation loop
    emulator_run(emu);
    
    // Cleanup
    printf("\nShutting down emulator...\n");
    emulator_destroy(emu);
    global_emu = NULL;
    
    printf("Emulator terminated.\n");
    return 0;
}