#pragma once

#include <QObject>
#include <QHash>
#include <QVariantList>
#include <memory>
#include "BuzzerSynth.h"

class QAudioSink;
class BuzzerLoopDevice;

// 把电路里的蜂鸣器变成真实声音：每个蜂鸣器一个音频输出，循环播放参考算法生成的一秒缓冲。
// QML 侧在仿真值变化后调用 update(components, wires)；元件被删除、使能关闭或频率越界时该蜂鸣器静音。
class BuzzerAudio : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
public:
    explicit BuzzerAudio(QObject* parent = nullptr);
    ~BuzzerAudio() override;

    bool muted() const { return m_muted; }
    void setMuted(bool m);

    // sources：Circuit::soundSources() 的结果。每项含 id、type、inputPortValues 和 connectedInputs
    // （参考里未连线的输入是未定义值，频率回退 440、音量回退 0.5、占空比回退 128）。
    Q_INVOKABLE void update(const QVariantList& sources);
    Q_INVOKABLE void stopAll();

signals:
    void mutedChanged();

private:
    struct Voice;
    void stopVoice(Voice& v);
    void applyVoice(const QString& id, bool on, const BuzzerSynth::Params& p);

    QHash<QString, Voice*> m_voices;
    bool m_muted = false;
};
