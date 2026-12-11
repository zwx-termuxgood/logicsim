#pragma once

#include <QString>
#include <QVariantList>
#include <QVariantMap>

// 自定义模块库：存放在应用内部目录里的一组电路文档。
// 每个模块就是一份完整的电路 JSON（与 .json 电路文件格式相同）：
//   - 它的"主电路"决定模块的输入输出，主电路里输入/输出元件的名称就是模块的引脚名；
//   - 它包含的子电路原样存放在同一份文档里，对外不单独成为模块。
// 导出模块得到的就是这份文档本身，用本程序打开时那些子电路就是该文件的子电路。
class ModuleStore {
public:
    // dir 为空时使用 AppDataLocation/modules
    explicit ModuleStore(const QString& dir = QString());

    // 列出所有模块：{ id, name, inCount, outCount, inNames, outNames, subCount }
    QVariantList list() const;
    bool contains(const QString& id) const;
    QString name(const QString& id) const;
    // 读取模块文档；不存在返回空
    QVariantMap doc(const QString& id) const;

    // 新增一个模块，返回新 id；文档无效返回空串
    QString add(const QString& name, const QVariantMap& doc);
    // 删除一个模块
    bool remove(const QString& id);
    bool rename(const QString& id, const QString& name);
    // 导出成独立电路文件
    bool exportTo(const QString& id, const QString& path) const;
    // 把一个电路文件导入为模块；失败返回空串
    QString importFile(const QString& path);

    // 读取一个电路文件（兼容前后有杂质的 JSON），成功返回 true
    static bool readDocFile(const QString& path, QVariantMap* out);
    // 文档是否像一份电路（含 root.components）
    static bool isValidDoc(const QVariantMap& doc);
    // 文档的主电路引脚信息
    static QVariantMap pinInfo(const QVariantMap& doc);

    QString directory() const { return m_dir; }

private:
    QString indexPath() const;
    QString docPath(const QString& id) const;
    QVariantList loadIndex() const;
    bool saveIndex(const QVariantList& idx) const;
    QString m_dir;
};
