#pragma once
#include <Arduino.h>
#include "ir_codes.h"

// Отправка ИК-кодов выключения (IRremoteESP8266).
// Вызовы повторяют движок Meta-TV-IR (ir_engine.cpp): encode*+send*,
// packKaseikyo/packRCA — порт из того же движка.
namespace ir_tx {

void begin(uint16_t pin);
void setPin(uint16_t pin);   // сменить пин ИК-передатчика (переинициализация)
uint16_t pin();              // текущий активный пин
bool send(const IrCode& code);   // true — кадр отправлен

}  // namespace ir_tx