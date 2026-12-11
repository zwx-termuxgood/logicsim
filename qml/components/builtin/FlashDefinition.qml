import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry
import "../MemoryCommon.js" as MC

// 闪存：行为与 RAM 完全相同，区别是内容永久保存，并在保存电路时自动写入电路文件。
ComponentDefinition {
    typeId: "flash"
    displayName: "闪存 Flash"
    category: "存储器"
    categoryOrder: 5
    libraryOrder: 8
    bitWidthEditable: false
    propertyEditor: Component { MemProps {} }
    portDescription: "端口同 RAM。内容永久保存，保存电路时自动写入电路文件。"
    function sizeSignature(comp) { return (comp.boxW || 0) + "x" + (comp.boxH || 0) }
    function size(comp) { return { w: comp.boxW || 260, h: comp.boxH || 160 } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        MC.paintBox(ctx, comp, sp, w, h, viewScale, isSel, simplify, "#2b4a3a")
        return false
    }
    function paintPortNames(ctx, comp, ins, outs, viewScale, viewX, viewY) {
        ctx.font = Math.max(9, Math.round(12 * viewScale)) + "px sans-serif"
        ctx.fillStyle = "#ffffff"; ctx.textBaseline = "middle"
        var inN = MC.inputNames(comp), outN = MC.outputNames(comp)
        function put(list, names, rightSide) {
            for (var a = 0; a < list.length && a < names.length; ++a) {
                var pp = Geometry.worldToScreen(viewScale, viewX, viewY, comp.x + list[a].x, comp.y + list[a].y)
                var dx = list[a].x, dy = list[a].y
                var horizontal = Math.abs(dx) >= Math.abs(dy)
                if (horizontal) { ctx.textAlign = dx < 0 ? "left" : "right"; ctx.fillText(names[a], pp.x + (dx < 0 ? 11 : -11) * viewScale, pp.y) }
                else { ctx.textAlign = "center"; ctx.fillText(names[a], pp.x, pp.y + (dy < 0 ? 13 : -13) * viewScale) }
            }
        }
        put(ins, inN, false); put(outs, outN, true)
    }
}
