/* render_screens.c — скриншоты экранов UI IR-GONE (host-инструмент).
 *
 * Рендерит экраны тем же шрифтом, что и прошивка
 * (u8g2_font_6x13_t_cyrillic), и с теми же константами разметки,
 * что и ir-gone.ino (240x135, TITLE_Y=1, SEP_Y=14, LIST_Y=17,
 * ROW=14, HINT_Y=122, LIST_ROWS=7).
 *
 * Двухпроходная схема (для экранов с выделенным пунктом):
 *   pass 0 (base): всё, КРОМЕ текста выделенной строки (полоса — залитым
 *                  прямоугольником);
 *   pass 1 (text): только текст выделенной строки.
 * Слияние — pbm2png.py: текст поверх полосы — чёрный, остальное — белое,
 * фон — чёрный (белый-по-чёрному, как на TFT-устройстве).
 *
 * Сборка: ./build.sh (нужен gcc; исходники u8g2 из ~/Arduino/libraries).
 */
#include <stdio.h>
#include <string.h>
#include "u8g2.h"

/* --- константы разметки из ir-gone.ino --- */
#define SW          240
#define SH          135
#define TILE_W      30            /* 240/8 */
#define TILE_H      17            /* ceil(135/8) */
#define TITLE_Y     1
#define SEP_Y       14
#define LIST_Y      17
#define ROW         14
#define HINT_Y      122
#define LIST_ROWS   7

static uint8_t g_buf[TILE_W * TILE_H * 8];
static u8g2_t g_u2;
static FILE *s_fp;
static int g_pass = 0;            /* 0 = base, 1 = текст выделения */

/* фейковая геометрия 240x135: движку u8g2 нужны только эти поля */
static const u8x8_display_info_t g_info = {
    .tile_width   = TILE_W,
    .tile_height  = TILE_H,
    .pixel_width  = SW,
    .pixel_height = SH,
};

static void pbm_out(const char *s) { fputs(s, s_fp); }

static void screen_begin(void)
{
    u8x8_t *u8 = (u8x8_t *)&g_u2;   /* u8g2_t начинается с u8x8_t */
    memset(&g_u2, 0, sizeof(g_u2));
    u8->display_info = &g_info;
    u8g2_SetupBuffer(&g_u2, g_buf, TILE_H,
                     u8g2_ll_hvline_vertical_top_lsb, U8G2_R0);
    u8g2_FirstPage(&g_u2);                 /* очищает буфер */
    u8g2_SetFont(&g_u2, u8g2_font_6x13_t_cyrillic);
    u8g2_SetFontPosTop(&g_u2);
    u8g2_SetDrawColor(&g_u2, 1);
}

/* pass 1 содержит ТОЛЬКО текст выделенной строки: весь остальной текст
 * (заголовок, подсказки, невыделенные строки) рисуется лишь в pass 0 */
static void txt(int x, int y, const char *s)
{
    if (g_pass == 1) return;
    u8g2_SetDrawColor(&g_u2, 1);
    u8g2_DrawUTF8(&g_u2, x, y, s);   /* DrawStr — попобайтовый; нужен UTF-8 */
}

static void title(const char *s)
{
    txt(2, TITLE_Y, s);
    if (g_pass == 0) {              /* разделитель — только в base-проходе */
        u8g2_SetDrawColor(&g_u2, 1);
        u8g2_DrawHLine(&g_u2, 0, SEP_Y, SW);
    }
}

static void row(int vi, const char *s, int sel)
{
    int y = LIST_Y + vi * ROW;
    if (sel) {
        if (g_pass == 0) {
            /* полоса выделения — в base-проходе */
            u8g2_SetDrawColor(&g_u2, 1);
            u8g2_DrawBox(&g_u2, 2, y - 1, SW - 4, ROW - 1);
        } else {
            /* текст по полосе — единственный контент text-прохода */
            u8g2_SetDrawColor(&g_u2, 1);
            u8g2_DrawUTF8(&g_u2, 6, y, s);
        }
    } else {
        txt(6, y, s);
    }
}

static void hint(const char *s) { txt(2, HINT_Y, s); }

static void arrow(const char *s, int y) { txt(SW - 10, y, s); }

static void save_pbm(const char *path)
{
    s_fp = fopen(path, "w");
    if (!s_fp) { fprintf(stderr, "cannot open %s\n", path); return; }
    u8g2_WriteBufferPBM(&g_u2, pbm_out);
    fclose(s_fp);
}

typedef void (*draw_fn)(void);

/* экран без выделения — один проход */
static void render1(const char *name, draw_fn draw)
{
    g_pass = 0;
    screen_begin();
    draw();
    char path[128];
    snprintf(path, sizeof(path), "%s.pbm", name);
    save_pbm(path);
    printf("saved %s\n", path);
}

/* экран с выделением — два прохода + слияние в pbm2png.py */
static void render2(const char *name, draw_fn draw)
{
    char path[128];
    g_pass = 0;
    screen_begin();
    draw();
    snprintf(path, sizeof(path), "%s.base.pbm", name);
    save_pbm(path);
    g_pass = 1;
    screen_begin();
    draw();
    snprintf(path, sizeof(path), "%s.text.pbm", name);
    save_pbm(path);
    printf("saved %s.{base,text}.pbm\n", name);
}

/* ---------------- экраны (тексты 1-в-1 из ir-gone.ino) ---------------- */

static void draw_splash(void)
{
    int w;
    /* заголовок крупным шрифтом (на устройстве — дефолтный шрифт M5GFX,
     * textSize 4; здесь — ближайший доступный крупный u8g2-шрифт) */
    u8g2_SetFont(&g_u2, u8g2_font_courB24_tf);
    u8g2_SetFontPosTop(&g_u2);
    w = u8g2_GetStrWidth(&g_u2, "IR-GONE");
    txt((SW - w) / 2, 41, "IR-GONE");
    u8g2_SetFont(&g_u2, u8g2_font_6x13_t_cyrillic);
    w = u8g2_GetStrWidth(&g_u2, "v1.1  Cardputer ADV");
    txt((SW - w) / 2, 81, "v1.1  Cardputer ADV");
}

static void draw_main(void)
{
    title("IR-GONE v1.1");
    row(0, "1. Автоперебор кодов", 1);
    row(1, "2. Ручной перебор кодов", 0);
    row(2, "3. Категории устройств", 0);
    row(3, "4. Избранные устройства", 0);
    row(4, "5. Справка", 0);
    row(5, "6. Настройки", 0);
    hint(";.=выбор  Enter=OK");
}

static void draw_sweep_group(void)
{
    title("Автоперебор - группа");
    row(0, "Все устройства (170)", 1);
    row(1, "ТВ - топ РФ (6)", 0);
    row(2, "ТВ - все (79)", 0);
    row(3, "Гирлянды и LED (91)", 0);
    hint("Enter=пуск  Del=назад");
}

static void draw_categories(void)
{
    title("Категории устройств");
    row(0, "Телевизоры (79)", 1);
    row(1, "Гирлянды и LED-ленты (91)", 0);
    hint("Enter=OK  Del=назад");
}

static void draw_devices(void)
{
    title("Телевизоры");
    row(0, "Haier", 0);
    row(1, "Hisense", 0);
    row(2, "LG", 1);
    row(3, "Samsung", 0);
    row(4, "TCL", 0);
    row(5, "TCL (Roku)", 0);
    row(6, "BBK", 0);
    arrow("v", HINT_Y - 14);
    hint("Enter=код  Del=назад");
}

static void draw_manual(void)
{
    title("Ручной перебор: ТВ");
    row(0, "Haier", 0);
    row(1, "Hisense", 0);
    row(2, "* LG", 1);          /* «*» — устройство уже в избранном */
    row(3, "Samsung", 0);
    row(4, "TCL", 0);
    row(5, "TCL (Roku)", 0);
    row(6, "BBK", 0);
    arrow("v", HINT_Y - 14);
    hint("Enter=отпр.  f=избранное  Del=назад");
}

static void draw_favorites(void)
{
    title("Избранные устройства");
    row(0, "LG", 1);
    row(1, "Samsung", 0);
    row(2, "Baltimore: off", 0);
    hint("Enter=передать  -=удалить  Del=назад");
}

static void draw_code_card(void)
{
    title("LG");
    txt(6, LIST_Y,             "Команда: POWER");
    txt(6, LIST_Y + ROW,       "Протокол: NEC (32 бит)");
    txt(6, LIST_Y + 2 * ROW,   "Addr: 0x0004  Cmd: 0x0008");
    txt(6, LIST_Y + 3 * ROW,   "Рамка:  0x20DF10EF");
    txt(6, LIST_Y + 4 * ROW,   "Популярность РФ: tier 1");
    hint("Enter=передать  Del=назад");
}

static void draw_settings(void)
{
    title("Настройки: пин ИК");
    row(0, "GPIO44 - встроенный *", 1);
    row(1, "GPIO3 - внешний", 0);
    row(2, "GPIO4 - внешний", 0);
    row(3, "GPIO5 - внешний", 0);
    row(4, "GPIO13 - внешний", 0);
    row(5, "GPIO14 - внешний", 0);
    row(6, "GPIO15 - внешний", 0);
    arrow("v", HINT_Y - 14);
    hint("Enter=выбор  Del=назад");
}

static void draw_help(void)
{
    title("Справка");
    txt(6, LIST_Y,             "IR-GONE v1.1 - ИК-выключатель");
    txt(6, LIST_Y + ROW,       "техники (ТВ, гирлянды, LED).");
    /* третья строка пустая */
    txt(6, LIST_Y + 3 * ROW,   "Клавиши:");
    txt(6, LIST_Y + 4 * ROW,   "  ; или w - вверх");
    txt(6, LIST_Y + 5 * ROW,   "  . или s - вниз");
    txt(6, LIST_Y + 6 * ROW,   "  Enter - OK / запуск");
    arrow("v", HINT_Y - 14);
    hint(";.=прокрутка  Del=назад");
}

static void draw_sweep_run(void)
{
    title("Автоперебор...");
    txt(6, LIST_Y,             "Сейчас:");
    txt(6, LIST_Y + ROW,       "Samsung");
    txt(6, LIST_Y + 2 * ROW,   "Samsung  FULL");
    u8g2_SetDrawColor(&g_u2, 1);
    u8g2_DrawFrame(&g_u2, 4, 65, SW - 8, 10);
    u8g2_DrawBox(&g_u2, 6, 67, 80, 6);       /* 60/170 ~ 35% */
    txt(6, 79, "60/170  отправлено: 60");
    hint("Enter/Del - стоп");
}

int main(void)
{
    render1("01_splash",     draw_splash);
    render2("02_main_menu",  draw_main);
    render2("03_sweep_groups", draw_sweep_group);
    render2("04_categories", draw_categories);
    render2("05_devices",    draw_devices);
    render1("06_code_card",  draw_code_card);
    render2("07_settings",   draw_settings);
    render2("08_help",       draw_help);
    render1("09_sweep_run",  draw_sweep_run);
    render2("10_manual",     draw_manual);
    render2("11_favorites",  draw_favorites);
    return 0;
}