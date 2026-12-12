import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 输出端口的共享界面定义：随注册表存活，用于观察第一个输入端口的信号。
// displayBase 开放进制编辑，宽度随 bitWidth 增长；inputPortValues[0] 是显示数据来源。
// 二进制区分 0/1/Z/E，其余进制由 circuit.formatValue 格式化；缺失位按 0 显示。
// 绘制返回 false 后继续通用端口与名称处理，不在此计算输出信号。
ComponentDefinition {
    typeId: "output"
    displayName: "输出端口"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 2
    displayBase: true
    function sizeSignature(comp) { return (comp.displayBase || "bin") + "|" + (comp.bitCols || 0) }
    function size(comp) { var l = Geometry.sourceLayout(comp); return { w: l.w, h: l.h } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var t = typeId

        // 填充与描边色
        ctx.fillStyle = "#2d2d2d"; ctx.strokeStyle = isSel ? "#ffffff" : "#ff9800"
        // 线宽
        ctx.lineWidth = isSel ? 3 : 2
        // 圆角矩形
        Geometry.roundRect(ctx, sp.x, sp.y, w, h, 4 * viewScale); ctx.fill(); ctx.stroke()
    // 输出观察元件外壳已绘制，下面读取输入端口值进行显示。
    
        if (simplify) return false
        var bw = comp.bitWidth || 1
        var base = comp.displayBase || "bin"

        // 输出值字符串
        var ovStr = ""
        // 有输入端口值则取第一个
        if (comp.inputPortValues && comp.inputPortValues.length > 0)
            ovStr = comp.inputPortValues[0] || ""
        // 二进制：逐位画小方块
        if (base === "bin") {
            // 逐位绘制
            var layout = Geometry.sourceLayout(comp)
            for (var i2 = 0; i2 < bw; ++i2) {
                var cell = Geometry.sourceBitCell(layout, i2)
                var gx2 = sp.x + cell.x * viewScale
                var gy2 = sp.y + cell.y * viewScale
                var gw2 = cell.w * viewScale
                var gh2 = cell.h * viewScale
                // 该位字符，缺失按 '0'
                var ch = (i2 < ovStr.length) ? ovStr.charAt(i2) : '0'
                // 按位状态选填充色
                if (ch === '1')      ctx.fillStyle = "#4caf50"
                else if (ch === 'Z') ctx.fillStyle = "#ffb74d"
                else if (ch === 'E') ctx.fillStyle = "#e05252"
                else                 ctx.fillStyle = "#1a1a1a"
                // 方块描边
                ctx.strokeStyle = "#555555"; ctx.lineWidth = 1
                // 画圆角方块
                Geometry.roundRect(ctx, gx2, gy2, gw2, gh2, 3 * viewScale); ctx.fill(); ctx.stroke()
                // 文字颜色
                ctx.fillStyle = "#ffffff"
                // 等宽字体
                ctx.font = Math.max(8, Math.round(12 * viewScale)) + "px monospace"
                // 居中
                ctx.textAlign = "center"; ctx.textBaseline = "middle"
                // 画位字符
                ctx.fillText(ch, gx2 + gw2 / 2, gy2 + gh2 / 2)
            }
        // 非二进制：整串格式化后居中显示
        } else {
            // 格式化输出值
            var dispStr = circuit.formatValue(ovStr, base, bw)
            // 文字颜色
            ctx.fillStyle = "#dddddd"
            // 等宽字体
            ctx.font = Math.max(9, Math.round(13 * viewScale)) + "px monospace"
            // 居中
            ctx.textAlign = "center"; ctx.textBaseline = "middle"
            // 绘制字符串
            ctx.fillText(dispStr, sp.x + w / 2, sp.y + h / 2)
        }
    // 观察值已绘制，返回公共流程继续绘制端口。
    
        return false
    }
}

