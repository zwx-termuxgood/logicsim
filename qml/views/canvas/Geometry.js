.pragma library
// 声明为共享 JS 库：供多个 QML 文件 import 使用，不绑定到某个 QML 实例

// 定义"世界坐标转屏幕坐标"辅助函数
function worldToScreen(viewScale, viewX, viewY, wx, wy) {
    // 返回换算后的屏幕坐标：屏幕 = 世界 * 缩放 + 视图偏移
    return { x: wx * viewScale + viewX, y: wy * viewScale + viewY }
}

// 定义"屏幕坐标转世界坐标"辅助函数
function screenToWorld(viewScale, viewX, viewY, sx, sy) {
    // 返回换算后的世界坐标：世界 = (屏幕 - 视图偏移) / 缩放
    return { x: (sx - viewX) / viewScale, y: (sy - viewY) / viewScale }
}

// 定义"判断元件包围盒是否与画布可见区域相交"辅助函数
function isVisible(viewScale, viewX, viewY, canvasW, canvasH, wx, wy, w, h) {
    // 包围盒左上角屏幕 x（世界坐标减去半宽再换算）
    var sx = (wx - w/2) * viewScale + viewX
    // 包围盒左上角屏幕 y（世界坐标减去半高再换算）
    var sy = (wy - h/2) * viewScale + viewY
    // 包围盒右下角屏幕 x（左上角加缩放后宽度）
    var ex = sx + w * viewScale
    // 包围盒右下角屏幕 y（左上角加缩放后高度）
    var ey = sy + h * viewScale
    // 与画布区域（外扩 50px 容差）相交即可见
    return ex >= -50 && sx <= canvasW + 50 &&
    // 纵向同样判断相交
    ey >= -50 && sy <= canvasH + 50
}

// 定义"在 Canvas 上下文绘制圆角矩形路径"辅助函数
function roundRect(ctx, x, y, w, h, r) {
    // 圆角半径不超过宽度一半
    if (r > w/2) r = w/2
    // 圆角半径不超过高度一半
    if (r > h/2) r = h/2
    // 开始新路径
    ctx.beginPath()
    // 移动到上边起点（左上圆角之后）
    ctx.moveTo(x + r, y); ctx.lineTo(x + w - r, y)
    // 右上圆角
    ctx.arcTo(x + w, y, x + w, y + r, r)
    // 右边直线
    ctx.lineTo(x + w, y + h - r)
    // 右下圆角
    ctx.arcTo(x + w, y + h, x + w - r, y + h, r)
    // 下边直线
    ctx.lineTo(x + r, y + h)
    // 左下圆角
    ctx.arcTo(x, y + h, x, y + h - r, r)
    // 左边直线
    ctx.lineTo(x, y + r)
    // 左上圆角
    ctx.arcTo(x, y, x + r, y, r)
    // 闭合路径
    ctx.closePath()
}


// ============================================================
// 输入开关/常量的外框布局（C++ 端 Components::sourceBoxWidth 必须保持同一公式，端口位置依赖它）
//  - 二进制：每位一格 22×22；bitCols = 每行位数（缺省/0 = 单行），多行时高度随行数增长；
//            最高位在左上，最低位固定在右下角。
//  - 其它进制：宽度按该进制显示的字符数缩放（16 进制比 2 进制短得多）。
// ============================================================
function sourceDigits(base, bw) {
    if (base === "hex") return Math.ceil(bw / 4)
    if (base === "udec") return Math.floor(bw * 0.30103) + 1
    if (base === "sdec") return Math.floor((bw - 1) * 0.30103) + 2
    if (base === "f32") return 14
    if (base === "f64") return 24
    return bw
}
function sourceLayout(comp) {
    var bw = Math.max(1, Math.min(64, comp.bitWidth || 1))
    var base = comp.displayBase || "bin"
    if (base !== "bin")
        return { w: Math.max(60, sourceDigits(base, bw) * 9 + 16), h: 40, cols: bw, rows: 1, bin: false, bw: bw }
    var cols = comp.bitCols || 0
    if (cols < 1 || cols > bw) cols = bw
    var rows = Math.ceil(bw / cols)
    return { w: Math.max(60, cols * 22 + 8), h: rows === 1 ? 40 : rows * 22 + 8, cols: cols, rows: rows, bin: true, bw: bw }
}
// 第 i 位（0 = 最高位）相对外框左上角的格子位置（世界单位）；整体右下对齐，保证最低位在右下角。
function sourceBitCell(layout, i) {
    var p = i + (layout.rows * layout.cols - layout.bw)
    var row = Math.floor(p / layout.cols), col = p % layout.cols
    if (layout.rows === 1) return { x: 4 + col * 22, y: 4, w: 20, h: layout.h - 8 }
    return { x: 4 + col * 22, y: 4 + row * 22, w: 20, h: 20 }
}
// 世界坐标命中的位索引；点在空位上返回 -1
function sourceBitAt(comp, dx, dy) {
    var l = sourceLayout(comp)
    var col = Math.floor((dx - 4) / 22)
    var row = l.rows === 1 ? 0 : Math.floor((dy - 4) / 22)
    if (col < 0) col = 0
    if (col >= l.cols) col = l.cols - 1
    if (row < 0) row = 0
    if (row >= l.rows) row = l.rows - 1
    var i = row * l.cols + col - (l.rows * l.cols - l.bw)
    return i < 0 ? -1 : i
}
