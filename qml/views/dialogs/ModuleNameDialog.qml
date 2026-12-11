import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import LogicSim

// 输入模块名称，确认后把当前电路保存到自定义模块库。
Dialog {
    id: moduleNameDialog
    property QtObject main: null

    anchors.centerIn: parent
    modal: true
    title: "保存为自定义模块"
    standardButtons: Dialog.NoButton
    width: 340
    padding: 20
    z: 3000

    onAboutToShow: {
        var f = main && main.currentFilePath ? main.currentFilePath : ""
        var base = f.split("/").pop().split("\\").pop().replace(/\.json$/i, "")
        nameInput.text = base !== "" ? base : "我的模块"
        nameInput.selectAll()
    }
    onOpened: nameInput.forceActiveFocus()

    function doSave() {
        var n = nameInput.text.trim()
        if (n === "" || !main) return
        var id = main.circuitRef.saveCurrentAsModule(n)
        main.statusText = id !== "" ? ("已保存为模块：" + n) : "保存为模块失败"
        close()
    }

    background: Rectangle {
        color: Theme.bgDialog
        border.color: Theme.borderDialog
        border.width: 1
        radius: Theme.dialogRadius
    }

    contentItem: ColumnLayout {
        spacing: 12
        Text {
            text: "模块名称（模块的输入输出取自当前主电路，\n其中的子电路一并保存在模块内）"
            color: Theme.textStrong
            font.pixelSize: Theme.fsNormal
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 34
            color: Theme.bgInput
            border.color: Theme.borderDialog
            border.width: 1
            radius: Theme.buttonRadius
            TextField {
                id: nameInput
                anchors.fill: parent
                anchors.leftMargin: 8; anchors.rightMargin: 8
                color: Theme.text
                font.pixelSize: Theme.fsNormal
                background: null
                selectByMouse: true
                onAccepted: moduleNameDialog.doSave()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Item { Layout.fillWidth: true }
            Rectangle {
                Layout.preferredWidth: 70; Layout.preferredHeight: 30
                radius: Theme.buttonRadius
                color: c1.pressed ? Theme.bgButtonHover : Theme.bgButton
                border.color: Theme.borderDialog; border.width: 1
                Text { anchors.centerIn: parent; text: "取消"; color: Theme.text; font.pixelSize: Theme.fsNormal }
                MouseArea { id: c1; anchors.fill: parent; onClicked: moduleNameDialog.close() }
            }
            Rectangle {
                Layout.preferredWidth: 80; Layout.preferredHeight: 30
                radius: Theme.buttonRadius
                color: c2.pressed ? Theme.bgButtonSuccessHi : Theme.bgButtonSuccess
                border.color: Theme.borderSuccess; border.width: 1
                Text { anchors.centerIn: parent; text: "保存"; color: Theme.textWhite; font.pixelSize: Theme.fsNormal }
                MouseArea { id: c2; anchors.fill: parent; onClicked: moduleNameDialog.doSave() }
            }
        }
    }
}
