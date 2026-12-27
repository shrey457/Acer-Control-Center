#include "app.h"

#include <ctype.h>
#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

void kbd_backend_refresh(KbdBackend *b) {
    memset(b, 0, sizeof(*b));
    b->white_max_brightness = 2;

    glob_t g;
    if (glob("/sys/class/leds/rgb:kbd_backlight*", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc && b->rgb_count < MAX_ZONES; i++) {
            int w = snprintf(b->rgb_zones[b->rgb_count], PATH_CAP, "%s", g.gl_pathv[i]);
            if (w > 0 && w < PATH_CAP) b->rgb_count++;
        }
        globfree(&g);
    }

    const char *white_path = "/sys/class/leds/white:kbd_backlight";
    if (access(white_path, F_OK) == 0) {
        snprintf(b->white_zone, PATH_CAP, "%s", white_path);
        b->has_white = true;
        char mp[PATH_CAP], buf[32];
        int n = snprintf(mp, sizeof(mp), "%s/max_brightness", b->white_zone);
        if (n > 0 && (size_t)n < sizeof(mp) && read_text_file(mp, buf, sizeof(buf))) {
            int mv = 0;
            if (parse_uint_str(buf, &mv) && mv > 0) b->white_max_brightness = mv;
        }
    }

    static const char *const mode_patterns[] = {
        "/sys/devices/platform/tuxedo_keyboard*/kbd_backlight_mode",
        "/sys/devices/platform/clevo_keyboard*/kbd_backlight_mode",
        "/sys/devices/platform/*/kbd_backlight_mode",
    };
    for (size_t p = 0; p < sizeof(mode_patterns) / sizeof(mode_patterns[0]) && !b->has_mode; p++) {
        if (glob(mode_patterns[p], 0, NULL, &g) == 0) {
            if (g.gl_pathc > 0) {
                int w = snprintf(b->mode_file, PATH_CAP, "%s", g.gl_pathv[0]);
                if (w > 0 && w < PATH_CAP) b->has_mode = true;
            }
            globfree(&g);
        }
    }
    if (b->has_mode) {
        char buf[32];
        int m = -1;
        if (read_text_file(b->mode_file, buf, sizeof(buf)) && parse_uint_str(buf, &m))
            b->mode_is_static = (m == 0);
    }
}

bool kbd_has_device(const KbdBackend *b) {
    return b->rgb_count > 0 || b->has_white;
}

bool kbd_is_module_loaded(void) {
    FILE *f = fopen("/proc/modules", "re");
    if (!f) return false;
    char line[256];
    bool ok = false;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "tuxedo_keyboard ", 16) == 0 ||
            strncmp(line, "clevo_acpi ", 11) == 0 ||
            strncmp(line, "clevo_wmi ", 10) == 0) {
            ok = true;
            break;
        }
    }
    fclose(f);
    return ok;
}

bool kbd_get_brightness(const KbdBackend *b, int *out_val) {
    char p[PATH_CAP], buf[32];
    if (b->rgb_count > 0) {
        int n = snprintf(p, sizeof(p), "%s/brightness", b->rgb_zones[0]);
        if (n > 0 && (size_t)n < sizeof(p) && read_text_file(p, buf, sizeof(buf))) {
            int v = 0;
            if (parse_uint_str(buf, &v)) {
                *out_val = clamp_int(v, 0, 255);
                return true;
            }
        }
    } else if (b->has_white) {
        int n = snprintf(p, sizeof(p), "%s/brightness", b->white_zone);
        if (n > 0 && (size_t)n < sizeof(p) && read_text_file(p, buf, sizeof(buf))) {
            int v = 0;
            if (parse_uint_str(buf, &v)) {
                int scaled = (v * 255 + b->white_max_brightness / 2) / b->white_max_brightness;
                *out_val = clamp_int(scaled, 0, 255);
                return true;
            }
        }
    }
    *out_val = 255;
    return false;
}

bool kbd_set_brightness(KbdBackend *b, int value) {
    value = clamp_int(value, 0, 255);
    char vs[16];
    snprintf(vs, sizeof(vs), "%d", value);
    bool ok = kbd_has_device(b);
    b->last_err = ok ? 0 : ENODEV;

    for (size_t i = 0; i < b->rgb_count; i++) {
        char p[PATH_CAP];
        int n = snprintf(p, sizeof(p), "%s/brightness", b->rgb_zones[i]);
        int err = 0;
        if (n <= 0 || (size_t)n >= sizeof(p) || !write_text_file(p, vs, &err)) {
            ok = false;
            b->last_err = err ? err : ENAMETOOLONG;
        }
    }
    if (b->has_white) {
        int mapped = (value * b->white_max_brightness + 127) / 255;
        char ws[16], p[PATH_CAP];
        snprintf(ws, sizeof(ws), "%d", mapped);
        int n = snprintf(p, sizeof(p), "%s/brightness", b->white_zone);
        int err = 0;
        if (n <= 0 || (size_t)n >= sizeof(p) || !write_text_file(p, ws, &err)) {
            ok = false;
            b->last_err = err ? err : ENAMETOOLONG;
        }
    }
    return ok;
}

bool kbd_get_color(const KbdBackend *b, uint8_t *r, uint8_t *g, uint8_t *bl) {
    if (b->rgb_count == 0) {
        *r = *g = *bl = 0xff;
        return false;
    }
    char p[PATH_CAP], buf[64];
    int n = snprintf(p, sizeof(p), "%s/multi_intensity", b->rgb_zones[0]);
    if (n > 0 && (size_t)n < sizeof(p) && read_text_file(p, buf, sizeof(buf))) {
        int ir = 0, ig = 0, ib = 0;
        if (sscanf(buf, "%d %d %d", &ir, &ig, &ib) == 3) {
            *r = (uint8_t)clamp_int(ir, 0, 255);
            *g = (uint8_t)clamp_int(ig, 0, 255);
            *bl = (uint8_t)clamp_int(ib, 0, 255);
            return true;
        }
    }
    *r = *g = *bl = 0xff;
    return false;
}

static void kbd_ensure_static_mode(KbdBackend *b) {
    if (!b->has_mode || b->mode_is_static) return;
    char buf[32];
    int m = -1;
    if (read_text_file(b->mode_file, buf, sizeof(buf)) && parse_uint_str(buf, &m) && m == 0) {
        b->mode_is_static = true;
        return;
    }
    int err = 0;
    if (write_text_file(b->mode_file, "0", &err))
        b->mode_is_static = true;
}

bool kbd_set_color(KbdBackend *b, uint8_t r, uint8_t g, uint8_t bl) {
    if (b->rgb_count == 0) {
        b->last_err = ENODEV;
        return false;
    }
    kbd_ensure_static_mode(b);

    char val[32];
    snprintf(val, sizeof(val), "%u %u %u", (unsigned)r, (unsigned)g, (unsigned)bl);
    bool ok = true;
    b->last_err = 0;
    for (size_t i = 0; i < b->rgb_count; i++) {
        char p[PATH_CAP];
        int n = snprintf(p, sizeof(p), "%s/multi_intensity", b->rgb_zones[i]);
        int err = 0;
        if (n <= 0 || (size_t)n >= sizeof(p) || !write_text_file(p, val, &err)) {
            ok = false;
            b->last_err = err ? err : ENAMETOOLONG;
        }
    }
    return ok;
}

bool kbd_resolve_color_arg(const char *arg, uint8_t *r, uint8_t *g, uint8_t *bl) {
    if (!arg || !arg[0]) return false;
    char norm[64];
    size_t j = 0;
    for (size_t i = 0; arg[i] && j + 1 < sizeof(norm); i++) {
        unsigned char c = (unsigned char)arg[i];
        if (c == ' ' || c == '-' || c == '_') continue;
        norm[j++] = (char)tolower(c);
    }
    norm[j] = '\0';

    for (size_t i = 0; i < 15; i++) {
        if (strcmp(norm, CLEVO_COLORS[i].slug) == 0) {
            *r = CLEVO_COLORS[i].r;
            *g = CLEVO_COLORS[i].g;
            *bl = CLEVO_COLORS[i].b;
            return true;
        }
    }

    const char *s = (*arg == '#') ? arg + 1 : arg;
    if (strlen(s) != 6) return false;
    for (int i = 0; i < 6; i++)
        if (!isxdigit((unsigned char)s[i])) return false;
    unsigned int rv = 0, gv = 0, bv = 0;
    if (sscanf(s, "%2x%2x%2x", &rv, &gv, &bv) != 3) return false;
    *r = (uint8_t)rv;
    *g = (uint8_t)gv;
    *bl = (uint8_t)bv;
    return true;
}

const char *kbd_find_color_name(uint8_t r, uint8_t g, uint8_t bl) {
    for (size_t i = 0; i < 15; i++) {
        if (CLEVO_COLORS[i].r == r && CLEVO_COLORS[i].g == g && CLEVO_COLORS[i].b == bl)
            return CLEVO_COLORS[i].name;
    }
    return NULL;
}
