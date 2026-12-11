import QtQuick
import QtQuick.Controls
import LogicSim

// 属性面板通用"标签 + 整数微调框"行：外部给 from/to/value，用户改值时发出 edited(value)。
Row {
    id: spinRow
    property string label: ""
    property int from: 0
    property int to: 100
    property int value: 0
    property bool readOnly: false
    property int labelWidth: 64
    signal edited(int value)
    spacing: 4

    Text {
        text: spinRow.label; color: Theme.textGray
        font.pixelSize: Theme.fsSmall; width: spinRow.labelWidth
        anchors.verticalCenter: parent.verticalCenter
        elide: Text.ElideRight
    }
    SpinBox {
        id: spin
        from: spinRow.from; to: spinRow.to; editable: true
        width: 130
        font.pixelSize: Theme.fsSmall
        enabled: !spinRow.readOnly
        value: spinRow.value
        contentItem: TextInput {
            text: spin.textFromValue(spin.value, spin.locale)
            font: spin.font
            color: Theme.text
            horizontalAlignment: Qt.AlignHCenter
            verticalAlignment: Qt.AlignVCenter
            leftPadding: 6; rightPadding: 6
            selectByMouse: true
            readOnly: !spin.editable
            validator: spin.validator
        }
        onValueModified: if (value !== spinRow.value) spinRow.edited(value)
    }
}
