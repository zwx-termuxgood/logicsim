#pragma once
// 存储器内容：分页稀疏存储（页大小 4096），与参考 MemContents 一致的语义：
// 地址位宽 2..24、数据位宽 1..32；读写按数据位宽掩码；超出范围的地址读 0、写忽略。
#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>
#include <memory>

namespace Mem {

class MemContents {
public:
    MemContents(int addrBits = 8, int dataBits = 8);
    int addrBits() const { return m_addrBits; }
    int dataBits() const { return m_dataBits; }
    qint64 size() const { return qint64(1) << m_addrBits; }
    quint32 mask() const { return m_dataBits >= 32 ? 0xFFFFFFFFu : ((1u << m_dataBits) - 1u); }

    void setDimensions(int addrBits, int dataBits);
    quint32 get(qint64 addr) const;
    void set(qint64 addr, quint32 value);
    void clear();
    void fill(qint64 start, qint64 count, quint32 value);
    // 最后一个非 0 单元的地址，全 0 则 -1
    qint64 lastOffset() const;
    quint64 revision() const { return m_rev; }

    // ---- 电路文件内的存储格式（参考 "v2.0 raw"，游程编码十六进制字）----
    QString toRaw() const;
    bool fromRaw(const QString& text);

    // ---- 十六进制/二进制文件（参考 HexFile）----
    // 保存格式描述：
    //  "v2.0 raw" / "v3.0 hex words addressed" / "v3.0 hex words plain" /
    //  "v3.0 hex bytes addressed big-endian|little-endian" / "v3.0 hex bytes plain big-endian|little-endian" /
    //  "Binary data big-endian|little-endian" / "ASCII bytes, with escapes, big-endian|little-endian"
    QByteArray saveAs(const QString& format) const;
    // format 为空时按内容自动识别；失败返回 false 并填 err
    bool loadFrom(const QByteArray& data, const QString& format, QString* err);

    static QStringList formats();

private:
    void touch() { ++m_rev; }
    int m_addrBits, m_dataBits;
    QHash<qint64, QVector<quint32>> m_pages;
    quint64 m_rev = 0;
};

} // namespace Mem
