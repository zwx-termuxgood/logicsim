import QtQuick
import LogicSim

// 有源蜂鸣器属性：音调（Hz）与音量（%）。使能脚为 1 时按这两项发声。
Column {
    id: buzzerProps
    property QtObject main: null
    visible: main !== null && main.selectedComp !== null && main.selectedComp !== undefined
             && main.selectedComp.type === "buzzer"
    spacing: 4

    function setProp(key, v) {
        if (!main || main.circuitViewOnly || main.selectedCompId === "") return
        main.circuitRef.setComponentProp(main.selectedCompId, key, v)
    }

    PropSpin {
        label: "音调 Hz"; from: 20; to: 20000
        value: (main && main.selectedComp && main.selectedComp.freq) ? main.selectedComp.freq : 2000
        readOnly: main ? main.circuitViewOnly : true
        onEdited: (v) => buzzerProps.setProp("freq", v)
    }
    PropSpin {
        label: "音量 %"; from: 0; to: 100
        value: (main && main.selectedComp && main.selectedComp.volume !== undefined) ? main.selectedComp.volume : 80
        readOnly: main ? main.circuitViewOnly : true
        onEdited: (v) => buzzerProps.setProp("volume", v)
    }
}
