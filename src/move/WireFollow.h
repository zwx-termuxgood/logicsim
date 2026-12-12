#ifndef LOGICSIM_WIREFOLLOW_H
#define LOGICSIM_WIREFOLLOW_H

#include <vector>

// ============================================================
// 拖动元件时连线"自动跟随"的纯几何选路（不依赖 Qt，可单独编译、单测）。
//
// 严格对应 Logisim 的 move 包（MoveGesture / Connector / SearchNode / ConnectionData）：
//
//  1. 跟随链（ConnectionData.wirePath）
//     从被拖元件的旧引脚出发，沿连线一路走到第一个"接点"（别的网络的顶点/端口/线段接入）为止，
//     这一段就是"可以被截断重排"的悬挂链；接点之后的部分原样保留。
//  2. 起点集合（Connector.processConnection）
//     旧引脚本身（首选方向 = 线原本指向引脚的方向，沿该方向延伸每步代价 9）、
//     链上每个格点（折点/末端带方向，中间点无方向）。落在被拖元件自身包围盒内部的点不能当起点。
//  3. 代价（SearchNode.next）
//     每走一步 10（沿首选方向继续延伸时 9），每转一次弯 +50（无方向的起点第一步一定算转弯），
//     不允许掉头。被拖元件自身包围盒内部不可穿越（AvoidanceMap.ALLOW_NEITHER）；
//     不得与其它网络的线段共线重叠、不得在其它网络的线上转弯/停下（否则会短路）。
//  4. 结果（Connector.processPath）
//     选代价最小的 (起点, 路径)：起点到引脚一侧的旧线被删除/截短，起点到链末端的旧线保留，
//     新路径从起点接到新引脚。因此"元件从右往左拖，右边多出来的正交线会消失"。
//
// 与 Java 版不同的地方（因为本项目坐标不一定落在 10px 网格上，例如 24 间距的引脚）：
//   不在均匀 10px 网格上搜索，而在"相关坐标线"（新引脚、链上顶点、包围盒边界及其外扩一格）
//   构成的压缩网格上做 Dijkstra；代价按像素长度计，等价于 10px 网格上的 10/9 与 50。
// ============================================================
namespace WireFollow {

struct Pt {
    int x = 0;
    int y = 0;
};
inline bool operator==(const Pt& a, const Pt& b) { return a.x == b.x && a.y == b.y; }
inline bool operator!=(const Pt& a, const Pt& b) { return !(a == b); }

// 被拖元件在"新位置"的包围盒；只有严格内部（x0<x<x1 且 y0<y<y1）被禁止，边界线可以贴着走。
struct Box {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
};

// 其它网络的一段正交线（含端点）；新路径不得与之共线重叠，也不得在其上转弯或停下。
struct Seg {
    Pt a;
    Pt b;
};

struct Request {
    // chain[0] = 旧引脚位置；chain.back() = 链末端（第一个接点，或悬空的远端）。
    // 至少两个点；允许含共线/重复点，函数内部会先化简。
    std::vector<Pt> chain;
    // 新引脚位置（旧引脚平移后）。
    Pt dest;
    // 被拖元件新位置的包围盒（用于避让自身）。
    std::vector<Box> blocked;
    // 其它网络的线段（不含本跟随链自己、不含随元件一起平移的线）。
    std::vector<Seg> foreign;
    // 其它网络的单点（没有线段经过的固定元件端口）。
    std::vector<Pt> foreignPoints;
};

// 去掉重复点、合并共线点、折叠回折；始终保留首尾两点。
std::vector<Pt> simplify(std::vector<Pt> pts);

// 返回从 dest 出发、到链末端结束的新折线（已化简，正交）。
// 返回空表示没有找到可行路径（调用方应退回旧的简单策略）。
// 返回单点表示"线缩没了"（新引脚正好落在链末端上），调用方应删除这条线。
std::vector<Pt> reroute(const Request& req);

// ============================================================
// 整个拖动步骤的编排：对一批"一端挂在被拖端口上"的连线逐条求新路径。
// Circuit 只负责把 QVariant 数据转成这里的纯结构、再把结果写回；全部几何判断都在这里，便于单测。
// ============================================================
struct WireIn {
    // 原始折线（≥2 点；空表示非正交线，忽略）。
    std::vector<Pt> path;
    // 调用方会把整条线平移 (dx,dy)（被选中，或两端都在被拖端口上）：
    // 它不再是"接点"的来源，只在新位置上充当障碍。
    bool translate = false;
    // 0 = 不跟随；1 = 前端（path 首点）在被拖端口上；2 = 后端（path 末点）在被拖端口上。
    int follow = 0;
};

struct Scene {
    int dx = 0, dy = 0;                 // 本次位移（已吸附网格）
    std::vector<Box> bodies;            // 被拖元件新位置的包围盒
    std::vector<Pt> fixedPorts;         // 固定元件的端口：既是"接点"也是障碍
    std::vector<Pt> movedPorts;         // 被拖元件新位置的端口：只是障碍
};

struct Outcome {
    enum Kind { Unchanged, Replaced, Removed } kind = Unchanged;
    std::vector<Pt> path;               // Replaced 时有效，首尾顺序与输入 path 一致
    bool fallback = false;              // 选路失败，用了旧的单端平移兜底
};

// 返回与 wires 等长的结果。translate/follow==0 的线始终 Unchanged（由调用方自己处理平移）。
std::vector<Outcome> followWires(const Scene& scene, const std::vector<WireIn>& wires);

} // namespace WireFollow

#endif
