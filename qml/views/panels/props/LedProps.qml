import QtQuick
import QtQuick.Controls
// 引入 QtQuick 基础模块：Column/Text/Row/Repeater/Rectangle/MouseArea 等基础元素
import LogicSim
// 引入 C++ 侧注册的 LogicSim 模块：主题等在此（本文件主要用 Theme）

Column {
    // LED 属性面板：选中 LED 时显示颜色选择
    id: ledProps
    // 元素 id，供外部与内部引用
    property QtObject main: null
    // 外部注入的主窗口对象引用：访问 selectedComp、circuitRef 等

    visible: main !== null
             && main.selectedComp !== null
             && main.selectedComp !== undefined
             && main.selectedComp.type === "led"
    // 仅当 main 存在、选中元件存在且类型为 led 时可见
    spacing: 4
    // 子项间距

    // 当前已提交的 LED 颜色（缺省金色）
    readonly property string committedColor:
        (main && main.selectedComp && main.selectedComp.color) ? String(main.selectedComp.color) : "#ffd700"
    // 编辑中的草稿颜色：输入合法的 RGB / 十六进制时即时更新预览，提交后与 committedColor 一致
    property string draftColor: committedColor
    onCommittedColorChanged: syncFields()

    function clamp255(v) { var n = parseInt(v); return isNaN(n) ? -1 : Math.max(0, Math.min(255, n)) }
    function hex2(n) { var s = n.toString(16); return s.length < 2 ? "0" + s : s }
    function rgbToHex(r, g, b) { return "#" + hex2(r) + hex2(g) + hex2(b) }
    // 解析 #rgb / #rrggbb（可省略 #），失败返回空串
    function normHex(t) {
        var m = /^#?([0-9a-fA-F]{6})$/.exec(String(t).trim())
        if (m) return "#" + m[1].toLowerCase()
        var m3 = /^#?([0-9a-fA-F]{3})$/.exec(String(t).trim())
        if (m3) { var h = m3[1]; return ("#" + h[0] + h[0] + h[1] + h[1] + h[2] + h[2]).toLowerCase() }
        return ""
    }
    // 由三个分量框读取颜色，任一不合法返回空串
    function fieldsColor() {
        var r = clamp255(rField.text), g = clamp255(gField.text), b = clamp255(bField.text)
        if (r < 0 || g < 0 || b < 0) return ""
        return rgbToHex(r, g, b)
    }
    // 把某个颜色写入全部输入框（不触发提交）
    function fillFields(col) {
        var h = normHex(col)
        if (h === "" || !rField || !gField || !bField) return
        rField.text = String(parseInt(h.substr(1, 2), 16))
        gField.text = String(parseInt(h.substr(3, 2), 16))
        bField.text = String(parseInt(h.substr(5, 2), 16))
        hexField.text = h
    }
    function syncFields() { draftColor = committedColor; fillFields(committedColor) }
    // 提交草稿颜色到元件
    function commit(col) {
        var h = normHex(col)
        if (h === "" || !main || main.circuitViewOnly || main.selectedCompId === "") return
        draftColor = h
        main.circuitRef.setComponentProp(main.selectedCompId, "color", h)
    }
    // 分量输入框引用，由各自的 Component.onCompleted 登记
    property var rField: null
    property var gField: null
    property var bField: null
    function fillHexOnly(col) { hexField.text = col }
    function fillRgbOnly(col) {
        if (!rField || !gField || !bField) return
        rField.text = String(parseInt(col.substr(1, 2), 16))
        gField.text = String(parseInt(col.substr(3, 2), 16))
        bField.text = String(parseInt(col.substr(5, 2), 16))
    }
    Component.onCompleted: Qt.callLater(syncFields)

    readonly property var ledColorChoices: [
        // LED 可选颜色列表：名称 + 颜色值
        { name: "黄", value: "#ffd700" },
        // 黄
        { name: "红", value: "#e05252" },
        // 红
        { name: "绿", value: "#4caf50" },
        // 绿
        { name: "蓝", value: "#58a6ff" },
        // 蓝
        { name: "橙", value: "#ffb74d" },
        // 橙
        { name: "紫", value: "#a371f7" },
        // 紫
        { name: "白", value: "#ffffff" }
        // 白
    ]

    Text {
        // 面板标签
        text: "LED 颜色"
        // 标签内容
        color: Theme.textGray
        // 次要文字色
        font.pixelSize: Theme.fsSmall
        // 小字号
    }

    Row {
        // 颜色色块行
        spacing: 6
        // 色块间距
        Repeater {
            // 按颜色列表生成色块
            model: ledProps.ledColorChoices
            // 数据模型：颜色列表
            delegate: Rectangle {
                // 单个颜色色块
                width: 24; height: 24; radius: 4
                // 尺寸与圆角
                color: modelData.value
                // 色块填充为该颜色
                border.width: {
                    // 边框宽度：当前颜色加粗
                    if (!main || !main.selectedComp) return 1
                    // 无选中元件时默认 1
                    var cur = main.selectedComp.color || "#ffd700"
                    // 当前 LED 颜色，缺省金色
                    return (cur === modelData.value) ? 2 : 1
                    // 是当前颜色则 2px，否则 1px
                }
                border.color: {
                    // 边框颜色：当前颜色用白色突出
                    if (!main || !main.selectedComp) return "#555555"
                    // 无选中元件时用灰色
                    var cur = main.selectedComp.color || "#ffd700"
                    // 当前 LED 颜色，缺省金色
                    return (cur === modelData.value) ? "#ffffff" : "#555555"
                    // 是当前颜色则白边，否则灰边
                }
                MouseArea {
                    // 色块点击区
                    anchors.fill: parent
                    // 填满色块
                    enabled: main ? !main.circuitViewOnly : false
                    // 只读模式下禁用
                    onClicked: {
                        // 点击处理
                        if (!main) return
                        // main 为空则忽略
                        if (main.circuitViewOnly) return
                        // 只读模式忽略
                        if (main.selectedCompId === "") return
                        // 无选中元件忽略
                        main.circuitRef.setComponentProp(
                            main.selectedCompId, "color", modelData.value)
                        // 设置 LED 颜色属性
                    }
                }
            }
        }
    }

    Text {
        text: "自定义颜色（RGB）"
        color: Theme.textGray
        font.pixelSize: Theme.fsSmall
    }

    Row {
        spacing: 6
        // 预览：左为色块，右为一枚亮起的 LED 外观
        Rectangle {
            width: 52; height: 28; radius: Theme.smallRadius
            color: ledProps.draftColor
            border.width: 1; border.color: Theme.borderStrong
        }
        Rectangle {
            width: 28; height: 28; radius: 14
            color: "#2a2a2a"
            border.width: 2; border.color: ledProps.draftColor
            Rectangle {
                anchors.centerIn: parent
                width: 16; height: 16; radius: 8
                color: ledProps.draftColor
            }
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "预览"
            color: Theme.textGray
            font.pixelSize: Theme.fsSmall
        }
    }

    Row {
        spacing: 4
        Repeater {
            model: [
                { label: "R", id: "r" },
                { label: "G", id: "g" },
                { label: "B", id: "b" }
            ]
            delegate: Row {
                spacing: 2
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: modelData.label
                    color: Theme.textGray
                    font.pixelSize: Theme.fsSmall
                }
                Rectangle {
                    width: 40; height: 26
                    color: Theme.bgInput
                    border.color: Theme.borderStrong
                    border.width: 1; radius: Theme.smallRadius
                    TextField {
                        id: fld
                        anchors.fill: parent
                        anchors.leftMargin: 4; anchors.rightMargin: 4
                        color: Theme.text
                        font.pixelSize: Theme.fsSmall
                        background: null; selectByMouse: true
                        inputMethodHints: Qt.ImhDigitsOnly
                        validator: IntValidator { bottom: 0; top: 255 }
                        readOnly: main ? main.circuitViewOnly : true
                        Component.onCompleted: {
                            if (modelData.id === "r") ledProps.rField = fld
                            else if (modelData.id === "g") ledProps.gField = fld
                            else ledProps.bField = fld
                            Qt.callLater(ledProps.syncFields)
                        }
                        // 输入过程中只更新预览，回车/失焦才提交
                        onTextEdited: {
                            var c = ledProps.fieldsColor()
                            if (c !== "") { ledProps.draftColor = c; ledProps.fillHexOnly(c) }
                        }
                        onEditingFinished: {
                            var c = ledProps.fieldsColor()
                            if (c !== "") ledProps.commit(c)
                            else ledProps.fillFields(ledProps.draftColor)
                        }
                    }
                }
            }
        }
    }

    Row {
        spacing: 4
        Text {
            anchors.verticalCenter: parent.verticalCenter
            text: "HEX"
            color: Theme.textGray
            font.pixelSize: Theme.fsSmall
        }
        Rectangle {
            width: 84; height: 26
            color: Theme.bgInput
            border.color: Theme.borderStrong
            border.width: 1; radius: Theme.smallRadius
            TextField {
                id: hexField
                anchors.fill: parent
                anchors.leftMargin: 4; anchors.rightMargin: 4
                color: Theme.text
                font.pixelSize: Theme.fsSmall
                background: null; selectByMouse: true
                maximumLength: 7
                readOnly: main ? main.circuitViewOnly : true
                onTextEdited: {
                    var h = ledProps.normHex(text)
                    if (h !== "") { ledProps.draftColor = h; ledProps.fillRgbOnly(h) }
                }
                onEditingFinished: {
                    var h = ledProps.normHex(text)
                    if (h !== "") ledProps.commit(h)
                    else ledProps.fillFields(ledProps.draftColor)
                }
            }
        }
    }
}
