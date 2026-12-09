/* B29 (#61): receivePacketP2PMode() emptied the UART before parsing, so it
 * threw away the "+TEST: RX ..." line it was meant to read and always
 * returned 0; its timeout was never used. It must read until a complete
 * packet arrives or the timeout passes, then return LEN, RSSI and bytes. */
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
    dev->initP2PMode(868, SF7, BW125, 8, 8, 14);   /* leaves the radio listening */
}
void tearDown(void) { dev.reset(); }

void test_waiting_packet_is_returned(void) {
    wioe5().inject_p2p_packet("A1B2C3", -50, 9);
    unsigned char buf[8] = {0};
    short rssi = 0;
    TEST_ASSERT_EQUAL_INT16(3, dev->receivePacketP2PMode(buf, sizeof(buf), &rssi, 2000));
    TEST_ASSERT_EQUAL_INT16(-50, rssi);
    const unsigned char expected[3] = {0xA1, 0xB2, 0xC3};
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected, buf, 3);
}

void test_packet_arriving_during_the_wait_is_returned(void) {
    wioe5().inject_bytes("+TEST: LEN:2, RSSI:-60, SNR:8\r\n+TEST: RX \"0102\"\r\n", 300);
    unsigned char buf[8] = {0};
    short rssi = 0;
    TEST_ASSERT_EQUAL_INT16(2, dev->receivePacketP2PMode(buf, sizeof(buf), &rssi, 1000));
    TEST_ASSERT_EQUAL_INT16(-60, rssi);
    TEST_ASSERT_EQUAL_HEX8(0x01, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x02, buf[1]);
}

void test_no_packet_waits_for_the_timeout(void) {
    unsigned char buf[8] = {0};
    short rssi = 0;
    const unsigned long t0 = millis();
    TEST_ASSERT_EQUAL_INT16(0, dev->receivePacketP2PMode(buf, sizeof(buf), &rssi, 500));
    TEST_ASSERT_TRUE(millis() - t0 >= 500UL);
}

void test_small_caller_buffer_is_not_overrun(void) {
    wioe5().inject_p2p_packet("A1B2C3", -50, 9);
    unsigned char buf[3] = {0x00, 0x00, 0xEE};          /* last byte is a guard */
    short rssi = 0;
    TEST_ASSERT_EQUAL_INT16(3, dev->receivePacketP2PMode(buf, 2, &rssi, 2000));
    TEST_ASSERT_EQUAL_HEX8(0xA1, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0xB2, buf[1]);
    TEST_ASSERT_EQUAL_HEX8(0xEE, buf[2]);
}

void test_len_larger_than_payload_reads_only_the_payload(void) {
    wioe5().inject_bytes("+TEST: LEN:200, RSSI:-70, SNR:5\r\n+TEST: RX \"0A0B\"\r\n", 10);
    unsigned char buf[8] = {0};
    short rssi = 0;
    TEST_ASSERT_EQUAL_INT16(2, dev->receivePacketP2PMode(buf, sizeof(buf), &rssi, 1000));
    TEST_ASSERT_EQUAL_HEX8(0x0A, buf[0]);
    TEST_ASSERT_EQUAL_HEX8(0x0B, buf[1]);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_waiting_packet_is_returned);
    RUN_TEST(test_packet_arriving_during_the_wait_is_returned);
    RUN_TEST(test_no_packet_waits_for_the_timeout);
    RUN_TEST(test_small_caller_buffer_is_not_overrun);
    RUN_TEST(test_len_larger_than_payload_reads_only_the_payload);
    return UNITY_END();
}
