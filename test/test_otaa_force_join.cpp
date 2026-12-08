/* B18 (#22): setOTAAJoin(FORCE) sent a plain "AT+JOIN", so on a device that
 * was already joined the module answered "Joined already" and no re-join
 * happened. FORCE must send "AT+JOIN=FORCE". */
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
    dev->setDeviceMode(LWOTAA);
}
void tearDown(void) { dev.reset(); }

void test_normal_join_sends_plain_join(void) {
    TEST_ASSERT_TRUE(dev->setOTAAJoin(JOIN, 10000) > 0U);
    TEST_ASSERT_EQUAL_STRING("AT+JOIN", wioe5().last_command().c_str());
}

void test_force_sends_join_force(void) {
    (void)dev->setOTAAJoin(FORCE, 10000);
    TEST_ASSERT_EQUAL_STRING("AT+JOIN=FORCE", wioe5().last_command().c_str());
}

void test_force_rejoins_when_already_joined(void) {
    TEST_ASSERT_TRUE(dev->setOTAAJoin(JOIN, 10000) > 0U);
    TEST_ASSERT_TRUE_MESSAGE(dev->setOTAAJoin(FORCE, 10000) > 0U, "forced re-join did not happen");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_normal_join_sends_plain_join);
    RUN_TEST(test_force_sends_join_force);
    RUN_TEST(test_force_rejoins_when_already_joined);
    return UNITY_END();
}
