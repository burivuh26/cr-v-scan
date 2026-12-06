#include <unity.h>

#include "honda_decode.h"

using namespace hdlc;

void setUp() {}
void tearDown() {}

static void test_rpm_quarter() {
  // 800 об/мин * 4 = 3200 = 0x0C80
  TEST_ASSERT_EQUAL_UINT16(800, decodeRpm(0x0C, 0x80, RpmFormula::Quarter));
}

static void test_rpm_period() {
  // 1875000 / (2343 + 1) = 799
  TEST_ASSERT_EQUAL_UINT16(799, decodeRpm(0x09, 0x27, RpmFormula::Period));
  TEST_ASSERT_EQUAL_UINT16(0, decodeRpm(0xFF, 0xFF, RpmFormula::Period));
}

static void test_temp_plausible() {
  // Проверка формы кривой: большое значение АЦП = холодно, малое = горячо.
  TEST_ASSERT_TRUE(decodeTempC(200) < decodeTempC(100));
  TEST_ASSERT_TRUE(decodeTempC(200) < decodeTempC(50));
  // Опорные точки полинома: raw 30 ≈ 92 °C, raw 100 ≈ 45 °C.
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 92.3f, decodeTempC(30));
  TEST_ASSERT_FLOAT_WITHIN(1.0f, 44.6f, decodeTempC(100));
}

static void test_map_and_battery() {
  TEST_ASSERT_FLOAT_WITHIN(0.5f, 101.0f, decodeMapKpa(148));
  TEST_ASSERT_FLOAT_WITHIN(0.05f, 14.0f, decodeBatteryVolts(146));
}

static void test_tps() {
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, decodeTpsPercent(24));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 100.0f, decodeTpsPercent(224));
}

static void test_fuel_trim() {
  TEST_ASSERT_FLOAT_WITHIN(0.01f, 0.0f, decodeFuelTrimPercent(128));
  TEST_ASSERT_FLOAT_WITHIN(0.01f, -50.0f, decodeFuelTrimPercent(64));
}

static void test_dtc_indices() {
  uint8_t table[16] = {};
  table[0] = 0x01;  // индекс 1
  table[3] = 0x10;  // индекс 6
  table[4] = 0x11;  // индексы 8 и 9
  uint8_t out[32];
  const size_t n = decodeDtcIndices(table, sizeof(table), out, sizeof(out));
  TEST_ASSERT_EQUAL(4, n);
  const uint8_t expected[] = {1, 6, 8, 9};
  TEST_ASSERT_EQUAL_UINT8_ARRAY(expected, out, 4);
}

static void test_dtc_indices_respects_max() {
  uint8_t table[4] = {0xFF, 0xFF, 0xFF, 0xFF};
  uint8_t out[3];
  TEST_ASSERT_EQUAL(3, decodeDtcIndices(table, sizeof(table), out, sizeof(out)));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_rpm_quarter);
  RUN_TEST(test_rpm_period);
  RUN_TEST(test_temp_plausible);
  RUN_TEST(test_map_and_battery);
  RUN_TEST(test_tps);
  RUN_TEST(test_fuel_trim);
  RUN_TEST(test_dtc_indices);
  RUN_TEST(test_dtc_indices_respects_max);
  return UNITY_END();
}
