import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry
import "../MemoryCommon.js" as MC

// 随机存取存储器：端口、属性与读写行为移植自参考 Ram/RamAppearance/RamAttributes。内容可在属性面板的“编辑内容”中查看与修改。
ComponentDefinition {
    typeId: "ram"
    displayName: "RAM"
    category: "存储器"
    categoryOrder: 5
    libraryOrder: 6
    bitWidthEditable: false
    propertyEditor: Component { MemProps {} }
    portDescription: "端口：A 地址；Din 数据输入；D 数据输出；OE 输出使能；WE 写使能；CLK 时钟；LE/BE 行/字节使能；CLR 清除。\n内容在属性面板的“编辑内容”中查看与修改。"
    function sizeSignature(comp) { return (comp.boxW || 0) + "x" + (comp.boxH || 0) }
    function size(comp) { return { w: comp.boxW || 260, h: comp.boxH || 160 } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        MC.paintBox(ctx, comp, sp, w, h, viewScale, isSel, simplify, "#2b3a4a")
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
