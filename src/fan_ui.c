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
    bool is_dark = acc_is_dark();

    double cx = width * 0.5;
    double cy = height * 0.5;
    double rad = (width < height ? width : height) * 0.5 - 8.0;
    if (rad < 12.0) rad = 12.0;

    double start = 0.75 * ACC_PI;
    double sweep = 1.5 * ACC_PI;

    cairo_set_line_width(cr, 6.0);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.14 : 0.10);
    cairo_arc(cr, cx, cy, rad, start, start + sweep);
    cairo_stroke(cr);

    double frac = is_temp ? (double)(value - 20) / 80.0 : (double)value / 100.0;
    if (frac < 0.0) frac = 0.0;
    if (frac > 1.0) frac = 1.0;

    double r, g, b;
    if (is_temp) {
        if (value < 55)      acc_semantic_color(ACC_COL_GREEN, is_dark, &r, &g, &b);
        else if (value < 75) acc_semantic_color(ACC_COL_AMBER, is_dark, &r, &g, &b);
        else                 acc_semantic_color(ACC_COL_RED,   is_dark, &r, &g, &b);
    } else {
        if (value < 50)      acc_semantic_color(ACC_COL_BLUE,  is_dark, &r, &g, &b);
        else if (value < 85) acc_semantic_color(ACC_COL_GREEN, is_dark, &r, &g, &b);
        else                 acc_semantic_color(ACC_COL_RED,   is_dark, &r, &g, &b);
    }
    cairo_set_source_rgb(cr, r, g, b);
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
    cairo_set_font_size(cr, 16.0);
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
    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    bool is_dark = acc_is_dark();

    double br, bg, bb, ar, ag, ab;
    acc_semantic_color(ACC_COL_BLUE,  is_dark, &br, &bg, &bb);
    acc_semantic_color(ACC_COL_AMBER, is_dark, &ar, &ag, &ab);

    double dash[] = { 4.0, 4.0 };
    cairo_set_dash(cr, dash, 2, 0.0);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.0);

    for (int t = 40; t <= 100; t += 20) {
        double y = h - ((double)t / 110.0) * h;
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.12 : 0.09);
        cairo_move_to(cr, 0.0, y);
        cairo_line_to(cr, (double)w, y);
        cairo_stroke(cr);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "%d°C", t);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.50 : 0.65);
        cairo_move_to(cr, 8.0, y - 3.0);
        cairo_show_text(cr, lbl);
    }
    cairo_set_dash(cr, NULL, 0, 0.0);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 10.5);
    cairo_set_source_rgb(cr, br, bg, bb);
    cairo_move_to(cr, w - 94.0, 15.0);
    cairo_show_text(cr, "CPU");
    cairo_set_source_rgb(cr, ar, ag, ab);
    cairo_move_to(cr, w - 50.0, 15.0);
    cairo_show_text(cr, "GPU");

    if (fs->hist_count < 2) return;

    double step_x = (double)(w - 16) / (double)(HISTORY_LEN - 1);
    const int *series[2] = { fs->gpu_hist, fs->cpu_hist };
    double cols[2][3] = { { ar, ag, ab }, { br, bg, bb } };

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
        cairo_pattern_add_color_stop_rgba(g, 0.0, cols[s][0], cols[s][1], cols[s][2], is_dark ? 0.20 : 0.14);
        cairo_pattern_add_color_stop_rgba(g, 1.0, cols[s][0], cols[s][1], cols[s][2], 0.0);
        cairo_set_source(cr, g);
        cairo_fill(cr);
        cairo_pattern_destroy(g);
    }
}

static void curve_geom(int w, int h, double *ml, double *mt, double *gw, double *gh) {
    *ml = 38.0;
    *mt = 22.0;
    *gw = (double)w - *ml - 18.0;
    *gh = (double)h - *mt - 24.0;
}

static void draw_curve(GtkDrawingArea *area, cairo_t *cr, int w, int h, gpointer data) {
    AppState *st = (AppState *)data;
    FanState *fs = &st->fan;
    GdkRGBA fg;
    gtk_widget_get_color(GTK_WIDGET(area), &fg);
    bool is_dark = acc_is_dark();

    double br, bg, bb, rr, rg, rb;
    acc_semantic_color(ACC_COL_BLUE, is_dark, &br, &bg, &bb);
    acc_semantic_color(ACC_COL_RED,  is_dark, &rr, &rg, &rb);

    double ml, mt, gw, gh;
    curve_geom(w, h, &ml, &mt, &gw, &gh);
    if (gw < 20.0 || gh < 20.0) return;

    double dash[] = { 3.0, 4.0 };
    cairo_set_dash(cr, dash, 2, 0.0);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.0);

    for (int d = 25; d <= 100; d += 25) {
        double y = mt + gh - ((double)d / 100.0) * gh;
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.14 : 0.10);
        cairo_move_to(cr, ml, y);
        cairo_line_to(cr, ml + gw, y);
        cairo_stroke(cr);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "%d%%", d);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.55 : 0.65);
        cairo_move_to(cr, 6.0, y + 3.0);
        cairo_show_text(cr, lbl);
    }
    for (int t = 30; t <= 90; t += 20) {
        double x = ml + ((double)t / 100.0) * gw;
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.14 : 0.10);
        cairo_move_to(cr, x, mt);
        cairo_line_to(cr, x, mt + gh);
        cairo_stroke(cr);
        char lbl[16];
        snprintf(lbl, sizeof(lbl), "%d°", t);
        cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, is_dark ? 0.55 : 0.65);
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
    cairo_set_source_rgb(cr, br, bg, bb);
    cairo_set_line_width(cr, 2.5);
    cairo_stroke_preserve(cr);
    double lx = ml + (clamp_int(fs->curve[CURVE_PTS - 1].temp, 0, 100) / 100.0) * gw;
    double fx = ml + (clamp_int(fs->curve[0].temp, 0, 100) / 100.0) * gw;
    cairo_line_to(cr, lx, mt + gh);
    cairo_line_to(cr, fx, mt + gh);
    cairo_close_path(cr);
    cairo_pattern_t *g = cairo_pattern_create_linear(0, mt, 0, mt + gh);
    cairo_pattern_add_color_stop_rgba(g, 0.0, br, bg, bb, is_dark ? 0.22 : 0.14);
    cairo_pattern_add_color_stop_rgba(g, 1.0, br, bg, bb, 0.0);
    cairo_set_source(cr, g);
    cairo_fill(cr);
    cairo_pattern_destroy(g);

    int active_pt = (fs->drag_curve_pt >= 0) ? fs->drag_curve_pt : fs->hover_curve_pt;
    for (int i = 0; i < CURVE_PTS; i++) {
        double px = ml + (clamp_int(fs->curve[i].temp, 0, 100) / 100.0) * gw;
        double py = mt + gh - (clamp_int(fs->curve[i].duty, 0, 100) / 100.0) * gh;
        bool is_act = (i == active_pt);
        if (is_act) {
            cairo_arc(cr, px, py, 10.5, 0.0, 2.0 * ACC_PI);
            cairo_set_source_rgba(cr, br, bg, bb, is_dark ? 0.28 : 0.20);
            cairo_fill(cr);
        }
        cairo_arc(cr, px, py, is_act ? 6.0 : 4.8, 0.0, 2.0 * ACC_PI);
        if (is_dark) cairo_set_source_rgb(cr, 0.20, 0.20, 0.22);
        else         cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, br, bg, bb);
        cairo_set_line_width(cr, is_act ? 2.6 : 2.0);
        cairo_stroke(cr);
    }

    int hot = fs->tel.cpu > fs->tel.gpu ? fs->tel.cpu : fs->tel.gpu;
    int duty = fs->tel.fan1_duty > fs->tel.fan2_duty ? fs->tel.fan1_duty : fs->tel.fan2_duty;
    if (hot > 0) {
        double cx = ml + (clamp_int(hot, 0, 100) / 100.0) * gw;
        double cy = mt + gh - (clamp_int(duty, 0, 100) / 100.0) * gh;
        cairo_arc(cr, cx, cy, 5.0, 0.0, 2.0 * ACC_PI);
        cairo_set_source_rgb(cr, rr, rg, rb);
        cairo_fill_preserve(cr);
        if (is_dark) cairo_set_source_rgb(cr, 0.20, 0.20, 0.22);
        else         cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_set_line_width(cr, 2.0);
        cairo_stroke(cr);
    }

    /* Live value pill above hovered or dragged point */
    if (active_pt >= 0 && active_pt < CURVE_PTS) {
        int pt_t = fs->curve[active_pt].temp;
        int pt_d = fs->curve[active_pt].duty;
        double px = ml + (clamp_int(pt_t, 0, 100) / 100.0) * gw;
        double py = mt + gh - (clamp_int(pt_d, 0, 100) / 100.0) * gh;
        char tip[32];
        snprintf(tip, sizeof(tip), "%d°C · %d%%", pt_t, pt_d);
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 10.5);
        cairo_text_extents_t ext;
        cairo_text_extents(cr, tip, &ext);
        double pw = ext.width + 14.0;
        double ph = 20.0;
        double bx = px - pw * 0.5;
        if (bx < ml) bx = ml;
        if (bx + pw > w - 6.0) bx = w - 6.0 - pw;
        double by = py - ph - 12.0;
        if (by < 2.0) by = py + 12.0;

        acc_rounded_rect(cr, bx, by, pw, ph, 6.0);
        cairo_set_source_rgba(cr, br, bg, bb, is_dark ? 0.92 : 0.94);
        cairo_fill(cr);
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        cairo_move_to(cr, bx + 7.0 - ext.x_bearing, by + (ph - ext.height) * 0.5 - ext.y_bearing);
        cairo_show_text(cr, tip);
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
    int cur_state = (st->fan.has_direct_io && !st->fan.locked_down) ? 0
                  : (st->fan.locked_down ? 1 : (st->fan.has_cli ? 2 : 3));
    if (cur_state == st->last_banner_state) return;
    st->last_banner_state = cur_state;

    if (cur_state == 0) {
        adw_banner_set_revealed(ADW_BANNER(st->banner), FALSE);
    } else if (cur_state == 1) {
        adw_banner_set_title(ADW_BANNER(st->banner), "Secure Boot blocks raw EC fan control");
        adw_banner_set_button_label(ADW_BANNER(st->banner), "Help");
        adw_banner_set_revealed(ADW_BANNER(st->banner), TRUE);
    } else if (cur_state == 2) {
        adw_banner_set_title(ADW_BANNER(st->banner), "EC fan control permission required");
        adw_banner_set_button_label(ADW_BANNER(st->banner), "Unlock");
        adw_banner_set_revealed(ADW_BANNER(st->banner), TRUE);
    } else {
        adw_banner_set_title(ADW_BANNER(st->banner), "Fan control helper not found on this system");
        adw_banner_set_button_label(ADW_BANNER(st->banner), NULL);
        adw_banner_set_revealed(ADW_BANNER(st->banner), TRUE);
    }
}

static void sync_mode_group(AppState *st) {
    const char *name = "auto";
    if (st->fan.mode == MODE_MAX) name = "max";
    else if (st->fan.mode == MODE_QUIET) name = "quiet";
    else if (st->fan.mode == MODE_CUSTOM || st->fan.mode == MODE_CURVE) name = "custom";

    st->fan.block_fan_ui = true;
    adw_toggle_group_set_active_name(ADW_TOGGLE_GROUP(st->fan_mode_group), name);
    st->fan.block_fan_ui = false;
    gtk_widget_set_visible(st->custom_group,
                           st->fan.mode == MODE_CUSTOM || st->fan.mode == MODE_CURVE);
}

void fan_set_mode(AppState *st, FanMode mode, bool user_action) {
    if (user_action && st->fan.locked_down) {
        acc_show_banner(st, "Disable Secure Boot in BIOS (F2) to control fans.", true);
        sync_mode_group(st);
        return;
    }
    st->fan.mode = mode;
    sync_mode_group(st);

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
        sync_slider_ui(st, 100, 100);
    } else if (mode == MODE_QUIET) {
        if (st->fan.has_direct_io && !fan_write_speed(&st->fan, 0, 0))
            acc_show_banner(st, "Failed to write fan speed to EC.", true);
        sync_slider_ui(st, 0, 0);
    } else if (mode == MODE_CUSTOM && user_action && st->fan.has_direct_io) {
        int val = (int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f1)));
        fan_write_speed(&st->fan, 0, val);
    }
}

void fan_do_reset(AppState *st) {
    if (st->fan.locked_down) {
        acc_show_banner(st, "Disable Secure Boot in BIOS (F2) to reset fans.", true);
        return;
    }
    if (fan_write_reset(&st->fan)) {
        st->fan.mode = MODE_AUTO;
        sync_mode_group(st);
        acc_show_banner(st, "Fans restored to firmware automatic control.", false);
    } else {
        acc_show_banner(st, "Could not reset EC firmware. Click Unlock to grant permission.", true);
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

    const char *page = st->stack ? adw_view_stack_get_visible_child_name(ADW_VIEW_STACK(st->stack)) : NULL;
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

void fan_on_unlock_clicked(AppState *st) {
    if (st->fan.locked_down) {
        acc_show_banner(st, "Tap F2 at boot, set Supervisor Password, disable Secure Boot, and press F10.", true);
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
        fan_update_telemetry_ui(st);
        acc_show_banner(st, "EC fan control unlocked.", false);
    } else {
        acc_show_banner(st, "Authorization canceled or failed.", true);
    }
}

static void on_mode_toggled(GObject *obj, GParamSpec *pspec, gpointer d) {
    (void)pspec;
    AppState *st = (AppState *)d;
    if (st->fan.block_fan_ui) return;
    const char *name = adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(obj));
    if (!name) return;
    if (strcmp(name, "auto") == 0)        fan_set_mode(st, MODE_AUTO, true);
    else if (strcmp(name, "max") == 0)    fan_set_mode(st, MODE_MAX, true);
    else if (strcmp(name, "quiet") == 0)  fan_set_mode(st, MODE_QUIET, true);
    else if (strcmp(name, "custom") == 0) fan_set_mode(st, MODE_CUSTOM, true);
}

static void on_preset_clicked(GtkButton *btn, gpointer d) {
    AppState *st = (AppState *)d;
    int val = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "preset-pct"));
    st->fan.mode = MODE_CUSTOM;
    sync_slider_ui(st, val, val);
    schedule_fan_write(st, true, val, val);
}
static void on_reset_row(AdwButtonRow *r, gpointer d) { (void)r; fan_do_reset((AppState *)d); }
static void on_link_switched(GObject *obj, GParamSpec *pspec, gpointer d) {
    (void)pspec;
    AppState *st = (AppState *)d;
    st->fan.linked_fans = adw_switch_row_get_active(ADW_SWITCH_ROW(obj));
    if (st->fan.linked_fans) {
        int v = (int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f1)));
        sync_slider_ui(st, v, v);
    }
}
static void on_slider_f1(GtkRange *r, gpointer d) {
    AppState *st = (AppState *)d;
    if (st->fan.block_fan_ui) return;
    st->fan.mode = MODE_CUSTOM;
    int v1 = clamp_int((int)lround(gtk_range_get_value(r)), 0, 100);
    int v2 = st->fan.linked_fans ? v1 : clamp_int((int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f2))), 0, 100);
    sync_slider_ui(st, v1, v2);
    schedule_fan_write(st, st->fan.linked_fans, v1, v2);
}
static void on_slider_f2(GtkRange *r, gpointer d) {
    AppState *st = (AppState *)d;
    if (st->fan.block_fan_ui) return;
    st->fan.mode = MODE_CUSTOM;
    int v2 = clamp_int((int)lround(gtk_range_get_value(r)), 0, 100);
    int v1 = st->fan.linked_fans ? v2 : clamp_int((int)lround(gtk_range_get_value(GTK_RANGE(st->slider_f1))), 0, 100);
    sync_slider_ui(st, v1, v2);
    schedule_fan_write(st, st->fan.linked_fans, v1, v2);
}

static int cmp_pt(const void *a, const void *b) {
    return ((const CurvePoint *)a)->temp - ((const CurvePoint *)b)->temp;
}
static void sync_curve_spins(AppState *st) {
    st->fan.block_curve_ui = true;
    for (int i = 0; i < CURVE_PTS; i++) {
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_t[i]), st->fan.curve[i].temp);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_d[i]), st->fan.curve[i].duty);
    }
    st->fan.block_curve_ui = false;
}
static void read_spins(AppState *st) {
    for (int i = 0; i < CURVE_PTS; i++) {
        st->fan.curve[i].temp = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(st->spin_t[i]));
        st->fan.curve[i].duty = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(st->spin_d[i]));
    }
    qsort(st->fan.curve, CURVE_PTS, sizeof(CurvePoint), cmp_pt);
    gtk_widget_queue_draw(st->curve_area);
}
static void on_spin_changed(GtkSpinButton *s, gpointer d) {
    (void)s;
    AppState *st = (AppState *)d;
    if (st->fan.block_curve_ui) return;
    read_spins(st);
}
static void load_preset(AppState *st, const CurvePoint pts[CURVE_PTS]) {
    for (int i = 0; i < CURVE_PTS; i++)
        st->fan.curve[i] = pts[i];
    sync_curve_spins(st);
    gtk_widget_queue_draw(st->curve_area);
}
static int find_curve_pt(AppState *st, double x, double y, double radius) {
    int w = gtk_widget_get_width(st->curve_area);
    int h = gtk_widget_get_height(st->curve_area);
    double ml, mt, gw, gh;
    curve_geom(w, h, &ml, &mt, &gw, &gh);
    if (gw < 20.0 || gh < 20.0) return -1;

    int best = -1;
    double best_d2 = radius * radius;
    for (int i = 0; i < CURVE_PTS; i++) {
        double px = ml + (clamp_int(st->fan.curve[i].temp, 0, 100) / 100.0) * gw;
        double py = mt + gh - (clamp_int(st->fan.curve[i].duty, 0, 100) / 100.0) * gh;
        double dx = x - px, dy = y - py;
        double d2 = dx * dx + dy * dy;
        if (d2 <= best_d2) { best_d2 = d2; best = i; }
    }
    return best;
}
static void on_curve_motion(GtkEventControllerMotion *ctrl, double x, double y, gpointer d) {
    (void)ctrl;
    AppState *st = (AppState *)d;
    if (st->fan.drag_curve_pt >= 0) return;
    int hit = find_curve_pt(st, x, y, 18.0);
    if (hit != st->fan.hover_curve_pt) {
        st->fan.hover_curve_pt = hit;
        gtk_widget_set_cursor_from_name(st->curve_area, hit >= 0 ? "grab" : NULL);
        gtk_widget_queue_draw(st->curve_area);
    }
}
static void on_curve_leave(GtkEventControllerMotion *ctrl, gpointer d) {
    (void)ctrl;
    AppState *st = (AppState *)d;
    if (st->fan.drag_curve_pt >= 0) return;
    if (st->fan.hover_curve_pt != -1) {
        st->fan.hover_curve_pt = -1;
        gtk_widget_set_cursor_from_name(st->curve_area, NULL);
        gtk_widget_queue_draw(st->curve_area);
    }
}
static void on_curve_drag_begin(GtkGestureDrag *g, double sx, double sy, gpointer d) {
    (void)g;
    AppState *st = (AppState *)d;
    int hit = find_curve_pt(st, sx, sy, 22.0);
    st->fan.drag_curve_pt = hit;
    if (hit >= 0) {
        st->fan.hover_curve_pt = hit;
        gtk_widget_set_cursor_from_name(st->curve_area, "grabbing");
        gtk_widget_queue_draw(st->curve_area);
    }
}
static void on_curve_drag_update(GtkGestureDrag *g, double ox, double oy, gpointer d) {
    AppState *st = (AppState *)d;
    int idx = st->fan.drag_curve_pt;
    if (idx < 0 || idx >= CURVE_PTS) return;

    double sx = 0.0, sy = 0.0;
    if (!gtk_gesture_drag_get_start_point(g, &sx, &sy)) return;
    int w = gtk_widget_get_width(st->curve_area);
    int h = gtk_widget_get_height(st->curve_area);
    double ml, mt, gw, gh;
    curve_geom(w, h, &ml, &mt, &gw, &gh);
    if (gw < 20.0 || gh < 20.0) return;

    int new_t = (int)lround(((sx + ox) - ml) / gw * 100.0);
    int new_d = (int)lround((mt + gh - (sy + oy)) / gh * 100.0);

    int lo_t = (idx > 0) ? (st->fan.curve[idx - 1].temp + 1) : 20;
    int hi_t = (idx < CURVE_PTS - 1) ? (st->fan.curve[idx + 1].temp - 1) : 100;
    if (lo_t > hi_t) lo_t = hi_t;
    new_t = clamp_int(new_t, lo_t, hi_t);
    new_d = clamp_int(new_d, 0, 100);

    if (new_t != st->fan.curve[idx].temp || new_d != st->fan.curve[idx].duty) {
        st->fan.curve[idx].temp = new_t;
        st->fan.curve[idx].duty = new_d;
        st->fan.block_curve_ui = true;
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_t[idx]), new_t);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_d[idx]), new_d);
        st->fan.block_curve_ui = false;
        gtk_widget_queue_draw(st->curve_area);
    }
}
static void on_curve_drag_end(GtkGestureDrag *g, double ox, double oy, gpointer d) {
    (void)ox; (void)oy;
    AppState *st = (AppState *)d;
    if (st->fan.drag_curve_pt < 0) return;
    double sx = 0.0, sy = 0.0;
    gtk_gesture_drag_get_start_point(g, &sx, &sy);
    st->fan.drag_curve_pt = -1;
    int hit = find_curve_pt(st, sx + ox, sy + oy, 18.0);
    st->fan.hover_curve_pt = hit;
    gtk_widget_set_cursor_from_name(st->curve_area, hit >= 0 ? "grab" : NULL);
    sync_curve_spins(st);
    gtk_widget_queue_draw(st->curve_area);
}
static void on_curve_preset_toggled(GObject *obj, GParamSpec *pspec, gpointer d) {
    (void)pspec;
    const char *name = adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(obj));
    if (!name) return;
    if (strcmp(name, "silent") == 0) {
        static const CurvePoint pts[CURVE_PTS] = { {55,0},{65,0},{75,30},{85,60},{90,85},{95,100} };
        load_preset((AppState *)d, pts);
    } else if (strcmp(name, "balanced") == 0) {
        static const CurvePoint pts[CURVE_PTS] = { {50,0},{58,20},{66,40},{74,60},{82,80},{88,100} };
        load_preset((AppState *)d, pts);
    } else if (strcmp(name, "aggressive") == 0) {
        static const CurvePoint pts[CURVE_PTS] = { {40,20},{50,40},{60,60},{70,80},{80,95},{85,100} };
        load_preset((AppState *)d, pts);
    }
}
static void on_apply_curve_row(AdwButtonRow *b, gpointer d) {
    (void)b;
    AppState *st = (AppState *)d;
    read_spins(st);
    st->fan.mode = MODE_CURVE;
    sync_mode_group(st);
    acc_show_banner(st, "Custom fan curve applied.", false);
}

static GtkWidget *make_metric(const char *label, GtkWidget **out_dial, GtkWidget **out_sub,
                              GtkDrawingAreaDrawFunc fn, AppState *st) {
    GtkWidget *col = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_hexpand(col, TRUE);
    gtk_widget_set_margin_top(col, 12);
    gtk_widget_set_margin_bottom(col, 12);

    GtkWidget *lbl = gtk_label_new(label);
    gtk_widget_add_css_class(lbl, "caption");
    gtk_widget_add_css_class(lbl, "dim-label");

    GtkWidget *dial = gtk_drawing_area_new();
    gtk_widget_set_size_request(dial, 86, 86);
    gtk_widget_set_halign(dial, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(dial), fn, st, NULL);

    GtkWidget *sub = gtk_label_new("Standby");
    gtk_widget_add_css_class(sub, "caption-heading");
    gtk_widget_add_css_class(sub, "numeric");

    gtk_box_append(GTK_BOX(col), lbl);
    gtk_box_append(GTK_BOX(col), dial);
    gtk_box_append(GTK_BOX(col), sub);

    *out_dial = dial;
    *out_sub = sub;
    return col;
}

static void add_toggle(GtkWidget *group, const char *name, const char *label) {
    AdwToggle *t = adw_toggle_new();
    adw_toggle_set_name(t, name);
    adw_toggle_set_label(t, label);
    adw_toggle_group_add(ADW_TOGGLE_GROUP(group), t);
}

GtkWidget *fan_build_dashboard_tab(AppState *st) {
    GtkWidget *page = adw_preferences_page_new();

    /* Group 1: Live dials in one clean Adwaita card */
    GtkWidget *g_tel = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_tel), "Thermals &amp; Fans");

    GtkWidget *dcard = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(dcard, "card");
    gtk_box_set_homogeneous(GTK_BOX(dcard), TRUE);
    gtk_box_append(GTK_BOX(dcard), make_metric("CPU TEMP", &st->dial_cpu, &st->sub_cpu, draw_cpu, st));
    gtk_box_append(GTK_BOX(dcard), make_metric("GPU TEMP", &st->dial_gpu, &st->sub_gpu, draw_gpu, st));
    gtk_box_append(GTK_BOX(dcard), make_metric("CPU FAN",  &st->dial_f1,  &st->sub_f1,  draw_f1,  st));
    gtk_box_append(GTK_BOX(dcard), make_metric("GPU FAN",  &st->dial_f2,  &st->sub_f2,  draw_f2,  st));
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_tel), dcard);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_tel));

    /* Group 2: Operating Mode (native AdwToggleGroup segmented pill) */
    GtkWidget *g_mode = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_mode), "Operating Mode");

    st->fan_mode_group = adw_toggle_group_new();
    adw_toggle_group_set_homogeneous(ADW_TOGGLE_GROUP(st->fan_mode_group), TRUE);
    add_toggle(st->fan_mode_group, "auto",   "Auto");
    add_toggle(st->fan_mode_group, "max",    "Max");
    add_toggle(st->fan_mode_group, "quiet",  "Quiet");
    add_toggle(st->fan_mode_group, "custom", "Custom");
    g_signal_connect(st->fan_mode_group, "notify::active-name", G_CALLBACK(on_mode_toggled), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_mode), st->fan_mode_group);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_mode));

    /* Group 3: Manual Controls (only visible in Custom / Curve mode) */
    st->custom_group = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(st->custom_group), "Manual Speed");

    st->row_link = adw_switch_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(st->row_link), "Link CPU &amp; GPU fans");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(st->row_link), "Keep both fans at the same speed");
    adw_switch_row_set_active(ADW_SWITCH_ROW(st->row_link), TRUE);
    g_signal_connect(st->row_link, "notify::active", G_CALLBACK(on_link_switched), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->custom_group), st->row_link);

    GtkWidget *row_f1 = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row_f1), "CPU Fan");
    st->slider_f1 = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_scale_set_draw_value(GTK_SCALE(st->slider_f1), FALSE);
    gtk_widget_set_size_request(st->slider_f1, 200, -1);
    gtk_widget_set_valign(st->slider_f1, GTK_ALIGN_CENTER);
    gtk_range_set_value(GTK_RANGE(st->slider_f1), 40);
    st->lbl_f1 = gtk_label_new("40%");
    gtk_widget_add_css_class(st->lbl_f1, "numeric");
    gtk_widget_set_size_request(st->lbl_f1, 42, -1);
    g_signal_connect(st->slider_f1, "value-changed", G_CALLBACK(on_slider_f1), st);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_f1), st->slider_f1);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_f1), st->lbl_f1);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->custom_group), row_f1);

    GtkWidget *row_f2 = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row_f2), "GPU Fan");
    st->slider_f2 = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 100, 1);
    gtk_scale_set_draw_value(GTK_SCALE(st->slider_f2), FALSE);
    gtk_widget_set_size_request(st->slider_f2, 200, -1);
    gtk_widget_set_valign(st->slider_f2, GTK_ALIGN_CENTER);
    gtk_range_set_value(GTK_RANGE(st->slider_f2), 40);
    st->lbl_f2 = gtk_label_new("40%");
    gtk_widget_add_css_class(st->lbl_f2, "numeric");
    gtk_widget_set_size_request(st->lbl_f2, 42, -1);
    g_signal_connect(st->slider_f2, "value-changed", G_CALLBACK(on_slider_f2), st);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_f2), st->slider_f2);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_f2), st->lbl_f2);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->custom_group), row_f2);

    GtkWidget *row_presets = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row_presets), "Quick presets");
    GtkWidget *pb_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(pb_box, "linked");
    gtk_widget_set_valign(pb_box, GTK_ALIGN_CENTER);
    static const int pvals[] = { 25, 50, 75, 100 };
    static const char *plbls[] = { "25%", "50%", "75%", "100%" };
    for (int i = 0; i < 4; i++) {
        GtkWidget *pb = gtk_button_new_with_label(plbls[i]);
        g_object_set_data(G_OBJECT(pb), "preset-pct", GINT_TO_POINTER(pvals[i]));
        g_signal_connect(pb, "clicked", G_CALLBACK(on_preset_clicked), st);
        gtk_box_append(GTK_BOX(pb_box), pb);
    }
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_presets), pb_box);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->custom_group), row_presets);

    GtkWidget *btn_reset = adw_button_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(btn_reset), "Reset to Firmware Auto");
    g_signal_connect(btn_reset, "activated", G_CALLBACK(on_reset_row), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->custom_group), btn_reset);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(st->custom_group));

    /* Group 4: Live 60s Trend Chart */
    GtkWidget *g_hist = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_hist), "Temperature History (60s)");
    GtkWidget *hcard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(hcard, "card");
    gtk_widget_set_overflow(hcard, GTK_OVERFLOW_HIDDEN);
    st->history_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->history_area, -1, 145);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->history_area), draw_history, st, NULL);
    gtk_box_append(GTK_BOX(hcard), st->history_area);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_hist), hcard);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_hist));

    sync_mode_group(st);
    return page;
}

GtkWidget *fan_build_curve_tab(AppState *st) {
    GtkWidget *page = adw_preferences_page_new();

    GtkWidget *g_plot = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_plot), "Fan Curve");
    adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(g_plot), "Drag any dot to adjust temperature and fan speed");

    GtkWidget *ccard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(ccard, "card");
    gtk_widget_set_overflow(ccard, GTK_OVERFLOW_HIDDEN);
    st->curve_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->curve_area, -1, 205);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->curve_area), draw_curve, st, NULL);

    GtkEventController *motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "motion", G_CALLBACK(on_curve_motion), st);
    g_signal_connect(motion, "leave",  G_CALLBACK(on_curve_leave),  st);
    gtk_widget_add_controller(st->curve_area, motion);

    GtkGesture *drag = gtk_gesture_drag_new();
    g_signal_connect(drag, "drag-begin",  G_CALLBACK(on_curve_drag_begin),  st);
    g_signal_connect(drag, "drag-update", G_CALLBACK(on_curve_drag_update), st);
    g_signal_connect(drag, "drag-end",    G_CALLBACK(on_curve_drag_end),    st);
    gtk_widget_add_controller(st->curve_area, GTK_EVENT_CONTROLLER(drag));

    gtk_box_append(GTK_BOX(ccard), st->curve_area);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_plot), ccard);

    GtkWidget *preset_grp = adw_toggle_group_new();
    gtk_widget_set_margin_top(preset_grp, 10);
    adw_toggle_group_set_homogeneous(ADW_TOGGLE_GROUP(preset_grp), TRUE);
    add_toggle(preset_grp, "silent",     "Silent");
    add_toggle(preset_grp, "balanced",   "Balanced");
    add_toggle(preset_grp, "aggressive", "Aggressive");
    adw_toggle_group_set_active_name(ADW_TOGGLE_GROUP(preset_grp), "balanced");
    g_signal_connect(preset_grp, "notify::active-name", G_CALLBACK(on_curve_preset_toggled), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_plot), preset_grp);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_plot));

    GtkWidget *g_pts = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_pts), "Curve Points");
    adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(g_pts), "Trigger temperature (°C) and target fan speed (%)");

    for (int i = 0; i < CURVE_PTS; i++) {
        char lbl[24];
        snprintf(lbl, sizeof(lbl), "Point %d", i + 1);
        GtkWidget *row = adw_action_row_new();
        adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row), lbl);

        st->spin_t[i] = gtk_spin_button_new_with_range(20, 100, 1);
        st->spin_d[i] = gtk_spin_button_new_with_range(0, 100, 1);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_t[i]), st->fan.curve[i].temp);
        gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->spin_d[i]), st->fan.curve[i].duty);
        gtk_widget_set_valign(st->spin_t[i], GTK_ALIGN_CENTER);
        gtk_widget_set_valign(st->spin_d[i], GTK_ALIGN_CENTER);
        g_signal_connect(st->spin_t[i], "value-changed", G_CALLBACK(on_spin_changed), st);
        g_signal_connect(st->spin_d[i], "value-changed", G_CALLBACK(on_spin_changed), st);

        GtkWidget *u1 = gtk_label_new("°C");
        gtk_widget_add_css_class(u1, "dim-label");
        GtkWidget *u2 = gtk_label_new("%");
        gtk_widget_add_css_class(u2, "dim-label");

        adw_action_row_add_suffix(ADW_ACTION_ROW(row), st->spin_t[i]);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), u1);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), st->spin_d[i]);
        adw_action_row_add_suffix(ADW_ACTION_ROW(row), u2);
        adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_pts), row);
    }

    GtkWidget *btn_apply = adw_button_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(btn_apply), "Apply Curve");
    gtk_widget_add_css_class(btn_apply, "suggested-action");
    g_signal_connect(btn_apply, "activated", G_CALLBACK(on_apply_curve_row), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_pts), btn_apply);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_pts));

    return page;
}
