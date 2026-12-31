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
    anchors.margins: 8
    spacing: 6

    RowLayout {
      Layout.fillWidth: true
      spacing: 4

      QQC2.Label {
        Layout.fillWidth: true
        text: root.host.previewData.title || ""
        font.weight: Font.DemiBold
        font.pixelSize: 12
        elide: Text.ElideMiddle
        color: Kirigami.Theme.textColor
      }

      QQC2.Label {
        visible: root.host.model.count > 1
        text: qsTr("%1/%2").arg(root.host.previewIndex + 1).arg(root.host.model.count)
        font.pixelSize: 10
        color: Kirigami.Theme.disabledTextColor
      }

      QQC2.ToolButton {
        visible: root.host.model.count > 1
        enabled: root.host.previewIndex > 0
        icon.name: "go-previous"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 24
        implicitHeight: 24
        onClicked: root.host.openPreview(root.host.previewIndex - 1)
      }

      QQC2.ToolButton {
        visible: root.host.model.count > 1
        enabled: root.host.previewIndex < root.host.model.count - 1
        icon.name: "go-next"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 24
        implicitHeight: 24
        onClicked: root.host.openPreview(root.host.previewIndex + 1)
      }

      QQC2.ToolButton {
        icon.name: "document-open"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 24
        implicitHeight: 24
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Open / Copy")
        onClicked: root.host.actions.openItem(root.host.previewIndex)
      }

      QQC2.ToolButton {
        icon.name: "window-close"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 24
        implicitHeight: 24
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Close preview (Space / Esc)")
        onClicked: {
          root.host.previewIndex = -1
          root.host.previewData = ({})
        }
      }
    }

    // Image or PDF Page 1 preview
    Rectangle {
      Layout.fillWidth: true
      Layout.fillHeight: true
      visible: root.host.previewData.mode === "image"
      radius: 8
      clip: true
      color: Qt.rgba(0, 0, 0, 0.25)

      Image {
        anchors.fill: parent
        anchors.margins: 4
        source: root.host.previewData.imageSource || ""
        sourceSize.width: 640
        sourceSize.height: 640
        fillMode: Image.PreserveAspectFit
        asynchronous: true
        cache: false
      }
    }

    // Text / Code snippet preview
    QQC2.ScrollView {
      Layout.fillWidth: true
      Layout.fillHeight: true
      visible: root.host.previewData.mode === "text"
      clip: true

      QQC2.TextArea {
        readOnly: true
        selectByMouse: true
        wrapMode: TextEdit.Wrap
        font.pixelSize: 11
        text: root.host.previewData.textContent || ""
      }
    }

    // Generic file / folder / URL metadata card
    ColumnLayout {
      Layout.fillWidth: true
      Layout.fillHeight: true
      visible: root.host.previewData.mode === "meta"
      spacing: 8

      Item { Layout.fillHeight: true }

      Kirigami.Icon {
        Layout.alignment: Qt.AlignHCenter
        source: root.host.previewData.iconName || "application-octet-stream"
        width: 48
        height: 48
      }

      QQC2.Label {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        text: root.host.previewData.detail || ""
        font.pixelSize: 10
        wrapMode: Text.WrapAnywhere
        maximumLineCount: 3
        elide: Text.ElideMiddle
        color: Kirigami.Theme.disabledTextColor
      }

      Item { Layout.fillHeight: true }
    }

    QQC2.Label {
      Layout.fillWidth: true
      text: root.host.previewData.subtitle || ""
      font.pixelSize: 10
      elide: Text.ElideRight
      color: Kirigami.Theme.disabledTextColor
    }
  }
}
