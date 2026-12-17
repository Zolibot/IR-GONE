#!/usr/bin/env python3
# Генератор ir_codes.h из данных проекта tv-off.
# Источники: /tmp/.private/greger/opencode/tv_codes.json и garland_codes.json
# (экстракция из Meta-TV-IR + Flipper-IRDB, little-endian-корректная).
# Запуск: python3 tools/gen_ir_codes.py  (из корня ir-gone)
# Результат: единый ir_codes.h (static-таблица + constexpr-размер;
# используется только ir-gone.ino, поэтому extern не нужен).
import json, os

BASE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TV_JSON = '/tmp/.private/greger/opencode/tv_codes.json'
GAR_JSON = '/tmp/.private/greger/opencode/garland_codes.json'

tv = json.load(open(TV_JSON))
gar = json.load(open(GAR_JSON))

PMAP = {'NEC': 'PR_NEC', 'NECext': 'PR_NECEXT', 'SAMSUNG': 'PR_SAMSUNG', 'SONY': 'PR_SONY',
        'RC5': 'PR_RC5', 'RC6': 'PR_RC6', 'KASEIKYO': 'PR_KASEIKYO', 'RCA': 'PR_RCA',
        'JVC': 'PR_JVC', 'PIONEER': 'PR_PIONEER', 'SHARP': 'PR_SHARP'}

def clean_name(s, limit=28):
    s = s.replace('_', ' ').strip()
    return s if len(s) <= limit else s[:limit - 1] + '~'

def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"')

entries = []
for c in sorted(tv, key=lambda x: (x['tier'], x['brand'].lower())):
    proto = c['proto']
    if proto == 'NEC' and c['addr'] > 0xFF:
        proto = 'NECext'
    full = c['full'] if c['full'] is not None else 0
    entries.append((clean_name(c['brand']), 'POWER', 'CAT_TV', c['tier'],
                    PMAP[proto], c['bits'], c['addr'], c['cmd'], full))

for g in sorted(gar, key=lambda x: x['brand'].lower()):
    btn = g['buttons'][0]
    if len(g['buttons']) > 1:
        btn = g['buttons'][0] + '+' + g['buttons'][1]
    full = g['full'] if g['full'] is not None else 0
    bits = 32 if g['proto'] in ('NEC', 'NECext') else (13 if g['proto'] == 'RC5' else g.get('bits', 16))
    entries.append((clean_name(g['brand']), btn, 'CAT_LED', 0,
                    PMAP[g['proto']], bits, g['addr'], g['cmd'], full))

hdr = '''// АВТО-ГЕНЕРАЦИЯ из проекта tv-off (Meta-TV-IR + Flipper-IRDB).
// Не редактировать вручную: tools/gen_ir_codes.py.
#pragma once
#include <stdint.h>

enum IrProto : uint8_t {
  PR_NEC = 0, PR_NECEXT, PR_SAMSUNG, PR_SONY, PR_RC5, PR_RC6,
  PR_KASEIKYO, PR_RCA, PR_JVC, PR_PIONEER, PR_SHARP, PR_COUNT
};

enum IrCat : uint8_t { CAT_TV = 0, CAT_LED, CAT_COUNT };

struct IrCode {
  const char* name;   // бренд / устройство
  const char* btn;    // метка команды выключения
  uint8_t  cat;       // IrCat
  uint8_t  tier;      // популярность ТВ в РФ: 1..3 (0 — не ТВ)
  uint8_t  proto;     // IrProto
  uint16_t bits;      // длина кадра
  uint32_t addr;      // логический адрес (Kaseikyo — 24 бита)
  uint16_t cmd;       // логическая команда
  uint32_t full;      // каноническая рамка MSB-first (NEC/NECext/Samsung), иначе 0
};

static const IrCode kIrCodes[] = {
'''

for (name, btn, cat, tier, proto, bits, addr, cmd, full) in entries:
    hdr += f'  {{"{esc(name)}", "{esc(btn)}", {cat}, {tier}, {proto}, {bits}, 0x{addr:06X}U, 0x{cmd:04X}, 0x{full:08X}UL}},\n'

hdr += '''};

static constexpr uint16_t kIrCodesCount = sizeof(kIrCodes) / sizeof(kIrCodes[0]);

static inline const char* irProtoName(uint8_t proto) {
  static const char* names[PR_COUNT] = {
    "NEC", "NECext", "Samsung", "Sony", "RC5", "RC6",
    "Kaseikyo", "RCA", "JVC", "Pioneer", "Sharp"};
  return (proto < PR_COUNT) ? names[proto] : "?";
}
'''

open(os.path.join(BASE, 'ir_codes.h'), 'w', encoding='utf-8').write(hdr)
# старый отдельный .cpp больше не нужен
cpp = os.path.join(BASE, 'ir_codes.cpp')
if os.path.exists(cpp):
    os.remove(cpp)
print(f'OK: ir_codes.h — {len(entries)} кодов '
      f'(ТВ: {sum(1 for e in entries if e[2]=="CAT_TV")}, LED: {sum(1 for e in entries if e[2]=="CAT_LED")})')
