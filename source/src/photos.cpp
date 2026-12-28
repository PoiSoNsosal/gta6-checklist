// photos.cpp — загрузка превью (JPEG, натуральные пропорции, макс. сторона 480 px) и тайлов карты в canvas VISE-оверлея.
// Файлы лежат вне .asi: <runner>\scripts\checklist_photos\<id>.jpg и <runner>\scripts\checklist_map\map_L<lev>_<c>_<r>.jpg
#include "photos.h"
#include "photos_index.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "stb_image.h"

#include <windows.h>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>

namespace cd {

static std::string g_pdir_override;
static std::string g_sdir_init;

std::string scripts_dir() {
    if (!g_sdir_init.empty()) return g_sdir_init;
    char buf[MAX_PATH] = {0};
    HMODULE core = GetModuleHandleW(L"vise_core.dll");
    if (core && GetModuleFileNameA(core, buf, MAX_PATH)) {
        std::string p(buf);
        size_t pos = p.find_last_of("\\/");
        std::string dir = pos == std::string::npos ? "" : p.substr(0, pos + 1);
        g_sdir_init = dir + "scripts\\";
    }
    if (g_sdir_init.empty()) g_sdir_init = "scripts\\";
    return g_sdir_init;
}

std::string photo_dir() {
    if (!g_pdir_override.empty()) return g_pdir_override;
    return scripts_dir() + "checklist_photos\\";
}

void photo_set_dir(const std::string& dir) { g_pdir_override = dir; }

bool photo_has(int id) {
    if (id <= 0) return false;
    int lo = 0, hi = CD_PHOTO_IDS_N - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        uint16_t v = CD_PHOTO_IDS[mid];
        if ((int)v == id) return true;
        if ((int)v < id) lo = mid + 1; else hi = mid - 1;
    }
    return false;
}

// ---------------------------------------------------------------------------
// JPEG (stb_image) → canvas
// ---------------------------------------------------------------------------
static bool canvas_api_ok(const vise_draw_api_v1* d) {
    if (!d || !d->create_canvas || !d->update_canvas || !d->destroy_canvas) return false;
    if (d->size < offsetof(vise_draw_api_v1, destroy_canvas) + sizeof(void*)) return false;
    return true;
}

uint32_t jpeg_canvas_file(const vise_draw_api_v1* d, const std::string& path, int* out_w, int* out_h) {
    if (!canvas_api_ok(d)) return 0;
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > 8 * 1024 * 1024) { fclose(f); return 0; }
    std::vector<uint8_t> buf((size_t)sz);
    if (fread(buf.data(), 1, (size_t)sz, f) != (size_t)sz) { fclose(f); return 0; }
    fclose(f);

    int w = 0, h = 0, comp = 0;
    unsigned char* px = stbi_load_from_memory(buf.data(), (int)buf.size(), &w, &h, &comp, 3);
    if (!px || w <= 0 || h <= 0) {
        if (px) stbi_image_free(px);
        log_line("jpg: не декодировался " + path);
        return 0;
    }
    std::vector<uint8_t> rgba((size_t)w * h * 4);
    for (int i = 0, n = w * h; i < n; i++) {
        rgba[i * 4 + 0] = px[i * 3 + 0];
        rgba[i * 4 + 1] = px[i * 3 + 1];
        rgba[i * 4 + 2] = px[i * 3 + 2];
        rgba[i * 4 + 3] = 255;
    }
    stbi_image_free(px);

    uint32_t cv = d->create_canvas(d->ctx, (uint32_t)w, (uint32_t)h);
    if (!cv) { log_line("jpg: create_canvas failed " + std::to_string(w) + "x" + std::to_string(h)); return 0; }
    if (d->update_canvas(d->ctx, cv, rgba.data(), rgba.size(), (uint32_t)w * 4) == 0) {
        d->destroy_canvas(d->ctx, cv);
        log_line("jpg: update_canvas failed");
        return 0;
    }
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return cv;
}

// ---------------------------------------------------------------------------
// кэш фото (LRU ≤ 8 живых canvas)
// ---------------------------------------------------------------------------
struct PCache { uint32_t canvas = 0; int w = 0, h = 0; };
static std::unordered_map<int, PCache> g_pc;
static std::deque<int> g_plru;
static std::unordered_set<int> g_pfail;
static std::vector<uint32_t> g_pdestroy;
static bool g_plogged = false;
static int  g_photo_limit = 8;            // живых canvas'ов фото (при открытой карте — 2)

void photo_flush_pending(const vise_draw_api_v1* d) {
    if (g_pdestroy.empty()) return;
    if (d && canvas_api_ok(d)) {
        for (uint32_t c : g_pdestroy) if (c) d->destroy_canvas(d->ctx, c);
        g_pdestroy.clear();
    }
}

int photo_live_count() { return (int)g_pc.size() + (int)g_pdestroy.size(); }

void photo_set_cache_limit(int n, const vise_draw_api_v1* d) {
    if (n < 1) n = 1;
    g_photo_limit = n;
    while ((int)g_plru.size() > g_photo_limit) {
        int old = g_plru.front(); g_plru.pop_front();
        auto oit = g_pc.find(old);
        if (oit != g_pc.end()) { g_pdestroy.push_back(oit->second.canvas); g_pc.erase(oit); }
    }
    if (d) photo_flush_pending(d);
}

uint32_t photo_canvas_ex(const vise_draw_api_v1* d, int id, int* out_w, int* out_h) {
    if (out_w) *out_w = 0;
    if (out_h) *out_h = 0;
    if (!d || !photo_has(id) || !canvas_api_ok(d)) return 0;
    photo_flush_pending(d);
    auto it = g_pc.find(id);
    if (it != g_pc.end()) {
        for (size_t i = 0; i < g_plru.size(); i++) if (g_plru[i] == id) { g_plru.erase(g_plru.begin() + i); break; }
        g_plru.push_back(id);
        if (out_w) *out_w = it->second.w;
        if (out_h) *out_h = it->second.h;
        return it->second.canvas;
    }
    if (g_pfail.count(id)) return 0;
    std::string path = photo_dir() + std::to_string(id) + ".jpg";
    int w = 0, h = 0;
    uint32_t cv = jpeg_canvas_file(d, path, &w, &h);
    if (!cv) {
        g_pfail.insert(id);
        if (!g_plogged) { g_plogged = true; log_line("photos: не найден/не открыт " + path); }
        return 0;
    }
    PCache e; e.canvas = cv; e.w = w; e.h = h;
    g_pc[id] = e;
    g_plru.push_back(id);
    while ((int)g_plru.size() > g_photo_limit) {
        int old = g_plru.front(); g_plru.pop_front();
        auto oit = g_pc.find(old);
        if (oit != g_pc.end()) {
            // уничтожаем сразу (d уже есть): иначе старые canvas'ы занимают слоты VISE и карта не грузится
            if (oit->second.canvas) d->destroy_canvas(d->ctx, oit->second.canvas);
            g_pc.erase(oit);
        }
    }
    if (out_w) *out_w = w;
    if (out_h) *out_h = h;
    return cv;
}

uint32_t photo_canvas(const vise_draw_api_v1* d, int id) {
    return photo_canvas_ex(d, id, nullptr, nullptr);
}

} // namespace cd
