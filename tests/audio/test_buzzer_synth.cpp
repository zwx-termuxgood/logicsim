#include <QtTest>
#include "BuzzerSynth.h"

using namespace BuzzerSynth;

// 验证与参考 Buzzer.java 一致的纯计算部分：端口语义、采样率、缓冲布局与越界静音。
class TestBuzzerSynth : public QObject {
    Q_OBJECT
private slots:
    void sampleRateIsWholeCycles() {
        QCOMPARE(sampleRateFor(440), 44440);              // ceil(44100/440)=101，101*440
        QCOMPARE(sampleRateFor(441), 44100);
        QCOMPARE(sampleRateFor(20000), 60000);
    }
    void audibleRange() {
        QVERIFY(!audible(19)); QVERIFY(audible(20)); QVERIFY(audible(20000)); QVERIFY(!audible(20001));
    }
    void bitStrings() {
        QVERIFY(fullyDefined("0101")); QVERIFY(!fullyDefined("01Z1")); QVERIFY(!fullyDefined("")); QVERIFY(!fullyDefined("E"));
        QCOMPARE(toLong("0000000110111000"), qint64(440));
        QCOMPARE(toLong("01Z"), qint64(-1));
    }
    void unconnectedFallbacks() {
        PassiveInput in; in.enable = "1";             // 其余引脚为空 = 未定义
        Params p;
        QVERIFY(paramsFromPassive(in, &p));
        QCOMPARE(p.hz, 440); QCOMPARE(p.pw, 128); QCOMPARE(p.vol, 0.5);
    }
    void enableMustBeExactlyOne() {
        PassiveInput in; Params p;
        in.enable = "0"; QVERIFY(!paramsFromPassive(in, &p));
        in.enable = "Z"; QVERIFY(!paramsFromPassive(in, &p));
        in.enable = "E"; QVERIFY(!paramsFromPassive(in, &p));
    }
    void dHzDividesByTen() {
        PassiveInput in; in.enable = "1"; in.dHz = true; in.freq = "00000001000100"; // 68
        Params p; paramsFromPassive(in, &p);
        QCOMPARE(p.hz, 6);
        in.dHz = false; paramsFromPassive(in, &p);
        QCOMPARE(p.hz, 68);
    }
    void volumeScaling() {
        PassiveInput in; in.enable = "1"; in.volWidth = 7; in.vol = "1111111";
        Params p; paramsFromPassive(in, &p);
        QCOMPARE(p.vol, 32767.0);
        in.vol = "0000000"; paramsFromPassive(in, &p);
        QCOMPARE(p.vol, 0.0);
    }
    void squareBufferLayout() {
        Params p; p.hz = 441; p.wf = Waveform::Square; p.pw = 128; p.channels = 3; p.vol = 1000; p.smoothLevel = 0;
        const QByteArray b = render(p);
        QCOMPARE(b.size(), 4 * 44100);                 // 一秒 16 位立体声
        const auto* s = reinterpret_cast<const qint16*>(b.constData());
        QCOMPARE(int(s[0]), 1000);                     // 周期起点高电平
        QCOMPARE(int(s[1]), 1000);                     // 双声道
        QCOMPARE(int(s[2 * 60]), -1000);               // 过半周期后低电平
    }
    void channelMask() {
        Params p; p.hz = 441; p.wf = Waveform::Square; p.vol = 1000; p.smoothLevel = 0;
        p.channels = 1; auto b = render(p);
        auto* s = reinterpret_cast<const qint16*>(b.constData());
        QCOMPARE(int(s[0]), 1000); QCOMPARE(int(s[1]), 0);
        p.channels = 2; b = render(p);
        s = reinterpret_cast<const qint16*>(b.constData());
        QCOMPARE(int(s[0]), 0); QCOMPARE(int(s[1]), 1000);
    }
    void outOfRangeIsSilent() {
        Params p; p.hz = 19; QVERIFY(render(p).isEmpty());
        p.hz = 20001; QVERIFY(render(p).isEmpty());
    }
    void oversizedSmoothingThrowsLikeReference() {
        // 20 kHz 时一个周期仅 3 个采样，长度 12 < 2*smoothWidth(=20)，参考的 arraycopy 会抛异常，线程退出。
        Params p; p.hz = 20000; p.wf = Waveform::Square; p.smoothLevel = 1; p.smoothWidth = 10;
        QVERIFY(render(p).isEmpty());
        p.wf = Waveform::Sine;                         // 正弦不做平滑，正常发声
        QVERIFY(!render(p).isEmpty());
    }
    void sineIsPeriodic() {
        Params p; p.hz = 441; p.wf = Waveform::Sine; p.vol = 20000;
        const QByteArray b = render(p);
        const auto* s = reinterpret_cast<const qint16*>(b.constData());
        QCOMPARE(int(s[0]), 0);
        QVERIFY(qAbs(int(s[2 * 25]) - 20000) <= 1);    // 1/4 周期处峰值
        QCOMPARE(int(s[2 * 100]), int(s[0]));          // 每 100 个采样一个周期
    }
};

QTEST_APPLESS_MAIN(TestBuzzerSynth)
#include "test_buzzer_synth.moc"
