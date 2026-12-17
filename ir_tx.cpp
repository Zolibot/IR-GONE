#include "ir_tx.h"
#include <IRremoteESP8266.h>
#include <IRsend.h>

static IRsend* s_ir = nullptr;
static uint16_t s_pin = 0;

// --- упаковка кадров (порт из Meta-TV-IR src/ir_engine.cpp) ---

// Kaseikyo 48 бит: vendor, genre, command, parity (Flipper-encoder style)
static uint64_t packKaseikyo(uint32_t address, uint16_t command) {
    const uint8_t id = (address >> 24) & 0x03;
    const uint16_t vendor = (address >> 8) & 0xFFFF;
    const uint8_t genre1 = (address >> 4) & 0x0F;
    const uint8_t genre2 = address & 0x0F;
    const uint8_t d0 = vendor & 0xFF;
    const uint8_t d1 = vendor >> 8;
    uint8_t parity = d0 ^ d1;
    parity = (parity & 0x0F) ^ (parity >> 4);
    const uint8_t d2 = (parity & 0x0F) | (genre1 << 4);
    const uint8_t d3 = (genre2 & 0x0F) | ((command & 0x0F) << 4);
    const uint8_t d4 = (id << 6) | ((command >> 4) & 0x3F);
    const uint8_t d5 = d2 ^ d3 ^ d4;
    uint64_t lsb = (uint64_t)d0 | ((uint64_t)d1 << 8) | ((uint64_t)d2 << 16) |
                   ((uint64_t)d3 << 24) | ((uint64_t)d4 << 32) | ((uint64_t)d5 << 40);
    uint64_t out = 0;
    for (uint8_t i = 0; i < 48; i++)
        if (lsb & (1ULL << i)) out |= 1ULL << (47 - i);
    return out;
}

// RCA 24 бита: addr4 + cmd8 + ~addr4 + ~cmd8
static uint32_t packRCA(uint32_t address, uint16_t command) {
    const uint8_t addr = address & 0x0F;
    const uint8_t cmd = command & 0xFF;
    const uint8_t addr_inv = (~addr) & 0x0F;
    const uint8_t cmd_inv = (~cmd) & 0xFF;
    return (uint32_t)addr | ((uint32_t)cmd << 4) |
           ((uint32_t)addr_inv << 12) | ((uint32_t)cmd_inv << 16);
}

namespace ir_tx {

void begin(uint16_t pin) {
    s_pin = pin;
    if (!s_ir) {
        s_ir = new IRsend(pin);
        s_ir->begin();
    }
}

// Смена пина ИК-передатчика на лету (внешний ИК-диод на другом GPIO).
// Переинициализируем объект IRsend: старый пин гасим, создаём новый.
void setPin(uint16_t pin) {
    if (pin == s_pin && s_ir) return;
    if (s_ir) {
        delete s_ir;      // объект маленький, других ресурсов нет
        s_ir = nullptr;
    }
    s_pin = pin;
    s_ir = new IRsend(pin);
    s_ir->begin();
}

uint16_t pin() { return s_pin; }

bool send(const IrCode& c) {
    if (!s_ir) return false;
    uint16_t bits = c.bits ? c.bits : 32;

    switch (c.proto) {
        case PR_NEC:
        case PR_NECEXT:
            // FULL — каноническая рамка MSB-first; encodeNEC — запасной путь
            if (c.full) s_ir->sendNEC(c.full, 32);
            else s_ir->sendNEC(s_ir->encodeNEC(c.addr, c.cmd & 0xFF), 32);
            return true;

        case PR_SAMSUNG:
            if (c.full) s_ir->sendSAMSUNG(c.full, 32);
            else s_ir->sendSAMSUNG(s_ir->encodeSAMSUNG(c.addr & 0xFF, c.cmd & 0xFF), 32);
            return true;

        case PR_SONY: {
            uint16_t sb = c.bits ? c.bits : 12;
            // порядок аргументов encodeSony(nbits, command, address) — как в Meta
            s_ir->sendSony(s_ir->encodeSony(sb, c.cmd & 0x7F, c.addr & 0xFF),
                           sb, kSonyMinRepeat);
            return true;
        }

        case PR_RC5:
            s_ir->sendRC5(s_ir->encodeRC5(c.addr & 0x1F, c.cmd & 0x7F), kRC5XBits);
            return true;

        case PR_RC6:
            s_ir->sendRC6(s_ir->encodeRC6(c.addr, c.cmd & 0xFF), kRC6Mode0Bits);
            return true;

        case PR_KASEIKYO:
            s_ir->sendPanasonic64(packKaseikyo(c.addr, c.cmd), 48);
            return true;

        case PR_RCA:
            // тайминги RCA — как в ir_engine.cpp Meta-TV-IR
            s_ir->sendGeneric(4000, 4000, 500, 2000, 500, 1000, 500, 40000,
                              packRCA(c.addr, c.cmd), 24, 38, false, 0, 33);
            return true;

        case PR_JVC:
            s_ir->sendJVC(s_ir->encodeJVC(c.addr & 0xFF, c.cmd & 0xFF), 16, 1);
            return true;

        case PR_PIONEER:
            s_ir->sendPioneer(s_ir->encodePioneer(c.addr & 0xFFFF, c.cmd), 64);
            return true;

        case PR_SHARP:
            s_ir->sendSharpRaw(s_ir->encodeSharp(c.addr & 0xFFFF, c.cmd & 0xFF),
                               kSharpBits);
            return true;
    }
    return false;
}

}  // namespace ir_tx
