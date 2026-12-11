import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import LogicSim

// 存储器内容编辑器（参考 HexFrame/MemPoker）：十六进制网格查看与修改，载入/保存文件，清空、填充、跳转。
Dialog {
    id: memEditor
    property QtObject main: null
    property string compId: ""
    property var info: ({})
    property double rev: main ? main.circuitRef.memRevision : 0
    readonly property int perRow: 16
    readonly property int dataBits: info.dataBits || 8
    readonly property int hexDigits: Math.max(1, Math.ceil(dataBits / 4))
    readonly property int addrDigits: Math.max(2, Math.ceil((info.addrBits || 8) / 4))
    readonly property bool ro: main ? main.circuitViewOnly : true

    anchors.centerIn: parent
    modal: true
    title: "内容编辑 — " + (info.type || "")
    standardButtons: Dialog.Close
    width: Math.min(parent ? parent.width - 40 : 760, 780)
    height: Math.min(parent ? parent.height - 40 : 560, 560)
    padding: 12
    z: 3000

    function openFor(id) {
        compId = id
        info = main.circuitRef.memInfo(id)
        open()
    }
    function refreshInfo() { if (compId !== "") info = main.circuitRef.memInfo(compId) }
    function hex(v, d) { var s = Math.floor(v).toString(16); while (s.length < d) s = "0" + s; return s }
    function gotoAddr(a) {
        var row = Math.floor(a / perRow)
        grid.positionViewAtIndex(Math.max(0, Math.min(row, grid.count - 1)), ListView.Beginning)
    }

    background: Rectangle { color: Theme.bgDialog; border.color: Theme.borderDialog; border.width: 1; radius: Theme.dialogRadius }

    ColumnLayout {
        anchors.fill: parent
        spacing: 8

        Text {
            color: Theme.textGray; font.pixelSize: Theme.fsSmall
            text: (info.size ? info.size : 0) + " 个单元 × " + dataBits + " 位"
                  + (info.persistent ? "（内容随电路文件保存）" : "（易失，仿真复位时清零）")
        }
        RowLayout {
            spacing: 6
            TextField { id: gotoField; Layout.preferredWidth: 100; placeholderText: "地址(十六进制)"; font.pixelSize: Theme.fsSmall
                onAccepted: { var a = parseInt(text, 16); if (!isNaN(a)) memEditor.gotoAddr(a) } }
            Button { text: "跳转"; onClicked: { var a = parseInt(gotoField.text, 16); if (!isNaN(a)) memEditor.gotoAddr(a) } }
            Button { text: "载入文件…"; enabled: !memEditor.ro; onClicked: loadDlg.open() }
            Button { text: "保存文件…"; onClicked: saveDlg.open() }
            Button { text: "清空"; enabled: !memEditor.ro; onClicked: { main.circuitRef.memClear(compId) } }
            Button { text: "填充…"; enabled: !memEditor.ro; onClicked: fillRow.visible = !fillRow.visible }
        }
        RowLayout {
            id: fillRow; visible: false; spacing: 6
            TextField { id: fStart; Layout.preferredWidth: 90; placeholderText: "起始(hex)"; text: "0"; font.pixelSize: Theme.fsSmall }
            TextField { id: fCount; Layout.preferredWidth: 90; placeholderText: "个数(hex)"; text: "100"; font.pixelSize: Theme.fsSmall }
            TextField { id: fVal; Layout.preferredWidth: 90; placeholderText: "值(hex)"; text: "0"; font.pixelSize: Theme.fsSmall }
            Button { text: "执行填充"; onClicked: main.circuitRef.memFill(compId, parseInt(fStart.text, 16) || 0, parseInt(fCount.text, 16) || 0, parseInt(fVal.text, 16) || 0) }
        }
        Text { id: msg; color: "#ff8a80"; font.pixelSize: Theme.fsSmall; text: ""; visible: text !== "" }

        ListView {
            id: grid
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            model: Math.ceil((info.size || 0) / memEditor.perRow)
            reuseItems: false
            delegate: Row {
                id: rowItem
                required property int index
                readonly property double base: index * memEditor.perRow
                property var vals: main.circuitRef.memRead(memEditor.compId, base, memEditor.perRow)
                Connections {
                    target: memEditor
                    function onRevChanged() { rowItem.vals = main.circuitRef.memRead(memEditor.compId, rowItem.base, memEditor.perRow) }
                }
                spacing: 2
                Text {
                    width: 70; height: 24
                    text: memEditor.hex(rowItem.base, memEditor.addrDigits) + ":"
                    color: Theme.textGray; font.family: "monospace"; font.pixelSize: Theme.fsSmall
                    verticalAlignment: Text.AlignVCenter
                }
                Repeater {
                    model: memEditor.perRow
                    delegate: TextField {
                        required property int index
                        readonly property double addr: rowItem.base + index
                        width: Math.max(34, memEditor.hexDigits * 10 + 14); height: 24
                        padding: 2
                        font.family: "monospace"; font.pixelSize: Theme.fsSmall
                        horizontalAlignment: Text.AlignHCenter
                        readOnly: memEditor.ro
                        visible: addr < (memEditor.info.size || 0)
                        color: addr === memEditor.info.current ? "#ffd54f" : Theme.textWhite
                        text: rowItem.vals && rowItem.vals.length > index ? memEditor.hex(rowItem.vals[index], memEditor.hexDigits) : ""
                        validator: RegularExpressionValidator { regularExpression: new RegExp("[0-9a-fA-F]{0," + memEditor.hexDigits + "}") }
                        onEditingFinished: {
                            var v = parseInt(text, 16)
                            if (isNaN(v)) v = 0
                            main.circuitRef.memWrite(memEditor.compId, addr, v)
                        }
                    }
                }
            }
        }
    }

    Connections {
        target: main ? main.circuitRef : null
        function onMemoryChanged() { memEditor.refreshInfo() }
    }

    property string loadFormat: ""
    FileDialog {
        id: loadDlg
        title: "载入内容文件"
        fileMode: FileDialog.OpenFile
        onAccepted: {
            var e = main.circuitRef.memLoadFile(memEditor.compId, main.fileUrlToLocal(selectedFile), "")
            msg.text = e
        }
    }
    FileDialog {
        id: saveDlg
        title: "保存内容文件（格式取决于文件名后缀：.bin=二进制，.hex=v3.0 hex words addressed，其他=v2.0 raw）"
        fileMode: FileDialog.SaveFile
        onAccepted: {
            var p = main.fileUrlToLocal(selectedFile)
            var fmt = /\.bin$/i.test(p) ? "Binary data big-endian"
                    : /\.hex$/i.test(p) ? "v3.0 hex words addressed" : "v2.0 raw"
            msg.text = main.circuitRef.memSaveFile(memEditor.compId, p, fmt)
        }
    }
}
