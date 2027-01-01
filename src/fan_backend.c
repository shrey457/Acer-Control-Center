#include "app.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static bool is_nvidia_dgpu_suspended(void) {
    for (int i = 0; i < 4; i++) {
        char vp[64], vb[32] = {0}, sp[64], sb[32] = {0};
        snprintf(vp, sizeof(vp), "/sys/class/drm/card%d/device/vendor", i);
        if (!read_text_file(vp, vb, sizeof(vb))) continue;
        if (!strstr(vb, "0x10de")) continue;
        snprintf(sp, sizeof(sp), "/sys/class/drm/card%d/device/power/runtime_status", i);
        if (read_text_file(sp, sb, sizeof(sb)) && strstr(sb, "suspended"))
            return true;
    }
    return false;
}

static int run_fan_cli(const FanState *fs, const char *arg1, const char *arg2, char *out, size_t cap) {
    if (!fs->has_cli) return -1;
    char *argv[4];
    argv[0] = (char *)fs->cli_path;
    argv[1] = (char *)arg1;
    argv[2] = (char *)arg2;
    argv[3] = NULL;
    return run_cmd_capture(argv, out, cap);
}

static bool parse_json_int(const char *json, const char *key, int *out) {
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\":", key);
    const char *p = strstr(json, pat);
    if (!p) return false;
    p += strlen(pat);
    char *end = NULL;
    errno = 0;
    long v = strtol(p, &end, 10);
    if (errno != 0 || end == p) return false;
    *out = (int)v;
    return true;
}

static int read_cpu_sysfs(void) {
    for (int z = 0; z < 8; z++) {
        char tp[64], dp[64], tb[64] = {0}, vb[32] = {0};
        snprintf(tp, sizeof(tp), "/sys/class/thermal/thermal_zone%d/type", z);
        if (!read_text_file(tp, tb, sizeof(tb))) continue;
        if (strstr(tb, "x86_pkg_temp") || strstr(tb, "TCPU") ||
            strstr(tb, "cpu") || strstr(tb, "acpitz")) {
            snprintf(dp, sizeof(dp), "/sys/class/thermal/thermal_zone%d/temp", z);
            if (read_text_file(dp, vb, sizeof(vb))) {
                int m = atoi(vb);
                int c = (m > 1000) ? (m / 1000) : m;
                if (c > 10 && c < 120) return c;
            }
        }
    }
    DIR *d = opendir("/sys/class/hwmon");
    if (!d) return 0;
    int best = 0;
    int rfd = dirfd(d);
    struct dirent *de;
    while (rfd >= 0 && (de = readdir(d)) != NULL) {
        if (strncmp(de->d_name, "hwmon", 5) != 0) continue;
        int hfd = openat(rfd, de->d_name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (hfd < 0) continue;
        int nfd = openat(hfd, "name", O_RDONLY | O_CLOEXEC);
        if (nfd >= 0) {
            char nb[64] = {0};
            ssize_t rn = read(nfd, nb, sizeof(nb) - 1);
            close(nfd);
            if (rn > 0 && (strstr(nb, "coretemp") || strstr(nb, "k10temp") || strstr(nb, "zenpower"))) {
                for (int i = 1; i <= 8; i++) {
                    char fn[32], vb[32] = {0};
                    snprintf(fn, sizeof(fn), "temp%d_input", i);
                    int tfd = openat(hfd, fn, O_RDONLY | O_CLOEXEC);
                    if (tfd >= 0) {
                        if (read(tfd, vb, sizeof(vb) - 1) > 0) {
                            int c = atoi(vb) / 1000;
                            if (c > best && c < 120) best = c;
                        }
                        close(tfd);
                    }
                }
            }
        }
        close(hfd);
    }
    closedir(d);
    return best;
}

static int read_gpu_sysfs(void) {
    DIR *d = opendir("/sys/class/hwmon");
    if (d) {
        int best = 0;
        int rfd = dirfd(d);
        struct dirent *de;
        while (rfd >= 0 && (de = readdir(d)) != NULL) {
            if (strncmp(de->d_name, "hwmon", 5) != 0) continue;
            int hfd = openat(rfd, de->d_name, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            if (hfd < 0) continue;
            int nfd = openat(hfd, "name", O_RDONLY | O_CLOEXEC);
            if (nfd >= 0) {
                char nb[64] = {0};
                ssize_t rn = read(nfd, nb, sizeof(nb) - 1);
                close(nfd);
                if (rn > 0 && (strstr(nb, "nvidia") || strstr(nb, "amdgpu") ||
                               strstr(nb, "i915") || strstr(nb, "xe"))) {
                    for (int i = 1; i <= 8; i++) {
                        char fn[32], vb[32] = {0};
                        snprintf(fn, sizeof(fn), "temp%d_input", i);
                        int tfd = openat(hfd, fn, O_RDONLY | O_CLOEXEC);
                        if (tfd >= 0) {
                            if (read(tfd, vb, sizeof(vb) - 1) > 0) {
                                int c = atoi(vb) / 1000;
                                if (c > best && c < 120) best = c;
                            }
                            close(tfd);
                        }
                    }
                }
            }
            close(hfd);
        }
        closedir(d);
        if (best > 0) return best;
    }

    /* Throttle nvidia-smi fallback (once every 10s) and skip if dGPU is suspended
       so we never wake a sleeping RTX/GTX card or spawn nvidia-smi every second. */
    static time_t s_last_nv_poll = 0;
    static int    s_last_nv_temp = 0;
    if (access("/usr/bin/nvidia-smi", X_OK) == 0 && !is_nvidia_dgpu_suspended()) {
        struct timespec ts;
        if (clock_gettime(CLOCK_MONOTONIC, &ts) == 0) {
            if (s_last_nv_poll == 0 || (ts.tv_sec - s_last_nv_poll) >= 10) {
                s_last_nv_poll = ts.tv_sec;
                char buf[32] = {0};
                char *argv[] = {
                    "/usr/bin/nvidia-smi",
                    "--query-gpu=temperature.gpu",
                    "--format=csv,noheader,nounits",
                    NULL
                };
                if (run_cmd_capture(argv, buf, sizeof(buf)) == 0) {
                    int t = atoi(buf);
                    if (t > 0 && t < 125) s_last_nv_temp = t;
                }
            }
        }
    }
    return s_last_nv_temp;
}

bool fan_is_kernel_locked_down(void) {
    char buf[128] = {0};
    if (!read_text_file("/sys/kernel/security/lockdown", buf, sizeof(buf)))
        return false;
    return (strstr(buf, "[integrity]") != NULL || strstr(buf, "[confidentiality]") != NULL);
}

void fan_backend_init(FanState *fs) {
    memset(fs, 0, sizeof(*fs));
    static const CurvePoint defaults[CURVE_PTS] = {
        {50, 0}, {58, 20}, {66, 40}, {74, 60}, {82, 80}, {88, 100}
    };
    memcpy(fs->curve, defaults, sizeof(defaults));
    fs->linked_fans = true;
    fs->mode = MODE_AUTO;
    fs->hover_curve_pt = -1;
    fs->drag_curve_pt = -1;
    fs->locked_down = fan_is_kernel_locked_down();

    static const char *const candidates[] = {
        "/usr/bin/fan-control",
        "/usr/local/bin/fan-control",
        "./fan-control",
        NULL
    };
    for (int i = 0; candidates[i]; i++) {
        if (access(candidates[i], X_OK) == 0) {
            snprintf(fs->cli_path, sizeof(fs->cli_path), "%s", candidates[i]);
            fs->has_cli = true;
            break;
        }
    }
}

Telemetry fan_poll_telemetry(FanState *fs) {
    Telemetry t = {0};
    if (fs->has_cli && !fs->locked_down) {
        char buf[512] = {0};
        if (run_fan_cli(fs, "json", NULL, buf, sizeof(buf)) == 0) {
            int cpu = 0, gpu = 0, d1 = 0, d2 = 0, r1 = 0, r2 = 0;
            if (parse_json_int(buf, "cpu", &cpu)) {
                parse_json_int(buf, "gpu", &gpu);
                parse_json_int(buf, "fan1_duty", &d1);
                parse_json_int(buf, "fan2_duty", &d2);
                parse_json_int(buf, "fan1_rpm", &r1);
                parse_json_int(buf, "fan2_rpm", &r2);
                t.cpu = clamp_int(cpu, 0, 120);
                t.gpu = gpu > 0 ? clamp_int(gpu, 0, 120) : 0;
                t.fan1_duty = clamp_int(d1, 0, 100);
                t.fan2_duty = clamp_int(d2, 0, 100);
                t.fan1_rpm = r1 > 0 ? r1 : 0;
                t.fan2_rpm = r2 > 0 ? r2 : 0;
                t.ec_ok = true;
                fs->has_direct_io = true;
                return t;
            }
        }
    }
    fs->has_direct_io = false;
    t.cpu = read_cpu_sysfs();
    t.gpu = read_gpu_sysfs();
    t.ec_ok = false;
    return t;
}

bool fan_write_speed(const FanState *fs, int which, int pct) {
    if (!fs->has_cli || fs->locked_down) return false;
    pct = clamp_int(pct, 0, 100);
    char num[16];
    snprintf(num, sizeof(num), "%d", pct);
    const char *cmd = (which == 0) ? "setf" : (which == 1 ? "set1f" : "set2f");
    return run_fan_cli(fs, cmd, num, NULL, 0) == 0;
}

bool fan_write_reset(const FanState *fs) {
    if (!fs->has_cli || fs->locked_down) return false;
    return run_fan_cli(fs, "reset", NULL, NULL, 0) == 0;
}

int fan_calc_curve_duty(const FanState *fs, int temp) {
    if (temp <= fs->curve[0].temp) return fs->curve[0].duty;
    if (temp >= fs->curve[CURVE_PTS - 1].temp) return fs->curve[CURVE_PTS - 1].duty;
    for (int i = 0; i < CURVE_PTS - 1; i++) {
        int t1 = fs->curve[i].temp, p1 = fs->curve[i].duty;
        int t2 = fs->curve[i + 1].temp, p2 = fs->curve[i + 1].duty;
        if (temp >= t1 && temp < t2) {
            if (t2 == t1) return p1;
            double frac = (double)(temp - t1) / (double)(t2 - t1);
            return clamp_int((int)lround(p1 + (p2 - p1) * frac), 0, 100);
        }
    }
    return 100;
}
