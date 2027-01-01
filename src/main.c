/*
 * Acer Control Center for Linux
 * Native C + GTK4 + libadwaita controller for dual fans, thermal curves,
 * RGB keyboard backlight, and battery charge limits.
 *
 * License: GPL-3.0-or-later
 */

#include "app.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Acer Control Center for Linux (v%s)\n\n"
           "Options:\n"
           "  -v, --version            Show version\n"
           "  -h, --help               Show this help\n"
           "      --status             Show fan, temperature, keyboard, and battery status\n"
           "      --color VALUE        Set keyboard color by name or #RRGGBB\n"
           "      --brightness 0-255   Set keyboard brightness (clamped to 0..255)\n"
           "      --on                 Turn keyboard backlight on\n"
           "      --off                Turn keyboard backlight off\n"
           "      --fan VALUE          Set fan: auto | max | quiet | reset | 0..100\n"
           "      --battery-status     Show battery level, health, and charge limit\n"
           "      --battery-limit N    Set charge limit (50..99 enables, 100 disables)\n",
           prog, APP_VERSION);
}

static int run_cli(int argc, char **argv, bool *ran_cli) {
    bool do_status = false, do_bat_status = false, do_on = false, do_off = false, has_brt = false;
    bool has_bat_limit = false;
    int brt_val = 255;
    int bat_limit_val = 80;
    const char *color_arg = NULL;
    const char *fan_arg = NULL;
    *ran_cli = false;

    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-h") == 0 || strcmp(a, "--help") == 0) {
            print_usage(argv[0]); *ran_cli = true; return 0;
        } else if (strcmp(a, "-v") == 0 || strcmp(a, "--version") == 0) {
            printf("acer-control-center %s\n", APP_VERSION); *ran_cli = true; return 0;
        } else if (strcmp(a, "--status") == 0) {
            do_status = true; *ran_cli = true;
        } else if (strcmp(a, "--battery-status") == 0) {
            do_bat_status = true; *ran_cli = true;
        } else if (strcmp(a, "--battery-limit") == 0 && i + 1 < argc) {
            int v = 0;
            if (!parse_uint_str(argv[++i], &v) || v < 50 || v > 100) {
                fprintf(stderr, "[-] Invalid --battery-limit value (expected 50-100)\n");
                *ran_cli = true; return 1;
            }
            bat_limit_val = v; has_bat_limit = true; *ran_cli = true;
        } else if (strcmp(a, "--on") == 0) {
            do_on = true; *ran_cli = true;
        } else if (strcmp(a, "--off") == 0) {
            do_off = true; *ran_cli = true;
        } else if (strcmp(a, "--color") == 0 && i + 1 < argc) {
            color_arg = argv[++i]; *ran_cli = true;
        } else if (strcmp(a, "--fan") == 0 && i + 1 < argc) {
            fan_arg = argv[++i]; *ran_cli = true;
        } else if (strcmp(a, "--brightness") == 0 && i + 1 < argc) {
            int v = 0;
            if (!parse_uint_str(argv[++i], &v)) {
                fprintf(stderr, "[-] Invalid brightness value (expected 0-255)\n");
                *ran_cli = true; return 1;
            }
            brt_val = clamp_int(v, 0, 255); has_brt = true; *ran_cli = true;
        } else {
            fprintf(stderr, "[-] Unknown option: %s\n", a);
            print_usage(argv[0]); *ran_cli = true; return 1;
        }
    }
    if (!*ran_cli) return 0;

    FanState fs;
    KbdBackend kb;
    BatteryState bs;
    fan_backend_init(&fs);
    kbd_backend_refresh(&kb);
    battery_backend_init(&bs);

    if (do_status || do_bat_status) {
        if (do_status) {
            Telemetry t = fan_poll_telemetry(&fs);
            int brt = 0;
            uint8_t r = 255, g = 255, bl = 255;
            bool gb = kbd_get_brightness(&kb, &brt);
            bool gc = kbd_get_color(&kb, &r, &g, &bl);
            printf("=== Acer Control Center v%s ===\n", APP_VERSION);
            printf("[Thermals & Fans]\n");
            printf("  EC Access:   %s\n", fs.locked_down ? "blocked (Secure Boot)" : (t.ec_ok ? "connected" : "read-only"));
            printf("  CPU:         %d°C  (Fan 1: %d%%, %d RPM)\n", t.cpu, t.fan1_duty, t.fan1_rpm);
            printf("  GPU:         %d°C  (Fan 2: %d%%, %d RPM)\n", t.gpu, t.fan2_duty, t.fan2_rpm);
            printf("[Keyboard Backlight]\n");
            printf("  Driver:      %s\n", kbd_is_module_loaded() ? "loaded" : "not loaded");
            printf("  Brightness:  %d / 255%s\n", brt, gb ? "" : " (unavailable)");
            printf("  Color:       #%02x%02x%02x%s\n", r, g, bl, gc ? "" : " (unavailable)");
        }
        printf("[Battery]\n");
        if (!bs.present) {
            printf("  Present:     no\n");
        } else {
            printf("  Level:       %d%% (%s)\n", bs.capacity, bs.status);
            printf("  Health:      %d%%\n", bs.health_pct);
            if (bs.cycle_count > 0) printf("  Cycles:      %d\n", bs.cycle_count);
            else if (bs.full_mah > 0 && bs.design_mah > 0) printf("  Capacity:    %d / %d mAh\n", bs.full_mah, bs.design_mah);
            if (bs.has_clevo_ctl || bs.has_std_ctl) {
                if (bs.limit_enabled) printf("  Limit:       enabled (%d%% - %d%%)\n", bs.start_pct, bs.stop_pct);
                else printf("  Limit:       disabled (100%%)\n");
            } else {
                printf("  Limit:       unavailable (driver update/reboot required)\n");
            }
        }
        return 0;
    }

    int rc = 0;
    if (has_bat_limit) {
        if (bat_limit_val == 100) {
            if (battery_set_limit(&bs, false, 60, 80)) printf("[+] Battery limit disabled (100%%).\n");
            else { fprintf(stderr, "[-] Failed to disable battery limit: %s\n", strerror(bs.last_err ? bs.last_err : EIO)); rc = 1; }
        } else {
            int s = (bat_limit_val >= 80) ? 70 : (bat_limit_val - 10);
            if (s < 10) s = 10;
            if (battery_set_limit(&bs, true, s, bat_limit_val)) printf("[+] Battery limit set to %d%% - %d%%.\n", s, bat_limit_val);
            else { fprintf(stderr, "[-] Failed to set battery limit: %s\n", strerror(bs.last_err ? bs.last_err : EIO)); rc = 1; }
        }
    }

    if (fan_arg) {
        if (strcmp(fan_arg, "reset") == 0 || strcmp(fan_arg, "auto") == 0) {
            if (fan_write_reset(&fs)) printf("[+] Fans restored to firmware auto.\n");
            else { fprintf(stderr, "[-] Failed to reset fans.\n"); rc = 1; }
        } else if (strcmp(fan_arg, "max") == 0) {
            if (fan_write_speed(&fs, 0, 100)) printf("[+] Fans set to 100%%.\n");
            else { fprintf(stderr, "[-] Failed to set fans.\n"); rc = 1; }
        } else if (strcmp(fan_arg, "quiet") == 0) {
            if (fan_write_speed(&fs, 0, 0)) printf("[+] Fans set to 0%% (Quiet).\n");
            else { fprintf(stderr, "[-] Failed to set fans.\n"); rc = 1; }
        } else {
            int pct = 0;
            if (!parse_uint_str(fan_arg, &pct) || pct > 100) {
                fprintf(stderr, "[-] Invalid --fan value: %s\n", fan_arg);
                return 1;
            }
            if (fan_write_speed(&fs, 0, pct)) printf("[+] Fans set to %d%%.\n", pct);
            else { fprintf(stderr, "[-] Failed to set fans.\n"); rc = 1; }
        }
    }

    if (color_arg) {
        uint8_t r = 0, g = 0, bl = 0;
        if (!kbd_resolve_color_arg(color_arg, &r, &g, &bl)) {
            fprintf(stderr, "[-] Unknown color: %s\n", color_arg); return 1;
        }
        if (kbd_set_color(&kb, r, g, bl)) printf("[+] Color set to #%02x%02x%02x.\n", r, g, bl);
        else { fprintf(stderr, "[-] Failed to set color: %s\n", strerror(kb.last_err ? kb.last_err : EIO)); rc = 1; }
    }
    if (do_off) {
        if (kbd_set_brightness(&kb, 0)) printf("[+] Backlight off.\n");
        else { fprintf(stderr, "[-] Failed to turn off backlight.\n"); rc = 1; }
    } else if (do_on) {
        int tgt = has_brt ? brt_val : 255;
        if (kbd_set_brightness(&kb, tgt)) printf("[+] Backlight on (%d / 255).\n", tgt);
        else { fprintf(stderr, "[-] Failed to turn on backlight.\n"); rc = 1; }
    } else if (has_brt) {
        if (kbd_set_brightness(&kb, brt_val)) printf("[+] Brightness set to %d / 255.\n", brt_val);
        else { fprintf(stderr, "[-] Failed to set brightness.\n"); rc = 1; }
    }
    return rc;
}

#ifndef CLI_ONLY

static void install_css(GdkDisplay *display) {
    char css[2560];
    int pos = snprintf(css, sizeof(css),
        ".acc-color-btn { padding: 5px 6px; min-height: 30px; border-radius: 8px; "
        "  font-weight: 500; transition: background-color 120ms ease, box-shadow 120ms ease; }"
        ".acc-swatch-dot { min-width: 12px; min-height: 12px; border-radius: 99px; "
        "  border: 1px solid alpha(currentColor, 0.30); }"
        ".acc-dot-6 { border-color: alpha(currentColor, 0.48); }"
        ".acc-selected { font-weight: 600; "
        "  box-shadow: inset 0 0 0 2px @accent_bg_color; "
        "  background-color: alpha(@accent_bg_color, 0.12); }"
        ".acc-selected:hover { background-color: alpha(@accent_bg_color, 0.18); }");

    for (size_t i = 0; i < 15 && pos > 0 && (size_t)pos < sizeof(css); i++) {
        pos += snprintf(css + pos, sizeof(css) - (size_t)pos,
                        " .acc-dot-%zu { background-color: %s; }", i, CLEVO_COLORS[i].hex);
    }

    GtkCssProvider *p = gtk_css_provider_new();
    gtk_css_provider_load_from_string(p, css);
    gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(p),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(p);
}

static void on_theme_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)obj; (void)pspec;
    AppState *st = (AppState *)data;
    if (st->dial_cpu)        gtk_widget_queue_draw(st->dial_cpu);
    if (st->dial_gpu)        gtk_widget_queue_draw(st->dial_gpu);
    if (st->dial_f1)         gtk_widget_queue_draw(st->dial_f1);
    if (st->dial_f2)         gtk_widget_queue_draw(st->dial_f2);
    if (st->history_area)    gtk_widget_queue_draw(st->history_area);
    if (st->curve_area)      gtk_widget_queue_draw(st->curve_area);
    if (st->kbd_canvas)      gtk_widget_queue_draw(st->kbd_canvas);
    if (st->bat_level_dial)  gtk_widget_queue_draw(st->bat_level_dial);
    if (st->bat_health_dial) gtk_widget_queue_draw(st->bat_health_dial);
}

static void on_tab_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)obj; (void)pspec;
    AppState *st = (AppState *)data;
    const char *page = adw_view_stack_get_visible_child_name(ADW_VIEW_STACK(st->stack));
    if (!page) return;
    if (strcmp(page, "fans") == 0) {
        gtk_widget_queue_draw(st->dial_cpu);
        gtk_widget_queue_draw(st->dial_gpu);
        gtk_widget_queue_draw(st->dial_f1);
        gtk_widget_queue_draw(st->dial_f2);
        gtk_widget_queue_draw(st->history_area);
    } else if (strcmp(page, "curve") == 0) {
        gtk_widget_queue_draw(st->curve_area);
    } else if (strcmp(page, "keyboard") == 0) {
        gtk_widget_queue_draw(st->kbd_canvas);
    } else if (strcmp(page, "battery") == 0) {
        battery_update_ui(st);
    }
}

static gboolean poll_all_cb(gpointer data) {
    AppState *st = (AppState *)data;
    if (st->window && gtk_widget_get_mapped(st->window)) {
        fan_update_telemetry_ui(st);
        if (st->kbd_write_id == 0)
            kbd_sync_from_hardware(st);
        const char *page = adw_view_stack_get_visible_child_name(ADW_VIEW_STACK(st->stack));
        if (page && strcmp(page, "battery") == 0)
            battery_update_ui(st);
    }
    return G_SOURCE_CONTINUE;
}

static void on_banner_btn(AdwBanner *banner, gpointer data) {
    (void)banner;
    fan_on_unlock_clicked((AppState *)data);
}

static void action_reset_fans(GSimpleAction *a, GVariant *p, gpointer data) {
    (void)a; (void)p;
    fan_do_reset((AppState *)data);
}

static void action_about(GSimpleAction *a, GVariant *p, gpointer data) {
    (void)a; (void)p;
    AppState *st = (AppState *)data;
    AdwDialog *dlg = adw_about_dialog_new();
    adw_about_dialog_set_application_name(ADW_ABOUT_DIALOG(dlg), APP_TITLE);
    adw_about_dialog_set_application_icon(ADW_ABOUT_DIALOG(dlg), APP_ID);
    adw_about_dialog_set_developer_name(ADW_ABOUT_DIALOG(dlg), "Shreyash");
    adw_about_dialog_set_version(ADW_ABOUT_DIALOG(dlg), APP_VERSION);
    adw_about_dialog_set_website(ADW_ABOUT_DIALOG(dlg), "https://github.com/shrey457/Acer-Control-Center");
    adw_about_dialog_set_issue_url(ADW_ABOUT_DIALOG(dlg), "https://github.com/shrey457/Acer-Control-Center/issues");
    adw_about_dialog_set_license_type(ADW_ABOUT_DIALOG(dlg), GTK_LICENSE_GPL_3_0);
    adw_about_dialog_set_comments(ADW_ABOUT_DIALOG(dlg),
        "Fan control, fan curves, keyboard backlighting, and battery charge limits for Acer and Clevo laptops.");
    adw_dialog_present(dlg, st->window);
}

static void action_quit(GSimpleAction *a, GVariant *p, gpointer data) {
    (void)a; (void)p;
    g_application_quit(G_APPLICATION(data));
}

static void on_activate(GtkApplication *app, gpointer data) {
    AppState *st = (AppState *)data;
    if (st->window) {
        gtk_window_present(GTK_WINDOW(st->window));
        return;
    }

    fan_backend_init(&st->fan);
    kbd_backend_refresh(&st->kbd);
    battery_backend_init(&st->bat);
    st->cur_r = 0x00; st->cur_g = 0xff; st->cur_b = 0xff;
    st->cur_brightness = 255;
    st->saved_brightness = 255;
    kbd_get_brightness(&st->kbd, &st->cur_brightness);
    kbd_get_color(&st->kbd, &st->cur_r, &st->cur_g, &st->cur_b);
    if (st->cur_brightness > 0) st->saved_brightness = st->cur_brightness;

    st->window = adw_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(st->window), APP_TITLE);
    gtk_window_set_default_size(GTK_WINDOW(st->window), 760, 680);
    gtk_window_set_default_icon_name(APP_ID);
    gtk_window_set_icon_name(GTK_WINDOW(st->window), APP_ID);
    gtk_widget_set_size_request(st->window, 420, 480);

    install_css(gtk_widget_get_display(st->window));
    g_signal_connect(adw_style_manager_get_default(), "notify::dark",
                     G_CALLBACK(on_theme_changed), st);

    /* Actions for hamburger menu & Ctrl+Q */
    GSimpleAction *a_reset = g_simple_action_new("reset-fans", NULL);
    g_signal_connect(a_reset, "activate", G_CALLBACK(action_reset_fans), st);
    g_action_map_add_action(G_ACTION_MAP(app), G_ACTION(a_reset));
    g_object_unref(a_reset);

    GSimpleAction *a_about = g_simple_action_new("about", NULL);
    g_signal_connect(a_about, "activate", G_CALLBACK(action_about), st);
    g_action_map_add_action(G_ACTION_MAP(app), G_ACTION(a_about));
    g_object_unref(a_about);

    GSimpleAction *a_quit = g_simple_action_new("quit", NULL);
    g_signal_connect(a_quit, "activate", G_CALLBACK(action_quit), app);
    g_action_map_add_action(G_ACTION_MAP(app), G_ACTION(a_quit));
    g_object_unref(a_quit);

    const char *quit_accels[] = { "<Ctrl>q", NULL };
    gtk_application_set_accels_for_action(app, "app.quit", quit_accels);

    /* GNOME Clocks-style AdwToolbarView + AdwHeaderBar + wide AdwViewSwitcher */
    GtkWidget *toolbar_view = adw_toolbar_view_new();
    GtkWidget *header = adw_header_bar_new();

    st->stack = adw_view_stack_new();
    adw_view_stack_add_titled_with_icon(ADW_VIEW_STACK(st->stack), fan_build_dashboard_tab(st),
                                        "fans", "Fans", "weather-windy-symbolic");
    adw_view_stack_add_titled_with_icon(ADW_VIEW_STACK(st->stack), fan_build_curve_tab(st),
                                        "curve", "Curve", "power-profile-balanced-symbolic");
    adw_view_stack_add_titled_with_icon(ADW_VIEW_STACK(st->stack), kbd_build_tab(st),
                                        "keyboard", "Keyboard", "input-keyboard-symbolic");
    adw_view_stack_add_titled_with_icon(ADW_VIEW_STACK(st->stack), battery_build_tab(st),
                                        "battery", "Battery", "battery-level-80-charging-symbolic");
    g_signal_connect(st->stack, "notify::visible-child-name", G_CALLBACK(on_tab_changed), st);

    GtkWidget *switcher = adw_view_switcher_new();
    adw_view_switcher_set_stack(ADW_VIEW_SWITCHER(switcher), ADW_VIEW_STACK(st->stack));
    adw_view_switcher_set_policy(ADW_VIEW_SWITCHER(switcher), ADW_VIEW_SWITCHER_POLICY_WIDE);
    adw_header_bar_set_title_widget(ADW_HEADER_BAR(header), switcher);

    GMenu *menu = g_menu_new();
    g_menu_append(menu, "Reset Fans to Auto", "app.reset-fans");
    g_menu_append(menu, "About Acer Control Center", "app.about");
    GtkWidget *menu_btn = gtk_menu_button_new();
    gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(menu_btn), "open-menu-symbolic");
    gtk_menu_button_set_menu_model(GTK_MENU_BUTTON(menu_btn), G_MENU_MODEL(menu));
    gtk_widget_set_tooltip_text(menu_btn, "Main Menu");
    g_object_unref(menu);
    adw_header_bar_pack_end(ADW_HEADER_BAR(header), menu_btn);

    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar_view), header);

    st->banner = adw_banner_new("");
    adw_banner_set_revealed(ADW_BANNER(st->banner), FALSE);
    g_signal_connect(st->banner, "button-clicked", G_CALLBACK(on_banner_btn), st);
    adw_toolbar_view_add_top_bar(ADW_TOOLBAR_VIEW(toolbar_view), st->banner);

    st->toast_overlay = adw_toast_overlay_new();
    adw_toast_overlay_set_child(ADW_TOAST_OVERLAY(st->toast_overlay), st->stack);
    adw_toolbar_view_set_content(ADW_TOOLBAR_VIEW(toolbar_view), st->toast_overlay);

    /* Responsive bottom switcher bar on narrow windows */
    GtkWidget *switcher_bar = adw_view_switcher_bar_new();
    adw_view_switcher_bar_set_stack(ADW_VIEW_SWITCHER_BAR(switcher_bar), ADW_VIEW_STACK(st->stack));
    adw_toolbar_view_add_bottom_bar(ADW_TOOLBAR_VIEW(toolbar_view), switcher_bar);

    adw_application_window_set_content(ADW_APPLICATION_WINDOW(st->window), toolbar_view);

    GValue v_false = G_VALUE_INIT;
    GValue v_true  = G_VALUE_INIT;
    g_value_init(&v_false, G_TYPE_BOOLEAN);
    g_value_set_boolean(&v_false, FALSE);
    g_value_init(&v_true, G_TYPE_BOOLEAN);
    g_value_set_boolean(&v_true, TRUE);

    AdwBreakpoint *bp = adw_breakpoint_new(
        adw_breakpoint_condition_new_length(ADW_BREAKPOINT_CONDITION_MAX_WIDTH, 600, ADW_LENGTH_UNIT_SP));
    adw_breakpoint_add_setter(bp, G_OBJECT(switcher), "visible", &v_false);
    adw_breakpoint_add_setter(bp, G_OBJECT(switcher_bar), "reveal", &v_true);
    adw_application_window_add_breakpoint(ADW_APPLICATION_WINDOW(st->window), bp);
    g_value_unset(&v_false);
    g_value_unset(&v_true);

    kbd_attach_monitors(st);
    fan_update_telemetry_ui(st);
    st->fan_poll_id = g_timeout_add(1000, poll_all_cb, st);
    gtk_window_present(GTK_WINDOW(st->window));
}

#endif /* CLI_ONLY */

int main(int argc, char **argv) {
    bool ran_cli = false;
    int cli_rc = run_cli(argc, argv, &ran_cli);
    if (ran_cli) return cli_rc;

#ifdef CLI_ONLY
    fprintf(stderr, "[-] Built in CLI-only mode. Run with --help.\n");
    return 1;
#else
    AppState st;
    memset(&st, 0, sizeof(st));
    st.last_banner_state = -1;

    /* Avoid loading Vulkan/LLVM/NVIDIA/Intel GPU shader stacks (~130+ MB RSS)
       for a simple hardware utility; also keeps hybrid dGPU asleep.
       Users can still override by setting GSK_RENDERER explicitly. */
    setenv("GSK_RENDERER", "cairo", 0);

    AdwApplication *app = adw_application_new(APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &st);
    int rc = g_application_run(G_APPLICATION(app), argc, argv);

    g_signal_handlers_disconnect_by_data(adw_style_manager_get_default(), &st);
    if (st.fan_write_id != 0) g_source_remove(st.fan_write_id);
    if (st.fan_poll_id  != 0) g_source_remove(st.fan_poll_id);
    if (st.kbd_write_id != 0) g_source_remove(st.kbd_write_id);
    if (st.mon_brt) g_object_unref(st.mon_brt);
    if (st.mon_col) g_object_unref(st.mon_col);
    g_object_unref(app);
    return rc;
#endif
}
