#pragma once
// 声音引擎：接收 Circuit 推送的蜂鸣器状态列表，按参考实现（Buzzer.java）的
// 波形/平滑/音量算法合成各声道样本并混音输出。
// Qt Multimedia 为可选依赖：缺失时本类退化为无操作，其余功能不受影响。

#include <QHash>
#include <QObject>
#include <QVariantList>
#include <QVector>

class QAudioSink;
class QIODevice;
class QTimer;

class SoundEngine : public QObject {
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SoundEngine)

public:
    // 全局单例：Main.qml 经 QML 单例访问，Circuit 只推送状态列表
    static SoundEngine& instance();

    // 同步蜂鸣器状态：voices 元素为
    //   { key, kind: "active", on, toneHz, toneVol }
    //   { key, kind: "passive", on, hz, vol, pw, wf, smoothLevel, smoothWidth }
    // 不在列表中的现存声道会被停止。
    Q_INVOKABLE void sync(const QVariantList& voices);

    // 停止全部声道（暂停/退出时调用）
    Q_INVOKABLE void stopAll();

    // 当前是否具备音频输出能力（编译期决定）
    Q_INVOKABLE bool audioAvailable() const;

private:
    explicit SoundEngine(QObject* parent = nullptr);
    ~SoundEngine() override;

    // 单个声道状态：参数变化时重新生成整周期缓冲
    struct Voice {
        bool on = false;
        // 无源蜂鸣器参数
        double hz = 0;
        double vol = 0;
        int pw = 128;
        int wf = 0;
        int smoothLevel = 0;
        int smoothWidth = 0;
        // 有源蜂鸣器参数
        bool activeKind = false;
        double toneHz = 2000;
        double toneVol = 16384;
        // 播放缓冲（44100 Hz 单声道 int16，恰好一秒，整周期可无缝循环）
        QVector<qint16> buffer;
        // 播放位置
        int pos = 0;
    };

    // 按当前参数重新生成声道缓冲（参考实现 threadFunc 的移植）
    void renderVoice(Voice& v);
    // 推送混音样本到音频设备
    void pushSamples();

    QHash<QString, Voice> m_voices;
    // 声道表：key 为引擎 qid（事件引擎）或 上下文/元件 id（迭代引擎）
    QAudioSink* m_sink = nullptr;
    // 音频输出（push 模式）
    QIODevice* m_io = nullptr;
    // push 模式的写入设备
    QTimer* m_timer = nullptr;
    // 定时填充定时器
};
