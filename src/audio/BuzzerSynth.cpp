#include "BuzzerSynth.h"

#include <QRandomGenerator>
#include <algorithm>
#include <cmath>
#include <vector>

namespace BuzzerSynth {

bool fullyDefined(const QString& bits) {
    if (bits.isEmpty()) return false;
    for (QChar c : bits)
        if (c != '0' && c != '1') return false;
    return true;
}

qint64 toLong(const QString& bits) {
    if (!fullyDefined(bits)) return -1;
    quint64 v = 0;
    for (QChar c : bits) v = (v << 1) | (c == '1' ? 1u : 0u);
    return qint64(v);
}

Waveform waveformFromName(const QString& name) {
    const QString n = name.toLower();
    if (n == "square") return Waveform::Square;
    if (n == "triangle") return Waveform::Triangle;
    if (n == "sawtooth") return Waveform::Sawtooth;
    if (n == "noise") return Waveform::Noise;
    return Waveform::Sine;
}

bool paramsFromPassive(const PassiveInput& in, Params* out) {
    // 参考：active = ENABLE == Value.TRUE（1 位且为 1）
    const bool active = in.enable == QLatin1String("1");
    Params p;
    // 参考：freq = (int) toLongValue；>=0 时按单位换算，否则 440
    qint64 freq = toLong(in.freq);
    if (freq >= 0) {
        if (in.dHz) freq /= 10;
        p.hz = int(freq);
    } else {
        p.hz = 440;
    }
    p.wf = in.wf;
    p.channels = in.channels;
    // 参考：PW 完全确定取其值，否则 128
    p.pw = fullyDefined(in.pw) ? int(toLong(in.pw)) : 128;
    p.smoothLevel = in.smoothLevel;
    p.smoothWidth = in.smoothWidth;
    // 参考：VOL 完全确定 → (vol&0xffffffff)*32767/(2^width-1)，否则 0.5
    if (fullyDefined(in.vol)) {
        const quint32 v = quint32(quint64(toLong(in.vol)) & 0xffffffffULL);
        p.vol = double(v) * 32767.0 / (std::pow(2.0, in.volWidth) - 1.0);
    } else {
        p.vol = 0.5;
    }
    *out = p;
    return active;
}

int sampleRateFor(int hz) {
    return int(std::ceil(44100.0 / hz)) * hz;
}

bool audible(int hz) { return hz >= 20 && hz <= 20000; }

namespace {
// 对应参考 BuzzerWaveform 的各 strategy.amplitude(i, hz, pw)，i 为秒。
double amplitude(Waveform wf, double i, double hz, double pw, const std::function<double()>& rng) {
    const double PI = 3.14159265358979323846;
    switch (wf) {
    case Waveform::Sine: return std::sin(i * hz * 2 * PI);
    case Waveform::Square: return std::fmod(hz * i, 1.0) < pw ? 1 : -1;
    case Waveform::Triangle: return std::asin(std::sin(i * hz * 2 * PI)) * 2 / PI;
    case Waveform::Sawtooth: return 2 * std::fmod(hz * i, 1.0) - 1;
    case Waveform::Noise: return (rng ? rng() : QRandomGenerator::global()->generateDouble()) * 2 - 1;
    }
    return 0;
}
}

QByteArray render(const Params& p, const std::function<double()>& rng) {
    if (!audible(p.hz)) return {};
    const int hz = p.hz;
    const int sampleRate = sampleRateFor(hz);
    const int cycle = std::max(1, sampleRate / hz);
    std::vector<double> values(size_t(4) * cycle);
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = amplitude(p.wf, double(i) / double(sampleRate), hz, p.pw / 256.0, rng);

    // 平滑：参考仅对非正弦且 smoothLevel>0、smoothWidth>0 执行。
    if (p.wf != Waveform::Sine && p.smoothLevel > 0 && p.smoothWidth > 0) {
        const int sw = p.smoothWidth;
        const int len = int(values.size());
        // 参考 System.arraycopy(nsig, sw, values, sw, len - 2*sw)：长度为负会抛异常，线程结束，不发声。
        if (len - 2 * sw < 0) return {};
        std::vector<double> nsig(values.size(), 0.0); // 参考中 nsig 在各遍之间保持
        for (int k = 0; k < p.smoothLevel; ++k) {
            double sum = 0.0;
            for (int i = 0; i < len; ++i) {
                if (i > 2 * sw) {
                    nsig[size_t(i - sw - 1)] = (sum - values[size_t(i - sw - 1)]) / (2 * sw);
                    sum -= values[size_t(i - 2 * sw - 1)];
                }
                sum += values[size_t(i)];
            }
            for (int j = 0; j < len - 2 * sw; ++j) values[size_t(sw + j)] = nsig[size_t(sw + j)];
        }
    }

    // 取正中间一个周期（下标 2*cycle 起）重复铺满一秒
    std::vector<double> rvalues(size_t(sampleRate), 0.0);
    for (int i = 0; i < sampleRate; i += cycle) {
        const int n = std::min(cycle, sampleRate - i);
        for (int j = 0; j < n; ++j) rvalues[size_t(i + j)] = values[size_t(2 * cycle + j)];
    }

    QByteArray buf(4 * sampleRate, 0);
    uchar* b = reinterpret_cast<uchar*>(buf.data());
    for (int i = 0, j = 0; i < buf.size(); i += 4, ++j) {
        // 参考：(short) Math.round(x) —— Math.round 为 floor(x+0.5)，再按 short 截断
        const qint64 r = qint64(std::floor(rvalues[size_t(j)] * p.vol + 0.5));
        const qint16 val = qint16(r);
        if (p.channels & 1) { b[i] = uchar(val & 0xff); b[i + 1] = uchar((val >> 8) & 0xff); }
        if (p.channels & 2) { b[i + 2] = uchar(val & 0xff); b[i + 3] = uchar((val >> 8) & 0xff); }
    }
    return buf;
}

} // namespace BuzzerSynth
