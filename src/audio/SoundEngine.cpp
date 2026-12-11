#include "SoundEngine.h"
// 引入本类声明
#include <QAudioDevice>
// 引擎音频设备查询
#include <QAudioSink>
// Qt6 音频输出
#include <QIODevice>
// push 模式写入设备
#include <QMediaDevices>
// 默认输出设备枚举
#include <QRandomGenerator>
// 噪声波形随机数
#include <QTimer>
// 定时填充
#include <cmath>
// 三角函数与取整

#ifdef LOGICSIM_HAVE_MULTIMEDIA
// 定义输出采样率：固定 44100 Hz 单声道
static constexpr int kSampleRate = 44100;
// 定时器填充间隔（毫秒）
static constexpr int kPushIntervalMs = 20;
// 目标缓冲深度（毫秒）：低于该值时补充样本
static constexpr int kTargetBufferMs = 120;
#endif

SoundEngine& SoundEngine::instance() {
    // 函数局部静态单例
    static SoundEngine engine;
    return engine;
}

SoundEngine::SoundEngine(QObject* parent) : QObject(parent) {
#ifdef LOGICSIM_HAVE_MULTIMEDIA
    // 配置输出格式：44100 Hz / 单声道 / int16
    QAudioFormat format;
    format.setSampleRate(kSampleRate);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);
    // 取默认输出设备
    const QAudioDevice device = QMediaDevices::defaultAudioOutput();
    // 创建 sink（push 模式）
    m_sink = new QAudioSink(device, format, this);
    // 启动 push 模式拿到写入设备
    m_io = m_sink->start();
    // 定时填充混音样本
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &SoundEngine::pushSamples);
    m_timer->start(kPushIntervalMs);
#endif
}

SoundEngine::~SoundEngine() = default;

// 查询音频能力
bool SoundEngine::audioAvailable() const {
#ifdef LOGICSIM_HAVE_MULTIMEDIA
    // 编译期启用即视为可用
    return true;
#else
    // 无 Multimedia 依赖时不可用
    return false;
#endif
}

#ifdef LOGICSIM_HAVE_MULTIMEDIA
// 定义"按参考算法重新生成声道缓冲"：
// values 为 4 个周期，平滑取中间周期，重采样到 44100 Hz 整秒缓冲。
void SoundEngine::renderVoice(Voice& v) {
    // 有源蜂鸣器：固定频率方波
    double hz = v.hz;
    double vol = v.vol;
    int wf = v.wf;
    int pw = v.pw;
    int smoothLevel = v.smoothLevel;
    int smoothWidth = v.smoothWidth;
    // 有源：覆盖为固定参数
    if (v.activeKind) {
        hz = v.toneHz;
        vol = v.toneVol;
        wf = 1; // 方波
        pw = 128;
        smoothLevel = 0;
        smoothWidth = 1;
    }
    // 频率必须在可听范围内（对齐参考：20..20000）
    if (!(hz >= 20.0 && hz <= 20000.0) || vol <= 0.0) {
        // 置空缓冲表示静音
        v.buffer.clear();
        return;
    }
    // 参考采样率：ceil(44100/hz)*hz，保证整周期
    const double sampleRate = std::ceil(44100.0 / hz) * hz;
    // 单周期样本数
    const int cycle = qMax(1, int(std::lround(sampleRate / hz)));
    // 生成 4 个周期的波形值
    const int len = cycle * 4;
    QVector<double> values(len);
    // 噪声源
    QRandomGenerator& rng = *QRandomGenerator::global();
    // 逐样本生成振幅（对齐参考 BuzzerWaveform 策略）
    for (int i = 0; i < len; ++i) {
        // 时间（秒）
        const double t = i / sampleRate;
        // 相位小数
        const double frac = std::fmod(t * hz, 1.0);
        // 占空比
        const double duty = pw / 256.0;
        // 按波形选择
        switch (wf) {
        case 1:
            // 方波
            values[i] = frac < duty ? 1.0 : -1.0;
            break;
        case 2:
            // 三角：asin(sin) 折线
            values[i] = std::asin(std::sin(t * hz * 2.0 * M_PI)) * 2.0 / M_PI;
            break;
        case 3:
            // 锯齿
            values[i] = 2.0 * frac - 1.0;
            break;
        case 4:
            // 噪声
            values[i] = rng.generateDouble() * 2.0 - 1.0;
            break;
        default:
            // 正弦
            values[i] = std::sin(t * hz * 2.0 * M_PI);
            break;
        }
    }
    // 非正弦按参考平滑算法处理（保留边缘，覆盖中段）
    if (wf != 0 && smoothLevel > 0 && smoothWidth > 0) {
        // 平滑目标缓冲
        QVector<double> nsig(len, 0.0);
        // 平滑级数轮次
        for (int k = 0; k < smoothLevel; ++k) {
            // 滑动和
            double sum = 0.0;
            // 参考实现的移位与均值公式
            for (int i = 0; i < len; ++i) {
                if (i > 2 * smoothWidth) {
                    nsig[i - smoothWidth - 1] =
                        (sum - values[i - smoothWidth - 1]) / (2.0 * smoothWidth);
                    sum -= values[i - 2 * smoothWidth - 1];
                }
                sum += values[i];
            }
            // 把中段写回（保留两端原值）
            const int copyLen = len - 2 * smoothWidth;
            if (copyLen > 0)
                std::copy(nsig.constBegin() + smoothWidth, nsig.constBegin() + smoothWidth + copyLen,
                          values.begin() + smoothWidth);
        }
    }
    // 取中间周期并重复到整秒（对齐 rvalues 的构造方式）
    QVector<double> rvalues(sampleRate);
    for (int i = 0; i < sampleRate; i += cycle) {
        // 复制中间周期
        const int n = qMin(cycle, int(rvalues.size()) - i);
        std::copy(values.constBegin() + 2 * cycle,
                  values.constBegin() + 2 * cycle + n, rvalues.begin() + i);
    }
    // 重采样到 44100 Hz：线性插值，保证整秒缓冲循环无缝
    v.buffer.resize(kSampleRate);
    const double factor = double(sampleRate) / double(kSampleRate);
    // 逐样本重采样
    for (int i = 0; i < kSampleRate; ++i) {
        // 源浮点位置
        const double srcPos = i * factor;
        // 左索引
        const int i0 = int(srcPos);
        // 右索引
        const int i1 = qMin(i0 + 1, int(rvalues.size()) - 1);
        // 小数部分
        const double frac = srcPos - i0;
        // 插值
        const double s = rvalues[i0] * (1.0 - frac) + rvalues[i1] * frac;
        // 音量缩放并钳位 int16
        double scaled = std::round(s * vol);
        if (scaled > 32767.0) scaled = 32767.0;
        if (scaled < -32768.0) scaled = -32768.0;
        // 写入缓冲
        v.buffer[i] = qint16(scaled);
    }
    // 播放位置归零
    v.pos = 0;
}

// 定义"推送混音样本"：按设备可用空间补齐混合样本
void SoundEngine::pushSamples() {
    // sink 缺失直接返回
    if (!m_sink || !m_io) return;
    // 计算活跃声道数
    int active = 0;
    for (auto it = m_voices.constBegin(); it != m_voices.constEnd(); ++it)
        if (it.value().on && !it.value().buffer.isEmpty()) active++;
    // 无活跃声道：暂停输出避免无谓的零填充
    if (active == 0) {
        // 已挂起则不再处理
        if (m_sink->state() != QAudioSink::SuspendedState) m_sink->suspend();
        // 返回
        return;
    }
    // 有声道则确保运行
    if (m_sink->state() == QAudioSink::SuspendedState) m_sink->resume();
    // 目标缓冲样本数
    const int target = kSampleRate * kTargetBufferMs / 1000;
    // 每样本字节数：int16 单声道 = 2
    const int bytesPerSample = 2;
    // 当前已缓冲字节数近似 = target*2 - bytesFree 的补集
    int freeBytes = m_sink->bytesFree();
    if (freeBytes < 0) freeBytes = 0;
    // 本次要写样本数：把空闲空间填满即可
    int toWrite = freeBytes / bytesPerSample;
    // 上限一次最多 target 样本，避免偶发大 free 造成超长块
    if (toWrite > target) toWrite = target;
    // 无需填充
    if (toWrite <= 0) return;
    // 混音缓冲
    QVector<qint16> mix(toWrite);
    // 先清零
    mix.fill(0);
    // 混合每个活跃声道
    for (auto it = m_voices.begin(); it != m_voices.end(); ++it) {
        // 只混活跃且有缓冲的声道
        Voice& v = it.value();
        if (!v.on || v.buffer.isEmpty()) continue;
        // 逐样本累加
        for (int i = 0; i < toWrite; ++i) {
            // 环形读取
            const int idx = v.pos % v.buffer.size();
            // 累加
            int s = mix[i] + v.buffer[idx];
            // 钳位
            if (s > 32767) s = 32767;
            if (s < -32768) s = -32768;
            // 写回
            mix[i] = qint16(s);
            // 推进位置
            v.pos = (v.pos + 1) % v.buffer.size();
        }
    }
    // 写入设备
    m_io->write(reinterpret_cast<const char*>(mix.constData()), toWrite * bytesPerSample);
}
#endif

// 定义"同步蜂鸣器状态"：差量更新声道表
void SoundEngine::sync(const QVariantList& voices) {
#ifdef LOGICSIM_HAVE_MULTIMEDIA
    // 目标 key 集合
    QSet<QString> present;
    // 逐个声道更新
    for (const auto& vv : voices) {
        // 取状态 map
        const QVariantMap st = vv.toMap();
        // 通道键
        const QString key = st.value("key").toString();
        // 空键跳过
        if (key.isEmpty()) continue;
        // 记录存在
        present.insert(key);
        // 取或建声道
        Voice& v = m_voices[key];
        // 是否发声
        const bool on = st.value("on").toBool();
        // 判断参数是否变化
        bool paramsChanged = false;
        // 类型
        const bool activeKind = st.value("kind").toString() == "active";
        // 类型变化
        if (v.activeKind != activeKind) { v.activeKind = activeKind; paramsChanged = true; }
        // 通用开关
        if (v.on != on) { v.on = on; }
        if (activeKind) {
            // 有源：频率与音量
            const double toneHz = st.value("toneHz").toDouble();
            const double toneVol = st.value("toneVol").toDouble();
            if (v.toneHz != toneHz) { v.toneHz = toneHz; paramsChanged = true; }
            if (v.toneVol != toneVol) { v.toneVol = toneVol; paramsChanged = true; }
        } else {
            // 无源：按参考推导的参数
            const double hz = st.value("hz").toDouble();
            const double vol = st.value("vol").toDouble();
            const int pw = int(st.value("pw").toDouble());
            const int wf = st.value("wf").toInt();
            const int sl = st.value("smoothLevel").toInt();
            const int sw = st.value("smoothWidth").toInt();
            if (v.hz != hz) { v.hz = hz; paramsChanged = true; }
            if (qAbs(v.vol - vol) > 1e-6) { v.vol = vol; paramsChanged = true; }
            if (v.pw != pw) { v.pw = pw; paramsChanged = true; }
            if (v.wf != wf) { v.wf = wf; paramsChanged = true; }
            if (v.smoothLevel != sl) { v.smoothLevel = sl; paramsChanged = true; }
            if (v.smoothWidth != sw) { v.smoothWidth = sw; paramsChanged = true; }
        }
        // 发声中且参数变化：重新渲染缓冲
        if (on && (paramsChanged || v.buffer.isEmpty())) renderVoice(v);
        // 停止时清空缓冲释放内存
        if (!on) v.buffer.clear();
    }
    // 停止已消失的声道
    for (auto it = m_voices.begin(); it != m_voices.end(); ) {
        // 不在目标列表则移除
        if (!present.contains(it.key())) it = m_voices.erase(it);
        else ++it;
    }
#else
    // 无音频能力：忽略
    Q_UNUSED(voices)
#endif
}

// 定义"停止全部声道"
void SoundEngine::stopAll() {
#ifdef LOGICSIM_HAVE_MULTIMEDIA
    // 清空声道表
    m_voices.clear();
    // 挂起输出
    if (m_sink && m_sink->state() != QAudioSink::SuspendedState) m_sink->suspend();
#endif
}
