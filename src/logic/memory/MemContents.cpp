#include "logic/memory/MemContents.h"
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>

namespace Mem {
namespace {
constexpr int kPageBits = 12;
constexpr qint64 kPageSize = qint64(1) << kPageBits;

// 取出一行中 '#' 之前的部分
QString stripComment(const QString& line) {
    int i = line.indexOf('#');
    return i >= 0 ? line.left(i) : line;
}
bool parseHex(QString tok, quint64* out) {
    if (tok.startsWith("0x") || tok.startsWith("0X")) tok = tok.mid(2);
    if (tok.isEmpty()) return false;
    bool ok = false;
    quint64 v = tok.toULongLong(&ok, 16);
    if (out) *out = v;
    return ok;
}
// 位流：把 MSB 优先的字节序列按 wordBits 切成字
void bytesToWords(const QByteArray& bytes, int wordBits, bool little, MemContents& dst) {
    const qint64 total = qint64(bytes.size()) * 8;
    if (wordBits % 8 == 0) {
        const int bpw = wordBits / 8;
        const qint64 n = bytes.size() / bpw;
        for (qint64 w = 0; w < n && w < dst.size(); ++w) {
            quint64 v = 0;
            for (int b = 0; b < bpw; ++b) {
                const quint8 byte = quint8(bytes[w * bpw + b]);
                if (little) v |= quint64(byte) << (8 * b);
                else v = (v << 8) | byte;
            }
            dst.set(w, quint32(v));
        }
        return;
    }
    // 非 8 的倍数：按大端位流切分；小端时整串字节先反转（参考的定义）
    QByteArray src = bytes;
    if (little) std::reverse(src.begin(), src.end());
    const qint64 nWords = total / wordBits;
    for (qint64 w = 0; w < nWords; ++w) {
        quint64 v = 0;
        for (int b = 0; b < wordBits; ++b) {
            const qint64 bit = w * wordBits + b;
            const int bv = (quint8(src[bit / 8]) >> (7 - int(bit % 8))) & 1;
            v = (v << 1) | quint64(bv);
        }
        const qint64 addr = little ? (nWords - 1 - w) : w;
        if (addr < dst.size()) dst.set(addr, quint32(v));
    }
}
QByteArray wordsToBytes(const MemContents& src, qint64 count, bool little) {
    const int wb = src.dataBits();
    QByteArray out;
    if (wb % 8 == 0) {
        const int bpw = wb / 8;
        for (qint64 a = 0; a < count; ++a) {
            const quint32 v = src.get(a);
            for (int b = 0; b < bpw; ++b) {
                const int sh = little ? 8 * b : 8 * (bpw - 1 - b);
                out.append(char((v >> sh) & 0xFF));
            }
        }
        return out;
    }
    QVector<int> bits;
    for (qint64 a = 0; a < count; ++a) {
        const quint32 v = src.get(a);
        for (int b = wb - 1; b >= 0; --b) bits.append((v >> b) & 1);
    }
    while (bits.size() % 8) bits.append(0);
    for (int i = 0; i < bits.size(); i += 8) {
        int by = 0;
        for (int k = 0; k < 8; ++k) by = (by << 1) | bits[i + k];
        out.append(char(by));
    }
    if (little) std::reverse(out.begin(), out.end());
    return out;
}
QString hexN(quint64 v, int digits) {
    return QString::number(v, 16).rightJustified(digits, '0');
}
} // namespace

MemContents::MemContents(int a, int d) : m_addrBits(qBound(2, a, 24)), m_dataBits(qBound(1, d, 32)) {}

void MemContents::setDimensions(int a, int d) {
    a = qBound(2, a, 24); d = qBound(1, d, 32);
    if (a == m_addrBits && d == m_dataBits) return;
    const quint32 oldMask = mask();
    Q_UNUSED(oldMask)
    m_addrBits = a; m_dataBits = d;
    const quint32 m = mask();
    const qint64 sz = size();
    for (auto it = m_pages.begin(); it != m_pages.end();) {
        if (it.key() * kPageSize >= sz) { it = m_pages.erase(it); continue; }
        for (auto& v : it.value()) v &= m;
        ++it;
    }
    touch();
}
quint32 MemContents::get(qint64 addr) const {
    if (addr < 0 || addr >= size()) return 0;
    auto it = m_pages.constFind(addr >> kPageBits);
    if (it == m_pages.constEnd()) return 0;
    return it.value().at(int(addr & (kPageSize - 1)));
}
void MemContents::set(qint64 addr, quint32 value) {
    if (addr < 0 || addr >= size()) return;
    value &= mask();
    const qint64 page = addr >> kPageBits;
    auto it = m_pages.find(page);
    if (it == m_pages.end()) {
        if (value == 0) return;
        it = m_pages.insert(page, QVector<quint32>(int(kPageSize), 0u));
    }
    quint32& slot = it.value()[int(addr & (kPageSize - 1))];
    if (slot == value) return;
    slot = value;
    touch();
}
void MemContents::clear() {
    if (m_pages.isEmpty()) return;
    m_pages.clear();
    touch();
}
void MemContents::fill(qint64 start, qint64 count, quint32 value) {
    for (qint64 i = 0; i < count; ++i) set(start + i, value);
}
qint64 MemContents::lastOffset() const {
    qint64 best = -1;
    for (auto it = m_pages.constBegin(); it != m_pages.constEnd(); ++it) {
        for (int i = it.value().size() - 1; i >= 0; --i) {
            if (it.value().at(i)) { best = std::max(best, it.key() * kPageSize + i); break; }
        }
    }
    return best;
}

// ---- v2.0 raw：空白分隔的十六进制字，可带 "N*" 游程前缀；'#' 起注释 ----
QString MemContents::toRaw() const {
    const qint64 last = lastOffset();
    QString out = "v2.0 raw\n";
    int tokens = 0;
    qint64 a = 0;
    while (a <= last) {
        const quint32 v = get(a);
        qint64 run = 1;
        while (a + run <= last && get(a + run) == v) ++run;
        QString tok = run > 1 ? QString::number(run) + "*" + QString::number(v, 16)
                              : QString::number(v, 16);
        out += tok;
        a += run;
        if (++tokens % 8 == 0) out += '\n'; else if (a <= last) out += ' ';
    }
    if (tokens % 8 != 0) out += '\n';
    return out;
}
bool MemContents::fromRaw(const QString& text) {
    clear();
    const QStringList lines = text.split('\n');
    qint64 addr = 0;
    bool first = true;
    for (QString line : lines) {
        line = stripComment(line).trimmed();
        if (first) { first = false; if (line.startsWith("v2.0 raw")) continue; }
        if (line.isEmpty()) continue;
        for (const QString& tk : line.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
            qint64 cnt = 1;
            QString hex = tk;
            const int star = tk.indexOf('*');
            if (star > 0) {
                bool ok = false;
                cnt = tk.left(star).toLongLong(&ok, 10);
                if (!ok || cnt < 0) return false;
                hex = tk.mid(star + 1);
            }
            quint64 v = 0;
            if (!parseHex(hex, &v)) return false;
            for (qint64 i = 0; i < cnt && addr < size(); ++i) set(addr++, quint32(v));
            if (addr >= size()) return true;
        }
    }
    return true;
}

QStringList MemContents::formats() {
    return {
        "v2.0 raw",
        "v3.0 hex words addressed",
        "v3.0 hex words plain",
        "v3.0 hex bytes addressed big-endian",
        "v3.0 hex bytes addressed little-endian",
        "v3.0 hex bytes plain big-endian",
        "v3.0 hex bytes plain little-endian",
        "Binary data big-endian",
        "Binary data little-endian",
        "ASCII bytes, with escapes, big-endian",
        "ASCII bytes, with escapes, little-endian",
    };
}

QByteArray MemContents::saveAs(const QString& formatIn) const {
    QString format = formatIn.isEmpty() ? QString("v2.0 raw") : formatIn;
    const qint64 count = lastOffset() + 1;
    if (format.startsWith("v2.0 raw")) return toRaw().toUtf8();
    const bool little = format.contains("little-endian");
    if (format.startsWith("Binary")) return wordsToBytes(*this, count, little);
    if (format.startsWith("ASCII")) {
        const QByteArray raw = wordsToBytes(*this, count, little);
        QByteArray out;
        for (char ch : raw) {
            const quint8 b = quint8(ch);
            if (ch == '\\') out += "\\\\";
            else if (b == '\n') out += "\\n";
            else if (b == '\t') out += "\\t";
            else if (b == '\r') out += "\\r";
            else if (b >= 0x20 && b <= 0x7e) out.append(ch);
            else out += QString("\\x%1").arg(b, 2, 16, QChar('0')).toUtf8();
        }
        return out;
    }
    // v3.0 hex ...
    QString out = format + "\n";
    const bool words = format.contains("words");
    const bool addressed = format.contains("addressed");
    if (words) {
        const int digits = (m_dataBits + 3) / 4;
        const int perLine = 8;
        const int addrDigits = qMax(1, (m_addrBits + 3) / 4);
        for (qint64 a = 0; a < count; a += perLine) {
            if (addressed) out += hexN(quint64(a), addrDigits) + ":";
            for (qint64 i = a; i < a + perLine && i < count; ++i)
                out += (addressed || i > a ? " " : "") + hexN(get(i), digits);
            out += "\n";
        }
        return out.toUtf8();
    }
    const QByteArray bytes = wordsToBytes(*this, count, little);
    const int perLine = 16;
    for (int a = 0; a < bytes.size(); a += perLine) {
        if (addressed) out += hexN(quint64(a), qMax(4, (m_addrBits + 3) / 4)) + ": ";
        for (int i = a; i < a + perLine && i < bytes.size(); ++i) {
            out += hexN(quint8(bytes[i]), 2);
            if (addressed && i + 1 < a + perLine && i + 1 < bytes.size()) out += ' ';
        }
        out += "\n";
    }
    return out.toUtf8();
}

bool MemContents::loadFrom(const QByteArray& data, const QString& formatIn, QString* err) {
    auto fail = [&](const QString& m) { if (err) *err = m; return false; };
    QString format = formatIn;
    const QString text = QString::fromUtf8(data);
    auto firstLine = [&]() { return text.section('\n', 0, 0).trimmed(); };
    if (format.isEmpty()) {
        const QString h = firstLine();
        if (h.startsWith("v2.0 raw") || h.startsWith("v3.0 hex")) format = h;
        else {
            // 无头文件：含大量不可打印字节则视为二进制，否则当 ASCII 转义文本
            bool bin = false;
            for (char c : data) { const quint8 b = quint8(c); if (b < 0x09 || (b > 0x0d && b < 0x20) || b > 0x7e) { bin = true; break; } }
            format = bin ? "Binary data big-endian" : "ASCII bytes, with escapes, big-endian";
        }
    }
    MemContents tmp(m_addrBits, m_dataBits);
    if (format.startsWith("v2.0 raw")) {
        if (!tmp.fromRaw(text)) return fail("v2.0 raw 格式解析失败");
    } else if (format.startsWith("Binary")) {
        bytesToWords(data, m_dataBits, format.contains("little-endian"), tmp);
    } else if (format.startsWith("ASCII")) {
        QByteArray bytes;
        for (int i = 0; i < data.size(); ++i) {
            const char ch = data[i];
            if (ch != '\\') { const quint8 b = quint8(ch); if (b >= 0x20 && b <= 0x7e) bytes.append(ch); continue; }
            if (i + 1 >= data.size()) break;
            const char e = data[++i];
            switch (e) {
            case 'n': bytes.append('\n'); break;
            case 't': bytes.append('\t'); break;
            case 'r': bytes.append('\r'); break;
            case '0': bytes.append(char(0)); break;
            case '\\': bytes.append('\\'); break;
            case 'x': {
                if (i + 2 < data.size() + 0) {
                    bool ok = false; int v = QByteArray(data.mid(i + 1, 2)).toInt(&ok, 16);
                    if (ok) { bytes.append(char(v)); i += 2; }
                }
                break;
            }
            default: bytes.append(e); break;
            }
        }
        bytesToWords(bytes, m_dataBits, format.contains("little-endian"), tmp);
    } else if (format.startsWith("v3.0 hex")) {
        QStringList lines = text.split('\n');
        if (!lines.isEmpty() && lines.first().trimmed().startsWith("v3.0")) lines.removeFirst();
        const bool words = format.contains("words");
        // "v3.0 hex bytes|words" 未指明 plain/addressed 时：含 ':' 为 addressed
        bool addressed = format.contains("addressed");
        if (!addressed && !format.contains("plain")) addressed = text.contains(':');
        const bool little = format.contains("little-endian");
        QByteArray bytes; // bytes 模式累积位流
        qint64 wordAddr = 0;
        QVector<QPair<qint64, QByteArray>> segs; // 字节模式 addressed：(字节地址, 数据)
        for (QString line : lines) {
            line = stripComment(line);
            const int dbl = line.indexOf(QRegularExpression("\\s\\s"));
            QString body = line;
            qint64 baddr = -1;
            if (addressed) {
                const int colon = line.indexOf(':');
                QString a;
                if (colon >= 0) { a = line.left(colon).trimmed(); body = line.mid(colon + 1); }
                else { const QStringList p = line.trimmed().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts); if (p.isEmpty()) continue; a = p.first(); body = line.trimmed().mid(a.length()); }
                quint64 av = 0;
                if (!parseHex(a, &av)) { if (a.isEmpty()) continue; return fail("地址解析失败: " + a); }
                baddr = qint64(av);
                // 两个连续空白之后的内容忽略（xxd 的 ASCII 栏）
                const int d2 = body.trimmed().isEmpty() ? -1 : body.trimmed().indexOf(QRegularExpression("\\s\\s"));
                body = body.trimmed();
                if (d2 >= 0) body = body.left(d2);
            } else {
                Q_UNUSED(dbl)
            }
            if (words) {
                const QStringList toks = body.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
                if (addressed) wordAddr = baddr;
                for (const QString& t : toks) {
                    quint64 v = 0;
                    if (!parseHex(t, &v)) return fail("无法解析的十六进制字: " + t);
                    if (wordAddr < tmp.size()) tmp.set(wordAddr, quint32(v));
                    ++wordAddr;
                }
            } else {
                QString digits = body;
                digits.remove(QRegularExpression("\\s+"));
                digits.replace("0x", "").replace("0X", "");
                if (digits.size() % 2) digits.append('0');
                QByteArray chunk = QByteArray::fromHex(digits.toLatin1());
                if (addressed) segs.append({baddr, chunk}); else bytes += chunk;
            }
        }
        if (!words) {
            if (addressed) {
                qint64 end = 0;
                for (const auto& s : segs) end = std::max<qint64>(end, s.first + s.second.size());
                bytes = QByteArray(int(std::min<qint64>(end, qint64(1) << 28)), char(0));
                for (const auto& s : segs)
                    for (int i = 0; i < s.second.size(); ++i)
                        if (s.first + i < bytes.size()) bytes[int(s.first) + i] = s.second[i];
            }
            bytesToWords(bytes, m_dataBits, little, tmp);
        }
    } else {
        return fail("不认识的格式: " + format);
    }
    clear();
    const qint64 last = tmp.lastOffset();
    for (qint64 a = 0; a <= last; ++a) set(a, tmp.get(a));
    return true;
}

} // namespace Mem
