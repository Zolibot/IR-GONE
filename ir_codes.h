// АВТО-ГЕНЕРАЦИЯ из /home/greger/Arduino/tv-off (Meta-TV-IR + Flipper-IRDB).
// Не редактировать вручную: см. tools/gen_ir_codes.py (копия в репозитории).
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
  uint16_t addr;      // логический адрес
  uint16_t cmd;       // логическая команда
  uint32_t full;      // каноническая рамка MSB-first (NEC/NECext/Samsung), иначе 0
};

extern const IrCode kIrCodes[];
extern const uint16_t kIrCodesCount;

const char* irProtoName(uint8_t proto);
