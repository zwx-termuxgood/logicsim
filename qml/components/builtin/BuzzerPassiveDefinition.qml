import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 无源蜂鸣器：行为与参考 Logisim 的 Buzzer 一致，由引脚给出频率、使能、音量与占空比。
// 引脚：F=频率(14 位)，EN=使能，V=音量，PW=占空比(8 位)。外观沿用参考图标的同心圆。
ComponentDefinition {
    typeId: "buzzerp"
    displayName: "无源蜂鸣器"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 5
    bitWidthEditable: false
    propertyEditor: Component { BuzzerPassiveProps {} }
    portDescription: "端口：F 频率(14位) / EN 使能 / V 音量 / PW 占空比(8位)\nEN=1 发声；频率 20~20000Hz 之外不发声；\n未连接时：频率 440Hz、占空比 128、音量 0.5"
    function size(comp) { return { w: 40, h: 40 } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var on = comp.inputPortValues && comp.inputPortValues.length > 1 && comp.inputPortValues[1] === "1"
        var cx = sp.x + w / 2, cy = sp.y + h / 2
        var k = w / 40
        ctx.fillStyle = "#3a3a3a"
        ctx.beginPath(); ctx.arc(cx, cy, 20 * k, 0, Math.PI * 2); ctx.fill()
        if (simplify) {
            ctx.strokeStyle = isSel ? "#ffffff" : "#999999"; ctx.lineWidth = isSel ? 3 : 2
            ctx.stroke()
            return false
        }
        ctx.strokeStyle = on ? "#58a6ff" : "#808080"; ctx.lineWidth = 2 * k
        for (var r = 8; r <= 16; r += 4) {
            ctx.beginPath(); ctx.arc(cx, cy, r * k, 0, Math.PI * 2); ctx.stroke()
        }
        ctx.strokeStyle = "#3a3a3a"
        ctx.beginPath(); ctx.moveTo(sp.x + 4 * k, cy); ctx.lineTo(sp.x + 36 * k, cy)
        ctx.moveTo(cx, sp.y + 4 * k); ctx.lineTo(cx, sp.y + 36 * k); ctx.stroke()
        ctx.fillStyle = "#000000"
        ctx.beginPath(); ctx.arc(cx, cy, 5 * k, 0, Math.PI * 2); ctx.fill()
        ctx.strokeStyle = isSel ? "#ffffff" : "#bbbbbb"; ctx.lineWidth = isSel ? 3 : 2
        ctx.beginPath(); ctx.arc(cx, cy, 20 * k, 0, Math.PI * 2); ctx.stroke()
        return false
    }
    function paintPortNames(ctx, comp, ins, outs, viewScale, viewX, viewY) {
        var names = ["F", "EN", "V", "PW"]
        ctx.font = Math.max(7, Math.round(9 * viewScale)) + "px sans-serif"
        ctx.fillStyle = "#cccccc"; ctx.textAlign = "center"; ctx.textBaseline = "middle"
        for (var a = 0; a < ins.length && a < names.length; ++a) {
            var pp = Geometry.worldToScreen(viewScale, viewX, viewY, comp.x + ins[a].x, comp.y + ins[a].y)
            var dx = ins[a].x, dy = ins[a].y
            var horizontal = Math.abs(dx) >= Math.abs(dy)
            var ox = horizontal ? (dx < 0 ? 1 : -1) * 11 * viewScale : 0
            var oy = horizontal ? 0 : (dy < 0 ? 1 : -1) * 11 * viewScale
            ctx.fillText(names[a], pp.x + ox, pp.y + oy)
        }
    }
}
