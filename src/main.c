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
#include <fcntl.h>
#include <sys/prctl.h>
#include <sys/wait.h>

#include <main.h>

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
    status[0] = '\0';

    FILL_FMT(status);
    set_status(cnn, scr, atoms, status, sizeof(status));
}

#ifdef SUBSCRIBE_PACTL
static int spawn_pactl(pid_t *out_pid) {
    int pipefd[2];
    if (pipe2(pipefd, O_CLOEXEC) < 0) return -1;

    pid_t pid = fork();
    if (pid < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        prctl(PR_SET_PDEATHSIG, SIGTERM);

        sigset_t empty;
        sigemptyset(&empty);
        sigprocmask(SIG_SETMASK, &empty, NULL);

        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);

        int devnull = open("/dev/null", O_WRONLY);
        if (devnull >= 0) {
            dup2(devnull, STDERR_FILENO);
            close(devnull);
        }

        setenv("LC_ALL", "C", 1);

        execlp("pactl", "pactl", "subscribe", (char*)NULL);
        _exit(127);
    }

    close(pipefd[1]);

    int flags = fcntl(pipefd[0], F_GETFL, 0);
    fcntl(pipefd[0], F_SETFL, flags | O_NONBLOCK);

    if (out_pid) *out_pid = pid;
    return pipefd[0];
}
#endif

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

#ifdef SUBSCRIBE_PACTL
    pid_t pactl_pid = -1;
    int pactl_fd = spawn_pactl(&pactl_pid);

    struct pollfd pfds[2] = {
        { .fd = sfd, .events = POLLIN },
        { .fd = pactl_fd, .events = POLLIN }
    };
#else
    struct pollfd pfds[1] = {
        { .fd = sfd, .events = POLLIN }
    };
#endif
    while (1) {
        struct timespec now;
        clock_gettime(CLOCK_MONOTONIC, &now);
        int timeout_ms = (int)(next_tick.tv_sec - now.tv_sec) * 1000 +
            (next_tick.tv_nsec - now.tv_nsec) / 1000000;
        if (timeout_ms < 0) timeout_ms = 0;

        int ret = poll(pfds, 2, timeout_ms);

        if (ret > 0) {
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
#ifdef SUBSCRIBE_PACTL
            if (pfds[1].revents & (POLLIN | POLLHUP)) {
                char buf[512];
                bool vol_changed = false;
                ssize_t n;

                while ((n = read(pactl_fd, buf, sizeof(buf) - 1)) > 0) {
                    buf[n] = '\0';
                    if (strstr(buf, "Event 'change' on sink") != NULL) {
                        vol_changed = true;
                    }
                }

                if (vol_changed) {
                    update_modules(ticks, PACTL_SIG_OFFSET);
                    render_bar(conn, screen, atoms);
                }

                if (n == 0 || (pfds[1].revents & POLLHUP)) {
                    close(pactl_fd);
                    pactl_fd = -1;
                    pfds[1].fd = -1;
                    if (pactl_pid > 0) {
                        waitpid(pactl_pid, NULL, WNOHANG);
                        pactl_pid = -1;
                    }
                }
#endif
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

#ifdef SUBSCRIBE_PACTL
    if (pactl_fd >= 0) close(pactl_fd);
    if (pactl_pid > 0) {
        kill(pactl_pid, SIGTERM);
        waitpid(pactl_pid, NULL, 0);
    }
#endif

    xcb_flush(conn);
    xcb_disconnect(conn);
    close(sfd);

    return 0;
}