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

    double frac = clamp_int(value, 0, 100) / 100.0;
    double r, g, b;
    if (mode == 0) {
        if (value <= 20)      acc_semantic_color(ACC_COL_RED,   is_dark, &r, &g, &b);
        else if (value <= 40) acc_semantic_color(ACC_COL_AMBER, is_dark, &r, &g, &b);
        else                  acc_semantic_color(ACC_COL_GREEN, is_dark, &r, &g, &b);
    } else {
        if (value < 60)       acc_semantic_color(ACC_COL_RED,   is_dark, &r, &g, &b);
        else if (value < 80)  acc_semantic_color(ACC_COL_AMBER, is_dark, &r, &g, &b);
        else                  acc_semantic_color(ACC_COL_BLUE,  is_dark, &r, &g, &b);
    }
    cairo_set_source_rgb(cr, r, g, b);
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
        snprintf(msg, sizeof(msg), "Permission denied writing battery settings.");
    else if (err == EINVAL)
        snprintf(msg, sizeof(msg), "Keep start below stop, start >= 10, and stop 50-99.");
    else if (err == ENOTSUP || err == ENODEV)
        snprintf(msg, sizeof(msg), "Battery charge limit unavailable (reboot after installing).");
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

static void sync_bat_spins(AppState *st, int s, int e) {
    st->block_bat_ui = true;
    adw_spin_row_set_value(ADW_SPIN_ROW(st->bat_start_row), (double)s);
    adw_spin_row_set_value(ADW_SPIN_ROW(st->bat_stop_row), (double)e);
    st->block_bat_ui = false;
}

static void sync_bat_toggle(AppState *st) {
    const char *name = "full";
    if (st->bat_ui_mode == BAT_MODE_HEALTH) name = "health";
    else if (st->bat_ui_mode == BAT_MODE_CUSTOM) name = "custom";

    st->block_bat_ui = true;
    adw_toggle_group_set_active_name(ADW_TOGGLE_GROUP(st->bat_mode_toggle), name);
    st->block_bat_ui = false;
    gtk_widget_set_visible(st->bat_custom_group, st->bat_ui_mode == BAT_MODE_CUSTOM);
}

static void update_bat_summary(AppState *st) {
    BatteryState *bs = &st->bat;
    bool can_ctl = bs->has_clevo_ctl || bs->has_std_ctl;
    if (!can_ctl) {
        adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(st->bat_mode_group),
            "Control interface not loaded yet. Reinstall and reboot.");
        return;
    }
    char ml[96];
    if (bs->limit_enabled)
        snprintf(ml, sizeof(ml), "Active: stops charging at %d%%, restarts below %d%%", bs->stop_pct, bs->start_pct);
    else
        snprintf(ml, sizeof(ml), "Active: full charge (charges up to 100%%)");
    adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(st->bat_mode_group), ml);
}

void battery_update_ui(AppState *st) {
    BatteryState *bs = &st->bat;
    if (!st->bat_status_lbl) return;
    if (!bs->present) {
        gtk_widget_set_sensitive(st->bat_mode_toggle, FALSE);
        gtk_widget_set_sensitive(st->bat_start_row, FALSE);
        gtk_widget_set_sensitive(st->bat_stop_row, FALSE);
        gtk_widget_set_sensitive(st->bat_apply_row, FALSE);
        adw_preferences_group_set_description(ADW_PREFERENCES_GROUP(st->bat_mode_group),
            "No battery detected on this system.");
        return;
    }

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
    gtk_widget_set_sensitive(st->bat_mode_toggle, can_ctl);
    gtk_widget_set_sensitive(st->bat_start_row, bs->has_clevo_ctl);
    gtk_widget_set_sensitive(st->bat_stop_row, can_ctl);
    gtk_widget_set_sensitive(st->bat_apply_row, can_ctl);

    update_bat_summary(st);

    if (prev_cap != bs->capacity)
        gtk_widget_queue_draw(st->bat_level_dial);
    if (prev_health != bs->health_pct)
        gtk_widget_queue_draw(st->bat_health_dial);
}

static void on_bat_mode_toggled(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)pspec;
    AppState *st = (AppState *)data;
    if (st->block_bat_ui) return;

    const char *name = adw_toggle_group_get_active_name(ADW_TOGGLE_GROUP(obj));
    if (!name) return;

    if (strcmp(name, "health") == 0) {
        if (!battery_set_limit(&st->bat, true, 70, 80)) {
            show_bat_err(st, st->bat.last_err);
            sync_bat_toggle(st);
            return;
        }
        st->bat_ui_mode = BAT_MODE_HEALTH;
        sync_bat_spins(st, 70, 80);
        gtk_widget_set_visible(st->bat_custom_group, FALSE);
        update_bat_summary(st);
        acc_show_banner(st, "Battery Health enabled (70% - 80%).", false);
    } else if (strcmp(name, "full") == 0) {
        if (!battery_set_limit(&st->bat, false, st->bat.start_pct, st->bat.stop_pct)) {
            show_bat_err(st, st->bat.last_err);
            sync_bat_toggle(st);
            return;
        }
        st->bat_ui_mode = BAT_MODE_FULL;
        gtk_widget_set_visible(st->bat_custom_group, FALSE);
        update_bat_summary(st);
        acc_show_banner(st, "Full Charge enabled (100%).", false);
    } else {
        st->bat_ui_mode = BAT_MODE_CUSTOM;
        int s = st->bat.start_pct;
        int e = st->bat.stop_pct;
        if (s < 10 || e < 50 || e > 99 || s >= e) { s = 70; e = 80; }
        sync_bat_spins(st, s, e);
        gtk_widget_set_visible(st->bat_custom_group, TRUE);
    }
}

static void on_apply_row(AdwButtonRow *row, gpointer data) {
    (void)row;
    AppState *st = (AppState *)data;
    int s = (int)adw_spin_row_get_value(ADW_SPIN_ROW(st->bat_start_row));
    int e = (int)adw_spin_row_get_value(ADW_SPIN_ROW(st->bat_stop_row));

    if (!battery_set_limit(&st->bat, true, s, e)) {
        show_bat_err(st, st->bat.last_err);
        return;
    }
    st->bat_ui_mode = BAT_MODE_CUSTOM;
    sync_bat_toggle(st);
    update_bat_summary(st);

    char msg[96];
    snprintf(msg, sizeof(msg), "Custom limit saved: %d%% - %d%%.", s, e);
    acc_show_banner(st, msg, false);
}

static void add_bat_toggle(GtkWidget *group, const char *name, const char *label) {
    AdwToggle *t = adw_toggle_new();
    adw_toggle_set_name(t, name);
    adw_toggle_set_label(t, label);
    adw_toggle_group_add(ADW_TOGGLE_GROUP(group), t);
}

GtkWidget *battery_build_tab(AppState *st) {
    GtkWidget *page = adw_preferences_page_new();

    /* Group 1: Live charge & health dials */
    GtkWidget *g_stat = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(g_stat), "Battery Status");

    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(card, "card");
    gtk_box_set_homogeneous(GTK_BOX(card), TRUE);

    GtkWidget *c1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_top(c1, 14);
    gtk_widget_set_margin_bottom(c1, 14);
    GtkWidget *l1 = gtk_label_new("CHARGE LEVEL");
    gtk_widget_add_css_class(l1, "caption");
    gtk_widget_add_css_class(l1, "dim-label");
    st->bat_level_dial = gtk_drawing_area_new();
    gtk_widget_set_size_request(st->bat_level_dial, 96, 96);
    gtk_widget_set_halign(st->bat_level_dial, GTK_ALIGN_CENTER);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(st->bat_level_dial), draw_bat_level, st, NULL);
    st->bat_status_lbl = gtk_label_new(st->bat.present ? st->bat.status : "Unknown");
    gtk_widget_add_css_class(st->bat_status_lbl, "caption-heading");
    gtk_box_append(GTK_BOX(c1), l1);
    gtk_box_append(GTK_BOX(c1), st->bat_level_dial);
    gtk_box_append(GTK_BOX(c1), st->bat_status_lbl);

    GtkWidget *c2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_margin_top(c2, 14);
    gtk_widget_set_margin_bottom(c2, 14);
    GtkWidget *l2 = gtk_label_new("BATTERY HEALTH");
    gtk_widget_add_css_class(l2, "caption");
    gtk_widget_add_css_class(l2, "dim-label");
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
    gtk_widget_add_css_class(st->bat_cycles_lbl, "caption-heading");
    gtk_widget_add_css_class(st->bat_cycles_lbl, "numeric");
    gtk_box_append(GTK_BOX(c2), l2);
    gtk_box_append(GTK_BOX(c2), st->bat_health_dial);
    gtk_box_append(GTK_BOX(c2), st->bat_cycles_lbl);

    gtk_box_append(GTK_BOX(card), c1);
    gtk_box_append(GTK_BOX(card), c2);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(g_stat), card);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(g_stat));

    /* Group 2: Charging Mode segmented pill */
    st->bat_mode_group = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(st->bat_mode_group), "Charging Mode");

    st->bat_mode_toggle = adw_toggle_group_new();
    adw_toggle_group_set_homogeneous(ADW_TOGGLE_GROUP(st->bat_mode_toggle), TRUE);
    add_bat_toggle(st->bat_mode_toggle, "health", "Battery Health (80%)");
    add_bat_toggle(st->bat_mode_toggle, "full",   "Full Charge (100%)");
    add_bat_toggle(st->bat_mode_toggle, "custom", "Custom");
    g_signal_connect(st->bat_mode_toggle, "notify::active-name", G_CALLBACK(on_bat_mode_toggled), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->bat_mode_group), st->bat_mode_toggle);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(st->bat_mode_group));

    /* Group 3: Custom Thresholds (AdwSpinRow, only visible in Custom mode) */
    st->bat_custom_group = adw_preferences_group_new();
    adw_preferences_group_set_title(ADW_PREFERENCES_GROUP(st->bat_custom_group), "Custom Thresholds");

    st->bat_start_row = adw_spin_row_new_with_range(10, 95, 1);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(st->bat_start_row), "Start charging below (%)");
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->bat_custom_group), st->bat_start_row);

    st->bat_stop_row = adw_spin_row_new_with_range(50, 99, 1);
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(st->bat_stop_row), "Stop charging at (%)");
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->bat_custom_group), st->bat_stop_row);

    st->bat_apply_row = adw_button_row_new();
    adw_preferences_row_set_title(ADW_PREFERENCES_ROW(st->bat_apply_row), "Apply Custom Limit");
    gtk_widget_add_css_class(st->bat_apply_row, "suggested-action");
    g_signal_connect(st->bat_apply_row, "activated", G_CALLBACK(on_apply_row), st);
    adw_preferences_group_add(ADW_PREFERENCES_GROUP(st->bat_custom_group), st->bat_apply_row);
    adw_preferences_page_add(ADW_PREFERENCES_PAGE(page), ADW_PREFERENCES_GROUP(st->bat_custom_group));

    st->bat_ui_mode = detect_bat_mode(&st->bat);
    sync_bat_spins(st, st->bat.start_pct, st->bat.stop_pct);
    sync_bat_toggle(st);
    battery_update_ui(st);

    return page;
}
