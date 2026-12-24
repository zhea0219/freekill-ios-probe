// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window

Window {
    id: root
    required property var session
    readonly property var v: session.view
    readonly property color paper: "#f4f1e6"
    readonly property color jade: "#85e1be"
    readonly property color muted: "#a4bebe"
    color: "#0c1920"
    width: 402
    height: 874
    visible: true
    title: "FreeKill · 大厅"
    component Copy: Text {
        color: root.paper
        font.pixelSize: 16
        textFormat: Text.PlainText
        wrapMode: Text.Wrap
    }
    component Action: Rectangle {
        id: button
        property string label
        property bool solid: false
        signal tapped()
        height: solid ? 54 : 44
        radius: 9
        color: solid ? root.jade : "#162e35"
        opacity: !enabled ? 0.48 : touch.pressed ? 0.73 : 1
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: if (enabled) tapped()
        Copy {
            anchors.centerIn: parent
            text: button.label
            color: button.solid ? "#092220" : root.jade
            font.bold: true
            font.pixelSize: button.solid ? 17 : 15
        }
        TapHandler { id: touch; onTapped: button.tapped() }
    }
    component Entry: Rectangle {
        id: box
        property alias input: editor
        property string hint
        property bool secure: false
        width: parent.width
        height: 56
        color: "#12252d"
        border.color: editor.activeFocus ? root.jade : "#2b4148"
        radius: 8
        Copy {
            visible: !editor.text.length
            anchors.verticalCenter: parent.verticalCenter
            x: 16
            text: box.hint
            color: root.muted
        }
        TextInput {
            id: editor
            anchors.fill: parent
            anchors.margins: 12
            leftPadding: 4
            clip: true
            verticalAlignment: TextInput.AlignVCenter
            color: root.paper
            font.pixelSize: 17
            maximumLength: box.secure ? 128 : 64
            echoMode: box.secure ? TextInput.Password : TextInput.Normal
            inputMethodHints: Qt.ImhNoAutoUppercase | Qt.ImhNoPredictiveText |
                (box.secure ? Qt.ImhHiddenText | Qt.ImhSensitiveData : 0)
            Accessible.name: box.hint
            onActiveFocusChanged: if (activeFocus) Qt.callLater(scroll.expose)
        }
    }
    onActiveChanged: if (!active) secret.input.clear()
    Flickable {
        id: scroll
        anchors.fill: parent
        anchors.topMargin: root.SafeArea.margins.top
        anchors.leftMargin: root.SafeArea.margins.left
        anchors.rightMargin: root.SafeArea.margins.right
        anchors.bottomMargin: Math.max(root.SafeArea.margins.bottom,
            Qt.inputMethod.visible ? Math.min(root.height * 0.65, Qt.inputMethod.keyboardRectangle.height) : 0)
        contentWidth: width
        contentHeight: page.height + 64
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        function expose() {
            const field = secret.input.activeFocus ? secret : account.input.activeFocus ? account : null
            if (!field) return
            const y = field.mapToItem(contentItem,0,0).y
            contentY = Math.max(0, Math.min(y - 14,Math.max(contentY,y + 80 - height)))
        }
        onHeightChanged: Qt.callLater(expose)
        Column {
            id: page
            x: (scroll.width-width)/2
            y: 26
            width: Math.min(scroll.width - 44, 520)
            spacing: 19
            Item {
                width: parent.width
                height: 43
                Copy {
                    text: "FREEKILL    /    02"
                    color: root.jade
                    font.letterSpacing: 2
                    font.bold: true
                    font.pixelSize: 13
                    anchors.verticalCenter: parent.verticalCenter
                }
                Action {
                    width: 84
                    anchors.right: parent.right
                    label: root.v.online ? "退出" : "刷新"
                    enabled: root.v.ready && !root.v.busy
                    onTapped: root.v.online ? root.session.logout() : root.session.query()
                }
            }
            Item {
                height: 96
                width: parent.width
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    width: parent.width - 86
                    spacing: 9
                    Copy {
                        text: root.v.online ? "游戏大厅" : "连接牌局"
                        font.bold: true
                        font.pixelSize: Math.min(36, parent.width/4.2)
                    }
                    Copy {
                        width: parent.width
                        text: root.v.online ? root.v.name : root.v.address
                        color: root.muted
                        font.pixelSize: 15
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                }
                Repeater {
                    model: 3
                    delegate: Rectangle {
                        required property int index
                        width: 42; height: 61; radius: 5
                        x: parent.width-73+index*12; y: 16+Math.abs(index-1)*4
                        rotation: (index-1)*18
                        border.color: index===2 ? root.jade : "#629f96"
                        color: index===2 ? "#22534e" : "#102a31"
                        Rectangle {
                            width: 14; height: 14
                            anchors.centerIn: parent
                            rotation: 45
                            color: root.jade
                        }
                    }
                }
            }
            Rectangle { width: parent.width; height: 1; color: "#31464b" }
            Copy {
                width: parent.width
                color: root.jade
                text: root.v.online ? root.v.counts :
                    root.v.status + (root.v.version ? "   ·   v" + root.v.version : "")
            }
            Copy {
                visible: root.v.message.length > 0
                width: parent.width
                text: root.v.message
                color: root.v.busy ? root.muted : "#ffca99"
                font.pixelSize: 15
            }
            Column {
                width: parent.width
                visible: !root.v.online
                spacing: 14
                Entry {
                    id: account
                    hint: "游戏账号"
                    enabled: root.v.ready && !root.v.busy
                    input.onAccepted: secret.input.forceActiveFocus()
                }
                Entry {
                    id: secret
                    hint: "游戏密码"
                    secure: true
                    enabled: account.enabled
                    input.onAccepted: Qt.inputMethod.hide()
                }
                Copy {
                    text: "请核对账号。新用户名可能自动注册，同账号登录会断开其他设备。"
                    color: root.muted
                    width: parent.width
                    font.pixelSize: 14
                    lineHeight: 1.35
                }
                Action {
                    label: root.v.busy ? "取消连接" : "登录大厅"
                    width: parent.width
                    solid: true
                    enabled: root.v.busy || (root.v.ready && account.input.text.trim().length>0 && secret.input.text.length>0)
                    onTapped: {
                        if (root.v.busy) { root.session.logout(); return }
                        const pw = secret.input.text
                        secret.input.clear()
                        page.forceActiveFocus()
                        Qt.inputMethod.hide()
                        root.session.login(account.input.text,pw)
                    }
                }
            }
            Column {
                width: parent.width
                visible: root.v.online
                spacing: 12
                Item {
                    width: parent.width
                    height: 46
                    Copy {
                        anchors.verticalCenter: parent.verticalCenter
                        text: "房间  /  " + root.v.rooms.length
                        font.bold: true
                        font.pixelSize: 21
                    }
                    Action {
                        anchors.right: parent.right
                        width: 98
                        label: root.v.loading ? "刷新中…" : "刷新房间"
                        enabled: !root.v.loading
                        onTapped: root.session.refresh()
                    }
                }
                Copy {
                    visible: !root.v.loading && !root.v.rooms.length && root.v.updated.length>0
                    text: "暂时没有房间"
                    color: root.muted
                    topPadding: 26
                    bottomPadding: 26
                }
                Repeater {
                    model: root.v.rooms
                    delegate: Column {
                        required property var modelData
                        width: parent.width
                        spacing: 6
                        Rectangle { width: parent.width; height: 1; color: "#31464b" }
                        Copy {
                            topPadding: 8
                            width: parent.width
                            font.bold: true
                            text: modelData.title + (modelData.locked ? "  ·  需密码" : "")
                        }
                        Copy {
                            text: "#" + modelData.number + "    " + modelData.mode + "    " +
                                modelData.players + " / " + modelData.capacity + (modelData.old ? "   旧版本" : "")
                            color: root.muted
                            width: parent.width
                            font.pixelSize: 14
                        }
                    }
                }
                Copy {
                    text: root.v.updated ? "上次刷新  " + root.v.updated : ""
                    color: root.muted
                    font.pixelSize: 13
                }
            }
            Rectangle { width: parent.width; height: 1; color: "#31464b" }
            Copy {
                width: parent.width
                text: "本地扩展  " + root.v.packages + "   /   大厅测试版，仅浏览房间"
                color: root.muted
                font.pixelSize: 13
            }
        }
    }
}
