#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86emu/x86emu.h>
#include "cpu.h"
#include "memory.h"
#include "video.h"
#include "io.h"
#include "debug.h"

// Debug flags
#define DEBUG_BIOS_INIT 1
#define DEBUG_INTERRUPTS 1
#define DEBUG_PORT_ACCESS 0
#define DEBUG_MEMORY_ACCESS 1  // Changed to 1 for debugging
#define DEBUG_EXECUTION 1

// Initialize CPU with libx86emu
void cpu_init(emulator_t* emu) {
    printf("Initializing CPU with libx86emu...\n");
    
    // Create libx86emu instance with default permissions
    // Note: X86EMU_PERM_RWX = (X86EMU_PERM_R | X86EMU_PERM_W | X86EMU_PERM_X)
    //       X86EMU_PERM_RW = (X86EMU_PERM_R | X86EMU_PERM_W)
    emu->x86_state = x86emu_new(X86EMU_PERM_RWX, X86EMU_PERM_RW);
    if (!emu->x86_state) {
        fprintf(stderr, "Failed to create libx86emu instance\n");
        return;
    }
    
    x86emu_t* x86 = (x86emu_t*)emu->x86_state;
    
    // Set up memory and interrupt handlers
    x86emu_set_memio_handler(x86, cpu_memio_handler);
    x86emu_set_intr_handler(x86, cpu_intr_handler);
    
    // Set user data pointer
    x86->_private = emu;
    
    // Enable minimal tracing
    x86->log.trace = 0;  // No tracing initially
    
    // Reset CPU to initial state
    cpu_reset(emu);

    // In cpu_init() or cpu_reset()
    x86->log.trace = X86EMU_TRACE_CODE | X86EMU_TRACE_REGS;
    x86emu_set_log(x86, 4096, NULL);  // Enable logging buffer

}

// Reset CPU to initial state
void cpu_reset(emulator_t* emu) {
    x86emu_t* x86 = (x86emu_t*)emu->x86_state;
    
    if (!x86) return;
    
    printf("Resetting CPU...\n");
    
    // Reset libx86emu
    x86emu_reset(x86);
    
    // Ensure we're in real mode (clear protected mode bit)
    x86->x86.R_CR0 = 0x00000000;
    
    // 286 reset vector is F000:FFF0 (physical 0xFFFF0)
    x86->x86.R_CS = 0xF000;
    x86->x86.R_IP = 0xFFF0;
    
    // Set other segment registers
    x86->x86.R_DS = 0x0000;
    x86->x86.R_ES = 0x0000;
    x86->x86.R_SS = 0x0000;
    
    // Clear general purpose registers
    x86->x86.R_AX = 0x0000;
    x86->x86.R_BX = 0x0000;
    x86->x86.R_CX = 0x0000;
    x86->x86.R_DX = 0x0000;
    x86->x86.R_SI = 0x0000;
    x86->x86.R_DI = 0x0000;
    x86->x86.R_BP = 0x0000;
    x86->x86.R_SP = 0x0400;  // Initial stack pointer
    
    // Set flags (IF=0, others cleared except bit 1 which is always 1 on 286+)
    x86->x86.R_FLG = 0x0002;
    
    // Set mode for 286 (16-bit real mode)
    x86->x86.mode = _MODE_SEG_DS_SS;
    
    // Initialize real-mode segment descriptors manually
    // In real mode: base = segment * 16, limit = 0xFFFF
    x86->x86.R_CS_BASE = 0xF0000;     // CS * 16
    x86->x86.R_CS_LIMIT = 0xFFFF;
    x86->x86.R_CS_ACC = 0x9B;        // Present, code, readable
    
    x86->x86.R_DS_BASE = 0x00000;     // DS * 16
    x86->x86.R_DS_LIMIT = 0xFFFF;
    x86->x86.R_DS_ACC = 0x93;        // Present, data, writable
    
    x86->x86.R_ES_BASE = 0x00000;     // ES * 16
    x86->x86.R_ES_LIMIT = 0xFFFF;
    x86->x86.R_ES_ACC = 0x93;        // Present, data, writable
    
    x86->x86.R_SS_BASE = 0x00000;     // SS * 16
    x86->x86.R_SS_LIMIT = 0xFFFF;
    x86->x86.R_SS_ACC = 0x93;        // Present, data, writable
    
    // Initialize GDT and IDT for real mode (not strictly needed but good practice)
    x86->x86.R_GDT_BASE = 0x00000000;
    x86->x86.R_GDT_LIMIT = 0x0000;
    x86->x86.R_IDT_BASE = 0x00000000;
    x86->x86.R_IDT_LIMIT = 0x03FF;    // Real mode IDT limit
    
    uint32_t phys_addr = (x86->x86.R_CS << 4) + x86->x86.R_IP;
    printf("CPU reset: CS:IP = %04X:%04X (phys %08X)\n", 
           x86->x86.R_CS, x86->x86.R_IP, phys_addr);
    
    // Verify we can read the reset vector
    printf("First instruction bytes at reset vector: ");
    for (int i = 0; i < 8; i++) {
        printf("%02X ", memory_read_byte(emu, phys_addr + i));
    }
    printf("\n");
    
    // Debug: show segment state
    printf("CS: base=%08X, limit=%04X, acc=%03X\n", 
           x86->x86.R_CS_BASE, x86->x86.R_CS_LIMIT, x86->x86.R_CS_ACC);
    printf("Mode: %08X, CR0: %08X\n", x86->x86.mode, x86->x86.R_CR0);
}

// Execute CPU instructions
int cpu_execute(emulator_t* emu, unsigned cycles) {
    x86emu_t* x86 = (x86emu_t*)emu->x86_state;
    
    if (!x86 || !emu->running) return 0;
    
    static int instruction_count = 0;
    
    // Execute instructions
    unsigned executed = 0;
    for (unsigned i = 0; i < cycles; i++) {
        // Execute one instruction at a time for better control
        x86->max_instr = 1;
        unsigned flags = X86EMU_RUN_MAX_INSTR;
        unsigned result = x86emu_run(x86, flags);
        
        if (result == 0) {
            // No instruction executed - might be halted
            if (DEBUG_EXECUTION) {
                printf("[CPU] No instruction executed at CS:IP=%04X:%04X\n",
                       x86->x86.R_CS, x86->x86.R_IP);
                printf("      Mode: %08X, Halted: %s\n", 
                       x86->x86.mode, (x86->x86.mode & _MODE_HALTED) ? "YES" : "NO");
            }
            break;
        }
        
        executed += result;
        
        // Break early if we've executed enough
        if (executed >= cycles) {
            break;
        }
    }
    
    // Debug output
    if (DEBUG_EXECUTION && (instruction_count % 100 == 0)) {
        printf("[CPU] instructions %d executed %d, CS:IP=%04X:%04X, AX=%04X\n",
               instruction_count, executed, x86->x86.R_CS, x86->x86.R_IP, x86->x86.R_AX);
    }
    
    instruction_count++;
    
    return executed;
}

// Memory I/O handler for libx86emu
unsigned cpu_memio_handler(x86emu_t* x86, u32 addr, u32* val, unsigned type) {
    emulator_t* emu = (emulator_t*)x86->_private;
    
    // Extract operation type
    unsigned op = type & 0xFF;
    unsigned dir = type & 0xFF00;
    
    if (DEBUG_MEMORY_ACCESS) {
        const char* dir_str = "UNKNOWN";
        const char* op_str = "";
        
        switch (dir) {
            case X86EMU_MEMIO_R: dir_str = "MEM READ"; break;
            case X86EMU_MEMIO_W: dir_str = "MEM WRITE"; break;
            case X86EMU_MEMIO_X: dir_str = "CODE FETCH"; break;
            case X86EMU_MEMIO_I: dir_str = "IO READ"; break;
            case X86EMU_MEMIO_O: dir_str = "IO WRITE"; break;
        }
        
        switch (op) {
            case X86EMU_MEMIO_8: op_str = "8-bit"; break;
            case X86EMU_MEMIO_16: op_str = "16-bit"; break;
            case X86EMU_MEMIO_32: op_str = "32-bit"; break;
        }
        
        printf("[MEMIO] %s %s: addr=%08X", dir_str, op_str, addr);
    }
    
    switch (dir) {
        case X86EMU_MEMIO_R:  // Read operation
            switch (op) {
                case X86EMU_MEMIO_8:
                    *val = memory_read_byte(emu, addr);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %02X\n", *val & 0xFF);
                    return 0;
                case X86EMU_MEMIO_16:
                    *val = memory_read_word(emu, addr);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %04X\n", *val & 0xFFFF);
                    return 0;
                case X86EMU_MEMIO_32:
                    *val = memory_read_word(emu, addr) | 
                           (memory_read_word(emu, addr + 2) << 16);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %08X\n", *val);
                    return 0;
            }
            break;
            
        case X86EMU_MEMIO_W:  // Write operation
            switch (op) {
                case X86EMU_MEMIO_8:
                    memory_write_byte(emu, addr, *val & 0xFF);
                    if (DEBUG_MEMORY_ACCESS) printf(" = %02X\n", *val & 0xFF);
                    return 0;
                case X86EMU_MEMIO_16:
                    memory_write_word(emu, addr, *val & 0xFFFF);
                    if (DEBUG_MEMORY_ACCESS) printf(" = %04X\n", *val & 0xFFFF);
                    return 0;
                case X86EMU_MEMIO_32:
                    memory_write_word(emu, addr, *val & 0xFFFF);
                    memory_write_word(emu, addr + 2, (*val >> 16) & 0xFFFF);
                    if (DEBUG_MEMORY_ACCESS) printf(" = %08X\n", *val);
                    return 0;
            }
            break;
            
        case X86EMU_MEMIO_X:  // Execute (code fetch)
            // Note: 286 can fetch from odd addresses, but we'll log it
            if (DEBUG_MEMORY_ACCESS) {
                printf(" (CS:IP=%04X:%04X)", x86->x86.R_CS, x86->x86.R_IP);
            }
            
            switch (op) {
                case X86EMU_MEMIO_8:
                    *val = memory_read_byte(emu, addr);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %02X\n", *val & 0xFF);
                    return 0;
                case X86EMU_MEMIO_16:
                    *val = memory_read_word(emu, addr);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %04X\n", *val & 0xFFFF);
                    return 0;
                case X86EMU_MEMIO_32:
                    *val = memory_read_word(emu, addr) | 
                           (memory_read_word(emu, addr + 2) << 16);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %08X\n", *val);
                    return 0;
            }
            break;
            
        case X86EMU_MEMIO_I:  // I/O port read
            switch (op) {
                case X86EMU_MEMIO_8:
                    *val = io_read_byte(emu, addr);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %02X\n", *val & 0xFF);
                    return 0;
                case X86EMU_MEMIO_16:
                    *val = io_read_word(emu, addr);
                    if (DEBUG_MEMORY_ACCESS) printf(" -> %04X\n", *val & 0xFFFF);
                    return 0;
            }
            break;
            
        case X86EMU_MEMIO_O:  // I/O port write
            switch (op) {
                case X86EMU_MEMIO_8:
                    io_write_byte(emu, addr, *val);
                    if (DEBUG_MEMORY_ACCESS) printf(" = %02X\n", *val & 0xFF);
                    return 0;
                case X86EMU_MEMIO_16:
                    io_write_word(emu, addr, *val);
                    if (DEBUG_MEMORY_ACCESS) printf(" = %04X\n", *val & 0xFFFF);
                    return 0;
            }
            break;
    }
    
    // Unknown operation type
    if (DEBUG_MEMORY_ACCESS) {
        printf("ERROR: Unknown memio op: type=%04X, addr=%08X\n", type, addr);
    }
    return 1;
}

// Interrupt handler for libx86emu
int cpu_intr_handler(x86emu_t* x86, u8 num, unsigned type) {
    //emulator_t* emu = (emulator_t*)x86->_private;

    if (DEBUG_INTERRUPTS) {
        printf("[INT] %02X type=%d (CS:IP=%04X:%04X, AX=%04X)\n", 
               num, type, x86->x86.R_CS, x86->x86.R_IP, x86->x86.R_AX);
    }
    
    // Handle specific interrupts
    switch (num) {
        case 0x10:  // Video BIOS services
            if (DEBUG_INTERRUPTS) {
                u8 ah = (x86->x86.R_AX >> 8) & 0xFF;
                printf("    INT 10h AH=%02X\n", ah);
            }
            
            switch (x86->x86.R_AH) {
                case 0x00:  // Set video mode
                    //video_set_mode(emu, x86->x86.R_AL & 0xFF);
                    x86->x86.R_AX = 0x0000;
                    return 1;
                case 0x0E:  // Teletype output
                    //video_putchar(emu, x86->x86.R_AL & 0xFF);
                    return 1;
                default:
                    // For other INT 10h functions, return success for now
                    x86->x86.R_AX = 0x0000;
                    return 1;
            }
            
        case 0x13:  // Disk BIOS services
            if (DEBUG_INTERRUPTS) {
                printf("    INT 13h disk service\n");
            }
            // Return success
            x86->x86.R_FLG &= ~FB_CF;
            x86->x86.R_AH = 0x00;
            return 1;
            
        case 0x16:  // Keyboard BIOS services
            if (DEBUG_INTERRUPTS) {
                printf("    INT 16h keyboard service\n");
            }
            // For now, return no key available
            x86->x86.R_FLG |= FB_ZF;
            x86->x86.R_AH = 0x00;
            return 1;
            
        case 0x19:  // Bootstrap loader
            if (DEBUG_INTERRUPTS) {
                printf("    INT 19h bootstrap\n");
            }
            // Jump to boot sector
            x86->x86.R_CS = 0x07C0;
            x86->x86.R_IP = 0x0000;
            return 1;
            
        case 0x1A:  // Time of day services
            if (DEBUG_INTERRUPTS) {
                printf("    INT 1Ah time service\n");
            }
            // Return dummy time
            x86->x86.R_CX = 0x0000;
            x86->x86.R_DX = 0x0000;
            x86->x86.R_AL = 0x00;
            return 1;
    }
    
    // Let libx86emu handle other interrupts via IVT
    if (DEBUG_INTERRUPTS) {
        printf("    Passing to default handler\n");
    }
    return 0;
}

// Helper functions for direct memory access
u8 cpu_read_byte(emulator_t* emu, u32 address) {
    return memory_read_byte(emu, address);
}

u16 cpu_read_word(emulator_t* emu, u32 address) {
    return memory_read_word(emu, address);
}

void cpu_write_byte(emulator_t* emu, u32 address, u8 value) {
    memory_write_byte(emu, address, value);
}

void cpu_write_word(emulator_t* emu, u32 address, u16 value) {
    memory_write_word(emu, address, value);
}

// Single-step execution for debugging
int cpu_single_step(emulator_t* emu) {
    x86emu_t* x86 = (x86emu_t*)emu->x86_state;
    
    if (!x86) return 0;
    
    u32 before_csip = (x86->x86.R_CS << 4) + x86->x86.R_IP;
    
    printf("\n[STEP] Before: CS:IP=%04X:%04X (%08X)\n",
           x86->x86.R_CS, x86->x86.R_IP, before_csip);
    printf("       AX=%04X BX=%04X CX=%04X DX=%04X\n",
           x86->x86.R_AX, x86->x86.R_BX, x86->x86.R_CX, x86->x86.R_DX);
    printf("       SI=%04X DI=%04X BP=%04X SP=%04X\n",
           x86->x86.R_SI, x86->x86.R_DI, x86->x86.R_BP, x86->x86.R_SP);
    printf("       DS=%04X ES=%04X SS=%04X FLAGS=%04X\n",
           x86->x86.R_DS, x86->x86.R_ES, x86->x86.R_SS, x86->x86.R_FLG);
    
    // Show next instruction bytes
    printf("       Next 16 bytes: ");
    for (int i = 0; i < 16; i++) {
        printf("%02X ", memory_read_byte(emu, before_csip + i));
    }
    printf("\n");
    
    // Check segment state
    printf("       CS segment: base=%08X, limit=%04X, acc=%03X\n",
           x86->x86.R_CS_BASE, x86->x86.R_CS_LIMIT, x86->x86.R_CS_ACC);
    printf("       Mode: %08X, CR0: %08X\n", x86->x86.mode, x86->x86.R_CR0);
    
    // Show instruction buffer before execution
    printf("       instr_len before: %u\n", x86->x86.instr_len);
    if (x86->x86.instr_len > 0) {
        printf("       instr_buf before: ");
        for (unsigned i = 0; i < x86->x86.instr_len && i < 8; i++) {
            printf("%02X ", x86->x86.instr_buf[i]);
        }
        printf("\n");
    }
    
    printf("       Calling x86emu_run...\n");
    
    // Execute single instruction
    x86->max_instr = 1;
    unsigned executed = x86emu_run(x86, X86EMU_RUN_MAX_INSTR);
    
    u32 after_csip = (x86->x86.R_CS << 4) + x86->x86.R_IP;
    
    printf("[STEP] After:  executed=%u, CS:IP=%04X:%04X (%08X)\n",
           executed, x86->x86.R_CS, x86->x86.R_IP, after_csip);
    
    // Show instruction buffer after execution
    printf("       instr_len after: %u\n", x86->x86.instr_len);
    if (x86->x86.instr_len > 0) {
        printf("       instr_buf after: ");
        for (unsigned i = 0; i < x86->x86.instr_len && i < 8; i++) {
            printf("%02X ", x86->x86.instr_buf[i]);
        }
        printf("\n");
    }
    
    // Check if disassembly is available
    if (x86->x86.disasm_buf[0]) {
        printf("       Disassembly: %s\n", x86->x86.disasm_buf);
    }
    
    // Check what changed
    if (after_csip != before_csip) {
        printf("       IP changed by %d bytes\n", (int)(after_csip - before_csip));
    }
    
    // Check for error conditions
    if (executed == 0) {
        printf("       WARNING: No instruction executed!\n");
        printf("         Halted: %s\n", (x86->x86.mode & _MODE_HALTED) ? "YES" : "NO");
        printf("         Interrupt flag: %s\n", (x86->x86.R_FLG & FB_IF) ? "ON" : "OFF");
        
        // Try to inject an interrupt to wake up CPU if halted
        if (x86->x86.mode & _MODE_HALTED) {
            printf("         Attempting to inject NMI...\n");
            x86emu_intr_raise(x86, 0x02, INTR_TYPE_FAULT, 0);
        }
    }
    

    // After x86emu_run() in cpu_single_step()
    if (x86->log.buf && x86->log.ptr > x86->log.buf) {
        printf("       libx86emu log: %.*s\n", 
            (int)(x86->log.ptr - x86->log.buf), x86->log.buf);
        x86->log.ptr = x86->log.buf;  // Clear buffer
    }    
    fgetc(stdin);  // Wait for user input

    return executed;
}

// Debug function to dump CPU state
void cpu_dump_state(emulator_t* emu) {
    x86emu_t* x86 = (x86emu_t*)emu->x86_state;
    
    if (!x86) {
        printf("No CPU state\n");
        return;
    }
    
    printf("\n=== CPU STATE DUMP ===\n");
    printf("CS:IP = %04X:%04X\n", x86->x86.R_CS, x86->x86.R_IP);
    printf("AX=%04X BX=%04X CX=%04X DX=%04X\n",
           x86->x86.R_AX, x86->x86.R_BX, x86->x86.R_CX, x86->x86.R_DX);
    printf("SI=%04X DI=%04X BP=%04X SP=%04X\n",
           x86->x86.R_SI, x86->x86.R_DI, x86->x86.R_BP, x86->x86.R_SP);
    printf("DS=%04X ES=%04X SS=%04X\n",
           x86->x86.R_DS, x86->x86.R_ES, x86->x86.R_SS);
    printf("FLAGS=%04X\n", x86->x86.R_FLG);
    printf("MODE=%08X\n", x86->x86.mode);
    
    // Segment information
    printf("\nSegment registers:\n");
    printf("CS: sel=%04X, base=%08X, limit=%08X, acc=%04X\n",
           x86->x86.R_CS, x86->x86.R_CS_BASE, x86->x86.R_CS_LIMIT, x86->x86.R_CS_ACC);
    printf("DS: sel=%04X, base=%08X, limit=%08X, acc=%04X\n",
           x86->x86.R_DS, x86->x86.R_DS_BASE, x86->x86.R_DS_LIMIT, x86->x86.R_DS_ACC);
    printf("ES: sel=%04X, base=%08X, limit=%08X, acc=%04X\n",
           x86->x86.R_ES, x86->x86.R_ES_BASE, x86->x86.R_ES_LIMIT, x86->x86.R_ES_ACC);
    printf("SS: sel=%04X, base=%08X, limit=%08X, acc=%04X\n",
           x86->x86.R_SS, x86->x86.R_SS_BASE, x86->x86.R_SS_LIMIT, x86->x86.R_SS_ACC);
    
    printf("\nSystem registers:\n");
    printf("CR0=%08X\n", x86->x86.R_CR0);
    printf("GDT: base=%08X, limit=%08X\n", x86->x86.R_GDT_BASE, x86->x86.R_GDT_LIMIT);
    printf("IDT: base=%08X, limit=%08X\n", x86->x86.R_IDT_BASE, x86->x86.R_IDT_LIMIT);
    
    // Show current instruction
    u32 csip = (x86->x86.R_CS << 4) + x86->x86.R_IP;
    printf("\nCurrent instruction at %08X: ", csip);
    for (int i = 0; i < 16; i++) {
        printf("%02X ", memory_read_byte(emu, csip + i));
    }
    printf("\n");
    
    // Show instruction buffer if available
    if (x86->x86.instr_len > 0) {
        printf("Instruction buffer (%u bytes): ", x86->x86.instr_len);
        for (unsigned i = 0; i < x86->x86.instr_len && i < 16; i++) {
            printf("%02X ", x86->x86.instr_buf[i]);
        }
        printf("\n");
    }
    
    if (x86->x86.disasm_buf[0]) {
        printf("Disassembly: %s\n", x86->x86.disasm_buf);
    }
    
    printf("=== END DUMP ===\n\n");
}