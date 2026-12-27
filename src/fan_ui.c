#include "app.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static void draw_arc_dial(GtkDrawingArea *area, cairo_t *cr, int width, int height,
                          int value, bool is_temp) {
    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);

    double cx = width * 0.5;
    double cy = height * 0.5;
    double rad = (width < height ? width : height) * 0.5 - 8.0;
    if (rad < 12.0) rad = 12.0;

    double start = 0.75 * ACC_PI;
    double sweep = 1.5 * ACC_PI;

    cairo_set_line_width(cr, 6.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.14);
    cairo_arc(cr, cx, cy, rad, start, start + sweep);
    cairo_stroke(cr);

    double frac = is_temp ? (double)(value - 20) / 80.0 : (double)value / 100.0;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;

    if (is_temp) {
        if (value < 55)      cairo_set_source_rgb(cr, 0.18, 0.76, 0.49);
        else if (value < 75) cairo_set_source_rgb(cr, 0.96, 0.65, 0.14);
        else                 cairo_set_source_rgb(cr, 0.88, 0.11, 0.14);
    } else {
        if (value < 50)      cairo_set_source_rgb(cr, 0.21, 0.52, 0.89);
        else if (value < 85) cairo_set_source_rgb(cr, 0.18, 0.76, 0.49);
        else                 cairo_set_source_rgb(cr, 0.93, 0.20, 0.23);
    }
    if (frac > 0.005) {
        cairo_arc(cr, cx, cy, rad, start, start + sweep * frac);
        cairo_stroke(cr);
    }

    char txt[16];
    if (is_temp) {
        if (value > 0) snprintf(txt, sizeof(txt), "%d°C", value);
        else snprintf(txt, sizeof(txt), "--");
    } else {
        snprintf(txt, sizeof(txt), "%d%%", value);
    }

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 17.0);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, txt, &ext);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.95);
    cairo_move_to(cr, cx - ext.width * 0.5 - ext.x_bearing,
                  cy - ext.height * 0.5 - ext.y_bearing);
    cairo_show_text(cr, txt);
}

static void draw_cpu(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
    draw_arc_dial(a, cr, w, h, ((AppState *)d)->fan.tel.cpu, true);
}
static void draw_gpu(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
    draw_arc_dial(a, cr, w, h, ((AppState *)d)->fan.tel.gpu, true);
}
static void draw_f1(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
    draw_arc_dial(a, cr, w, h, ((AppState *)d)->fan.tel.fan1_duty, false);
}
static void draw_f2(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
    draw_arc_dial(a, cr, w, h, ((AppState *)d)->fan.tel.fan2_duty, false);
}

static void draw_history(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
    AppState *st = (AppState *)data;
    FanState *fs = &st->fan;
    bool dark = acc_widget_is_dark(GTK_WIDGET(area));
    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);

    acc_rounded_rect(cr, 0.5, 0.5, w - 1.0, h - 1.0, 8.0);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, dark ? 0.04 : 0.03);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.14);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    double dash[] = { 4.0, 4.0 };
    cairo_set_dash(cr, dash, 2, 0.0);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.0);

    for (int t = 40; t <= 100; t += 20) {
        double y = h - ((double)t / 110.0) * h;
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.14);
        cairo_move_to(cr, 0.0, y);
        cairo_line_to(cr, (double)w, y);
        cairo_stroke(cr);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "%d°C", t);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.52);
        cairo_move_to(cr, 8.0, y - 3.0);
        cairo_show_text(cr, lbl);
    }
    cairo_set_dash(cr, NULL, 0, 0.0);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 10.5);
    cairo_set_source_rgb(cr, 0.21, 0.52, 0.89);
    cairo_move_to(cr, w - 102.0, 15.0);
    cairo_show_text(cr, "CPU");
    cairo_set_source_rgb(cr, 0.96, 0.65, 0.14);
    cairo_move_to(cr, w - 58.0, 15.0);
    cairo_show_text(cr, "GPU");

    if (fs->hist_count < 2) return;

    double step_x = (double)(w - 16) / (double)(HISTORY_LEN - 1);
    const int *series[2] = { fs->gpu_hist, fs->cpu_hist };
    double cols[2][3] = { { 0.96, 0.65, 0.14 }, { 0.21, 0.52, 0.89 } };

    for (int s = 0; s < 2; s++) {
        cairo_new_path(cr);
        double first_x = 8.0;
        for (int i = 0; i < fs->hist_count; i++) {
            double x = 8.0 + (double)i * step_x;
            double v = clamp_int(series[s][i], 0, 110);
            double y = h - (v / 110.0) * h;
            if (i == 0) { first_x = x; cairo_move_to(cr, x, y); }
            else cairo_line_to(cr, x, y);
        }
        double last_x = 8.0 + (double)(fs->hist_count - 1) * step_x;
        cairo_set_source_rgb(cr, cols[s][0], cols[s][1], cols[s][2]);
        cairo_set_line_width(cr, 2.0);
        cairo_stroke_preserve(cr);
        cairo_line_to(cr, last_x, (double)h);
        cairo_line_to(cr, first_x, (double)h);
        cairo_close_path(cr);
        cairo_pattern_t *g = cairo_pattern_create_linear(0, 0, 0, h);
        cairo_pattern_add_color_stop_rgba(g, 0.0, cols[s][0], cols[s][1], cols[s][2], 0.22);
        cairo_pattern_add_color_stop_rgba(g, 1.0, cols[s][0], cols[s][1], cols[s][2], 0.0);
        cairo_set_source(cr, g);
        cairo_fill(cr);
        cairo_pattern_destroy(g);
    }
}

static void draw_curve(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
    AppState *st = (AppState *)data;
    FanState *fs = &st->fan;
    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);

    acc_rounded_rect(cr, 0.5, 0.5, w - 1.0, h - 1.0, 8.0);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.03);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.14);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    double ml = 36.0, mb = 24.0, mr = 14.0, mt = 14.0;
    double gw = w - ml - mr;
    double gh = h - mt - mb;
    if (gw < 20.0 || gh < 20.0) return;

    double dash[] = { 3.0, 4.0 };
    cairo_set_dash(cr, dash, 2, 0.0);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.0);

    for (int d = 25; d <= 100; d += 25) {
        double y = mt + gh - ((double)d / 100.0) * gh;
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.15);
        cairo_move_to(cr, ml, y);
        cairo_line_to(cr, ml + gw, y);
        cairo_stroke(cr);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "%d%%", d);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.55);
        cairo_move_to(cr, 6.0, y + 3.0);
        cairo_show_text(cr, lbl);
    }
    for (int t = 30; t <= 90; t += 20) {
        double x = ml + ((double)t / 100.0) * gw;
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.15);
        cairo_move_to(cr, x, mt);
        cairo_line_to(cr, x, mt + gh);
        cairo_stroke(cr);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "%d°", t);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.55);
        cairo_move_to(cr, x - 9.0, h - 7.0);
        cairo_show_text(cr, lbl);
    }
    cairo_set_dash(cr, NULL, 0, 0.0);

    cairo_new_path(cr);
    for (int i = 0; i < CURVE_PTS; i++) {
        double px = ml + (clamp_int(fs->curve[i].temp, 0, 100) / 100.0) * gw;
        double py = mt + gh - (clamp_int(fs->curve[i].duty, 0, 100) / 100.0) * gh;
        if (i == 0) cairo_move_to(cr, px, py);
        else cairo_line_to(cr, px, py);
    }
    cairo_set_source_rgb(cr, 0.21, 0.52, 0.89);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke_preserve(cr);
    double lx = ml + (clamp_int(fs->curve[CURVE_PTS - 1].temp, 0, 100) / 100.0) * gw;
    double fx = ml + (clamp_int(fs->curve[0].temp, 0, 100) / 100.0) * gw;
    cairo_line_to(cr, lx, mt + gh);
    cairo_line_to(cr, fx, mt + gh);
    cairo_close_path(cr);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, mt, 0, mt + gh);
    cairo_pattern_add_color_stop_rgba(g, 0.0, 0.21, 0.52, 0.89, 0.24);
    cairo_pattern_add_color_stop_rgba(g, 1.0, 0.21, 0.52, 0.89, 0.0);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);

    for (int i = 0; i < CURVE_PTS; i++) {
        double px = ml + (clamp_int(fs->curve[i].temp, 0, 100) / 100.0) * gw;
        double py = mt + gh - (clamp_int(fs->curve[i].duty, 0, 100) / 100.0) * gh;
        cairo_arc(cr, px, py, 4.5, 0.0, 2.0 * ACC_PI);
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.21, 0.52, 0.89);
        cairo_set_line_width(cr, 2.0);
        cairo_stroke(cr);
    }

    int hot = fs->tel.cpu > fs->tel.gpu ? fs->tel.cpu : fs->tel.gpu;
    int duty = fs->tel.fan1_duty > fs->tel.fan2_duty ? fs->tel.fan1_duty : fs->tel.fan2_duty;
    if (hot > 0) {
        double cx = ml + (clamp_int(hot, 0, 100) / 100.0) * gw;
        double cy = mt + gh - (clamp_int(duty, 0, 100) / 100.0) * gh;
        cairo_arc(cr, cx, cy, 5.5, 0.0, 2.0 * ACC_PI);
        cairo_set_source_rgb(cr, 0.88, 0.11, 0.14);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_set_line_width(cr, 2.0);
        cairo_stroke(cr);
    }
}

static void sync_slider_ui(AppState *st, int d1, int d2) {
    st->fan.block_fan_ui = true;
    gtk_range_set_value(GTK_RANGE(st->slider_f1), (double)d1);
    gtk_range_set_value(GTK_RANGE(st->slider_f2), (double)d2);
    char b[16];
    snprintf(b, sizeof(b), "%d%%", d1);
    gtk_label_set_text(GTK_LABEL(st->lbl_f1), b);
    snprintf(b, sizeof(b), "%d%%", d2);
    gtk_label_set_text(GTK_LABEL(st->lbl_f2), b);
    st->fan.block_fan_ui = false;
}

void fan_update_status_badge(AppState *st) {
    static int s_last_state = -1;
    int cur_state = (st->fan.has_direct_io && !st->fan.locked_down) ? 0
                  : (st->fan.locked_down ? 1 : 2);
    if (cur_state == s_last_state) return;
    s_last_state = cur_state;

    gtk_widget_remove_css_class(st->status_badge, "acc-ok");
    gtk_widget_remove_css_class(st->status_badge, "acc-warn");
    gtk_widget_remove_css_class(st->status_badge, "acc-lock");

    if (cur_state == 0) {
        gtk_label_set_text(GTK_LABEL(st->status_badge), "Connected");
        gtk_widget_add_css_class(st->status_badge, "acc-ok");
        gtk_widget_set_visible(st->unlock_btn, FALSE);
    } else if (cur_state == 1) {
        gtk_label_set_text(GTK_LABEL(st->status_badge), "Secure Boot");
        gtk_widget_add_css_class(st->status_badge, "acc-lock");
        gtk_button_set_label(GTK_BUTTON(st->unlock_btn), "Secure Boot Help");
        gtk_widget_set_visible(st->unlock_btn, TRUE);
    } else {
        gtk_label_set_text(GTK_LABEL(st->status_badge), "Read-Only");
        gtk_widget_add_css_class(st->status_badge, "acc-warn");
        gtk_button_set_label(GTK_BUTTON(st->unlock_btn), "Unlock Fans");
        gtk_widget_set_visible(st->unlock_btn, TRUE);
    }
}

static void update_mode_btns(AppState *st) {
    int active = (st->fan.mode == MODE_CURVE) ? 3 : (int)st->fan.mode;
    for (int i = 0; i < 4; i++) {
        if (i == active) gtk_widget_add_css_class(st->btn_mode[i], "acc-selected");
        else gtk_widget_remove_css_class(st->btn_mode[i], "acc-selected");
    }
    gtk_widget_set_visible(st->custom_panel, st->fan.mode == MODE_CUSTOM || st->fan.mode == MODE_CURVE);
}

void fan_set_mode(AppState *st, FanMode mode, bool user_action) {
    if (user_action && st->fan.locked_down) {
        acc_show_banner(st, "Secure Boot blocks raw EC access. Disable Secure Boot in BIOS (F2) to control fans.", true);
        return;
    }
    st->fan.mode = mode;
    update_mode_btns(st);

    if (mode == MODE_AUTO) {
        st->fan.ring_fill = 0;
        st->fan.ring_idx = 0;
        int hot = st->fan.tel.cpu > st->fan.tel.gpu ? st->fan.tel.cpu : st->fan.tel.gpu;
        int target = fan_calc_curve_duty(&st->fan, hot);
        if (target < 15) target = 0;
        st->fan.auto_duty = target;
        if (user_action && st->fan.has_direct_io)
            fan_write_speed(&st->fan, 0, target);
        sync_slider_ui(st, target, target);
    } else if (mode == MODE_MAX) {
        if (st->fan.has_direct_io && !fan_write_speed(&st->fan, 0, 100))
            acc_show_banner(st, "Failed to write fan speed to EC.", true);
        else
            acc_hide_banner(st);
        sync_slider_ui(st, 100, 100);
    } else if (mode == MODE_QUIET) {
        if (st->fan.has_direct_io && !fan_write_speed(&st->fan, 0, 0))
            acc_show_banner(st, "Failed to write fan speed to EC.", true);
        else
            acc_hide_banner(st);
        sync_slider_ui(st, 0, 0);
    } else if (mode == MODE_CUSTOM && user_action && st->fan.has_direct_io) {
        int val = (int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f1)));
        fan_write_speed(&st->fan, 0, val);
    }
}

void fan_do_reset(AppState *st) {
    if (st->fan.locked_down) {
        acc_show_banner(st, "Secure Boot blocks EC access. Disable Secure Boot in BIOS (F2) to reset.", true);
        return;
    }
    if (fan_write_reset(&st->fan)) {
        st->fan.mode = MODE_AUTO;
        update_mode_btns(st);
        acc_show_banner(st, "Fans restored to laptop EC firmware automatic control.", false);
    } else {
        acc_show_banner(st, "Could not reset EC firmware. Click Unlock Fans to grant permission.", true);
    }
}

static gboolean flush_fan_cb(gpointer data) {
    AppState *st = (AppState *)data;
    st->fan_write_id = 0;
    if (!st->fan.has_direct_io || st->fan.locked_down) return G_SOURCE_REMOVE;
    bool ok = st->pending_both
        ? fan_write_speed(&st->fan, 0, st->pending_f1)
        : (fan_write_speed(&st->fan, 1, st->pending_f1) && fan_write_speed(&st->fan, 2, st->pending_f2));
    if (!ok) acc_show_banner(st, "Failed writing fan speed to EC.", true);
    else acc_hide_banner(st);
    return G_SOURCE_REMOVE;
}

static void schedule_fan_write(AppState *st, bool both, int f1, int f2) {
    st->pending_both = both;
    st->pending_f1 = clamp_int(f1, 0, 100);
    st->pending_f2 = clamp_int(f2, 0, 100);
    if (st->fan_write_id != 0) g_source_remove(st->fan_write_id);
    st->fan_write_id = g_timeout_add(35, flush_fan_cb, st);
}

static const char *temp_text(int t) {
    if (t <= 0) return "Standby";
    if (t < 55) return "Optimal";
    if (t < 72) return "Normal";
    if (t < 84) return "Warm";
    return "High Load";
}

void fan_update_telemetry_ui(AppState *st) {
    FanState *fs = &st->fan;
    Telemetry prev = fs->tel;
    fs->tel = fan_poll_telemetry(fs);
    fan_update_status_badge(st);

    if (fs->tel.cpu != prev.cpu)
        gtk_label_set_text(GTK_LABEL(st->sub_cpu), temp_text(fs->tel.cpu));
    if (fs->tel.gpu != prev.gpu)
        gtk_label_set_text(GTK_LABEL(st->sub_gpu), temp_text(fs->tel.gpu));

    if (fs->tel.fan1_rpm != prev.fan1_rpm || fs->tel.fan1_duty != prev.fan1_duty) {
        char b1[32];
        if (fs->tel.fan1_rpm > 0) snprintf(b1, sizeof(b1), "%d RPM", fs->tel.fan1_rpm);
        else snprintf(b1, sizeof(b1), "%s", fs->tel.fan1_duty > 0 ? "Active" : "Standby");
        gtk_label_set_text(GTK_LABEL(st->sub_f1), b1);
    }
    if (fs->tel.fan2_rpm != prev.fan2_rpm || fs->tel.fan2_duty != prev.fan2_duty) {
        char b2[32];
        if (fs->tel.fan2_rpm > 0) snprintf(b2, sizeof(b2), "%d RPM", fs->tel.fan2_rpm);
        else snprintf(b2, sizeof(b2), "%s", fs->tel.fan2_duty > 0 ? "Active" : "Standby");
        gtk_label_set_text(GTK_LABEL(st->sub_f2), b2);
    }

    if (fs->hist_count < HISTORY_LEN) {
        fs->cpu_hist[fs->hist_count] = fs->tel.cpu;
        fs->gpu_hist[fs->hist_count] = fs->tel.gpu;
        fs->hist_count++;
    } else {
        memmove(fs->cpu_hist, fs->cpu_hist + 1, sizeof(int) * (HISTORY_LEN - 1));
        memmove(fs->gpu_hist, fs->gpu_hist + 1, sizeof(int) * (HISTORY_LEN - 1));
        fs->cpu_hist[HISTORY_LEN - 1] = fs->tel.cpu;
        fs->gpu_hist[HISTORY_LEN - 1] = fs->tel.gpu;
    }

    if ((fs->mode == MODE_AUTO || fs->mode == MODE_CURVE) && fs->tel.cpu > 0 && fs->has_direct_io && !fs->locked_down) {
        int hot = fs->tel.cpu > fs->tel.gpu ? fs->tel.cpu : fs->tel.gpu;
        fs->ring[fs->ring_idx] = hot;
        fs->ring_idx = (fs->ring_idx + 1) % 3;
        if (fs->ring_fill < 3) fs->ring_fill++;
        int sum = 0;
        for (int i = 0; i < fs->ring_fill; i++) sum += fs->ring[i];
        int avg = sum / fs->ring_fill;

        int target = fan_calc_curve_duty(fs, avg);
        if (target < 15) target = 0;
        int diff = target - fs->auto_duty;
        int next = fs->auto_duty;
        if (diff > 0) {
            int step = avg < 75 ? 2 : 5;
            next = (diff >= step) ? fs->auto_duty + step : target;
        } else if (diff < 0) {
            int step = avg < 75 ? 1 : 3;
            next = (-diff >= step) ? fs->auto_duty - step : target;
        }
        next = clamp_int(next, 0, 100);
        if (next != fs->auto_duty) {
            fs->auto_duty = next;
            fan_write_speed(fs, 0, next);
            sync_slider_ui(st, next, next);
        }
    }

    const char *page = st->stack ? gtk_stack_get_visible_child_name(GTK_STACK(st->stack)) : NULL;
    if (!page || strcmp(page, "fans") == 0) {
        if (fs->tel.cpu != prev.cpu)             gtk_widget_queue_draw(st->dial_cpu);
        if (fs->tel.gpu != prev.gpu)             gtk_widget_queue_draw(st->dial_gpu);
        if (fs->tel.fan1_duty != prev.fan1_duty) gtk_widget_queue_draw(st->dial_f1);
        if (fs->tel.fan2_duty != prev.fan2_duty) gtk_widget_queue_draw(st->dial_f2);
        gtk_widget_queue_draw(st->history_area);
    } else if (strcmp(page, "curve") == 0) {
        if (fs->tel.cpu != prev.cpu || fs->tel.gpu != prev.gpu ||
            fs->tel.fan1_duty != prev.fan1_duty || fs->tel.fan2_duty != prev.fan2_duty)
            gtk_widget_queue_draw(st->curve_area);
    }
}

void fan_on_unlock_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *st = (AppState *)data;
    if (st->fan.locked_down) {
        acc_show_banner(st, "UEFI Secure Boot blocks raw EC access (Kernel Lockdown). Tap F2 at boot -> set Supervisor Password (Acer) -> disable Secure Boot -> F10.", true);
        return;
    }
    if (!st->fan.has_cli) {
        acc_show_banner(st, "fan-control CLI binary not found in /usr/bin or /usr/local/bin.", true);
        return;
    }
    struct stat sb;
    if (strcmp(st->fan.cli_path, "/usr/bin/fan-control") != 0 &&
        strcmp(st->fan.cli_path, "/usr/local/bin/fan-control") != 0) {
        acc_show_banner(st, "Install the package to /usr/bin or /usr/local/bin before unlocking EC access.", true);
        return;
    }
    if (stat(st->fan.cli_path, &sb) != 0 || sb.st_uid != 0 || (sb.st_mode & 0022) != 0) {
        acc_show_banner(st, "Refusing to grant capability to non-root-owned or writable binary.", true);
        return;
    }
    char *argv[] = { "/usr/bin/pkexec", "/usr/sbin/setcap", "cap_sys_rawio+ep", st->fan.cli_path, NULL };
    if (run_cmd_capture(argv, NULL, 0) == 0) {
        acc_hide_banner(st);
        fan_update_telemetry_ui(st);
    } else {
        acc_show_banner(st, "Authorization canceled or failed.", true);
    }
}

static void on_mode_clicked(GtkButton *btn, gpointer d) {
    fan_set_mode((AppState *)d, (FanMode)GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "mode-id")), true);
}
static void on_preset_clicked(GtkButton *btn, gpointer d) {
    AppState *st = (AppState *)d;
    int val = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "preset-pct"));
    sync_slider_ui(st, val, val);
    schedule_fan_write(st, true, val, val);
}
static void on_reset_clicked(GtkButton *btn, gpointer d) { (void)btn; fan_do_reset((AppState *)d); }
static void on_link_toggled(GtkCheckButton *c, gpointer d) {
    AppState *st = (AppState *)d;
    st->fan.linked_fans = gtk_check_button_get_active(c);
    if (st->fan.linked_fans) {
        int v = (int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f1)));
        sync_slider_ui(st, v, v);
    }
}
static void on_slider_f1(GtkRange *r, gpointer d) {
    AppState *st = (AppState *)d;
    if (st->fan.block_fan_ui) return;
    int v1 = clamp_int((int)lround(gtk_range_get_value(r)), 0, 100);
    int v2 = st->fan.linked_fans ? v1 : clamp_int((int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f2))), 0, 100);
    sync_slider_ui(st, v1, v2);
    schedule_fan_write(st, st->fan.linked_fans, v1, v2);
}
static void on_slider_f2(GtkRange *r, gpointer d) {
    AppState *st = (AppState *)d;
    if (st->fan.block_fan_ui) return;
    int v2 = clamp_int((int)lround(gtk_range_get_value(r)), 0, 100);
    int v1 = st->fan.linked_fans ? v2 : clamp_int((int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f1))), 0, 100);
    sync_slider_ui(st, v1, v2);
    schedule_fan_write(st, st->fan.linked_fans, v1, v2);
}

static int cmp_pt(const void *a, const void *b) {
    return ((const CurvePoint *)a)->temp - ((const CurvePoint *)b)->temp;
}
static void read_spins(AppState *st) {
    for (int i = 0; i < CURVE_PTS; i++) {
        st->fan.curve[i].temp = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(st->spin_t[i]));
        st->fan.curve[i].duty = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(st->spin_d[i]));
    }
    qsort(st->fan.curve, CURVE_PTS, sizeof(CurvePoint), cmp_pt);
    gtk_widget_queue_draw(st->curve_area);
}
static void on_spin_changed(GtkSpinButton *s, gpointer d) { (void)s; read_spins((AppState *)d); }
static void load_preset(AppState *st, const CurvePoint pts[CURVE_PTS]) {
    for (int i = 0; i < CURVE_PTS; i++) {
        st->fan.curve[i] = pts[i];
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_t[i]), pts[i].temp);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_d[i]), pts[i].duty);
    }
    gtk_widget_queue_draw(st->curve_area);
}
static void on_silent(GtkButton *b, gpointer d) {
    (void)b;
    static const CurvePoint pts[CURVE_PTS] = { {55,0},{65,0},{75,30},{85,60},{90,85},{95,100} };
    load_preset((AppState *)d, pts);
}
static void on_balanced(GtkButton *b, gpointer d) {
    (void)b;
    static const CurvePoint pts[CURVE_PTS] = { {50,0},{58,20},{66,40},{74,60},{82,80},{88,100} };
    load_preset((AppState *)d, pts);
}
static void on_aggr(GtkButton *b, gpointer d) {
    (void)b;
    static const CurvePoint pts[CURVE_PTS] = { {40,20},{50,40},{60,60},{70,80},{80,95},{85,100} };
    load_preset((AppState *)d, pts);
}
static void on_apply_curve(GtkButton *b, gpointer d) {
    (void)b;
    AppState *st = (AppState *)d;
    read_spins(st);
    st->fan.mode = MODE_CURVE;
    update_mode_btns(st);
    acc_show_banner(st, "Custom dynamic fan curve activated.", false);
}

static GtkWidget *make_metric(const char *label, GtkWidget **out_dial, GtkWidget **out_sub,
                              GtkDrawingAreaDrawFunc fn, AppState *st) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(card, "acc-card");
    gtk_widget_set_hexpand(card, TRUE);

    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_add_css_class(lbl, "acc-small");
    gtk_widget_add_css_class(lbl, "acc-dim");

    GtkWidget *dial = gtk_drawing_area_new();
    gtk_widget_set_size_request(dial, 92, 92);
    gtk_widget_set_halign(dial, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(dial), fn, st, NULL);

    GtkWidget *sub = gtk_label_new("Standby");
    gtk_widget_add_css_class(sub, "acc-small");
    gtk_widget_add_css_class(sub, "acc-section-title");

    gtk_box_append(GTK_BOX(card), lbl);
    gtk_box_append(GTK_BOX(card), dial);
    gtk_box_append(GTK_BOX(card), sub);

    *out_dial = dial;
    *out_sub = sub;
    return card;
}

static GtkWidget *make_mode_btn(const char *title, const char *sub, int id, AppState *st) {
    GtkWidget *btn = gtk_button_new();
    gtk_widget_add_css_class(btn, "acc-btn");
    gtk_widget_set_hexpand(btn, TRUE);
    GtkWidget *vb = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *lt = gtk_label_new(title);
    gtk_widget_add_css_class(lt, "acc-section-title");
    GtkWidget *ls = gtk_label_new(sub);
    gtk_widget_add_css_class(ls, "acc-small");
    gtk_widget_add_css_class(ls, "acc-dim");
    gtk_box_append(GTK_BOX(vb), lt);
    gtk_box_append(GTK_BOX(vb), ls);
    gtk_button_set_child(GTK_BUTTON(btn), vb);
    g_object_set_data(G_OBJECT(btn), "mode-id", GINT_TO_POINTER(id));
    g_signal_connect(btn, "clicked", G_CALLBACK(on_mode_clicked), st);
    return btn;
}

GtkWidget *fan_build_dashboard_tab(AppState *st) {
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 12);

    GtkWidget *gauges = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(gauges), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(gauges), TRUE);
    gtk_grid_attach(GTK_GRID(gauges), make_metric("CPU TEMP", &st->dial_cpu, &st->sub_cpu, draw_cpu, st), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(gauges), make_metric("GPU TEMP", &st->dial_gpu, &st->sub_gpu, draw_gpu, st), 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(gauges), make_metric("CPU FAN",  &st->dial_f1,  &st->sub_f1,  draw_f1,  st), 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(gauges), make_metric("GPU FAN",  &st->dial_f2,  &st->sub_f2,  draw_f2,  st), 3, 0, 1, 1);
    gtk_box_append(GTK_BOX(box), gauges);

    GtkWidget *mcard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(mcard, "acc-card");
    GtkWidget *mhdr = gtk_label_new("Operating Mode");
    gtk_widget_add_css_class(mhdr, "acc-section-title");
    gtk_label_set_xalign(GTK_LABEL(mhdr), 0.0f);
    gtk_box_append(GTK_BOX(mcard), mhdr);

    GtkWidget *mg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(mg), 8);
    gtk_grid_set_column_spacing(GTK_GRID(mg), 8);
    gtk_grid_set_column_homogeneous(GTK_GRID(mg), TRUE);
    st->btn_mode[0] = make_mode_btn("Automatic", "Dynamic Thermal Curve",  MODE_AUTO, st);
    st->btn_mode[1] = make_mode_btn("Maximum",   "100% Full Cooling",      MODE_MAX, st);
    st->btn_mode[2] = make_mode_btn("Quiet",     "Silent Zero RPM (0%)",   MODE_QUIET, st);
    st->btn_mode[3] = make_mode_btn("Custom",    "Manual Sliders & Curve", MODE_CUSTOM, st);
    gtk_grid_attach(GTK_GRID(mg), st->btn_mode[0], 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(mg), st->btn_mode[1], 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(mg), st->btn_mode[2], 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(mg), st->btn_mode[3], 1, 1, 1, 1);
    gtk_box_append(GTK_BOX(mcard), mg);
    gtk_box_append(GTK_BOX(box), mcard);

    st->custom_panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(st->custom_panel, "acc-card");
    GtkWidget *presets = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(presets), TRUE);
    static const int pvals[] = { 25, 50, 75, 100 };
    static const char *plbls[] = { "25%", "50%", "75%", "100%" };
    for (int i = 0; i < 4; i++) {
        GtkWidget *pb = gtk_button_new_with_label(plbls[i]);
        g_object_set_data(G_OBJECT(pb), "preset-pct", GINT_TO_POINTER(pvals[i]));
        g_signal_connect(pb, "clicked", G_CALLBACK(on_preset_clicked), st);
        gtk_box_append(GTK_BOX(presets), pb);
    }
    GtkWidget *rb = gtk_button_new_with_label("Firmware Reset");
    g_signal_connect(rb, "clicked", G_CALLBACK(on_reset_clicked), st);
    gtk_box_append(GTK_BOX(presets), rb);
    gtk_box_append(GTK_BOX(st->custom_panel), presets);

    GtkWidget *sg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(sg), 6);
    gtk_grid_set_column_spacing(GTK_GRID(sg), 10);
    st->slider_f1 = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_scale_set_draw_value(GTK_SCALE(st->slider_f1), FALSE);
    gtk_widget_set_hexpand(st->slider_f1, TRUE);
    gtk_range_set_value(GTK_RANGE(st->slider_f1), 40);
    st->lbl_f1 = gtk_label_new("40%");
    gtk_widget_set_size_request(st->lbl_f1, 40, -1);

    st->slider_f2 = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_scale_set_draw_value(GTK_SCALE(st->slider_f2), FALSE);
    gtk_widget_set_hexpand(st->slider_f2, TRUE);
    gtk_range_set_value(GTK_RANGE(st->slider_f2), 40);
    st->lbl_f2 = gtk_label_new("40%");
    gtk_widget_set_size_request(st->lbl_f2, 40, -1);

    g_signal_connect(st->slider_f1, "value-changed", G_CALLBACK(on_slider_f1), st);
    g_signal_connect(st->slider_f2, "value-changed", G_CALLBACK(on_slider_f2), st);

    gtk_grid_attach(GTK_GRID(sg), gtk_label_new("CPU Fan"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(sg), st->slider_f1, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(sg), st->lbl_f1, 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(sg), gtk_label_new("GPU Fan"), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(sg), st->slider_f2, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(sg), st->lbl_f2, 2, 1, 1, 1);
    gtk_box_append(GTK_BOX(st->custom_panel), sg);

    st->chk_link = gtk_check_button_new_with_label("Link fans (sync CPU & GPU speed)");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(st->chk_link), TRUE);
    g_signal_connect(st->chk_link, "toggled", G_CALLBACK(on_link_toggled), st);
    gtk_box_append(GTK_BOX(st->custom_panel), st->chk_link);
    gtk_widget_set_visible(st->custom_panel, FALSE);
    gtk_box_append(GTK_BOX(box), st->custom_panel);

    GtkWidget *hcard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(hcard, "acc-card");
    gtk_widget_set_vexpand(hcard, TRUE);
    GtkWidget *hhdr = gtk_label_new("Live Temperature Trends (60s)");
    gtk_widget_add_css_class(hhdr, "acc-section-title");
    gtk_label_set_xalign(GTK_LABEL(hhdr), 0.0f);
    st->history_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->history_area, -1, 115);
    gtk_widget_set_vexpand(st->history_area, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->history_area), draw_history, st, NULL);
    gtk_box_append(GTK_BOX(hcard), hhdr);
    gtk_box_append(GTK_BOX(hcard), st->history_area);
    gtk_box_append(GTK_BOX(box), hcard);

    update_mode_btns(st);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), box);
    return scroll;
}

GtkWidget *fan_build_curve_tab(AppState *st) {
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 12);

    GtkWidget *ccard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(ccard, "acc-card");
    gtk_widget_set_vexpand(ccard, TRUE);
    st->curve_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->curve_area, -1, 180);
    gtk_widget_set_vexpand(st->curve_area, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->curve_area), draw_curve, st, NULL);
    gtk_box_append(GTK_BOX(ccard), st->curve_area);
    gtk_box_append(GTK_BOX(box), ccard);

    GtkWidget *pcard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(pcard, "acc-card");
    GtkWidget *pg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(pg), 6);
    gtk_grid_set_column_spacing(GTK_GRID(pg), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(pg), TRUE);
    gtk_grid_attach(GTK_GRID(pg), gtk_label_new("Trigger Temp (°C)"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pg), gtk_label_new("Fan Speed (%)"), 1, 0, 1, 1);
    for (int i = 0; i < CURVE_PTS; i++) {
        st->spin_t[i] = gtk_spin_button_new_with_range(20, 100, 1);
        st->spin_d[i] = gtk_spin_button_new_with_range(0, 100, 1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_t[i]), st->fan.curve[i].temp);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_d[i]), st->fan.curve[i].duty);
        g_signal_connect(st->spin_t[i], "value-changed", G_CALLBACK(on_spin_changed), st);
        g_signal_connect(st->spin_d[i], "value-changed", G_CALLBACK(on_spin_changed), st);
        gtk_grid_attach(GTK_GRID(pg), st->spin_t[i], 0, i + 1, 1, 1);
        gtk_grid_attach(GTK_GRID(pg), st->spin_d[i], 1, i + 1, 1, 1);
    }
    gtk_box_append(GTK_BOX(pcard), pg);

    GtkWidget *prow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(prow), TRUE);
    GtkWidget *bs = gtk_button_new_with_label("Silent");
    GtkWidget *bb = gtk_button_new_with_label("Balanced");
    GtkWidget *ba = gtk_button_new_with_label("Aggressive");
    GtkWidget *bap = gtk_button_new_with_label("Apply Curve");
    gtk_widget_add_css_class(bap, "suggested-action");
    g_signal_connect(bs, "clicked", G_CALLBACK(on_silent), st);
    g_signal_connect(bb, "clicked", G_CALLBACK(on_balanced), st);
    g_signal_connect(ba, "clicked", G_CALLBACK(on_aggr), st);
    g_signal_connect(bap, "clicked", G_CALLBACK(on_apply_curve), st);
    gtk_box_append(GTK_BOX(prow), bs);
    gtk_box_append(GTK_BOX(prow), bb);
    gtk_box_append(GTK_BOX(prow), ba);
    gtk_box_append(GTK_BOX(prow), bap);
    gtk_box_append(GTK_BOX(pcard), prow);
    gtk_box_append(GTK_BOX(box), pcard);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), box);
    return scroll;
}
