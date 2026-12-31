import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Item {
  id: root
  required property var host
  required property Item focusTarget

  MouseArea {
    id: dragHeaderArea
    anchors.fill: parent
    cursorShape: Qt.SizeAllCursor
    preventStealing: true
    property point lastPos: Qt.point(0, 0)

    onPressed: function(mouse) {
      lastPos = Qt.point(mouse.x, mouse.y)
      shelfController.beginWindowDragFor(root.host.shelfId)
    }
    onPositionChanged: function(mouse) {
      if (pressed) {
        const dx = Math.round(mouse.x - lastPos.x)
        const dy = Math.round(mouse.y - lastPos.y)
        if (dx !== 0 || dy !== 0) {
          shelfController.moveByFor(root.host.shelfId, dx, dy)
        }
      }
    }
    onReleased: shelfController.endWindowDragFor(root.host.shelfId)
    onCanceled: shelfController.endWindowDragFor(root.host.shelfId)
    onDoubleClicked: {
      root.host.editingTitle = true
      titleEditField.text = root.host.shelfTitle
      titleEditField.forceActiveFocus()
      titleEditField.selectAll()
    }
  }

  RowLayout {
    anchors.fill: parent
    spacing: 4

    Kirigami.Icon {
      source: "folder-drag-accept"
      Layout.preferredWidth: 18
      Layout.preferredHeight: 18
    }

    QQC2.Label {
      visible: !root.host.editingTitle
      text: root.host.model.count === 0
        ? root.host.shelfTitle
        : qsTr("%1 • %2 (%3)").arg(root.host.shelfTitle).arg(root.host.model.count).arg(root.host.model.formattedTotalSize)
      font.weight: Font.DemiBold
      font.pixelSize: 12
      color: Kirigami.Theme.textColor
      elide: Text.ElideRight
      Layout.fillWidth: true
    }

    QQC2.TextField {
      id: titleEditField
      visible: root.host.editingTitle
      Layout.fillWidth: true
      Layout.preferredHeight: 24
      font.pixelSize: 11
      topPadding: 2
      bottomPadding: 2
      onAccepted: {
        const trimmed = text.trim()
        if (trimmed.length > 0) {
          root.host.shelfTitle = trimmed
          shelfController.setShelfTitle(root.host.shelfId, trimmed)
        }
        root.host.editingTitle = false
      }
      onActiveFocusChanged: {
        if (!activeFocus && root.host.editingTitle) {
          const trimmed = text.trim()
          if (trimmed.length > 0) {
            root.host.shelfTitle = trimmed
            shelfController.setShelfTitle(root.host.shelfId, trimmed)
          }
          root.host.editingTitle = false
        }
      }
      Keys.onEscapePressed: root.host.editingTitle = false
    }

    QQC2.ToolButton {
      icon.name: "list-add"
      display: QQC2.AbstractButton.IconOnly
      flat: true
      implicitWidth: 24
      implicitHeight: 24
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("New floating shelf")
      onClicked: shelfController.createShelf("", root.host.shelfId)
    }

    QQC2.ToolButton {
      icon.name: root.host.effectivePinned ? "pin" : "window-pin"
      checkable: true
      checked: root.host.effectivePinned
      display: QQC2.AbstractButton.IconOnly
      flat: true
      implicitWidth: 24
      implicitHeight: 24
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: root.host.effectivePinned ? qsTr("Unpin shelf") : qsTr("Pin shelf open")
      onToggled: {
        if (root.host.isSecondary) {
          root.host.localPinned = checked
          shelfController.setShelfPinned(root.host.shelfId, checked)
        } else {
          appSettings.pinned = checked
        }
      }
    }

    QQC2.ToolButton {
      icon.name: root.host.expandedList ? "view-grid" : "view-list-details"
      display: QQC2.AbstractButton.IconOnly
      flat: true
      focusPolicy: Qt.NoFocus
      implicitWidth: 24
      implicitHeight: 24
      enabled: root.host.model.count > 0
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: root.host.expandedList ? qsTr("Stacked deck view") : qsTr("Expand item list")
      onClicked: {
        root.host.expandedList = !root.host.expandedList
        root.focusTarget.forceActiveFocus()
      }
    }

    QQC2.ToolButton {
      icon.name: "configure"
      display: QQC2.AbstractButton.IconOnly
      flat: true
      implicitWidth: 24
      implicitHeight: 24
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Settings")
      onClicked: shelfController.openSettings()
    }

    QQC2.ToolButton {
      icon.name: "window-close"
      display: QQC2.AbstractButton.IconOnly
      flat: true
      implicitWidth: 24
      implicitHeight: 24
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: root.host.isSecondary ? qsTr("Close temporary shelf") : qsTr("Hide shelf")
      onClicked: shelfController.closeShelf(root.host.shelfId)
    }
  }
}
