#pragma once
#include <Arduino.h>
#include "ir_codes.h"

// Избранные устройства (проверенно сработавшие коды) — хранятся на
// SD-карте: /irgone/favorites.txt, по устройству в строке:
//   cat;name;btn;proto;bits;addr;cmd;full   (addr/cmd/full — hex).
// Полная запись кода в файле: список не зависит от изменения таблицы
// ir_codes.h (перегенерация не ломает избранное).

struct FavEntry {
    uint8_t  cat;       // IrCat
    char     name[28];  // бренд / устройство (max в таблице — 25)
    char     btn[16];   // метка команды (max в таблице — 11)
    uint8_t  proto;     // IrProto
    uint16_t bits;
    uint32_t addr;
    uint16_t cmd;
    uint32_t full;
};

namespace fav {

static constexpr int kMax = 32;   // максимум устройств в избранном

bool begin();                     // инициализация SD + загрузка файла;
                                  // true — SD-карта доступна
bool ready();                     // SD-карта доступна
int  count();                     // количество избранных устройств
const FavEntry& get(int i);       // запись i (0 <= i < count)

// Добавить код. Возврат: 0 — добавлено; 1 — уже в избранном;
// -1 — нет SD-карты; -2 — ошибка записи; -3 — список полон.
int  add(const IrCode& c);

bool removeAt(int i);             // удалить запись i и перезаписать файл

bool isFavorite(const IrCode& c); // присутствует ли код в избранном

void toIrCode(const FavEntry& e, IrCode& out);  // FavEntry -> IrCode (tier=0)

}  // namespace fav
