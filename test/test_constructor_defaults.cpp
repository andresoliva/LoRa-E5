/* B24 (#26): the constructor left baud_rate_set, bitRate, txHead_time,
 * SF_last, BW_last, FREQBAND_last and the buffers uninitialised, so a getter
 * called before init() returned whatever was in memory. The object is built
 * here on memory filled with 0xA5, so an uninitialised member shows up as
 * 0xA5A5... instead of a lucky 0. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <cstring>
#include <new>

alignas(LoRaE5Class) static unsigned char storage[sizeof(LoRaE5Class)];
static LoRaE5Class *dev = nullptr;

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    memset(storage, 0xA5, sizeof(storage));
    dev = new (storage) LoRaE5Class();      /* constructor only, no init() */
}
void tearDown(void) { dev->~LoRaE5Class(); dev = nullptr; }

void test_bitrate_is_zero_before_init(void) {
    TEST_ASSERT_EQUAL_UINT(0U, dev->readbitRate());
}

void test_power_estimate_reports_no_value_before_init(void) {
    TEST_ASSERT_EQUAL_FLOAT(TXPOWER_NO_MEASSURE, dev->getTransmissionPower(10, 60.0f));
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_bitrate_is_zero_before_init);
    RUN_TEST(test_power_estimate_reports_no_value_before_init);
    return UNITY_END();
}
