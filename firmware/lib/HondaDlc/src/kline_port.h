// Физический уровень K-line на ESP32: UART 9600 8N1 через трансивер (L9637D).
#pragma once

#ifdef ARDUINO

#include <Arduino.h>

#include "honda_dlc_frame.h"

namespace hdlc {

struct TransactResult {
  size_t rxLen = 0;          // принято байт ответа (без эха)
  bool echoSeen = false;     // трансивер вернул эхо запроса
  bool echoCorrupt = false;  // эхо искажено
  uint32_t firstByteUs = 0;  // задержка от конца передачи до первого байта ответа
};

class KLinePort {
 public:
  static constexpr uint32_t kBaud = 9600;

  void begin(HardwareSerial& serial, int rxPin, int txPin);

  // Отправляет tx, ждёт до expectedRx байт ответа (эхо отбрасывается).
  // timeoutMs отсчитывается от конца передачи.
  TransactResult transact(const uint8_t* tx, size_t txLen, uint8_t* rx, size_t expectedRx,
                          uint32_t timeoutMs);

  // Петлевой тест трансивера: отправляет байты и сравнивает эхо.
  // Делать при отключённом от машины адаптере или с выключенным зажиганием.
  // Возвращает количество совпавших байт.
  size_t loopback(const uint8_t* tx, size_t len, uint8_t* rx, uint32_t timeoutMs);

  // Пассивно слушает линию ms миллисекунд. Возвращает число принятых байт.
  size_t listen(uint8_t* rx, size_t maxLen, uint32_t ms);

  // Доля времени (0..100 %), когда RX был в единице, за ms миллисекунд.
  // Покой K-line = единица, так что ожидаем ≈100 %.
  uint8_t idleHighPercent(uint32_t ms);

  // Непрерывно передаёт байт b в течение ms миллисекунд (проверка мультиметром,
  // что передатчик реально тянет K-line). Возвращает число отправленных байт.
  uint32_t hold(uint8_t b, uint32_t ms);

 private:
  HardwareSerial* serial_ = nullptr;
  int rxPin_ = -1;
  void drain();
};

}  // namespace hdlc

#endif  // ARDUINO
