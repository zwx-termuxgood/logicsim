import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 指示灯的共享界面定义：注册后复用，从 comp.inputPortValues[0] 读取待显示信号。
// displayBase 开放进制选择，LedProps 编辑颜色；comp.color 缺省使用金色。
// 尺寸随位宽增大；二进制逐位画灯，Z/E 使用固定状态色，其余进制显示格式化文本。
// 返回 false 使公共流程继续绘制端口和名称；本定义不改变仿真状态。
ComponentDefinition {
    typeId: "led"
    displayName: "LED"
    category: "输入输出"
    categoryOrder: 0
    libraryOrder: 3
    displayBase: true
    propertyEditor: Component { LedProps {} }
    function size(comp) { return { w: Math.max(50, (comp.bitWidth || 1) * 22 + 8), h: 40 } }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var t = typeId

        // 底色
        ctx.fillStyle = "#2a2a2a"
        // 开始路径
        ctx.beginPath()
        // 圆，半径取宽高较小者一半
        ctx.arc(sp.x + w / 2, sp.y + h / 2, Math.min(w, h) / 2, 0, Math.PI * 2)
        // 填充
        ctx.fill()
        // 描边色
        ctx.strokeStyle = isSel ? "#ffffff" : "#555555"
        // 线宽
        ctx.lineWidth = isSel ? 3 : 2
        // 描边
        ctx.stroke()
    // 指示灯底座已绘制，下面显示各位灯色或格式化数值。
    
        if (simplify) return false
        var bw = comp.bitWidth || 1
        var base = comp.displayBase || "bin"

        // LED 输入值字符串
        var lvStr = ""
        // 有输入端口值则取第一个
        if (comp.inputPortValues && comp.inputPortValues.length > 0)
            lvStr = comp.inputPortValues[0] || ""
        // LED 颜色，缺省金色
        var ledColor = comp.color || "#ffd700"
        // 光晕：用径向渐变代替 shadowBlur（shadowBlur 在 Canvas 里非常慢）
        function halo(cx, cy, r0, ext) {
            if (viewScale < 0.25) return
            var g = ctx.createRadialGradient(cx, cy, r0 * 0.6, cx, cy, r0 + ext)
            g.addColorStop(0, ledColor); g.addColorStop(1, "rgba(0,0,0,0)")
            ctx.save(); ctx.globalAlpha = 0.45; ctx.fillStyle = g
            ctx.beginPath(); ctx.arc(cx, cy, r0 + ext, 0, Math.PI * 2); ctx.fill(); ctx.restore()
        }
        // 非二进制：整串格式化后居中显示
        if (base !== "bin") {
            // 任一位为 1：整个底座点亮并带光晕
            if (lvStr.indexOf("1") >= 0) {
                halo(sp.x + w / 2, sp.y + h / 2, Math.min(w, h) / 2, 14 * viewScale)
                ctx.save()
                ctx.globalAlpha = 0.85; ctx.fillStyle = ledColor
                ctx.beginPath(); ctx.arc(sp.x + w / 2, sp.y + h / 2, Math.min(w, h) / 2, 0, Math.PI * 2); ctx.fill()
                ctx.restore()
            }
            // 格式化 LED 值
            var ldStr = circuit.formatValue(lvStr, base, bw)
            // 文字用 LED 颜色；点亮时底座就是 LED 色，文字改深色保持可读
            ctx.fillStyle = lvStr.indexOf("1") >= 0 ? "#111111" : ledColor
            // 等宽字体
            ctx.font = Math.max(9, Math.round(13 * viewScale)) + "px monospace"
            // 居中
            ctx.textAlign = "center"; ctx.textBaseline = "middle"
            // 绘制字符串
            ctx.fillText(ldStr, sp.x + w / 2, sp.y + h / 2)
        // 二进制：逐位点亮整个单元（亮起时覆盖整个组件并向外溢出一圈光晕）
        } else {
            // 先画所有亮位的光晕，再画各格，避免光晕盖住相邻格
            for (var ih = 0; ih < bw; ++ih) {
                if (ih < lvStr.length && lvStr.charAt(ih) === '1') {
                    if (bw === 1) halo(sp.x + w / 2, sp.y + h / 2, Math.min(w, h) / 2, 14 * viewScale)
                    else halo(sp.x + (3 + ih * 22 + 11) * viewScale, sp.y + h / 2, Math.max(11 * viewScale, h / 2), 12 * viewScale)
                }
            }
            for (var i3 = 0; i3 < bw; ++i3) {
                var ch3 = (i3 < lvStr.length) ? lvStr.charAt(i3) : '0'
                var lit = ch3 === '1'
                var col3 = lit ? ledColor : (ch3 === 'Z') ? "#ffb74d" : (ch3 === 'E') ? "#e05252" : "#2a2a2a"
                ctx.save()
                ctx.fillStyle = col3
                ctx.beginPath()
                if (bw === 1) {
                    // 单位 LED：整个圆形底座点亮
                    ctx.arc(sp.x + w / 2, sp.y + h / 2, Math.min(w, h) / 2, 0, Math.PI * 2)
                } else {
                    // 多位 LED：该位占据的整格（整个组件高度）点亮
                    var cx0 = sp.x + (3 + i3 * 22) * viewScale
                    Geometry.roundRect(ctx, cx0, sp.y + 2 * viewScale, 22 * viewScale, h - 4 * viewScale, 6 * viewScale)
                }
                ctx.fill()
                ctx.restore()
                ctx.strokeStyle = lit ? "#ffffff" : (ch3 === 'E') ? "#e05252" : (ch3 === 'Z') ? "#ffb74d" : "#444444"
                ctx.globalAlpha = lit ? 0.35 : 1
                ctx.lineWidth = 1.5 * viewScale
                ctx.stroke()
                ctx.globalAlpha = 1
            }
        }
    // 指示内容已绘制，返回公共流程继续绘制端口。
    
        return false
    }
}

