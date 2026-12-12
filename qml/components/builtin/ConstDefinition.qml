import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 常量的共享界面定义：注册时创建，实例设置值由 comp.inputBits 提供。
// inputLike、displayBase 使属性面板可编辑常量值和显示进制，宽度随位宽增长。
// 二进制显示位块，其余进制使用 circuit.getInputAsString；本定义不推进或修改信号。
// 绘制返回 false，通用端口与名称仍由公共流程处理。
ComponentDefinition {
    typeId: "const"
    displayName: "常量"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 1
    inputLike: true
    displayBase: true
    function sizeSignature(comp) { return (comp.displayBase || "bin") + "|" + (comp.bitCols || 0) }
    function size(comp) { var l = Geometry.sourceLayout(comp); return { w: l.w, h: l.h } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var t = typeId

        // 填充色
        ctx.fillStyle = "#2a2a3a"; ctx.strokeStyle = isSel ? "#ffffff" : "#7c8cff"
        // 线宽
        ctx.lineWidth = isSel ? 3 : 2
        // 圆角矩形
        Geometry.roundRect(ctx, sp.x, sp.y, w, h, 4 * viewScale); ctx.fill(); ctx.stroke()
    // 常量外壳已绘制，下面按显示进制绘制设定值。
    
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
    // 常量值已绘制，返回公共流程继续绘制端口。
    
        return false
    }
}

