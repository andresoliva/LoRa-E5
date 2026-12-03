/* B09 (#17): timing must keep working on a device that has been up for weeks.
 * at_send_check_response() stores millis() in an int. That only works by
 * accident where int and unsigned long are both 32 bits (ESP32, MinGW). With a
 * 64-bit unsigned long (Linux CI) every command times out once uptime passes
 * 2^31 ms, and with a 16-bit int (MSP430, AVR) it breaks after 32.7 s.
 * NOTE: these tests pass on Windows/MinGW even before the fix; CI (Linux)
 * is where they fail. */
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

void test_command_works_after_24_days_uptime(void) {
    host::reset_clock(2147483648UL + 1000UL);   /* 2^31 ms + 1 s, about 24.9 days */
    TEST_ASSERT_TRUE(dev->setPower(10) > 0);
    TEST_ASSERT_EQUAL_INT(10, wioe5().power());
}

void test_command_works_after_40_days_uptime(void) {
    host::reset_clock(3456000000UL);            /* 40 days, still below 2^32 */
    TEST_ASSERT_TRUE(dev->setPort(42) > 0);
    TEST_ASSERT_EQUAL_INT(42, wioe5().port());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_command_works_after_24_days_uptime);
    RUN_TEST(test_command_works_after_40_days_uptime);
    return UNITY_END();
}
