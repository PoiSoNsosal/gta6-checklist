// Ядро порта: состояние, сохранение, blob v8, автоотметки, сюжет, синк, тосты.
#include "app.h"

#include <windows.h>
#include <mmsystem.h>
#include <winhttp.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cctype>
#include <ctime>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <thread>
#include <atomic>

namespace cd {

std::recursive_mutex g_m;
vise::Host g_host{nullptr};
bool g_in_game = false;

std::vector<uint8_t> g_done;
std::vector<uint8_t> g_sub;
std::vector<int> g_marks;
int g_done_total = 0;
int g_tab_done[TABS_N + 1] = {};
UiState g_ui;
std::deque<Toast> g_tq;
Toast g_tcur;
bool g_tcur_on = false;

// для UI (статус в футере)
float g_px = 0.f, g_py = 0.f, g_pz = 0.f;
bool  g_player_has = false;
bool  g_native_ok = false;
uint64_t g_blob_gen = (uint64_t)-1;
int   g_blob_state = 0;          // 0 wait | 1 ok | 2 unavailable
int   g_disc_prev_a = -1, g_disc_prev_v = -1;
int   g_disc_marked_a = 0, g_disc_marked_v = 0;
std::string g_story_active_text;

// ---------------------------------------------------------------------------
// базовые утилиты
// ---------------------------------------------------------------------------
static std::string g_data_dir, g_sounds_dir;

static void init_paths() {
    if (!g_data_dir.empty()) return;
    char buf[MAX_PATH] = {0};
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (core && GetModuleFileNameA(core, buf, MAX_PATH)) {
        std::string p(buf);
        size_t pos = p.find_last_of("\\/");
        std::string dir = pos == std::string::npos ? "" : p.substr(0, pos + 1);
        g_data_dir = dir + "scripts\\.data\\";
        g_sounds_dir = dir + "scripts\\sounds\\";
    }
    if (g_data_dir.empty()) {
        g_data_dir = "D:\\Games\\vodka\\scripts\\.data\\";
        g_sounds_dir = "D:\\Games\\vodka\\scripts\\sounds\\";
    }
}

double now_sec() {
    static LARGE_INTEGER freq{};
    static LARGE_INTEGER start{};
    if (freq.QuadPart == 0) { QueryPerformanceFrequency(&freq); QueryPerformanceCounter(&start); }
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (double)(c.QuadPart - start.QuadPart) / (double)freq.QuadPart;
}

void log_line(const std::string& msg) {
    if (!g_host) return;
    std::string full = "checklist: " + msg;
    g_host.log(VISE_LOG_INFO, std::string_view(full.data(), full.size()));
}

void sfx(const char* name) {
    init_paths();
    std::string p = g_sounds_dir + name + ".wav";
    PlaySoundA(p.c_str(), NULL, SND_FILENAME | SND_ASYNC | SND_NODEFAULT);
}

static const char* NOTIF_KEYS[N_CATS] = {"missions", "weapons", "collectibles", "animals", "vehicles",
                                         "robbery", "nearby_veh", "nearby_ani", "nearby_other", "system",
                                         "activities", "update"};

static bool notif_ok(int cat) {
    if (!g_ui.notif_master) return false;
    if (cat < 0 || cat >= N_CATS) return true;
    return g_ui.notif[cat];
}

void push_toast(int kind, const std::string& title, std::vector<std::string> lines, double dur, int cat) {
    if (!notif_ok(cat)) return;
    Toast t; t.kind = kind; t.title = title; t.lines = std::move(lines); t.dur = dur > 0 ? dur : 6.0; t.t = 0.0;
    g_tq.push_back(std::move(t));
    log_line(std::string("toast[") + (kind == 1 ? "warn" : kind == 2 ? "found" : "info") + "]: " + title);
    if (kind == 1) sfx("warn"); else if (kind == 2) sfx("found");
}

int tab_first(int t) { return CD_TABS[t - 1].first_id; }
int tab_count(int t) { return CD_TABS[t - 1].count; }

static const char* TAB_EN[12] = {"Missions", "Weapons", "Vehicles", "Animals", "Collections",
                                 "Robberies", "Gyms", "Challenges", "Activities", "Clothing", "Map", "Settings"};

std::string tab_title(int t) {
    if (t == MAP_TAB) return T("Карта", "Map");
    if (t == SETTINGS_TAB) return T("Настройки", "Settings");
    if (t < 1 || t > TABS_N) return "";
    if (g_ui.lang_en) return TAB_EN[t - 1];
    return sstr(CD_TABS[t - 1].s_ru);
}

std::string display_name(const CDItem& it) {
    if (g_ui.lang_en) {
        const char* en = sstr(it.s_name);
        if (en[0]) return en;
    }
    if (it.tabi == 3) return sstr(it.s_name);     // транспорт — оригинал
    const char* ru = sstr(it.s_ru);
    return (ru[0]) ? ru : sstr(it.s_name);
}

// Английские названия групп (code -> EN): в базе у групп только ru-строка.
struct GroupEn { const char* code; const char* en; };
static const GroupEn GROUP_EN[] = {
    // missions
    {"s1", "Chapter 1"}, {"s2", "Chapter 2"}, {"s3", "Chapter 3"}, {"s4", "Chapter 4"}, {"s5", "Chapter 5"},
    {"side", "Side missions"},
    // weapons
    {"w_unique", "Unique weapons"}, {"w_base", "Base weapons"},
    // vehicles
    {"v_standout", "Standout (kits)"}, {"v_other", "Other"},
    // animals
    {"a_birds", "Birds"}, {"a_fishing", "Fish (fishing)"}, {"a_hunting", "Game (hunting)"},
    {"a_hunting_rare", "Rare (hunting)"}, {"a_cats_dogs", "Cats & dogs"}, {"a_aquatic", "Aquatic"},
    {"a_mammals", "Mammals"}, {"a_reptiles_amphibians", "Reptiles & amphibians"}, {"a_other", "Other"},
    // collections: карты
    {"card-los-santos-panic", "Cards · Los Santos Panic"}, {"card-los-santos-pounders", "Cards · Los Santos Pounders"},
    {"card-nine1nine", "Cards · Nine1Nine"}, {"card-vice-city-club-de-futbol", "Cards · Vice City Club De Fútbol"},
    {"card-delights", "Cards · Delights"}, {"card-legends-of-ratface", "Cards · The Legends of Ratface"},
    {"card-los-santos-corkers", "Cards · Los Santos Corkers"}, {"card-jack-of-hearts", "Cards · Jack of Hearts"},
    {"card-vice-city-narcos", "Cards · Vice City Narcos"}, {"card-vice-city-manatees", "Cards · Vice City Manatees"},
    {"card-backyard-wrestling", "Cards · Backyard Wrestling"}, {"card-ed-comics", "Cards · Ed Comics"},
    {"card-liberty-city-swingers", "Cards · Liberty City Swingers"}, {"card-liberty-city-penetrators", "Cards · Liberty City Penetrators"},
    {"card-liberty-city-wrath", "Cards · Liberty City Wrath"}, {"card-right-wing", "Cards · Right Wing: America's Hero"},
    {"card-americas-next-top-hooker", "Cards · America's Next Top Hooker"}, {"card-vice-city-flamingos", "Cards · Vice City Flamingos"},
    // collections: прочее
    {"c_mag", "Magazines & books"}, {"c_comics", "Comics"}, {"c_bookswap", "Book swap"},
    {"c_treasure", "Kenton's treasures"}, {"c_shipwreck", "Kenton's dive sites"}, {"c_underwater", "Underwater finds"},
    {"c_waink_cur", "WAiNK: curios"}, {"c_waink_land", "WAiNK: landmarks"}, {"c_waink_scul", "WAiNK: sculptures"},
    {"c_waink_peewee", "WAiNK: Peewee billboards"}, {"c_waink_tag", "WAiNK: No Flusher tags"},
    {"c_medit", "Meditations"}, {"c_flamingo", "Cocaine flamingos"}, {"c_playlist", "Unique playlists"},
    {"c_watch", "Watches (styles)"}, {"c_stylemag", "Tattoo mags (styles)"}, {"c_doubloon", "Doubloons"},
    {"c_bottle", "Messages in bottles"}, {"c_ahol", "Ahol street art"}, {"c_murals", "1010 murals"}, {"c_meteor", "Meteorites"},
    // robberies
    {"r_bank", "Banks"}, {"r_payday", "Payday loans"}, {"r_smash", "Smash 'n' Grab"},
    {"r_gang", "Gang operations"}, {"r_stick", "Stick Ups"},
    // gyms
    {"gym", "Gyms"},
    // challenges (вкладка «Испытания») и activities (вкладка «Активности»)
    {"ch_combat", "Challenge · Combat"}, {"ch_criminal", "Challenge · Criminal"}, {"ch_exploration", "Challenge · Exploration"},
    {"ch_fitness", "Challenge · Fitness"}, {"ch_shopping", "Challenge · Shopping"}, {"ch_sports", "Challenge · Sports"},
    {"ch_survival", "Challenge · Survival"}, {"ch_vehicle", "Challenge · Vehicle"},
    {"t_stunt", "Stunt jumps"}, {"t_bridge", "Under-bridge flights"}, {"t_knife", "Between-buildings flights"},
    {"t_basejump", "Base jumps"}, {"t_race", "Unique races"}, {"t_racechal", "Race challenges"},
    {"t_drone", "Top Fun drone races"}, {"t_pool", "Billiards"}, {"t_minigolf", "Mini golf"},
    {"t_basket", "Basketball hoops"}, {"t_arcade", "Arcade machines"}, {"t_golf", "Golf"},
    {"t_range", "Shooting range"}, {"t_fishing", "Fishing"}, {"t_hunting", "Hunting"},
    // clothing
    {"cl_tops", "Tops (other)"}, {"cl_tshirts", "T-shirts"}, {"cl_tanktops", "Tank tops"}, {"cl_shirts", "Shirts"},
    {"cl_jackets", "Jackets"}, {"cl_croptops", "Crop tops"}, {"cl_bottoms", "Bottoms (other)"}, {"cl_pants", "Pants"},
    {"cl_shorts", "Shorts"}, {"cl_dresses", "Dresses"}, {"cl_onepieces", "Jumpsuits"}, {"cl_skirts", "Skirts"},
    {"cl_footwear", "Footwear (other)"}, {"cl_sneakers", "Sneakers"}, {"cl_accessories", "Accessories (other)"},
    {"cl_headwear", "Headwear"}, {"cl_eyewear", "Eyewear"}, {"cl_jewelry", "Jewelry"}, {"cl_masks", "Masks"},
    {"cl_headphones", "Headphones"}, {"cl_bodyarmor", "Body armor"}, {"cl_other", "Other"},
    {"cl_outfits", "Outfits"}, {"cl_savedoutfits", "Saved outfits"}, {"cl_phonecases", "Phone cases"},
    {"cl_lures", "Fishing lures"},
};
static const char* group_en(const char* code) {
    for (const auto& e : GROUP_EN) if (strcmp(e.code, code) == 0) return e.en;
    return nullptr;
}

std::string group_label(int tab, const char* code) {
    if (!code || !code[0]) return "";
    if (g_ui.lang_en) { if (const char* e = group_en(code)) return e; }
    if (tab < 1 || tab > TABS_N) return code;
    const CDTab& tb = CD_TABS[tab - 1];
    for (int i = 0; i < tb.grp_n; i++) {
        const CDGroup& g = CD_GROUPS[tb.grp_first + i];
        if (strcmp(sstr(g.s_code), code) == 0) return sstr(g.s_ru);
    }
    return code;
}

// ---- UTF-8 ----
static int u8_len(unsigned char b) {
    if (b >= 0xF0) return 4;
    if (b >= 0xE0) return 3;
    if (b >= 0xC0) return 2;
    return 1;
}

static uint32_t u8_cp(const char* s, int n) {
    const unsigned char* p = (const unsigned char*)s;
    if (n == 1) return p[0];
    if (n == 2) return ((p[0] & 0x1F) << 6) | (p[1] & 0x3F);
    if (n == 3) return ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F);
    return ((p[0] & 0x07) << 18) | ((p[1] & 0x3F) << 12) | ((p[2] & 0x3F) << 6) | (p[3] & 0x3F);
}

// Кириллица → латиница той же клавиши (ЙЦУКЕН). 0 = оставить букву как есть.
// Индекс = cp - 0x430 (а..я, 32 буквы).
static const char CYR2LAT[32] = {
    'f', 0, 'd', 'u', 'l', 't', 0, 'p', 'b', 'q', 'r', 'k', 'v', 'y', 'j', 'g',
    'h', 'c', 'n', 'e', 'a', 0, 'w', 'x', 'i', 'o', 0, 's', 'm', 0, 0, 'z'};

static void push_utf8(std::string& out, uint32_t cp) {
    if (cp < 0x80) out.push_back((char)cp);
    else if (cp < 0x800) { out.push_back((char)(0xC0 | (cp >> 6))); out.push_back((char)(0x80 | (cp & 0x3F))); }
    else { out.push_back((char)(0xE0 | (cp >> 12))); out.push_back((char)(0x80 | ((cp >> 6) & 0x3F))); out.push_back((char)(0x80 | (cp & 0x3F))); }
}

// Поиск без учёта раскладки/регистра (порт search_fold).
static std::string fold_str(const char* s) {
    std::string out;
    if (!s) return out;
    size_t i = 0, n = strlen(s);
    out.reserve(n);
    while (i < n) {
        unsigned char b = (unsigned char)s[i];
        int len = u8_len(b);
        if (i + len > n) len = (int)(n - i);
        if (len == 1) {
            out.push_back((char)tolower(b));
        } else {
            uint32_t cp = u8_cp(s + i, len);
            // верхний регистр кириллицы → нижний
            if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;
            else if (cp == 0x401) cp = 0x451;
            char lat = 0;
            if (cp >= 0x430 && cp <= 0x44F) lat = CYR2LAT[cp - 0x430];
            if (lat) out.push_back(lat); else push_utf8(out, cp);
        }
        i += len;
    }
    return out;
}

std::vector<std::string> wrap_text(const std::string& s, int width, int max_lines) {
    std::vector<std::string> lines;
    if (s.empty()) return lines;
    // разбить на символы (куски UTF-8)
    std::vector<std::string> chars;
    chars.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        int len = u8_len((unsigned char)s[i]);
        if (i + (size_t)len > s.size()) len = (int)(s.size() - i);
        chars.emplace_back(s.substr(i, len));
        i += len;
    }
    struct Word { std::string t; int n; };
    std::vector<Word> words;
    std::string cur; int curw = 0;
    for (auto& c : chars) {
        if (c == " " || c == "\n" || c == "\t") {
            if (curw > 0) { words.push_back({cur, curw}); cur.clear(); curw = 0; }
        } else {
            cur += c; curw++;
            if (curw >= width) { words.push_back({cur, curw}); cur.clear(); curw = 0; }
        }
    }
    if (curw > 0) words.push_back({cur, curw});
    std::string line; int lw = 0; bool truncated = false;
    for (auto& w : words) {
        if (lw == 0) { line = w.t; lw = w.n; }
        else if (lw + 1 + w.n <= width) { line += " "; line += w.t; lw += 1 + w.n; }
        else {
            lines.push_back(line);
            if ((int)lines.size() >= max_lines) { truncated = true; break; }
            line = w.t; lw = w.n;
        }
    }
    if (!truncated && lw > 0) lines.push_back(line);
    if (truncated && !lines.empty()) lines.back() += "\xE2\x80\xA6";
    return lines;
}

// ---------------------------------------------------------------------------
// состояние / файлы
// ---------------------------------------------------------------------------
static bool g_dirty_tab[TABS_N + 1] = {};
static bool g_subs_dirty = false;
static bool g_loaded = false;
static bool g_blob_dirty = false;   // объявляю тут (используется set_done)
static double g_blob_timer = 0.0;
static bool g_blob_enabled = true;
static std::unordered_set<int> g_avail_notified;

static std::string state_path() { init_paths(); return g_data_dir + "checklist_cpp.state"; }

static void split_ints(const std::string& s, std::vector<int>& out) {
    out.clear(); int cur = -1;
    for (char c : s) {
        if (c >= '0' && c <= '9') { if (cur < 0) cur = 0; cur = cur * 10 + (c - '0'); }
        else if (cur >= 0) { out.push_back(cur); cur = -1; }
    }
    if (cur >= 0) out.push_back(cur);
}

static int g_canon_tbl[9000];
static bool g_canon_ready = false;
static void init_canon() {
    if (g_canon_ready) return;
    g_canon_ready = true;
    for (int i = 0; i <= CD_TOTAL; i++) g_canon_tbl[i] = i;
    for (int k = 0; k < CD_DUPMAP_N; k++) g_canon_tbl[CD_DUPMAP[k].hidden] = CD_DUPMAP[k].keep;
}
static inline int canon(int id) { init_canon(); return (id >= 1 && id <= CD_TOTAL) ? g_canon_tbl[id] : id; }
static inline bool is_hidden_item(int id) { return (CD_ITEMS[id - 1].flags & 0x80) != 0; }

static void recount_all() {
    memset(g_tab_done, 0, sizeof g_tab_done);
    g_done_total = 0;
    for (int id = 1; id <= CD_TOTAL; id++) {
        if (is_hidden_item(id)) continue;
        if (g_done[id]) {
            int tb = item(id).tabi; if (tb < 1 || tb > TABS_N) tb = 1;
            g_tab_done[tb]++; g_done_total++;
        }
    }
}

static void merge_dupes() {
    for (int k = 0; k < CD_DUPMAP_N; k++) {
        int h = CD_DUPMAP[k].hidden, kp = CD_DUPMAP[k].keep;
        if (g_done[h]) { if (!g_done[kp]) g_done[kp] = 1; g_done[h] = 0; }
    }
}

void core_load_state() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (g_loaded) return;
    g_loaded = true;
    g_done.assign(CD_TOTAL + 1, 0);
    g_sub.assign(CD_NSUB, 0);
    memset(g_tab_done, 0, sizeof g_tab_done);
    g_done_total = 0;

    init_paths();
    std::ifstream f(state_path());
    if (f) {
        std::string line;
        std::vector<int> ids;
        std::string section;
        // v1 (до 2.2.0): 8 — Испытания+Активности, 9 — Одежда, 10 — Карта, 11 — Настройки.
        // v2 (2.2.0):    8 — Испытания, 9 — Активности, 10 — Одежда, 11 — Карта, 12 — Настройки.
        bool legacy = false;
        if (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            legacy = (line != "v2");
        }
        while (std::getline(f, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            size_t eq = line.find('=');
            if (eq == std::string::npos) continue;
            std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            if (k == "tab") {
                int tv = atoi(v.c_str());
                if (legacy) {
                    if (tv == 9) tv = 10; else if (tv == 10) tv = 11; else if (tv == 11) tv = 12;
                }
                g_ui.tab = std::max(1, std::min(SETTINGS_TAB, tv));
            }
            else if (k == "f_miss") g_ui.f_miss = atoi(v.c_str()) != 0;
            else if (k == "f_ponr") g_ui.f_ponr = atoi(v.c_str()) != 0;
            else if (k == "f_hide") g_ui.f_hide = atoi(v.c_str()) != 0;
            else if (k == "f_hide_undone") g_ui.f_hide_undone = atoi(v.c_str()) != 0;
            else if (k == "f_near") g_ui.f_near = atoi(v.c_str()) != 0;
            else if (k == "lang") g_ui.lang_en = (v == "en");
            else if (k == "theme") {
                g_ui.theme_sel = atoi(v.c_str());
                g_ui.theme_has_sel = true;
            }
            else if (k == "subs") {
                std::stringstream ss(v); std::string pair;
                while (std::getline(ss, pair, ',')) {
                    size_t c = pair.find(':');
                    if (c == std::string::npos) continue;
                    int id = atoi(pair.substr(0, c).c_str());
                    int si = atoi(pair.substr(c + 1).c_str());
                    if (id >= 1 && id <= CD_TOTAL && si >= 1) {
                        const CDItem& it = item(id);
                        if (it.subs_n && si <= it.subs_n) g_sub[it.subs_first + si - 1] = 1;
                    }
                }
            } else if (k.rfind("done.", 0) == 0) {
                split_ints(v, ids);
                for (int id : ids) {
                    if (id >= 1 && id <= CD_TOTAL && !g_done[id]) {
                        g_done[id] = 1;
                        int tb = item(id).tabi; if (tb < 1 || tb > TABS_N) tb = 1;
                        g_tab_done[tb]++;
                        g_done_total++;
                    }
                }
            } else if (k.rfind("grp.", 0) == 0) {
                int tb = atoi(k.substr(4).c_str());
                if (legacy) {
                    if (tb == 9) tb = 10;                                      // одежда 9 → 10
                    else if (tb == 8 && v.rfind("t_", 0) == 0) tb = 9;          // активности → 9
                }
                if (tb >= 1 && tb <= TABS_N) g_ui.grp[tb] = v;
            } else if (k == "n_master") {
                g_ui.notif_master = v != "0" && v != "false";
            } else if (k.rfind("n_", 0) == 0) {
                for (int i = 0; i < N_CATS; i++)
                    if (k.substr(2) == NOTIF_KEYS[i]) g_ui.notif[i] = !(v == "0" || v == "false");
            } else if (k == "avail") {
                split_ints(v, ids);
                for (int id : ids) g_avail_notified.insert(id);
            }
        }
    }
    // виртуальные группы миссий
    merge_dupes();
    recount_all();
    g_ui.vis_dirty = true;
    log_line("loaded progress: " + std::to_string(g_done_total) + " / " + std::to_string(CD_VISIBLE_TOTAL));
}

static void persist_state_file() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    init_paths();
    CreateDirectoryA((g_data_dir.substr(0, g_data_dir.size() - 7)).c_str(), NULL);
    CreateDirectoryA(g_data_dir.c_str(), NULL);
    std::string tmp = state_path() + ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return;
        f << "v2\n";
        f << "tab=" << g_ui.tab << "\n";
        f << "f_miss=" << (g_ui.f_miss ? 1 : 0) << "\n";
        f << "f_ponr=" << (g_ui.f_ponr ? 1 : 0) << "\n";
        f << "f_hide=" << (g_ui.f_hide ? 1 : 0) << "\n";
        f << "f_hide_undone=" << (g_ui.f_hide_undone ? 1 : 0) << "\n";
        f << "f_near=" << (g_ui.f_near ? 1 : 0) << "\n";
        f << "lang=" << (g_ui.lang_en ? "en" : "ru") << "\n";
        if (g_ui.theme_has_sel) f << "theme=" << g_ui.theme_sel << "\n";
        f << "n_master=" << (g_ui.notif_master ? 1 : 0) << "\n";
        for (int i = 0; i < N_CATS; i++) if (!g_ui.notif[i]) f << "n_" << NOTIF_KEYS[i] << "=0\n";
        for (int t = 1; t <= TABS_N; t++) {
            if (!g_ui.grp[t].empty()) f << "grp." << t << "=" << g_ui.grp[t] << "\n";
        }
        // done по вкладкам
        for (int t = 1; t <= TABS_N; t++) {
            std::string line;
            int fst = tab_first(t), cnt = tab_count(t);
            for (int id = fst; id < fst + cnt; id++) {
                if (g_done[id]) { if (!line.empty()) line += ","; line += std::to_string(id); }
            }
            if (!line.empty()) f << "done." << t << "=" << line << "\n";
        }
        // subs
        {
            std::string line;
            for (int id = 1; id <= CD_TOTAL; id++) {
                const CDItem& it = item(id);
                for (int k = 0; k < it.subs_n; k++) {
                    if (g_sub[it.subs_first + k]) {
                        if (!line.empty()) line += ",";
                        line += std::to_string(id) + ":" + std::to_string(k + 1);
                    }
                }
            }
            if (!line.empty()) f << "subs=" << line << "\n";
        }
        if (!g_avail_notified.empty()) {
            std::vector<int> v(g_avail_notified.begin(), g_avail_notified.end());
            std::sort(v.begin(), v.end());
            f << "avail=";
            for (size_t i = 0; i < v.size(); i++) { if (i) f << ","; f << v[i]; }
            f << "\n";
        }
    }
    MoveFileExA(tmp.c_str(), state_path().c_str(), MOVEFILE_REPLACE_EXISTING);
}

static void flush_save() {
    // сбрасываем накопленные изменения: по одной вкладке за тик + subs
    bool any = false;
    for (int t = 1; t <= TABS_N; t++) {
        if (g_dirty_tab[t]) { g_dirty_tab[t] = false; any = true; break; }
    }
    if (g_subs_dirty) { g_subs_dirty = false; any = true; }
    if (any) persist_state_file();
}

static void save_all_now() {
    for (int t = 1; t <= TABS_N; t++) g_dirty_tab[t] = false;
    g_subs_dirty = false;
    persist_state_file();
}

void persist_settings_now() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (g_loaded) persist_state_file();
}

// ---------------------------------------------------------------------------
// blob v8 (прогресс в сохранении игры)
// ---------------------------------------------------------------------------
static const char* BLOB_NAME = "GTA6 Checklist";
static const char HEXD[] = "0123456789abcdef";

static std::string encode_progress() {
    std::string out = "v8:";
    const int total_bits = CD_TOTAL + CD_NSUB;
    int nib = 0, cnt = 0;
    for (int b = 0; b < total_bits; b++) {
        int v = (b < CD_TOTAL) ? (g_done[b + 1] ? 1 : 0) : (g_sub[b - CD_TOTAL] ? 1 : 0);
        nib = nib * 2 + v; cnt++;
        if (cnt == 4) { out.push_back(HEXD[nib]); nib = 0; cnt = 0; }
    }
    if (cnt > 0) { nib <<= (4 - cnt); out.push_back(HEXD[nib]); }
    return out;
}

static int hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static void reset_progress_state() {
    std::fill(g_done.begin(), g_done.end(), 0);
    std::fill(g_sub.begin(), g_sub.end(), 0);
    memset(g_tab_done, 0, sizeof g_tab_done);
    g_done_total = 0;
    for (int t = 1; t <= TABS_N; t++) g_dirty_tab[t] = true;
    g_subs_dirty = true;
    g_blob_dirty = true;
    g_ui.vis_dirty = true;
    recount_all();
}

// Возвращает число добавленных отметок. merge=false — полностью заменить состояние.
static int decode_progress(const std::string& payload, bool merge) {
    const int LEGACY_V7_TOTAL = 3872;
    if (payload.compare(0, 3, "v8:") != 0) {
        if (payload.compare(0, 3, "v7:") != 0) return 0;
        // v7: 3872 бит предметов + 429 бит подзадач (тот же порядок)
        if (!merge) {
            std::fill(g_done.begin(), g_done.end(), 0);
            std::fill(g_sub.begin(), g_sub.end(), 0);
            memset(g_tab_done, 0, sizeof g_tab_done);
            g_done_total = 0;
            for (int t = 1; t <= TABS_N; t++) g_dirty_tab[t] = true;
        }
        int added = 0, b = 0;
        for (size_t i = 3; i < payload.size(); i++) {
            int v = hexval(payload[i]); if (v < 0) continue;
            for (int bit = 3; bit >= 0; bit--) {
                int bv = (v >> bit) & 1;
                int idx = b;
                int lim = LEGACY_V7_TOTAL + CD_NSUB;
                if (idx < lim) {
                    if (bv) {
                        if (idx < LEGACY_V7_TOTAL) {
                            int id = idx + 1;
                            if (id <= CD_TOTAL && !g_done[id]) {
                                g_done[id] = 1;
                                int tb = item(id).tabi; if (tb < 1 || tb > TABS_N) tb = 1;
                                g_tab_done[tb]++; g_done_total++; added++;
                                g_dirty_tab[tb] = true;
                            }
                        } else {
                            int k = idx - LEGACY_V7_TOTAL;
                            if (k < CD_NSUB && !g_sub[k]) { g_sub[k] = 1; added++; g_subs_dirty = true; }
                        }
                    }
                    b++;
                }
            }
        }
        merge_dupes();
        recount_all();
        g_ui.vis_dirty = true;
        return added;
    }
    if (!merge) {
        std::fill(g_done.begin(), g_done.end(), 0);
        std::fill(g_sub.begin(), g_sub.end(), 0);
        memset(g_tab_done, 0, sizeof g_tab_done);
        g_done_total = 0;
        for (int t = 1; t <= TABS_N; t++) g_dirty_tab[t] = true;
    }
    const int total_bits = CD_TOTAL + CD_NSUB;
    int added = 0, b = 0;
    for (size_t i = 3; i < payload.size(); i++) {
        int v = hexval(payload[i]); if (v < 0) continue;
        for (int bit = 3; bit >= 0; bit--) {
            int bv = (v >> bit) & 1;
            int idx = b;
            if (idx < total_bits) {
                if (bv) {
                    if (idx < CD_TOTAL) {
                        int id = idx + 1;
                        if (!g_done[id]) {
                            g_done[id] = 1;
                            int tb = item(id).tabi; if (tb < 1 || tb > TABS_N) tb = 1;
                            g_tab_done[tb]++; g_done_total++; added++;
                            g_dirty_tab[tb] = true;
                        }
                    } else {
                        int k = idx - CD_TOTAL;
                        if (k < CD_NSUB && !g_sub[k]) { g_sub[k] = 1; added++; g_subs_dirty = true; }
                    }
                }
                b++;
            }
        }
    }
    merge_dupes();
    recount_all();
    g_ui.vis_dirty = true;
    return added;
}

// ---- gameui table ----
static vise_gameui_api_v1 g_gu{};
static bool g_gu_ok = false;

static void init_gameui() {
    if (g_gu_ok) return;
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (!core) return;
    using get_fn = int (VISE_CALL*)(void*, uint32_t);
    get_fn get = (get_fn)GetProcAddress(core, "vise_core_get_gameui_api");
    if (!get) return;
    vise_gameui_api_v1 t{};
    if (!get(&t, (uint32_t)sizeof(t))) return;
    if (!t.available) return;
    if (t.size < offsetof(vise_gameui_api_v1, save_data_set) + sizeof(t.save_data_set)) return;
    g_gu = t; g_gu_ok = true;
}

static bool gu_save_get(uint64_t& gen, std::string& payload, int32_t& present) {
    if (!g_gu_ok) return false;
    char buf[4096]; uint32_t size = 0; int32_t pres = 0; uint64_t g = 0;
    if (g_gu.save_data_get(g_gu.ctx, BLOB_NAME, &g, buf, (uint32_t)sizeof buf, &size, &pres) != VISE_OK) return false;
    if (size > sizeof buf) size = (uint32_t)sizeof buf;
    gen = g; present = pres; payload.assign(buf, size);
    return true;
}

static void sync_save_blob(double dt) {
    if (!g_blob_enabled) return;
    g_blob_timer += dt;
    if (g_blob_timer < 1.2) return;
    g_blob_timer = 0.0;
    if (!g_gu_ok) {
        if (g_blob_state != 2) {
            g_blob_state = 2;
            log_line("save blob: game UI save bridge unavailable; progress stays in .data only");
        }
        return;
    }
    uint64_t gen = 0; std::string payload; int32_t present = 0;
    if (!gu_save_get(gen, payload, present)) {
        if (g_blob_state != 2) {
            g_blob_state = 2;
            log_line("save blob: save_data_get failed; progress stays in .data only");
        }
        return;
    }
    if (g_blob_state != 1) {
        g_blob_state = 1;
        log_line("save blob: story-save bridge ready (gen=" + std::to_string(gen) + ")");
    }
    if (gen != g_blob_gen) {
        g_blob_gen = gen;
        if (present == 1 && !payload.empty()) {
            decode_progress(payload, false);
            g_blob_dirty = false;
            g_ui.vis_dirty = true;
            log_line("save blob: gen " + std::to_string(gen) + " — чек-лист из сохранения (" +
                     std::to_string(g_done_total) + " / " + std::to_string(CD_TOTAL) + ")");
        } else if (present == 0) {
            reset_progress_state();
            g_ui.vis_dirty = true;
            log_line("save blob: gen " + std::to_string(gen) + " без чек-листа — новый пустой чек-лист");
        } else {
            // present == -1: имя не прочитано на этой загрузке — состояние не трогаем
            g_ui.vis_dirty = true;
            log_line("save blob: gen " + std::to_string(gen) + " (present=-1) — состояние локальное, запись в сохранение отложена");
            g_blob_dirty = true;
        }
    }
    if (g_blob_dirty) {
        std::string enc = encode_progress();
        if (g_gu.save_data_set(g_gu.ctx, BLOB_NAME, g_blob_gen, enc.data(), (uint32_t)enc.size()) == VISE_OK) {
            g_blob_dirty = false;
        } else {
            log_line("save blob: write refused");
        }
    }
}

// ---------------------------------------------------------------------------
// отметки и фильтр
// ---------------------------------------------------------------------------
void set_done(int id, bool v) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (id < 1 || id > CD_TOTAL) return;
    id = canon(id);
    const CDItem& it = item(id);
    int tb = it.tabi; if (tb < 1 || tb > TABS_N) tb = 1;
    bool was = g_done[id] != 0;
    if (was == v) return;
    if (v) {
        g_done[id] = 1;
        g_marks.push_back(id);
        if (g_marks.size() > 1500) g_marks.erase(g_marks.begin());
        g_tab_done[tb]++;
        g_done_total++;
    } else {
        g_done[id] = 0;
        g_tab_done[tb] = std::max(0, g_tab_done[tb] - 1);
        g_done_total = std::max(0, g_done_total - 1);
    }
    g_dirty_tab[tb] = true;
    g_blob_dirty = true;
    if (g_ui.f_hide) g_ui.vis_dirty = true;
    log_line(std::string(v ? "done: " : "undone: ") + sstr(it.s_name) + " [tab " + std::to_string(tb) +
             "] (" + std::to_string(g_tab_done[tb]) + "/" + std::to_string(tab_count(tb)) + ")");
}

void set_sub(int id, int si, bool v) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (id < 1 || id > CD_TOTAL) return;
    const CDItem& it = item(id);
    if (si < 1 || si > it.subs_n) return;
    int k = it.subs_first + si - 1;
    if ((g_sub[k] != 0) == v) return;
    g_sub[k] = v ? 1 : 0;
    g_subs_dirty = true;
    g_blob_dirty = true;
}

static bool item_matches(const CDItem& it, const std::string& qfold, bool is_map) {
    if (it.flags & 0x80) return false;
    int id = it.id;
    if (is_map) {
        // у карты свои фильтры (вкладки-переключатели и «скрыть найденное»), флаги списка не применяем
        if (it.x == 0 && it.y == 0) return false;
        if (it.tabi >= 1 && it.tabi <= MAP_FILTER_TABS && !((g_map_tabs_on >> it.tabi) & 1u)) return false;
        if (g_map_hide_done && g_done[id]) return false;
        if (!qfold.empty()) {
            bool hit = fold_str(sstr(it.s_name)).find(qfold) != std::string::npos
                    || fold_str(sstr(it.s_ru)).find(qfold) != std::string::npos
                    || fold_str(sstr(it.s_info)).find(qfold) != std::string::npos
                    || fold_str(sstr(it.s_desc)).find(qfold) != std::string::npos;
            if (!hit) return false;
        }
        return true;
    }
    if (g_ui.f_hide && g_done[id]) return false;
    if (g_ui.f_hide_undone && !g_done[id]) return false;
    if (g_ui.f_miss && !(it.flags & F_MISSABLE)) return false;
    if (g_ui.f_ponr && !(it.flags & F_PONR)) return false;
    {
        const std::string& g = g_ui.grp[g_ui.tab];
        if (!g.empty()) {
            if (g == "side") { if (!(it.flags & F_OPT)) return false; }
            else if (g == "v_who") { if (it.who != 'L' && it.who != 'J') return false; }
            else if (g == "v_uniq") { if (!sstr(it.s_warn)[0]) return false; }
            else if (g != sstr(it.s_grp)) return false;
        }
    }
    if (!qfold.empty()) {
        bool hit = fold_str(sstr(it.s_name)).find(qfold) != std::string::npos
                || fold_str(sstr(it.s_ru)).find(qfold) != std::string::npos
                || fold_str(sstr(it.s_info)).find(qfold) != std::string::npos
                || fold_str(sstr(it.s_desc)).find(qfold) != std::string::npos
                || fold_str(sstr(it.s_info_en)).find(qfold) != std::string::npos
                || fold_str(sstr(it.s_desc_en)).find(qfold) != std::string::npos
                || fold_str(sstr(it.s_where_en)).find(qfold) != std::string::npos;
        if (!hit) return false;
    }
    return true;
}

void rebuild_vis() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    g_ui.vis_dirty = false;
    g_ui.vis.clear();
    if (g_ui.tab == SETTINGS_TAB) { g_ui.scroll = 0; return; }
    std::string qfold = fold_str(g_ui.search.c_str());
    bool is_map = (g_ui.tab == MAP_TAB);
    if (is_map) {
        g_ui.vis.reserve(3000);
        for (int id = 1; id <= CD_TOTAL; id++) {
            const CDItem& it = item(id);
            if (item_matches(it, qfold, true)) g_ui.vis.push_back((uint16_t)id);
        }
    } else {
        int tb = std::max(1, std::min(TABS_N, g_ui.tab));
        g_ui.vis.reserve(tab_count(tb));
        int fst = tab_first(tb), cnt = tab_count(tb);
        for (int id = fst; id < fst + cnt; id++) {
            const CDItem& it = item(id);
            if (item_matches(it, qfold, false)) g_ui.vis.push_back((uint16_t)id);
        }
    }
    if (g_ui.f_near && g_player_has) {
        // сортировка по «корзинам» 40 м, стабильно
        std::vector<std::pair<int, uint16_t>> tmp;
        tmp.reserve(g_ui.vis.size());
        for (uint16_t id : g_ui.vis) {
            const CDItem& it = item(id);
            int bucket = 59;
            if (it.x != 0 || it.y != 0) {
                float dx = it.x - g_px, dy = it.y - g_py;
                bucket = (int)(std::sqrt(dx * dx + dy * dy) / 40.0f);
                if (bucket > 59) bucket = 59;
            }
            tmp.push_back({bucket, id});
        }
        std::stable_sort(tmp.begin(), tmp.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        for (size_t i = 0; i < tmp.size(); i++) g_ui.vis[i] = tmp[i].second;
    }
    g_ui.scroll = 0;
    g_ui.list_anim = 0.0f;
}

void switch_tab(int t) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    t = std::max(1, std::min(SETTINGS_TAB, t));
    if (t == g_ui.tab) return;
    g_ui.tab = t;
    g_ui.scroll = 0;
    g_ui.vis_dirty = true;
    if (t != MAP_TAB) map_unload();     // 2.2.0: освобождаем canvas'ы подложки карты
    rebuild_vis();
    log_line("tab -> " + tab_title(t));
    sfx("tab");
}

void toggle_menu() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    g_ui.open = !g_ui.open;
    if (g_ui.open) {
        log_line("menu open (F3)");
        rebuild_vis();
        sfx("open");
    } else {
        log_line("menu closed (F3)");
        g_ui.search_mode = false;
        map_unload();
        sfx("close");
    }
}

// ---------------------------------------------------------------------------
// нативы
// ---------------------------------------------------------------------------
static uint64_t nhash(const char* name) {
    static std::mutex nm;
    static std::unordered_map<std::string, uint64_t> cache;
    std::lock_guard<std::mutex> lk(nm);
    auto it = cache.find(name);
    if (it != cache.end()) return it->second;
    uint64_t h = 0;
    g_host.resolve_native_name(name, &h);
    cache.emplace(name, h);
    return h;
}

static uint32_t joaat(const char* s) {
    uint32_t h = 0;
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c >= 'A' && c <= 'Z') c += 32;
        h += c; h += h << 10; h ^= h >> 6;
    }
    h += h << 3; h ^= h >> 11; h += h << 15;
    return h;
}

static bool stat_get_int(uint32_t bh, uint32_t ih, uint32_t sh, int32_t& out) {
    uint32_t buf[3] = {bh, ih, sh};
    int32_t val = -1;
    vise::NativeCall nc{};
    nc.push_u64((uint64_t)(uintptr_t)buf);
    nc.push_u64((uint64_t)(uintptr_t)&val);
    if (g_host.invoke_native(nhash("STATS::STAT_ID_GET_INT"), nc) != VISE_OK) return false;
    if (!nc.return_bool()) return false;
    out = val; return true;
}

static vise::NativeHandle g_ped{};
static double g_player_timer = 0.0;

static void refresh_player() {
    if (!g_native_ok) { g_player_has = false; return; }
    vise::NativeCall nc{};
    nc.push_i32(0);
    if (g_host.invoke_native(nhash("PLAYER::GET_PLAYER_PED"), nc) != VISE_OK) { g_player_has = false; return; }
    g_ped = nc.return_handle();
    if (!g_ped.valid()) { g_player_has = false; return; }
    vise::NativeCall nc2{};
    nc2.push_handle(g_ped);
    nc2.push_bool(true);
    if (g_host.invoke_native(nhash("ENTITY::GET_ENTITY_COORDS"), nc2) != VISE_OK) { g_player_has = false; return; }
    vise::Vec3 p = nc2.return_vec3();
    if (std::isfinite(p.x) && std::isfinite(p.y)) {
        g_px = p.x; g_py = p.y; g_pz = p.z; g_player_has = true;
    } else g_player_has = false;
}

// ---------------------------------------------------------------------------
// тосты
// ---------------------------------------------------------------------------
static void tick_toasts(double dt) {
    if (g_tcur_on) {
        g_tcur.t += dt;
        if (g_tcur.t >= g_tcur.dur) { g_tcur_on = false; g_tcur = Toast{}; }
    }
    if (!g_tcur_on && !g_tq.empty()) {
        g_tcur = g_tq.front(); g_tq.pop_front();
        g_tcur.t = 0.0; g_tcur_on = true;
    }
}

// ---------------------------------------------------------------------------
// сюжет (vise::story)
// ---------------------------------------------------------------------------
namespace story {
    bool tried = false, ready = false;
    std::unordered_map<uint32_t, int> hash_idx;
    std::unordered_map<std::string, int> by_title;
    std::unordered_map<int, int> item_by_idx;
    std::unordered_set<int> ponr_ids;
    std::vector<std::string> active_titles;
    std::unordered_set<int> active_seen;
    double timer = 0.0;
    int pos = -1;
    bool avail_loaded = false;
    std::unordered_set<int> warned;
};

// Нормализация названия миссии для матчинга с сюжетными узлами:
// нижний регистр, без скобочных уточнений "(...)", только буквы/цифры/пробелы.
static std::string norm_title(const char* s) {
    std::string out, base;
    bool in_par = false;
    for (const char* p = s; *p; p++) {
        unsigned char c = (unsigned char)*p;
        if (c == '(') { in_par = true; continue; }
        if (c == ')') { in_par = false; continue; }
        if (in_par) continue;
        if (c >= 'A' && c <= 'Z') out.push_back((char)(c - 'A' + 'a'));
        else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) out.push_back((char)c);
        else if (out.size() && out.back() != ' ') out.push_back(' ');
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

static void init_story() {
    if (story::ready || story::tried) return;
    story::tried = true;
    using vise::story::missions;
    const auto& arr = vise::story::missions;
    int n = 0;
    for (int i = 0; i < (int)arr.size(); i++) {
        const auto& m = arr[i];
        story::hash_idx[m.node] = i;
        if (m.title && m.title[0]) {
            std::string t = norm_title(m.title);
            if (!t.empty() && !story::by_title.count(t)) story::by_title[t] = i;
        }
        n++;
    }
    int matched = 0;
    int tb = 1, cnt = tab_count(1), fst = tab_first(1);
    for (int id = fst; id < fst + cnt; id++) {
        const CDItem& it = item(id);
        std::string t = norm_title(sstr(it.s_name));
        auto f = story::by_title.find(t);
        if (f != story::by_title.end()) {
            story::item_by_idx[f->second] = id;
            matched++;
            if (it.flags & F_PONR) story::ponr_ids.insert(id);
        }
    }
    story::ready = true;
    log_line("story: " + std::to_string(n) + " nodes indexed, " + std::to_string(matched) + "/" + std::to_string(cnt) + " titles mapped");
}

static void story_warn_ponr(const CDItem& it) {
    int id = it.id;
    if (story::warned.count(id)) return;
    story::warned.insert(id);
    std::vector<std::string> lines;
    if (it.who == 'L') lines.push_back(T("ТОЛЬКО ЛЮСИЯ — награда/условие за неё!", "LUCIA ONLY — reward/condition for her!"));
    if (it.who == 'J') lines.push_back(T("ТОЛЬКО ДЖЕЙСОН — награда/условие за него!", "JASON ONLY — reward/condition for him!"));
    lines.push_back(std::string(T("Миссия: ", "Mission: ")) + display_name(it) + T(" (глава ", " (chapter ") + std::to_string((int)it.ch) + ")");
    const char* wn = sen(it.s_warn_en, it.s_warn);
    if (wn[0]) for (auto& l : wrap_text(wn, 60, 4)) lines.push_back(l);
    std::vector<std::string> missed;
    for (int t = 1; t <= TABS_N && missed.size() < 8; t++) {
        int f = tab_first(t), c = tab_count(t);
        for (int k = f; k < f + c && missed.size() < 8; k++) {
            const CDItem& o = item(k);
            if ((o.flags & F_MISSABLE) && !g_done[k]) missed.push_back(display_name(o));
        }
    }
    if (!missed.empty()) {
        lines.push_back(T("Можно потерять (пока не отмечено):", "Can be lost (not marked yet):"));
        for (auto& s : missed) lines.push_back("  * " + s);
    } else lines.push_back(T("Все пропускаемые пункты уже отмечены — можно идти дальше.", "All missable items are marked — you can go on."));
    push_toast(1, std::string(T("Точка невозврата: ", "Point of no return: ")) + display_name(it), lines, 12.0, 0);
    if (g_gu_ok && g_gu.available) {
        g_gu.notice_show(g_gu.ctx, 1 /*toast*/, (std::string(T("Точка невозврата: ", "Point of no return: ")) + display_name(it)).c_str(),
                         T("Проверьте пропускаемые пункты в чек-листе (F3)", "Check the missable items in the checklist (F3)"), 0, 8.0f, nullptr, 0, nullptr);
    }
}

static void story_notify_available(const CDItem& it) {
    if (g_avail_notified.count(it.id)) return;
    g_avail_notified.insert(it.id);
    std::vector<std::string> lines;
    lines.push_back(std::string(T("Глава ", "Chapter ")) + std::to_string((int)it.ch) + " · " + group_label(1, sstr(it.s_grp)));
    if (it.flags & F_MISSABLE) lines.push_back(T("ПРОПУСКАЕМАЯ: доступна только сейчас — не откладывайте!", "MISSABLE: available only now — don't delay!"));
    if (it.flags & F_PONR) lines.push_back(T("Точка невозврата: после неё часть контента пропадёт.", "Point of no return: after it some content is lost."));
    if (it.who == 'L') lines.push_back(T("ТОЛЬКО ЛЮСИЯ — иначе уникальной награды не будет!", "LUCIA ONLY — otherwise the unique reward is lost!"));
    else if (it.who == 'J') lines.push_back(T("ТОЛЬКО ДЖЕЙСОН — иначе уникальной награды не будет!", "JASON ONLY — otherwise the unique reward is lost!"));
    const char* wn = sen(it.s_warn_en, it.s_warn);
    if (wn[0]) for (auto& l : wrap_text(wn, 60, 4)) lines.push_back(l);
    const char* wh = sen(it.s_where_en, it.s_where);
    if (wh[0]) for (auto& l : wrap_text(wh, 60, 2)) lines.push_back(l);
    push_toast(2, std::string(T("Доступна миссия: ", "Mission available: ")) + display_name(it), lines, 10.0, 0);
    if ((it.flags & (F_MISSABLE | F_PONR)) || it.who == 'L' || it.who == 'J' || wn[0]) story_warn_ponr(it);
}

static void poll_story(double dt) {
    if (!story::ready) {
        story::timer += dt;
        if (story::timer > 2.0) { story::timer = 0.0; init_story(); }
        return;
    }
    story::timer += dt;
    if (story::timer < 4.0) return;
    story::timer = 0.0;
    auto nodes = vise::story::active_nodes(g_host);
    if (!nodes || nodes->empty()) {
        story::active_titles.clear();
        g_story_active_text.clear();
        return;
    }
    std::unordered_set<int> seen_now;
    int max_now = -1;
    std::vector<std::string> titles;
    for (uint32_t node : *nodes) {
        auto it = story::hash_idx.find(node);
        if (it == story::hash_idx.end()) continue;
        int idx = it->second;
        const auto& m = vise::story::missions[idx];
        if (m.title && m.title[0]) titles.push_back(m.title);
        auto mit = story::item_by_idx.find(idx);
        if (mit != story::item_by_idx.end()) {
            seen_now.insert(idx);
            if (idx > max_now) max_now = idx;
        }
    }
    for (int idx : seen_now) {
        if (!story::active_seen.count(idx)) {
            auto mit = story::item_by_idx.find(idx);
            if (mit != story::item_by_idx.end() && !g_done[mit->second]) story_notify_available(item(mit->second));
        }
    }
    for (int idx : story::active_seen) {
        if (!seen_now.count(idx) && max_now > idx) {
            auto mit = story::item_by_idx.find(idx);
            if (mit != story::item_by_idx.end() && !g_done[mit->second]) {
                int id = mit->second;
                set_done(id, true);
                push_toast(2, std::string(T("Миссия пройдена: ", "Mission completed: ")) + display_name(item(id)),
                           {std::string(T("Глава ", "Chapter ")) + std::to_string((int)item(id).ch), T("Отмечено автоматически по сюжету", "Marked automatically by story progress")}, 8.0, 0);
            }
        }
    }
    story::active_seen = seen_now;
    int first = -1;
    for (int idx : seen_now) if (first < 0 || idx < first) first = idx;
    if (first != story::pos) {
        int prev = story::pos;
        story::pos = first;
        log_line("story: " + std::to_string(nodes->size()) + " active node(s), " + std::to_string(titles.size()) +
                 " matched to checklist missions, first index " + std::to_string(first) + " (was " + std::to_string(prev) + ")");
    }
    story::active_titles = titles;
    g_story_active_text.clear();
    for (size_t i = 0; i < titles.size() && i < 3; i++) { if (i) g_story_active_text += ", "; g_story_active_text += titles[i]; }
    if (titles.size() > 3) g_story_active_text += " …";
}

// ---------------------------------------------------------------------------
// рядом находки — ГЛОБАЛЬНЫЙ скан (все вкладки, кроме «Миссий»), а не только открытая
// ---------------------------------------------------------------------------
static std::vector<uint16_t> g_near_ids;
static size_t near_cursor = 0;
static std::unordered_map<int, double> near_notified;
static const double NEAR_CD = 60.0;

static float near_radius(int tab) {
    switch (tab) {
        case 2: return 20.0f;   // оружие
        case 3: return 26.0f;   // транспорт
        case 4: return 32.0f;   // животные
        case 5: return 15.0f;   // коллекции (карточки, фламинго и т.д.)
        case 6: return 24.0f;   // ограбления
        case 9: return 12.0f;   // одежда
        default: return 20.0f;  // спортзалы / испытания / прочее
    }
}

static void near_build() {
    g_near_ids.clear();
    g_near_ids.reserve(4096);
    for (int id = 1; id <= CD_TOTAL; id++) {
        const CDItem& it = item(id);
        if (it.flags & 0x80) continue;
        if (it.tabi < 1 || it.tabi > TABS_N) continue;
        if (it.tabi == 1) continue;              // миссии — отдельно (mission_warn_step)
        if (it.x == 0 && it.y == 0) continue;    // без координат подсказать нечего
        g_near_ids.push_back((uint16_t)id);
    }
    log_line("nearby: candidates " + std::to_string(g_near_ids.size()));
}

static void scan_nearby() {
    if (!g_player_has) return;
    static bool built = false;
    if (!built) { built = true; near_build(); }
    size_t n = g_near_ids.size();
    if (n == 0) return;
    const int CHUNK = 96;                  // кандидатов за один тик
    double now = now_sec();
    for (int k = 0; k < CHUNK; k++) {
        if (near_cursor >= n) near_cursor = 0;
        int id = g_near_ids[near_cursor++];
        const CDItem& it = item(id);
        if (g_done[id]) continue;
        auto nt = near_notified.find(id);
        if (nt != near_notified.end() && (now - nt->second) < NEAR_CD) continue;
        float dx = it.x - g_px, dy = it.y - g_py;
        float d2 = dx * dx + dy * dy;
        float rad = near_radius(it.tabi);
        if (d2 > rad * rad) continue;
        near_notified[id] = now;
        int tab = it.tabi;
        std::vector<std::string> tl;
        if (it.flags & F_MISSABLE) tl.push_back(T("ПРОПУСКАЕМОЕ: заберите сейчас, иначе пропадёт!", "MISSABLE: grab it now or it is gone!"));
        if (it.flags & F_PONR) tl.push_back(T("ТОЧКА НЕВОЗВРАТА: после неё можно потерять часть контента!", "POINT OF NO RETURN: after it some content can be lost!"));
        tl.push_back(std::string(T("Категория: ", "Category: ")) + tab_title(tab) + " · " + group_label(tab, sstr(it.s_grp)));
        tl.push_back(std::string(T("Оригинал: ", "Original: ")) + sstr(it.s_name));
        {
            char cb[96];
            snprintf(cb, sizeof cb, "%s: %.0f, %.0f", T("Координаты", "Coords"), it.x, it.y);
            tl.push_back(cb);
            snprintf(cb, sizeof cb, "%s: %.0f %s", T("Расстояние", "Distance"), std::sqrt(d2), T("м", "m"));
            tl.push_back(cb);
        }
        int near_cat = (tab == 3) ? 6 : (tab == 4) ? 7 : 8;   // nearby_veh / nearby_ani / nearby_other
        std::string title = std::string(it.approx ? T("Рядом (примерный район): ", "Nearby (approx. area): ")
                                                  : T("Рядом находка: ", "Nearby find: ")) + display_name(it);
        push_toast(2, title, tl, 8.0, near_cat);
    }
}

// ---------------------------------------------------------------------------
// предупреждения о миссиях (радиус 70 м)
// ---------------------------------------------------------------------------
static double mw_timer = 0.0;
static std::vector<int> mw_list;
static std::unordered_map<int, double> mw_cd;

static void mission_warning(const CDItem& it) {
    std::vector<std::string> lines;
    if (it.who == 'L') lines.push_back(T("ТОЛЬКО ЛЮСИЯ — иначе уникальной награды не будет!", "LUCIA ONLY — otherwise the unique reward is lost!"));
    if (it.who == 'J') lines.push_back(T("ТОЛЬКО ДЖЕЙСОН — иначе уникальной награды не будет!", "JASON ONLY — otherwise the unique reward is lost!"));
    if (it.flags & F_PONR) lines.push_back(T("Точка невозврата: после старта часть контента пропадёт.", "Point of no return: after the start some content is lost."));
    const char* wn = sen(it.s_warn_en, it.s_warn);
    if (wn[0]) for (auto& l : wrap_text(wn, 60, 5)) lines.push_back(l);
    if (it.ux != 0 || it.uy != 0) lines.push_back(T("Координаты предмета — в карточке (F3, Миссии, «+») и кнопка GPS.", "Item coords are in the card (F3, Missions, «+») plus the GPS button."));
    std::string title = std::string(T("Миссия: ", "Mission: ")) + display_name(it);
    if (it.who == 'L') title += T(" · ТОЛЬКО ЛЮСИЯ", " · LUCIA ONLY");
    else if (it.who == 'J') title += T(" · ТОЛЬКО ДЖЕЙСОН", " · JASON ONLY");
    push_toast(1, title, lines, 14.0, 0);
    if (g_gu_ok && g_gu.available) {
        g_gu.notice_show(g_gu.ctx, 1, title.c_str(), T("Прочитайте предупреждение: награда может пропасть (F3)", "Read the warning: the reward can be lost (F3)"), 0, 8.0f, nullptr, 0, nullptr);
    }
}

// Дополнительные предупреждения (события вне базы; id-ов не меняем).
struct ExtraNote { const char* name; const char* warn; const char* name_en; const char* warn_en; float x, y; };
static const ExtraNote EXTRA_NOTES[] = {
    {"Пьяный Джимми (шляпа капитана)",
     "Рандом-событие 1 главы (Key Lento, у The Rusty Anchor / The Cheeky Mutineer; часто 2:00–4:00). "
     "Откажись платить $5, иди за Джимми: когда он отвернётся — забери Bullhead Speargun с земли. "
     "Дойди до его лодки: забери белую шляпу капитана (уникальная — надень и «Сохранить найденный головной убор» в гардеробе). "
     "Не вези его домой — тогда не получишь ничего.",
     "Drunk Jimmy (captain's hat)",
     "Chapter 1 random event (Key Lento, near The Rusty Anchor / The Cheeky Mutineer; often 2:00–4:00). "
     "Refuse to pay $5 and follow Jimmy: when he turns away, pick up the Bullhead Speargun from the ground. "
     "Reach his boat: take the white captain's hat (unique — wear it and press “Save found headwear” in the wardrobe). "
     "Don't drive him home — you'll get nothing.",
     -2250.0f, -5275.0f},
    {"The Gentrifier — маска лучадора (Хэмлет)",
     "Случайное событие: задний двор-ринг в Хэмлете. Стучи в дверь трейлера, пока не выйдет The Gentrifier; "
     "увернись от его захватов и прыжка с канатов, выруби — маска лучадора (Navy, Red & Silver) лежит в трейлере.",
     "The Gentrifier — luchador mask (Hamlet)",
     "Random event: backyard ring in Hamlet. Knock on the trailer door until The Gentrifier comes out; "
     "dodge his grabs and rope jump, knock him out — the luchador mask (Navy, Red & Silver) is in the trailer.",
     -2820.0f, -3350.0f},
};
static std::unordered_map<int, double> extra_cd;

static void mission_warn_step(double dt) {
    if (!g_player_has) return;
    mw_timer += dt;
    if (mw_timer < 1.0) return;
    mw_timer = 0.0;
    if (mw_list.empty()) {
        int f = tab_first(1), c = tab_count(1);
        for (int id = f; id < f + c; id++) {
            const CDItem& it = item(id);
            if (sstr(it.s_warn)[0] || it.who == 'L' || it.who == 'J') mw_list.push_back(id);
        }
    }
    double now = now_sec();
    for (int id : mw_list) {
        const CDItem& it = item(id);
        if (g_done[id] || (it.x == 0 && it.y == 0)) continue;
        float dx = it.x - g_px, dy = it.y - g_py;
        if (dx * dx + dy * dy <= 120.0f * 120.0f) {
            auto cd = mw_cd.find(id);
            if (cd == mw_cd.end() || now - cd->second > 240.0) {
                mw_cd[id] = now;
                mission_warning(it);
            }
        }
    }
    for (int k = 0; k < (int)(sizeof EXTRA_NOTES / sizeof *EXTRA_NOTES); k++) {
        const ExtraNote& en = EXTRA_NOTES[k];
        float dx = en.x - g_px, dy = en.y - g_py;
        if (dx * dx + dy * dy > 70.0f * 70.0f) continue;
        auto cd = extra_cd.find(k);
        if (cd != extra_cd.end() && now - cd->second <= 300.0) continue;
        extra_cd[k] = now;
        const char* en_name = g_ui.lang_en ? en.name_en : en.name;
        const char* en_warn = g_ui.lang_en ? en.warn_en : en.warn;
        std::vector<std::string> lines;
        for (auto& l : wrap_text(en_warn, 62, 6)) lines.push_back(l);
        push_toast(1, std::string(T("Событие: ", "Event: ")) + en_name, lines, 16.0, 0);
        if (g_gu_ok && g_gu.available) {
            g_gu.notice_show(g_gu.ctx, 1, en_name, T("Событие 1 главы: заберите шляпу капитана (F3 — подробности)", "Chapter 1 event: grab the captain's hat (F3 for details)"), 0, 8.0f, nullptr, 0, nullptr);
        }
    }
}

// ---------------------------------------------------------------------------
// ограбления по статам
// ---------------------------------------------------------------------------
static int rob_tab = 0;
static uint32_t rob_stat_hash[4] = {};
static int32_t rob_tot[4] = {};
static double rob_timer = 1.2;
static bool rob_init_logged = false;
static const char* ROB_NAMES[4] = {"RobUniqueHold", "RobbedSafesUnique", "RobbedTillsUnique", "RobbedVaultsUnique"};

static int tab_by_code(const char* code) {
    for (int t = 1; t <= TABS_N; t++) {
        if (CD_TABS[t - 1].s_code && strcmp(sstr(CD_TABS[t - 1].s_code), code) == 0) return t;
    }
    return 0;
}

static void robbery_stat_scan(double dt) {
    if (!rob_tab) {
        for (int t = 1; t <= TABS_N; t++) if (strcmp(sstr(CD_TABS[t - 1].s_code), "robberies") == 0) rob_tab = t;
        for (int i = 0; i < 4; i++) rob_stat_hash[i] = joaat(ROB_NAMES[i]);
    }
    if (!rob_tab) return;
    rob_timer += dt;
    if (rob_timer < 1.2) return;
    rob_timer = 0.0;
    uint32_t scope = joaat("Story000");
    int32_t cur[4]; bool got = false;
    for (int i = 0; i < 4; i++) {
        int32_t v;
        if (stat_get_int(rob_stat_hash[i], 0, scope, v)) { cur[i] = v; got = true; } else cur[i] = 0;
    }
    if (!got) return;
    if (!rob_init_logged) {
        rob_init_logged = true;
        char b[160];
        snprintf(b, sizeof b, "robbery: init RobUniqueHold=%d Safes=%d Tills=%d Vaults=%d", cur[0], cur[1], cur[2], cur[3]);
        log_line(b);
    }
    static bool prev_ok = false;
    if (!prev_ok) { for (int i = 0; i < 4; i++) rob_tot[i] = cur[i]; prev_ok = true; return; }
    bool g_all = cur[0] > rob_tot[0], g_safes = cur[1] > rob_tot[1], g_tills = cur[2] > rob_tot[2], g_vaults = cur[3] > rob_tot[3];
    for (int i = 0; i < 4; i++) rob_tot[i] = cur[i];
    if (!(g_all || g_safes || g_tills || g_vaults)) return;
    if (!g_player_has) return;
    int fst = tab_first(rob_tab), cnt = tab_count(rob_tab);
    int best = 0; double best_d2 = 0;
    for (int id = fst; id < fst + cnt; id++) {
        const CDItem& it = item(id);
        if (g_done[id] || (it.x == 0 && it.y == 0)) continue;
        double dx = it.x - g_px, dy = it.y - g_py, d2 = dx * dx + dy * dy;
        if (d2 <= 62500.0 && (!best || d2 < best_d2)) { best = id; best_d2 = d2; }
    }
    if (!best) return;
    set_done(best, true);
    // подзадачи по виду добычи
    const CDItem& bi = item(best);
    int subs_n = 0;
    for (int si = 1; si <= bi.subs_n; si++) {
        const char* nm = sstr(CD_SUB_STR[bi.subs_first + si - 1]);
        bool hit = g_all || (g_tills && (strstr(nm, "асса") || strstr(nm, "итрин"))) || (g_safes && strstr(nm, "ейф")) || (g_vaults && strstr(nm, "ранилищ"));
        if (hit && !g_sub[bi.subs_first + si - 1]) { set_sub(best, si, true); subs_n++; }
    }
    push_toast(2, std::string(T("Автоотмечено (ограбление): ", "Auto-marked (robbery): ")) + display_name(bi), {T("Игра засчитала рост стата Rob*", "Game counted a Rob* stat increase")}, 7.0, 5);
}

// ---------------------------------------------------------------------------
// испытания / спортзалы / коллекции — правила по статам
// ---------------------------------------------------------------------------
struct ActRule {
    const char* b; const char* i; const char* s; const char* tab; // grp: список групп через '|' ("", все)
    const char* grp; float rad;
    uint32_t bh, ih, sh;
    std::vector<int> items;
    int32_t prev; bool has_prev;
    int cat = 10;               // категория уведомлений (оружие 1, коллекции 2, транспорт 4, прочее 10)
};

static std::vector<ActRule> g_rules;
static bool act_ready = false;
static double act_timer = 1.6;
static uint32_t g_scope_story = 0;

static void act_init() {
    if (act_ready) return;
    act_ready = true;
    g_scope_story = joaat("Story000");
    g_rules = {
        {"UniqueStuntsCompleted", "TotalStunts", nullptr, "activities", "t_stunt", 300},
        {"ParTimesCompleted", "BaseJumps", nullptr, "activities", "t_basejump", 300},
        {"NumGoldMedals", "RaceChallenges", nullptr, "activities", "t_racechal", 300},
        {"DroneRacesRoutesCompleted", nullptr, nullptr, "activities", "t_drone", 300},
        {"TablesCompleted", "Pool", nullptr, "activities", "t_pool", 300},
        {"GolfCoursesCompleted", nullptr, nullptr, "activities", "t_minigolf", 300},
        {"UniqueRacesWon", nullptr, nullptr, "activities", "t_race", 300},
        {"HuntingSetsCompleted", nullptr, nullptr, "activities", "t_hunting", 300},
        {"ShootingRangeGoldMedals", nullptr, nullptr, "activities", "t_range", 300},
        {"NumWorkoutsCompleted", nullptr, nullptr, "gyms", "", 300},
        {"NumArcadeGameTypesStarted", nullptr, "ArcadeGameAny", "activities", "t_arcade", 300},
        {"UniqueCaught", "Fish", nullptr, "activities", "t_fishing", 300},
        {"KitsCollected", "Weapon", nullptr, "weapons", "w_unique", 150},
        {"KitsCollected", "Vehicle", nullptr, "vehicles", "v_standout", 200},
        {"DestructiblePinkFlamingos", nullptr, "Found", "collections", "c_flamingo", 300},
        {"BooksAndMagazines", nullptr, "Found", "collections", "c_mag|c_comics|c_bookswap", 300},
        {"UniqueMeditations", nullptr, "Story000", "collections", "c_medit", 300},
        {"MusicMixSets", nullptr, "CompleteSetsFound", "collections", "c_playlist", 300},
        {"styles", nullptr, "Found", "collections", "c_stylemag", 300},
        {"PhotoOpsExConsUnderwaterDiscoveries", nullptr, "Found", "collections", "c_underwater", 300},
    };
    for (auto& r : g_rules) {
        r.bh = joaat(r.b);
        r.ih = r.i ? joaat(r.i) : 0;
        r.sh = r.s ? joaat(r.s) : g_scope_story;
        r.prev = 0; r.has_prev = false;
        if (strcmp(r.tab, "weapons") == 0) r.cat = 1;
        else if (strcmp(r.tab, "vehicles") == 0) r.cat = 4;
        else if (strcmp(r.tab, "collections") == 0) r.cat = 2;
        else r.cat = 10;
        int tb = tab_by_code(r.tab);
        if (!tb) continue;
        int f = tab_first(tb), c = tab_count(tb);
        for (int id = f; id < f + c; id++) {
            const CDItem& it = item(id);
            if (!r.grp[0]) { r.items.push_back(id); continue; }
            // сравнить с любой из групп через '|'
            std::string gl = r.grp, code = sstr(it.s_grp);
            size_t p = 0;
            while (p <= gl.size()) {
                size_t q = gl.find('|', p);
                if (q == std::string::npos) q = gl.size();
                if (gl.compare(p, q - p, code) == 0) { r.items.push_back(id); break; }
                p = q + 1;
            }
        }
    }
    log_line("act: init rule set (" + std::to_string(g_rules.size()) + " rules)");
}

static void act_scan(double dt) {
    if (!act_ready) act_init();
    act_timer += dt;
    if (act_timer < 1.6) return;
    act_timer = 0.0;
    int init_done = 0;
    for (auto& r : g_rules) {
        int32_t v;
        if (!stat_get_int(r.bh, r.ih, r.sh, v)) continue;
        if (!r.has_prev) {
            r.prev = v; r.has_prev = true; init_done++;
            if (strcmp(r.b, "KitsCollected") == 0) {
                log_line(std::string("act: ") + r.b + "/" + (r.i ? r.i : "?") + " = " + std::to_string(v));
            }
            continue;
        }
        if (v > r.prev) {
            int32_t d = v - r.prev; r.prev = v;
            // отметить ближайший неотмеченный пункт из r.items в радиусе rad
            if (!g_player_has) continue;
            float rad_sq = r.rad * r.rad;
            int best = 0; double best_d2 = 0;
            for (int id : r.items) {
                const CDItem& it = item(id);
                if (g_done[id] || (it.x == 0 && it.y == 0)) continue;
                double dx = it.x - g_px, dy = it.y - g_py, d2 = dx * dx + dy * dy;
                if (d2 <= rad_sq && (!best || d2 < best_d2)) { best = id; best_d2 = d2; }
            }
            if (!best) { log_line(std::string("act: ") + r.b + " +" + std::to_string(d) + " — рядом нет неотмеченного пункта"); continue; }
            set_done(best, true);
            char buf[256];
            snprintf(buf, sizeof buf, "act: autodetect '%s' id=%d d=%dm grow=%s+%d", sstr(item(best).s_name), best,
                      (int)std::sqrt(best_d2), r.b, (int)d);
            log_line(buf);
            push_toast(2, std::string(T("Автоотмечено: ", "Auto-marked: ")) + display_name(item(best)),
                       {std::string(T("Стат: ", "Stat: ")) + r.b + " +" + std::to_string(d)}, 7.0, r.cat);
        } else if (v < r.prev) {
            r.prev = v;
        }
    }
}

// ---------------------------------------------------------------------------
// гардероб (VISE::_WARDROBE_*)
// ---------------------------------------------------------------------------
static std::unordered_map<uint32_t, uint16_t> g_clo_map;
static bool g_clo_ready = false;
static double wd_timer = 3.0, wd_mark_t = 0.0;
static std::vector<int> wd_queue;
static bool wd_logged = false;

static void wardrobe_scan_step(double dt) {
    if (!g_clo_ready) {
        g_clo_map.reserve(CD_CLO_KEYS_N * 2);
        for (int i = 0; i < CD_CLO_KEYS_N; i++) g_clo_map[CD_CLO_KEYS[i].hash] = (uint16_t)canon(CD_CLO_KEYS[i].id);
        g_clo_ready = true;
    }
    wd_timer += dt;
    if (wd_timer >= 3.0 && wd_queue.empty()) {
        wd_timer = 0.0;
        auto n = vise::wardrobe::item_count(g_host, 0u);
        if (n.has_value()) {
            if (!wd_logged) { wd_logged = true; log_line("wardrobe: предметов в гардеробе " + std::to_string(*n)); }
            int found = 0;
            for (uint32_t i = 0; i < *n; i++) {
                auto h = vise::wardrobe::get_item(g_host, 0u, i);
                if (!h.has_value()) continue;
                auto it = g_clo_map.find(*h);
                if (it != g_clo_map.end() && !g_done[it->second]) { wd_queue.push_back(it->second); found++; }
            }
            if (found > 0) log_line("wardrobe: куплено и не отмечено — " + std::to_string(found) + " шт., отмечаю…");
        }
    }
    if (!wd_queue.empty()) {
        wd_mark_t += dt;
        if (wd_mark_t >= 0.15) {
            wd_mark_t = 0.0;
            int id = wd_queue.front(); wd_queue.erase(wd_queue.begin());
            if (id && !g_done[id]) set_done(id, true);
            if (wd_queue.empty()) push_toast(2, T("Гардероб: покупки отмечены", "Wardrobe: purchases marked"), {T("Автоотметка по гардеробу", "Auto-marked from the wardrobe")}, 6.0, 9);
        }
    }
}

// ---------------------------------------------------------------------------
// оружие: скан HAS_PED_GOT_WEAPON + событие checklist:weapon
// ---------------------------------------------------------------------------
static std::unordered_map<uint32_t, uint16_t> g_wkey_map;
static double wscan_timer = 0.4;
static int wscan_idx = 0;
static const int WSCAN_CHUNK = 6;

void autodetect_weapon_key(uint32_t key, const char* name) {
    auto it = g_wkey_map.find(key);
    if (it == g_wkey_map.end()) return;
    int id = it->second;
    if (g_done[id]) return;
    set_done(id, true);
    char buf[200];
    snprintf(buf, sizeof buf, "autodetect: weapon '%s' id=%d key=0x%08X (%s)", sstr(item(id).s_name), id, key, name ? name : "");
    log_line(buf);
    push_toast(2, std::string(T("Автоотмечено: ", "Auto-marked: ")) + display_name(item(id)), {T("Оружие есть в инвентаре", "Weapon is in the inventory")}, 5.0, 1);
}

static void weapon_scan_step(double dt) {
    wscan_timer += dt;
    if (wscan_timer < 0.4) return;
    wscan_timer = 0.0;
    if (!g_native_ok || !g_player_has || CD_WKEYS_N == 0) return;
    if (g_wkey_map.empty()) for (int i = 0; i < CD_WKEYS_N; i++) g_wkey_map[CD_WKEYS[i].hash] = CD_WKEYS[i].id;
    for (int k = 0; k < WSCAN_CHUNK; k++) {
        if (wscan_idx >= CD_WKEYS_N) wscan_idx = 0;
        uint32_t key = CD_WKEYS[wscan_idx++].hash;
        vise::NativeCall nc{};
        nc.push_handle(g_ped);
        nc.push_u32(key);
        nc.push_i32(0);
        nc.push_bool(true);
        if (g_host.invoke_native(nhash("WEAPON::HAS_PED_GOT_WEAPON"), nc) == VISE_OK) {
            if (nc.return_bool()) autodetect_weapon_key(key, nullptr);
        }
    }
}

// ---------------------------------------------------------------------------
// коллектаблы
// ---------------------------------------------------------------------------
struct CatState { uint32_t hash; const char* code; const char* ru; const char* en; std::vector<uint32_t> hashes; std::vector<int> near_items; int32_t last; bool has_last; };
static std::vector<CatState> g_cats;
static const char* cat_name(const CatState& c) { return (g_ui.lang_en && c.en[0]) ? c.en : c.ru; }
static std::unordered_map<uint32_t, int> g_col_map;   // hash → id
static std::unordered_map<uint32_t, int> g_col_cat;   // hash → cat index
static double cby_timer = 2.0;
struct CbyQueue { int cat; int idx; bool on; };
static CbyQueue cby_q{-1, 0, false};

static void collectable_init() {
    if (!g_cats.empty()) return;
    g_cats.resize(CD_CATS_N);
    for (int i = 0; i < CD_CATS_N; i++) {
        g_cats[i].hash = CD_CATS[i].hash;
        g_cats[i].code = sstr(CD_CATS[i].s_code);
        g_cats[i].ru = sstr(CD_CATS[i].s_ru);
        g_cats[i].en = sstr(CD_CATS[i].s_en);
        g_cats[i].last = 0; g_cats[i].has_last = false;
    }
    for (int i = 0; i < CD_COLITEMS_N; i++) {
        const CDColItem& r = CD_COLITEMS[i];
        g_col_map[r.hash] = r.id;
        g_col_cat[r.hash] = r.cat;
        g_cats[r.cat].hashes.push_back(r.hash);
    }
    // категории без пер-пунктовых хешей: пункты с grp "c_<code>" во вкладке collections
    int tb = tab_by_code("collections");
    if (tb) {
        int f = tab_first(tb), c = tab_count(tb);
        for (auto& cat : g_cats) {
            if (!cat.hashes.empty()) continue;
            std::string want = std::string("c_") + cat.code;
            for (int id = f; id < f + c; id++) if (want == sstr(item(id).s_grp)) cat.near_items.push_back(id);
        }
    }
}

static void autodetect_collectible(uint32_t h) {
    auto it = g_col_map.find(h);
    if (it == g_col_map.end()) return;
    int id = it->second;
    if (g_done[id]) return;
    set_done(id, true);
    const CatState* cat = nullptr;
    auto ci = g_col_cat.find(h);
    if (ci != g_col_cat.end()) cat = &g_cats[ci->second];
    char buf[220];
    snprintf(buf, sizeof buf, "autodetect: collectible '%s' id=%d hash=0x%08X cat=%s", sstr(item(id).s_name), id, h, cat ? cat->code : "?");
    log_line(buf);
    push_toast(2, std::string(T("Автоотмечено: ", "Auto-marked: ")) + display_name(item(id)), {std::string(T("Коллектабл найден в игре — ", "Collectible found in game — ")) + std::string(cat ? cat_name(*cat) : T("коллекция", "collectible"))}, 5.0, 2);
}

static void cby_mark_near(CatState& cat, int delta) {
    if (cat.near_items.empty() || !g_player_has) return;
    int best = 0; double best_d2 = 0;
    for (int id : cat.near_items) {
        const CDItem& it = item(id);
        if (g_done[id] || (it.x == 0 && it.y == 0)) continue;
        double dx = it.x - g_px, dy = it.y - g_py, d2 = dx * dx + dy * dy;
        if (d2 <= 40000.0 && (!best || d2 < best_d2)) { best = id; best_d2 = d2; }
    }
    if (!best) return;
    set_done(best, true);
    push_toast(2, std::string(T("Автоотмечено: ", "Auto-marked: ")) + display_name(item(best)), {std::string(T("Найден в игре — ", "Found in game — ")) + std::string(cat_name(cat))}, 6.0, 2);
}

static void collectable_scan_step(double dt) {
    if (CD_CATS_N == 0) return;
    collectable_init();
    cby_timer += dt;
    if (cby_q.on) {
        if (cby_timer < 0.12) return;
        cby_timer = 0.0;
        CatState& cat = g_cats[cby_q.cat];
        int n = (int)cat.hashes.size();
        int last = std::min(cby_q.idx + 11, n);
        for (int k = cby_q.idx; k < last; k++) {
            uint32_t h = cat.hashes[k];
            vise::NativeCall nc{};
            nc.push_u32(h);
            if (g_host.invoke_native(nhash("COLLECTABLE::_COLLECTABLE_GET_NUM_FOUND"), nc) == VISE_OK) {
                if (nc.return_i32() > 0) autodetect_collectible(h);
            }
        }
        cby_q.idx = last;
        if (cby_q.idx >= n) {
            vise::NativeCall nc{};
            nc.push_u32(cat.hash); nc.push_u32(0);
            if (g_host.invoke_native(nhash("COLLECTABLE::_COLLECTABLE_CATEGORY_GET_NUM_FOUND"), nc) == VISE_OK) {
                cat.last = nc.return_i32(); cat.has_last = true;
            }
            cby_q.on = false;
            cby_timer = 2.0;
        }
        return;
    }
    if (cby_timer < 2.0) return;
    cby_timer = 0.0;
    for (int i = 0; i < (int)g_cats.size(); i++) {
        CatState& cat = g_cats[i];
        vise::NativeCall nc{};
        nc.push_u32(cat.hash); nc.push_u32(0);
        if (g_host.invoke_native(nhash("COLLECTABLE::_COLLECTABLE_CATEGORY_GET_NUM_FOUND"), nc) != VISE_OK) continue;
        int32_t cnt = nc.return_i32();
        if (cat.hashes.empty()) {
            if (!cat.has_last) { cat.last = cnt; cat.has_last = true; }
            else if (cnt > cat.last) { int d = cnt - cat.last; cat.last = cnt; cby_mark_near(cat, d); }
        } else if (!cat.has_last || cnt > cat.last) {
            cat.has_last = true; cat.last = cnt;   // при первом чтении просто запомнить
            if (cnt > 0) {
                cby_q.cat = i; cby_q.idx = 0; cby_q.on = true;
                log_line("collectables: " + std::string(cat.code) + " (" + std::to_string(cnt) + "), скан " + std::to_string(cat.hashes.size()) + " шт.");
                break;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// животные / транспорт «изучено» (Studied)
// ---------------------------------------------------------------------------
static std::unordered_map<uint32_t, std::pair<int, char>> g_disc_map;   // hash → (id, kind 'a'/'v')
static std::vector<std::pair<uint32_t, double>> g_disc_hist;
static double g_disc_last_hash = 0;
static double g_disc_pending_a = 0, g_disc_pending_v = 0;
static double g_disc_timer = 1.5;
static bool g_disc_inited = false;

static void disc_init() {
    if (g_disc_inited) return;
    g_disc_inited = true;
    for (int i = 0; i < CD_DISC_A_N; i++) g_disc_map[CD_DISC_A[i].hash] = {CD_DISC_A[i].id, 'a'};
    for (int i = 0; i < CD_DISC_V_N; i++) g_disc_map[CD_DISC_V[i].hash] = {CD_DISC_V[i].id, 'v'};
}

static bool disc_target_hash(uint32_t& out) {
    alignas(8) uint8_t ent[16] = {0};
    vise::NativeCall nc{};
    nc.push_i32(0);
    nc.push_u64((uint64_t)(uintptr_t)ent);
    if (g_host.invoke_native(nhash("PLAYER::GET_PLAYER_TARGET_ENTITY"), nc) != VISE_OK) return false;
    if (!nc.return_bool()) return false;
    bool nz = false;
    for (int i = 0; i < 16; i++) if (ent[i]) { nz = true; break; }
    if (!nz) return false;
    vise::NativeHandle h{};
    memcpy(&h.lo, ent, 8);
    memcpy(&h.hi, ent + 8, 8);
    uint32_t type = 0;
    vise::NativeCall nc2{};
    nc2.push_handle(h);
    nc2.push_u64((uint64_t)(uintptr_t)&type);
    if (g_host.invoke_native(nhash("PLAYER::GET_DISCOVERABLE_NAME_HASH_AND_TYPE_FOR_ENTITY"), nc2) != VISE_OK) return false;
    out = nc2.return_u32();
    return true;
}

static bool disc_resolve(char kind) {
    for (int i = (int)g_disc_hist.size() - 1; i >= 0; i--) {
        auto it = g_disc_map.find((uint32_t)g_disc_hist[i].first);
        if (it == g_disc_map.end() || it->second.second != kind) continue;
        int id = it->second.first;
        if (g_done[id]) continue;
        set_done(id, true);
        push_toast(2, std::string(T("Автоотмечено: ", "Auto-marked: ")) + display_name(item(id)),
                   {kind == 'a' ? T("Животное изучено (бинокль / прицел)", "Animal studied (binoculars / scope)") : T("Транспорт просканирован (WAiNK)", "Vehicle scanned (WAiNK)")}, 5.0, kind == 'a' ? 3 : 4);
        log_line(std::string("autodetect: ") + (kind == 'a' ? "animal " : "vehicle ") + sstr(item(id).s_name) + " id=" + std::to_string(id));
        return true;
    }
    return false;
}

static void disc_recount() {
    g_disc_marked_a = 0; g_disc_marked_v = 0;
    for (int i = 0; i < CD_DISC_A_N; i++) if (g_done[CD_DISC_A[i].id]) g_disc_marked_a++;
    for (int i = 0; i < CD_DISC_V_N; i++) if (g_done[CD_DISC_V[i].id]) g_disc_marked_v++;
}

static void disc_scan_step(double dt) {
    if (CD_DISC_A_N == 0 && CD_DISC_V_N == 0) return;
    disc_init();
    if (g_disc_pending_a > 0) { g_disc_pending_a -= dt; if (disc_resolve('a')) g_disc_pending_a = 0; }
    if (g_disc_pending_v > 0) { g_disc_pending_v -= dt; if (disc_resolve('v')) g_disc_pending_v = 0; }
    g_disc_timer += dt;
    if (g_disc_timer < 0.3) return;
    g_disc_timer = 0.0;
    uint32_t h = 0;
    if (disc_target_hash(h) && (double)h != g_disc_last_hash) {
        g_disc_last_hash = (double)h;
        g_disc_hist.push_back({h, now_sec()});
        if (g_disc_hist.size() > 12) g_disc_hist.erase(g_disc_hist.begin());
    }
    disc_recount();
    int32_t ca = 0, cv = 0;
    uint32_t hs = joaat("Studied"), ha = joaat("Animals"), hv = joaat("VehiclesBaseOnly");
    if (stat_get_int(hs, ha, g_scope_story, ca)) {
        if (g_disc_prev_a < 0) { g_disc_prev_a = ca; log_line("discover: init Studied/Animals=" + std::to_string(ca)); }
        else if (ca > g_disc_prev_a) { g_disc_pending_a = 4.0; log_line("discover: Studied/Animals " + std::to_string(g_disc_prev_a) + " -> " + std::to_string(ca)); g_disc_prev_a = ca; }
        else g_disc_prev_a = ca;
    }
    if (stat_get_int(hs, hv, g_scope_story, cv)) {
        if (g_disc_prev_v < 0) { g_disc_prev_v = cv; log_line("discover: init Studied/VehiclesBaseOnly=" + std::to_string(cv)); }
        else if (cv > g_disc_prev_v) { g_disc_pending_v = 4.0; log_line("discover: Studied/VehiclesBaseOnly " + std::to_string(g_disc_prev_v) + " -> " + std::to_string(cv)); g_disc_prev_v = cv; }
        else g_disc_prev_v = cv;
    }
}

// ---------------------------------------------------------------------------
// синк с сейвом: %LOCALAPPDATA%\VISE\custom_menu_cmd.json (SYNC1|a=…|v=…|c=…|m=…|h=…)
// h= — пройденные челленджи (сейв-блок Challenges 3000010d; id вкладки «Испытания» 3022..3101)
// ---------------------------------------------------------------------------
static double sync_timer = 0.0;
static std::string sync_seen;

static std::string sync_payload_path() {
    static std::string path;
    if (path.empty()) {
        char buf[MAX_PATH]; DWORD n = GetEnvironmentVariableA("LOCALAPPDATA", buf, MAX_PATH);
        if (n && n < MAX_PATH) path = std::string(buf) + "\\VISE\\custom_menu_cmd.json";
    }
    return path;
}

static bool sync_read_payload(std::string& raw) {
    std::string path = sync_payload_path();
    if (path.empty()) return false;
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    raw.assign((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return raw.size() > 6 && raw.compare(0, 6, "SYNC1|") == 0;
}

struct SyncResult { int na = 0, nv = 0, nc = 0, nm = 0, nh = 0, ra = 0, rv = 0; };

// Разбирает SYNC1 и отмечает всё перечисленное (a/v/c/m/h). recon=true — дополнительно снимает
// лишние отметки животных/транспорта, которых НЕТ в списках сейва (v_standout не трогаем).
static SyncResult sync_apply(const std::string& raw, bool recon) {
    SyncResult res;
    std::unordered_set<int> sa, sv;
    size_t pos = 6;
    while (pos < raw.size()) {
        size_t bar = raw.find('|', pos);
        std::string part = raw.substr(pos, bar == std::string::npos ? std::string::npos : bar - pos);
        pos = (bar == std::string::npos) ? raw.size() : bar + 1;
        size_t eq = part.find('=');
        if (eq == std::string::npos) continue;
        std::string kind = part.substr(0, eq), list = part.substr(eq + 1);
        char k = kind.empty() ? '?' : kind[0];
        int cnt = 0;
        size_t i = 0;
        while (i < list.size()) {
            size_t comma = list.find(',', i);
            std::string tok = list.substr(i, comma == std::string::npos ? std::string::npos : comma - i);
            i = (comma == std::string::npos) ? list.size() : comma + 1;
            int id = atoi(tok.c_str());
            if (id >= 1 && id <= CD_TOTAL) {
                if (k == 'a') sa.insert(id); else if (k == 'v') sv.insert(id);
                if (!g_done[id]) { set_done(id, true); cnt++; }
            }
        }
        if (k == 'a') res.na += cnt; else if (k == 'v') res.nv += cnt; else if (k == 'm') res.nm += cnt;
        else if (k == 'h') res.nh += cnt; else res.nc += cnt;
    }
    if (recon) {
        int ta = tab_by_code("animals"), tv = tab_by_code("vehicles");
        if (ta) {
            int f = tab_first(ta), c = tab_count(ta);
            for (int id = f; id < f + c; id++)
                if (g_done[id] && !sa.count(id)) { set_done(id, false); res.ra++; }
        }
        if (tv) {
            int f = tab_first(tv), c = tab_count(tv);
            for (int id = f; id < f + c; id++) {
                if (!g_done[id] || sv.count(id)) continue;
                if (strcmp(sstr(item(id).s_grp), "v_standout") == 0) continue;   // standout — не из Studied
                set_done(id, false); res.rv++;
            }
        }
    }
    return res;
}

static void sync_poll_step(double dt) {
    if (g_blob_state != 1) return;
    sync_timer += dt;
    if (sync_timer < 0.4) return;
    sync_timer = 0.0;
    std::string raw;
    if (!sync_read_payload(raw)) return;
    if (raw == sync_seen) return;
    sync_seen = raw;
    static bool g_sync_recon = false;
    bool recon = !g_sync_recon && raw.find("a=") != std::string::npos;
    if (recon) g_sync_recon = true;
    SyncResult r = sync_apply(raw, recon);
    if (recon && (r.ra + r.rv > 0)) {
        log_line("сверка с сейвом: снято лишних отметок — животные " + std::to_string(r.ra) + ", транспорт " + std::to_string(r.rv));
        push_toast(0, T("Сверка с сейвом", "Save reconciliation"),
                   {std::string(T("Сняты отметки того, что в игре не изучено: животные ", "Cleared marks not studied in game: animals ")) +
                    std::to_string(r.ra) + T(", транспорт ", ", vehicles ") + std::to_string(r.rv)}, 9.0, -1);
    }
    log_line("sync: из сейва получено (+" + std::to_string(r.na) + " животных, +" + std::to_string(r.nv) +
             " транспорта, +" + std::to_string(r.nc) + " покупок, +" + std::to_string(r.nm) + " миссий, +" +
             std::to_string(r.nh) + " челленджей), ящик " + std::to_string(raw.size()) + " байт");
    if (r.na + r.nv + r.nc + r.nm + r.nh > 0) {
        push_toast(2, T("Синхронизация с сейвом", "Sync with save"),
                   {std::string(T("Отмечено: животные +", "Marked: animals +")) + std::to_string(r.na) + T(", транспорт +", ", vehicles +") + std::to_string(r.nv) +
                    T(", покупки +", ", purchases +") + std::to_string(r.nc) + T(", миссии +", ", missions +") + std::to_string(r.nm) +
                    T(", челленджи +", ", challenges +") + std::to_string(r.nh)}, 6.0, 9);
    }
}

// Кнопка «Синхронизировать с сейвом» в настройках: применить SYNC1 заново и полностью сверить —
// что в сейве есть, но не отмечено → отметить; что отмечено, но в сейве не изучено → снять.
void sync_with_save_manual() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    std::string raw;
    if (!sync_read_payload(raw)) {
        log_line("sync manual: нет payload");
        push_toast(1, T("Синхронизация с сейвом", "Sync with save"),
                   {T("Нет данных сейва: проверьте, что save_sync запущен и в игре есть сохранение.",
                      "No save data: make sure save_sync is running and the game has a save.")}, 9.0, 9);
        return;
    }
    sync_seen = raw;
    SyncResult r = sync_apply(raw, true);
    int added = r.na + r.nv + r.nc + r.nm + r.nh, removed = r.ra + r.rv;
    log_line("sync manual: добавлено " + std::to_string(added) + ", снято " + std::to_string(removed) +
             " (животные +" + std::to_string(r.na) + "/-" + std::to_string(r.ra) + ", транспорт +" + std::to_string(r.nv) + "/-" + std::to_string(r.rv) +
             ", покупки +" + std::to_string(r.nc) + ", миссии +" + std::to_string(r.nm) + ", челленджи +" + std::to_string(r.nh) + ")");
    push_toast(2, T("Синхронизация с сейвом", "Sync with save"),
               {std::string(T("Отмечено: +", "Marked: +")) + std::to_string(added) +
                T("  ·  снято лишних: ", "  ·  removed: ") + std::to_string(removed)}, 9.0, 9);
}

// ---------------------------------------------------------------------------
// GPS-вейпоинт
// ---------------------------------------------------------------------------
struct WpReq { bool on = false, clear = false, approx = false; float x = 0, y = 0; std::string title; };
static WpReq g_wp;

void request_waypoint(const CDItem& it) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (it.x == 0 && it.y == 0) { push_toast(0, T("Нет координат", "No coordinates"), {T("У этого пункта нет координат на карте.", "This item has no map coordinates.")}, 4.0, 9); return; }
    g_wp.on = true; g_wp.clear = false; g_wp.x = it.x; g_wp.y = it.y; g_wp.approx = it.approx != 0;
    g_wp.title = display_name(it);
    sfx("gps");
}

void request_waypoint_shop(const CDItem& it) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (CD_SHOPS_N == 0) { push_toast(0, T("Нет магазинов", "No shops"), {T("Координаты Ammu-Nation не загружены.", "Ammu-Nation coordinates are not loaded.")}, 4.0, 9); return; }
    float px = g_player_has ? g_px : 0.f, py = g_player_has ? g_py : 0.f;
    int best = 0; double bd = 0;
    for (int i = 0; i < CD_SHOPS_N; i++) {
        double dx = px - CD_SHOPS[i].x, dy = py - CD_SHOPS[i].y, d = dx * dx + dy * dy;
        if (i == 0 || d < bd) { bd = d; best = i; }
    }
    g_wp.on = true; g_wp.clear = false; g_wp.x = CD_SHOPS[best].x; g_wp.y = CD_SHOPS[best].y;
    g_wp.approx = false; g_wp.title = std::string(T("Ammu-Nation (ближайший) — ", "Ammu-Nation (nearest) — ")) + display_name(it);
    sfx("gps");
}

void request_waypoint_clear() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    g_wp.on = true; g_wp.clear = true;
}

static void apply_waypoint() {
    if (!g_wp.on) return;
    WpReq wp = g_wp; g_wp.on = false;
    if (!g_native_ok) { push_toast(1, T("GPS недоступен", "GPS unavailable"), {T("Нативы VISE не отвечают.", "VISE natives are not answering.")}, 4.0, 9); return; }
    if (wp.clear) {
        vise::NativeCall nc{};
        if (g_host.invoke_native(nhash("MAP::SET_WAYPOINT_OFF"), nc) == VISE_OK) {
            log_line("waypoint cleared");
            push_toast(0, T("Маршрут снят", "Waypoint cleared"), {}, 3.0, 9);
        }
        return;
    }
    vise::NativeCall nc{};
    nc.push_f32(wp.x); nc.push_f32(wp.y); nc.push_f32(0.0f); nc.push_i32(0);
    if (g_host.invoke_native(nhash("HUD::_SET_NEW_WAYPOINT_AT_COORD"), nc) == VISE_OK) {
        char buf[200];
        snprintf(buf, sizeof buf, "waypoint -> %s (%.1f, %.1f)", wp.title.c_str(), wp.x, wp.y);
        log_line(buf);
        push_toast(0, std::string(T("Маршрут установлен: ", "Waypoint set: ")) + wp.title,
                   {wp.approx ? T("Точка примерная (район)", "Point is approximate (area)")
                              : std::string(T("Координаты: ", "Coords: ")) + std::to_string((int)wp.x) + ", " + std::to_string((int)wp.y)}, 5.0, 9);
    } else {
        push_toast(1, T("Не удалось поставить маршрут", "Could not set waypoint"), {}, 5.0, 9);
    }
}

// ---------------------------------------------------------------------------
// проверка обновлений на GitHub (WinHTTP, фоновый поток)
// ---------------------------------------------------------------------------
static std::atomic<int> g_upd_state{0};        // 0 idle, 1 running, 2 up-to-date, 3 has update, 4 failed
static std::atomic<bool> g_upd_stop{false};
static std::mutex g_upd_m;
static std::string g_upd_remote;
static bool g_upd_toast_done = false;
static bool g_upd_manual = false;
static bool g_upd_manual_answered = false;
static double g_upd_start_delay = 0.0;
static bool g_upd_started = false;
static bool g_upd_ok_logged = false;

int update_check_state() { return g_upd_state.load(); }

std::string update_latest_version() {
    std::lock_guard<std::mutex> lk(g_upd_m);
    return g_upd_remote;
}

bool update_badge_visible() {
    if (g_upd_state.load() != 3) return false;
    return g_ui.notif_master && g_ui.notif[11];
}

static void parse_ver3(const std::string& s, int out[3]) {
    out[0] = out[1] = out[2] = 0;
    int idx = 0; long cur = 0; bool has = false;
    for (char c : s) {
        if (c >= '0' && c <= '9') { cur = cur * 10 + (c - '0'); has = true; }
        else if (c == '.') { if (idx < 3) out[idx++] = (int)cur; cur = 0; has = false; }
        else { if (has && idx < 3) out[idx++] = (int)cur; has = false; cur = 0; if (idx > 0) break; }
    }
    if (has && idx < 3) out[idx] = (int)cur;
}

static bool version_is_newer(const std::string& remote, const std::string& cur) {
    int a[3], b[3];
    parse_ver3(remote, a); parse_ver3(cur, b);
    for (int i = 0; i < 3; i++) { if (a[i] != b[i]) return a[i] > b[i]; }
    return false;
}

// Один заход WinHTTP с заданным режимом прокси. Возвращает 2 (установлена последняя),
// 3 (есть новее) или 4 (ошибка; out_detail — шаг, GetLastError, http-статус для лога).
static int upd_http_once(DWORD access, std::string& out_remote, std::string& out_detail) {
    std::string remote;
    int result = 4;
    DWORD winerr = 0, http_status = 0;
    const char* step = "winhttp_open";
    HINTERNET hS = nullptr, hC = nullptr, hR = nullptr;
    std::wstring ua = L"GTA6Checklist/";
    for (const char* p = MOD_VERSION; *p; ++p) ua.push_back((wchar_t)(unsigned char)*p);
    hS = WinHttpOpen(ua.c_str(), access, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hS) { winerr = GetLastError(); goto done; }
    WinHttpSetTimeouts(hS, 6000, 6000, 9000, 9000);
    step = "connect";
    hC = WinHttpConnect(hS, L"api.github.com", INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hC) { winerr = GetLastError(); goto done; }
    step = "open_request";
    hR = WinHttpOpenRequest(hC, L"GET", L"/repos/PoiSoNsosal/gta6-checklist/releases/latest",
                            nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hR) { winerr = GetLastError(); goto done; }
    WinHttpAddRequestHeaders(hR, L"Accept: application/vnd.github+json", (DWORD)-1L, WINHTTP_ADDREQ_FLAG_ADD);
    step = "send";
    if (!WinHttpSendRequest(hR, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)) { winerr = GetLastError(); goto done; }
    step = "receive";
    if (!WinHttpReceiveResponse(hR, nullptr)) { winerr = GetLastError(); goto done; }
    step = "query_status";
    {
        DWORD sz = sizeof(http_status);
        if (!WinHttpQueryHeaders(hR, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                                 WINHTTP_HEADER_NAME_BY_INDEX, &http_status, &sz, WINHTTP_NO_HEADER_INDEX)) { winerr = GetLastError(); goto done; }
    }
    if (http_status != 200) { step = "http_status"; goto done; }
    step = "parse";
    {
        std::string body;
        for (;;) {
            DWORD avail = 0;
            if (!WinHttpQueryDataAvailable(hR, &avail) || avail == 0) break;
            if (avail > 65536) avail = 65536;
            std::string chunk(avail, '\0');
            DWORD read = 0;
            if (!WinHttpReadData(hR, &chunk[0], avail, &read) || read == 0) break;
            chunk.resize(read);
            body += chunk;
            if (body.size() > (1u << 20)) break;
        }
        size_t p = body.find("\"tag_name\"");
        if (p != std::string::npos) {
            p = body.find(':', p);
            if (p != std::string::npos) {
                size_t q1 = body.find('"', p);
                if (q1 != std::string::npos) {
                    size_t q2 = body.find('"', q1 + 1);
                    if (q2 != std::string::npos && q2 > q1 + 1) {
                        remote = body.substr(q1 + 1, q2 - q1 - 1);
                        if (!remote.empty() && (remote[0] == 'v' || remote[0] == 'V')) remote.erase(0, 1);
                        result = version_is_newer(remote, MOD_VERSION) ? 3 : 2;
                    }
                }
            }
        }
    }
done:
    if (hR) WinHttpCloseHandle(hR);
    if (hC) WinHttpCloseHandle(hC);
    if (hS) WinHttpCloseHandle(hS);
    if (result == 2 || result == 3) {
        out_remote = remote;
        out_detail.clear();
    } else {
        out_detail = std::string("access=") + std::to_string((long)access) + " step=" + step +
                     " winerr=" + std::to_string((long)winerr) + " http=" + std::to_string((long)http_status);
    }
    return result;
}

static void update_fetch_thread() {
    std::string remote, detail;
    int result = 4;
    const DWORD modes[] = {
#ifdef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
        WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
#endif
        WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY
    };
    const int nmodes = (int)(sizeof(modes) / sizeof(modes[0]));
    for (int pass = 0; pass < 2 && result == 4; pass++) {
        if (pass > 0) Sleep(2000);               // вторая попытка: сеть/прокси могла подняться чуть позже
        for (int mi = 0; mi < nmodes && result == 4; mi++) {
            std::string r2, d2;
            int st = upd_http_once(modes[mi], r2, d2);
            if (st == 2 || st == 3) { result = st; remote = r2; }
            else if (!d2.empty()) detail += (detail.empty() ? "" : " | ") + d2;
        }
    }
    {
        std::lock_guard<std::mutex> lk(g_upd_m);
        g_upd_remote = remote;
    }
    if (result == 4) log_line("update: не удалось проверить обновления (" + detail + ")");
    g_upd_state.store(result);
}

void update_check_request(bool manual) {
    int st = g_upd_state.load();
    if (st == 1) return;
    if (g_upd_stop.load()) return;
    g_upd_state.store(1);
    if (manual) { g_upd_manual = true; g_upd_manual_answered = false; }
    std::thread(update_fetch_thread).detach();
    log_line("update: check started");
}

static void update_tick(double step) {
    if (!g_native_ok) return;
    if (!g_upd_started) {
        g_upd_start_delay += step;
        if (g_upd_start_delay >= 2.5) { g_upd_started = true; update_check_request(false); }
        return;
    }
    int st = g_upd_state.load();
    if (st == 3 && !g_upd_toast_done) {
        g_upd_toast_done = true;
        std::string ver = update_latest_version();
        log_line("update: доступна новая версия v" + ver + " (установлена v" + std::string(MOD_VERSION) + ")");
        push_toast(0, std::string(T("Доступно обновление мода: ", "Mod update available: ")) + "v" + ver,
                   {std::string(T("Установлена версия ", "Installed version: ")) + MOD_VERSION + T("  ·  новая: ", "  ·  new: ") + "v" + ver,
                    T("Скачать: github.com/PoiSoNsosal/gta6-checklist/releases/latest", "Download: github.com/PoiSoNsosal/gta6-checklist/releases/latest")}, 10.0, 11);
    }
    if (st == 2 && !g_upd_ok_logged) {
        g_upd_ok_logged = true;
        log_line("update: у вас последняя версия (v" + std::string(MOD_VERSION) + ")");
    }
    if (g_upd_manual && !g_upd_manual_answered && (st == 2 || st == 3 || st == 4)) {
        g_upd_manual_answered = true;
        std::string ver = update_latest_version();
        if (st == 2) push_toast(0, T("Обновлений нет", "No updates"), {std::string(T("Установлена последняя версия: v", "You have the latest version: v")) + MOD_VERSION}, 6.0, 11);
        else if (st == 3) push_toast(2, T("Доступно обновление", "Update available"), {std::string(T("Новая версия: v", "New version: v")) + ver + T(" (у вас v", " (you have v") + MOD_VERSION + ")"}, 8.0, 11);
        else push_toast(1, T("Не удалось проверить обновления", "Update check failed"), {T("github.com недоступен или лимит запросов GitHub — попробуйте позже", "github.com is unreachable or GitHub rate limit — try again later")}, 6.0, 11);
        g_upd_manual = false;
    }
}

// ---------------------------------------------------------------------------
// экспорт / импорт чек-листа в .json  (папка «Документы\GTA6 Checklist»)
// ---------------------------------------------------------------------------
std::string export_dir() {
    char buf[MAX_PATH] = {0};
    DWORD n = GetEnvironmentVariableA("USERPROFILE", buf, MAX_PATH);
    std::string home = (n && n < MAX_PATH) ? std::string(buf) : std::string("C:\\Users\\user");
    return home + "\\Documents\\GTA6 Checklist";
}

std::string json_newest_file() {
    std::string dir = export_dir();
    std::string pat = dir + "\\*.json";
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA(pat.c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return "";
    std::string best; ULARGE_INTEGER best_t{};
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        ULARGE_INTEGER t;
        t.LowPart = fd.ftLastWriteTime.dwLowDateTime;
        t.HighPart = fd.ftLastWriteTime.dwHighDateTime;
        if (best.empty() || t.QuadPart > best_t.QuadPart) { best = fd.cFileName; best_t = t; }
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    if (best.empty()) return "";
    return dir + "\\" + best;
}

bool export_checklist_json(std::string& out_path, int& out_cnt) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    std::string dir = export_dir();
    size_t sl0 = dir.find_last_of('\\');
    if (sl0 != std::string::npos) CreateDirectoryA(dir.substr(0, sl0).c_str(), nullptr);
    CreateDirectoryA(dir.c_str(), nullptr);
    SYSTEMTIME st; GetLocalTime(&st);
    char name[80];
    snprintf(name, sizeof name, "checklist_%04d%02d%02d_%02d%02d%02d.json",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    out_path = dir + "\\" + name;
    std::string tmp = out_path + ".tmp";
    std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    char ts[40]; snprintf(ts, sizeof ts, "%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    int nd = 0, ns = 0;
    for (int id = 1; id <= CD_TOTAL; id++) if (g_done[id]) nd++;
    for (int k = 0; k < CD_NSUB; k++) if (g_sub[k]) ns++;
    f << "{\n";
    f << "  \"app\": \"GTA6 Checklist\",\n";
    f << "  \"format\": 1,\n";
    f << "  \"version\": \"" << MOD_VERSION << "\",\n";
    f << "  \"exported\": \"" << ts << "\",\n";
    f << "  \"total\": " << CD_TOTAL << ",\n";
    f << "  \"visible\": " << CD_VISIBLE_TOTAL << ",\n";
    f << "  \"done_total\": " << nd << ",\n";
    f << "  \"subs_total\": " << ns << ",\n";
    f << "  \"done\": [";
    bool first = true;
    for (int id = 1; id <= CD_TOTAL; id++) if (g_done[id]) { if (!first) f << ", "; first = false; f << id; }
    f << "],\n  \"subs\": [";
    first = true;
    for (int id = 1; id <= CD_TOTAL; id++) {
        const CDItem& it = item(id);
        for (int k = 0; k < it.subs_n; k++)
            if (g_sub[it.subs_first + k]) { if (!first) f << ", "; first = false; f << "\"" << id << ":" << (k + 1) << "\""; }
    }
    f << "]\n}\n";
    f.close();
    if (!MoveFileExA(tmp.c_str(), out_path.c_str(), MOVEFILE_REPLACE_EXISTING)) return false;
    out_cnt = nd;
    return true;
}

bool import_checklist_json(std::string& in_path, int& out_done, int& out_subs, std::string& out_err) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    in_path = json_newest_file();
    if (in_path.empty()) { out_err = "no file"; return false; }
    std::ifstream f(in_path, std::ios::binary);
    if (!f) { out_err = "open"; return false; }
    std::string raw((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    size_t dp = raw.find("\"done\"");
    if (dp == std::string::npos) { out_err = "format"; return false; }
    size_t lb = raw.find('[', dp);
    if (lb == std::string::npos) { out_err = "format"; return false; }
    size_t rb = raw.find(']', lb);
    if (rb == std::string::npos) { out_err = "format"; return false; }
    std::vector<int> ids;
    {
        int cur = -1;
        for (size_t i = lb + 1; i < rb; i++) {
            char c = raw[i];
            if (c >= '0' && c <= '9') { if (cur < 0) cur = 0; cur = cur * 10 + (c - '0'); }
            else if (cur >= 0) { ids.push_back(cur); cur = -1; }
        }
        if (cur >= 0) ids.push_back(cur);
    }
    std::vector<std::pair<int,int>> subs;
    size_t sp = raw.find("\"subs\"");
    if (sp != std::string::npos) {
        size_t l2 = raw.find('[', sp);
        size_t r2 = l2 == std::string::npos ? std::string::npos : raw.find(']', l2);
        if (l2 != std::string::npos && r2 != std::string::npos) {
            size_t i = l2 + 1;
            while (i < r2) {
                if (raw[i] == '"') {
                    size_t e = raw.find('"', i + 1);
                    if (e == std::string::npos || e > r2) break;
                    std::string tok = raw.substr(i + 1, e - i - 1);
                    size_t col = tok.find(':');
                    if (col != std::string::npos) subs.push_back({atoi(tok.substr(0, col).c_str()), atoi(tok.substr(col + 1).c_str())});
                    i = e + 1;
                } else i++;
            }
        }
    }
    std::fill(g_done.begin(), g_done.end(), 0);
    std::fill(g_sub.begin(), g_sub.end(), 0);
    for (int id : ids) if (id >= 1 && id <= CD_TOTAL) g_done[id] = 1;
    int nsub = 0;
    for (auto& pr : subs) {
        if (pr.first < 1 || pr.first > CD_TOTAL || pr.second < 1) continue;
        const CDItem& it = item(pr.first);
        if (pr.second <= it.subs_n) {
            int k = it.subs_first + pr.second - 1;
            if (!g_sub[k]) { g_sub[k] = 1; nsub++; }
        }
    }
    for (int t = 1; t <= TABS_N; t++) g_dirty_tab[t] = true;
    g_subs_dirty = true;
    g_blob_dirty = true;
    merge_dupes();
    recount_all();
    g_ui.vis_dirty = true;
    out_done = g_done_total;
    out_subs = nsub;
    log_line("import json: " + in_path + " -> " + std::to_string(out_done) + " отметок, " + std::to_string(nsub) + " подзадач");
    return true;
}

// ---------------------------------------------------------------------------
// блокировка управления во время ввода поиска
// ---------------------------------------------------------------------------
static const char* SEARCH_BLOCK[] = {
    "INPUT_MOVE_LR", "INPUT_MOVE_UD", "INPUT_MOVE_UP_ONLY", "INPUT_MOVE_DOWN_ONLY",
    "INPUT_MOVE_LEFT_ONLY", "INPUT_MOVE_RIGHT_ONLY", "INPUT_SPRINT", "INPUT_JUMP", "INPUT_DUCK",
    "INPUT_ENTER", "INPUT_VEH_EXIT", "INPUT_ATTACK", "INPUT_AIM", "INPUT_RELOAD",
    "INPUT_MELEE_ATTACK_LIGHT", "INPUT_MELEE_ATTACK_HEAVY", "INPUT_COVER", "INPUT_CONTEXT",
    "INPUT_VEH_ACCELERATE", "INPUT_VEH_BRAKE", "INPUT_VEH_MOVE_LR", "INPUT_VEH_MOVE_UD",
    "INPUT_VEH_HANDBRAKE", "INPUT_VEH_HORN", "INPUT_VEH_ATTACK", "INPUT_VEH_AIM",
    // камера, чтобы мышь не крутила обзор, пока открыто окно
    "INPUT_LOOK_LR", "INPUT_LOOK_UD", "INPUT_LOOK_UP_ONLY", "INPUT_LOOK_DOWN_ONLY",
    "INPUT_LOOK_LEFT_ONLY", "INPUT_LOOK_RIGHT_ONLY", "INPUT_LOOK_BEHIND",
    "INPUT_MELEE_BLOCK", "INPUT_DETONATE", "INPUT_VEH_DUCK", "INPUT_VEH_HEADLIGHT",
    "INPUT_VEH_SELECT_NEXT_WEAPON", "INPUT_VEH_SELECT_PREV_WEAPON", "INPUT_VEH_ROOF",
    "INPUT_CELLPHONE_UP", "INPUT_CELLPHONE_DOWN", "INPUT_CELLPHONE_LEFT", "INPUT_CELLPHONE_RIGHT",
    "INPUT_CELLPHONE_SELECT", "INPUT_CELLPHONE_CANCEL", "INPUT_FRONTEND_PAUSE",
    "INPUT_FRONTEND_PAUSE_ALTERNATE", "INPUT_SELECT_WEAPON", "INPUT_RADAR_ZOOM", "INPUT_HUD_SPECIAL",
    "INPUT_NEXT_CAMERA", "INPUT_PHONE", "INPUT_VEH_FLY_ATTACK", "INPUT_VEH_JUMP",
};
static uint32_t g_block_hashes[64];
static int g_block_n = 0;
static bool g_search_ctrl_off = false;

static bool g_ui_paused = false;

static void update_search_control() {
    bool want = g_ui.open;      // пока открыто меню — забираем всё управление
    if (want != g_search_ctrl_off) {
        vise::NativeCall nc{};
        nc.push_i32(0); nc.push_bool(!want); nc.push_i32(0);
        if (g_host.invoke_native(nhash("PLAYER::SET_PLAYER_CONTROL"), nc) == VISE_OK) {
            g_search_ctrl_off = want;
            log_line(std::string("ui: управление персонажем ") + (want ? "выключено (меню открыто)" : "включено"));
        }
    }
    if (want) {
        if (!g_block_n) { for (int i = 0; i < (int)(sizeof SEARCH_BLOCK / sizeof *SEARCH_BLOCK); i++) g_block_hashes[g_block_n++] = joaat(SEARCH_BLOCK[i]); }
        for (int i = 0; i < g_block_n; i++) {
            vise::NativeCall nc{};
            nc.push_i32(0); nc.push_u32(g_block_hashes[i]); nc.push_bool(true);
            g_host.invoke_native(nhash("PAD::DISABLE_CONTROL_ACTION"), nc);
        }
    }
    // пауза игры, пока открыто меню (time scale 0); при закрытии — вернуть 1.0
    if (want != g_ui_paused) {
        vise::NativeCall ts{};
        ts.push_f32(want ? 0.0f : 1.0f);
        if (g_host.invoke_native(nhash("MISC::SET_TIME_SCALE"), ts) == VISE_OK) {
            g_ui_paused = want;
            log_line(want ? "ui: игра поставлена на паузу (time scale 0)" : "ui: пауза снята (time scale 1)");
        }
    }
}

// ---------------------------------------------------------------------------
// главный тик
// ---------------------------------------------------------------------------
static bool g_ready_logged = false;
static double g_save_timer = 0.0;
static double g_player_timer2 = 0.0;
static bool g_native_checked = false;

void core_tick(double dt_raw) {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    if (!g_loaded) core_load_state();
    if (!g_native_checked) {
        g_native_checked = true;
        g_native_ok = g_host.has_natives();
        init_gameui();
    }
    if (g_scope_story == 0) g_scope_story = joaat("Story000");
    if (!g_ready_logged) {
        g_ready_logged = true;
        log_line(std::string("ready: v") + MOD_VERSION + " — " + std::to_string(CD_VISIBLE_TOTAL) + " visible items (" + std::to_string(CD_TOTAL) +
                 " total, " + std::to_string(CD_DUPMAP_N) + " dupes merged) in " + std::to_string(TABS_N) + " tabs, " +
                 std::to_string(CD_NSUB) + " sub-bits (F3 — меню)");
    }
    double step = std::max(0.0, std::min(0.25, dt_raw));
    if (g_ui.vis_dirty) rebuild_vis();

    g_player_timer2 += step;
    if (g_player_timer2 >= 0.5) { g_player_timer2 = 0.0; refresh_player(); }

    poll_story(step);
    weapon_scan_step(step);
    collectable_scan_step(step);
    disc_scan_step(step);
    sync_poll_step(step);
    robbery_stat_scan(step);
    act_scan(step);
    wardrobe_scan_step(step);
    if (!g_ui.open) { scan_nearby(); mission_warn_step(step); }
    apply_waypoint();
    update_search_control();
    update_tick(step);
    tick_toasts(step);

    g_save_timer += step;
    if (g_save_timer >= 0.3) { g_save_timer = 0.0; flush_save(); }

    sync_save_blob(step);
}

void core_shutdown_flush() {
    std::lock_guard<std::recursive_mutex> lk(g_m);
    g_upd_stop.store(true);
    if (g_ui_paused) {
        vise::NativeCall ts{};
        ts.push_f32(1.0f);
        g_host.invoke_native(nhash("MISC::SET_TIME_SCALE"), ts);
        g_ui_paused = false;
    }
    if (g_search_ctrl_off && g_native_ok) {
        vise::NativeCall nc{};
        nc.push_i32(0); nc.push_bool(true); nc.push_i32(0);
        g_host.invoke_native(nhash("PLAYER::SET_PLAYER_CONTROL"), nc);
        g_search_ctrl_off = false;
    }
    if (g_loaded) save_all_now();
    if (g_blob_dirty && g_gu_ok) {
        std::string enc = encode_progress();
        g_gu.save_data_set(g_gu.ctx, BLOB_NAME, g_blob_gen, enc.data(), (uint32_t)enc.size());
    }
}

} // namespace cd
