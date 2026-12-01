#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gio/gdesktopappinfo.h>
#include <string.h>

typedef struct { GtkWindow *win; GtkListBox *list; GtkEntry *entry; GPtrArray *apps; } App;
typedef struct { GAppInfo *info; GtkWidget *row; char *hay; } Item;
static App A;

static void quit_app(void){ gtk_window_close(A.win); }

static gboolean filter_row(GtkListBoxRow *row, gpointer u){ (void)u;
  const char *q = gtk_editable_get_text(GTK_EDITABLE(A.entry));
  if(!q||!*q) return TRUE;
  Item *it = g_object_get_data(G_OBJECT(row),"item"); if(!it) return TRUE;
  char *lq=g_ascii_strdown(q,-1); gboolean ok = strstr(it->hay,lq)!=NULL; g_free(lq); return ok;
}

static void launch_row(GtkListBoxRow *row){
  Item *it = g_object_get_data(G_OBJECT(row),"item"); if(!it) return;
  GError *e=NULL; g_app_info_launch(it->info,NULL,G_APP_LAUNCH_CONTEXT(gdk_display_get_app_launch_context(gdk_display_get_default())),&e);
  if(e) g_error_free(e);
  quit_app();
}

static void on_activate_row(GtkListBox *b, GtkListBoxRow *row, gpointer u){ (void)b;(void)u; launch_row(row); }
static void on_entry_activate(GtkEntry *e, gpointer u){ (void)e;(void)u;
  GtkListBoxRow *r = gtk_list_box_get_row_at_y(A.list, 0);
  for(int y=0;r;r=gtk_list_box_get_row_at_y(A.list, ++y)) if(gtk_widget_get_child_visible(GTK_WIDGET(r))) { launch_row(r); return; }
}
static void on_changed(GtkEditable *ed, gpointer u){ (void)ed;(void)u; gtk_list_box_invalidate_filter(A.list); }

static GtkWidget *make_row(GAppInfo *info){
  const char *name = g_app_info_get_display_name(info);
  const char *desc = g_app_info_get_description(info);
  GIcon *icon = g_app_info_get_icon(info);
  GtkBox *box = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL,12));
  gtk_widget_add_css_class(GTK_WIDGET(box),"row");
  GtkImage *img = GTK_IMAGE(gtk_image_new_from_gicon(icon));
  gtk_image_set_pixel_size(img, 28);
  GtkBox *text = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL,2));
  GtkLabel *ln = GTK_LABEL(gtk_label_new(name)); gtk_widget_set_halign(GTK_WIDGET(ln),GTK_ALIGN_START);
  gtk_widget_add_css_class(GTK_WIDGET(ln),"name");
  GtkLabel *ld = GTK_LABEL(gtk_label_new(desc?desc:"")); gtk_widget_set_halign(GTK_WIDGET(ld),GTK_ALIGN_START);
  gtk_label_set_ellipsize(ld, PANGO_ELLIPSIZE_END); gtk_widget_add_css_class(GTK_WIDGET(ld),"desc");
  gtk_box_append(text,GTK_WIDGET(ln)); gtk_box_append(text,GTK_WIDGET(ld));
  gtk_box_append(box,GTK_WIDGET(img)); gtk_box_append(box,GTK_WIDGET(text));
  Item *it=g_new0(Item,1); it->info=g_object_ref(info);
  char *lname=g_ascii_strdown(name?name:"",-1), *ldesc=g_ascii_strdown(desc?desc:"",-1);
  it->hay=g_strdup_printf("%s %s",lname,ldesc); g_free(lname); g_free(ldesc);
  it->row=GTK_WIDGET(box);
  g_object_set_data_full(G_OBJECT(gtk_widget_get_parent(GTK_WIDGET(box))?gtk_widget_get_parent(GTK_WIDGET(box)):GTK_WIDGET(box)), "item", it, (GDestroyNotify)NULL);
  GtkListBoxRow *row = GTK_LIST_BOX_ROW(gtk_list_box_row_new());
  gtk_list_box_row_set_child(row, GTK_WIDGET(box));
  g_object_set_data_full(G_OBJECT(row),"item",it,(GDestroyNotify)g_free);
  return GTK_WIDGET(row);
}

static gint cmp_app(gconstpointer a,gconstpointer b){
  GAppInfo *A=*(GAppInfo**)a, *B=*(GAppInfo**)b;
  return g_utf8_collate(g_app_info_get_display_name(A), g_app_info_get_display_name(B));
}

static void load_apps(void){
  A.apps=g_ptr_array_new_with_free_func(g_object_unref);
  GList *all=g_app_info_get_all();
  for(GList *l=all;l;l=l->next){ GAppInfo *i=l->data; if(g_app_info_should_show(i)) g_ptr_array_add(A.apps,g_object_ref(i)); }
  g_list_free_full(all,g_object_unref);
  g_ptr_array_sort(A.apps, cmp_app);
  for(guint i=0;i<A.apps->len;i++) gtk_list_box_append(A.list, make_row(g_ptr_array_index(A.apps,i)));
}

static gboolean on_key(GtkEventControllerKey *c,guint key,guint kc,GdkModifierType st,gpointer u){(void)c;(void)kc;(void)st;(void)u;
  if(key==GDK_KEY_Escape){ quit_app(); return TRUE; }
  return FALSE;
}

static void activate(GtkApplication *app, gpointer u){ (void)u;
  A.win=GTK_WINDOW(gtk_application_window_new(app));
  gtk_layer_init_for_window(A.win);
  gtk_layer_set_layer(A.win, GTK_LAYER_SHELL_LAYER_OVERLAY);
  gtk_layer_set_keyboard_mode(A.win, GTK_LAYER_SHELL_KEYBOARD_MODE_EXCLUSIVE);
  gtk_window_set_decorated(A.win,FALSE);
  gtk_window_set_default_size(A.win, 680, 520);

  GtkBox *root=GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL,12));
  gtk_widget_add_css_class(GTK_WIDGET(root),"root");
  gtk_widget_set_margin_top(GTK_WIDGET(root),18); gtk_widget_set_margin_bottom(GTK_WIDGET(root),18);
  gtk_widget_set_margin_start(GTK_WIDGET(root),18); gtk_widget_set_margin_end(GTK_WIDGET(root),18);
  A.entry=GTK_ENTRY(gtk_entry_new());
  gtk_entry_set_placeholder_text(A.entry, "Search apps...");
  gtk_widget_add_css_class(GTK_WIDGET(A.entry),"search");
  g_signal_connect(A.entry,"changed",G_CALLBACK(on_changed),NULL);
  g_signal_connect(A.entry,"activate",G_CALLBACK(on_entry_activate),NULL);

  A.list=GTK_LIST_BOX(gtk_list_box_new());
  gtk_list_box_set_filter_func(A.list, filter_row, NULL, NULL);
  gtk_list_box_set_selection_mode(A.list, GTK_SELECTION_SINGLE);
  gtk_widget_add_css_class(GTK_WIDGET(A.list),"list");
  g_signal_connect(A.list,"row-activated",G_CALLBACK(on_activate_row),NULL);

  GtkScrolledWindow *sw=GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
  gtk_widget_set_vexpand(GTK_WIDGET(sw),TRUE);
  gtk_scrolled_window_set_child(sw, GTK_WIDGET(A.list));

  gtk_box_append(root,GTK_WIDGET(A.entry)); gtk_box_append(root,GTK_WIDGET(sw));
  gtk_window_set_child(A.win, GTK_WIDGET(root));

  GtkCssProvider *css=gtk_css_provider_new();
  gtk_css_provider_load_from_string(css,
    "window{background:rgba(20,12,30,0.94);color:#ece3ff;border-radius:18px;}"
    ".root{background:transparent;}"
    ".search{background:#221734;color:#ece3ff;border:1px solid #3b2a55;border-radius:12px;padding:12px 14px;font-size:15px;}"
    ".search:focus{border-color:#c084fc;box-shadow:0 0 0 2px rgba(192,132,252,0.2);}"
    ".list{background:transparent;}"
    "row{background:transparent;border-radius:12px;padding:4px;margin:2px 0;}"
    "row:selected,row:hover{background:rgba(192,132,252,0.18);}"
    ".row{padding:8px 10px;}"
    ".name{font-size:14px;font-weight:700;color:#f3ecff;}"
    ".desc{font-size:11px;color:#9c8ab8;}"
    "scrolledwindow{background:transparent;}"
  );
  gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(css), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);

  GtkEventController *key=gtk_event_controller_key_new();
  g_signal_connect(key,"key-pressed",G_CALLBACK(on_key),NULL);
  gtk_widget_add_controller(GTK_WIDGET(A.win), key);

  load_apps();
  gtk_window_present(A.win);
  gtk_widget_grab_focus(GTK_WIDGET(A.entry));
}

int main(int argc, char **argv){
  GtkApplication *app=gtk_application_new("dev.arcesso.Launcher", G_APPLICATION_NON_UNIQUE);
  g_signal_connect(app,"activate",G_CALLBACK(activate),NULL);
  int st=g_application_run(G_APPLICATION(app), argc, argv);
  g_object_unref(app); return st;
}
