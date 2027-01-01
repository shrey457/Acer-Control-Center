#include "app.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    const char *label;
    double units;
} KeyCap;

static const KeyCap KB_ROW_0[] = {
    {"Esc",1.2},{"F1",1.0},{"F2",1.0},{"F3",1.0},{"F4",1.0},{"F5",1.0},{"F6",1.0},
    {"F7",1.0},{"F8",1.0},{"F9",1.0},{"F10",1.0},{"F11",1.0},{"F12",1.0},{"Del",1.2}
};
static const KeyCap KB_ROW_1[] = {
    {"~",1.0},{"1",1.0},{"2",1.0},{"3",1.0},{"4",1.0},{"5",1.0},{"6",1.0},
    {"7",1.0},{"8",1.0},{"9",1.0},{"0",1.0},{"-",1.0},{"+",1.0},{"Bksp",1.8}
};
static const KeyCap KB_ROW_2[] = {
    {"Tab",1.5},{"Q",1.0},{"W",1.0},{"E",1.0},{"R",1.0},{"T",1.0},{"Y",1.0},
    {"U",1.0},{"I",1.0},{"O",1.0},{"P",1.0},{"[",1.0},{"]",1.0},{"\\",1.3}
};
static const KeyCap KB_ROW_3[] = {
    {"Caps",1.7},{"A",1.0},{"S",1.0},{"D",1.0},{"F",1.0},{"G",1.0},{"H",1.0},
    {"J",1.0},{"K",1.0},{"L",1.0},{";",1.0},{"'",1.0},{"Enter",2.1}
};
static const KeyCap KB_ROW_4[] = {
    {"Shift",2.2},{"Z",1.0},{"X",1.0},{"C",1.0},{"V",1.0},{"B",1.0},{"N",1.0},
    {"M",1.0},{",",1.0},{".",1.0},{"/",1.0},{"Shift",2.6}
};
static const KeyCap KB_ROW_5[] = {
    {"Ctrl",1.3},{"Fn",1.1},{"Super",1.1},{"Alt",1.2},{"—",6.2},
    {"Alt",1.2},{"Ctrl",1.3},{"__L",1.0},{"__UD",1.0},{"__R",1.0}
};

typedef struct {
    const KeyCap *keys;
    size_t count;
} KeyRow;

static const KeyRow KB_ROWS[] = {
    { KB_ROW_0, sizeof(KB_ROW_0) / sizeof(KB_ROW_0[0]) },
    { KB_ROW_1, sizeof(KB_ROW_1) / sizeof(KB_ROW_1[0]) },
    { KB_ROW_2, sizeof(KB_ROW_2) / sizeof(KB_ROW_2[0]) },
    { KB_ROW_3, sizeof(KB_ROW_3) / sizeof(KB_ROW_3[0]) },
    { KB_ROW_4, sizeof(KB_ROW_4) / sizeof(KB_ROW_4[0]) },
    { KB_ROW_5, sizeof(KB_ROW_5) / sizeof(KB_ROW_5[0]) },
};

static void draw_keyboard(GtkDrawingArea *area, cairo_t *cr, int width, int height, gpointer data) {
    (void)area;
    AppState *st = (AppState *)data;
    bool is_dark = acc_is_dark();

    const double ratio = 3.0;
    double avail_w = width > 12 ? (double)(width - 12) : 100.0;
    double avail_h = height > 10 ? (double)(height - 10) : 60.0;
    double kb_w, kb_h;
    if (avail_w / avail_h > ratio) {
        kb_h = avail_h;
        kb_w = kb_h * ratio;
    } else {
        kb_w = avail_w;
        kb_h = kb_w / ratio;
    }

    double kb_x = ((double)width - kb_w) * 0.5;
    double kb_y = ((double)height - kb_h) * 0.5;
    double brt = (double)st->cur_brightness / 255.0;
    double cr_c = (double)st->cur_r / 255.0;
    double cg_c = (double)st->cur_g / 255.0;
    double cb_c = (double)st->cur_b / 255.0;

    if (!is_dark) {
        acc_rounded_rect(cr, kb_x, kb_y + 4.0, kb_w, kb_h - 2.0, 11.0);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.14);
        cairo_fill(cr);
    }

    acc_rounded_rect(cr, kb_x, kb_y + 3.0, kb_w, kb_h - 3.0, 10.0);
    if (is_dark) cairo_set_source_rgb(cr, 0.16, 0.16, 0.19);
    else         cairo_set_source_rgb(cr, 0.18, 0.18, 0.21);
    cairo_fill(cr);

    acc_rounded_rect(cr, kb_x, kb_y, kb_w, kb_h - 4.0, 10.0);
    if (is_dark) cairo_set_source_rgb(cr, 0.27, 0.27, 0.30);
    else         cairo_set_source_rgb(cr, 0.28, 0.28, 0.31);
    cairo_fill(cr);

    /* Subtle rim highlight so the deck feels crisp on both light and dark surfaces */
    acc_rounded_rect(cr, kb_x + 0.5, kb_y + 0.5, kb_w - 1.0, kb_h - 5.0, 9.5);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, is_dark ? 0.10 : 0.14);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    if (brt > 0.01) {
        cairo_save(cr);
        acc_rounded_rect(cr, kb_x + 4.0, kb_y + 4.0, kb_w - 8.0, kb_h - 12.0, 7.0);
        cairo_clip(cr);
        cairo_pattern_t *pat = cairo_pattern_create_radial(
            kb_x + kb_w * 0.5, kb_y + kb_h * 0.5, 4.0,
            kb_x + kb_w * 0.5, kb_y + kb_h * 0.5, kb_w * 0.56);
        cairo_pattern_add_color_stop_rgba(pat, 0.0, cr_c, cg_c, cb_c, 0.50 * brt);
        cairo_pattern_add_color_stop_rgba(pat, 0.7, cr_c, cg_c, cb_c, 0.24 * brt);
        cairo_pattern_add_color_stop_rgba(pat, 1.0, cr_c, cg_c, cb_c, 0.0);
        cairo_set_source(cr, pat);
        cairo_paint(cr);
        cairo_pattern_destroy(pat);
        cairo_restore(cr);
    }

    const double pad = 7.0, gap = 3.0;
    const size_t nrows = sizeof(KB_ROWS) / sizeof(KB_ROWS[0]);
    double inner_w = kb_w - 2.0 * pad;
    double inner_h = (kb_h - 4.0) - 2.0 * pad;
    double row_h = (inner_h - (double)(nrows - 1) * gap) / (double)nrows;

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    double fsize = row_h * 0.30;
    if (fsize < 7.0) fsize = 7.0;
    cairo_set_font_size(cr, fsize);

    for (size_t ri = 0; ri < nrows; ri++) {
        double total_units = 0.0;
        for (size_t ki = 0; ki < KB_ROWS[ri].count; ki++)
            total_units += KB_ROWS[ri].keys[ki].units;

        double gaps = (double)(KB_ROWS[ri].count - 1) * gap;
        double unit_w = (inner_w - gaps) / total_units;
        double x = kb_x + pad;
        double y = kb_y + pad + (double)ri * (row_h + gap);

        for (size_t ki = 0; ki < KB_ROWS[ri].count; ki++) {
            double kw = KB_ROWS[ri].keys[ki].units * unit_w;
            if (brt > 0.01) {
                acc_rounded_rect(cr, x - 0.9, y - 0.9, kw + 1.8, row_h + 1.8, 3.8);
                cairo_set_source_rgba(cr, cr_c, cg_c, cb_c, 0.88 * brt);
                cairo_fill(cr);
            }
            acc_rounded_rect(cr, x, y, kw, row_h, 3.2);
            cairo_set_source_rgb(cr, 0.14, 0.12, 0.19);
            cairo_fill(cr);
            acc_rounded_rect(cr, x, y, kw, row_h - 1.5, 3.0);
            cairo_set_source_rgb(cr, 0.24, 0.22, 0.27);
            cairo_fill(cr);

            const char *lbl = KB_ROWS[ri].keys[ki].label;
            double cy = y + (row_h - 1.5) * 0.5;
            double cx = x + kw * 0.5;
            double s = row_h * 0.14;
            cairo_set_source_rgba(cr, 0.92, 0.92, 0.94, 0.72);
            if (strcmp(lbl, "__L") == 0) {
                cairo_move_to(cr, cx - s, cy);
                cairo_line_to(cr, cx + s * 0.8, cy - s);
                cairo_line_to(cr, cx + s * 0.8, cy + s);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else if (strcmp(lbl, "__R") == 0) {
                cairo_move_to(cr, cx + s, cy);
                cairo_line_to(cr, cx - s * 0.8, cy - s);
                cairo_line_to(cr, cx - s * 0.8, cy + s);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else if (strcmp(lbl, "__UD") == 0) {
                cairo_move_to(cr, cx, cy - s * 1.45);
                cairo_line_to(cr, cx - s * 0.9, cy - s * 0.25);
                cairo_line_to(cr, cx + s * 0.9, cy - s * 0.25);
                cairo_close_path(cr);
                cairo_move_to(cr, cx, cy + s * 1.45);
                cairo_line_to(cr, cx - s * 0.9, cy + s * 0.25);
                cairo_line_to(cr, cx + s * 0.9, cy + s * 0.25);
                cairo_close_path(cr);
                cairo_fill(cr);
            } else {
                cairo_text_extents_t ext;
                cairo_text_extents(cr, lbl, &ext);
                cairo_move_to(cr, x + (kw - ext.width) * 0.5 - ext.x_bearing,
                              y + ((row_h - 1.5) - ext.height) * 0.5 - ext.y_bearing);
                cairo_show_text(cr, lbl);
            }
            x += kw + gap;
        }
    }
}

static void update_kbd_labels(AppState *st) {
    char pct[16];
    snprintf(pct, sizeof(pct), "%d%%", (st->cur_brightness * 100 + 127) / 255);
    gtk_label_set_text(GTK_LABEL(st->kbd_brt_label), pct);

    st->block_kbd_ui = true;
    adw_switch_row_set_active(ADW_SWITCH_ROW(st->kbd_power_row), st->cur_brightness > 0);
    st->block_kbd_ui = false;

    const char *name = kbd_find_color_name(st->cur_r, st->cur_g, st->cur_b);
    GtkWidget *hdr = adw_preferences_group_get_header_suffix(ADW_PREFERENCES_GROUP(st->kbd_color_group));
    if (hdr && GTK_IS_LABEL(hdr)) {
        if (name) {
            gtk_label_set_text(GTK_LABEL(hdr), name);
        } else {
            char hex[16];
            snprintf(hex, sizeof(hex), "#%02X%02X%02X", st->cur_r, st->cur_g, st->cur_b);
            gtk_label_set_text(GTK_LABEL(hdr), hex);
        }
    }
    for (size_t i = 0; i < 15; i++) {
        bool sel = (CLEVO_COLORS[i].r == st->cur_r &&
                    CLEVO_COLORS[i].g == st->cur_g &&
                    CLEVO_COLORS[i].b == st->cur_b);
        if (sel) gtk_widget_add_css_class(st->kbd_color_btns[i], "acc-selected");
        else     gtk_widget_remove_css_class(st->kbd_color_btns[i], "acc-selected");
    }
    gtk_widget_queue_draw(st->kbd_canvas);
}

static void show_kbd_err(AppState *st, int err) {
    char msg[160];
    if (err == EACCES || err == EPERM)
        snprintf(msg, sizeof(msg), "Permission denied writing keyboard sysfs.");
    else if (err == ENODEV)
        snprintf(msg, sizeof(msg), "No Clevo backlight device found.");
    else
        snprintf(msg, sizeof(msg), "Keyboard write failed: %s", strerror(err ? err : EIO));
    acc_show_banner(st, msg, true);
}

static gboolean flush_kbd_cb(gpointer d) {
    AppState *st = (AppState *)d;
    st->kbd_write_id = 0;
    if (!kbd_set_brightness(&st->kbd, st->pending_kbd_brt))
        show_kbd_err(st, st->kbd.last_err);
    return G_SOURCE_REMOVE;
}

static void apply_kbd_brt(AppState *st, int val, bool immediate) {
    val = clamp_int(val, 0, 255);
    st->cur_brightness = val;
    if (val > 0) st->saved_brightness = val;

    st->block_kbd_ui = true;
    gtk_range_set_value(GTK_RANGE(st->kbd_slider), (double)val);
    st->block_kbd_ui = false;
    update_kbd_labels(st);

    if (immediate) {
        if (st->kbd_write_id != 0) { g_source_remove(st->kbd_write_id); st->kbd_write_id = 0; }
        if (!kbd_set_brightness(&st->kbd, val)) show_kbd_err(st, st->kbd.last_err);
    } else {
        st->pending_kbd_brt = val;
        if (st->kbd_write_id != 0) g_source_remove(st->kbd_write_id);
        st->kbd_write_id = g_timeout_add(30, flush_kbd_cb, st);
    }
}

static void apply_color_idx(AppState *st, size_t idx) {
    if (idx >= 15) return;
    const ClevoColor *c = &CLEVO_COLORS[idx];
    if (c->r == st->cur_r && c->g == st->cur_g && c->b == st->cur_b) return;
    st->cur_r = c->r; st->cur_g = c->g; st->cur_b = c->b;
    update_kbd_labels(st);
    if (!kbd_set_color(&st->kbd, c->r, c->g, c->b)) show_kbd_err(st, st->kbd.last_err);
}

void kbd_sync_from_hardware(AppState *st) {
    int hb = st->cur_brightness;
    uint8_t hr = st->cur_r, hg = st->cur_g, hbl = st->cur_b;
    bool got_b = kbd_get_brightness(&st->kbd, &hb);
    bool got_c = kbd_get_color(&st->kbd, &hr, &hg, &hbl);
    bool ch = false;
    if (got_b && hb != st->cur_brightness) {
        st->cur_brightness = hb;
        if (hb > 0) st->saved_brightness = hb;
        st->block_kbd_ui = true;
        gtk_range_set_value(GTK_RANGE(st->kbd_slider), (double)hb);
        st->block_kbd_ui = false;
        ch = true;
    }
    if (got_c && (hr != st->cur_r || hg != st->cur_g || hbl != st->cur_b)) {
        st->cur_r = hr; st->cur_g = hg; st->cur_b = hbl;
        ch = true;
    }
    if (ch) update_kbd_labels(st);
}

static void on_kbd_power_switch(GObject *obj, GParamSpec *pspec, gpointer d) {
    (void)pspec;
    AppState *st = (AppState *)d;
    if (st->block_kbd_ui) return;
    bool on = adw_switch_row_get_active(ADW_SWITCH_ROW(obj));
    if (!on) {
        if (st->cur_brightness > 0) st->saved_brightness = st->cur_brightness;
        apply_kbd_brt(st, 0, true);
    } else {
        apply_kbd_brt(st, st->saved_brightness > 0 ? st->saved_brightness : 255, true);
    }
}

static void on_kbd_preset(GtkButton *b, gpointer d) {
    apply_kbd_brt((AppState *)d, GPOINTER_TO_INT(g_object_get_data(G_OBJECT(b), "preset-val")), true);
}
static void on_kbd_color(GtkButton *b, gpointer d) {
    apply_color_idx((AppState *)d, (size_t)GPOINTER_TO_UINT(g_object_get_data(G_OBJECT(b), "color-idx")));
}
static void on_kbd_slider(GtkRange *r, gpointer d) {
    AppState *st = (AppState *)d;
    if (st->block_kbd_ui) return;
    apply_kbd_brt(st, (int)lround(gtk_range_get_value(r)), false);
}

static void on_file_changed(GFileMonitor *m, GFile *f, GFile *o, GFileMonitorEvent e, gpointer d) {
    (void)m; (void)f; (void)o; (void)e;
    AppState *st = (AppState *)d;
    if (st->kbd_write_id == 0) kbd_sync_from_hardware(st);
}

void kbd_attach_monitors(AppState *st) {
    if (st->kbd.rgb_count > 0) {
        char p[PATH_CAP + 32];
        snprintf(p, sizeof(p), "%s/brightness", st->kbd.rgb_zones[0]);
        GFile *fb = g_file_new_for_path(p);
        st->mon_brt = g_file_monitor_file(fb, G_FILE_MONITOR_NONE, NULL, NULL);
        if (st->mon_brt) g_signal_connect(st->mon_brt, "changed", G_CALLBACK(on_file_changed), st);
        g_object_unref(fb);

        snprintf(p, sizeof(p), "%s/multi_intensity", st->kbd.rgb_zones[0]);
        GFile *fc = g_file_new_for_path(p);
        st->mon_col = g_file_monitor_file(fc, G_FILE_MONITOR_NONE, NULL, NULL);
        if (st->mon_col) g_signal_connect(st->mon_col, "changed", G_CALLBACK(on_file_changed), st);
        g_object_unref(fc);
    }
}

GtkWidget *kbd_build_tab(AppState *st) {
    GtkWidget *page = adw_preferences_page_new();

    /* Group 1: Keyboard deck preview (no redundant outer card box) */
    GtkWidget *g_prev = adw_preferences_group_new();
    st->kbd_canvas = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->kbd_canvas, -1, 148);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->kbd_canvas), draw_keyboard, st, NULL);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_prev), st->kbd_canvas);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_prev));

    /* Group 2: Backlight controls */
    GtkWidget *g_brt = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_brt), "Backlight");
    bool mod_ok = kbd_is_module_loaded();

    bool has_dev = kbd_has_device(&st->kbd);
    st->kbd_power_row = adw_switch_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(st->kbd_power_row), "Keyboard Backlight");
    adw_action_row_set_subtitle(ADW_ACTION_ROW(st->kbd_power_row),
        has_dev ? "Stays on when you close the app"
                : (mod_ok ? "No keyboard backlight device found" : "Keyboard driver is not loaded"));
    adw_switch_row_set_active(ADW_SWITCH_ROW(st->kbd_power_row), st->cur_brightness > 0);
    gtk_widget_set_sensitive(st->kbd_power_row, has_dev);
    g_signal_connect(st->kbd_power_row, "notify::active", G_CALLBACK(on_kbd_power_switch), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_brt), st->kbd_power_row);

    GtkWidget *row_s = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row_s), "Brightness");
    st->kbd_slider = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0, 255, 1);
    gtk_scale_set_draw_value(GTK_SCALE(st->kbd_slider), FALSE);
    gtk_widget_set_size_request(st->kbd_slider, 210, -1);
    gtk_widget_set_valign(st->kbd_slider, GTK_ALIGN_CENTER);
    gtk_range_set_value(GTK_RANGE(st->kbd_slider), (double)st->cur_brightness);
    gtk_widget_set_sensitive(row_s, has_dev);
    g_signal_connect(st->kbd_slider, "value-changed", G_CALLBACK(on_kbd_slider), st);
    st->kbd_brt_label = gtk_label_new("100%");
    gtk_widget_add_css_class(st->kbd_brt_label, "numeric");
    gtk_widget_set_size_request(st->kbd_brt_label, 44, -1);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_s), st->kbd_slider);
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_s), st->kbd_brt_label);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_brt), row_s);

    GtkWidget *row_p = adw_action_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(row_p), "Presets");
    GtkWidget *pbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(pbox, "linked");
    gtk_widget_set_valign(pbox, GTK_ALIGN_CENTER);
    static const struct { const char *lbl; int val; } p[] = {
        { "25%", 64 }, { "50%", 128 }, { "75%", 192 }, { "100%", 255 }
    };
    for (int i = 0; i < 4; i++) {
        GtkWidget *pb = gtk_button_new_with_label(p[i].lbl);
        g_object_set_data(G_OBJECT(pb), "preset-val", GINT_TO_POINTER(p[i].val));
        g_signal_connect(pb, "clicked", G_CALLBACK(on_kbd_preset), st);
        gtk_box_append(GTK_BOX(pbox), pb);
    }
    adw_action_row_add_suffix(ADW_ACTION_ROW(row_p), pbox);
    gtk_widget_set_sensitive(row_p, has_dev);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_brt), row_p);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_brt));

    /* Group 3: 15 Clevo Colors */
    st->kbd_color_group = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(st->kbd_color_group), "Color");
    GtkWidget *col_badge = gtk_label_new("");
    gtk_widget_add_css_class(col_badge, "dim-label");
    gtk_widget_set_valign(col_badge, GTK_ALIGN_CENTER);
    adw_preferences_group_set_header_suffix(ADW_PREFERENCES_GROUP(st->kbd_color_group), col_badge);
    if (st->kbd.rgb_count == 0) {
        adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(st->kbd_color_group),
            "RGB color control not available on this laptop.");
        gtk_widget_set_sensitive(st->kbd_color_group, FALSE);
    }

    GtkWidget *ccard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(ccard, "card");
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 4);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);
    gtk_widget_set_margin_start(grid, 6);
    gtk_widget_set_margin_end(grid, 6);
    gtk_widget_set_margin_top(grid, 6);
    gtk_widget_set_margin_bottom(grid, 6);

    for (size_t i = 0; i < 15; i++) {
        GtkWidget *btn = gtk_button_new();
        gtk_widget_add_css_class(btn, "flat");
        gtk_widget_add_css_class(btn, "acc-color-btn");
        gtk_widget_set_tooltip_text(btn, CLEVO_COLORS[i].hex);

        GtkWidget *hb = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        GtkWidget *dot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(dot, "acc-swatch-dot");
        gtk_widget_set_valign(dot, GTK_ALIGN_CENTER);
        char cls[32];
        snprintf(cls, sizeof(cls), "acc-dot-%zu", i);
        gtk_widget_add_css_class(dot, cls);

        GtkWidget *lbl = gtk_label_new(CLEVO_COLORS[i].name);
        gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
        gtk_label_set_ellipsize(GTK_LABEL(lbl), PANGO_ELLIPSIZE_END);
        gtk_box_append(GTK_BOX(hb), dot);
        gtk_box_append(GTK_BOX(hb), lbl);
        gtk_button_set_child(GTK_BUTTON(btn), hb);

        g_object_set_data(G_OBJECT(btn), "color-idx", GUINT_TO_POINTER((guint)i));
        g_signal_connect(btn, "clicked", G_CALLBACK(on_kbd_color), st);
        gtk_grid_attach(GTK_GRID(grid), btn, (int)(i % 5), (int)(i / 5), 1, 1);
        st->kbd_color_btns[i] = btn;
    }
    gtk_box_append(GTK_BOX(ccard), grid);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->kbd_color_group), ccard);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(st->kbd_color_group));

    update_kbd_labels(st);
    return page;
}
