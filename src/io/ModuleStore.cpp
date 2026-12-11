#include "ModuleStore.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QUrl>
#include <QUuid>

ModuleStore::ModuleStore(const QString& dir) : m_dir(dir) {
    if (m_dir.isEmpty())
        m_dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + "/modules";
    QDir().mkpath(m_dir);
}

QString ModuleStore::indexPath() const { return m_dir + "/index.json"; }
QString ModuleStore::docPath(const QString& id) const { return m_dir + "/" + id + ".json"; }

QVariantList ModuleStore::loadIndex() const {
    QFile f(indexPath());
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
    if (!d.isObject()) return {};
    return d.object().value("modules").toArray().toVariantList();
}

bool ModuleStore::saveIndex(const QVariantList& idx) const {
    QFile f(indexPath());
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    QJsonObject o;
    o["modules"] = QJsonArray::fromVariantList(idx);
    return f.write(QJsonDocument(o).toJson(QJsonDocument::Indented)) >= 0;
}

bool ModuleStore::isValidDoc(const QVariantMap& doc) {
    return doc.value("root").toMap().contains("components");
}

QVariantMap ModuleStore::pinInfo(const QVariantMap& doc) {
    QStringList ins, outs;
    const QVariantList comps = doc.value("root").toMap().value("components").toList();
    for (const auto& cv : comps) {
        const QVariantMap c = cv.toMap();
        const QString t = c.value("type").toString();
        const QString n = c.value("name").toString();
        if (t == "input") ins << (n.isEmpty() ? QString("IN%1").arg(ins.size() + 1) : n);
        else if (t == "output") outs << (n.isEmpty() ? QString("OUT%1").arg(outs.size() + 1) : n);
    }
    QVariantMap m;
    m["inNames"] = ins; m["outNames"] = outs;
    m["inCount"] = ins.size(); m["outCount"] = outs.size();
    m["subCount"] = doc.value("subcircuits").toList().size();
    return m;
}

QVariantList ModuleStore::list() const {
    QVariantList out;
    for (const auto& v : loadIndex()) {
        QVariantMap e = v.toMap();
        const QString id = e.value("id").toString();
        QVariantMap m = pinInfo(doc(id));
        m["id"] = id;
        m["name"] = e.value("name");
        out.append(m);
    }
    return out;
}

bool ModuleStore::contains(const QString& id) const {
    for (const auto& v : loadIndex())
        if (v.toMap().value("id").toString() == id) return true;
    return false;
}

QString ModuleStore::name(const QString& id) const {
    for (const auto& v : loadIndex()) {
        const QVariantMap e = v.toMap();
        if (e.value("id").toString() == id) return e.value("name").toString();
    }
    return {};
}

QVariantMap ModuleStore::doc(const QString& id) const {
    if (!contains(id)) return {};
    QFile f(docPath(id));
    if (!f.open(QIODevice::ReadOnly)) return {};
    const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
    return d.isObject() ? d.object().toVariantMap() : QVariantMap();
}

QString ModuleStore::add(const QString& name, const QVariantMap& doc) {
    if (!isValidDoc(doc)) return {};
    const QString id = "M" + QUuid::createUuid().toString(QUuid::Id128).left(12);
    QFile f(docPath(id));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return {};
    f.write(QJsonDocument(QJsonObject::fromVariantMap(doc)).toJson(QJsonDocument::Compact));
    f.close();
    QVariantList idx = loadIndex();
    QVariantMap e;
    e["id"] = id;
    e["name"] = name.isEmpty() ? QStringLiteral("模块") : name;
    idx.append(e);
    if (!saveIndex(idx)) { QFile::remove(docPath(id)); return {}; }
    return id;
}

bool ModuleStore::remove(const QString& id) {
    QVariantList idx = loadIndex();
    bool found = false;
    for (int i = idx.size() - 1; i >= 0; --i)
        if (idx[i].toMap().value("id").toString() == id) { idx.removeAt(i); found = true; }
    if (!found) return false;
    QFile::remove(docPath(id));
    return saveIndex(idx);
}

bool ModuleStore::rename(const QString& id, const QString& name) {
    QVariantList idx = loadIndex();
    for (auto& v : idx) {
        QVariantMap e = v.toMap();
        if (e.value("id").toString() == id) { e["name"] = name; v = e; return saveIndex(idx); }
    }
    return false;
}

static QString toLocal(const QString& path) {
    return path.startsWith("file://") ? QUrl(path).toLocalFile() : path;
}

bool ModuleStore::exportTo(const QString& id, const QString& path) const {
    const QVariantMap d = doc(id);
    if (d.isEmpty() || path.isEmpty()) return false;
    QFile f(toLocal(path));
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    const QByteArray bytes = QJsonDocument(QJsonObject::fromVariantMap(d)).toJson(QJsonDocument::Indented);
    return f.write(bytes) == bytes.size();
}

bool ModuleStore::readDocFile(const QString& path, QVariantMap* out) {
    QFile f(toLocal(path));
    if (!f.open(QIODevice::ReadOnly)) return false;
    const QByteArray data = f.readAll();
    QJsonParseError err;
    QJsonDocument d = QJsonDocument::fromJson(data, &err);
    if (err.error != QJsonParseError::NoError) {
        // 与"导入文件"一致：容忍前后杂质，取第一个完整的 JSON 对象
        const int a = data.indexOf('{');
        int depth = 0, end = -1;
        bool inStr = false, esc = false;
        for (int i = a; a >= 0 && i < data.size(); ++i) {
            const char ch = data[i];
            if (inStr) { if (esc) esc = false; else if (ch == '\\') esc = true; else if (ch == '"') inStr = false; continue; }
            if (ch == '"') inStr = true;
            else if (ch == '{') ++depth;
            else if (ch == '}' && --depth == 0) { end = i; break; }
        }
        if (end < 0) return false;
        d = QJsonDocument::fromJson(data.mid(a, end - a + 1), &err);
        if (err.error != QJsonParseError::NoError) return false;
    }
    if (!d.isObject()) return false;
    *out = d.object().toVariantMap();
    return true;
}

QString ModuleStore::importFile(const QString& path) {
    QVariantMap d;
    if (!readDocFile(path, &d) || !isValidDoc(d)) return {};
    QString base = QFileInfo(toLocal(path)).completeBaseName();
    if (base.isEmpty()) base = QStringLiteral("模块");
    return add(base, d);
}
