import QtQuick
import QtQuick.Controls
import LogicSim

// RAM / ROM / Flash 属性，对应参考 Mem/RamAttributes：地址位宽、数据位宽、使能方式、触发、读取行为等。
Column {
    id: memProps
    property QtObject main: null
    readonly property var comp: (main && main.selectedComp) ? main.selectedComp : ({})
    readonly property string t: comp.type || ""
    visible: main !== null && (t === "ram" || t === "rom" || t === "flash")
    spacing: 4

    readonly property bool ro: main ? main.circuitViewOnly : true
    readonly property bool isRom: t === "rom"
    readonly property bool lineMode: isRom || comp.enables === "line"
    readonly property bool syncTrig: (comp.trigger || "rising") === "rising" || (comp.trigger || "rising") === "falling"
    readonly property var boolOpts: [{ text: "否", value: false }, { text: "是", value: true }]

    function setProp(key, v) {
        if (!main || main.circuitViewOnly || main.selectedCompId === "") return
        main.circuitRef.setComponentProp(main.selectedCompId, key, v)
    }

    Button {
        text: "编辑内容…"
        onClicked: main.memEditorRef.openFor(main.selectedCompId)
    }
    PropSpin {
        label: "地址位宽"; from: 2; to: 24; readOnly: memProps.ro
        value: memProps.comp.addrBits || 8
        onEdited: (v) => memProps.setProp("addrBits", v)
    }
    PropSpin {
        label: "数据位宽"; from: 1; to: 32; readOnly: memProps.ro
        value: memProps.comp.dataBits || 8
        onEdited: (v) => memProps.setProp("dataBits", v)
    }
    PropCombo {
        visible: memProps.lineMode
        label: "行宽"; readOnly: memProps.ro
        options: [{ text: "单", value: "single" }, { text: "双", value: "dual" }, { text: "四", value: "quad" }, { text: "八", value: "octo" }]
        current: memProps.comp.lines || "single"
        onPicked: (v) => memProps.setProp("lines", v)
    }
    PropCombo {
        visible: memProps.lineMode
        label: "允许不对齐"; readOnly: memProps.ro
        options: memProps.boolOpts
        current: !!memProps.comp.misaligned
        onPicked: (v) => memProps.setProp("misaligned", v)
    }
    PropCombo {
        visible: !memProps.isRom
        label: "使能方式"; readOnly: memProps.ro
        options: [{ text: "字节使能", value: "byte" }, { text: "行使能", value: "line" }]
        current: memProps.comp.enables || "byte"
        onPicked: (v) => memProps.setProp("enables", v)
    }
    PropCombo {
        visible: memProps.t === "ram"
        label: "类型"; readOnly: memProps.ro
        options: [{ text: "易失", value: "volatile" }, { text: "非易失（随文件保存）", value: "nonvolatile" }]
        current: memProps.comp.ramType || "volatile"
        onPicked: (v) => memProps.setProp("ramType", v)
    }
    PropCombo {
        visible: !memProps.isRom
        label: "清除引脚"; readOnly: memProps.ro
        options: memProps.boolOpts
        current: !!memProps.comp.clearPin
        onPicked: (v) => memProps.setProp("clearPin", v)
    }
    PropCombo {
        visible: !memProps.isRom
        label: "触发方式"; readOnly: memProps.ro
        options: [{ text: "上升沿", value: "rising" }, { text: "下降沿", value: "falling" },
                  { text: "高电平", value: "high" }, { text: "低电平", value: "low" }]
        current: memProps.comp.trigger || "rising"
        onPicked: (v) => memProps.setProp("trigger", v)
    }
    PropCombo {
        visible: !memProps.isRom && !memProps.lineMode && memProps.syncTrig
        label: "异步读取"; readOnly: memProps.ro
        options: memProps.boolOpts
        current: !!memProps.comp.asyncRead
        onPicked: (v) => memProps.setProp("asyncRead", v)
    }
    PropCombo {
        visible: !memProps.isRom && !memProps.lineMode && memProps.syncTrig && !memProps.comp.asyncRead
        label: "读写行为"; readOnly: memProps.ro
        options: [{ text: "写后读", value: "raw" }, { text: "读后写", value: "war" }]
        current: memProps.comp.readBehavior || "raw"
        onPicked: (v) => memProps.setProp("readBehavior", v)
    }
    PropCombo {
        visible: !memProps.isRom && !memProps.lineMode && memProps.syncTrig && (memProps.comp.dataBits || 8) > 8
        label: "字节使能脚"; readOnly: memProps.ro
        options: [{ text: "无", value: "none" }, { text: "有", value: "bus" }]
        current: memProps.comp.byteEnables || "none"
        onPicked: (v) => memProps.setProp("byteEnables", v)
    }
    PropCombo {
        visible: !memProps.isRom
        label: "数据总线"; readOnly: memProps.ro
        options: [{ text: "分离", value: "sep" }, { text: "分离(受 OE 控制)", value: "ctrl" }]
        current: memProps.comp.dbus || "sep"
        onPicked: (v) => memProps.setProp("dbus", v)
    }
}
