import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
  id: delegateRoot

  required property int index
  required property string name
  required property string kind
  required property string formattedSize
  required property string iconName
  required property bool hasThumbnail
  required property string thumbnailUrl
  property bool selected: false
  property bool canShowInFolder: false
  readonly property bool actionsVisible: rowMouse.containsMouse || delegateRoot.selected || rowContextMenu.visible

  signal clicked(int rowIndex, int modifiers)
  signal previewRequested(int rowIndex)
  signal dragRequested(int rowIndex)
  signal openRequested(int rowIndex)
  signal showInFolderRequested(int rowIndex)
  signal copyPathRequested(int rowIndex)
  signal editRequested(int rowIndex)
  signal imageActionRequested(int rowIndex)
  signal removeRequested(int rowIndex)

  QQC2.Menu {
    id: rowContextMenu

    QQC2.MenuItem {
      text: qsTr("Quick Look")
      icon.name: "quickview"
      onTriggered: delegateRoot.previewRequested(delegateRoot.index)
    }

    QQC2.MenuItem {
      text: delegateRoot.kind === "text" ? qsTr("Copy Text") : qsTr("Open")
      icon.name: delegateRoot.kind === "text" ? "edit-copy" : "document-open"
      onTriggered: delegateRoot.openRequested(delegateRoot.index)
    }

    QQC2.MenuItem {
      visible: delegateRoot.canShowInFolder
      height: visible ? implicitHeight : 0
      text: qsTr("Show in Folder")
      icon.name: "document-open-folder"
      onTriggered: delegateRoot.showInFolderRequested(delegateRoot.index)
    }

    QQC2.MenuItem {
      text: delegateRoot.kind === "text" ? qsTr("Copy Snippet") : qsTr("Copy Path")
      icon.name: "edit-copy"
      onTriggered: delegateRoot.copyPathRequested(delegateRoot.index)
    }

    QQC2.MenuItem {
      visible: delegateRoot.kind === "text"
      height: visible ? implicitHeight : 0
      text: qsTr("Edit or Save as File…")
      icon.name: "document-edit"
      onTriggered: delegateRoot.editRequested(delegateRoot.index)
    }

    QQC2.MenuItem {
      visible: delegateRoot.kind === "image"
      height: visible ? implicitHeight : 0
      text: qsTr("Image Tools…")
      icon.name: "transform-scale"
      onTriggered: delegateRoot.imageActionRequested(delegateRoot.index)
    }

    QQC2.MenuSeparator {}

    QQC2.MenuItem {
      text: qsTr("Remove")
      icon.name: "window-close"
      onTriggered: delegateRoot.removeRequested(delegateRoot.index)
    }
  }

  implicitHeight: 48
  radius: 8
  color: (delegateRoot.selected || rowMouse.containsMouse)
    ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, delegateRoot.selected ? 0.22 : 0.14)
    : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
  border.width: delegateRoot.selected ? 1.5 : 1
  border.color: delegateRoot.selected
    ? Kirigami.Theme.highlightColor
    : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.12)

  MouseArea {
    id: rowMouse
    anchors.fill: parent
    hoverEnabled: true
    acceptedButtons: Qt.LeftButton | Qt.RightButton
    cursorShape: Qt.OpenHandCursor

    property real pressX: 0
    property real pressY: 0
    property bool dragTriggered: false

    onPressed: function(mouse) {
      if (mouse.button === Qt.RightButton) {
        return
      }
      pressX = mouse.x
      pressY = mouse.y
      dragTriggered = false
    }

    onPositionChanged: function(mouse) {
      if (pressed && (mouse.buttons & Qt.LeftButton) && !dragTriggered) {
        const dx = mouse.x - pressX
        const dy = mouse.y - pressY
        if ((dx * dx + dy * dy) > 64) {
          dragTriggered = true
          delegateRoot.dragRequested(delegateRoot.index)
        }
      }
    }

    onClicked: function(mouse) {
      if (mouse.button === Qt.RightButton) {
        rowContextMenu.popup()
        return
      }
      delegateRoot.clicked(delegateRoot.index, mouse.modifiers)
    }

    onDoubleClicked: function(mouse) {
      if (mouse.button === Qt.LeftButton) {
        delegateRoot.openRequested(delegateRoot.index)
      }
    }
  }

  RowLayout {
    anchors.fill: parent
    anchors.leftMargin: 8
    anchors.rightMargin: 6
    spacing: 8

    Rectangle {
      Layout.preferredWidth: 32
      Layout.preferredHeight: 32
      radius: 6
      clip: true
      color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.08)

      Image {
        anchors.fill: parent
        visible: delegateRoot.hasThumbnail
        source: delegateRoot.hasThumbnail ? delegateRoot.thumbnailUrl : ""
        sourceSize.width: 64
        sourceSize.height: 64
        fillMode: Image.PreserveAspectCrop
        asynchronous: true
        cache: false
      }

      Kirigami.Icon {
        anchors.centerIn: parent
        width: 22
        height: 22
        visible: !delegateRoot.hasThumbnail
        source: delegateRoot.iconName
      }
    }

    ColumnLayout {
      Layout.fillWidth: true
      spacing: 1

      QQC2.Label {
        Layout.fillWidth: true
        text: delegateRoot.name
        elide: Text.ElideMiddle
        font.weight: Font.Medium
        font.pixelSize: 12
        color: Kirigami.Theme.textColor
      }

      QQC2.Label {
        Layout.fillWidth: true
        text: delegateRoot.kind.toUpperCase() + " • " + delegateRoot.formattedSize
        elide: Text.ElideRight
        font.pixelSize: 10
        color: Kirigami.Theme.disabledTextColor
      }
    }

    RowLayout {
      visible: delegateRoot.actionsVisible
      spacing: 2

      QQC2.ToolButton {
        icon.name: "quickview"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 26
        implicitHeight: 26
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Quick preview (Space)")
        onClicked: delegateRoot.previewRequested(delegateRoot.index)
      }

      QQC2.ToolButton {
        icon.name: delegateRoot.kind === "text" ? "edit-copy" : "document-open"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 26
        implicitHeight: 26
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: delegateRoot.kind === "text" ? qsTr("Copy text") : qsTr("Open")
        onClicked: delegateRoot.openRequested(delegateRoot.index)
      }

      QQC2.ToolButton {
        icon.name: "window-close"
        display: QQC2.AbstractButton.IconOnly
        flat: true
        implicitWidth: 26
        implicitHeight: 26
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Remove")
        onClicked: delegateRoot.removeRequested(delegateRoot.index)
      }
    }
  }
}
