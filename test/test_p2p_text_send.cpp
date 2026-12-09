/* B19 (#23): transferPacketP2PMode(char*) sent "AT+TXLRSTR=..." without the
 * "TEST=" prefix, so the module rejected it as an unknown command and a P2P
 * text was never transmitted. It must send AT+TEST=TXLRSTR,"<text>".
 * The return value is not checked here: the module ends with "TX DONE" and
 * the library waits for "Done", which is B20 (#31, hardware validation). */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>
#include <string>

static std::unique_ptr<LoRaE5Class> dev;

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
    dev->initP2PMode(868, SF7, BW125, 8, 8, 14);
}
void tearDown(void) { dev.reset(); }

void test_text_is_sent_with_test_prefix(void) {
    char msg[] = "hello";
    (void)dev->transferPacketP2PMode(msg);
    TEST_ASSERT_EQUAL_STRING("AT+TEST=TXLRSTR,\"hello\"", wioe5().last_command().c_str());
}

void test_text_is_transmitted(void) {
    char msg[] = "hello";
    (void)dev->transferPacketP2PMode(msg);
    TEST_ASSERT_FALSE_MESSAGE(wioe5().uplinks().empty(), "nothing was transmitted");
    TEST_ASSERT_EQUAL_STRING("TEST-TXLRSTR:hello", wioe5().uplinks().back().c_str());
}

void test_oversized_text_is_rejected_without_sending(void) {
    std::string longText(600, 'x');
    const size_t before = wioe5().commands().size();
    TEST_ASSERT_EQUAL_UINT(0U, dev->transferPacketP2PMode(&longText[0]));
    TEST_ASSERT_EQUAL_UINT(before, wioe5().commands().size());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_text_is_sent_with_test_prefix);
    RUN_TEST(test_text_is_transmitted);
    RUN_TEST(test_oversized_text_is_rejected_without_sending);
    return UNITY_END();
}
