/* B05 (#13): the text-uplink functions build "AT+MSG=\"<text>\"\r\n" with an
 * unbounded sprintf into cmd[556]. A message that does not fit must be rejected
 * (return 0, nothing sent), never truncated or written past cmd. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>
#include <string>

static std::unique_ptr<LoRaE5Class> dev;
static std::string longText(600, 'x');           /* far more than cmd[556] holds */

static bool sent_starting_with(const char *prefix) {
    for (const auto &c : wioe5().commands())
        if (c.rfind(prefix, 0) == 0) return true;
    return false;
}

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
    dev->setDeviceMode(LWABP);                    /* ABP: uplinks work without a join */
}
void tearDown(void) { dev.reset(); }

void test_short_text_uplink_is_sent(void) {
    char msg[] = "hello";
    TEST_ASSERT_TRUE(dev->transferPacket(msg, 4000) > 0);
    TEST_ASSERT_EQUAL_STRING("MSG:hello", wioe5().uplinks().back().c_str());
}

void test_oversized_unconfirmed_text_is_rejected(void) {
    TEST_ASSERT_EQUAL_UINT(0, dev->transferPacket(&longText[0], 4000));
    TEST_ASSERT_FALSE_MESSAGE(sent_starting_with("AT+MSG="), "oversized message was sent");
}

void test_oversized_confirmed_text_is_rejected(void) {
    TEST_ASSERT_EQUAL_UINT(0, dev->transferPacketWithConfirmed(&longText[0], 4000));
    TEST_ASSERT_FALSE_MESSAGE(sent_starting_with("AT+CMSG="), "oversized message was sent");
}

void test_oversized_proprietary_text_is_rejected(void) {
    TEST_ASSERT_EQUAL_UINT(0, dev->transferProprietaryPacket(&longText[0], 4000));
    TEST_ASSERT_FALSE_MESSAGE(sent_starting_with("AT+PMSG="), "oversized message was sent");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_short_text_uplink_is_sent);
    RUN_TEST(test_oversized_unconfirmed_text_is_rejected);
    RUN_TEST(test_oversized_confirmed_text_is_rejected);
    RUN_TEST(test_oversized_proprietary_text_is_rejected);
    return UNITY_END();
}
