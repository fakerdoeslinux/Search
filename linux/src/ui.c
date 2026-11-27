#include "browser.h"
#include <string.h>

static Tab *find_tab(guint64 id)
{
    for (guint i = 0; i < B->tabs->len; i++) {
        Tab *t = g_ptr_array_index(B->tabs, i);
        if (t->id == id) return t;
    }
    return NULL;
}

static void set_payload(GtkWidget *w, const char *key, const char *value)
{
    g_object_set_data_full(G_OBJECT(w), key, g_strdup(value), g_free);
}

static void set_tab_id(GtkWidget *w, Tab *t)
{
    char id[32];
    g_snprintf(id, sizeof(id), "%" G_GUINT64_FORMAT, t->id);
    set_payload(w, "tab-id", id);
}

static Tab *widget_tab(GtkWidget *w)
{
    const char *id = g_object_get_data(G_OBJECT(w), "tab-id");
    if (!id) return NULL;
    return find_tab(g_ascii_strtoull(id, NULL, 10));
}

static GtkWidget *action_row(const char *title, const char *sub,
                             GCallback cb, gpointer data, const char *payload)
{
    GtkWidget *btn = gtk_button_new();
    compat_add_class(btn, "flat");
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    GtkWidget *label = gtk_label_new(title);
    gtk_widget_set_halign(label, GTK_ALIGN_START);
    gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
    gtk_box_append(GTK_BOX(box), label);
    if (sub) {
        GtkWidget *small = gtk_label_new(sub);
        compat_add_class(small, "dim-label");
        gtk_widget_set_halign(small, GTK_ALIGN_START);
        gtk_label_set_ellipsize(GTK_LABEL(small), PANGO_ELLIPSIZE_MIDDLE);
        gtk_box_append(GTK_BOX(box), small);
    }
    gtk_button_set_child(GTK_BUTTON(btn), box);
    if (payload) set_payload(btn, "payload", payload);
    g_signal_connect(btn, "clicked", cb, data);
    return btn;
}

static void on_clear_history(GtkButton *btn, gpointer data);

static void panel_navigate(GtkButton *btn, gpointer data)
{
    (void)data;
    const char *url = g_object_get_data(G_OBJECT(btn), "payload");
    if (!url || !B->active) return;
    web_navigate(B->active, url);
    gtk_popover_popdown(GTK_POPOVER(B->panel_popover));
    gtk_widget_grab_focus(B->entry);
}

static void add_heading(GtkWidget *box, const char *text)
{
    GtkWidget *l = gtk_label_new(text);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    compat_add_class(l, "heading");
    gtk_box_append(GTK_BOX(box), l);
}

static void panel_history(void)
{
    JsonArray *a = cfg_history();
    add_heading(B->panel_box, "History");

    guint n = json_array_get_length(a);
    for (guint i = 0; i < n; i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        const char *url = json_object_get_string_member_with_default(o, "url", "");
        const char *title = json_object_get_string_member_with_default(o, "title", url);
        gtk_box_append(GTK_BOX(B->panel_box),
            action_row(title, url, G_CALLBACK(panel_navigate), NULL, url));
    }
    if (n == 0) gtk_box_append(GTK_BOX(B->panel_box), gtk_label_new("Nothing yet"));
    json_array_unref(a);
    GtkWidget *clear = gtk_button_new_with_label("Clear history");
    g_signal_connect(clear, "clicked", G_CALLBACK(on_clear_history), NULL);
    gtk_box_append(GTK_BOX(B->panel_box), clear);
}

static void on_bookmark_remove(GtkButton *btn, gpointer data)
{
    (void)data;
    const char *url = g_object_get_data(G_OBJECT(btn), "payload");
    if (url) cfg_remove_bookmark(url);
    ui_show_panel(B, "bookmarks");
}

static void panel_bookmarks(void)
{
    JsonArray *a = cfg_bookmarks();
    add_heading(B->panel_box, "Bookmarks");
    for (guint i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        const char *url = json_object_get_string_member_with_default(o, "url", "");
        const char *title = json_object_get_string_member_with_default(o, "title", url);
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_box_append(GTK_BOX(row), action_row(title, url,
            G_CALLBACK(panel_navigate), NULL, url));
        GtkWidget *del = compat_button_icon("user-trash-symbolic");
        set_payload(del, "payload", url);
        g_signal_connect(del, "clicked", G_CALLBACK(on_bookmark_remove), NULL);
        gtk_box_append(GTK_BOX(row), del);
        gtk_box_append(GTK_BOX(B->panel_box), row);
    }
    if (json_array_get_length(a) == 0)
        gtk_box_append(GTK_BOX(B->panel_box), gtk_label_new("No bookmarks yet — press Ctrl+D"));
    json_array_unref(a);
}

static void panel_tabs(void)
{
    add_heading(B->panel_box, "Open tabs");
    for (guint i = 0; i < B->tabs->len; i++) {
        Tab *t = g_ptr_array_index(B->tabs, i);
        GtkWidget *btn = action_row(t->title ? t->title : "New tab",
                                    t->url ? t->url : NULL,
                                    G_CALLBACK(panel_navigate), NULL,
                                    t->url ? t->url : "about:blank");
        set_tab_id(btn, t);
        gtk_box_append(GTK_BOX(B->panel_box), btn);
        g_signal_connect(btn, "clicked", G_CALLBACK(ui_activate_by_id), B);
    }
}

static void on_pass_remove(GtkButton *btn, gpointer data)
{
    (void)data;
    const char *pair = g_object_get_data(G_OBJECT(btn), "payload");
    if (!pair) return;
    char **parts = g_strsplit(pair, "\t", 2);
    if (parts[0] && parts[1]) cfg_pass_remove(parts[0], parts[1]);
    g_strfreev(parts);
    ui_show_panel(B, "passwords");
}

static void on_pass_save(GtkButton *btn, gpointer data)
{
    GtkWidget *box = GTK_WIDGET(data);
    GtkWidget *origin = g_object_get_data(G_OBJECT(box), "origin");
    GtkWidget *user = g_object_get_data(G_OBJECT(box), "user");
    GtkWidget *pass = g_object_get_data(G_OBJECT(box), "pass");
    const char *o = gtk_editable_get_text(GTK_EDITABLE(origin));
    const char *u = gtk_editable_get_text(GTK_EDITABLE(user));
    const char *p = gtk_editable_get_text(GTK_EDITABLE(pass));
    if (*o && *u && *p) {
        cfg_pass_set(o, u, p);
        ui_status(B, "Password saved");
        ui_show_panel(B, "passwords");
    }
    (void)btn;
}

static void panel_passwords(void)
{
    add_heading(B->panel_box, "Passwords");
    JsonArray *a = cfg_pass_list();
    for (guint i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        const char *origin = json_object_get_string_member_with_default(o, "origin", "");
        const char *user = json_object_get_string_member_with_default(o, "username", "");
        char *pair = g_strdup_printf("%s\t%s", origin, user);
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        GtkWidget *l = gtk_label_new(g_strdup_printf("%s — %s", origin, user));
        gtk_widget_set_hexpand(l, TRUE);
        gtk_widget_set_halign(l, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(row), l);
        GtkWidget *del = compat_button_icon("user-trash-symbolic");
        set_payload(del, "payload", pair);
        g_signal_connect(del, "clicked", G_CALLBACK(on_pass_remove), NULL);
        gtk_box_append(GTK_BOX(row), del);
        g_object_set_data_full(G_OBJECT(del), "pair", pair, g_free);
        gtk_box_append(GTK_BOX(B->panel_box), row);
    }
    json_array_unref(a);

    GtkWidget *form = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *origin = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(origin), "site.example");
    GtkWidget *user = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(user), "username");
    GtkWidget *pass = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(pass), "password");
    gtk_entry_set_input_purpose(GTK_ENTRY(pass), GTK_INPUT_PURPOSE_PASSWORD);
    GtkWidget *save = gtk_button_new_with_label("Save password");
    g_object_set_data(G_OBJECT(form), "origin", origin);
    g_object_set_data(G_OBJECT(form), "user", user);
    g_object_set_data(G_OBJECT(form), "pass", pass);
    g_signal_connect(save, "clicked", G_CALLBACK(on_pass_save), form);
    gtk_box_append(GTK_BOX(form), origin);
    gtk_box_append(GTK_BOX(form), user);
    gtk_box_append(GTK_BOX(form), pass);
    gtk_box_append(GTK_BOX(form), save);
    gtk_box_append(GTK_BOX(B->panel_box), form);
}

static void on_hidden_remove(GtkButton *btn, gpointer data)
{
    (void)data;
    const char *pair = g_object_get_data(G_OBJECT(btn), "payload");
    if (!pair) return;
    char **parts = g_strsplit(pair, "\t", 2);
    if (parts[0] && parts[1]) cfg_hidden_remove(parts[0], parts[1]);
    g_strfreev(parts);
    if (B->active) web_apply_hidden(B->active->view, web_host(B->active->url));
    ui_show_panel(B, "hidden");
}

static void panel_hidden(void)
{
    add_heading(B->panel_box, "Hidden on sites");
    GList *hosts = json_object_get_members(B->hidden);
    for (GList *h = hosts; h; h = h->next) {
        const char *host = h->data;
        JsonArray *a = json_object_get_array_member(B->hidden, host);
        for (guint i = 0; i < json_array_get_length(a); i++) {
            const char *sel = json_array_get_string_element(a, i);
            char *pair = g_strdup_printf("%s\t%s", host, sel);
            GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
            GtkWidget *l = gtk_label_new(g_strdup_printf("%s — %s", host, sel));
            gtk_label_set_ellipsize(GTK_LABEL(l), PANGO_ELLIPSIZE_MIDDLE);
            gtk_widget_set_hexpand(l, TRUE);
            gtk_widget_set_halign(l, GTK_ALIGN_START);
            gtk_box_append(GTK_BOX(row), l);
            GtkWidget *del = compat_button_icon("user-trash-symbolic");
            g_object_set_data_full(G_OBJECT(del), "payload", pair, g_free);
            g_signal_connect(del, "clicked", G_CALLBACK(on_hidden_remove), NULL);
            gtk_box_append(GTK_BOX(row), del);
            gtk_box_append(GTK_BOX(B->panel_box), row);
        }
    }
    g_list_free(hosts);
}

static void on_download_open(GtkButton *btn, gpointer data)
{
    (void)data;
    const char *path = g_object_get_data(G_OBJECT(btn), "payload");
    if (!path) return;
    char *uri = g_filename_to_uri(path, NULL, NULL);
    if (uri) {
        GError *error = NULL;
        if (!g_app_info_launch_default_for_uri(uri, NULL, &error)) {
            ui_status(B, error->message);
            g_clear_error(&error);
        }
    }
    g_free(uri);
}

static void panel_downloads(void)
{
    add_heading(B->panel_box, "Downloads");
    char *dir = g_build_filename(g_get_home_dir(), "Downloads", NULL);
    GDir *d = g_dir_open(dir, 0, NULL);
    if (d) {
        const char *name;
        guint shown = 0;
        while ((name = g_dir_read_name(d)) && shown < 50) {
            char *path = g_build_filename(dir, name, NULL);
            if (!g_file_test(path, G_FILE_TEST_IS_REGULAR)) { g_free(path); continue; }
            GtkWidget *btn = action_row(name, path, G_CALLBACK(on_download_open), NULL, path);
            g_object_set_data_full(G_OBJECT(btn), "payload", path, g_free);
            gtk_box_append(GTK_BOX(B->panel_box), btn);
            shown++;
        }
        g_dir_close(d);
        if (shown == 0) gtk_box_append(GTK_BOX(B->panel_box), gtk_label_new("No downloads yet"));
    }
    g_free(dir);
}

static gboolean clear_status(gpointer data)
{
    (void)data;
    gtk_label_set_text(GTK_LABEL(B->status), "");
    B->status_source = 0;
    return FALSE;
}

static void on_clear_history(GtkButton *btn, gpointer data)
{
    (void)btn; (void)data;
    cfg_clear_history();
    ui_show_panel(B, "history");
}

static void on_settings_save(GtkButton *btn, gpointer data)
{
    (void)btn;
    GtkWidget *form = data;
    GtkWidget *engine = g_object_get_data(G_OBJECT(form), "engine");
    GtkWidget *home = g_object_get_data(G_OBJECT(form), "home");
    GtkWidget *theme = g_object_get_data(G_OBJECT(form), "theme");
    GtkWidget *side = g_object_get_data(G_OBJECT(form), "side");
    GtkWidget *font = g_object_get_data(G_OBJECT(form), "font");
    GtkWidget *shield = g_object_get_data(G_OBJECT(form), "shield");
    GtkWidget *art = g_object_get_data(G_OBJECT(form), "art");
    g_free(B->search_url);
    B->search_url = g_strdup(gtk_editable_get_text(GTK_EDITABLE(engine)));
    g_free(B->homepage);
    B->homepage = g_strdup(gtk_editable_get_text(GTK_EDITABLE(home)));
    g_free(B->theme);
    B->theme = g_strdup(gtk_editable_get_text(GTK_EDITABLE(theme)));
    g_free(B->tabs_side);
    B->tabs_side = g_strdup(gtk_editable_get_text(GTK_EDITABLE(side)));
    B->font_size = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(font));
    B->shield = gtk_check_button_get_active(GTK_CHECK_BUTTON(shield));
    B->blank_art = gtk_check_button_get_active(GTK_CHECK_BUTTON(art));
    cfg_save_settings(B);
    ui_apply_theme(B);
    ui_status(B, "Settings saved");
}

static GtkWidget *labeled_entry(GtkWidget *form, const char *label, const char *value)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *l = gtk_label_new(label);
    gtk_widget_set_size_request(l, 90, -1);
    gtk_widget_set_halign(l, GTK_ALIGN_END);
    GtkWidget *e = gtk_entry_new();
    gtk_entry_set_text(GTK_ENTRY(e), value);
    gtk_widget_set_hexpand(e, TRUE);
    gtk_box_append(GTK_BOX(box), l);
    gtk_box_append(GTK_BOX(box), e);
    gtk_box_append(GTK_BOX(form), box);
    return e;
}

static void panel_settings(void)
{
    add_heading(B->panel_box, "Settings");
    GtkWidget *form = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    GtkWidget *engine = labeled_entry(form, "Search", B->search_url);
    GtkWidget *home = labeled_entry(form, "Home", B->homepage);
    GtkWidget *theme = labeled_entry(form, "Theme", B->theme);
    GtkWidget *side = labeled_entry(form, "Tabs", B->tabs_side);
    GtkWidget *font = gtk_spin_button_new_with_range(10, 30, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(font), B->font_size);
    GtkWidget *fontrow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    GtkWidget *fl = gtk_label_new("Font size");
    gtk_widget_set_size_request(fl, 90, -1);
    gtk_widget_set_halign(fl, GTK_ALIGN_END);
    gtk_box_append(GTK_BOX(fontrow), fl);
    gtk_box_append(GTK_BOX(fontrow), font);
    gtk_box_append(GTK_BOX(form), fontrow);
    GtkWidget *shield = gtk_check_button_new_with_label("Block trackers before pages load");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(shield), B->shield);
    GtkWidget *art = gtk_check_button_new_with_label("Mural behind blank tabs");
    gtk_check_button_set_active(GTK_CHECK_BUTTON(art), B->blank_art);
    gtk_box_append(GTK_BOX(form), shield);
    gtk_box_append(GTK_BOX(form), art);
    GtkWidget *save = gtk_button_new_with_label("Save settings");
    g_signal_connect(save, "clicked", G_CALLBACK(on_settings_save), form);
    gtk_box_append(GTK_BOX(form), save);
    g_object_set_data(G_OBJECT(form), "engine", engine);
    g_object_set_data(G_OBJECT(form), "home", home);
    g_object_set_data(G_OBJECT(form), "theme", theme);
    g_object_set_data(G_OBJECT(form), "side", side);
    g_object_set_data(G_OBJECT(form), "font", font);
    g_object_set_data(G_OBJECT(form), "shield", shield);
    g_object_set_data(G_OBJECT(form), "art", art);
    gtk_box_append(GTK_BOX(B->panel_box), form);
}

void ui_show_panel(Browser *b, const char *kind)
{
    for (GtkWidget *child = compat_first_child(b->panel_box); child; ) {
        GtkWidget *next = compat_next_sibling(child);
        gtk_box_remove(GTK_BOX(b->panel_box), child);
        child = next;
    }
    if (g_strcmp0(kind, "history") == 0) panel_history();
    else if (g_strcmp0(kind, "bookmarks") == 0) panel_bookmarks();
    else if (g_strcmp0(kind, "passwords") == 0) panel_passwords();
    else if (g_strcmp0(kind, "downloads") == 0) panel_downloads();
    else if (g_strcmp0(kind, "hidden") == 0) panel_hidden();
    else if (g_strcmp0(kind, "settings") == 0) panel_settings();
    else if (g_strcmp0(kind, "tabs") == 0) panel_tabs();
    else if (g_strcmp0(kind, "clear-history") == 0) { cfg_clear_history(); panel_history(); }
    else add_heading(b->panel_box, "Search");
    gtk_popover_popup(GTK_POPOVER(b->panel_popover));
}

void ui_status(Browser *b, const char *text)
{
    gtk_label_set_text(GTK_LABEL(b->status), text ? text : "");
    if (b->status_source) g_source_remove(b->status_source);
    b->status_source = g_timeout_add_seconds(5, clear_status, NULL);
}

/* ---- tabs ---------------------------------------------------------- */

static void on_tab_click(GtkButton *btn, gpointer data)
{
    (void)data;
    Tab *t = widget_tab(GTK_WIDGET(btn));
    if (t) ui_activate_tab(B, t);
    gtk_popover_popdown(GTK_POPOVER(B->panel_popover));
}

void ui_activate_by_id(GtkButton *btn, gpointer data)
{
    (void)data;
    Tab *t = widget_tab(GTK_WIDGET(btn));
    if (t) ui_activate_tab(B, t);
    gtk_popover_popdown(GTK_POPOVER(B->panel_popover));
}

static void on_tab_close_click(GtkButton *btn, gpointer data)
{
    (void)data;
    Tab *t = widget_tab(GTK_WIDGET(btn));
    if (t) ui_close_tab(B, t);
}

void ui_rebuild_tab_strip(Browser *b)
{
    for (GtkWidget *child = compat_first_child(b->tab_strip); child; ) {
        GtkWidget *next = compat_next_sibling(child);
        gtk_box_remove(GTK_BOX(b->tab_strip), child);
        child = next;
    }
    for (guint i = 0; i < b->tabs->len; i++) {
        Tab *t = g_ptr_array_index(b->tabs, i);
        GtkWidget *btn = gtk_button_new();
        compat_add_class(btn, "tab-button");
        if (t == b->active) compat_add_class(btn, "active");
        if (t->pinned) compat_add_class(btn, "pinned");
        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        const char *text = t->title ? t->title : "New tab";
        if (t->pinned && *text) {
            char one[2] = { g_ascii_toupper(text[0]), 0 };
            t->label = gtk_label_new(one);
        } else {
            t->label = gtk_label_new(text);
            gtk_label_set_ellipsize(GTK_LABEL(t->label), PANGO_ELLIPSIZE_END);
            gtk_label_set_max_width_chars(GTK_LABEL(t->label), 22);
        }
        gtk_widget_set_hexpand(t->label, TRUE);
        gtk_widget_set_halign(t->label, GTK_ALIGN_START);
        gtk_box_append(GTK_BOX(box), t->label);
        GtkWidget *close = compat_button_icon("window-close-symbolic");
        compat_add_class(close, "tab-close");
        gtk_widget_set_tooltip_text(close, "Close tab");
        set_tab_id(btn, t);
        set_tab_id(close, t);
        g_signal_connect(btn, "clicked", G_CALLBACK(on_tab_click), NULL);
        g_signal_connect(close, "clicked", G_CALLBACK(on_tab_close_click), NULL);
        gtk_box_append(GTK_BOX(box), close);
        gtk_button_set_child(GTK_BUTTON(btn), box);
        t->button = btn;
        gtk_box_append(GTK_BOX(b->tab_strip), btn);
    }
}

void ui_refresh_tab(Tab *t)
{
    if (!t) return;
    if (t->label) {
        const char *text = t->title ? t->title : "New tab";
        if (t->pinned && *text) {
            char one[2] = { g_ascii_toupper(text[0]), 0 };
            gtk_label_set_text(GTK_LABEL(t->label), one);
        } else {
            gtk_label_set_text(GTK_LABEL(t->label), text);
        }
    }
    char *title = g_strdup_printf("%s — %s", t->title ? t->title : "New tab", APP_NAME);
    gtk_window_set_title(GTK_WINDOW(B->window), title);
    g_free(title);
    ui_rebuild_tab_strip(B);
}

void ui_update_state(Tab *t)
{
    if (!t) return;
    gboolean back = t->view && webkit_web_view_can_go_back(t->view);
    gboolean forward = t->view && webkit_web_view_can_go_forward(t->view);
    gtk_widget_set_sensitive(B->back_btn, back);
    gtk_widget_set_sensitive(B->forward_btn, forward);
    gboolean marked = t->url && cfg_has_bookmark(t->url);
    compat_button_set_icon(GTK_BUTTON(B->bookmark_btn),
                           marked ? "star-filled-symbolic" : "star-symbolic");
    cfg_save_session();
}

void ui_set_entry(Tab *t, const char *text)
{
    if (!t) return;
    gtk_entry_set_text(GTK_ENTRY(B->entry), text ? text : "");
}

void ui_activate_tab(Browser *b, Tab *t)
{
    if (!t) return;
    b->active = t;
    if (!t->view) {
        web_create_view(t);
        compat_stack_add_child(GTK_STACK(b->stack), GTK_WIDGET(t->view));
        if (t->url && g_strcmp0(t->url, "about:blank") != 0)
            web_load_url(t->view, t->url, b);
    }
    gtk_stack_set_visible_child(GTK_STACK(b->stack), GTK_WIDGET(t->view));
    ui_set_entry(t, (t->url && g_strcmp0(t->url, "about:blank") != 0) ? t->url : "");
    ui_refresh_tab(t);
    ui_update_state(t);
    web_apply_hidden(t->view, web_host(t->url));
    ui_show_find(b, FALSE);
}

void ui_add_tab(Browser *b, const char *url, const char *title,
                gboolean pinned, gboolean private, gboolean activate)
{
    Tab *t = g_new0(Tab, 1);
    t->id = g_get_monotonic_time();
    while (find_tab(t->id)) t->id++;
    t->browser = b;
    t->url = g_strdup(url ? url : "about:blank");
    t->title = g_strdup(title ? title : "New tab");
    t->pinned = pinned;
    t->private = private;
    g_ptr_array_add(b->tabs, t);
    if (activate) ui_activate_tab(b, t);
    else ui_rebuild_tab_strip(b);
    cfg_save_session();
}

Tab *ui_new_tab(Browser *b, const char *url, gboolean private, gboolean activate)
{
    ui_add_tab(b, url, NULL, FALSE, private, activate);
    return b->active;
}

void ui_close_tab(Browser *b, Tab *t)
{
    if (!t) return;
    if (t->url && g_strcmp0(t->url, "about:blank") != 0)
        g_hash_table_insert(b->closed, g_strdup(t->url), g_strdup(t->title));
    if (t->view) gtk_stack_remove(GTK_STACK(b->stack), GTK_WIDGET(t->view));
    guint index = 0;
    for (guint i = 0; i < b->tabs->len; i++)
        if (g_ptr_array_index(b->tabs, i) == t) { index = i; break; }
    g_ptr_array_remove(b->tabs, t);
    if (b->active == t) {
        b->active = NULL;
        if (b->tabs->len) {
            guint next = index < b->tabs->len ? index : b->tabs->len - 1;
            ui_activate_tab(b, g_ptr_array_index(b->tabs, next));
        } else {
            ui_add_tab(b, b->homepage, NULL, FALSE, FALSE, TRUE);
        }
    }
    g_free(t->url);
    g_free(t->title);
    g_free(t);
    ui_rebuild_tab_strip(b);
    cfg_save_session();
}

/* ---- find, theme, split, downloads --------------------------------- */

void ui_show_find(Browser *b, gboolean show)
{
    gtk_widget_set_visible(b->find_bar, show);
    if (show) gtk_widget_grab_focus(b->find_entry);
    else if (b->active && b->active->view) {
        WebKitFindController *f = webkit_web_view_get_find_controller(b->active->view);
        webkit_find_controller_search_finish(f);
    }
}

void ui_apply_theme(Browser *b)
{
    const char *body = "#ffffff";
    const char *text = "#202124";
    const char *chrome = "#f6f7f9";
    const char *line = "#d9dce1";
    const char *mural = "linear-gradient(135deg,#1b2a41 0%,#315b7d 45%,#c16e70 100%)";
    if (g_strcmp0(b->theme, "dark") == 0) {
        body = "#151719"; text = "#e8eaed"; chrome = "#202225"; line = "#34373b";
    } else if (g_strcmp0(b->theme, "system") == 0) {
        GSettingsSchema *schema = g_settings_schema_source_lookup(
            g_settings_schema_source_get_default(), "org.gnome.desktop.interface", TRUE);
        if (schema) {
            GSettings *s = g_settings_new_full(schema, NULL, NULL);
            char *scheme = g_settings_get_string(s, "color-scheme");
            if (scheme && strstr(scheme, "dark")) {
                body = "#151719"; text = "#e8eaed"; chrome = "#202225"; line = "#34373b";
            }
            g_free(scheme);
            g_object_unref(s);
        }
    }
    char *css = g_strdup_printf(
        "window, .search-window { background: %s; color: %s; }\n"
        ".search-top { background: %s; border-bottom: 1px solid %s; padding: 6px; }\n"
        ".search-address { background: %s; color: %s; border: 1px solid %s; "
        "border-radius: 18px; padding: 8px 12px; min-width: 340px; }\n"
        ".tab-button { background: transparent; border-radius: 8px; padding: 6px 8px; }\n"
        ".tab-button.active { background: %s; color: %s; }\n"
        ".tab-button.pinned { min-width: 34px; }\n"
        ".tab-close { padding: 0 4px; min-width: 18px; min-height: 18px; }\n"
        ".search-strip { background: %s; border-right: 1px solid %s; min-width: 116px; }\n"
        ".search-strip.top { border-right: 0; border-bottom: 1px solid %s; min-height: 40px; }\n"
        ".blank-art { background: %s; }\n"
        ".blank-mark { font-size: 48px; font-weight: 700; letter-spacing: .32em; }\n"
        ".search-status { font-size: 11px; color: %s; padding: 2px 8px; }\n"
        ".heading { font-weight: bold; font-size: 1.1em; }\n"
        "list > row { padding: 8px; }\n",
        chrome, text, chrome, line, body, text, line,
        line, text, chrome, line, line, mural, text);
    gtk_css_provider_load_from_string(b->css, css);
    g_free(css);
    GdkDisplay *display = gdk_display_get_default();
    if (display)
        gtk_style_context_add_provider_for_display(display,
            GTK_STYLE_PROVIDER(b->css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

    gboolean top = g_strcmp0(b->tabs_side, "top") == 0;
    gtk_orientable_set_orientation(GTK_ORIENTABLE(b->tab_strip),
        top ? GTK_ORIENTATION_HORIZONTAL : GTK_ORIENTATION_VERTICAL);
    compat_add_class(b->tab_strip, "search-strip");
    if (top) compat_add_class(b->tab_strip, "top");
    else compat_remove_class(b->tab_strip, "top");
    if (b->blank_page) {
        if (b->blank_art) compat_add_class(b->blank_page, "blank-art");
        else compat_remove_class(b->blank_page, "blank-art");
    }
}

void ui_split(Browser *b, gboolean on)
{
    b->split = on;
    if (!on) {
        compat_paned_set_end(b->paned, NULL);
        b->right_view = NULL;
        return;
    }
    if (!b->right_view) {
        b->right_view = webkit_web_view_new_with_context(b->context);
        webkit_web_view_load_uri(WEBKIT_WEB_VIEW(b->right_view),
                                 b->right_url ? b->right_url : b->homepage);
    }
    compat_paned_set_end(b->paned, b->right_view);
    gtk_widget_set_visible(b->right_view, TRUE);
}

static gchar *download_target(const char *uri)
{
    GFile *file = g_file_new_for_uri(uri);
    char *base = g_file_get_basename(file);
    g_object_unref(file);
    if (!base || !*base) { g_free(base); return g_strdup("download"); }
    char *dir = g_build_filename(g_get_home_dir(), "Downloads", NULL);
    g_mkdir_with_parents(dir, 0700);
    char *path = g_build_filename(dir, base, NULL);
    if (g_file_test(path, G_FILE_TEST_EXISTS)) {
        for (int i = 1; i < 1000; i++) {
            char *dot = strrchr(base, '.');
            char *alt = dot ? g_strdup_printf("%.*s-%d%s", (int)(dot - base), base, i, dot)
                            : g_strdup_printf("%s-%d", base, i);
            g_free(path);
            path = g_build_filename(dir, alt, NULL);
            g_free(alt);
            if (!g_file_test(path, G_FILE_TEST_EXISTS)) break;
        }
    }
    g_free(dir);
    g_free(base);
    return path;
}

static void on_download_done(WebKitDownload *download, gpointer user_data)
{
    (void)user_data;
    char *uri = g_strdup(webkit_download_get_destination(download));
    ui_status(B, uri ? uri : "Download finished");
    g_free(uri);
}

void ui_download_started(WebKitWebContext *context, WebKitDownload *download,
                         gpointer user_data)
{
    (void)context;
    Browser *b = user_data;
    WebKitURIRequest *request = webkit_download_get_request(download);
    const char *uri = request ? webkit_uri_request_get_uri(request) : NULL;
    char *path = download_target(uri ? uri : "download");
    char *target = g_filename_to_uri(path, NULL, NULL);
    webkit_download_set_destination(download, target);
    g_signal_connect(download, "finished", G_CALLBACK(on_download_done), b);
    g_free(target);
    g_free(path);
    ui_status(b, "Downloading…");
}

/* ---- suggestion popover -------------------------------------------- */

void ui_update_suggestions(Browser *b, const char *typed)
{
    for (GtkWidget *child = compat_first_child(b->suggest_list); child; ) {
        GtkWidget *next = compat_next_sibling(child);
        gtk_list_box_remove(GTK_LIST_BOX(b->suggest_list), child);
        child = next;
    }
    if (!typed || !*typed) { gtk_popover_popdown(GTK_POPOVER(b->suggest_popover)); return; }
    JsonArray *a = cfg_history();
    guint count = 0;
    for (guint i = 0; i < json_array_get_length(a) && count < 8; i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        const char *url = json_object_get_string_member_with_default(o, "url", "");
        const char *title = json_object_get_string_member_with_default(o, "title", url);
        if (!strstr(url, typed) && !strstr(title ? title : "", typed)) continue;
        gtk_list_box_append(GTK_LIST_BOX(b->suggest_list),
            action_row(title, url, G_CALLBACK(panel_navigate), NULL, url));
        count++;
    }
    json_array_unref(a);
    if (count) gtk_popover_popup(GTK_POPOVER(b->suggest_popover));
    else gtk_popover_popdown(GTK_POPOVER(b->suggest_popover));
}

/* ---- window -------------------------------------------------------- */

static void on_entry_activate(GtkEntry *entry, gpointer data)
{
    (void)data;
    const char *typed = gtk_editable_get_text(GTK_EDITABLE(entry));
    if (!B->active) return;
    web_navigate(B->active, typed);
    gtk_popover_popdown(GTK_POPOVER(B->suggest_popover));
    gtk_widget_grab_focus(GTK_WIDGET(B->stack));
}

static void on_entry_changed(GtkEntry *entry, gpointer data)
{
    (void)data;
    const char *typed = gtk_editable_get_text(GTK_EDITABLE(entry));
    const char *shown = B->active ? B->active->url : NULL;
    if (!shown || g_strcmp0(typed, shown) != 0) ui_update_suggestions(B, typed);
}

static void on_find_changed(GtkEntry *entry, gpointer data)
{
    (void)data;
    if (B->active) web_find(B->active, gtk_editable_get_text(GTK_EDITABLE(entry)), 0);
}

static GtkWidget *icon_button(const char *icon, GCallback cb, gpointer data, const char *tip)
{
    GtkWidget *btn = compat_button_icon(icon);
    compat_add_class(btn, "flat");
    if (tip) gtk_widget_set_tooltip_text(btn, tip);
    g_signal_connect(btn, "clicked", cb, data);
    return btn;
}

static GtkWidget *make_blank_page(Browser *b)
{
    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_hexpand(box, TRUE);
    gtk_widget_set_vexpand(box, TRUE);
    GtkWidget *mark = gtk_label_new("SEARCH");
    compat_add_class(mark, "blank-mark");
    gtk_box_append(GTK_BOX(box), mark);
    GtkWidget *hint = gtk_label_new("Type an address or a few words above.");
    compat_add_class(hint, "dim-label");
    gtk_box_append(GTK_BOX(box), hint);
    b->blank_page = box;
    return box;
}

GtkWidget *ui_build_window(Browser *b)
{
    GtkWidget *win = gtk_application_window_new(b->app);
    gtk_window_set_default_size(GTK_WINDOW(win), 1180, 780);
    gtk_window_set_icon_name(GTK_WINDOW(win), APP_ID);
    compat_add_class(win, "search-window");
    b->window = win;

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_window_set_child(GTK_WINDOW(win), root);

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    compat_add_class(top, "search-top");
    gtk_box_append(GTK_BOX(root), top);

    b->back_btn = icon_button("go-previous-symbolic", G_CALLBACK(act_back), NULL, "Back");
    b->forward_btn = icon_button("go-next-symbolic", G_CALLBACK(act_forward), NULL, "Forward");
    GtkWidget *reload = icon_button("view-refresh-symbolic", G_CALLBACK(act_reload), NULL, "Reload");
    gtk_box_append(GTK_BOX(top), b->back_btn);
    gtk_box_append(GTK_BOX(top), b->forward_btn);
    gtk_box_append(GTK_BOX(top), reload);

    b->entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(b->entry), "Address or search");
    gtk_widget_set_hexpand(b->entry, TRUE);
    g_signal_connect(b->entry, "activate", G_CALLBACK(on_entry_activate), NULL);
    g_signal_connect(b->entry, "changed", G_CALLBACK(on_entry_changed), NULL);
    gtk_box_append(GTK_BOX(top), b->entry);

    b->suggest_list = gtk_list_box_new();
    compat_add_class(b->suggest_list, "search-suggestions");
    b->suggest_popover = gtk_popover_new(b->entry);
    gtk_widget_set_size_request(b->suggest_popover, 360, -1);
    gtk_popover_set_child(GTK_POPOVER(b->suggest_popover), b->suggest_list);

    b->bookmark_btn = icon_button("star-symbolic", G_CALLBACK(act_bookmark), NULL, "Bookmark");
    b->split_btn = icon_button("view-columns-symbolic", G_CALLBACK(act_split), NULL, "Split view");
    GtkWidget *find_btn = icon_button("edit-find-symbolic", G_CALLBACK(act_find), NULL, "Find");
    GtkWidget *panel = gtk_menu_button_new();
    compat_button_set_icon(GTK_BUTTON(panel), "open-menu-symbolic");
    b->panel_button = panel;
    b->panel_popover = gtk_popover_new(panel);
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled),
                                   GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scrolled, 340, 440);
    b->panel_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), b->panel_box);
    gtk_popover_set_child(GTK_POPOVER(b->panel_popover), scrolled);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(panel), b->panel_popover);
    gtk_box_append(GTK_BOX(top), b->bookmark_btn);
    gtk_box_append(GTK_BOX(top), b->split_btn);
    gtk_box_append(GTK_BOX(top), find_btn);
    gtk_box_append(GTK_BOX(top), panel);

    b->paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
    compat_paned_no_shrink(b->paned);
    gtk_widget_set_vexpand(b->paned, TRUE);
    gtk_box_append(GTK_BOX(root), b->paned);

    GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    compat_paned_set_start(b->paned, left);
    GtkWidget *body = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_vexpand(body, TRUE);
    gtk_box_append(GTK_BOX(left), body);

    b->tab_strip = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    compat_add_class(b->tab_strip, "search-strip");
    gtk_box_append(GTK_BOX(body), b->tab_strip);

    b->stack = gtk_stack_new();
    gtk_widget_set_hexpand(b->stack, TRUE);
    gtk_widget_set_vexpand(b->stack, TRUE);
    compat_stack_add_child(GTK_STACK(b->stack), make_blank_page(b));
    gtk_stack_set_visible_child(GTK_STACK(b->stack), b->blank_page);
    gtk_box_append(GTK_BOX(body), b->stack);

    b->find_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    compat_add_class(b->find_bar, "search-top");
    gtk_widget_set_visible(b->find_bar, FALSE);
    b->find_entry = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(b->find_entry), "Find in page");
    g_signal_connect(b->find_entry, "changed", G_CALLBACK(on_find_changed), NULL);
    GtkWidget *next = icon_button("go-down-symbolic", G_CALLBACK(act_find_next), NULL, "Next");
    GtkWidget *prev = icon_button("go-up-symbolic", G_CALLBACK(act_find_prev), NULL, "Previous");
    GtkWidget *close = icon_button("window-close-symbolic", G_CALLBACK(act_find_close), NULL, "Close");
    gtk_box_append(GTK_BOX(b->find_bar), b->find_entry);
    gtk_box_append(GTK_BOX(b->find_bar), prev);
    gtk_box_append(GTK_BOX(b->find_bar), next);
    gtk_box_append(GTK_BOX(b->find_bar), close);

    gtk_box_append(GTK_BOX(left), b->find_bar);

    b->status = gtk_label_new("");
    compat_add_class(b->status, "search-status");
    gtk_widget_set_halign(b->status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(root), b->status);

    b->closed = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    ui_apply_theme(b);
    return win;
}
