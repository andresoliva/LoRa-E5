/*
 * WioE5Sim implementation. See WioE5Sim.h for the model and its limits.
 * Response formats follow the LoRa-E5 AT Command Specification v1.0.
 * "VERIFY" marks text whose exact wording should be checked on a real module.
 */
#include "WioE5Sim.h"

#include <algorithm>
#include <cstdarg>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {

std::string upper(std::string s) {
    for (auto &c : s) c = (char)toupper((unsigned char)c);
    return s;
}
std::string trim(const std::string &s) {
    size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t");
    return a == std::string::npos ? "" : s.substr(a, b - a + 1);
}
bool starts_with_ci(const std::string &s, const std::string &p) {
    return s.size() >= p.size() && upper(s.substr(0, p.size())) == upper(p);
}
std::vector<std::string> split(const std::string &s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) { out.push_back(trim(cur)); cur.clear(); }
        else cur += c;
    }
    out.push_back(trim(cur));
    return out;
}
std::string unquote(const std::string &s) {
    std::string t = trim(s);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"') return t.substr(1, t.size() - 2);
    return t;
}
bool is_hex(const std::string &s) {
    if (s.empty()) return false;
    for (char c : s) if (!isxdigit((unsigned char)c)) return false;
    return true;
}
std::string strip_spaces(const std::string &s) {
    std::string o;
    for (char c : s) if (c != ' ' && c != ':') o += c;
    return o;
}
std::string colon_pairs(const std::string &hex) {
    std::string o, h = upper(hex);
    for (size_t i = 0; i < h.size(); i += 2) {
        if (i) o += ':';
        o += h.substr(i, 2);
    }
    return o;
}
std::string fmt(const char *f, ...) {
    char buf[600];
    va_list ap;
    va_start(ap, f);
    vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}

struct DrInfo { int sf; int bw; bool fsk; bool valid; };

bool us_family(const std::string &b) { return b == "US915" || b == "US915HYBRID" || b == "US915OLD"; }

DrInfo dr_info(const std::string &band, int dr) {
    if (us_family(band)) {
        if (dr >= 0 && dr <= 3) return {10 - dr, 125, false, true};
        if (dr == 4) return {8, 500, false, true};
        if (dr >= 8 && dr <= 13) return {12 - (dr - 8), 500, false, true};
        return {0, 0, false, false};
    }
    if (band == "AU915") {
        if (dr >= 0 && dr <= 5) return {12 - dr, 125, false, true};
        if (dr == 6) return {8, 500, false, true};
        if (dr >= 8 && dr <= 13) return {12 - (dr - 8), 500, false, true};
        return {0, 0, false, false};
    }
    int max_dr = (band == "KR920" || band == "CN470" || band == "CN470PREQUEL") ? 5 : 7;
    if (dr < 0 || dr > max_dr) return {0, 0, false, false};
    if (dr <= 5) return {12 - dr, 125, false, true};
    if (dr == 6) return {7, 250, false, true};
    return {0, 0, true, true};  // DR7: FSK 50 kbps
}

const char *kBands[] = {"EU434", "EU433", "EU868", "US915", "US915HYBRID", "US915OLD", "AU915",
                        "AS923", "CN470", "CN779", "KR920", "CN470PREQUEL", "STE920", "IN865", "RU864"};

}  // namespace

/* ======================================================================== */

WioE5Sim::WioE5Sim() { reset_all(); }

WioE5Sim &wioe5(void) {
    static WioE5Sim sim;
    return sim;
}

void WioE5Sim::reset_all() {
    baud_ = pending_baud_ = 9600;
    host_baud_ = 0;
    host_open_ = false;
    line_.clear();
    rx_.clear();
    out_.clear();
    now_ = 0;
    latency_ = 5;
    rx_capacity_ = 256;
    discard_line_ = false;
    lp_ = LowPower::OFF;
    awake_ = false;
    wake_at_ = 0;
    mode_ = Mode::LWOTAA;
    band_ = "EU868";
    dr_ = 0;
    power_ = 14;
    port_ = 8;
    adr_ = true;
    joined_ = false;
    class_ = 'A';
    ids_ = {{"DevAddr", "260B4E2C"}, {"DevEui", "2CF7F12032304B2F"}, {"AppEui", "8000000000000006"}};
    keys_ = {{"APPKEY", "2B7E151628AED2A6ABF7158809CF4F3C"},
             {"NWKSKEY", "2B7E151628AED2A6ABF7158809CF4F3C"},
             {"APPSKEY", "2B7E151628AED2A6ABF7158809CF4F3C"}};
    silent_ = false;
    join_ok_ = true;
    ack_lost_ = false;
    strict_ = false;
    rx_listen_ = false;
    extra_bytes_ = 0;
    override_prefix_.clear();
    override_response_.clear();
    commands_.clear();
    uplinks_.clear();
    rx_dropped_ = 0;
}

void WioE5Sim::set_module_baud(uint32_t baud) { baud_ = pending_baud_ = baud; }
void WioE5Sim::set_silent(bool s) { silent_ = s; }
void WioE5Sim::set_extra_response_bytes(size_t n) { extra_bytes_ = n; }
void WioE5Sim::set_join_result(bool ok) { join_ok_ = ok; }
void WioE5Sim::set_ack_lost(bool lost) { ack_lost_ = lost; }
void WioE5Sim::set_response_latency(unsigned long ms) { latency_ = ms; }
void WioE5Sim::set_rx_buffer_size(size_t n) { rx_capacity_ = n; }
void WioE5Sim::set_strict_syntax(bool s) { strict_ = s; }
void WioE5Sim::override_next(const std::string &p, const std::string &r) {
    override_prefix_ = p;
    override_response_ = r;
}
void WioE5Sim::inject_bytes(const std::string &b, unsigned long d) { out_.push_back({now_ + d, b}); }

void WioE5Sim::inject_p2p_packet(const std::string &hex, int rssi, int snr) {
    if (mode_ != Mode::TEST || !rx_listen_) return;  // radio not listening: packet is missed
    reply(fmt("+TEST: LEN:%u, RSSI:%d, SNR:%d", (unsigned)(hex.size() / 2), rssi, snr));
    reply("+TEST: RX \"" + upper(hex) + "\"");
}

const std::string &WioE5Sim::last_command() const {
    static const std::string none;
    return commands_.empty() ? none : commands_.back();
}
const std::string &WioE5Sim::id(const std::string &n) const {
    static const std::string none;
    auto it = ids_.find(n);
    return it == ids_.end() ? none : it->second;
}
const std::string &WioE5Sim::key(const std::string &n) const {
    static const std::string none;
    auto it = keys_.find(n);
    return it == keys_.end() ? none : it->second;
}

/* ---- UART link ---------------------------------------------------------- */

void WioE5Sim::host_begin(uint32_t baud) {
    host_baud_ = baud;
    host_open_ = true;
}
void WioE5Sim::host_end() {
    host_open_ = false;
    rx_.clear();  // Arduino cores drop unread bytes on end()
}
int WioE5Sim::host_available() { return (int)rx_.size(); }
int WioE5Sim::host_read() {
    if (rx_.empty()) return -1;
    int c = (unsigned char)rx_.front();
    rx_.pop_front();
    return c;
}
int WioE5Sim::host_peek() { return rx_.empty() ? -1 : (unsigned char)rx_.front(); }

void WioE5Sim::on_time(unsigned long now) {
    now_ = now;
    if (wake_at_ && now_ >= wake_at_) {
        wake_at_ = 0;
        if (lp_ == LowPower::SLEEP) lp_ = LowPower::OFF;
    }
    std::vector<Pending> keep;
    for (auto &p : out_) {
        if (p.at > now_) { keep.push_back(p); continue; }
        if (!host_open_ || host_baud_ != baud_) continue;  // port closed or wrong baud: lost
        for (char c : p.bytes) {
            if (rx_.size() < rx_capacity_) rx_.push_back(c);
            else rx_dropped_++;
        }
    }
    out_.swap(keep);
}

void WioE5Sim::host_write(uint8_t b) {
    if (!host_open_ || host_baud_ != baud_) return;  // framing errors on the module side
    if (lp_ == LowPower::SLEEP) {                     // any byte wakes it; rest of the line is lost
        lp_ = LowPower::OFF;
        wake_at_ = 0;
        discard_line_ = (b != '\n');
        reply("+LOWPOWER: WAKEUP");
        return;
    }
    if (b == 0xFF) {                                  // wake-up bytes for AUTOON mode
        awake_ = true;
        return;
    }
    if (b == '\r') return;
    if (b != '\n') {
        line_ += (char)b;
        return;
    }
    std::string line;
    line.swap(line_);
    if (discard_line_) { discard_line_ = false; return; }
    if (lp_ == LowPower::AUTOON && !awake_) return;  // module asleep: command never seen
    awake_ = false;
    size_t before = commands_.size();
    process_line(line);
    if (extra_bytes_ && commands_.size() > before) reply(std::string(extra_bytes_, '#'));
}

void WioE5Sim::reply(const std::string &line, unsigned long after_ms) {
    if (silent_) return;
    out_.push_back({now_ + latency_ + after_ms, line + "\r\n"});
}

/* ---- command dispatch --------------------------------------------------- */

void WioE5Sim::process_line(const std::string &raw) {
    std::string line = trim(raw);
    if (line.empty()) return;
    commands_.push_back(line);

    if (!override_prefix_.empty() && starts_with_ci(line, override_prefix_)) {
        if (!silent_) out_.push_back({now_ + latency_, override_response_});
        override_prefix_.clear();
        return;
    }
    if (line.size() > 528) { reply("+AT: ERROR(-21)"); return; }  // command too long
    if (upper(line) == "AT" || upper(line) == "AT+") { reply("+AT: OK"); return; }
    if (!starts_with_ci(line, "AT+")) { reply("+AT: ERROR(-10)"); return; }

    std::string body = line.substr(3);
    size_t eq = body.find('=');
    std::string cmd = upper(trim(body.substr(0, eq)));
    bool has_arg = eq != std::string::npos;
    std::string arg = has_arg ? body.substr(eq + 1) : "";
    if (has_arg && strict_ && !arg.empty() && arg[0] == ' ' && cmd != "UART") {
        reply("+" + cmd + ": ERROR(-11)");  // wrong format. VERIFY: is a space after '=' rejected?
        return;
    }
    handle(cmd, trim(arg), has_arg);
}

std::string WioE5Sim::dr_line() const {
    DrInfo d = dr_info(band_, dr_);
    if (d.fsk) return fmt("+DR: %s DR%d FSK 50kbps", band_.c_str(), dr_);
    return fmt("+DR: %s DR%d SF%d BW%dK", band_.c_str(), dr_, d.sf, d.bw);
}

int WioE5Sim::max_payload() const {
    if (us_family(band_)) {
        static const int t[] = {11, 53, 125, 242, 242};
        return dr_ <= 4 ? t[dr_] : 242;
    }
    if (dr_ <= 2) return 51;
    if (dr_ == 3) return 115;
    return 222;
}

unsigned long WioE5Sim::airtime_ms(size_t pl) const {
    DrInfo d = dr_info(band_, dr_);
    if (d.fsk) return (unsigned long)((pl + 13) * 8 / 50.0) + 1;
    double tsym = std::pow(2.0, d.sf) / d.bw;  // ms
    int de = (d.sf >= 11 && d.bw == 125) ? 1 : 0;
    double n = 8 + std::max(std::ceil((8.0 * pl - 4 * d.sf + 28 + 16) / (4.0 * (d.sf - 2 * de))) * 5, 0.0);
    return (unsigned long)std::ceil((12.25 + n) * tsym);
}

void WioE5Sim::uplink(const std::string &tag, const std::string &arg, bool hex, bool confirmed) {
    std::string payload = unquote(arg);
    if (hex) {
        payload = strip_spaces(payload);
        if (!payload.empty() && (!is_hex(payload) || payload.size() % 2)) {
            reply("+" + tag + ": ERROR(-1)");
            return;
        }
    }
    size_t bytes = hex ? payload.size() / 2 : payload.size();
    if (mode_ == Mode::TEST) { reply("+" + tag + ": ERROR(-12)"); return; }
    if (mode_ == Mode::LWOTAA && !joined_) { reply("+" + tag + ": Please join network first"); return; }  // VERIFY
    if ((int)bytes > max_payload()) { reply("+" + tag + ": Length error 0"); return; }                  // VERIFY

    uplinks_.push_back(tag + ":" + payload);
    unsigned long air = airtime_ms(bytes);
    reply("+" + tag + ": Start");
    if (!confirmed) {
        reply("+" + tag + ": Done", air + 2100);  // after RX1 + RX2 windows close
        return;
    }
    reply("+" + tag + ": Wait ACK", air);
    if (ack_lost_) {
        reply("+" + tag + ": Done", air + 2100);
    } else {
        reply("+" + tag + ": ACK Received", air + 1050);
        reply("+" + tag + ": RXWIN1, RSSI -45, SNR 9.0", air + 1050);
        reply("+" + tag + ": Done", air + 1100);
    }
}

void WioE5Sim::handle(const std::string &cmd, const std::string &arg, bool has_arg) {
    const std::string tag = "+" + cmd + ": ";

    if (cmd == "VER") { reply(tag + "4.0.11"); return; }
    if (cmd == "RESET") {
        reply(tag + "OK");
        baud_ = pending_baud_;  // new UART speed takes effect after reboot
        lp_ = LowPower::OFF;
        joined_ = false;
        rx_listen_ = false;
        return;
    }
    if (cmd == "FDEFAULT") {
        reply(tag + "OK");
        mode_ = Mode::LWOTAA; band_ = "EU868"; dr_ = 0; adr_ = true; power_ = 14; port_ = 8; class_ = 'A';
        joined_ = false;
        return;
    }
    if (cmd == "UART") {
        auto p = split(arg, ',');
        if (p.size() == 1 && upper(p[0]) == "BR") { reply(fmt("+UART: BR, %u", baud_)); return; }
        static const uint32_t ok[] = {9600, 14400, 19200, 38400, 57600, 76800, 115200, 230400};
        if (p.size() == 2 && upper(p[0]) == "BR") {
            uint32_t b = (uint32_t)strtoul(p[1].c_str(), nullptr, 10);
            if (std::find(std::begin(ok), std::end(ok), b) != std::end(ok)) {
                pending_baud_ = b;
                reply(fmt("+UART: BR, %u", b));
                return;
            }
        }
        reply(tag + "ERROR(-1)");
        return;
    }
    if (cmd == "LOWPOWER") {
        std::string a = upper(arg);
        if (!has_arg || a.empty()) { reply(tag + "SLEEP"); lp_ = LowPower::SLEEP; return; }
        if (a == "AUTOON") { reply(tag + "AUTOON"); lp_ = LowPower::AUTOON; return; }
        if (a == "AUTOOFF") { reply(tag + "AUTOOFF"); lp_ = LowPower::OFF; return; }
        unsigned long ms = strtoul(a.c_str(), nullptr, 10);
        if (ms > 0) {
            reply(tag + "SLEEP");
            lp_ = LowPower::SLEEP;
            reply(tag + "WAKEUP", ms);  // VERIFY: timed wake-up message
            wake_at_ = now_ + latency_ + ms;
            return;
        }
        reply(tag + "ERROR(-1)");
        return;
    }
    if (cmd == "MODE") {
        std::string a = upper(arg);
        if (!has_arg) { reply(tag + (mode_ == Mode::TEST ? "TEST" : mode_ == Mode::LWABP ? "LWABP" : "LWOTAA")); return; }
        if (a == "LWOTAA") mode_ = Mode::LWOTAA;
        else if (a == "LWABP") mode_ = Mode::LWABP;
        else if (a == "TEST") mode_ = Mode::TEST;
        else { reply(tag + "ERROR(-1)"); return; }
        rx_listen_ = false;
        reply(tag + a);
        return;
    }
    if (cmd == "ID") {
        auto p = split(arg, ',');
        auto show = [&](const std::string &n) { reply(tag + n + ", " + colon_pairs(ids_[n])); };
        if (!has_arg || arg.empty()) { show("DevAddr"); show("DevEui"); show("AppEui"); return; }
        std::string name;
        for (auto &n : {"DevAddr", "DevEui", "AppEui"}) if (upper(p[0]) == upper(n)) name = n;
        if (name.empty()) { reply(tag + "ERROR(-1)"); return; }
        if (p.size() == 1) { show(name); return; }
        std::string v = strip_spaces(unquote(p[1]));
        size_t want = name == "DevAddr" ? 8 : 16;
        if (!is_hex(v) || v.size() != want) { reply(tag + "ERROR(-1)"); return; }
        ids_[name] = upper(v);
        show(name);
        return;
    }
    if (cmd == "KEY") {
        auto p = split(arg, ',');
        std::string n = upper(p[0]);
        if (p.size() != 2 || !keys_.count(n)) { reply(tag + "ERROR(-1)"); return; }
        std::string v = strip_spaces(unquote(p[1]));
        if (!is_hex(v) || v.size() != 32) { reply(tag + "ERROR(-1)"); return; }
        keys_[n] = upper(v);
        reply(tag + n + " " + keys_[n]);  // VERIFY: key echoed in upper case
        return;
    }
    if (cmd == "DR") {
        if (!has_arg || arg.empty()) { reply(fmt("+DR: DR%d", dr_)); reply(dr_line()); return; }
        std::string a = upper(arg);
        if (isdigit((unsigned char)a[0])) {
            int dr = atoi(a.c_str());
            if (!dr_info(band_, dr).valid) { reply(tag + "ERROR(-1)"); return; }
            dr_ = dr;
            reply(fmt("+DR: DR%d", dr_));
            reply(dr_line());
            return;
        }
        if (a == "SCHEME") { reply(tag + band_); return; }
        for (auto b : kBands) {
            if (a == b) {
                band_ = b;
                if (!dr_info(band_, dr_).valid) dr_ = 0;
                reply(tag + band_);
                return;
            }
        }
        reply(tag + "ERROR(-1)");
        return;
    }
    if (cmd == "ADR") {
        std::string a = upper(arg);
        if (has_arg && a != "ON" && a != "OFF") { reply(tag + "ERROR(-1)"); return; }
        if (has_arg) adr_ = (a == "ON");
        reply(tag + (adr_ ? "ON" : "OFF"));
        return;
    }
    if (cmd == "POWER" || cmd == "PORT") {
        int &v = (cmd == "POWER") ? power_ : port_;
        if (has_arg) {
            if (arg.empty() || (!isdigit((unsigned char)arg[0]) && arg[0] != '-')) { reply(tag + "ERROR(-1)"); return; }
            int n = atoi(arg.c_str());
            if (cmd == "PORT" && (n < 1 || n > 223)) { reply(tag + "ERROR(-1)"); return; }
            if (cmd == "POWER" && (n < -1 || n > 22)) { reply(tag + "ERROR(-1)"); return; }
            v = n;
        }
        reply(fmt("%s%d", tag.c_str(), v));
        return;
    }
    if (cmd == "CH") {
        static const unsigned long eu[] = {868100000, 868300000, 868500000};
        if (!has_arg || arg.empty()) {
            reply(fmt("+CH: 3; 0,%lu,DR0,DR5; 1,%lu,DR0,DR5; 2,%lu,DR0,DR5", eu[0], eu[1], eu[2]));  // VERIFY
            return;
        }
        auto p = split(arg, ',');
        int ch = atoi(p[0].c_str());
        if (p.size() == 1) {
            if (ch >= 0 && ch < 3) reply(fmt("+CH: %d,%lu,DR0,DR5", ch, eu[ch]));
            else reply(fmt("+CH: %d", ch));
            return;
        }
        double mhz = atof(p[1].c_str());
        if (mhz == 0) { reply(fmt("+CH: %d off", ch)); return; }  // VERIFY
        int d0 = p.size() > 2 ? atoi(p[2].c_str()) : 0, d1 = p.size() > 3 ? atoi(p[3].c_str()) : d0;
        reply(fmt("+CH: %d,%lu,DR%d,DR%d", ch, (unsigned long)std::lround(mhz * 1e6), d0, d1));
        return;
    }
    if (cmd == "JOIN") {
        if (mode_ != Mode::LWOTAA) { reply(tag + "ERROR(-12)"); return; }
        if (joined_ && upper(arg) != "FORCE") { reply(tag + "Joined already"); return; }
        reply(tag + "Start");
        reply(tag + "NORMAL");
        if (join_ok_) {
            joined_ = true;  // state changes now; the messages arrive later
            reply(tag + "Network joined", 5000);
            reply(tag + "NetID 000013 DevAddr 26:01:5F:66", 5000);
            reply(tag + "Done", 5000);
        } else {
            reply(tag + "Join failed", 8000);
            reply(tag + "Done", 8000);
        }
        return;
    }
    if (cmd == "MSG") { uplink("MSG", arg, false, false); return; }
    if (cmd == "MSGHEX") { uplink("MSGHEX", arg, true, false); return; }
    if (cmd == "CMSG") { uplink("CMSG", arg, false, true); return; }
    if (cmd == "CMSGHEX") { uplink("CMSGHEX", arg, true, true); return; }
    if (cmd == "PMSG") { uplink("PMSG", arg, false, false); return; }
    if (cmd == "PMSGHEX") { uplink("PMSGHEX", arg, true, false); return; }
    if (cmd == "CLASS") {
        std::string a = upper(arg);
        if (has_arg && a != "A" && a != "B" && a != "C") { reply(tag + "ERROR(-1)"); return; }
        if (has_arg) class_ = a[0];
        reply(std::string(tag) + class_);
        return;
    }
    if (cmd == "TEST") {
        if (mode_ != Mode::TEST) { reply(tag + "ERROR(-12)"); return; }  // VERIFY
        auto p = split(arg, ',');
        std::string sub = upper(p[0]);
        if (sub == "RFCFG") {
            // AT+TEST=RFCFG,F,SF,BW,TXPR,RXPR,POW[,CRC,IQ,NET]
            if (p.size() < 7) { reply(tag + "ERROR(-1)"); return; }
            std::string sf = upper(p[2]);
            if (sf.rfind("SF", 0) != 0) {
                if (strict_) { reply(tag + "ERROR(-1)"); return; }  // VERIFY: is "7" accepted for SF7?
                sf = "SF" + sf;
            }
            double f = atof(p[1].c_str());
            unsigned long hz = f < 10000 ? (unsigned long)std::lround(f * 1e6) : (unsigned long)f;
            reply(fmt("+TEST: RFCFG F:%lu, %s, BW%sK, TXPR:%s, RXPR:%s, POW:%sdBm, CRC:%s, IQ:%s, NET:%s", hz,
                      sf.c_str(), p[3].c_str(), p[4].c_str(), p[5].c_str(), p[6].c_str(),
                      p.size() > 7 ? upper(p[7]).c_str() : "ON", p.size() > 8 ? upper(p[8]).c_str() : "OFF",
                      p.size() > 9 ? upper(p[9]).c_str() : "OFF"));
            return;
        }
        if (sub == "TXLRPKT" || sub == "TXLRSTR") {
            std::string data = p.size() > 1 ? unquote(arg.substr(arg.find(',') + 1)) : "";
            bool hex = sub == "TXLRPKT";
            if (hex && (!is_hex(strip_spaces(data)) || strip_spaces(data).size() % 2)) { reply(tag + "ERROR(-1)"); return; }
            rx_listen_ = false;
            uplinks_.push_back("TEST-" + sub + ":" + data);
            reply(tag + sub + " \"" + data + "\"");
            reply(tag + "TX DONE", airtime_ms(hex ? data.size() / 2 : data.size()));  // VERIFY wording
            return;
        }
        if (sub == "RXLRPKT") { rx_listen_ = true; reply(tag + "RXLRPKT"); return; }
        if (sub == "STOP") { rx_listen_ = false; reply(tag + "STOP"); return; }
        reply(tag + "ERROR(-1)");
        return;
    }
    // Settings the simulator only echoes
    static const char *echo[] = {"DELAY", "RXWIN1", "RXWIN2", "RETRY", "REPT", "LOG", "RXWIN1TRY"};
    for (auto e : echo) {
        if (cmd == e) { reply(tag + upper(arg)); return; }
    }
    reply(tag + "ERROR(-10)");  // unknown command
}
