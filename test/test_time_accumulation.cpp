/* B06 (#14): multi-command functions wrote "time=+x" (assign +x) instead of
 * "time+=x", so they returned only the LAST command's time. The returned
 * value must cover every command the call sent: close to the virtual time
 * that passed during the call. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>

static std::unique_ptr<LoRaE5Class> dev;
static const unsigned long SLACK_MS = 2;        /* gaps between commands are not timed */

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
}
void tearDown(void) { dev.reset(); }

/* Fails with the elapsed and returned times, so the gap is visible. */
static void assert_covers_call(unsigned long elapsed, unsigned int returned) {
    char msg[96];
    snprintf(msg, sizeof(msg), "returned %u ms for a call that took %lu ms", returned, elapsed);
    TEST_ASSERT_TRUE_MESSAGE(returned > 0U, msg);
    TEST_ASSERT_TRUE_MESSAGE((unsigned long)returned + SLACK_MS >= elapsed, msg);
}

void test_setId_counts_all_three_commands(void) {
    char addr[] = "26011F2A", eui[] = "2CF7F12032304B3A", app[] = "70B3D57ED0012345";
    const unsigned long t0 = millis();
    const unsigned int t = dev->setId(addr, eui, app);
    assert_covers_call(millis() - t0, t);
}

void test_setKey_counts_all_three_commands(void) {
    char nwk[] = "2B7E151628AED2A6ABF7158809CF4F3C";
    char aps[] = "2B7E151628AED2A6ABF7158809CF4F3D";
    char apk[] = "2B7E151628AED2A6ABF7158809CF4F3E";
    const unsigned long t0 = millis();
    const unsigned int t = dev->setKey(nwk, aps, apk);
    assert_covers_call(millis() - t0, t);
}

void test_confirmed_uplink_counts_ack_wait_and_window(void) {
    dev->setDeviceMode(LWABP);
    char msg[] = "hello";
    const unsigned long t0 = millis();
    const unsigned int t = dev->transferPacketWithConfirmed(msg, 10000);
    assert_covers_call(millis() - t0, t);
}

void test_initP2PMode_counts_all_three_commands(void) {
    const unsigned long t0 = millis();
    const unsigned int t = dev->initP2PMode(868, SF7, BW125, 8, 8, 14);
    assert_covers_call(millis() - t0, t);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_setId_counts_all_three_commands);
    RUN_TEST(test_setKey_counts_all_three_commands);
    RUN_TEST(test_confirmed_uplink_counts_ack_wait_and_window);
    RUN_TEST(test_initP2PMode_counts_all_three_commands);
    return UNITY_END();
}
