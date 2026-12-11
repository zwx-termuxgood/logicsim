import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 有源蜂鸣器：使能脚为 1 就发声（固定音调，音调和音量在属性面板里设置）。
// 外观沿用参考 Buzzer 图标的同心圆；发声时外圈变亮并画出声波弧线。
ComponentDefinition {
    typeId: "buzzer"
    displayName: "有源蜂鸣器"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 4
    bitWidthEditable: false
    propertyEditor: Component { BuzzerProps {} }
    portDescription: "端口：EN（左）\nEN=1 时按设定音调发声，EN=0 静音"
    function size(comp) { return { w: 40, h: 40 } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var on = comp.inputPortValues && comp.inputPortValues.length > 0 && comp.inputPortValues[0] === "1"
        var cx = sp.x + w / 2, cy = sp.y + h / 2
        var k = w / 40
        ctx.fillStyle = "#3a3a3a"
        ctx.beginPath(); ctx.arc(cx, cy, 20 * k, 0, Math.PI * 2); ctx.fill()
        if (simplify) {
            ctx.strokeStyle = isSel ? "#ffffff" : "#999999"; ctx.lineWidth = isSel ? 3 : 2
            ctx.stroke()
            return false
        }
        ctx.strokeStyle = on ? "#ffd54f" : "#808080"; ctx.lineWidth = 2 * k
        for (var r = 8; r <= 16; r += 4) {
            ctx.beginPath(); ctx.arc(cx, cy, r * k, 0, Math.PI * 2); ctx.stroke()
        }
        ctx.strokeStyle = "#3a3a3a"
        ctx.beginPath(); ctx.moveTo(sp.x + 4 * k, cy); ctx.lineTo(sp.x + 36 * k, cy)
        ctx.moveTo(cx, sp.y + 4 * k); ctx.lineTo(cx, sp.y + 36 * k); ctx.stroke()
        ctx.fillStyle = on ? "#4caf50" : "#000000"
        ctx.beginPath(); ctx.arc(cx, cy, 5 * k, 0, Math.PI * 2); ctx.fill()
        ctx.strokeStyle = isSel ? "#ffffff" : "#bbbbbb"; ctx.lineWidth = isSel ? 3 : 2
        ctx.beginPath(); ctx.arc(cx, cy, 20 * k, 0, Math.PI * 2); ctx.stroke()
        // 发声时在右上方画两道声波弧线
        if (on) {
            ctx.strokeStyle = "#ffd54f"; ctx.lineWidth = 1.5 * k
            ctx.beginPath(); ctx.arc(cx, cy, 25 * k, -0.6, 0.6); ctx.stroke()
            ctx.beginPath(); ctx.arc(cx, cy, 29 * k, -0.6, 0.6); ctx.stroke()
        }
        return false
    }
    function paintPortNames(ctx, comp, ins, outs, viewScale, viewX, viewY) {
        ctx.font = Math.max(7, Math.round(9 * viewScale)) + "px sans-serif"
        ctx.fillStyle = "#cccccc"; ctx.textAlign = "center"; ctx.textBaseline = "middle"
        for (var a = 0; a < ins.length; ++a) {
            var pp = Geometry.worldToScreen(viewScale, viewX, viewY, comp.x + ins[a].x, comp.y + ins[a].y)
            var dx = ins[a].x, dy = ins[a].y
            var horizontal = Math.abs(dx) >= Math.abs(dy)
            var ox = horizontal ? (dx < 0 ? 1 : -1) * 11 * viewScale : 0
            var oy = horizontal ? 0 : (dy < 0 ? 1 : -1) * 11 * viewScale
            ctx.fillText("EN", pp.x + ox, pp.y + oy)
        }
    }
}
