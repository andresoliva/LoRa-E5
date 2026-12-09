/* B28 (#59): when the band was not set yet, setSpreadFactor() added the
 * band command's time and then overwrote it with "time_cmd=setDataRate(...)",
 * so the band command was not counted. The fix adds the data-rate time.
 * A failed data rate cannot be tested here: setDataRate() sends with
 * AT_NO_ACK, so it never sees a module error. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>

static std::unique_ptr<LoRaE5Class> dev;
static const unsigned long SLACK_MS = 2;   /* gaps between commands are not timed */

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
}
void tearDown(void) { dev.reset(); }

void test_first_call_counts_band_and_data_rate(void) {
    const unsigned long t0 = millis();
    const unsigned int t = dev->setSpreadFactor(SF7, BW125, EU868);   /* band not set yet */
    const unsigned long elapsed = millis() - t0;
    char msg[96];
    snprintf(msg, sizeof(msg), "returned %u ms for a call that took %lu ms", t, elapsed);
    TEST_ASSERT_TRUE_MESSAGE(t > 0U, msg);
    TEST_ASSERT_TRUE_MESSAGE((unsigned long)t + SLACK_MS >= elapsed, msg);
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_first_call_counts_band_and_data_rate);
    return UNITY_END();
}
