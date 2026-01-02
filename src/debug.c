#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86emu/x86emu.h>
#include "emulator.h"
#include "memory.h"
#include "debug.h"

void debug_disasm_instruction(emulator_t* emu, uint32_t address) {
    printf("Instruction at %08X: ", address);
    
    // Read up to 8 bytes
    uint8_t bytes[8];
    for (int i = 0; i < 8; i++) {
        bytes[i] = memory_read_byte(emu, address + i);
    }
    
    // Simple disassembly for common instructions
    uint8_t opcode = bytes[0];
    
    // Check for OUT instructions (common cause of hangs)
    if (opcode == 0xE6) { // OUT AL, imm8
        printf("OUT AL, %02X  (port %02X)\n", bytes[1], bytes[1]);
    } else if (opcode == 0xE7) { // OUT AX, imm8
        printf("OUT AX, %02X  (port %02X)\n", bytes[1], bytes[1]);
    } else if (opcode == 0xEE) { // OUT AL, DX
        printf("OUT AL, DX  (DX=%04X)\n", bytes[1] | (bytes[2] << 8));
    } else if (opcode == 0xEF) { // OUT AX, DX
        printf("OUT AX, DX  (DX=%04X)\n", bytes[1] | (bytes[2] << 8));
    }
    // Check for IN instructions
    else if (opcode == 0xE4) { // IN AL, imm8
        printf("IN AL, %02X  (port %02X)\n", bytes[1], bytes[1]);
    } else if (opcode == 0xE5) { // IN AX, imm8
        printf("IN AX, %02X  (port %02X)\n", bytes[1], bytes[1]);
    } else if (opcode == 0xEC) { // IN AL, DX
        printf("IN AL, DX\n");
    } else if (opcode == 0xED) { // IN AX, DX
        printf("IN AX, DX\n");
    }
    // Check for HLT
    else if (opcode == 0xF4) {
        printf("HLT\n");
    }
    // Check for far jump/call
    else if (opcode == 0xEA) { // JMP far
        uint16_t ip = bytes[1] | (bytes[2] << 8);
        uint16_t cs = bytes[3] | (bytes[4] << 8);
        printf("JMP %04X:%04X\n", cs, ip);
    } else if (opcode == 0x9A) { // CALL far
        uint16_t ip = bytes[1] | (bytes[2] << 8);
        uint16_t cs = bytes[3] | (bytes[4] << 8);
        printf("CALL %04X:%04X\n", cs, ip);
    }
    // Check for short jumps
    else if (opcode == 0xEB) { // JMP short
        printf("JMP short +%02X\n", bytes[1]);
    }
    // Check for MOV instructions
    else if (opcode == 0xB0 || opcode == 0xB8) { // MOV AL/AX, imm
        int is_word = (opcode >= 0xB8);
        uint16_t imm = is_word ? (bytes[1] | (bytes[2] << 8)) : bytes[1];
        printf("MOV %s, %04X\n", is_word ? "AX" : "AL", imm);
    }
    // Default: just show raw bytes
    else {
        printf("Bytes: ");
        for (int i = 0; i < 6 && i < 8; i++) {
            printf("%02X ", bytes[i]);
        }
        printf("\n");
    }
}

void debug_trace_execution(emulator_t* emu, struct x86emu_s* x86) {
    static uint32_t last_csip = 0;
    uint32_t csip = (x86->x86.R_CS << 4) + x86->x86.R_IP;
    
    // Check if we're trying to access past 1MB
    if (csip >= 0x100000) {
        printf("WARNING: CPU trying to execute past 1MB at %08X\n", csip);
        printf("CS:IP = %04X:%04X\n", x86->x86.R_CS, x86->x86.R_IP);
        // Try to recover by jumping back into BIOS
        x86->x86.R_CS = 0xF000;
        x86->x86.R_IP = 0x0000;
        return;
    }
    
    // Only print when address changes significantly
    if (csip != last_csip) {
        // Check if we're near the hang point
        if ((csip & 0xFFFFF) == 0xF0052) {
            printf("\n=== AT HANG POINT F0052 ===\n");
            printf("Registers: AX=%04X BX=%04X CX=%04X DX=%04X\n",
                   x86->x86.R_AX, x86->x86.R_BX, x86->x86.R_CX, x86->x86.R_DX);
            printf("           SI=%04X DI=%04X BP=%04X SP=%04X\n",
                   x86->x86.R_SI, x86->x86.R_DI, x86->x86.R_BP, x86->x86.R_SP);
            debug_disasm_instruction(emu, csip);
            
            // Show previous instructions too
            printf("Previous 3 instructions:\n");
            for (int i = 1; i <= 3; i++) {
                printf("  -%d: ", i*3);
                debug_disasm_instruction(emu, csip - (i * 3));
            }
            
            // Show next instruction
            printf("Next instruction:\n");
            debug_disasm_instruction(emu, csip + 3);
        }
        
        // Trace execution in BIOS area
        if ((csip & 0xFFFFF) >= 0xF0000 && (csip & 0xFFFFF) <= 0xF0100) {
            printf("BIOS: CS:IP = %04X:%04X (%08X)\n", 
                   x86->x86.R_CS, x86->x86.R_IP, csip);
            debug_disasm_instruction(emu, csip);
        }
        
        last_csip = csip;
    }
}