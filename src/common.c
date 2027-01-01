#include "app.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

const ClevoColor CLEVO_COLORS[15] = {
    { "#0000ff", "blue",      "Blue",       0x00, 0x00, 0xff },
    { "#ff0000", "red",       "Red",        0xff, 0x00, 0x00 },
    { "#ff00ff", "magenta",   "Magenta",    0xff, 0x00, 0xff },
    { "#00ff00", "green",     "Green",      0x00, 0xff, 0x00 },
    { "#00ffff", "cyan",      "Cyan",       0x00, 0xff, 0xff },
    { "#ffff00", "yellow",    "Yellow",     0xff, 0xff, 0x00 },
    { "#ffffff", "white",     "White",      0xff, 0xff, 0xff },
    { "#ffa500", "orange",    "Orange",     0xff, 0xa5, 0x00 },
    { "#0080ff", "skyblue",   "Sky Blue",   0x00, 0x80, 0xff },
    { "#80ff00", "limegreen", "Lime Green", 0x80, 0xff, 0x00 },
    { "#ff1493", "pink",      "Pink",       0xff, 0x14, 0x93 },
    { "#00ff80", "aquamint",  "Aqua Mint",  0x00, 0xff, 0x80 },
    { "#ffd700", "ambergold", "Amber Gold", 0xff, 0xd7, 0x00 },
    { "#8000ff", "violet",    "Violet",     0x80, 0x00, 0xff },
    { "#dc143c", "crimson",   "Crimson",    0xdc, 0x14, 0x3c },
};

int clamp_int(int v, int lo, int hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

bool read_text_file(const char *path, char *buf, size_t cap) {
    if (!path || !path[0] || cap < 2)
        return false;
    int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return false;
    ssize_t n = read(fd, buf, cap - 1);
    close(fd);
    if (n <= 0)
        return false;
    buf[n] = '\0';
    while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r' ||
                     buf[n - 1] == ' '  || buf[n - 1] == '\t'))
        buf[--n] = '\0';
    return true;
}

bool write_text_file(const char *path, const char *text, int *out_errno) {
    if (!path || !path[0]) {
        if (out_errno) *out_errno = ENOENT;
        return false;
    }
    int fd = open(path, O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        if (out_errno) *out_errno = errno;
        return false;
    }
    size_t len = strlen(text);
    size_t off = 0;
    while (off < len) {
        ssize_t w = write(fd, text + off, len - off);
        if (w < 0) {
            if (errno == EINTR) continue;
            int e = errno;
            close(fd);
            if (out_errno) *out_errno = e;
            return false;
        }
        off += (size_t)w;
    }
    if (close(fd) < 0) {
        if (out_errno) *out_errno = errno;
        return false;
    }
    if (out_errno) *out_errno = 0;
    return true;
}

bool parse_uint_str(const char *s, int *out) {
    if (!s || !s[0]) return false;
    char *end = NULL;
    errno = 0;
    long v = strtol(s, &end, 10);
    if (errno != 0 || end == s || *end != '\0' || v < 0 || v > 65535)
        return false;
    *out = (int)v;
    return true;
}

/* Shell-free fork/execv capturing stdout */
int run_cmd_capture(char *const argv[], char *out, size_t out_cap) {
    if (!argv || !argv[0]) return -1;

    int pipefd[2] = { -1, -1 };
    if (out && out_cap > 0 && pipe2(pipefd, O_CLOEXEC) != 0)
        return -1;

    pid_t pid = fork();
    if (pid < 0) {
        if (pipefd[0] >= 0) close(pipefd[0]);
        if (pipefd[1] >= 0) close(pipefd[1]);
        return -1;
    }

    if (pid == 0) {
        if (pipefd[0] >= 0) close(pipefd[0]);
        if (pipefd[1] >= 0) {
            dup2(pipefd[1], STDOUT_FILENO);
            close(pipefd[1]);
        }
        int dn = open("/dev/null", O_WRONLY | O_CLOEXEC);
        if (dn >= 0) {
            if (pipefd[1] < 0) dup2(dn, STDOUT_FILENO);
            dup2(dn, STDERR_FILENO);
            close(dn);
        }
        execv(argv[0], argv);
        _exit(127);
    }

    if (pipefd[1] >= 0) close(pipefd[1]);
    if (out && out_cap > 0) {
        size_t total = 0;
        while (total + 1 < out_cap) {
            ssize_t n = read(pipefd[0], out + total, out_cap - 1 - total);
            if (n <= 0) break;
            total += (size_t)n;
        }
        out[total] = '\0';
        close(pipefd[0]);
    }

    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) return -1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}

#ifndef CLI_ONLY

bool acc_is_dark(void) {
    return adw_style_manager_get_dark(adw_style_manager_get_default());
}

void acc_semantic_color(AccColor c, bool is_dark, double *r, double *g, double *b) {
    switch (c) {
        case ACC_COL_GREEN:
            if (is_dark) { *r = 0.20; *g = 0.82; *b = 0.48; }
            else         { *r = 0.15; *g = 0.64; *b = 0.41; }
            break;
        case ACC_COL_AMBER:
            if (is_dark) { *r = 0.90; *g = 0.65; *b = 0.04; }
            else         { *r = 0.76; *g = 0.50; *b = 0.02; }
            break;
        case ACC_COL_RED:
            if (is_dark) { *r = 0.88; *g = 0.11; *b = 0.14; }
            else         { *r = 0.75; *g = 0.11; *b = 0.16; }
            break;
        case ACC_COL_BLUE:
        default:
            if (is_dark) { *r = 0.21; *g = 0.52; *b = 0.89; }
            else         { *r = 0.11; *g = 0.44; *b = 0.85; }
            break;
    }
}

void acc_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -ACC_PI_2, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, ACC_PI_2);
    cairo_arc(cr, x + r, y + h - r, r, ACC_PI_2, ACC_PI);
    cairo_arc(cr, x + r, y + r, r, ACC_PI, 1.5 * ACC_PI);
    cairo_close_path(cr);
}

void acc_show_banner(AppState *st, const char *msg, bool is_error) {
    (void)is_error;
    if (!st->toast_overlay || !msg || !msg[0]) return;
    AdwToast *toast = adw_toast_new(msg);
    adw_toast_set_timeout(toast, is_error ? 5 : 2);
    adw_toast_overlay_add_toast(ADW_TOAST_OVERLAY(st->toast_overlay), toast);
}

void acc_hide_banner(AppState *st) {
    (void)st;
}

#endif /* CLI_ONLY */
