// Сгенерировано gen/gen_cpp_data.py из Luau-модулей. НЕ РЕДАКТИРОВАТЬ ВРУЧНУЮ.
#pragma once
#include <cstdint>

struct CDItem {
    float    x, y, ux, uy;
    uint32_t s_name, s_ru, s_grp, s_desc, s_info, s_appear, s_where, s_warn; // смещения в CD_POOL (0 = "")
    uint32_t s_desc_en, s_info_en, s_appear_en, s_where_en, s_warn_en; // EN-переводы (0 = нет перевода)
    uint16_t id;          // 1..CD_TOTAL
    uint16_t subs_first;  // индекс первого суб-бита (0..428), 0xFFFF = нет подзадач
    uint8_t  tabi;        // 1..10 (8 Испытания, 9 Активности, 10 Одежда)
    uint8_t  flags;       // 1 missable, 2 ponr, 4 optional
    uint8_t  approx;
    uint8_t  subs_n;
    int8_t   ch;          // глава (-1 = нет)
    char     who;         // 0, 'L', 'J'
    uint16_t _pad[3];
};
static_assert(sizeof(CDItem) == 84, "CDItem layout");

struct CDTab { uint16_t first_id, count, grp_first, grp_n; uint32_t s_code, s_ru; };
struct CDGroup { uint32_t s_code, s_ru; };
struct CDPair { uint32_t hash; uint16_t id; };
struct CDCat { uint32_t hash; uint32_t s_code, s_ru, s_en; };
struct CDColItem { uint32_t hash; uint16_t id; uint8_t cat; uint8_t _pad; };
struct CDPoint { float x, y; };

extern const CDItem    CD_ITEMS[];
extern const int       CD_TOTAL;      // 8781
extern const int       CD_NSUB;       // 429
extern const char      CD_POOL[];
extern const uint32_t  CD_POOL_SIZE;
extern const uint32_t  CD_SUB_STR[];  // [CD_NSUB] смещения в CD_POOL
extern const uint32_t  CD_SUB_STR_EN[]; // [CD_NSUB] EN-переводы суб-строк
extern const CDTab     CD_TABS[];     // [CD_NTABS], tabi = индекс+1
extern const int       CD_NTABS;
extern const CDGroup   CD_GROUPS[];
extern const CDPair    CD_WKEYS[];     extern const int CD_WKEYS_N;
extern const CDPair    CD_CLO_KEYS[];  extern const int CD_CLO_KEYS_N;
extern const CDCat     CD_CATS[];      extern const int CD_CATS_N;
extern const CDColItem CD_COLITEMS[];  extern const int CD_COLITEMS_N;
extern const CDPair    CD_DISC_A[];    extern const int CD_DISC_A_N;
extern const CDPair    CD_DISC_V[];    extern const int CD_DISC_V_N;
extern const CDPoint   CD_SHOPS[];     extern const int CD_SHOPS_N;
extern const int       CD_VISIBLE_TOTAL;   // элементов без скрытых дублей
struct CDDup { uint16_t hidden, keep; };
extern const CDDup     CD_DUPMAP[];    extern const int CD_DUPMAP_N;
