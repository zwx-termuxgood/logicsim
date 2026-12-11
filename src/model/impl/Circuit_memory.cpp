// RAM / ROM / Flash / Video：内容键分配、随电路文件持久化、十六进制编辑与文件导入导出。
#include "model/Circuit.h"

#include "logic/memory/Stateful.h"

#include <QFile>

namespace {
QString keyFor(const QString& ctxId, const QString& compId) {
    return (ctxId.isEmpty() ? QStringLiteral("@root") : ctxId) + "/" + compId;
}
}

// 给每个有状态元件写入 memKey（上下文 id + 元件 id）。导入/复制后 id 变化会自动得到新键。
void Circuit::assignMemKeys() {
    auto fix = [](QVariantList& comps, const QString& ctxId) {
        for (int i = 0; i < comps.size(); ++i) {
            QVariantMap c = comps[i].toMap();
            if (!Stateful::handles(c.value("type").toString())) continue;
            const QString k = keyFor(ctxId, c.value("id").toString());
            if (c.value("memKey").toString() == k) continue;
            c["memKey"] = k;
            comps[i] = c;
        }
    };
    fix(m_root.components, QString());
    for (auto it = m_subContexts.begin(); it != m_subContexts.end(); ++it) fix(it.value().components, it.key());
}

// 把仓库里的内容写回元件 map（只对需要持久化的元件）；易失 RAM 不写入文件。
void Circuit::syncMemToComps() {
    assignMemKeys();
    auto sync = [](QVariantList& comps) {
        for (int i = 0; i < comps.size(); ++i) {
            QVariantMap c = comps[i].toMap();
            if (!Stateful::isMemory(c.value("type").toString())) continue;
            const QString key = c.value("memKey").toString();
            if (Stateful::isPersistent(c)) {
                if (!Stateful::existingContents(key)) continue;       // 从未被访问：保持文件里的原值
                c["memData"] = Stateful::dumpRaw(key);
            } else {
                if (!c.contains("memData")) continue;
                c.remove("memData");
            }
            comps[i] = c;
        }
    };
    sync(m_root.components);
    for (auto it = m_subContexts.begin(); it != m_subContexts.end(); ++it) sync(it.value().components);
}

QVariantMap Circuit::memComponent(const QString& compId, QString* key) {
    assignMemKeys();
    const int idx = indexOfComponent(compId);
    if (idx < 0) return {};
    QVariantMap c = currentCtx().components[idx].toMap();
    if (!Stateful::isMemory(c.value("type").toString())) return {};
    if (key) *key = c.value("memKey").toString();
    return c;
}

QVariantMap Circuit::memInfo(const QString& compId) {
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    if (c.isEmpty()) return {};
    auto ct = Stateful::contentsFor(key, c);
    QVariantMap r;
    r["type"] = c.value("type");
    r["addrBits"] = ct->addrBits();
    r["dataBits"] = ct->dataBits();
    r["size"] = double(ct->size());
    r["current"] = double(Stateful::currentAddress(key));
    r["persistent"] = Stateful::isPersistent(c);
    r["writable"] = c.value("type").toString() != "rom" || true;   // ROM 的内容同样可编辑（参考中 ROM 内容是属性）
    return r;
}

QVariantList Circuit::memRead(const QString& compId, double start, int count) {
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    QVariantList out;
    if (c.isEmpty()) return out;
    auto ct = Stateful::contentsFor(key, c);
    for (int i = 0; i < count; ++i) out.append(double(ct->get(qint64(start) + i)));
    return out;
}

void Circuit::memWrite(const QString& compId, double addr, double value) {
    if (m_viewOnly) return;
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    if (c.isEmpty()) return;
    Stateful::contentsFor(key, c)->set(qint64(addr), quint32(qint64(value)));
    emit memoryChanged();
    emit changed();
}

void Circuit::memClear(const QString& compId) {
    if (m_viewOnly) return;
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    if (c.isEmpty()) return;
    pushUndoAll();
    Stateful::contentsFor(key, c)->clear();
    emit memoryChanged();
    emit changed();
}

void Circuit::memFill(const QString& compId, double start, double count, double value) {
    if (m_viewOnly) return;
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    if (c.isEmpty()) return;
    pushUndoAll();
    Stateful::contentsFor(key, c)->fill(qint64(start), qint64(count), quint32(qint64(value)));
    emit memoryChanged();
    emit changed();
}

QString Circuit::memLoadFile(const QString& compId, const QString& path, const QString& format) {
    if (m_viewOnly) return "只读模式不能修改";
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    if (c.isEmpty()) return "不是存储器元件";
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return "无法打开文件: " + f.errorString();
    const QByteArray data = f.readAll();
    QString err;
    pushUndoAll();
    if (!Stateful::contentsFor(key, c)->loadFrom(data, format, &err)) return err.isEmpty() ? "载入失败" : err;
    emit memoryChanged();
    emit changed();
    return QString();
}

QString Circuit::memSaveFile(const QString& compId, const QString& path, const QString& format) {
    QString key;
    const QVariantMap c = memComponent(compId, &key);
    if (c.isEmpty()) return "不是存储器元件";
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return "无法写入文件: " + f.errorString();
    f.write(Stateful::contentsFor(key, c)->saveAs(format));
    return QString();
}

QStringList Circuit::memFormats() const { return Mem::MemContents::formats(); }

double Circuit::memRevision() const { return double(Stateful::revision()); }

// 视频光标信息（最后一次写入的坐标/颜色），供界面绘制闪烁点
QVariantMap Circuit::videoCursor(const QString& compId) {
    assignMemKeys();
    const int idx = indexOfComponent(compId);
    if (idx < 0) return {};
    const QVariantMap c = currentCtx().components[idx].toMap();
    const auto cur = Stateful::videoCursor(c.value("memKey").toString(), c);
    return QVariantMap{{"x", cur.x}, {"y", cur.y}, {"color", cur.color}};
}
