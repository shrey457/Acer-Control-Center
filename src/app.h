#ifndef ACER_CC_APP_H
#define ACER_CC_APP_H

#define _POSIX_C_SOURCE 200809L
#define _GNU_SOURCE

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define APP_ID      "io.github.shrey457.AcerControlCenter"
#define APP_TITLE   "Acer Control Center"
#define APP_VERSION "1.2.0"

#define MAX_ZONES   8
#define PATH_CAP    512
#define HISTORY_LEN 60
#define CURVE_PTS   6
#define ACC_PI      3.14159265358979323846
#define ACC_PI_2    1.57079632679489661923

typedef struct {
    const char *hex;
    const char *slug;
    const char *name;
    uint8_t r, g, b;
} ClevoColor;

extern const ClevoColor CLEVO_COLORS[15];

typedef enum {
    MODE_AUTO = 0,
    MODE_MAX,
    MODE_QUIET,
    MODE_CUSTOM,
    MODE_CURVE
} FanMode;

typedef struct {
    int temp;
    int duty;
} CurvePoint;

typedef struct {
    int cpu;
    int gpu;
    int fan1_duty;
    int fan2_duty;
    int fan1_rpm;
    int fan2_rpm;
    bool ec_ok;
} Telemetry;

typedef struct {
    char rgb_zones[MAX_ZONES][PATH_CAP];
    size_t rgb_count;
    char white_zone[PATH_CAP];
    int white_max_brightness;
    char mode_file[PATH_CAP];
    bool has_white;
    bool has_mode;
    bool mode_is_static;
    int last_err;
} KbdBackend;

typedef struct {
    char cli_path[PATH_CAP];
    bool has_cli;
    bool has_direct_io;
    bool locked_down;

    FanMode mode;
    bool linked_fans;
    bool block_fan_ui;
    bool block_curve_ui;
    int  hover_curve_pt;
    int  drag_curve_pt;
    int  auto_duty;
    int ring[3];
    int ring_idx;
    int ring_fill;

    int cpu_hist[HISTORY_LEN];
    int gpu_hist[HISTORY_LEN];
    int hist_count;
    CurvePoint curve[CURVE_PTS];
    Telemetry tel;
} FanState;

typedef struct {
    bool present;
    char bat_path[PATH_CAP];
    int  capacity;
    int  health_pct;
    int  cycle_count;
    int  full_mah;
    int  design_mah;
    char status[32];
    bool has_clevo_ctl;
    bool has_std_ctl;
    bool limit_enabled;
    int  start_pct;
    int  stop_pct;
    int  last_err;
} BatteryState;

/* common.c */
int  clamp_int(int v, int lo, int hi);
bool read_text_file(const char *path, char *buf, size_t cap);
bool write_text_file(const char *path, const char *text, int *out_errno);
bool parse_uint_str(const char *s, int *out);
int  run_cmd_capture(char *const argv[], char *out, size_t out_cap);

/* fan_backend.c */
bool      fan_is_kernel_locked_down(void);
void      fan_backend_init(FanState *fs);
Telemetry fan_poll_telemetry(FanState *fs);
bool      fan_write_speed(const FanState *fs, int which, int pct);
bool      fan_write_reset(const FanState *fs);
int       fan_calc_curve_duty(const FanState *fs, int temp);

/* kbd_backend.c */
void        kbd_backend_refresh(KbdBackend *b);
bool        kbd_has_device(const KbdBackend *b);
bool        kbd_is_module_loaded(void);
bool        kbd_get_brightness(const KbdBackend *b, int *out_val);
bool        kbd_set_brightness(KbdBackend *b, int value);
bool        kbd_get_color(const KbdBackend *b, uint8_t *r, uint8_t *g, uint8_t *bl);
bool        kbd_set_color(KbdBackend *b, uint8_t r, uint8_t g, uint8_t bl);
bool        kbd_resolve_color_arg(const char *arg, uint8_t *r, uint8_t *g, uint8_t *bl);
const char *kbd_find_color_name(uint8_t r, uint8_t g, uint8_t bl);

/* battery_backend.c */
void battery_backend_init(BatteryState *bs);
void battery_backend_refresh(BatteryState *bs);
bool battery_set_limit(BatteryState *bs, bool enable, int start_pct, int stop_pct);

#ifndef CLI_ONLY
#include <adwaita.h>

typedef struct {
    FanState     fan;
    KbdBackend   kbd;
    BatteryState bat;

    GtkWidget *window;
    GtkWidget *stack;          /* AdwViewStack */
    GtkWidget *toast_overlay;  /* AdwToastOverlay */
    GtkWidget *banner;         /* AdwBanner (Secure Boot / read-only / unsupported) */
    int        last_banner_state;

    /* Fan & Curve widgets */
    GtkWidget *dial_cpu, *dial_gpu, *dial_f1, *dial_f2;
    GtkWidget *sub_cpu, *sub_gpu, *sub_f1, *sub_f2;
    GtkWidget *fan_mode_group; /* AdwToggleGroup */
    GtkWidget *custom_group;   /* AdwPreferencesGroup */
    GtkWidget *slider_f1, *slider_f2;
    GtkWidget *lbl_f1, *lbl_f2;
    GtkWidget *row_link;       /* AdwSwitchRow */
    GtkWidget *history_area;
    GtkWidget *curve_area;
    GtkWidget *spin_t[CURVE_PTS];
    GtkWidget *spin_d[CURVE_PTS];
    guint      fan_poll_id;
    guint      fan_write_id;
    int        pending_f1, pending_f2;
    bool       pending_both;

    /* Keyboard widgets */
    GtkWidget *kbd_canvas;
    GtkWidget *kbd_power_row;  /* AdwSwitchRow */
    GtkWidget *kbd_slider;
    GtkWidget *kbd_brt_label;
    GtkWidget *kbd_color_group;/* AdwPreferencesGroup */
    GtkWidget *kbd_color_btns[15];
    uint8_t    cur_r, cur_g, cur_b;
    int        cur_brightness;
    int        saved_brightness;
    int        pending_kbd_brt;
    bool       block_kbd_ui;
    guint      kbd_write_id;
    GFileMonitor *mon_brt;
    GFileMonitor *mon_col;

    /* Battery widgets */
    GtkWidget *bat_level_dial;
    GtkWidget *bat_health_dial;
    GtkWidget *bat_status_lbl;
    GtkWidget *bat_cycles_lbl;
    GtkWidget *bat_mode_group;    /* AdwPreferencesGroup */
    GtkWidget *bat_mode_toggle;   /* AdwToggleGroup */
    GtkWidget *bat_custom_group;  /* AdwPreferencesGroup */
    GtkWidget *bat_start_row;     /* AdwSpinRow */
    GtkWidget *bat_stop_row;      /* AdwSpinRow */
    GtkWidget *bat_apply_row;     /* AdwButtonRow */
    int        bat_ui_mode;
    bool       block_bat_ui;
} AppState;

/* common.c (GTK/Adwaita/Cairo helpers) */
typedef enum {
    ACC_COL_BLUE = 0,
    ACC_COL_GREEN,
    ACC_COL_AMBER,
    ACC_COL_RED
} AccColor;

bool acc_is_dark(void);
void acc_semantic_color(AccColor c, bool is_dark, double *r, double *g, double *b);
void acc_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r);
void acc_show_banner(AppState *st, const char *msg, bool is_error);
void acc_hide_banner(AppState *st);

/* fan_ui.c */
GtkWidget *fan_build_dashboard_tab(AppState *st);
GtkWidget *fan_build_curve_tab(AppState *st);
void       fan_update_status_badge(AppState *st);
void       fan_update_telemetry_ui(AppState *st);
void       fan_set_mode(AppState *st, FanMode mode, bool user_action);
void       fan_do_reset(AppState *st);
void       fan_on_unlock_clicked(AppState *st);

/* kbd_ui.c */
GtkWidget *kbd_build_tab(AppState *st);
void       kbd_sync_from_hardware(AppState *st);
void       kbd_attach_monitors(AppState *st);

/* battery_ui.c */
GtkWidget *battery_build_tab(AppState *st);
void       battery_update_ui(AppState *st);

#endif /* CLI_ONLY */

#endif /* ACER_CC_APP_H */
