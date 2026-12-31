/*
 * BlueBlood Browser v0.03 — Native Fedora/Wayland WebKitGTK 4.1 Host Bridge
 *
 * Blood Core owns 100% of browser state (tabs, containers, Shields rules,
 * SQLite WAL history/bookmarks/settings/session/vault, Auto-Sleep, search).
 * This thin C bridge renders the Warm Blue + BBB native GTK3 chrome and
 * embeds hardware-accelerated WebKitWebView instances per tab, communicating
 * back to Blood via a lock-free single-thread event queue.
 */

#include <gtk/gtk.h>
#include <gdk/gdkkeysyms.h>
#include <webkit2/webkit2.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <fcntl.h>

/* Event kind constants shared with src/engine/webkit_ffi.blood */
enum {
    BB_EV_NONE            = 0,
    BB_EV_QUIT            = 1,
    BB_EV_OMNIBOX_SUBMIT  = 2,
    BB_EV_NEW_TAB         = 3,
    BB_EV_CLOSE_TAB       = 4,
    BB_EV_SWITCH_TAB      = 5,
    BB_EV_BACK            = 6,
    BB_EV_FORWARD         = 7,
    BB_EV_RELOAD          = 8,
    BB_EV_HOME            = 9,
    BB_EV_TOGGLE_BOOKMARK = 10,
    BB_EV_TOGGLE_SHIELDS  = 11,
    BB_EV_TOGGLE_THEME    = 12,
    BB_EV_CYCLE_SEARCH    = 13,
    BB_EV_SLEEP_BG        = 14,
    BB_EV_TOGGLE_DEVTOOLS = 15,
    BB_EV_URI_CHANGED     = 16,
    BB_EV_TITLE_CHANGED   = 17,
    BB_EV_LOAD_PROGRESS   = 18,
    BB_EV_OPEN_NEW_TAB    = 19,
    BB_EV_INTERNAL_ACTION = 20,
    BB_EV_ZOOM_DELTA      = 21,
    BB_EV_REOPEN_CLOSED   = 22,
    BB_EV_DOWNLOAD_EVENT  = 23,
    BB_EV_TOGGLE_PERF     = 24,
    BB_EV_TOGGLE_AGENT    = 25,
    BB_EV_CYCLE_RAM       = 26
};

#define BB_MAX_EVENTS 256
#define BB_MAX_TABS   128
#define BB_CONTAINERS 5

typedef struct {
    int32_t  kind;
    uint64_t tab_id;
    int32_t  flag;
    char    *text;
} BBEvent;

typedef struct {
    uint64_t   id;
    int32_t    container;
    bool       is_private;
    bool       is_slept;
    bool       is_muted;
    GtkWidget *tab_box;
    GtkWidget *tab_btn;
    GtkWidget *tab_dot;
    GtkWidget *tab_favicon;
    GtkWidget *tab_label;
    GtkWidget *audio_btn;
    GtkWidget *audio_icon;
    GtkWidget *close_btn;
    GtkWidget *page_holder; /* GtkBox inside GtkStack */
    GtkWidget *webview;     /* WebKitWebView or NULL when slept */
    char      *last_url;
} BBTabSlot;

typedef struct {
    bool              initialized;
    bool              running;
    bool              dark_mode;
    bool              minimal_mode;
    int32_t           ram_budget_pct;
    uint32_t          total_ram_mb;
    bool              shields_enabled;
    bool              updating_omnibox;
    guint             heartbeat_id;
    char             *profile_dir;
    GtkWidget        *window;
    GtkWidget        *header_bar;
    GtkCssProvider   *css_provider;
    GtkWidget        *root_vbox;
    GtkWidget        *tab_strip;
    GtkWidget        *tab_list_box;
    GtkWidget        *new_tab_btn;
    GtkWidget        *nav_bar;
    GtkWidget        *back_btn;
    GtkWidget        *fwd_btn;
    GtkWidget        *reload_btn;
    GtkWidget        *home_btn;
    GtkWidget        *lock_icon;
    GtkWidget        *omnibox;
    GtkListStore     *ac_store;
    GtkEntryCompletion *ac_comp;
    GtkWidget        *star_btn;
    GtkWidget        *star_icon;
    GtkWidget        *perf_pill_btn;
    GtkWidget        *agent_btn;
    GtkWidget        *dl_btn;
    GtkWidget        *dl_popover;
    GtkWidget        *dl_list_box;
    GtkWidget        *dl_empty_lbl;
    GtkWidget        *shields_btn;
    GtkWidget        *menu_btn;
    GtkWidget        *menu_popover;
    GtkWidget        *mode_btn;
    GtkWidget        *ram_btn;
    GtkWidget        *search_btn;
    GtkWidget        *theme_btn;
    GtkWidget        *bm_bar;
    GtkWidget        *find_bar;
    GtkWidget        *find_entry;
    GtkWidget        *find_count_lbl;
    GtkWidget        *progress_bar;
    GtkWidget        *web_stack;
    int               ipc_fd;
    guint             ipc_watch_id;
    char              ipc_path[256];

    WebKitWebContext             *contexts[BB_CONTAINERS];
    WebKitUserContentFilterStore *filter_store;
    WebKitUserContentFilter      *active_filter;

    BBTabSlot tabs[BB_MAX_TABS];
    int       tab_count;
    uint64_t  active_tab_id;

    BBEvent   queue[BB_MAX_EVENTS];
    int       q_head;
    int       q_tail;
    int       q_count;
} BBHost;

static BBHost g_host;

/* ---------- Helpers ---------- */

static char *bb_dup_slice(const uint8_t *ptr, size_t len) {
    char *s = (char *)malloc(len + 1);
    if (!s) return NULL;
    if (len > 0 && ptr) memcpy(s, ptr, len);
    s[len] = '\0';
    return s;
}

static void bb_push_event(int32_t kind, uint64_t tab_id, int32_t flag, const char *text) {
    if (g_host.q_count >= BB_MAX_EVENTS) {
        /* Drop oldest event to stay bounded and non-blocking */
        free(g_host.queue[g_host.q_head].text);
        g_host.queue[g_host.q_head].text = NULL;
        g_host.q_head = (g_host.q_head + 1) % BB_MAX_EVENTS;
        g_host.q_count--;
    }
    BBEvent *ev = &g_host.queue[g_host.q_tail];
    ev->kind = kind;
    ev->tab_id = tab_id;
    ev->flag = flag;
    ev->text = text ? strdup(text) : NULL;
    g_host.q_tail = (g_host.q_tail + 1) % BB_MAX_EVENTS;
    g_host.q_count++;
}

static BBTabSlot *bb_find_tab(uint64_t tab_id) {
    for (int i = 0; i < g_host.tab_count; i++) {
        if (g_host.tabs[i].id == tab_id) return &g_host.tabs[i];
    }
    return NULL;
}

static const char *bb_container_class(int32_t c) {
    switch (c) {
        case 1: return "dot-work";
        case 2: return "dot-banking";
        case 3: return "dot-shopping";
        case 4: return "dot-private";
        default: return "dot-personal";
    }
}

/* Warm Blue BBB Shield SVG emblem for top-left chrome and window icon */
static const char *BB_BBB_SVG =
    "<svg xmlns='http://www.w3.org/2000/svg' width='26' height='26' viewBox='0 0 64 64'>"
    "<defs>"
    "<linearGradient id='g1' x1='0' y1='0' x2='1' y2='1'>"
    "<stop offset='0%' stop-color='#60A5FA'/>"
    "<stop offset='55%' stop-color='#2563EB'/>"
    "<stop offset='100%' stop-color='#1E3A8A'/>"
    "</linearGradient>"
    "</defs>"
    "<polygon points='32,3 57,15 53,45 32,61 11,45 7,15' fill='url(#g1)' stroke='#93C5FD' stroke-width='2.2'/>"
    "<polygon points='32,9 51,19 48,42 32,55 16,42 13,19' fill='#0F172A' fill-opacity='0.34'/>"
    "<text x='32' y='41' text-anchor='middle' font-family='sans-serif' font-weight='800' font-size='27' fill='#FFFFFF'>B</text>"
    "<text x='15.5' y='35' text-anchor='middle' font-family='sans-serif' font-weight='700' font-size='11' fill='#BFDBFE'>B</text>"
    "<text x='48.5' y='35' text-anchor='middle' font-family='sans-serif' font-weight='700' font-size='11' fill='#BFDBFE'>B</text>"
    "</svg>";

static GdkPixbuf *bb_make_logo_pixbuf(int size) {
    GError *err = NULL;
    GInputStream *stream = g_memory_input_stream_new_from_data(
        BB_BBB_SVG, (gssize)strlen(BB_BBB_SVG), NULL
    );
    GdkPixbuf *pb = gdk_pixbuf_new_from_stream_at_scale(stream, size, size, TRUE, NULL, &err);
    g_object_unref(stream);
    if (err) g_error_free(err);
    return pb;
}

/* Warm Blue Theme CSS: Strictly 2 Palettes — Sapphire & Twilight (Dark) + Warm Porcelain (Light) */
static const char *BB_CSS_DARK =
    "window.bb-window { background-color: #0A0F1D; color: #F1F5F9; }"
    "headerbar.bb-headerbar { background-color: #0A0F1D; background-image: none; border-bottom: none; box-shadow: none; padding: 4px 6px 0px 8px; min-height: 38px; }"
    "headerbar.bb-headerbar button.titlebutton { color: #94A3B8; background: transparent; border: none; box-shadow: none; min-width: 26px; min-height: 26px; border-radius: 999px; }"
    "headerbar.bb-headerbar button.titlebutton:hover { background-color: rgba(148,163,184,0.16); color: #F8FAFC; }"
    ".bb-tabstrip { background-color: transparent; padding: 0px; }"
    ".bb-findbar { background-color: #111B2E; padding: 5px 12px; border-bottom: 1px solid #1C2B47; }"
    ".bb-find-entry { background-color: #0A1120; color: #F8FAFC; border: 1px solid #243656; border-radius: 999px; padding: 3px 12px; min-height: 28px; min-width: 240px; font-size: 13px; }"
    ".bb-find-entry:focus { border-color: #3B82F6; }"
    ".bb-find-count { color: #8FA3BF; font-size: 12px; margin: 0px 6px; }"
    ".bb-audio-btn { background: transparent; border: none; box-shadow: none; padding: 1px 3px; min-width: 18px; min-height: 18px; border-radius: 999px; color: #60A5FA; }"
    ".bb-audio-btn:hover { background-color: rgba(59,130,246,0.20); color: #FFFFFF; }"
    ".bb-dl-active { color: #38BDF8; }"
    ".bb-dl-row { padding: 6px 8px; border-radius: 8px; background-color: rgba(15,23,42,0.55); margin-bottom: 4px; }"
    ".bb-brand-badge { padding: 0px 6px 4px 4px; }"
    ".bb-tab { background-color: transparent; color: #8FA3BF; border: none; border-radius: 10px 10px 0px 0px; padding: 0px 4px 0px 6px; margin-right: 2px; min-height: 34px; }"
    ".bb-tab:hover { background-color: rgba(30,45,74,0.55); color: #E2E8F0; }"
    ".bb-tab-active { background-color: #111B2E; color: #F8FAFC; box-shadow: inset 0 2px 0 #3B82F6; }"
    ".bb-tab-slept { opacity: 0.55; }"
    ".bb-tab-btn { background: transparent; border: none; box-shadow: none; padding: 2px 6px 2px 2px; color: inherit; font-weight: 500; font-size: 12.5px; }"
    ".bb-tab-close { background: transparent; border: none; box-shadow: none; padding: 2px; min-width: 20px; min-height: 20px; border-radius: 999px; color: #7C92B2; }"
    ".bb-tab-close:hover { background-color: rgba(248,113,113,0.18); color: #FCA5A5; }"
    ".bb-newtab-btn { background: transparent; border: none; box-shadow: none; border-radius: 999px; min-width: 28px; min-height: 28px; padding: 2px; margin: 2px 0px 4px 4px; color: #94A3B8; }"
    ".bb-newtab-btn:hover { background-color: rgba(59,130,246,0.18); color: #F8FAFC; }"
    ".bb-dot { font-size: 8px; margin-right: 5px; }"
    ".dot-personal { color: #60A5FA; }"
    ".dot-work     { color: #34D399; }"
    ".dot-banking  { color: #FBBF24; }"
    ".dot-shopping { color: #F472B6; }"
    ".dot-private  { color: #C084FC; }"
    ".bb-navbar { background-color: #111B2E; padding: 6px 10px; border-bottom: 1px solid #1C2B47; }"
    ".bb-icon-btn { background: transparent; color: #CBD5E1; border: none; border-radius: 999px; padding: 5px; min-height: 30px; min-width: 30px; box-shadow: none; }"
    ".bb-icon-btn:hover { background-color: rgba(148,163,184,0.14); color: #FFFFFF; }"
    ".bb-perf-min { background-color: rgba(148,163,184,0.12); color: #94A3B8; border: 1px solid #1E2D4A; border-radius: 999px; padding: 2px 10px; min-height: 26px; font-size: 11.5px; font-weight: 600; box-shadow: none; }"
    ".bb-perf-min:hover { background-color: rgba(148,163,184,0.20); color: #E2E8F0; }"
    ".bb-perf-max { background-color: rgba(59,130,246,0.22); color: #93C5FD; border: 1px solid #3B82F6; border-radius: 999px; padding: 2px 10px; min-height: 26px; font-size: 11.5px; font-weight: 700; box-shadow: none; }"
    ".bb-perf-max:hover { background-color: rgba(59,130,246,0.32); color: #FFFFFF; }"
    ".bb-shields-on { color: #60A5FA; }"
    ".bb-shields-on:hover { background-color: rgba(59,130,246,0.18); color: #93C5FD; }"
    ".bb-shields-off { color: #F87171; }"
    ".bb-shields-off:hover { background-color: rgba(248,113,113,0.16); color: #FCA5A5; }"
    ".bb-omnibox-wrap { background-color: #0A1120; border: 1.5px solid #1D2D4A; border-radius: 999px; padding: 0px 6px 0px 12px; min-height: 34px; }"
    ".bb-omnibox-wrap:focus-within { background-color: #080E1B; border-color: #3B82F6; box-shadow: 0 0 0 2px rgba(59,130,246,0.22); }"
    ".bb-lock-secure { color: #34D399; margin-right: 4px; }"
    ".bb-lock-internal { color: #64748B; margin-right: 4px; }"
    ".bb-lock-plain { color: #FBBF24; margin-right: 4px; }"
    "entry.bb-omnibox { background: transparent; border: none; box-shadow: none; color: #F8FAFC; font-size: 13.5px; caret-color: #60A5FA; padding: 4px 4px; }"
    "entry.bb-omnibox selection { background-color: #2563EB; color: #FFFFFF; }"
    ".bb-star-btn { background: transparent; border: none; box-shadow: none; border-radius: 999px; padding: 4px; min-width: 26px; min-height: 26px; color: #64748B; }"
    ".bb-star-btn:hover { background-color: rgba(148,163,184,0.14); color: #E2E8F0; }"
    ".bb-star-active { color: #FBBF24; }"
    ".bb-bmbar { background-color: #111B2E; padding: 2px 10px 5px 10px; border-bottom: 1px solid #1C2B47; }"
    ".bb-bm-btn { background: transparent; color: #94A3B8; border: none; border-radius: 6px; padding: 3px 9px; min-height: 22px; font-size: 12px; font-weight: 500; box-shadow: none; }"
    ".bb-bm-btn:hover { background-color: rgba(148,163,184,0.12); color: #F8FAFC; }"
    "popover.bb-popover { background-color: #111B2E; border: 1px solid #243656; border-radius: 12px; padding: 6px; }"
    ".bb-menu-item { background: transparent; color: #E2E8F0; border: none; border-radius: 8px; padding: 7px 12px; font-size: 13px; font-weight: 500; box-shadow: none; }"
    ".bb-menu-item:hover { background-color: rgba(59,130,246,0.18); color: #FFFFFF; }"
    "separator.bb-menu-sep { background-color: #1F304F; margin: 4px 6px; min-height: 1px; }"
    "progressbar.bb-progress trough { min-height: 2px; background-color: #111B2E; border: none; }"
    "progressbar.bb-progress progress { min-height: 2px; background-image: linear-gradient(90deg, #2563EB, #60A5FA); border: none; }"
    ".bb-sleep-view { background-color: #0B1120; color: #94A3B8; }";

static const char *BB_CSS_LIGHT =
    "window.bb-window { background-color: #E4EDF8; color: #0F172A; }"
    "headerbar.bb-headerbar { background-color: #E4EDF8; background-image: none; border-bottom: none; box-shadow: none; padding: 4px 6px 0px 8px; min-height: 38px; }"
    "headerbar.bb-headerbar button.titlebutton { color: #475569; background: transparent; border: none; box-shadow: none; min-width: 26px; min-height: 26px; border-radius: 999px; }"
    "headerbar.bb-headerbar button.titlebutton:hover { background-color: rgba(15,23,42,0.10); color: #0F172A; }"
    ".bb-tabstrip { background-color: transparent; padding: 0px; }"
    ".bb-findbar { background-color: #FFFFFF; padding: 5px 12px; border-bottom: 1px solid #E2E8F0; }"
    ".bb-find-entry { background-color: #F1F5FA; color: #0F172A; border: 1px solid #CBD8EB; border-radius: 999px; padding: 3px 12px; min-height: 28px; min-width: 240px; font-size: 13px; }"
    ".bb-find-entry:focus { background-color: #FFFFFF; border-color: #2563EB; }"
    ".bb-find-count { color: #64748B; font-size: 12px; margin: 0px 6px; }"
    ".bb-audio-btn { background: transparent; border: none; box-shadow: none; padding: 1px 3px; min-width: 18px; min-height: 18px; border-radius: 999px; color: #2563EB; }"
    ".bb-audio-btn:hover { background-color: rgba(37,99,235,0.14); color: #1D4ED8; }"
    ".bb-dl-active { color: #2563EB; }"
    ".bb-dl-row { padding: 6px 8px; border-radius: 8px; background-color: #F1F5FA; margin-bottom: 4px; }"
    ".bb-brand-badge { padding: 0px 6px 4px 4px; }"
    ".bb-tab { background-color: transparent; color: #475569; border: none; border-radius: 10px 10px 0px 0px; padding: 0px 4px 0px 6px; margin-right: 2px; min-height: 34px; }"
    ".bb-tab:hover { background-color: rgba(255,255,255,0.55); color: #0F172A; }"
    ".bb-tab-active { background-color: #FFFFFF; color: #0F172A; box-shadow: inset 0 2px 0 #2563EB; }"
    ".bb-tab-slept { opacity: 0.55; }"
    ".bb-tab-btn { background: transparent; border: none; box-shadow: none; padding: 2px 6px 2px 2px; color: inherit; font-weight: 500; font-size: 12.5px; }"
    ".bb-tab-close { background: transparent; border: none; box-shadow: none; padding: 2px; min-width: 20px; min-height: 20px; border-radius: 999px; color: #64748B; }"
    ".bb-tab-close:hover { background-color: rgba(239,68,68,0.12); color: #DC2626; }"
    ".bb-newtab-btn { background: transparent; border: none; box-shadow: none; border-radius: 999px; min-width: 28px; min-height: 28px; padding: 2px; margin: 2px 0px 4px 4px; color: #475569; }"
    ".bb-newtab-btn:hover { background-color: rgba(37,99,235,0.12); color: #0F172A; }"
    ".bb-dot { font-size: 8px; margin-right: 5px; }"
    ".dot-personal { color: #2563EB; }"
    ".dot-work     { color: #059669; }"
    ".dot-banking  { color: #D97706; }"
    ".dot-shopping { color: #DB2777; }"
    ".dot-private  { color: #7C3AED; }"
    ".bb-navbar { background-color: #FFFFFF; padding: 6px 10px; border-bottom: 1px solid #E2E8F0; }"
    ".bb-icon-btn { background: transparent; color: #334155; border: none; border-radius: 999px; padding: 5px; min-height: 30px; min-width: 30px; box-shadow: none; }"
    ".bb-icon-btn:hover { background-color: #EFF4FB; color: #0F172A; }"
    ".bb-perf-min { background-color: #F1F5FA; color: #475569; border: 1px solid #D5E0F0; border-radius: 999px; padding: 2px 10px; min-height: 26px; font-size: 11.5px; font-weight: 600; box-shadow: none; }"
    ".bb-perf-min:hover { background-color: #E2ECFA; color: #0F172A; }"
    ".bb-perf-max { background-color: #DBEAFE; color: #1D4ED8; border: 1px solid #3B82F6; border-radius: 999px; padding: 2px 10px; min-height: 26px; font-size: 11.5px; font-weight: 700; box-shadow: none; }"
    ".bb-perf-max:hover { background-color: #BFDBFE; color: #1E3A8A; }"
    ".bb-shields-on { color: #2563EB; }"
    ".bb-shields-on:hover { background-color: #DBEAFE; color: #1D4ED8; }"
    ".bb-shields-off { color: #DC2626; }"
    ".bb-shields-off:hover { background-color: #FEE2E2; color: #B91C1C; }"
    ".bb-omnibox-wrap { background-color: #F1F5FA; border: 1.5px solid transparent; border-radius: 999px; padding: 0px 6px 0px 12px; min-height: 34px; }"
    ".bb-omnibox-wrap:hover { background-color: #E8EFF8; }"
    ".bb-omnibox-wrap:focus-within { background-color: #FFFFFF; border-color: #2563EB; box-shadow: 0 0 0 2px rgba(37,99,235,0.16); }"
    ".bb-lock-secure { color: #059669; margin-right: 4px; }"
    ".bb-lock-internal { color: #64748B; margin-right: 4px; }"
    ".bb-lock-plain { color: #D97706; margin-right: 4px; }"
    "entry.bb-omnibox { background: transparent; border: none; box-shadow: none; color: #0F172A; font-size: 13.5px; caret-color: #2563EB; padding: 4px 4px; }"
    ".bb-star-btn { background: transparent; border: none; box-shadow: none; border-radius: 999px; padding: 4px; min-width: 26px; min-height: 26px; color: #64748B; }"
    ".bb-star-btn:hover { background-color: rgba(15,23,42,0.06); color: #0F172A; }"
    ".bb-star-active { color: #D97706; }"
    ".bb-bmbar { background-color: #FFFFFF; padding: 2px 10px 5px 10px; border-bottom: 1px solid #E2E8F0; }"
    ".bb-bm-btn { background: transparent; color: #475569; border: none; border-radius: 6px; padding: 3px 9px; min-height: 22px; font-size: 12px; font-weight: 500; box-shadow: none; }"
    ".bb-bm-btn:hover { background-color: #EFF4FB; color: #0F172A; }"
    "popover.bb-popover { background-color: #FFFFFF; border: 1px solid #D5E0F0; border-radius: 12px; padding: 6px; }"
    ".bb-menu-item { background: transparent; color: #1E293B; border: none; border-radius: 8px; padding: 7px 12px; font-size: 13px; font-weight: 500; box-shadow: none; }"
    ".bb-menu-item:hover { background-color: #EFF6FF; color: #1D4ED8; }"
    "separator.bb-menu-sep { background-color: #E2E8F0; margin: 4px 6px; min-height: 1px; }"
    "progressbar.bb-progress trough { min-height: 2px; background-color: #FFFFFF; border: none; }"
    "progressbar.bb-progress progress { min-height: 2px; background-image: linear-gradient(90deg, #1D4ED8, #3B82F6); border: none; }"
    ".bb-sleep-view { background-color: #F6F8FC; color: #475569; }";

static void bb_apply_theme_css(bool dark) {
    g_host.dark_mode = dark;
    const char *css = dark ? BB_CSS_DARK : BB_CSS_LIGHT;
    gtk_css_provider_load_from_data(g_host.css_provider, css, -1, NULL);
    GtkSettings *settings = gtk_settings_get_default();
    if (settings) {
        g_object_set(settings, "gtk-application-prefer-dark-theme", dark ? TRUE : FALSE, NULL);
    }
}

/* ---------- WebKit Contexts (Container Isolation) ---------- */

static uint32_t bb_detect_total_ram_mb(void) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return 4096;
    char line[128];
    uint64_t kb = 0;
    while (fgets(line, sizeof(line), f)) {
        if (sscanf(line, "MemTotal: %llu kB", (unsigned long long *)&kb) == 1) break;
    }
    fclose(f);
    uint32_t mb = (uint32_t)(kb / 1024);
    return mb >= 1024 ? mb : 4096;
}

static uint32_t bb_compute_budget_mb(int32_t pct) {
    if (pct < 5) pct = 5;
    if (pct > 50) pct = 50;
    uint32_t total = g_host.total_ram_mb > 0 ? g_host.total_ram_mb : 4096;
    uint32_t mb = (uint32_t)(((uint64_t)total * (uint64_t)pct) / 100);
    if (mb < 320) mb = 320;
    if (mb > 8192) mb = 8192;
    return mb;
}

static void bb_apply_perf_profile(bool minimal, int32_t pct) {
    if (pct < 5) pct = 5;
    if (pct > 50) pct = 50;
    g_host.minimal_mode = minimal;
    g_host.ram_budget_pct = pct;
    uint32_t limit_mb = bb_compute_budget_mb(pct);

    WebKitMemoryPressureSettings *mps = webkit_memory_pressure_settings_new();
    webkit_memory_pressure_settings_set_memory_limit(mps, limit_mb);
    webkit_memory_pressure_settings_set_strict_threshold(mps, 0.85);
    webkit_memory_pressure_settings_set_conservative_threshold(mps, 0.65);
    webkit_memory_pressure_settings_set_poll_interval(mps, 10.0);
    webkit_website_data_manager_set_memory_pressure_settings(mps);
    webkit_memory_pressure_settings_free(mps);

    /* Min keeps disk HTTP cache (DOCUMENT_BROWSER) for fast repeat loads; Max uses full RAM cache (WEB_BROWSER) */
    WebKitCacheModel cm = minimal
        ? WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER
        : WEBKIT_CACHE_MODEL_WEB_BROWSER;
    for (int i = 0; i < BB_CONTAINERS; i++) {
        if (g_host.contexts[i]) {
            webkit_web_context_set_cache_model(g_host.contexts[i], cm);
        }
    }

    char tip[128];
    snprintf(
        tip, sizeof(tip),
        "%s (%d%% RAM = %u MB cap) — click to switch Min / Max",
        minimal ? "Min Mode (Low-RAM)" : "Max Speed Mode",
        pct, limit_mb
    );
    if (g_host.perf_pill_btn) {
        gtk_button_set_label(GTK_BUTTON(g_host.perf_pill_btn), minimal ? "Min" : "Max");
        gtk_widget_set_tooltip_text(g_host.perf_pill_btn, tip);
        GtkStyleContext *sc = gtk_widget_get_style_context(g_host.perf_pill_btn);
        if (minimal) {
            gtk_style_context_add_class(sc, "bb-perf-min");
            gtk_style_context_remove_class(sc, "bb-perf-max");
        } else {
            gtk_style_context_add_class(sc, "bb-perf-max");
            gtk_style_context_remove_class(sc, "bb-perf-min");
        }
    }
    if (g_host.mode_btn) {
        gtk_button_set_label(
            GTK_BUTTON(g_host.mode_btn),
            minimal ? "Mode: Min (Low-RAM)" : "Mode: Max (Fastest)"
        );
    }
    if (g_host.ram_btn) {
        char rbuf[64];
        if (limit_mb >= 1024) {
            snprintf(rbuf, sizeof(rbuf), "RAM Budget: %d%% (%.1f GB)", pct, (double)limit_mb / 1024.0);
        } else {
            snprintf(rbuf, sizeof(rbuf), "RAM Budget: %d%% (%u MB)", pct, limit_mb);
        }
        gtk_button_set_label(GTK_BUTTON(g_host.ram_btn), rbuf);
    }
}

typedef struct {
    GtkWidget *row;
    GtkWidget *title_lbl;
    GtkWidget *prog_bar;
    GtkWidget *open_btn;
    char      *dest_uri;
} BBDownloadUI;

static void on_dl_open_clicked(GtkButton *btn, gpointer d) {
    (void)btn;
    const char *uri = (const char *)d;
    if (uri && uri[0] && g_host.window) {
        gtk_show_uri_on_window(GTK_WINDOW(g_host.window), uri, GDK_CURRENT_TIME, NULL);
    }
}

static gboolean on_dl_decide_destination(WebKitDownload *dl, const gchar *suggested, gpointer d) {
    BBDownloadUI *ui = (BBDownloadUI *)d;
    const char *home = getenv("HOME");
    char dl_dir[384];
    snprintf(dl_dir, sizeof(dl_dir), "%s/Downloads", (home && home[0]) ? home : "/tmp");
    g_mkdir_with_parents(dl_dir, 0755);

    const char *fname = (suggested && suggested[0]) ? suggested : "download.bin";
    char full_path[512];
    snprintf(full_path, sizeof(full_path), "%s/%s", dl_dir, fname);
    if (access(full_path, F_OK) == 0) {
        snprintf(full_path, sizeof(full_path), "%s/%lld-%s", dl_dir, (long long)g_get_real_time() / 1000, fname);
    }
    char *uri = g_filename_to_uri(full_path, NULL, NULL);
    if (uri) {
        webkit_download_set_destination(dl, uri);
        if (ui) {
            free(ui->dest_uri);
            ui->dest_uri = strdup(uri);
            gtk_label_set_text(GTK_LABEL(ui->title_lbl), fname);
        }
        g_free(uri);
    }
    return TRUE;
}

static void on_dl_progress(WebKitDownload *dl, GParamSpec *pspec, gpointer d) {
    (void)pspec;
    BBDownloadUI *ui = (BBDownloadUI *)d;
    if (!ui) return;
    double p = webkit_download_get_estimated_progress(dl);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(ui->prog_bar), p);
}

static void on_dl_finished(WebKitDownload *dl, gpointer d) {
    (void)dl;
    BBDownloadUI *ui = (BBDownloadUI *)d;
    if (!ui) return;
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(ui->prog_bar), 1.0);
    gtk_widget_set_sensitive(ui->open_btn, TRUE);
    if (ui->dest_uri) {
        g_signal_connect_data(
            ui->open_btn, "clicked",
            G_CALLBACK(on_dl_open_clicked),
            strdup(ui->dest_uri),
            (GClosureNotify)free,
            0
        );
    }
    if (g_host.dl_btn) {
        gtk_style_context_remove_class(gtk_widget_get_style_context(g_host.dl_btn), "bb-dl-active");
    }
}

static void on_context_download_started(WebKitWebContext *ctx, WebKitDownload *dl, gpointer d) {
    (void)ctx; (void)d;
    if (!g_host.dl_list_box) return;
    if (g_host.dl_empty_lbl) gtk_widget_hide(g_host.dl_empty_lbl);
    if (g_host.dl_btn) {
        gtk_style_context_add_class(gtk_widget_get_style_context(g_host.dl_btn), "bb-dl-active");
    }

    BBDownloadUI *ui = (BBDownloadUI *)calloc(1, sizeof(BBDownloadUI));
    ui->row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->row), "bb-dl-row");

    GtkWidget *top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    ui->title_lbl = gtk_label_new("Downloading...");
    gtk_label_set_xalign(GTK_LABEL(ui->title_lbl), 0.0f);
    gtk_label_set_ellipsize(GTK_LABEL(ui->title_lbl), PANGO_ELLIPSIZE_END);
    ui->open_btn = gtk_button_new_with_label("Open");
    gtk_widget_set_sensitive(ui->open_btn, FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->open_btn), "bb-menu-item");
    gtk_box_pack_start(GTK_BOX(top), ui->title_lbl, TRUE, TRUE, 0);
    gtk_box_pack_end(GTK_BOX(top), ui->open_btn, FALSE, FALSE, 0);

    ui->prog_bar = gtk_progress_bar_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(ui->prog_bar), "bb-progress");
    gtk_box_pack_start(GTK_BOX(ui->row), top, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(ui->row), ui->prog_bar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_host.dl_list_box), ui->row, FALSE, FALSE, 0);
    gtk_box_reorder_child(GTK_BOX(g_host.dl_list_box), ui->row, 0);
    gtk_widget_show_all(ui->row);

    g_signal_connect(dl, "decide-destination", G_CALLBACK(on_dl_decide_destination), ui);
    g_signal_connect(dl, "notify::estimated-progress", G_CALLBACK(on_dl_progress), ui);
    g_signal_connect(dl, "finished", G_CALLBACK(on_dl_finished), ui);
}

static WebKitWebContext *bb_get_container_context(int32_t container, bool is_private) {
    if (container < 0 || container >= BB_CONTAINERS) container = 0;
    if (is_private) container = 4;
    if (g_host.contexts[container]) return g_host.contexts[container];

    WebKitWebsiteDataManager *dm = NULL;
    if (container == 4) {
        dm = webkit_website_data_manager_new_ephemeral();
    } else {
        const char *cname = "personal";
        if (container == 1) cname = "work";
        else if (container == 2) cname = "banking";
        else if (container == 3) cname = "shopping";

        char data_dir[512];
        char cache_dir[512];
        const char *base = (g_host.profile_dir && g_host.profile_dir[0]) ? g_host.profile_dir : "/tmp/blueblood_wk";
        snprintf(data_dir, sizeof(data_dir), "%s/webkit/%s/data", base, cname);
        snprintf(cache_dir, sizeof(cache_dir), "%s/webkit/%s/cache", base, cname);
        g_mkdir_with_parents(data_dir, 0700);
        g_mkdir_with_parents(cache_dir, 0700);

        dm = webkit_website_data_manager_new(
            "base-data-directory", data_dir,
            "base-cache-directory", cache_dir,
            NULL
        );
    }

    bb_apply_perf_profile(g_host.minimal_mode, g_host.ram_budget_pct);

    WebKitWebContext *ctx = webkit_web_context_new_with_website_data_manager(dm);
    g_object_unref(dm);

    webkit_web_context_set_cache_model(
        ctx,
        g_host.minimal_mode ? WEBKIT_CACHE_MODEL_DOCUMENT_BROWSER : WEBKIT_CACHE_MODEL_WEB_BROWSER
    );
    webkit_web_context_set_process_model(ctx, WEBKIT_PROCESS_MODEL_MULTIPLE_SECONDARY_PROCESSES);
    if (container != 4) {
        char fav_dir[512];
        const char *base = (g_host.profile_dir && g_host.profile_dir[0]) ? g_host.profile_dir : "/tmp/blueblood_wk";
        snprintf(fav_dir, sizeof(fav_dir), "%s/webkit/favicons", base);
        g_mkdir_with_parents(fav_dir, 0700);
        webkit_web_context_set_favicon_database_directory(ctx, fav_dir);
    }
    g_signal_connect(ctx, "download-started", G_CALLBACK(on_context_download_started), NULL);

    g_host.contexts[container] = ctx;
    return ctx;
}

/* ---------- WebKit Signals ---------- */

static gboolean on_decide_policy(
    WebKitWebView *wv,
    WebKitPolicyDecision *decision,
    WebKitPolicyDecisionType type,
    gpointer user_data
) {
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    if (type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION ||
        type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
        WebKitNavigationPolicyDecision *nav = WEBKIT_NAVIGATION_POLICY_DECISION(decision);
        WebKitNavigationAction *action = webkit_navigation_policy_decision_get_navigation_action(nav);
        WebKitURIRequest *req = webkit_navigation_action_get_request(action);
        const char *uri = req ? webkit_uri_request_get_uri(req) : NULL;
        if (uri && (g_str_has_prefix(uri, "blood://") || g_str_has_prefix(uri, "bb-action://"))) {
            webkit_policy_decision_ignore(decision);
            bb_push_event(BB_EV_INTERNAL_ACTION, tab_id, 0, uri);
            return TRUE;
        }
        if (type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION && uri && uri[0]) {
            webkit_policy_decision_ignore(decision);
            bb_push_event(BB_EV_OPEN_NEW_TAB, tab_id, 0, uri);
            return TRUE;
        }
    } else if (type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
        WebKitResponsePolicyDecision *rdec = WEBKIT_RESPONSE_POLICY_DECISION(decision);
        if (!webkit_response_policy_decision_is_mime_type_supported(rdec)) {
            WebKitURIRequest *req = webkit_response_policy_decision_get_request(rdec);
            const char *uri = req ? webkit_uri_request_get_uri(req) : "";
            webkit_policy_decision_download(decision);
            bb_push_event(BB_EV_DOWNLOAD_EVENT, tab_id, 0, uri);
            return TRUE;
        }
    }
    (void)wv;
    return FALSE;
}

static void on_uri_changed(WebKitWebView *wv, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    const char *uri = webkit_web_view_get_uri(wv);
    if (!uri || !uri[0]) return;
    if (g_str_has_prefix(uri, "about:blank") || g_str_has_prefix(uri, "https://blueblood.home/")) return;
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (slot) {
        free(slot->last_url);
        slot->last_url = strdup(uri);
    }
    bb_push_event(BB_EV_URI_CHANGED, tab_id, 0, uri);
}

static void on_title_changed(WebKitWebView *wv, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    const char *title = webkit_web_view_get_title(wv);
    if (title && title[0]) {
        bb_push_event(BB_EV_TITLE_CHANGED, tab_id, 0, title);
    }
}

static void on_load_progress(WebKitWebView *wv, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    double prog = webkit_web_view_get_estimated_load_progress(wv);
    int32_t pct = (int32_t)(prog * 100.0);
    if (tab_id == g_host.active_tab_id && g_host.progress_bar) {
        if (pct > 0 && pct < 100) {
            gtk_widget_show(g_host.progress_bar);
            gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(g_host.progress_bar), prog);
        } else {
            gtk_widget_hide(g_host.progress_bar);
        }
    }
    bb_push_event(BB_EV_LOAD_PROGRESS, tab_id, pct, NULL);
}

static GtkWidget *on_create_webview(WebKitWebView *wv, WebKitNavigationAction *action, gpointer user_data) {
    (void)wv;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    WebKitURIRequest *req = webkit_navigation_action_get_request(action);
    const char *uri = req ? webkit_uri_request_get_uri(req) : NULL;
    if (uri && uri[0]) {
        bb_push_event(BB_EV_OPEN_NEW_TAB, tab_id, 0, uri);
    }
    return NULL;
}

/* Zero-boot-overhead YouTube ad-skipper: only active on /watch pages, throttled via rAF */
static const char *BB_YT_ADBLOCK_JS =
    "(function(){"
    "if(!/\\.youtube\\.com$/i.test(location.hostname))return;"
    "var pending=false;"
    "function sweep(){"
    "  pending=false;"
    "  if(location.pathname!=='/watch')return;"
    "  var p=document.querySelector('.html5-video-player');"
    "  if(!p)return;"
    "  if(p.classList.contains('ad-showing')||p.classList.contains('ad-interrupting')){"
    "    var v=p.querySelector('video');"
    "    if(v&&isFinite(v.duration)&&v.duration>0){v.muted=true;v.currentTime=v.duration;}"
    "    var btn=document.querySelector('.ytp-skip-ad-button,.ytp-ad-skip-button,.ytp-ad-skip-button-modern');"
    "    if(btn)btn.click();"
    "  }"
    "}"
    "function sched(){if(!pending&&location.pathname==='/watch'){pending=true;requestAnimationFrame(sweep);}}"
    "window.addEventListener('yt-navigate-finish',sched);"
    "setInterval(sched,800);"
    "})();";

static void bb_attach_shields_to_ucm(WebKitUserContentManager *ucm) {
    webkit_user_content_manager_remove_all_filters(ucm);
    webkit_user_content_manager_remove_all_scripts(ucm);
    if (!g_host.shields_enabled) return;
    if (g_host.active_filter) {
        webkit_user_content_manager_add_filter(ucm, g_host.active_filter);
    }
    WebKitUserScript *ys = webkit_user_script_new(
        BB_YT_ADBLOCK_JS,
        WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_END,
        NULL,
        NULL
    );
    webkit_user_content_manager_add_script(ucm, ys);
    webkit_user_script_unref(ys);
}

static void on_load_changed(WebKitWebView *wv, WebKitLoadEvent ev, gpointer user_data) {
    (void)user_data;
    static gint64 t_start = 0;
    if (!getenv("BLUEBLOOD_BENCH_LOAD")) return;
    const char *uri = webkit_web_view_get_uri(wv);
    if (!uri || g_str_has_prefix(uri, "https://blueblood.home/") || g_str_has_prefix(uri, "about:")) return;
    if (ev == WEBKIT_LOAD_STARTED) {
        t_start = g_get_monotonic_time();
    } else if (ev == WEBKIT_LOAD_COMMITTED && t_start > 0) {
        fprintf(stderr, "[BENCH] COMMITTED %s in %.2f s\n", uri, (double)(g_get_monotonic_time() - t_start) / 1e6);
    } else if (ev == WEBKIT_LOAD_FINISHED && t_start > 0) {
        fprintf(stderr, "[BENCH] FINISHED  %s in %.2f s\n", uri, (double)(g_get_monotonic_time() - t_start) / 1e6);
    }
}

static void on_favicon_changed(WebKitWebView *wv, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot || !slot->tab_favicon) return;
    cairo_surface_t *surf = webkit_web_view_get_favicon(wv);
    if (!surf) {
        gtk_widget_hide(slot->tab_favicon);
        gtk_widget_show(slot->tab_dot);
        return;
    }
    int w = cairo_image_surface_get_width(surf);
    int h = cairo_image_surface_get_height(surf);
    if (w <= 0 || h <= 0) return;
    GdkPixbuf *pb = gdk_pixbuf_get_from_surface(surf, 0, 0, w, h);
    if (pb) {
        GdkPixbuf *scaled = gdk_pixbuf_scale_simple(pb, 15, 15, GDK_INTERP_BILINEAR);
        g_object_unref(pb);
        if (scaled) {
            gtk_image_set_from_pixbuf(GTK_IMAGE(slot->tab_favicon), scaled);
            g_object_unref(scaled);
            gtk_widget_hide(slot->tab_dot);
            gtk_widget_show(slot->tab_favicon);
        }
    }
}

static void on_audio_changed(WebKitWebView *wv, GParamSpec *pspec, gpointer user_data) {
    (void)pspec;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot || !slot->audio_btn) return;
    gboolean playing = webkit_web_view_is_playing_audio(wv);
    if (playing || slot->is_muted) {
        gtk_widget_show(slot->audio_btn);
    } else {
        gtk_widget_hide(slot->audio_btn);
    }
}

static void on_audio_mute_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn;
    uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot || !slot->webview) return;
    slot->is_muted = !slot->is_muted;
    webkit_web_view_set_is_muted(WEBKIT_WEB_VIEW(slot->webview), slot->is_muted ? TRUE : FALSE);
    gtk_image_set_from_icon_name(
        GTK_IMAGE(slot->audio_icon),
        slot->is_muted ? "audio-volume-muted-symbolic" : "audio-volume-high-symbolic",
        GTK_ICON_SIZE_MENU
    );
    if (!slot->is_muted && !webkit_web_view_is_playing_audio(WEBKIT_WEB_VIEW(slot->webview))) {
        gtk_widget_hide(slot->audio_btn);
    }
}

static gboolean on_tab_button_press(GtkWidget *w, GdkEventButton *ev, gpointer user_data) {
    (void)w;
    if (ev->type == GDK_BUTTON_PRESS && ev->button == 2) {
        uint64_t tab_id = (uint64_t)(uintptr_t)user_data;
        bb_push_event(BB_EV_CLOSE_TAB, tab_id, 0, NULL);
        return TRUE;
    }
    return FALSE;
}

static WebKitFindController *bb_active_find_ctrl(void) {
    BBTabSlot *slot = bb_find_tab(g_host.active_tab_id);
    if (!slot || !slot->webview) return NULL;
    return webkit_web_view_get_find_controller(WEBKIT_WEB_VIEW(slot->webview));
}

static void on_find_counted(WebKitFindController *fc, guint count, gpointer d) {
    (void)fc; (void)d;
    if (!g_host.find_count_lbl) return;
    char buf[48];
    if (count == G_MAXUINT) {
        snprintf(buf, sizeof(buf), "100+ matches");
    } else if (count == 0) {
        snprintf(buf, sizeof(buf), "No matches");
    } else {
        snprintf(buf, sizeof(buf), "%u match%s", count, count == 1 ? "" : "es");
    }
    gtk_label_set_text(GTK_LABEL(g_host.find_count_lbl), buf);
}

static void on_find_changed(GtkSearchEntry *entry, gpointer d) {
    (void)d;
    WebKitFindController *fc = bb_active_find_ctrl();
    if (!fc) return;
    const char *q = gtk_entry_get_text(GTK_ENTRY(entry));
    if (!q || !q[0]) {
        webkit_find_controller_search_finish(fc);
        if (g_host.find_count_lbl) gtk_label_set_text(GTK_LABEL(g_host.find_count_lbl), "");
        return;
    }
    guint32 opts = WEBKIT_FIND_OPTIONS_CASE_INSENSITIVE | WEBKIT_FIND_OPTIONS_WRAP_AROUND;
    webkit_find_controller_count_matches(fc, q, opts, 100);
    webkit_find_controller_search(fc, q, opts, 100);
}

static void on_find_next(GtkWidget *w, gpointer d) {
    (void)w; (void)d;
    WebKitFindController *fc = bb_active_find_ctrl();
    if (fc) webkit_find_controller_search_next(fc);
}

static void on_find_prev(GtkWidget *w, gpointer d) {
    (void)w; (void)d;
    WebKitFindController *fc = bb_active_find_ctrl();
    if (fc) webkit_find_controller_search_previous(fc);
}

static void bb_close_find_bar(void) {
    if (!g_host.find_bar) return;
    gtk_widget_hide(g_host.find_bar);
    WebKitFindController *fc = bb_active_find_ctrl();
    if (fc) webkit_find_controller_search_finish(fc);
}

static void on_find_close_btn(GtkButton *btn, gpointer d) {
    (void)btn; (void)d;
    bb_close_find_bar();
}

static void bb_open_find_bar(void) {
    if (!g_host.find_bar) return;
    gtk_widget_show_all(g_host.find_bar);
    gtk_widget_grab_focus(g_host.find_entry);
    gtk_editable_select_region(GTK_EDITABLE(g_host.find_entry), 0, -1);
}

static gboolean on_ac_match_selected(GtkEntryCompletion *comp, GtkTreeModel *model, GtkTreeIter *iter, gpointer d) {
    (void)comp; (void)d;
    gchar *url = NULL;
    gtk_tree_model_get(model, iter, 1, &url, -1);
    if (url && url[0]) {
        gtk_entry_set_text(GTK_ENTRY(g_host.omnibox), url);
        bb_push_event(BB_EV_OMNIBOX_SUBMIT, g_host.active_tab_id, 0, url);
        g_free(url);
        return TRUE;
    }
    g_free(url);
    return FALSE;
}

static gboolean on_ac_match_func(GtkEntryCompletion *comp, const gchar *key, GtkTreeIter *iter, gpointer d) {
    (void)d;
    if (!key || !key[0]) return FALSE;
    GtkTreeModel *model = gtk_entry_completion_get_model(comp);
    gchar *disp = NULL;
    gchar *url = NULL;
    gtk_tree_model_get(model, iter, 0, &disp, 1, &url, -1);
    gboolean ok = FALSE;
    gchar *k_low = g_utf8_strdown(key, -1);
    if (disp) {
        gchar *d_low = g_utf8_strdown(disp, -1);
        if (strstr(d_low, k_low)) ok = TRUE;
        g_free(d_low);
    }
    if (!ok && url) {
        gchar *u_low = g_utf8_strdown(url, -1);
        if (strstr(u_low, k_low)) ok = TRUE;
        g_free(u_low);
    }
    g_free(k_low);
    g_free(disp);
    g_free(url);
    return ok;
}

static void on_mouse_target_changed(
    WebKitWebView *wv,
    WebKitHitTestResult *hit,
    guint modifiers,
    gpointer user_data
) {
    (void)modifiers; (void)user_data;
    if (!webkit_hit_test_result_context_is_link(hit)) return;
    const char *uri = webkit_hit_test_result_get_link_uri(hit);
    if (!uri) return;
    const char *p = NULL;
    if (g_str_has_prefix(uri, "https://")) p = uri + 8;
    else if (g_str_has_prefix(uri, "http://")) p = uri + 7;
    if (!p || !p[0]) return;

    char host[128];
    size_t i = 0;
    while (p[i] && p[i] != '/' && p[i] != ':' && p[i] != '?' && i + 1 < sizeof(host)) {
        host[i] = p[i];
        i++;
    }
    host[i] = '\0';
    static char last_host[128] = {0};
    if (i >= 3 && strcmp(host, last_host) != 0) {
        snprintf(last_host, sizeof(last_host), "%s", host);
        WebKitWebContext *ctx = webkit_web_view_get_context(wv);
        if (ctx) webkit_web_context_prefetch_dns(ctx, host);
    }
}

static GtkWidget *bb_build_webview(BBTabSlot *slot) {
    WebKitWebContext *ctx = bb_get_container_context(slot->container, slot->is_private);
    WebKitUserContentManager *ucm = webkit_user_content_manager_new();
    bb_attach_shields_to_ucm(ucm);

    GtkWidget *wv = GTK_WIDGET(g_object_new(
        WEBKIT_TYPE_WEB_VIEW,
        "web-context", ctx,
        "user-content-manager", ucm,
        NULL
    ));
    g_object_unref(ucm);

    WebKitSettings *ws = webkit_web_view_get_settings(WEBKIT_WEB_VIEW(wv));
    webkit_settings_set_enable_javascript(ws, TRUE);
    webkit_settings_set_enable_webgl(ws, TRUE);
    webkit_settings_set_enable_mediasource(ws, TRUE);
    webkit_settings_set_enable_media_stream(ws, TRUE);
    webkit_settings_set_enable_smooth_scrolling(ws, TRUE);
    webkit_settings_set_enable_developer_extras(ws, TRUE);
    webkit_settings_set_enable_html5_database(ws, !slot->is_private);
    webkit_settings_set_enable_html5_local_storage(ws, !slot->is_private);
    webkit_settings_set_javascript_can_open_windows_automatically(ws, FALSE);
    webkit_settings_set_hardware_acceleration_policy(ws, WEBKIT_HARDWARE_ACCELERATION_POLICY_ALWAYS);
    /* Use authentic native Linux WebKitGTK User-Agent (avoids Cloudflare/CDN bot challenges & slow fallbacks) */

    g_signal_connect(wv, "decide-policy", G_CALLBACK(on_decide_policy), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "mouse-target-changed", G_CALLBACK(on_mouse_target_changed), NULL);
    g_signal_connect(wv, "load-changed", G_CALLBACK(on_load_changed), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "notify::uri", G_CALLBACK(on_uri_changed), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "notify::title", G_CALLBACK(on_title_changed), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "notify::favicon", G_CALLBACK(on_favicon_changed), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "notify::is-playing-audio", G_CALLBACK(on_audio_changed), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "notify::estimated-load-progress", G_CALLBACK(on_load_progress), (gpointer)(uintptr_t)slot->id);
    g_signal_connect(wv, "create", G_CALLBACK(on_create_webview), (gpointer)(uintptr_t)slot->id);
    WebKitFindController *fc = webkit_web_view_get_find_controller(WEBKIT_WEB_VIEW(wv));
    if (fc) {
        g_signal_connect(fc, "counted-matches", G_CALLBACK(on_find_counted), NULL);
    }

    gtk_widget_set_hexpand(wv, TRUE);
    gtk_widget_set_vexpand(wv, TRUE);
    gtk_widget_show(wv);
    return wv;
}

static void bb_ensure_webview_awake(BBTabSlot *slot) {
    if (!slot || slot->webview) return;
    GList *children = gtk_container_get_children(GTK_CONTAINER(slot->page_holder));
    for (GList *it = children; it != NULL; it = it->next) {
        gtk_widget_destroy(GTK_WIDGET(it->data));
    }
    g_list_free(children);

    slot->webview = bb_build_webview(slot);
    slot->is_slept = false;
    gtk_box_pack_start(GTK_BOX(slot->page_holder), slot->webview, TRUE, TRUE, 0);
    gtk_widget_show_all(slot->page_holder);
    gtk_style_context_remove_class(gtk_widget_get_style_context(slot->tab_box), "bb-tab-slept");
}

/* ---------- Chrome Callbacks ---------- */

static gboolean on_window_delete(GtkWidget *w, GdkEvent *e, gpointer d) {
    (void)w; (void)e; (void)d;
    g_host.running = false;
    bb_push_event(BB_EV_QUIT, 0, 0, NULL);
    return TRUE;
}

static void on_omnibox_activate(GtkEntry *entry, gpointer d) {
    (void)d;
    const char *txt = gtk_entry_get_text(entry);
    bb_push_event(BB_EV_OMNIBOX_SUBMIT, g_host.active_tab_id, 0, txt ? txt : "");
}

static void on_tab_clicked(GtkButton *btn, gpointer d) {
    (void)btn;
    uint64_t tab_id = (uint64_t)(uintptr_t)d;
    bb_push_event(BB_EV_SWITCH_TAB, tab_id, 0, NULL);
}

static void on_tab_close_clicked(GtkButton *btn, gpointer d) {
    (void)btn;
    uint64_t tab_id = (uint64_t)(uintptr_t)d;
    bb_push_event(BB_EV_CLOSE_TAB, tab_id, 0, NULL);
}

static void on_simple_btn(GtkButton *btn, gpointer d) {
    (void)btn;
    int32_t kind = (int32_t)(intptr_t)d;
    bb_push_event(kind, g_host.active_tab_id, 0, NULL);
}

static void on_bookmark_clicked(GtkButton *btn, gpointer d) {
    (void)btn;
    const char *url = (const char *)d;
    if (url && url[0]) {
        bb_push_event(BB_EV_OMNIBOX_SUBMIT, g_host.active_tab_id, 0, url);
    }
}

static gboolean on_window_key_press(GtkWidget *w, GdkEventKey *ev, gpointer d) {
    (void)w; (void)d;
    bool ctrl = (ev->state & GDK_CONTROL_MASK) != 0;
    bool shift = (ev->state & GDK_SHIFT_MASK) != 0;
    bool alt = (ev->state & GDK_MOD1_MASK) != 0;

    if (ctrl && !shift && (ev->keyval == GDK_KEY_l || ev->keyval == GDK_KEY_L)) {
        gtk_widget_grab_focus(g_host.omnibox);
        gtk_editable_select_region(GTK_EDITABLE(g_host.omnibox), 0, -1);
        return TRUE;
    }
    if (ctrl && !shift && (ev->keyval == GDK_KEY_t || ev->keyval == GDK_KEY_T)) {
        bb_push_event(BB_EV_NEW_TAB, 0, 0, NULL);
        return TRUE;
    }
    if (ctrl && shift && (ev->keyval == GDK_KEY_T || ev->keyval == GDK_KEY_t)) {
        bb_push_event(BB_EV_REOPEN_CLOSED, 0, 0, NULL);
        return TRUE;
    }
    if (ctrl && shift && (ev->keyval == GDK_KEY_N || ev->keyval == GDK_KEY_n)) {
        bb_push_event(BB_EV_NEW_TAB, 0, 4, NULL);
        return TRUE;
    }
    if (ctrl && !shift && (ev->keyval == GDK_KEY_w || ev->keyval == GDK_KEY_W)) {
        bb_push_event(BB_EV_CLOSE_TAB, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (ctrl && !shift && (ev->keyval == GDK_KEY_f || ev->keyval == GDK_KEY_F)) {
        bb_open_find_bar();
        return TRUE;
    }
    if (ev->keyval == GDK_KEY_Escape && g_host.find_bar && gtk_widget_get_visible(g_host.find_bar)) {
        bb_close_find_bar();
        return TRUE;
    }
    if (ctrl && (ev->keyval == GDK_KEY_Tab || ev->keyval == GDK_KEY_ISO_Left_Tab)) {
        if (g_host.tab_count > 1) {
            int cur = 0;
            for (int i = 0; i < g_host.tab_count; i++) {
                if (g_host.tabs[i].id == g_host.active_tab_id) { cur = i; break; }
            }
            int next = shift ? ((cur + g_host.tab_count - 1) % g_host.tab_count) : ((cur + 1) % g_host.tab_count);
            bb_push_event(BB_EV_SWITCH_TAB, g_host.tabs[next].id, 0, NULL);
        }
        return TRUE;
    }
    if (ctrl && !shift && ev->keyval >= GDK_KEY_1 && ev->keyval <= GDK_KEY_9) {
        int idx = (int)(ev->keyval - GDK_KEY_1);
        if (idx >= 0 && idx < g_host.tab_count) {
            bb_push_event(BB_EV_SWITCH_TAB, g_host.tabs[idx].id, 0, NULL);
            return TRUE;
        }
    }
    if (ctrl && !shift && (ev->keyval == GDK_KEY_r || ev->keyval == GDK_KEY_R)) {
        bb_push_event(BB_EV_RELOAD, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (ctrl && !shift && (ev->keyval == GDK_KEY_d || ev->keyval == GDK_KEY_D)) {
        bb_push_event(BB_EV_TOGGLE_BOOKMARK, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (ctrl && shift && (ev->keyval == GDK_KEY_I || ev->keyval == GDK_KEY_i)) {
        bb_push_event(BB_EV_TOGGLE_DEVTOOLS, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (ctrl && shift && (ev->keyval == GDK_KEY_A || ev->keyval == GDK_KEY_a)) {
        bb_push_event(BB_EV_TOGGLE_AGENT, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (ctrl && (ev->keyval == GDK_KEY_plus || ev->keyval == GDK_KEY_equal)) {
        bb_push_event(BB_EV_ZOOM_DELTA, g_host.active_tab_id, 1, NULL);
        return TRUE;
    }
    if (ctrl && ev->keyval == GDK_KEY_minus) {
        bb_push_event(BB_EV_ZOOM_DELTA, g_host.active_tab_id, -1, NULL);
        return TRUE;
    }
    if (ctrl && ev->keyval == GDK_KEY_0) {
        bb_push_event(BB_EV_ZOOM_DELTA, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (ctrl && !shift && (ev->keyval == GDK_KEY_q || ev->keyval == GDK_KEY_Q)) {
        g_host.running = false;
        bb_push_event(BB_EV_QUIT, 0, 0, NULL);
        return TRUE;
    }
    if (alt && ev->keyval == GDK_KEY_Left) {
        bb_push_event(BB_EV_BACK, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (alt && ev->keyval == GDK_KEY_Right) {
        bb_push_event(BB_EV_FORWARD, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    if (alt && ev->keyval == GDK_KEY_Home) {
        bb_push_event(BB_EV_HOME, g_host.active_tab_id, 0, NULL);
        return TRUE;
    }
    return FALSE;
}

/* ---------- Shields Native WebKit Content Filter Compilation ---------- */

static void on_filter_saved(GObject *source, GAsyncResult *res, gpointer user_data) {
    (void)user_data;
    GError *err = NULL;
    WebKitUserContentFilter *filter = webkit_user_content_filter_store_save_finish(
        WEBKIT_USER_CONTENT_FILTER_STORE(source), res, &err
    );
    if (err) {
        g_error_free(err);
        return;
    }
    if (g_host.active_filter) {
        webkit_user_content_filter_unref(g_host.active_filter);
    }
    g_host.active_filter = filter;

    /* Attach compiled filter + YouTube ad-skipper to all live WebKitWebViews */
    for (int i = 0; i < g_host.tab_count; i++) {
        if (!g_host.tabs[i].webview) continue;
        WebKitUserContentManager *ucm = webkit_web_view_get_user_content_manager(
            WEBKIT_WEB_VIEW(g_host.tabs[i].webview)
        );
        bb_attach_shields_to_ucm(ucm);
    }
}

static GtkWidget *bb_make_menu_btn(const char *label, GCallback cb, gpointer data) {
    GtkWidget *b = gtk_button_new_with_label(label);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    GtkWidget *child = gtk_bin_get_child(GTK_BIN(b));
    if (child && GTK_IS_LABEL(child)) {
        gtk_label_set_xalign(GTK_LABEL(child), 0.0f);
    }
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "bb-menu-item");
    g_signal_connect(b, "clicked", cb, data);
    return b;
}

static void on_menu_event_btn(GtkButton *btn, gpointer d) {
    (void)btn;
    if (g_host.menu_popover) gtk_popover_popdown(GTK_POPOVER(g_host.menu_popover));
    int32_t kind = (int32_t)(intptr_t)d;
    bb_push_event(kind, g_host.active_tab_id, 0, NULL);
}

static void on_menu_private_btn(GtkButton *btn, gpointer d) {
    (void)btn; (void)d;
    if (g_host.menu_popover) gtk_popover_popdown(GTK_POPOVER(g_host.menu_popover));
    bb_push_event(BB_EV_NEW_TAB, 0, 4, NULL);
}

static void on_menu_route_btn(GtkButton *btn, gpointer d) {
    (void)btn;
    if (g_host.menu_popover) gtk_popover_popdown(GTK_POPOVER(g_host.menu_popover));
    const char *url = (const char *)d;
    if (url) bb_push_event(BB_EV_OMNIBOX_SUBMIT, g_host.active_tab_id, 0, url);
}

static GtkWidget *bb_icon_button(const char *icon_name, const char *tooltip) {
    GtkWidget *b = gtk_button_new_from_icon_name(icon_name, GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(b), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(b), "bb-icon-btn");
    if (tooltip) gtk_widget_set_tooltip_text(b, tooltip);
    return b;
}

/* ---------- Public C API (called from Blood extern service WebKitHost) ---------- */

static void bb_get_ipc_sock_path(char *out, size_t cap) {
    const char *home = getenv("HOME");
    if (home && home[0]) {
        char cache_dir[220];
        snprintf(cache_dir, sizeof(cache_dir), "%s/.cache", home);
        g_mkdir_with_parents(cache_dir, 0700);
        snprintf(out, cap, "%s/.cache/blueblood.sock", home);
    } else {
        snprintf(out, cap, "/tmp/blueblood-%u.sock", (unsigned)getuid());
    }
}

static gboolean on_ipc_readable(GIOChannel *src, GIOCondition cond, gpointer data) {
    (void)src; (void)cond; (void)data;
    if (g_host.ipc_fd < 0) return G_SOURCE_REMOVE;
    int client = accept(g_host.ipc_fd, NULL, NULL);
    if (client >= 0) {
        char buf[2048];
        ssize_t n = read(client, buf, sizeof(buf) - 1);
        close(client);
        if (n > 0) {
            buf[n] = '\0';
            while (n > 0 && (buf[n - 1] == '\n' || buf[n - 1] == '\r')) {
                buf[--n] = '\0';
            }
            if (buf[0]) {
                bb_push_event(BB_EV_OPEN_NEW_TAB, g_host.active_tab_id, 0, buf);
                if (g_host.window) gtk_window_present(GTK_WINDOW(g_host.window));
            }
        }
    }
    return G_SOURCE_CONTINUE;
}

static void bb_start_ipc_listener(void) {
    g_host.ipc_fd = -1;
    bb_get_ipc_sock_path(g_host.ipc_path, sizeof(g_host.ipc_path));
    unlink(g_host.ipc_path);
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return;
    int flags = fcntl(fd, F_GETFL, 0);
    if (flags >= 0) fcntl(fd, F_SETFL, flags | O_NONBLOCK);
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", g_host.ipc_path);
    if (bind(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0 || listen(fd, 8) != 0) {
        close(fd);
        return;
    }
    g_host.ipc_fd = fd;
    GIOChannel *ch = g_io_channel_unix_new(fd);
    g_host.ipc_watch_id = g_io_add_watch(ch, G_IO_IN, on_ipc_readable, NULL);
    g_io_channel_unref(ch);
}

int32_t bb_wk_ipc_send_open(const uint8_t *url_ptr, size_t url_len) {
    if (!url_ptr || url_len == 0) return -1;
    char path[256];
    bb_get_ipc_sock_path(path, sizeof(path));
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "%s", path);
    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        close(fd);
        return -1;
    }
    ssize_t w1 = write(fd, url_ptr, url_len);
    ssize_t w2 = write(fd, "\n", 1);
    close(fd);
    return (w1 > 0 && w2 > 0) ? 0 : -1;
}

static gboolean on_idle_heartbeat(gpointer d) {
    (void)d;
    return G_SOURCE_CONTINUE;
}

int32_t bb_wk_init(
    const uint8_t *title_ptr, size_t title_len,
    int32_t width, int32_t height,
    bool dark_mode,
    bool minimal_mode,
    int32_t ram_budget_pct,
    const uint8_t *profile_ptr, size_t profile_len
) {
    memset(&g_host, 0, sizeof(g_host));
    g_set_prgname("blueblood");
    g_set_application_name("BlueBlood Browser");
    if (!gtk_init_check(NULL, NULL)) {
        return -1;
    }

    char *title = bb_dup_slice(title_ptr, title_len);
    g_host.profile_dir = bb_dup_slice(profile_ptr, profile_len);
    g_host.dark_mode = dark_mode;
    g_host.minimal_mode = minimal_mode;
    g_host.ram_budget_pct = (ram_budget_pct >= 5 && ram_budget_pct <= 50) ? ram_budget_pct : (minimal_mode ? 5 : 35);
    g_host.total_ram_mb = bb_detect_total_ram_mb();
    g_host.shields_enabled = true;
    /* Single 2s idle heartbeat for Blood Auto-Sleep checks; input wakes epoll in 0ms */
    g_host.heartbeat_id = g_timeout_add_seconds(2, on_idle_heartbeat, NULL);

    g_host.css_provider = gtk_css_provider_new();
    gtk_style_context_add_provider_for_screen(
        gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(g_host.css_provider),
        GTK_STYLE_PROVIDER_PRIORITY_APPLICATION
    );
    bb_apply_theme_css(dark_mode);

    /* Content filter store for compiled Shields ad-blocker rules */
    char filter_dir[512];
    const char *base = (g_host.profile_dir && g_host.profile_dir[0]) ? g_host.profile_dir : "/tmp/blueblood_wk";
    snprintf(filter_dir, sizeof(filter_dir), "%s/webkit/shields_filters", base);
    g_mkdir_with_parents(filter_dir, 0700);
    g_host.filter_store = webkit_user_content_filter_store_new(filter_dir);

    g_host.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.window), "bb-window");
    gtk_window_set_title(GTK_WINDOW(g_host.window), (title && title[0]) ? title : "BlueBlood Browser v0.03");
    gtk_window_set_default_size(GTK_WINDOW(g_host.window), width > 400 ? width : 1280, height > 300 ? height : 820);
    GdkPixbuf *win_icon = bb_make_logo_pixbuf(48);
    if (win_icon) {
        gtk_window_set_icon(GTK_WINDOW(g_host.window), win_icon);
        g_object_unref(win_icon);
    }
    free(title);

    g_signal_connect(g_host.window, "delete-event", G_CALLBACK(on_window_delete), NULL);
    g_signal_connect(g_host.window, "key-press-event", G_CALLBACK(on_window_key_press), NULL);

    g_host.root_vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(g_host.window), g_host.root_vbox);

    /* 1. Merged CSD HeaderBar — pack logo + tabs + '+' cleanly at start; empty right space = native Wayland drag bar */
    g_host.header_bar = gtk_header_bar_new();
    gtk_header_bar_set_title(GTK_HEADER_BAR(g_host.header_bar), "");
    gtk_header_bar_set_show_close_button(GTK_HEADER_BAR(g_host.header_bar), TRUE);
    gtk_header_bar_set_decoration_layout(GTK_HEADER_BAR(g_host.header_bar), ":minimize,maximize,close");
    gtk_header_bar_set_has_subtitle(GTK_HEADER_BAR(g_host.header_bar), FALSE);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.header_bar), "bb-headerbar");

    GdkPixbuf *logo_pb = bb_make_logo_pixbuf(22);
    if (logo_pb) {
        GtkWidget *logo_img = gtk_image_new_from_pixbuf(logo_pb);
        g_object_unref(logo_pb);
        gtk_style_context_add_class(gtk_widget_get_style_context(logo_img), "bb-brand-badge");
        gtk_widget_set_tooltip_text(logo_img, "BlueBlood Browser v0.05");
        gtk_header_bar_pack_start(GTK_HEADER_BAR(g_host.header_bar), logo_img);
    }

    g_host.tab_strip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.tab_strip), "bb-tabstrip");
    g_host.tab_list_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_box_pack_start(GTK_BOX(g_host.tab_strip), g_host.tab_list_box, FALSE, FALSE, 0);

    g_host.new_tab_btn = gtk_button_new_from_icon_name("tab-new-symbolic", GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(g_host.new_tab_btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.new_tab_btn), "bb-newtab-btn");
    gtk_widget_set_tooltip_text(g_host.new_tab_btn, "New Tab (Ctrl+T)");
    g_signal_connect(g_host.new_tab_btn, "clicked", G_CALLBACK(on_simple_btn), (gpointer)(intptr_t)BB_EV_NEW_TAB);
    gtk_box_pack_start(GTK_BOX(g_host.tab_strip), g_host.new_tab_btn, FALSE, FALSE, 0);

    gtk_header_bar_pack_start(GTK_HEADER_BAR(g_host.header_bar), g_host.tab_strip);
    gtk_window_set_titlebar(GTK_WINDOW(g_host.window), g_host.header_bar);

    /* 2. Minimal Navigation Bar + Unified Capsule Omnibox + Shields Icon + Menu Popover */
    g_host.nav_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.nav_bar), "bb-navbar");

    g_host.back_btn = bb_icon_button("go-previous-symbolic", "Back (Alt+Left)");
    g_host.fwd_btn = bb_icon_button("go-next-symbolic", "Forward (Alt+Right)");
    g_host.reload_btn = bb_icon_button("view-refresh-symbolic", "Reload (Ctrl+R)");
    g_host.home_btn = bb_icon_button("go-home-symbolic", "Home (Alt+Home)");

    GtkWidget *nav_btns[4] = { g_host.back_btn, g_host.fwd_btn, g_host.reload_btn, g_host.home_btn };
    int32_t nav_evs[4] = { BB_EV_BACK, BB_EV_FORWARD, BB_EV_RELOAD, BB_EV_HOME };
    for (int i = 0; i < 4; i++) {
        g_signal_connect(nav_btns[i], "clicked", G_CALLBACK(on_simple_btn), (gpointer)(intptr_t)nav_evs[i]);
        gtk_box_pack_start(GTK_BOX(g_host.nav_bar), nav_btns[i], FALSE, FALSE, 0);
    }

    GtkWidget *omni_wrap = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_style_context_add_class(gtk_widget_get_style_context(omni_wrap), "bb-omnibox-wrap");
    gtk_widget_set_hexpand(omni_wrap, TRUE);

    g_host.lock_icon = gtk_image_new_from_icon_name("system-search-symbolic", GTK_ICON_SIZE_MENU);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.lock_icon), "bb-lock-internal");
    gtk_box_pack_start(GTK_BOX(omni_wrap), g_host.lock_icon, FALSE, FALSE, 0);

    g_host.omnibox = gtk_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.omnibox), "bb-omnibox");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_host.omnibox), "Search Google or type a URL");
    g_signal_connect(g_host.omnibox, "activate", G_CALLBACK(on_omnibox_activate), NULL);

    /* Native Omnibox Autocomplete Dropdown (populated from Blood SQLite History & Bookmarks) */
    g_host.ac_store = gtk_list_store_new(2, G_TYPE_STRING, G_TYPE_STRING);
    g_host.ac_comp = gtk_entry_completion_new();
    gtk_entry_completion_set_model(g_host.ac_comp, GTK_TREE_MODEL(g_host.ac_store));
    gtk_entry_completion_set_text_column(g_host.ac_comp, 0);
    gtk_entry_completion_set_minimum_key_length(g_host.ac_comp, 1);
    gtk_entry_completion_set_match_func(g_host.ac_comp, on_ac_match_func, NULL, NULL);
    g_signal_connect(g_host.ac_comp, "match-selected", G_CALLBACK(on_ac_match_selected), NULL);
    gtk_entry_set_completion(GTK_ENTRY(g_host.omnibox), g_host.ac_comp);

    gtk_box_pack_start(GTK_BOX(omni_wrap), g_host.omnibox, TRUE, TRUE, 0);

    g_host.star_btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(g_host.star_btn), GTK_RELIEF_NONE);
    g_host.star_icon = gtk_image_new_from_icon_name("non-starred-symbolic", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(g_host.star_btn), g_host.star_icon);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.star_btn), "bb-star-btn");
    gtk_widget_set_tooltip_text(g_host.star_btn, "Bookmark Page (Ctrl+D)");
    g_signal_connect(g_host.star_btn, "clicked", G_CALLBACK(on_simple_btn), (gpointer)(intptr_t)BB_EV_TOGGLE_BOOKMARK);
    gtk_box_pack_end(GTK_BOX(omni_wrap), g_host.star_btn, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(g_host.nav_bar), omni_wrap, TRUE, TRUE, 6);

    /* Right side: Min/Max pill toggle + Agent Mode icon + Shields icon + clean ☰ Menu popover */
    g_host.perf_pill_btn = gtk_button_new_with_label(minimal_mode ? "Min" : "Max");
    gtk_button_set_relief(GTK_BUTTON(g_host.perf_pill_btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(
        gtk_widget_get_style_context(g_host.perf_pill_btn),
        minimal_mode ? "bb-perf-min" : "bb-perf-max"
    );
    g_signal_connect(g_host.perf_pill_btn, "clicked", G_CALLBACK(on_simple_btn), (gpointer)(intptr_t)BB_EV_TOGGLE_PERF);
    gtk_box_pack_start(GTK_BOX(g_host.nav_bar), g_host.perf_pill_btn, FALSE, FALSE, 2);

    g_host.agent_btn = bb_icon_button("utilities-terminal-symbolic", "Agent Mode (Ctrl+Shift+A) — Clean Markdown, Links & YouTube Transcript");
    g_signal_connect(g_host.agent_btn, "clicked", G_CALLBACK(on_simple_btn), (gpointer)(intptr_t)BB_EV_TOGGLE_AGENT);
    gtk_box_pack_start(GTK_BOX(g_host.nav_bar), g_host.agent_btn, FALSE, FALSE, 0);

    /* Downloads Popover Button */
    g_host.dl_btn = gtk_menu_button_new();
    gtk_button_set_relief(GTK_BUTTON(g_host.dl_btn), GTK_RELIEF_NONE);
    gtk_container_add(GTK_CONTAINER(g_host.dl_btn), gtk_image_new_from_icon_name("folder-download-symbolic", GTK_ICON_SIZE_MENU));
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.dl_btn), "bb-icon-btn");
    gtk_widget_set_tooltip_text(g_host.dl_btn, "Downloads (~/Downloads)");
    g_host.dl_popover = gtk_popover_new(g_host.dl_btn);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.dl_popover), "bb-popover");
    g_host.dl_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_set_size_request(g_host.dl_list_box, 260, -1);
    g_host.dl_empty_lbl = gtk_label_new("No downloads yet (saves to ~/Downloads)");
    gtk_box_pack_start(GTK_BOX(g_host.dl_list_box), g_host.dl_empty_lbl, FALSE, FALSE, 6);
    gtk_widget_show_all(g_host.dl_list_box);
    gtk_container_add(GTK_CONTAINER(g_host.dl_popover), g_host.dl_list_box);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(g_host.dl_btn), g_host.dl_popover);
    gtk_box_pack_start(GTK_BOX(g_host.nav_bar), g_host.dl_btn, FALSE, FALSE, 0);

    g_host.shields_btn = bb_icon_button("security-high-symbolic", "BlueBlood Shields: ON (Ad & Tracker Blocker)");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.shields_btn), "bb-shields-on");
    g_signal_connect(g_host.shields_btn, "clicked", G_CALLBACK(on_simple_btn), (gpointer)(intptr_t)BB_EV_TOGGLE_SHIELDS);
    gtk_box_pack_start(GTK_BOX(g_host.nav_bar), g_host.shields_btn, FALSE, FALSE, 0);

    g_host.menu_btn = gtk_menu_button_new();
    gtk_button_set_relief(GTK_BUTTON(g_host.menu_btn), GTK_RELIEF_NONE);
    gtk_container_add(
        GTK_CONTAINER(g_host.menu_btn),
        gtk_image_new_from_icon_name("open-menu-symbolic", GTK_ICON_SIZE_MENU)
    );
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.menu_btn), "bb-icon-btn");
    gtk_widget_set_tooltip_text(g_host.menu_btn, "Menu");

    g_host.menu_popover = gtk_popover_new(g_host.menu_btn);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.menu_popover), "bb-popover");
    GtkWidget *m_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_size_request(m_box, 230, -1);

    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("New Tab (Ctrl+T)", G_CALLBACK(on_menu_event_btn), (gpointer)(intptr_t)BB_EV_NEW_TAB), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("New Private Tab (Ctrl+Shift+N)", G_CALLBACK(on_menu_private_btn), NULL), FALSE, FALSE, 0);

    GtkWidget *sep1 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_style_context_add_class(gtk_widget_get_style_context(sep1), "bb-menu-sep");
    gtk_box_pack_start(GTK_BOX(m_box), sep1, FALSE, FALSE, 2);

    g_host.mode_btn = bb_make_menu_btn(
        minimal_mode ? "Mode: Min (Low-RAM)" : "Mode: Max (Fastest)",
        G_CALLBACK(on_menu_event_btn),
        (gpointer)(intptr_t)BB_EV_TOGGLE_PERF
    );
    g_host.ram_btn = bb_make_menu_btn(
        "RAM Budget: 5%",
        G_CALLBACK(on_menu_event_btn),
        (gpointer)(intptr_t)BB_EV_CYCLE_RAM
    );
    g_host.search_btn = bb_make_menu_btn("Search: Google", G_CALLBACK(on_menu_event_btn), (gpointer)(intptr_t)BB_EV_CYCLE_SEARCH);
    g_host.theme_btn = bb_make_menu_btn(
        dark_mode ? "Palette: Switch to Light" : "Palette: Switch to Dark",
        G_CALLBACK(on_menu_event_btn),
        (gpointer)(intptr_t)BB_EV_TOGGLE_THEME
    );
    gtk_box_pack_start(GTK_BOX(m_box), g_host.mode_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), g_host.ram_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), g_host.search_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), g_host.theme_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("Sleep Background Tabs", G_CALLBACK(on_menu_event_btn), (gpointer)(intptr_t)BB_EV_SLEEP_BG), FALSE, FALSE, 0);

    GtkWidget *sep2 = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
    gtk_style_context_add_class(gtk_widget_get_style_context(sep2), "bb-menu-sep");
    gtk_box_pack_start(GTK_BOX(m_box), sep2, FALSE, FALSE, 2);

    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("History", G_CALLBACK(on_menu_route_btn), (gpointer)"blood://history"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("Bookmarks", G_CALLBACK(on_menu_route_btn), (gpointer)"blood://bookmarks"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("RAM Profiler", G_CALLBACK(on_menu_route_btn), (gpointer)"blood://memory"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("Settings", G_CALLBACK(on_menu_route_btn), (gpointer)"blood://settings"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(m_box), bb_make_menu_btn("Keyboard Shortcuts", G_CALLBACK(on_menu_route_btn), (gpointer)"blood://shortcuts"), FALSE, FALSE, 0);

    gtk_widget_show_all(m_box);
    gtk_container_add(GTK_CONTAINER(g_host.menu_popover), m_box);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(g_host.menu_btn), g_host.menu_popover);
    gtk_box_pack_start(GTK_BOX(g_host.nav_bar), g_host.menu_btn, FALSE, FALSE, 0);

    gtk_box_pack_start(GTK_BOX(g_host.root_vbox), g_host.nav_bar, FALSE, FALSE, 0);

    /* 3. Whisper-Quiet Flat Bookmarks Bar */
    g_host.bm_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.bm_bar), "bb-bmbar");
    gtk_box_pack_start(GTK_BOX(g_host.root_vbox), g_host.bm_bar, FALSE, FALSE, 0);

    /* 3b. Native Ctrl+F Find-in-Page Bar (hidden until Ctrl+F) */
    g_host.find_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.find_bar), "bb-findbar");
    g_host.find_entry = gtk_search_entry_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.find_entry), "bb-find-entry");
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_host.find_entry), "Find in page...");
    g_signal_connect(g_host.find_entry, "search-changed", G_CALLBACK(on_find_changed), NULL);
    g_signal_connect(g_host.find_entry, "activate", G_CALLBACK(on_find_next), NULL);
    g_host.find_count_lbl = gtk_label_new("");
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.find_count_lbl), "bb-find-count");
    GtkWidget *f_prev = bb_icon_button("go-up-symbolic", "Previous match");
    GtkWidget *f_next = bb_icon_button("go-down-symbolic", "Next match");
    GtkWidget *f_close = bb_icon_button("window-close-symbolic", "Close (Esc)");
    g_signal_connect(f_prev, "clicked", G_CALLBACK(on_find_prev), NULL);
    g_signal_connect(f_next, "clicked", G_CALLBACK(on_find_next), NULL);
    g_signal_connect(f_close, "clicked", G_CALLBACK(on_find_close_btn), NULL);
    gtk_box_pack_start(GTK_BOX(g_host.find_bar), g_host.find_entry, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_host.find_bar), g_host.find_count_lbl, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_host.find_bar), f_prev, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_host.find_bar), f_next, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(g_host.find_bar), f_close, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_host.root_vbox), g_host.find_bar, FALSE, FALSE, 0);

    /* 4. Thin Warm Sapphire Loading Bar */
    g_host.progress_bar = gtk_progress_bar_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(g_host.progress_bar), "bb-progress");
    gtk_box_pack_start(GTK_BOX(g_host.root_vbox), g_host.progress_bar, FALSE, FALSE, 0);

    /* 5. Full-Bleed Multi-Tab WebKitWebView Viewport (no clunky status bar) */
    g_host.web_stack = gtk_stack_new();
    gtk_stack_set_transition_type(GTK_STACK(g_host.web_stack), GTK_STACK_TRANSITION_TYPE_NONE);
    gtk_widget_set_hexpand(g_host.web_stack, TRUE);
    gtk_widget_set_vexpand(g_host.web_stack, TRUE);
    gtk_box_pack_start(GTK_BOX(g_host.root_vbox), g_host.web_stack, TRUE, TRUE, 0);

    gtk_widget_show_all(g_host.window);
    gtk_widget_hide(g_host.progress_bar);
    gtk_widget_hide(g_host.find_bar);

    bb_apply_perf_profile(g_host.minimal_mode, g_host.ram_budget_pct);
    bb_start_ipc_listener();
    g_host.initialized = true;
    g_host.running = true;
    return 0;
}

int32_t bb_wk_create_tab(uint64_t tab_id, int32_t container, bool is_private) {
    if (!g_host.initialized || g_host.tab_count >= BB_MAX_TABS) return -1;
    if (bb_find_tab(tab_id)) return 0;

    BBTabSlot *slot = &g_host.tabs[g_host.tab_count++];
    memset(slot, 0, sizeof(*slot));
    slot->id = tab_id;
    slot->container = container;
    slot->is_private = is_private;
    slot->is_slept = false;

    /* Tab pill widget in top strip */
    slot->tab_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->tab_box), "bb-tab");

    slot->tab_btn = gtk_button_new();
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->tab_btn), "bb-tab-btn");
    GtkWidget *btn_inner = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    slot->tab_dot = gtk_label_new("●");
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->tab_dot), "bb-dot");
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->tab_dot), bb_container_class(container));
    slot->tab_favicon = gtk_image_new();
    slot->tab_label = gtk_label_new("New Tab");
    gtk_label_set_max_width_chars(GTK_LABEL(slot->tab_label), 22);
    gtk_label_set_ellipsize(GTK_LABEL(slot->tab_label), PANGO_ELLIPSIZE_END);
    gtk_box_pack_start(GTK_BOX(btn_inner), slot->tab_dot, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btn_inner), slot->tab_favicon, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(btn_inner), slot->tab_label, TRUE, TRUE, 0);
    gtk_container_add(GTK_CONTAINER(slot->tab_btn), btn_inner);
    g_signal_connect(slot->tab_btn, "clicked", G_CALLBACK(on_tab_clicked), (gpointer)(uintptr_t)tab_id);
    g_signal_connect(slot->tab_btn, "button-press-event", G_CALLBACK(on_tab_button_press), (gpointer)(uintptr_t)tab_id);

    slot->audio_btn = gtk_button_new();
    gtk_button_set_relief(GTK_BUTTON(slot->audio_btn), GTK_RELIEF_NONE);
    slot->audio_icon = gtk_image_new_from_icon_name("audio-volume-high-symbolic", GTK_ICON_SIZE_MENU);
    gtk_container_add(GTK_CONTAINER(slot->audio_btn), slot->audio_icon);
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->audio_btn), "bb-audio-btn");
    gtk_widget_set_tooltip_text(slot->audio_btn, "Mute / Unmute Tab");
    g_signal_connect(slot->audio_btn, "clicked", G_CALLBACK(on_audio_mute_clicked), (gpointer)(uintptr_t)tab_id);

    slot->close_btn = gtk_button_new_from_icon_name("window-close-symbolic", GTK_ICON_SIZE_MENU);
    gtk_button_set_relief(GTK_BUTTON(slot->close_btn), GTK_RELIEF_NONE);
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->close_btn), "bb-tab-close");
    g_signal_connect(slot->close_btn, "clicked", G_CALLBACK(on_tab_close_clicked), (gpointer)(uintptr_t)tab_id);

    gtk_box_pack_start(GTK_BOX(slot->tab_box), slot->tab_btn, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(slot->tab_box), slot->audio_btn, FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(slot->tab_box), slot->close_btn, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(g_host.tab_list_box), slot->tab_box, FALSE, FALSE, 0);
    gtk_widget_show_all(slot->tab_box);
    gtk_widget_hide(slot->tab_favicon);
    gtk_widget_hide(slot->audio_btn);

    /* WebKitWebView page container inside GtkStack */
    slot->page_holder = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    slot->webview = bb_build_webview(slot);
    gtk_box_pack_start(GTK_BOX(slot->page_holder), slot->webview, TRUE, TRUE, 0);
    gtk_widget_show_all(slot->page_holder);

    char stack_name[32];
    snprintf(stack_name, sizeof(stack_name), "tab-%llu", (unsigned long long)tab_id);
    gtk_stack_add_named(GTK_STACK(g_host.web_stack), slot->page_holder, stack_name);
    return 0;
}

int32_t bb_wk_select_tab(uint64_t tab_id) {
    BBTabSlot *target = bb_find_tab(tab_id);
    if (!target) return -1;
    g_host.active_tab_id = tab_id;

    for (int i = 0; i < g_host.tab_count; i++) {
        GtkStyleContext *sc = gtk_widget_get_style_context(g_host.tabs[i].tab_box);
        if (g_host.tabs[i].id == tab_id) {
            gtk_style_context_add_class(sc, "bb-tab-active");
        } else {
            gtk_style_context_remove_class(sc, "bb-tab-active");
        }
    }

    if (target->is_slept || !target->webview) {
        bb_ensure_webview_awake(target);
    }

    char stack_name[32];
    snprintf(stack_name, sizeof(stack_name), "tab-%llu", (unsigned long long)tab_id);
    gtk_stack_set_visible_child_name(GTK_STACK(g_host.web_stack), stack_name);
    return 0;
}

int32_t bb_wk_close_tab(uint64_t tab_id) {
    int idx = -1;
    for (int i = 0; i < g_host.tab_count; i++) {
        if (g_host.tabs[i].id == tab_id) { idx = i; break; }
    }
    if (idx < 0) return -1;

    BBTabSlot *slot = &g_host.tabs[idx];
    if (slot->webview) {
        webkit_web_view_stop_loading(WEBKIT_WEB_VIEW(slot->webview));
    }
    if (slot->page_holder) gtk_widget_destroy(slot->page_holder);
    if (slot->tab_box) gtk_widget_destroy(slot->tab_box);
    free(slot->last_url);

    for (int i = idx; i + 1 < g_host.tab_count; i++) {
        g_host.tabs[i] = g_host.tabs[i + 1];
    }
    g_host.tab_count--;
    return 0;
}

int32_t bb_wk_sleep_tab(uint64_t tab_id) {
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot || slot->is_slept) return 0;
    if (slot->webview) {
        webkit_web_view_stop_loading(WEBKIT_WEB_VIEW(slot->webview));
        webkit_web_view_terminate_web_process(WEBKIT_WEB_VIEW(slot->webview));
        gtk_widget_destroy(slot->webview);
        slot->webview = NULL;
    }
    slot->is_slept = true;
    gtk_style_context_add_class(gtk_widget_get_style_context(slot->tab_box), "bb-tab-slept");
    GtkWidget *lbl = gtk_label_new("Tab asleep to save RAM — click to wake instantly.");
    gtk_style_context_add_class(gtk_widget_get_style_context(lbl), "bb-sleep-view");
    gtk_box_pack_start(GTK_BOX(slot->page_holder), lbl, TRUE, TRUE, 0);
    gtk_widget_show(lbl);
    return 0;
}

int32_t bb_wk_load_url(uint64_t tab_id, const uint8_t *url_ptr, size_t url_len) {
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot) return -1;
    bb_ensure_webview_awake(slot);
    char *url = bb_dup_slice(url_ptr, url_len);
    if (!url) return -1;
    free(slot->last_url);
    slot->last_url = strdup(url);
    webkit_web_view_load_uri(WEBKIT_WEB_VIEW(slot->webview), url);
    free(url);
    return 0;
}

int32_t bb_wk_load_html(
    uint64_t tab_id,
    const uint8_t *html_ptr, size_t html_len,
    const uint8_t *base_ptr, size_t base_len
) {
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot) return -1;
    bb_ensure_webview_awake(slot);
    char *html = bb_dup_slice(html_ptr, html_len);
    (void)base_ptr;
    (void)base_len;
    if (!html) return -1;
    /* Use https://blueblood.home/ as base URI so WebKit never cancels its own load via blood:// decide-policy */
    webkit_web_view_load_html(WEBKIT_WEB_VIEW(slot->webview), html, "https://blueblood.home/");
    free(html);
    return 0;
}

int32_t bb_wk_set_tab_meta(
    uint64_t tab_id,
    const uint8_t *title_ptr, size_t title_len,
    bool is_slept
) {
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot) return -1;
    char *title = bb_dup_slice(title_ptr, title_len);
    if (title) {
        char buf[128];
        if (is_slept) {
            snprintf(buf, sizeof(buf), "[Zzz] %s", title[0] ? title : "Tab");
        } else {
            snprintf(buf, sizeof(buf), "%s", title[0] ? title : "New Tab");
        }
        gtk_label_set_text(GTK_LABEL(slot->tab_label), buf);
        free(title);
    }
    return 0;
}

int32_t bb_wk_set_omnibox(
    const uint8_t *url_ptr, size_t url_len,
    const uint8_t *ph_ptr, size_t ph_len,
    int32_t security_mode, /* 0=internal, 1=https, 2=http */
    bool is_bookmarked
) {
    if (!g_host.initialized) return -1;
    char *url = bb_dup_slice(url_ptr, url_len);
    char *ph = bb_dup_slice(ph_ptr, ph_len);

    g_host.updating_omnibox = true;
    if (url && (url_len == 0 || !gtk_widget_has_focus(g_host.omnibox))) {
        gtk_entry_set_text(GTK_ENTRY(g_host.omnibox), url);
    }
    if (ph) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(g_host.omnibox), ph);
    }
    g_host.updating_omnibox = false;

    GtkStyleContext *lsc = gtk_widget_get_style_context(g_host.lock_icon);
    gtk_style_context_remove_class(lsc, "bb-lock-secure");
    gtk_style_context_remove_class(lsc, "bb-lock-internal");
    gtk_style_context_remove_class(lsc, "bb-lock-plain");
    if (security_mode == 1) {
        gtk_image_set_from_icon_name(GTK_IMAGE(g_host.lock_icon), "channel-secure-symbolic", GTK_ICON_SIZE_MENU);
        gtk_style_context_add_class(lsc, "bb-lock-secure");
    } else if (security_mode == 2) {
        gtk_image_set_from_icon_name(GTK_IMAGE(g_host.lock_icon), "dialog-warning-symbolic", GTK_ICON_SIZE_MENU);
        gtk_style_context_add_class(lsc, "bb-lock-plain");
    } else {
        gtk_image_set_from_icon_name(GTK_IMAGE(g_host.lock_icon), "system-search-symbolic", GTK_ICON_SIZE_MENU);
        gtk_style_context_add_class(lsc, "bb-lock-internal");
    }

    GtkStyleContext *ssc = gtk_widget_get_style_context(g_host.star_btn);
    if (is_bookmarked) {
        gtk_image_set_from_icon_name(GTK_IMAGE(g_host.star_icon), "starred-symbolic", GTK_ICON_SIZE_MENU);
        gtk_style_context_add_class(ssc, "bb-star-active");
    } else {
        gtk_image_set_from_icon_name(GTK_IMAGE(g_host.star_icon), "non-starred-symbolic", GTK_ICON_SIZE_MENU);
        gtk_style_context_remove_class(ssc, "bb-star-active");
    }

    free(url);
    free(ph);
    return 0;
}

int32_t bb_wk_set_chrome(
    bool dark_mode,
    bool shields_up,
    uint64_t shields_blocked,
    const uint8_t *search_ptr, size_t search_len,
    bool show_bookmarks,
    const uint8_t *left_ptr, size_t left_len,
    const uint8_t *right_ptr, size_t right_len
) {
    (void)left_ptr; (void)left_len; (void)right_ptr; (void)right_len;
    if (!g_host.initialized) return -1;
    if (dark_mode != g_host.dark_mode) {
        bb_apply_theme_css(dark_mode);
    }
    gtk_button_set_label(
        GTK_BUTTON(g_host.theme_btn),
        dark_mode ? "Palette: Switch to Light" : "Palette: Switch to Dark"
    );

    char sh_tip[96];
    if (shields_up) {
        snprintf(sh_tip, sizeof(sh_tip), "BlueBlood Shields: ON (%llu blocked)", (unsigned long long)shields_blocked);
    } else {
        snprintf(sh_tip, sizeof(sh_tip), "BlueBlood Shields: OFF (click to enable)");
    }
    gtk_widget_set_tooltip_text(g_host.shields_btn, sh_tip);
    GtkStyleContext *sh_sc = gtk_widget_get_style_context(g_host.shields_btn);
    if (shields_up) {
        gtk_style_context_add_class(sh_sc, "bb-shields-on");
        gtk_style_context_remove_class(sh_sc, "bb-shields-off");
    } else {
        gtk_style_context_add_class(sh_sc, "bb-shields-off");
        gtk_style_context_remove_class(sh_sc, "bb-shields-on");
    }

    char *search = bb_dup_slice(search_ptr, search_len);
    if (search) {
        char se_buf[64];
        snprintf(se_buf, sizeof(se_buf), "Search: %s", search);
        gtk_button_set_label(GTK_BUTTON(g_host.search_btn), se_buf);
        free(search);
    }

    if (show_bookmarks) gtk_widget_show(g_host.bm_bar);
    else gtk_widget_hide(g_host.bm_bar);
    return 0;
}

int32_t bb_wk_set_bookmarks(const uint8_t *tsv_ptr, size_t tsv_len) {
    if (!g_host.initialized) return -1;
    GList *children = gtk_container_get_children(GTK_CONTAINER(g_host.bm_bar));
    for (GList *it = children; it != NULL; it = it->next) {
        gtk_widget_destroy(GTK_WIDGET(it->data));
    }
    g_list_free(children);

    char *tsv = bb_dup_slice(tsv_ptr, tsv_len);
    if (!tsv) return -1;

    char *line = tsv;
    int count = 0;
    while (line && *line && count < 12) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char *tab = strchr(line, '\t');
        if (tab) {
            *tab = '\0';
            const char *title = line;
            const char *url = tab + 1;
            if (title[0] && url[0]) {
                GtkWidget *btn = gtk_button_new_with_label(title);
                gtk_style_context_add_class(gtk_widget_get_style_context(btn), "bb-bm-btn");
                char *url_copy = strdup(url);
                g_signal_connect_data(
                    btn, "clicked",
                    G_CALLBACK(on_bookmark_clicked),
                    url_copy,
                    (GClosureNotify)free,
                    0
                );
                gtk_box_pack_start(GTK_BOX(g_host.bm_bar), btn, FALSE, FALSE, 0);
                count++;
            }
        }
        line = nl ? (nl + 1) : NULL;
    }
    free(tsv);
    gtk_widget_show_all(g_host.bm_bar);
    return 0;
}

int32_t bb_wk_set_autocomplete(const uint8_t *tsv_ptr, size_t tsv_len) {
    if (!g_host.initialized || !g_host.ac_store) return -1;
    gtk_list_store_clear(g_host.ac_store);
    char *tsv = bb_dup_slice(tsv_ptr, tsv_len);
    if (!tsv) return -1;

    char *line = tsv;
    int count = 0;
    while (line && *line && count < 80) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char *tab = strchr(line, '\t');
        if (tab) {
            *tab = '\0';
            const char *title = line;
            const char *url = tab + 1;
            if (url[0]) {
                char disp[256];
                if (title[0]) {
                    snprintf(disp, sizeof(disp), "%s  —  %s", title, url);
                } else {
                    snprintf(disp, sizeof(disp), "%s", url);
                }
                GtkTreeIter iter;
                gtk_list_store_append(g_host.ac_store, &iter);
                gtk_list_store_set(g_host.ac_store, &iter, 0, disp, 1, url, -1);
                count++;
            }
        }
        line = nl ? (nl + 1) : NULL;
    }
    free(tsv);
    return 0;
}

int32_t bb_wk_apply_shields_json(const uint8_t *json_ptr, size_t json_len, bool enabled) {
    if (!g_host.initialized) return -1;
    g_host.shields_enabled = enabled;
    if (!enabled) {
        for (int i = 0; i < g_host.tab_count; i++) {
            if (!g_host.tabs[i].webview) continue;
            WebKitUserContentManager *ucm = webkit_web_view_get_user_content_manager(
                WEBKIT_WEB_VIEW(g_host.tabs[i].webview)
            );
            bb_attach_shields_to_ucm(ucm);
        }
        return 0;
    }
    if (json_len > 2 && json_ptr && g_host.filter_store) {
        GBytes *bytes = g_bytes_new(json_ptr, json_len);
        webkit_user_content_filter_store_save(
            g_host.filter_store,
            "blueblood-shields-v003",
            bytes,
            NULL,
            on_filter_saved,
            NULL
        );
        g_bytes_unref(bytes);
    }
    return 0;
}

int32_t bb_wk_nav_cmd(uint64_t tab_id, int32_t cmd) {
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot || !slot->webview) return -1;
    WebKitWebView *wv = WEBKIT_WEB_VIEW(slot->webview);
    if (cmd == 1) {
        if (webkit_web_view_can_go_back(wv)) webkit_web_view_go_back(wv);
    } else if (cmd == 2) {
        if (webkit_web_view_can_go_forward(wv)) webkit_web_view_go_forward(wv);
    } else if (cmd == 3) {
        webkit_web_view_reload(wv);
    } else if (cmd == 4) {
        WebKitWebInspector *insp = webkit_web_view_get_inspector(wv);
        if (insp) webkit_web_inspector_show(insp);
    }
    return 0;
}

int32_t bb_wk_set_zoom(uint64_t tab_id, int32_t zoom_pct) {
    BBTabSlot *slot = bb_find_tab(tab_id);
    if (!slot || !slot->webview) return -1;
    double z = (double)zoom_pct / 100.0;
    if (z < 0.5) z = 0.5;
    if (z > 2.5) z = 2.5;
    webkit_web_view_set_zoom_level(WEBKIT_WEB_VIEW(slot->webview), z);
    return 0;
}

int32_t bb_wk_set_perf_mode(bool minimal_mode, int32_t ram_budget_pct) {
    if (!g_host.initialized) return -1;
    bb_apply_perf_profile(minimal_mode, ram_budget_pct);
    return 0;
}

int32_t bb_wk_pump(int32_t max_iters) {
    if (!g_host.initialized || !g_host.running) return 0;
    int n = 0;
    if (g_host.q_count == 0 && !gtk_events_pending()) {
        /* Pure event-driven Wayland/GLib epoll block: 0ms input latency, 0% idle CPU */
        g_main_context_iteration(NULL, TRUE);
        n++;
    }
    while (n < max_iters && gtk_events_pending()) {
        gtk_main_iteration_do(FALSE);
        n++;
    }
    return g_host.running ? 1 : 0;
}

int32_t bb_wk_poll_event(
    int32_t *out_kind,
    uint64_t *out_tab_id,
    int32_t *out_flag,
    uint8_t *out_buf,
    size_t out_cap
) {
    if (g_host.q_count <= 0) {
        *out_kind = BB_EV_NONE;
        *out_tab_id = 0;
        *out_flag = 0;
        return 0;
    }
    BBEvent ev = g_host.queue[g_host.q_head];
    g_host.queue[g_host.q_head].text = NULL;
    g_host.q_head = (g_host.q_head + 1) % BB_MAX_EVENTS;
    g_host.q_count--;

    *out_kind = ev.kind;
    *out_tab_id = ev.tab_id;
    *out_flag = ev.flag;

    int32_t written = 0;
    if (ev.text && out_buf && out_cap > 0) {
        size_t len = strlen(ev.text);
        if (len > out_cap) len = out_cap;
        memcpy(out_buf, ev.text, len);
        written = (int32_t)len;
    }
    free(ev.text);
    return written;
}

void bb_wk_shutdown(void) {
    if (!g_host.initialized) return;
    if (g_host.ipc_watch_id > 0) {
        g_source_remove(g_host.ipc_watch_id);
        g_host.ipc_watch_id = 0;
    }
    if (g_host.ipc_fd >= 0) {
        close(g_host.ipc_fd);
        g_host.ipc_fd = -1;
        if (g_host.ipc_path[0]) unlink(g_host.ipc_path);
    }
    if (g_host.heartbeat_id > 0) {
        g_source_remove(g_host.heartbeat_id);
        g_host.heartbeat_id = 0;
    }
    while (g_host.q_count > 0) {
        free(g_host.queue[g_host.q_head].text);
        g_host.queue[g_host.q_head].text = NULL;
        g_host.q_head = (g_host.q_head + 1) % BB_MAX_EVENTS;
        g_host.q_count--;
    }
    for (int i = 0; i < g_host.tab_count; i++) {
        free(g_host.tabs[i].last_url);
        g_host.tabs[i].last_url = NULL;
    }
    g_host.tab_count = 0;
    if (g_host.window) {
        gtk_widget_destroy(g_host.window);
        g_host.window = NULL;
    }
    if (g_host.active_filter) {
        webkit_user_content_filter_unref(g_host.active_filter);
        g_host.active_filter = NULL;
    }
    if (g_host.filter_store) {
        g_object_unref(g_host.filter_store);
        g_host.filter_store = NULL;
    }
    for (int i = 0; i < BB_CONTAINERS; i++) {
        if (g_host.contexts[i]) {
            g_object_unref(g_host.contexts[i]);
            g_host.contexts[i] = NULL;
        }
    }
    if (g_host.css_provider) {
        g_object_unref(g_host.css_provider);
        g_host.css_provider = NULL;
    }
    free(g_host.profile_dir);
    g_host.profile_dir = NULL;
    g_host.initialized = false;
    g_host.running = false;
}
