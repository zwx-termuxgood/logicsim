#include "components/ComponentDefinition.h"

namespace Components {
namespace {
// 无源蜂鸣器：端口、属性与默认值逐项对应参考 Logisim 的 Buzzer。
// 输入 0 = 频率(14 位)，1 = 使能(1 位)，2 = 音量(volWidth 位，默认 7)，3 = 占空比(8 位)。
// 位置取 Logisim 默认朝向(西)的相对元件中心的值：频率(-20,-10) 使能(-20,0) 音量(-20,10) 占空比(0,20)。
// 属性：freqUnit = Hz / dHz；waveform = sine/square/triangle/sawtooth/noise；
//       channel = 3(双声道)/1(左)/2(右)；smoothLevel 0..10；smoothWidth 1..10。
class BuzzerPassiveDefinition final : public Definition {
public:
    QString typeId() const override { return "buzzerp"; }
    Role role() const override { return Role::Led; }
    int inputCount(const QVariantMap&) const override { return 4; }
    static int volumeWidth(const QVariantMap& c) {
        const int w = c.value("volWidth", 7).toInt();
        return qBound(1, w, 32);
    }
    int inputWidth(const QVariantMap& c, int p) const override {
        switch (p) {
        case 0: return 14;
        case 1: return 1;
        case 2: return volumeWidth(c);
        default: return 8;
        }
    }
    QVariantList inputPorts(const QVariantMap& c) const override {
        QVariantList ports;
        // 引脚间距 24（与项目其它元件一致），避免圆点重叠；底座 60×72
        const double xs[4] = {-30, -30, -30, 0};
        const double ys[4] = {-24, 0, 24, 36};
        for (int i = 0; i < 4; ++i)
            ports += singlePort(*this, c, false, xs[i], ys[i], i);
        return ports;
    }
    void defaults(QVariantMap& c, const QString&) const override {
        c["bitWidth"] = 1;
        c["freqUnit"] = "Hz";
        c["volWidth"] = 7;
        c["waveform"] = "sine";
        c["channel"] = 3;
        c["smoothLevel"] = 2;
        c["smoothWidth"] = 2;
        zeroPorts(*this, c);
    }
};
}
std::unique_ptr<Definition> createBuzzerPassiveDefinition() { return std::make_unique<BuzzerPassiveDefinition>(); }
} // namespace Components
