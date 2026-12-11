.pragma library
// RAM / ROM / Flash 共用的界面辅助：端口名称（顺序与 C++ Stateful::memLayout 一致）与外框绘制。

function isRom(c) { return c.type === "rom" }
function lineMode(c) { return isRom(c) || c.enables === "line" }
function lineCount(c) {
    var l = c.lines || "single"
    return l === "dual" ? 2 : l === "quad" ? 4 : l === "octo" ? 8 : 1
}
function sync(c) { var t = c.trigger || "rising"; return t === "rising" || t === "falling" }
function dataLines(c) { return (lineMode(c)) ? lineCount(c) : 1 }
function beCount(c) {
    if (isRom(c) || lineMode(c)) return 0
    if ((c.byteEnables || "none") !== "bus" || !sync(c)) return 0
    var d = c.dataBits || 8
    return d > 8 ? ((d + 7) >> 3) : 0
}

function inputNames(c) {
    var n = ["A"]
    if (isRom(c)) return n
    var nd = dataLines(c)
    for (var i = 0; i < nd; ++i) n.push(nd > 1 ? "Din" + i : "Din")
    if (!lineMode(c)) n.push("OE")
    n.push("WE")
    var hasClk = !(!sync(c) && !lineMode(c))
    if (hasClk) n.push("CLK")
    if (lineMode(c) && lineCount(c) > 1) for (var l = 0; l < lineCount(c); ++l) n.push("LE" + l)
    for (var b = 0; b < beCount(c); ++b) n.push("BE" + b)
    if (c.clearPin) n.push("CLR")
    return n
}
function outputNames(c) {
    var nd = dataLines(c), n = []
    for (var i = 0; i < nd; ++i) n.push(nd > 1 ? "D" + i : "D")
    return n
}

function title(c) {
    return c.type === "rom" ? "ROM" : c.type === "flash" ? "FLASH" : "RAM"
}
function sizeText(c) {
    var a = c.addrBits || 8, d = c.dataBits || 8
    return (Math.pow(2, a)) + " × " + d + " 位"
}

function paintBox(ctx, c, sp, w, h, viewScale, isSel, simplify, fill) {
    ctx.fillStyle = fill
    ctx.fillRect(sp.x, sp.y, w, h)
    ctx.strokeStyle = isSel ? "#ffffff" : "#bbbbbb"
    ctx.lineWidth = isSel ? 3 : 2
    ctx.strokeRect(sp.x, sp.y, w, h)
    if (simplify) return
    ctx.fillStyle = "#e8e8e8"
    ctx.textAlign = "center"; ctx.textBaseline = "middle"
    ctx.font = "bold " + Math.max(9, Math.round(18 * viewScale)) + "px sans-serif"
    ctx.fillText(title(c), sp.x + w / 2, sp.y + h / 2 - 9 * viewScale)
    ctx.font = Math.max(7, Math.round(11 * viewScale)) + "px sans-serif"
    ctx.fillStyle = "#aaaaaa"
    ctx.fillText(sizeText(c), sp.x + w / 2, sp.y + h / 2 + 10 * viewScale)
}
