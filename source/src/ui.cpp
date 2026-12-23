// UI: окно чек-листа на draw-API VISE (register_hud), ввод (мышь Win32 + register_key),
// анимации (звёздный «созвездия»-фон, плавные ховеры, прогресс-бар, тосты), иконки (canvas).
#include "app.h"
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <mutex>
#include <deque>

namespace cd {

// ---------------------------------------------------------------------------
// события клавиатуры из window-потока
// ---------------------------------------------------------------------------
struct KeyEv { uint32_t vk; uint32_t mods; bool down; };
static std::mutex g_km;
static std::deque<KeyEv> g_keys;

void key_event_push(uint32_t vk, bool down, uint32_t mods) {
    std::lock_guard<std::mutex> lk(g_km);
    if (g_keys.size() > 256) g_keys.pop_front();
    g_keys.push_back(KeyEv{vk, mods, down});
}

// ---------------------------------------------------------------------------
// палитра (black + violet; можно переопределить через .data\checklist_theme.ini)
// ---------------------------------------------------------------------------
struct Theme {
    float bg[3], panel[3], panel2[3], border[3], accent[3], accent2[3];
    float text[3], dim[3], good[3], warn[3], orange[3], teal[3];
};
static Theme g_th = {
    {0.043f, 0.040f, 0.062f}, {0.082f, 0.075f, 0.114f}, {0.115f, 0.100f, 0.170f},
    {0.215f, 0.185f, 0.330f}, {0.650f, 0.420f, 1.000f}, {0.430f, 0.290f, 0.920f},
    {0.950f, 0.930f, 1.000f}, {0.560f, 0.520f, 0.680f}, {0.490f, 0.890f, 0.550f},
    {1.000f, 0.480f, 0.360f}, {1.000f, 0.700f, 0.360f}, {0.390f, 0.860f, 0.810f}};

static bool g_theme_tried = false;

static void read_theme() {
    if (g_theme_tried) return;
    g_theme_tried = true;
    // путь: ...\scripts\.data\checklist_theme.ini — берём из core (данные-каталог недоступен здесь),
    // поэтому пробуем относительный от vise_core.dll
    char buf[MAX_PATH] = {0};
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    std::string path;
    if (core && GetModuleFileNameA(core, buf, MAX_PATH)) {
        std::string p(buf); size_t pos = p.find_last_of("\\/");
        path = (pos == std::string::npos ? std::string("") : p.substr(0, pos + 1)) + "scripts\\.data\\checklist_theme.ini";
    } else path = "D:\\Games\\vodka\\scripts\\.data\\checklist_theme.ini";
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        char* eq = strchr(line, '='); if (!eq) continue;
        *eq = 0;
        char* key = line; char* val = eq + 1;
        while (*val == ' ') val++;
        char* h = strchr(val, '#'); if (h) val = h + 1;
        unsigned r = 0, g = 0, b = 0;
        if (sscanf(val, "%02x%02x%02x", &r, &g, &b) != 3) continue;
        float* dst = nullptr;
        if (!strcmp(key, "bg")) dst = g_th.bg;
        else if (!strcmp(key, "panel")) dst = g_th.panel;
        else if (!strcmp(key, "panel2")) dst = g_th.panel2;
        else if (!strcmp(key, "border")) dst = g_th.border;
        else if (!strcmp(key, "accent")) dst = g_th.accent;
        else if (!strcmp(key, "accent2")) dst = g_th.accent2;
        else if (!strcmp(key, "text")) dst = g_th.text;
        else if (!strcmp(key, "dim")) dst = g_th.dim;
        else if (!strcmp(key, "good")) dst = g_th.good;
        else if (!strcmp(key, "warn")) dst = g_th.warn;
        else if (!strcmp(key, "orange")) dst = g_th.orange;
        else if (!strcmp(key, "teal")) dst = g_th.teal;
        if (dst) { dst[0] = r / 255.f; dst[1] = g / 255.f; dst[2] = b / 255.f; }
    }
    fclose(f);
}

// ---------------------------------------------------------------------------
// рисовалки
// ---------------------------------------------------------------------------
struct G {
    const vise_draw_api_v1* d = nullptr;
    float S = 1.0f;      // масштаб (1 = 1080p)
    float vw = 1920, vh = 1080;
};

static void rect(const G& g, float x, float y, float w, float h, const float c[3], float a, float r) {
    g.d->draw_rect(g.d->ctx, x, y, w, h, c[0], c[1], c[2], a, r);
}
static void outline(const G& g, float x, float y, float w, float h, const float c[3], float a, float r, float t) {
    g.d->draw_rect_outline(g.d->ctx, x, y, w, h, c[0], c[1], c[2], a, r, t);
}
static void text(const G& g, float x, float y, const std::string& s, float px, int weight,
                 const float c[3], float a, int align = 0) {
    if (s.empty()) return;
    vise_str_view_t sv = vise::view(std::string_view(s.data(), s.size()));
    g.d->draw_text_px(g.d->ctx, x, y, sv, px * g.S, weight, c[0], c[1], c[2], a, align);
}
static float mtext(const G& g, const std::string& s, float px, int weight = 0) {
    if (s.empty()) return 0.f;
    float w = 0.f, h = 0.f;
    vise_str_view_t sv = vise::view(std::string_view(s.data(), s.size()));
    g.d->measure_text_px(g.d->ctx, sv, px * g.S, weight, &w, &h);
    return w;            // пиксели
}

// ---- иконки (canvas) ----
static uint32_t g_icon_canvas[64] = {};
static bool g_icons_tried = false;

static int icon_index(const char* name) {
    for (int i = 0; i < CD_ICONS_N; i++) if (strcmp(CD_ICONS[i].name, name) == 0) return i;
    return -1;
}

static void icons_ensure(const G& g) {
    if (g_icons_tried) return;
    g_icons_tried = true;
    if (g.d->size < offsetof(vise_draw_api_v1, destroy_canvas) + sizeof(void*) ||
        g.d->create_canvas == nullptr || g.d->update_canvas == nullptr || g.d->draw_canvas == nullptr) return;
    for (int i = 0; i < CD_ICONS_N && i < 64; i++) {
        uint32_t id = g.d->create_canvas(g.d->ctx, (uint32_t)CD_ICONS[i].w, (uint32_t)CD_ICONS[i].h);
        if (!id) continue;
        if (g.d->update_canvas(g.d->ctx, id, CD_ICONS[i].rgba,
                               (size_t)CD_ICONS[i].w * CD_ICONS[i].h * 4, (uint32_t)CD_ICONS[i].w * 4) != 0) {
            g_icon_canvas[i] = id;
        }
    }
}

static void icon(const G& g, const char* name, float x, float y, float sz, const float c[3], float a) {
    int i = icon_index(name);
    if (i < 0) return;
    uint32_t cv = g_icon_canvas[i];
    if (!cv) return;
    g.d->draw_canvas(g.d->ctx, cv, x, y, sz * g.S, sz * g.S, c[0], c[1], c[2], a);
}

// ---------------------------------------------------------------------------
// фоновые «созвездия» (звёздный фон в стиле NVIDIA Build, палитра мода)
// ---------------------------------------------------------------------------
struct Star { float x, y, vx, vy, ph, sz; };
static Star g_stars[52];
static bool g_stars_init = false;

static void stars_init() {
    if (g_stars_init) return;
    g_stars_init = true;
    unsigned s = 12345u;
    auto rnd = [&]() -> float { s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xFFFF) / 65535.f; };
    for (int i = 0; i < 52; i++) {
        g_stars[i].x = rnd();
        g_stars[i].y = rnd();
        g_stars[i].vx = (rnd() - 0.5f) * 0.012f;
        g_stars[i].vy = (rnd() - 0.5f) * 0.020f;
        g_stars[i].ph = rnd() * 6.28f;
        g_stars[i].sz = 1.2f + rnd() * 1.8f;
    }
}

static void draw_stars(const G& g, float x, float y, float w, float h, float dt, float strength) {
    stars_init();
    for (int i = 0; i < 52; i++) {
        Star& st = g_stars[i];
        st.x += st.vx * dt; st.y += st.vy * dt;
        if (st.x < 0) st.x += 1; if (st.x > 1) st.x -= 1;
        if (st.y < 0) st.y += 1; if (st.y > 1) st.y -= 1;
    }
    double t = now_sec();
    // связи
    for (int i = 0; i < 52; i++) {
        float ax = x + g_stars[i].x * w, ay = y + g_stars[i].y * h;
        for (int j = i + 1; j < 52; j++) {
            float dx = (g_stars[i].x - g_stars[j].x) * (w / h) * 0.55f;
            float dy = g_stars[i].y - g_stars[j].y;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d < 0.135f) {
                float al = (1.0f - d / 0.135f) * 0.16f * strength;
                float bx = x + g_stars[j].x * w, by = y + g_stars[j].y * h;
                g.d->draw_line(g.d->ctx, ax, ay, bx, by, g_th.accent[0], g_th.accent[1], g_th.accent[2], al, 1.0f * g.S);
            }
        }
    }
    // точки
    for (int i = 0; i < 52; i++) {
        float sx = x + g_stars[i].x * w, sy = y + g_stars[i].y * h;
        float tw = 0.45f + 0.35f * (float)std::sin(t * 0.8 + g_stars[i].ph);
        float sz = g_stars[i].sz * g.S;
        g.d->draw_rect(g.d->ctx, sx, sy, sz, sz, g_th.accent[0], g_th.accent[1], g_th.accent[2],
                       tw * strength, sz * 0.5f);
    }
}

// ---------------------------------------------------------------------------
// ввод
// ---------------------------------------------------------------------------
struct Mouse { float x = 0, y = 0; bool down = false, clicked = false; bool ok = false; };
static Mouse g_ms;
static HWND g_hwnd = nullptr;

static void poll_mouse(const G& g) {
    if (!g_hwnd) {
        g_hwnd = FindWindowA("grcWindow", nullptr);
        if (!g_hwnd) g_hwnd = GetForegroundWindow();
    }
    POINT pt{};
    if (!GetCursorPos(&pt)) { g_ms.ok = false; return; }
    if (g_hwnd) {
        POINT c = pt;
        ScreenToClient(g_hwnd, &c);
        RECT rc{};
        if (GetClientRect(g_hwnd, &rc) && rc.right > 0 && rc.bottom > 0) {
            float cw = (float)rc.right, ch = (float)rc.bottom;
            float sx = g.vw / cw, sy = g.vh / ch;
            pt.x = (LONG)(c.x * sx); pt.y = (LONG)(c.y * sy);
        } else { pt = c; }
    }
    g_ms.x = (float)pt.x; g_ms.y = (float)pt.y; g_ms.ok = true;
    bool b = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    g_ms.clicked = b && !g_ms.down;
    g_ms.down = b;
}

static bool hover(float x, float y, float w, float h) {
    return g_ms.ok && g_ms.x >= x && g_ms.x <= x + w && g_ms.y >= y && g_ms.y <= y + h;
}

// ---------------------------------------------------------------------------
// анимации
// ---------------------------------------------------------------------------
static double g_prev_t = 0.0;
static float g_dt = 0.016f;
static std::unordered_map<int, float> g_hov;   // id → 0..1
static float g_toast_in = 0.f;
static int  g_toast_prev_on = 0;

static float ease_out(float t) { float k = 1.f - t; return 1.f - k * k; }

// ---------------------------------------------------------------------------
// дело: карточка
// ---------------------------------------------------------------------------
struct Ctx { G g; float wx, wy, W, H; float y_list0, y_list1; bool in_list; };

static std::string vk_char(uint32_t vk, bool en) {
    static const char* ru_letters = "фиcвуап..."; // не используется
    (void)ru_letters;
    // ЙЦУКЕН для буквенных клавиш
    static const struct { uint32_t vk; const char* ru; const char* en; } T[] = {
        {0x41, "ф", "a"}, {0x42, "и", "b"}, {0x43, "с", "c"}, {0x44, "в", "d"}, {0x45, "у", "e"}, {0x46, "а", "f"},
        {0x47, "п", "g"}, {0x48, "р", "h"}, {0x49, "ш", "i"}, {0x4A, "о", "j"}, {0x4B, "л", "k"}, {0x4C, "д", "l"},
        {0x4D, "ь", "m"}, {0x4E, "т", "n"}, {0x4F, "щ", "o"}, {0x50, "з", "p"}, {0x51, "й", "q"}, {0x52, "к", "r"},
        {0x53, "ы", "s"}, {0x54, "е", "t"}, {0x55, "г", "u"}, {0x56, "м", "v"}, {0x57, "ц", "w"}, {0x58, "ч", "x"},
        {0x59, "н", "y"}, {0x5A, "я", "z"},
        {0xC0, "ё", "`"}, {0xDB, "х", "["}, {0xDD, "ъ", "]"}, {0xBA, "ж", ";"}, {0xDE, "э", "'"},
        {0xBC, "б", ","}, {0xBE, "ю", "."},
        {0x30, "0", "0"}, {0x31, "1", "1"}, {0x32, "2", "2"}, {0x33, "3", "3"}, {0x34, "4", "4"},
        {0x35, "5", "5"}, {0x36, "6", "6"}, {0x37, "7", "7"}, {0x38, "8", "8"}, {0x39, "9", "9"},
        {0x20, " ", " "}, {0xBD, "-", "-"}, {0xBF, "/", "/"},
    };
    for (auto& e : T) if (e.vk == vk) return en ? e.en : e.ru;
    return "";
}

static void drop_last_utf8(std::string& s) {
    if (s.empty()) return;
    size_t i = s.size();
    while (i > 1 && ((unsigned char)s[i - 1] & 0xC0) == 0x80) i--;
    s.resize(i - 1);
}

// кнопка (immediate mode): возвращает true при клике
static bool button(const Ctx& c, float x, float y, float w, float h, const std::string& label,
                   bool active, float fs = 13.f, int weight = 1, const char* ic = nullptr) {
    const G& g = c.g;
    bool hov = hover(x, y, w, h);
    float ra = h * 0.5f;
    if (active) {
        rect(g, x, y, w, h, g_th.accent, 0.24f, ra);
        outline(g, x, y, w, h, g_th.accent, 0.85f, ra, 1.2f);
    } else {
        rect(g, x, y, w, h, g_th.panel2, hov ? 0.95f : 0.80f, ra);
        outline(g, x, y, w, h, hov ? g_th.accent : g_th.border, hov ? 0.7f : 0.6f, ra, 1.0f);
    }
    float fsp = fs * g.S;
    float tx = x + (h - fsp) * 0.5f + (ic ? fsp + 4.f * g.S : 0.f);
    if (ic) { icon(g, ic, x + h * 0.30f, y + (h - fsp * 0.85f) * 0.5f, fs * 0.85f, active ? g_th.accent : g_th.text, 0.95f); }
    text(g, tx, y + (h - fsp) * 0.42f, label, fs, weight, g_th.text, hov ? 1.0f : 0.9f);
    bool clicked = hov && g_ms.clicked;
    if (clicked) sfx("click");
    return clicked;
}

// ---------------------------------------------------------------------------
// главный кадр

// ---------------------------------------------------------------------------
// главный кадр (полноэкранный)
// ---------------------------------------------------------------------------
static bool g_sb_drag = false;

static const char* NLAB[10] = {
    "Сюжет и миссии", "Автоотметка: оружие", "Автоотметка: коллекции", "Автоотметка: животные",
    "Автоотметка: транспорт", "Автоотметка: ограбления", "Рядом: транспорт", "Рядом: животные",
    "Рядом: прочее", "Системные (GPS и пр.)"};

void ui_frame(const vise_draw_api_v1* draw) {
    if (!draw) return;
    G g; g.d = draw; g.vw = draw->viewport_width; g.vh = draw->viewport_height;
    g.S = std::max(0.62f, std::min(2.6f, g.vh / 1080.0f)) * 1.3f;
    auto P = [&](float v) { return v * g.S; };
    const Ctx cc{g, 0, 0, 0, 0, 0, 0, false};

    double tnow = now_sec();
    if (g_prev_t > 0) g_dt = (float)std::min(0.1, tnow - g_prev_t);
    g_prev_t = tnow;

    read_theme();
    icons_ensure(g);
    poll_mouse(g);

    std::lock_guard<std::recursive_mutex> lk(g_m);

    // --- клавиатура ---
    {
        std::deque<KeyEv> evs;
        { std::lock_guard<std::mutex> k(g_km); evs.swap(g_keys); }
        for (auto& e : evs) {
            if (!e.down) continue;
            if (e.vk == VK_F3) { toggle_menu(); continue; }
            if (!g_ui.open) continue;
            if (g_ui.notif_open) {
                if (e.vk == VK_ESCAPE) { g_ui.notif_open = false; }
                continue;
            }
            if (e.vk == VK_ESCAPE) {
                if (g_ui.search_mode) g_ui.search_mode = false;
                else toggle_menu();
                continue;
            }
            if (g_ui.search_mode) {
                if (e.vk == VK_BACK) { drop_last_utf8(g_ui.search); g_ui.vis_dirty = true; }
                else if (e.vk == VK_RETURN) g_ui.search_mode = false;
                else if (e.vk == VK_TAB) { g_ui.lang_en = !g_ui.lang_en; g_ui.vis_dirty = true; }
                else {
                    std::string ch = vk_char(e.vk, g_ui.lang_en);
                    if (!ch.empty() && g_ui.search.size() < 60) { g_ui.search += ch; g_ui.vis_dirty = true; }
                }
            } else {
                int n = (int)g_ui.vis.size();
                if (e.vk == VK_DOWN) g_ui.scroll = std::min(std::max(0, n - 1), g_ui.scroll + 1);
                else if (e.vk == VK_UP) g_ui.scroll = std::max(0, g_ui.scroll - 1);
                else if (e.vk == VK_NEXT) g_ui.scroll = std::min(std::max(0, n - 1), g_ui.scroll + 10);
                else if (e.vk == VK_PRIOR) g_ui.scroll = std::max(0, g_ui.scroll - 10);
                else if (e.vk == VK_HOME) g_ui.scroll = 0;
                else if (e.vk == VK_END) g_ui.scroll = std::max(0, n - 1);
                else if (e.vk == VK_LEFT) switch_tab(std::max(1, g_ui.tab - 1));
                else if (e.vk == VK_RIGHT) switch_tab(g_ui.tab >= MAP_TAB ? 1 : g_ui.tab + 1);
                else if (e.vk == VK_RETURN) g_ui.search_mode = true;
            }
        }
    }
    if (g_ui.vis_dirty) rebuild_vis();

    if (g_tcur_on && g_tcur.dur > 0) g_toast_in = std::min(1.f, g_toast_in + g_dt * 5.5f);
    else g_toast_in = 0.f;

    if (g_ui.open) {
        ClipCursor(nullptr);
        // ---- фон на весь экран ----
        rect(g, 0, 0, g.vw, g.vh, g_th.bg, 0.965f, 0.f);
        draw_stars(g, 0, 0, g.vw, g.vh, g_dt, 0.9f);
        outline(g, 0, 0, g.vw, g.vh, g_th.accent2, 0.35f, 0.f, P(1.2f));

        const float L = P(26), R = g.vw - P(26);

        // ---- заголовок ----
        text(g, L, P(12), "GTA 6 · НАСТОЯЩИЕ 100%", 30.f, 2, g_th.text, 1.0f);
        {
            float tw = mtext(g, "GTA 6 · НАСТОЯЩИЕ 100%", 30.f, 2);
            text(g, L + tw + P(12), P(25), "чек-лист", 16.f, 0, g_th.dim, 0.9f);
        }
        {
            std::string pr = "отмечено " + std::to_string(g_done_total) + " / " + std::to_string(CD_VISIBLE_TOTAL);
            text(g, R, P(12), pr, 17.f, 1, g_th.text, 0.95f, 2);
            float pct = (float)g_done_total / (float)CD_VISIBLE_TOTAL;
            g_ui.prog_anim += (pct - g_ui.prog_anim) * std::min(1.f, g_dt * 6.f);
            float bw = P(360), bh = P(8);
            float bx = R - bw, by = P(42);
            rect(g, bx, by, bw, bh, g_th.panel2, 0.9f, bh * 0.5f);
            if (g_ui.prog_anim > 0.001f) rect(g, bx, by, bw * g_ui.prog_anim, bh, g_th.accent, 0.95f, bh * 0.5f);
        }
        rect(g, P(16), P(66), g.vw - P(32), P(1), g_th.border, 0.8f, 0.f);

        // ---- вкладки (с плавно переезжающим выделением) ----
        {
            float y = P(76), h = P(36);
            static const char* TAB_ICON[10] = {"missions", "weapons", "vehicles", "animals", "collections",
                                               "robberies", "gyms", "activities", "clothing", "map"};
            static float tabx[11], tabw[11];
            static float hx = 0.f, hw = 0.f;
            static bool hinit = false;
            float x = L;
            int nt = 0;
            for (int t = 1; t <= MAP_TAB; t++) {
                std::string nm = tab_title(t);
                float tw = mtext(g, nm, 16.f, 1) + P(60);
                if (x + tw > R + P(4)) break;
                tabx[t] = x; tabw[t] = tw; nt = t;
                x += tw + P(4);
            }
            if (nt > 0) {
                int at = std::min(g_ui.tab, nt);
                if (!hinit) { hinit = true; hx = tabx[at]; hw = tabw[at]; }
                float k = 1.f - std::exp(-g_dt * 14.f);
                hx += (tabx[at] - hx) * k;
                hw += (tabw[at] - hw) * k;
                rect(g, hx, y, hw, h, g_th.accent, 0.22f, P(9));
                rect(g, hx + P(10), y + h - P(3), std::max(0.f, hw - P(20)), P(3), g_th.accent, 0.95f, P(1.5f));
                for (int t = 1; t <= nt; t++) {
                    bool act = (g_ui.tab == t);
                    bool hov = hover(tabx[t], y, tabw[t], h);
                    if (!act && hov) rect(g, tabx[t], y, tabw[t], h, g_th.accent, 0.09f, P(9));
                    icon(g, TAB_ICON[t - 1], tabx[t] + P(9), y + P(8), 19.f, act ? g_th.accent : g_th.dim, act ? 1.f : 0.9f);
                    text(g, tabx[t] + P(36), y + P(7), tab_title(t), 16.f, 1, act ? g_th.text : g_th.dim, act ? 1.f : 0.92f);
                    if (hov && g_ms.clicked) switch_tab(t);
                }
            }
        }

        // ---- строки фильтров ----
        float ychip = P(120), chh = P(30);
        {
            float x = L;
            auto chip = [&](const char* label, bool on) -> bool {
                float tw = mtext(g, label, 14.5f, 1) + P(22);
                bool r = button(cc, x, ychip, tw, chh, label, on, 14.5f, 1);
                x += tw + P(7);
                return r;
            };
            if (chip("Пропускаемое", g_ui.f_miss)) { g_ui.f_miss = !g_ui.f_miss; g_ui.vis_dirty = true; }
            if (chip("Точка невозврата", g_ui.f_ponr)) { g_ui.f_ponr = !g_ui.f_ponr; g_ui.vis_dirty = true; }
            if (chip("Скрыть выполненные", g_ui.f_hide)) { g_ui.f_hide = !g_ui.f_hide; g_ui.vis_dirty = true; }
            if (chip("Скрыть невыполненные", g_ui.f_hide_undone)) { g_ui.f_hide_undone = !g_ui.f_hide_undone; g_ui.vis_dirty = true; }
            if (chip("Ближайшие", g_ui.f_near)) { g_ui.f_near = !g_ui.f_near; g_ui.vis_dirty = true; }

            if (g_ui.tab != MAP_TAB) {
                const CDTab& tb = CD_TABS[g_ui.tab - 1];
                std::string cur = g_ui.grp[g_ui.tab];
                std::string lbl = cur.empty() ? "Все группы"
                    : (cur == "v_who" ? std::string("Только один персонаж")
                    : cur == "v_uniq" ? std::string("Уникальные предметы")
                    : group_label(g_ui.tab, cur.c_str()));
                int total = tb.grp_n + (g_ui.tab == 1 ? 2 : 0);
                if (total > 0) {
                    float aw = P(28);
                    float lw = mtext(g, lbl, 14.5f, 1) + P(22);
                    if (button(cc, x, ychip, aw, chh, "‹", false, 16.f, 1)) {
                        if (cur.empty()) {
                            int gi = (g_ui.tab == 1) ? tb.grp_n + 2 : tb.grp_n;
                            g_ui.grp[g_ui.tab] = (g_ui.tab == 1 && gi > tb.grp_n) ? (gi == tb.grp_n + 1 ? "v_who" : "v_uniq")
                                     : sstr(CD_GROUPS[tb.grp_first + gi - 1].s_code);
                        } else {
                            int idx = 0;
                            if (cur == "v_who") idx = tb.grp_n + 1; else if (cur == "v_uniq") idx = tb.grp_n + 2;
                            else for (int i = 0; i < tb.grp_n; i++) if (cur == sstr(CD_GROUPS[tb.grp_first + i].s_code)) idx = i + 1;
                            idx--;
                            if (idx <= 0) g_ui.grp[g_ui.tab].clear();
                            else if (idx > tb.grp_n) g_ui.grp[g_ui.tab] = (idx == tb.grp_n + 1) ? "v_who" : "v_uniq";
                            else g_ui.grp[g_ui.tab] = sstr(CD_GROUPS[tb.grp_first + idx - 1].s_code);
                        }
                        g_ui.vis_dirty = true;
                    }
                    x += aw + P(2);
                    rect(g, x, ychip, lw, chh, !cur.empty() ? g_th.accent : g_th.panel2, !cur.empty() ? 0.20f : 0.8f, P(15));
                    outline(g, x, ychip, lw, chh, g_th.border, 0.7f, P(15), P(1));
                    text(g, x + P(11), ychip + P(7), lbl, 14.5f, 1, g_th.text, 0.95f);
                    x += lw + P(2);
                    if (button(cc, x, ychip, aw, chh, "›", false, 16.f, 1)) {
                        if (cur.empty()) g_ui.grp[g_ui.tab] = sstr(CD_GROUPS[tb.grp_first].s_code);
                        else {
                            int idx = 0;
                            if (cur == "v_who") idx = tb.grp_n + 1; else if (cur == "v_uniq") idx = tb.grp_n + 2;
                            else for (int i = 0; i < tb.grp_n; i++) if (cur == sstr(CD_GROUPS[tb.grp_first + i].s_code)) idx = i + 1;
                            idx++;
                            if (idx > total) g_ui.grp[g_ui.tab].clear();
                            else if (idx > tb.grp_n) g_ui.grp[g_ui.tab] = (idx == tb.grp_n + 1) ? "v_who" : "v_uniq";
                            else g_ui.grp[g_ui.tab] = sstr(CD_GROUPS[tb.grp_first + idx - 1].s_code);
                        }
                        g_ui.vis_dirty = true;
                    }
                    x += aw + P(7);
                }
            }
            if (chip("Сброс", false)) {
                g_ui.f_miss = g_ui.f_ponr = g_ui.f_hide = g_ui.f_hide_undone = g_ui.f_near = false;
                g_ui.search.clear();
                g_ui.search_mode = false;
                if (g_ui.tab != MAP_TAB) g_ui.grp[g_ui.tab].clear();
                g_ui.vis_dirty = true;
                sfx("click");
            }
            if (chip("Уведомления", g_ui.notif_open)) g_ui.notif_open = !g_ui.notif_open;
        }

        // ---- поиск ----
        float ysearch = P(160), sh = P(38);
        {
            float sw = g.vw - 2 * L;
            bool hov = hover(L, ysearch, sw, sh);
            if (hov && g_ms.clicked) g_ui.search_mode = true;
            rect(g, L, ysearch, sw, sh, g_th.panel, 0.95f, P(11));
            outline(g, L, ysearch, sw, sh, g_ui.search_mode ? g_th.accent : g_th.border,
                    g_ui.search_mode ? 0.95f : 0.65f, P(11), g_ui.search_mode ? P(2.0f) : P(1.2f));
            icon(g, "search", L + P(10), ysearch + P(9), 19.f, g_th.dim, 0.9f);
            std::string shown = g_ui.search;
            if (g_ui.search_mode && (((int)(tnow * 2.0)) & 1)) shown += "|";
            if (shown.empty()) text(g, L + P(36), ysearch + P(9), "Поиск…  (Enter или клик; Tab — РУС/EN)", 16.5f, 0, g_th.dim, 0.75f);
            else text(g, L + P(36), ysearch + P(9), shown, 16.5f, 0, g_th.text, 0.98f);
            if (g_ui.search_mode) {
                text(g, g.vw - L - P(14), ysearch + P(10), g_ui.lang_en ? "EN" : "RU", 15.f, 1, g_th.accent, 0.95f, 2);
            } else if (!g_ui.search.empty()) {
                text(g, g.vw - L - P(14), ysearch + P(10), std::to_string((int)g_ui.vis.size()) + " найдено", 15.f, 0, g_th.dim, 0.9f, 2);
            }
        }

        // ---- список карточек ----
        float yl0 = P(206), yl1 = g.vh - P(62);
        int drawn = 0;
        {
            rect(g, P(16), yl0 - P(6), g.vw - P(32), P(1), g_th.border, 0.5f, 0.f);
            g_ui.list_anim = std::min(1.f, g_ui.list_anim + g_dt * 4.5f);
            float la = 0.35f + 0.65f * ease_out(g_ui.list_anim);
            float ox = (1.f - ease_out(g_ui.list_anim)) * P(16);

            bool clip = draw->size >= offsetof(vise_draw_api_v1, pop_clip_rect) + sizeof(void*) && draw->push_clip_rect;
            if (clip) draw->push_clip_rect(draw->ctx, 0, yl0 - P(8), g.vw - P(26), yl1 - yl0 + P(6));

            float y = yl0;
            int n = (int)g_ui.vis.size();
            if (n == 0) text(g, g.vw * 0.5f, yl0 + P(50), "Ничего не найдено", 20.f, 1, g_th.dim, 0.9f, 1);
            int clamped_scroll = std::max(0, std::min(g_ui.scroll, std::max(0, n - 1)));
            if (clamped_scroll != g_ui.scroll) g_ui.scroll = clamped_scroll;

            const float cw = g.vw - P(18) - P(40);
            for (int idx = g_ui.scroll; idx < n; idx++) {
                if (y + P(20) > yl1) break;
                int id = g_ui.vis[idx];
                const CDItem& it = item(id);
                bool dn = g_done[id] != 0;
                bool exp = g_ui.expanded.count(id) != 0;
                int desc_lines = 0, warn_lines = 0, where_lines = 0;
                const char* desc = sstr(it.s_desc);
                const char* wn = sstr(it.s_warn);
                const char* wh = sstr(it.s_where);
                if (exp && desc[0]) desc_lines = (int)wrap_text(desc, 96, 6).size();
                if (exp && wn[0]) warn_lines = (int)wrap_text(wn, 96, 4).size();
                if (exp && wh[0]) where_lines = (int)wrap_text(wh, 96, 3).size();
                bool has_head = (it.ch > 0 || sstr(it.s_grp)[0]);
                bool has_who = (it.who == 'L' || it.who == 'J');
                bool has_buttons = (it.x != 0 || it.y != 0 || it.tabi == 2);
                int h_lines = desc_lines + warn_lines + where_lines + (has_head ? 1 : 0) + (has_who ? 1 : 0);
                float ch_h = P(46) + (exp ? P(10) + P(21) * h_lines + P(23) * it.subs_n + (has_buttons ? P(46) : 0) : 0);
                float cx = P(18) + ox;
                bool hov = hover(cx, y, cw, ch_h);
                float& ha = g_hov[id];
                ha += ((hov ? 1.f : 0.f) - ha) * std::min(1.f, g_dt * 10.f);

                rect(g, cx, y, cw, ch_h, g_th.panel, (dn ? 0.55f : 0.72f) + ha * 0.12f, P(12));
                outline(g, cx, y, cw, ch_h, ha > 0.02f ? g_th.accent : g_th.border, 0.55f + ha * 0.35f, P(12), P(1.0f) + ha * P(0.5f));


                // чекбокс
                float bx = cx + P(14), by = y + P(10), bs = P(26);
                bool cb_hov = hover(bx, by, bs, bs);
                rect(g, bx, by, bs, bs, dn ? g_th.accent : g_th.panel2, dn ? 0.95f : (cb_hov ? 1.0f : 0.85f), P(7));
                outline(g, bx, by, bs, bs, dn ? g_th.accent : (cb_hov ? g_th.accent : g_th.border), dn ? 1.f : 0.8f, P(7), P(1.5f));
                if (dn) icon(g, "check", bx + P(4), by + P(4), 18.f, g_th.bg, 1.0f);
                if (cb_hov && g_ms.clicked) { set_done(id, !dn); sfx(!dn ? "check" : "uncheck"); dn = !dn; }

                // имя
                text(g, bx + bs + P(12) + ox, y + P(11), display_name(it), 18.f, dn ? 0 : 1,
                     dn ? g_th.dim : g_th.text, la * (dn ? 0.85f : 1.0f));

                // кнопка развернуть
                float eb = P(32);
                float rx = cx + cw - eb - P(10);
                bool ebh = hover(rx, y + P(7), eb, eb);
                rect(g, rx, y + P(7), eb, eb, ebh ? g_th.accent : g_th.panel2, ebh ? 0.35f : 0.8f, P(8));
                icon(g, exp ? "minus" : "plus", rx + P(6), y + P(13), 20.f, ebh ? g_th.text : g_th.accent, 0.95f);
                if (ebh && g_ms.clicked) { if (exp) g_ui.expanded.erase(id); else g_ui.expanded.insert(id); }

                // бейджи
                float tagx = rx - P(10);
                auto tag = [&](const char* lbl, const float col[3]) {
                    float tw = mtext(g, lbl, 12.5f, 1) + P(16);
                    tagx -= tw;
                    rect(g, tagx, y + P(12), tw, P(20), col, 0.20f, P(10));
                    outline(g, tagx, y + P(12), tw, P(20), col, 0.55f, P(10), P(1));
                    text(g, tagx + P(8), y + P(14.5f), lbl, 12.5f, 1, col, 0.95f);
                    tagx -= P(6);
                };
                if (exp) {
                    if (it.flags & F_PONR) tag("ТОЧКА НЕВОЗВРАТА", g_th.warn);
                    if (it.flags & F_MISSABLE) tag("ПРОПУСКАЕМОЕ", g_th.orange);
                    if (it.flags & F_OPT) tag("ПОБОЧНАЯ", g_th.dim);
                } else {
                    if (it.flags & F_MISSABLE) tag("! ПРОПУСКАЕМОЕ", g_th.orange);
                    else if (it.flags & F_PONR) tag("ТОЧКА НЕВОЗВРАТА", g_th.warn);
                }

                if (exp) {
                    float ey = y + P(46) + P(6);
                    float ex = bx + bs + P(12) + ox;
                    if (it.ch > 0 || sstr(it.s_grp)[0]) {
                        icon(g, "book", ex, ey + P(1), 16.f, g_th.accent, 0.85f);
                        std::string head;
                        if (it.ch > 0) head = "Глава " + std::to_string((int)it.ch);
                        if (sstr(it.s_grp)[0]) { if (!head.empty()) head += " · "; head += group_label(it.tabi, sstr(it.s_grp)); }
                        text(g, ex + P(22), ey, head, 15.f, 0, g_th.accent, 0.9f);
                        ey += P(21);
                    }
                    if (it.who == 'L' || it.who == 'J') {
                        text(g, ex, ey, it.who == 'L' ? "ТОЛЬКО ЛЮСИЯ — награда/условие за неё"
                                                       : "ТОЛЬКО ДЖЕЙСОН — награда/условие за него", 15.f, 1, g_th.orange, 0.95f);
                        ey += P(21);
                    }
                    if (wn[0]) for (auto& l : wrap_text(wn, 92, 4)) { text(g, ex, ey, l, 15.f, 0, g_th.orange, 0.92f); ey += P(21); }
                    if (wh[0]) for (auto& l : wrap_text(wh, 92, 3)) { text(g, ex, ey, l, 15.f, 0, g_th.dim, 0.95f); ey += P(21); }
                    if (desc[0]) for (auto& l : wrap_text(desc, 92, 6)) { text(g, ex, ey, l, 15.f, 0, g_th.text, 0.85f); ey += P(21); }
                    for (int si = 1; si <= it.subs_n; si++) {
                        bool sv = g_sub[it.subs_first + si - 1] != 0;
                        float sx = ex, sy = ey;
                        bool sh2 = hover(sx, sy, P(420), P(22));
                        rect(g, sx, sy + P(1), P(18), P(18), sv ? g_th.accent : g_th.panel2, sv ? 0.9f : 0.7f, P(5));
                        outline(g, sx, sy + P(1), P(18), P(18), sv ? g_th.accent : g_th.border, 0.8f, P(5), P(1.2f));
                        if (sv) icon(g, "check", sx + P(3), sy + P(4), 12.f, g_th.bg, 1.f);
                        text(g, sx + P(24), sy, sstr(CD_SUB_STR[it.subs_first + si - 1]), 15.f, 0, sv ? g_th.dim : g_th.text, 0.9f);
                        if (sh2 && g_ms.clicked) { set_sub(id, si, !sv); sfx(sv ? "uncheck" : "check"); }
                        ey += P(23);
                    }
                    if (it.x != 0 || it.y != 0 || it.tabi == 2) {
                        float kx = ex;
                        if (it.x != 0 || it.y != 0) {
                            char cb[96];
                            snprintf(cb, sizeof cb, "%s: %.0f, %.0f", it.approx ? "≈ район" : "Координаты", it.x, it.y);
                            text(g, kx, ey + P(5), cb, 14.5f, 0, g_th.dim, 0.9f);
                            kx += mtext(g, cb, 14.5f, 0) + P(14);
                            if (button(cc, kx, ey, P(96), P(30), "GPS", false, 14.5f, 1, "gps")) request_waypoint(it);
                            kx += P(104);
                            if (it.tabi == 2 && strcmp(sstr(it.s_grp), "w_base") == 0) {
                                if (button(cc, kx, ey, P(150), P(30), "Ammu-Nation", false, 14.5f, 1)) request_waypoint_shop(it);
                            }
                        } else if (it.tabi == 2) {
                            if (button(cc, kx, ey, P(150), P(30), "Ammu-Nation", false, 14.5f, 1)) request_waypoint_shop(it);
                        }
                    }
                }
                y += ch_h + P(7);
                drawn++;
            }
            if (clip) draw->pop_clip_rect(draw->ctx);
        }

        // ---- скроллбар ----
        {
            int n = (int)g_ui.vis.size();
            float tx = g.vw - P(22), tw = P(10);
            float ty0 = yl0, th = yl1 - yl0;
            rect(g, tx, ty0, tw, th, g_th.panel2, 0.55f, P(5));
            if (n > 0) {
                float frac = drawn > 0 ? (float)drawn / (float)n : 0.05f;
                if (frac > 1.f) frac = 1.f;
                if (frac < 0.03f) frac = 0.03f;
                float thumb_h = std::max(P(46), th * frac);
                float maxs = (float)std::max(1, n - 1);
                float pos = (float)g_ui.scroll / maxs;
                float thumb_y = ty0 + (th - thumb_h) * pos;
                bool hv = hover(tx - P(8), ty0, tw + P(16), th);
                rect(g, tx, thumb_y, tw, thumb_h, g_th.accent, (hv || g_sb_drag) ? 0.95f : 0.72f, P(5));
                if (g_ms.clicked && hv) g_sb_drag = true;
                if (!g_ms.down) g_sb_drag = false;
                if (g_sb_drag) {
                    float denom = std::max(1.f, th - thumb_h);
                    float rel = (g_ms.y - ty0 - thumb_h * 0.5f) / denom;
                    if (rel < 0) rel = 0;
                    if (rel > 1) rel = 1;
                    g_ui.scroll = (int)(rel * maxs + 0.5f);
                }
            }
        }

        // ---- футер ----
        {
            std::string info = "Строка " + std::to_string(g_ui.scroll + 1) + " / " + std::to_string((int)g_ui.vis.size()) +
                               "   ·   ↑↓ PgUp PgDn Home End — прокрутка   ·   ← → — вкладки   ·   Enter — поиск   ·   F3 — закрыть";
            text(g, L, g.vh - P(48), info, 13.f, 0, g_th.dim, 0.8f);
            std::string st = "Авто:  Сюжет: ";
            st += g_story_active_text.empty() ? "—" : g_story_active_text;
            st += "  ·  Нативы: "; st += (g_native_ok ? "да" : "нет");
            st += "  ·  Позиция: ";
            if (g_player_has) { char b[48]; snprintf(b, sizeof b, "%.0f, %.0f", g_px, g_py); st += b; } else st += "—";
            {
                char b2[200];
                snprintf(b2, sizeof b2, "  ·  Изучено: жив. %s (%d) / трансп. %s (%d)  ·  Сохранение: %s",
                         g_disc_prev_a < 0 ? "?" : std::to_string(g_disc_prev_a).c_str(), g_disc_marked_a,
                         g_disc_prev_v < 0 ? "?" : std::to_string(g_disc_prev_v).c_str(), g_disc_marked_v,
                         g_blob_state == 1 ? ("blob gen " + std::to_string((long long)g_blob_gen)).c_str() : "нет связи");
                st += b2;
            }
            text(g, L, g.vh - P(26), st, 12.5f, 0, g_th.dim, 0.7f);
        }

        // ---- панель настроек уведомлений (анимация открытия) ----
        {
            static float notif_anim = 0.f;
            notif_anim += ((g_ui.notif_open ? 1.f : 0.f) - notif_anim) * std::min(1.f, g_dt * 12.f);
            if (notif_anim > 0.01f) {
                float na = ease_out(std::min(1.f, notif_anim));
                float dy = (1.f - na) * P(28);
                float pw = P(660), ph = P(640);
                float px = (g.vw - pw) * 0.5f, py = (g.vh - ph) * 0.5f + dy;
                rect(g, 0, 0, g.vw, g.vh, g_th.bg, 0.55f * na, 0.f);
                rect(g, px, py, pw, ph, g_th.panel, 0.985f * na, P(14));
                outline(g, px, py, pw, ph, g_th.accent, 0.6f * na, P(14), P(1.4f));
                text(g, px + P(26), py + P(18), "Уведомления", 24.f, 2, g_th.text, na);
                float ry = py + P(70);
                float ry_unused = 0;
                (void)ry_unused;
                auto row = [&](bool& val, const char* label) {
                    bool h = notif_anim > 0.9f && hover(px + P(26), ry, pw - P(52), P(40));
                    rect(g, px + P(26), ry, P(28), P(28), val ? g_th.accent : g_th.panel2, (val ? 0.95f : 0.8f) * na, P(7));
                    outline(g, px + P(26), ry, P(28), P(28), val ? g_th.accent : g_th.border, 0.9f * na, P(7), P(1.4f));
                    if (val) icon(g, "check", px + P(30), ry + P(4), 20.f, g_th.bg, na);
                    text(g, px + P(66), ry + P(3), label, 17.f, 0, g_th.text, 0.95f * na);
                    if (h && g_ms.clicked) { val = !val; sfx("click"); }
                    ry += P(44);
                };
                row(g_ui.notif_master, "Все уведомления");
                for (int i = 0; i < 10; i++) row(g_ui.notif[i], NLAB[i]);
                if (notif_anim > 0.8f &&
                    button(cc, px + pw - P(190), py + ph - P(60), P(164), P(44), "Закрыть", false, 16.f, 1)) g_ui.notif_open = false;
            }
        }

        // ---- свой курсор ----
        if (g_ms.ok) {
            float cx = g_ms.x, cy = g_ms.y;
            rect(g, cx - P(5), cy - P(5), P(10), P(10), g_th.accent, 0.95f, P(5));
            outline(g, cx - P(8), cy - P(8), P(16), P(16), g_th.text, 0.6f, P(8), P(1.3f));
        }
    }

    // ---- тосты ----
    if (g_tcur_on && g_tcur.dur > 0) {
        Toast& tt = g_tcur;
        const float TWu = 520.f;
        const float LH = 22.f;
        float THu = 46.f + LH * (float)tt.lines.size() + 10.f;
        float es = ease_out(g_toast_in);
        float x = g.vw - P(TWu + 22) + (1.f - es) * P(TWu + 48);
        float y = P(64);
        static const float WARN_BG[3] = {0.22f, 0.06f, 0.08f};
        static const float FOUND_BG[3] = {0.03f, 0.16f, 0.17f};
        const float* bgc; const float* acc;
        if (tt.kind == 1) { bgc = WARN_BG; acc = g_th.warn; }
        else if (tt.kind == 2) { bgc = FOUND_BG; acc = g_th.teal; }
        else { bgc = g_th.panel; acc = g_th.accent; }
        float pulse = 0.86f + 0.14f * (float)std::sin(tnow * 5.0);
        rect(g, x, y, P(TWu), P(9), bgc, 0.95f, P(10));
        rect(g, x, y, P(TWu), P(THu), bgc, 0.95f, P(10));
        outline(g, x, y, P(TWu), P(THu), acc, 0.5f, P(10), P(1.2f));
        text(g, x + P(18), y + P(10), tt.title, 17.f, 1, acc, pulse);
        for (size_t i = 0; i < tt.lines.size(); i++)
            text(g, x + P(18), y + P(36 + LH * (float)i), tt.lines[i], 15.f, 0, g_th.text, 0.95f);
        float frac = 1.f - (float)(tt.t / tt.dur);
        if (frac < 0) frac = 0;
        if (frac > 1) frac = 1;
        if (frac > 0.01f) {
            float bx0 = x + P(12), bw0 = (P(TWu) - P(24)) * frac, by0 = y + P(THu) - P(9), bh0 = P(3);
            if (draw->size >= offsetof(vise_draw_api_v1, draw_rect_gradient) + sizeof(void*) && draw->draw_rect_gradient) {
                draw->draw_rect_gradient(draw->ctx, bx0, by0, bw0, bh0,
                                         acc[0], acc[1], acc[2], 0.9f,
                                         g_th.accent2[0], g_th.accent2[1], g_th.accent2[2], 0.04f,
                                         VISE_GRADIENT_HORIZONTAL);
            } else {
                rect(g, bx0, by0, bw0, bh0, acc, 0.8f, P(1.5f));
            }
        }
    }
}

} // namespace cd
