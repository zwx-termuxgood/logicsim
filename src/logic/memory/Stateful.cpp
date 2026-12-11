#include "logic/memory/Stateful.h"
#include <QMutex>
#include <QMutexLocker>
#include <QPainter>
#include <QHash>
#include <atomic>
#include <cmath>

#include "VideoPalettes.inc"

namespace Stateful {
namespace {

std::atomic<quint64> g_rev{1};
QMutex g_mu;

// ---------- Logisim Value 的字符串版（index 0 = MSB；字符 0/1/Z/E）----------
QString unknownV(int w) { return QString(w, 'Z'); }
QString errorV(int w)   { return QString(w, 'E'); }
QString knownV(int w, quint64 v) {
    QString s(w, '0');
    for (int i = 0; i < w; ++i) if ((v >> i) & 1u) s[w - 1 - i] = '1';
    return s;
}
bool fullyDefined(const QString& s) {
    for (QChar c : s) if (c != '0' && c != '1') return false;
    return !s.isEmpty();
}
bool hasError(const QString& s) { return s.contains('E'); }
// 与参考 toLongValue 一致：非 0/1 位按 0 处理
quint64 toLong(const QString& s) {
    quint64 v = 0;
    for (QChar c : s) v = (v << 1) | (c == '1' ? 1u : 0u);
    return v;
}
bool isTrue(const QString& s)  { return s.size() == 1 && s[0] == '1'; }
bool isFalse(const QString& s) { return s.size() == 1 && s[0] == '0'; }

QString attrStr(const QVariantMap& c, const char* k, const QString& d) {
    const QVariant v = c.value(k);
    return v.isValid() && !v.toString().isEmpty() ? v.toString() : d;
}

// 参考 ClockState.updateClock
struct ClockState {
    QString last = "0";
    bool update(const QString& now, const QString& trigger) {
        const QString old = last;
        last = now;
        if (trigger == "falling") return isTrue(old) && isFalse(now);
        if (trigger == "high")    return isTrue(now);
        if (trigger == "low")     return isFalse(now);
        return isFalse(old) && isTrue(now);
    }
};

struct MemInst {
    ClockState clk;
    qint64 current = -1;
};
struct VideoInst {
    QImage img;
    QString lastClock;      // 空 = null
    bool hasLast = false;
    int lastX = 0, lastY = 0, color = 0;
    VideoCfg cfg;
};

QHash<QString, MemInst> g_mem;
QHash<QString, std::shared_ptr<Mem::MemContents>> g_contents;
QHash<QString, VideoInst> g_video;
QHash<QString, QString> g_ramTypeOf; // memKey -> "ram"/"flash"/... 供复位用
QHash<QString, bool> g_volatileKey;

// ---------- Video 颜色模型 ----------
struct ColorModel { int bits; bool direct; int rm, gm, bm; const unsigned int* pal; int palSize; };
ColorModel colorModelOf(const QString& name) {
    if (name == "888 RGB (24 bit)")  return {24, true, 0xFF0000, 0x00FF00, 0x0000FF, nullptr, 0};
    if (name == "555 RGB (15 bit)")  return {15, true, 0x7C00, 0x03E0, 0x001F, nullptr, 0};
    if (name == "565 RGB (16 bit)")  return {16, true, 0xF800, 0x07E0, 0x001F, nullptr, 0};
    if (name == "444 RGB (12 bit)")  return {12, true, 0xF00, 0x0F0, 0x00F, nullptr, 0};
    if (name == "8-Color RGB (3 bit)") return {3, true, 0x4, 0x2, 0x1, nullptr, 0};
    if (name == "Atari 2600 (7 bit)") return {7, false, 0, 0, 0, kPal_atari, 128};
    if (name == "XTerm16 (4 bit)")   return {4, false, 0, 0, 0, kPal_xterm16, 16};
    if (name == "XTerm256 (8 bit)")  return {8, false, 0, 0, 0, kPal_xterm256, 256};
    if (name == "Grayscale (4 bit)") return {4, false, 0, 0, 0, kPal_gray4, 16};
    if (name == "VGA256 (8 bit)")    return {8, false, 0, 0, 0, kPal_vga256, 256};
    return {15, true, 0x7C00, 0x03E0, 0x001F, nullptr, 0}; // 参考：未识别回退 rgb555
}
int chan(unsigned pixel, int mask) {
    if (!mask) return 0;
    int shift = 0; while (!((mask >> shift) & 1)) ++shift;
    const int maxv = mask >> shift;
    const int c = int((pixel & unsigned(mask)) >> shift);
    if (maxv == 255) return c;
    return int(c * (255.0 / maxv) + 0.5);
}
QRgb colorRgb(const ColorModel& m, unsigned pixel) {
    if (m.direct) return qRgb(chan(pixel, m.rm), chan(pixel, m.gm), chan(pixel, m.bm));
    const unsigned v = m.pal[pixel & unsigned(m.palSize - 1)];
    return qRgb((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
}

void clearImage(QImage& img) { img.fill(Qt::black); }

VideoInst& videoState(const QString& key, const VideoCfg& cfg) {
    VideoInst& s = g_video[key];
    if (s.img.isNull() || s.img.width() != cfg.width || s.img.height() != cfg.height) {
        QImage n(cfg.width, cfg.height, QImage::Format_RGB32);
        n.fill(Qt::black);
        if (!s.img.isNull()) { QPainter p(&n); p.drawImage(0, 0, s.img); }
        s.img = n;
    }
    s.cfg = cfg;
    return s;
}

} // namespace

bool handles(const QString& t) { return t == "ram" || t == "rom" || t == "flash" || t == "video"; }
bool isMemory(const QString& t) { return t == "ram" || t == "rom" || t == "flash"; }

MemCfg memCfg(const QVariantMap& c) {
    MemCfg m;
    m.type = c.value("type").toString();
    m.addrBits = qBound(2, c.value("addrBits", 8).toInt(), 24);
    m.dataBits = qBound(1, c.value("dataBits", 8).toInt(), 32);
    const QString ln = attrStr(c, "lines", "single");
    m.lines = ln == "dual" ? 2 : ln == "quad" ? 4 : ln == "octo" ? 8 : 1;
    m.misaligned = c.value("misaligned", false).toBool();
    if (m.isRom()) { m.lineEnables = true; return m; }
    m.lineEnables = attrStr(c, "enables", "byte") == "line";
    m.trigger = attrStr(c, "trigger", "rising");
    m.controlled = attrStr(c, "dbus", "sep") == "ctrl";
    m.clearPin = c.value("clearPin", false).toBool();
    m.asyncRead = c.value("asyncRead", false).toBool();
    m.readRaw = attrStr(c, "readBehavior", "raw") != "war";
    m.nonvolatile = m.type == "flash" || attrStr(c, "ramType", "volatile") == "nonvolatile";
    m.byteEnableBus = !m.lineEnables && attrStr(c, "byteEnables", "none") == "bus" && m.sync() && m.dataBits > 8;
    if (!m.lineEnables) m.lines = 1;     // 参考：字节使能模式下只有一个数据口
    return m;
}

// 引脚间距：参考 Logisim 的 10 单位在本项目里画出的圆点(半径 6)会互相重叠、连线极难，
// 因此把参考的"纵向槽位"(每 10 单位一格)放大为 24 单位一格，与本项目其它元件的引脚间距一致。
static constexpr double kPitch = 2.4;
static int sy(int y10) { return int(y10 * kPitch + 0.5); }

MemLayout memLayout(const MemCfg& g) {
    MemLayout L;
    L.nDout = g.lineEnables ? g.lines : 1;
    L.w = 260;
    const int oneBit = g.dataBits == 1 ? 10 : 0;
    if (g.isRom()) {
        L.nDin = 0;
        L.nInputs = 1;
        L.ctrlHeight = 60;
        L.h = sy(60 + oneBit + L.nDout * 10 + 10);
        return L;
    }
    L.nDin = L.nDout;     // 仅支持分离数据总线
    L.nOE = (g.lineEnables) ? 0 : 1;
    L.nWE = 1;
    L.nClk = (!g.sync() && !g.lineEnables) ? 0 : 1;
    L.nLE = (g.lineEnables && g.lines > 1) ? g.lines : 0;
    L.nBE = g.byteEnableBus ? ((g.dataBits + 7) >> 3) : 0;
    L.nClr = g.clearPin ? 1 : 0;
    int idx = 1;
    L.iAddr = 0;
    L.iDin = idx; idx += L.nDin;
    if (L.nOE) { L.iOE = idx; idx += 1; }
    L.iWE = idx++;
    if (L.nClk) { L.iClk = idx; idx += 1; }
    if (L.nLE) { L.iLE = idx; idx += L.nLE; }
    if (L.nBE) { L.iBE = idx; idx += L.nBE; }
    if (L.nClr) { L.iClr = idx; idx += 1; }
    L.nInputs = idx;
    int ctrl = 60;
    if (g.lineEnables) ctrl += 30 + L.nLE * 10;
    else { ctrl += 20; if (g.sync()) ctrl += 10; ctrl += L.nBE * 10; }
    L.ctrlHeight = ctrl;
    L.h = sy(ctrl + oneBit + L.nDin * 10 + 10);
    return L;
}

QPair<int,int> memInPos(const MemCfg& g, const MemLayout& L, int i) {
    // 先得到相对左上角的坐标（纵向按 10 单位的槽位），再放大并平移到元件中心
    int x = 0, y = 0;
    if (i == L.iAddr) { x = 0; y = 10; }
    else if (L.iDin >= 0 && i >= L.iDin && i < L.iDin + L.nDin) {
        y = L.ctrlHeight + (g.dataBits == 1 ? 10 : 0) + (i - L.iDin) * 10;
    }
    else if (i == L.iOE) y = 60;
    else if (i == L.iWE) y = 50;
    else if (i == L.iClk) y = 70 + L.nLE * 10 + L.nBE * 10;
    else if (L.iLE >= 0 && i >= L.iLE && i < L.iLE + L.nLE) y = 70 + (i - L.iLE) * 10;
    else if (L.iBE >= 0 && i >= L.iBE && i < L.iBE + L.nBE) y = 70 + (L.nBE - (i - L.iBE) - 1) * 10;
    else if (i == L.iClr) { x = 60; y = 0; }
    return { x - L.w / 2, sy(y) - L.h / 2 };
}
QPair<int,int> memOutPos(const MemCfg& g, const MemLayout& L, int line) {
    const int y = L.ctrlHeight + (g.dataBits == 1 ? 10 : 0) + line * 10;
    return { L.w - L.w / 2, sy(y) - L.h / 2 };
}

// ---------- Video 配置 ----------
QStringList videoColorModels() {
    return {"888 RGB (24 bit)", "555 RGB (15 bit)", "565 RGB (16 bit)", "444 RGB (12 bit)",
            "8-Color RGB (3 bit)", "Atari 2600 (7 bit)", "XTerm16 (4 bit)", "XTerm256 (8 bit)",
            "Grayscale (4 bit)", "VGA256 (8 bit)"};
}
VideoCfg videoCfg(const QVariantMap& c) {
    VideoCfg v;
    v.color = attrStr(c, "color", v.color);
    v.reset = attrStr(c, "reset", v.reset);
    v.cursor = attrStr(c, "cursor", v.cursor);
    v.width = qBound(2, c.value("width", 128).toInt(), 4096);
    v.height = qBound(2, c.value("height", 128).toInt(), 4096);
    v.scale = qBound(1, c.value("scale", 2).toInt(), 8);
    return v;
}
int videoPixelBits(const QString& m) { return colorModelOf(m).bits; }
static int bitsFor(int n) { int b = 0; int x = n - 1; while (x > 0) { ++b; x >>= 1; } return b; } // 32-nlz(n-1)
int videoXBits(const VideoCfg& v) { return qMax(1, bitsFor(v.width)); }
int videoYBits(const VideoCfg& v) { return qMax(1, bitsFor(v.height)); }
void videoBox(const VideoCfg& v, int* w, int* h) {
    // 引脚在底边，间距 40；外框至少容纳 6 个引脚，底部多留一行放引脚名
    const int bw = qMax(v.scale * v.width + 14, 260);
    const int bh = qMax(v.scale * v.height + 14 + 26, 60);
    if (w) *w = (bw + 19) / 20 * 20;
    if (h) *h = (bh + 19) / 20 * 20;
}

void applyDefaults(QVariantMap& c) {
    const QString t = c.value("type").toString();
    if (t == "video") {
        c["color"] = "888 RGB (24 bit)"; c["reset"] = "Asynchronous"; c["cursor"] = "Blinking Dot";
        c["width"] = 128; c["height"] = 128; c["scale"] = 2;
    } else if (isMemory(t)) {
        c["addrBits"] = 8; c["dataBits"] = 8; c["lines"] = "single";
        c["misaligned"] = false;
        if (t != "rom") {
            c["enables"] = "byte"; c["trigger"] = "rising"; c["dbus"] = "sep";
            c["byteEnables"] = "none"; c["clearPin"] = false; c["asyncRead"] = false;
            c["readBehavior"] = "raw";
            c["ramType"] = (t == "flash") ? "nonvolatile" : "volatile";
        }
    }
    normalize(c);
}
void normalize(QVariantMap& c) {
    const QString t = c.value("type").toString();
    if (isMemory(t)) {
        const MemCfg g = memCfg(c);
        const MemLayout L = memLayout(g);
        c["addrBits"] = g.addrBits; c["dataBits"] = g.dataBits;
        c["bitWidth"] = g.dataBits;
        c["boxW"] = L.w; c["boxH"] = L.h;
        if (t == "flash") c["ramType"] = "nonvolatile";
        if (auto ct = existingContents(c.value("memKey").toString()))
            ct->setDimensions(g.addrBits, g.dataBits);
    } else if (t == "video") {
        const VideoCfg v = videoCfg(c);
        c["width"] = v.width; c["height"] = v.height; c["scale"] = v.scale;
        c["bitWidth"] = 1;
        int w = 0, h = 0; videoBox(v, &w, &h);
        c["boxW"] = w; c["boxH"] = h;
    }
}

bool isStructuralKey(const QString& k) {
    static const QStringList keys = {"addrBits", "dataBits", "lines", "enables", "byteEnables", "dbus",
                                     "trigger", "clearPin", "asyncRead", "readBehavior", "misaligned",
                                     "ramType", "color", "reset", "cursor", "width", "height", "scale"};
    return keys.contains(k);
}

bool isPersistent(const QVariantMap& c) {
    const QString t = c.value("type").toString();
    if (t == "rom" || t == "flash") return true;
    return t == "ram" && attrStr(c, "ramType", "volatile") == "nonvolatile";
}

// ---------- 内容仓库 ----------
std::shared_ptr<Mem::MemContents> existingContents(const QString& key) {
    QMutexLocker l(&g_mu);
    return g_contents.value(key);
}
std::shared_ptr<Mem::MemContents> contentsFor(const QString& key, const QVariantMap& raw) {
    QMutexLocker l(&g_mu);
    const MemCfg g = memCfg(raw);
    auto it = g_contents.find(key);
    if (it != g_contents.end()) {
        if (it.value()->addrBits() != g.addrBits || it.value()->dataBits() != g.dataBits)
            it.value()->setDimensions(g.addrBits, g.dataBits);
        return it.value();
    }
    auto ct = std::make_shared<Mem::MemContents>(g.addrBits, g.dataBits);
    const QString data = raw.value("memData").toString();
    if (!data.isEmpty()) ct->fromRaw(data);
    g_contents.insert(key, ct);
    g_volatileKey[key] = !(g.nonvolatile || g.isRom());
    return ct;
}
QString dumpRaw(const QString& key) {
    QMutexLocker l(&g_mu);
    auto it = g_contents.constFind(key);
    return it == g_contents.constEnd() ? QString() : it.value()->toRaw();
}
void forgetAll() {
    QMutexLocker l(&g_mu);
    g_mem.clear(); g_contents.clear(); g_video.clear(); g_volatileKey.clear();
    ++g_rev;
}
void resetState(bool clearVolatile) {
    QMutexLocker l(&g_mu);
    g_mem.clear();
    if (clearVolatile)
        for (auto it = g_contents.begin(); it != g_contents.end(); ++it)
            if (g_volatileKey.value(it.key(), false)) it.value()->clear();
    for (auto it = g_video.begin(); it != g_video.end(); ++it) {
        it.value().hasLast = false; it.value().lastClock.clear();
        if (!it.value().img.isNull()) clearImage(it.value().img);
    }
    ++g_rev;
}
qint64 currentAddress(const QString& key) {
    QMutexLocker l(&g_mu);
    auto it = g_mem.constFind(key);
    return it == g_mem.constEnd() ? -1 : it.value().current;
}
quint64 revision() {
    quint64 r = g_rev.load();
    QMutexLocker l(&g_mu);
    for (const auto& c : g_contents) r += c->revision();
    return r;
}
QImage videoImage(const QString& key) {
    QMutexLocker l(&g_mu);
    auto it = g_video.constFind(key);
    return it == g_video.constEnd() ? QImage() : it.value().img;
}
VideoCursor videoCursor(const QString& key, const QVariantMap& raw) {
    QMutexLocker l(&g_mu);
    VideoCursor c;
    auto it = g_video.constFind(key);
    if (it == g_video.constEnd()) return c;
    const VideoCfg cfg = videoCfg(raw);
    c.x = it.value().lastX; c.y = it.value().lastY;
    const QRgb rgb = colorRgb(colorModelOf(cfg.color), unsigned(it.value().color));
    c.color = QString("#%1").arg(rgb & 0xFFFFFF, 6, 16, QChar('0'));
    return c;
}

// ---------- RAM / ROM 求值 ----------
namespace {
QString inV(const QVector<QString>& in, int idx, int w) {
    if (idx < 0 || idx >= in.size() || in[idx].isEmpty()) return unknownV(w);
    return in[idx];
}

QVector<QString> propagateRom(MemInst& st, const MemCfg& g, const MemLayout& L,
                              std::shared_ptr<Mem::MemContents> ct, const QVector<QString>& in) {
    QVector<QString> out(L.nDout);
    const QString addrV = inV(in, L.iAddr, g.addrBits);
    const qint64 addr = qint64(toLong(addrV));
    if (hasError(addrV)) { for (auto& o : out) o = errorV(g.dataBits); return out; }
    if (!fullyDefined(addrV)) { for (auto& o : out) o = unknownV(g.dataBits); return out; }
    st.current = addr;
    const int lines = L.nDout;
    const bool misErr = (addr % lines != 0) && !g.misaligned;
    for (int i = 0; i < lines; ++i)
        out[i] = misErr ? errorV(g.dataBits) : knownV(g.dataBits, ct->get(addr + i));
    return out;
}

QVector<QString> propagateRam(MemInst& st, const MemCfg& g, const MemLayout& L,
                              std::shared_ptr<Mem::MemContents> ct, const QVector<QString>& in) {
    const int W = g.dataBits;
    QVector<QString> out(L.nDout);
    auto setAll = [&](const QString& v) { for (auto& o : out) o = v; return out; };

    // 清除脚
    if (g.clearPin) {
        const QString clr = inV(in, L.iClr, 1);
        if (isTrue(clr)) {
            ct->clear();
            return setAll(knownV(W, 0));   // 分离总线：已知 0
        }
    }
    const QString addrV = inV(in, L.iAddr, g.addrBits);
    const qint64 addr = qint64(toLong(addrV));
    const bool goodAddr = fullyDefined(addrV);
    const bool errAddr = hasError(addrV);
    if (goodAddr && addr != st.current) st.current = addr;

    if (g.lineEnables) {
        const int lines = qMax(1, L.nLE ? L.nLE : 1);
        const bool misaligned = (addr % lines) != 0;
        const bool misErr = misaligned && !g.misaligned;
        const bool triggered = st.clk.update(inV(in, L.iClk, 1), g.trigger);
        const bool we = triggered && isTrue(inV(in, L.iWE, 1));
        if (we && goodAddr && !misErr) {
            for (int i = 0; i < lines; ++i) {
                if (lines > 1 && !isTrue(inV(in, L.iLE + i, 1))) continue;
                ct->set(addr + i, quint32(toLong(inV(in, L.iDin + i, W))));
            }
        }
        // 分离总线：输出始终使能（L.nOE==0）
        if (goodAddr && !misErr) {
            for (int i = 0; i < lines; ++i) out[i] = knownV(W, ct->get(addr + i));
        } else if (errAddr || (goodAddr && misErr)) {
            setAll(errorV(W));
        } else {
            setAll(unknownV(W));
        }
        return out;
    }

    // ---- 字节使能模式 ----
    const quint32 oldV = ct->get(st.current < 0 ? 0 : st.current);
    quint32 newV = oldV;
    const QString we = inV(in, L.iWE, 1);
    const bool async = (g.trigger == "high" || g.trigger == "low");
    const bool edge = !async && st.clk.update(inV(in, L.iClk, 1), g.trigger);
    const bool weAsync = (g.trigger == "high" && isTrue(we)) || (g.trigger == "low" && isFalse(we));
    const bool weTriggered = (async && weAsync) || (edge && isTrue(we));
    if (goodAddr && weTriggered) {
        const quint32 din = quint32(toLong(inV(in, L.iDin, W)));
        if (L.nBE == 0) newV = din;
        else {
            for (int i = 0; i < L.nBE; ++i) {
                const quint32 mask = quint32(0xFFu) << (i * 8);
                if (isTrue(inV(in, L.iBE + i, 1))) { newV &= ~mask; newV |= (din & mask); }
            }
        }
        ct->set(addr, newV);
    }
    // 读
    const bool outDisabled = isFalse(inV(in, L.iOE, 1));
    if (outDisabled) {
        if (g.controlled) return setAll(unknownV(W));
        // 参考：分离总线(非受控)时输出不变 → 返回空表示保持旧输出
        return {};
    }
    if (errAddr) return setAll(errorV(W));
    if (!goodAddr) return setAll(unknownV(W));
    const bool asyncRead = async || g.asyncRead;
    if (asyncRead) return setAll(knownV(W, newV));
    if (edge) return setAll(knownV(W, g.readRaw ? newV : oldV));
    return {};   // 无边沿：保持旧输出
}
} // namespace

QVector<QString> propagate(const QString& stateKey, const QVariantMap& raw,
                           const QVector<QString>& in)
{
    const QString type = raw.value("type").toString();
    const QString memKey = raw.value("memKey").toString().isEmpty() ? stateKey : raw.value("memKey").toString();

    if (type == "video") {
        const VideoCfg cfg = videoCfg(raw);
        QMutexLocker l(&g_mu);
        VideoInst& s = videoState(memKey, cfg);
        const int xb = videoXBits(cfg), yb = videoYBits(cfg), bpp = videoPixelBits(cfg.color);
        auto at = [&](int i, int w) { return (i >= 0 && i < in.size() && !in[i].isEmpty()) ? in[i] : unknownV(w); };
        const int x = int(toLong(at(3, xb)));
        const int y = int(toLong(at(4, yb)));
        const int color = int(toLong(at(5, bpp)));
        s.lastX = x; s.lastY = y; s.color = color;
        const QString clk = at(1, 1);
        const bool rising = !s.hasLast || (isFalse(s.lastClock) && isTrue(clk));
        s.lastClock = clk; s.hasLast = true;
        const ColorModel cm = colorModelOf(cfg.color);
        const bool syncReset = (cfg.reset == "Synchronous");
        const bool rst = isTrue(at(0, 1));
        bool dirty = false;
        if (rising && isTrue(at(2, 1))) {
            if (x >= 0 && y >= 0 && x < cfg.width && y < cfg.height)
                s.img.setPixel(x, y, colorRgb(cm, unsigned(color)));
            if (syncReset && rst) clearImage(s.img);
            dirty = true;
        }
        if (!syncReset && rst) { clearImage(s.img); dirty = true; }
        if (dirty) ++g_rev;
        return {};
    }

    const MemCfg g = memCfg(raw);
    const MemLayout L = memLayout(g);
    auto ct = contentsFor(memKey, raw);
    MemInst* st;
    {
        QMutexLocker l(&g_mu);
        st = &g_mem[stateKey];
    }
    // 访问 g_mem 的引用在 QHash 扩容后会失效，这里每次都重新取（单线程引擎，无并发写入）
    if (g.isRom()) return propagateRom(*st, g, L, ct, in);
    return propagateRam(*st, g, L, ct, in);
}

} // namespace Stateful
