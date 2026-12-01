/* B02 (#10): at_send_check_response() must not write past recv_buf, whatever the
 * module sends. A noisy or oversized answer may make the command fail, but it
 * must never corrupt memory. Observed through getVersion(), which copies
 * recv_buf to the caller. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>
#include <string>

static std::unique_ptr<LoRaE5Class> dev;
static char out[4096];   /* far larger than recv_buf, so only recv_buf's bound matters */

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
    /* The simulator delivers a response in one burst; a real UART at 9600 baud
     * trickles it in while the library reads. A large RX buffer models that. */
    wioe5().set_rx_buffer_size(8192);
    memset(out, 0, sizeof out);
}
void tearDown(void) { dev.reset(); }

void test_normal_response_is_copied_whole(void) {
    dev->getVersion(out);
    TEST_ASSERT_NOT_NULL(strstr(out, "+VER: 4.0.11"));
}

void test_oversized_response_stays_inside_recv_buf(void) {
    /* 1100 bytes of junk before the real answer: more than recv_buf (512) holds */
    wioe5().override_next("AT+VER", std::string(1100, 'x') + "\r\n+VER: 4.0.11\r\n");
    dev->getVersion(out);
    TEST_ASSERT_LESS_THAN_size_t(BEFFER_LENGTH_MAX, strlen(out));
}

void test_commands_still_work_after_an_oversized_response(void) {
    wioe5().override_next("AT+POWER", std::string(1100, '#') + "\r\n");
    dev->setPower(14);                       /* may fail: the answer was junk */
    TEST_ASSERT_TRUE(dev->setPower(10) > 0); /* the next command must work normally */
    TEST_ASSERT_EQUAL_INT(10, wioe5().power());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_normal_response_is_copied_whole);
    RUN_TEST(test_oversized_response_stays_inside_recv_buf);
    RUN_TEST(test_commands_still_work_after_an_oversized_response);
    return UNITY_END();
}
