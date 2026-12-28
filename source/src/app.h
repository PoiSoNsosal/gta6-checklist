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

constexpr int TABS_N   = 10;         // 1..7 базовые, 8 Испытания (челленджи), 9 Активности, 10 Одежда
constexpr int MAP_TAB  = 11;
constexpr int SETTINGS_TAB = 12;     // вкладка «Настройки» (после «Карты»)
constexpr int MAP_FILTER_TABS = 9;   // максимум tabi, фильтруемый чипами карты (у одежды 10 нет меток)
constexpr int N_CATS   = 12;         // категорий уведомлений (0..11)
constexpr const char* MOD_VERSION = "2.2.0";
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
    bool notif[N_CATS] = {true, true, true, true, true, true, true, true, true, true, true, true};
    int  theme_sel = 0;         // 0..N_PALETTES-1
    bool theme_has_sel = false; // true — палитра выбрана в настройках (перекрывает ini)
};

extern std::recursive_mutex g_m;
extern vise::Host      g_host;
extern bool            g_in_game;      // есть нативы + игровой тик

extern std::vector<uint8_t> g_done;     // [CD_TOTAL+1]
extern std::vector<uint8_t> g_sub;      // [CD_NSUB]
extern std::vector<int>     g_marks;    // порядок отметок (последние 1500)
extern int g_done_total;
extern int g_tab_done[TABS_N + 1];      // 1..TABS_N

extern UiState g_ui;

// Локализация статических строк: T("по-русски", "in English")
inline const char* T(const char* ru, const char* en) { return g_ui.lang_en ? en : ru; }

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
// EN-перевод строки с фолбэком на русскую (режим EN)
inline const char* sen(uint32_t en_off, uint32_t ru_off) {
    const char* e = sstr(en_off);
    return (g_ui.lang_en && e[0]) ? e : sstr(ru_off);
}
inline const char* sub_str(int idx) {
    if (g_ui.lang_en) { const char* e = sstr(CD_SUB_STR_EN[idx]); if (e[0]) return e; }
    return sstr(CD_SUB_STR[idx]);
}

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

// v2.1.0: настройки, синк, обновления, экспорт/импорт JSON
void persist_settings_now();              // сохранить .state (после смены настроек в UI)
void sync_with_save_manual();             // кнопка «Синхронизировать с сейвом» (отметить/снять по SYNC1)
void update_check_request(bool manual);   // запустить проверку версии на GitHub (фоновый поток)
int  update_check_state();                // 0 idle, 1 running, 2 up-to-date, 3 has update, 4 failed
std::string update_latest_version();      // версия с GitHub (пусто, если нет)
bool update_badge_visible();              // показывать плашку в меню (есть обновление и уведомление включено)
std::string export_dir();                 // папка «Документы\GTA6 Checklist»
bool export_checklist_json(std::string& out_path, int& out_cnt);
bool import_checklist_json(std::string& in_path, int& out_done, int& out_subs, std::string& out_err);
std::string json_newest_file();           // самый свежий *.json в папке экспорта (пусто = нет)

// 2.2.0: вкладка «Карта»
extern unsigned g_map_tabs_on;            // биты 1..MAP_FILTER_TABS — какие вкладки показывать на карте
extern bool     g_map_hide_done;          // скрыть отмеченные на карте
void map_unload();                        // освободить canvas'ы подложки (при уходе с вкладки)
void input_hook_start();                  // WH_MOUSE_LL-хук колеса мыши (2.2.0)
void input_hook_stop();
int  input_wheel_take();                  // забрать накопленную дельту колеса (сброс в 0)
int  input_hook_active();                 // 1 = хук установлен, -1 = ошибка, 0 = запуск/остановлен

} // namespace cd
