# IR-GONE — план работ

**IR-GONE v1.0** — ИК-выключатель техники (ТВ, гирлянды, LED-ленты) для M5Stack Cardputer ADV.
Название — отсылка к классическому TV-B-Gone: «ИК-оружие» массового выключения.

Заставка и меню сделаны по образцу проекта `/home/greger/Arduino/uarterm`
(M5GFX + M5Cardputer, sprite-рендеринг, навигация `;`/`.` + Enter + Backspace).

## Требования

1. Заставка только с названием программы (название придумано: **IR-GONE**).
2. Главное меню:
   - **1. Автоперебор кодов** — автоматический перебор IR-кодов выключения
     и их передача: по выбранной группе устройств или всё подряд;
   - **2. Категории** — выбрать категорию → список устройств → команда выключения
     → по кнопке OK передача по ИК;
   - **3. Справка** — краткая справка по программе.
3. Выход в предыдущее меню — кнопка Backspace на всех уровнях.
4. Прошивка для Cardputer ADV (ИК-передатчик GPIO44, 38 кГц).
5. `git init` + пошаговое логирование (LOG.md), коммит после каждого шага.

## Источники кодов

- `docs/` и `arduino/power_codes.h` проекта `/home/greger/Arduino/tv-off`:
  79 кодов POWER/OFF для ТВ (Meta-TV-IR + Flipper-IRDB, 3 тира по популярности в РФ)
  и 91 уникальный OFF-код гирлянд/LED (Flipper-IRDB LED_Lighting).
- Кодирование — IRremoteESP8266 2.9.0 (та же библиотека, что в Meta-TV-IR).

## Шаги

- [x] 1. Изучить uarterm: фреймворк, заставка, клавиши, рендер (M5GFX sprite).
- [x] 2. Каркас проекта: git init, PLAN/LOG/README, .gitignore.
- [x] 3. Кириллический шрифт u8g2_font_6x13_t_cyrillic → font_cyr.h.
- [x] 4. Сгенерировать ir_codes.h (таблица 170 кодов из tv-off JSON).
- [x] 5. Прошивка: ir-gone.ino + ir_tx.h/cpp (заставка, меню, перебор, отправка).
- [x] 6. Сборка arduino-cli (FQBN esp32:esp32:m5stack_cardputer).
- [x] 7. Прошивка Cardputer ADV через /dev/ttyACM0.
- [x] 8. Финальная проверка, лог, коммит.
- [x] 9. Настройки: внешний ИК на GPIO3/4/5/13/14/15/39/40 (NVS), справка
      с полярностью, две прошивки (полная + launcher app-only), скриншоты UI.
- [x] 10. Публикация: проверка на секреты, gh, репозиторий, релиз v1.0.
      https://github.com/Zolibot/IR-GONE + release v1.0 (merged + app-only).

## Технические решения

- **Платформа**: ESP32-S3, FQBN `esp32:esp32:m5stack_cardputer:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=opi` (как в uarterm/build.sh).
- **ЭКРАН**: 240×135, sprite-рендеринг (LGFX_Sprite), шрифт u8g2 6×13 с кириллицей
  (встроенный шрифт M5GFX кириллицу не поддерживает).
- **ИК**: IRremoteESP8266, пин GPIO44 (встроенный передатчик Cardputer ADV).
  Протоколы: NEC/NECext/Samsung (готовые FULL-рамки), Sony/RC5/RC6/JVC/Pioneer/Sharp
  (encode*+send* как в движке Meta-TV-IR), Kaseikyo/RCA (pack_kaseikyo/pack_rca + sendGeneric).
- **Навигация**: `;` вверх, `.` вниз, Enter — OK/пуск, Backspace — назад (соглашение uarterm).
- **Данные**: коды хранятся как плоская таблица `IrCode{name, btn, cat, tier, proto, bits, addr, cmd, full}`.
