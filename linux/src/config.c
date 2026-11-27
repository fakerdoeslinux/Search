#include "browser.h"
#include <libsecret/secret.h>

static const SecretSchema PASS_SCHEMA = {
    "io.github.fakerdoeslinux.SearchLinux.Password",
    SECRET_SCHEMA_DONT_MATCH_NAME,
    {
        { "origin", SECRET_SCHEMA_ATTRIBUTE_STRING },
        { "username", SECRET_SCHEMA_ATTRIBUTE_STRING },
        { NULL, 0 }
    },
    0, NULL, NULL, NULL, NULL, NULL, NULL, NULL
};

static gchar *data_dir;
static gchar *config_dir;
static gchar *settings_path;
static gchar *history_path;
static gchar *bookmarks_path;
static gchar *session_path;
static gchar *hidden_path;

static void join(char **out, const char *dir, const char *name)
{
    *out = g_build_filename(dir, name, NULL);
}

void cfg_init(void)
{
    data_dir = g_build_filename(g_get_user_data_dir(), "SearchLinux", NULL);
    config_dir = g_build_filename(g_get_user_config_dir(), "SearchLinux", NULL);
    g_mkdir_with_parents(data_dir, 0700);
    g_mkdir_with_parents(config_dir, 0700);
    join(&settings_path, config_dir, "settings.json");
    join(&history_path, data_dir, "history.json");
    join(&bookmarks_path, data_dir, "bookmarks.json");
    join(&session_path, data_dir, "session.json");
    join(&hidden_path, data_dir, "hidden.json");
}

const char *cfg_data_dir(void) { return data_dir; }
const char *cfg_config_dir(void) { return config_dir; }

static JsonNode *empty_node(JsonNodeType want)
{
    JsonNode *node = json_node_new(want);
    if (want == JSON_NODE_ARRAY)
        json_node_take_array(node, json_array_new());
    else if (want == JSON_NODE_OBJECT)
        json_node_take_object(node, json_object_new());
    return node;
}

static JsonNode *read_json(const char *path, JsonNodeType want)
{
    JsonParser *parser = json_parser_new();
    GError *error = NULL;
    if (!json_parser_load_from_file(parser, path, &error)) {
        g_clear_error(&error);
        g_object_unref(parser);
        return empty_node(want);
    }
    JsonNode *root = json_node_copy(json_parser_get_root(parser));
    g_object_unref(parser);
    if (!root || json_node_get_node_type(root) != want) {
        if (root) json_node_free(root);
        return empty_node(want);
    }
    return root;
}

static gboolean write_json(const char *path, JsonNode *node)
{
    JsonGenerator *gen = json_generator_new();
    gchar *text;
    gboolean ok;
    json_generator_set_root(gen, node);
    json_generator_set_pretty(gen, TRUE);
    text = json_generator_to_data(gen, NULL);
    ok = g_file_set_contents(path, text, -1, NULL);
    g_free(text);
    g_object_unref(gen);
    return ok;
}

void cfg_load_settings(Browser *b)
{
    JsonNode *node = read_json(settings_path, JSON_NODE_OBJECT);
    JsonObject *o = json_node_get_object(node);

    const char *v = json_object_get_string_member_with_default(o, "search_url",
        "https://duckduckgo.com/?q=%s");
    b->search_url = g_strdup(v);
    v = json_object_get_string_member_with_default(o, "theme", "system");
    b->theme = g_strdup(v);
    v = json_object_get_string_member_with_default(o, "tabs_side", "left");
    b->tabs_side = g_strdup(v);
    v = json_object_get_string_member_with_default(o, "homepage", "about:blank");
    b->homepage = g_strdup(v);
    b->shield = json_object_get_boolean_member_with_default(o, "shield", TRUE);
    b->blank_art = json_object_get_boolean_member_with_default(o, "blank_art", FALSE);
    b->font_size = (int)json_object_get_int_member_with_default(o, "font_size", 16);

    json_node_free(node);

    node = read_json(hidden_path, JSON_NODE_OBJECT);
    if (b->hidden) json_object_unref(b->hidden);
    b->hidden = json_object_ref(json_node_get_object(node));
    json_node_free(node);
}

void cfg_save_settings(Browser *b)
{
    JsonBuilder *builder = json_builder_new();
    json_builder_begin_object(builder);
    json_builder_set_member_name(builder, "search_url");
    json_builder_add_string_value(builder, b->search_url);
    json_builder_set_member_name(builder, "theme");
    json_builder_add_string_value(builder, b->theme);
    json_builder_set_member_name(builder, "tabs_side");
    json_builder_add_string_value(builder, b->tabs_side);
    json_builder_set_member_name(builder, "homepage");
    json_builder_add_string_value(builder, b->homepage);
    json_builder_set_member_name(builder, "shield");
    json_builder_add_boolean_value(builder, b->shield);
    json_builder_set_member_name(builder, "blank_art");
    json_builder_add_boolean_value(builder, b->blank_art);
    json_builder_set_member_name(builder, "font_size");
    json_builder_add_int_value(builder, b->font_size);
    json_builder_end_object(builder);
    JsonNode *node = json_builder_get_root(builder);
    write_json(settings_path, node);
    json_node_free(node);
    g_object_unref(builder);
    JsonObject *h = json_object_ref(b->hidden);
    JsonNode *hnode = json_node_new(JSON_NODE_OBJECT);
    json_node_take_object(hnode, h);
    write_json(hidden_path, hnode);
    json_node_free(hnode);
}

static JsonArray *array_from_file(const char *path)
{
    JsonNode *node = read_json(path, JSON_NODE_ARRAY);
    JsonArray *a = json_array_ref(json_node_get_array(node));
    json_node_free(node);
    return a;
}

void cfg_add_history(const char *url, const char *title)
{
    if (!url || g_str_has_prefix(url, "about:") || g_str_has_prefix(url, "data:"))
        return;
    JsonArray *a = array_from_file(history_path);
    guint i;
    for (i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        const char *u = json_object_get_string_member_with_default(o, "url", "");
        if (g_strcmp0(u, url) == 0) {
            json_array_remove_element(a, i);
            break;
        }
    }
    JsonBuilder *b = json_builder_new();
    json_builder_begin_object(b);
    json_builder_set_member_name(b, "url");
    json_builder_add_string_value(b, url);
    json_builder_set_member_name(b, "title");
    json_builder_add_string_value(b, title ? title : url);
    json_builder_set_member_name(b, "time");
    json_builder_add_int_value(b, (gint64)g_get_real_time() / 1000000);
    json_builder_end_object(b);
    JsonNode *n = json_builder_get_root(b);
    JsonArray *fresh = json_array_new();
    json_array_add_element(fresh, n);
    for (i = 0; i < json_array_get_length(a); i++)
        json_array_add_element(fresh, json_node_copy(json_array_get_element(a, i)));
    json_array_unref(a);
    g_object_unref(b);
    while (json_array_get_length(fresh) > 500)
        json_array_remove_element(fresh, json_array_get_length(fresh) - 1);
    JsonNode *root = json_node_new(JSON_NODE_ARRAY);
    json_node_take_array(root, fresh);
    write_json(history_path, root);
    json_node_free(root);
}

JsonArray *cfg_history(void) { return array_from_file(history_path); }

void cfg_clear_history(void)
{
    JsonNode *n = json_node_new(JSON_NODE_ARRAY);
    write_json(history_path, n);
    json_node_free(n);
}

JsonArray *cfg_bookmarks(void) { return array_from_file(bookmarks_path); }

gboolean cfg_has_bookmark(const char *url)
{
    JsonArray *a = cfg_bookmarks();
    gboolean found = FALSE;
    guint i;
    for (i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        if (g_strcmp0(json_object_get_string_member_with_default(o, "url", ""), url) == 0) {
            found = TRUE;
            break;
        }
    }
    json_array_unref(a);
    return found;
}

void cfg_toggle_bookmark(const char *url, const char *title)
{
    JsonArray *a = cfg_bookmarks();
    JsonBuilder *b = NULL;
    guint i;
    gboolean found = FALSE;
    for (i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        if (g_strcmp0(json_object_get_string_member_with_default(o, "url", ""), url) == 0) {
            json_array_remove_element(a, i);
            found = TRUE;
            break;
        }
    }
    if (!found) {
        b = json_builder_new();
        json_builder_begin_object(b);
        json_builder_set_member_name(b, "url");
        json_builder_add_string_value(b, url);
        json_builder_set_member_name(b, "title");
        json_builder_add_string_value(b, title ? title : url);
        json_builder_end_object(b);
        JsonNode *n = json_builder_get_root(b);
        JsonArray *fresh = json_array_new();
        json_array_add_element(fresh, n);
        for (i = 0; i < json_array_get_length(a); i++)
            json_array_add_element(fresh, json_node_copy(json_array_get_element(a, i)));
        json_array_unref(a);
        a = fresh;
        g_object_unref(b);
    }
    JsonNode *root = json_node_new(JSON_NODE_ARRAY);
    json_node_take_array(root, a);
    write_json(bookmarks_path, root);
    json_node_free(root);
}

void cfg_remove_bookmark(const char *url)
{
    JsonArray *a = cfg_bookmarks();
    guint i;
    for (i = 0; i < json_array_get_length(a); i++) {
        JsonObject *o = json_array_get_object_element(a, i);
        if (g_strcmp0(json_object_get_string_member_with_default(o, "url", ""), url) == 0) {
            json_array_remove_element(a, i);
            break;
        }
    }
    JsonNode *root = json_node_new(JSON_NODE_ARRAY);
    json_node_take_array(root, a);
    write_json(bookmarks_path, root);
    json_node_free(root);
}

JsonArray *cfg_session(void) { return array_from_file(session_path); }

void cfg_save_session(void)
{
    JsonBuilder *b = json_builder_new();
    json_builder_begin_array(b);
    for (guint i = 0; i < B->tabs->len; i++) {
        Tab *t = g_ptr_array_index(B->tabs, i);
        json_builder_begin_object(b);
        json_builder_set_member_name(b, "url");
        json_builder_add_string_value(b, t->url ? t->url : "about:blank");
        json_builder_set_member_name(b, "title");
        json_builder_add_string_value(b, t->title ? t->title : "New tab");
        json_builder_set_member_name(b, "pinned");
        json_builder_add_boolean_value(b, t->pinned);
        json_builder_set_member_name(b, "private");
        json_builder_add_boolean_value(b, t->private);
        json_builder_end_object(b);
    }
    json_builder_end_array(b);
    JsonNode *root = json_builder_get_root(b);
    write_json(session_path, root);
    json_node_free(root);
    g_object_unref(b);
}

JsonArray *cfg_hidden_for(const char *host)
{
    if (!host || !json_object_has_member(B->hidden, host))
        return json_array_new();
    JsonArray *src = json_object_get_array_member(B->hidden, host);
    return json_array_ref(src);
}

void cfg_hidden_add(const char *host, const char *selector)
{
    if (!host || !selector || !*selector) return;
    JsonArray *a = cfg_hidden_for(host);
    guint i;
    for (i = 0; i < json_array_get_length(a); i++) {
        if (g_strcmp0(json_array_get_string_element(a, i), selector) == 0) {
            json_array_unref(a);
            return;
        }
    }
    json_array_add_string_element(a, selector);
    if (!json_object_has_member(B->hidden, host))
        json_object_set_array_member(B->hidden, host, json_array_new());
    JsonArray *dst = json_object_get_array_member(B->hidden, host);
    while (json_array_get_length(dst) > 0)
        json_array_remove_element(dst, 0);
    for (i = 0; i < json_array_get_length(a); i++)
        json_array_add_string_element(dst, json_array_get_string_element(a, i));
    json_array_unref(a);
    cfg_save_settings(B);
    if (B->active) web_apply_hidden(B->active->view, web_host(B->active->url));
}

gboolean cfg_hidden_remove(const char *host, const char *selector)
{
    if (!host || !json_object_has_member(B->hidden, host)) return FALSE;
    JsonArray *a = json_object_get_array_member(B->hidden, host);
    guint i;
    for (i = 0; i < json_array_get_length(a); i++) {
        if (g_strcmp0(json_array_get_string_element(a, i), selector) == 0) {
            json_array_remove_element(a, i);
            if (json_array_get_length(a) == 0)
                json_object_remove_member(B->hidden, host);
            cfg_save_settings(B);
            if (B->active) web_apply_hidden(B->active->view, web_host(B->active->url));
            return TRUE;
        }
    }
    return FALSE;
}

char *cfg_pass_get(const char *host)
{
    GError *error = NULL;
    char *pass = secret_password_lookup_sync(&PASS_SCHEMA, NULL, &error,
                                             "origin", host, NULL);
    if (error) { g_clear_error(&error); return NULL; }
    return pass;
}

void cfg_pass_set(const char *host, const char *user, const char *pass)
{
    GError *error = NULL;
    char *label = g_strdup_printf("%s (%s)", user, host);
    secret_password_store_sync(&PASS_SCHEMA, SECRET_COLLECTION_DEFAULT, label, pass,
                               NULL, &error, "origin", host, "username", user, NULL);
    g_clear_error(&error);
    g_free(label);
}

JsonArray *cfg_pass_list(void)
{
    JsonArray *out = json_array_new();
    GError *error = NULL;
    GList *items = secret_password_search_sync(&PASS_SCHEMA, SECRET_SEARCH_ALL,
                                               NULL, &error, NULL);
    for (GList *l = items; l; l = l->next) {
        GHashTable *attrs = secret_item_get_attributes(l->data);
        JsonBuilder *b = json_builder_new();
        json_builder_begin_object(b);
        json_builder_set_member_name(b, "origin");
        json_builder_add_string_value(b, g_hash_table_lookup(attrs, "origin") ?: "");
        json_builder_set_member_name(b, "username");
        json_builder_add_string_value(b, g_hash_table_lookup(attrs, "username") ?: "");
        json_builder_end_object(b);
        JsonNode *n = json_builder_get_root(b);
        json_array_add_object_element(out, json_node_get_object(n));
        json_node_free(n);
        g_object_unref(b);
        g_hash_table_unref(attrs);
    }
    g_clear_error(&error);
    g_list_free_full(items, g_object_unref);
    return out;
}

void cfg_pass_remove(const char *host, const char *user)
{
    GError *error = NULL;
    secret_password_clear_sync(&PASS_SCHEMA, NULL, &error,
                               "origin", host, "username", user, NULL);
    g_clear_error(&error);
}
