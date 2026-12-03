/* B04 (#12): getbitRate() must report failure, and leave the caller's values
 * untouched, when the module's answer cannot be parsed. Today it parses an
 * uninitialised buffer and returns "success" with a stale bitrate. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>

static std::unique_ptr<LoRaE5Class> dev;
static const unsigned int kUntouched = 12345;
static const float kUntouchedTime = -1.0f;

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
}
void tearDown(void) { dev.reset(); }

void test_valid_answer_is_parsed(void) {
    unsigned int br = kUntouched;
    float head = kUntouchedTime;
    TEST_ASSERT_TRUE(dev->getbitRate(&br, &head) > 0);
    TEST_ASSERT_NOT_EQUAL(kUntouched, br);   /* exact value is B07's job (#15) */
}

void test_no_answer_reports_failure(void) {
    wioe5().set_silent(true);
    unsigned int br = kUntouched;
    float head = kUntouchedTime;
    TEST_ASSERT_EQUAL_UINT(0, dev->getbitRate(&br, &head));
    TEST_ASSERT_EQUAL_UINT(kUntouched, br);
    TEST_ASSERT_EQUAL_FLOAT(kUntouchedTime, head);
}

void test_error_answer_reports_failure(void) {
    wioe5().override_next("AT+DR", "+DR: ERROR(-1)\r\n");
    unsigned int br = kUntouched;
    float head = kUntouchedTime;
    TEST_ASSERT_EQUAL_UINT(0, dev->getbitRate(&br, &head));
    TEST_ASSERT_EQUAL_UINT(kUntouched, br);
}

void test_truncated_answer_reports_failure(void) {
    wioe5().override_next("AT+DR", "+DR:");     /* cut off right after the tag */
    unsigned int br = kUntouched;
    float head = kUntouchedTime;
    TEST_ASSERT_EQUAL_UINT(0, dev->getbitRate(&br, &head));
    TEST_ASSERT_EQUAL_UINT(kUntouched, br);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_valid_answer_is_parsed);
    RUN_TEST(test_no_answer_reports_failure);
    RUN_TEST(test_error_answer_reports_failure);
    RUN_TEST(test_truncated_answer_reports_failure);
    return UNITY_END();
}
