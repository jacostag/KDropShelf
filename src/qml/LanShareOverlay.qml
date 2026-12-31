import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
  id: root
  required property var host

  radius: 10
  color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
  border.width: 1
  border.color: Kirigami.Theme.highlightColor

  ColumnLayout {
    anchors.fill: parent
    anchors.margins: 10
    spacing: 6

    QQC2.Label {
      Layout.alignment: Qt.AlignHCenter
      text: qsTr("Scan QR on Wi-Fi to Download")
      font.weight: Font.DemiBold
      font.pixelSize: 12
      color: Kirigami.Theme.textColor
    }

    Image {
      Layout.alignment: Qt.AlignHCenter
      Layout.preferredWidth: 146
      Layout.preferredHeight: 146
      source: root.host.actions.lanShareQrDataUrl
      fillMode: Image.PreserveAspectFit
      smooth: false
      cache: false
    }

    QQC2.Label {
      Layout.fillWidth: true
      horizontalAlignment: Text.AlignHCenter
      text: root.host.actions.lanShareUrl
      font.pixelSize: 10
      elide: Text.ElideMiddle
      color: Kirigami.Theme.disabledTextColor
    }

    RowLayout {
      Layout.fillWidth: true
      spacing: 6

      QQC2.Button {
        Layout.fillWidth: true
        text: qsTr("Copy URL")
        icon.name: "edit-copy"
        onClicked: root.host.actions.copyLanShareUrl()
      }

      QQC2.Button {
        Layout.fillWidth: true
        text: qsTr("Stop Share")
        icon.name: "media-playback-stop"
        onClicked: root.host.actions.stopLanShare()
      }
    }
  }
}
