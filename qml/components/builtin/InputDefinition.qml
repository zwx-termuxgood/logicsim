import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 输入开关的共享界面定义：注册后复用，实例输入值通过 comp 快照读取。
// inputLike、displayBase 开放输入值及进制编辑；宽度按位宽为每位预留 22 个世界单位。
// 二进制按 inputBits 的数组顺序画位块，其余进制委托 circuit 格式化；点击修改由交互层处理。
// 简化模式省略数值；返回 false 后由公共流程绘制端口和名称。
ComponentDefinition {
    typeId: "input"
    displayName: "输入开关"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 0
    inputLike: true
    displayBase: true
    function sizeSignature(comp) { return (comp.displayBase || "bin") + "|" + (comp.bitCols || 0) }
    function size(comp) { var l = Geometry.sourceLayout(comp); return { w: l.w, h: l.h } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var t = typeId

        // 填充与描边色
        ctx.fillStyle = "#2d2d2d"; ctx.strokeStyle = isSel ? "#ffffff" : "#666666"
        // 线宽
        ctx.lineWidth = isSel ? 3 : 2
        // 圆角矩形
        Geometry.roundRect(ctx, sp.x, sp.y, w, h, 4 * viewScale); ctx.fill(); ctx.stroke()
    // 输入开关外壳已绘制，下面按显示进制绘制输入值。
    
        if (simplify) return false
        var bw = comp.bitWidth || 1
        var base = comp.displayBase || "bin"

        // 取位列表
        var bits = comp.inputBits || []
        // 二进制：逐位画小方块
        if (base === "bin") {
            // 逐位绘制：按行列布局，最高位左上、最低位右下
            var layout = Geometry.sourceLayout(comp)
            for (var i = 0; i < bw; ++i) {
                var cell = Geometry.sourceBitCell(layout, i)
                var gx = sp.x + cell.x * viewScale
                var gy = sp.y + cell.y * viewScale
                var gw = cell.w * viewScale
                var gh = cell.h * viewScale
                var v = bits[i] || false
                ctx.fillStyle = v ? "#4caf50" : "#1a1a1a"
                ctx.strokeStyle = "#555555"; ctx.lineWidth = 1
                Geometry.roundRect(ctx, gx, gy, gw, gh, 3 * viewScale); ctx.fill(); ctx.stroke()
                ctx.fillStyle = v ? "#ffffff" : "#888888"
                ctx.font = Math.max(8, Math.round(12 * viewScale)) + "px monospace"
                ctx.textAlign = "center"; ctx.textBaseline = "middle"
                ctx.fillText(v ? "1" : "0", gx + gw / 2, gy + gh / 2)
            }
        // 非二进制：整串格式化后居中显示
        } else {
            // 取格式化字符串
            var s = circuit.getInputAsString(comp.id)
            // 文字颜色
            ctx.fillStyle = "#dddddd"
            // 等宽字体
            ctx.font = Math.max(9, Math.round(13 * viewScale)) + "px monospace"
            // 居中
            ctx.textAlign = "center"; ctx.textBaseline = "middle"
            // 绘制字符串
            ctx.fillText(s, sp.x + w / 2, sp.y + h / 2)
        }
    // 输入值已绘制，返回公共流程继续绘制端口。
    
        return false
    }
}

