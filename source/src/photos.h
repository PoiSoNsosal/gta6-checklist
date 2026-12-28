// photos.h — превью предметов (2.2.0): JPEG с натуральными пропорциями (макс. сторона 480 px)
// в <runner>\scripts\checklist_photos\<id>.jpg
#pragma once
#include "app.h"

namespace cd {

// есть ли у предмета картинка (по сгенерированному индексу CD_PHOTO_IDS)
bool photo_has(int id);
// canvas с картинкой + её натуральные размеры (создаёт/кэширует, LRU ≤ 8); 0 = нет файла/API/ошибка.
// out_w/out_h необязательны; масштабировать на стороне UI («вписать с сохранением пропорций»).
uint32_t photo_canvas_ex(const vise_draw_api_v1* d, int id, int* out_w = nullptr, int* out_h = nullptr);
// то же без размеров (совместимость)
uint32_t photo_canvas(const vise_draw_api_v1* d, int id);
// для смоук-теста: подменить папку с фото
void photo_set_dir(const std::string& dir);
// сколько canvas'ов фото держать (по умолчанию 8; при открытой карте — 2: 12 тайлов + атлас + 2 = 15 ≤ 16)
// если передан d — лишние canvas'ы уничтожаются сразу (иначе копятся до следующего photo_canvas_ex/photo_flush_pending)
void photo_set_cache_limit(int n, const vise_draw_api_v1* d = nullptr);
// уничтожить отложенные canvas'ы немедленно (освобождает слоты VISE kMaxLiveCanvases)
void photo_flush_pending(const vise_draw_api_v1* d);
// сколько canvas'ов фото сейчас живых (для диагностики/тестов)
int photo_live_count();
// путь к папке с фото / к scripts
std::string photo_dir();
std::string scripts_dir();
// общий загрузчик JPEG → canvas (для фото и тайлов карты)
uint32_t jpeg_canvas_file(const vise_draw_api_v1* d, const std::string& path, int* out_w = nullptr, int* out_h = nullptr);

} // namespace cd
