#include <unity.h>

#include "honda_dlc_frame.h"

using namespace hdlc;

void setUp() {}
void tearDown() {}

static void test_checksum_makes_sum_zero() {
  const uint8_t d[] = {0x20, 0x05, 0x00, 0x10};
  const uint8_t cs = checksum(d, sizeof(d));
  TEST_ASSERT_EQUAL_HEX8(0xCB, cs);
  const uint8_t f[] = {0x20, 0x05, 0x00, 0x10, cs};
  TEST_ASSERT_TRUE(checksumOk(f, sizeof(f)));
}

static void test_build_read_request() {
  uint8_t out[kReadRequestLen];
  TEST_ASSERT_EQUAL(5, buildReadRequest(0x10, 0x01, out));
  const uint8_t expected[] = {0x20, 0x05, 0x10, 0x01, 0xCA};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, out, 5);
}

static void test_build_read_request_rejects_bad_len() {
  uint8_t out[kReadRequestLen];
  TEST_ASSERT_EQUAL(0, buildReadRequest(0x00, 0, out));
  TEST_ASSERT_EQUAL(0, buildReadRequest(0x00, kMaxReadLen + 1, out));
}

static void test_build_clear_request() {
  uint8_t out[kClearRequestLen];
  TEST_ASSERT_EQUAL(4, buildClearDtcRequest(out));
  const uint8_t expected[] = {0x21, 0x04, 0x01, 0xDA};
  TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, out, 4);
}

static void test_parse_read_ok() {
  // 00 05 AA BB CS: ответ на чтение 2 байт
  uint8_t rx[] = {0x00, 0x05, 0x12, 0x34, 0x00};
  rx[4] = checksum(rx, 4);
  TEST_ASSERT_EQUAL(Status::Ok, parseReadResponse(rx, sizeof(rx), 2));
}

static void test_parse_read_errors() {
  uint8_t rx[] = {0x00, 0x05, 0x12, 0x34, 0x00};
  rx[4] = checksum(rx, 4);
  TEST_ASSERT_EQUAL(Status::Timeout, parseReadResponse(rx, 4, 2));
  // Поле длины (05) не соответствует запрошенному 1 байту (ожидается 04).
  TEST_ASSERT_EQUAL(Status::BadHeader, parseReadResponse(rx, sizeof(rx), 1));

  uint8_t bad[] = {0x00, 0x05, 0x12, 0x34, uint8_t(rx[4] + 1)};
  TEST_ASSERT_EQUAL(Status::BadChecksum, parseReadResponse(bad, sizeof(bad), 2));

  uint8_t hdr[] = {0x01, 0x05, 0x12, 0x34, 0x00};
  hdr[4] = checksum(hdr, 4);
  TEST_ASSERT_EQUAL(Status::BadHeader, parseReadResponse(hdr, sizeof(hdr), 2));
}

static void test_parse_clear_ack() {
  const uint8_t ok[] = {0x01, 0x03, 0xFC};
  TEST_ASSERT_EQUAL(Status::Ok, parseClearDtcResponse(ok, 3));
  const uint8_t bad[] = {0x01, 0x03, 0xFD};
  TEST_ASSERT_EQUAL(Status::BadChecksum, parseClearDtcResponse(bad, 3));
  TEST_ASSERT_EQUAL(Status::Timeout, parseClearDtcResponse(ok, 2));
}

static void test_echo_filter_with_echo() {
  const uint8_t tx[] = {0x20, 0x05, 0x00, 0x01, 0xDA};
  EchoFilter f(tx, sizeof(tx));
  for (uint8_t b : tx) TEST_ASSERT_FALSE(f.feed(b));
  TEST_ASSERT_TRUE(f.feed(0x00));
  TEST_ASSERT_TRUE(f.feed(0x04));
  TEST_ASSERT_TRUE(f.echoSeen());
  TEST_ASSERT_FALSE(f.echoCorrupt());
}

static void test_echo_filter_without_echo() {
  const uint8_t tx[] = {0x20, 0x05, 0x00, 0x01, 0xDA};
  EchoFilter f(tx, sizeof(tx));
  TEST_ASSERT_TRUE(f.feed(0x00));  // сразу ответ ЭБУ
  TEST_ASSERT_TRUE(f.feed(0x05));  // совпадает с tx[1], но эха уже нет
  TEST_ASSERT_FALSE(f.echoSeen());
}

static void test_echo_filter_corrupt_echo() {
  const uint8_t tx[] = {0x20, 0x05, 0x00, 0x01, 0xDA};
  EchoFilter f(tx, sizeof(tx));
  f.feed(0x20);
  f.feed(0x05);
  f.feed(0x80);  // искажён
  f.feed(0x01);
  f.feed(0xDA);
  TEST_ASSERT_TRUE(f.echoCorrupt());
  TEST_ASSERT_TRUE(f.feed(0x00));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_checksum_makes_sum_zero);
  RUN_TEST(test_build_read_request);
  RUN_TEST(test_build_read_request_rejects_bad_len);
  RUN_TEST(test_build_clear_request);
  RUN_TEST(test_parse_read_ok);
  RUN_TEST(test_parse_read_errors);
  RUN_TEST(test_parse_clear_ack);
  RUN_TEST(test_echo_filter_with_echo);
  RUN_TEST(test_echo_filter_without_echo);
  RUN_TEST(test_echo_filter_corrupt_echo);
  return UNITY_END();
}
