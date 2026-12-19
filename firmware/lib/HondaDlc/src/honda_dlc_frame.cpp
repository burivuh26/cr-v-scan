#include "honda_dlc_frame.h"

namespace hdlc {

const uint8_t kObd2InitSeq[] = {0x68, 0x6A, 0xF5, 0xAF, 0xBF, 0xB3, 0xB2, 0xC1, 0xDB, 0xB3, 0xE9};
const size_t kObd2InitSeqLen = sizeof(kObd2InitSeq);

uint8_t checksum(const uint8_t* data, size_t len) {
  uint8_t sum = 0;
  for (size_t i = 0; i < len; ++i) sum = uint8_t(sum + data[i]);
  return uint8_t(0x100 - sum);
}

bool checksumOk(const uint8_t* frame, size_t len) {
  if (len == 0) return false;
  uint8_t sum = 0;
  for (size_t i = 0; i < len; ++i) sum = uint8_t(sum + frame[i]);
  return sum == 0;
}

size_t buildReadRequest(uint8_t addr, uint8_t len, uint8_t out[kReadRequestLen]) {
  if (len == 0 || len > kMaxReadLen) return 0;
  out[0] = kCmdRead;
  out[1] = uint8_t(kReadRequestLen);
  out[2] = addr;
  out[3] = len;
  out[4] = checksum(out, 4);
  return kReadRequestLen;
}

size_t buildClearDtcRequest(uint8_t out[kClearRequestLen]) {
  out[0] = kCmdClearDtc;
  out[1] = uint8_t(kClearRequestLen);
  out[2] = 0x01;
  out[3] = checksum(out, 3);
  return kClearRequestLen;
}

const char* statusName(Status s) {
  switch (s) {
    case Status::Ok: return "ok";
    case Status::Timeout: return "timeout";
    case Status::BadHeader: return "bad_header";
    case Status::BadChecksum: return "bad_checksum";
  }
  return "?";
}

Status parseReadResponse(const uint8_t* rx, size_t rxLen, uint8_t len) {
  const size_t expected = readResponseLen(len);
  if (rxLen < expected) return Status::Timeout;
  if (rx[0] != kRespRead || rx[1] != expected) return Status::BadHeader;
  if (!checksumOk(rx, expected)) return Status::BadChecksum;
  return Status::Ok;
}

Status parseClearDtcResponse(const uint8_t* rx, size_t rxLen) {
  if (rxLen < kClearResponseLen) return Status::Timeout;
  if (rx[0] != kRespClearDtc || rx[1] != kClearResponseLen) return Status::BadHeader;
  if (!checksumOk(rx, kClearResponseLen)) return Status::BadChecksum;
  return Status::Ok;
}

bool EchoFilter::feed(uint8_t b) {
  if (!decided_) {
    decided_ = true;
    echoSeen_ = (txLen_ > 0 && b == tx_[0]);
    if (!echoSeen_) return true;  // эха нет: это уже ответ ЭБУ
    pos_ = 1;
    return false;
  }
  if (echoSeen_ && pos_ < txLen_) {
    if (b != tx_[pos_]) echoCorrupt_ = true;
    ++pos_;
    return false;
  }
  return true;
}

}  // namespace hdlc
