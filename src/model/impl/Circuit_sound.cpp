// 发声源收集：遍历要出声的元件（蜂鸣器），把引脚值与连线情况整理给应用层音频使用。
#include "model/Circuit.h"

#include "engine/event/EventEngine.h"
#include "logic/WireNetworkSolver.h"

#include <QSet>

namespace {
bool isSoundType(const QString& t) { return t == "buzzer" || t == "buzzerp"; }

struct Collector {
    const QHash<QString, CircuitContext>& subs;
    EventEngine* eng;      // 事件引擎存在时用它取各实例的真实输入值
    bool includeSub;
    QVariantList out;

    void run(const QVariantList& comps, const QVariantList& wires, const QString& prefix, int depth) {
        // 连线集合：真实线 + 由 ortho/bezier 推导出的虚拟线，才能准确判断引脚是否有线
        QVariantList all = wires;
        const QVariantList vw = WireNetworkSolver::generateVirtualWires(comps, wires);
        for (const auto& w : vw) all.append(w);
        QHash<QString, QVariantMap> byId;
        for (const auto& cv : comps) { const QVariantMap m = cv.toMap(); byId.insert(m.value("id").toString(), m); }
        QSet<QString> conn;
        for (const auto& wv : all) {
            const QVariantMap w = wv.toMap();
            conn.insert(w.value("toComp").toString() + ':' + QString::number(w.value("toPort").toInt()));
        }
        for (const auto& cv : comps) {
            QVariantMap c = cv.toMap();
            const QString type = c.value("type").toString();
            const QString id = c.value("id").toString();
            if (isSoundType(type)) {
                const QString qid = prefix + id;
                QVariantList vals = c.value("inputPortValues").toList();
                if (eng) {
                    const QStringList in = eng->getInputs(qid);
                    if (!in.isEmpty()) {
                        vals.clear();
                        for (const QString& v : in) vals.append(v);
                    }
                }
                if (!eng) {
                    // 迭代引擎没有按引脚保存输入值：沿连线读取驱动元件的输出值
                    QVariantList derived;
                    const int nIn = type == "buzzer" ? 1 : 4;
                    for (int i = 0; i < nIn; ++i) derived.append(QString());
                    for (const auto& wv : all) {
                        const QVariantMap w = wv.toMap();
                        if (w.value("toComp").toString() != id) continue;
                        const int tp = w.value("toPort").toInt();
                        if (tp < 0 || tp >= nIn) continue;
                        const QVariantList outs = byId.value(w.value("fromComp").toString()).value("outputPorts").toList();
                        const int fp = w.value("fromPort").toInt();
                        if (fp >= 0 && fp < outs.size()) derived[tp] = outs[fp].toString();
                    }
                    vals = derived;
                }
                QVariantList connected;
                for (int i = 0; i < 4; ++i) connected.append(conn.contains(id + ':' + QString::number(i)));
                c["id"] = qid;
                c["inputPortValues"] = vals;
                c["connectedInputs"] = connected;
                out.append(c);
            } else if (includeSub && type == "sub" && depth < 32) {
                const auto it = subs.constFind(c.value("subId").toString());
                if (it == subs.constEnd()) continue;
                run(it.value().components, it.value().wires, prefix + id + "/", depth + 1);
            }
        }
    }
};
}

QVariantList Circuit::soundSources(bool includeSub) {
    const bool editingSubAsRoot = !m_currentCtxId.isEmpty() && !m_viewOnly;
    const Context* target = editingSubAsRoot ? ctxById(m_currentCtxId) : &m_root;
    if (!target) target = &m_root;
    const bool useEngine = (m_engineType == "event") && m_eventEngine;
    Collector col{m_subContexts, useEngine ? m_eventEngine : nullptr, includeSub && useEngine, {}};
    col.run(target->components, target->wires, QString(), 0);
    return col.out;
}
