/* Small bridge: the port is written against GTK4-shaped calls,
 * WebKitGTK 4.1 ships with GTK3. Every shim below is local and total. */
#ifndef SEARCH_GTKCOMPAT_H
#define SEARCH_GTKCOMPAT_H

#include <gtk/gtk.h>

#define gtk_box_append(box, child) \
    gtk_box_pack_start(GTK_BOX(box), (child), FALSE, FALSE, 0)
#define gtk_box_remove(box, child) gtk_container_remove(GTK_CONTAINER(box), (child))
#define gtk_window_set_child(win, child) gtk_container_add(GTK_CONTAINER(win), (child))
#define gtk_scrolled_window_set_child(sw, child) gtk_container_add(GTK_CONTAINER(sw), (child))
#define gtk_popover_set_child(pop, child) gtk_container_add(GTK_CONTAINER(pop), (child))
#define gtk_button_set_child(btn, child) gtk_container_add(GTK_CONTAINER(btn), (child))
#define gtk_list_box_append(list, child) gtk_container_add(GTK_CONTAINER(list), (child))
#define gtk_list_box_remove(list, child) gtk_container_remove(GTK_CONTAINER(list), (child))
#define gtk_check_button_get_active(btn) gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(btn))
#define gtk_editable_get_text(editable) gtk_entry_get_text(GTK_ENTRY(editable))
#define gtk_check_button_set_active(btn, value) \
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(btn), (value))
#define gtk_stack_remove(stack, child) gtk_container_remove(GTK_CONTAINER(stack), (child))
#define gtk_scrolled_window_new() gtk_scrolled_window_new(NULL, NULL)
#define gtk_css_provider_load_from_string(provider, text) \
    gtk_css_provider_load_from_data((provider), (text), -1, NULL)
#define gtk_style_context_add_provider_for_display(display, provider, priority) \
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), (provider), (priority))

static inline GtkWidget *compat_first_child(GtkWidget *widget)
{
    GList *children = gtk_container_get_children(GTK_CONTAINER(widget));
    GtkWidget *first = children ? GTK_WIDGET(children->data) : NULL;
    g_list_free(children);
    return first;
}

static inline GtkWidget *compat_next_sibling(GtkWidget *widget)
{
    GtkWidget *parent = gtk_widget_get_parent(widget);
    if (!parent) return NULL;
    GList *children = gtk_container_get_children(GTK_CONTAINER(parent));
    GtkWidget *next = NULL;
    for (GList *l = children; l; l = l->next) {
        if (l->data == widget) {
            next = l->next ? GTK_WIDGET(l->next->data) : NULL;
            break;
        }
    }
    g_list_free(children);
    return next;
}

static inline void compat_stack_add_child(GtkStack *stack, GtkWidget *child)
{
    char *name = g_strdup_printf("page-%p", (void *)child);
    gtk_stack_add_named(stack, child, name);
    g_free(name);
}

static inline GtkWidget *compat_button_icon(const char *name)
{
    return gtk_button_new_from_icon_name(name, GTK_ICON_SIZE_BUTTON);
}

static inline void compat_button_set_icon(GtkButton *btn, const char *name)
{
    GtkWidget *image = gtk_image_new_from_icon_name(name, GTK_ICON_SIZE_BUTTON);
    gtk_button_set_image(btn, image);
}

static inline void compat_add_class(GtkWidget *widget, const char *name)
{
    gtk_style_context_add_class(gtk_widget_get_style_context(widget), name);
}

static inline void compat_remove_class(GtkWidget *widget, const char *name)
{
    gtk_style_context_remove_class(gtk_widget_get_style_context(widget), name);
}

static inline void compat_paned_no_shrink(GtkWidget *paned)
{
    (void)paned; /* GTK3 panes never resize their children; nothing to set. */
}

static inline void compat_paned_set_start(GtkWidget *paned, GtkWidget *child)
{
    gtk_paned_pack1(GTK_PANED(paned), child, TRUE, FALSE);
}

static inline void compat_paned_set_end(GtkWidget *paned, GtkWidget *child)
{
    if (child) {
        gtk_paned_pack2(GTK_PANED(paned), child, TRUE, FALSE);
    } else {
        GtkWidget *old = gtk_paned_get_child2(GTK_PANED(paned));
        if (old) gtk_container_remove(GTK_CONTAINER(paned), old);
    }
}

static inline void compat_popover_relative(GtkWidget *popover, GtkWidget *widget)
{
    gtk_popover_set_relative_to(GTK_POPOVER(popover), widget);
}

#endif
