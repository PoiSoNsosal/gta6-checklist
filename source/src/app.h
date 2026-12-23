// Общие объявления порта «GTA 6 · Настоящие 100%» на C++ (VISE .asi).
#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <vector>
#include <deque>
#include <mutex>
#include <atomic>
#include <unordered_set>
#include <unordered_map>

#include <vise.hpp>
#include <vise_game.hpp>
#include <vise_builtins.hpp>
#include <vise_story.hpp>
#include <vise/game_ui.hpp>
#include "checklist_data.h"
#include "icons_data.h"

namespace cd {

constexpr int TABS_N   = 9;
constexpr int MAP_TAB  = 10;
constexpr uint8_t F_MISSABLE = 1, F_PONR = 2, F_OPT = 4;

struct Toast {
    int kind = 0;                       // 0 info, 1 warn, 2 found
    std::string title;
    std::vector<std::string> lines;
    double dur = 6.0;
    double t = 0.0;
};

struct UiState {
    bool open = false;
    int tab = 1;
    bool f_miss = false, f_ponr = false, f_hide = false, f_hide_undone = false, f_near = false;
    std::string grp[TABS_N + 1];        // фильтр группы по вкладке (пусто = все)
    std::string search;
    bool search_mode = false;
    bool lang_en = false;
    std::unordered_set<int> expanded;
    std::vector<uint16_t> vis;          // отфильтрованные id текущей вкладки
    bool vis_dirty = true;
    int scroll = 0;
    float list_anim = 1.0f;
    float prog_anim = 0.0f;
    int last_tab = 1;
    double vis_built_at = 0.0;
    bool notif_master = true;
    bool notif_open = false;
    bool notif[10] = {true, true, true, true, true, true, true, true, true, true};
};

extern std::recursive_mutex g_m;
extern vise::Host      g_host;
extern bool            g_in_game;      // есть нативы + игровой тик

extern std::vector<uint8_t> g_done;     // [CD_TOTAL+1]
extern std::vector<uint8_t> g_sub;      // [CD_NSUB]
extern std::vector<int>     g_marks;    // порядок отметок (последние 1500)
extern int g_done_total;
extern int g_tab_done[10];              // 1..TABS_N

extern UiState g_ui;

extern float g_px, g_py, g_pz;
extern bool  g_player_has, g_native_ok;
extern uint64_t g_blob_gen;
extern int   g_blob_state;
extern int   g_disc_prev_a, g_disc_prev_v;
extern int   g_disc_marked_a, g_disc_marked_v;
extern std::string g_story_active_text;

extern std::deque<Toast> g_tq;
extern Toast g_tcur;
extern bool  g_tcur_on;

// ---- базовые хелперы (core.cpp) ----
inline const CDItem& item(int id) { return CD_ITEMS[id - 1]; }
inline const char* sstr(uint32_t off) { return CD_POOL + off; }

int tab_first(int t);                     // t: 1..9
int tab_count(int t);
std::string display_name(const CDItem& it);
std::string group_label(int tab, const char* code);
std::string tab_title(int t);
std::vector<std::string> wrap_text(const std::string& s, int width, int max_lines);

void log_line(const std::string& msg);
void sfx(const char* name);
void push_toast(int kind, const std::string& title, std::vector<std::string> lines, double dur, int cat = -1);

void set_done(int id, bool v);            // поток-безопасно (берёт g_m)
void set_sub(int id, int si, bool v);
void rebuild_vis();
void switch_tab(int t);
void toggle_menu();
void request_waypoint(const CDItem& it);
void request_waypoint_shop(const CDItem& it);
void request_waypoint_clear();

double now_sec();

// key events из window-потока: (vk, down, mods)
void key_event_push(uint32_t vk, bool down, uint32_t mods);

// core
void core_tick(double dt);
void ui_frame(const vise_draw_api_v1* draw);
void autodetect_weapon_key(uint32_t key, const char* name);
void core_load_state();                   // при init/первом тике
void core_shutdown_flush();

} // namespace cd
