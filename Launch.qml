import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    visible: true
    visibility: Window.FullScreen
    width: 874; height: 402
    color: "#162936"
    property bool ready: false
    property bool stored: false
    Connections {
        target: DeviceStartup
        function onStatus(text, percent, done, hasLogin) {
            note.text=text
            bar.value=percent
            root.ready=done
            root.stored=hasLogin
        }
    }
    ColumnLayout {
        anchors.centerIn: parent
        width: Math.min(parent.width * 0.74, 480)
        spacing: 10
        Label { text:"FreeKill"; font.pixelSize:36; color:"#edfbf6"; font.bold:true }
        Flickable {
            Layout.fillWidth:true
            Layout.preferredHeight: Math.min(note.implicitHeight, root.height * 0.5)
            contentWidth: width
            contentHeight: note.implicitHeight
            clip: true
            flickableDirection: Flickable.VerticalFlick
            ScrollBar.vertical: ScrollBar {}
            Label {
                id: note
                width: parent.width - 12
                text:"正在检查资源"
                textFormat:Text.PlainText
                wrapMode: Text.WrapAnywhere
                font.pixelSize:16; color:"#ccdfeb"
            }
        }
        ProgressBar { id:bar; from:0; to:100; Layout.fillWidth:true; visible:!root.ready }
        RowLayout {
            visible:root.ready
            Button {
                text:"进入游戏"; highlighted:true
                Layout.minimumWidth:152; Layout.preferredHeight:56
                onClicked:DeviceStartup.begin()
            }
            Item {Layout.fillWidth:true}
            Button {
                flat:true; visible:root.stored
                contentItem:Label { text:"清除已存账号和密码"; color:"#b3cdda"; verticalAlignment:Text.AlignVCenter }
                onClicked:confirm.open()
            }
        }
        Label {text:"iOS   /   0.3.2";color:"#8cabbc";font.pixelSize:13}
    }
    Dialog {
        id:confirm
        anchors.centerIn:parent
        modal:true
        title:"清除本机保存的游戏登录信息？"
        standardButtons:Dialog.Ok | Dialog.Cancel
        onAccepted:DeviceStartup.forget()
    }
}
