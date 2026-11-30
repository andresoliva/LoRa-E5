/*
 * WioE5Sim: an in-process simulator of the Seeed Wio-E5 / LoRa-E5 AT interface.
 *
 * The library writes bytes to Serial1 (see test/stubs/Arduino.h); the simulator
 * parses AT commands and schedules the module's response lines on the virtual
 * clock, the way the real module answers over UART.
 *
 * Modelled behaviour (AT Command Specification v1.0):
 *   - UART baud must match (default 9600) or nothing gets through;
 *     AT+UART=BR applies after AT+RESET, like the real module.
 *   - Port closed (UART end()) => bytes sent by the module are lost.
 *   - LOWPOWER sleep / wake-up, and AUTOON mode needing 0xFF wake bytes.
 *   - LoRaWAN state: mode, band, data rate, ADR, power, port, IDs, keys, join.
 *   - Confirmed uplinks with Wait ACK / ACK Received / Done and RX windows.
 *   - TEST (P2P) mode: RFCFG, TXLRPKT, TXLRSTR, RXLRPKT.
 * Lines marked "VERIFY" in WioE5Sim.cpp are best guesses at the exact text;
 * check them against a real module (milestone "Hardware validation").
 *
 * Fault injection lets a test provoke the cases that real hardware rarely
 * shows on demand: noise, oversized responses, silence, failed joins, lost ACKs.
 */
#ifndef WIOE5_SIM_H
#define WIOE5_SIM_H

#include <stdint.h>
#include <deque>
#include <map>
#include <string>
#include <vector>

class WioE5Sim {
public:
    enum class Mode { LWOTAA, LWABP, TEST };
    enum class LowPower { OFF, SLEEP, AUTOON };

    WioE5Sim();

    /* ---- setup ---- */
    void reset_all();                       // factory state, empty logs, faults cleared
    void set_module_baud(uint32_t baud);    // baud the module is currently configured to

    /* ---- link side (called by the UART stub) ---- */
    void host_begin(uint32_t baud);
    void host_end();
    void host_write(uint8_t b);
    int host_available();
    int host_read();
    int host_peek();

    /* ---- fault injection ---- */
    void inject_bytes(const std::string &bytes, unsigned long delay_ms = 0); // raw noise or any text
    void set_silent(bool silent);                    // module never answers
    void set_extra_response_bytes(size_t n);         // pad every response with n bytes of junk
    void set_join_result(bool success);              // next and later AT+JOIN
    void set_ack_lost(bool lost);                    // confirmed uplinks get no ACK
    void override_next(const std::string &cmd_prefix, const std::string &raw_response);
    void set_response_latency(unsigned long ms);     // delay before the first line (default 5)
    void set_rx_buffer_size(size_t n);               // host UART RX buffer; overflow drops bytes (default 256)
    void set_strict_syntax(bool strict);             // reject "AT+X= arg" and numeric SF in RFCFG (default off)
    void inject_p2p_packet(const std::string &hex, int rssi = -40, int snr = 10); // received in RXLRPKT mode

    /* ---- inspection ---- */
    const std::vector<std::string> &commands() const { return commands_; } // every AT line received
    const std::string &last_command() const;
    bool host_is_open() const { return host_open_; }
    uint32_t module_baud() const { return baud_; }
    Mode mode() const { return mode_; }
    LowPower lowpower() const { return lp_; }
    const std::string &band() const { return band_; }
    int data_rate() const { return dr_; }
    bool adr() const { return adr_; }
    int power() const { return power_; }
    int port() const { return port_; }
    bool joined() const { return joined_; }
    const std::string &id(const std::string &name) const;  // "DevAddr", "DevEui", "AppEui"
    const std::string &key(const std::string &name) const; // "APPKEY", "NWKSKEY", "APPSKEY"
    const std::vector<std::string> &uplinks() const { return uplinks_; } // payloads sent, "TAG:payload"
    size_t rx_overflow_bytes() const { return rx_dropped_; }               // bytes lost to a full RX buffer

    /* Called by the clock stub whenever virtual time moves. */
    void on_time(unsigned long now_ms);

private:
    struct Pending { unsigned long at; std::string bytes; };

    void reply(const std::string &line, unsigned long after_ms = 0);   // adds "\r\n"
    void process_line(const std::string &line);
    void handle(const std::string &cmd, const std::string &arg, bool has_arg);
    std::string dr_line() const;
    int max_payload() const;
    unsigned long airtime_ms(size_t bytes) const;
    void uplink(const std::string &tag, const std::string &arg, bool hex, bool confirmed);

    // UART
    uint32_t baud_, pending_baud_, host_baud_;
    bool host_open_;
    std::string line_;
    std::deque<char> rx_;          // bytes ready for the host
    std::vector<Pending> out_;     // bytes scheduled on the virtual clock
    unsigned long now_, latency_;
    size_t rx_capacity_;
    bool discard_line_;
    // low power
    LowPower lp_;
    bool awake_;
    unsigned long wake_at_;
    // LoRaWAN
    Mode mode_;
    std::string band_;
    int dr_, power_, port_;
    bool adr_, joined_;
    char class_;
    std::map<std::string, std::string> ids_, keys_;
    // faults
    bool silent_, join_ok_, ack_lost_, strict_, rx_listen_;
    size_t extra_bytes_;
    std::string override_prefix_, override_response_;
    // logs
    std::vector<std::string> commands_, uplinks_;
    size_t rx_dropped_;
};

/* The single module instance wired to Serial1. */
WioE5Sim &wioe5(void);

#endif
