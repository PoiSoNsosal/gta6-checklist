// Точка входа VISE-плагина: регистрация тика / HUD / клавиатуры / событий.
#include "app.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>

namespace cd {
void ui_frame(const vise_draw_api_v1* draw);
}

namespace {

vise_handle_t g_h_tick{}, g_h_hud{}, g_h_key{}, g_h_ev{};

void VISE_CALL on_tick(void* /*user*/, double dt) {
    try { cd::core_tick(dt); } catch (...) {}
}

void VISE_CALL on_hud(void* /*user*/, const vise_draw_api_v1* draw) {
    try { cd::ui_frame(draw); } catch (...) {}
}

void VISE_CALL on_key(void* /*user*/, uint32_t vk, int32_t down, uint32_t mods) {
    try { cd::key_event_push(vk, down != 0, mods); } catch (...) {}
}

// payload события checklist:weapon: {"k":1668290678,"n":"..."} или просто число
void VISE_CALL on_weapon(void* /*user*/, vise_str_view_t name, vise_str_view_t payload) {
    try {
        std::string p(payload.data ? payload.data : "", payload.len);
        size_t pos = p.find("\"k\"");
        if (pos == std::string::npos) pos = p.find("\"key\"");
        if (pos != std::string::npos) {
            size_t c = p.find(':', pos);
            if (c != std::string::npos) {
                unsigned long v = strtoul(p.c_str() + c + 1, nullptr, 10);
                if (v) { cd::autodetect_weapon_key((uint32_t)v, nullptr); return; }
            }
        }
        if (!p.empty() && p[0] >= '0' && p[0] <= '9')
            cd::autodetect_weapon_key((uint32_t)strtoul(p.c_str(), nullptr, 10), nullptr);
    } catch (...) {}
}

} // namespace

VISE_PLUGIN_ENTRY(const vise_host_api_v1* host, vise_plugin_info_v1* info)
{
    try {
        const vise::Host api(host);
        if (const auto st = api.check(); st != VISE_OK) return st;
        cd::g_host = api;
        if (const auto st = vise::fill_info(info, "checklist", cd::MOD_VERSION, "gta6"); st != VISE_OK) return st;
        api.register_tick(&on_tick, nullptr, &g_h_tick);
        if (api.has_overlay_draw()) api.register_hud(&on_hud, nullptr, &g_h_hud);
        if (api.has_keyboard()) api.register_key(&on_key, nullptr, &g_h_key);
        if (api.has_events()) api.subscribe_event("checklist:weapon", &on_weapon, nullptr, &g_h_ev);
        cd::core_load_state();
        cd::input_hook_start();
        std::string msg = "checklist: cpp port initialized (tick=" + std::to_string((int)vise_handle_valid(g_h_tick)) +
                          ", hud=" + std::to_string((int)vise_handle_valid(g_h_hud)) +
                          ", key=" + std::to_string((int)vise_handle_valid(g_h_key)) + ")";
        api.log(VISE_LOG_INFO, std::string_view(msg.data(), msg.size()));
        return VISE_OK;
    } catch (...) {
        return VISE_ERR_INTERNAL;
    }
}

VISE_PLUGIN_SHUTDOWN(const vise_host_api_v1* host)
{
    try {
        if (!cd::g_host || cd::g_host.get() != host) return;
        cd::core_shutdown_flush();
        cd::input_hook_stop();
        if (vise_handle_valid(g_h_tick)) cd::g_host.unregister_tick(g_h_tick);
        if (vise_handle_valid(g_h_hud)) cd::g_host.unregister_hud(g_h_hud);
        if (vise_handle_valid(g_h_key)) cd::g_host.unregister_key(g_h_key);
        if (vise_handle_valid(g_h_ev)) cd::g_host.unsubscribe_event(g_h_ev);
        cd::g_host.log(VISE_LOG_INFO, "checklist: cpp port shutdown");
    } catch (...) {}
    g_h_tick = g_h_hud = g_h_key = g_h_ev = vise_handle_t{};
}
