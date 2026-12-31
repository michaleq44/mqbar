#pragma once
#include <poll.h>
#include <stddef.h>

typedef int (*module_fn)(char* out, size_t len);

void bar_watch_fd(int fd, short events, module_fn target_fn, void (*drain_fn)(void *ctx), void *ctx);
void alsa_vol_close(void);