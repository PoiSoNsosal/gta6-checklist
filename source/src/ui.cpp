// UI: окно чек-листа на draw-API VISE (register_hud), ввод (мышь Win32 + register_key),
// анимации (звёздный «созвездия»-фон, плавные ховеры, прогресс-бар, тосты), иконки (canvas).
#include "app.h"
#include "photos.h"
#include "map_data.h"
#include <windows.h>
#include <shellapi.h>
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
// палитры (6 встроенных, выбор в «Настройках»; .data\checklist_theme.ini — своя палитра)
// ---------------------------------------------------------------------------
struct Theme {
    float bg[3], panel[3], panel2[3], border[3], accent[3], accent2[3];
    float text[3], dim[3], good[3], warn[3], orange[3], teal[3];
};

static const Theme PALETTES[] = {
    // 0 Фиолетовая (по умолчанию)
    {{0.043f, 0.040f, 0.062f}, {0.082f, 0.075f, 0.114f}, {0.115f, 0.100f, 0.170f},
     {0.215f, 0.185f, 0.330f}, {0.650f, 0.420f, 1.000f}, {0.430f, 0.290f, 0.920f},
     {0.950f, 0.930f, 1.000f}, {0.560f, 0.520f, 0.680f}, {0.490f, 0.890f, 0.550f},
     {1.000f, 0.480f, 0.360f}, {1.000f, 0.700f, 0.360f}, {0.390f, 0.860f, 0.810f}},
    // 1 Синяя
    {{0.031f, 0.043f, 0.078f}, {0.059f, 0.078f, 0.125f}, {0.086f, 0.114f, 0.184f},
     {0.153f, 0.204f, 0.341f}, {0.359f, 0.612f, 1.000f}, {0.208f, 0.388f, 0.878f},
     {0.929f, 0.949f, 1.000f}, {0.518f, 0.576f, 0.706f}, {0.427f, 0.851f, 0.576f},
     {0.980f, 0.431f, 0.365f}, {1.000f, 0.694f, 0.376f}, {0.349f, 0.812f, 0.867f}},
    // 2 Изумруд
    {{0.024f, 0.051f, 0.039f}, {0.047f, 0.086f, 0.071f}, {0.075f, 0.129f, 0.106f},
     {0.129f, 0.243f, 0.196f}, {0.239f, 0.851f, 0.588f}, {0.110f, 0.580f, 0.408f},
     {0.910f, 1.000f, 0.953f}, {0.459f, 0.639f, 0.561f}, {0.561f, 0.933f, 0.510f},
     {1.000f, 0.478f, 0.365f}, {0.965f, 0.729f, 0.373f}, {0.392f, 0.871f, 0.843f}},
    // 3 Янтарь
    {{0.055f, 0.039f, 0.024f}, {0.102f, 0.075f, 0.047f}, {0.153f, 0.114f, 0.075f},
     {0.290f, 0.204f, 0.118f}, {0.980f, 0.659f, 0.298f}, {0.855f, 0.459f, 0.153f},
     {1.000f, 0.957f, 0.910f}, {0.678f, 0.590f, 0.494f}, {0.561f, 0.871f, 0.471f},
     {1.000f, 0.443f, 0.333f}, {1.000f, 0.780f, 0.400f}, {0.412f, 0.847f, 0.816f}},
    // 4 Роза
    {{0.063f, 0.031f, 0.047f}, {0.110f, 0.055f, 0.078f}, {0.161f, 0.086f, 0.122f},
     {0.325f, 0.141f, 0.208f}, {1.000f, 0.420f, 0.545f}, {0.808f, 0.227f, 0.408f},
     {1.000f, 0.925f, 0.941f}, {0.690f, 0.514f, 0.588f}, {0.510f, 0.875f, 0.576f},
     {1.000f, 0.541f, 0.329f}, {1.000f, 0.729f, 0.408f}, {0.416f, 0.847f, 0.878f}},
    // 5 Бирюза
    {{0.024f, 0.047f, 0.063f}, {0.047f, 0.078f, 0.098f}, {0.071f, 0.114f, 0.141f},
     {0.122f, 0.231f, 0.290f}, {0.220f, 0.851f, 0.941f}, {0.114f, 0.545f, 0.769f},
     {0.918f, 0.976f, 1.000f}, {0.475f, 0.608f, 0.671f}, {0.510f, 0.914f, 0.561f},
     {1.000f, 0.459f, 0.400f}, {1.000f, 0.714f, 0.400f}, {0.349f, 0.914f, 0.867f}},
};
static const int N_PALETTES = (int)(sizeof(PALETTES) / sizeof(PALETTES[0]));
static const char* PAL_RU[] = {"Фиолетовая", "Синяя", "Изумруд", "Янтарь", "Роза", "Бирюза"};
static const char* PAL_EN[] = {"Violet", "Blue", "Emerald", "Amber", "Rose", "Cyan"};

static Theme g_th = PALETTES[0];
static int  g_theme_cur = 0;          // индекс применённой палитры (-1 = своя из ini)
static bool g_theme_tried = false;

static void apply_palette(int idx) {
    if (idx < 0 || idx >= N_PALETTES) idx = 0;
    g_th = PALETTES[idx];
    g_theme_cur = idx;
    g_theme_tried = true;
}

static void read_theme() {
    if (g_theme_tried) return;
    g_theme_tried = true;
    g_th = PALETTES[0];
    g_theme_cur = 0;
    // путь: ...\scripts\.data\checklist_theme.ini — берём от vise_core.dll
    char buf[MAX_PATH] = {0};
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    std::string path;
    if (core && GetModuleFileNameA(core, buf, MAX_PATH)) {
        std::string p(buf); size_t pos = p.find_last_of("\\/");
        path = (pos == std::string::npos ? std::string("") : p.substr(0, pos + 1)) + "scripts\\.data\\checklist_theme.ini";
    } else path = "D:\\Games\\vodka\\scripts\\.data\\checklist_theme.ini";
    FILE* f = fopen(path.c_str(), "rb");
    if (f) {
        bool any = false;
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
            if (dst) { dst[0] = r / 255.f; dst[1] = g / 255.f; dst[2] = b / 255.f; any = true; }
        }
        fclose(f);
        if (any && !g_ui.theme_has_sel) g_theme_cur = -1;   // своя палитра из ini
    }
    if (g_ui.theme_has_sel) apply_palette(g_ui.theme_sel);   // выбор в настройках важнее ini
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

// ---- иконки: ОДИН canvas-атлас на все иконки ----
// VISE-оверлей держит максимум kMaxLiveCanvases = 16 canvas'ов на всех (и Kerosene через
// ViceHook-мост тоже их создаёт), поэтому 23 отдельных canvas'а не влезали: иконки после 16-й
// (plus/minus/chevron/lock) не рисовались. Теперь все иконки в одной текстуре-атласе,
// нужная вырезается clip-прямоугольником.
static uint32_t g_atlas_canvas = 0;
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
    // ВАЖНО: оверлей VISE режет live-canvas'ы по kMaxLiveCanvasDim = 1024 и 1M пикселей
    // (атлас 1196x52 в 2.1.0 не создался → все иконки пропали). Атлас — сетка 12x2 (624x104).
    uint32_t id = g.d->create_canvas(g.d->ctx, (uint32_t)CD_ATLAS_W, (uint32_t)CD_ATLAS_H);
    if (!id) {
        log_line("icons: create_canvas(" + std::to_string(CD_ATLAS_W) + "x" + std::to_string(CD_ATLAS_H) + ") failed — иконок не будет");
        return;
    }
    if (g.d->update_canvas(g.d->ctx, id, ICON_ATLAS, (size_t)CD_ATLAS_W * CD_ATLAS_H * 4, (uint32_t)CD_ATLAS_W * 4) != 0)
        g_atlas_canvas = id;
    else
        log_line("icons: update_canvas failed");
}

static void icon(const G& g, const char* name, float x, float y, float sz, const float c[3], float a) {
    if (!g_atlas_canvas) return;
    int i = icon_index(name);
    if (i < 0) return;
    float spx = sz * g.S;                 // размер иконки в px (глиф 48px)
    if (spx < 1.0f) return;
    float k = spx / 48.0f;                // масштаб: клетка атласа 52px → 52*k
    float pad = 2.0f * k;                 // поля 2px с каждой стороны клетки
    int cols = CD_ATLAS_COLS > 0 ? CD_ATLAS_COLS : 1;
    int col = i % cols, row = i / cols;
    float ax = x - (float)(col * CD_ATLAS_CELL) * k - pad;
    float ay = y - (float)(row * CD_ATLAS_CELL) * k - pad;
    bool clip = g.d->size >= offsetof(vise_draw_api_v1, pop_clip_rect) + sizeof(void*) &&
                g.d->push_clip_rect != nullptr && g.d->pop_clip_rect != nullptr;
    if (clip) g.d->push_clip_rect(g.d->ctx, x, y, spx, spx);
    g.d->draw_canvas(g.d->ctx, g_atlas_canvas, ax, ay, (float)CD_ATLAS_W * k, (float)CD_ATLAS_H * k,
                     c[0], c[1], c[2], a);
    if (clip) g.d->pop_clip_rect(g.d->ctx);
}

// векторный шеврон (стрелка вниз/вверх) — для кнопки раскрытия карточки
static void chevron(const G& g, float cx, float cy, float hw, float hh, bool up, const float c[3], float a) {
    float th = std::max(1.5f, 2.0f * g.S);
    if (up) {
        g.d->draw_line(g.d->ctx, cx - hw, cy + hh, cx, cy - hh, c[0], c[1], c[2], a, th);
        g.d->draw_line(g.d->ctx, cx, cy - hh, cx + hw, cy + hh, c[0], c[1], c[2], a, th);
    } else {
        g.d->draw_line(g.d->ctx, cx - hw, cy - hh, cx, cy + hh, c[0], c[1], c[2], a, th);
        g.d->draw_line(g.d->ctx, cx, cy + hh, cx + hw, cy - hh, c[0], c[1], c[2], a, th);
    }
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

// ---------------------------------------------------------------------------
// вкладка «Настройки»
// ---------------------------------------------------------------------------
static const char* NLAB_RU[N_CATS] = {
    "Сюжет и миссии", "Автоотметка: оружие", "Автоотметка: коллекции", "Автоотметка: животные",
    "Автоотметка: транспорт", "Автоотметка: ограбления", "Рядом: транспорт", "Рядом: животные",
    "Рядом: прочее", "Системные (GPS и пр.)", "Автоотметка: испытания и спортзалы", "Новая версия мода (GitHub)"};
static const char* NLAB_EN[N_CATS] = {
    "Story & missions", "Auto-mark: weapons", "Auto-mark: collectibles", "Auto-mark: animals",
    "Auto-mark: vehicles", "Auto-mark: robberies", "Nearby: vehicles", "Nearby: animals",
    "Nearby: other", "System (GPS etc.)", "Auto-mark: stunts & gyms", "New mod version (GitHub)"};

static const char* URL_GITHUB = "https://github.com/PoiSoNsosal/gta6-checklist/?tab=readme-ov-file";
static const char* URL_PORTWATCH = "https://portwatch-vi.xyz/mods/#gta-6-100";

static void settings_page(const Ctx& cc, double tnow) {
    const G& g = cc.g;
    auto P = [&](float v) { return v * g.S; };
    const float L = P(26), R = g.vw - P(26);
    const float top = P(122), bot = g.vh - P(62);

    // ---- левая колонка: уведомления ----
    const float lw = P(540);
    {
        float lx = L, ly = top, lh = bot - top;
        rect(g, lx, ly, lw, lh, g_th.panel, 0.88f, P(14));
        outline(g, lx, ly, lw, lh, g_th.border, 0.65f, P(14), P(1.0f));
        text(g, lx + P(22), ly + P(12), T("Уведомления", "Notifications"), 21.f, 2, g_th.text, 1.f);
        float yy = ly + P(50);
        auto row = [&](bool& val, const std::string& label, bool master) {
            bool h = hover(lx + P(18), yy, lw - P(36), P(36));
            float bx = lx + P(22), bs = P(24);
            rect(g, bx, yy + P(4), bs, bs, val ? g_th.accent : g_th.panel2, val ? 0.95f : 0.8f, P(6));
            outline(g, bx, yy + P(4), bs, bs, val ? g_th.accent : (h ? g_th.accent : g_th.border), 0.9f, P(6), P(1.4f));
            if (val) icon(g, "check", bx + P(3), yy + P(7), 18.f, g_th.bg, 1.0f);
            text(g, bx + bs + P(12), yy + P(6), label, master ? 16.5f : 15.f, master ? 1 : 0,
                 master ? g_th.text : (val ? g_th.text : g_th.dim), 0.95f);
            if (h && g_ms.clicked) { val = !val; persist_settings_now(); sfx("click"); }
            yy += P(37);
        };
        row(g_ui.notif_master, T("Все уведомления", "All notifications"), true);
        for (int i = 0; i < N_CATS; i++) row(g_ui.notif[i], g_ui.lang_en ? NLAB_EN[i] : NLAB_RU[i], false);
    }

    // ---- правая колонка ----
    const float rx = L + lw + P(20), rw = R - rx;
    float y = top;

    // Внешний вид: палитра
    text(g, rx, y, T("Внешний вид · палитра", "Appearance · palette"), 18.5f, 2, g_th.text, 1.f);
    y += P(30);
    {
        float d = P(42);
        for (int i = 0; i < N_PALETTES; i++) {
            float x = rx + i * (d + P(12));
            bool cur = (g_theme_cur == i);
            bool hov = hover(x - P(3), y - P(3), d + P(6), d + P(6));
            const Theme& pt = PALETTES[i];
            rect(g, x, y, d, d, pt.accent, 0.95f, d * 0.5f);
            rect(g, x + d * 0.24f, y + d * 0.24f, d * 0.52f, d * 0.52f, pt.bg, 0.95f, d * 0.26f);
            outline(g, x - P(3), y - P(3), d + P(6), d + P(6), cur ? g_th.text : (hov ? g_th.accent : g_th.border),
                    cur ? 0.95f : 0.8f, (d + P(6)) * 0.5f, cur ? P(2.2f) : P(1.2f));
            if (hov && g_ms.clicked) {
                g_ui.theme_sel = i; g_ui.theme_has_sel = true;
                apply_palette(i); persist_settings_now(); sfx("click");
            }
        }
        const char* pname = g_ui.lang_en ? PAL_EN[g_theme_cur < 0 ? 0 : g_theme_cur] : PAL_RU[g_theme_cur < 0 ? 0 : g_theme_cur];
        std::string pl = g_theme_cur < 0 ? std::string(T("Своя (checklist_theme.ini)", "Custom (checklist_theme.ini)"))
                                         : std::string(T("Палитра: ", "Palette: ")) + pname;
        text(g, rx + N_PALETTES * (d + P(12)) + P(4), y + P(11), pl, 15.5f, 1, g_th.text, 0.92f);
    }
    y += P(42) + P(20);

    // Синхронизация с сейвом
    text(g, rx, y, T("Синхронизация с сейвом", "Sync with save"), 18.5f, 2, g_th.text, 1.f);
    y += P(30);
    if (button(cc, rx, y, P(280), P(40), T("Синхронизировать с сейвом", "Sync with save"), false, 15.f, 1)) {
        sync_with_save_manual();
    }
    text(g, rx + P(292), y + P(10), T("снимет лишние отметки и отметит найденное в игре", "clears wrong marks, marks what the save shows"),
         14.f, 0, g_th.dim, 0.9f);
    y += P(40) + P(18);

    // Язык
    text(g, rx, y, T("Язык интерфейса", "Interface language"), 18.5f, 2, g_th.text, 1.f);
    y += P(30);
    if (button(cc, rx, y, P(130), P(40), "Русский", !g_ui.lang_en, 15.f, 1)) {
        if (g_ui.lang_en) { g_ui.lang_en = false; persist_settings_now(); g_ui.vis_dirty = true; }
    }
    if (button(cc, rx + P(138), y, P(130), P(40), "English", g_ui.lang_en, 15.f, 1)) {
        if (!g_ui.lang_en) { g_ui.lang_en = true; persist_settings_now(); g_ui.vis_dirty = true; }
    }
    y += P(40) + P(18);

    // О моде: версия, проверка обновлений, ссылки
    text(g, rx, y, T("О моде", "About"), 18.5f, 2, g_th.text, 1.f);
    y += P(30);
    {
        text(g, rx, y + P(9), std::string(T("Версия ", "Version ")) + MOD_VERSION, 16.f, 1, g_th.text, 0.95f);
        int us = update_check_state();
        std::string btnt = us == 1 ? T("Проверяю…", "Checking…") : T("Проверить обновления", "Check for updates");
        if (button(cc, rx + P(150), y, P(220), P(38), btnt, false, 14.5f, 1)) {
            if (us != 1) update_check_request(true);
        }
        std::string stt;
        if (us == 3) stt = std::string(T("Доступно: v", "Available: v")) + update_latest_version();
        else if (us == 2) stt = T("Установлена последняя версия", "You have the latest version");
        else if (us == 4) stt = T("Не удалось проверить (нет сети?)", "Check failed (offline?)");
        else if (us == 1) stt = T("Проверяется…", "Checking…");
        if (!stt.empty()) text(g, rx + P(382), y + P(10), stt, 14.5f, 0, us == 3 ? g_th.accent : g_th.dim, 0.95f);
        y += P(38) + P(10);
        if (button(cc, rx, y, P(200), P(40), "GitHub", false, 15.f, 1, "github")) {
            ShellExecuteA(nullptr, "open", URL_GITHUB, nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (button(cc, rx + P(210), y, P(200), P(40), "PortWatch", false, 15.f, 1, "globe")) {
            ShellExecuteA(nullptr, "open", URL_PORTWATCH, nullptr, nullptr, SW_SHOWNORMAL);
        }
        y += P(40) + P(18);
    }

    // Чек-лист в JSON: экспорт / импорт
    text(g, rx, y, T("Чек-лист в JSON", "Checklist JSON"), 18.5f, 2, g_th.text, 1.f);
    y += P(30);
    {
        if (button(cc, rx, y, P(220), P(40), T("Экспорт в JSON", "Export to JSON"), false, 15.f, 1)) {
            std::string path; int cnt = 0;
            if (export_checklist_json(path, cnt)) {
                std::string nm = path; size_t sl = nm.find_last_of("\\/"); if (sl != std::string::npos) nm = nm.substr(sl + 1);
                push_toast(0, T("Экспорт готов", "Export done"),
                           {nm + "  ·  " + std::to_string(cnt) + T(" отметок", " marks"), export_dir()}, 9.0, 9);
            } else {
                push_toast(1, T("Не удалось экспортировать", "Export failed"), {export_dir()}, 8.0, 9);
            }
        }
        static double imp_arm_until = 0.0;
        bool armed = tnow < imp_arm_until;
        std::string ilabel = armed ? T("Точно импортировать? Заменит отметки", "Confirm import? Replaces marks")
                                   : std::string(T("Импорт из JSON", "Import from JSON"));
        float iw = armed ? P(360) : P(220);
        if (button(cc, rx + P(230), y, iw, P(40), ilabel, armed, 15.f, 1)) {
            if (!armed) {
                imp_arm_until = tnow + 5.0;
            } else {
                imp_arm_until = 0.0;
                std::string path; int nd = 0, ns = 0; std::string err;
                if (import_checklist_json(path, nd, ns, err)) {
                    std::string nm = path; size_t sl = nm.find_last_of("\\/"); if (sl != std::string::npos) nm = nm.substr(sl + 1);
                    push_toast(2, T("Импорт выполнен", "Import done"),
                               {std::to_string(nd) + T(" отметок, ", " marks, ") + std::to_string(ns) + T(" подзадач", " subtasks"), nm}, 9.0, 9);
                } else {
                    push_toast(1, T("Импорт не выполнен", "Import failed"),
                               {err == "no file" ? T("В папке нет .json файлов:", "No .json files in the folder:")
                                                 : std::string(T("Не удалось прочитать файл из ", "Cannot read a file from ")) + export_dir()}, 9.0, 9);
                }
            }
        }
        y += P(40) + P(8);
        text(g, rx, y, std::string(T("Папка: ", "Folder: ")) + export_dir() + T("  ·  импорт берёт самый свежий .json", "  ·  import picks the newest .json"),
             13.5f, 0, g_th.dim, 0.85f);
    }
}

// ---------------------------------------------------------------------------
// строка поиска (общая для списка и карты)
// ---------------------------------------------------------------------------
static void search_row(const Ctx& cc, double tnow) {
    const G& g = cc.g;
    auto P = [&](float v) { return v * g.S; };
    const float L = P(26), R = g.vw - P(26);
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
        if (shown.empty()) text(g, L + P(36), ysearch + P(9), T("Поиск…  (Enter или клик; Tab — РУС/EN)", "Search…  (Enter or click; Tab — RU/EN)"), 16.5f, 0, g_th.dim, 0.75f);
        else text(g, L + P(36), ysearch + P(9), shown, 16.5f, 0, g_th.text, 0.98f);
        if (g_ui.search_mode) {
            text(g, g.vw - L - P(14), ysearch + P(10), g_ui.lang_en ? "EN" : "RU", 15.f, 1, g_th.accent, 0.95f, 2);
        } else if (!g_ui.search.empty()) {
            text(g, g.vw - L - P(14), ysearch + P(10), std::to_string((int)g_ui.vis.size()) + T(" найдено", " found"), 15.f, 0, g_th.dim, 0.9f, 2);
        }
    }
}

// ---------------------------------------------------------------------------
// Вкладка «Карта» (2.2.0): подложка GTAVIMap by Jean Ropke (imagery © Rockstar Games)
// ---------------------------------------------------------------------------
unsigned g_map_tabs_on = 0x2FEu;         // биты 1..MAP_FILTER_TABS: 1..7 + 9 (Активности); у Испытаний-челленджей нет координат
bool     g_map_hide_done = false;

// ---- тайлы подложки: пирамида уровней (map_data.h), кэш canvas'ов с LRU ----
// VISE: kMaxLiveCanvases = 16 (атлас иконок 1 + фото на карте ≤ 2 + тайлы ≤ 12 = 15).
// Грузим не больше одного нового тайла за кадр (декод JPEG 1024² + загрузка — десятки мс),
// а не загрузившиеся тайлы запоминаем в негативном кэше: иначе stb-декод и create_canvas
// повторялись каждый кадр для каждого видимого тайла (лаг карты в 2.2.0-dev).
static std::unordered_map<int, uint32_t> g_mtiles;   // key: (lev<<12)|(col<<6)|row → canvas
static std::deque<int> g_mt_lru;
static std::unordered_set<int> g_mt_fail;             // ключи, которые не грузятся (нет файла/ошибка)
static const int MAP_TILE_CAP = 12;
static const int MAP_TILE_LOADS_PER_FRAME = 1;
static int   g_mt_loads_frame = 0;
static int   g_mt_created = 0, g_mt_failed = 0;
static float g_map_cx = -2400.f, g_map_cy = 800.f;
static float g_map_zoom = 1.0f;
static float g_map_zoom_max = 34.0f;
static int   g_map_sel = 0, g_map_hover = 0;
static int   g_map_lev_cur = 0;
static bool  g_map_drag = false;
static float g_map_drag_x = 0, g_map_drag_y = 0, g_map_drag_cx = 0, g_map_drag_cy = 0;
static const vise_draw_api_v1* g_last_draw = nullptr;

static int mt_key(int lev, int col, int row) { return (lev << 12) | (col << 6) | row; }

static void mt_destroy_oldest() {
    if (g_mt_lru.empty()) return;
    int old = g_mt_lru.front(); g_mt_lru.pop_front();
    auto oit = g_mtiles.find(old);
    if (oit != g_mtiles.end()) {
        if (oit->second && g_last_draw) g_last_draw->destroy_canvas(g_last_draw->ctx, oit->second);
        g_mtiles.erase(oit);
    }
}

void map_unload() {
    if (g_last_draw) {
        for (auto& kv : g_mtiles) if (kv.second) g_last_draw->destroy_canvas(g_last_draw->ctx, kv.second);
    }
    if (g_mt_created || g_mt_failed)
        log_line("map: тайлов загружено " + std::to_string(g_mt_created) + ", не загружено " + std::to_string(g_mt_failed));
    g_mtiles.clear();
    g_mt_lru.clear();
    g_mt_fail.clear();
    g_mt_loads_frame = 0;
    g_mt_created = g_mt_failed = 0;
    photo_set_cache_limit(8, g_last_draw);
}

static uint32_t map_tile_get(int lev, int col, int row) {
    if (!g_last_draw) return 0;
    int key = mt_key(lev, col, row);
    auto it = g_mtiles.find(key);
    if (it != g_mtiles.end()) {
        for (size_t i = 0; i < g_mt_lru.size(); i++) if (g_mt_lru[i] == key) { g_mt_lru.erase(g_mt_lru.begin() + i); break; }
        g_mt_lru.push_back(key);
        return it->second;
    }
    if (g_mt_fail.count(key)) return 0;
    if (g_mt_loads_frame >= MAP_TILE_LOADS_PER_FRAME) return 0;
    char nm[64];
    snprintf(nm, sizeof nm, "map_L%d_%d_%d.jpg", lev, col, row);
    std::string path = scripts_dir() + "checklist_map\\" + nm;
    if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) {
        g_mt_fail.insert(key); g_mt_failed++;
        return 0;
    }
    // место под новый canvas готовим ДО create_canvas: на лимите 16 создание иначе падает
    while ((int)g_mtiles.size() >= MAP_TILE_CAP) mt_destroy_oldest();
    g_mt_loads_frame++;
    uint32_t cv = jpeg_canvas_file(g_last_draw, path);
    if (!cv) {
        g_mt_fail.insert(key); g_mt_failed++;
        if (g_mt_failed <= 3) log_line("map: тайл не загружен " + std::string(nm));
        return 0;
    }
    g_mtiles[key] = cv;
    g_mt_lru.push_back(key);
    g_mt_created++;
    return cv;
}

static void map_zoom_step(int dir) {
    g_map_zoom = dir > 0 ? std::min(g_map_zoom_max, g_map_zoom * 1.25f)
                         : std::max(0.5f, g_map_zoom / 1.25f);
}

// значок метки (как на карте jeanropke): по группе/вкладке
static const char* map_icon_for(const CDItem& it) {
    const char* gp = sstr(it.s_grp);
    if (std::strncmp(gp, "card-", 5) == 0) return "mcard";
    if (std::strcmp(gp, "c_meteor") == 0) return "mmeteor";
    if (std::strcmp(gp, "c_watch") == 0) return "mwatch";
    if (std::strcmp(gp, "c_mag") == 0) return "mbook";
    if (std::strcmp(gp, "c_flamingo") == 0) return "mflam";
    if (std::strcmp(gp, "c_playlist") == 0) return "mnote";
    if (std::strcmp(gp, "c_medit") == 0) return "mmedit";
    if (std::strcmp(gp, "c_murals") == 0) return "mcam";
    if (std::strcmp(gp, "c_waink_scul") == 0) return "mflower";
    if (std::strcmp(gp, "c_waink_cur") == 0) return "mstar";
    if (std::strcmp(gp, "c_waink_land") == 0) return "mland";
    if (std::strcmp(gp, "c_ahol") == 0) return "mmoon";
    if (std::strcmp(gp, "t_basejump") == 0) return "mpara";
    if (std::strcmp(gp, "t_race") == 0 || std::strcmp(gp, "t_racechal") == 0 || std::strcmp(gp, "t_drone") == 0) return "mrace";
    if (std::strcmp(gp, "t_fishing") == 0 || std::strcmp(gp, "a_fishing") == 0) return "mfish";
    switch (it.tabi) {
        case 1: return "mcrim";
        case 2: return "mweapon";
        case 3: return "mcar";
        case 4: return "mfish";
        case 5: return "mchest";
        case 6: return "msafe";
        case 7: return "mgym";
        case 8: return "mramp";
        case 9: return "mramp";
    }
    return "mramp";
}

static const float* map_tab_col(int tab) {
    static const float COL[9][3] = {
        {0.65f, 0.42f, 1.00f}, {1.00f, 0.70f, 0.36f}, {0.39f, 0.86f, 0.81f}, {0.49f, 0.89f, 0.55f},
        {1.00f, 0.85f, 0.35f}, {1.00f, 0.48f, 0.36f}, {0.60f, 0.75f, 1.00f}, {0.90f, 0.62f, 0.95f},
        {0.95f, 0.47f, 0.62f},
    };
    if (tab < 1) tab = 1;
    if (tab > 9) tab = 9;
    return COL[tab - 1];
}

static void map_view(const Ctx& cc, double tnow) {
    const G& g = cc.g;
    const auto* d = g.d;
    auto P = [&](float v) { return v * g.S; };
    const float L = P(26), R = g.vw - P(26);

    // ---- чипы: вкладки-фильтры + «скрыть найденное» ----
    // чипы только для вкладок с координатами: 1..7 + 9 «Активности» (у «Испытаний»-челленджей меток нет)
    float ychip = P(120), chh = P(30);
    {
        float x = L;
        static const int CHIP_TABS[8] = {1, 2, 3, 4, 5, 6, 7, 9};
        static const char* S_RU[8] = {"Миссии", "Оружие", "Транспорт", "Животные", "Коллекции", "Ограбления", "Спортзалы", "Активности"};
        static const char* S_EN[8] = {"Missions", "Weapons", "Vehicles", "Animals", "Collections", "Robberies", "Gyms", "Activities"};
        for (int ci = 0; ci < 8; ci++) {
            int t = CHIP_TABS[ci];
            const char* lbl = g_ui.lang_en ? S_EN[ci] : S_RU[ci];
            bool on = ((g_map_tabs_on >> t) & 1u) != 0;
            float tw = mtext(g, lbl, 14.f, 1) + P(22);
            if (button(cc, x, ychip, tw, chh, lbl, on, 14.f, 1)) { g_map_tabs_on ^= (1u << t); g_ui.vis_dirty = true; }
            x += tw + P(6);
        }
        if (button(cc, x, ychip, P(190), chh, T("Скрыть найденное", "Hide found"), g_map_hide_done, 14.f, 1)) {
            g_map_hide_done = !g_map_hide_done; g_ui.vis_dirty = true;
        }
    }

    search_row(cc, tnow);

    // ---- поле карты ----
    const float vy0 = P(206), vy1 = g.vh - P(62);
    const float vx0 = P(16), vx1 = g.vw - P(16);
    const float vw = vx1 - vx0, vh = vy1 - vy0;
    const float fit = std::min(vw / CD_MAP_WW, vh / CD_MAP_WH);
    const float s = fit * g_map_zoom;
    const bool in_field = hover(vx0, vy0, vw, vh);

    g_mt_loads_frame = 0;
    photo_set_cache_limit(2, d);   // лишние canvas'ы фото уничтожаем сразу — освобождаем слоты под тайлы

    rect(g, vx0, vy0, vw, vh, g_th.panel, 0.92f, P(10));
    outline(g, vx0, vy0, vw, vh, g_th.border, 0.7f, P(10), P(1.0f));

    bool clip = d->size >= offsetof(vise_draw_api_v1, pop_clip_rect) + sizeof(void*) && d->push_clip_rect && d->pop_clip_rect;
    if (clip) d->push_clip_rect(d->ctx, vx0, vy0, vw, vh);

    // ---- подложка: уровень по масштабу (ближайший в log-шкале) + видимые тайлы ----
    {
        int lev = CD_MAP_NLEV - 1;
        float best = 1e9f;
        for (int k = 0; k < CD_MAP_NLEV; k++) {
            float v = s * CD_MAP_LEV[k].upp;
            if (v < 1e-6f) continue;
            float sc = std::fabs(std::log2(v));
            if (sc < best) { best = sc; lev = k; }
        }
        g_map_lev_cur = lev;
        const CDMapLev& LV = CD_MAP_LEV[lev];
        const float tw = (float)CD_MAP_TW * LV.upp;          // тайл в юнитах
        const float ts = tw * s;                             // тайл на экране, px
        const float vl = g_map_cx - (vw * 0.5f) / s;
        const float vr = g_map_cx + (vw * 0.5f) / s;
        const float vt = g_map_cy + (vh * 0.5f) / s;
        const float vb = g_map_cy - (vh * 0.5f) / s;
        int i0 = (int)std::floor((vl - CD_MAP_X0) / tw), i1 = (int)std::floor((vr - CD_MAP_X0) / tw);
        int j0 = (int)std::floor((CD_MAP_Y0 - vt) / tw), j1 = (int)std::floor((CD_MAP_Y0 - vb) / tw);
        i0 = std::max(0, i0); j0 = std::max(0, j0);
        i1 = std::min(LV.cols - 1, i1); j1 = std::min(LV.rows - 1, j1);
        for (int j = j0; j <= j1; j++) {
            for (int i = i0; i <= i1; i++) {
                float wx = CD_MAP_X0 + (float)i * tw;
                float wy = CD_MAP_Y0 - (float)j * tw;
                float sx = vx0 + vw * 0.5f + (wx - g_map_cx) * s;
                float sy = vy0 + vh * 0.5f - (wy - g_map_cy) * s;
                uint32_t cv = map_tile_get(lev, i, j);
                if (cv) {
                    d->draw_canvas(d->ctx, cv, sx, sy, ts + 0.5f, ts + 0.5f, 1.f, 1.f, 1.f, 1.f);
                    continue;
                }
                // тайл ещё грузится (или отсутствует) — показываем, если есть в кэше, более грубый уровень
                if (!clip) continue;
                float cwx = CD_MAP_X0 + ((float)i + 0.5f) * tw;
                float cwy = CD_MAP_Y0 - ((float)j + 0.5f) * tw;
                for (int k = lev - 1; k >= 0; k--) {
                    const CDMapLev& PK = CD_MAP_LEV[k];
                    float ptw = (float)CD_MAP_TW * PK.upp;
                    int pi = (int)std::floor((cwx - CD_MAP_X0) / ptw);
                    int pj = (int)std::floor((CD_MAP_Y0 - cwy) / ptw);
                    if (pi < 0 || pj < 0 || pi >= PK.cols || pj >= PK.rows) continue;
                    auto pit = g_mtiles.find(mt_key(k, pi, pj));
                    if (pit == g_mtiles.end() || !pit->second) continue;
                    float ptw_s = ptw * s;
                    float psx = vx0 + vw * 0.5f + (CD_MAP_X0 + (float)pi * ptw - g_map_cx) * s;
                    float psy = vy0 + vh * 0.5f - (CD_MAP_Y0 - (float)pj * ptw - g_map_cy) * s;
                    float cx0 = std::max(vx0, sx), cy0 = std::max(vy0, sy);
                    float cx1 = std::min(vx1, sx + ts), cy1 = std::min(vy1, sy + ts);
                    if (cx1 <= cx0 || cy1 <= cy0) break;
                    d->push_clip_rect(d->ctx, cx0, cy0, cx1 - cx0, cy1 - cy0);
                    d->draw_canvas(d->ctx, pit->second, psx, psy, ptw_s + 0.5f, ptw_s + 0.5f, 1.f, 1.f, 1.f, 1.f);
                    d->pop_clip_rect(d->ctx);
                    break;
                }
            }
        }
    }

    // ---- метки: значки GTAVIMap (как на карте jeanropke); при большом числе — точки с прореживанием ----
    int hover = 0;
    float best_d2 = P(10) * P(10);
    struct MVis { uint16_t id; float sx, sy; };
    static std::vector<MVis> mvis;
    mvis.clear();
    for (uint16_t id : g_ui.vis) {
        const CDItem& it = item(id);
        float sx = vx0 + vw * 0.5f + (it.x - g_map_cx) * s;
        float sy = vy0 + vh * 0.5f - (it.y - g_map_cy) * s;
        if (sx < vx0 - P(2) || sx > vx1 + P(2) || sy < vy0 - P(2) || sy > vy1 + P(2)) continue;
        mvis.push_back(MVis{id, sx, sy});
        if (in_field) {
            float dx = sx - g_ms.x, dy = sy - g_ms.y;
            float dd = dx * dx + dy * dy;
            if (dd < best_d2) { best_d2 = dd; hover = id; }
        }
    }
    if (mvis.size() <= 700) {
        const float isz = 15.f;                       // в «px» до *S (icon() сам умножает на S)
        const float ih = isz * 0.5f * g.S;
        for (auto& m : mvis) {
            const CDItem& it = item(m.id);
            bool dn = g_done[m.id] != 0;
            bool sel = (m.id == g_map_sel);
            if (sel) {
                float r = ih * 1.12f;
                rect(g, m.sx - r, m.sy - r, r * 2.f, r * 2.f, g_th.text, 0.92f, r * 0.5f);
            }
            icon(g, map_icon_for(it), m.sx - ih, m.sy - ih, isz, dn ? g_th.dim : map_tab_col(it.tabi), dn ? 0.6f : 0.96f);
        }
    } else {
        // далеко/много меток: дешёвые точки (без скруглений), прореживание по сетке 4px
        const float dsz = P(3.0f);
        std::unordered_set<int> seen;
        seen.reserve(mvis.size() / 2 + 16);
        for (auto& m : mvis) {
            int cx = (int)(m.sx / P(4.0f)), cy = (int)(m.sy / P(4.0f));
            int key = (cx << 12) ^ cy;
            if (!seen.insert(key).second) continue;
            const CDItem& it = item(m.id);
            bool dn = g_done[m.id] != 0;
            const float* col = dn ? g_th.dim : map_tab_col(it.tabi);
            rect(g, m.sx - dsz * 0.5f, m.sy - dsz * 0.5f, dsz, dsz, col, dn ? 0.5f : 0.92f, 0.f);
            if (m.id == g_map_sel) {
                float r = dsz * 1.6f;
                outline(g, m.sx - r, m.sy - r, r * 2.f, r * 2.f, g_th.text, 0.9f, 0.f, P(1.2f));
            }
        }
    }
    g_map_hover = hover;

    // ---- клик/перетаскивание ----
    if (in_field && g_ms.clicked) {
        if (hover) { g_map_sel = hover; sfx("click"); }
        else { g_map_drag = true; g_map_drag_x = g_ms.x; g_map_drag_y = g_ms.y; g_map_drag_cx = g_map_cx; g_map_drag_cy = g_map_cy; }
    }
    if (g_map_drag) {
        if (!g_ms.down) g_map_drag = false;
        else {
            g_map_cx = g_map_drag_cx - (g_ms.x - g_map_drag_x) / s;
            g_map_cy = g_map_drag_cy + (g_ms.y - g_map_drag_y) / s;
        }
    }
    if (clip) d->pop_clip_rect(d->ctx);

    // ---- подсказка при наведении ----
    if (hover) {
        const CDItem& it = item(hover);
        std::string nm = display_name(it);
        bool dn = g_done[hover] != 0;
        std::string sub = dn ? T("отмечено", "done") : T("не отмечено", "not done");
        float tw = std::max(mtext(g, nm, 15.f, 1), mtext(g, sub, 13.f, 0)) + P(26);
        float th = P(48);
        float tx = std::min(g_ms.x + P(16), vx1 - tw - P(4));
        float ty = std::min(g_ms.y + P(12), vy1 - th - P(4));
        if (tx < vx0) tx = vx0;
        if (ty < vy0) ty = vy0;
        rect(g, tx, ty, tw, th, g_th.bg, 0.95f, P(8));
        outline(g, tx, ty, tw, th, g_th.accent, 0.7f, P(8), P(1.0f));
        text(g, tx + P(12), ty + P(6), nm, 15.f, 1, g_th.text, 0.98f);
        text(g, tx + P(12), ty + P(26), sub, 13.f, 0, dn ? g_th.good : g_th.dim, 0.95f);
    }

    // ---- карточка выбранной метки ----
    if (g_map_sel > 0 && g_map_sel <= CD_TOTAL) {
        const CDItem& it = item(g_map_sel);
        float pw = P(360), ph = P(470);
        float px0 = vx1 - pw - P(12), py0 = vy0 + P(12);
        if (px0 < vx0 + P(12)) px0 = vx0 + P(12);
        bool dn = g_done[g_map_sel] != 0;
        rect(g, px0, py0, pw, ph, g_th.bg, 0.94f, P(12));
        outline(g, px0, py0, pw, ph, dn ? g_th.good : g_th.accent, 0.7f, P(12), P(1.2f));
        float y = py0 + P(12);
        if (photo_has(g_map_sel)) {
            // фото вписываем в рамку 16:9 с сохранением натуральных пропорций (без растяжения), по центру
            int nw = 0, nh = 0;
            uint32_t cv = photo_canvas_ex(d, g_map_sel, &nw, &nh);
            if (cv && nw > 0 && nh > 0) {
                float iw = pw - P(24), ih = iw * 90.f / 160.f;
                float bx = px0 + P(12);
                rect(g, bx, y, iw, ih, g_th.panel2, 0.85f, P(8));
                outline(g, bx, y, iw, ih, g_th.border, 0.7f, P(8), P(1.0f));
                float k = std::min(iw / (float)nw, ih / (float)nh);
                float dw = (float)nw * k, dh = (float)nh * k;
                d->draw_canvas(d->ctx, cv, bx + (iw - dw) * 0.5f, y + (ih - dh) * 0.5f, dw, dh, 1.f, 1.f, 1.f, 1.f);
                y += ih + P(8);
            }
        }
        for (auto& l : wrap_text(display_name(it), 34, 3)) { text(g, px0 + P(12), y, l, 16.f, 1, g_th.text, 0.98f); y += P(21); }
        text(g, px0 + P(12), y, group_label(it.tabi, sstr(it.s_grp)), 13.f, 0, g_th.accent, 0.9f); y += P(20);
        {
            char cb[64]; snprintf(cb, sizeof cb, "%.0f, %.0f", it.x, it.y);
            text(g, px0 + P(12), y, cb, 13.f, 0, g_th.dim, 0.9f); y += P(20);
        }
        const char* desc = sen(it.s_desc_en, it.s_desc);
        const char* wn = sen(it.s_warn_en, it.s_warn);
        if (wn[0]) for (auto& l : wrap_text(wn, 34, 3)) { text(g, px0 + P(12), y, l, 13.f, 0, g_th.orange, 0.92f); y += P(18); }
        if (desc[0]) for (auto& l : wrap_text(desc, 34, 6)) { text(g, px0 + P(12), y, l, 13.f, 0, g_th.text, 0.85f); y += P(18); }
        float by = py0 + ph - P(46);
        if (button(cc, px0 + P(12), by, P(150), P(34), dn ? T("Отмечено", "Done") : T("Отметить", "Mark done"), dn, 14.f, 1)) {
            set_done(g_map_sel, !dn); sfx(dn ? "uncheck" : "check");
        }
        if (button(cc, px0 + P(168), by, P(86), P(34), "GPS", false, 14.f, 1, "gps")) request_waypoint(it);
        if (button(cc, px0 + P(260), by, P(88), P(34), T("К списку", "Open"), false, 13.5f, 1)) {
            int tab = it.tabi; if (tab < 1 || tab > TABS_N) tab = 1;
            if (g_ui.tab != tab) switch_tab(tab);
            g_ui.expanded.insert(g_map_sel);
            g_ui.search = display_name(it);
            g_ui.vis_dirty = true;
            g_ui.scroll = 0;
        }
    }

    // ---- кнопки масштаба ----
    {
        float bx = vx0 + P(12), by = vy1 - P(42);
        if (button(cc, bx, by, P(36), P(32), "+", false, 17.f, 1)) map_zoom_step(+1);
        if (button(cc, bx + P(40), by, P(36), P(32), "-", false, 17.f, 1)) map_zoom_step(-1);
        if (button(cc, bx + P(84), by, P(120), P(32), T("Сброс", "Reset"), false, 14.f, 1)) { g_map_zoom = 1.0f; g_map_cx = -2400.f; g_map_cy = 800.f; }
        if (g_player_has && button(cc, bx + P(212), by, P(130), P(32), T("Я здесь", "My pos"), false, 14.f, 1)) {
            g_map_cx = g_px; g_map_cy = g_py; g_map_zoom = std::max(g_map_zoom, 2.5f);
        }
        char zb[64]; snprintf(zb, sizeof zb, "x%.2f", g_map_zoom);
        text(g, bx + P(352), by + P(8), zb, 13.f, 0, g_th.dim, 0.85f);
        text(g, vx1 - P(12), vy0 + P(10), std::to_string((int)g_ui.vis.size()) + T(" меток", " markers"), 13.f, 0, g_th.dim, 0.8f, 2);
    }
}

// ---------------------------------------------------------------------------
// колесо мыши: глобальный WH_MOUSE_LL-хук (VISE не отдаёт плагину WM_MOUSEWHEEL).
// Ловит и настоящую мышь, и AHK-эмуляцию (SendInput/Click WheelUp) — «AHK работает».
// ---------------------------------------------------------------------------
static std::atomic<int> g_wheel_acc{0};
static std::atomic<int> g_hook_status{0};   // 0 = запускается/остановлен, 1 = установлен, -1 = ошибка
static std::atomic<unsigned long> g_hook_err{0};
static bool g_hook_logged = false;
static HHOOK g_mhook = nullptr;
static DWORD g_mhook_tid = 0;

static LRESULT CALLBACK mouse_ll_proc(int nCode, WPARAM wParam, LPARAM lParam) {
    if (nCode == HC_ACTION && wParam == WM_MOUSEWHEEL) {
        const MSLLHOOKSTRUCT* ms = (const MSLLHOOKSTRUCT*)lParam;
        g_wheel_acc.fetch_add(GET_WHEEL_DELTA_WPARAM(ms->mouseData), std::memory_order_relaxed);
    }
    return CallNextHookEx(nullptr, nCode, wParam, lParam);
}

static DWORD WINAPI mouse_hook_thread(LPVOID) {
    g_mhook_tid = GetCurrentThreadId();
    HMODULE hm = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                       (LPCWSTR)&mouse_ll_proc, &hm);
    g_mhook = SetWindowsHookExW(WH_MOUSE_LL, mouse_ll_proc, hm, 0);
    if (g_mhook) g_hook_status.store(1);
    else { g_hook_err.store((unsigned long)GetLastError()); g_hook_status.store(-1); }
    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (g_mhook) { UnhookWindowsHookEx(g_mhook); g_mhook = nullptr; }
    return 0;
}

static bool g_hook_started = false;
void input_hook_start() {
    if (g_hook_started) return;
    g_hook_started = true;
    g_hook_status.store(0);
    g_hook_err.store(0);
    g_hook_logged = false;
    CreateThread(nullptr, 0, mouse_hook_thread, nullptr, 0, nullptr);
}
void input_hook_stop() {
    if (!g_hook_started) return;
    g_hook_started = false;
    if (g_mhook_tid) PostThreadMessageW(g_mhook_tid, WM_QUIT, 0, 0);
    g_mhook_tid = 0;
    g_hook_status.store(0);
}
int input_wheel_take() { return g_wheel_acc.exchange(0, std::memory_order_relaxed); }
int input_hook_active() { return g_hook_status.load(); }

void ui_frame(const vise_draw_api_v1* draw) {
    if (!draw) return;
    g_last_draw = draw;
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
    // один раз пишем в лог итог установки LL-хука колеса (диагностика: работает ли ловля AHK/мыши)
    if (!g_hook_logged) {
        int hs = g_hook_status.load();
        if (hs > 0) { g_hook_logged = true; log_line("input: WH_MOUSE_LL hook installed (wheel: mouse + AHK)"); }
        else if (hs < 0) { g_hook_logged = true; log_line("input: WH_MOUSE_LL hook FAILED, err=" + std::to_string(g_hook_err.load())); }
    }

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
                else if (e.vk == VK_RIGHT) switch_tab(g_ui.tab >= SETTINGS_TAB ? 1 : g_ui.tab + 1);
                else if (e.vk == VK_RETURN) { if (g_ui.tab != SETTINGS_TAB) g_ui.search_mode = true; }
                else if (e.vk == VK_OEM_PLUS || e.vk == VK_ADD || e.vk == VK_NUMPAD8) {
                    if (g_ui.tab == MAP_TAB) map_zoom_step(+1);
                    else if (g_ui.tab != SETTINGS_TAB) g_ui.scroll = std::max(0, g_ui.scroll - 3);
                }
                else if (e.vk == VK_OEM_MINUS || e.vk == VK_SUBTRACT || e.vk == VK_NUMPAD2) {
                    if (g_ui.tab == MAP_TAB) map_zoom_step(-1);
                    else if (g_ui.tab != SETTINGS_TAB) g_ui.scroll = std::min(std::max(0, (int)g_ui.vis.size() - 1), g_ui.scroll + 3);
                }
            }
        }
    }
    // колесо мыши: на карте — зум, в списке — прокрутка (ловит и настоящую мышь, и AHK-эмуляцию)
    {
        int wd = input_wheel_take();
        if (g_ui.open && wd != 0 && !g_ui.search_mode) {
            int notches = wd / WHEEL_DELTA;
            if (notches == 0) notches = wd > 0 ? 1 : -1;
            if (g_ui.tab == MAP_TAB) {
                for (int i = 0, n = std::min(3, std::abs(notches)); i < n; i++) map_zoom_step(notches > 0 ? +1 : -1);
            } else if (g_ui.tab != SETTINGS_TAB) {
                int n = (int)g_ui.vis.size();
                g_ui.scroll = std::max(0, std::min(std::max(0, n - 1), g_ui.scroll - notches * 3));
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
        {
            const char* ttl = T("GTA 6 · НАСТОЯЩИЕ 100%", "GTA 6 · TRUE 100%");
            text(g, L, P(12), ttl, 30.f, 2, g_th.text, 1.0f);
            float tw = mtext(g, ttl, 30.f, 2);
            text(g, L + tw + P(12), P(25), T("чек-лист", "checklist"), 16.f, 0, g_th.dim, 0.9f);
        }
        {
            std::string pr = std::string(T("отмечено ", "done ")) + std::to_string(g_done_total) + " / " + std::to_string(CD_VISIBLE_TOTAL);
            text(g, R, P(12), pr, 17.f, 1, g_th.text, 0.95f, 2);
            float pct = (float)g_done_total / (float)CD_VISIBLE_TOTAL;
            g_ui.prog_anim += (pct - g_ui.prog_anim) * std::min(1.f, g_dt * 6.f);
            float bw = P(360), bh = P(8);
            float bx = R - bw, by = P(42);
            rect(g, bx, by, bw, bh, g_th.panel2, 0.9f, bh * 0.5f);
            if (g_ui.prog_anim > 0.001f) rect(g, bx, by, bw * g_ui.prog_anim, bh, g_th.accent, 0.95f, bh * 0.5f);
            // плашка «доступно обновление» — небольшая, в правом верхнем углу; клик — в настройки
            if (update_badge_visible()) {
                std::string bt = std::string(T("Обновление ", "Update ")) + "v" + update_latest_version();
                float bwd = mtext(g, bt, 13.f, 1) + P(22), bhd = P(26);
                float bx2 = bx - P(14) - bwd, by2 = P(9);
                bool hb = hover(bx2, by2, bwd, bhd);
                rect(g, bx2, by2, bwd, bhd, g_th.accent, hb ? 0.30f : 0.16f, P(13));
                outline(g, bx2, by2, bwd, bhd, g_th.accent, hb ? 0.95f : 0.65f, P(13), P(1.1f));
                text(g, bx2 + P(11), by2 + P(5), bt, 13.f, 1, g_th.accent, 0.98f);
                if (hb && g_ms.clicked) switch_tab(SETTINGS_TAB);
            }
        }
        rect(g, P(16), P(66), g.vw - P(32), P(1), g_th.border, 0.8f, 0.f);

        // ---- вкладки (с плавно переезжающим выделением) ----
        {
            float y = P(76), h = P(36);
            static const char* TAB_ICON[12] = {"missions", "weapons", "vehicles", "animals", "collections",
                                               "robberies", "gyms", "star", "activities", "clothing", "map", "settings"};
            static float tabx[14], tabw[14];
            static float hx = 0.f, hw = 0.f;
            static bool hinit = false;
            // подбор размера: 12 вкладок должны уместиться в строку при любом разрешении/языке.
            // pad = левая зона под иконку P(36) + правый отступ (не меньше P(4)).
            float avail = R - L + P(4);
            float pad = P(48), fs = 16.f;
            for (int pass = 0; pass < 20; pass++) {
                float sum = 0.f;
                for (int t = 1; t <= SETTINGS_TAB; t++) sum += mtext(g, tab_title(t), fs, 1) + pad + P(4);
                if (sum - P(4) <= avail) break;
                if (fs > 11.f) fs = std::max(11.f, fs - 0.5f);   // сначала чуть уменьшаем шрифт
                else pad = std::max(P(40), pad - P(1));          // потом сжимаем правый отступ
            }
            float x = L;
            int nt = 0;
            for (int t = 1; t <= SETTINGS_TAB; t++) {
                std::string nm = tab_title(t);
                float tw = mtext(g, nm, fs, 1) + pad;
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
                    text(g, tabx[t] + P(36), y + P(7) + (16.f - fs) * 0.5f * g.S, tab_title(t), fs, 1, act ? g_th.text : g_th.dim, act ? 1.f : 0.92f);
                    if (hov && g_ms.clicked) switch_tab(t);
                }
            }
        }

        if (g_ui.tab == SETTINGS_TAB) {
            settings_page(cc, tnow);
        } else if (g_ui.tab == MAP_TAB) {
            map_view(cc, tnow);
        } else {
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
            if (chip(T("Пропускаемое", "Missable"), g_ui.f_miss)) { g_ui.f_miss = !g_ui.f_miss; g_ui.vis_dirty = true; }
            if (chip(T("Точка невозврата", "Point of no return"), g_ui.f_ponr)) { g_ui.f_ponr = !g_ui.f_ponr; g_ui.vis_dirty = true; }
            if (chip(T("Скрыть выполненные", "Hide done"), g_ui.f_hide)) { g_ui.f_hide = !g_ui.f_hide; g_ui.vis_dirty = true; }
            if (chip(T("Скрыть невыполненные", "Hide undone"), g_ui.f_hide_undone)) { g_ui.f_hide_undone = !g_ui.f_hide_undone; g_ui.vis_dirty = true; }
            if (chip(T("Ближайшие", "Nearest"), g_ui.f_near)) { g_ui.f_near = !g_ui.f_near; g_ui.vis_dirty = true; }

            if (g_ui.tab >= 1 && g_ui.tab <= TABS_N) {
                const CDTab& tb = CD_TABS[g_ui.tab - 1];
                std::string cur = g_ui.grp[g_ui.tab];
                std::string lbl = cur.empty() ? std::string(T("Все группы", "All groups"))
                    : (cur == "v_who" ? std::string(T("Только один персонаж", "Single protagonist only"))
                    : cur == "v_uniq" ? std::string(T("Уникальные предметы", "Unique items"))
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
            if (chip(T("Сброс", "Reset"), false)) {
                g_ui.f_miss = g_ui.f_ponr = g_ui.f_hide = g_ui.f_hide_undone = g_ui.f_near = false;
                g_ui.search.clear();
                g_ui.search_mode = false;
                if (g_ui.tab >= 1 && g_ui.tab <= TABS_N) g_ui.grp[g_ui.tab].clear();
                g_ui.vis_dirty = true;
                sfx("click");
            }
        }

        // ---- поиск ----
        search_row(cc, tnow);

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
            if (n == 0) text(g, g.vw * 0.5f, yl0 + P(50), T("Ничего не найдено", "Nothing found"), 20.f, 1, g_th.dim, 0.9f, 1);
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
                const char* desc = sen(it.s_desc_en, it.s_desc);
                const char* wn = sen(it.s_warn_en, it.s_warn);
                const char* wh = sen(it.s_where_en, it.s_where);
                if (exp && desc[0]) desc_lines = (int)wrap_text(desc, 92, 6).size();
                if (exp && wn[0]) warn_lines = (int)wrap_text(wn, 92, 4).size();
                if (exp && wh[0]) where_lines = (int)wrap_text(wh, 92, 3).size();
                bool has_head = (it.ch > 0 || sstr(it.s_grp)[0]);
                bool has_who = (it.who == 'L' || it.who == 'J');
                bool has_buttons = (it.x != 0 || it.y != 0 || it.tabi == 2);
                int h_lines = desc_lines + warn_lines + where_lines + (has_head ? 1 : 0) + (has_who ? 1 : 0);
                bool has_photo = exp && photo_has(id);
                float exp_h = P(10) + P(21) * h_lines + P(23) * it.subs_n + (has_buttons ? P(46) : 0);
                if (has_photo && exp_h < P(10) + P(90) + P(6)) exp_h = P(10) + P(90) + P(6);
                float ch_h = P(46) + (exp ? exp_h : 0);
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

                // кнопка развернуть — векторная стрелка-шеврон (вниз = раскрыть, вверх = свернуть)
                float eb = P(32);
                float rx = cx + cw - eb - P(10);
                bool ebh = hover(rx, y + P(7), eb, eb);
                rect(g, rx, y + P(7), eb, eb, ebh ? g_th.accent : g_th.panel2, ebh ? 0.35f : 0.8f, P(8));
                chevron(g, rx + eb * 0.5f, y + P(7) + eb * 0.5f, eb * 0.19f, eb * 0.10f, exp,
                        ebh ? g_th.text : g_th.accent, 0.95f);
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
                    if (it.flags & F_PONR) tag(T("ТОЧКА НЕВОЗВРАТА", "POINT OF NO RETURN"), g_th.warn);
                    if (it.flags & F_MISSABLE) tag(T("ПРОПУСКАЕМОЕ", "MISSABLE"), g_th.orange);
                    if (it.flags & F_OPT) tag(T("ПОБОЧНАЯ", "SIDE"), g_th.dim);
                } else {
                    if (it.flags & F_MISSABLE) tag(T("! ПРОПУСКАЕМОЕ", "! MISSABLE"), g_th.orange);
                    else if (it.flags & F_PONR) tag(T("ТОЧКА НЕВОЗВРАТА", "POINT OF NO RETURN"), g_th.warn);
                    if (it.flags & F_OPT) tag(T("ПОБОЧНАЯ", "SIDE"), g_th.dim);
                    if (!(it.flags & F_MISSABLE) && sen(it.s_warn_en, it.s_warn)[0]) tag(T("! ВАЖНО", "! NOTE"), g_th.warn);
                    if (it.ch > 0) {
                        std::string cl = std::string(T("Глава ", "Chapter ")) + std::to_string((int)it.ch);
                        tag(cl.c_str(), g_th.accent);
                    }
                }

                if (exp) {
                    float ey = y + P(46) + P(6);
                    float ex = bx + bs + P(12) + ox;
                    if (it.ch > 0 || sstr(it.s_grp)[0]) {
                        icon(g, "book", ex, ey + P(1), 16.f, g_th.accent, 0.85f);
                        std::string head;
                        if (it.ch > 0) head = std::string(T("Глава ", "Chapter ")) + std::to_string((int)it.ch);
                        const char* gc = sstr(it.s_grp);
                        if (gc[0]) {
                            // группа-глава (s1..s9 == номер главы) не дублируем: «Глава 1», а не «Глава 1 · Глава 1»
                            bool chgrp = (gc[0] == 's' && gc[1] >= '1' && gc[1] <= '9' && gc[2] == 0 && (gc[1] - '0') == it.ch);
                            if (!chgrp) { std::string gl = group_label(it.tabi, gc); if (!head.empty()) head += " · "; head += gl; }
                        }
                        text(g, ex + P(22), ey, head, 15.f, 0, g_th.accent, 0.9f);
                        ey += P(21);
                    }
                    if (it.who == 'L' || it.who == 'J') {
                        text(g, ex, ey, it.who == 'L' ? T("ТОЛЬКО ЛЮСИЯ — награда/условие за неё", "LUCIA ONLY — reward/condition for her")
                                                       : T("ТОЛЬКО ДЖЕЙСОН — награда/условие за него", "JASON ONLY — reward/condition for him"), 15.f, 1, g_th.orange, 0.95f);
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
                        text(g, sx + P(24), sy, sub_str(it.subs_first + si - 1), 15.f, 0, sv ? g_th.dim : g_th.text, 0.9f);
                        if (sh2 && g_ms.clicked) { set_sub(id, si, !sv); sfx(sv ? "uncheck" : "check"); }
                        ey += P(23);
                    }
                    if (it.x != 0 || it.y != 0 || it.tabi == 2) {
                        float kx = ex;
                        if (it.x != 0 || it.y != 0) {
                            char cb[96];
                            snprintf(cb, sizeof cb, "%s: %.0f, %.0f", it.approx ? T("~ район", "~ area") : T("Координаты", "Coords"), it.x, it.y);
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
                    if (has_photo) {
                        float pw = P(160), ph = P(90);
                        float pxp = cx + cw - pw - P(14), pyp = y + P(52);
                        int nw = 0, nh = 0;
                        uint32_t cv = photo_canvas_ex(draw, id, &nw, &nh);
                        rect(g, pxp - P(2), pyp - P(2), pw + P(4), ph + P(4), g_th.panel2, 0.9f, P(7));
                        if (cv && nw > 0 && nh > 0) {
                            // вписать в рамку 160×90 без искажения пропорций, по центру
                            float k = std::min(pw / (float)nw, ph / (float)nh);
                            float dw = (float)nw * k, dh = (float)nh * k;
                            draw->draw_canvas(draw->ctx, cv, pxp + (pw - dw) * 0.5f, pyp + (ph - dh) * 0.5f, dw, dh, 1.f, 1.f, 1.f, 1.f);
                        }
                        outline(g, pxp - P(2), pyp - P(2), pw + P(4), ph + P(4), g_th.border, 0.8f, P(7), P(1.0f));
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
        } // else: не вкладка «Настройки»

        // ---- футер ----
        {
            std::string info;
            if (g_ui.tab == SETTINGS_TAB) {
                info = std::string(T("Настройки", "Settings")) + "  ·  v" + MOD_VERSION +
                       T("   ·   вкладки — стрелки влево/вправо   ·   F3 — закрыть",
                         "   ·   tabs — Left/Right arrows   ·   F3 — close");
            } else {
                info = std::string(T("Строка ", "Row ")) + std::to_string(g_ui.scroll + 1) + " / " + std::to_string((int)g_ui.vis.size()) +
                       T("   ·   PgUp PgDn Home End — прокрутка   ·   стрелки влево/вправо — вкладки   ·   Enter — поиск   ·   F3 — закрыть",
                         "   ·   PgUp PgDn Home End — scroll   ·   Left/Right arrows — tabs   ·   Enter — search   ·   F3 — close");
            }
            text(g, L, g.vh - P(48), info, 13.f, 0, g_th.dim, 0.8f);
            std::string st = std::string(T("Авто:  Сюжет: ", "Auto:  Story: "));
            st += g_story_active_text.empty() ? "—" : g_story_active_text;
            st += T("  ·  Нативы: ", "  ·  Natives: "); st += (g_native_ok ? T("да", "yes") : T("нет", "no"));
            st += T("  ·  Позиция: ", "  ·  Position: ");
            if (g_player_has) { char b[48]; snprintf(b, sizeof b, "%.0f, %.0f", g_px, g_py); st += b; } else st += "—";
            {
                char b2[260];
                snprintf(b2, sizeof b2, T("  ·  Изучено: жив. %s (%d) / трансп. %s (%d)  ·  Сохранение: %s",
                                          "  ·  Studied: animals %s (%d) / vehicles %s (%d)  ·  Save: %s"),
                         g_disc_prev_a < 0 ? "?" : std::to_string(g_disc_prev_a).c_str(), g_disc_marked_a,
                         g_disc_prev_v < 0 ? "?" : std::to_string(g_disc_prev_v).c_str(), g_disc_marked_v,
                         g_blob_state == 1 ? (std::string("blob gen ") + std::to_string((long long)g_blob_gen)).c_str() : T("нет связи", "no link"));
                st += b2;
            }
            text(g, L, g.vh - P(26), st, 12.5f, 0, g_th.dim, 0.7f);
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
