#include "components/ComponentDefinition.h"

namespace Components {
namespace {
// 有源蜂鸣器定义：内置固定频率振荡源，使能输入为 1 即发声（用户需求）。
// 与无源蜂鸣器共用声音引擎：kind=active，固定方波音调。
class ActiveBuzzerDefinition : public Definition {
public:
    QString typeId() const override { return "buzzer_active"; }
    Role role() const override { return Role::Combinational; }

    // ---- 属性默认值 ----
    void defaults(QVariantMap& c, const QString&) const override {
        // 有源蜂鸣器内置振荡频率（Hz），供声音引擎合成方波
        if (!c.contains("toneHz")) c["toneHz"] = 2000;
        // 固定音量振幅（0..32767 的一半，约 -6 dB）
        if (!c.contains("toneVol")) c["toneVol"] = 16384;
        // 单输入零输出
        zeroPorts(*this, c);
    }

    // ---- 端口：一个使能输入、零输出 ----
    int inputCount(const QVariantMap&) const override { return 1; }
    int outputCount(const QVariantMap&) const override { return 0; }
    int inputWidth(const QVariantMap&, int) const override { return 1; }
    QVariantList inputPorts(const QVariantMap&) const override {
        // 使能输入位于机身右缘中心
        return { QVariantMap{{"index", 0}, {"x", 20}, {"y", 0}, {"bitWidth", 1}} };
    }
};
}
std::unique_ptr<Definition> createActiveBuzzerDefinition() {
    return std::make_unique<ActiveBuzzerDefinition>();
}
} // namespace Components
