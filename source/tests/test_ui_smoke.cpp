// Смоук-тест UI без игры: фейковый draw-API, прогон ui_frame по всем вкладкам (включая «Настройки»).
// Собирается отдельно (не входит в checklist.asi): см. tests/build_smoke.sh
#include <windows.h>
#include <shellapi.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <cmath>

// ui.cpp для теста собирается с -DClipCursor=TestClipCursorNoop — не трогаем курсор игры
extern "C" BOOL WINAPI TestClipCursorNoop(const RECT*) { return TRUE; }

#include "app.h"

using namespace cd;

static int g_calls_draw = 0, g_calls_text = 0, g_calls_canvas = 0, g_canvas_created = 0, g_clip = 0;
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
static void VISE_CALL f_measure(void*, vise_str_view_t t, float sz, float* w, float* h) {
    if (w) *w = (float)t.len * sz * 0.52f;
    if (h) *h = sz * 1.25f;
}
static void VISE_CALL f_text_px(void*, float, float, vise_str_view_t t, float, int32_t, float, float, float, float, int32_t) { g_calls_text++; cap_text(t); }
static void VISE_CALL f_measure_px(void*, vise_str_view_t t, float sz, int32_t, float* w, float* h) {
    if (w) *w = (float)t.len * sz * 0.52f;
    if (h) *h = sz * 1.25f;
}
static void VISE_CALL f_grad(void*, float, float, float, float, float, float, float, float, float, float, float, float, int32_t) { g_calls_draw++; }
static void VISE_CALL f_push(void*, float, float, float, float) { g_clip++; }
static void VISE_CALL f_pop(void*) { g_clip--; if (g_clip < 0) { printf("CLIP UNDERFLOW!\n"); } }
static uint32_t VISE_CALL f_create(void*, uint32_t w, uint32_t h) {
    // как в VISE-оверлее: kMaxLiveCanvasDim = 1024, kMaxLiveCanvasPixels = 1M
    if (w == 0 || h == 0 || w > 1024 || h > 1024 || (uint64_t)w * h > 1024ull * 1024ull) {
        printf("create_canvas REJECTED %ux%u (VISE: max 1024x1024 / 1M px)\n", w, h);
        return 0;
    }
    g_canvas_created++; printf("create_canvas %ux%u\n", w, h);
    return 100u + (uint32_t)g_canvas_created;
}
static int32_t VISE_CALL f_update(void*, uint32_t, const uint8_t*, size_t len, uint32_t stride) {
    printf("update_canvas len=%zu stride=%u\n", len, stride); return 1;
}
static int32_t VISE_CALL f_draw_canvas(void*, uint32_t id, float, float, float w, float h, float, float, float, float) {
    g_calls_canvas++;
    if (w < 1 || h < 1) printf("BAD CANVAS SIZE %.1fx%.1f\n", w, h);
    return 1;
}
static void VISE_CALL f_destroy(void*, uint32_t) {}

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
    g_ui.open = true;
    g_ui.lang_en = false;
    // профиль: 5 отмеченных, 1 раскрытая карточка
    for (int id = 1; id <= 5; id++) g_done[id] = 1;
    g_done_total = 5;
    g_ui.expanded.insert(1);

    for (int pass = 0; pass < 2; pass++) {
        g_ui.lang_en = (pass == 1);
        for (int t = 1; t <= SETTINGS_TAB; t++) {
            g_ui.tab = t;
            g_ui.vis_dirty = true;
            g_calls_draw = g_calls_text = g_calls_canvas = 0;
            ui_frame(&d);
            g_ui.vis_dirty = true;
            ui_frame(&d);
            printf("tab %2d (%s): draw=%d text=%d canvas=%d vis=%zu clip=%d\n", t, tab_title(t).c_str(),
                   g_calls_draw, g_calls_text, g_calls_canvas, g_ui.vis.size(), g_clip);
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
    // тост
    push_toast(2, "Тест", {"строка 1", "строка 2"}, 5.0, -1);
    g_tcur = g_tq.front(); g_tq.pop_front(); g_tcur_on = true;
    ui_frame(&d);
    printf("SMOKE OK\n");
    return 0;
}
