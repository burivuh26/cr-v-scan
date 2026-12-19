// cr-v-scan: консоль диагностики Honda CR-V RD1 через 3-pin DLC.
//
// Этап 1, «щуп»: прошивка ничего не решает сама, а даёт консоль по USB,
// чтобы на живой машине проверить протокол, снять дампы памяти ЭБУ и
// сверить адреса и формулы (docs/memory-map.md).
//
// Формат вывода рассчитан на разбор скриптом tools/klog.py:
//   RD <ms> <addr> <len> <status> <hex данных или сырого ответа>
//   LIVE <ms> key=value ...
//   # комментарий
#include <Arduino.h>

#include "honda_decode.h"
#include "honda_dlc_frame.h"
#include "honda_ecu.h"
#include "kline_port.h"

#ifndef KLINE_RX_PIN
#define KLINE_RX_PIN 16
#endif
#ifndef KLINE_TX_PIN
#define KLINE_TX_PIN 17
#endif

using namespace hdlc;

static KLinePort port;
static HondaEcu ecu(port);
static RpmFormula rpmFormula = RpmFormula::Quarter;

static char line[96];
static size_t lineLen = 0;

// ---------------------------------------------------------------- вывод

static void printHex(const uint8_t* d, size_t n) {
  for (size_t i = 0; i < n; ++i) Serial.printf(i ? " %02X" : "%02X", d[i]);
}

// Чтение с выводом строки RD. При ошибке печатается сырой ответ, если он был.
static Status readAndPrint(uint8_t addr, uint8_t len, uint8_t* out) {
  uint8_t raw[readResponseLen(kMaxReadLen)];
  size_t rawLen = 0;
  TransactResult tr;
  const Status s = ecu.read(addr, len, out, &tr, raw, &rawLen);
  Serial.printf("RD %lu %02X %u %s ", (unsigned long)millis(), addr, len, statusName(s));
  if (s == Status::Ok) {
    printHex(out, len);
  } else {
    Serial.print("raw=");
    printHex(raw, rawLen);
    if (!tr.echoSeen && rawLen == 0) Serial.print(" (нет даже эха)");
    if (tr.echoCorrupt) Serial.print(" (эхо искажено)");
  }
  Serial.println();
  return s;
}

// Пользователь нажал что-нибудь: прервать циклическую команду.
static bool interrupted() {
  if (!Serial.available()) return false;
  while (Serial.available()) Serial.read();
  return true;
}

// ---------------------------------------------------------------- разбор

static bool parseHexByte(const char* s, uint8_t& out) {
  if (!s) return false;
  char* end = nullptr;
  const long v = strtol(s, &end, 16);
  if (end == s || *end != '\0' || v < 0 || v > 0xFF) return false;
  out = uint8_t(v);
  return true;
}

static bool parseUint(const char* s, uint32_t& out) {
  if (!s) return false;
  char* end = nullptr;
  const unsigned long v = strtoul(s, &end, 10);
  if (end == s || *end != '\0') return false;
  out = v;
  return true;
}

// ---------------------------------------------------------------- команды

static void cmdHelp() {
  Serial.println(F(
      "# Команды (числа адресов/длин в hex, интервалы в мс):\r\n"
      "#   help                 эта справка\r\n"
      "#   loop                 петлевой тест адаптера (без машины / без зажигания)\r\n"
      "#   ping                 прочитать блок 00; если молчит, init и ещё раз\r\n"
      "#   init                 стартовая последовательность для ЭБУ 96-01 (из kerpz)\r\n"
      "#   level                уровень линии в покое (ожидаем ~100% единицы)\r\n"
      "#   listen [ms]          слушать линию, ничего не отправляя (по умолч. 2000)\r\n"
      "#   drive [s]            слать 00 в линию s секунд (по умолч. 10): мерить K-line мультиметром\r\n"
      "#   read AA [LL]         прочитать LL байт (1..10 hex, по умолч. 10) с адреса AA\r\n"
      "#   dump [AA] [BB]       дамп памяти блоками по 16 байт от AA до BB (по умолч. 00..FF)\r\n"
      "#   watch AA [LL] [ms]   читать в цикле, любая клавиша останавливает\r\n"
      "#   live [ms]            расшифрованные параметры в цикле (ГИПОТЕЗА, сверять!)\r\n"
      "#   dtc                  прочитать таблицу ошибок 40..4F\r\n"
      "#   clear yes            СБРОСИТЬ ошибки и адаптации ЭБУ\r\n"
      "#   rpm period|quarter   формула оборотов (сверить с тахометром)\r\n"
      "#   timeout ms           ожидание ответа ЭБУ (по умолч. 200)\r\n"
      "#   stats                счётчики обмена"));
}

static void cmdLoop() {
  static const uint8_t pattern[] = {0x55, 0xAA, 0x00, 0xFF, 0x20, 0x05, 0x0F, 0xF0};
  uint8_t rx[sizeof(pattern)] = {};
  const size_t ok = port.loopback(pattern, sizeof(pattern), rx, 100);
  Serial.print("# tx: ");
  printHex(pattern, sizeof(pattern));
  Serial.print("\r\n# rx: ");
  printHex(rx, sizeof(pattern));
  Serial.printf("\r\n# совпало %u из %u: ", (unsigned)ok, (unsigned)sizeof(pattern));
  if (ok == sizeof(pattern))
    Serial.println("адаптер и UART в порядке");
  else if (ok == 0)
    Serial.println("эха нет: проверь GPIO16/17, направление диода, питание модуля 3V3/5V");
  else
    Serial.println("эхо искажено: плохой контакт, нет общего GND, неверное питание модуля");
}

static void cmdInit() {
  uint8_t rx[64];
  const TransactResult tr = port.transact(kObd2InitSeq, kObd2InitSeqLen, rx, sizeof(rx),
                                          kObd2InitPauseMs);
  Serial.print("# init: отправлено ");
  printHex(kObd2InitSeq, kObd2InitSeqLen);
  Serial.printf("\r\n# эхо: %s, ответ (%u байт): ",
                tr.echoSeen ? (tr.echoCorrupt ? "искажено" : "есть") : "нет",
                (unsigned)tr.rxLen);
  printHex(rx, tr.rxLen < sizeof(rx) ? tr.rxLen : sizeof(rx));
  Serial.println();
}

static void cmdPing() {
  uint8_t d[16];
  Status s = readAndPrint(0x00, 16, d);
  if (s == Status::Timeout) {
    Serial.println("# нет ответа, пробую стартовую последовательность (init)");
    cmdInit();
    s = readAndPrint(0x00, 16, d);
  }
  if (s == Status::Ok)
    Serial.println("# ЭБУ отвечает");
  else
    Serial.println("# нет ответа. Проверь: зажигание вкл., K-line и GND на своих контактах, level, listen");
}

static void cmdLevel() {
  const uint8_t pct = port.idleHighPercent(200);
  Serial.printf("# линия в единице %u%% времени: ", pct);
  if (pct >= 98)
    Serial.println("покой, как и должно быть");
  else if (pct <= 2)
    Serial.println("линия прижата к нулю: K-line закорочена на землю, или это не тот контакт");
  else
    Serial.println("на линии идёт обмен или помехи, посмотри listen");
}

static void cmdDrive(char* a1) {
  uint32_t sec = 10;
  if ((a1 && !parseUint(a1, sec)) || sec == 0 || sec > 60) {
    Serial.println("# использование: drive [s], 1..60");
    return;
  }
  Serial.printf("# %lu с шлю 00 в линию. Мерь напряжение K-line относительно массы машины:\r\n",
                (unsigned long)sec);
  Serial.println("#   в покое ~5 В; во время drive должно упасть примерно до 0.5-1 В");
  const uint32_t n = port.hold(0x00, sec * 1000);
  Serial.printf("# отправлено %lu байт, линия отпущена\r\n", (unsigned long)n);
}

static void cmdListen(char* a1) {
  uint32_t ms = 2000;
  if (a1 && !parseUint(a1, ms)) {
    Serial.println("# использование: listen [ms]");
    return;
  }
  uint8_t rx[128];
  const size_t n = port.listen(rx, sizeof(rx), ms);
  Serial.printf("# за %lu мс принято %u байт", (unsigned long)ms, (unsigned)n);
  if (n) {
    Serial.print(": ");
    printHex(rx, n < sizeof(rx) ? n : sizeof(rx));
  }
  Serial.println();
}

static void cmdRead(char* a1, char* a2) {
  uint8_t addr, len = 16;
  if (!parseHexByte(a1, addr) || (a2 && !parseHexByte(a2, len)) || len == 0 ||
      len > kMaxReadLen) {
    Serial.println("# использование: read AA [LL], LL = 1..10 (hex)");
    return;
  }
  uint8_t d[kMaxReadLen];
  readAndPrint(addr, len, d);
}

static void cmdDump(char* a1, char* a2) {
  uint8_t from = 0x00, to = 0xFF;
  if ((a1 && !parseHexByte(a1, from)) || (a2 && !parseHexByte(a2, to)) || from > to) {
    Serial.println("# использование: dump [AA] [BB]");
    return;
  }
  Serial.printf("# дамп %02X..%02X\r\n", from, to);
  uint8_t d[16];
  for (unsigned a = from & 0xF0; a <= to; a += 16) {
    readAndPrint(uint8_t(a), 16, d);
    if (interrupted()) {
      Serial.println("# прервано");
      return;
    }
  }
  Serial.println("# дамп завершён");
}

static void cmdWatch(char* a1, char* a2, char* a3) {
  uint8_t addr, len = 16;
  uint32_t period = 100;
  if (!parseHexByte(a1, addr) || (a2 && !parseHexByte(a2, len)) || len == 0 ||
      len > kMaxReadLen || (a3 && !parseUint(a3, period))) {
    Serial.println("# использование: watch AA [LL] [ms]");
    return;
  }
  Serial.println("# любая клавиша останавливает");
  uint8_t d[kMaxReadLen];
  while (!interrupted()) {
    const uint32_t t0 = millis();
    readAndPrint(addr, len, d);
    while (millis() - t0 < period) delay(1);
  }
  Serial.println("# остановлено");
}

static void cmdLive(char* a1) {
  uint32_t period = 250;
  if (a1 && !parseUint(a1, period)) {
    Serial.println("# использование: live [ms]");
    return;
  }
  Serial.println("# значения по формулам Civic/Integra, для CR-V не проверены");
  Serial.println("# любая клавиша останавливает");
  uint8_t b0[16], b1[16], b2[16];
  while (!interrupted()) {
    const uint32_t t0 = millis();
    const bool ok0 = ecu.read(0x00, 16, b0) == Status::Ok;
    const bool ok1 = ecu.read(0x10, 16, b1) == Status::Ok;
    const bool ok2 = ecu.read(0x20, 16, b2) == Status::Ok;
    Serial.printf("LIVE %lu", (unsigned long)t0);
    if (ok0)
      Serial.printf(" rpm=%u vss=%u sw=%02X mil=%02X", decodeRpm(b0[0], b0[1], rpmFormula),
                    b0[addr::kVss], b0[addr::kSwitches], b0[addr::kMilFlags]);
    if (ok1)
      Serial.printf(" ect=%.0f iat=%.0f map=%.0f baro=%.0f tps=%.0f o2=%.2f batt=%.1f",
                    decodeTempC(b1[addr::kEct - 0x10]), decodeTempC(b1[addr::kIat - 0x10]),
                    decodeMapKpa(b1[addr::kMap - 0x10]), decodeMapKpa(b1[addr::kBaro - 0x10]),
                    decodeTpsPercent(b1[addr::kTps - 0x10]), decodeO2Volts(b1[addr::kO2 - 0x10]),
                    decodeBatteryVolts(b1[addr::kBattery - 0x10]));
    if (ok2)
      Serial.printf(" stft=%.0f ltft=%.0f ign=%.1f iacv=%.0f",
                    decodeFuelTrimPercent(b2[addr::kStft - 0x20]),
                    decodeFuelTrimPercent(b2[addr::kLtft - 0x20]),
                    decodeIgnitionDeg(b2[addr::kIgnition - 0x20]),
                    decodeIacvPercent(b2[addr::kIacv - 0x20]));
    if (!ok0 && !ok1 && !ok2) Serial.print(" нет_связи");
    Serial.println();
    while (millis() - t0 < period) delay(1);
  }
  Serial.println("# остановлено");
}

static void cmdDtc() {
  uint8_t table[16];
  if (readAndPrint(addr::kDtcFirst, 16, table) != Status::Ok) return;
  uint8_t idx[32];
  const size_t n = decodeDtcIndices(table, sizeof(table), idx, sizeof(idx));
  if (n == 0) {
    Serial.println("# ошибок нет");
    return;
  }
  Serial.print("# установлены индексы (кандидаты в коды мигания CEL):");
  for (size_t i = 0; i < n; ++i) Serial.printf(" %u", idx[i]);
  Serial.println("\r\n# сверь с кодами по миганию CEL при замкнутом SCS, см. docs/memory-map.md");
}

static void cmdClear(char* a1) {
  if (!a1 || strcmp(a1, "yes") != 0) {
    Serial.println("# сброс сотрёт коды ошибок и адаптации ЭБУ (холостой ход, топливо).");
    Serial.println("# сначала сохрани вывод dtc. Для подтверждения: clear yes");
    return;
  }
  const Status s = ecu.clearDtc();
  Serial.printf("# сброс ошибок: %s\r\n", statusName(s));
}

static void cmdRpm(char* a1) {
  if (a1 && strcmp(a1, "period") == 0)
    rpmFormula = RpmFormula::Period;
  else if (a1 && strcmp(a1, "quarter") == 0)
    rpmFormula = RpmFormula::Quarter;
  else if (a1) {
    Serial.println("# использование: rpm period|quarter");
    return;
  }
  Serial.printf("# формула оборотов: %s\r\n",
                rpmFormula == RpmFormula::Period ? "period (1875000/(raw+1))" : "quarter (raw/4)");
}

static void cmdTimeout(char* a1) {
  uint32_t ms;
  if (a1 && parseUint(a1, ms) && ms >= 20 && ms <= 2000) ecu.timeoutMs = ms;
  Serial.printf("# таймаут ответа: %lu мс\r\n", (unsigned long)ecu.timeoutMs);
}

static void cmdStats() {
  const EcuStats& s = ecu.stats();
  Serial.printf("# ok=%lu timeout=%lu bad_header=%lu bad_checksum=%lu\r\n", (unsigned long)s.ok,
                (unsigned long)s.timeout, (unsigned long)s.badHeader,
                (unsigned long)s.badChecksum);
}

static void dispatch(char* l) {
  char* cmd = strtok(l, " \t");
  if (!cmd) return;
  char* a1 = strtok(nullptr, " \t");
  char* a2 = strtok(nullptr, " \t");
  char* a3 = strtok(nullptr, " \t");

  if (!strcmp(cmd, "help") || !strcmp(cmd, "?")) cmdHelp();
  else if (!strcmp(cmd, "loop")) cmdLoop();
  else if (!strcmp(cmd, "ping")) cmdPing();
  else if (!strcmp(cmd, "init")) cmdInit();
  else if (!strcmp(cmd, "level")) cmdLevel();
  else if (!strcmp(cmd, "listen")) cmdListen(a1);
  else if (!strcmp(cmd, "drive")) cmdDrive(a1);
  else if (!strcmp(cmd, "read")) cmdRead(a1, a2);
  else if (!strcmp(cmd, "dump")) cmdDump(a1, a2);
  else if (!strcmp(cmd, "watch")) cmdWatch(a1, a2, a3);
  else if (!strcmp(cmd, "live")) cmdLive(a1);
  else if (!strcmp(cmd, "dtc")) cmdDtc();
  else if (!strcmp(cmd, "clear")) cmdClear(a1);
  else if (!strcmp(cmd, "rpm")) cmdRpm(a1);
  else if (!strcmp(cmd, "timeout")) cmdTimeout(a1);
  else if (!strcmp(cmd, "stats")) cmdStats();
  else Serial.printf("# неизвестная команда '%s', см. help\r\n", cmd);
}

// ---------------------------------------------------------------- main

void setup() {
  Serial.begin(115200);
  delay(300);
  port.begin(Serial2, KLINE_RX_PIN, KLINE_TX_PIN);
  Serial.printf("# cr-v-scan, K-line RX=GPIO%d TX=GPIO%d, 9600 8N1\r\n", KLINE_RX_PIN,
                KLINE_TX_PIN);
  cmdHelp();
  Serial.print("> ");
}

void loop() {
  while (Serial.available()) {
    const char c = char(Serial.read());
    if (c == '\r' || c == '\n') {
      if (lineLen == 0) continue;
      line[lineLen] = '\0';
      Serial.println();
      dispatch(line);
      lineLen = 0;
      Serial.print("> ");
    } else if (lineLen + 1 < sizeof(line)) {
      line[lineLen++] = c;
      Serial.print(c);  // локальное эхо для терминала
    }
  }
}
