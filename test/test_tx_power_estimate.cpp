/* B21 (#24): getTransmissionPower() left tx_power_consumption uninitialised
 * when the band is below 800 MHz or the power level is not in its table, and
 * then used it (cppcheck uninitvar): the estimate was garbage. With no
 * measured value for that case, it must return -1.0f instead. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>

static std::unique_ptr<LoRaE5Class> dev;

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
}
void tearDown(void) { dev.reset(); }

void test_known_band_and_power_give_a_positive_estimate(void) {
    TEST_ASSERT_TRUE(dev->setSpreadFactor(SF7, BW125, EU868) > 0U);   /* band 868, bitrate set */
    TEST_ASSERT_TRUE(dev->setPower(14) > 0U);
    const float mah = dev->getTransmissionPower(10, 60.0f);
    TEST_ASSERT_TRUE(mah > 0.0f);
    TEST_ASSERT_TRUE(mah < 1000.0f);
}

void test_band_without_power_table_returns_minus_one(void) {
    TEST_ASSERT_TRUE(dev->setSpreadFactor(SF7, BW125, EU434) > 0U);   /* band 434: no table */
    TEST_ASSERT_EQUAL_FLOAT(-1.0f, dev->getTransmissionPower(10, 60.0f));
}

void test_power_level_not_in_table_returns_minus_one(void) {
    TEST_ASSERT_TRUE(dev->setSpreadFactor(SF7, BW125, EU868) > 0U);
    TEST_ASSERT_TRUE(dev->setPower(13) > 0U);                          /* odd levels are not in the table */
    TEST_ASSERT_EQUAL_FLOAT(-1.0f, dev->getTransmissionPower(10, 60.0f));
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_known_band_and_power_give_a_positive_estimate);
    RUN_TEST(test_band_without_power_table_returns_minus_one);
    RUN_TEST(test_power_level_not_in_table_returns_minus_one);
    return UNITY_END();
}
