#ifndef SEARCH_BROWSER_H
#define SEARCH_BROWSER_H

#include <gtk/gtk.h>
#include "gtkcompat.h"
#include <webkit2/webkit2.h>
#include <json-glib/json-glib.h>

#define APP_ID "io.github.fakerdoeslinux.SearchLinux"
#define APP_NAME "Search Linux"
#define APP_VERSION "1.0.0"

typedef struct Browser Browser;
typedef struct Tab Tab;

struct Tab {
    guint64 id;
    char *url;
    char *title;
    gboolean pinned;
    gboolean private;
    gboolean reader;
    WebKitWebView *view;
    GtkWidget *button;
    GtkWidget *label;
    Browser *browser;
};

struct Browser {
    GtkApplication *app;
    GtkWidget *window;
    GtkWidget *tab_strip;
    GtkWidget *stack;
    GtkWidget *paned;
    GtkWidget *primary_box;
    GtkWidget *entry;
    GtkWidget *find_bar;
    GtkWidget *find_entry;
    GtkWidget *status;
    GtkWidget *right_view;
    GtkWidget *right_holder;
    char *right_url;
    gboolean split;

    GPtrArray *tabs;
    Tab *active;
    WebKitWebContext *context;
    WebKitWebContext *private_context;
    WebKitUserContentFilter *filter;
    GtkCssProvider *css;
    JsonObject *hidden;
    GHashTable *closed;

    char *search_url;
    char *theme;
    char *tabs_side;
    char *homepage;
    gboolean shield;
    gboolean blank_art;
    int font_size;

    GtkWidget *suggest_popover;
    GtkWidget *suggest_list;
    GtkWidget *panel_button;
    GtkWidget *panel_popover;
    GtkWidget *panel_box;
    GtkWidget *back_btn;
    GtkWidget *forward_btn;
    GtkWidget *bookmark_btn;
    GtkWidget *split_btn;
    GtkWidget *blank_page;
    guint status_source;
};

extern Browser *B;

/* config.c */
void cfg_init(void);
const char *cfg_data_dir(void);
const char *cfg_config_dir(void);
void cfg_load_settings(Browser *b);
void cfg_save_settings(Browser *b);
void cfg_add_history(const char *url, const char *title);
JsonArray *cfg_history(void);
void cfg_clear_history(void);
JsonArray *cfg_bookmarks(void);
gboolean cfg_has_bookmark(const char *url);
void cfg_toggle_bookmark(const char *url, const char *title);
void cfg_remove_bookmark(const char *url);
JsonArray *cfg_session(void);
void cfg_save_session(void);
JsonArray *cfg_hidden_for(const char *host);
void cfg_hidden_add(const char *host, const char *selector);
gboolean cfg_hidden_remove(const char *host, const char *selector);
char *cfg_pass_get(const char *host);
void cfg_pass_set(const char *host, const char *user, const char *pass);
JsonArray *cfg_pass_list(void);
void cfg_pass_remove(const char *host, const char *user);

/* web.c */
void web_init(Browser *b);
WebKitWebView *web_create_view(Tab *t);
void web_navigate(Tab *t, const char *input);
void web_load_url(WebKitWebView *view, const char *url, Browser *b);
char *web_resolve(const char *input, const char *search_url);
char *web_host(const char *uri);
void web_apply_hidden(WebKitWebView *view, const char *host);
void web_reader(Tab *t);
void web_find(Tab *t, const char *text, int direction);
void web_script(WebKitWebView *view, const char *script);
void web_fill_passwords(WebKitWebView *view, const char *host);
void web_float_video(Browser *b, WebKitWebView *view);

/* ui.c */
GtkWidget *ui_build_window(Browser *b);
void ui_add_tab(Browser *b, const char *url, const char *title,
                gboolean pinned, gboolean private, gboolean activate);
void ui_close_tab(Browser *b, Tab *t);
void ui_activate_tab(Browser *b, Tab *t);
Tab *ui_new_tab(Browser *b, const char *url, gboolean private, gboolean activate);
void ui_refresh_tab(Tab *t);
void ui_set_entry(Tab *t, const char *text);
void ui_update_state(Tab *t);
void ui_apply_theme(Browser *b);
void ui_show_find(Browser *b, gboolean show);
void ui_show_panel(Browser *b, const char *kind);
void ui_status(Browser *b, const char *text);
void ui_split(Browser *b, gboolean on);
void ui_rebuild_tab_strip(Browser *b);
void ui_update_suggestions(Browser *b, const char *typed);
void ui_download_started(WebKitWebContext *context, WebKitDownload *download,
                         gpointer user_data);
void ui_activate_by_id(GtkButton *btn, gpointer data);

/* main.c — window actions */
void act_new_tab(GtkButton *btn, gpointer data);
void act_private_tab(GtkButton *btn, gpointer data);
void act_close_tab(GtkButton *btn, gpointer data);
void act_reopen_tab(GtkButton *btn, gpointer data);
void act_focus_address(GtkButton *btn, gpointer data);
void act_back(GtkButton *btn, gpointer data);
void act_forward(GtkButton *btn, gpointer data);
void act_reload(GtkButton *btn, gpointer data);
void act_find(GtkButton *btn, gpointer data);
void act_find_next(GtkButton *btn, gpointer data);
void act_find_prev(GtkButton *btn, gpointer data);
void act_find_close(GtkButton *btn, gpointer data);
void act_bookmark(GtkButton *btn, gpointer data);
void act_reader(GtkButton *btn, gpointer data);
void act_hide(GtkButton *btn, gpointer data);
void act_hidden(GtkButton *btn, gpointer data);
void act_history(GtkButton *btn, gpointer data);
void act_downloads(GtkButton *btn, gpointer data);
void act_passwords(GtkButton *btn, gpointer data);
void act_settings(GtkButton *btn, gpointer data);
void act_tab_switcher(GtkButton *btn, gpointer data);
void act_split(GtkButton *btn, gpointer data);
void act_split_left(GtkButton *btn, gpointer data);
void act_split_right(GtkButton *btn, gpointer data);
void act_float_video(GtkButton *btn, gpointer data);
void act_tabs_side(GtkButton *btn, gpointer data);
void act_escape(GtkButton *btn, gpointer data);
void act_jump(GtkButton *btn, gpointer data);
void act_prev_tab(GtkButton *btn, gpointer data);
void act_next_tab(GtkButton *btn, gpointer data);

/* main.c */
GtkApplication *search_application_new(void);

#endif
