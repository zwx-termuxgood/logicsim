import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import LogicSim

// 设置里的"元件"页：查看所有自定义模块，批量删除 / 导出，导入新的，或把当前电路保存为模块。
Item {
    id: modulesPage
    property QtObject main: null

    // 当前勾选的模块 id
    property var checkedIds: []
    property string noteText: ""
    readonly property var moduleList: main ? main.circuitRef.modules : []

    function isChecked(id) { return checkedIds.indexOf(id) >= 0 }
    function setChecked(id, on) {
        var a = checkedIds.slice()
        var i = a.indexOf(id)
        if (on && i < 0) a.push(id)
        if (!on && i >= 0) a.splice(i, 1)
        checkedIds = a
    }
    function selectAll() {
        var a = []
        for (var i = 0; i < moduleList.length; ++i) a.push(moduleList[i].id)
        checkedIds = a
    }
    function pruneChecked() {
        var alive = {}
        for (var i = 0; i < moduleList.length; ++i) alive[moduleList[i].id] = true
        checkedIds = checkedIds.filter(function(x) { return alive[x] })
    }
    onModuleListChanged: pruneChecked()

    component Btn: Rectangle {
        property string label: ""
        property bool danger: false
        property bool enabledBtn: true
        signal clicked()
        height: 32
        width: btnText.implicitWidth + 24
        radius: Theme.buttonRadius
        opacity: enabledBtn ? 1.0 : 0.45
        color: bma.pressed ? Theme.bgButtonHover : Theme.bgButton
        border.color: danger ? Theme.accentRed : Theme.borderStrong
        border.width: 1
        Text {
            id: btnText
            anchors.centerIn: parent
            text: parent.label
            color: parent.danger ? Theme.accentRed : Theme.text
            font.pixelSize: Theme.fsNormal
        }
        MouseArea { id: bma; anchors.fill: parent; enabled: parent.enabledBtn; onClicked: parent.clicked() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 12

        Text {
            Layout.fillWidth: true
            text: "自定义模块保存在应用内部，可在左侧元件库的“自定义模块”分类里使用。\n模块的输入输出取自文件的主电路，端口名就是引脚名；文件里的子电路一并存入模块。"
            color: Theme.textGray
            font.pixelSize: Theme.fsSmall
            wrapMode: Text.Wrap
        }

        Flow {
            Layout.fillWidth: true
            spacing: 8
            Btn { label: "＋ 导入电路文件为模块"; onClicked: importDlg.open() }
            Btn { label: "将当前电路保存为模块"; onClicked: main.moduleNameDialogRef.open() }
            Btn { label: "全选"; onClicked: modulesPage.selectAll() }
            Btn { label: "取消选择"; onClicked: modulesPage.checkedIds = [] }
            Btn {
                label: "导出所选（" + modulesPage.checkedIds.length + "）"
                enabledBtn: modulesPage.checkedIds.length > 0
                onClicked: exportFolderDlg.open()
            }
            Btn {
                label: "删除所选（" + modulesPage.checkedIds.length + "）"
                danger: true
                enabledBtn: modulesPage.checkedIds.length > 0
                onClicked: confirmDelete.open()
            }
        }

        Text {
            visible: modulesPage.noteText !== ""
            text: modulesPage.noteText
            color: Theme.textGray
            font.pixelSize: Theme.fsSmall
            Layout.fillWidth: true
            wrapMode: Text.Wrap
        }

        Text {
            visible: modulesPage.moduleList.length === 0
            text: "还没有自定义模块。点上面的按钮导入电路文件，或把当前电路保存为模块。"
            color: Theme.textGray
            font.pixelSize: Theme.fsNormal
            Layout.topMargin: 20
        }

        ListView {
            id: listView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: modulesPage.moduleList
            delegate: Rectangle {
                width: listView.width
                height: infoCol.implicitHeight + 16
                radius: Theme.smallRadius
                color: Theme.bgPanel
                border.color: modulesPage.isChecked(modelData.id) ? Theme.accentPurple : Theme.borderWeak
                border.width: 1

                CheckBox {
                    id: chk
                    anchors.left: parent.left; anchors.leftMargin: 6
                    anchors.verticalCenter: parent.verticalCenter
                    checked: modulesPage.isChecked(modelData.id)
                    onToggled: modulesPage.setChecked(modelData.id, checked)
                }
                Column {
                    id: infoCol
                    anchors.left: chk.right; anchors.leftMargin: 4
                    anchors.right: rowBtns.left; anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text {
                        text: modelData.name
                        color: Theme.textStrong
                        font.pixelSize: Theme.fsNormal; font.bold: true
                        elide: Text.ElideRight; width: parent.width
                    }
                    Text {
                        text: "输入 " + modelData.inCount + "（" + modelData.inNames.join("、") + "）  输出 "
                              + modelData.outCount + "（" + modelData.outNames.join("、") + "）"
                              + (modelData.subCount > 0 ? "  内含子电路 " + modelData.subCount : "")
                        color: Theme.textGray
                        font.pixelSize: Theme.fsSmall
                        wrapMode: Text.Wrap; width: parent.width
                    }
                }
                Row {
                    id: rowBtns
                    anchors.right: parent.right; anchors.rightMargin: 8
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 6
                    Btn {
                        label: "重命名"
                        onClicked: { renameDlg.targetId = modelData.id; renameInput.text = modelData.name; renameDlg.open() }
                    }
                    Btn {
                        label: "导出"
                        onClicked: { exportOneDlg.targetId = modelData.id; exportOneDlg.currentFile = "file:///" + modelData.name + ".json"; exportOneDlg.open() }
                    }
                }
            }
        }
    }

    FileDialog {
        id: importDlg
        title: "选择要导入为模块的电路文件"
        fileMode: FileDialog.OpenFiles
        nameFilters: ["Logic JSON (*.json)", "所有文件 (*)"]
        onAccepted: {
            var ok = 0, fail = 0
            for (var i = 0; i < selectedFiles.length; ++i) {
                var p = main.fileUrlToLocal(selectedFiles[i])
                if (main.circuitRef.importModuleFile(p) !== "") ok++; else fail++
            }
            modulesPage.noteText = "已导入 " + ok + " 个模块" + (fail > 0 ? "，" + fail + " 个文件无效" : "")
        }
    }

    FileDialog {
        id: exportOneDlg
        property string targetId: ""
        title: "导出模块为电路文件"
        fileMode: FileDialog.SaveFile
        nameFilters: ["Logic JSON (*.json)"]
        defaultSuffix: "json"
        onAccepted: {
            var p = main.fileUrlToLocal(selectedFile)
            modulesPage.noteText = main.circuitRef.exportModule(targetId, p) ? ("已导出到 " + p) : "导出失败"
        }
    }

    FolderDialog {
        id: exportFolderDlg
        title: "选择导出目录"
        onAccepted: {
            var dir = main.fileUrlToLocal(selectedFolder)
            var n = main.circuitRef.exportModules(modulesPage.checkedIds, dir)
            modulesPage.noteText = "已导出 " + n + " 个模块到 " + dir
        }
    }

    Dialog {
        id: renameDlg
        property string targetId: ""
        anchors.centerIn: parent
        modal: true
        title: "重命名模块"
        standardButtons: Dialog.Ok | Dialog.Cancel
        width: 320
        contentItem: TextField {
            id: renameInput
            color: Theme.text
            selectByMouse: true
            onAccepted: renameDlg.accept()
        }
        onAccepted: if (renameInput.text.trim() !== "") main.circuitRef.renameModule(targetId, renameInput.text)
    }

    Dialog {
        id: confirmDelete
        anchors.centerIn: parent
        modal: true
        title: "删除模块"
        standardButtons: Dialog.Ok | Dialog.Cancel
        width: 340
        contentItem: Text {
            text: "确定删除选中的 " + modulesPage.checkedIds.length + " 个模块吗？\n已放进电路里的模块实例不受影响。"
            color: Theme.text
            font.pixelSize: Theme.fsNormal
            wrapMode: Text.Wrap
        }
        onAccepted: {
            var n = main.circuitRef.removeModules(modulesPage.checkedIds)
            modulesPage.checkedIds = []
            modulesPage.noteText = "已删除 " + n + " 个模块"
        }
    }
}
