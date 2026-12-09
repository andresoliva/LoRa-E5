/* B23 (#25): setClassType() with a value that is neither CLASS_A nor CLASS_C
 * left class_X uninitialised and still sent "AT+CLASS=<garbage>". An invalid
 * value must return 0 without sending anything. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>

static std::unique_ptr<LoRaE5Class> dev;

static bool sent_class_command(void) {
    for (const auto &c : wioe5().commands())
        if (c.rfind("AT+CLASS", 0) == 0) return true;
    return false;
}

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
}
void tearDown(void) { dev.reset(); }

void test_class_a_is_set(void) {
    TEST_ASSERT_TRUE(dev->setClassType(CLASS_A) > 0U);
    TEST_ASSERT_EQUAL_STRING("AT+CLASS=A", wioe5().last_command().c_str());
}

void test_class_c_is_set(void) {
    TEST_ASSERT_TRUE(dev->setClassType(CLASS_C) > 0U);
    TEST_ASSERT_EQUAL_STRING("AT+CLASS=C", wioe5().last_command().c_str());
}

void test_invalid_class_is_rejected_without_sending(void) {
    TEST_ASSERT_EQUAL_UINT(0U, dev->setClassType(static_cast<_class_type_t>(7)));
    TEST_ASSERT_FALSE_MESSAGE(sent_class_command(), "a CLASS command was sent for an invalid value");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_class_a_is_set);
    RUN_TEST(test_class_c_is_set);
    RUN_TEST(test_invalid_class_is_rejected_without_sending);
    return UNITY_END();
}
