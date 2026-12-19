#ifdef ARDUINO

#include "kline_port.h"

#include <driver/gpio.h>

namespace hdlc {

void KLinePort::begin(HardwareSerial& serial, int rxPin, int txPin) {
  serial_ = &serial;
  rxPin_ = rxPin;
  serial_->begin(kBaud, SERIAL_8N1, rxPin, txPin);
  // Не трогать pinMode() на TX после begin(): в arduino-esp32 3.x это
  // отключает пин от UART.
}

void KLinePort::drain() {
  while (serial_->available()) serial_->read();
}

TransactResult KLinePort::transact(const uint8_t* tx, size_t txLen, uint8_t* rx,
                                   size_t expectedRx, uint32_t timeoutMs) {
  TransactResult res;
  drain();
  serial_->write(tx, txLen);
  serial_->flush();  // дождаться физического окончания передачи
  const uint32_t sentUs = micros();

  EchoFilter echo(tx, txLen);
  const uint32_t startMs = millis();
  // Эхо приходит «мгновенно», поэтому общий таймаут = время на ответ ЭБУ
  // плюс время на приём эха (≈1.04 мс на байт при 9600).
  const uint32_t limitMs = timeoutMs + uint32_t(txLen * 2);

  while (res.rxLen < expectedRx && millis() - startMs < limitMs) {
    if (!serial_->available()) {
      delayMicroseconds(200);
      continue;
    }
    const uint8_t b = uint8_t(serial_->read());
    if (echo.feed(b)) {
      if (res.rxLen == 0) res.firstByteUs = micros() - sentUs;
      rx[res.rxLen++] = b;
    }
  }
  res.echoSeen = echo.echoSeen();
  res.echoCorrupt = echo.echoCorrupt();
  return res;
}

size_t KLinePort::loopback(const uint8_t* tx, size_t len, uint8_t* rx, uint32_t timeoutMs) {
  drain();
  serial_->write(tx, len);
  serial_->flush();
  size_t n = 0;
  const uint32_t startMs = millis();
  while (n < len && millis() - startMs < timeoutMs) {
    if (serial_->available()) rx[n++] = uint8_t(serial_->read());
  }
  size_t ok = 0;
  for (size_t i = 0; i < n; ++i)
    if (rx[i] == tx[i]) ++ok;
  return ok;
}

size_t KLinePort::listen(uint8_t* rx, size_t maxLen, uint32_t ms) {
  size_t n = 0;
  const uint32_t startMs = millis();
  while (millis() - startMs < ms) {
    while (serial_->available()) {
      const int b = serial_->read();
      if (n < maxLen) rx[n] = uint8_t(b);
      ++n;
    }
    delay(1);
  }
  return n;
}

uint8_t KLinePort::idleHighPercent(uint32_t ms) {
  uint32_t high = 0, total = 0;
  const uint32_t startMs = millis();
  while (millis() - startMs < ms) {
    if (gpio_get_level(gpio_num_t(rxPin_))) ++high;
    ++total;
    delayMicroseconds(50);
  }
  return total ? uint8_t(high * 100 / total) : 0;
}

uint32_t KLinePort::hold(uint8_t b, uint32_t ms) {
  uint32_t n = 0;
  const uint32_t startMs = millis();
  while (millis() - startMs < ms) {
    serial_->write(b);
    ++n;
    while (serial_->available()) serial_->read();  // эхо не копим
  }
  serial_->flush();
  drain();
  return n;
}

}  // namespace hdlc

#endif  // ARDUINO
