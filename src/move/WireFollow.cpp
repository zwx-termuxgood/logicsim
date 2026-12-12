#include "WireFollow.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <queue>
#include <unordered_map>
#include <utility>

namespace WireFollow {
namespace {

// 代价常量按"十分之一单位"计：Logisim 里 10px 一步代价 10、沿首选方向延伸 9、转弯 +50，
// 这里按像素计则每 px 10 / 9，转弯 500，比例完全一致，只是不再要求落在 10px 网格上。
constexpr long long kTurnCost = 500;
constexpr long long kStepCost = 10;
constexpr long long kExtendCost = 9;
constexpr long long kInfinity = std::numeric_limits<long long>::max() / 4;

// 方向：0=东 1=南 2=西 3=北，4=无方向（链中间点作起点时）
constexpr int kNone = 4;
constexpr int kDx[4] = {1, 0, -1, 0};
constexpr int kDy[4] = {0, 1, 0, -1};

int dirOf(int dx, int dy) {
    if (dx > 0) return 0;
    if (dx < 0) return 2;
    if (dy > 0) return 1;
    if (dy < 0) return 3;
    return kNone;
}

int indexOf(const std::vector<int>& sorted, int value) {
    auto it = std::lower_bound(sorted.begin(), sorted.end(), value);
    return (it != sorted.end() && *it == value) ? int(it - sorted.begin()) : -1;
}

struct Start {
    int ix = 0, iy = 0;
    int dir = kNone;
    bool extend = false;
    int retained = 0;       // 链上第几个点（从 0 开始）：起点落在 chain[retained-1]→chain[retained] 段上
    bool atVertex = false;  // 起点恰好就是 chain[retained]
};

} // namespace

std::vector<Pt> simplify(std::vector<Pt> pts) {
    std::vector<Pt> out;
    out.reserve(pts.size());
    for (const Pt& p : pts)
        if (out.empty() || p != out.back()) out.push_back(p);
    bool changed = true;
    while (changed && out.size() > 2) {
        changed = false;
        for (size_t i = 1; i + 1 < out.size(); ++i) {
            const Pt a = out[i - 1], b = out[i], c = out[i + 1];
            const long long cross = (long long)(b.x - a.x) * (c.y - b.y)
                                  - (long long)(b.y - a.y) * (c.x - b.x);
            // 共线：同向则是多余的中间点；反向则是回折"尖刺"，折叠掉。
            if (cross == 0) {
                out.erase(out.begin() + i);
                // 折叠后可能出现相邻重复点
                for (size_t j = out.size(); j > 1; --j)
                    if (out[j - 1] == out[j - 2]) out.erase(out.begin() + (j - 1));
                changed = true;
                break;
            }
        }
    }
    return out;
}

std::vector<Pt> reroute(const Request& req) {
    const std::vector<Pt> chain = simplify(req.chain);
    if (chain.size() < 2) return {};
    const int m = int(chain.size()) - 1;
    const Pt dest = req.dest;
    const Pt pin = chain[0];
    const Pt farEnd = chain[m];
    for (int i = 0; i < m; ++i)
        if (chain[i].x != chain[i + 1].x && chain[i].y != chain[i + 1].y) return {};  // 非正交输入不处理
    // 线原本"指向引脚"的方向（Logisim 的 conn.getDirection）：沿它延伸每步更便宜。
    const int connDir = dirOf(pin.x - chain[1].x, pin.y - chain[1].y);

    // ---------- 压缩网格：只保留与问题有关的坐标线 ----------
    std::vector<int> xs, ys;
    for (int k = -2; k <= 2; ++k) {
        xs.push_back(dest.x + k * 10);
        ys.push_back(dest.y + k * 10);
    }
    for (const Pt& p : chain) {
        xs.push_back(p.x);
        ys.push_back(p.y);
    }
    for (const Box& b : req.blocked) {
        xs.insert(xs.end(), {b.x0, b.x1, b.x0 - 10, b.x1 + 10});
        ys.insert(ys.end(), {b.y0, b.y1, b.y0 - 10, b.y1 + 10});
    }
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    std::sort(ys.begin(), ys.end());
    ys.erase(std::unique(ys.begin(), ys.end()), ys.end());
    const int nx = int(xs.size()), ny = int(ys.size());
    if (nx < 2 || ny < 2 || (long long)nx * ny > 90000) return {};

    const auto node = [&](int ix, int iy) { return iy * nx + ix; };
    std::vector<char> hBlock((size_t)(nx - 1) * ny, 0);   // (ix,iy)→(ix+1,iy)
    std::vector<char> vBlock((size_t)nx * (ny - 1), 0);   // (ix,iy)→(ix,iy+1)
    const auto hIdx = [&](int ix, int iy) { return (size_t)iy * (nx - 1) + ix; };
    const auto vIdx = [&](int ix, int iy) { return (size_t)ix * (ny - 1) + iy; };
    std::vector<char> inside((size_t)nx * ny, 0);   // 严格落在被拖元件自身包围盒内部
    std::vector<char> touch((size_t)nx * ny, 0);    // 落在其它网络的线/端口上
    std::vector<char> obstacle((size_t)nx * ny, 0); // 其它网络的顶点/端口：任何路径都不许经过（经过即连通）

    for (const Box& b : req.blocked) {
        for (int iy = 0; iy < ny; ++iy) {
            const bool rowInside = ys[iy] > b.y0 && ys[iy] < b.y1;
            for (int ix = 0; ix < nx; ++ix)
                if (rowInside && xs[ix] > b.x0 && xs[ix] < b.x1) inside[node(ix, iy)] = 1;
            if (!rowInside) continue;
            for (int ix = 0; ix + 1 < nx; ++ix)
                if (std::max(xs[ix], b.x0) < std::min(xs[ix + 1], b.x1)) hBlock[hIdx(ix, iy)] = 1;
        }
        for (int ix = 0; ix < nx; ++ix) {
            if (!(xs[ix] > b.x0 && xs[ix] < b.x1)) continue;
            for (int iy = 0; iy + 1 < ny; ++iy)
                if (std::max(ys[iy], b.y0) < std::min(ys[iy + 1], b.y1)) vBlock[vIdx(ix, iy)] = 1;
        }
    }
    const auto markObstacle = [&](const Pt& p) {
        const int ix = indexOf(xs, p.x), iy = indexOf(ys, p.y);
        if (ix >= 0 && iy >= 0) obstacle[node(ix, iy)] = touch[node(ix, iy)] = 1;
    };
    for (const Seg& s : req.foreign) {
        markObstacle(s.a);
        markObstacle(s.b);
        if (s.a.y == s.b.y && s.a.x != s.b.x) {
            const int iy = indexOf(ys, s.a.y);
            if (iy < 0) continue;
            const int lo = std::min(s.a.x, s.b.x), hi = std::max(s.a.x, s.b.x);
            for (int ix = 0; ix < nx; ++ix)
                if (xs[ix] >= lo && xs[ix] <= hi) touch[node(ix, iy)] = 1;
            for (int ix = 0; ix + 1 < nx; ++ix)
                if (std::max(xs[ix], lo) < std::min(xs[ix + 1], hi)) hBlock[hIdx(ix, iy)] = 1;
        } else if (s.a.x == s.b.x && s.a.y != s.b.y) {
            const int ix = indexOf(xs, s.a.x);
            if (ix < 0) continue;
            const int lo = std::min(s.a.y, s.b.y), hi = std::max(s.a.y, s.b.y);
            for (int iy = 0; iy < ny; ++iy)
                if (ys[iy] >= lo && ys[iy] <= hi) touch[node(ix, iy)] = 1;
            for (int iy = 0; iy + 1 < ny; ++iy)
                if (std::max(ys[iy], lo) < std::min(ys[iy + 1], hi)) vBlock[vIdx(ix, iy)] = 1;
        } else if (s.a == s.b) {
            const int ix = indexOf(xs, s.a.x), iy = indexOf(ys, s.a.y);
            if (ix >= 0 && iy >= 0) touch[node(ix, iy)] = 1;
        }
    }
    for (const Pt& p : req.foreignPoints) markObstacle(p);

    const int destIx = indexOf(xs, dest.x), destIy = indexOf(ys, dest.y);
    if (destIx < 0 || destIy < 0) return {};

    // ---------- 起点集合（Connector.processConnection）----------
    std::vector<Start> starts;
    std::vector<int> forbidAt((size_t)nx * ny, -1);   // 无方向起点：不许沿"保留的旧线"方向出发
    const auto addStart = [&](const Pt& p, int dir, bool extend, int retained, bool atVertex,
                              bool exempt, int forbid) {
        const int ix = indexOf(xs, p.x), iy = indexOf(ys, p.y);
        if (ix < 0 || iy < 0) return;
        const bool isDest = ix == destIx && iy == destIy;
        if (inside[node(ix, iy)] && !isDest) return;                  // 不能从元件自身肚子里起步
        if (!exempt && touch[node(ix, iy)] && !isDest) return;        // 不能从别的网络的线上"拐出来"
        Start s;
        s.ix = ix; s.iy = iy; s.dir = dir; s.extend = extend;
        s.retained = retained; s.atVertex = atVertex;
        starts.push_back(s);
        if (dir == kNone) forbidAt[node(ix, iy)] = forbid;
    };
    // 旧引脚本身：首选方向 = connDir，沿它延伸便宜
    addStart(pin, connDir, true, 0, true, true, -1);
    for (int i = 1; i <= m; ++i) {
        const Pt P = chain[i - 1], Q = chain[i];
        const bool horizontal = P.y == Q.y;
        const int forwardDir = horizontal ? (Q.x > P.x ? 0 : 2) : (Q.y > P.y ? 1 : 3);
        // 段内部的坐标线：无方向起点（Logisim 中 wire 内部格点 dir=null）
        if (horizontal) {
            if (Q.x > P.x) {
                for (int ix = 0; ix < nx; ++ix)
                    if (xs[ix] > P.x && xs[ix] < Q.x)
                        addStart({xs[ix], P.y}, kNone, false, i, false, false, forwardDir);
            } else {
                for (int ix = nx - 1; ix >= 0; --ix)
                    if (xs[ix] < P.x && xs[ix] > Q.x)
                        addStart({xs[ix], P.y}, kNone, false, i, false, false, forwardDir);
            }
        } else {
            if (Q.y > P.y) {
                for (int iy = 0; iy < ny; ++iy)
                    if (ys[iy] > P.y && ys[iy] < Q.y)
                        addStart({P.x, ys[iy]}, kNone, false, i, false, false, forwardDir);
            } else {
                for (int iy = ny - 1; iy >= 0; --iy)
                    if (ys[iy] < P.y && ys[iy] > Q.y)
                        addStart({P.x, ys[iy]}, kNone, false, i, false, false, forwardDir);
            }
        }
        // 折点/末端：方向 = 远侧那段线"从端点向外"的方向（SearchNode 里 wire.endsAt 的分支）
        int outward;
        if (i < m) outward = dirOf(Q.x - chain[i + 1].x, Q.y - chain[i + 1].y);
        else outward = dirOf(Q.x - P.x, Q.y - P.y);
        addStart(Q, outward, true, i, true, i == m, -1);
    }
    if (starts.empty()) return {};

    // ---------- Dijkstra（等价于 Connector.findShortestPath，但保证最优且确定）----------
    const size_t total = (size_t)nx * ny * 5 * 2;
    std::vector<long long> dist(total, kInfinity);
    std::vector<int> parent(total, -1);
    std::unordered_map<int, int> rootToStart;
    struct Item { long long d; unsigned seq; int s; };
    const auto later = [](const Item& a, const Item& b) {
        return a.d != b.d ? a.d > b.d : a.seq > b.seq;
    };
    std::priority_queue<Item, std::vector<Item>, decltype(later)> queue(later);
    unsigned seq = 0;
    const auto encode = [&](int ix, int iy, int dir, int extend) {
        return ((node(ix, iy) * 5 + dir) << 1) | extend;
    };
    for (int k = 0; k < int(starts.size()); ++k) {
        const Start& s = starts[k];
        const int st = encode(s.ix, s.iy, s.dir, s.extend ? 1 : 0);
        if (dist[st] == 0) continue;
        dist[st] = 0;
        rootToStart[st] = k;
        queue.push({0, seq++, st});
    }

    int goal = -1;
    while (!queue.empty()) {
        const Item cur = queue.top();
        queue.pop();
        if (cur.d != dist[cur.s]) continue;
        const int extend = cur.s & 1;
        const int dir = ((cur.s >> 1) % 5);
        const int loc = (cur.s >> 1) / 5;
        const int ix = loc % nx, iy = loc / nx;
        if (ix == destIx && iy == destIy) { goal = cur.s; break; }
        const bool isStart = parent[cur.s] < 0;
        int moves[4];
        int count = 0;
        if (dir == kNone) {
            for (int d = 0; d < 4; ++d)
                if (d != forbidAt[loc]) moves[count++] = d;
        } else if (!isStart && touch[loc]) {
            moves[count++] = dir;                       // 在别的网络的线上只能直穿
        } else {
            moves[count++] = dir;                       // 前进 / 右转 / 左转，不许掉头
            moves[count++] = (dir + 1) % 4;
            moves[count++] = (dir + 3) % 4;
        }
        for (int k = 0; k < count; ++k) {
            const int d = moves[k];
            const int nix = ix + kDx[d], niy = iy + kDy[d];
            if (nix < 0 || nix >= nx || niy < 0 || niy >= ny) continue;
            bool blocked;
            switch (d) {
            case 0: blocked = hBlock[hIdx(ix, iy)]; break;
            case 2: blocked = hBlock[hIdx(nix, iy)]; break;
            case 1: blocked = vBlock[vIdx(ix, iy)]; break;
            default: blocked = vBlock[vIdx(ix, niy)]; break;
            }
            if (blocked) continue;
            if (obstacle[node(nix, niy)] && !(nix == destIx && niy == destIy)) continue;
            const long long len = std::abs((long long)xs[nix] - xs[ix]) + std::abs((long long)ys[niy] - ys[iy]);
            const int nextExtend = (extend && d == connDir) ? 1 : 0;
            long long nd = cur.d + len * (nextExtend ? kExtendCost : kStepCost);
            if (d != dir) nd += kTurnCost;     // dir==kNone 时一定计一次转弯，与 Logisim 一致
            const int ns = encode(nix, niy, d, nextExtend);
            if (nd < dist[ns]) {
                dist[ns] = nd;
                parent[ns] = cur.s;
                queue.push({nd, seq++, ns});
            }
        }
    }
    if (goal < 0) return {};

    // ---------- 还原路径并接上保留的旧线（Connector.processPath）----------
    std::vector<Pt> route;   // dest → … → 起点
    int root = goal;
    for (int s = goal; s >= 0; s = parent[s]) {
        const int loc = (s >> 1) / 5;
        route.push_back({xs[loc % nx], ys[loc / nx]});
        root = s;
    }
    const Start& st = starts[rootToStart[root]];
    std::vector<Pt> out = route;
    if (st.atVertex) {
        for (int k = st.retained + 1; k <= m; ++k) out.push_back(chain[k]);
    } else {
        for (int k = st.retained; k <= m; ++k) out.push_back(chain[k]);
    }
    (void)pin; (void)farEnd;
    return simplify(std::move(out));
}

// ============================================================
// followWires：接点检测 + 逐条选路
// ============================================================
namespace {

struct Contact { int x, y, owner; };
struct SegRec { int lo, hi, owner; };

// 旧策略（仅在选路失败时兜底）：把端点平移后接回原首段方向的第一个顶点。
std::vector<Pt> legacyFollow(std::vector<Pt> p, int sx, int sy) {
    const Pt a = p[0], b = p[1];
    const Pt n{a.x + sx, a.y + sy};
    const bool vertical = a.x == b.x;
    const Pt corner = vertical ? Pt{n.x, b.y} : Pt{b.x, n.y};
    p[0] = n;
    if (corner != n && corner != b) p.insert(p.begin() + 1, corner);
    std::vector<Pt> out;
    for (const Pt& q : p) if (out.empty() || q != out.back()) out.push_back(q);
    return out;
}

} // namespace

std::vector<Outcome> followWires(const Scene& scene, const std::vector<WireIn>& wires) {
    const int count = int(wires.size());
    std::vector<Outcome> outcomes(count);

    // ---------- 接点索引（全部用移动前的几何；平移/被拖元件不是接点来源）----------
    std::vector<Contact> contacts;
    std::unordered_map<int, std::vector<int>> byRow, byColumn;
    std::unordered_map<int, std::vector<SegRec>> rowSegs, columnSegs;
    const auto addContact = [&](int x, int y, int owner) {
        contacts.push_back({x, y, owner});
        byRow[y].push_back(int(contacts.size()) - 1);
        byColumn[x].push_back(int(contacts.size()) - 1);
    };
    for (const Pt& p : scene.fixedPorts) addContact(p.x, p.y, -1);
    std::vector<std::vector<Pt>> current(count);   // 路由用的"当前几何"
    for (int i = 0; i < count; ++i) {
        const WireIn& w = wires[i];
        if (w.path.size() < 2) continue;
        if (w.translate) {
            current[i] = w.path;
            for (Pt& p : current[i]) { p.x += scene.dx; p.y += scene.dy; }
            continue;
        }
        current[i] = w.path;
        for (size_t k = 0; k < w.path.size(); ++k) {
            addContact(w.path[k].x, w.path[k].y, i);
            if (k == 0) continue;
            const Pt a = w.path[k - 1], b = w.path[k];
            if (a.y == b.y && a.x != b.x) rowSegs[a.y].push_back({std::min(a.x, b.x), std::max(a.x, b.x), i});
            else if (a.x == b.x && a.y != b.y) columnSegs[a.x].push_back({std::min(a.y, b.y), std::max(a.y, b.y), i});
        }
    }
    const auto onForeignSegment = [&](const Pt& q, int self) {
        auto row = rowSegs.find(q.y);
        if (row != rowSegs.end())
            for (const SegRec& s : row->second)
                if (s.owner != self && q.x >= s.lo && q.x <= s.hi) return true;
        auto column = columnSegs.find(q.x);
        if (column != columnSegs.end())
            for (const SegRec& s : column->second)
                if (s.owner != self && q.y >= s.lo && q.y <= s.hi) return true;
        return false;
    };
    // 沿 pts（旧引脚在前）找第一个接点；segment = 它所在的段 pts[k]→pts[k+1]。
    const auto findChainEnd = [&](const std::vector<Pt>& pts, int self, int& segment, Pt& junction) {
        for (int k = 0; k + 1 < int(pts.size()); ++k) {
            const Pt a = pts[k], b = pts[k + 1];
            const bool horizontal = a.y == b.y;
            const long long len = horizontal ? std::llabs((long long)b.x - a.x)
                                             : std::llabs((long long)b.y - a.y);
            if (len == 0) continue;
            const int sign = horizontal ? (b.x > a.x ? 1 : -1) : (b.y > a.y ? 1 : -1);
            long long best = -1;
            const auto& index = horizontal ? byRow : byColumn;
            const auto bucket = index.find(horizontal ? a.y : a.x);
            if (bucket != index.end()) {
                for (const int ci : bucket->second) {
                    const Contact& c = contacts[ci];
                    if (c.owner == self) continue;
                    const long long t = horizontal ? ((long long)c.x - a.x) * sign
                                                   : ((long long)c.y - a.y) * sign;
                    if (t > 0 && t <= len && (best < 0 || t < best)) best = t;
                }
            }
            // 段末折点落在别的网络线段上也算接入（纯十字交叉不是：交点不是任何一方的顶点）
            if (best != len && onForeignSegment(b, self)) best = len;
            if (best > 0) {
                segment = k;
                junction = horizontal ? Pt{int(a.x + sign * best), a.y} : Pt{a.x, int(a.y + sign * best)};
                return true;
            }
        }
        return false;
    };

    std::vector<Pt> fixedAll = scene.fixedPorts;
    fixedAll.insert(fixedAll.end(), scene.movedPorts.begin(), scene.movedPorts.end());

    for (int i = 0; i < count; ++i) {
        const WireIn& w = wires[i];
        if (w.translate || w.follow == 0 || w.path.size() < 2) continue;
        const bool front = w.follow == 1;
        std::vector<Pt> pts = w.path;
        if (!front) std::reverse(pts.begin(), pts.end());      // 统一成"旧引脚在前"
        int segment = 0;
        Pt junction = pts.back();
        const bool found = findChainEnd(pts, i, segment, junction);
        std::vector<Pt> chain, rest;
        if (found) {
            chain.assign(pts.begin(), pts.begin() + segment + 1);
            chain.push_back(junction);
            const size_t next = size_t(segment) + (junction == pts[size_t(segment) + 1] ? 2 : 1);
            rest.assign(pts.begin() + long(next), pts.end());
        } else {
            chain = pts;
        }
        Request req;
        req.chain = chain;
        req.dest = {pts[0].x + scene.dx, pts[0].y + scene.dy};
        req.blocked = scene.bodies;
        req.foreignPoints = fixedAll;
        for (int j = 0; j < count; ++j) {
            if (j == i) continue;
            const auto& other = current[j];
            for (size_t k = 1; k < other.size(); ++k) req.foreign.push_back({other[k - 1], other[k]});
        }
        std::vector<Pt> route = reroute(req);
        std::vector<Pt> result;
        if (route.empty()) {
            result = legacyFollow(pts, scene.dx, scene.dy);
            outcomes[i].fallback = true;
        } else {
            result = route;
            for (const Pt& p : rest) if (result.empty() || p != result.back()) result.push_back(p);
        }
        if (result.size() < 2) {
            // 新引脚恰好落在链末端：这条线缩没了
            current[i].clear();
            outcomes[i].kind = Outcome::Removed;
            continue;
        }
        if (!front) std::reverse(result.begin(), result.end()); // 还原成原来的首尾顺序
        current[i] = result;
        outcomes[i].kind = Outcome::Replaced;
        outcomes[i].path = std::move(result);
    }
    return outcomes;
}

} // namespace WireFollow
