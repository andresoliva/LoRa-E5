/* B08 (#16): getChannel() must send AT+CH once and succeed when the module
 * answers "+CH: ...". Today it sends the command twice, checks the second
 * answer for "+ADR: ON" (copied from setAdaptiveDataRate) and so always fails. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <algorithm>
#include <memory>
#include <string>

static std::unique_ptr<LoRaE5Class> dev;

static long count_sent(const std::string &cmd) {
    const auto &c = wioe5().commands();
    return std::count(c.begin(), c.end(), cmd);
}

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
}
void tearDown(void) { dev.reset(); }

void test_channel_query_succeeds(void) {
    TEST_ASSERT_TRUE(dev->getChannel() > 0);
}

void test_channel_query_is_sent_once(void) {
    dev->getChannel();
    TEST_ASSERT_EQUAL_INT(1, (int)count_sent("AT+CH"));
}

void test_no_answer_reports_failure(void) {
    wioe5().set_silent(true);
    TEST_ASSERT_EQUAL_UINT(0, dev->getChannel());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_channel_query_succeeds);
    RUN_TEST(test_channel_query_is_sent_once);
    RUN_TEST(test_no_answer_reports_failure);
    return UNITY_END();
}
