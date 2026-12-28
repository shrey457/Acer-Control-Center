/*
 * Acer Control Center for Linux
 * Unified native C + GTK4 controller for dual fans, thermal curves, and RGB keyboard backlight.
 * Works across GNOME, KDE Plasma, Cinnamon, XFCE, MATE, LXQt, Sway, and Hyprland.
 *
 * License: GPL-3.0-or-later
 */

#include "app.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef CLI_ONLY
#include <gdk/gdkkeysyms.h>
#endif

static void print_usage(const char *prog) {
    printf("Usage: %s [OPTIONS]\n\n"
           "Acer Control Center for Linux (v%s)\n\n"
           "Options:\n"
           "  -v, --version            Show version\n"
           "  -h, --help               Show this help\n"
           "      --status             Show fan, temperature, and keyboard backlight status\n"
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
            if (bs.cycle_count >= 0) printf("  Cycles:      %d\n", bs.cycle_count);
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
            int s = (bat_limit_val >= 80) ? 60 : (bat_limit_val - 20);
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
    char css[3200];
    int pos = snprintf(css, sizeof(css),
        ".acc-card { border: 1px solid alpha(currentColor, 0.14); border-radius: 10px; "
        "  background-color: alpha(currentColor, 0.04); padding: 10px 12px; }"
        ".acc-section-title { font-weight: 600; }"
        ".acc-dim { opacity: 0.68; }"
        ".acc-small { font-size: 0.85em; }"
        ".acc-pill { border-radius: 99px; padding: 2px 10px; font-size: 0.82em; font-weight: 600; }"
        ".acc-ok { color: #2ec27e; background-color: alpha(#2ec27e, 0.16); }"
        ".acc-warn { color: #e5a50a; background-color: alpha(#e5a50a, 0.16); }"
        ".acc-lock { color: #e01b24; background-color: alpha(#e01b24, 0.16); }"
        ".acc-ok-text { color: #2ec27e; }"
        ".acc-warn-text { color: #e5a50a; }"
        ".acc-btn { padding: 10px 12px; border-radius: 8px; }"
        ".acc-color-btn { padding: 7px 10px; border-radius: 8px; }"
        ".acc-swatch-dot { min-width: 14px; min-height: 14px; border-radius: 99px; "
        "  border: 1px solid alpha(currentColor, 0.25); }"
        ".acc-selected { outline: 2px solid @theme_selected_bg_color; outline-offset: -1px; "
        "  background-color: alpha(@theme_selected_bg_color, 0.18); }"
        ".acc-error { background-color: alpha(#e01b24, 0.14); color: #e01b24; "
        "  border: 1px solid alpha(#e01b24, 0.35); border-radius: 8px; padding: 8px 12px; }"
        ".acc-info { background-color: alpha(#2ec27e, 0.14); color: #26a269; "
        "  border: 1px solid alpha(#2ec27e, 0.35); border-radius: 8px; padding: 8px 12px; }");

    for (size_t i = 0; i < 15 && pos > 0 && (size_t)pos < sizeof(css); i++) {
        pos += snprintf(css + pos, sizeof(css) - (size_t)pos,
                        " .acc-dot-%zu { background-color: %s; }", i, CLEVO_COLORS[i].hex);
    }

    GtkCssProvider *p = gtk_css_provider_new();
#if GTK_CHECK_VERSION(4, 12, 0)
    gtk_css_provider_load_from_string(p, css);
#else
    gtk_css_provider_load_from_data(p, css, -1);
#endif
    gtk_style_context_add_provider_for_display(display, GTK_STYLE_PROVIDER(p),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(p);
}

static void on_tab_changed(GObject *obj, GParamSpec *pspec, gpointer data) {
    (void)obj; (void)pspec;
    AppState *st = (AppState *)data;
    const char *page = gtk_stack_get_visible_child_name(GTK_STACK(st->stack));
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
        const char *page = gtk_stack_get_visible_child_name(GTK_STACK(st->stack));
        if (page && strcmp(page, "battery") == 0)
            battery_update_ui(st);
    }
    return G_SOURCE_CONTINUE;
}

static gboolean on_key_pressed(GtkEventControllerKey *ctrl, guint keyval,
                               guint keycode, GdkModifierType state, gpointer data) {
    (void)ctrl; (void)keycode;
    AppState *st = (AppState *)data;
    if ((state & GDK_CONTROL_MASK) && (keyval == GDK_KEY_q || keyval == GDK_KEY_Q)) {
        gtk_window_close(GTK_WINDOW(st->window));
        return TRUE;
    }
    return FALSE;
}

static void on_activate(GtkApplication *app, gpointer data) {
    AppState *st = (AppState *)data;
    if (st->window) {
        gtk_window_present(GTK_WINDOW(st->window));
        return;
    }

    acc_apply_portal_color_scheme();
    fan_backend_init(&st->fan);
    kbd_backend_refresh(&st->kbd);
    battery_backend_init(&st->bat);
    st->cur_r = 0x00; st->cur_g = 0xff; st->cur_b = 0xff;
    st->cur_brightness = 255;
    st->saved_brightness = 255;
    kbd_get_brightness(&st->kbd, &st->cur_brightness);
    kbd_get_color(&st->kbd, &st->cur_r, &st->cur_g, &st->cur_b);
    if (st->cur_brightness > 0) st->saved_brightness = st->cur_brightness;

    st->window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(st->window), APP_TITLE);
    gtk_window_set_default_size(GTK_WINDOW(st->window), 760, 640);
    gtk_window_set_default_icon_name(APP_ID);
    gtk_window_set_icon_name(GTK_WINDOW(st->window), APP_ID);
    gtk_widget_set_size_request(st->window, 600, 520);

    install_css(gtk_widget_get_display(st->window));

    /* Unified HeaderBar with centered View Switcher (Fans | Curve | Keyboard) */
    GtkWidget *header = gtk_header_bar_new();
    st->stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(st->stack), GTK_STACK_TRANSITION_TYPE_CROSSFADE);
    gtk_stack_set_transition_duration(GTK_STACK(st->stack), 150);

    GtkWidget *switcher = gtk_stack_switcher_new();
    gtk_stack_switcher_set_stack(GTK_STACK_SWITCHER(switcher), GTK_STACK(st->stack));
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), switcher);

    st->status_badge = gtk_label_new("Checking…");
    gtk_widget_add_css_class(st->status_badge, "acc-pill");
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), st->status_badge);

    st->unlock_btn = gtk_button_new_with_label("Unlock Fans");
    g_signal_connect(st->unlock_btn, "clicked", G_CALLBACK(fan_on_unlock_clicked), st);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), st->unlock_btn);

    gtk_window_set_titlebar(GTK_WINDOW(st->window), header);

    /* Main content column */
    GtkWidget *outer = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    st->banner_revealer = gtk_revealer_new();
    st->banner_label = gtk_label_new("");
    gtk_label_set_wrap(GTK_LABEL(st->banner_label), TRUE);
    gtk_label_set_xalign(GTK_LABEL(st->banner_label), 0.0f);
    gtk_widget_set_margin_start(st->banner_label, 16);
    gtk_widget_set_margin_end(st->banner_label, 16);
    gtk_widget_set_margin_top(st->banner_label, 8);
    gtk_revealer_set_child(GTK_REVEALER(st->banner_revealer), st->banner_label);
    gtk_revealer_set_reveal_child(GTK_REVEALER(st->banner_revealer), FALSE);
    gtk_box_append(GTK_BOX(outer), st->banner_revealer);

    gtk_stack_add_titled(GTK_STACK(st->stack), fan_build_dashboard_tab(st), "fans", "Fans");
    gtk_stack_add_titled(GTK_STACK(st->stack), fan_build_curve_tab(st),     "curve", "Curve");
    gtk_stack_add_titled(GTK_STACK(st->stack), kbd_build_tab(st),           "keyboard", "Keyboard");
    gtk_stack_add_titled(GTK_STACK(st->stack), battery_build_tab(st),       "battery", "Battery");
    g_signal_connect(st->stack, "notify::visible-child-name", G_CALLBACK(on_tab_changed), st);
    gtk_widget_set_vexpand(st->stack, TRUE);
    gtk_box_append(GTK_BOX(outer), st->stack);

    gtk_window_set_child(GTK_WINDOW(st->window), outer);

    GtkEventController *keys = gtk_event_controller_key_new();
    g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key_pressed), st);
    gtk_widget_add_controller(st->window, keys);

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

    /* Avoid loading Vulkan/LLVM/NVIDIA/Intel GPU shader stacks (~130+ MB RSS)
       for a simple hardware utility; also keeps hybrid dGPU asleep.
       Users can still override by setting GSK_RENDERER explicitly. */
    setenv("GSK_RENDERER", "cairo", 0);

    GtkApplication *app = gtk_application_new(APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), &st);
    int rc = g_application_run(G_APPLICATION(app), argc, argv);

    if (st.fan_write_id != 0) g_source_remove(st.fan_write_id);
    if (st.fan_poll_id  != 0) g_source_remove(st.fan_poll_id);
    if (st.kbd_write_id != 0) g_source_remove(st.kbd_write_id);
    if (st.mon_brt) g_object_unref(st.mon_brt);
    if (st.mon_col) g_object_unref(st.mon_col);
    g_object_unref(app);
    return rc;
#endif
}
