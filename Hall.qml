// SPDX-License-Identifier: GPL-3.0-or-later
// Layout adapted from FreeKill JoinServer, Lobby and RoomDelegate.
import QtQuick
import QtQuick.Window

Window {
    id: root
    required property var session
    readonly property var v: session.view
    readonly property bool online: v.online
    readonly property string savedName: v.savedName || ""
    readonly property bool savedAvailable: savedName.length>0 && account.input.text.trim()===savedName
    readonly property bool useSaved: savedAvailable && password.input.text.length===0
    Component.onCompleted: account.input.text=savedName
    readonly property bool typing: Qt.inputMethod.visible && !online
    property bool availableOnly: false
    readonly property var visibleRooms: availableOnly ? v.rooms.filter(r => !r.old && r.players < r.capacity) : v.rooms
    visible: true
    color: "#213647"
    width: 874; height: 402
    title: "FreeKill"
    onActiveChanged: if (!active) password.input.clear()
    onOnlineChanged: { availableOnly=false; if (online) Qt.inputMethod.hide() }

    component Label: Text {
        color: "#14202c"
        font.pixelSize: 16
        textFormat: Text.PlainText
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    component Btn: Rectangle {
        id: btn
        property string label
        signal tapped()
        width: Math.max(82, txt.implicitWidth+26); height: 50
        radius: height/2
        color: press.pressed ? "#acc7df" : "#e0e0e0"
        opacity: enabled ? 1 : 0.62
        border.width: 1; border.color: "#2809212f"
        Accessible.role: Accessible.Button
        Accessible.name: label
        Accessible.onPressAction: if(enabled) tapped()
        Label {
            id: txt
            anchors.centerIn: parent
            text: btn.label
            font.pixelSize: 17
            color: btn.enabled ? "#212121" : "#727272"
        }
        TapHandler {id: press; onTapped: btn.tapped()}
    }
    component Field: Rectangle {
        id: box
        property alias input: edit
        property string label
        property bool fixed: false
        property bool secure: false
        height: 59; radius: 5
        color: "#40ffffff"
        border.width: edit.activeFocus ? 2 : 1
        border.color: edit.activeFocus ? "#266296" : "#737d85"
        Label {
            x: 10; y: 1; height: 19; width: parent.width-16
            font.pixelSize: 14; color: "#526575"; text: box.label
        }
        TextInput {
            id: edit
            anchors.fill: parent
            topPadding: 15; leftPadding: 10; rightPadding: 7
            verticalAlignment: TextInput.AlignVCenter
            color: "#172431"; clip: true; font.pixelSize: 19
            readOnly: box.fixed; enabled: !box.fixed && !root.v.busy
            echoMode: box.secure ? TextInput.Password : TextInput.Normal
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase |
                (box.secure ? (Qt.ImhHiddenText | Qt.ImhSensitiveData) : 0)
            maximumLength: box.secure ? 128 : 64
            Accessible.name: box.label
        }
    }
    component Paragraph: Flickable {
        id: para
        property alias content: lines.text
        contentWidth: width; contentHeight: lines.implicitHeight + 10
        clip: true; boundsBehavior: Flickable.StopAtBounds
        onContentChanged: contentY=0
        Label {
            id: lines
            width: para.width-8; x: 4; y: 3
            wrapMode: Text.Wrap
            font.pixelSize: 17
            elide: Text.ElideNone
            lineHeight: 1.23
        }
    }

    // Decorative landscape has no external files or network requests.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop {position: 0; color:"#45bcf1"}
            GradientStop {position: 0.38; color:"#98dcf3"}
            GradientStop {position: 0.63; color:"#f0cbe8"}
            GradientStop {position: 1; color:"#233a4b"}
        }
        Canvas {
            anchors.fill: parent
            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
            onPaint: {
                const c=getContext("2d")
                c.reset()
                c.scale(width/1200,height/540)
                c.fillStyle="#ffffdd"
                c.beginPath(); c.arc(905,142,54,0,Math.PI*2);c.fill()
                function hills(col,base,amp,seed) {
                    c.beginPath(); c.moveTo(0,540)
                    for(let x=0;x<=1200;x+=3) {
                        const d=x+seed
                        const wave=Math.sin(d/78)*0.43+Math.cos(d/31)*0.17+Math.sin(d/11)*0.04+Math.cos(d/188)*0.44
                        c.lineTo(x,base+amp*wave)
                    }
                    c.lineTo(1200,540);c.closePath();c.fillStyle=col;c.fill()
                }
                hills("#8399bc",249,92,125)
                hills("#587999",307,74,930)
                hills("#365773",382,100,396)
                hills("#213b50",451,80,180)
                hills("#152e41",527,74,945)
            }
        }
        TapHandler {onTapped:{safe.forceActiveFocus();Qt.inputMethod.hide()}}
    }

    Item {
        id: safe
        anchors.fill: parent
        anchors.topMargin: root.SafeArea.margins.top
        anchors.bottomMargin: root.SafeArea.margins.bottom
        anchors.leftMargin: root.SafeArea.margins.left
        anchors.rightMargin: root.SafeArea.margins.right
        readonly property real unit: Math.max(0.38,Math.min(width/1080,height/478,1.42))
        Item {
            id: scene
            anchors.centerIn: parent
            width: safe.width/safe.unit; height: safe.height/safe.unit
            scale: safe.unit
            Rectangle {
                id: panel
                visible: !root.online
                anchors.centerIn: parent
                width: Math.min(parent.width-32,1330)
                height: Math.min(parent.height-32,620)
                radius: 12
                color: "#ebfafafa"
                border.width: 2; border.color: "#192531"

                Item {
                    id: servers
                    anchors { top: parent.top; left: parent.left; right: form.left; bottom: parent.bottom; margins: 15 }
                    Label {
                        height: 51; width: parent.width-update.width-8
                        text: "已收藏服务器"; font.pixelSize: 20
                    }
                    Btn {
                        id: update; anchors.right: parent.right
                        label: "刷新列表"; enabled: !root.v.busy && root.v.ready
                        onTapped: root.session.query()
                    }
                    Rectangle {
                        id: favorite
                        y: 67; width: Math.min(parent.width,Math.max(358,parent.width*0.54)); height: 84
                        color: "#b5d1f1"; radius: 6
                        Image {
                            id: icon
                            x: 15; y: 10; width: 64; height: 64
                            source: root.v.icon || ""
                            fillMode: Image.PreserveAspectFit; smooth: true
                        }
                        Label {
                            anchors.centerIn: icon; visible: icon.status!==Image.Ready
                            text: "弈"; font.bold: true; font.pixelSize: 38; color: "#204c57"
                        }
                        Label { x: 7; y: 48; text: "★"; color: "#ffcf35"; style: Text.Outline; styleColor:"#996011"; font.pixelSize: 30 }
                        Label {
                            x: 93; y: 12; height: 28; width: occupancy.x-x-6
                            text: root.v.host || ""; font.pixelSize: 18; font.bold: true
                        }
                        Label {
                            x: 93; y: 45; height: 25; width: occupancy.x-x-3
                            text: root.v.version ? (root.v.latency+"   v"+root.v.version) : root.v.status
                            color: root.v.version ? "#08621d" : "#47535f"; font.pixelSize: 15
                        }
                        Label {
                            id: occupancy; anchors.right: parent.right; anchors.rightMargin: 15
                            anchors.verticalCenter: parent.verticalCenter
                            text: root.v.occupancy || "?/??"; font.pixelSize: 24
                        }
                        TapHandler {onTapped: root.session.query()}
                    }
                    Column {
                        anchors.bottom: parent.bottom; width: parent.width; spacing: 9
                        Btn {
                            label: "清除已存账号和密码"
                            visible: root.savedName.length>0 || !!root.v.storeWarning
                            enabled: !root.v.busy
                            onTapped: {
                                root.session.forgetLogin()
                                if (!root.savedName && !root.v.storeWarning) {
                                    account.input.clear()
                                    password.input.clear()
                                }
                            }
                        }
                        Label {
                            text: root.v.storeWarning || (root.savedName.length ?
                                "已保存 " + root.savedName + " 的登录信息，输入新密码可更新。" :
                                "成功进入大厅后，账号和密码会保存在本机钥匙串。")
                            color: root.v.storeWarning ? "#973726" : "#20537b"
                            width: parent.width; wrapMode: Text.Wrap; font.pixelSize: 15
                        }
                        Label {
                            width: parent.width; wrapMode: Text.Wrap
                            text: root.v.message; visible: text.length>0
                            font.bold: true; color: root.v.busy ? "#264f7c" : "#973726"
                        }
                        Label {
                            text: "请使用游戏账号。新用户名可能自动注册，同账号登录会断开其他设备。"
                            width: parent.width; color: "#4a5661"; wrapMode: Text.Wrap; font.pixelSize: 15
                        }
                        Label {text: "FreeKill  0.5.27    ·    已校验 "+root.v.packages+" 个扩展包"; color: "#4a5661";font.pixelSize: 14}
                    }
                }
                Item {
                    id: form
                    anchors { top: parent.top; right: parent.right; bottom: parent.bottom; margins: 15 }
                    width: Math.max(329,panel.width*0.31)
                    Field {id: addr; width: parent.width; label:"服务器地址"; fixed:true; input.text:root.v.host || ""}
                    Field {id: port; width: parent.width; y: 68; label:"端口"; fixed:true; input.text:root.v.port || ""}
                    Paragraph {
                        anchors {top:port.bottom;topMargin:10;bottom:parent.bottom;bottomMargin:133}
                        width: parent.width; content: root.v.description || "等待服务器简介…"
                        visible: !root.typing
                    }
                }
            }
            Rectangle {
                anchors.fill: parent; visible: root.typing
                color: "#b51b2f3c"
                TapHandler {onTapped:{safe.forceActiveFocus();Qt.inputMethod.hide()}}
            }
            // Keep both sign-in fields above the software keyboard in landscape.
            Rectangle {
                id: credentials
                visible: !root.online
                parent: scene
                width: root.typing ? Math.min(scene.width-32,760) : form.width
                height: root.typing ? 88 : 124
                x: root.typing ? (scene.width-width)/2 : panel.x+form.x
                y: root.typing ? 8 : panel.y+form.y+form.height-height
                color: root.typing ? "#f7f8fa" : "transparent"
                radius: 8
                Row {
                    x: root.typing ? 10 : 0; y: root.typing ? 12 : 0
                    width: parent.width-x*2; spacing: 9
                    Field {
                        id: account; width: (parent.width-9-(root.typing?105:0))/2
                        label: "用户名"; input.onAccepted: password.input.forceActiveFocus()
                    }
                    Field {
                        id: password; width: account.width
                        label: "密码"; secure: true
                        Label {
                            x: 10; y: 15; width: parent.width-17; height: parent.height-15
                            visible: root.useSaved && !password.input.activeFocus
                            text: "已保存"; font.pixelSize: 17; color: "#285b78"
                        }
                        input.onAccepted: {safe.forceActiveFocus();Qt.inputMethod.hide()}
                    }
                    Btn {
                        visible: root.typing; label: "完成"; width: 96; y: 4
                        onTapped: {safe.forceActiveFocus();Qt.inputMethod.hide()}
                    }
                }
                Btn {
                    width: parent.width; height: 54; anchors.bottom: parent.bottom
                    visible: !root.typing
                    label: root.v.busy ? "取消连接" : root.useSaved ? "登录" : "登录（首次登录自动注册）"
                    enabled: root.v.busy || (root.v.ready && account.input.text.trim().length>0 && (root.useSaved || password.input.text.length>0))
                    onTapped: {
                        if (root.v.busy) { root.session.logout(); return }
                        const stored=root.useSaved
                        const pw=password.input.text
                        password.input.clear()
                        safe.forceActiveFocus()
                        Qt.inputMethod.hide()
                        if (stored) root.session.loginSaved(account.input.text.trim())
                        else root.session.login(account.input.text,pw)
                    }
                }
            }
            Item {
                visible: root.online
                anchors.fill: parent
                Item {
                    id: bar
                    x: 22; y: 12; height: 50; width: parent.width-44
                    Label {
                        text: root.v.name
                        color: "#0b2537"; font.pixelSize: 20; font.bold:true
                        height: parent.height; width: actions.x-8
                    }
                    Row {
                        id: actions; anchors.right: parent.right; spacing: 12
                        Btn {
                            label: root.v.loading ? "刷新中…" : "刷新房间（"+root.v.rooms.length+"）"
                            onTapped: root.session.refresh(); enabled: !root.v.loading
                        }
                        Btn {
                            label: root.availableOnly ? "显示全部" : "仅看未满"
                            onTapped: root.availableOnly=!root.availableOnly
                        }
                    }
                }
                Rectangle {
                    id: board
                    anchors {top:bar.bottom;right:parent.right;bottom:footer.top;margins:14;rightMargin:22}
                    width: parent.width*0.22
                    color: "#d8f5f8fa"; radius: 5
                    Label { x: 12; y: 14; text:"服务器公告"; font.bold:true; font.pixelSize:18 }
                    Paragraph {
                        anchors {fill:parent;margins:8;topMargin:47}
                        content: root.v.notice || root.v.description || "暂无公告"
                    }
                }
                GridView {
                    id: grid
                    anchors {left:parent.left;leftMargin:22;right:board.left;rightMargin:4;top:board.top;bottom:board.bottom}
                    clip: true
                    model: root.visibleRooms
                    cellWidth: width / Math.max(1,Math.floor(width/256))
                    cellHeight: 111
                    delegate: Item {
                        required property var modelData
                        width: grid.cellWidth-10; height: 100
                        readonly property color tint: modelData.old ? "#ced3d5" : "#e3effb"
                        Rectangle {
                            color: parent.tint;radius:6;height:32;width:Math.min(parent.width,tag.implicitWidth+20)
                            Label {
                                id: tag; x:9; y:3; width:parent.width-18
                                text: modelData.mode + "  #" + modelData.number; color:"#305678";font.pixelSize:15
                            }
                        }
                        Rectangle {
                            color: parent.tint;radius:6;y:25;height:75;width:parent.width
                            Label {
                                x:10; y:8; width:parent.width-20; font.pixelSize:18; font.bold:true
                                text:modelData.title; font.strikeout:modelData.old
                            }
                            Label {
                                x:10; y:41; font.bold:true; font.pixelSize:18
                                color:modelData.players>=modelData.capacity ? "#a52534" : "#1e4268"
                                text:modelData.players+"/"+modelData.capacity
                            }
                            Label {
                                anchors.right:parent.right;anchors.rightMargin:11;y:43
                                text:modelData.old ? "旧版本" : modelData.locked ? "需密码" : "公开"
                                color:"#385267"
                            }
                        }
                    }
                }
                Rectangle {
                    anchors.centerIn: grid
                    width: Math.min(grid.width-30,400);height: 80
                    color: "#e5f8fafa"; radius: 7
                    visible: !grid.count || root.v.message.length>0
                    Label {
                        anchors.centerIn: parent; width:parent.width-24;horizontalAlignment: Text.AlignHCenter
                        wrapMode:Text.Wrap
                        text: root.v.message || (root.v.loading ? "正在获取房间…" :
                            root.availableOnly && root.v.rooms.length ? "没有符合条件的房间" : "暂时没有房间")
                        font.pixelSize:19
                    }
                }
                Rectangle {
                    id: footer
                    width:parent.width; height:66; anchors.bottom:parent.bottom
                    color:"#eaf8fafc"
                    Label {
                        x:22;anchors.verticalCenter:parent.verticalCenter
                        text:(root.v.counts || "正在同步人数") + "\nPowered by FreeKill 0.5.27"
                        font.pixelSize:16
                    }
                    Label {
                        anchors.centerIn: parent; color:"#465864"
                        width:parent.width-482;horizontalAlignment: Text.AlignHCenter
                        text:root.v.storeWarning || ("大厅预览  ·  仅浏览房间" + (root.v.updated ? "   "+root.v.updated : ""))
                    }
                    Btn {
                        anchors.right:parent.right;anchors.verticalCenter:parent.verticalCenter;anchors.rightMargin:22
                        label:"退出登录"
                        onTapped:root.session.logout()
                    }
                }
            }
        }
    }
}
