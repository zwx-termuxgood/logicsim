#pragma once
// RAM / ROM / Flash 共用的定义类：端口与几何取自 Stateful 中对 RamAppearance 的移植。
#include "components/ComponentDefinition.h"
#include "logic/memory/Stateful.h"

namespace Components {
class MemoryDefinition : public Definition {
public:
    explicit MemoryDefinition(QString id) : m_id(std::move(id)) {}
    QString typeId() const override { return m_id; }
    // 有状态元件按组合元件处理端口；求值由引擎转交 Stateful::propagate
    Role role() const override { return Role::Combinational; }
    int inputCount(const QVariantMap& c) const override { return Stateful::memLayout(cfg(c)).nInputs; }
    int outputCount(const QVariantMap& c) const override { return Stateful::memLayout(cfg(c)).nDout; }
    int inputWidth(const QVariantMap& c, int p) const override {
        const auto g = cfg(c); const auto L = Stateful::memLayout(g);
        if (p == L.iAddr) return g.addrBits;
        if (L.iDin >= 0 && p >= L.iDin && p < L.iDin + L.nDin) return g.dataBits;
        return 1;
    }
    int outputWidth(const QVariantMap& c, int) const override { return cfg(c).dataBits; }
    QVariantList inputPorts(const QVariantMap& c) const override {
        const auto g = cfg(c); const auto L = Stateful::memLayout(g);
        QVariantList r;
        for (int i = 0; i < L.nInputs; ++i) {
            const auto pos = Stateful::memInPos(g, L, i);
            r += singlePort(*this, c, false, pos.first, pos.second, i);
        }
        return r;
    }
    QVariantList outputPorts(const QVariantMap& c) const override {
        const auto g = cfg(c); const auto L = Stateful::memLayout(g);
        QVariantList r;
        for (int i = 0; i < L.nDout; ++i) {
            const auto pos = Stateful::memOutPos(g, L, i);
            r += singlePort(*this, c, true, pos.first, pos.second, i);
        }
        return r;
    }
    void defaults(QVariantMap& c, const QString&) const override {
        c["type"] = m_id;
        Stateful::applyDefaults(c);
        zeroPorts(*this, c);
    }
private:
    static Stateful::MemCfg cfg(const QVariantMap& c) { return Stateful::memCfg(c); }
    QString m_id;
};
} // namespace Components
