/* B14 (#19): receivePacketP2PMode() cleared recv_buf with
 * strncpy(recv_buf, " ", sizeof(recv_buf)) plus strlcpy(recv_buf, " ", 1),
 * commented as "fill with white spaces"; it actually writes one space and
 * 511 zeros, then an empty string. The fix is a plain terminator. Behaviour
 * must not change: these tests pin it, so they pass before and after. */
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
    dev->initP2PMode(868, SF7, BW125, 8, 8, 14);
}
void tearDown(void) { dev.reset(); }

void test_nothing_received_returns_zero(void) {
    unsigned char buf[16] = {0};
    short rssi = 123;
    TEST_ASSERT_EQUAL_INT16(0, dev->receivePacketP2PMode(buf, sizeof(buf), &rssi, 100));
}

void test_nothing_received_leaves_caller_buffer_untouched(void) {
    unsigned char buf[4] = {0xAA, 0xAA, 0xAA, 0xAA};
    short rssi = 123;
    (void)dev->receivePacketP2PMode(buf, sizeof(buf), &rssi, 100);
    TEST_ASSERT_EACH_EQUAL_HEX8(0xAA, buf, sizeof(buf));
    TEST_ASSERT_EQUAL_INT16(123, rssi);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_nothing_received_returns_zero);
    RUN_TEST(test_nothing_received_leaves_caller_buffer_untouched);
    return UNITY_END();
}
