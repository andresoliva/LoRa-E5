/* Host implementation of the Arduino stub. See Arduino.h. */
#include "Arduino.h"
#include "../sim/WioE5Sim.h"

#include <stdarg.h>

/* ---- virtual clock ---- */
static unsigned long g_now = 0;

unsigned long millis(void) { return g_now; }

void delay(unsigned long ms) {
    /* Step 1 ms at a time so the simulator delivers bytes in order and the
     * host RX buffer can overflow exactly as on hardware during long delays. */
    for (unsigned long i = 0; i < ms; i++) {
        g_now++;
        wioe5().on_time(g_now);
    }
    if (ms == 0) wioe5().on_time(g_now);
}

namespace host {
void reset_clock(unsigned long start_ms) {
    g_now = start_ms;
    wioe5().on_time(g_now);
}
}

/* ---- strlcpy where the C library lacks it ---- */
#if !defined(__APPLE__) && !defined(__FreeBSD__) && \
    !(defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 38)))
extern "C" size_t strlcpy(char *dst, const char *src, size_t size) {
    size_t len = strlen(src);
    if (size) {
        size_t n = len >= size ? size - 1 : len;
        memcpy(dst, src, n);
        dst[n] = '\0';
    }
    return len;
}
#endif

/* ---- Print ---- */
size_t Print::printf_(const char *fmt, ...) {
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    return n > 0 ? write(buf) : 0;
}

/* ---- console ---- */
std::string &console_output(void) {
    static std::string out;
    return out;
}
size_t HostConsole::write(uint8_t b) {
    console_output() += (char)b;
    return 1;
}
HostConsole Serial;
HostConsole SerialUSB;

/* ---- UART -> simulator ---- */
UART::UART(void) : sim_(&wioe5()), tx_(0), rx_(0) {}
UART::UART(uint8_t tx, uint8_t rx) : sim_(&wioe5()), tx_(tx), rx_(rx) {}
void UART::begin(unsigned long baud) { sim_->host_begin((uint32_t)baud); }
void UART::begin(unsigned long baud, uint16_t) { sim_->host_begin((uint32_t)baud); }
void UART::end(void) { sim_->host_end(); }
size_t UART::write(uint8_t b) {
    sim_->host_write(b);
    return 1;
}
int UART::available(void) { return sim_->host_available(); }
int UART::read(void) { return sim_->host_read(); }
int UART::peek(void) { return sim_->host_peek(); }

UART Serial1;
