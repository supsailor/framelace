import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import QtQuick.Controls.Material

import org.streetpea.chiaking

Item {
    id: root
    property list<Item> restoreFocusItems
    property bool initialAsk: false
    readonly property bool preferSeparateStreamSettingsWindows: Chiaki.window.runtimeRendererBackend === 1 && Chiaki.session
    property bool useSeparateStreamSettingsWindows: false
    Material.theme: Material.Dark
    Material.accent: "#6ea8ff"
    Material.background: "#0b0d14"

    // The stream uses a native swapchain. A separate transient window keeps
    // controls interactive even when the main QML scene is behind the video.
    Window {
        id: lab
        visible: false
        title: "Framelace RTX   /   Frame Generation Lab  ·  13.2 Alpha"
        flags: Qt.Tool | Qt.WindowTitleHint | Qt.WindowCloseButtonHint | Qt.CustomizeWindowHint
        transientParent: Chiaki.window
        color: "#0d1018"
        width: 526
        height: Math.max(400, Math.min(960, Screen.desktopAvailableHeight - 80))
        minimumWidth: 450
        minimumHeight: 350
        Material.theme: Material.Dark
        Material.accent: "#88b4ff"
        readonly property var stateData: Chiaki.window.labStatus
        readonly property bool preset120: stateData.multiplier === 4 && stateData.fast && stateData.guard && stateData.mode === 2
        readonly property bool live: !!Chiaki.session && Chiaki.window.hasVideo
        readonly property bool ru: Qt.locale().name.indexOf("ru") === 0
        function t(r, en) { return ru ? r : en }
        function change(k) { Chiaki.window.labAction(k) }
        function toggle() {
            if (visible) { hide(); return; }
            const origin = root.mapToGlobal(0, 0)
            x = Math.round(origin.x + Math.max(12, Math.min(48, (root.width - width) / 2)))
            y = Math.round(origin.y + Math.max(12, (root.height - height) / 2))
            show()
            raise()
            requestActivate()
        }
        onVisibleChanged: {
            Chiaki.window.setLabVisible(visible)
            if (!visible) Chiaki.window.requestActivate()
        }
        Connections {
            target: Chiaki.window
            function onLabRequested() { lab.toggle() }
        }
        Shortcut { sequence: "F6"; enabled: lab.visible; onActivated: lab.change(6) }
        Shortcut { sequence: "F7"; enabled: lab.visible; onActivated: lab.change(7) }
        Shortcut { sequence: "F8"; enabled: lab.visible; onActivated: lab.change(8) }
        Shortcut { sequence: "F9"; enabled: lab.visible; onActivated: lab.change(9) }
        Shortcut { sequence: "F10"; enabled: lab.visible; onActivated: lab.hide() }
        Shortcut { sequence: StandardKey.Cancel; enabled: lab.visible; onActivated: lab.hide() }

        component Caption: Text {
            font.family: "Geist"
            font.pixelSize: 13
            color: "#abb5ca"
            verticalAlignment: Text.AlignVCenter
        }
        component Choice: Button {
            id: choice
            property bool selected: false
            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: 40
            topInset: 0
            bottomInset: 0
            opacity: enabled ? 1 : 0.4
            contentItem: Text {
                text: choice.text
                color: choice.selected ? "#101b32" : "#e2e8fa"
                font.family: "Geist"
                font.pixelSize: 14
                font.weight: Font.DemiBold
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 9
                color: choice.selected ? "#91baff" : choice.hovered ? "#2a3244" : "#1c2332"
                border.color: choice.visualFocus ? "#ffffff" : "transparent"
            }
        }
        component LineToggle: RowLayout {
            id: rowControl
            property string name
            property string detail
            property string keyHint
            property bool value
            signal flip()
            Layout.fillWidth: true
            Layout.preferredHeight: 53
            opacity: enabled ? 1 : 0.45
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                Caption { text: rowControl.name; font.pixelSize: 15; color: "#f0f3ff"; font.weight: Font.Medium }
                Caption { text: rowControl.detail; font.pixelSize: 12; Layout.fillWidth: true; elide: Text.ElideRight }
            }
            Caption { text: rowControl.keyHint; color: "#8eb6fd" }
            Switch {
                checked: rowControl.value
                onClicked: rowControl.flip()
                Accessible.name: rowControl.name
            }
        }
        Flickable {
            anchors.fill: parent
            clip: true
            contentWidth: width
            contentHeight: labColumn.implicitHeight + 40
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            ColumnLayout {
                id: labColumn
                x: 22
                y: 19
                width: parent.width - 44
                spacing: 9
                RowLayout {
                    Layout.fillWidth: true
                    Caption { text: "FRAME GENERATION LAB 13.2 ALPHA"; font.letterSpacing: 1.4; font.weight: Font.Bold; color: "#97baff"; Layout.fillWidth: true }
                    Caption { text: lab.live ? "●  LIVE" : "●  STANDBY"; color: lab.live ? "#82e0bc" : "#98a5bc" }
                }
                RowLayout {
                    Layout.fillWidth: true
                    enabled: lab.stateData.available
                    Choice {
                        text: "120 · FSRCNNX 16"
                        selected: !lab.stateData.vsr && lab.stateData.scale === 3 && lab.preset120
                        onClicked: lab.change(54)
                    }
                    Choice {
                        text: "120 · VSR Detail+"
                        selected: lab.stateData.vsr && lab.stateData.detailLevel === 2 && lab.preset120
                        onClicked: lab.change(55)
                    }
                }
                Caption {
                    text: lab.t("Интерполяция", "Interpolation")
                    font.pixelSize: 25; font.weight: Font.DemiBold; color: "#f1f5ff"
                }
                RowLayout {
                    Layout.fillWidth: true
                    enabled: lab.stateData.available
                    spacing: 6
                    Choice { text: "Original"; enabled: lab.stateData.ofa; selected: lab.stateData.mode === 0; onClicked: lab.change(20) }
                    Choice { text: "Compute"; selected: lab.stateData.mode === 1; onClicked: lab.change(21) }
                    Choice { text: "Enhanced"; selected: lab.stateData.mode === 2; onClicked: lab.change(22) }
                }
                Caption {
                    Layout.fillWidth: true
                    Layout.minimumHeight: 39
                    wrapMode: Text.WordWrap
                    text: !lab.stateData.available ? lab.t("Включи Frame Generation и Vulkan Direct Mapping в настройках видео.", "Enable Frame Generation and Vulkan Direct Mapping in Video settings.")
                          : lab.stateData.mode === 0 ? lab.t("F6   Штатная интерполяция NVIDIA Optical Flow. База для сравнения.", "F6   NVIDIA Optical Flow with the original interpolation shader.")
                          : lab.stateData.mode === 1 ? lab.t("F6   Поиск движения в вычислительном шейдере Vulkan. Может увеличить задержку.", "F6   Vulkan block matching. Can add GPU latency.")
                          : lab.t("F6   На границах объектов отдаёт приоритет движению одной поверхности.", "F6   Favors one surface at motion boundaries to reduce bent outlines.")
                }
                RowLayout {
                    Layout.fillWidth: true
                    enabled: lab.stateData.available
                    Choice { text: "2×   ·   60 FPS"; selected: lab.stateData.multiplier === 2; onClicked: if (!selected) lab.change(36) }
                    Choice { text: "4×   ·   120 FPS"; selected: lab.stateData.multiplier === 4; onClicked: if (!selected) lab.change(37) }
                    Choice { text: "8× · 240 β"; enabled: lab.stateData.hz >= 239; selected: lab.stateData.multiplier === 8; onClicked: lab.change(38) }
                    Caption { text: "F7"; color: "#8eb6fd"; Layout.leftMargin: 8 }
                }
                LineToggle {
                    name: lab.t("Защита контуров", "Edge guard")
                    detail: lab.t("Берёт фрагмент исходного кадра при ошибке движения", "Uses the closer source in unreliable regions")
                    keyHint: "F8"; value: lab.stateData.guard; enabled: lab.stateData.available
                    onFlip: lab.change(8)
                }
                RowLayout {
                    Layout.fillWidth: true
                    Choice { text: "PresentMon · 20 s"; enabled: lab.live && !lab.stateData.scanning; onClicked: lab.change(41) }
                    Caption { text: lab.stateData.scan; Layout.preferredWidth: 242; elide: Text.ElideRight }
                }
                Caption { text: lab.t("Масштабирование без VSR", "Scaling without VSR") }
                RowLayout {
                    Layout.fillWidth: true
                    enabled: !lab.stateData.vsr
                    Repeater {
                        model: ["Auto", "Linear", "Lanczos", "CNN 16", "FSR", "NIS", "1:1"]
                        delegate: Choice {
                            required property int index
                            required property string modelData
                            text: modelData
                            selected: lab.stateData.scale === index
                            onClicked: lab.change(index < 5 ? 30 + index : 34 + index)
                        }
                    }
                }
                LineToggle {
                    name: lab.t("Минимальная задержка", "Low latency")
                    detail: lab.t("Без буфера FG, сброс после пауз", "Skip FG buffer and reset after gaps")
                    value: lab.stateData.fast
                    onFlip: lab.change(35)
                }
                LineToggle {
                    name: "RTX Video Super Resolution"
                    detail: lab.t("SDR · статус драйвера в NVIDIA App → Видео", "SDR · check driver status in NVIDIA App → Video")
                    keyHint: "F9"; value: lab.stateData.vsr
                    onFlip: lab.change(9)
                }
                Caption {
                    visible: lab.stateData.vsr
                    text: lab.t("Чёткость после VSR · SDR", "Detail after VSR · SDR")
                }
                RowLayout {
                    visible: lab.stateData.vsr
                    Layout.fillWidth: true
                    Repeater {
                        model: [lab.t("Исходная", "Original"), lab.t("Чёткая", "Detail"), lab.t("Максимум", "Detail+")]
                        delegate: Choice {
                            required property int index
                            required property string modelData
                            text: modelData
                            selected: lab.stateData.detailLevel === index
                            onClicked: lab.change(51 + index)
                        }
                    }
                }
                LineToggle {
                    name: lab.t("Статистика поверх игры", "Performance overlay")
                    detail: lab.t("F10 открывает и закрывает эту панель", "F10 opens and closes this panel")
                    value: Chiaki.settings.showStreamStats
                    onFlip: lab.change(11)
                }
                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: summary.implicitHeight + 28
                    radius: 13; color: "#171e2b"
                    ColumnLayout {
                        id: summary
                        x: 14; y: 14; width: parent.width - 28; spacing: 7
                        RowLayout {
                            Layout.fillWidth: true
                            Caption {
                                Layout.fillWidth: true; color: "#edf4ff"; font.weight: Font.DemiBold
                                text: !lab.stateData.available ? "FG off" : lab.live && lab.stateData.pending ? lab.t("Переключение…", "Switching…") : lab.live ? lab.stateData.active : lab.stateData.requested
                            }
                            Caption { text: lab.live ? lab.stateData.spatial : "—"; color: "#96befd" }
                        }
                        Rectangle { Layout.fillWidth: true; height: 1; color: "#303b4f" }
                        Caption {
                            text: lab.t("Экран ", "Screen ") + lab.stateData.hz + " Hz   ·   " +
                                (lab.stateData.clockMode === 0 ? "Timer" : "DWM " + lab.stateData.dwm.toFixed(1) + " Hz   ·   " + (lab.stateData.clockMode === 1 ? "Sync" : "Timer / FIFO"))
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Repeater {
                                model: lab.stateData.history
                                delegate: Rectangle {
                                    required property real modelData
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    Layout.alignment: Qt.AlignBottom
                                    Layout.preferredHeight: Math.max(1, Math.min(42, modelData * 1.2))
                                    color: modelData > 1500 / (30 * lab.stateData.multiplier) ? "#ffac74" : "#86bacf"
                                }
                            }
                            Layout.preferredHeight: 42
                            spacing: 1
                        }
                        Repeater {
                            model: [
                                [lab.t("Отправка / интервал p99", "Present / gap p99"), lab.stateData.present ? lab.stateData.present.toFixed(1) + " FPS   /   " + lab.stateData.tail.toFixed(2) + " ms" : "…"],
                                [lab.t("Задержка в приложении", "App latency"), lab.stateData.latency ? lab.stateData.latency.toFixed(1) + " ms" : "…"],
                                [lab.t("Опоздания / пропуски FG / вход", "Late / FG omitted / source gaps"), lab.stateData.late + " / " + lab.stateData.drain + " / " + lab.stateData.loss],
                                [lab.t("Исходные + созданные", "Source + generated"), lab.stateData.real.toFixed(1) + " + " + lab.stateData.generated.toFixed(1) + " FPS"],
                                [lab.t("Восстановления после пауз", "Gap recoveries"), String(lab.stateData.recoveries)],
                                [lab.t("Поток / потери", "Stream / loss"), Chiaki.session ? Chiaki.session.measuredBitrate.toFixed(1) + " Mbps / " + (100*Chiaki.session.averagePacketLoss).toFixed(2) + "%" : "—"],
                                [lab.t("Авто · старт → следующий", "Auto · start → next"), Chiaki.session && Chiaki.session.labStartKbps ? (Chiaki.session.labStartKbps/1000).toFixed(1) + " → " + (Chiaki.session.labNextKbps/1000).toFixed(1) + " Mbps" : "—"],
                                [lab.t("Опрос геймпада", "Controller poll"), lab.stateData.pollMs > 0 ? (1000/lab.stateData.pollMs).toFixed(0) + " Hz" : "—"],
                                [lab.t("Очередь / отправка", "Queue / dispatch"), lab.stateData.sendQueue >= 0 ? lab.stateData.sendQueue.toFixed(2) + " / " + lab.stateData.inputDispatch.toFixed(2) + " ms" : "—"],
                                [lab.t("Ввод → следующий кадр", "Input → next present"), lab.stateData.inputPresent >= 0 ? lab.stateData.inputPresent.toFixed(2) + " ms" : "—"],
                                [lab.t("Планировщик p95", "Frame interval p95"), lab.stateData.p95.toFixed(2) + " ms"],
                                [lab.t("GPU на пару кадров", "GPU per pair"), lab.stateData.gpu < 0 ? "—" : lab.stateData.gpu.toFixed(2) + " ms"],
                                [lab.t("Спорные блоки", "Inconsistent flow"), lab.stateData.bad < 0 ? "—" : lab.stateData.bad.toFixed(1) + "%"],
                                [lab.t("Пары с высоким риском", "High-risk pairs"), lab.stateData.samples ? lab.stateData.poor + " / " + lab.stateData.samples : "—"]
                            ]
                            delegate: RowLayout {
                                required property var modelData
                                Layout.fillWidth: true
                                Caption { text: parent.modelData[0]; Layout.fillWidth: true }
                                Caption { text: lab.live && lab.stateData.available ? parent.modelData[1] : "—"; color: "#eaf2ff"; font.weight: Font.Medium }
                            }
                        }
                    }
                }
                Caption {
                    Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 12
                    text: lab.t("GPU и риск обновляются раз в 10 с. Проверяется каждая четвёртая пара. Ввод — среднее время до ближайшего вывода кадра на ПК. Отклик игры на PS5 в него не входит.", "GPU and risk refresh every 10 s. Flow is sampled every fourth pair. Input timing is the mean to the next local present and excludes console response.")
                }
            }
        }
    }

    function controllerButton(name) {
        let type = "deck";
        for (let i = 0; i < Chiaki.controllers.length; ++i) {
            if (Chiaki.controllers[i].playStation) {
                type = "ps";
                break;
            }
        }
        return "image://svg/button-%1#%2".arg(type).arg(name);
    }
    function grabInput(item) {
        Chiaki.window.grabInput();
        restoreFocusItems.push(Window.window.activeFocusItem);
        if (item)
            item.forceActiveFocus(Qt.TabFocusReason);
    }

    function releaseInput() {
        Chiaki.window.releaseInput();
        let item = restoreFocusItems.pop();
        if (item && item.visible)
            item.forceActiveFocus(Qt.TabFocusReason);
    }

    function autoRegister(auto, host, ps5) {
        if(auto)
            Chiaki.autoRegister()
        else
            showRegistDialog(host, ps5);
    }

    function openDisplaySettings() {
        useSeparateStreamSettingsWindows = preferSeparateStreamSettingsWindows;
        const loader = useSeparateStreamSettingsWindows ? separateDisplaySettingsLoader : displaySettingsLoader;
        if(loader.status == Loader.Ready)
        {
            if(placeboSettingsRect.opacity || displaySettingsRect.opacity || colorMappingSettingsRect.opacity)
                closeDialog();
            displaySettingsRect.opacity = 0.8;
            grabInput(loader);
            if (!loader.item.restoreFocusItem) {
                let item = loader.item.mainItem.nextItemInFocusChain();
                if (item)
                    item.forceActiveFocus(Qt.TabFocusReason);
            } else {
                loader.item.restoreFocusItem.forceActiveFocus(Qt.TabFocusReason);
                loader.item.restoreFocusItem = null;
            }
        }
    }
    function openPlaceboSettings() {
        if (!displaySettingsRect.opacity && !placeboSettingsRect.opacity && !colorMappingSettingsRect.opacity)
            useSeparateStreamSettingsWindows = preferSeparateStreamSettingsWindows;
        const loader = useSeparateStreamSettingsWindows ? separatePlaceboSettingsLoader : placeboSettingsLoader;
        if(loader.status == Loader.Ready)
        {
            if(placeboSettingsRect.opacity || displaySettingsRect.opacity || colorMappingSettingsRect.opacity)
                closeDialog();
            placeboSettingsRect.opacity = 0.8;
            grabInput(loader);
            if (!loader.item.restoreFocusItem) {
                let item = loader.item.mainItem.nextItemInFocusChain();
                if (item)
                    item.forceActiveFocus(Qt.TabFocusReason);
            } else {
                loader.item.restoreFocusItem.forceActiveFocus(Qt.TabFocusReason);
                loader.item.restoreFocusItem = null;
            }
        }
    }

    function closeDialog() {
       if(displaySettingsRect.opacity) {
        displaySettingsRect.opacity = 0.0;
        const loader = useSeparateStreamSettingsWindows ? separateDisplaySettingsLoader : displaySettingsLoader;
        loader.item.restoreFocusItem = Window.window.activeFocusItem;
        releaseInput();
        useSeparateStreamSettingsWindows = false;
       }
       else if(placeboSettingsRect.opacity) {
        placeboSettingsRect.opacity = 0.0;
        const loader = useSeparateStreamSettingsWindows ? separatePlaceboSettingsLoader : placeboSettingsLoader;
        loader.item.restoreFocusItem = Window.window.activeFocusItem;
        releaseInput();
        useSeparateStreamSettingsWindows = false;
       }
       else if(colorMappingSettingsRect.opacity) {
        releaseInput();
        colorMappingSettingsRect.opacity = 0.0;
        const loader = useSeparateStreamSettingsWindows ? separateColorMappingSettingsLoader : colorMappingSettingsLoader;
        loader.item.restoreFocusItem = Window.window.activeFocusItem;
        root.openPlaceboSettings();
       }
       else
        stack.pop();
    }

    function showMainView() {
        if(displaySettingsRect.opacity) {
            displaySettingsRect.opacity = 0.0;
            const loader = useSeparateStreamSettingsWindows ? separateDisplaySettingsLoader : displaySettingsLoader;
            loader.item.restoreFocusItem = Window.window.activeFocusItem;
            releaseInput();
            useSeparateStreamSettingsWindows = false;
        }
        else if(placeboSettingsRect.opacity) {
            placeboSettingsRect.opacity = 0.0;
            const loader = useSeparateStreamSettingsWindows ? separatePlaceboSettingsLoader : placeboSettingsLoader;
            loader.item.restoreFocusItem = Window.window.activeFocusItem;
            releaseInput();
            useSeparateStreamSettingsWindows = false;
        }
        else if(colorMappingSettingsRect.opacity) {
            colorMappingSettingsRect.opacity = 0.0;
            const loader = useSeparateStreamSettingsWindows ? separateColorMappingSettingsLoader : colorMappingSettingsLoader;
            loader.item.restoreFocusItem = Window.window.activeFocusItem;
            releaseInput();
            useSeparateStreamSettingsWindows = false;
        }
        if (stack.depth > 1)
            stack.pop(stack.get(0));
        else
            stack.replace(stack.get(0), mainViewComponent);
    }

    function showStreamView() {
        stack.replace(stack.get(0), streamViewComponent);
    }

    function showPsnView() {
        stack.replace(stack.get(0), psnViewComponent, {}, StackView.Immediate)
    }

    function showManualHostDialog() {
        stack.push(manualHostDialogComponent);
    }

    function showConfirmDialog(title, text, callback, rejectCallback = null) {
        confirmDialog.title = title;
        confirmDialog.text = text;
        confirmDialog.callback = callback;
        confirmDialog.rejectCallback = rejectCallback;
        confirmDialog.restoreFocusItem = Window.window.activeFocusItem;
        confirmDialog.open();
    }

    function showInfoDialog(title, text) {
        infoDialog.title = title;
        infoDialog.text = text;
        infoDialog.restoreFocusItem = Window.window.activeFocusItem;
        infoDialog.open();
    }

    function showRendererFallbackDialog(reason) {
        showInfoDialog(qsTr("Renderer Fallback"),
                       qsTr("Vulkan renderer is unavailable and Framelace switched to OpenGL.\n\nReason: %1").arg(reason));
    }

    function showRemindDialog(title, text, remotePlay, callback) {
        remindDialog.title = title;
        remindDialog.text = text;
        remindDialog.remotePlay = remotePlay;
        remindDialog.callback = callback;
        remindDialog.restoreFocusItem = Window.window.activeFocusItem;
        remindDialog.open();
    }


    function showRegistDialog(host, ps5) {
        stack.push(registDialogComponent, {host: host, ps5: ps5});
    }

    function showSettingsDialog(section) {
        if (!(stack.currentItem && stack.currentItem.isSettings)) {
            if (stack.depth > 1)
                stack.pop(stack.get(0), StackView.Immediate);
            stack.push(settingsDialogComponent);
        }
        shellSidebar.lastPart = section === "framegen" ? section : "";
        if (section && stack.currentItem && stack.currentItem.isSettings)
            stack.currentItem.revealSection(section);
    }

    function showDisplaySettingsDialog() {
        stack.push(displaySettingsDialogComponent);
    }

    function showPlaceboSettingsDialog() {
        stack.push(placeboSettingsDialogComponent);
    }

    function showPlaceboColorMappingDialog() {
        if(placeboSettingsRect.opacity)
        {
            root.closeDialog();
            useSeparateStreamSettingsWindows = preferSeparateStreamSettingsWindows;
            const loader = useSeparateStreamSettingsWindows ? separateColorMappingSettingsLoader : colorMappingSettingsLoader;
            if(loader.status == Loader.Ready)
            {
                grabInput(loader);
                colorMappingSettingsRect.opacity = 0.8;
                if (!loader.item.restoreFocusItem) {
                    let item = loader.item.mainItem.nextItemInFocusChain();
                    if (item)
                        item.forceActiveFocus(Qt.TabFocusReason);
                } else {
                    loader.item.restoreFocusItem.forceActiveFocus(Qt.TabFocusReason);
                    loader.item.restoreFocusItem = null;
                }
            }
        }
        else
            stack.push(placeboColorMappingDialogComponent);
    }

    function showProfileDialog() {
        stack.push(profileDialogComponent)
    }

    function showConsolePinDialog(consoleIndex) {
        stack.push(consolePinDialogComponent, {consoleIndex: consoleIndex});
    }

    function showSteamShortcutDialog(fromReminder) {
        stack.push(steamShortcutDialogComponent, {fromReminder: fromReminder});
    }

    function showPSNTokenDialog(psnurl, expired) {
        stack.push(psnTokenDialogComponent, {psnurl: psnurl, expired: expired});
    }

    function showControllerMappingDialog() {
        stack.push(controllerMappingDialogComponent)
    }

    Component.onCompleted: {
        if (Chiaki.session)
            stack.replace(stack.get(0), streamViewComponent, {}, StackView.Immediate);
        else if (Chiaki.autoConnect)
            stack.replace(stack.get(0), autoConnectViewComponent, {}, StackView.Immediate);
    }

    Pane {
        anchors.fill: parent
        visible: !Chiaki.window.hasVideo && !Chiaki.window.keepVideo
    }

    // Shell: the sidebar stays while the right side changes; hidden during a stream.
    readonly property bool shellVisible: stack.currentItem !== null && stack.get(0) !== null && stack.get(0).isHome === true

    Sidebar {
        id: shellSidebar
        anchors { top: parent.top; bottom: parent.bottom; left: parent.left }
        stackView: stack
        visible: root.shellVisible
    }

    StackView {
        id: stack
        anchors.fill: parent
        anchors.leftMargin: root.shellVisible ? shellSidebar.width : 0
        clip: true
        hoverEnabled: false
        initialItem: mainViewComponent
        font.pixelSize: 20

        replaceEnter: Transition {
            PropertyAnimation {
                property: "opacity"
                from: 0.01
                to: 1.0
                duration: 200
            }
        }

        replaceExit: Transition {
            PropertyAnimation {
                property: "opacity"
                from: 1.0
                to: 0.0
                duration: 200
            }
        }
    }

    Rectangle {
        id: placeboSettingsRect
        opacity: 0.0
        visible: opacity && !useSeparateStreamSettingsWindows
        height: 650
        width: 1200
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        color: Material.background
        Loader {
            anchors.fill: parent
            id: placeboSettingsLoader
            sourceComponent: placeboSettingsDialogComponent
        }
    }
    Rectangle {
        id: displaySettingsRect
        opacity: 0.0
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        height: 500
        width: 1200
        visible: opacity && !useSeparateStreamSettingsWindows
        color: Material.background
        Loader {
            anchors.fill: parent
            id: displaySettingsLoader
            sourceComponent: displaySettingsDialogComponent
        }
    }
    Rectangle {
        id: colorMappingSettingsRect
        anchors.top: parent.top
        anchors.horizontalCenter: parent.horizontalCenter
        opacity: 0.0
        height: 600
        width: 1200
        visible: opacity && !useSeparateStreamSettingsWindows
        color: Material.background
        Loader {
            anchors.fill: parent
            id: colorMappingSettingsLoader
            sourceComponent: placeboColorMappingDialogComponent
        }
    }

    Window {
        id: separateDisplaySettingsWindow
        visible: useSeparateStreamSettingsWindows && displaySettingsRect.opacity > 0.0
        transientParent: Chiaki.window
        flags: Qt.Dialog | Qt.FramelessWindowHint
        color: Material.background
        modality: Qt.NonModal
        x: Math.round(root.mapToGlobal(0, 0).x)
        y: Math.round(root.mapToGlobal(0, 0).y)
        width: Math.round(root.width)
        height: separateDisplaySettingsLoader.item ? Math.min(Math.round(root.height), Math.round(separateDisplaySettingsLoader.item.gridHeight + 140)) : 500
        onVisibleChanged: if (visible) requestActivate()

        Shortcut {
            sequence: "Ctrl+O"
            onActivated: root.closeDialog()
        }

        Shortcut {
            sequence: StandardKey.Cancel
            onActivated: root.closeDialog()
        }

        Loader {
            anchors.fill: parent
            id: separateDisplaySettingsLoader
            sourceComponent: displaySettingsDialogComponent
        }
    }

    Window {
        id: separatePlaceboSettingsWindow
        visible: useSeparateStreamSettingsWindows && placeboSettingsRect.opacity > 0.0
        transientParent: Chiaki.window
        flags: Qt.Dialog | Qt.FramelessWindowHint
        color: Material.background
        modality: Qt.NonModal
        x: Math.round(root.mapToGlobal(0, 0).x)
        y: Math.round(root.mapToGlobal(0, 0).y)
        width: Math.round(root.width)
        height: Math.min(Math.round(root.height), 650)
        onVisibleChanged: if (visible) requestActivate()

        Shortcut {
            sequence: "Ctrl+O"
            onActivated: root.closeDialog()
        }

        Shortcut {
            sequence: StandardKey.Cancel
            onActivated: root.closeDialog()
        }

        Loader {
            anchors.fill: parent
            id: separatePlaceboSettingsLoader
            sourceComponent: placeboSettingsDialogComponent
        }
    }

    Window {
        id: separateColorMappingSettingsWindow
        visible: useSeparateStreamSettingsWindows && colorMappingSettingsRect.opacity > 0.0
        transientParent: Chiaki.window
        flags: Qt.Dialog | Qt.FramelessWindowHint
        color: Material.background
        modality: Qt.NonModal
        x: Math.round(root.mapToGlobal(0, 0).x)
        y: Math.round(root.mapToGlobal(0, 0).y)
        width: Math.round(root.width)
        height: Math.min(Math.round(root.height), 600)
        onVisibleChanged: if (visible) requestActivate()

        Shortcut {
            sequence: "Ctrl+O"
            onActivated: root.closeDialog()
        }

        Shortcut {
            sequence: StandardKey.Cancel
            onActivated: root.closeDialog()
        }

        Loader {
            anchors.fill: parent
            id: separateColorMappingSettingsLoader
            sourceComponent: placeboColorMappingDialogComponent
        }
    }
    Rectangle {
        anchors {
            bottom: parent.bottom
            horizontalCenter: parent.horizontalCenter
            bottomMargin: 30
        }
        color: Material.accent
        width: errorLayout.width + 40
        height: errorLayout.height + 20
        radius: 8
        opacity: errorHideTimer.running ? 0.8 : 0.0

        Behavior on opacity { NumberAnimation { duration: 500 } }

        ColumnLayout {
            id: errorLayout
            anchors.centerIn: parent

            Label {
                id: errorTitleLabel
                Layout.alignment: Qt.AlignCenter
                font.bold: true
                font.pixelSize: 24
            }

            Label {
                id: errorTextLabel
                Layout.alignment: Qt.AlignCenter
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 20
            }
        }

        Timer {
            id: errorHideTimer
            interval: 2000
        }
    }

    Dialog {
        id: infoDialog
        property alias text: infoDialogLabel.text
        property Item restoreFocusItem
        parent: Overlay.overlay
        x: Math.round((root.width - width) / 2)
        y: Math.round((root.height - height) / 2)
        modal: true
        Material.roundedScale: Material.MediumScale
        onOpened: infoDialogLabel.forceActiveFocus(Qt.TabFocusReason)
        onClosed: {
            if (restoreFocusItem)
                restoreFocusItem.forceActiveFocus(Qt.TabFocusReason);
            infoDialogLabel.focus = false;
        }

        Component.onCompleted: {
            header.horizontalAlignment = Text.AlignHCenter;
            header.background = null;
        }

        ColumnLayout {
            spacing: 20

            Label {
                id: infoDialogLabel
                Keys.onEscapePressed: infoDialog.close()
                Keys.onReturnPressed: infoDialog.close()
            }

            RowLayout {
                Layout.alignment: Qt.AlignCenter

                Button {
                    text: qsTr("OK")
                    Material.background: Material.accent
                    flat: true
                    leftPadding: 50
                    onClicked: infoDialog.close()
                    Material.roundedScale: Material.SmallScale

                    Image {
                        anchors {
                            left: parent.left
                            verticalCenter: parent.verticalCenter
                            leftMargin: 12
                        }
                        width: 28
                        height: 28
                        sourceSize: Qt.size(width, height)
                        source: root.controllerButton("cross")
                    }
                }
            }
        }
    }

    ConfirmDialog {
        id: confirmDialog
    }

    RemindDialog {
        id: remindDialog
    }

    Connections {
        target: Chiaki

        function onSessionChanged() {
            if (Chiaki.session)
                root.showStreamView();
        }

        function onShowPsnView() {
            root.showPsnView();
        }

        function onPsnCredsExpired() {
            Chiaki.settings.psnRefreshToken = ""
            Chiaki.settings.psnAuthToken = ""
            Chiaki.settings.psnAuthTokenExpiry = ""
            Chiaki.settings.psnAccountId = ""
            root.showPSNTokenDialog(true);
        }

        function onError(title, text) {
            errorTitleLabel.text = title;
            errorTextLabel.text = text;
            errorHideTimer.start();
        }

        function onRegistDialogRequested(host, ps5, duid) {
            if(!duid)
                showRegistDialog(host, ps5);
            else
            {
                if(ps5)
                    root.showConfirmDialog(qsTr("Registration Type"), qsTr("Would you like to use automatic registration?"), () => root.autoRegister(true, host, ps5), () => root.autoRegister(false, host, ps5))
                else
                    root.showConfirmDialog(qsTr("Registration Type"), qsTr("Would you like to use automatic registration (must be main PS4 console registered to your PSN)?"), () => root.autoRegister(true, host, ps5), () => root.autoRegister(false, host, ps5))
            }
        }

        function onWakeupStartInitiated() {
            stack.replace(stack.get(0), autoConnectViewComponent, {}, StackView.Immediate);
        }
    }

    Component {
        id: mainViewComponent
        MainView { }
    }

    Component {
        id: streamViewComponent
        StreamView { }
    }

    Component {
        id: autoConnectViewComponent
        AutoConnectView { }
    }

    Component {
        id: psnViewComponent
        PsnView {}
    }

    Component {
        id: manualHostDialogComponent
        ManualHostDialog { }
    }

    Component {
        id: settingsDialogComponent
        SettingsDialog { }
    }

    Component {
        id: displaySettingsDialogComponent
        DisplaySettingsDialog { }
    }

    Component {
        id: placeboSettingsDialogComponent
        PlaceboSettingsDialog { }
    }

    Component {
        id: placeboColorMappingDialogComponent
        PlaceboColorMappingDialog { }
    }

    Component {
        id: profileDialogComponent
        ProfileDialog { }
    }

    Component {
        id: consolePinDialogComponent
        ConsolePinDialog { }
    }

    Component {
        id: steamShortcutDialogComponent
        SteamShortcutDialog { }
    }

    Component {
        id: psnTokenDialogComponent
        PSNTokenDialog { }
    }

    Component {
        id: registDialogComponent
        RegistDialog { }
    }

    Component {
        id: controllerMappingDialogComponent
        ControllerMappingDialog { }
    }
}
