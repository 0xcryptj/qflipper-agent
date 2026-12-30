import QtQuick 2.15

import QFlipper 1.0
import Theme 1.0

// Fastfetch for the Flipper
Item {
    id: container

    implicitWidth: 340
    implicitHeight: content.implicitHeight + 16

    readonly property var deviceState: Backend.deviceState
    readonly property var deviceInfo: deviceState ? deviceState.info : undefined
    readonly property bool isRecovery: !!deviceState && deviceState.isRecoveryMode
    readonly property var metrics: Metrics.values
    property double now: Date.now()

    readonly property string user: deviceInfo ? deviceInfo.name.toLowerCase() : ""

    readonly property var fields: {
        if(!deviceInfo) {
            return [];
        }

        const hw = deviceInfo.hardware;
        const result = [{ key: "Host", value: "Flipper Zero %1.%2%3%4".arg(hw.version).arg(hw.target).arg(hw.body).arg(hw.connect) }];

        if(isRecovery) {
            result.push({ key: "Mode", value: qsTr("Recovery"), isBad: true });
            return result;
        }

        const add = (key, value, isBad) => { if(value) result.push({ key: key, value: value, isBad: !!isBad }); };
        const number = key => metrics[key] === undefined ? NaN : Number(metrics[key]);

        const fw = deviceInfo.firmware;
        add("Firmware", [metrics["firmware.origin.fork"], fw.branch === "dev" ? fw.commit : fw.version].filter(Boolean).join(" "));
        add("Built", metrics["firmware.build.date"]);

        const hasRadio = deviceInfo.radioVersion.length > 0;
        add("Radio", hasRadio ? "%1 %2".arg(deviceInfo.radioVersion).arg(stackTypeString(deviceInfo.stackType)) : qsTr("Corrupted"), !hasRadio);

        add("CPU", metrics["system.threads"] ? "STM32WB55, %1 threads".arg(metrics["system.threads"]) : "STM32WB55");

        // The Flipper only tells these while connecting
        if(number("heap.total") > 0) {
            const usedHeap = number("heap.total") - number("heap.free");
            add("Memory", "%1 / %2 KB (%3%)".arg(Math.round(usedHeap / 1024)).arg(Math.round(number("heap.total") / 1024)).arg(Math.round(usedHeap * 100 / number("heap.total"))));
        }
        if(!isNaN(number("system.boottime"))) {
            const minutes = Math.max(0, Math.floor((now - number("system.boottime")) / 60000));
            add("Uptime", "%1d %2h %3m".arg(Math.floor(minutes / 1440)).arg(Math.floor(minutes / 60) % 24).arg(minutes % 60));
        }

        if(!deviceInfo.storage.isExternalPresent) {
            add("Disk", qsTr("No SD card"), true);
        } else if(number("sd.total") > 0) {
            const used = number("sd.total") - number("sd.free");
            add("Disk", "%1 / %2 (%3%)".arg(size(used)).arg(size(number("sd.total"))).arg(Math.round(used * 100 / number("sd.total"))));
        } else {
            add("Disk", qsTr("%1% free").arg(deviceInfo.storage.externalFree));
        }

        if(!deviceInfo.storage.isAssetsInstalled) {
            add("Data", qsTr("Databases missing"), true);
        }

        const charge = number("charge.level");
        if(!isNaN(charge)) {
            const filled = Math.round(charge / 10);
            add("Battery", "[%1%2] %3% %4".arg("#".repeat(filled)).arg("-".repeat(10 - filled)).arg(charge).arg(metrics["charge.state"] || ""), charge <= 15);
        }

        if(!isNaN(number("battery.voltage"))) {
            add("Power", "%1 V, %2 mA".arg((number("battery.voltage") / 1000).toFixed(2)).arg(number("battery.current")));
        }
        if(!isNaN(number("battery.temp")) && !isNaN(number("battery.health"))) {
            add("Cell", "%1 °C, health %2%".arg(number("battery.temp")).arg(number("battery.health")), number("battery.health") < 60);
        }

        return result;
    }

    Timer {
        interval: 10000
        repeat: true
        running: container.visible
        onTriggered: { container.now = Date.now(); Metrics.refresh(); }
    }

    Column {
        id: content

        x: 16
        y: 8
        width: parent.width - 32

        ChatText {
            textFormat: Text.StyledText
            text: "<b>%1</b><font color=\"%2\">@</font><b>flipper</b>".arg(container.user.replace(/[<&]/g, "")).arg(Theme.color.pale)
        }

        ChatText {
            text: "-".repeat(container.user.length + 8)
            color: Theme.color.mediumorange1
        }

        Repeater {
            model: container.fields

            Row {
                ChatText {
                    width: 76
                    text: modelData.key
                }

                ChatText {
                    text: modelData.value
                    color: modelData.isBad ? Theme.color.lightred1 : Theme.color.pale
                }
            }
        }

        Row {
            topPadding: 8

            Repeater {
                model: [Theme.color.darkorange1, Theme.color.mediumorange2, Theme.color.mediumorange4, Theme.color.lightorange2,
                        Theme.color.lightorange1, Theme.color.lightred1, Theme.color.lightgreen, Theme.color.pale]

                Rectangle {
                    width: 22
                    height: 12
                    color: modelData
                }
            }
        }
    }

    function size(bytes) {
        return bytes >= 1e9 ? "%1 GB".arg((bytes / 1e9).toFixed(1)) : "%1 MB".arg(Math.round(bytes / 1e6));
    }

    function stackTypeString(num) {
        switch(num) {
        case 1: return "Full";
        case 2: return "HCI";
        case 3: return "Lite";
        default: return num;
        }
    }
}
