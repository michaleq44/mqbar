#define _GNU_SOURCE
#include <xcb/xcb.h>
#include <string.h>
#include <stdio.h>
#include <stddef.h>
#include <stdlib.h>
#include <stdbool.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <time.h>
#include <poll.h>
#include <unistd.h>

#include <main.h>
#ifdef WITH_ALSA
#include <vol.h>
#endif

typedef struct {
    module_fn target_fn;
    void (*drain_fn)(void* ctx);
    void *ctx;
} FdWatch;

static struct pollfd pfds[16];
static FdWatch watches[16];
static nfds_t nfds = 1;

void bar_watch_fd(int fd, short events, module_fn target_fn, void (*drain_fn)(void *ctx), void *ctx) {
    if (nfds >= 16) return;
    pfds[nfds].fd = fd;
    pfds[nfds].events = events;
    watches[nfds].target_fn = target_fn;
    watches[nfds].drain_fn = drain_fn;
    watches[nfds].ctx = ctx;
    nfds++;
}

static xcb_atoms_t init_atoms(xcb_connection_t* cnn) {
    xcb_atoms_t atoms = {XCB_ATOM_NONE, XCB_ATOM_NONE};

    const xcb_intern_atom_cookie_t utf8_c =
        xcb_intern_atom(cnn, 0, strlen("UTF8_STRING"), "UTF8_STRING");
    const xcb_intern_atom_cookie_t name_c =
        xcb_intern_atom(cnn, 0, strlen("_NET_WM_NAME"), "_NET_WM_NAME");

    xcb_intern_atom_reply_t *utf8_r = xcb_intern_atom_reply(cnn, utf8_c, NULL);
    if (utf8_r) {
        atoms.utf8_string = utf8_r->atom;
        free(utf8_r);
    }

    xcb_intern_atom_reply_t *name_r = xcb_intern_atom_reply(cnn, name_c, NULL);
    if (name_r) {
        atoms.net_wm_name = name_r->atom;
        free(name_r);
    }

    return atoms;
}

void set_status(xcb_connection_t* cnn, const xcb_screen_t* scr, xcb_atoms_t atoms, const char* txt, size_t len) {
    xcb_change_property(
        cnn,
        XCB_PROP_MODE_REPLACE,
        scr->root,
        XCB_ATOM_WM_NAME,
        atoms.utf8_string,
        8,
        (uint32_t)len,
        txt);

    if (atoms.net_wm_name != XCB_ATOM_NONE) {
        xcb_change_property(
            cnn,
            XCB_PROP_MODE_REPLACE,
            scr->root,
            atoms.net_wm_name,
            atoms.utf8_string,
            8,
            (uint32_t)len,
            txt);
    }

    xcb_flush(cnn);
}

static void update_modules(uint64_t ticks, int target_sig_offset) {
    for (size_t i = 0; i < sizeof(bar)/sizeof(bar[0]); i++) {
        bool scheduled = (target_sig_offset == 0) &&
            (bar[i].interval > 0) &&
            (ticks % bar[i].interval == 0);
        bool signaled = (target_sig_offset > 0) &&
            (bar[i].sig_offset == target_sig_offset);

        bool startup = (ticks == 0) && (target_sig_offset == 0);

        if (scheduled || signaled || startup) {
            if (bar[i].fn(bar[i].cache, sizeof(bar[i].cache)) != 0) {
                bar[i].cache[0] = '\0';
            }
        }
    }
}

static void render_bar(xcb_connection_t* cnn, xcb_screen_t* scr, xcb_atoms_t atoms) {
    char status[512];
    size_t offset = 0;
    status[0] = '\0';

    for (size_t i = 0; i < sizeof(bar)/sizeof(bar[0]); i++) {
        int w;
        if (bar[i].cache[0] == '\0') {
            w = snprintf(status + offset, sizeof(status)-offset,
                "%s%s%s", bar[i].prefix, MODULE_ERROR_PLACEHOLDER, bar[i].suffix);
        } else {
            w = snprintf(status + offset, sizeof(status)-offset,
                "%s%s%s", bar[i].prefix, bar[i].cache, bar[i].suffix);
        }

        if (w < 0 || (size_t)w >= sizeof(status) - offset) break;
        offset += (size_t)w;
    }

    set_status(cnn, scr, atoms, status, strlen(status));
}

int main(void) {
    sigset_t mask;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);
    for (size_t i = 0; i < sizeof(bar)/sizeof(bar[0]); i++) {
        if (bar[i].sig_offset > 0) {
            sigaddset(&mask, SIGRTMIN + bar[i].sig_offset);
        }
    }
    sigprocmask(SIG_BLOCK, &mask, NULL);

    int sfd = signalfd(-1, &mask, SFD_NONBLOCK | SFD_CLOEXEC);
    if (sfd < 0) {
        perror("signalfd");
        return 1;
    }

    xcb_connection_t *conn = xcb_connect(NULL, NULL);
    if (xcb_connection_has_error(conn)) {
        fprintf(stderr, "Cannot open display\n");
        xcb_disconnect(conn);
        close(sfd);
        return 1;
    }
    xcb_atoms_t atoms = init_atoms(conn);
    xcb_screen_t *screen = xcb_setup_roots_iterator(xcb_get_setup(conn)).data;

    uint64_t ticks = 0;
    struct timespec next_tick;
    clock_gettime(CLOCK_MONOTONIC, &next_tick);

    update_modules(ticks, 0);
    render_bar(conn, screen, atoms);
    next_tick.tv_sec += 1;

    pfds[0].fd = sfd;
    pfds[0].events = POLLIN;

    while (1) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        int timeout_ms = (int)(next_tick.tv_sec - now.tv_sec) * 1000 +
            (next_tick.tv_nsec - now.tv_nsec) / 1000000;
        if (timeout_ms < 0) timeout_ms = 0;

        int ret = poll(pfds, nfds, timeout_ms);

        if (ret > 0) {
            bool need_render = false;


            if (pfds[0].revents & POLLIN) {
                struct signalfd_siginfo info;
                while (read(sfd, &info, sizeof(info)) == sizeof(info)) {
                    int sig = (int)info.ssi_signo;
                    if (sig == SIGINT || sig == SIGTERM) {
                        goto cleanup;
                    }
                    if (sig > SIGRTMIN && sig <= SIGRTMAX) {
                        update_modules(ticks, sig - SIGRTMIN);
                        render_bar(conn, screen, atoms);
                    }
                }
            }

            for (nfds_t w = 1; w < nfds; w++) {
                if (pfds[w].revents != 0) {
                    if (watches[w].drain_fn) {
                        watches[w].drain_fn(watches[w].ctx);
                    }
                    for (size_t i = 0; i < sizeof(bar)/sizeof(bar[0]); i++) {
                        if (bar[i].fn == watches[w].target_fn) {
                            if (bar[i].fn(bar[i].cache, sizeof(bar[i].cache)) != 0) {
                                bar[i].cache[0] = '\0';
                            }
                            need_render = true;
                        }
                    }
                }
            }
            if (need_render) {
                render_bar(conn, screen, atoms);
            }
        } else if (ret == 0) {
            ticks++;
            update_modules(ticks, 0);
            render_bar(conn, screen, atoms);
            next_tick.tv_sec += 1;
        }
    }

cleanup:
    set_status(conn, screen, atoms, "", 0);
#ifdef WITH_ALSA
    alsa_vol_close();
#endif
    close_fds();

    xcb_flush(conn);
    xcb_disconnect(conn);
    close(sfd);

    return 0;
}