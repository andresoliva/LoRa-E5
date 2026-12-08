/* B16 (#20): getReceiveWindowFirst() formatted AT+RXWIN1TRY with "%d" and
 * `time`, which is not a variable here but the C library function time():
 * it sent a pointer as an int (-Wformat), so the module got a random number.
 * The function takes no argument, so it must send the query form. */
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

void test_sends_query_without_argument(void) {
    (void)dev->getReceiveWindowFirst();
    TEST_ASSERT_EQUAL_STRING("AT+RXWIN1TRY", wioe5().last_command().c_str());
}

void test_query_is_answered(void) {
    TEST_ASSERT_TRUE(dev->getReceiveWindowFirst() > 0U);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_sends_query_without_argument);
    RUN_TEST(test_query_is_answered);
    return UNITY_END();
}
