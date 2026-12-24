// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

Window {
    id: root
    required property var probe
    visible: true
    width: 402
    height: 874
    color: "#0c1920"
    title: "FreeKill · iOS Probe"
    readonly property bool passed: probe.luaOk && probe.state === 2
    readonly property color jade: "#82e1bd"
    readonly property color ink: "#f2f4ea"

    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.topMargin: root.SafeArea.margins.top
        anchors.bottomMargin: root.SafeArea.margins.bottom
        anchors.leftMargin: root.SafeArea.margins.left
        anchors.rightMargin: root.SafeArea.margins.right
        contentWidth: width
        contentHeight: page.height + 72
        clip: true
        Column {
            id: page
            x: (scroll.width - width) / 2
            y: Math.max(32, (scroll.height - height) / 2)
            width: Math.min(420, scroll.width - 48)
            spacing: 20
            Text {
                text: "FREEKILL    /    iOS     01"
                color: root.jade
                font.pixelSize: 13
                font.letterSpacing: 1.6
            }
            Text {
                text: "移植自检"
                color: root.ink
                font.pixelSize: 38
                font.bold: true
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: "仅在本机验证运行环境，无需游戏账号。"
                color: "#aec0c7"
                font.pixelSize: 15
            }
            Column {
                width: parent.width
                Repeater {
                    model: ["界面渲染", "Lua 脚本", "本机消息收发"]
                    delegate: Item {
                        required property int index
                        required property string modelData
                        width: page.width
                        height: 72
                        readonly property int result: index === 0 ? 2 :
                            index === 1 ? (root.probe.luaOk ? 2 : 3) : root.probe.state
                        Rectangle { width: parent.width; height: 1; color: "#294048" }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData
                            color: root.ink
                            font.pixelSize: 17
                        }
                        Text {
                            anchors.right: parent.right
                            anchors.verticalCenter: parent.verticalCenter
                            text: ["待测", "检测中", "通过", "失败"][parent.result]
                            color: parent.result === 3 ? "#ffae83" : root.jade
                            font.pixelSize: 16
                        }
                    }
                }
            }
            Rectangle {
                width: parent.width
                height: 56
                radius: 10
                color: tap.pressed ? "#59bd9a" : root.jade
                opacity: root.probe.state === 1 ? 0.55 : 1
                Accessible.role: Accessible.Button
                Accessible.name: "重新检测"
                Accessible.onPressAction: root.probe.run()
                Text {
                    anchors.centerIn: parent
                    text: "重新检测"
                    color: "#0c1920"
                    font.bold: true
                    font.pixelSize: 17
                }
                TapHandler { id: tap; onTapped: root.probe.run() }
            }
            Text {
                width: parent.width
                wrapMode: Text.Wrap
                text: root.passed ? "基础测试通过。尚未连接游戏服务器。" : "此测试版本不包含登录与对战。"
                color: "#aec0c7"
                font.pixelSize: 14
            }
        }
    }
}
