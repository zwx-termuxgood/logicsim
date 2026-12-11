#include "BuzzerAudio.h"
#include "BuzzerSynth.h"

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QIODevice>
#include <QMediaDevices>
#include <QSet>
#include <cmath>
#include <cstring>

using namespace BuzzerSynth;

// 把一秒立体声 16 位缓冲无限循环地提供给 QAudioSink（拉模式）。
// 输出采样率与缓冲采样率不同（声卡不支持该采样率）时用线性插值重采样，音高不变。
class BuzzerLoopDevice : public QIODevice {
public:
    BuzzerLoopDevice(QByteArray pcm, int srcRate, int dstRate, QObject* parent = nullptr)
        : QIODevice(parent), m_pcm(std::move(pcm)), m_frames(m_pcm.size() / 4),
          m_step(double(srcRate) / double(dstRate)) {
        open(QIODevice::ReadOnly);
    }
    bool isSequential() const override { return true; }
    qint64 bytesAvailable() const override { return (1 << 20) + QIODevice::bytesAvailable(); }
protected:
    qint64 readData(char* data, qint64 maxlen) override {
        if (m_frames <= 0) { memset(data, 0, size_t(maxlen)); return maxlen; }
        const auto* src = reinterpret_cast<const qint16*>(m_pcm.constData());
        auto* dst = reinterpret_cast<qint16*>(data);
        const qint64 frames = maxlen / 4;
        for (qint64 f = 0; f < frames; ++f) {
            if (m_step == 1.0) {
                dst[2 * f] = src[2 * m_pos];
                dst[2 * f + 1] = src[2 * m_pos + 1];
                if (++m_pos >= m_frames) m_pos = 0;
            } else {
                const qint64 i0 = qint64(m_phase) % m_frames;
                const qint64 i1 = (i0 + 1) % m_frames;
                const double t = m_phase - std::floor(m_phase);
                for (int ch = 0; ch < 2; ++ch)
                    dst[2 * f + ch] = qint16(src[2 * i0 + ch] * (1 - t) + src[2 * i1 + ch] * t);
                m_phase += m_step;
                if (m_phase >= m_frames) m_phase -= m_frames;
            }
        }
        return frames * 4;
    }
    qint64 writeData(const char*, qint64) override { return -1; }
private:
    QByteArray m_pcm;
    qint64 m_frames;
    qint64 m_pos = 0;
    double m_phase = 0;
    double m_step;
};

struct BuzzerAudio::Voice {
    bool playing = false;
    bool havePrev = false;     // 是否已有上一次的输入（参考每次 propagate 都重建；这里仅在输入变化时重建）
    Params prev;
    bool prevOn = false;
    std::unique_ptr<QAudioSink> sink;
    std::unique_ptr<BuzzerLoopDevice> device;
};

BuzzerAudio::BuzzerAudio(QObject* parent) : QObject(parent) {}

BuzzerAudio::~BuzzerAudio() { stopAll(); qDeleteAll(m_voices); }

void BuzzerAudio::setMuted(bool m) {
    if (m_muted == m) return;
    m_muted = m;
    if (m) stopAll();
    emit mutedChanged();
}

void BuzzerAudio::stopVoice(Voice& v) {
    if (v.sink) { v.sink->stop(); v.sink.reset(); }
    v.device.reset();
    v.playing = false;
}

void BuzzerAudio::stopAll() {
    for (auto* v : std::as_const(m_voices)) { stopVoice(*v); v->havePrev = false; }
}

void BuzzerAudio::applyVoice(const QString& id, bool on, const Params& p) {
    Voice*& v = m_voices[id];
    if (!v) v = new Voice;
    // 输入没变化就不重建，保持连续发声
    if (v->havePrev && v->prevOn == on && v->prev == p && (!on || v->playing || !audible(p.hz)))
        return;
    v->havePrev = true; v->prevOn = on; v->prev = p;
    stopVoice(*v);
    if (!on || m_muted || !audible(p.hz)) return;
    QByteArray pcm = render(p);
    if (pcm.isEmpty()) return;

    const int srcRate = sampleRateFor(p.hz);
    QAudioFormat fmt;
    fmt.setSampleRate(srcRate);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);
    QAudioDevice dev = QMediaDevices::defaultAudioOutput();
    if (dev.isNull()) return;
    int dstRate = srcRate;
    if (!dev.isFormatSupported(fmt)) {
        dstRate = dev.preferredFormat().sampleRate();
        fmt.setSampleRate(dstRate);
        if (!dev.isFormatSupported(fmt)) return;
    }
    v->device = std::make_unique<BuzzerLoopDevice>(std::move(pcm), srcRate, dstRate);
    v->sink = std::make_unique<QAudioSink>(dev, fmt);
    v->sink->start(v->device.get());
    v->playing = true;
}

void BuzzerAudio::update(const QVariantList& sources) {
    QSet<QString> alive;
    for (const auto& cv : sources) {
        const auto c = cv.toMap();
        const QString type = c.value("type").toString();
        if (type != "buzzer" && type != "buzzerp") continue;
        const QString id = c.value("id").toString();
        alive.insert(id);
        const QVariantList in = c.value("inputPortValues").toList();
        const QVariantList conn = c.value("connectedInputs").toList();
        // 未连线的引脚视为未定义（空串）
        auto port = [&](int i) {
            return (i < conn.size() && conn[i].toBool() && i < in.size()) ? in[i].toString() : QString();
        };

        Params p_;
        bool on = false;
        if (type == "buzzer") {
            // 有源：使能为 1 即响，固定方波 50% 占空，音调与音量取自元件属性
            on = port(0) == QLatin1String("1");
            p_.hz = qBound(20, c.value("freq", 2000).toInt(), 20000);
            p_.wf = Waveform::Square;
            p_.pw = 128;
            p_.channels = 3;
            p_.smoothLevel = 0;
            p_.smoothWidth = 1;
            p_.vol = 32767.0 * qBound(0, c.value("volume", 80).toInt(), 100) / 100.0 * 0.5;
        } else {
            PassiveInput pi;
            pi.freq = port(0); pi.enable = port(1); pi.vol = port(2); pi.pw = port(3);
            pi.dHz = c.value("freqUnit").toString() == QLatin1String("dHz");
            pi.volWidth = qBound(1, c.value("volWidth", 7).toInt(), 32);
            pi.wf = waveformFromName(c.value("waveform").toString());
            pi.channels = c.value("channel", 3).toInt();
            pi.smoothLevel = c.value("smoothLevel", 2).toInt();
            pi.smoothWidth = c.value("smoothWidth", 2).toInt();
            on = paramsFromPassive(pi, &p_);
        }
        applyVoice(id, on, p_);
    }
    // 被删除的蜂鸣器：对应参考 removeComponent → stopBuzzerSound
    for (auto it = m_voices.begin(); it != m_voices.end();) {
        if (!alive.contains(it.key())) { stopVoice(*it.value()); delete it.value(); it = m_voices.erase(it); }
        else ++it;
    }
}
