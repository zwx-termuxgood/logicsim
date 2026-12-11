#include "components/ComponentDefinition.h"

namespace Components {
namespace {
// 有源蜂鸣器：内部自带振荡器，使能脚为 1 就发声，为 0 静音。
// 与 Led 一样是只有输入、没有输出的"显示/发声"元件，所以复用 Role::Led 让两个引擎把它当作接收端。
// 发声参数（频率、音量）是元件自身属性，不由引脚控制；真正出声由应用层音频对象完成。
class BuzzerDefinition final : public Definition {
public:
    QString typeId() const override { return "buzzer"; }
    Role role() const override { return Role::Led; }
    int inputCount(const QVariantMap&) const override { return 1; }
    // 使能脚固定 1 位，与位宽属性无关。
    int inputWidth(const QVariantMap&, int) const override { return 1; }
    QVariantList inputPorts(const QVariantMap& c) const override {
        return singlePort(*this, c, false, -20, 0);
    }
    void defaults(QVariantMap& c, const QString&) const override {
        c["bitWidth"] = 1;
        c["freq"] = 2000;     // 有源蜂鸣器固定音调，Hz
        c["volume"] = 80;     // 音量百分比 0..100
        zeroPorts(*this, c);
    }
};
}
std::unique_ptr<Definition> createBuzzerDefinition() { return std::make_unique<BuzzerDefinition>(); }
} // namespace Components
