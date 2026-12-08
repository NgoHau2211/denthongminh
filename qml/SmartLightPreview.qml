pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window

ApplicationWindow {
    id: root
    width: 700
    height: 540
    minimumWidth: 0
    minimumHeight: 0
    visible: true
    Component.onCompleted: {
        if (Screen.height <= 540)
            root.showFullScreen()
    }
    title: "Hệ thống đèn thông minh — Qt 6 QML"
    color: "#07111c"

    property color panel: "#101e2a"
    property color panelAlt: "#132331"
    property color borderColor: "#203342"
    property color textMain: "#e8eef4"
    property color textMuted: "#91a2b2"
    property color green: "#4ade57"
    property color yellow: "#ffbd19"
    property color blue: "#288de0"
    property color red: "#ef4444"
    property bool authenticated: false
    property string currentUsername: ""
    property string currentRole: ""
    property string authMessage: ""
    property string adminMessage: ""
    property var users: []
    property string adminSelectedUser: ""
    property var adminUserDevices: []
    property bool showRegistration: false
    property bool registrationComplete: false
    property string userPage: "dashboard"
    property string deviceMessage: ""
    property var devices: []
    property var products: []
    property string activeDeviceId: ""
    property var discoveredDevices: []
    property bool scanActive: false
    property var historyData: []
    property string historyMessage: ""
    property string deviceId: ""
    property bool mqttConnected: false
    property bool deviceAvailable: false
    property bool radarOnline: true
    property real brightnessPct: 36
    property bool presenceDetected: false
    property bool lampOn: true
    property int rssi: -53
    property int movingEnergy: 68
    property int stationaryEnergy: 31
    property string latestTimeText: "20/07/2025 15:30:45"
    property real configLightLow: 30
    property real configLightHigh: 35
    property int configRadarThreshold: 8
    property int configDelaySeconds: 15
    property bool baselineReady: false
    property bool baselineCollecting: false
    property real baselineProgress: 0
    property int baselineSecondsRemaining: 0
    property string actionMessage: ""
    property int chartRevision: 0
    property var timeLabels: [
        "14:30", "14:40", "14:50", "15:00",
        "15:10", "15:20", "15:30"
    ]
    property bool configLdrEnabled: false
    property bool ldrEnabled: configLdrEnabled
    property bool manualMode: false
    property int configRadarRangeIndex: 0
    property int radarRangeIndex: configRadarRangeIndex
    property var radarRanges: [
        "1,50 m (G2)", "2,25 m (G3)", "3,00 m (G4)",
        "3,75 m (G5)", "4,50 m (G6)", "5,25 m (G7)",
        "6,00 m (G8)"
    ]

    signal saveSettingsRequested(real lightLow, real lightHigh,
                                 int radarThreshold, int maxGate,
                                 bool ldrEnabled, int delaySeconds)
    signal baselineStartRequested(int seconds)
    signal baselineClearRequested()
    signal modeRequested(string mode)
    signal relayRequested(bool enabled)
    signal ldrEnabledRequested(bool enabled)
    signal loginRequested(string username, string password)
    signal logoutRequested()
    signal addUserRequested(string username, string password)
    signal deleteUserRequested(string username)
    signal adminUserDevicesRequested(string username)
    signal registerRequested(string username, string password)
    signal addDeviceRequested(string name, string deviceId, string location)
    signal updateDeviceRequested(string originalDeviceId, string name,
                                 string deviceId, string location)
    signal deleteDeviceRequested(string deviceId)
    signal refreshHistoryRequested(string deviceId)
    signal clearHistoryRequested(string deviceId)
    signal exportHistoryCsvRequested(string deviceId, string cleanPath)
    signal startDeviceScanRequested()
    signal pairDeviceRequested(string productCode, string deviceId,
                               string name, string location)
    signal selectDeviceRequested(string deviceId)

    Timer {
        id: baselineCountdown
        interval: 1000
        repeat: true
        onTriggered: {
            if (root.baselineSecondsRemaining > 0)
                root.baselineSecondsRemaining--
            if (root.baselineSecondsRemaining <= 0)
                stop()
        }
    }

    onAuthenticatedChanged: {
        loginPassword.clear()
        if (!authenticated)
            loginUsername.forceActiveFocus()
    }
    onRegistrationCompleteChanged: {
        if (registrationComplete) {
            showRegistration = false
            registrationComplete = false
        }
    }

    onBrightnessDataChanged: realtimeChart.requestPaint()
    onMovingDataChanged: realtimeChart.requestPaint()
    onStationaryDataChanged: realtimeChart.requestPaint()
    onConfigLightLowChanged: realtimeChart.requestPaint()
    onBaselineDataChanged: baselineChart.requestPaint()
    onCurrentRadarDataChanged: baselineChart.requestPaint()
    onChartRevisionChanged: {
        realtimeChart.requestPaint()
        baselineChart.requestPaint()
    }

    property var brightnessData: [
        38, 35, 32, 36, 39, 41, 37, 42, 44, 40, 46, 43, 45, 48,
        39, 42, 37, 41, 43, 38, 45, 39, 36, 41, 38, 35, 39, 37,
        40, 36, 38, 42, 39, 36, 37, 41, 34, 39, 42, 37, 36
    ]
    property var movingData: [
        24, 20, 18, 17, 15, 16, 18, 20, 17, 19, 21, 22, 25, 28,
        34, 21, 52, 25, 73, 28, 61, 24, 32, 27, 79, 31, 45, 26,
        29, 25, 84, 34, 41, 29, 25, 24, 28, 22, 78, 49, 61
    ]
    property var stationaryData: [
        19, 16, 14, 12, 15, 18, 26, 20, 17, 14, 18, 16, 21, 18,
        15, 19, 22, 16, 18, 21, 20, 24, 19, 22, 18, 20, 26, 23,
        27, 25, 22, 26, 24, 21, 18, 22, 19, 25, 21, 24, 27
    ]
    property var baselineData: [
        30, 28, 27, 29, 31, 30, 32, 29, 28, 31, 30, 29, 31, 32,
        30, 33, 31, 32, 34, 33, 35, 34, 36, 35, 38, 40, 36, 34,
        33, 31, 30, 29, 28, 30, 31, 29, 28, 27, 29, 30, 28
    ]
    property var currentRadarData: [
        38, 34, 32, 31, 35, 36, 34, 37, 39, 36, 38, 40, 37, 39,
        42, 40, 45, 43, 47, 41, 46, 44, 49, 52, 46, 54, 58, 51,
        63, 80, 55, 49, 52, 48, 45, 47, 43, 49, 46, 50, 55
    ]

    component Panel: Rectangle {
        radius: 7
        color: root.panel
        border.color: root.borderColor
        border.width: 1
    }

    component TitleText: Text {
        color: root.textMain
        font.pixelSize: 9
        font.bold: true
    }

    component MutedText: Text {
        color: root.textMuted
        font.pixelSize: 9
    }

    component LegendItem: Row {
        id: legendItem
        required property string label
        required property color lineColor
        property bool dashed: false
        spacing: 4
        Rectangle {
            width: 14
            height: 3
            color: legendItem.dashed ? "transparent" : legendItem.lineColor
            anchors.verticalCenter: parent.verticalCenter
            border.color: legendItem.dashed ? legendItem.lineColor : "transparent"
            border.width: 1
        }
        Text {
            text: legendItem.label
            color: root.textMuted
            font.pixelSize: 8
        }
    }

    component SmallButton: Button {
        id: smallButton
        property color buttonColor: "#1c65b5"
        implicitHeight: 25
        leftPadding: 9
        rightPadding: 9
        contentItem: Text {
            text: smallButton.text
            color: "white"
            font.pixelSize: 8
            font.bold: true
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 4
            color: smallButton.down
                   ? Qt.darker(smallButton.buttonColor, 1.2)
                   : smallButton.buttonColor
            border.color: Qt.lighter(smallButton.buttonColor, 1.25)
        }
    }

    component ValueBox: Rectangle {
        id: valueBox
        required property string value
        property string suffix: ""
        implicitWidth: 66
        implicitHeight: 25
        radius: 4
        color: "#09131d"
        border.color: root.borderColor
        Text {
            anchors.centerIn: parent
            text: valueBox.value + valueBox.suffix
            color: root.textMain
            font.pixelSize: 9
            font.bold: true
        }
        Text {
            anchors.right: parent.right
            anchors.rightMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            text: "⌃\n⌄"
            color: root.textMuted
            font.pixelSize: 7
            lineHeight: 0.65
        }
    }

    component ConfigItem: Rectangle {
        id: configItem
        required property string label
        property string hint: ""
        property bool numeric: false
        property int numberValue: 0
        property int minimumValue: 0
        property int maximumValue: 100
        property int stepSize: 1
        property string textValue: ""
        property color valueColor: root.textMain
        signal activated()

        function commitNumericText() {
            if (!numeric)
                return
            var parsed = parseInt(numericInput.text, 10)
            if (isNaN(parsed)) {
                numericInput.text = String(numberValue)
                return
            }
            parsed = Math.max(minimumValue,
                              Math.min(maximumValue, parsed))
            numberValue = parsed
            numericInput.text = String(parsed)
        }

        onNumberValueChanged: {
            if (!numericInput.activeFocus)
                numericInput.text = String(numberValue)
        }

        Layout.fillWidth: true
        Layout.fillHeight: true
        radius: 4
        color: root.panelAlt

        Column {
            anchors.left: parent.left
            anchors.leftMargin: 7
            anchors.verticalCenter: parent.verticalCenter
            width: parent.width - 73
            spacing: 1
            Text {
                width: parent.width
                text: configItem.label
                color: root.textMain
                font.pixelSize: 7
                elide: Text.ElideRight
            }
            Text {
                visible: configItem.hint.length > 0
                width: parent.width
                text: configItem.hint
                color: root.textMuted
                font.pixelSize: 6
                elide: Text.ElideRight
            }
        }

        Rectangle {
            id: compactValueBox
            anchors.right: parent.right
            anchors.rightMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: 63
            height: 22
            radius: 4
            color: "#09131d"
            border.color: numericInput.activeFocus
                          ? root.blue : root.borderColor

            TextInput {
                id: numericInput
                visible: configItem.numeric
                anchors.left: parent.left
                anchors.leftMargin: 6
                anchors.right: arrowColumn.left
                anchors.top: parent.top
                anchors.bottom: parent.bottom
                text: String(configItem.numberValue)
                color: configItem.valueColor
                font.pixelSize: 7
                font.bold: true
                verticalAlignment: TextInput.AlignVCenter
                horizontalAlignment: TextInput.AlignLeft
                selectByMouse: true
                inputMethodHints: Qt.ImhDigitsOnly
                clip: true
                validator: IntValidator {
                    bottom: configItem.minimumValue
                    top: configItem.maximumValue
                }
                onAccepted: {
                    configItem.commitNumericText()
                    focus = false
                }
                onEditingFinished: configItem.commitNumericText()
            }

            Text {
                visible: !configItem.numeric
                anchors.left: parent.left
                anchors.leftMargin: 6
                anchors.right: arrowColumn.left
                anchors.verticalCenter: parent.verticalCenter
                text: configItem.textValue
                color: configItem.valueColor
                font.pixelSize: 7
                font.bold: true
                elide: Text.ElideRight
            }

            Column {
                id: arrowColumn
                anchors.right: parent.right
                anchors.rightMargin: 3
                anchors.verticalCenter: parent.verticalCenter
                width: 12
                visible: configItem.numeric
                Text {
                    width: parent.width
                    height: 10
                    text: "⌃"
                    color: root.textMuted
                    font.pixelSize: 7
                    horizontalAlignment: Text.AlignHCenter
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            configItem.commitNumericText()
                            numericInput.focus = false
                            configItem.numberValue = Math.min(
                                configItem.maximumValue,
                                configItem.numberValue + configItem.stepSize)
                        }
                    }
                }
                Text {
                    width: parent.width
                    height: 10
                    text: "⌄"
                    color: root.textMuted
                    font.pixelSize: 7
                    horizontalAlignment: Text.AlignHCenter
                    MouseArea {
                        anchors.fill: parent
                        onClicked: {
                            configItem.commitNumericText()
                            numericInput.focus = false
                            configItem.numberValue = Math.max(
                                configItem.minimumValue,
                                configItem.numberValue - configItem.stepSize)
                        }
                    }
                }
            }

            Text {
                visible: !configItem.numeric
                anchors.right: parent.right
                anchors.rightMargin: 4
                anchors.verticalCenter: parent.verticalCenter
                text: "⌄"
                color: root.textMuted
                font.pixelSize: 7
            }
            MouseArea {
                anchors.fill: parent
                enabled: !configItem.numeric
                onClicked: configItem.activated()
            }
        }
    }

    Item {
        id: loginSurface
        width: 700
        height: 540
        anchors.centerIn: parent
        scale: Math.min(root.width / width, root.height / height)
        transformOrigin: Item.Center
        visible: !root.authenticated

        Rectangle {
            anchors.fill: parent
            color: root.color
        }
        Panel {
            width: 330
            height: 340
            anchors.centerIn: parent
            visible: !root.showRegistration

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 32
                spacing: 13

                Text {
                    Layout.fillWidth: true
                    text: "SMARTLIGHT"
                    color: root.green
                    font.pixelSize: 12
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                }
                Text {
                    Layout.fillWidth: true
                    text: "Đăng nhập hệ thống"
                    color: root.textMain
                    font.pixelSize: 23
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                }
                Text {
                    Layout.fillWidth: true
                    text: "Quản lý và giám sát đèn thông minh"
                    color: root.textMuted
                    font.pixelSize: 10
                    horizontalAlignment: Text.AlignHCenter
                }
                Item { Layout.preferredHeight: 4 }
                TextField {
                    id: loginUsername
                    Layout.fillWidth: true
                    Layout.preferredHeight: 39
                    placeholderText: "Tên tài khoản"
                    color: root.textMain
                    font.pixelSize: 11
                    selectByMouse: true
                    background: Rectangle {
                        radius: 5
                        color: "#09131d"
                        border.color: loginUsername.activeFocus
                                      ? root.blue : root.borderColor
                    }
                }
                TextField {
                    id: loginPassword
                    Layout.fillWidth: true
                    Layout.preferredHeight: 39
                    placeholderText: "Mật khẩu"
                    echoMode: TextInput.Password
                    color: root.textMain
                    font.pixelSize: 11
                    selectByMouse: true
                    onAccepted: root.loginRequested(
                                    loginUsername.text, loginPassword.text)
                    background: Rectangle {
                        radius: 5
                        color: "#09131d"
                        border.color: loginPassword.activeFocus
                                      ? root.blue : root.borderColor
                    }
                }
                Text {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 16
                    text: root.authMessage
                    color: root.red
                    font.pixelSize: 9
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                SmallButton {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 40
                    text: "ĐĂNG NHẬP"
                    buttonColor: "#087f5b"
                    onClicked: root.loginRequested(
                                   loginUsername.text, loginPassword.text)
                }
                SmallButton {
                    Layout.fillWidth: true
                    text: "Đăng ký tài khoản mới"
                    buttonColor: "#3c4c5c"
                    onClicked: {
                        root.authMessage = ""
                        root.showRegistration = true
                    }
                }
            }
        }

        Panel {
            width: 330
            height: 365
            anchors.centerIn: parent
            visible: root.showRegistration
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 32
                spacing: 13
                Text {
                    Layout.fillWidth: true
                    text: "Tạo tài khoản user"
                    color: root.textMain
                    font.pixelSize: 22
                    font.bold: true
                    horizontalAlignment: Text.AlignHCenter
                }
                Text {
                    Layout.fillWidth: true
                    text: "Tài khoản đăng ký sẽ được vào dashboard thiết bị"
                    color: root.textMuted
                    font.pixelSize: 9
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.Wrap
                }
                TextField {
                    id: registerUsername
                    Layout.fillWidth: true
                    Layout.preferredHeight: 39
                    placeholderText: "Tên tài khoản"
                    color: root.textMain
                    background: Rectangle {
                        radius: 5; color: "#09131d"
                        border.color: registerUsername.activeFocus ? root.blue : root.borderColor
                    }
                }
                TextField {
                    id: registerPassword
                    Layout.fillWidth: true
                    Layout.preferredHeight: 39
                    placeholderText: "Mật khẩu"
                    echoMode: TextInput.Password
                    color: root.textMain
                    background: Rectangle {
                        radius: 5; color: "#09131d"
                        border.color: registerPassword.activeFocus ? root.blue : root.borderColor
                    }
                }
                Text {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 16
                    text: root.authMessage
                    color: root.red
                    font.pixelSize: 9
                    horizontalAlignment: Text.AlignHCenter
                }
                SmallButton {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 38
                    text: "ĐĂNG KÝ"
                    buttonColor: "#087f5b"
                    onClicked: {
                        root.registerRequested(registerUsername.text,
                                               registerPassword.text)
                        registerPassword.clear()
                    }
                }
                SmallButton {
                    Layout.fillWidth: true
                    text: "Quay lại đăng nhập"
                    buttonColor: "#3c4c5c"
                    onClicked: {
                        root.authMessage = ""
                        root.showRegistration = false
                    }
                }
            }
        }
    }

    Item {
        id: adminSurface
        width: 700
        height: 540
        anchors.centerIn: parent
        scale: Math.min(root.width / width, root.height / height)
        transformOrigin: Item.Center
        visible: root.authenticated && root.currentRole === "admin"
        property bool showingUserDevices: false

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 12

            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: 48
                Column {
                    Layout.fillWidth: true
                    spacing: 3
                    Text {
                        text: adminSurface.showingUserDevices
                              ? "Thiết bị của " + root.adminSelectedUser
                              : "Quản trị tài khoản"
                        color: root.textMain
                        font.pixelSize: 22
                        font.bold: true
                    }
                    Text {
                        text: "Đăng nhập: " + root.currentUsername
                        color: root.textMuted
                        font.pixelSize: 9
                    }
                }
                SmallButton {
                    visible: adminSurface.showingUserDevices
                    text: "Quay lại danh sách"
                    buttonColor: "#3c4c5c"
                    onClicked: adminSurface.showingUserDevices = false
                }
                SmallButton {
                    text: "Đăng xuất"
                    buttonColor: "#7f1d1d"
                    onClicked: root.logoutRequested()
                }
            }

            Panel {
                visible: !adminSurface.showingUserDevices
                Layout.fillWidth: true
                Layout.preferredHeight: 128
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 8
                    TitleText { text: "THÊM TÀI KHOẢN USER" }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 9
                        TextField {
                            id: newUsername
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            placeholderText: "Tên tài khoản"
                            color: root.textMain
                            background: Rectangle {
                                radius: 4; color: "#09131d"
                                border.color: root.borderColor
                            }
                        }
                        TextField {
                            id: newPassword
                            Layout.fillWidth: true
                            Layout.preferredHeight: 36
                            placeholderText: "Mật khẩu (ít nhất 6 ký tự)"
                            echoMode: TextInput.Password
                            color: root.textMain
                            background: Rectangle {
                                radius: 4; color: "#09131d"
                                border.color: root.borderColor
                            }
                        }
                        SmallButton {
                            text: "Thêm user"
                            buttonColor: "#087f5b"
                            onClicked: {
                                root.addUserRequested(
                                    newUsername.text, newPassword.text)
                                newPassword.clear()
                            }
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.adminMessage
                        color: root.yellow
                        font.pixelSize: 9
                        elide: Text.ElideRight
                    }
                }
            }

            Panel {
                visible: !adminSurface.showingUserDevices
                Layout.fillWidth: true
                Layout.fillHeight: true
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        TitleText {
                            Layout.fillWidth: true
                            text: "DANH SÁCH TÀI KHOẢN"
                        }
                        MutedText { text: root.users.length + " tài khoản" }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        radius: 4
                        color: root.panelAlt
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            Text { Layout.fillWidth: true; text: "TÀI KHOẢN"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                            Text { Layout.preferredWidth: 100; text: "VAI TRÒ"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                            Item { Layout.preferredWidth: 154 }
                        }
                    }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 5
                        model: root.users
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                            width: ListView.view.width
                            height: 43
                            radius: 4
                            color: "#0c1823"
                            border.color: root.borderColor
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 8
                                Text {
                                    Layout.fillWidth: true
                                    text: modelData.username
                                    color: root.textMain
                                    font.pixelSize: 10
                                    font.bold: true
                                    MouseArea {
                                        anchors.fill: parent
                                        enabled: modelData.role === "user"
                                        cursorShape: Qt.PointingHandCursor
                                        onClicked: {
                                            root.adminUserDevicesRequested(
                                                modelData.username)
                                            adminSurface.showingUserDevices = true
                                        }
                                    }
                                }
                                Text {
                                    Layout.preferredWidth: 100
                                    text: modelData.role === "admin" ? "ADMIN" : "USER"
                                    color: modelData.role === "admin" ? root.yellow : root.green
                                    font.pixelSize: 9
                                    font.bold: true
                                }
                                SmallButton {
                                    Layout.preferredWidth: 72
                                    text: "Thiết bị"
                                    visible: modelData.role === "user"
                                    buttonColor: "#2563a6"
                                    onClicked: {
                                        root.adminUserDevicesRequested(
                                            modelData.username)
                                        adminSurface.showingUserDevices = true
                                    }
                                }
                                SmallButton {
                                    Layout.preferredWidth: 72
                                    text: "Xóa"
                                    visible: modelData.role === "user"
                                    buttonColor: "#7f1d1d"
                                    onClicked: root.deleteUserRequested(modelData.username)
                                }
                            }
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                visible: adminSurface.showingUserDevices
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 15
                    spacing: 8
                    RowLayout {
                        Layout.fillWidth: true
                        TitleText {
                            Layout.fillWidth: true
                            text: "DANH SÁCH THIẾT BỊ SỞ HỮU"
                        }
                        MutedText {
                            text: root.adminUserDevices.length + " thiết bị"
                        }
                    }
                    Rectangle {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 30
                        radius: 4
                        color: root.panelAlt
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 12
                            anchors.rightMargin: 12
                            Text { Layout.preferredWidth: 155; text: "TÊN THIẾT BỊ"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                            Text { Layout.fillWidth: true; text: "MÃ ESP"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                            Text { Layout.preferredWidth: 135; text: "VỊ TRÍ"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                        }
                    }
                    ListView {
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        clip: true
                        spacing: 6
                        model: root.adminUserDevices
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width
                            height: 52
                            radius: 4
                            color: "#0c1823"
                            border.color: root.borderColor
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                Text { Layout.preferredWidth: 155; text: modelData.name; color: root.textMain; font.pixelSize: 10; font.bold: true; elide: Text.ElideRight }
                                Text { Layout.fillWidth: true; text: modelData.deviceId; color: root.green; font.pixelSize: 9; elide: Text.ElideRight }
                                Text { Layout.preferredWidth: 135; text: modelData.location === "" ? "—" : modelData.location; color: root.textMuted; font.pixelSize: 9; elide: Text.ElideRight }
                            }
                        }
                        Text {
                            anchors.centerIn: parent
                            visible: root.adminUserDevices.length === 0
                            text: "Tài khoản này chưa sở hữu thiết bị nào"
                            color: root.textMuted
                            font.pixelSize: 11
                        }
                    }
                }
            }
        }
    }

    Item {
        id: deviceSurface
        width: 700
        height: 500
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 3
        scale: Math.min(root.width / 700, (root.height - 40) / 500)
        transformOrigin: Item.Top
        visible: root.authenticated && root.currentRole === "user"
                 && root.userPage === "devices"
        property string editingDeviceId: ""
        property string flow: "list"
        property string selectedProductCode: ""
        property string selectedProductName: ""

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: deviceSurface.flow === "list" ? "Thiết bị của tôi"
                          : deviceSurface.flow === "products" ? "Chọn sản phẩm"
                          : "Liên kết " + deviceSurface.selectedProductName
                    color: root.textMain; font.pixelSize: 22; font.bold: true
                }
                SmallButton {
                    visible: deviceSurface.flow !== "list"
                    text: "Quay lại"
                    buttonColor: "#3c4c5c"
                    onClicked: deviceSurface.flow = deviceSurface.flow === "pair" ? "products" : "list"
                }
                SmallButton {
                    visible: deviceSurface.flow === "list"
                    text: "+ Thêm thiết bị"
                    buttonColor: "#087f5b"
                    onClicked: { root.deviceMessage = ""; deviceSurface.flow = "products" }
                }
            }

            Panel {
                Layout.fillWidth: true; Layout.fillHeight: true
                visible: deviceSurface.flow === "products"
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 18; spacing: 12
                    MutedText { text: "Chọn sản phẩm bạn muốn liên kết với tài khoản" }
                    GridView {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        cellWidth: 215; cellHeight: 150; clip: true
                        model: root.products
                        delegate: Rectangle {
                            required property var modelData
                            width: 200; height: 132; radius: 7
                            color: "#0c1823"; border.color: root.green
                            Column {
                                anchors.fill: parent; anchors.margins: 15; spacing: 8
                                Text { text: "ESP"; color: root.green; font.pixelSize: 25; font.bold: true }
                                Text { width: parent.width; text: modelData.name; color: root.textMain; font.pixelSize: 12; font.bold: true }
                                Text { width: parent.width; text: modelData.description; color: root.textMuted; font.pixelSize: 8; wrapMode: Text.Wrap }
                            }
                            MouseArea {
                                anchors.fill: parent; cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    deviceSurface.selectedProductCode = modelData.productCode
                                    deviceSurface.selectedProductName = modelData.name
                                    deviceSurface.flow = "pair"
                                }
                            }
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true; Layout.fillHeight: true
                visible: deviceSurface.flow === "pair"
                ColumnLayout {
                    width: 380; anchors.centerIn: parent; spacing: 12
                    Text { Layout.fillWidth: true; text: "Nhập thông tin ESP để liên kết"; color: root.textMain; font.pixelSize: 16; font.bold: true; horizontalAlignment: Text.AlignHCenter }
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            Layout.fillWidth: true
                            text: root.scanActive ? "Đang quét các ESP online..."
                                  : root.discoveredDevices.length > 0
                                    ? "Chọn một thiết bị online vừa tìm thấy"
                                    : "Bấm Quét thiết bị để tìm ESP trên MQTT"
                            color: root.scanActive ? root.yellow
                                  : root.discoveredDevices.length > 0
                                    ? root.green : root.textMuted
                            font.pixelSize: 9
                        }
                        SmallButton {
                            text: root.scanActive ? "Đang quét..." : "Quét thiết bị"
                            enabled: !root.scanActive
                            buttonColor: "#2563a6"
                            onClicked: {
                                root.discoveredDevices = []
                                pairCode.clear()
                                root.deviceMessage = "Đang quét từ đầu..."
                                root.startDeviceScanRequested()
                            }
                        }
                    }
                    ComboBox {
                        id: discoveredDeviceBox
                        Layout.fillWidth: true
                        Layout.preferredHeight: 36
                        visible: root.discoveredDevices.length > 0
                        model: root.discoveredDevices
                        onActivated: pairCode.text = currentText
                        onModelChanged: {
                            if (root.discoveredDevices && root.discoveredDevices.length > 0) {
                                if (pairCode.text === "" || root.discoveredDevices.indexOf(pairCode.text) === -1) {
                                    pairCode.text = root.discoveredDevices[0]
                                }
                            } else {
                                pairCode.clear()
                            }
                        }
                        contentItem: Text {
                            leftPadding: 9
                            text: discoveredDeviceBox.displayText
                            color: root.textMain
                            font.pixelSize: 10
                            verticalAlignment: Text.AlignVCenter
                        }
                        background: Rectangle { radius: 4; color: "#09131d"; border.color: root.green }
                    }
                    TextField { id: pairCode; Layout.fillWidth: true; readOnly: true; placeholderText: "Mã ESP sẽ hiện sau khi quét và chọn"; color: root.textMain; background: Rectangle { radius: 4; color: "#09131d"; border.color: root.borderColor } }
                    TextField { id: pairName; Layout.fillWidth: true; placeholderText: "Tên gợi nhớ, ví dụ: Đèn phòng khách"; color: root.textMain; background: Rectangle { radius: 4; color: "#09131d"; border.color: root.borderColor } }
                    TextField { id: pairLocation; Layout.fillWidth: true; placeholderText: "Vị trí (không bắt buộc)"; color: root.textMain; background: Rectangle { radius: 4; color: "#09131d"; border.color: root.borderColor } }
                    Text { Layout.fillWidth: true; text: root.deviceMessage; color: root.yellow; font.pixelSize: 9; horizontalAlignment: Text.AlignHCenter }
                    SmallButton {
                        Layout.fillWidth: true; Layout.preferredHeight: 38
                        text: "LIÊN KẾT THIẾT BỊ"; buttonColor: "#087f5b"
                        onClicked: {
                            root.pairDeviceRequested(deviceSurface.selectedProductCode,
                                                     pairCode.text, pairName.text,
                                                     pairLocation.text)
                            if (root.deviceMessage === "Liên kết thiết bị thành công") {
                                pairCode.clear(); pairName.clear(); pairLocation.clear()
                                deviceSurface.flow = "list"
                            }
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true; Layout.fillHeight: true
                visible: deviceSurface.flow === "list"
                ColumnLayout {
                    anchors.fill: parent; anchors.margins: 14; spacing: 8
                    MutedText { text: root.devices.length === 0 ? "Chưa có thiết bị. Bấm Thêm thiết bị để bắt đầu." : "Bấm vào thiết bị để mở dashboard cảm biến và điều khiển." }
                    ListView {
                        Layout.fillWidth: true; Layout.fillHeight: true
                        clip: true; spacing: 7; model: root.devices
                        delegate: Rectangle {
                            required property var modelData
                            width: ListView.view.width; height: 68; radius: 5
                            color: root.activeDeviceId === modelData.deviceId ? "#12352f" : "#0c1823"
                            border.color: root.activeDeviceId === modelData.deviceId ? root.green : root.borderColor
                            RowLayout {
                                anchors.fill: parent; anchors.margins: 10
                                Text { text: "ESP"; color: root.green; font.pixelSize: 15; font.bold: true }
                                Column {
                                    Layout.fillWidth: true
                                    Text { text: modelData.name; color: root.textMain; font.pixelSize: 11; font.bold: true }
                                    Text { text: modelData.deviceId + (modelData.location === "" ? "" : "  •  " + modelData.location); color: root.textMuted; font.pixelSize: 8 }
                                }
                                SmallButton {
                                    text: "Mở dashboard"; buttonColor: "#087f5b"
                                    onClicked: {
                                        root.selectDeviceRequested(modelData.deviceId)
                                        root.userPage = "dashboard"
                                    }
                                }
                                SmallButton { text: "Xóa"; buttonColor: "#7f1d1d"; onClicked: root.deleteDeviceRequested(modelData.deviceId) }
                            }
                        }
                    }
                }
            }
        }
    }

    Item {
        id: designSurface
        width: 700
        height: 540
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 2
        scale: Math.min(root.width / width, (root.height - 40) / height)
        transformOrigin: Item.Top
        visible: root.authenticated && root.currentRole === "user"
                 && root.userPage === "dashboard"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 4
            spacing: 8

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 113
            Layout.minimumHeight: 113
            Layout.maximumHeight: 113
            spacing: 8

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 7
                    TitleText { text: "ĐỘ SÁNG HIỆN TẠI" }
                    Row {
                        spacing: 12
                        Text {
                            text: "☀"
                            color: root.yellow
                            font.pixelSize: 31
                        }
                        Text {
                            text: Math.round(root.brightnessPct)
                            color: root.textMain
                            font.pixelSize: 23
                            font.bold: true
                        }
                        Text {
                            text: "%"
                            color: root.textMain
                            font.pixelSize: 16
                            anchors.bottom: parent.bottom
                            anchors.bottomMargin: 4
                        }
                    }
                    Rectangle {
                        width: parent.width
                        height: 6
                        radius: 3
                        color: "#405162"
                        Rectangle {
                            width: parent.width * Math.max(
                                       0, Math.min(100, root.brightnessPct)) / 100
                            height: parent.height
                            radius: 3
                            color: root.yellow
                        }
                    }
                    MutedText {
                        text: "Ngưỡng: " + Math.round(root.configLightLow) + " %"
                    }
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 12
                    TitleText { text: "TRẠNG THÁI HIỆN DIỆN" }
                    Row {
                        spacing: 10
                        Text {
                            text: "♟"
                            color: root.presenceDetected ? root.green : root.textMuted
                            font.pixelSize: 29
                        }
                        Text {
                            text: root.presenceDetected ? "Có người" : "Không có người"
                            color: root.presenceDetected ? root.green : root.textMuted
                            font.pixelSize: 15
                            font.bold: true
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    MutedText {
                        text: root.radarOnline
                              ? "Trạng thái: Đang hoạt động"
                              : "Trạng thái: Mất kết nối radar"
                    }
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 11
                    TitleText { text: "TRẠNG THÁI ĐÈN" }
                    Row {
                        spacing: 9
                        Text {
                            text: "●"
                            color: root.lampOn ? root.yellow : "#526170"
                            font.pixelSize: 32
                            style: Text.Outline
                            styleColor: "#815f08"
                        }
                        Text {
                            text: root.lampOn ? "BẬT" : "TẮT"
                            color: root.lampOn ? root.green : root.textMuted
                            font.pixelSize: 16
                            font.bold: true
                            anchors.verticalCenter: parent.verticalCenter
                        }
                    }
                    MutedText {
                        visible: !root.manualMode
                        text: root.lampOn ? "Relay: ON" : "Relay: OFF"
                    }
                    Row {
                        visible: root.manualMode
                        spacing: 4
                        SmallButton {
                            text: "BẬT ĐÈN"
                            implicitWidth: 49
                            implicitHeight: 20
                            buttonColor: "#167a3a"
                            onClicked: {
                                root.lampOn = true
                                root.actionMessage = "Đang gửi lệnh bật đèn..."
                                root.relayRequested(true)
                            }
                        }
                        SmallButton {
                            text: "TẮT ĐÈN"
                            implicitWidth: 49
                            implicitHeight: 20
                            buttonColor: "#8f2424"
                            onClicked: {
                                root.lampOn = false
                                root.actionMessage = "Đang gửi lệnh tắt đèn..."
                                root.relayRequested(false)
                            }
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 10
                    TitleText { text: "CHẾ ĐỘ" }
                    Rectangle {
                        width: 80
                        height: 27
                        radius: 14
                        color: "#1671d9"
                        Text {
                            anchors.centerIn: parent
                            text: root.manualMode ? "THỦ CÔNG" : "TỰ ĐỘNG"
                            color: "white"
                            font.pixelSize: 10
                            font.bold: true
                        }
                    }
                    Row {
                        spacing: 18
                        MutedText {
                            text: "Thủ công"
                            anchors.verticalCenter: parent.verticalCenter
                        }
                        Rectangle {
                            id: modeSwitch
                            width: 28
                            height: 16
                            radius: 8
                            color: "#566474"
                            Rectangle {
                                width: 12
                                height: 12
                                radius: 6
                                x: root.manualMode ? parent.width - width - 2 : 2
                                y: 2
                                color: "#cbd5df"
                            }
                            MouseArea {
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.manualMode = !root.manualMode
                                    root.modeRequested(root.manualMode
                                                       ? "manual" : "auto")
                                }
                            }
                        }
                    }
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Column {
                    anchors.fill: parent
                    anchors.margins: 13
                    spacing: 7
                    TitleText { text: "KẾT NỐI WI-FI" }
                    Row {
                        spacing: 11
                        Text {
                            text: "⌁"
                            color: "#1994ef"
                            font.pixelSize: 36
                            rotation: -30
                        }
                        Column {
                            spacing: 3
                            MutedText { text: "RSSI" }
                            Text {
                                text: root.rssi + " dBm"
                                color: root.mqttConnected && root.deviceAvailable
                                       ? root.green : root.red
                                font.pixelSize: 12
                                font.bold: true
                            }
                        }
                    }
                    MutedText {
                        text: !root.mqttConnected
                              ? "Mất kết nối MQTT"
                              : !root.deviceAvailable
                                ? "ESP32 đang offline"
                                : (root.rssi >= -67 ? "Tín hiệu: Tốt"
                                                   : "Tín hiệu: Yếu")
                        color: root.mqttConnected && root.deviceAvailable
                               ? root.textMuted : root.red
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 225
            Layout.minimumHeight: 225
            Layout.maximumHeight: 225
            spacing: 8

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 410

                TitleText {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 14
                    text: "BIỂU ĐỒ THỜI GIAN"
                }
                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.rightMargin: 38
                    anchors.topMargin: 8
                    width: 58
                    height: 23
                    radius: 4
                    color: root.panelAlt
                    border.color: root.borderColor
                    Text {
                        anchors.centerIn: parent
                        text: "1 giờ  ⌄"
                        color: root.textMain
                        font.pixelSize: 8
                    }
                }
                Rectangle {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 8
                    width: 24
                    height: 23
                    radius: 4
                    color: root.panelAlt
                    border.color: root.borderColor
                    Text {
                        anchors.centerIn: parent
                        text: "▣"
                        color: root.textMuted
                        font.pixelSize: 11
                    }
                }

                Row {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.leftMargin: 14
                    anchors.topMargin: 39
                    spacing: 13
                    LegendItem { label: "Độ sáng (%)"; lineColor: root.yellow }
                    LegendItem { label: "Năng lượng chuyển động"; lineColor: root.green }
                    LegendItem { label: "Năng lượng đứng yên"; lineColor: root.blue }
                    LegendItem {
                        label: "Ngưỡng sáng"
                        lineColor: root.red
                        dashed: true
                    }
                }

                Canvas {
                    id: realtimeChart
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 10
                    anchors.topMargin: 61
                    anchors.bottomMargin: 10
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        var left = 25
                        var top = 7
                        var right = 6
                        var bottom = 22
                        var pw = width - left - right
                        var ph = height - top - bottom

                        ctx.strokeStyle = "#1e3444"
                        ctx.lineWidth = 1
                        ctx.font = "8px sans-serif"
                        ctx.fillStyle = root.textMuted
                        ctx.textAlign = "right"
                        ctx.textBaseline = "middle"
                        for (var row = 0; row <= 5; ++row) {
                            var gy = top + row * ph / 5
                            ctx.beginPath()
                            ctx.moveTo(left, gy)
                            ctx.lineTo(left + pw, gy)
                            ctx.stroke()
                            ctx.fillText(100 - row * 20, left - 5, gy)
                        }
                        for (var column = 0; column <= 6; ++column) {
                            var gx = left + column * pw / 6
                            ctx.beginPath()
                            ctx.moveTo(gx, top)
                            ctx.lineTo(gx, top + ph)
                            ctx.stroke()
                        }

                        function curve(values, curveColor, dashed, spanWidth) {
                            if (!values || values.length === 0)
                                return
                            ctx.strokeStyle = curveColor
                            ctx.lineWidth = 1.5
                            ctx.setLineDash(dashed ? [4, 3] : [])
                            ctx.beginPath()
                            var offset = spanWidth
                                       ? 0 : Math.max(0, 41 - values.length)
                            var denominator = spanWidth
                                            ? Math.max(1, values.length - 1)
                                            : 40
                            for (var i = 0; i < values.length; ++i) {
                                var x = left + (offset + i) * pw / denominator
                                var safeValue = Math.max(0, Math.min(100, values[i]))
                                var y = top + ph - safeValue * ph / 100
                                if (i === 0) ctx.moveTo(x, y)
                                else ctx.lineTo(x, y)
                            }
                            ctx.stroke()
                            ctx.setLineDash([])
                        }

                        curve(root.brightnessData, root.yellow, false, false)
                        curve(root.movingData, root.green, false, false)
                        curve(root.stationaryData, root.blue, false, false)
                        curve([root.configLightLow, root.configLightLow],
                              root.red, true, true)

                        var times = root.timeLabels
                        ctx.fillStyle = root.textMuted
                        ctx.textAlign = "center"
                        ctx.textBaseline = "top"
                        var labelCount = Math.min(7, times.length)
                        var sampleCount = Math.max(1, root.brightnessData.length)
                        var sampleOffset = Math.max(0, 41 - sampleCount)
                        for (var t = 0; t < labelCount; ++t) {
                            var timeIndex = labelCount === 1 ? times.length - 1
                                : Math.round(t * (times.length - 1) /
                                             (labelCount - 1))
                            var sampleIndex = labelCount === 1 ? sampleCount - 1
                                : t * (sampleCount - 1) / (labelCount - 1)
                            ctx.fillText(times[timeIndex],
                                         left + (sampleOffset + sampleIndex) * pw / 40,
                                         top + ph + 7)
                        }
                    }
                }
            }

            Panel {
                Layout.fillHeight: true
                Layout.preferredWidth: 278
                Layout.minimumWidth: 278
                TitleText {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 14
                    text: "DỮ LIỆU MỚI NHẤT"
                }
                Column {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.topMargin: 36
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    spacing: 7
                    Repeater {
                        model: [
                            { icon: "◷", label: "Thời gian", value: root.latestTimeText, color: root.textMain },
                            { icon: "☀", label: "Độ sáng", value: Math.round(root.brightnessPct) + " %", color: root.green },
                            { icon: "♟", label: "Hiện diện", value: root.presenceDetected ? "Có người" : "Không có người", color: root.presenceDetected ? root.green : root.textMuted },
                            { icon: "⌁", label: "Năng lượng chuyển động", value: root.movingEnergy, color: root.green },
                            { icon: "♟", label: "Năng lượng đứng yên", value: root.stationaryEnergy, color: root.textMain },
                            { icon: "●", label: "Trạng thái đèn", value: root.lampOn ? "BẬT" : "TẮT", color: root.lampOn ? root.green : root.textMuted },
                            { icon: "⚙", label: "Chế độ", value: root.manualMode ? "THỦ CÔNG" : "TỰ ĐỘNG", color: root.manualMode ? root.yellow : root.green },
                            { icon: "⌁", label: "Kết nối", value: !root.mqttConnected ? "MẤT MQTT" : !root.deviceAvailable ? "ESP OFFLINE" : root.rssi + " dBm", color: root.mqttConnected && root.deviceAvailable ? root.green : root.red }
                        ]
                        RowLayout {
                            required property var modelData
                            width: parent.width
                            height: 17
                            Text {
                                text: parent.modelData.icon
                                color: parent.modelData.color
                                font.pixelSize: 11
                                Layout.preferredWidth: 17
                            }
                            Text {
                                text: parent.modelData.label
                                color: root.textMain
                                font.pixelSize: 8
                                Layout.fillWidth: true
                            }
                            Text {
                                text: parent.modelData.value
                                color: parent.modelData.color
                                font.pixelSize: 8
                                font.bold: true
                            }
                        }
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 178
            Layout.minimumHeight: 178
            Layout.maximumHeight: 178
            spacing: 8

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 375

                TitleText {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 14
                    text: "SO SÁNH VỚI DỮ LIỆU NỀN (KHÔNG CÓ NGƯỜI)"
                }
                Row {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.leftMargin: 14
                    anchors.topMargin: 37
                    spacing: 15
                    LegendItem {
                        label: "Dữ liệu hiện tại (Năng lượng đứng yên)"
                        lineColor: root.blue
                    }
                    LegendItem {
                        label: "Dữ liệu nền"
                        lineColor: "#94a3b8"
                        dashed: true
                    }
                }
                Canvas {
                    id: baselineChart
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 10
                    anchors.topMargin: 57
                    anchors.bottomMargin: 9
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()
                        var left = 25
                        var top = 4
                        var right = 5
                        var bottom = 19
                        var pw = width - left - right
                        var ph = height - top - bottom

                        ctx.strokeStyle = "#1e3444"
                        ctx.lineWidth = 1
                        ctx.font = "8px sans-serif"
                        ctx.fillStyle = root.textMuted
                        ctx.textAlign = "right"
                        ctx.textBaseline = "middle"
                        for (var row = 0; row <= 5; ++row) {
                            var gy = top + row * ph / 5
                            ctx.beginPath()
                            ctx.moveTo(left, gy)
                            ctx.lineTo(left + pw, gy)
                            ctx.stroke()
                            ctx.fillText(100 - row * 20, left - 5, gy)
                        }
                        for (var column = 0; column <= 6; ++column) {
                            var gx = left + column * pw / 6
                            ctx.beginPath()
                            ctx.moveTo(gx, top)
                            ctx.lineTo(gx, top + ph)
                            ctx.stroke()
                        }

                        function curve(values, curveColor, dashed) {
                            if (!values || values.length === 0)
                                return
                            ctx.strokeStyle = curveColor
                            ctx.lineWidth = dashed ? 1.2 : 1.8
                            ctx.setLineDash(dashed ? [4, 3] : [])
                            ctx.beginPath()
                            var offset = Math.max(0, 41 - values.length)
                            for (var i = 0; i < values.length; ++i) {
                                var x = left + (offset + i) * pw / 40
                                var safeValue = Math.max(0, Math.min(100, values[i]))
                                var y = top + ph - safeValue * ph / 100
                                if (i === 0) ctx.moveTo(x, y)
                                else ctx.lineTo(x, y)
                            }
                            ctx.stroke()
                            ctx.setLineDash([])
                        }

                        curve(root.currentRadarData, root.blue, false)
                        curve(root.baselineData, "#94a3b8", true)

                        var times = root.timeLabels
                        ctx.fillStyle = root.textMuted
                        ctx.textAlign = "center"
                        ctx.textBaseline = "top"
                        var labelCount = Math.min(7, times.length)
                        var sampleCount = Math.max(1, root.currentRadarData.length)
                        var sampleOffset = Math.max(0, 41 - sampleCount)
                        for (var t = 0; t < labelCount; ++t) {
                            var timeIndex = labelCount === 1 ? times.length - 1
                                : Math.round(t * (times.length - 1) /
                                             (labelCount - 1))
                            var sampleIndex = labelCount === 1 ? sampleCount - 1
                                : t * (sampleCount - 1) / (labelCount - 1)
                            ctx.fillText(times[timeIndex],
                                         left + (sampleOffset + sampleIndex) * pw / 40,
                                         top + ph + 5)
                        }
                    }
                }
            }

            Panel {
                Layout.fillHeight: true
                Layout.preferredWidth: 315
                Layout.minimumWidth: 315

                TitleText {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 14
                    text: "CẤU HÌNH"
                }
                Text {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.leftMargin: 14
                    anchors.rightMargin: 14
                    anchors.topMargin: 28
                    height: 9
                    text: root.baselineSecondsRemaining > 0
                          ? "Đang thu phòng trống: "
                            + root.baselineSecondsRemaining + " giây"
                          : root.actionMessage
                    color: root.baselineSecondsRemaining > 0 ? root.green : root.yellow
                    font.pixelSize: 6
                    font.bold: root.baselineSecondsRemaining > 0
                    elide: Text.ElideRight
                }
                Row {
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.margins: 7
                    spacing: 4
                    SmallButton {
                        text: "Lưu"
                        onClicked: {
                            lightLowField.commitNumericText()
                            lightHighField.commitNumericText()
                            radarThresholdField.commitNumericText()
                            delayField.commitNumericText()
                            root.saveSettingsRequested(
                                lightLowField.numberValue,
                                lightHighField.numberValue,
                                radarThresholdField.numberValue,
                                root.radarRangeIndex + 2,
                                root.ldrEnabled,
                                delayField.numberValue)
                        }
                    }
                    SmallButton {
                        text: root.baselineSecondsRemaining > 0
                              ? root.baselineSecondsRemaining + " giây"
                              : "Thu phòng trống"
                        buttonColor: "#3c4c5c"
                        enabled: !root.baselineCollecting
                                 && root.baselineSecondsRemaining <= 0
                        onClicked: {
                            baselineDurationField.commitNumericText()
                            root.baselineSecondsRemaining =
                                baselineDurationField.numberValue
                            baselineCountdown.restart()
                            root.baselineStartRequested(
                                baselineDurationField.numberValue)
                        }
                    }
                    SmallButton {
                        text: "Xóa nền"
                        buttonColor: "#7f1d1d"
                        onClicked: root.baselineClearRequested()
                    }
                }
                GridLayout {
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    anchors.topMargin: 39
                    anchors.bottomMargin: 7
                    columns: 2
                    columnSpacing: 5
                    rowSpacing: 4

                    ConfigItem {
                        id: lightLowField
                        label: "Ngưỡng bật sáng"
                        hint: "0 - 99 %"
                        numeric: true
                        numberValue: Math.round(root.configLightLow)
                        minimumValue: 0
                        maximumValue: 99
                    }
                    ConfigItem {
                        id: lightHighField
                        label: "Ngưỡng tắt sáng"
                        hint: "1 - 100 %"
                        numeric: true
                        numberValue: Math.round(root.configLightHigh)
                        minimumValue: 1
                        maximumValue: 100
                    }
                    ConfigItem {
                        id: radarThresholdField
                        label: "Ngưỡng radar"
                        hint: "1 - 100"
                        numeric: true
                        numberValue: root.configRadarThreshold
                        minimumValue: 1
                        maximumValue: 100
                    }
                    ConfigItem {
                        label: "Phạm vi radar"
                        hint: "Gate 2 - 8"
                        textValue: root.radarRanges[root.radarRangeIndex]
                        onActivated: root.radarRangeIndex =
                            (root.radarRangeIndex + 1) % root.radarRanges.length
                    }
                    ConfigItem {
                        id: delayField
                        label: "Cảm biến ánh sáng LDR"
                        hint: root.ldrEnabled
                              ? "Có dùng độ sáng"
                              : "Chỉ điều khiển radar"
                        textValue: root.ldrEnabled ? "BẬT" : "TẮT — radar"
                        valueColor: root.ldrEnabled ? root.green : root.yellow
                        onActivated: {
                            root.ldrEnabled = !root.ldrEnabled
                            root.actionMessage = root.ldrEnabled
                                ? "Đang bật cảm biến ánh sáng..."
                                : "Đang tắt cảm biến ánh sáng..."
                            root.ldrEnabledRequested(root.ldrEnabled)
                        }
                    }
                    ConfigItem {
                        label: "Trễ không người"
                        hint: "5 - 3600 giây"
                        numeric: true
                        numberValue: root.configDelaySeconds
                        minimumValue: 5
                        maximumValue: 3600
                        stepSize: 5
                    }
                    ConfigItem {
                        id: baselineDurationField
                        label: "Thời gian thu nền"
                        hint: "10 - 60 giây"
                        numeric: true
                        numberValue: 20
                        minimumValue: 10
                        maximumValue: 60
                        stepSize: 5
                    }
                    ConfigItem {
                        label: "Chế độ điều khiển"
                        hint: "Tự động / Thủ công"
                        textValue: root.manualMode ? "THỦ CÔNG" : "TỰ ĐỘNG"
                        valueColor: root.manualMode ? root.yellow : root.green
                        onActivated: {
                            root.manualMode = !root.manualMode
                            root.modeRequested(root.manualMode
                                               ? "manual" : "auto")
                        }
                    }
                }
            }
        }
    }
    }

    Item {
        id: historySurface
        width: 700
        height: 500
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 3
        scale: Math.min(root.width / 700, (root.height - 40) / 500)
        transformOrigin: Item.Top
        visible: root.authenticated && root.currentRole === "user"
                 && root.userPage === "history"

        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 18
            spacing: 9

            RowLayout {
                Layout.fillWidth: true
                Text {
                    Layout.fillWidth: true
                    text: "Lịch sử hoạt động"
                    color: root.textMain
                    font.pixelSize: 22
                    font.bold: true
                }
                SmallButton {
                    text: "Làm mới"
                    onClicked: root.refreshHistoryRequested(root.activeDeviceId)
                }
                SmallButton {
                    text: "Xuất CSV"
                    buttonColor: "#087f5b"
                    onClicked: {
                        var fileName = "lich-su-" + root.activeDeviceId
                                       + "-" + Date.now() + ".csv"
                        root.exportHistoryCsvRequested(root.activeDeviceId,
                                                       fileName)
                        root.historyMessage = "Đã xuất: " + fileName
                    }
                }
                SmallButton {
                    text: "Xóa lịch sử"
                    buttonColor: "#7f1d1d"
                    onClicked: confirmClear.open()
                }
                SmallButton {
                    text: "Thoát"
                    buttonColor: "#3c4c5c"
                    onClicked: root.userPage = root.activeDeviceId === ""
                                            ? "devices" : "dashboard"
                }
            }

            Text {
                Layout.fillWidth: true
                text: root.activeDeviceId === ""
                      ? "Hãy mở một thiết bị trước khi xem lịch sử."
                      : "Thiết bị: " + root.activeDeviceId
                        + "  •  " + root.historyData.length + " hoạt động"
                color: root.activeDeviceId === "" ? root.yellow : root.textMuted
                font.pixelSize: 9
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 31
                radius: 4
                color: root.panelAlt
                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 8
                    Text { Layout.preferredWidth: 125; text: "THỜI GIAN"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                    Text { Layout.preferredWidth: 75; text: "NGƯỜI DÙNG"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                    Text { Layout.preferredWidth: 78; text: "LOẠI"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                    Text { Layout.fillWidth: true; text: "NỘI DUNG"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                    Text { Layout.preferredWidth: 65; text: "CHẾ ĐỘ"; color: root.textMuted; font.pixelSize: 8; font.bold: true }
                }
            }

            Panel {
                Layout.fillWidth: true
                Layout.fillHeight: true
                ListView {
                    anchors.fill: parent
                    anchors.margins: 7
                    clip: true
                    spacing: 4
                    model: root.historyData
                    delegate: Rectangle {
                        required property int index
                        required property var modelData
                        width: ListView.view.width
                        height: 35
                        radius: 3
                        color: index % 2 === 0 ? "#0c1823" : "#10202d"
                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            spacing: 8
                            Text { Layout.preferredWidth: 125; text: modelData.timestamp; color: root.textMain; font.pixelSize: 8 }
                            Text { Layout.preferredWidth: 75; text: modelData.username; color: root.green; font.pixelSize: 8; elide: Text.ElideRight }
                            Text { Layout.preferredWidth: 78; text: modelData.eventType; color: root.yellow; font.pixelSize: 8; elide: Text.ElideRight }
                            Text { Layout.fillWidth: true; text: modelData.description; color: root.textMain; font.pixelSize: 8; elide: Text.ElideRight }
                            Text { Layout.preferredWidth: 65; text: modelData.mode === "manual" ? "Thủ công" : modelData.mode === "auto" ? "Tự động" : "—"; color: root.textMuted; font.pixelSize: 8 }
                        }
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: root.historyData.length === 0
                        text: "Chưa có hoạt động nào"
                        color: root.textMuted
                        font.pixelSize: 11
                    }
                }
            }
            Text { Layout.fillWidth: true; text: root.historyMessage; color: root.green; font.pixelSize: 8 }
        }
    }

    Dialog {
        id: confirmClear
        width: 390
        anchors.centerIn: parent
        modal: true
        title: "Xác nhận xóa"
        standardButtons: Dialog.Yes | Dialog.No
        onAccepted: {
            root.clearHistoryRequested(root.activeDeviceId)
            root.historyMessage = "Đã xóa lịch sử"
        }
        contentItem: Text {
            text: "Bạn có chắc muốn xóa toàn bộ lịch sử hoạt động?"
            color: root.textMain
            padding: 16
        }
    }

    Rectangle {
        id: userFooter
        visible: root.authenticated && root.currentRole === "user"
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 36
        z: 20
        color: "#0b1722"
        border.color: root.borderColor
        border.width: 1

        Row {
            anchors.centerIn: parent
            spacing: 6
            SmallButton { text: "Dashboard"; enabled: root.activeDeviceId !== ""; buttonColor: root.userPage === "dashboard" ? "#087f5b" : "#3c4c5c"; onClicked: root.userPage = "dashboard" }
            SmallButton { text: "Thiết bị"; buttonColor: root.userPage === "devices" ? "#087f5b" : "#3c4c5c"; onClicked: root.userPage = "devices" }
            SmallButton {
                text: "Lịch sử"
                enabled: root.activeDeviceId !== ""
                buttonColor: root.userPage === "history" ? "#087f5b" : "#3c4c5c"
                onClicked: {
                    root.historyMessage = ""
                    root.userPage = "history"
                    // Đợi QML dựng xong trang rồi mới đọc SQLite, tránh tái nhập
                    // layout/model ngay trong sự kiện nhấn nút trên Qt bản cũ.
                    Qt.callLater(function() {
                        if (root.userPage === "history")
                            root.refreshHistoryRequested(root.activeDeviceId)
                    })
                }
            }
            SmallButton { text: root.currentUsername + "  |  Đăng xuất"; buttonColor: "#7f1d1d"; onClicked: root.logoutRequested() }
        }
    }
}
