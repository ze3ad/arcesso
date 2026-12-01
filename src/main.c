#define _GNU_SOURCE
#include <gtk/gtk.h>
#include <gtk4-layer-shell/gtk4-layer-shell.h>
#include <gio/gdesktopappinfo.h>
#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>
#include <string.h>
#include <sys/stat.h>

typedef struct {
  char *prompt,*placeholder,*font,*bg,*fg,*sel,*accent,*border,*muted;
  int width,height,radius,pad;
} Cfg;
typedef struct { GtkWindow *win; GtkListBox *list; GtkEntry *entry; Cfg cfg; } App;
typedef struct { GAppInfo *info; char *hay; } Item;
static App A;

static char *xstrdup(const char *s){ return g_strdup(s?s:""); }
static void cfg_defaults(void){
  A.cfg.prompt="> "; A.cfg.placeholder="Search...";
  A.cfg.font="JetBrainsMono Nerd Font 12";
  A.cfg.bg="rgba(20,12,30,0.96)"; A.cfg.fg="#ece3ff";
  A.cfg.sel="rgba(192,132,252,0.16)"; A.cfg.accent="#c084fc";
  A.cfg.border="#3b2a55"; A.cfg.muted="#9c8ab8";
  A.cfg.width=620; A.cfg.height=460; A.cfg.radius=14; A.cfg.pad=18;
}
static char *sdup(lua_State *L,const char *k,const char *d){ lua_getfield(L,-1,k); const char *v=lua_isstring(L,-1)?lua_tostring(L,-1):d; char *r=xstrdup(v); lua_pop(L,1); return r; }
static int inum(lua_State *L,const char *k,int d){ lua_getfield(L,-1,k); int r=lua_isinteger(L,-1)?(int)lua_tointeger(L,-1):(lua_isnumber(L,-1)?(int)lua_tonumber(L,-1):d); lua_pop(L,1); return r; }

static void load_config(void){
  cfg_defaults();
  char path[4096]; g_snprintf(path,sizeof(path),"%s/.config/arcesso/config.lua", g_get_home_dir());
  char *dir=g_path_get_dirname(path); g_mkdir_with_parents(dir,0755); g_free(dir);
  if(!g_file_test(path,G_FILE_TEST_EXISTS)){
    const char *def=
      "return {\n"
      "  prompt='> ',\n"
      "  placeholder='Search...',\n"
      "  font='JetBrainsMono Nerd Font 12',\n"
      "  width=620, height=460, radius=14, pad=18,\n"
      "  bg='rgba(20,12,30,0.96)', fg='#ece3ff', selection='rgba(192,132,252,0.16)',\n"
      "  accent='#c084fc', border='#3b2a55', muted='#9c8ab8',\n"
      "}\n";
    g_file_set_contents(path,def,strlen(def),NULL);
  }
  lua_State *L=luaL_newstate(); luaL_openlibs(L);
  if(luaL_dofile(L,path)==LUA_OK && lua_istable(L,-1)){
    A.cfg.prompt=sdup(L,"prompt",A.cfg.prompt);
    A.cfg.placeholder=sdup(L,"placeholder",A.cfg.placeholder);
    A.cfg.font=sdup(L,"font",A.cfg.font);
    A.cfg.bg=sdup(L,"bg",A.cfg.bg); A.cfg.fg=sdup(L,"fg",A.cfg.fg);
    A.cfg.sel=sdup(L,"selection",A.cfg.sel); A.cfg.accent=sdup(L,"accent",A.cfg.accent);
    A.cfg.border=sdup(L,"border",A.cfg.border); A.cfg.muted=sdup(L,"muted",A.cfg.muted);
    A.cfg.width=inum(L,"width",A.cfg.width); A.cfg.height=inum(L,"height",A.cfg.height);
    A.cfg.radius=inum(L,"radius",A.cfg.radius); A.cfg.pad=inum(L,"pad",A.cfg.pad);
  }
  lua_close(L);
}

static void quit_app(void){ if(A.win) gtk_window_close(A.win); }

static gboolean filter_row(GtkListBoxRow *row, gpointer u){ (void)u;
  const char *q=gtk_editable_get_text(GTK_EDITABLE(A.entry));
  if(!q||!*q) return TRUE;
  Item *it=g_object_get_data(G_OBJECT(row),"item"); if(!it||!it->hay) return TRUE;
  char *lq=g_ascii_strdown(q,-1);
  gboolean ok=TRUE;
  // simple subsequence-ish: all tokens must appear
  char **toks=g_strsplit_set(lq," \t",-1);
  for(int i=0;toks[i];i++){ if(*toks[i] && !strstr(it->hay,toks[i])) { ok=FALSE; break; } }
  g_strfreev(toks); g_free(lq); return ok;
}

static void launch_row(GtkListBoxRow *row){
  if(!row) return;
  Item *it=g_object_get_data(G_OBJECT(row),"item"); if(!it||!it->info) return;
  GdkDisplay *d=gdk_display_get_default();
  GAppLaunchContext *ctx=d?G_APP_LAUNCH_CONTEXT(gdk_display_get_app_launch_context(d)):NULL;
  GError *e=NULL; g_app_info_launch(it->info,NULL,ctx,&e);
  if(e) g_error_free(e);
  if(ctx) g_object_unref(ctx);
  quit_app();
}
static void on_activate_row(GtkListBox*b,GtkListBoxRow*r,gpointer u){(void)b;(void)u; launch_row(r);} 
static void on_entry_activate(GtkEntry*e,gpointer u){(void)e;(void)u;
  for(int y=0;;y++){ GtkListBoxRow*r=gtk_list_box_get_row_at_y(A.list,y); if(!r) break; if(gtk_widget_get_child_visible(GTK_WIDGET(r))){ launch_row(r); return; } }
}
static void on_changed(GtkEditable*ed,gpointer u){(void)ed;(void)u; gtk_list_box_invalidate_filter(A.list); gtk_list_box_invalidate_headers(A.list); }

static GtkWidget *make_row(GAppInfo *info){
  const char *name=g_app_info_get_display_name(info);
  const char *desc=g_app_info_get_description(info);
  const char *id=g_app_info_get_id(info);
  GtkBox *rowbox=GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL,2));
  gtk_widget_add_css_class(GTK_WIDGET(rowbox),"rowbox");

  GtkLabel *ln=GTK_LABEL(gtk_label_new(name?name:"Unknown"));
  gtk_label_set_xalign(ln,0.0f); gtk_label_set_ellipsize(ln,PANGO_ELLIPSIZE_END);
  gtk_widget_add_css_class(GTK_WIDGET(ln),"appname");

  char *sub = desc&&*desc ? g_strdup(desc) : (id?g_strdup(id):g_strdup(""));
  GtkLabel *ls=GTK_LABEL(gtk_label_new(sub)); g_free(sub);
  gtk_label_set_xalign(ls,0.0f); gtk_label_set_ellipsize(ls,PANGO_ELLIPSIZE_END);
  gtk_widget_add_css_class(GTK_WIDGET(ls),"appsub");

  gtk_box_append(rowbox,GTK_WIDGET(ln));
  gtk_box_append(rowbox,GTK_WIDGET(ls));

  char *lname=g_ascii_strdown(name?name:"",-1);
  char *ldesc=g_ascii_strdown(desc?desc:"",-1);
  char *lid=g_ascii_strdown(id?id:"",-1);
  Item *it=g_new0(Item,1); it->info=g_object_ref(info);
  it->hay=g_strdup_printf("%s %s %s",lname,ldesc,lid);
  g_free(lname); g_free(ldesc); g_free(lid);

  GtkListBoxRow *row=GTK_LIST_BOX_ROW(gtk_list_box_row_new());
  gtk_list_box_row_set_child(row,GTK_WIDGET(rowbox));
  g_object_set_data_full(G_OBJECT(row),"item",it,(GDestroyNotify)g_free); // simple free; info ref leaked? fix below
  return GTK_WIDGET(row);
}

static void item_free(gpointer p){ Item *it=p; if(!it) return; if(it->info) g_object_unref(it->info); g_free(it->hay); g_free(it); }

static GtkWidget *make_row_fixed(GAppInfo *info){
  GtkWidget *w=make_row(info);
  // replace data with proper destroy
  Item *it=g_object_get_data(G_OBJECT(w),"item");
  g_object_steal_data(G_OBJECT(w),"item");
  g_object_set_data_full(G_OBJECT(w),"item",it,item_free);
  return w;
}

static gint cmp_app(gconstpointer a,gconstpointer b){
  GAppInfo *A1=*(GAppInfo**)a,*B1=*(GAppInfo**)b;
  const char *na=g_app_info_get_display_name(A1); const char *nb=g_app_info_get_display_name(B1);
  return g_utf8_collate(na?na:"", nb?nb:"");
}

static void load_apps(void){
  GList *all=g_app_info_get_all();
  GPtrArray *arr=g_ptr_array_new_with_free_func(g_object_unref);
  for(GList*l=all;l;l=l->next){ GAppInfo*i=l->data; if(i && g_app_info_should_show(i)) g_ptr_array_add(arr,g_object_ref(i)); }
  g_list_free_full(all,g_object_unref);
  g_ptr_array_sort(arr,cmp_app);
  for(guint i=0;i<arr->len;i++) gtk_list_box_append(A.list, make_row_fixed(g_ptr_array_index(arr,i)));
  g_ptr_array_unref(arr);
}

static gboolean on_key(GtkEventControllerKey*c,guint key,guint kc,GdkModifierType st,gpointer u){
  (void)c;(void)kc;(void)st;(void)u;
  if(key==GDK_KEY_Escape){ quit_app(); return TRUE; }
  if(key==GDK_KEY_Down){ gtk_widget_child_focus(GTK_WIDGET(A.list),GTK_DIR_DOWN); return FALSE; }
  if(key==GDK_KEY_Up){ gtk_widget_child_focus(GTK_WIDGET(A.list),GTK_DIR_UP); return FALSE; }
  return FALSE;
}

static void apply_css(void){
  char css[4096];
  g_snprintf(css,sizeof(css),
    "window{background:%s;color:%s;}"
    ".root{padding:%dpx;}"
    ".panel{background:transparent;border:1px solid alpha(%s,0.7);border-radius:%dpx;padding:%dpx;}"
    ".search{background:rgba(255,255,255,0.03);color:%s;border:1px solid alpha(%s,0.55);border-radius:10px;padding:10px 12px;font-size:14px;min-height:0;box-shadow:none;}"
    ".search:focus{border-color:%s;outline:none;box-shadow:0 0 0 1px alpha(%s,0.35);}"
    ".list{background:transparent;}"
    ".list>row{padding:10px 12px;margin:2px 0;border-radius:10px;background:transparent;}"
    ".list>row:selected,.list>row:hover{background:%s;}"
    ".appname{font-size:13px;font-weight:600;color:%s;}"
    ".appsub{font-size:11px;color:%s;}"
    "scrolledwindow{background:transparent;}"
    "scrollbar slider{min-width:4px;min-height:4px;border-radius:999px;background:alpha(%s,0.45);}",
    A.cfg.bg,A.cfg.fg,
    A.cfg.pad,
    A.cfg.border,A.cfg.radius,A.cfg.pad,
    A.cfg.fg,A.cfg.border,
    A.cfg.accent,A.cfg.accent,
    A.cfg.sel,
    A.cfg.fg,
    A.cfg.muted,
    A.cfg.muted);
  GtkCssProvider *prov=gtk_css_provider_new();
  gtk_css_provider_load_from_string(prov, css);
  gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(prov), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_object_unref(prov);
}

static void activate(GtkApplication *app,gpointer u){ (void)u;
  load_config();
  A.win=GTK_WINDOW(gtk_application_window_new(app));
  gtk_layer_init_for_window(A.win);
  gtk_layer_set_layer(A.win, GTK_LAYER_SHELL_LAYER_OVERLAY);
  gtk_layer_set_keyboard_mode(A.win, GTK_LAYER_SHELL_KEYBOARD_MODE_EXCLUSIVE);
  gtk_layer_set_anchor(A.win, GTK_LAYER_SHELL_EDGE_TOP, FALSE);
  gtk_layer_set_anchor(A.win, GTK_LAYER_SHELL_EDGE_BOTTOM, FALSE);
  gtk_window_set_decorated(A.win,FALSE);
  gtk_window_set_default_size(A.win, A.cfg.width, A.cfg.height);

  GtkBox *root=GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL,0)); gtk_widget_add_css_class(GTK_WIDGET(root),"root");
  GtkBox *panel=GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL,10)); gtk_widget_add_css_class(GTK_WIDGET(panel),"panel");

  A.entry=GTK_ENTRY(gtk_entry_new());
  gtk_entry_set_placeholder_text(A.entry, A.cfg.placeholder);
  gtk_widget_add_css_class(GTK_WIDGET(A.entry),"search");
  g_signal_connect(A.entry,"changed",G_CALLBACK(on_changed),NULL);
  g_signal_connect(A.entry,"activate",G_CALLBACK(on_entry_activate),NULL);

  A.list=GTK_LIST_BOX(gtk_list_box_new());
  gtk_list_box_set_filter_func(A.list, filter_row, NULL, NULL);
  gtk_list_box_set_selection_mode(A.list, GTK_SELECTION_SINGLE);
  gtk_list_box_set_activate_on_single_click(A.list, FALSE);
  gtk_widget_add_css_class(GTK_WIDGET(A.list),"list");
  g_signal_connect(A.list,"row-activated",G_CALLBACK(on_activate_row),NULL);

  GtkScrolledWindow *sw=GTK_SCROLLED_WINDOW(gtk_scrolled_window_new());
  gtk_scrolled_window_set_policy(sw, GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_widget_set_vexpand(GTK_WIDGET(sw),TRUE);
  gtk_scrolled_window_set_child(sw, GTK_WIDGET(A.list));

  gtk_box_append(panel, GTK_WIDGET(A.entry));
  gtk_box_append(panel, GTK_WIDGET(sw));
  gtk_box_append(root, GTK_WIDGET(panel));
  gtk_window_set_child(A.win, GTK_WIDGET(root));

  GtkEventController *key=gtk_event_controller_key_new();
  g_signal_connect(key,"key-pressed",G_CALLBACK(on_key),NULL);
  gtk_widget_add_controller(GTK_WIDGET(A.win), key);

  apply_css();
  load_apps();
  gtk_window_present(A.win);
  gtk_widget_grab_focus(GTK_WIDGET(A.entry));
}

int main(int argc,char **argv){
  GtkApplication *app=gtk_application_new("dev.arcesso.Launcher", G_APPLICATION_NON_UNIQUE);
  g_signal_connect(app,"activate",G_CALLBACK(activate),NULL);
  int st=g_application_run(G_APPLICATION(app), argc, argv);
  g_object_unref(app);
  return st;
}
