#include "browser.h"

static Browser the_browser;
Browser *B = &the_browser;

#define WRAP(name) \
    static void wrap_##name(GSimpleAction *a, GVariant *p, gpointer d) { \
        (void)a; (void)p; name(NULL, d); }
WRAP(act_new_tab)
WRAP(act_private_tab)
WRAP(act_close_tab)
WRAP(act_reopen_tab)
WRAP(act_focus_address)
WRAP(act_back)
WRAP(act_forward)
WRAP(act_reload)
WRAP(act_find)
WRAP(act_find_next)
WRAP(act_find_prev)
WRAP(act_find_close)
WRAP(act_bookmark)
WRAP(act_reader)
WRAP(act_hide)
WRAP(act_hidden)
WRAP(act_history)
WRAP(act_downloads)
WRAP(act_passwords)
WRAP(act_settings)
WRAP(act_tab_switcher)
WRAP(act_split)
WRAP(act_split_left)
WRAP(act_split_right)
WRAP(act_float_video)
WRAP(act_tabs_side)
WRAP(act_escape)
WRAP(act_prev_tab)
WRAP(act_next_tab)
#undef WRAP

static void wrap_act_reload_hard(GSimpleAction *a, GVariant *p, gpointer d)
{
    (void)a; (void)p; (void)d;
    act_reload(NULL, GINT_TO_POINTER(1));
}

static void act_jump_action(GSimpleAction *a, GVariant *param, gpointer data)
{
    (void)a; (void)data;
    act_jump(NULL, GINT_TO_POINTER(g_variant_get_int32(param)));
}

#define ACT(name, fn) { (name), (fn), NULL, NULL, NULL, { 0, 0, 0 } }
static const GActionEntry ACTIONS[] = {
    ACT("new-tab", wrap_act_new_tab),
    ACT("private-tab", wrap_act_private_tab),
    ACT("close-tab", wrap_act_close_tab),
    ACT("reopen-tab", wrap_act_reopen_tab),
    ACT("focus-address", wrap_act_focus_address),
    ACT("back", wrap_act_back),
    ACT("forward", wrap_act_forward),
    ACT("reload", wrap_act_reload),
    ACT("reload-hard", wrap_act_reload_hard),
    ACT("find", wrap_act_find),
    ACT("find-next", wrap_act_find_next),
    ACT("find-prev", wrap_act_find_prev),
    ACT("find-close", wrap_act_find_close),
    ACT("bookmark", wrap_act_bookmark),
    ACT("reader", wrap_act_reader),
    ACT("hide", wrap_act_hide),
    ACT("hidden", wrap_act_hidden),
    ACT("history", wrap_act_history),
    ACT("downloads", wrap_act_downloads),
    ACT("passwords", wrap_act_passwords),
    ACT("settings", wrap_act_settings),
    ACT("tabs", wrap_act_tab_switcher),
    ACT("split", wrap_act_split),
    ACT("split-left", wrap_act_split_left),
    ACT("split-right", wrap_act_split_right),
    ACT("float-video", wrap_act_float_video),
    ACT("tabs-side", wrap_act_tabs_side),
    ACT("escape", wrap_act_escape),
    ACT("prev-tab", wrap_act_prev_tab),
    ACT("next-tab", wrap_act_next_tab),
    { "jump", act_jump_action, "i", NULL, NULL, { 0, 0, 0 } },
};
#undef ACT

void act_new_tab(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_new_tab(B, B->homepage, FALSE, TRUE);
    gtk_widget_grab_focus(B->entry);
}

void act_private_tab(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_new_tab(B, NULL, TRUE, TRUE);
    gtk_widget_grab_focus(B->entry);
    ui_status(B, "Private tab — nothing kept after it closes");
}

void act_close_tab(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active) ui_close_tab(B, B->active);
}

void act_reopen_tab(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    GHashTableIter iter;
    gpointer key, value;
    g_hash_table_iter_init(&iter, B->closed);
    if (!g_hash_table_iter_next(&iter, &key, &value)) {
        ui_status(B, "Nothing to reopen");
        return;
    }
    char *url = g_strdup(key);
    char *title = g_strdup(value);
    g_hash_table_iter_remove(&iter);
    ui_add_tab(B, url, title, FALSE, FALSE, TRUE);
    g_free(url);
    g_free(title);
}

void act_focus_address(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    gtk_widget_grab_focus(B->entry);
    gtk_editable_select_region(GTK_EDITABLE(B->entry), 0, -1);
}

void act_back(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active && B->active->view) webkit_web_view_go_back(B->active->view);
}

void act_forward(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active && B->active->view) webkit_web_view_go_forward(B->active->view);
}

void act_reload(GtkButton *btn, gpointer data)
{
    (void)btn;
    if (!B->active || !B->active->view) return;
    if (data) webkit_web_view_reload_bypass_cache(B->active->view);
    else webkit_web_view_reload(B->active->view);
}

void act_find(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_find(B, TRUE);
}

void act_find_next(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active) web_find(B->active, gtk_editable_get_text(GTK_EDITABLE(B->find_entry)), 1);
}

void act_find_prev(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active) web_find(B->active, gtk_editable_get_text(GTK_EDITABLE(B->find_entry)), -1);
}

void act_find_close(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_find(B, FALSE);
}

void act_bookmark(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (!B->active || !B->active->url) return;
    cfg_toggle_bookmark(B->active->url, B->active->title);
    ui_update_state(B->active);
    ui_status(B, cfg_has_bookmark(B->active->url) ? "Bookmarked" : "Bookmark removed");
}

void act_reader(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    web_reader(B->active);
}

void act_hide(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (!B->active || !B->active->view) return;
    web_script(B->active->view, "window.__searchHidePick=true;");
    ui_status(B, "Click the thing you want gone on this site");
}

void act_hidden(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_panel(B, "hidden");
}

void act_history(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_panel(B, "history");
}

void act_downloads(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_panel(B, "downloads");
}

void act_passwords(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_panel(B, "passwords");
}

void act_settings(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_panel(B, "settings");
}

void act_tab_switcher(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_panel(B, "tabs");
}

void act_split(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    g_free(B->right_url);
    B->right_url = g_strdup(B->active && B->active->url ? B->active->url : B->homepage);
    if (B->right_view) webkit_web_view_load_uri(WEBKIT_WEB_VIEW(B->right_view), B->right_url);
    else {
        ui_split(B, TRUE);
    }
    ui_status(B, B->split ? "Two pages side by side" : "One page");
}

void act_split_left(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active && B->active->view) gtk_widget_grab_focus(GTK_WIDGET(B->active->view));
}

void act_split_right(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->right_view) gtk_widget_grab_focus(B->right_view);
}

void act_float_video(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->active && B->active->view) web_float_video(B, B->active->view);
    else ui_status(B, "No page to lift a video from");
}

void act_tabs_side(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    g_free(B->tabs_side);
    B->tabs_side = g_strdup(g_strcmp0(B->tabs_side, "top") == 0 ? "left" : "top");
    cfg_save_settings(B);
    ui_apply_theme(B);
}

void act_escape(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    ui_show_find(B, FALSE);
    gtk_popover_popdown(GTK_POPOVER(B->suggest_popover));
    gtk_popover_popdown(GTK_POPOVER(B->panel_popover));
    gtk_widget_grab_focus(B->entry);
}

void act_jump(GtkButton *btn, gpointer data)
{
    (void)btn;
    guint n = GPOINTER_TO_INT(data);
    if (n < 1 || n > B->tabs->len) return;
    ui_activate_tab(B, g_ptr_array_index(B->tabs, n - 1));
}

void act_prev_tab(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->tabs->len < 2 || !B->active) return;
    guint i = 0;
    for (; i < B->tabs->len; i++)
        if (g_ptr_array_index(B->tabs, i) == B->active) break;
    i = (i + B->tabs->len - 1) % B->tabs->len;
    ui_activate_tab(B, g_ptr_array_index(B->tabs, i));
}

void act_next_tab(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    if (B->tabs->len < 2 || !B->active) return;
    guint i = 0;
    for (; i < B->tabs->len; i++)
        if (g_ptr_array_index(B->tabs, i) == B->active) break;
    ui_activate_tab(B, g_ptr_array_index(B->tabs, (i + 1) % B->tabs->len));
}

static void on_startup(GtkApplication *app, gpointer data)
{
    (void)data;
    B->app = app;
    B->tabs = g_ptr_array_new();
    B->css = gtk_css_provider_new();
    cfg_init();
    cfg_load_settings(B);
    web_init(B);
}

static void on_activate(GtkApplication *app, gpointer data)
{
    (void)data;
    if (!B->window) {
        ui_build_window(B);
        g_action_map_add_action_entries(G_ACTION_MAP(B->window),
                                        ACTIONS, G_N_ELEMENTS(ACTIONS), B);

        const char *accels[][3] = {
            { "<Control>t", NULL },
            { "<Control><Shift>n", NULL },
            { "<Control>w", NULL },
            { "<Control><Shift>t", NULL },
            { "<Control>l", NULL },
            { "<Control>bracketleft", NULL },
            { "<Control>bracketright", NULL },
            { "<Control>r", NULL },
            { "<Control><Alt>r", NULL },
            { "<Control>f", NULL },
            { "<Control>d", NULL },
            { "<Control><Shift>r", NULL },
            { "<Control><Shift>h", NULL },
            { "<Control><Shift>u", NULL },
            { "<Control>y", NULL },
            { "<Control><Shift>j", NULL },
            { "<Control><Alt>l", NULL },
            { "<Control>comma", NULL },
            { "<Control>k", NULL },
            { "<Control><Alt>n", NULL },
            { "<Control><Alt>Left", NULL },
            { "<Control><Alt>Right", NULL },
            { "<Control><Shift>p", NULL },
            { "<Control><Shift>s", NULL },
            { "Escape", NULL },
            { "<Control>Page_Up", NULL },
            { "<Control>Page_Down", NULL },
        };
        const char *names[] = {
            "win.new-tab", "win.private-tab", "win.close-tab", "win.reopen-tab",
            "win.focus-address", "win.back", "win.forward", "win.reload",
            "win.reload-hard", "win.find", "win.bookmark", "win.reader", "win.hide", "win.hidden",
            "win.history", "win.downloads", "win.passwords", "win.settings",
            "win.tabs", "win.split", "win.split-left", "win.split-right",
            "win.float-video", "win.tabs-side", "win.escape", "win.prev-tab",
            "win.next-tab",
        };
        for (guint i = 0; i < G_N_ELEMENTS(names); i++)
            gtk_application_set_accels_for_action(app, names[i], accels[i]);

        const char *jump_accels[9][2];
        char jump_actions[9][32];
        for (int i = 0; i < 9; i++) {
            jump_accels[i][0] = g_strdup_printf("<Control>%d", i + 1);
            jump_accels[i][1] = NULL;
            g_snprintf(jump_actions[i], sizeof(jump_actions[i]), "win.jump(%d)", i + 1);
            gtk_application_set_accels_for_action(app, jump_actions[i], jump_accels[i]);
        }
        for (int i = 0; i < 9; i++) g_free((void *)jump_accels[i][0]);

        JsonArray *session = cfg_session();
        if (json_array_get_length(session) == 0) {
            ui_add_tab(B, B->homepage, NULL, FALSE, FALSE, TRUE);
        } else {
            for (guint i = 0; i < json_array_get_length(session); i++) {
                JsonObject *o = json_array_get_object_element(session, i);
                ui_add_tab(B,
                    json_object_get_string_member_with_default(o, "url", "about:blank"),
                    json_object_get_string_member_with_default(o, "title", "New tab"),
                    json_object_get_boolean_member_with_default(o, "pinned", FALSE),
                    json_object_get_boolean_member_with_default(o, "private", FALSE),
                    i == 0);
            }
            if (!B->active) ui_activate_tab(B, g_ptr_array_index(B->tabs, 0));
        }
        json_array_unref(session);
    }
    gtk_window_present(GTK_WINDOW(B->window));
}

GtkApplication *search_application_new(void)
{
    GtkApplication *app = gtk_application_new(APP_ID, G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "startup", G_CALLBACK(on_startup), NULL);
    g_signal_connect(app, "activate", G_CALLBACK(on_activate), NULL);
    return app;
}

int main(int argc, char **argv)
{
    GtkApplication *app = search_application_new();
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}
