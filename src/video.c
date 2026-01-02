#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "video.h"
#include "emulator.h"

// CGA color palette (16 colors in RGB332 format)
static uint32_t cga_palette[16] = {
    0x000000,  // Black
    0x0000AA,  // Blue
    0x00AA00,  // Green
    0x00AAAA,  // Cyan
    0xAA0000,  // Red
    0xAA00AA,  // Magenta
    0xAA5500,  // Brown
    0xAAAAAA,  // Light Gray
    0x555555,  // Dark Gray
    0x5555FF,  // Light Blue
    0x55FF55,  // Light Green
    0x55FFFF,  // Light Cyan
    0xFF5555,  // Light Red
    0xFF55FF,  // Light Magenta
    0xFFFF55,  // Yellow
    0xFFFFFF   // White
};

typedef struct {
    int mode;                // Current video mode
    int cursor_x, cursor_y;  // Cursor position
    int cursor_enabled;      // Cursor visibility
    int cursor_start;        // Cursor start scanline
    int cursor_end;          // Cursor end scanline
    int blink_state;         // For cursor/attribute blinking
    uint32_t blink_timer;    // Blink timing
} video_state_t;

static video_state_t video_state;

// Initialize video system
int video_init(emulator_t* emu) {
    printf("Initializing video (CGA emulation)...\n");
    
    // Initialize SDL
    if (SDL_Init(SDL_INIT_VIDEO) < 0) {
        fprintf(stderr, "SDL initialization failed: %s\n", SDL_GetError());
        return 0;
    }
    
    // Create window
    emu->window = SDL_CreateWindow(
        "PC/286 Emulator - CGA Mode",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        SCREEN_WIDTH,
        SCREEN_HEIGHT,
        SDL_WINDOW_SHOWN
    );
    
    if (!emu->window) {
        fprintf(stderr, "Window creation failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 0;
    }
    
    // Create renderer
    emu->renderer = SDL_CreateRenderer(emu->window, -1, 
        SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    
    if (!emu->renderer) {
        fprintf(stderr, "Renderer creation failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(emu->window);
        SDL_Quit();
        return 0;
    }
    
    // Create texture for video output
    emu->texture = SDL_CreateTexture(
        emu->renderer,
        SDL_PIXELFORMAT_ARGB8888,
        SDL_TEXTUREACCESS_STREAMING,
        TEXT_COLS * CHAR_WIDTH,
        TEXT_ROWS * CHAR_HEIGHT
    );
    
    if (!emu->texture) {
        fprintf(stderr, "Texture creation failed: %s\n", SDL_GetError());
        SDL_DestroyRenderer(emu->renderer);
        SDL_DestroyWindow(emu->window);
        SDL_Quit();
        return 0;
    }
    
    // Initialize video state
    memset(&video_state, 0, sizeof(video_state_t));
    video_state.mode = CGA_MODE_TEXT;
    video_state.cursor_x = 0;
    video_state.cursor_y = 0;
    video_state.cursor_enabled = 1;
    video_state.cursor_start = 0;
    video_state.cursor_end = 13;
    video_state.blink_state = 0;
    video_state.blink_timer = SDL_GetTicks();
    
    printf("Video initialized: %dx%d CGA text mode\n", TEXT_COLS, TEXT_ROWS);
    return 1;
}

// Clean up video system
void video_cleanup(emulator_t* emu) {
    if (emu->texture) {
        SDL_DestroyTexture(emu->texture);
        emu->texture = NULL;
    }
    
    if (emu->renderer) {
        SDL_DestroyRenderer(emu->renderer);
        emu->renderer = NULL;
    }
    
    if (emu->window) {
        SDL_DestroyWindow(emu->window);
        emu->window = NULL;
    }
    
    SDL_Quit();
    printf("Video system cleaned up\n");
}

// Update video display
void video_update(emulator_t* emu) {
    SDL_Event event;
    
    // Handle SDL events
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            emu->running = 0;
        } else if (event.type == SDL_KEYDOWN) {
            // Handle keyboard input
            switch (event.key.keysym.sym) {
                case SDLK_ESCAPE:
                    emu->running = 0;
                    break;
                case SDLK_F1:
                    printf("F1 pressed - debug info\n");
                    break;
            }
        }
    }
    
    // Update blinking cursor
    uint32_t current_time = SDL_GetTicks();
    if (current_time - video_state.blink_timer > 500) { // Blink every 500ms
        video_state.blink_state = !video_state.blink_state;
        video_state.blink_timer = current_time;
    }
    
    // Render current video mode
    if (video_state.mode == CGA_MODE_TEXT) {
        video_render_text(emu);
    }
    
    // Present to screen
    SDL_RenderClear(emu->renderer);
    SDL_RenderCopy(emu->renderer, emu->texture, NULL, NULL);
    SDL_RenderPresent(emu->renderer);
}

// Render CGA text mode
void video_render_text(emulator_t* emu) {
    uint32_t* pixels;
    int pitch;
    uint8_t* vram = emu->vram;
    
    // Lock texture for writing
    if (SDL_LockTexture(emu->texture, NULL, (void**)&pixels, &pitch) != 0) {
        fprintf(stderr, "Failed to lock texture: %s\n", SDL_GetError());
        return;
    }
    
    // Clear to black
    memset(pixels, 0, pitch * TEXT_ROWS * CHAR_HEIGHT);
    
    // Render each character
    for (int row = 0; row < TEXT_ROWS; row++) {
        for (int col = 0; col < TEXT_COLS; col++) {
            int vram_offset = (row * TEXT_COLS + col) * 2;
            uint8_t character = vram[vram_offset];
            uint8_t attribute = vram[vram_offset + 1];
            
            // Decode attribute byte
            uint8_t fg_color = attribute & 0x0F;
            uint8_t bg_color = (attribute >> 4) & 0x07;
            uint8_t blink = (attribute >> 7) & 0x01;
            
            // Handle blinking
            if (blink && video_state.blink_state) {
                // Swap foreground and background during blink off phase
                uint8_t temp = fg_color;
                fg_color = bg_color;
                bg_color = temp & 0x07;
            }
            
            // Get colors from palette
            uint32_t fg_rgb = cga_palette[fg_color];
            uint32_t bg_rgb = cga_palette[bg_color];
            
            // Character position
            int char_x = col * CHAR_WIDTH;
            int char_y = row * CHAR_HEIGHT;
            
            // Draw background
            for (int y = 0; y < CHAR_HEIGHT; y++) {
                for (int x = 0; x < CHAR_WIDTH; x++) {
                    pixels[(char_y + y) * (pitch / 4) + (char_x + x)] = bg_rgb;
                }
            }
            
            // Simple character rendering (ASCII 32-126)
            if (character >= 32 && character < 127) {
                // Draw a simple block for visible characters
                for (int y = 2; y < CHAR_HEIGHT - 2; y++) {
                    for (int x = 2; x < CHAR_WIDTH - 2; x++) {
                        pixels[(char_y + y) * (pitch / 4) + (char_x + x)] = fg_rgb;
                    }
                }
            }
            
            // Draw cursor if enabled and at this position
            if (video_state.cursor_enabled && 
                col == video_state.cursor_x && 
                row == video_state.cursor_y) {
                for (int y = video_state.cursor_start; y <= video_state.cursor_end; y++) {
                    for (int x = 0; x < CHAR_WIDTH; x++) {
                        pixels[(char_y + y) * (pitch / 4) + (char_x + x)] = fg_rgb;
                    }
                }
            }
        }
    }
    
    // Unlock texture
    SDL_UnlockTexture(emu->texture);
}

// Handle video port writes
void video_handle_port_write(emulator_t* emu, uint16_t port, uint8_t value) {
    (void)emu; // suppress unused warning
    // For debugging
    static int port_write_count = 0;
    port_write_count++;
    if ((port_write_count % 10) == 0) {
        printf("Video port write #%d: %04X = %02X\n", port_write_count, port, value);
    }
    
    // Handle specific ports
    switch (port) {
        case CGA_CRTC_INDEX:
            // Store index for data port (handled by separate case)
            break;
        case CGA_CRTC_DATA:
            // Handle CRTC register write
            break;
        case CGA_MODE_CONTROL:
            video_state.mode = value & 0x07;
            printf("Video mode set to: %02X\n", video_state.mode);
            break;
        case CGA_COLOR_SELECT:
            // Handle color select
            break;
        // Remove duplicate 0x3D4 and 0x3D5 cases since they're already handled
        // by CGA_CRTC_INDEX and CGA_CRTC_DATA above
    }
}

// Handle video port reads
uint8_t video_handle_port_read(emulator_t* emu, uint16_t port) {
    (void)emu; // suppress unused warning
    // For debugging
    static int port_read_count = 0;
    port_read_count++;
    if ((port_read_count % 10) == 0) {
        printf("Video port read #%d: %04X\n", port_read_count, port);
    }
    
    switch (port) {
        case CGA_STATUS_REG:
            // Return status register value
            // Bit 0: Display enable (1 = in vertical or horizontal retrace)
            // Bit 3: Vertical sync (1 = in vertical retrace)
            // Simulate retrace for compatibility
            static int retrace_state = 0;
            retrace_state = !retrace_state;
            return 0x09 | (retrace_state ? 0x01 : 0x00);
        default:
            return 0x00;
    }
}