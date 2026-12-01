/* B03 (#11, also reported in #1): every frequency band must send its own name. */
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

struct Band { _physical_type_t id; const char *name; };
static const Band kBands[] = {
    {EU434, "EU434"},   {EU868, "EU868"},     {US915, "US915"},   {US915HYBRID, "US915HYBRID"},
    {US915OLD, "US915OLD"}, {AU915, "AU915"}, {AS923, "AS923"},   {CN470, "CN470"},
    {CN779, "CN779"},   {KR920, "KR920"},     {CN470PREQUEL, "CN470PREQUEL"},
    {STE920, "STE920"}, {IN865, "IN865"},     {RU864, "RU864"},
};

void test_every_band_sends_its_own_name(void) {
    for (const Band &b : kBands) {
        wioe5().reset_all();          // forget the previous band
        dev.reset(new LoRaE5Class());
        dev->init();
        unsigned int t = dev->setFrequencyBand(b.id);
        TEST_ASSERT_EQUAL_STRING_MESSAGE(b.name, wioe5().band().c_str(), b.name);
        TEST_ASSERT_TRUE_MESSAGE(t > 0, b.name);
    }
}

void test_undef_is_rejected_without_sending(void) {
    size_t before = wioe5().commands().size();
    TEST_ASSERT_EQUAL_UINT(0, dev->setFrequencyBand(UNDEF));
    TEST_ASSERT_EQUAL_UINT(before, wioe5().commands().size());
}

int main(void) {
    setvbuf(stdout, NULL, _IONBF, 0);  // keep results visible if a sanitizer aborts
    UNITY_BEGIN();
    RUN_TEST(test_every_band_sends_its_own_name);
    RUN_TEST(test_undef_is_rejected_without_sending);
    return UNITY_END();
}
