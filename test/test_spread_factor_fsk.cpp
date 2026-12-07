/* B10 (#18): setSpreadFactor() selected EU868 DR7 (FSK 50 kbps) with
 * "SF==NULL". It works only because SFX happens to be 0, and it warns
 * (-Wpointer-arith). The fix compares with SFX. These tests pin the current
 * behaviour, so they pass before and after the fix: the change must not
 * alter which data rate is chosen. */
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

void test_eu868_fsk_selects_dr7(void) {
    TEST_ASSERT_TRUE(dev->setSpreadFactor(SFX, BW50kbps, EU868) > 0U);
    TEST_ASSERT_EQUAL_INT(7, wioe5().data_rate());
}

void test_eu868_lora_sf_with_fsk_bandwidth_is_rejected(void) {
    TEST_ASSERT_EQUAL_UINT(0U, dev->setSpreadFactor(SF7, BW50kbps, EU868));
}

void test_eu868_sf7_bw125_still_selects_dr5(void) {
    TEST_ASSERT_TRUE(dev->setSpreadFactor(SF7, BW125, EU868) > 0U);
    TEST_ASSERT_EQUAL_INT(5, wioe5().data_rate());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_eu868_fsk_selects_dr7);
    RUN_TEST(test_eu868_lora_sf_with_fsk_bandwidth_is_rejected);
    RUN_TEST(test_eu868_sf7_bw125_still_selects_dr5);
    return UNITY_END();
}
