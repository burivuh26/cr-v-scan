// Кадры протокола Honda 3-pin DLC (ЭБУ Honda до ~2001 г.).
//
// Чистый C++ без Arduino: собирается и тестируется на ПК (pio test -e native).
//
//   Чтение памяти:  20 05 AA LL CS   -> 00 (LL+3) D0..D(LL-1) CS
//   Сброс ошибок:   21 04 01 CS      -> 01 03 CS
//   CS подбирается так, чтобы сумма всех байт кадра по модулю 256 была 0.
//
// Подробности и источники: docs/protocol.md.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace hdlc {

constexpr uint8_t kCmdRead = 0x20;
constexpr uint8_t kCmdClearDtc = 0x21;
constexpr uint8_t kRespRead = 0x00;
constexpr uint8_t kRespClearDtc = 0x01;

constexpr size_t kReadRequestLen = 5;
constexpr size_t kClearRequestLen = 4;
constexpr size_t kClearResponseLen = 3;

// Стартовая последовательность для ЭБУ «OBD2»-поколения (≈1996–2001).
// Источник: kerpz/ArduinoHondaOBD (dlcInit), после неё пауза 200–300 мс.
// ЭБУ Civic отвечают и без неё, для CR-V RD1 проверяем.
extern const uint8_t kObd2InitSeq[];
extern const size_t kObd2InitSeqLen;
constexpr uint32_t kObd2InitPauseMs = 300;

// Максимальная длина одного чтения. Справочные проекты читают по 16 байт;
// больше на реальной ЭБУ не проверялось.
constexpr uint8_t kMaxReadLen = 16;

// Байт, который нужно дописать к кадру, чтобы сумма всех байт стала 0.
uint8_t checksum(const uint8_t* data, size_t len);

// Сумма всех байт кадра (включая CS) равна 0?
bool checksumOk(const uint8_t* frame, size_t len);

// Длина ответа на чтение len байт: заголовок + длина + данные + CS.
constexpr size_t readResponseLen(uint8_t len) { return size_t(len) + 3; }

// Собирает запрос чтения. Возвращает длину кадра (5) или 0, если len вне 1..kMaxReadLen.
size_t buildReadRequest(uint8_t addr, uint8_t len, uint8_t out[kReadRequestLen]);

// Собирает запрос сброса ошибок (21 04 01 DA). Возвращает 4.
size_t buildClearDtcRequest(uint8_t out[kClearRequestLen]);

enum class Status : uint8_t {
  Ok,
  Timeout,      // пришло меньше байт, чем ожидалось
  BadHeader,    // неверный первый байт или поле длины
  BadChecksum,
};

const char* statusName(Status s);

// Проверяет ответ на чтение len байт. При Ok данные лежат в rx[2 .. 2+len).
Status parseReadResponse(const uint8_t* rx, size_t rxLen, uint8_t len);

// Проверяет ответ на сброс ошибок.
Status parseClearDtcResponse(const uint8_t* rx, size_t rxLen);

// K-line однопроводная: трансивер (L9637D и т.п.) возвращает на RX каждый
// отправленный байт. EchoFilter отбрасывает это эхо, если оно есть.
//
// Определение по первому принятому байту однозначно: запросы начинаются
// с 0x20/0x21, ответы ЭБУ с 0x00/0x01.
class EchoFilter {
 public:
  EchoFilter(const uint8_t* tx, size_t txLen) : tx_(tx), txLen_(txLen) {}

  // Подаёт очередной принятый байт. Возвращает true, если байт относится
  // к ответу ЭБУ (не эхо) и его нужно сохранить.
  bool feed(uint8_t b);

  bool echoSeen() const { return echoSeen_; }
  // Эхо пришло, но с искажениями (шум, неверное питание трансивера).
  bool echoCorrupt() const { return echoCorrupt_; }

 private:
  const uint8_t* tx_;
  size_t txLen_;
  size_t pos_ = 0;
  bool decided_ = false;
  bool echoSeen_ = false;
  bool echoCorrupt_ = false;
};

}  // namespace hdlc
