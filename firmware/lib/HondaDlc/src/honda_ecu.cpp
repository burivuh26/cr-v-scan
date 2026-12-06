#ifdef ARDUINO

#include "honda_ecu.h"

#include <string.h>

namespace hdlc {

void HondaEcu::count(Status s) {
  switch (s) {
    case Status::Ok: ++stats_.ok; break;
    case Status::Timeout: ++stats_.timeout; break;
    case Status::BadHeader: ++stats_.badHeader; break;
    case Status::BadChecksum: ++stats_.badChecksum; break;
  }
}

void HondaEcu::waitGap() {
  const uint32_t since = millis() - lastMs_;
  if (since < gapMs) delay(gapMs - since);
}

Status HondaEcu::read(uint8_t addr, uint8_t len, uint8_t* out, TransactResult* info,
                      uint8_t* raw, size_t* rawLen) {
  uint8_t req[kReadRequestLen];
  if (buildReadRequest(addr, len, req) == 0) return Status::BadHeader;

  uint8_t rx[readResponseLen(kMaxReadLen)];
  const size_t expected = readResponseLen(len);

  waitGap();
  const TransactResult tr = port_.transact(req, sizeof(req), rx, expected, timeoutMs);
  lastMs_ = millis();

  const Status s = parseReadResponse(rx, tr.rxLen, len);
  count(s);
  if (info) *info = tr;
  if (raw && rawLen) {
    memcpy(raw, rx, tr.rxLen);
    *rawLen = tr.rxLen;
  }
  if (s == Status::Ok) memcpy(out, rx + 2, len);
  return s;
}

Status HondaEcu::clearDtc() {
  uint8_t req[kClearRequestLen];
  buildClearDtcRequest(req);
  uint8_t rx[kClearResponseLen];
  waitGap();
  const TransactResult tr = port_.transact(req, sizeof(req), rx, sizeof(rx), timeoutMs);
  lastMs_ = millis();
  const Status s = parseClearDtcResponse(rx, tr.rxLen);
  count(s);
  return s;
}

}  // namespace hdlc

#endif  // ARDUINO
