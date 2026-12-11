import QtQuick
import LogicSim

// 无源蜂鸣器属性，对应参考 Buzzer 的属性：频率单位、音量位宽、波形、声道、平滑等级与平滑宽度。
Column {
    id: passiveProps
    property QtObject main: null
    visible: main !== null && main.selectedComp !== null && main.selectedComp !== undefined
             && main.selectedComp.type === "buzzerp"
    spacing: 4

    readonly property var comp: (main && main.selectedComp) ? main.selectedComp : ({})
    readonly property bool ro: main ? main.circuitViewOnly : true

    function setProp(key, v) {
        if (!main || main.circuitViewOnly || main.selectedCompId === "") return
        main.circuitRef.setComponentProp(main.selectedCompId, key, v)
    }

    PropCombo {
        label: "频率单位"; readOnly: passiveProps.ro
        options: [{ text: "Hz", value: "Hz" }, { text: "dHz（0.1Hz）", value: "dHz" }]
        current: passiveProps.comp.freqUnit || "Hz"
        onPicked: (v) => passiveProps.setProp("freqUnit", v)
    }
    PropSpin {
        label: "音量位宽"; from: 1; to: 32; readOnly: passiveProps.ro
        value: passiveProps.comp.volWidth || 7
        onEdited: (v) => passiveProps.setProp("volWidth", v)
    }
    PropCombo {
        label: "波形"; readOnly: passiveProps.ro
        options: [
            { text: "正弦", value: "sine" }, { text: "方波", value: "square" },
            { text: "三角波", value: "triangle" }, { text: "锯齿波", value: "sawtooth" },
            { text: "噪声", value: "noise" }
        ]
        current: passiveProps.comp.waveform || "sine"
        onPicked: (v) => passiveProps.setProp("waveform", v)
    }
    PropCombo {
        label: "声道"; readOnly: passiveProps.ro
        options: [{ text: "双声道", value: 3 }, { text: "左声道", value: 1 }, { text: "右声道", value: 2 }]
        current: passiveProps.comp.channel !== undefined ? passiveProps.comp.channel : 3
        onPicked: (v) => passiveProps.setProp("channel", v)
    }
    PropSpin {
        label: "平滑等级"; from: 0; to: 10; readOnly: passiveProps.ro
        value: passiveProps.comp.smoothLevel !== undefined ? passiveProps.comp.smoothLevel : 2
        onEdited: (v) => passiveProps.setProp("smoothLevel", v)
    }
    PropSpin {
        label: "平滑宽度"; from: 1; to: 10; readOnly: passiveProps.ro
        value: passiveProps.comp.smoothWidth || 2
        onEdited: (v) => passiveProps.setProp("smoothWidth", v)
    }
}
