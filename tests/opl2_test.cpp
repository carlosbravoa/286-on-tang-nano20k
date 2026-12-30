// The AdLib (rtl/adlib.sv) against Nuked-OPL3: the same notes on both, sample by sample.
//   git clone https://github.com/nukeykt/Nuked-OPL3 ref/Nuked-OPL3
//   verilator --cc --exe --build -O3 --no-timing -Wno-fatal -Wno-lint --top-module adlib -GCLK_HZ=7159090 -Mdir build/obj_opl2 \
//     rtl/opl2/opl2_pkg.sv $(ls rtl/opl2/*.sv | grep -v _pkg) rtl/adlib.sv $PWD/tests/opl2_test.cpp $PWD/ref/Nuked-OPL3/opl3.c \
//     -CFLAGS "-O3 -I$PWD/ref/Nuked-OPL3"
//   build/obj_opl2/Vadlib [CASE]
// Registers are written on consecutive clocks. The noise drums (snare, hi-hat, cymbal) use another random
// sequence than Nuked, so only their level is compared. Also checks the timers and the reset. About half a minute.
#include "Vadlib.h"
#include "verilated.h"
extern "C" {
#include "opl3.h"
}
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
typedef std::vector<std::pair<int, std::vector<std::pair<int, int>>>> Song;     // at a sample: registers and values
static Vadlib *t; static long nsamp;
static bool tick() { t->clk = 0; t->eval(); t->clk = 1; t->eval(); nsamp += t->sample; return t->sample; }
static void wr(int r, int v) { t->wr = 1; t->a0 = 0; t->wdata = r; tick(); t->a0 = 1; t->wdata = v; tick(); t->wr = 0; }
static void restart() { delete t; t = new Vadlib; nsamp = 0; t->wr = 0; t->reset = 1; for (int i = 0; i < 100; i++) tick(); t->reset = 0; for (int i = 0; i < 135000; i++) tick(); while (!tick()); }
static std::vector<int> ours(const Song &s, int end) {
    std::vector<int> o; size_t e = 0; restart();
    while ((int)o.size() < end) {
        if (e < s.size() && s[e].first < (int)o.size()) { for (auto &w : s[e].second) wr(w.first, w.second); e++; }
        while (!tick()); o.push_back((int16_t)t->snd);
    }
    return o;
}
static std::vector<int> nuked(const Song &s, int end, long before) {
    static opl3_chip k; int16_t b[4]; std::vector<int> o; size_t e = 0;
    OPL3_Reset(&k, 49716); while (before-- > 0) OPL3_Generate4Ch(&k, b);
    while ((int)o.size() < end) {
        if (e < s.size() && s[e].first <= (int)o.size()) { for (auto &w : s[e].second) OPL3_WriteReg(&k, w.first, w.second); e++; }
        OPL3_Generate4Ch(&k, b); o.push_back(b[0]);
    }
    return o;
}
static int bad, STEP = 2, LAG = 2;
static void check(const std::string &n, const Song &s, double want, int end = 12000) {     // want: % identical; 0: the level only
    auto a = ours(s, end), b = nuked(s, end, nsamp - end + STEP); long same = 0; double ra = 0, rb = 0;     // the free counters of both in step; our core takes a write one sample sooner
    for (int i = 0; i + LAG < end; i++) { same += a[i + LAG] == b[i]; ra += double(a[i]) * a[i]; rb += double(b[i]) * b[i]; }
    double best = 100.0 * same / (end - LAG);
    double lev = rb ? 10 * log10((ra + 1e-9) / rb) : -999;
    bool ok = best >= want && fabs(lev) < (want ? 0.1 : 1.0); bad += !ok;
    printf("%-16s %6.2f%% the same, level %+.2f dB%s\n", n.c_str(), best, lev, ok ? "" : "   WRONG"); fflush(stdout);
}
struct N { int m20 = 0x21, m40 = 0x10, m60 = 0xF3, m80 = 0x45, me0 = 0, c20 = 0x21, c40 = 0, c60 = 0xF2, c80 = 0x46, ce0 = 0, c0 = 0, bd = 0, lo = 0x98, hi = 0x31, off = 7000; };
static Song note(N n) {
    return {{10, {{1, 0x20}, {0xBD, n.bd}, {0x20, n.m20}, {0x40, n.m40}, {0x60, n.m60}, {0x80, n.m80}, {0xE0, n.me0}, {0x23, n.c20}, {0x43, n.c40},
                  {0x63, n.c60}, {0x83, n.c80}, {0xE3, n.ce0}, {0xC0, n.c0}, {0xA0, n.lo}, {0xB0, n.hi}}}, {n.off, {{0xB0, n.hi & 0x1F}}}};
}
static Song drum(int key) {
    Song s = {{10, {{1, 0x20}, {0xBD, 0x20}, {0xC6, 8}, {0xC7, 0}, {0xC8, 0}, {0xA6, 0x98}, {0xB6, 9}, {0xA7, 0x20}, {0xB7, 0xA}, {0xA8, 0x57}, {0xB8, 9}}}};
    for (int o = 0x10; o < 0x16; o++) for (auto p : {std::pair<int, int>{0x20, 1}, {0x40, 4}, {0x60, 0xF5}, {0x80, 0x56}, {0xE0, 0}}) s[0].second.push_back({p.first + o, p.second});
    s.push_back({100, {{0xBD, 0x20 | key}}}); s.push_back({4000, {{0xBD, 0x20}}}); s.push_back({5000, {{0xBD, 0x20 | key}}});
    return s;
}
int main(int argc, char **argv) {
    std::string only = argc > 1 ? argv[1] : ""; if (argc > 3) { STEP = atoi(argv[2]); LAG = atoi(argv[3]); } auto C = [&](std::string n, Song s, double w, int end = 12000) { if (n.find(only) == 0) check(n, s, w, end); };
    check("note", note(N()), 99.5);
    for (int f = 1; f < 8; f++) { N n; n.c0 = f << 1 | 1; n.c40 = 63; n.m40 = 0; C("feedback" + std::to_string(f), note(n), f < 6 ? 99.5 : f == 6 ? 97 : 0); }
    for (int f = 1; f < 8; f++) { N n; n.c0 = f << 1; C("fm-feedback" + std::to_string(f), note(n), f < 6 ? 99.5 : 0); }
    for (int k = 1; k < 4; k++) { N n; n.c40 = k << 6; n.hi = 0x36; C("keylevel" + std::to_string(k), note(n), 99.5); }
    for (int w = 0; w < 4; w++) { N n; n.ce0 = w; n.me0 = 3 - w; C("wave" + std::to_string(w), note(n), 99.5); }
    for (int r : {3, 6, 9, 12, 14}) { N n; n.c60 = r << 4 | 4; n.c80 = 0x35 + r % 3; n.c20 = r & 1 ? 0x31 : 0x01; C("attack" + std::to_string(r), note(n), 99.5); }
    for (int m : {0, 3, 11, 14}) { N n; n.m20 = 0x20 | m; n.c20 = 0x20 | (m ^ 1); C("multiple" + std::to_string(m), note(n), 99.5); }
    for (int d = 0; d < 2; d++) {
        N n; n.off = 25000; n.bd = d << 7; n.c20 = 0xA1; C("tremolo" + std::to_string(d), note(n), 99, 28000);
        n.bd = d << 6; n.c20 = 0x61; C("vibrato" + std::to_string(d), note(n), 90, 28000);
    }
    C("bass-drum", drum(0x10), 0); C("tom-tom", drum(4), 0); C("snare", drum(8), 0); C("hi-hat", drum(1), 0); C("cymbal", drum(2), 0);
    // waveforms do nothing until bit 5 of register 1 is set
    { N n; auto s = note(n); auto a = ours(s, 3000); n.ce0 = 1; s = note(n); s[0].second[0].second = 0; auto b = ours(s, 3000);
      bool ok = a == b; bad += !ok; printf("waves off        %s\n", ok ? "right" : "WRONG"); }
    // timers: 80 us and 320 us steps, masks, the clearing of the flags, the usual detection
    restart(); auto st = [&](int n) { while (n) n -= tick(); return (int)t->status; };
    { wr(4, 0x60); wr(4, 0x80); int a = st(1); wr(2, 0xFF); wr(4, 0x21); int b = st(5); wr(4, 0x60); wr(4, 0x80); int c = st(1);
      wr(2, 0xF0); wr(4, 0x01); int n1 = 0; while (!(t->status & 0x40) && n1 < 200) { st(1); n1++; }
      wr(4, 0x80); wr(3, 0xFE); wr(4, 0x42); int n2 = 0; while (!(t->status & 0x20) && n2 < 200) { st(1); n2++; }
      bool ok = a == 6 && b == 0xC6 && c == 6 && n1 > 59 && n1 < 66 && n2 > 15 && n2 < 34 && !(t->status & 0x40); bad += !ok;
      printf("timers           %02X %02X %02X, %d and %d samples: %s\n", a, b, c, n1, n2, ok ? "right" : "WRONG"); }
    // a reset ends a note
    { restart(); Song s = note(N()); for (auto &w : s[0].second) wr(w.first, w.second); st(500); int m = 0; for (int i = 0; i < 200; i++) { st(1); m = std::max(m, abs((int16_t)t->snd)); }
      t->reset = 1; for (int i = 0; i < 50; i++) tick(); t->reset = 0; for (int i = 0; i < 135000; i++) tick(); int q = 0; for (int i = 0; i < 200; i++) { st(1); q = std::max(q, abs((int16_t)t->snd)); }
      bool ok = m > 1000 && q < 4; bad += !ok; printf("reset            %d then %d: %s\n", m, q, ok ? "right" : "WRONG"); }
    printf("bad %d\n", bad); return bad != 0;
}
