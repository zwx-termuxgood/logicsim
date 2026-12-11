#pragma once

#include <QByteArray>
#include <QString>
#include <QVariantMap>
#include <functional>

// 蜂鸣器波形合成：逐字对应参考 Logisim-evolution 的 Buzzer.java（Data.threadFunc / propagate）。
// 本文件只做纯计算（不依赖 Qt Multimedia），便于单元测试；真正出声由 BuzzerAudio 完成。
namespace BuzzerSynth {

enum class Waveform { Sine, Square, Triangle, Sawtooth, Noise };

// 对应参考 Data 里的各字段。
struct Params {
    int hz = 440;              // 频率，Hz
    Waveform wf = Waveform::Sine;
    int pw = 128;              // 占空比 0..255，参与 Square：占空比 = pw / 256.0
    int channels = 3;          // 位 0 = 左声道，位 1 = 右声道
    int smoothLevel = 2;       // 平滑遍数 0..10
    int smoothWidth = 2;       // 平滑窗口 1..10
    double vol = 0.5;          // 幅度（16 位采样的倍数，满幅 32767）
    bool operator==(const Params& o) const {
        return hz == o.hz && wf == o.wf && pw == o.pw && channels == o.channels
            && smoothLevel == o.smoothLevel && smoothWidth == o.smoothWidth && vol == o.vol;
    }
    bool operator!=(const Params& o) const { return !(*this == o); }
};

// 一个无源蜂鸣器的四个引脚值与属性，对应参考 propagate 的输入。
// 引脚值是引擎里的位串（下标 0 为最高位）；空串代表"未连接/未定义"。
struct PassiveInput {
    QString freq, enable, vol, pw;
    bool dHz = false;          // 频率单位 dHz（分赫兹）：freq /= 10
    int volWidth = 7;
    Waveform wf = Waveform::Sine;
    int channels = 3;
    int smoothLevel = 2;
    int smoothWidth = 2;
};

// 引脚位串是否"完全确定"（对应 Value.isFullyDefined）：非空且只含 0/1。
bool fullyDefined(const QString& bits);
// 位串转无符号整数（对应 Value.toLongValue），不确定时返回 -1。
qint64 toLong(const QString& bits);

Waveform waveformFromName(const QString& name);

// 参考 propagate 的完整语义；返回 enable==TRUE。
bool paramsFromPassive(const PassiveInput& in, Params* out);

// 参考采样率：ceil(44100/hz)*hz，使一秒内恰好是整数个周期。
int sampleRateFor(int hz);
// 参考线程在 hz 不在 [20,20000] 时直接退出，不发声。
bool audible(int hz);

// 生成与参考完全相同的循环缓冲：16 位小端立体声，共 sampleRate 帧（1 秒）。
// 参考在参数导致数组越界（例如高频配大平滑宽度）时抛异常、线程退出，此时返回空数组表示静音。
// rng 用于 Noise 波形，缺省为 [0,1) 均匀随机数（对应 Math.random()）。
QByteArray render(const Params& p, const std::function<double()>& rng = nullptr);

} // namespace BuzzerSynth
