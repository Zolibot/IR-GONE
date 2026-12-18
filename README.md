# IR-GONE v1.1

**ИК-выключатель техники для M5Stack Cardputer ADV** — передача ИК-кодов
выключения (POWER/OFF) для телевизоров, гирлянд и LED-лент, популярных в РФ.

Название — отсылка к классике TV-B-Gone.

| Заставка | Главное меню | Настройки |
|:---:|:---:|:---:|
| ![splash](docs/screenshots/01_splash.png) | ![menu](docs/screenshots/02_main_menu.png) | ![settings](docs/screenshots/07_settings.png) |

| Автоперебор: группы | Перебор | Категории |
|:---:|:---:|:---:|
| ![sweep](docs/screenshots/03_sweep_groups.png) | ![run](docs/screenshots/09_sweep_run.png) | ![cats](docs/screenshots/04_categories.png) |

| Список устройств | Карточка кода | Справка |
|:---:|:---:|:---:|
| ![devices](docs/screenshots/05_devices.png) | ![code](docs/screenshots/06_code_card.png) | ![help](docs/screenshots/08_help.png) |

| Ручной перебор | Избранные устройства |
|:---:|:---:|
| ![manual](docs/screenshots/10_manual.png) | ![favs](docs/screenshots/11_favorites.png) |

> Скриншоты — монохромный рендер тем же шрифтом `u8g2_font_6x13_t_cyrillic`,
> что и в прошивке (генератор: `tools/screenshots/`). На цветном TFT устройства
> заголовок — голубой, выделенный пункт — с синей подложкой.

## Возможности

1. **Автоперебор кодов** — автоматическая передача всех OFF-кодов выбранной
   группы устройств или всех подряд, с индикатором прогресса:
   - Все устройства (170 кодов)
   - ТВ — топ РФ (6 самых популярных брендов)
   - ТВ — все (79 кодов)
   - Гирлянды и LED (91 код)
2. **Ручной перебор кодов** — пошаговый обход устройств категории:
   **Enter — отправить сигнал и сразу перейти к следующему устройству**
   (в конце списка — возврат к началу); **Backspace — вернуться назад**
   (к только что проверенному устройству); **f — сохранить сработавшее
   устройство в избранное** (на SD-карту).
3. **Категории устройств** — телеВизоры / гирлянды и LED-ленты → список
   устройств → карточка кода (протокол, addr/cmd, рамка) → **Enter — передача**.
4. **Избранные устройства** — ранее сохранённые (проверенно сработавшие)
   коды: **Enter — передача**, **«-» — удалить** из списка. Хранятся на
   SD-карте (`/irgone/favorites.txt`), переживают перезагрузку.
   В списках устройств сработавшие помечены «* ».
5. **Справка** — краткая справка по программе.
6. **Настройки** — выбор ИК-передатчика: встроенный GPIO44 или внешний
   на одном из свободных пинов (выбор сохраняется в NVS).

Выход в предыдущее меню — **Backspace** на всех уровнях
(в ручном переборе — по шагам назад, на первом устройстве — выход
к выбору категории).

## База кодов

- 79 кодов POWER/OFF для телевизоров (Meta-TV-IR + Flipper-IRDB),
  отсортированы по популярности на рынке РФ (3 тира);
- 91 уникальный OFF-код гирлянд/LED-лент (Flipper-IRDB LED_Lighting);
- кодирование: IRremoteESP8266 2.9.0 (та же библиотека, что в Meta-TV-IR);
- протоколы: NEC, NECext, Samsung, Sony SIRC, RC5, RC6, Kaseikyo, RCA,
  JVC, Pioneer, Sharp.

Таблица кодов: `ir_codes.h` (авто-генерация `tools/gen_ir_codes.py`
из данных проекта [tv-off](https://github.com/Zolibot/tv-off)).

## Управление (клавиатура Cardputer)

| Клавиша | Действие |
|---------|----------|
| `;` или `w` | вверх |
| `.` или `s` | вниз |
| Enter | OK / запуск / передача |
| Backspace | назад (предыдущее меню) |

## Железо

- M5Stack **Cardputer ADV** (ESP32-S3, экран 240×135);
- ИК-передатчик: встроенный, **GPIO44**, несущая 38 кГц;
- направление на устройство, расстояние 1–5 м.

### Внешний ИК-передатчик

В меню «Настройки» можно выбрать внешний ИК-светодиод на свободных пинах:
**GPIO3, GPIO4, GPIO5, GPIO13, GPIO14, GPIO15, GPIO39, GPIO40**
(помимо встроенного GPIO44). Выбор сохраняется в NVS и переживает
перезагрузку.

> **Внимание:** GPIO4 занят SD-картой (на ней хранятся избранные устройства,
> `/irgone/favorites.txt`) — при установленном внешнем ИК-диода на GPIO4
> SD-карта работать не будет.

**Полярность подключения внешнего ИК-диода:**

```
GPIO ────[резистор 47–100 Ом]────▶|──── GND
                                  D1 (ИК-LED)
```

- **анод (+**, длинная ножка**)** — к GPIO через токоограничивающий
  резистор 47–100 Ом;
- **катод (−**, короткая ножка**)** — к GND;
- вывод **активно-высокий**: GPIO HIGH — диод открыт (несущая 38 кГц
  формируется программно, как и для встроенного передатчика).

Проверка без устройства: камера телефона видит ИК-излучение как
фиолетовую вспышку.

## Прошивка: два варианта

| Файл | Размер | Что это | Как прошивать |
|------|--------|---------|---------------|
| `IR-GONE_v1.1_8MB_merged.bin` | 8 МБ | Полный образ: bootloader + таблица разделов + приложение | По USB, запись на адрес `0x0` |
| `IR-GONE_v1.1_8MB_app.bin` | 616 КБ | Только приложение (app0, 0x10000) | С SD-карты через **bmorcelli/Launcher**, или по USB на `0x10000` |

Оба варианта собраны с одинаковым FQBN:
`esp32:esp32:m5stack_cardputer:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=opi`.

### Сборка из исходников

```bash
~/.local/bin/arduino-cli compile \
  --fqbn "esp32:esp32:m5stack_cardputer:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=opi" \
  --output-dir /tmp/ir_gone_build /home/greger/Arduino/ir-gone
```

Результат в `/tmp/ir_gone_build/`:
- `ir-gone.ino.bin` — app-only (для Launcher);
- `ir-gone.ino.merged.bin` — полный образ (для USB-записи на 0x0).

### Прошивка по USB (полная)

```bash
~/.local/bin/arduino-cli upload -p /dev/ttyACM0 \
  --fqbn "esp32:esp32:m5stack_cardputer:FlashSize=8M,PartitionScheme=default_8MB,PSRAM=opi" \
  /home/greger/Arduino/ir-gone
```

### Прошивка app-only через esptool

```bash
esptool.py --port /dev/ttyACM0 write_flash 0x10000 IR-GONE_v1.1_8MB_app.bin
```

### Через Launcher (SD-карта)

Скопируйте `IR-GONE_v1.1_8MB_app.bin` в корень SD-карты, вставьте карту
в Cardputer ADV и используйте «Install from SD» в прошивке Launcher
(github.com/bmorcelli/Launcher). Launcher пишет только в раздел приложения —
bootloader и таблица разделов не затрагиваются.

**Не прошивайте merged-образ через Launcher** — он перезапишет сам Launcher.

## Структура проекта

| Файл | Назначение |
|------|------------|
| `ir-gone.ino` | основной скетч: заставка, state-машина экранов, меню, ввод |
| `ir_codes.h` | таблица 170 ИК-кодов (авто-генерация) |
| `ir_tx.h` / `ir_tx.cpp` | отправка кодов всеми протоколами, смена пина |
| `favorites.h` / `favorites.cpp` | избранное: чтение/запись `/irgone/favorites.txt` на SD |
| `font_cyr.h` | шрифт u8g2 6×13 с кириллицей (авто-генерация) |
| `tools/gen_ir_codes.py` | генератор `ir_codes.h` из данных tv-off |
| `tools/screenshots/` | хост-рендер скриншотов UI (u8g2, PBM→PNG) |
| `docs/screenshots/` | скриншоты экранов |
| `releases/` | бинарники прошивок (в git не попадают) |
| `PLAN.md` / `LOG.md` | план работ и пошаговый журнал |

## Важно

- Многие дешёвые пульты гирлянд — **RF 433 МГц, а не ИК**. Проверка: камера
  телефона (ИК видна как фиолетовая вспышка).
- У телевизоров Xiaomi ИК-выключения не существует (Bluetooth-пульт).
- Для гирлянд в базе несколько кнопок-вариантов (Power_on/off и т.п.) —
  перебирайте, если первая не подошла.

## Лицензии и источники

- Коды: [Meta-TV-IR](https://github.com/Metal-Meta/Meta-TV-IR),
  [Flipper-IRDB](https://github.com/Flipper-Zero/Flipper_Infra) (публичные базы);
- Шрифт: `u8g2_font_6x13_t_cyrillic` из
  [U8g2](https://github.com/olikraus/u8g2) (Oliver Kraus, Public domain);
- Отправка: [IRremoteESP8266](https://github.com/IRremoteESP8266/IRremoteESP8266).