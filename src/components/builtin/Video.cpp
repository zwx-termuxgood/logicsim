#include "components/ComponentDefinition.h"
#include "logic/memory/Stateful.h"

namespace Components {
namespace {
// RGB 视频：端口顺序取自参考 Video.java：RST CLK WE X Y DATA（参考间距 10，这里放大到 40 以便连线和显示引脚名），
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
        const int xs[6] = {0, 40, 80, 120, 160, 200};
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
