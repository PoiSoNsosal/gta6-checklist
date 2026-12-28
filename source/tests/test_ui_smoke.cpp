// Смоук-тест UI без игры: фейковый draw-API, прогон ui_frame по всем вкладкам (включая «Настройки»).
// Собирается отдельно (не входит в checklist.asi): см. tests/build_smoke.sh
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <cmath>
#include <set>
#include <map>
#include <algorithm>

// ui.cpp для теста собирается без -D (как tests/build_smoke.sh) — не трогаем курсор игры
extern "C" BOOL WINAPI TestClipCursorNoop(const RECT*) { return TRUE; }

#include "app.h"
#include "photos.h"
#include "photos_index.h"

using namespace cd;

static int g_calls_draw = 0, g_calls_text = 0, g_calls_canvas = 0, g_canvas_created = 0, g_clip = 0;
static std::set<uint32_t> g_live_canvas;
static int g_canvas_rejects = 0, g_creates_1024 = 0, g_max_live_canvas = 0, g_fail = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("CHECK FAIL: %s\n", msg); g_fail++; } } while (0)
static bool g_cap = false;
static std::string g_cap_buf;
static int g_cap_cyr = 0;
static void cap_text(vise_str_view_t t) {
    if (!g_cap || !t.data) return;
    std::string s(t.data, t.len);
    bool cyr = false;
    for (size_t i = 0; i + 1 < s.size(); i++) if ((unsigned char)s[i] == 0xD0 || (unsigned char)s[i] == 0xD1) { cyr = true; break; }
    if (cyr) { g_cap_cyr++; printf("  CYR: '%s'\n", s.c_str()); }
    g_cap_buf += s; g_cap_buf += " | ";
}

static void VISE_CALL f_rect(void*, float, float, float, float, float, float, float, float, float) { g_calls_draw++; }
static void VISE_CALL f_outline(void*, float, float, float, float, float, float, float, float, float, float) { g_calls_draw++; }
static void VISE_CALL f_line(void*, float, float, float, float, float, float, float, float, float) { g_calls_draw++; }
static void VISE_CALL f_text(void*, float, float, vise_str_view_t t, float, float, float, float, float, int32_t) { g_calls_text++; cap_text(t); }
static int utf8_chars(vise_str_view_t t) {
    int n = 0;
    for (size_t i = 0; i < t.len; i++) if (((unsigned char)t.data[i] & 0xC0) != 0x80) n++;
    return n;
}
static void VISE_CALL f_measure(void*, vise_str_view_t t, float sz, float* w, float* h) {
    if (w) *w = (float)utf8_chars(t) * sz * 0.52f;
    if (h) *h = sz * 1.25f;
}
static void VISE_CALL f_text_px(void*, float, float, vise_str_view_t t, float, int32_t, float, float, float, float, int32_t) { g_calls_text++; cap_text(t); }
static void VISE_CALL f_measure_px(void*, vise_str_view_t t, float sz, int32_t, float* w, float* h) {
    if (w) *w = (float)utf8_chars(t) * sz * 0.52f;
    if (h) *h = sz * 1.25f;
}
static void VISE_CALL f_grad(void*, float, float, float, float, float, float, float, float, float, float, float, float, int32_t) { g_calls_draw++; }
static void VISE_CALL f_push(void*, float, float, float, float) { g_clip++; }
static void VISE_CALL f_pop(void*) { g_clip--; if (g_clip < 0) { printf("CLIP UNDERFLOW!\n"); } }
static uint32_t VISE_CALL f_create(void*, uint32_t w, uint32_t h) {
    // как в VISE-оверлее: kMaxLiveCanvases = 16, kMaxLiveCanvasDim = 1024, kMaxLiveCanvasPixels = 1M
    if (w == 0 || h == 0 || w > 1024 || h > 1024 || (uint64_t)w * h > 1024ull * 1024ull) {
        printf("create_canvas REJECTED %ux%u (VISE: max 1024x1024 / 1M px)\n", w, h);
        g_canvas_rejects++; return 0;
    }
    if (g_live_canvas.size() >= 16) {
        printf("create_canvas REJECTED %ux%u (VISE: max 16 live canvases, live=%zu)\n", w, h, g_live_canvas.size());
        g_canvas_rejects++; return 0;
    }
    g_canvas_created++; printf("create_canvas %ux%u\n", w, h);
    if (w == 1024 && h == 1024) g_creates_1024++;
    uint32_t id = 100u + (uint32_t)g_canvas_created;
    g_live_canvas.insert(id);
    if ((int)g_live_canvas.size() > g_max_live_canvas) g_max_live_canvas = (int)g_live_canvas.size();
    return id;
}
static int32_t VISE_CALL f_update(void*, uint32_t, const uint8_t*, size_t len, uint32_t stride) {
    printf("update_canvas len=%zu stride=%u\n", len, stride); return 1;   // 1 = успех (как в VISE)
}
static float g_last_cw = 0, g_last_ch = 0;
static int32_t VISE_CALL f_draw_canvas(void*, uint32_t id, float, float, float w, float h, float, float, float, float) {
    g_calls_canvas++;
    g_last_cw = w; g_last_ch = h;
    if (w < 1 || h < 1) printf("BAD CANVAS SIZE %.1fx%.1f\n", w, h);
    if (!g_live_canvas.count(id)) printf("BAD CANVAS ID %u (not live)\n", id);
    return 1;
}
static void VISE_CALL f_destroy(void*, uint32_t id) { g_live_canvas.erase(id); }

int main() {
    vise_draw_api_v1 d{};
    d.size = (uint32_t)sizeof(d);
    d.viewport_width = 1920; d.viewport_height = 1080;
    d.draw_rect = &f_rect; d.draw_rect_outline = &f_outline; d.draw_line = &f_line;
    d.draw_text = &f_text; d.measure_text = &f_measure;
    d.draw_text_px = &f_text_px; d.measure_text_px = &f_measure_px;
    d.draw_rect_gradient = &f_grad; d.push_clip_rect = &f_push; d.pop_clip_rect = &f_pop;
    d.create_canvas = &f_create; d.update_canvas = &f_update; d.draw_canvas = &f_draw_canvas; d.destroy_canvas = &f_destroy;

    core_load_state();
    // карта: тайлы подложки кладём в scripts/checklist_map (относительно cwd)
    {
        CreateDirectoryA("scripts", nullptr);
        CreateDirectoryA("scripts\\checklist_map", nullptr);
        for (int r = 0; r < 4; r++) for (int cc2 = 0; cc2 < 3; cc2++) {
            char a[80], b[80];
            snprintf(a, sizeof a, "assets/map/map_L0_%d_%d.jpg", cc2, r);
            snprintf(b, sizeof b, "scripts\\checklist_map\\map_L0_%d_%d.jpg", cc2, r);
            CopyFileA(a, b, FALSE);
        }
    }
    g_ui.open = true;
    g_ui.lang_en = false;
    // профиль: 5 отмеченных, 1 раскрытая карточка
    for (int id = 1; id <= 5; id++) g_done[id] = 1;
    g_done_total = 5;
    g_ui.expanded.insert(1);
    g_ui.f_miss = g_ui.f_ponr = g_ui.f_hide = g_ui.f_hide_undone = g_ui.f_near = false;
    for (int t = 1; t <= TABS_N; t++) g_ui.grp[t].clear();

    CHECK(CD_NTABS == 10 && TABS_N == 10 && MAP_TAB == 11 && SETTINGS_TAB == 12, "10 tabs / map 11 / settings 12");
    std::map<int, size_t> vis_by_tab;
    for (int pass = 0; pass < 2; pass++) {
        g_ui.lang_en = (pass == 1);
        for (int t = 1; t <= SETTINGS_TAB; t++) {
            g_ui.tab = t;
            g_ui.vis_dirty = true;
            g_calls_draw = g_calls_text = g_calls_canvas = 0;
            ui_frame(&d);
            g_ui.vis_dirty = true;
            ui_frame(&d);
            if (pass == 0) vis_by_tab[t] = g_ui.vis.size();
            printf("tab %2d (%s): draw=%d text=%d canvas=%d vis=%zu clip=%d\n", t, tab_title(t).c_str(),
                   g_calls_draw, g_calls_text, g_calls_canvas, g_ui.vis.size(), g_clip);
        }
    }
    CHECK(vis_by_tab[8] == 80, "tab 8 Challenges = 80 items");
    CHECK(vis_by_tab[9] == 771, "tab 9 Activities = 771 items");
    CHECK(vis_by_tab[10] == 4397, "tab 10 Clothing = 4397 visible items");
    {
        size_t sum = 0;
        for (int t = 1; t <= TABS_N; t++) sum += vis_by_tab[t];
        CHECK(sum == (size_t)CD_VISIBLE_TOTAL && sum == 8269, "visible total 8269");
    }
    // все 12 вкладок должны рисоваться в строке вкладок (RU и EN)
    for (int pass = 0; pass < 2; pass++) {
        g_ui.lang_en = (pass == 1);
        g_ui.tab = 1; g_ui.vis_dirty = true;
        g_ui.vis.clear(); // форсируем пересборку
        ui_frame(&d);
        g_cap = true; g_cap_buf.clear(); g_cap_cyr = 0;
        ui_frame(&d);
        g_cap = false;
        for (int t = 1; t <= SETTINGS_TAB; t++) {
            std::string nm = tab_title(t);
            if (g_cap_buf.find(nm) == std::string::npos) {
                printf("CHECK FAIL: tab title not drawn (%s): '%s'\n", pass ? "EN" : "RU", nm.c_str());
                g_fail++;
            }
        }
    }
    // панель поиска (сбросить фильтры, которые могли остаться в .state)
    g_ui.f_miss = g_ui.f_ponr = g_ui.f_hide = g_ui.f_hide_undone = g_ui.f_near = false;
    for (int t = 1; t <= TABS_N; t++) g_ui.grp[t].clear();
    g_ui.tab = 1; g_ui.vis_dirty = true; g_ui.search = "пролог"; g_ui.search_mode = true;
    ui_frame(&d);
    printf("search mode: vis=%zu\n", g_ui.vis.size());
    printf("item1 name: '%s' ru: '%s' grp='%s' tabi=%d\n", sstr(item(1).s_name), sstr(item(1).s_ru), sstr(item(1).s_grp), (int)item(1).tabi);
    {
        g_ui.search.clear(); g_ui.search_mode = false; g_ui.vis_dirty = true; ui_frame(&d);
        printf("no search vis=%zu\n", g_ui.vis.size());
        g_ui.search = "ghjkju"; g_ui.vis_dirty = true; ui_frame(&d);
        printf("search ghjkju: vis=%zu\n", g_ui.vis.size());
        g_ui.search = "Prologue"; g_ui.vis_dirty = true; ui_frame(&d);
        printf("search Prologue: vis=%zu\n", g_ui.vis.size());
        g_ui.search.clear(); g_ui.vis_dirty = true;
    }
    // экспорт / импорт JSON (в подменённый USERPROFILE, чтобы не сорить в Документы)
    {
        char tmpdir[MAX_PATH]; GetTempPathA(MAX_PATH, tmpdir);
        std::string prof = std::string(tmpdir) + "gta6ck_smoke";
        CreateDirectoryA(prof.c_str(), nullptr);
        SetEnvironmentVariableA("USERPROFILE", prof.c_str());
        std::string path; int cnt = 0;
        bool ex = export_checklist_json(path, cnt);
        printf("export: %d path='%s' cnt=%d\n", (int)ex, path.c_str(), cnt);
        // ломаем состояние и импортируем обратно
        int before = g_done_total;
        std::fill(g_done.begin(), g_done.end(), 0);
        g_done_total = 0;
        std::string ipath, err; int nd = 0, ns = 0;
        bool im = import_checklist_json(ipath, nd, ns, err);
        printf("import: %d done=%d (было %d) subs=%d err='%s' file='%s'\n", (int)im, nd, before, ns, err.c_str(), ipath.c_str());
    }
    // проверка обновлений (живой запрос к api.github.com)
    {
        update_check_request(false);
        for (int i = 0; i < 60 && update_check_state() == 1; i++) Sleep(100);
        printf("update check: state=%d latest='%s' badge=%d\n", update_check_state(), update_latest_version().c_str(),
               (int)update_badge_visible());
    }
    // EN-режим: раскрытая карточка 1 на вкладке «Миссии» — описания должны быть английскими
    {
        g_ui.lang_en = true; g_ui.tab = 1; g_ui.vis_dirty = true;
        g_ui.f_miss = g_ui.f_ponr = g_ui.f_hide = g_ui.f_hide_undone = g_ui.f_near = false;
        for (int t = 1; t <= TABS_N; t++) g_ui.grp[t].clear();
        g_ui.search.clear(); g_ui.search_mode = false;
        g_ui.expanded.insert(1);
        ui_frame(&d); // прогрев vis
        g_cap = true; g_cap_buf.clear(); g_cap_cyr = 0; g_calls_text = 0;
        ui_frame(&d);
        g_cap = false;
        printf("EN tab1: open=%d text_calls=%d cyr=%d sample='%s'\n", (int)g_ui.open, g_calls_text, g_cap_cyr, g_cap_buf.substr(0, 420).c_str());
    }
    // фото-превью в раскрытой карточке (2.2.0)
    {
        char tmpdir[MAX_PATH]; GetTempPathA(MAX_PATH, tmpdir);
        std::string pdir = std::string(tmpdir) + "gta6ck_photos\\";
        CreateDirectoryA(pdir.c_str(), nullptr);
        int pid = -1;
        for (int i = 0; i < CD_PHOTO_IDS_N; i++)
            if (CD_PHOTO_IDS[i] >= 1317 && CD_PHOTO_IDS[i] <= 2797) { pid = CD_PHOTO_IDS[i]; break; }
        printf("photo test: id=%d has=%d\n", pid, (int)photo_has(pid));
        if (pid > 0) {
            std::string src = "assets/photos/" + std::to_string(pid) + ".jpg";
            std::string dst = pdir + std::to_string(pid) + ".jpg";
            CopyFileA(src.c_str(), dst.c_str(), FALSE);
            photo_set_dir(pdir);
            int created0 = g_canvas_created;
            int pw_nat = 0, ph_nat = 0;
            uint32_t cv = photo_canvas_ex(&d, pid, &pw_nat, &ph_nat);
            printf("photo_canvas -> %u (created=%d, natural=%dx%d)\n", cv, g_canvas_created - created0, pw_nat, ph_nat);
            CHECK(cv != 0 && pw_nat > 0 && ph_nat > 0, "photo canvas created");
            g_ui.tab = 5; g_ui.lang_en = false; g_ui.vis_dirty = true;
            g_ui.search.clear(); g_ui.search_mode = false;
            for (int t = 1; t <= TABS_N; t++) g_ui.grp[t].clear();
            g_ui.expanded.clear(); g_ui.expanded.insert(pid);
            ui_frame(&d);
            g_ui.scroll = 0;
            for (size_t i = 0; i < g_ui.vis.size(); i++) if ((int)g_ui.vis[i] == pid) { g_ui.scroll = (int)i; break; }
            int before = g_calls_canvas;
            g_last_cw = g_last_ch = 0;
            ui_frame(&d);
            float nat_asp = ph_nat > 0 ? (float)pw_nat / (float)ph_nat : 0.f;
            float dr_asp = g_last_ch > 0 ? g_last_cw / g_last_ch : 0.f;
            printf("photo UI: canvas_calls=%d scroll=%d vis=%zu drawn=%.1fx%.1f aspect=%.3f (natural %.3f, %s)\n",
                   g_calls_canvas - before, g_ui.scroll, g_ui.vis.size(), g_last_cw, g_last_ch, dr_asp, nat_asp,
                   (nat_asp > 0 && std::fabs(dr_asp - nat_asp) < 0.03f) ? "OK" : "STRETCHED?");
            CHECK(nat_asp > 0 && std::fabs(dr_asp - nat_asp) < 0.03f, "photo aspect preserved");
            g_ui.expanded.clear();
        }
        // 2.2.0: у всего транспорта (id 432..1061) есть превью — studio-рендер или заглушка-силуэт
        int vp = 0;
        for (int id = 432; id <= 1061; id++) if (photo_has(id)) vp++;
        printf("vehicle photos: %d / 630\n", vp);
        CHECK(vp == 630, "all 630 vehicles have a photo");
    }
    // колесо: глобальный WH_MOUSE_LL-хук должен ловить синтетическое событие (AHK Click WheelUp даёт такое же)
    {
        input_hook_start();
        int st = 0;
        for (int i = 0; i < 40 && (st = input_hook_active()) == 0; i++) Sleep(25);
        input_wheel_take();
        mouse_event(MOUSEEVENTF_WHEEL, 0, 0, 120, 0);
        Sleep(200);
        int got = input_wheel_take();
        mouse_event(MOUSEEVENTF_WHEEL, 0, 0, (DWORD)(-120), 0);
        Sleep(200);
        int got2 = input_wheel_take();
        printf("wheel hook: status=%d got=%d (expect 120) got2=%d (expect -120) %s\n", st, got, got2,
               (st == 1 && got == 120 && got2 == -120) ? "OK" : "FAIL");
        input_hook_stop();
    }
    // синк челленджей: SYNC1|…|h=… из временного LOCALAPPDATA (как пишет save_sync.js)
    {
        char tmpdir[MAX_PATH]; GetTempPathA(MAX_PATH, tmpdir);
        std::string lad = std::string(tmpdir) + "gta6ck_sync";
        std::string viseDir = lad + "\\VISE";
        CreateDirectoryA(lad.c_str(), nullptr);
        CreateDirectoryA(viseDir.c_str(), nullptr);
        SetEnvironmentVariableA("LOCALAPPDATA", lad.c_str());
        std::string f = viseDir + "\\custom_menu_cmd.json.tmp";
        FILE* fp = fopen(f.c_str(), "wb");
        if (fp) {
            const char* payload = "SYNC1|a=1062|v=|c=|m=|h=3022,3023,3086";
            fwrite(payload, 1, strlen(payload), fp);
            fclose(fp);
            MoveFileExA(f.c_str(), (viseDir + "\\custom_menu_cmd.json").c_str(), MOVEFILE_REPLACE_EXISTING);
        }
        set_done(3022, false); set_done(3023, false); set_done(3086, false);
        int before_h = g_done[3022] + g_done[3023] + g_done[3086];
        sync_with_save_manual();
        int after_h = g_done[3022] + g_done[3023] + g_done[3086];
        printf("sync h: before=%d after=%d (expect 0 -> 3) tab8_done=%d %s\n", before_h, after_h, g_tab_done[8],
               (before_h == 0 && after_h == 3) ? "OK" : "FAIL");
        CHECK(before_h == 0 && after_h == 3 && g_tab_done[8] == 3, "sync h -> Challenges tab 8");
    }
    // карта: 1 новый тайл за кадр, ≤ 12 тайлов + атлас + ≤ 2 фото (лимит VISE 16 live canvas'ов),
    // повторных попыток загрузки неудавшихся тайлов нет; уход с карты освобождает тайлы
    {
        g_ui.lang_en = false;
        g_ui.f_miss = g_ui.f_ponr = g_ui.f_hide = g_ui.f_hide_undone = g_ui.f_near = false;
        for (int t = 1; t <= TABS_N; t++) g_ui.grp[t].clear();
        g_ui.expanded.clear();
        g_ui.search.clear(); g_ui.search_mode = false;
        switch_tab(MAP_TAB);
        g_ui.vis_dirty = true;
        int before1024 = g_creates_1024, before_rej = g_canvas_rejects;
        int frame_tiles[6] = {};
        for (int fr = 0; fr < 25; fr++) {
            int c0 = g_creates_1024;
            g_ui.vis_dirty = true;
            ui_frame(&d);
            if (fr < 6) frame_tiles[fr] = g_creates_1024 - c0;
        }
        int new_tiles = g_creates_1024 - before1024;
        int live_on_map = (int)g_live_canvas.size();
        printf("map perf: tiles_created=%d (prev=%d), per-frame[0..5]=%d,%d,%d,%d,%d,%d, live=%d max_live=%d rejects=%d photo_live=%d\n",
               new_tiles, before1024, frame_tiles[0], frame_tiles[1], frame_tiles[2], frame_tiles[3], frame_tiles[4], frame_tiles[5],
               live_on_map, g_max_live_canvas, g_canvas_rejects - before_rej, photo_live_count());
        CHECK(g_canvas_rejects == before_rej && g_canvas_rejects == 0, "no canvas rejected (limit 16)");
        CHECK(g_max_live_canvas <= 16, "live canvases <= 16");
        CHECK(g_creates_1024 >= 12, "all 12 L0 tiles loaded");
        CHECK(g_creates_1024 <= 12, "tiles do not reload indefinitely (negative/LRU cache)");
        CHECK(frame_tiles[0] <= 1 && frame_tiles[1] <= 1 && frame_tiles[2] <= 1, "<= 1 new tile per frame");
        CHECK(photo_live_count() <= 2, "photo canvas cache <= 2 on map");
        CHECK(live_on_map <= 15, "map live canvases <= atlas+12 tiles+2 photos");
        switch_tab(1);
        int live_after = (int)g_live_canvas.size();
        printf("map unload: live=%d -> %d\n", live_on_map, live_after);
        CHECK(live_after <= live_on_map - 12, "map_unload frees 12 tile canvases");
    }
    // тост
    push_toast(2, "Тест", {"строка 1", "строка 2"}, 5.0, -1);
    g_tcur = g_tq.front(); g_tq.pop_front(); g_tcur_on = true;
    ui_frame(&d);
    if (g_fail) { printf("SMOKE FAILED: %d check(s)\n", g_fail); return 1; }
    printf("SMOKE OK\n");
    return 0;
}
