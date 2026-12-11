import QtQuick
import ".."
import "../../views/panels/props"
import "../../views/canvas/Geometry.js" as Geometry

// 传输门的共享界面定义：注册后复用，固定世界尺寸为 80×60。
// 模型接口以 portDescription 中的 D、EN→Y 为准；内部 CMOS 图形只作符号示意。
// 标注回调保留按索引画 /EN 与 S 的分支，不代表模型额外增加反使能或双向端口。
// gateDelay 开放延迟编辑，labelYOffset 下移标签；返回 false 后继续公共端口绘制。
ComponentDefinition {
    typeId: "tgate"
    displayName: "传输门"
    category: "传输门 / 晶体管"
    categoryOrder: 3
    libraryOrder: 0
    gateDelay: true
    labelYOffset: 14
    portDescription: "端口：D / EN → Y\nEN=1 时 Y=D；EN=0 时输出高阻 Z"
    function size(comp) { return { w: 80, h: 60 } }
    function paintInputLabel(ctx, k, psp, viewScale) { var t = "tgate"; var simplify = false
        // 晶体管端口标注：G/S
        if (!simplify && (t === "ntran" || t === "ptran")) {
            // 标注颜色
            ctx.fillStyle = "#b388ff"
            // 标注字体
            ctx.font = "bold " + Math.max(9, Math.round(11 * viewScale)) + "px sans-serif"
            // 栅极标注在左侧
            if (k === 0) { ctx.textAlign = "right"; ctx.textBaseline = "middle"; ctx.fillText("G", psp.x - 10 * viewScale, psp.y) }
            // 源极标注在右侧
            else if (k === 1) { ctx.textAlign = "left"; ctx.textBaseline = "middle"; ctx.fillText("S", psp.x + 10 * viewScale, psp.y) }
        // 传输门端口标注：D/EN//EN
        } else if (!simplify && t === "tgate") {
            // 标注颜色
            ctx.fillStyle = "#b388ff"
            // 标注字体
            ctx.font = "bold " + Math.max(9, Math.round(11 * viewScale)) + "px sans-serif"
            // 标注在左侧
            ctx.textAlign = "right"; ctx.textBaseline = "middle"
            // 数据端
            if (k === 0) ctx.fillText("D", psp.x - 10 * viewScale, psp.y)
            // 使能端
            else if (k === 1) ctx.fillText("EN", psp.x - 10 * viewScale, psp.y)
            // 反使能端
            else if (k === 2) ctx.fillText("/EN", psp.x - 10 * viewScale, psp.y)
        }
    }
    function paintOutputLabel(ctx, k2, psp2, viewScale) { var t = "tgate"; var simplify = false
        // 晶体管输出端口标注：D
        if (!simplify && (t === "ntran" || t === "ptran")) {
            // 标注颜色
            ctx.fillStyle = "#b388ff"
            // 标注字体
            ctx.font = "bold " + Math.max(9, Math.round(11 * viewScale)) + "px sans-serif"
            // 漏极标注在右侧
            ctx.textAlign = "left"; ctx.textBaseline = "middle"
            // 绘制 D
            ctx.fillText("D", psp2.x + 10 * viewScale, psp2.y)
        // 传输门输出端口标注：S
        } else if (!simplify && t === "tgate") {
            // 标注颜色
            ctx.fillStyle = "#b388ff"
            // 标注字体
            ctx.font = "bold " + Math.max(9, Math.round(11 * viewScale)) + "px sans-serif"
            // 标注在右侧
            ctx.textAlign = "left"; ctx.textBaseline = "middle"
            // 绘制 S
            ctx.fillText("S", psp2.x + 10 * viewScale, psp2.y)
        }
    }
    function label(comp, circuit) { return "传输门" }
    function paint(ctx, comp, sp, w, h, viewScale, isSel, simplify, circuit) {
        var t = typeId

        // 填充色
        ctx.fillStyle = "#1f1a2e"
        // 描边色
        ctx.strokeStyle = isSel ? "#ffffff" : "#9c27b0"
        // 线宽
        ctx.lineWidth = isSel ? 3 : 2
        // 圆角矩形
        Geometry.roundRect(ctx, sp.x, sp.y, w, h, 4 * viewScale); ctx.fill(); ctx.stroke()
        // 非简化模式才画符号
        if (!simplify) {
            // 沟道左界
            var chanL = sp.x + w * 0.32
            // 沟道右界
            var chanR = sp.x + w * 0.68
            // PMOS 行 y
            var pY = sp.y + h * 0.30
            // NMOS 行 y
            var nY = sp.y + h * 0.70
            // 栅极 x
            var gateX = sp.x + w * 0.24
            // 栅极半高
            var gateHalf = h * 0.10
            // 小圆点半径
            var dotR = 2.2 * viewScale
            // 符号颜色
            ctx.strokeStyle = isSel ? "#ffffff" : "#b388ff"
            // 符号线宽
            ctx.lineWidth = Math.max(1.2, 1.6 * viewScale)
            // 左沟道竖线
            ctx.beginPath(); ctx.moveTo(chanL, pY); ctx.lineTo(chanL, nY); ctx.stroke()
            // 右沟道竖线
            ctx.beginPath(); ctx.moveTo(chanR, pY); ctx.lineTo(chanR, nY); ctx.stroke()
            // 上横线
            ctx.beginPath(); ctx.moveTo(chanL, pY); ctx.lineTo(chanR, pY); ctx.stroke()
            // 上栅极竖线
            ctx.beginPath(); ctx.moveTo(gateX, pY - gateHalf); ctx.lineTo(gateX, pY + gateHalf); ctx.stroke()
            // PMOS 栅极小圆
            ctx.beginPath(); ctx.arc(gateX - dotR * 1.6, pY, dotR, 0, Math.PI * 2); ctx.stroke()
            // 下横线
            ctx.beginPath(); ctx.moveTo(chanL, nY); ctx.lineTo(chanR, nY); ctx.stroke()
            // 下栅极竖线
            ctx.beginPath(); ctx.moveTo(gateX, nY - gateHalf); ctx.lineTo(gateX, nY + gateHalf); ctx.stroke()
        }
    // CMOS 示意符号已绘制，下面按标签偏移绘制类型文字。
    
        if (simplify) return false
        var bw = comp.bitWidth || 1
        var base = comp.displayBase || "bin"

        var text = label(comp, circuit)
        if (text.length > 0) { ctx.fillStyle = "#e0e0e0"; ctx.font = Math.max(8, Math.round(11 * viewScale)) + "px sans-serif"; ctx.textAlign = "center"; ctx.textBaseline = "middle"; ctx.fillText(text, sp.x + w / 2, sp.y + h / 2 + labelYOffset * viewScale) }

        return false
    }
}

