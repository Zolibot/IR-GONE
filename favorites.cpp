#include "favorites.h"
#include <SD.h>
#include <SPI.h>

// Пины SD-карты Cardputer ADV (тот же паттерн, что в uarterm/SettingsManager).
static constexpr int SD_CS   = 4;
static constexpr int SD_MOSI = 7;
static constexpr int SD_MISO = 8;
static constexpr int SD_SCLK = 6;

static constexpr char kPath[] = "/irgone/favorites.txt";
static constexpr char kDir[]  = "/irgone";

static FavEntry s_favs[fav::kMax];
static int  s_count = 0;
static bool s_ready = false;

// ---------------- разбор/сборка файла ----------------

// Строка вида "0;LG;POWER;0;32;000004;0008;20DF10EF" -> FavEntry.
// Поля разделяются ';' ровно 7 раз; addr/cmd/full — hex.
static bool parseFav(char* line, FavEntry& e) {
    char* f[8];
    char* p = line;
    for (int i = 0; i < 7; i++) {
        f[i] = p;
        char* sep = strchr(p, ';');
        if (!sep) return false;
        *sep = 0;
        p = sep + 1;
    }
    f[7] = p;
    int tl = (int)strlen(f[7]);
    while (tl > 0 && (f[7][tl - 1] == '\r' || f[7][tl - 1] == '\n'))
        f[7][--tl] = 0;

    unsigned long cat   = strtoul(f[0], NULL, 10);
    unsigned long proto = strtoul(f[3], NULL, 10);
    unsigned long bits  = strtoul(f[4], NULL, 10);
    unsigned long addr  = strtoul(f[5], NULL, 16);
    unsigned long cmd   = strtoul(f[6], NULL, 16);
    unsigned long full  = strtoul(f[7], NULL, 16);

    if (cat >= CAT_COUNT || proto >= PR_COUNT || bits == 0) return false;
    if (strlen(f[1]) >= sizeof(e.name) || strlen(f[2]) >= sizeof(e.btn))
        return false;

    e.cat   = (uint8_t)cat;
    e.proto = (uint8_t)proto;
    e.bits  = (uint16_t)bits;
    e.addr  = (uint32_t)addr;
    e.cmd   = (uint16_t)cmd;
    e.full  = (uint32_t)full;
    strcpy(e.name, f[1]);
    strcpy(e.btn, f[2]);
    return true;
}

static void loadFile() {
    s_count = 0;
    if (!SD.exists(kPath)) return;
    File f = SD.open(kPath, FILE_READ);
    if (!f) return;
    while (f.available() && s_count < fav::kMax) {
        String s = f.readStringUntil('\n');
        s.trim();
        if (s.length() == 0) continue;
        char line[96];
        s.toCharArray(line, sizeof(line));
        if (parseFav(line, s_favs[s_count])) s_count++;
    }
    f.close();
}

// Полная перезапись файла (записей мало — проще, чем точечные правки).
static bool saveFile() {
    SD.remove(kPath);
    File f = SD.open(kPath, FILE_WRITE);
    if (!f) return false;
    for (int i = 0; i < s_count; i++) {
        char line[112];
        snprintf(line, sizeof(line), "%u;%s;%s;%u;%u;%06lX;%04lX;%08lX\n",
                 (unsigned)s_favs[i].cat, s_favs[i].name, s_favs[i].btn,
                 (unsigned)s_favs[i].proto, (unsigned)s_favs[i].bits,
                 (unsigned long)s_favs[i].addr,
                 (unsigned long)s_favs[i].cmd,
                 (unsigned long)s_favs[i].full);
        f.print(line);
    }
    f.close();
    return true;
}

static bool sameCode(const FavEntry& e, const IrCode& c) {
    return e.cat == c.cat && e.proto == c.proto && e.bits == c.bits &&
           e.addr == c.addr && e.cmd == c.cmd && e.full == c.full &&
           strcmp(e.name, c.name) == 0 && strcmp(e.btn, c.btn) == 0;
}

// ---------------- API ----------------

bool fav::begin() {
    s_ready = SD.begin();
    if (!s_ready) {
        SPI.begin(SD_SCLK, SD_MISO, SD_MOSI);
        s_ready = SD.begin(SD_CS, SPI, 25000000);
    }
    if (s_ready) {
        SD.mkdir(kDir);
        loadFile();
    }
    return s_ready;
}

bool fav::ready() { return s_ready; }

int fav::count() { return s_count; }

const FavEntry& fav::get(int i) { return s_favs[i]; }

int fav::add(const IrCode& c) {
    if (!s_ready) return -1;
    for (int i = 0; i < s_count; i++)
        if (sameCode(s_favs[i], c)) return 1;   // уже есть
    if (s_count >= fav::kMax) return -3;

    FavEntry& e = s_favs[s_count];
    e.cat   = c.cat;
    e.proto = c.proto;
    e.bits  = c.bits;
    e.addr  = c.addr;
    e.cmd   = c.cmd;
    e.full  = c.full;
    strncpy(e.name, c.name, sizeof(e.name) - 1);
    e.name[sizeof(e.name) - 1] = 0;
    strncpy(e.btn, c.btn, sizeof(e.btn) - 1);
    e.btn[sizeof(e.btn) - 1] = 0;

    s_count++;
    if (!saveFile()) {
        s_count--;
        return -2;
    }
    return 0;
}

bool fav::removeAt(int i) {
    if (!s_ready || i < 0 || i >= s_count) return false;
    for (int k = i; k < s_count - 1; k++) s_favs[k] = s_favs[k + 1];
    s_count--;
    return saveFile();
}

bool fav::isFavorite(const IrCode& c) {
    for (int i = 0; i < s_count; i++)
        if (sameCode(s_favs[i], c)) return true;
    return false;
}

void fav::toIrCode(const FavEntry& e, IrCode& out) {
    out.name  = e.name;   // указатели на массивы e — valid, пока e не изменён
    out.btn   = e.btn;
    out.cat   = e.cat;
    out.tier  = 0;
    out.proto = e.proto;
    out.bits  = e.bits;
    out.addr  = e.addr;
    out.cmd   = e.cmd;
    out.full  = e.full;
}
