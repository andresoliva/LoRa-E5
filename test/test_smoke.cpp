/*
 * Smoke tests: prove the host harness and the Wio-E5 simulator work with the
 * library as it is today. They must pass on main. Bug reproductions go in
 * their own test_<area>.cpp files, one per fix PR (see the fix plan).
 */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <algorithm>
#include <memory>

static std::unique_ptr<LoRaE5Class> dev;

static bool sent(const std::string &cmd) {
    const auto &c = wioe5().commands();
    return std::find(c.begin(), c.end(), cmd) != c.end();
}

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    console_output().clear();
    dev.reset(new LoRaE5Class());
}

void tearDown(void) { dev.reset(); }

/* ---- the simulator on its own ---- */

static std::string exchange(const char *cmd, unsigned long wait_ms = 50) {
    Serial1.begin(wioe5().module_baud());
    while (Serial1.available()) Serial1.read();
    Serial1.print(cmd);
    delay(wait_ms);
    std::string r;
    while (Serial1.available()) r += (char)Serial1.read();
    return r;
}

void test_sim_answers_at(void) {
    TEST_ASSERT_EQUAL_STRING("+AT: OK\r\n", exchange("AT\r\n").c_str());
}

void test_sim_ignores_wrong_baud(void) {
    Serial1.begin(115200);  // module still at 9600
    Serial1.print("AT\r\n");
    delay(50);
    TEST_ASSERT_EQUAL_INT(0, Serial1.available());
}

void test_sim_reports_data_rate_for_band(void) {
    exchange("AT+DR=US915\r\n");
    std::string r = exchange("AT+DR=2\r\n");
    TEST_ASSERT_EQUAL_STRING("+DR: DR2\r\n+DR: US915 DR2 SF8 BW125K\r\n", r.c_str());
}

void test_sim_loses_bytes_when_port_closed(void) {
    exchange("AT+MODE=LWABP\r\n");
    Serial1.print("AT+CMSG=\"hi\"\r\n");
    Serial1.end();
    delay(3000);  // Done arrives while the port is closed
    Serial1.begin(9600);
    TEST_ASSERT_EQUAL_INT(0, Serial1.available());
}

void test_sim_rx_buffer_overflows_during_long_delay(void) {
    wioe5().set_rx_buffer_size(64);
    wioe5().set_extra_response_bytes(200);
    exchange("AT\r\n", 100);
    TEST_ASSERT_TRUE(wioe5().rx_overflow_bytes() > 0);
}

/* ---- the library against the simulator ---- */

void test_init_detects_module_at_9600(void) {
    dev->init();
    TEST_ASSERT_TRUE(wioe5().host_is_open());
    TEST_ASSERT_TRUE(sent("AT+LOWPOWER=AUTOOFF"));
}

void test_init_autodetects_115200(void) {
    wioe5().set_module_baud(115200);
    dev->init();
    TEST_ASSERT_TRUE(sent("AT+LOWPOWER=AUTOOFF"));  // only reachable at the right baud
}

void test_set_data_rate_eu868(void) {
    dev->init();
    unsigned int t = dev->setDataRate(DR5, EU868);
    TEST_ASSERT_TRUE(t > 0);
    TEST_ASSERT_EQUAL_STRING("EU868", wioe5().band().c_str());
    TEST_ASSERT_EQUAL_INT(5, wioe5().data_rate());
}

void test_set_power_and_port(void) {
    dev->init();
    TEST_ASSERT_TRUE(dev->setPower(10) > 0);
    TEST_ASSERT_TRUE(dev->setPort(42) > 0);
    TEST_ASSERT_EQUAL_INT(10, wioe5().power());
    TEST_ASSERT_EQUAL_INT(42, wioe5().port());
}

void test_abp_confirmed_uplink_reaches_simulator(void) {
    dev->init();
    dev->setDeviceMode(LWABP);
    unsigned char payload[] = {0x01, 0x02, 0x03};
    dev->transferPacketWithConfirmed(payload, sizeof payload, 3000);
    TEST_ASSERT_EQUAL_INT(1, (int)wioe5().uplinks().size());
    TEST_ASSERT_EQUAL_STRING("CMSGHEX:010203", wioe5().uplinks()[0].c_str());
}

void test_otaa_join(void) {
    dev->init();
    dev->setDeviceMode(LWOTAA);
    TEST_ASSERT_TRUE(dev->setOTAAJoin(JOIN, 10000) > 0);
    TEST_ASSERT_TRUE(wioe5().joined());
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_sim_answers_at);
    RUN_TEST(test_sim_ignores_wrong_baud);
    RUN_TEST(test_sim_reports_data_rate_for_band);
    RUN_TEST(test_sim_loses_bytes_when_port_closed);
    RUN_TEST(test_sim_rx_buffer_overflows_during_long_delay);
    RUN_TEST(test_init_detects_module_at_9600);
    RUN_TEST(test_init_autodetects_115200);
    RUN_TEST(test_set_data_rate_eu868);
    RUN_TEST(test_set_power_and_port);
    RUN_TEST(test_abp_confirmed_uplink_reaches_simulator);
    RUN_TEST(test_otaa_join);
    return UNITY_END();
}
