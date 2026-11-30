/*
 * Minimal Arduino API for building LoRa-E5 on a PC (host tests).
 *
 * - Time is virtual: millis() never moves on its own; delay(ms) advances it.
 *   Tests run in microseconds even when the library waits seconds.
 * - Serial1 / UART are wired to the Wio-E5 simulator (test/sim/WioE5Sim.h).
 * - Serial and SerialUSB print into a capture buffer (see console_output()).
 *
 * Only what the library uses is implemented. If a fix needs more of the
 * Arduino API, add it here.
 */
#ifndef HOST_ARDUINO_STUB_H
#define HOST_ARDUINO_STUB_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>   /* Arduino cores pull this in too */
#include <string>

/* ---- strlcpy: glibc >= 2.38 and BSD/macOS have it, MinGW does not ---- */
#if !defined(__APPLE__) && !defined(__FreeBSD__) && \
    !(defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 38)))
extern "C" size_t strlcpy(char *dst, const char *src, size_t size);
#endif

/* ---- time (virtual clock) ---- */
unsigned long millis(void);
void delay(unsigned long ms);
namespace host {
void reset_clock(unsigned long start_ms = 0);
}

/* ---- serial config constants ---- */
#define SERIAL_8N1 0x06

/* ---- Print / Stream ---- */
class Print {
public:
    virtual ~Print() {}
    virtual size_t write(uint8_t b) = 0;
    size_t write(const char *s) { return s ? write((const uint8_t *)s, strlen(s)) : 0; }
    size_t write(const uint8_t *buf, size_t n) {
        size_t w = 0;
        while (n--) w += write(*buf++);
        return w;
    }
    size_t print(const char *s) { return write(s); }
    size_t print(char c) { return write((uint8_t)c); }
    size_t print(const std::string &s) { return write(s.c_str()); }
    size_t print(int v) { return printf_("%d", v); }
    size_t print(unsigned int v) { return printf_("%u", v); }
    size_t print(long v) { return printf_("%ld", v); }
    size_t print(unsigned long v) { return printf_("%lu", v); }
    size_t print(double v, int digits = 2) { return printf_("%.*f", digits, v); }
    template <typename T> size_t println(T v) { size_t n = print(v); return n + print("\r\n"); }
    size_t println(void) { return print("\r\n"); }

protected:
    size_t printf_(const char *fmt, ...);
};

class Stream : public Print {
public:
    virtual int available(void) = 0;
    virtual int read(void) = 0;
    virtual int peek(void) = 0;
    virtual void flush(void) {}
};

/* ---- Console (Serial, SerialUSB): captured, never sent to the simulator ---- */
class HostConsole : public Stream {
public:
    void begin(unsigned long) {}
    void end(void) {}
    size_t write(uint8_t b) override;
    int available(void) override { return 0; }
    int read(void) override { return -1; }
    int peek(void) override { return -1; }
    operator bool() const { return true; }
};
extern HostConsole Serial;
extern HostConsole SerialUSB;
/* All text the library printed to Serial/SerialUSB since the last clear. */
std::string &console_output(void);

/* ---- UART: the port the library uses to talk to the module ----
 * Holds only a pointer to the shared link, so the library's memcpy of UART
 * objects (bug B11) still "works" here exactly as it does by luck on hardware.
 * g++ warns about it (-Wclass-memaccess) once UART is non-trivial.
 */
class WioE5Sim;
class UART : public Stream {
public:
    UART(void);
    UART(uint8_t tx, uint8_t rx);
    void begin(unsigned long baud);
    void begin(unsigned long baud, uint16_t config);
    void end(void);
    size_t write(uint8_t b) override;
    int available(void) override;
    int read(void) override;
    int peek(void) override;
    void flush(void) override {}
    operator bool() const { return true; }

private:
    WioE5Sim *sim_;
    uint8_t tx_, rx_;
};
extern UART Serial1;

#endif
