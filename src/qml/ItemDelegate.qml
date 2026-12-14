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

  signal clicked(int rowIndex, int modifiers)
  signal previewRequested(int rowIndex)
  signal dragRequested(int rowIndex)
  signal openRequested(int rowIndex)
  signal editRequested(int rowIndex)
  signal imageActionRequested(int rowIndex)
  signal removeRequested(int rowIndex)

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
    cursorShape: Qt.OpenHandCursor

    property real pressX: 0
    property real pressY: 0
    property bool dragTriggered: false

    onPressed: function(mouse) {
      pressX = mouse.x
      pressY = mouse.y
      dragTriggered = false
    }

    onPositionChanged: function(mouse) {
      if (pressed && !dragTriggered) {
        const dx = mouse.x - pressX
        const dy = mouse.y - pressY
        if ((dx * dx + dy * dy) > 64) {
          dragTriggered = true
          delegateRoot.dragRequested(delegateRoot.index)
        }
      }
    }

    onClicked: function(mouse) {
      delegateRoot.clicked(delegateRoot.index, mouse.modifiers)
    }

    onDoubleClicked: {
      delegateRoot.openRequested(delegateRoot.index)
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
      visible: delegateRoot.kind === "text"
      icon.name: "document-edit"
      display: QQC2.AbstractButton.IconOnly
      flat: true
      implicitWidth: 26
      implicitHeight: 26
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Edit or save as file")
      onClicked: delegateRoot.editRequested(delegateRoot.index)
    }

    QQC2.ToolButton {
      visible: delegateRoot.kind === "image"
      icon.name: "transform-scale"
      display: QQC2.AbstractButton.IconOnly
      flat: true
      implicitWidth: 26
      implicitHeight: 26
      QQC2.ToolTip.visible: hovered
      QQC2.ToolTip.text: qsTr("Image tools (convert, shrink, strip EXIF)")
      onClicked: delegateRoot.imageActionRequested(delegateRoot.index)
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
