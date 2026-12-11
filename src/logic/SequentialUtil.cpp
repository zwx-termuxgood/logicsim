#include "SequentialUtil.h"
// 引入本工具的接口声明
#include <QRegularExpression>
// 引入正则：解析 v3.0 addressed 行的地址前缀
#include <QtGlobal>
#include <algorithm>

namespace SeqUtil {

// 定义"值串是否全定义"：不含 Z / E 即视为全定义
bool defined(const QString& bits) {
    // 空串视为未定义（无有效位）
    if (bits.isEmpty()) return false;
    // 逐字符检查
    for (const QChar& c : bits)
        if (c == 'Z' || c == 'E') return false;
    // 全部为 0/1
    return true;
}

// 定义"值串是否含错误位"
bool erroneous(const QString& bits) {
    // 含 E 即错误
    return bits.contains('E');
}

// 定义"值串转无符号整数"：非全定义按 0 处理（对齐 Value.toLongValue）
qulonglong value(const QString& bits, bool* ok) {
    // 全定义才视为有效
    bool valid = defined(bits);
    // 输出 ok 标记
    if (ok) *ok = valid;
    // 非全定义返回 0
    if (!valid) return 0;
    // 逐位累加（高位在左）
    qulonglong v = 0;
    for (const QChar& c : bits) v = (v << 1) | (c == '1' ? 1 : 0);
    // 返回数值
    return v;
}

// 定义"整数转二进制串"：右对齐，超出高位截断
QString bits(qulonglong v, int width) {
    // 位宽下限 1
    if (width < 1) width = 1;
    // 从低位往高位填
    QString s(width, '0');
    for (int i = width - 1; i >= 0; --i) {
        // 当前位
        s[i] = (v & 1) ? QChar('1') : QChar('0');
        // 右移一位
        v >>= 1;
    }
    // 返回串
    return s;
}

// 定义"稀疏存储读取"：未写入地址返回 0，再按数据位宽掩码截断
qlonglong memGet(const QVariantMap& data, qulonglong addr, qlonglong mask) {
    // 查地址对应条目；QVariantMap 键为十进制地址字符串
    const auto it = data.constFind(QString::number(addr));
    // 未写入读 0
    if (it == data.constEnd()) return 0;
    // 按掩码截断
    return it.value().toLongLong() & mask;
}

// 定义"稀疏存储写入"：值先按掩码截断再存
void memSet(QVariantMap& data, qulonglong addr, qlonglong value) {
    // 直接写入（保留 0 条目，hex 编辑器显示仍直观）
    data[QString::number(addr)] = value;
}

// 定义"存储是否为空"：所有条目均为 0 视为空
bool memEmpty(const QVariantMap& data) {
    // 遍历条目
    for (auto it = data.constBegin(); it != data.constEnd(); ++it)
        if (it.value().toLongLong() != 0) return false;
    // 全为 0
    return true;
}

// 定义"清空存储"
void memClear(QVariantMap& data) {
    // 清空稀疏表
    data.clear();
}

namespace {
// 把一个字写入指定地址（带掩码截断）
void putWord(QVariantMap& out, qulonglong addr, qulonglong w, int width) {
    // 位宽掩码
    qulonglong mask = (width >= 64) ? ~qulonglong(0)
                                    : ((qulonglong(1) << width) - 1);
    // 掩码后写入
    out[QString::number(addr)] = qlonglong(w & mask);
}

// 解析十六进制字（容忍 0x 前缀），失败返回 false
bool parseWord(const QString& token, qulonglong& out) {
    // 去掉 0x 前缀
    QString t = token;
    if (t.startsWith("0x", Qt::CaseInsensitive)) t = t.mid(2);
    // 空串失败
    if (t.isEmpty()) return false;
    // 转换（无符号 64 位）
    bool ok = false;
    out = t.toULongLong(&ok, 16);
    // 返回结果
    return ok;
}
}

// 定义"存储内容编码"：v2.0 raw 行程编码，格式对齐 HexFile.saveToString
QString encodeContents(const QVariantMap& data) {
    // 无条目输出 0（仍占一个字）
    if (data.isEmpty()) return "0";
    // 找最大地址，0..maxAddr 逐字输出（未写入地址输出 0）
    qulonglong maxAddr = 0;
    for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
        // 地址
        qulonglong a = it.key().toULongLong();
        // 记录最大
        if (a > maxAddr) maxAddr = a;
    }
    // 收集 0..maxAddr 的字值
    QVector<qulonglong> words(maxAddr + 1, 0);
    for (auto it = data.constBegin(); it != data.constEnd(); ++it) {
        // 地址越界防御（理论上不会）
        qulonglong a = it.key().toULongLong();
        if (a > maxAddr) continue;
        // 写入字值
        words[a] = qulonglong(it.value().toLongLong());
    }
    // 行程编码输出
    QString out;
    // 当前行程
    qulonglong runValue = 0;
    // 行程长度
    int runLen = 0;
    // 逐字扫描
    for (int i = 0; i < words.size(); ++i) {
        // 当前字
        qulonglong w = words[i];
        // 与当前行程相同则累计
        if (runLen > 0 && w == runValue) { runLen++; continue; }
        // 冲刷上一行程
        if (runLen == 1) out += QString("%1 ").arg(runValue, 0, 16);
        else if (runLen > 1) out += QString("%1*%2 ").arg(runLen).arg(runValue, 0, 16);
        // 开启新行程
        runValue = w;
        runLen = 1;
    }
    // 冲刷最后行程
    if (runLen == 1) out += QString("%1").arg(runValue, 0, 16);
    else if (runLen > 1) out += QString("%1*%2").arg(runLen).arg(runValue, 0, 16);
    // 返回去除首尾空白
    return out.trimmed();
}

// 定义"存储内容解码"：接受 v2.0 raw / v3.0 hex words plain / v3.0 hex words addressed
QVariantMap decodeContents(const QString& text) {
    // 委托自动识别
    return parseHexWords(text);
}

// 定义"从文本解析 hex 字序列"：按头部自动识别格式
QVariantMap parseHexWords(const QString& text, bool* ok) {
    // 默认失败
    if (ok) *ok = false;
    // 准备结果
    QVariantMap out;
    // 按行拆分（容忍 \r\n）
    QStringList lines = text.split('\n');
    // 找第一个非空行判断格式
    int start = 0;
    while (start < lines.size() && lines[start].trimmed().isEmpty()) start++;
    // 无内容失败
    if (start >= lines.size()) return out;
    // 首个非空行
    QString head = lines[start].trimmed();
    // v2.0 raw：行程编码十六进制字序列，# 之后为注释
    if (head.compare("v2.0 raw", Qt::CaseInsensitive) == 0) {
        // 拼接剩余全部内容
        QString body;
        for (int i = start + 1; i < lines.size(); ++i) {
            // 取去掉注释的行
            QString line = lines[i];
            // # 注释截断
            int hash = line.indexOf('#');
            if (hash >= 0) line = line.left(hash);
            // 累积
            body += line + ' ';
        }
        // 拆词
        const QStringList tokens = body.split(' ', Qt::SkipEmptyParts);
        // 当前地址
        qulonglong addr = 0;
        // 逐词解析
        for (const QString& token : tokens) {
            // 词允许 "count*value" 行程形式
            QString t = token;
            // 行程长度默认 1
            int count = 1;
            // 检查星号
            int star = t.indexOf('*');
            if (star >= 0) {
                // 星号前为十进制行程长度
                count = t.left(star).toInt();
                // 取星号后的值部分
                t = t.mid(star + 1);
                // 非法行程失败
                if (count < 1) return out;
            }
            // 解析字值
            qulonglong w = 0;
            if (!parseWord(t, w)) return out;
            // 写入 count 个字
            for (int k = 0; k < count; ++k) putWord(out, addr++, w, 32);
        }
        // 成功
        if (ok) *ok = true;
        // 返回
        return out;
    }
    // v3.0 hex words plain / addressed：逐词十六进制；addressed 每行以十六进制地址开头
    bool addressed = head.compare("v3.0 hex words addressed", Qt::CaseInsensitive) == 0
                     || head.compare("v3.0 hex bytes addressed", Qt::CaseInsensitive) == 0;
    bool plain = head.compare("v3.0 hex words plain", Qt::CaseInsensitive) == 0
                 || head.compare("v3.0 hex bytes plain", Qt::CaseInsensitive) == 0;
    // v3.0 族必须带头部
    if (addressed || plain) {
        // 当前写入地址
        qulonglong addr = 0;
        // 是否写入过任何字
        bool any = false;
        // 逐行处理
        for (int i = start + 1; i < lines.size(); ++i) {
            // 去注释
            QString line = lines[i];
            int hash = line.indexOf('#');
            if (hash >= 0) line = line.left(hash);
            // addressed 模式：行首地址（可带冒号）
            if (addressed) {
                // 拆词
                const QStringList row = line.split(' ', Qt::SkipEmptyParts);
                // 空行跳过
                if (row.isEmpty()) continue;
                // 首词为地址（去冒号）
                QString addrToken = row[0];
                if (addrToken.endsWith(':')) addrToken.chop(1);
                if (addrToken.startsWith("0x", Qt::CaseInsensitive)) addrToken = addrToken.mid(2);
                // 解析地址
                bool addrOk = false;
                qulonglong a = addrToken.toULongLong(&addrOk, 16);
                // 地址非法则整行跳过（容忍 xxd 的 ascii 尾部等）
                if (!addrOk) continue;
                // 更新当前地址
                addr = a;
                // 数据词逐个写入
                for (int k = 1; k < row.size(); ++k) {
                    // 解析字
                    qulonglong w = 0;
                    if (!parseWord(row[k], w)) continue;
                    // 写入
                    putWord(out, addr++, w, 32);
                    // 标记
                    any = true;
                }
                // 本行结束
                continue;
            }
            // plain 模式：所有词按顺序写入
            const QStringList row = line.split(' ', Qt::SkipEmptyParts);
            // 逐词
            for (const QString& token : row) {
                // 解析字
                qulonglong w = 0;
                if (!parseWord(token, w)) continue;
                // 写入
                putWord(out, addr++, w, 32);
                // 标记
                any = true;
            }
        }
        // 成功（空内容也算合法空镜像）
        if (ok) *ok = true;
        // 未写入任何字仍返回空 map
        return out;
    }
    // 无已知头部：按 v2.0 raw 宽松解析（容忍无头文件）
    {
        // 拼接全部内容
        QString body;
        for (int i = start; i < lines.size(); ++i) {
            // 去注释
            QString line = lines[i];
            int hash = line.indexOf('#');
            if (hash >= 0) line = line.left(hash);
            // 累积
            body += line + ' ';
        }
        // 拆词
        const QStringList tokens = body.split(' ', Qt::SkipEmptyParts);
        // 至少要有一个可解析词
        bool any = false;
        // 当前地址
        qulonglong addr = 0;
        // 逐词
        for (const QString& token : tokens) {
            // 解析行程
            QString t = token;
            int count = 1;
            int star = t.indexOf('*');
            if (star >= 0) {
                // 行程长度
                count = t.left(star).toInt();
                // 值部分
                t = t.mid(star + 1);
                // 非法行程跳过
                if (count < 1) continue;
            }
            // 解析字
            qulonglong w = 0;
            if (!parseWord(t, w)) continue;
            // 写入
            for (int k = 0; k < count; ++k) putWord(out, addr++, w, 32);
            // 标记
            any = true;
        }
        // 至少写入一词才算成功
        if (any && ok) *ok = true;
    }
    // 返回结果
    return out;
}

// 定义"时钟沿判定"：语义对齐参考实现
bool clockTick(const QString& nowBits, QString& lastClk, const QString& trigger,
               bool firstIsEdge) {
    // 当前时钟电平：1 → TRUE，否则 FALSE（Z/E 均视为非有效电平）
    const bool isTrue = (nowBits == "1");
    const bool isFalse = (nowBits == "0");
    // 上次电平："" 表示未上电（从未见过时钟）
    const QString last = lastClk;
    // 结果
    bool ret = false;
    // 上升沿触发：上次 FALSE → 本次 TRUE；未上电时按 firstIsEdge 决定
    if (trigger == "rising") {
        // 首次见到时钟的对齐规则：RAM 的 ClockState 首次不触发，Video.tick 首次触发
        if (last.isEmpty()) ret = firstIsEdge && isTrue;
        // 常规上升沿：0 → 1
        else ret = last == "0" && isTrue;
    } else if (trigger == "falling") {
        // 下降沿触发：上次 TRUE → 本次 FALSE
        ret = last == "1" && isFalse;
    } else if (trigger == "high") {
        // 高电平触发：电平有效即触发
        ret = isTrue;
    } else if (trigger == "low") {
        // 低电平触发：电平有效即触发
        ret = isFalse;
    }
    // 更新上次电平：非 0/1 值（Z/E）不更新记忆，保持上次电平
    if (isTrue) lastClk = "1";
    else if (isFalse) lastClk = "0";
    // 返回是否触发
    return ret;
}

// 定义"显示尺寸标签"：对齐 Mem.getSizeLabel
QString sizeLabel(int addrBits) {
    // 单位后缀表
    static const char* labels[] = { "", "K", "M", "G", "T", "P", "E" };
    // 折算：地址位超过 9 则减 10 并进一级单位
    int pass = 0;
    while (addrBits > 9) {
        // 进级
        pass++;
        // 减位
        addrBits -= 10;
    }
    // 地址位钳位防御
    if (addrBits < 0) addrBits = 0;
    if (addrBits > 30) addrBits = 30;
    // 尺寸 = 2^addrBits
    int size = 1 << addrBits;
    // 单位下标防御
    if (pass > 6) pass = 6;
    // 拼接
    return QString("%1%2").arg(size).arg(labels[pass]);
}

} // namespace SeqUtil
