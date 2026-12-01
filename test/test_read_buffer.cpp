/* B01 (#9): readBuffer() must stay inside the caller's buffer and return a
 * terminated string. Contract after the fix: it stores at most length-1 bytes,
 * always writes '\0' (when length > 0) and returns the number of bytes stored. */
#include "unity.h"
#include "Arduino.h"
#include "LoRa-E5.h"
#include "sim/WioE5Sim.h"

#include <memory>
#include <string>

static std::unique_ptr<LoRaE5Class> dev;

/* A 16-byte buffer with guard bytes after it: any write past 16 bytes shows up. */
static const unsigned int kLen = 16;
static const unsigned char kGuard = 0xA5;
static char area[kLen + 32];

static void fill_area(void) { memset(area, kGuard, sizeof area); }
static bool guards_intact(void) {
    for (size_t i = kLen; i < sizeof area; i++)
        if ((unsigned char)area[i] != kGuard) return false;
    return true;
}

void setUp(void) {
    wioe5().reset_all();
    host::reset_clock(0);
    dev.reset(new LoRaE5Class());
    dev->init();
    fill_area();
}
void tearDown(void) { dev.reset(); }

void test_nothing_received_returns_empty_string(void) {
    unsigned int n = dev->readBuffer(area, kLen, 10);
    TEST_ASSERT_EQUAL_UINT(0, n);
    TEST_ASSERT_EQUAL_STRING("", area);
    TEST_ASSERT_TRUE_MESSAGE(guards_intact(), "wrote past the caller's buffer");
}

void test_short_message_is_returned_terminated(void) {
    wioe5().inject_bytes("+TEST: RX\r\n");          // 11 bytes, fits in 16
    unsigned int n = dev->readBuffer(area, kLen, 10);
    TEST_ASSERT_EQUAL_UINT(11, n);
    TEST_ASSERT_EQUAL_STRING("+TEST: RX\r\n", area);
    TEST_ASSERT_TRUE(guards_intact());
}

void test_long_message_is_truncated_and_terminated(void) {
    wioe5().inject_bytes(std::string(40, 'x'));     // more than the buffer holds
    unsigned int n = dev->readBuffer(area, kLen, 10);
    TEST_ASSERT_EQUAL_UINT(kLen - 1, n);
    TEST_ASSERT_EQUAL_CHAR('\0', area[kLen - 1]);
    TEST_ASSERT_EQUAL_STRING(std::string(kLen - 1, 'x').c_str(), area);
    TEST_ASSERT_TRUE_MESSAGE(guards_intact(), "wrote past the caller's buffer");
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);
    UNITY_BEGIN();
    RUN_TEST(test_nothing_received_returns_empty_string);
    RUN_TEST(test_short_message_is_returned_terminated);
    RUN_TEST(test_long_message_is_truncated_and_terminated);
    return UNITY_END();
}
