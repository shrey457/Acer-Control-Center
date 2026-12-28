#include "app.h"

#include <errno.h>
#include <glob.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CLEVO_BAT_MODE_PATH   "/sys/devices/platform/tuxedo_keyboard/battery_charge_mode"
#define CLEVO_BAT_THRESH_PATH "/sys/devices/platform/tuxedo_keyboard/battery_charge_thresholds"

static bool read_long_file(const char *path, long *out) {
    char buf[64] = {0};
    if (!read_text_file(path, buf, sizeof(buf))) return false;
    char *end = NULL;
    errno = 0;
    long v = strtol(buf, &end, 10);
    if (errno != 0 || end == buf) return false;
    *out = v;
    return true;
}

void battery_backend_init(BatteryState *bs) {
    memset(bs, 0, sizeof(*bs));
    bs->cycle_count = -1;
    bs->start_pct = 60;
    bs->stop_pct = 80;
    snprintf(bs->status, sizeof(bs->status), "Unknown");

    glob_t g;
    if (glob("/sys/class/power_supply/BAT*", 0, NULL, &g) == 0) {
        if (g.gl_pathc > 0) {
            snprintf(bs->bat_path, sizeof(bs->bat_path), "%s", g.gl_pathv[0]);
            bs->present = true;
        }
        globfree(&g);
    }

    bs->has_clevo_ctl = (access(CLEVO_BAT_MODE_PATH, F_OK) == 0 &&
                         access(CLEVO_BAT_THRESH_PATH, F_OK) == 0);

    if (bs->present && !bs->has_clevo_ctl) {
        char p[PATH_CAP + 40];
        snprintf(p, sizeof(p), "%s/charge_control_end_threshold", bs->bat_path);
        bs->has_std_ctl = (access(p, F_OK) == 0);
    }

    battery_backend_refresh(bs);
}

void battery_backend_refresh(BatteryState *bs) {
    if (!bs->present) return;

    char p[PATH_CAP + 48];
    long v = 0;

    snprintf(p, sizeof(p), "%s/capacity", bs->bat_path);
    if (read_long_file(p, &v)) bs->capacity = clamp_int((int)v, 0, 100);

    snprintf(p, sizeof(p), "%s/status", bs->bat_path);
    if (!read_text_file(p, bs->status, sizeof(bs->status)))
        snprintf(bs->status, sizeof(bs->status), "Unknown");

    snprintf(p, sizeof(p), "%s/cycle_count", bs->bat_path);
    if (read_long_file(p, &v) && v >= 0) bs->cycle_count = (int)v;
    else bs->cycle_count = -1;

    long full = 0, design = 0;
    snprintf(p, sizeof(p), "%s/charge_full", bs->bat_path);
    bool got_f = read_long_file(p, &full);
    snprintf(p, sizeof(p), "%s/charge_full_design", bs->bat_path);
    bool got_d = read_long_file(p, &design);

    if (!got_f || !got_d || design <= 0) {
        snprintf(p, sizeof(p), "%s/energy_full", bs->bat_path);
        got_f = read_long_file(p, &full);
        snprintf(p, sizeof(p), "%s/energy_full_design", bs->bat_path);
        got_d = read_long_file(p, &design);
    }
    if (got_f && got_d && design > 0) {
        long hp = (full * 100 + design / 2) / design;
        bs->health_pct = clamp_int((int)hp, 0, 100);
        bs->full_mah   = (int)(full / 1000);
        bs->design_mah = (int)(design / 1000);
    }

    if (bs->has_clevo_ctl) {
        long en = 0;
        if (read_long_file(CLEVO_BAT_MODE_PATH, &en))
            bs->limit_enabled = (en != 0);

        char tbuf[64] = {0};
        if (read_text_file(CLEVO_BAT_THRESH_PATH, tbuf, sizeof(tbuf))) {
            unsigned int s = 0, e = 0;
            if (sscanf(tbuf, "%u %u", &s, &e) == 2 && e >= 50 && e <= 100) {
                bs->start_pct = clamp_int((int)s, 10, 99);
                bs->stop_pct  = clamp_int((int)e, 50, 100);
            }
        }
    } else if (bs->has_std_ctl) {
        long end_t = 100, start_t = 60;
        snprintf(p, sizeof(p), "%s/charge_control_end_threshold", bs->bat_path);
        if (read_long_file(p, &end_t)) {
            bs->stop_pct = clamp_int((int)end_t, 50, 100);
            bs->limit_enabled = (bs->stop_pct < 100);
        }
        snprintf(p, sizeof(p), "%s/charge_control_start_threshold", bs->bat_path);
        if (read_long_file(p, &start_t))
            bs->start_pct = clamp_int((int)start_t, 10, 99);
    }
}

bool battery_set_limit(BatteryState *bs, bool enable, int start_pct, int stop_pct) {
    bs->last_err = 0;

    if (enable) {
        if (start_pct < 10 || stop_pct < 50 || stop_pct > 100 || start_pct >= stop_pct) {
            bs->last_err = EINVAL;
            return false;
        }
    }

    if (bs->has_clevo_ctl) {
        int err = 0;
        if (enable) {
            char tbuf[32];
            snprintf(tbuf, sizeof(tbuf), "%d %d\n", start_pct, stop_pct);
            if (!write_text_file(CLEVO_BAT_THRESH_PATH, tbuf, &err)) {
                bs->last_err = err;
                return false;
            }
        }
        if (!write_text_file(CLEVO_BAT_MODE_PATH, enable ? "1\n" : "0\n", &err)) {
            bs->last_err = err;
            return false;
        }
        bs->limit_enabled = enable;
        if (enable) {
            bs->start_pct = start_pct;
            bs->stop_pct = stop_pct;
        }
        return true;
    }

    if (bs->has_std_ctl) {
        char p[PATH_CAP + 40];
        char buf[16];
        int err = 0;
        int target_stop = enable ? stop_pct : 100;
        snprintf(p, sizeof(p), "%s/charge_control_end_threshold", bs->bat_path);
        snprintf(buf, sizeof(buf), "%d\n", target_stop);
        if (!write_text_file(p, buf, &err)) {
            bs->last_err = err;
            return false;
        }
        bs->limit_enabled = (target_stop < 100);
        bs->stop_pct = target_stop;
        return true;
    }

    bs->last_err = ENOTSUP;
    return false;
}
