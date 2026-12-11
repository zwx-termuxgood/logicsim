import QtQuick
import LogicSim

// 视频属性，对应参考 Video 的属性：光标、复位方式、颜色模型、分辨率（预设或自定义）、缩放。
Column {
    id: videoProps
    property QtObject main: null
    visible: main !== null && main.selectedComp !== null && main.selectedComp !== undefined
             && main.selectedComp.type === "video"
    spacing: 4

    readonly property var comp: (main && main.selectedComp) ? main.selectedComp : ({})
    readonly property bool ro: main ? main.circuitViewOnly : true
    readonly property var presets: [[128,128],[256,256],[320,240],[640,480],[960,540],[1024,768],[1280,720],[1920,1080]]
    readonly property string resolutionKey: {
        var w = comp.width || 128, h = comp.height || 128
        for (var i = 0; i < presets.length; ++i) if (presets[i][0] === w && presets[i][1] === h) return w + "x" + h
        return "custom"
    }

    function setProp(key, v) {
        if (!main || main.circuitViewOnly || main.selectedCompId === "") return
        main.circuitRef.setComponentProp(main.selectedCompId, key, v)
    }

    PropCombo {
        label: "光标"; readOnly: videoProps.ro
        options: [{ text: "闪烁点", value: "Blinking Dot" }, { text: "无光标", value: "No Cursor" }]
        current: videoProps.comp.cursor || "Blinking Dot"
        onPicked: (v) => videoProps.setProp("cursor", v)
    }
    PropCombo {
        label: "复位方式"; readOnly: videoProps.ro
        options: [{ text: "异步", value: "Asynchronous" }, { text: "同步", value: "Synchronous" }]
        current: videoProps.comp.reset || "Asynchronous"
        onPicked: (v) => videoProps.setProp("reset", v)
    }
    PropCombo {
        label: "颜色模型"; readOnly: videoProps.ro
        options: [
            { text: "888 RGB (24位)", value: "888 RGB (24 bit)" }, { text: "555 RGB (15位)", value: "555 RGB (15 bit)" },
            { text: "565 RGB (16位)", value: "565 RGB (16 bit)" }, { text: "444 RGB (12位)", value: "444 RGB (12 bit)" },
            { text: "8色 RGB (3位)", value: "8-Color RGB (3 bit)" }, { text: "Atari 2600 (7位)", value: "Atari 2600 (7 bit)" },
            { text: "XTerm16 (4位)", value: "XTerm16 (4 bit)" }, { text: "XTerm256 (8位)", value: "XTerm256 (8 bit)" },
            { text: "灰度 (4位)", value: "Grayscale (4 bit)" }, { text: "VGA256 (8位)", value: "VGA256 (8 bit)" }
        ]
        current: videoProps.comp.color || "888 RGB (24 bit)"
        onPicked: (v) => videoProps.setProp("color", v)
    }
    PropCombo {
        label: "分辨率"; readOnly: videoProps.ro
        options: [
            { text: "128×128", value: "128x128" }, { text: "256×256", value: "256x256" },
            { text: "320×240", value: "320x240" }, { text: "640×480", value: "640x480" },
            { text: "960×540", value: "960x540" }, { text: "1024×768", value: "1024x768" },
            { text: "1280×720", value: "1280x720" }, { text: "1920×1080", value: "1920x1080" },
            { text: "自定义", value: "custom" }
        ]
        current: videoProps.resolutionKey
        onPicked: (v) => {
            if (v === "custom") return
            var p = v.split("x")
            videoProps.setProp("width", parseInt(p[0])); videoProps.setProp("height", parseInt(p[1]))
        }
    }
    PropSpin {
        label: "宽度"; from: 2; to: 4096; readOnly: videoProps.ro
        value: videoProps.comp.width || 128
        onEdited: (v) => videoProps.setProp("width", v)
    }
    PropSpin {
        label: "高度"; from: 2; to: 4096; readOnly: videoProps.ro
        value: videoProps.comp.height || 128
        onEdited: (v) => videoProps.setProp("height", v)
    }
    PropSpin {
        label: "缩放"; from: 1; to: 8; readOnly: videoProps.ro
        value: videoProps.comp.scale || 2
        onEdited: (v) => videoProps.setProp("scale", v)
    }
}
