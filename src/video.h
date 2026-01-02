#ifndef VIDEO_H
#define VIDEO_H

#include <SDL2/SDL.h>
#include "emulator.h"

// CGA registers (using standard PC ports)
#define CGA_CRTC_INDEX       0x3D4
#define CGA_CRTC_DATA        0x3D5
#define CGA_MODE_CONTROL     0x3D8
#define CGA_COLOR_SELECT     0x3D9
#define CGA_STATUS_REG       0x3DA

// CGA modes
#define CGA_MODE_TEXT        0x03  // 80x25 color text mode
#define CGA_MODE_GRAPHICS    0x04  // 320x200 4-color graphics
#define CGA_MODE_GRAPHICS_2  0x05  // 320x200 4-color graphics (alternate palette)
#define CGA_MODE_GRAPHICS_3  0x06  // 640x200 2-color graphics

// Video functions
int video_init(emulator_t* emu);
void video_cleanup(emulator_t* emu);
void video_update(emulator_t* emu);
void video_render_text(emulator_t* emu);
void video_handle_port_write(emulator_t* emu, uint16_t port, uint8_t value);
uint8_t video_handle_port_read(emulator_t* emu, uint16_t port);

#endif // VIDEO_H