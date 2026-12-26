#pragma once

#include <xcb/xcb.h>

#include <modules.h>

typedef int (*module_fn)(char* out, size_t len);
struct Module {
    module_fn fn;
    unsigned int interval;
    int sig_offset;
    char cache[64];
};

typedef struct {
    xcb_atom_t utf8_string;
    xcb_atom_t net_wm_name;
} xcb_atoms_t;

void set_status(xcb_connection_t* cnn, const xcb_screen_t* scr, xcb_atoms_t atoms, const char* txt, size_t len);

static struct Module bar[] = {
    {.fn = mod_cpu, .interval = 1, .sig_offset = 0, .cache = {0}},
    {.fn = mod_temp, .interval = 1, .sig_offset = 0, .cache = {0}},
    {.fn = mod_mem, .interval = 1, .sig_offset = 0, .cache = {0}},
    {.fn = mod_vol, .interval = 0, .sig_offset = 1, .cache = {0}},
    {.fn = mod_net, .interval = 0, .sig_offset = 2, .cache = {0}},
    {.fn = mod_bat, .interval = 10, .sig_offset = 0, .cache = {0}},
    {.fn = mod_time, .interval = 1, .sig_offset = 0, .cache = {0}},
};

#define SUBSCRIBE_PACTL
#define PACTL_SIG_OFFSET 1

// cpu [temp] | mem | vol | net | bat | time
const char* fmt = "^f32^\01CPU: %s %s | Mem: %s |\03 Vol: %s \01| Network: %s | Bat: %s | %s^f100^";
#define FILL_FMT(buf) snprintf((buf), sizeof(buf), fmt, bar[0].cache, bar[1].cache, bar[2].cache, bar[3].cache, bar[4].cache, bar[5].cache, bar[6].cache)