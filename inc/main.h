#pragma once

#include <xcb/xcb.h>

#include <modules.h>

typedef int (*module_fn)(char* out, size_t len);
struct Module {
    module_fn fn;
    const char* prefix;
    const char* suffix;
    unsigned int interval;
    int sig_offset;
    char cache[64];
};

typedef struct {
    xcb_atom_t utf8_string;
    xcb_atom_t net_wm_name;
} xcb_atoms_t;

void set_status(xcb_connection_t* cnn, const xcb_screen_t* scr, xcb_atoms_t atoms, const char* txt, size_t len);

#define MODULE_ERROR_PLACEHOLDER "ERR"

static struct Module bar[] = {
    {.fn = mod_cpu, .prefix = "^f32^\01CPU: ", .suffix = " ", .interval = 1, .sig_offset = 0},
    {.fn = mod_temp, .prefix = "", .suffix = " | ", .interval = 1, .sig_offset = 0},
    {.fn = mod_mem, .prefix = "Mem: ", .suffix = " |\03 ", .interval = 1, .sig_offset = 0},
    {.fn = mod_vol, .prefix = "Vol: ", .suffix = " \01| ", .interval = 0, .sig_offset = 1},
    {.fn = mod_net, .prefix = "Network: ", .suffix = " | ", .interval = 0, .sig_offset = 2},
    {.fn = mod_bat, .prefix = "Bat: ", .suffix = " | ", .interval = 10, .sig_offset = 0},
    {.fn = mod_time, .prefix = "", .suffix = "^f100^", .interval = 1, .sig_offset = 0},
};