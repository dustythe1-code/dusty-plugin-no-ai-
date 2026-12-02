// Offline test renderer: render in.wav out.wav [key=value ...]
// Reads 16/24-bit PCM or 32-bit float WAV, writes 32-bit float WAV.
#include "../src/dsp/Grave808Engine.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <string>
using namespace g808;
struct Wav { int ch = 1, sr = 44100; std::vector<float> d; };
static bool readWav(const char* fn, Wav& w) {
    FILE* f = fopen(fn, "rb"); if (!f) return false;
    std::vector<unsigned char> b; unsigned char tmp[65536]; size_t n;
    while ((n = fread(tmp, 1, sizeof tmp, f)) > 0) b.insert(b.end(), tmp, tmp + n);
    fclose(f);
    size_t p = 12; int fmt = 0, bits = 0;
    while (p + 8 <= b.size()) {
        uint32_t sz = b[p+4] | b[p+5]<<8 | b[p+6]<<16 | (uint32_t)b[p+7]<<24;
        if (!memcmp(&b[p], "fmt ", 4)) { fmt = b[p+8] | b[p+9]<<8; w.ch = b[p+10] | b[p+11]<<8;
            w.sr = b[p+12] | b[p+13]<<8 | b[p+14]<<16 | b[p+15]<<24; bits = b[p+22] | b[p+23]<<8; }
        else if (!memcmp(&b[p], "data", 4)) {
            const unsigned char* q = &b[p+8]; size_t bytes = std::min<size_t>(sz, b.size() - p - 8);
            size_t bps = bits / 8, cnt = bytes / bps;
            for (size_t i = 0; i < cnt; ++i, q += bps) {
                if (fmt == 3 && bits == 32) { float v; memcpy(&v, q, 4); w.d.push_back(v); }
                else if (bits == 16) w.d.push_back((int16_t)(q[0] | q[1]<<8) / 32768.0f);
                else if (bits == 24) w.d.push_back(((int32_t)(q[0]<<8 | q[1]<<16 | (uint32_t)q[2]<<24) >> 8) / 8388608.0f);
                else return false;
            }
            return true;
        }
        p += 8 + sz + (sz & 1);
    }
    return false;
}
static void writeWav(const char* fn, const Wav& w) {
    FILE* f = fopen(fn, "wb"); uint32_t dsz = (uint32_t)(w.d.size() * 4), v;
    auto u32 = [&](uint32_t x) { fwrite(&x, 4, 1, f); }; auto u16 = [&](uint16_t x) { fwrite(&x, 2, 1, f); };
    fwrite("RIFF", 1, 4, f); u32(36 + dsz); fwrite("WAVEfmt ", 1, 8, f); u32(16); u16(3); u16(w.ch);
    u32(w.sr); u32(w.sr * w.ch * 4); u16(w.ch * 4); u16(32); fwrite("data", 1, 4, f); u32(dsz);
    (void) v; fwrite(w.d.data(), 4, w.d.size(), f); fclose(f);
}
int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "usage: render in.wav out.wav [k=v...]\n"); return 1; }
    Wav w; if (!readWav(argv[1], w)) { fprintf(stderr, "cannot read wav\n"); return 1; }
    Params p;
    for (int i = 3; i < argc; ++i) {
        std::string a = argv[i]; auto e = a.find('='); if (e == std::string::npos) continue;
        std::string k = a.substr(0, e); float v = (float) atof(a.c_str() + e + 1);
        if (k == "drive") p.driveDb = v; else if (k == "chaos") p.chaos = v; else if (k == "fat") p.fat = v;
        else if (k == "mix") p.mix = v; else if (k == "guard") p.guard = v; else if (k == "guardhz") p.guardHz = v;
        else if (k == "out") p.outDb = v; else if (k == "mood") p.mood = v; else if (k == "tone") p.toneHz = v;
        else if (k == "soften") p.soften = v; else if (k == "sub") p.subDb = v;
        else if (k[0] == 's' && k.size() > 2 && isdigit(k[1])) { int s = k[1] - '1'; std::string f = k.substr(2);
            if (f == "type") p.slot[s].type = (int) v; else if (f == "amt") p.slot[s].amt = v;
            else if (f == "tone") p.slot[s].tone = v; else if (f == "mix") p.slot[s].mix = v; }
    }
    Engine e; e.prepare(w.sr);
    size_t frames = w.d.size() / w.ch; std::vector<std::vector<float>> c(w.ch, std::vector<float>(frames));
    for (size_t i = 0; i < frames; ++i) for (int k = 0; k < w.ch; ++k) c[k][i] = w.d[i * w.ch + k];
    std::vector<float*> ptr; for (auto& v : c) ptr.push_back(v.data());
    for (size_t pos = 0; pos < frames; pos += 512) {          // block processing like a host
        size_t n = std::min<size_t>(512, frames - pos); std::vector<float*> pp;
        for (auto* q : ptr) pp.push_back(q + pos);
        e.process(pp.data(), w.ch, (int) n, p);
    }
    for (size_t i = 0; i < frames; ++i) for (int k = 0; k < w.ch; ++k) w.d[i * w.ch + k] = c[k][i];
    writeWav(argv[2], w); return 0;
}
