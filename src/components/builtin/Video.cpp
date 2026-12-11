#include "components/ComponentDefinition.h"
#include "logic/memory/Stateful.h"

namespace Components {
namespace {
// RGB 视频：端口顺序与位置取自参考 Video.java：RST(0,0) CLK(10,0) WE(20,0) X(40,0) Y(50,0) DATA(60,0)，
// 参考的外框 Bounds.create(-30,-bh,bw,bh)；这里把外框取整到 20，端口放在外框底边，相对中心平移。
class VideoDefinition final : public Definition {
public:
    QString typeId() const override { return "video"; }
    Role role() const override { return Role::Led; }  // 仅有输入、无输出
    int inputCount(const QVariantMap&) const override { return 6; }
    int inputWidth(const QVariantMap& c, int p) const override {
        const auto v = Stateful::videoCfg(c);
        switch (p) {
        case 3: return Stateful::videoXBits(v);
        case 4: return Stateful::videoYBits(v);
        case 5: return Stateful::videoPixelBits(v.color);
        default: return 1;
        }
    }
    QVariantList inputPorts(const QVariantMap& c) const override {
        const auto v = Stateful::videoCfg(c);
        int bw = 0, bh = 0; Stateful::videoBox(v, &bw, &bh);
        const int xs[6] = {0, 10, 20, 40, 50, 60};
        QVariantList r;
        for (int i = 0; i < 6; ++i)
            r += singlePort(*this, c, false, xs[i] + 30 - bw / 2, bh / 2, i);
        return r;
    }
    void defaults(QVariantMap& c, const QString&) const override {
        c["type"] = "video";
        Stateful::applyDefaults(c);
        zeroPorts(*this, c);
    }
};
}
std::unique_ptr<Definition> createVideoDefinition() { return std::make_unique<VideoDefinition>(); }
} // namespace Components
