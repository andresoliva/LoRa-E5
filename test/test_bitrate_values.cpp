/* B07 (#15): getbitRate() must map each spreading factor to its own bitrate.
 * Today all six SF branches assign SF12, so every LoRa data rate reports
 * SF12's bitrate. Expected values come from SF_BW_to_bitrate_txhead_time(). */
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

static unsigned int bitrate_at(_data_rate_t dr) {
    TEST_ASSERT_TRUE_MESSAGE(dev->setDataRate(dr, EU868) > 0, "setDataRate failed");
    unsigned int br = 0;
    float head = 0;
    TEST_ASSERT_TRUE_MESSAGE(dev->getbitRate(&br, &head) > 0, "getbitRate failed");
    return br;
}

/* EU868: DR0..DR5 = SF12..SF7 at 125 kHz, DR6 = SF7 at 250 kHz, DR7 = FSK */
void test_dr0_sf12(void) { TEST_ASSERT_EQUAL_UINT(250,   bitrate_at(DR0)); }
void test_dr1_sf11(void) { TEST_ASSERT_EQUAL_UINT(440,   bitrate_at(DR1)); }
void test_dr2_sf10(void) { TEST_ASSERT_EQUAL_UINT(980,   bitrate_at(DR2)); }
void test_dr3_sf9(void)  { TEST_ASSERT_EQUAL_UINT(1760,  bitrate_at(DR3)); }
void test_dr4_sf8(void)  { TEST_ASSERT_EQUAL_UINT(3125,  bitrate_at(DR4)); }
void test_dr5_sf7(void)  { TEST_ASSERT_EQUAL_UINT(5470,  bitrate_at(DR5)); }
void test_dr6_sf7_bw250(void) { TEST_ASSERT_EQUAL_UINT(10940, bitrate_at(DR6)); }
void test_dr7_fsk(void)  { TEST_ASSERT_EQUAL_UINT(50000, bitrate_at(DR7)); }

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_dr0_sf12);
    RUN_TEST(test_dr1_sf11);
    RUN_TEST(test_dr2_sf10);
    RUN_TEST(test_dr3_sf9);
    RUN_TEST(test_dr4_sf8);
    RUN_TEST(test_dr5_sf7);
    RUN_TEST(test_dr6_sf7_bw250);
    RUN_TEST(test_dr7_fsk);
    return UNITY_END();
}
