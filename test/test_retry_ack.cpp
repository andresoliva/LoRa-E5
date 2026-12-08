/* B17 (#21): setConfirmedMessageRetryTime() waited for "+RETRY=n", but the
 * module answers "+RETRY: n", so the call always timed out and returned 0. */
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

void test_valid_value_is_acknowledged(void) {
    TEST_ASSERT_TRUE(dev->setConfirmedMessageRetryTime(3) > 0U);
    TEST_ASSERT_EQUAL_STRING("AT+RETRY=3", wioe5().last_command().c_str());
}

void test_value_above_15_is_clamped_and_acknowledged(void) {
    TEST_ASSERT_TRUE(dev->setConfirmedMessageRetryTime(20) > 0U);
    TEST_ASSERT_EQUAL_STRING("AT+RETRY=15", wioe5().last_command().c_str());
}

void test_zero_becomes_one_and_is_acknowledged(void) {
    TEST_ASSERT_TRUE(dev->setConfirmedMessageRetryTime(0) > 0U);
    TEST_ASSERT_EQUAL_STRING("AT+RETRY=1", wioe5().last_command().c_str());
}

void test_silent_module_reports_failure(void) {
    wioe5().set_silent(true);
    TEST_ASSERT_EQUAL_UINT(0U, dev->setConfirmedMessageRetryTime(3));
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_valid_value_is_acknowledged);
    RUN_TEST(test_value_above_15_is_clamped_and_acknowledged);
    RUN_TEST(test_zero_becomes_one_and_is_acknowledged);
    RUN_TEST(test_silent_module_reports_failure);
    return UNITY_END();
}
