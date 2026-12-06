// Обмен с ЭБУ Honda через 3-pin DLC: чтение памяти и сброс ошибок.
#pragma once

#ifdef ARDUINO

#include "honda_dlc_frame.h"
#include "kline_port.h"

namespace hdlc {

struct EcuStats {
  uint32_t ok = 0;
  uint32_t timeout = 0;
  uint32_t badHeader = 0;
  uint32_t badChecksum = 0;
};

class HondaEcu {
 public:
  explicit HondaEcu(KLinePort& port) : port_(port) {}

  // Читает len (1..16) байт памяти ЭБУ начиная с addr в out.
  // raw/rawLen (необязательно): сырой ответ для логов.
  Status read(uint8_t addr, uint8_t len, uint8_t* out, TransactResult* info = nullptr,
              uint8_t* raw = nullptr, size_t* rawLen = nullptr);

  // Сбрасывает коды ошибок и адаптации ЭБУ. Это единственная команда,
  // которая что-то меняет в ЭБУ.
  Status clearDtc();

  const EcuStats& stats() const { return stats_; }
  void resetStats() { stats_ = EcuStats(); }

  uint32_t timeoutMs = 200;  // ожидание ответа после запроса
  uint32_t gapMs = 5;        // пауза между запросами

 private:
  KLinePort& port_;
  EcuStats stats_;
  uint32_t lastMs_ = 0;
  void count(Status s);
  void waitGap();
};

}  // namespace hdlc

#endif  // ARDUINO
