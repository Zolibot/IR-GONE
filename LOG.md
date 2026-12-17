# Журнал работ — IR-GONE

Формат: шаг → что сделано → результат. Коммит после каждого шага.

---

## Шаг 0. Исследование (2026-12-17)

- Изучен проект `/home/greger/Arduino/uarterm`:
  - фреймворк: **M5GFX + M5Cardputer** (Cardputer ADV, ESP32-S3);
  - заставка `showSplash()`: текст на sprite, 2.5 с, textSize(4)cyan + подпись;
  - меню `BootMenu`: sprite 240×135, навигация `;`/`.` (вверх/вниз), Enter — OK,
    Backspace (state.del) — назад/выход, низ экрана — строка подсказок;
  - сборка: `arduino-cli`, FQBN `esp32:esp32:m5stack_cardputer:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=opi`.
- Проверено окружение: `~/.local/bin/arduino-cli`, устройство на `/dev/ttyACM0`.
- Установлены библиотеки: **IRremoteESP8266 2.9.0** (отправка ИК), **U8g2 2.36.19**
  (источник кириллического шрифта).
- Выяснено: встроенный шрифт M5GFX **не поддерживает кириллицу**; решение —
  шрифт `u8g2_font_6x13_t_cyrillic` (6×13, ASCII+кириллица) через класс
  `lgfx::U8g2font`; M5GFX декодирует UTF-8 в print() (проверено по исходникам).
- ИК-пин Cardputer ADV подтверждён пользователем: **GPIO44**.

## Шаг 1. Каркас проекта

- Создан каталог `/home/greger/Arduino/ir-gone`, `git init` (ветка master).
- Написаны PLAN.md, LOG.md, README.md, .gitignore.
- Коммит: «шаг 1: каркас проекта».

## Шаг 2. Кириллический шрифт

- Извлечён массив `u8g2_font_6x13_t_cyrillic` (4736 байт, 148 строковых сегментов)
  из `~/Arduino/libraries/U8g2/src/clib/u8g2_fonts.c` в `font_cyr.h`.
- Хранится как C-строковый литерал + cast в `const uint8_t*` (совместимо с
  `lgfx::U8g2font`). Проверено: g++ принимает такую инициализацию.
- Коммит: «шаг 2: шрифт».

## Шаг 3. Таблица кодов ir_codes.h

- (в процессе)

## Шаг 4. Прошивка

- Написаны:
  - `ir_tx.h` / `ir_tx.cpp` — отправка кодов (IRremoteESP8266, пин GPIO44).
    Все 11 протоколов по образцу движка Meta-TV-IR: NEC/NECext/Samsung —
    готовая FULL-рамка (`sendNEC(full, 32)`), Sony/RC5/RC6/JVC/Pioneer/Sharp —
    `encode*`+`send*`, Kaseikyo/RCA — `packKaseikyo`/`packRCA` + `sendPanasonic64`/
    `sendGeneric` (тайминги 4000/4000/500/2000/500/1000/500/40000, как в ir_engine.cpp).
  - `ir-gone.ino` — заставка (текст по образцу uarterm, 2.2 с), state-машина из
    8 экранов, sprite-рендер 240×135, шрифт u8g2 6×13 с кириллицей.
    Навигация: `;`/`w` вверх, `.`/`s` вниз, Enter — OK, Backspace — назад
    (на каждом уровне — выход в предыдущее меню).
- Экраны: Главное меню (3 пункта) → Автоперебор (выбор группы: все/ТВ-топ/ТВ-все/
  гирлянды, прогресс-бар, стоп) → Категории (ТВ/LED) → Список устройств →
  Карточка кода (протокол, addr/cmd, рамка, Enter — передача) → Справка.
- Коммит: «шаг 4: прошивка».

## Шаг 5. Сборка

- Сборка №1 — 3 ошибки:
  - narrowing conversion: Kaseikyo `addr = 0x200280` (24 бита) не влезает в
    `uint16_t`;
  - `kIrCodesCount` был `extern const uint16_t` (не constexpr) → нельзя
    использовать как размер массива.
- Исправление: `ir_codes.h` стал единым заголовком — `static const IrCode
  kIrCodes[]` + `static constexpr uint16_t kIrCodesCount`; поле `addr` →
  `uint32_t`; отдельный `ir_codes.cpp` удалён (генератор обновлён).
- Сборка №2 — успешна: скетч 580719 байт (17% из 3.3 МБ), глобальные
  переменные 27520 байт (8%).
- Проверка покрытия шрифта: `u8g2_font_6x13_t_cyrillic` содержит только
  ASCII + кириллицу (U+0400–U+04FF, включая Ё/ё). Длинное тире «—» (U+2014)
  в шрифте ОТСУТСТВУЕТ → во всех UI-строках заменено на дефис «-»
  (в комментариях оставлено — они не попадают в бинарник).
- Сборка №3 (после замены тире) — успешна: 580703 байта (17%).

## Шаг 6. Прошивка устройства

- `arduino-cli upload -p /dev/ttyACM0 --input-dir /tmp/ir_gone_build` —
  записано 580848 байт (3.2 с, 1455 кбит/с), hash verified, hard reset.
- Контроль serial (115200): пустой эфир, краш-дампов нет — скетч запущен.

## Шаг 7. Настройки, второй вариант прошивки, скриншоты, README

- **Меню «4. Настройки»**: выбор ИК-передатчика — встроенный GPIO44 или
  внешние GPIO3, 4, 5, 13, 14, 15, 39, 40 (список от пользователя).
  Выбор сохраняется в NVS (`Preferences`, namespace "irgone", key "pin"),
  переживает перезагрузку. `ir_tx::setPin()` пересоздаёт объект IRsend
  (IRpin — приватный член; delete+new безопасен: движок bit-bang через
  digitalWrite, никаких RMT/ledc-каналов).
- **Справка обновлена**: пункт 3 «Настройки» + схема подключения внешнего
  ИК-диода и полярность: анод (+) → GPIO через резистор 47–100 Ом,
  катод (−) → GND; вывод активно-высокий (GPIO HIGH — диод открыт, 38 кГц).
  Подтверждено по исходникам IRremoteESP8266: `outputOn = HIGH` при
  `inverted = false` (default).
- **Две прошивки** (по образцу uarterm/DEVICE_GUIDE.md):
  - полная — `ir-gone.ino.merged.bin` → `releases/IR-GONE_v1.0_8MB_merged.bin`
    (8 МБ, USB-запись на 0x0);
  - для Launcher (bmorcelli/Launcher) — app-only `ir-gone.ino.bin` →
    `releases/IR-GONE_v1.0_8MB_app.bin` (584 КБ, SD-карта, раздел app0).
- **Скриншоты UI** (`docs/screenshots/`, 9 экранов): хост-рендер на u8g2
  clib (`tools/screenshots/`), тот же шрифт `u8g2_font_6x13_t_cyrillic`,
  что и в прошивке. Путь отладки: `u8g2_DrawStr` — попобайтовый (кириллица
  из UTF-8 не рисовалась!) → нужен `u8g2_DrawUTF8`; фейковый
  `u8x8_display_info_t` (240×135) + `u8g2_SetupBuffer` + PBM-экспорт;
  двухпроходный рендер (base + текст выделения) из-за отсутствия нормального
  инверсного текста в 1-bpp буфере; слияние и инверсия — PIL/numpy.
- **README** переписан: скриншоты, таблица двух прошивок, схема подключения
  внешнего ИК-диода, команды сборки/прошивки, структура, источники.
- Сборка: 583527 байт (17%), прошито на устройство через /dev/ttyACM0.
- Коммит: «шаг 7».

## Шаг 8. Публикация на GitHub

- Проверка на чувствительные данные: рабочее дерево и вся история git
  (пароли/токены/ключи/SSID) — чисто; uarterm (с MQTTSecrets.h) не затрагивался.
- `gh` (v2.107.0, залогинен как Zolibot, scope repo) — репозиторий создан:
  **https://github.com/Zolibot/IR-GONE** (public, как UARTerm), ветка master.
- Релиз **v1.0**: https://github.com/Zolibot/IR-GONE/releases/tag/v1.0
  - `IR-GONE_v1.0_8MB_merged.bin` (8 МБ) — полная прошивка, USB @0x0;
  - `IR-GONE_v1.0_8MB_app.bin` (584 КБ) — app-only, Launcher/SD или @0x10000.
- Бинарники в git не попадают (.gitignore `*.bin`) — живут в releases/ и на релизе.

## Итог

- **IR-GONE v1.0** собран, прошит на Cardputer ADV, опубликован:
  https://github.com/Zolibot/IR-GONE (public) + релиз v1.0 с двумя бинарниками.
- Сборка: 583527 байт flash (17%), 27808 байт RAM (8%).
- Две прошивки: полная (merged, USB 0x0) и launcher app-only (SD/0x10000).
- Проект завершён: заставка → меню (4 пункта) → перебор/категории/справка/настройки.
