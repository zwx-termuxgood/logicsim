#include <QtTest>
#include "move/WireFollow.h"

using namespace WireFollow;

// Logisim 式跟随：元件朝线来的方向拖动时，多出来的正交线必须消失，而不是残留成回折。
class TestWireFollow : public QObject {
    Q_OBJECT
private slots:
    void spurDisappearsWhenDraggedTowardWire() {
        Scene s; s.dx = -100; s.dy = 0;
        s.bodies = {{200, 170, 260, 230}};
        s.fixedPorts = {{130, 100}};
        s.movedPorts = {{200, 200}};
        std::vector<WireIn> w(1);
        w[0].path = {{130, 100}, {250, 100}, {250, 200}, {300, 200}};
        w[0].follow = 2;
        const auto o = followWires(s, w);
        QCOMPARE(int(o[0].kind), int(Outcome::Replaced));
        const std::vector<Pt> want{{130, 100}, {200, 100}, {200, 200}};
        QVERIFY(o[0].path == want);
    }
    void straightWireJustShortens() {
        Scene s; s.dx = 100; s.dy = 0;
        s.bodies = {{170, 70, 230, 130}};
        s.fixedPorts = {{500, 100}};
        std::vector<WireIn> w(1);
        w[0].path = {{130, 100}, {500, 100}};
        w[0].follow = 1;
        const auto o = followWires(s, w);
        const std::vector<Pt> want{{230, 100}, {500, 100}};
        QVERIFY(o[0].path == want);
    }
    void branchVerticesPreserved() {
        Scene s; s.dx = 20; s.dy = 30;
        s.bodies = {{-10, 0, 50, 60}};
        std::vector<WireIn> w(2);
        w[0].path = {{30, 0}, {130, 0}, {130, 100}, {230, 100}};
        w[0].follow = 1;
        w[1].path = {{230, 100}, {330, 100}};
        const auto o = followWires(s, w);
        const std::vector<Pt> want{{50, 30}, {50, 0}, {130, 0}, {130, 100}, {230, 100}};
        QVERIFY(o[0].path == want);
        QCOMPARE(int(o[1].kind), int(Outcome::Unchanged));
    }
};

QTEST_GUILESS_MAIN(TestWireFollow)
#include "test_wirefollow.moc"
