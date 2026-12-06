// Расшифровка памяти ЭБУ Honda (чистый C++, тестируется на ПК).
//
// ВНИМАНИЕ: адреса и формулы взяты из открытых проектов для Civic/Integra
// (см. docs/protocol.md). На европейском CR-V RD1 1999 (B20B) они НЕ проверены.
// Каждое значение нужно сверить с приборной панелью или мультиметром,
// после чего поправить статус в docs/memory-map.md.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hdlc {

// Адреса в блоках по 16 байт. Гипотеза, требует проверки.
namespace addr {
constexpr uint8_t kRpm = 0x00;       // 2 байта, big-endian
constexpr uint8_t kVss = 0x02;       // км/ч
constexpr uint8_t kSwitches = 0x08;  // дискретные входы (кондиционер, тормоз, P/N…)
constexpr uint8_t kMilFlags = 0x0B;  // флаги, бит лампы Check Engine
constexpr uint8_t kEct = 0x10;       // температура ОЖ, сырое значение АЦП
constexpr uint8_t kIat = 0x11;       // температура впускного воздуха, АЦП
constexpr uint8_t kMap = 0x12;       // давление во впускном коллекторе
constexpr uint8_t kBaro = 0x13;      // атмосферное давление
constexpr uint8_t kTps = 0x14;       // положение дросселя
constexpr uint8_t kO2 = 0x15;        // лямбда-зонд
constexpr uint8_t kBattery = 0x17;   // напряжение бортсети
constexpr uint8_t kStft = 0x20;      // краткосрочная коррекция топлива
constexpr uint8_t kLtft = 0x22;      // долгосрочная коррекция топлива
constexpr uint8_t kIgnition = 0x26;  // угол опережения зажигания
constexpr uint8_t kIacv = 0x28;      // клапан холостого хода
constexpr uint8_t kDtcFirst = 0x40;  // таблица ошибок: 0x40..0x4F (и, возможно, дальше)
}  // namespace addr

// Формула оборотов отличается у ЭБУ разных поколений.
//   Period: «OBD1»-ЭБУ (≈1992–95): в памяти период, RPM = 1875000 / (raw + 1).
//   Quarter: «OBD2»-ЭБУ (≈1996–2001): RPM = raw / 4.
// Какая у CR-V RD1 1999, нужно проверить по тахометру (команда `rpm`).
enum class RpmFormula : uint8_t { Period, Quarter };

uint16_t decodeRpm(uint8_t hi, uint8_t lo, RpmFormula f);

// Температура ОЖ/воздуха по сырому значению АЦП термистора, °C.
// Полиномиальная аппроксимация из kerpz/ArduinoHondaOBD; на краях
// диапазона (сильный мороз, перегрев) точность не гарантируется.
float decodeTempC(uint8_t raw);

// Давление в коллекторе или атмосферное, кПа (абс.).
float decodeMapKpa(uint8_t raw);

// Положение дросселя, %. Значение может быть чуть меньше 0 или больше 100:
// калибровка «закрыт/открыт» у каждого датчика своя.
float decodeTpsPercent(uint8_t raw);

// Напряжение лямбда-зонда, В.
float decodeO2Volts(uint8_t raw);

// Напряжение бортсети, В.
float decodeBatteryVolts(uint8_t raw);

// Опережение зажигания, градусы до ВМТ.
float decodeIgnitionDeg(uint8_t raw);

// Коррекция топлива, %. 128 = 0 %.
float decodeFuelTrimPercent(uint8_t raw);

// Открытие клапана холостого хода, %.
float decodeIacvPercent(uint8_t raw);

// Таблица ошибок: каждый байт содержит два кода по 4 бита.
// Старший полубайт байта i соответствует индексу 2*i, младший 2*i+1.
// Возвращает количество найденных индексов (не больше maxOut).
//
// Соответствие индекса коду мигания Check Engine — гипотеза, проверить
// замыканием сервисного разъёма SCS и подсчётом вспышек.
size_t decodeDtcIndices(const uint8_t* table, size_t tableLen, uint8_t* out, size_t maxOut);

}  // namespace hdlc
