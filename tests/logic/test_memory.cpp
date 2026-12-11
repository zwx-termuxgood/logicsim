#include <QtTest>
#include "logic/memory/Stateful.h"

using namespace Stateful;

static QString bits(int w, quint32 v) { QString s(w, '0'); for (int i = 0; i < w; ++i) if ((v >> i) & 1u) s[w - 1 - i] = '1'; return s; }

class TestMemory : public QObject {
    Q_OBJECT
private slots:
    void init() { forgetAll(); }

    void rawRoundTripAndRunLength() {
        Mem::MemContents m(8, 8);
        m.set(0, 1); m.set(1, 1); m.set(2, 1); m.set(3, 0xAB);
        const QString raw = m.toRaw();
        QVERIFY(raw.startsWith("v2.0 raw"));
        QVERIFY(raw.contains("3*1"));
        Mem::MemContents n(8, 8);
        QVERIFY(n.fromRaw(raw));
        for (int i = 0; i < 6; ++i) QCOMPARE(n.get(i), m.get(i));
    }
    void maskingAndBounds() {
        Mem::MemContents m(4, 4);
        m.set(2, 0xFF);
        QCOMPARE(m.get(2), 0xFu);
        m.set(100, 5);          // 越界忽略
        QCOMPARE(m.get(100), 0u);
    }
    void hexFormatsRoundTrip() {
        for (const QString& f : Mem::MemContents::formats()) {
            Mem::MemContents a(8, 16);
            for (int i = 0; i < 20; ++i) a.set(i, quint32(0x1234 + i * 257));
            const QByteArray data = a.saveAs(f);
            Mem::MemContents b(8, 16);
            QString err;
            QVERIFY2(b.loadFrom(data, f.startsWith("v") ? QString() : f, &err), qPrintable(f + ": " + err));
            for (int i = 0; i < 20; ++i) QCOMPARE(b.get(i), a.get(i));
        }
    }
    void romReadsAndErrors() {
        QVariantMap c; c["type"] = "rom"; applyDefaults(c); c["memKey"] = "t/rom";
        contentsFor("t/rom", c)->set(5, 0x7E);
        QCOMPARE(propagate("t/rom", c, { bits(8, 5) }).value(0), bits(8, 0x7E));
        QCOMPARE(propagate("t/rom", c, { QString(8, 'Z') }).value(0), QString(8, 'Z'));
        QCOMPARE(propagate("t/rom", c, { "0000E000" }).value(0), QString(8, 'E'));
    }
    void ramLayoutDefault() {
        QVariantMap c; c["type"] = "ram"; applyDefaults(c);
        const MemLayout L = memLayout(memCfg(c));
        QCOMPARE(L.nInputs, 5);               // A, Din, OE, WE, CLK
        QCOMPARE(L.nDout, 1);
        QCOMPARE(L.w, 260);
        // 引脚纵向间距不小于 24，避免圆点重叠
        const MemCfg g = memCfg(c);
        QVERIFY(memInPos(g, L, 3).second - memInPos(g, L, 2).second >= 24);
    }
    void ramWritesOnRisingEdgeOnly() {
        QVariantMap c; c["type"] = "ram"; applyDefaults(c); c["memKey"] = "t/ram";
        const QString z1 = "Z";
        // A, Din, OE, WE, CLK
        auto in = [&](const QString& clk) { return QVector<QString>{ bits(8, 3), bits(8, 0xAB), z1, "1", clk }; };
        propagate("t/ram", c, in("0"));
        QCOMPARE(contentsFor("t/ram", c)->get(3), 0u);
        const auto out = propagate("t/ram", c, in("1"));
        QCOMPARE(contentsFor("t/ram", c)->get(3), 0xABu);
        QCOMPARE(out.value(0), bits(8, 0xAB));
        // 时钟保持高：不再写入
        contentsFor("t/ram", c)->set(3, 0x11);
        propagate("t/ram", c, in("1"));
        QCOMPARE(contentsFor("t/ram", c)->get(3), 0x11u);
    }
    void ramOutputDisabledIsFloatingWhenControlled() {
        QVariantMap c; c["type"] = "ram"; applyDefaults(c); c["memKey"] = "t/ram2"; c["dbus"] = "ctrl";
        const auto out = propagate("t/ram2", c, { bits(8, 0), bits(8, 0), "0", "0", "0" });
        QCOMPARE(out.value(0), QString(8, 'Z'));
    }
    void ramClearPin() {
        QVariantMap c; c["type"] = "ram"; applyDefaults(c); c["memKey"] = "t/ram3"; c["clearPin"] = true; normalize(c);
        contentsFor("t/ram3", c)->set(1, 9);
        const MemLayout L = memLayout(memCfg(c));
        QVector<QString> in(L.nInputs, "0"); in[L.iClr] = "1";
        propagate("t/ram3", c, in);
        QCOMPARE(contentsFor("t/ram3", c)->get(1), 0u);
    }
    void videoDrawsPixelOnRisingClock() {
        QVariantMap c; c["type"] = "video"; applyDefaults(c); c["memKey"] = "t/vid";
        // RST, CLK, WE, X, Y, DATA
        auto in = [&](const QString& clk) { return QVector<QString>{ "0", clk, "1", bits(7, 10), bits(7, 20), bits(24, 0xFF0000) }; };
        propagate("t/vid", c, in("0"));
        propagate("t/vid", c, in("1"));
        const QImage img = videoImage("t/vid");
        QCOMPARE(img.pixel(10, 20), qRgb(255, 0, 0));
        QCOMPARE(img.pixel(11, 20), qRgb(0, 0, 0));
    }
    void videoAsyncResetClears() {
        QVariantMap c; c["type"] = "video"; applyDefaults(c); c["memKey"] = "t/vid2";
        propagate("t/vid2", c, { "0", "0", "1", bits(7, 1), bits(7, 1), bits(24, 0xFFFFFF) });
        propagate("t/vid2", c, { "0", "1", "1", bits(7, 1), bits(7, 1), bits(24, 0xFFFFFF) });
        QCOMPARE(videoImage("t/vid2").pixel(1, 1), qRgb(255, 255, 255));
        propagate("t/vid2", c, { "1", "1", "0", bits(7, 1), bits(7, 1), bits(24, 0) });
        QCOMPARE(videoImage("t/vid2").pixel(1, 1), qRgb(0, 0, 0));
    }
    void videoPortWidths() {
        VideoCfg v; v.width = 320; v.height = 240;
        QCOMPARE(videoXBits(v), 9);
        QCOMPARE(videoYBits(v), 8);
        QCOMPARE(videoPixelBits("565 RGB (16 bit)"), 16);
    }
};
QTEST_MAIN(TestMemory)
#include "test_memory.moc"
