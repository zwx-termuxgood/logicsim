.pragma library
// 声明为共享 JS 库：供多个 QML 文件 import 使用，不绑定到某个 QML 实例

// 与后端 Grid::snap/llround 一致：负半值也远离零取整。
function roundInteger(value) {
    return value < 0 ? -Math.round(-value) : Math.round(value)
}

// 定义"在屏幕坐标附近查找最近端口"辅助函数
function findPortAt(main, cv, sx, sy) {
    // 取缓存的元件列表
    var comps = main.cachedComps
    // 最佳命中结果，初值 null
    var best = null
    // 最佳距离平方，初值 900（即 30px 容差的平方）
    var bestDist = 900
    // 遍历所有元件
    for (var i = 0; i < comps.length; i++) {
        // 当前元件
        var c = comps[i]
        // 该元件的输出端口几何列表
        var outs = main.outPortsById[c.id] || []
        // 遍历输出端口
        for (var k = 0; k < outs.length; k++) {
            // 端口相对偏移
            var p = outs[k]
            // 端口屏幕坐标
            var pp = cv.worldToScreen(c.x + p.x, c.y + p.y)
            // 鼠标与端口屏幕偏移
            var dx = sx - pp.x, dy = sy - pp.y
            // 距离平方
            var d = dx*dx + dy*dy
            // 更近则更新最佳
            if (d < bestDist) {
                // 更新最佳距离
                bestDist = d
                // 记录命中结果（元件 id、端口索引、是否输出）
                best = { compId: c.id, portIdx: k, isOutput: true }
            }
        }
        // 该元件的输入端口几何列表
        var ins = main.inPortsById[c.id] || []
        // 遍历输入端口
        for (var k2 = 0; k2 < ins.length; k2++) {
            // 端口相对偏移
            var p2 = ins[k2]
            // 端口屏幕坐标
            var pp2 = cv.worldToScreen(c.x + p2.x, c.y + p2.y)
            // 鼠标与端口屏幕偏移
            var dx2 = sx - pp2.x, dy2 = sy - pp2.y
            // 距离平方
            var d2 = dx2*dx2 + dy2*dy2
            // 更近则更新最佳
            if (d2 < bestDist) {
                // 更新最佳距离
                bestDist = d2
                // 记录命中结果（输入端口）
                best = { compId: c.id, portIdx: k2, isOutput: false }
            }
        }
    }
    // 返回最佳命中（未命中为 null）
    return best
}

// 定义"综合出当前生效线型"辅助函数
function resolveEffectiveWireType(main) {
    // 取全局连线模式
    var wm = main.circuitRef.wireMode
    // ortho 模式强制 ortho
    if (wm === "ortho") return "ortho"
    // bezier 模式强制 bezier
    if (wm === "bezier") return "bezier"
    // switchable 模式用当前线型
    var cwt = main.circuitRef.currentWireType
    // 当前线型为 ortho 则返回 ortho，否则返回 bezier
    return (cwt === "ortho") ? "ortho" : "bezier"
}

// 定义"把鼠标位置吸附到端口或网格"辅助函数
function snapWorldPoint(main, cv, mouse) {
    // 先尝试命中端口
    var port = findPortAt(main, cv, mouse.x, mouse.y)
    // 命中端口：返回端口世界坐标
    if (port) {
        // 取端口世界坐标
        var ep = cv.portPos(port.compId, port.portIdx, port.isOutput)
        // 返回坐标与命中端口信息
        return { x: ep.x, y: ep.y, port: port }
    }
    // 未命中端口：世界坐标按 10px 网格取整
    var wp = cv.screenToWorld(mouse.x, mouse.y)
    var hit = main.circuitRef.wireAtPoint(wp.x, wp.y, 15 / Math.max(0.1, main.viewScale))
    if (hit) {
        var segmentPoint = snapToWire(main, hit, wp.x, wp.y)
        if (segmentPoint) return { x: segmentPoint.x, y: segmentPoint.y, port: null }
    }
    // 返回取整后的世界坐标，port 为 null 表示未命中端口
    return {
        // x 网格化到 10px
        x: roundInteger(wp.x / 10) * 10,
        // y 网格化到 10px
        y: roundInteger(wp.y / 10) * 10,
        // 未命中端口
        port: null
    }
}

// 定义"把点吸附到某根 ortho 线的最近点上"辅助函数
function snapToWire(main, wireId, wx, wy) {
    var wire = main.circuitRef.getWire(wireId)
    return wire && wire.path ? projectToPath(wire.path, wx, wy, true) : null
}

// 只在原整数正交段上投影；钳位使用命中段而非整条线首尾。
function projectToPath(path, wx, wy, freeGrid) {
    var gx = freeGrid ? roundInteger(wx / 10) * 10 : roundInteger(wx)
    var gy = freeGrid ? roundInteger(wy / 10) * 10 : roundInteger(wy)
    var best = null, bestD = Infinity
    for (var i = 0; i + 1 < path.length; ++i) {
        var a = path[i], b = path[i + 1], x, y
        if (a.y === b.y) {
            x = Math.max(Math.min(a.x, b.x), Math.min(Math.max(a.x, b.x), gx))
            y = a.y
        } else if (a.x === b.x) {
            x = a.x
            y = Math.max(Math.min(a.y, b.y), Math.min(Math.max(a.y, b.y), gy))
        } else continue
        var d = (wx - x) * (wx - x) + (wy - y) * (wy - y)
        if (d < bestD) { bestD = d; best = { x: x, y: y, segment: i } }
    }
    return best
}

// 预览与提交共享裁剪结果，保留未裁剪侧的每个原始拐点。
function shortenPreview(main, wx, wy) {
    var candidates = main.shortenWireCandidates || []
    for (var i = 0; i < candidates.length; ++i) {
        var c = candidates[i], p = projectToPath(c.path, wx, wy)
        if (!p) continue
        // 距离仅用于鼠标命中，不参与整数拓扑判断。
        var tolerance = 15 / Math.max(0.1, main.viewScale)
        if (Math.abs(wx - p.x) > tolerance || Math.abs(wy - p.y) > tolerance) continue
        var operated = c.shrinkFront ? c.path[0] : c.path[c.path.length - 1]
        if (p.x === operated.x && p.y === operated.y) continue
        // 自交/重复坐标从被操作端搜索，必须与后端 clippedPath 完全一致。
        for (var n = 0; n + 1 < c.path.length; ++n) {
            var segment = c.shrinkFront ? n : c.path.length - 2 - n
            var a = c.path[segment], b = c.path[segment + 1]
            if ((a.x === b.x && p.x === a.x && p.y >= Math.min(a.y, b.y) && p.y <= Math.max(a.y, b.y)) ||
                (a.y === b.y && p.y === a.y && p.x >= Math.min(a.x, b.x) && p.x <= Math.max(a.x, b.x))) {
                p.segment = segment
                break
            }
        }
        var endpoint = { x: p.x, y: p.y }
        var clipped = c.shrinkFront ? [endpoint].concat(c.path.slice(p.segment + 1))
                                   : c.path.slice(0, p.segment + 1).concat([endpoint])
        clipped = clipped.filter(function(point, index, points) {
            return index === 0 || point.x !== points[index - 1].x || point.y !== points[index - 1].y
        })
        return { id: c.id, shrinkFront: c.shrinkFront, x: p.x, y: p.y, path: clipped }
    }
    return null
}

// 定义"更新正交连线预览的拐角方向"辅助函数
function updateWiringDirection(main, sx, sy, wx, wy) {
    // 方向常量：1 横优先，2 竖优先
    var H = 1, V = 2
    // 起终点是否同 x
    var sameX = wx === sx
    // 起终点是否同 y
    var sameY = wy === sy
    // 当前方向
    var dir = main.wiringDirection
    // 尚未确定方向：按位移主分量确定
    if (dir === 0) {
        // 横向有位移则横优先
        if (!sameX) dir = H
        // 否则纵向有位移则竖优先
        else if (!sameY) dir = V
    // 当前横优先但已同 x：若也同 y 则复位，否则切竖优先
    } else if (dir === H && sameX) {
        // 完全重合则复位
        if (sameY) dir = 0
        // 否则切换为竖优先
        else dir = V
    // 当前竖优先但已同 y：若也同 x 则复位，否则切横优先
    } else if (dir === V && sameY) {
        // 完全重合则复位
        if (sameX) dir = 0
        // 否则切换为横优先
        else dir = H
    }
    // 写回方向
    main.wiringDirection = dir
}

// 整数世界坐标的严格段内判断，不使用屏幕命中容差。
function pointOnSegInterior(px, py, x1, y1, x2, y2) {
    return (y1 === y2 && py === y1 && px > Math.min(x1, x2) && px < Math.max(x1, x2)) ||
           (x1 === x2 && px === x1 && py > Math.min(y1, y2) && py < Math.max(y1, y2))
}

// 定义"查找起点处可缩短的连线"辅助函数：起点落在某线端点附近即为其缩短候选
function findShortenTargetAt(main, wx, wy) {
    // 候选连线 id 列表
    var wids = []
    // 遍历所有缓存连线
    for (var i = 0; i < main.cachedWires.length; i++) {
        // 当前连线
        var w = main.cachedWires[i]
        // 只处理 ortho 线
        if ((w.wireType || "bezier") !== "ortho") continue
        // 无效路径跳过
        if (!w.path || w.path.length < 2) continue
        // 首顶点
        var p0 = w.path[0]
        // 末顶点
        var pn = w.path[w.path.length - 1]
        // 操作端由手势起点精确确定；保存原路径供整个手势裁剪。
        if ((p0.x === wx && p0.y === wy) || (pn.x === wx && pn.y === wy)) {
            wids.push({ id: w.id, shrinkFront: p0.x === wx && p0.y === wy,
                        path: w.path.map(function(p) { return { x: p.x, y: p.y } }) })
        }
    }
    // 返回候选列表
    return wids
}

// 定义"从端口开始拉线"辅助函数
function startWiringFromPort(main, cv, onPort) {
    // 起点世界坐标
    var startPt = cv.portPos(onPort.compId, onPort.portIdx, onPort.isOutput)
    // 记录起点元件
    main.wiringFromComp = onPort.compId
    // 记录起点端口
    main.wiringFromPort = onPort.portIdx
    // 记录起点是否为输出端口
    main.wiringStartIsOutput = onPort.isOutput
    // 进入拉线状态
    main.wiring = true
    // 记录起点世界 x
    main.wiringStartX = startPt.x
    // 记录起点世界 y
    main.wiringStartY = startPt.y
    // 起点屏幕坐标
    var ss = cv.worldToScreen(startPt.x, startPt.y)
    // 预览终点 x 初始化为起点
    main.wireEndX = ss.x
    // 预览终点 y 初始化为起点
    main.wireEndY = ss.y
    // 方向复位
    main.wiringDirection = 0
    // 清空选中连线
    main.selectedWireId = ""
    main.selectedIds = []
}

// 定义"从连线中间开始拉线（T 型接入）"辅助函数
function startWiringFromWire(main, cv, snapPt) {
    // 无起点元件
    main.wiringFromComp = ""
    // 无起点端口
    main.wiringFromPort = -1
    // 视为输出侧起步（从线中间引出等价于从网络引出）
    main.wiringStartIsOutput = true
    // 进入拉线状态
    main.wiring = true
    // 记录起点世界 x
    main.wiringStartX = snapPt.x
    // 记录起点世界 y
    main.wiringStartY = snapPt.y
    // 起点屏幕坐标
    var ss = cv.worldToScreen(snapPt.x, snapPt.y)
    // 预览终点 x 初始化为起点
    main.wireEndX = ss.x
    // 预览终点 y 初始化为起点
    main.wireEndY = ss.y
    // 方向复位
    main.wiringDirection = 0
    // 清空选中连线
    main.selectedWireId = ""
    main.selectedIds = []
}

// 定义"控制模式下非二进制输入框递增"辅助函数
// 语义：点一下即 +1；到达该进制可表示的最大值后再点归 0；
//      十六进制/无符号十进制/有符号十进制/浮点全部按"递增→溢出归零"处理。
// 与原来的 toggleInput() 区别：
//   原实现是整字翻转，0 点一下直接跳到全 1（最大值），再点又跳回 0，
//   中间没有任何过渡，用户感受就是"0 ↔ 最大值"两个状态。
//   这里改为连续递增，符合操作直觉。
function incrementNonBinaryInput(main, comp, base) {
    // 元件 id
    var id = comp.id
    // 位宽，钳位到 [1,64]
    var bw = comp.bitWidth || 1
    if (bw < 1) bw = 1
    if (bw > 64) bw = 64

    // 取当前按进制格式化后的字符串（getInputAsString 会按 displayBase 转换）
    var curStr = main.circuitRef.getInputAsString(id)
    if (curStr === undefined || curStr === null) curStr = ""

    // 解析当前值
    var cur = 0
    if (base === "hex") {
        // hex 是无符号；空串按 0 处理
        if (curStr.length === 0) curStr = "0"
        cur = parseInt(curStr, 16)
        if (isNaN(cur)) cur = 0
    } else if (base === "udec" || base === "sdec") {
        // 十进制：直接按 10 进制解析
        cur = parseInt(curStr, 10)
        if (isNaN(cur)) cur = 0
    } else if (base === "f32" || base === "f64") {
        // 浮点：按 10 进制浮点解析
        cur = parseFloat(curStr)
        if (isNaN(cur)) cur = 0
    } else {
        // 未知进制，不做处理
        return
    }

    // 按进制计算下一个值
    var next
    if (base === "hex" || base === "udec") {
        // 无符号整数：最大 2^bw - 1（大位宽用安全整数上限兜底）
        var maxU = (bw <= 52) ? (Math.pow(2, bw) - 1) : Number.MAX_SAFE_INTEGER
        next = Math.floor(cur) + 1
        if (next > maxU) next = 0
    } else if (base === "sdec") {
        // 有符号整数：最大 2^(bw-1) - 1；
        // 用户明确要求"到最大值再点是归零"，所以溢出直接归 0（不跳到负最小值）
        var maxS = (bw <= 52) ? (Math.pow(2, bw - 1) - 1) : Number.MAX_SAFE_INTEGER
        next = Math.floor(cur) + 1
        if (next > maxS) next = 0
    } else {
        // 浮点：+1.0；上限用 2^(bw-1) - 1（大位宽用 1e15 兜底，避免 JS 精度问题）
        var maxF = (bw <= 52) ? (Math.pow(2, bw - 1) - 1) : 1e15
        next = cur + 1.0
        if (!isFinite(next) || next > maxF) next = 0
    }

    // 格式化为目标进制的字符串
    var nextStr
    if (base === "hex") {
        // 十六进制：大写，无前导 0；setInputFromString 内部会按 bw 低位对齐
        nextStr = Math.floor(next).toString(16).toUpperCase()
    } else if (base === "udec" || base === "sdec") {
        // 十进制整数
        nextStr = String(Math.floor(next))
    } else {
        // 浮点：整数就不带小数点，非整数正常 tostring
        // 去掉 JS 浮点加法的尾部误差（如 0.1+1 的长尾），保持十进制显示干净
        nextStr = String(parseFloat(next.toPrecision(base === "f32" ? 9 : 15)))
    }

    // 写回（setInputFromString 内部会按组件当前 displayBase 解析 nextStr）
    var err = main.circuitRef.setInputFromString(id, nextStr)
    if (err && err.length > 0) {
        // 写入失败（解析错误 / 越界等），在状态栏提示用户
        main.statusText = "递增失败：" + err
    }
}

// 前后端各记录一次起点，后续只传累计目标，不假定被拒绝的更新已应用。
function beginSelectionDrag(main, wp) {
    main.draggingSelection = main.circuitRef.beginSelectionMove(main.selectedIds)
    main.lastDragWorldX = wp.x
    main.lastDragWorldY = wp.y
}

// 定义"鼠标按下"处理函数
function onPressed(main, cv, mouse) {
    // 记录鼠标 x，供平移使用
    cv.lastMouseX = mouse.x
    // 记录鼠标 y，供平移使用
    cv.lastMouseY = mouse.y
    // 鼠标世界坐标
    var wp = cv.screenToWorld(mouse.x, mouse.y)
    // 是否可编辑
    var editable = !main.circuitViewOnly

    // ★ 修复：在画布上按下任意位置，都意味着用户离开了左面板的
    //   "子电路选择"状态。若不清空 selectedSubId：
    //     · SubcircuitPanel.visible = (selSubId !== "" && mode !== "select")
    //       会一直为 true，子电路属性面板"粘住"不消失；
    //     · 元件属性组 visible 的判定里有 selSubId === ""，被它挡住，
    //       点击元件后元件属性也显示不出来。
    //   因此在 onPressed 最开始统一清空，覆盖 select 命中元件、select
    //   命中空白框选、edit 命中端口/连线/元件、空白平移、放置元件等
    //   所有"用户在画布上按下"的路径，无需逐分支重复。
    main.selectedSubId = ""

    // 正在放置元件：在点击处放置并退出放置态
    if (editable && main.mode === "edit" && main.placingType !== "") {
        // 子电路实例需带 subId
        var subId = main.placingType === "sub" ? main.placingSubId : ""
        // 添加元件，返回新 id
        var newId = main.circuitRef.addComponent(main.placingType, wp.x, wp.y,
                                                 main.placingBitWidth,
                                                 main.placingInputCount,
                                                 subId)
        // 添加失败提示
        if (newId === "") main.statusText = "⚠ 无法放置"
        // 成功则选中新元件
        else {
            // 选中新元件
            main.selectedCompId = newId
            // 清空选中连线
            main.selectedWireId = ""
            // 刷新选中信息
            main.refreshSel()
        }
        // 退出放置态
        main.placingType = ""
        // 清空待放置子电路 id
        main.placingSubId = ""
        // 放置完成，结束处理
        return
    }

    // 元件列表
    var comps = main.cachedComps

    // select 模式：优先命中连线，其次元件，最后框选
    if (main.mode === "select") {
        // 命中测试连线（容差随缩放补偿）
        var wid = main.circuitRef.wireAtPoint(wp.x, wp.y, 15 / Math.max(0.1, main.viewScale))
        // 命中连线：选中它
        if (wid && wid !== "") {
            // 记录选中连线 id
            main.selectedWireId = wid
            // 清空多选
            if (main.selectedIds.indexOf(wid) < 0) main.selectedIds = [wid]
            // 清空单选元件
            main.selectedCompId = ""
            // 状态提示
            main.statusText = "已选中连线（拖动移动整线，Delete 删除）"
            if (editable) beginSelectionDrag(main, wp)
            // 请求重绘
            cv.requestPaint()
            // 处理结束
            return
        }
        // 倒序命中元件（后绘制者优先）
        for (var i = comps.length - 1; i >= 0; i--) {
            // 当前元件
            var c = comps[i]
            // 元件尺寸
            var size = cv.compSize(c)
            // 点落在元件包围盒内
            if (Math.abs(wp.x - c.x) < size.w/2 && Math.abs(wp.y - c.y) < size.h/2) {
                // 若尚未选中则设为唯一选中
                if (main.selectedIds.indexOf(c.id) < 0) main.selectedIds = [c.id]
                // 清空选中连线
                main.selectedWireId = ""
                main.selectedCompId = ""
                if (editable) beginSelectionDrag(main, wp)
                // 请求重绘
                cv.requestPaint()
                // 处理结束
                return
            }
        }
        // 空白处按下：清空选择
        main.selectedIds = []
        main.selectedCompId = ""
        // 清空选中连线
        main.selectedWireId = ""
        // 进入框选状态
        main.boxSelecting = true
        // 记录框起点屏幕 x
        main.boxStartX = mouse.x
        // 记录框起点屏幕 y
        main.boxStartY = mouse.y
        // 框当前点 x 初始化为起点
        main.boxCurrentX = mouse.x
        // 框当前点 y 初始化为起点
        main.boxCurrentY = mouse.y
        // 请求重绘
        cv.requestPaint()
        // 处理结束
        return
    }

    // 编辑模式：端口优先于元件
    if (editable && main.mode === "edit") {
        // 命中端口
        var onPort = findPortAt(main, cv, mouse.x, mouse.y)
        // 命中端口则从端口开始拉线
        if (onPort) {
            // 从端口开始拉线
            startWiringFromPort(main, cv, onPort)
            // 候选列表在这里捕获，并在整个拉线手势中保持原折线路径。
            main.shortenWireCandidates = findShortenTargetAt(main, main.wiringStartX, main.wiringStartY)
            // 状态提示
            main.statusText = "从端口引出（拖回原线内部可缩短）"
            // 请求重绘
            cv.requestPaint()
            // 处理结束
            return
        }

        // 未命中端口但命中连线：正交模式下从线中间 T 型引出
        var wireId = main.circuitRef.wireAtPoint(wp.x, wp.y, 15 / Math.max(0.1, main.viewScale))
        // 命中连线
        if (wireId && wireId !== "") {
            // 取生效线型
            var effType = resolveEffectiveWireType(main)
            // 正交线才支持 T 型引出
            if (effType === "ortho") {
                // 吸附到线上最近点
                var snapPt = snapToWire(main, wireId, wp.x, wp.y)
                // 吸附成功则开始拉线
                if (snapPt) {
                    // 从线中间开始拉线
                    startWiringFromWire(main, cv, snapPt)
                    // 保留缩短候选：用户可能想拖回原线内部缩短
                    main.shortenWireCandidates = findShortenTargetAt(main, main.wiringStartX, main.wiringStartY)
                    // 状态提示
                    main.statusText = "从线引出（T 型接入，拖回线上方可缩短）"
                    // 请求重绘
                    cv.requestPaint()
                    // 处理结束
                    return
                }
            } else {
                // 贝塞尔线不支持从线中间引出
                main.statusText = "⚠ 贝塞尔线只能从端口引出"
            }
        }
    }

    // 编辑/控制模式：命中元件
    for (var i4 = comps.length - 1; i4 >= 0; i4--) {
        // 当前元件
        var c4 = comps[i4]
        // 元件尺寸
        var size4 = cv.compSize(c4)
        // 点落在元件包围盒内
        if (Math.abs(wp.x - c4.x) < size4.w/2 && Math.abs(wp.y - c4.y) < size4.h/2) {
            // 选中元件
            main.selectedIds = []
            main.selectedCompId = c4.id
            // 清空选中连线
            main.selectedWireId = ""
            // 刷新选中信息
            main.refreshSel()

            // 控制模式：操作输入/时钟
            if (editable && main.mode === "control") {
                // 输入元件：二进制显示下点具体位翻转（常量不能在画布上改值，只能在属性/控制面板里改）
                if (c4.type === "input") {
                    // 取显示进制
                    var base = c4.displayBase || "bin"
                    // 二进制显示才按位翻转
                    if (base === "bin") {
                        // 计算点击位置对应的位索引
                        var bitIdx = cv.bitIndexAt(c4, wp.x, wp.y)
                        // 取位列表
                        var bits = c4.inputBits || []
                        // 翻转该位（点在空位上不处理）
                        if (bitIdx >= 0)
                            main.circuitRef.setBitValue(c4.id, bitIdx, !(bits[bitIdx] || false))
                    } else {
                        // ★ 非二进制显示下，改为"递增 +1"语义：
                        //   hex/udec/sdec 一次加 1，f32/f64 一次加 1.0，
                        //   到达该进制最大值后再点归 0。
                        //   原实现是 toggleInput() 整字翻转，0 → 最大值 → 0，
                        //   没有任何中间过程，与"递增"直觉不符，故替换。
                        incrementNonBinaryInput(main, c4, base)
                    }
                // 时钟元件：手动翻转
                } else if (c4.type === "clock") {
                    // 翻转时钟输出
                    main.circuitRef.toggleClock(c4.id)
                }
            // 编辑模式：开始拖动元件
            } else if (editable && main.mode === "edit") {
                // 打断撤销合并，开始新的拖动会话
                main.circuitRef.breakUndoMerge()
                // 进入拖动元件状态
                cv.draggingComp = true
                // 记录拖动元件 id
                cv.dragCompId = c4.id
            }
            // 处理结束
            return
        }
    }

    // 空白处：清空选择
    main.selectedIds = []
    main.selectedCompId = ""
    // 清空选中连线
    main.selectedWireId = ""
    // 刷新选中信息
    main.refreshSel()
    // 清空缩短候选
    main.shortenWireCandidates = []
    // 进入平移画布状态
    cv.panning = true
}

// 定义"鼠标移动"处理函数
function onPositionChanged(main, cv, mouse) {
    // 框选中：只更新框的当前点
    if (main.boxSelecting) {
        // 更新框当前点屏幕 x
        main.boxCurrentX = mouse.x
        // 更新框当前点屏幕 y
        main.boxCurrentY = mouse.y
        // 框选处理结束
        return
    }

    // 拖动选中集合：按相对位移移动所有选中元件
    if (main.draggingSelection) {
        // 鼠标世界坐标
        var wp = cv.screenToWorld(mouse.x, mouse.y)
        // 从手势起点计算累计网格位移，后端始终从起始几何计算。
        var totalX = roundInteger((wp.x - main.lastDragWorldX) / 10) * 10
        var totalY = roundInteger((wp.y - main.lastDragWorldY) / 10) * 10
        main.circuitRef.updateSelectionMove(totalX, totalY)
        // 拖动选中处理结束
        return
    }

    // 拉线中：更新预览终点与方向
    if (main.wiring) {
        // 吸附后的世界点
        var sp = snapWorldPoint(main, cv, mouse)
        // 起点世界 x
        var sx = main.wiringStartX
        // 起点世界 y
        var sy = main.wiringStartY
        // 更新拐角方向
        updateWiringDirection(main, sx, sy, sp.x, sp.y)
        // 终点屏幕坐标
        var es = cv.worldToScreen(sp.x, sp.y)
        // 更新预览终点屏幕 x
        main.wireEndX = es.x
        // 更新预览终点屏幕 y
        main.wireEndY = es.y
        // 请求重绘
        cv.requestPaint()
        // 拉线处理结束
        return
    }

    // 拖动单个元件：移动到鼠标世界坐标
    if (cv.draggingComp && cv.dragCompId !== "" && !main.circuitViewOnly) {
        // 鼠标世界坐标
        var wp3 = cv.screenToWorld(mouse.x, mouse.y)
        // 移动元件到该坐标
        main.circuitRef.moveComponent(cv.dragCompId, roundInteger(wp3.x / 10) * 10, roundInteger(wp3.y / 10) * 10)
        // 拖动元件处理结束
        return
    }

    // 平移画布：按屏幕位移累加视图偏移
    if (cv.panning) {
        // 视图 x 累加屏幕位移
        main.viewX += mouse.x - cv.lastMouseX
        // 视图 y 累加屏幕位移
        main.viewY += mouse.y - cv.lastMouseY
        // 更新上次鼠标 x
        cv.lastMouseX = mouse.x
        // 更新上次鼠标 y
        cv.lastMouseY = mouse.y
        // 请求重绘
        cv.requestPaint()
    }
}

// 定义"鼠标释放"处理函数
function onReleased(main, cv, mouse) {
    if (main.draggingSelection) onPositionChanged(main, cv, mouse)
    // 框选结束：根据框范围选中元件
    if (main.boxSelecting) {
        // 框左上角 x
        var x1 = Math.min(main.boxStartX, mouse.x)
        // 框左上角 y
        var y1 = Math.min(main.boxStartY, mouse.y)
        // 框右下角 x
        var x2 = Math.max(main.boxStartX, mouse.x)
        // 框右下角 y
        var y2 = Math.max(main.boxStartY, mouse.y)
        // 框太小视为点击空白，清空选择
        if (Math.abs(x2 - x1) < 5 && Math.abs(y2 - y1) < 5) {
            // 清空多选
            main.selectedIds = []
        } else {
            // 收集框内元件 id
            var ids = []
            // 遍历所有元件
            for (var i = 0; i < main.cachedComps.length; i++) {
                // 当前元件
                var c = main.cachedComps[i]
                // 元件中心屏幕坐标
                var sp = cv.worldToScreen(c.x, c.y)
                // 中心落在框内则选中
                if (sp.x >= x1 && sp.x <= x2 && sp.y >= y1 && sp.y <= y2)
                    ids.push(c.id)
            }
            // 整条折线顶点全部落在框内才加入，保持线路整体身份。
            for (var wi = 0; wi < main.cachedWires.length; ++wi) {
                var wire = main.cachedWires[wi]
                var points = wire.path || []
                if (points.length < 2 && wire.fromComp && wire.toComp)
                    points = [cv.portPos(wire.fromComp, wire.fromPort, true), cv.portPos(wire.toComp, wire.toPort, false)]
                var contained = points.length >= 2
                for (var pi = 0; pi < points.length && contained; ++pi) {
                    var ps = cv.worldToScreen(points[pi].x, points[pi].y)
                    contained = ps.x >= x1 && ps.x <= x2 && ps.y >= y1 && ps.y <= y2
                }
                if (contained) ids.push(wire.id)
            }
            // 写回元件与线路混合集合
            main.selectedIds = ids
            // 状态提示
            main.statusText = "已选中 " + ids.length + " 项"
        }
        // 退出框选
        main.boxSelecting = false
        // 请求重绘
        cv.requestPaint()
    }

    // 拉线结束：决定缩短、连线或放弃
    if (main.wiring) {
        // 吸附终点
        var sp2 = snapWorldPoint(main, cv, mouse)
        // 终点世界 x
        var endX = sp2.x
        // 终点世界 y
        var endY = sp2.y
        // 终点命中的端口（可能为 null）
        var endPort = sp2.port

        // 与预览使用同一原路径投影和显式操作端。
        var shortened = shortenPreview(main, endX, endY)
        var didShorten = shortened !== null
        if (shortened) {
            main.circuitRef.shortenWireEnd(shortened.id, shortened.shrinkFront, shortened.x, shortened.y)
            main.statusText = "已缩短连线"
        }

        // 未缩短则按线型创建连线
        if (!didShorten) {
            // 取生效线型
            var effType = resolveEffectiveWireType(main)
            // 起点世界 x
            var startX = main.wiringStartX
            // 起点世界 y
            var startY = main.wiringStartY

            // 贝塞尔：必须两端都是端口，且方向为输出→输入
            if (effType === "bezier") {
                // 起点不是端口则报错
                if (main.wiringFromComp === "") {
                    main.statusText = "⚠ 贝塞尔线需从端口开始"
                // 终点不是端口则报错
                } else if (!endPort) {
                    main.statusText = "⚠ 贝塞尔线需拖到端口"
                } else {
                    // 起终点不能是同一个端口
                    var same = (endPort.compId === main.wiringFromComp
                                && endPort.portIdx === main.wiringFromPort
                                && endPort.isOutput === main.wiringStartIsOutput)
                    // 不是同一端口才连线
                    if (!same) {
                        // 起点是否输出
                        var startIsOut = main.wiringStartIsOutput
                        // 终点是否输出
                        var endIsOut = endPort.isOutput
                        // 输出→输入
                        if (startIsOut && !endIsOut) {
                            // 创建贝塞尔线
                            main.circuitRef.addWire(main.wiringFromComp, main.wiringFromPort,
                                                    endPort.compId, endPort.portIdx)
                            // 状态提示
                            main.statusText = "已连线（贝塞尔）"
                        // 输入→输出（反向，交换端点）
                        } else if (!startIsOut && endIsOut) {
                            // 创建贝塞尔线（端点交换）
                            main.circuitRef.addWire(endPort.compId, endPort.portIdx,
                                                    main.wiringFromComp, main.wiringFromPort)
                            // 状态提示
                            main.statusText = "已连线（贝塞尔）"
                        } else {
                            // 方向不合法
                            main.statusText = "⚠ 需连接 输出→输入"
                        }
                    }
                }
            // 正交：终点无端口时尝试吸到线上，然后创建正交线
            } else {
                // 终点无端口才尝试吸线
                if (!endPort) {
                    // 命中测试终点附近的线
                    var endWireId = main.circuitRef.wireAtPoint(endX, endY, 15 / Math.max(0.1, main.viewScale))
                    // 命中线则吸附
                    if (endWireId && endWireId !== "") {
                        // 吸附到线上最近点
                        var snapEnd = snapToWire(main, endWireId, endX, endY)
                        // 吸附成功则更新终点
                        if (snapEnd) { endX = snapEnd.x; endY = snapEnd.y }
                    }
                }
                // 有实际拖动距离才创建
                var hasDragged = (endX !== startX || endY !== startY)
                // 有拖动才创建
                if (hasDragged) {
                    // 取拐角方向，未定则默认横优先
                    var dir = main.wiringDirection
                    if (dir === 0) dir = 1
                    // 创建正交线
                    main.circuitRef.addOrthoWire(startX, startY, endX, endY, dir)
                    // 状态提示
                    main.statusText = "已连线（正交）"
                }
            }
        }

        // 退出拉线状态
        main.wiring = false
        // 清空起点元件
        main.wiringFromComp = ""
        // 清空起点端口
        main.wiringFromPort = -1
        // 方向复位
        main.wiringDirection = 0
        // 清空缩短候选
        main.shortenWireCandidates = []
        // 请求重绘
        cv.requestPaint()
    }

    // 清理平移状态
    cv.panning = false
    // 清理拖动元件状态
    cv.draggingComp = false
    // 清空拖动元件 id
    cv.dragCompId = ""
    // 清理拖动选中状态
    main.draggingSelection = false
    // 结束移动手势，并隔离其他交互的撤销合并
    main.circuitRef.endSelectionMove()
    main.circuitRef.breakUndoMerge()
}

// 定义"操作被取消"处理函数：清理所有临时交互状态
function onCanceled(main, cv) {
    main.circuitRef.endSelectionMove()
    // 清理平移
    cv.panning = false
    // 清理拖动元件
    cv.draggingComp = false
    // 清空拖动元件 id
    cv.dragCompId = ""
    // 清理拖动选中
    main.draggingSelection = false
    // 清理框选
    main.boxSelecting = false
    // 清理拉线
    main.wiring = false
    // 清空起点元件
    main.wiringFromComp = ""
    // 清空起点端口
    main.wiringFromPort = -1
    // 方向复位
    main.wiringDirection = 0
    // 清空缩短候选
    main.shortenWireCandidates = []
    // 打断撤销合并
    main.circuitRef.breakUndoMerge()
    // 请求重绘
    cv.requestPaint()
}

// 定义"滚轮缩放"处理函数
function onWheel(main, cv, wheel) {
    // 旧缩放
    var oldScale = main.viewScale
    // 缩放因子：向上滚放大，向下滚缩小
    var factor = wheel.angleDelta.y > 0 ? 1.15 : 1/1.15
    // 新缩放，钳位到 [0.15, 4.0]
    var newScale = Math.max(0.15, Math.min(4.0, main.viewScale * factor))
    // 缩放未变则返回
    if (newScale === oldScale) return
    // 鼠标屏幕 x 作为缩放锚点
    var mx = wheel.x
    // 鼠标屏幕 y 作为缩放锚点
    var my = wheel.y
    // 调整视图 x，使锚点下的世界坐标保持不动
    main.viewX = mx - (mx - main.viewX) * (newScale / oldScale)
    // 调整视图 y，使锚点下的世界坐标保持不动
    main.viewY = my - (my - main.viewY) * (newScale / oldScale)
    // 写回缩放
    main.viewScale = newScale
    // 请求重绘
    main.triggerRepaint()
}

// 定义"双击"处理函数
function onDoubleClicked(main, cv, mouse) {
    // 鼠标世界坐标
    var wp = cv.screenToWorld(mouse.x, mouse.y)
    // 倒序命中元件（后绘制者优先）
    for (var i = main.cachedComps.length - 1; i >= 0; i--) {
        // 当前元件
        var c = main.cachedComps[i]
        // 元件尺寸
        var size = cv.compSize(c)
        // 点落在元件包围盒内
        if (Math.abs(wp.x - c.x) < size.w/2 && Math.abs(wp.y - c.y) < size.h/2) {
            // 双击子电路实例：进入浏览
            if (c.type === "sub") main.circuitRef.enterSubcircuit(c.subId)
            // 命中即结束
            return
        }
    }
}

