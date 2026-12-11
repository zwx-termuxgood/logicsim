import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// RGB 视频：行为移植自参考 Video.java（时钟上升沿且 WE=1 时在 (X,Y) 写入一个像素；RST 可异步或同步清屏）。
ComponentDefinition {
    id: videoDef
    typeId: "video"
    displayName: "RGB 视频"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 6
    bitWidthEditable: false
    propertyEditor: Component { VideoProps {} }
    portDescription: "端口（底边从左到右）：RST 复位、CLK 时钟、WE 写使能、X、Y、DATA 颜色。\nCLK 上升沿且 WE=1 时在 (X,Y) 画一个像素；RST=1 清屏。"
    // 每个视频元件最近一次使用的图像地址，用于卸载旧图避免缓存无限增长
    property var lastUrls: ({})
    function sizeSignature(comp) { return (comp.boxW || 0) + "x" + (comp.boxH || 0) }
    function size(comp) { return { w: comp.boxW || 280, h: comp.boxH || 280 } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var k = w / (comp.boxW || w)
        ctx.fillStyle = "#1e1e1e"
        ctx.beginPath(); ctx.roundRect ? ctx.roundRect(sp.x, sp.y, w, h, 6 * k) : ctx.rect(sp.x, sp.y, w, h)
        ctx.fill()
        ctx.strokeStyle = isSel ? "#ffffff" : "#bbbbbb"; ctx.lineWidth = isSel ? 3 : 2
        ctx.strokeRect(sp.x, sp.y, w, h)
        if (simplify) return false
        var s = comp.scale || 2, pw = comp.width || 128, ph = comp.height || 128
        var ix = sp.x + 7 * k, iy = sp.y + 7 * k
        var iw = s * pw * k, ih = s * ph * k
        ctx.strokeStyle = "#777777"; ctx.lineWidth = 1
        ctx.strokeRect(ix - k, iy - k, iw + 2 * k, ih + 2 * k)
        ctx.fillStyle = "#000000"; ctx.fillRect(ix, iy, iw, ih)
        if (comp.memKey && circuit) {
            var url = "image://logicsimvideo/" + comp.memKey + "?" + circuit.memRevision
            var cv = ctx.canvas
            var prev = lastUrls[comp.memKey]
            ctx.imageSmoothingEnabled = false
            if (cv.isImageLoaded(url)) {
                ctx.drawImage(url, ix, iy, iw, ih)
                if (prev && prev !== url) cv.unloadImage(prev)
                lastUrls[comp.memKey] = url
            } else {
                cv.loadImage(url)
                if (prev && cv.isImageLoaded(prev)) ctx.drawImage(prev, ix, iy, iw, ih)
            }
            // 闪烁的光标点：每秒闪烁，位置为最近一次写入的坐标
            if ((comp.cursor || "Blinking Dot") === "Blinking Dot" && (Math.floor(Date.now() / 1000) % 2 === 0)) {
                var cur = circuit.videoCursor(comp.id)
                if (cur && cur.x >= 0 && cur.x < pw && cur.y >= 0 && cur.y < ph) {
                    ctx.fillStyle = cur.color
                    ctx.fillRect(ix + cur.x * s * k, iy + cur.y * s * k, s * k, s * k)
                }
            }
        }
        return false
    }
    function paintPortNames(ctx, comp, ins, outs, viewScale, viewX, viewY) {
        var names = ["RST", "CLK", "WE", "X", "Y", "DATA"]
        ctx.font = Math.max(9, Math.round(12 * viewScale)) + "px sans-serif"
        ctx.fillStyle = "#ffffff"; ctx.textAlign = "center"; ctx.textBaseline = "middle"
        for (var a = 0; a < ins.length && a < names.length; ++a) {
            var pp = Geometry.worldToScreen(viewScale, viewX, viewY, comp.x + ins[a].x, comp.y + ins[a].y)
            var dx = ins[a].x, dy = ins[a].y
            var horizontal = Math.abs(dx) >= Math.abs(dy)
            var ox = horizontal ? (dx < 0 ? 1 : -1) * 16 * viewScale : 0
            var oy = horizontal ? 0 : (dy < 0 ? 1 : -1) * 15 * viewScale
            ctx.fillText(names[a], pp.x + ox, pp.y + oy)
        }
    }
}
