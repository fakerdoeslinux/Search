#include "browser.h"

static const char *HIDE_PICKER_SCRIPT =
"(function(){"
"if(window.__searchHideInstalled)return;window.__searchHideInstalled=true;"
"function esc(s){return String(s).replace(/[^a-zA-Z0-9_-]/g,function(c){return '\\\\'+c;});}"
"document.addEventListener('click',function(e){"
"if(!window.__searchHidePick)return;"
"e.preventDefault();e.stopPropagation();window.__searchHidePick=false;"
"var el=e.target,sel='';"
"if(el.id){sel='#'+esc(el.id);}"
"else if(el.className&&typeof el.className==='string'){"
"var c=el.className.trim().split(/\\s+/)[0];if(c)sel=el.tagName.toLowerCase()+'.'+esc(c);}"
"if(!sel){var p=el,parts=[];"
"for(var i=0;i<4&&p&&p.tagName;i++,p=p.parentElement){"
"if(p.id){parts.unshift(p.tagName.toLowerCase()+'#'+esc(p.id));break;}"
"parts.unshift(p.tagName.toLowerCase());}"
"sel=parts.join(' > ');}"
"window.webkit.messageHandlers.searchHidePick.postMessage(sel);"
"},true);})();";

static const char *SHIELD_RULES =
"["
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"google-analytics\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"googletagmanager\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"googlesyndication\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"doubleclick\\\\.net\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"doubleclick\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"scorecardresearch\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"quantserve\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"amazon-adsystem\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"ads-twitter\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"connect\\\\.facebook\\\\.net\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"analytics\\\\.tiktok\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"hotjar\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"segment\\\\.io\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"mixpanel\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"newrelic\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"criteo\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"taboola\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"outbrain\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"adservice\\\\.google\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"pagead2\\\\.googlesyndication\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"static\\\\.doubleclick\\\\.net\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"googleadservices\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"ads\\\\.linkedin\\\\.com\"}},\n"
" {\"action\":{\"type\":\"block\"},\"trigger\":{\"url-filter\":\"bat\\\\.bing\\\\.com\"}}\n"
"]";

static const char *READER_SCRIPT =
"(function(){"
"var root=document.documentElement;"
"if(root.getAttribute('data-search-reader')==='1'){location.reload();return;}"
"function esc(s){return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;');}"
"var best=null,all=document.querySelectorAll('article,main,[role=main]');"
"for(var i=0;i<all.length;i++){if(!best||all[i].textContent.length>best.textContent.length)best=all[i];}"
"var title=document.title||'',parts=[];"
"if(best){var ps=best.querySelectorAll('p,h1,h2,h3,li,blockquote');"
"if(ps.length){for(var j=0;j<ps.length;j++){var t=ps[j].textContent.trim();"
"if(t.length>20)parts.push('<p>'+esc(t)+'</p>');}}}"
"if(!parts.length){var body=document.body?document.body.innerText:document.body.textContent||'';"
"var lines=body.split(/\\n+/);for(var k=0;k<lines.length;k++){var t=lines[k].trim();"
"if(t.length>40)parts.push('<p>'+esc(t)+'</p>');}}"
"if(!parts.length){window.webkit.messageHandlers.searchHidePick.postMessage('__reader_empty__');return;}"
"root.setAttribute('data-search-reader','1');"
"document.open();"
"document.write('<!doctype html><html><head><meta charset=utf-8><title>'+esc(title)+'</title>'+"
"'<style>body{max-width:44rem;margin:5rem auto;padding:0 1.5rem;font:18px/1.75 system-ui,sans-serif;"
"color:#222;background:#fff}h1{font-size:2rem;line-height:1.2}p{margin:0 0 1.4em}</style></head>'+"
"'<body><h1>'+esc(title)+'</h1>'+parts.join('')+'</body></html>');"
"document.close();})();";

static void js_done(GObject *src, GAsyncResult *res, gpointer user_data)
{
    GError *error = NULL;
    WebKitJavascriptResult *js = webkit_web_view_run_javascript_finish(WEBKIT_WEB_VIEW(src), res, &error);
    if (!js) {
        if (error && !g_error_matches(error, WEBKIT_JAVASCRIPT_ERROR, WEBKIT_JAVASCRIPT_ERROR_SCRIPT_FAILED))
            g_printerr("script: %s\n", error->message);
        g_clear_error(&error);
        return;
    }
    JSCValue *value = webkit_javascript_result_get_js_value(js);
    if (user_data && value) {
        char *s = jsc_value_to_string(value);
        if (s) {
            if (g_strcmp0(s, "__reader_empty__") == 0)
                ui_status(B, "Nothing readable on this page");
            g_free(s);
        }
    }
    webkit_javascript_result_unref(js);
}

void web_script(WebKitWebView *view, const char *script)
{
    if (!view) return;
    webkit_web_view_run_javascript(view, script, NULL, js_done, NULL);
}

char *web_host(const char *uri)
{
    if (!uri) return NULL;
    GError *error = NULL;
    GUri *u = g_uri_parse(uri, G_URI_FLAGS_PARSE_RELAXED, &error);
    if (!u) { g_clear_error(&error); return NULL; }
    const char *h = g_uri_get_host(u);
    char *out = h ? g_strdup(h) : NULL;
    g_uri_unref(u);
    return out;
}

static char *replace_search(const char *tpl, const char *query)
{
    const char *pos = strstr(tpl, "%s");
    if (!pos) return g_strdup(tpl);
    char *esc = g_uri_escape_string(query, NULL, TRUE);
    char *out = g_strdup_printf("%.*s%s%s", (int)(pos - tpl), tpl, esc, pos + 2);
    g_free(esc);
    return out;
}

char *web_resolve(const char *input, const char *search_url)
{
    if (!input || !*input) return g_strdup("about:blank");
    const char *scheme = strstr(input, "://");
    if (scheme || g_str_has_prefix(input, "about:") || g_str_has_prefix(input, "data:") ||
        g_str_has_prefix(input, "file:") || g_str_has_prefix(input, "view-source:"))
        return g_strdup(input);
    gchar *trim = g_strdup(input);
    g_strstrip(trim);
    gboolean dotted = strchr(trim, '.') && !strchr(trim, ' ');
    gboolean local = g_str_has_prefix(trim, "localhost") || g_str_has_prefix(trim, "127.0.0.1");
    if (dotted || local) {
        char *url = g_strdup_printf("%s://%s", (local || g_str_has_prefix(trim, "http://")) ? "http" : "https", trim);
        g_free(trim);
        return url;
    }
    char *url = replace_search(search_url, trim);
    g_free(trim);
    return url;
}

void web_load_url(WebKitWebView *view, const char *url, Browser *b)
{
    if (!view) return;
    if (!url || !*url) url = "about:blank";
    webkit_web_view_load_uri(view, url);
    ui_status(b, url);
}

static void on_hide_pick(WebKitUserContentManager *manager,
                         WebKitJavascriptResult *js, gpointer user_data)
{
    (void)manager;
    JSCValue *value = webkit_javascript_result_get_js_value(js);
    char *selector = value ? jsc_value_to_string(value) : NULL;
    if (!selector) return;
    Tab *t = user_data;
    if (!t || !t->url) { g_free(selector); return; }
    char *host = web_host(t->url);
    if (host && g_strcmp0(selector, "__reader_empty__") != 0) {
        cfg_hidden_add(host, selector);
        char *msg = g_strdup_printf("Hidden on %s: %s", host, selector);
        ui_status(t->browser, msg);
        g_free(msg);
    }
    g_free(host);
    g_free(selector);
}

void web_apply_hidden(WebKitWebView *view, const char *host)
{
    if (!view) return;
    WebKitUserContentManager *manager = webkit_web_view_get_user_content_manager(view);
    webkit_user_content_manager_remove_all_style_sheets(manager);
    if (!host || !B->hidden || json_object_get_size(B->hidden) == 0) return;
    GString *css = g_string_new("");
    JsonArray *selectors = cfg_hidden_for(host);
    for (guint i = 0; i < json_array_get_length(selectors); i++)
        g_string_append_printf(css, "%s { display: none !important; }\n",
                               json_array_get_string_element(selectors, i));
    json_array_unref(selectors);
    if (css->len == 0) { g_string_free(css, TRUE); return; }
    char *p1 = g_strdup_printf("https://%s/*", host);
    char *p2 = g_strdup_printf("http://%s/*", host);
    const char *allow[] = { p1, p2, NULL };
    WebKitUserStyleSheet *sheet = webkit_user_style_sheet_new(css->str,
        WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES, WEBKIT_USER_STYLE_LEVEL_AUTHOR,
        allow, NULL);
    webkit_user_content_manager_add_style_sheet(manager, sheet);
    webkit_user_style_sheet_unref(sheet);
    g_free(p1);
    g_free(p2);
    g_string_free(css, TRUE);
}

static void on_load_changed(WebKitWebView *view, WebKitLoadEvent event, gpointer user_data)
{
    Tab *t = user_data;
    if (event != WEBKIT_LOAD_FINISHED) return;
    const char *uri = webkit_web_view_get_uri(view);
    if (uri) {
        g_free(t->url);
        t->url = g_strdup(uri);
        cfg_add_history(t->url, webkit_web_view_get_title(view));
    }
    const char *title = webkit_web_view_get_title(view);
    g_free(t->title);
    t->title = g_strdup(title && *title ? title : (uri ? uri : "New tab"));
    t->reader = FALSE;
    char *host = web_host(t->url);
    web_apply_hidden(view, host);
    if (host) web_fill_passwords(view, host);
    g_free(host);
    ui_refresh_tab(t);
    ui_update_state(t);
    cfg_save_session();
}

static void on_find(WebKitFindController *controller, guint matches, gpointer user_data)
{
    (void)controller;
    char *msg = g_strdup_printf("%u match%s", matches, matches == 1 ? "" : "es");
    ui_status((Browser *)user_data, msg);
    g_free(msg);
}

static void on_find_failed(WebKitFindController *controller, gpointer user_data)
{
    (void)controller;
    ui_status((Browser *)user_data, "No more matches");
}

static void on_filter_saved(GObject *source, GAsyncResult *res, gpointer user_data)
{
    GError *error = NULL;
    WebKitUserContentFilter *filter =
        webkit_user_content_filter_store_save_finish(WEBKIT_USER_CONTENT_FILTER_STORE(source), res, &error);
    if (error) { g_printerr("shield: %s\n", error->message); g_clear_error(&error); return; }
    Browser *b = user_data;
    if (b->filter) g_object_unref(b->filter);
    b->filter = filter;
    for (guint i = 0; i < b->tabs->len; i++) {
        Tab *t = g_ptr_array_index(b->tabs, i);
        if (!t->view) continue;
        webkit_user_content_manager_add_filter(
            webkit_web_view_get_user_content_manager(t->view), b->filter);
    }
}

void web_init(Browser *b)
{
    char *web_data = g_build_filename(cfg_data_dir(), "web", NULL);
    char *web_cache = g_build_filename(cfg_data_dir(), "cache", NULL);
    b->context = webkit_web_context_new_with_website_data_manager(
        webkit_website_data_manager_new("base-data-directory", web_data,
                                        "base-cache-directory", web_cache, NULL));
    g_free(web_data);
    g_free(web_cache);
    b->private_context = webkit_web_context_new_with_website_data_manager(
        webkit_website_data_manager_new_ephemeral());
    webkit_web_context_set_cache_model(b->context, WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER);
    webkit_web_context_set_cache_model(b->private_context, WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER);

    char *filter_dir = g_build_filename(cfg_data_dir(), "filters", NULL);
    g_mkdir_with_parents(filter_dir, 0700);
    WebKitUserContentFilterStore *store = webkit_user_content_filter_store_new(filter_dir);
    GBytes *rules = g_bytes_new_static(SHIELD_RULES, strlen(SHIELD_RULES));
    webkit_user_content_filter_store_save(store, "search-shield", rules, NULL, on_filter_saved, b);
    g_bytes_unref(rules);
    g_object_unref(store);
    g_free(filter_dir);

    g_signal_connect(b->context, "download-started", G_CALLBACK(ui_download_started), b);
    g_signal_connect(b->private_context, "download-started", G_CALLBACK(ui_download_started), b);
}

WebKitWebView *web_create_view(Tab *t)
{
    Browser *b = t->browser;
    WebKitWebContext *ctx = t->private ? b->private_context : b->context;
    GtkWidget *view = webkit_web_view_new_with_context(ctx);
    t->view = WEBKIT_WEB_VIEW(view);
    g_object_set_data(G_OBJECT(view), "tab", t);

    WebKitSettings *settings = webkit_web_view_get_settings(t->view);
    webkit_settings_set_enable_javascript(settings, TRUE);
    webkit_settings_set_enable_developer_extras(settings, TRUE);
    webkit_settings_set_default_font_size(settings, b->font_size);

    WebKitUserContentManager *manager = webkit_web_view_get_user_content_manager(t->view);
    webkit_user_content_manager_register_script_message_handler(manager, "searchHidePick");
    g_signal_connect(manager, "script-message-received::searchHidePick",
                     G_CALLBACK(on_hide_pick), t);
    WebKitUserScript *script = webkit_user_script_new(HIDE_PICKER_SCRIPT,
        WEBKIT_USER_CONTENT_INJECT_TOP_FRAME, WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
        NULL, NULL);
    webkit_user_content_manager_add_script(manager, script);
    webkit_user_script_unref(script);
    if (b->filter) webkit_user_content_manager_add_filter(manager, b->filter);

    g_signal_connect(t->view, "load-changed", G_CALLBACK(on_load_changed), t);
    WebKitFindController *find = webkit_web_view_get_find_controller(t->view);
    g_signal_connect(find, "found-text", G_CALLBACK(on_find), b);
    g_signal_connect(find, "failed-to-find-text", G_CALLBACK(on_find_failed), b);
    return t->view;
}

void web_navigate(Tab *t, const char *input)
{
    if (!t || !input) return;
    char *url = web_resolve(input, t->browser->search_url);
    if (!t->view) web_create_view(t);
    web_load_url(t->view, url, t->browser);
    g_free(t->url);
    t->url = g_strdup(url);
    g_free(url);
    ui_update_state(t);
}

void web_reader(Tab *t)
{
    if (!t || !t->view) return;
    t->reader = !t->reader;
    webkit_web_view_run_javascript(t->view, READER_SCRIPT, NULL, js_done, GINT_TO_POINTER(1));
    ui_status(t->browser, t->reader ? "Reading mode" : "Leaving reading mode");
}

void web_find(Tab *t, const char *text, int direction)
{
    if (!t || !t->view || !text) return;
    WebKitFindController *find = webkit_web_view_get_find_controller(t->view);
    if (direction == 0) {
        webkit_find_controller_search(find, text,
            WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE | WEBKIT_FIND_OPTIONS_WRAP_AROUND, 100);
    } else if (direction > 0) {
        webkit_find_controller_search_next(find);
    } else {
        webkit_find_controller_search_previous(find);
    }
}

void web_fill_passwords(WebKitWebView *view, const char *host)
{
    JsonArray *a = cfg_pass_list();
    const char *user = NULL;
    for (guint i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        const char *origin = json_object_get_string_member_with_default(o, "origin", "");
        if (g_strcmp0(origin, host) == 0) {
            user = g_strdup(json_object_get_string_member_with_default(o, "username", ""));
            break;
        }
    }
    json_array_unref(a);
    if (!user) return;
    char *pass = cfg_pass_get(host);
    if (!pass) { g_free((void *)user); return; }
    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "user");
    json_builder_add_string_value(b, user);
    json_builder_set_member_name(b, "pass");
    json_builder_add_string_value(b, pass);
    json_builder_end_object(b);
    JsonNode *node = json_builder_get_root(b);
    JsonGenerator *gen = json_generator_new();
    json_generator_set_root(gen, node);
    gchar *json = json_generator_to_data(gen, NULL);
    char *script = g_strdup_printf(
        "(function(d){var u=document.querySelector('input[type=text],input[type=email],"
        "input[autocomplete=username],input[name*=user]');"
        "var p=document.querySelector('input[type=password]');"
        "if(u)u.value=d.user;if(p)p.value=d.pass;})(%s);", json);
    web_script(view, script);
    g_free(script);
    g_free(json);
    g_object_unref(gen);
    json_node_free(node);
    g_object_unref(b);
    g_free(pass);
    g_free((void *)user);
}

static void float_js_done(GObject *src, GAsyncResult *res, gpointer user_data)
{
    (void)user_data;
    GError *error = NULL;
    WebKitJavascriptResult *js = webkit_web_view_run_javascript_finish(WEBKIT_WEB_VIEW(src), res, &error);
    if (!js) { g_clear_error(&error); return; }
    JSCValue *value = webkit_javascript_result_get_js_value(js);
    char *url = value ? jsc_value_to_string(value) : NULL;
    if (url && *url) {
        GtkWidget *win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
        gtk_window_set_title(GTK_WINDOW(win), "Video");
        gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(B->window));
        gtk_window_set_default_size(GTK_WINDOW(win), 640, 400);
        GtkWidget *v = webkit_web_view_new_with_context(B->context);
        webkit_web_view_load_uri(WEBKIT_WEB_VIEW(v), url);
        gtk_window_set_child(GTK_WINDOW(win), v);
        gtk_window_present(GTK_WINDOW(win));
    }
    g_free(url);
    webkit_javascript_result_unref(js);
}

void web_float_video(Browser *b, WebKitWebView *view)
{
    (void)b;
    webkit_web_view_run_javascript(view,
        "(function(){var v=document.querySelector('video[src]');return v?v.src:'';})();",
        NULL, float_js_done, NULL);
}
