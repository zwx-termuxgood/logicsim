// 自定义模块：模块库的管理、保存/导入/导出，以及把模块载入当前电路以便放置。
#include "model/Circuit.h"

#include "io/JsonCodec.h"
#include "io/ModuleStore.h"

#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QUrl>

ModuleStore& Circuit::moduleStore() const {
    // 懒创建：只有真正用到模块功能时才建目录（单元测试不会碰用户的应用数据目录）
    auto* self = const_cast<Circuit*>(this);
    if (!self->m_moduleStore) self->m_moduleStore = std::make_shared<ModuleStore>();
    return *self->m_moduleStore;
}

QSet<QString> Circuit::hiddenSubIds() const {
    QSet<QString> out;
    for (auto it = m_moduleInst.constBegin(); it != m_moduleInst.constEnd(); ++it)
        for (const auto& v : it.value().value("subIds").toList())
            if (m_subContexts.contains(v.toString())) out.insert(v.toString());
    return out;
}

bool Circuit::isModuleInternal(const QString& subId) const { return hiddenSubIds().contains(subId); }

QVariantList Circuit::modules() const { return moduleStore().list(); }

QString Circuit::saveCurrentAsModule(const QString& name) {
    const QString id = moduleStore().add(name.trimmed(), toJson());
    if (!id.isEmpty()) emit modulesChanged();
    return id;
}

QString Circuit::importModuleFile(const QString& path) {
    const QString id = moduleStore().importFile(path);
    if (!id.isEmpty()) emit modulesChanged();
    return id;
}

int Circuit::removeModules(const QStringList& ids) {
    int n = 0;
    for (const QString& id : ids) if (moduleStore().remove(id)) ++n;
    if (n > 0) emit modulesChanged();
    return n;
}

bool Circuit::renameModule(const QString& id, const QString& name) {
    if (name.trimmed().isEmpty()) return false;
    const bool ok = moduleStore().rename(id, name.trimmed());
    if (ok) emit modulesChanged();
    return ok;
}

bool Circuit::exportModule(const QString& id, const QString& path) { return moduleStore().exportTo(id, path); }

int Circuit::exportModules(const QStringList& ids, const QString& dirPath) {
    QString dir = dirPath;
    if (dir.startsWith("file://")) dir = QUrl(dir).toLocalFile();
    QDir().mkpath(dir);
    int n = 0;
    QSet<QString> used;
    for (const QString& id : ids) {
        QString base = moduleStore().name(id);
        if (base.isEmpty()) continue;
        // 去掉文件名里不安全的字符
        for (QChar& ch : base) if (QString("\\/:*?\"<>|").contains(ch)) ch = '_';
        QString file = base, suffix;
        int k = 1;
        while (used.contains(file.toLower()) || QFileInfo::exists(dir + "/" + file + ".json")) file = base + "_" + QString::number(++k);
        used.insert(file.toLower());
        if (moduleStore().exportTo(id, dir + "/" + file + ".json")) ++n;
    }
    return n;
}

QString Circuit::ensureModule(const QString& moduleId) {
    if (m_viewOnly) return {};
    // 已载入且上下文还在：直接复用（撤销可能让上下文消失，所以要核对）
    auto it = m_moduleInst.constFind(moduleId);
    if (it != m_moduleInst.constEnd()) {
        const QString root = it.value().value("rootSubId").toString();
        if (m_subContexts.contains(root)) return root;
    }
    if (!moduleStore().contains(moduleId)) return {};
    const QVariantMap docMap = moduleStore().doc(moduleId);
    if (docMap.isEmpty()) return {};
    const QString modName = moduleStore().name(moduleId);
    JsonCodec::DecodedData dec = JsonCodec::decode(docMap);

    pushUndoAll();
    const QString prefix = moduleId + "_";
    QHash<QString, QString> subIdMap;
    subIdMap.insert(QString(), prefix + "ROOT");
    for (auto s = dec.subContexts.constBegin(); s != dec.subContexts.constEnd(); ++s)
        subIdMap.insert(s.key(), prefix + s.key());

    auto processCtx = [&](CircuitContext ctx) -> CircuitContext {
        for (int i = 0; i < ctx.components.size(); ++i) {
            QVariantMap c = ctx.components[i].toMap();
            c["id"] = prefix + c.value("id").toString();
            if (c.value("type").toString() == "sub") {
                const QString old = c.value("subId").toString();
                if (subIdMap.contains(old)) c["subId"] = subIdMap.value(old);
            }
            ctx.components[i] = c;
        }
        for (int i = 0; i < ctx.wires.size(); ++i) {
            QVariantMap w = ctx.wires[i].toMap();
            w["id"] = prefix + w.value("id").toString();
            if (w.contains("fromComp")) w["fromComp"] = prefix + w.value("fromComp").toString();
            if (w.contains("toComp")) w["toComp"] = prefix + w.value("toComp").toString();
            ctx.wires[i] = w;
        }
        ctx.compCounter = ctx.components.size();
        ctx.wireCounter = ctx.wires.size();
        return ctx;
    };

    QStringList subIds;
    const QString rootId = subIdMap.value(QString());
    m_subContexts[rootId] = processCtx(dec.root);
    m_subNames[rootId] = modName;                       // 模块实例上显示模块名
    subIds << rootId;
    for (auto s = dec.subContexts.constBegin(); s != dec.subContexts.constEnd(); ++s) {
        const QString nid = subIdMap.value(s.key());
        m_subContexts[nid] = processCtx(s.value());
        m_subNames[nid] = QString("%1（%2）").arg(dec.subNames.value(s.key(), s.key()), modName);
        subIds << nid;
    }
    QVariantMap info;
    info["rootSubId"] = rootId;
    info["subIds"] = subIds;
    info["name"] = modName;
    m_moduleInst[moduleId] = info;

    for (auto c = m_subContexts.constBegin(); c != m_subContexts.constEnd(); ++c)
        for (const auto& cv : c.value().components) {
            const QVariantMap m = cv.toMap();
            if (m.value("type").toString() == "clock" && !m_clockStates.contains(m.value("id").toString()))
                m_clockStates[m.value("id").toString()] = false;
        }
    m_ctxSubInstCache.clear();
    evaluateAll();
    emit subcircuitsChanged();
    emit editContextsChanged();
    emit changed();
    emit structureChanged();
    return rootId;
}
