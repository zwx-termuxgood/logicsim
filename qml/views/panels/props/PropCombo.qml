import QtQuick
import QtQuick.Controls
import LogicSim

// 属性面板通用"标签 + 下拉框"行。options 为 [{ text, value }]，current 为当前取值；
// 用户选择时发出 picked(value)。
Row {
    id: comboRow
    property string label: ""
    property var options: []
    property var current: null
    property bool readOnly: false
    property int labelWidth: 64
    signal picked(var value)
    spacing: 4

    function indexOfValue(v) {
        for (var i = 0; i < options.length; ++i) if (options[i].value === v) return i
        return 0
    }

    Text {
        text: comboRow.label; color: Theme.textGray
        font.pixelSize: Theme.fsSmall; width: comboRow.labelWidth
        anchors.verticalCenter: parent.verticalCenter
        elide: Text.ElideRight
    }
    ComboBox {
        id: combo
        width: 130
        font.pixelSize: Theme.fsSmall
        enabled: !comboRow.readOnly
        model: comboRow.options
        textRole: "text"
        currentIndex: comboRow.indexOfValue(comboRow.current)
        contentItem: Text {
            leftPadding: 8
            rightPadding: combo.indicator ? combo.indicator.width + 8 : 24
            text: combo.displayText
            font: combo.font
            color: Theme.text
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        onActivated: (index) => comboRow.picked(comboRow.options[index].value)
    }
}
