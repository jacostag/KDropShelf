import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
  id: root
  required property var host
  required property var kdeConnectMenu
  required property var moreToolsMenu
  readonly property alias moreToolsAnchor: moreToolsBtn

  radius: 9
  color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.06)
  border.width: 1
  border.color: root.host.borderColor

  RowLayout {
    anchors.fill: parent
    anchors.leftMargin: 6
    anchors.rightMargin: 6
    spacing: 4

    QQC2.ToolButton {
      icon.name: "archive-insert"
      display: QQC2.AbstractButton.IconOnly
      enabled: root.host.model.count > 0 && !root.host.actions.busy
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Compress as %1").arg(appSettings.defaultArchiveFormat)
      onClicked: root.host.actions.createArchive()
    }

    QQC2.BusyIndicator {
      visible: root.host.actions.busy
      running: root.host.actions.busy
      Layout.preferredWidth: 18
      Layout.preferredHeight: 18
    }

    QQC2.ToolButton {
      icon.name: "edit-copy"
      display: QQC2.AbstractButton.IconOnly
      enabled: root.host.model.count > 0
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Copy paths (%1)").arg(appSettings.pathCopyFormat)
      onClicked: root.host.actions.copyPaths()
    }

    QQC2.ToolButton {
      icon.name: "edit-paste"
      display: QQC2.AbstractButton.IconOnly
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Paste from clipboard")
      onClicked: root.host.actions.pasteClipboard()
    }

    QQC2.ToolButton {
      id: kdeConnectBtn
      icon.name: "document-share"
      display: QQC2.AbstractButton.IconOnly
      enabled: root.host.model.count > 0
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: appSettings.kdeConnectMode === "auto-first"
        ? qsTr("Send to first KDE Connect device (Right-click for menu & LAN QR)")
        : qsTr("Share (KDE Connect, LAN QR)")
      onClicked: {
        if (appSettings.kdeConnectMode === "auto-first" && !root.host.actions.lanShareActive) {
          root.host.actions.shareViaKdeConnect()
        } else {
          root.host.actions.refreshKdeConnectDevices()
          root.kdeConnectMenu.popup(kdeConnectBtn, 0, -root.kdeConnectMenu.implicitHeight)
        }
      }

      MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: {
          root.host.actions.refreshKdeConnectDevices()
          root.kdeConnectMenu.popup(kdeConnectBtn, 0, -root.kdeConnectMenu.implicitHeight)
        }
      }
    }

    QQC2.ToolButton {
      id: moreToolsBtn
      icon.name: "overflow-menu"
      display: QQC2.AbstractButton.IconOnly
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("More tools (Image Tools, Batch Rename, New Note, Custom Actions)")
      onClicked: root.moreToolsMenu.popup(moreToolsBtn, 0, -root.moreToolsMenu.implicitHeight)
    }

    Item { Layout.fillWidth: true }

    Rectangle {
      radius: 6
      implicitHeight: 24
      implicitWidth: modePillLabel.implicitWidth + 16
      color: root.host.moveMode
        ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.22)
        : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.08)
      border.width: 1
      border.color: root.host.moveMode ? Kirigami.Theme.highlightColor : root.host.borderColor

      QQC2.Label {
        id: modePillLabel
        anchors.centerIn: parent
        text: root.host.moveMode ? qsTr("Move") : qsTr("Copy")
        font.pixelSize: 10
        font.weight: Font.DemiBold
        color: root.host.moveMode ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
      }

      MouseArea {
        id: modePillMouse
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: appSettings.defaultDragAction = root.host.moveMode ? "copy" : "move"
        QQC2.ToolTip.visible: containsMouse
        QQC2.ToolTip.text: root.host.moveMode
          ? qsTr("Drag-out mode: Move (hold Shift to Copy)")
          : qsTr("Drag-out mode: Copy (hold Shift to Move)")
      }
    }

    QQC2.ToolButton {
      icon.name: "edit-clear-all"
      display: QQC2.AbstractButton.IconOnly
      enabled: root.host.model.count > 0
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Clear shelf")
      onClicked: root.host.model.clear()
    }
  }
}
