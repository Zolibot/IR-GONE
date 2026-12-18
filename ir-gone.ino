// =====================================================================
// IR-GONE v1.1 — ИК-выключатель техники для M5Stack Cardputer ADV
//
// Передача ИК-кодов выключения (POWER/OFF) для телевизоров, гирлянд
// и LED-лент, популярных в РФ. Коды: Meta-TV-IR + Flipper-IRDB
// (таблица ir_codes.h, 170 кодов). Отправка: IRremoteESP8266.
//
// Режимы: автоперебор, ручной перебор (Enter — отправить и перейти к
// следующему устройству), категории, избранные устройства (SD-карта,
// /irgone/favorites.txt), справка, настройки.
//
// Меню и заставка — по образцу проекта uarterm (M5GFX sprite-рендер).
// Кириллица: шрифт u8g2_font_6x13_t_cyrillic (font_cyr.h).
//
// ИК-передатчик: встроенный в Cardputer ADV, GPIO44, 38 кГц.
//
// Клавиши:  ; / w — вверх    . / s — вниз
//           Enter — OK / запуск / передача
//           Backspace — назад (предыдущее меню / устройство)
//           f — сохранить устройство в избранное (ручной перебор)
//           - — удалить устройство из избранного
// =====================================================================

#include <M5Cardputer.h>
#include <M5GFX.h>
#include <Preferences.h>
#include "font_cyr.h"
#include "ir_codes.h"
#include "ir_tx.h"
#include "favorites.h"

// ---------------- константы разметки (экран 240x135) ----------------
static constexpr int SW = 240;
static constexpr int SH = 135;
static constexpr int TITLE_Y = 1;
static constexpr int SEP_Y = 14;
static constexpr int LIST_Y = 17;
static constexpr int ROW = 14;
static constexpr int HINT_Y = 122;
static constexpr int LIST_ROWS = (HINT_Y - LIST_Y) / ROW;   // 7
static constexpr uint16_t IR_PIN = 44;                      // Cardputer ADV
static constexpr unsigned long SWEEP_GAP_MS = 140;          // пауза между кодами
static constexpr unsigned long SPLASH_MS = 2200;

// ---------------- экраны ----------------
enum Screen : uint8_t {
    SCR_MAIN,
    SCR_SWEEP_GROUP,
    SCR_SWEEP_RUN,
    SCR_SWEEP_DONE,
    SCR_CATEGORIES,
    SCR_DEVICES,
    SCR_CODES,
    SCR_MANUAL,        // ручной перебор: Enter — отправить и далее
    SCR_FAVORITES,     // избранные устройства (SD-карта)
    SCR_HELP,
    SCR_SETTINGS,
};

static Screen s_screen = SCR_MAIN;

// ---------------- виджеты/состояние ----------------
static LGFX_Sprite* s_spr = nullptr;
static lgfx::U8g2font s_fontCyr(font_u8g2_6x13_cyr);

static int s_menuIdx = 0;            // главное меню
static int s_groupIdx = 0;           // группы перебора
static int s_catIdx = 0;             // категории
static int s_devIdx = 0;             // список устройств
static int s_devScroll = 0;
static int s_cmdIdx = 0;             // экран кода устройства (всегда 0 — один код)
static int s_helpIdx = 0;            // прокрутка справки
static int s_helpScroll = 0;
static int s_pinIdx = 0;              // выбор пина ИК в настройках
static int s_pinScroll = 0;
static uint16_t s_activePin = IR_PIN; // текущий пин ИК-передатчика
static Preferences s_prefs;
static bool s_dirty = true;

// ручной перебор: куда ведёт экран категорий и текущее устройство
enum CatNav : uint8_t { NAV_DEVICES, NAV_MANUAL };
static CatNav  s_catNav = NAV_DEVICES;
static uint8_t s_manCat = CAT_TV;     // категория ручного перебора
static int     s_manIdx = 0;          // текущее устройство в категории
static int     s_manScroll = 0;
// избранное
static int s_favIdx = 0;
static int s_favScroll = 0;

// отфильтрованные списки: индексы в kIrCodes по категории
static uint16_t s_catList[CAT_COUNT][kIrCodesCount];
static uint8_t s_catCount[CAT_COUNT];

// перебор
static uint16_t s_sweepList[kIrCodesCount];
static uint16_t s_sweepCount = 0;
static uint16_t s_sweepPos = 0;
static bool s_sweepRunning = false;
static unsigned long s_lastSend = 0;
static uint16_t s_sweepSent = 0;

// результат отправки (для строки статуса на SCR_CODES)
static char s_status[40] = "";

// группы перебора
enum SweepGroup : uint8_t { SG_ALL, SG_TV_TOP, SG_TV_ALL, SG_LED, SG_COUNT };

static const char* const kGroupNames[SG_COUNT] = {
    "Все устройства",
    "ТВ - топ РФ",
    "ТВ - все",
    "Гирлянды и LED",
};

// Пины ИК-передатчика: 44 - встроенный (Cardputer ADV),
// остальные - внешние ИК-диоды на свободных GPIO.
static const uint16_t kIrPins[] = {44, 3, 4, 5, 13, 14, 15, 39, 40};
static constexpr int kIrPinsCount = sizeof(kIrPins) / sizeof(kIrPins[0]);

// ---------------- текст справки ----------------
static const char* const kHelpLines[] = {
    "IR-GONE v1.1 - ИК-выключатель",
    "техники (ТВ, гирлянды, LED).",
    "",
    "Клавиши:",
    "  ; или w - вверх",
    "  . или s - вниз",
    "  Enter - OK / запуск",
    "  Backspace - назад",
    "  f - в избранное",
    "  - - удалить из избранного",
    "",
    "1. Автоперебор - передача",
    "   всех OFF-кодов группы.",
    "2. Ручной перебор: Enter -",
    "   отправить и перейти к",
    "   следующему устройству;",
    "   f - сохранить сработавшее",
    "   в избранное (SD-карта);",
    "   Del - назад.",
    "3. Категории - ТВ / гирлянды:",
    "   устройство, код, Enter.",
    "4. Избранные - сохранённые",
    "   устройства: Enter -",
    "   передача, - удалить.",
    "5. Настройки - пин ИК:",
    "   встроенный GPIO44 или",
    "   внешние GPIO3,4,5,13,",
    "   14,15,39,40 (выбор Enter).",
    "",
    "Внешний ИК-светодиод:",
    "  анод (+) -> на GPIO через",
    "  резистор 47-100 Ом;",
    "  катод (-) -> GND.",
    "  GPIO HIGH - диод открыт",
    "  (активно-высокий, 38 кГц).",
    "  Примечание: GPIO4 занят",
    "  SD-картой (конфликт).",
    "",
    "Внимание: многие пульты",
    "гирлянд - RF 433 МГц, а не ИК.",
    "Проверьте камеру телефона.",
    "",
    "Коды: Meta-TV-IR, Flipper-IRDB",
    "(170 кодов: 79 ТВ + 91 LED).",
};
static constexpr int kHelpCount = sizeof(kHelpLines) / sizeof(kHelpLines[0]);

// ---------------- отрисовка ----------------

static void drawTitle(const char* s) {
    s_spr->setTextColor(TFT_CYAN, TFT_BLACK);
    s_spr->setCursor(2, TITLE_Y);
    s_spr->print(s);
    s_spr->drawFastHLine(0, SEP_Y, SW, TFT_DARKGREY);
}

static void drawHint(const char* s) {
    s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
    s_spr->setCursor(2, HINT_Y);
    s_spr->print(s);
}

// строка списка с прокруткой и подсветкой выбора
static void drawListRow(int visIdx, int realIdx, const char* text, bool selected) {
    int y = LIST_Y + visIdx * ROW;
    if (selected) {
        s_spr->fillRect(2, y - 1, SW - 4, ROW - 1, TFT_BLUE);
        s_spr->setTextColor(TFT_WHITE, TFT_BLUE);
    } else {
        s_spr->setTextColor(TFT_LIGHTGRAY, TFT_BLACK);
    }
    s_spr->setCursor(6, y);
    s_spr->print(text);
}

static void renderList(const char* const* items, int count, int sel, int scroll) {
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = scroll + vi;
        if (i >= count) break;
        drawListRow(vi, i, items[i], i == sel);
    }
    if (scroll > 0) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, LIST_Y - 2);
        s_spr->print("^");
    }
    if (scroll + LIST_ROWS < count) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, HINT_Y - 14);
        s_spr->print("v");
    }
}

// ---------------- построение списков ----------------

static void buildCategoryLists() {
    uint8_t n[CAT_COUNT] = {0, 0};
    for (uint16_t i = 0; i < kIrCodesCount; i++) {
        s_catList[kIrCodes[i].cat][n[kIrCodes[i].cat]++] = i;
    }
    for (int c = 0; c < CAT_COUNT; c++) s_catCount[c] = n[c];
}

static uint16_t groupCount(int g) {
    uint16_t n = 0;
    for (uint16_t i = 0; i < kIrCodesCount; i++) {
        const IrCode& c = kIrCodes[i];
        if (g == SG_ALL ||
            (g == SG_TV_TOP && c.cat == CAT_TV && c.tier == 1) ||
            (g == SG_TV_ALL && c.cat == CAT_TV) ||
            (g == SG_LED && c.cat == CAT_LED)) n++;
    }
    return n;
}

static void buildSweepList(int g) {
    s_sweepCount = 0;
    for (uint16_t i = 0; i < kIrCodesCount; i++) {
        const IrCode& c = kIrCodes[i];
        bool take = (g == SG_ALL) ||
                    (g == SG_TV_TOP && c.cat == CAT_TV && c.tier == 1) ||
                    (g == SG_TV_ALL && c.cat == CAT_TV) ||
                    (g == SG_LED && c.cat == CAT_LED);
        if (take) s_sweepList[s_sweepCount++] = i;
    }
    s_sweepPos = 0;
    s_sweepSent = 0;
}

// ---------------- экраны: рендер ----------------

static char s_buf[48];

static void renderMain() {
    drawTitle("IR-GONE v1.1");
    static const char* items[6] = {
        "1. Автоперебор кодов",
        "2. Ручной перебор кодов",
        "3. Категории устройств",
        "4. Избранные устройства",
        "5. Справка",
        "6. Настройки",
    };
    renderList(items, 6, s_menuIdx, 0);
    drawHint(";.=выбор  Enter=OK");
}

static void renderSweepGroup() {
    drawTitle("Автоперебор - группа");
    for (int vi = 0; vi < SG_COUNT; vi++) {
        int i = vi;  // групп всего 4 — прокрутка не нужна
        snprintf(s_buf, sizeof(s_buf), "%s (%u)", kGroupNames[i],
                 (unsigned)groupCount(i));
        drawListRow(vi, i, s_buf, i == s_groupIdx);
    }
    drawHint("Enter=пуск  Del=назад");
}

static void renderSweepRun() {
    drawTitle("Автоперебор...");
    if (s_sweepPos >= s_sweepCount) return;
    const IrCode& c = kIrCodes[s_sweepList[s_sweepPos]];

    s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
    s_spr->setCursor(6, LIST_Y);
    s_spr->print("Сейчас:");

    s_spr->setTextColor(TFT_WHITE, TFT_BLACK);
    s_spr->setCursor(6, LIST_Y + ROW);
    snprintf(s_buf, sizeof(s_buf), "%s", c.name);
    s_spr->print(s_buf);

    s_spr->setCursor(6, LIST_Y + 2 * ROW);
    snprintf(s_buf, sizeof(s_buf), "%s  %s", irProtoName(c.proto),
             c.full ? "FULL" : "encode");
    s_spr->print(s_buf);

    // прогресс
    int py = LIST_Y + 3 * ROW + 6;
    s_spr->drawRect(4, py, SW - 8, 10, TFT_DARKGREY);
    int fill = (int)((long)(SW - 12) * s_sweepPos / (s_sweepCount ? s_sweepCount : 1));
    if (fill > 0) s_spr->fillRect(6, py + 2, fill, 6, TFT_GREEN);

    s_spr->setTextColor(TFT_CYAN, TFT_BLACK);
    s_spr->setCursor(6, py + 14);
    snprintf(s_buf, sizeof(s_buf), "%u/%u  отправлено: %u",
             (unsigned)s_sweepPos, (unsigned)s_sweepCount, (unsigned)s_sweepSent);
    s_spr->print(s_buf);

    drawHint("Enter/Del - стоп");
}

static void renderSweepDone() {
    drawTitle("Перебор завершён");
    s_spr->setTextColor(TFT_WHITE, TFT_BLACK);
    s_spr->setCursor(6, LIST_Y + ROW);
    snprintf(s_buf, sizeof(s_buf), "Отправлено кодов: %u из %u",
             (unsigned)s_sweepSent, (unsigned)s_sweepCount);
    s_spr->print(s_buf);
    drawHint("Enter - назад");
}

static void renderCategories() {
    drawTitle(s_catNav == NAV_MANUAL ? "Ручной перебор - выбор"
                                     : "Категории устройств");
    static const char* items[2] = {
        "Телевизоры",
        "Гирлянды и LED-ленты",
    };
    for (int vi = 0; vi < 2; vi++) {
        snprintf(s_buf, sizeof(s_buf), "%s (%u)", items[vi],
                 (unsigned)s_catCount[vi]);
        drawListRow(vi, vi, s_buf, vi == s_catIdx);
    }
    drawHint(s_catNav == NAV_MANUAL ? "Enter=перебор  Del=назад"
                                    : "Enter=OK  Del=назад");
}

static void renderDevices() {
    // заголовок с названием категории
    drawTitle(s_catIdx == CAT_TV ? "Телевизоры" : "Гирлянды и LED");

    // строки собираем динамически в буфер указателей;
    // «* » — устройство уже есть в избранном
    static const char* rowPtrs[LIST_ROWS];
    static char rowBufs[LIST_ROWS][44];
    int count = s_catCount[s_catIdx];

    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_devScroll + vi;
        if (i >= count) break;
        const IrCode& c = kIrCodes[s_catList[s_catIdx][i]];
        const char* star = fav::isFavorite(c) ? "* " : "";
        if (c.cat == CAT_TV) {
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]), "%s%s", star, c.name);
        } else {
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]), "%s%s: %s",
                     star, c.name, c.btn);
        }
        rowPtrs[vi] = rowBufs[vi];
    }
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_devScroll + vi;
        if (i >= count) break;
        drawListRow(vi, i, rowPtrs[vi], i == s_devIdx);
    }
    if (s_devScroll > 0) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, LIST_Y - 2);
        s_spr->print("^");
    }
    if (s_devScroll + LIST_ROWS < count) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, HINT_Y - 14);
        s_spr->print("v");
    }
    drawHint("Enter=код  Del=назад");
}

static void renderCodes() {
    uint16_t idx = s_catList[s_catIdx][s_devIdx];
    const IrCode& c = kIrCodes[idx];

    drawTitle(c.name);

    int y = LIST_Y;
    s_spr->setTextColor(TFT_LIGHTGRAY, TFT_BLACK);
    s_spr->setCursor(6, y);
    snprintf(s_buf, sizeof(s_buf), "Команда: %s", c.btn);
    s_spr->print(s_buf);

    y += ROW;
    s_spr->setCursor(6, y);
    snprintf(s_buf, sizeof(s_buf), "Протокол: %s (%u бит)", irProtoName(c.proto),
             (unsigned)c.bits);
    s_spr->print(s_buf);

    y += ROW;
    s_spr->setCursor(6, y);
    snprintf(s_buf, sizeof(s_buf), "Addr: 0x%04X  Cmd: 0x%04X", c.addr, c.cmd);
    s_spr->print(s_buf);

    y += ROW;
    s_spr->setCursor(6, y);
    if (c.full) {
        snprintf(s_buf, sizeof(s_buf), "Рамка:  0x%08lX", (unsigned long)c.full);
    } else {
        snprintf(s_buf, sizeof(s_buf), "Рамка:  вычисляется при отправке");
    }
    s_spr->print(s_buf);

    y += ROW;
    if (c.cat == CAT_TV) {
        s_spr->setCursor(6, y);
        snprintf(s_buf, sizeof(s_buf), "Популярность РФ: tier %u", (unsigned)c.tier);
        s_spr->print(s_buf);
        y += ROW;
    }

    if (s_status[0]) {
        y += 4;
        s_spr->setTextColor(TFT_GREEN, TFT_BLACK);
        s_spr->setCursor(6, y);
        s_spr->print(s_status);
    }
    drawHint("Enter=передать  Del=назад");
}

// Ручной перебор: список устройств категории, Enter — отправить и
// перейти к следующему (в конце списка — возврат к началу), Del — назад,
// f — сохранить текущее устройство в избранное.
static void renderManual() {
    drawTitle(s_manCat == CAT_TV ? "Ручной перебор: ТВ"
                                 : "Ручной перебор: LED");

    static const char* rowPtrs[LIST_ROWS];
    static char rowBufs[LIST_ROWS][44];
    int count = s_catCount[s_manCat];

    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_manScroll + vi;
        if (i >= count) break;
        const IrCode& c = kIrCodes[s_catList[s_manCat][i]];
        const char* star = fav::isFavorite(c) ? "* " : "";
        if (c.cat == CAT_TV) {
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]), "%s%s", star, c.name);
        } else {
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]), "%s%s: %s",
                     star, c.name, c.btn);
        }
        rowPtrs[vi] = rowBufs[vi];
    }
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_manScroll + vi;
        if (i >= count) break;
        drawListRow(vi, i, rowPtrs[vi], i == s_manIdx);
    }
    if (s_manScroll > 0) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, LIST_Y - 2);
        s_spr->print("^");
    }
    if (s_manScroll + LIST_ROWS < count) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, HINT_Y - 14);
        s_spr->print("v");
    }
    if (s_status[0]) {
        s_spr->setTextColor(TFT_GREEN, TFT_BLACK);
        s_spr->setCursor(6, HINT_Y - 12);
        s_spr->print(s_status);
    }
    drawHint("Enter=отпр.  f=избранное  Del=назад");
}

// Избранные устройства (SD-карта): Enter — передача, «-» — удалить.
static void renderFavorites() {
    drawTitle("Избранные устройства");
    int count = fav::count();

    if (count == 0) {
        s_spr->setTextColor(TFT_LIGHTGRAY, TFT_BLACK);
        s_spr->setCursor(6, LIST_Y);
        s_spr->print("Список пуст.");
        s_spr->setCursor(6, LIST_Y + ROW);
        s_spr->print("Добавьте клавишей f в режиме");
        s_spr->setCursor(6, LIST_Y + 2 * ROW);
        s_spr->print("ручного перебора (SD-карта).");
        if (!fav::ready()) {
            s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
            s_spr->setCursor(6, LIST_Y + 4 * ROW);
            s_spr->print("SD-карта не найдена.");
        }
        drawHint("Del=назад");
        return;
    }

    static const char* rowPtrs[LIST_ROWS];
    static char rowBufs[LIST_ROWS][44];
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_favScroll + vi;
        if (i >= count) break;
        const FavEntry& e = fav::get(i);
        if (e.cat == CAT_TV) {
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]), "%s", e.name);
        } else {
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]), "%s: %s", e.name, e.btn);
        }
        rowPtrs[vi] = rowBufs[vi];
    }
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_favScroll + vi;
        if (i >= count) break;
        drawListRow(vi, i, rowPtrs[vi], i == s_favIdx);
    }
    if (s_favScroll > 0) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, LIST_Y - 2);
        s_spr->print("^");
    }
    if (s_favScroll + LIST_ROWS < count) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, HINT_Y - 14);
        s_spr->print("v");
    }
    if (s_status[0]) {
        s_spr->setTextColor(TFT_GREEN, TFT_BLACK);
        s_spr->setCursor(6, HINT_Y - 12);
        s_spr->print(s_status);
    }
    drawHint("Enter=передать  -=удалить  Del=назад");
}

static void renderSettings() {
    drawTitle("Настройки: пин ИК");

    static const char* rowPtrs[LIST_ROWS];
    static char rowBufs[LIST_ROWS][32];
    int count = kIrPinsCount;

    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_pinScroll + vi;
        if (i >= count) break;
        bool active = (kIrPins[i] == s_activePin);
        if (kIrPins[i] == 44)
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]),
                     "GPIO44 - встроенный%s", active ? " *" : "");
        else
            snprintf(rowBufs[vi], sizeof(rowBufs[vi]),
                     "GPIO%u - внешний%s", (unsigned)kIrPins[i],
                     active ? " *" : "");
        rowPtrs[vi] = rowBufs[vi];
    }
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_pinScroll + vi;
        if (i >= count) break;
        drawListRow(vi, i, rowPtrs[vi], i == s_pinIdx);
    }
    if (s_pinScroll > 0) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, LIST_Y - 2);
        s_spr->print("^");
    }
    if (s_pinScroll + LIST_ROWS < count) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, HINT_Y - 14);
        s_spr->print("v");
    }
    if (s_status[0]) {
        s_spr->setTextColor(TFT_GREEN, TFT_BLACK);
        s_spr->setCursor(6, HINT_Y - 12);
        s_spr->print(s_status);
    }
    drawHint("Enter=выбор  Del=назад");
}

static void renderHelp() {
    drawTitle("Справка");
    for (int vi = 0; vi < LIST_ROWS; vi++) {
        int i = s_helpScroll + vi;
        if (i >= kHelpCount) break;
        s_spr->setTextColor(TFT_LIGHTGRAY, TFT_BLACK);
        s_spr->setCursor(6, LIST_Y + vi * ROW);
        s_spr->print(kHelpLines[i]);
    }
    if (s_helpScroll > 0) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, LIST_Y - 2);
        s_spr->print("^");
    }
    if (s_helpScroll + LIST_ROWS < kHelpCount) {
        s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
        s_spr->setCursor(SW - 10, HINT_Y - 14);
        s_spr->print("v");
    }
    drawHint(";.=прокрутка  Del=назад");
}

static void render() {
    if (!s_spr) return;
    s_spr->fillSprite(TFT_BLACK);
    switch (s_screen) {
        case SCR_MAIN:        renderMain();        break;
        case SCR_SWEEP_GROUP: renderSweepGroup();  break;
        case SCR_SWEEP_RUN:   renderSweepRun();    break;
        case SCR_SWEEP_DONE:  renderSweepDone();   break;
        case SCR_CATEGORIES:  renderCategories();  break;
        case SCR_DEVICES:     renderDevices();     break;
        case SCR_CODES:       renderCodes();       break;
        case SCR_MANUAL:      renderManual();      break;
        case SCR_FAVORITES:   renderFavorites();   break;
        case SCR_HELP:        renderHelp();        break;
        case SCR_SETTINGS:    renderSettings();    break;
    }
    s_spr->pushSprite(0, 0);
    s_dirty = false;
}

// ---------------- перебор ----------------

static void sweepStep() {
    if (!s_sweepRunning) return;
    if (millis() - s_lastSend < SWEEP_GAP_MS) return;
    if (s_sweepPos >= s_sweepCount) {
        s_sweepRunning = false;
        s_screen = SCR_SWEEP_DONE;
        s_dirty = true;
        return;
    }
    const IrCode& c = kIrCodes[s_sweepList[s_sweepPos]];
    if (ir_tx::send(c)) s_sweepSent++;
    s_sweepPos++;
    s_lastSend = millis();
    s_dirty = true;
}

// ---------------- ввод ----------------

static void scrollDevList() {
    int count = s_catCount[s_catIdx];
    if (s_devIdx < s_devScroll) s_devScroll = s_devIdx;
    if (s_devIdx >= s_devScroll + LIST_ROWS) s_devScroll = s_devIdx - LIST_ROWS + 1;
    (void)count;
}

static void scrollManual() {
    if (s_manIdx < s_manScroll) s_manScroll = s_manIdx;
    if (s_manIdx >= s_manScroll + LIST_ROWS) s_manScroll = s_manIdx - LIST_ROWS + 1;
}

static void scrollFav() {
    if (s_favIdx < s_favScroll) s_favScroll = s_favIdx;
    if (s_favIdx >= s_favScroll + LIST_ROWS) s_favScroll = s_favIdx - LIST_ROWS + 1;
}

static void sendCurrentCode() {
    uint16_t idx = s_catList[s_catIdx][s_devIdx];
    const IrCode& c = kIrCodes[idx];
    bool ok = ir_tx::send(c);
    snprintf(s_status, sizeof(s_status), ok ? ">> Отправлено!" : ">> Ошибка отправки");
    s_dirty = true;
}

static void handleInput(bool up, bool down, bool ok, bool back,
                        bool favK, bool minusK) {
    if (!up && !down && !ok && !back && !favK && !minusK) return;

    switch (s_screen) {
        case SCR_MAIN:
            if (up && s_menuIdx > 0) { s_menuIdx--; s_dirty = true; }
            if (down && s_menuIdx < 5) { s_menuIdx++; s_dirty = true; }
            if (ok) {
                s_status[0] = 0;
                switch (s_menuIdx) {
                    case 0:  s_screen = SCR_SWEEP_GROUP; break;
                    case 1:  s_catNav = NAV_MANUAL;  s_screen = SCR_CATEGORIES; break;
                    case 2:  s_catNav = NAV_DEVICES; s_screen = SCR_CATEGORIES; break;
                    case 3:  s_favIdx = 0; s_favScroll = 0; s_screen = SCR_FAVORITES; break;
                    case 4:  s_helpIdx = 0; s_helpScroll = 0; s_screen = SCR_HELP; break;
                    default: s_screen = SCR_SETTINGS; break;
                }
                s_dirty = true;
            }
            break;

        case SCR_SWEEP_GROUP:
            if (up && s_groupIdx > 0) { s_groupIdx--; s_dirty = true; }
            if (down && s_groupIdx < SG_COUNT - 1) { s_groupIdx++; s_dirty = true; }
            if (ok) {
                buildSweepList(s_groupIdx);
                s_sweepRunning = true;
                s_lastSend = 0;
                s_screen = SCR_SWEEP_RUN;
                s_dirty = true;
            }
            if (back) { s_screen = SCR_MAIN; s_dirty = true; }
            break;

        case SCR_SWEEP_RUN:
            if (ok || back) {
                s_sweepRunning = false;
                s_screen = SCR_SWEEP_GROUP;
                s_dirty = true;
            }
            break;

        case SCR_SWEEP_DONE:
            if (ok || back) { s_screen = SCR_SWEEP_GROUP; s_dirty = true; }
            break;

        case SCR_CATEGORIES:
            if (up && s_catIdx > 0) { s_catIdx--; s_dirty = true; }
            if (down && s_catIdx < CAT_COUNT - 1) { s_catIdx++; s_dirty = true; }
            if (ok) {
                s_status[0] = 0;
                if (s_catNav == NAV_MANUAL) {
                    s_manCat = s_catIdx;
                    s_manIdx = 0;
                    s_manScroll = 0;
                    s_screen = SCR_MANUAL;
                } else {
                    s_devIdx = 0; s_devScroll = 0;
                    s_screen = SCR_DEVICES;
                }
                s_dirty = true;
            }
            if (back) { s_screen = SCR_MAIN; s_dirty = true; }
            break;

        case SCR_DEVICES: {
            int count = s_catCount[s_catIdx];
            if (up && s_devIdx > 0) { s_devIdx--; scrollDevList(); s_dirty = true; }
            if (down && s_devIdx < count - 1) { s_devIdx++; scrollDevList(); s_dirty = true; }
            if (ok && count > 0) {
                s_cmdIdx = 0;
                s_status[0] = 0;
                s_screen = SCR_CODES; s_dirty = true;
            }
            if (back) { s_screen = SCR_CATEGORIES; s_dirty = true; }
            break;
        }

        case SCR_CODES:
            if (ok) sendCurrentCode();
            if (back) { s_screen = SCR_DEVICES; s_dirty = true; }
            break;

        case SCR_MANUAL: {
            int count = s_catCount[s_manCat];
            if (up && s_manIdx > 0) { s_manIdx--; scrollManual(); s_dirty = true; }
            if (down && s_manIdx < count - 1) { s_manIdx++; scrollManual(); s_dirty = true; }
            if (ok && count > 0) {
                const IrCode& c = kIrCodes[s_catList[s_manCat][s_manIdx]];
                s_status[0] = 0;
                if (!ir_tx::send(c))
                    snprintf(s_status, sizeof(s_status), ">> Ошибка отправки");
                // сразу переходим к следующему (в конце списка — к началу)
                s_manIdx = (s_manIdx + 1) % count;
                scrollManual();
                s_dirty = true;
            }
            if (favK && count > 0) {
                const IrCode& c = kIrCodes[s_catList[s_manCat][s_manIdx]];
                switch (fav::add(c)) {
                    case 0:  snprintf(s_status, sizeof(s_status),
                                      "Сохранено: %s", c.name); break;
                    case 1:  snprintf(s_status, sizeof(s_status),
                                      "Уже в избранном"); break;
                    case -1: snprintf(s_status, sizeof(s_status),
                                      "Нет SD-карты"); break;
                    case -3: snprintf(s_status, sizeof(s_status),
                                      "Список избранного полон"); break;
                    default: snprintf(s_status, sizeof(s_status),
                                      "Ошибка записи SD"); break;
                }
                s_dirty = true;
            }
            if (back) {
                if (s_manIdx > 0) {
                    s_manIdx--; scrollManual(); s_dirty = true;
                } else {
                    s_status[0] = 0;
                    s_screen = SCR_CATEGORIES; s_dirty = true;
                }
            }
            break;
        }

        case SCR_FAVORITES: {
            int count = fav::count();
            if (up && s_favIdx > 0) { s_favIdx--; scrollFav(); s_dirty = true; }
            if (down && s_favIdx < count - 1) { s_favIdx++; scrollFav(); s_dirty = true; }
            if (ok && count > 0) {
                FavEntry e = fav::get(s_favIdx);   // копия: запись стабильна
                IrCode c;
                fav::toIrCode(e, c);
                bool sent = ir_tx::send(c);
                snprintf(s_status, sizeof(s_status),
                         sent ? ">> Отправлено!" : ">> Ошибка отправки");
                s_dirty = true;
            }
            if (minusK && count > 0) {
                if (fav::removeAt(s_favIdx))
                    snprintf(s_status, sizeof(s_status), "Удалено");
                else
                    snprintf(s_status, sizeof(s_status), "Ошибка удаления SD");
                if (s_favIdx >= fav::count()) s_favIdx = fav::count() - 1;
                if (s_favIdx < 0) s_favIdx = 0;
                scrollFav();
                s_dirty = true;
            }
            if (back) { s_status[0] = 0; s_screen = SCR_MAIN; s_dirty = true; }
            break;
        }

        case SCR_HELP:
            if (up && s_helpIdx > 0) { s_helpIdx--; s_dirty = true; }
            if (down && s_helpIdx < kHelpCount - 1) { s_helpIdx++; s_dirty = true; }
            if (s_helpIdx < s_helpScroll) s_helpScroll = s_helpIdx;
            if (s_helpIdx >= s_helpScroll + LIST_ROWS) s_helpScroll = s_helpIdx - LIST_ROWS + 1;
            if (back) { s_screen = SCR_MAIN; s_dirty = true; }
            break;

        case SCR_SETTINGS: {
            if (up && s_pinIdx > 0) {
                s_pinIdx--;
                if (s_pinIdx < s_pinScroll) s_pinScroll = s_pinIdx;
                s_dirty = true;
            }
            if (down && s_pinIdx < kIrPinsCount - 1) {
                s_pinIdx++;
                if (s_pinIdx >= s_pinScroll + LIST_ROWS)
                    s_pinScroll = s_pinIdx - LIST_ROWS + 1;
                s_dirty = true;
            }
            if (ok) {
                uint16_t p = kIrPins[s_pinIdx];
                if (p != s_activePin) {
                    ir_tx::setPin(p);
                    s_activePin = p;
                    s_prefs.putUInt("pin", p);
                    snprintf(s_status, sizeof(s_status),
                             "GPIO%u применён", (unsigned)p);
                } else {
                    snprintf(s_status, sizeof(s_status),
                             "GPIO%u уже активен", (unsigned)p);
                }
                s_dirty = true;
            }
            if (back) { s_screen = SCR_MAIN; s_dirty = true; }
            break;
        }
    }
}

static void pollKeys() {
    M5Cardputer.update();
    if (!M5Cardputer.Keyboard.isChange()) return;
    if (!M5Cardputer.Keyboard.isPressed()) return;

    auto ks = M5Cardputer.Keyboard.keysState();
    bool up = false, down = false, ok = false, back = false;
    bool favK = false, minusK = false;
    if (ks.enter) ok = true;
    if (ks.del) back = true;
    for (auto c : ks.word) {
        if (c == ';' || c == 'w' || c == 'W') up = true;
        if (c == '.' || c == 's' || c == 'S') down = true;
        if (c == 'f' || c == 'F') favK = true;
        if (c == '-') minusK = true;
    }
    handleInput(up, down, ok, back, favK, minusK);
}

// ---------------- заставка ----------------

static void showSplash() {
    // заставка рисуется шрифтом по умолчанию (только ASCII-название)
    s_spr->fillSprite(TFT_BLACK);
    s_spr->setTextSize(4);
    s_spr->setTextColor(TFT_CYAN, TFT_BLACK);
    int w = 7 * 6 * 4;  // "IR-GONE" — 7 символов
    s_spr->setCursor((SW - w) / 2, SH / 2 - 26);
    s_spr->print("IR-GONE");

    s_spr->setTextSize(1);
    s_spr->setTextColor(TFT_DARKGREY, TFT_BLACK);
    const char* sub = "v1.1  Cardputer ADV";
    s_spr->setCursor((SW - (int)strlen(sub) * 6) / 2, SH / 2 + 14);
    s_spr->print(sub);

    s_spr->pushSprite(0, 0);
    unsigned long start = millis();
    while (millis() - start < SPLASH_MS) {
        M5Cardputer.update();
        delay(20);
    }
}

// ---------------- Arduino ----------------

void setup() {
    Serial.begin(115200);

    auto cfg = M5.config();
    M5Cardputer.begin(cfg);

    s_spr = new LGFX_Sprite(&M5Cardputer.Display);
    if (!s_spr->createSprite(SW, SH)) {
        Serial.println("FATAL: sprite alloc failed");
        while (true) delay(1000);
    }

    // Пин ИК-передатчика из NVS (по умолчанию - встроенный GPIO44)
    s_prefs.begin("irgone", false);
    uint16_t savedPin = s_prefs.getUInt("pin", IR_PIN);
    s_activePin = IR_PIN;
    for (int i = 0; i < kIrPinsCount; i++) {
        if (kIrPins[i] == savedPin) {
            s_activePin = savedPin;
            s_pinIdx = i;
            break;
        }
    }
    ir_tx::begin(s_activePin);
    buildCategoryLists();

    // SD-карта и список избранных устройств
    bool sdOk = fav::begin();
    Serial.printf("SD: %s, избранное: %d\n",
                  sdOk ? "OK" : "не найдена", fav::count());

    showSplash();

    // рабочее меню — кириллическим шрифтом
    s_spr->setFont(&s_fontCyr);
    s_spr->setTextSize(1);
    s_spr->setTextWrap(false);

    s_screen = SCR_MAIN;
    s_dirty = true;
    render();
}

void loop() {
    pollKeys();
    sweepStep();
    if (s_dirty) render();
#ifdef IRGONE_HEARTBEAT
    // отладочный heartbeat: сборка с -DIRGONE_HEARTBEAT (arduino-cli:
    // --build-property "compiler.cpp.extra_flags=-DIRGONE_HEARTBEAT")
    static unsigned long lastBeat = 0;
    if (millis() - lastBeat >= 2000) {
        lastBeat = millis();
        Serial.printf("alive %lu ms, screen=%d, fav=%d, sd=%d\n",
                      millis(), (int)s_screen, fav::count(), (int)fav::ready());
    }
#endif
    delay(5);
}
