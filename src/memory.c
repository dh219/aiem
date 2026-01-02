#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "memory.h"
#include "emulator.h"

// Initialize memory system
void memory_init(emulator_t* emu) {
    printf("Initializing memory (1MB)...\n");
    
    // Allocate main memory
    emu->memory = (uint8_t*)calloc(MEMORY_SIZE + 16, 1);
    if (!emu->memory) {
        fprintf(stderr, "Failed to allocate memory\n");
        return;
    }
    
    // Set up video RAM pointer
    emu->vram = emu->memory + VIDEO_MEMORY_ADDR;
    
    printf("Memory initialized at %p\n", (void*)emu->memory);
}

// Clean up memory system
void memory_cleanup(emulator_t* emu) {
    if (emu->memory) {
        free(emu->memory);
        emu->memory = NULL;
    }
    
    if (emu->bios_rom) {
        free(emu->bios_rom);
        emu->bios_rom = NULL;
    }
}

// Load BIOS from file
int memory_load_bios(emulator_t* emu, const char* filename) {
    FILE* file;
    struct stat st;
    
    printf("Loading 64KB BIOS from %s\n", filename);
    
    // Open BIOS file
    file = fopen(filename, "rb");
    if (!file) {
        perror("Failed to open BIOS file");
        return 0;
    }
    
    // Get file size
    if (fstat(fileno(file), &st) != 0) {
        perror("Failed to stat BIOS file");
        fclose(file);
        return 0;
    }
    
    printf("BIOS file size: %lu bytes\n", (unsigned long)st.st_size);
    
    // Check for 64KB BIOS
    if (st.st_size > 0x10000) {
        printf("WARNING: BIOS is %lu bytes (> 64KB)\n", (unsigned long)st.st_size);
        printf("For best results, use a 64KB (65536 byte) BIOS\n");
    }
    
    // Allocate buffer for BIOS
    emu->bios_rom = (uint8_t*)malloc(st.st_size);
    if (!emu->bios_rom) {
        fprintf(stderr, "Failed to allocate BIOS buffer\n");
        fclose(file);
        return 0;
    }
    
    // Read BIOS file
    size_t bytes_read = fread(emu->bios_rom, 1, st.st_size, file);
    if (bytes_read != (size_t)st.st_size) {
        fprintf(stderr, "Failed to read BIOS file\n");
        free(emu->bios_rom);
        fclose(file);
        return 0;
    }
    
    emu->bios_size = bytes_read;
    fclose(file);
    
    // Map BIOS into memory
    memory_map_bios(emu);
    
    return 1;
}

// Map 64KB BIOS into memory - SIMPLE VERSION
void memory_map_bios(emulator_t* emu) {
    if (!emu->bios_rom || !emu->memory) return;
    
    printf("\n=== Mapping 64KB BIOS ===\n");
    
    // For 64KB BIOS: Map to F0000-FFFFF
    size_t copy_size = emu->bios_size;
    if (copy_size > 0x10000) {
        copy_size = 0x10000; // Truncate to 64KB if necessary
        printf("Truncating to 64KB\n");
    }
    
    // Map BIOS to F0000-FFFFF (standard location for 64KB BIOS)
    uint32_t bios_start = 0x000F0000;
    memcpy(emu->memory + bios_start, emu->bios_rom, copy_size);
    
    printf("Mapped %lu bytes to %08X-%08lX\n",
           (unsigned long)copy_size, 
           bios_start, 
           bios_start + copy_size - 1);
    
    // Verify the reset vector
    uint32_t reset_addr = 0x000FFFF0;
    printf("\nReset vector at FFFF0 (F000:FFF0):\n");
    printf("  Physical %08X: ", reset_addr);
    for (int i = 0; i < 16; i++) {
        printf("%02X ", memory_read_byte(emu, reset_addr + i));
    }
    printf("\n");
}

// Memory read/write functions (simplified)
uint8_t memory_read_byte(emulator_t* emu, uint32_t address) {
    if (address >= MEMORY_SIZE) {
        // For reads past 1MB, return 0xFF
        return 0xFF;
    }
    return emu->memory[address];
}

uint16_t memory_read_word(emulator_t* emu, uint32_t address) {
    if (address >= MEMORY_SIZE - 1) {
        // Handle reads near boundary
        uint8_t low = memory_read_byte(emu, address);
        uint8_t high = memory_read_byte(emu, address + 1);
        return (high << 8) | low;
    }
    return *(uint16_t*)(emu->memory + address);
}

void memory_write_byte(emulator_t* emu, uint32_t address, uint8_t value) {
    if (address >= MEMORY_SIZE) {
        printf("Memory write out of bounds: %08X = %02X\n", address, value);
        return;
    }
    
    // BIOS ROM area is read-only (F0000-FFFFF)
    if (address >= 0x000F0000 && address < 0x00100000) {
        printf("Attempt to write to BIOS ROM: %08X = %02X\n", address, value);
        return;
    }
    
    emu->memory[address] = value;
}

void memory_write_word(emulator_t* emu, uint32_t address, uint16_t value) {
    if (address >= MEMORY_SIZE - 1) {
        printf("Memory write out of bounds: %08X = %04X\n", address, value);
        return;
    }
    
    // BIOS ROM area is read-only
    if (address >= 0x000F0000 && address < 0x00100000) {
        printf("Attempt to write to BIOS ROM: %08X = %04X\n", address, value);
        return;
    }
    
    *(uint16_t*)(emu->memory + address) = value;
}

// Convert segment:offset to linear address
uint32_t linear_address(uint16_t segment, uint16_t offset) {
    return ((uint32_t)segment << 4) + offset;
}