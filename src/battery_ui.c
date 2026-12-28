#include "app.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

enum {
    BAT_MODE_HEALTH = 0,
    BAT_MODE_FULL,
    BAT_MODE_CUSTOM
};

static void draw_bat_dial(GtkDrawingArea *area, cairo_t *cr, int width, int height,
                          int value, int mode) {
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

    double frac = clamp_int(value, 0, 100) / 100.0;
    if (mode == 0) {
        if (value <= 20)      cairo_set_source_rgb(cr, 0.88, 0.11, 0.14);
        else if (value <= 40) cairo_set_source_rgb(cr, 0.96, 0.65, 0.14);
        else                  cairo_set_source_rgb(cr, 0.18, 0.76, 0.49);
    } else {
        if (value < 60)       cairo_set_source_rgb(cr, 0.88, 0.11, 0.14);
        else if (value < 80)  cairo_set_source_rgb(cr, 0.96, 0.65, 0.14);
        else                  cairo_set_source_rgb(cr, 0.21, 0.52, 0.89);
    }
    if (frac > 0.005) {
        cairo_arc(cr, cx, cy, rad, start, start + sweep * frac);
        cairo_stroke(cr);
    }

    char txt[16];
    if (value >= 0) snprintf(txt, sizeof(txt), "%d%%", value);
    else snprintf(txt, sizeof(txt), "--");

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 17.0);
    cairo_text_extents_t ext;
    cairo_text_extents(cr, txt, &ext);
    cairo_set_source_rgba(cr, fg.red, fg.green, fg.blue, 0.95);
    cairo_move_to(cr, cx - ext.width * 0.5 - ext.x_bearing,
                  cy - ext.height * 0.5 - ext.y_bearing);
    cairo_show_text(cr, txt);
}

static void draw_bat_level(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
    draw_bat_dial(a, cr, w, h, ((AppState *)d)->bat.capacity, 0);
}

static void draw_bat_health(GtkDrawingArea *a, cairo_t *cr, int w, int h, gpointer d) {
    draw_bat_dial(a, cr, w, h, ((AppState *)d)->bat.health_pct, 1);
}

static void show_bat_err(AppState *st, int err) {
    char msg[180];
    if (err == EACCES || err == EPERM)
        snprintf(msg, sizeof(msg), "Permission denied writing battery settings (check udev rules or reinstall).");
    else if (err == EINVAL)
        snprintf(msg, sizeof(msg), "Invalid thresholds. Keep start below stop, start >= 10, and stop between 50 and 99.");
    else if (err == ENOTSUP || err == ENODEV)
        snprintf(msg, sizeof(msg), "Battery charge limit is unavailable (reload kernel driver or reboot after installing).");
    else
        snprintf(msg, sizeof(msg), "Failed to update battery limit: %s", strerror(err ? err : EIO));
    acc_show_banner(st, msg, true);
}

static int detect_bat_mode(const BatteryState *bs) {
    if (!bs->limit_enabled) return BAT_MODE_FULL;
    if (bs->stop_pct == 80 && (bs->start_pct == 70 || bs->start_pct == 60))
        return BAT_MODE_HEALTH;
    return BAT_MODE_CUSTOM;
}

static void update_bat_mode_ui(AppState *st) {
    for (int i = 0; i < 3; i++) {
        if (i == st->bat_ui_mode) gtk_widget_add_css_class(st->bat_mode_btns[i], "acc-selected");
        else gtk_widget_remove_css_class(st->bat_mode_btns[i], "acc-selected");
    }
    gtk_widget_set_visible(st->bat_custom_panel, st->bat_ui_mode == BAT_MODE_CUSTOM);
}

static void sync_bat_spins(AppState *st, int s, int e) {
    st->block_bat_ui = true;
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->bat_start_spin), s);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(st->bat_stop_spin), e);
    st->block_bat_ui = false;
}

static void update_bat_summary(AppState *st) {
    BatteryState *bs = &st->bat;
    bool can_ctl = bs->has_clevo_ctl || bs->has_std_ctl;
    if (!can_ctl) {
        gtk_label_set_text(GTK_LABEL(st->bat_mode_lbl),
                           "Control interface not loaded yet (reinstall package and reboot).");
        return;
    }
    char ml[96];
    if (bs->limit_enabled)
        snprintf(ml, sizeof(ml), "Active: stops charging at %d%%, restarts below %d%%", bs->stop_pct, bs->start_pct);
    else
        snprintf(ml, sizeof(ml), "Active: full charge (charges up to 100%%)");
    gtk_label_set_text(GTK_LABEL(st->bat_mode_lbl), ml);
}

void battery_update_ui(AppState *st) {
    BatteryState *bs = &st->bat;
    if (!bs->present || !st->bat_status_lbl) return;

    int prev_cap = bs->capacity;
    int prev_health = bs->health_pct;
    char prev_status[32];
    snprintf(prev_status, sizeof(prev_status), "%s", bs->status);
    int prev_cycles = bs->cycle_count;

    battery_backend_refresh(bs);

    if (strcmp(prev_status, bs->status) != 0)
        gtk_label_set_text(GTK_LABEL(st->bat_status_lbl), bs->status);

    if (bs->cycle_count > 0) {
        if (bs->cycle_count != prev_cycles) {
            char cb[32];
            snprintf(cb, sizeof(cb), "Cycles: %d", bs->cycle_count);
            gtk_label_set_text(GTK_LABEL(st->bat_cycles_lbl), cb);
        }
    } else if (bs->full_mah > 0 && bs->design_mah > 0) {
        char cb[40];
        snprintf(cb, sizeof(cb), "%d / %d mAh", bs->full_mah, bs->design_mah);
        gtk_label_set_text(GTK_LABEL(st->bat_cycles_lbl), cb);
    } else {
        gtk_label_set_text(GTK_LABEL(st->bat_cycles_lbl), "Cycles: N/A");
    }

    bool can_ctl = bs->has_clevo_ctl || bs->has_std_ctl;
    for (int i = 0; i < 3; i++)
        gtk_widget_set_sensitive(st->bat_mode_btns[i], can_ctl);
    /* Keep custom spinboxes always editable whenever control is supported */
    gtk_widget_set_sensitive(st->bat_start_spin, bs->has_clevo_ctl);
    gtk_widget_set_sensitive(st->bat_stop_spin, can_ctl);
    gtk_widget_set_sensitive(st->bat_apply_btn, can_ctl);

    update_bat_summary(st);

    if (prev_cap != bs->capacity)
        gtk_widget_queue_draw(st->bat_level_dial);
    if (prev_health != bs->health_pct)
        gtk_widget_queue_draw(st->bat_health_dial);
}

static void on_bat_mode_clicked(GtkButton *btn, gpointer data) {
    AppState *st = (AppState *)data;
    int mode = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(btn), "bat-mode"));

    if (mode == BAT_MODE_HEALTH) {
        if (!battery_set_limit(&st->bat, true, 70, 80)) {
            show_bat_err(st, st->bat.last_err);
            return;
        }
        st->bat_ui_mode = BAT_MODE_HEALTH;
        sync_bat_spins(st, 70, 80);
        update_bat_mode_ui(st);
        update_bat_summary(st);
        acc_show_banner(st, "Battery Health enabled (stops at 80%, restarts below 70%).", false);
    } else if (mode == BAT_MODE_FULL) {
        if (!battery_set_limit(&st->bat, false, st->bat.start_pct, st->bat.stop_pct)) {
            show_bat_err(st, st->bat.last_err);
            return;
        }
        st->bat_ui_mode = BAT_MODE_FULL;
        update_bat_mode_ui(st);
        update_bat_summary(st);
        acc_show_banner(st, "Full Charge enabled (charges up to 100%).", false);
    } else {
        /* Just reveal the editable panel — user clicks Apply when ready */
        st->bat_ui_mode = BAT_MODE_CUSTOM;
        int s = st->bat.start_pct;
        int e = st->bat.stop_pct;
        if (s < 10 || e < 50 || e > 99 || s >= e) { s = 70; e = 80; }
        sync_bat_spins(st, s, e);
        update_bat_mode_ui(st);
        acc_hide_banner(st);
    }
}

static void on_apply_clicked(GtkButton *btn, gpointer data) {
    (void)btn;
    AppState *st = (AppState *)data;
    /* Read committed spinbox text in case the user typed a number without pressing Enter */
    gtk_spin_button_update(GTK_SPIN_BUTTON(st->bat_start_spin));
    gtk_spin_button_update(GTK_SPIN_BUTTON(st->bat_stop_spin));

    int s = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(st->bat_start_spin));
    int e = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(st->bat_stop_spin));

    if (!battery_set_limit(&st->bat, true, s, e)) {
        show_bat_err(st, st->bat.last_err);
        return;
    }
    st->bat_ui_mode = BAT_MODE_CUSTOM;
    update_bat_mode_ui(st);
    update_bat_summary(st);

    char msg[96];
    snprintf(msg, sizeof(msg), "Custom limit saved: stops at %d%%, restarts below %d%%.", e, s);
    acc_show_banner(st, msg, false);
}

static GtkWidget *make_bat_mode_btn(const char *title, const char *sub, int mode, AppState *st) {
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
    g_object_set_data(G_OBJECT(btn), "bat-mode", GINT_TO_POINTER(mode));
    g_signal_connect(btn, "clicked", G_CALLBACK(on_bat_mode_clicked), st);
    return btn;
}

GtkWidget *battery_build_tab(AppState *st) {
    GtkWidget *scroll = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_widget_set_margin_top(box, 12);
    gtk_widget_set_margin_bottom(box, 12);

    /* Top summary dials */
    GtkWidget *top = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(top), 10);
    gtk_grid_set_column_homogeneous(GTK_GRID(top), TRUE);

    GtkWidget *c1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(c1, "acc-card");
    GtkWidget *l1 = gtk_label_new("CHARGE LEVEL");
    gtk_widget_add_css_class(l1, "acc-small");
    gtk_widget_add_css_class(l1, "acc-dim");
    st->bat_level_dial = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->bat_level_dial, 96, 96);
    gtk_widget_set_halign(st->bat_level_dial, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->bat_level_dial), draw_bat_level, st, NULL);
    st->bat_status_lbl = gtk_label_new(st->bat.present ? st->bat.status : "Unknown");
    gtk_widget_add_css_class(st->bat_status_lbl, "acc-small");
    gtk_widget_add_css_class(st->bat_status_lbl, "acc-section-title");
    gtk_box_append(GTK_BOX(c1), l1);
    gtk_box_append(GTK_BOX(c1), st->bat_level_dial);
    gtk_box_append(GTK_BOX(c1), st->bat_status_lbl);

    GtkWidget *c2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(c2, "acc-card");
    GtkWidget *l2 = gtk_label_new("BATTERY HEALTH");
    gtk_widget_add_css_class(l2, "acc-small");
    gtk_widget_add_css_class(l2, "acc-dim");
    st->bat_health_dial = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->bat_health_dial, 96, 96);
    gtk_widget_set_halign(st->bat_health_dial, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->bat_health_dial), draw_bat_health, st, NULL);
    char cyc[40];
    if (st->bat.cycle_count > 0) snprintf(cyc, sizeof(cyc), "Cycles: %d", st->bat.cycle_count);
    else if (st->bat.full_mah > 0 && st->bat.design_mah > 0)
        snprintf(cyc, sizeof(cyc), "%d / %d mAh", st->bat.full_mah, st->bat.design_mah);
    else snprintf(cyc, sizeof(cyc), "Cycles: N/A");
    st->bat_cycles_lbl = gtk_label_new(cyc);
    gtk_widget_add_css_class(st->bat_cycles_lbl, "acc-small");
    gtk_widget_add_css_class(st->bat_cycles_lbl, "acc-section-title");
    gtk_box_append(GTK_BOX(c2), l2);
    gtk_box_append(GTK_BOX(c2), st->bat_health_dial);
    gtk_box_append(GTK_BOX(c2), st->bat_cycles_lbl);

    gtk_grid_attach(GTK_GRID(top), c1, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(top), c2, 1, 0, 1, 1);
    gtk_box_append(GTK_BOX(box), top);

    /* 3 Clear Charging Mode Cards */
    GtkWidget *mcard = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(mcard, "acc-card");

    GtkWidget *mhdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *mtitle = gtk_label_new("Charging Mode");
    gtk_widget_add_css_class(mtitle, "acc-section-title");
    gtk_widget_set_hexpand(mtitle, TRUE);
    gtk_label_set_xalign(GTK_LABEL(mtitle), 0.0f);
    st->bat_mode_lbl = gtk_label_new("");
    gtk_widget_add_css_class(st->bat_mode_lbl, "acc-small");
    gtk_widget_add_css_class(st->bat_mode_lbl, "acc-dim");
    gtk_box_append(GTK_BOX(mhdr), mtitle);
    gtk_box_append(GTK_BOX(mhdr), st->bat_mode_lbl);
    gtk_box_append(GTK_BOX(mcard), mhdr);

    GtkWidget *mg = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(mg), 8);
    gtk_grid_set_column_homogeneous(GTK_GRID(mg), TRUE);
    st->bat_mode_btns[0] = make_bat_mode_btn("Battery Health (80%)", "Stops at 80% • Starts below 70%", BAT_MODE_HEALTH, st);
    st->bat_mode_btns[1] = make_bat_mode_btn("Full Charge (100%)",   "Normal charging to 100%",        BAT_MODE_FULL,   st);
    st->bat_mode_btns[2] = make_bat_mode_btn("Custom",               "Set your own start & stop %",    BAT_MODE_CUSTOM, st);
    gtk_grid_attach(GTK_GRID(mg), st->bat_mode_btns[0], 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(mg), st->bat_mode_btns[1], 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(mg), st->bat_mode_btns[2], 2, 0, 1, 1);
    gtk_box_append(GTK_BOX(mcard), mg);
    gtk_box_append(GTK_BOX(box), mcard);

    /* Collapsible Custom Thresholds panel (only shown when Custom is selected) */
    st->bat_custom_panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(st->bat_custom_panel, "acc-card");
    GtkWidget *thdr = gtk_label_new("Custom Charge Thresholds");
    gtk_widget_add_css_class(thdr, "acc-section-title");
    gtk_label_set_xalign(GTK_LABEL(thdr), 0.0f);
    gtk_box_append(GTK_BOX(st->bat_custom_panel), thdr);

    GtkWidget *tg = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(tg), 8);
    gtk_grid_set_column_spacing(GTK_GRID(tg), 12);
    gtk_grid_set_column_homogeneous(GTK_GRID(tg), TRUE);

    GtkWidget *ls = gtk_label_new("Start charging below (%)");
    gtk_label_set_xalign(GTK_LABEL(ls), 0.0f);
    GtkWidget *le = gtk_label_new("Stop charging at (%)");
    gtk_label_set_xalign(GTK_LABEL(le), 0.0f);
    st->bat_start_spin = gtk_spin_button_new_with_range(10, 95, 1);
    st->bat_stop_spin = gtk_spin_button_new_with_range(50, 99, 1);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(st->bat_start_spin), TRUE);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(st->bat_stop_spin), TRUE);

    gtk_grid_attach(GTK_GRID(tg), ls, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(tg), st->bat_start_spin, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(tg), le, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(tg), st->bat_stop_spin, 1, 1, 1, 1);
    gtk_box_append(GTK_BOX(st->bat_custom_panel), tg);

    st->bat_apply_btn = gtk_button_new_with_label("Apply Custom Limit");
    gtk_widget_add_css_class(st->bat_apply_btn, "suggested-action");
    g_signal_connect(st->bat_apply_btn, "clicked", G_CALLBACK(on_apply_clicked), st);
    gtk_box_append(GTK_BOX(st->bat_custom_panel), st->bat_apply_btn);
    gtk_box_append(GTK_BOX(box), st->bat_custom_panel);

    st->bat_ui_mode = detect_bat_mode(&st->bat);
    sync_bat_spins(st, st->bat.start_pct, st->bat.stop_pct);
    update_bat_mode_ui(st);
    battery_update_ui(st);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), box);
    return scroll;
}
