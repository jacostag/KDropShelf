import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
  id: deckCard
  required property var host

  radius: 10
  color: deckMouse.containsMouse
    ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.12)
    : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
  border.width: 1
  border.color: deckMouse.containsMouse ? Kirigami.Theme.highlightColor : deckCard.host.borderColor

  MouseArea {
    id: deckMouse
    anchors.fill: parent
    hoverEnabled: true
    cursorShape: Qt.OpenHandCursor

    property real pressX: 0
    property real pressY: 0
    property bool dragStarted: false

    onPressed: function(mouse) {
      pressX = mouse.x
      pressY = mouse.y
      dragStarted = false
    }

    onPositionChanged: function(mouse) {
      if (pressed && !dragStarted) {
        const dx = mouse.x - pressX
        const dy = mouse.y - pressY
        if ((dx * dx + dy * dy) > 64) {
          dragStarted = true
          deckCard.host.model.startDragAll(deckCard.host.moveMode)
        }
      }
    }

    onReleased: {
      if (!dragStarted) {
        deckCard.host.expandedList = true
      }
    }
  }

  ColumnLayout {
    anchors.centerIn: parent
    spacing: 8

    Item {
      Layout.alignment: Qt.AlignHCenter
      Layout.preferredWidth: 118
      Layout.preferredHeight: 70

      Repeater {
        model: Math.min(3, deckCard.host.model.count)
        delegate: Rectangle {
          required property int index
          readonly property int cardCount: Math.min(3, deckCard.host.model.count)
          readonly property int itemIdx: (cardCount - 1) - index
          readonly property var itemInfo: {
            const _rev = deckCard.host.model.count
            return deckCard.host.model.itemInfoAt(itemIdx)
          }
          width: 58
          height: 58
          radius: 10
          clip: true
          x: 28 + (index - (cardCount - 1) / 2.0) * 16
          y: 6 + (cardCount - 1 - index) * 2
          rotation: (index - (cardCount - 1) / 2.0) * 8
          color: Kirigami.Theme.backgroundColor
          border.width: 1
          border.color: deckCard.host.borderColor

          Image {
            anchors.fill: parent
            anchors.margins: 2
            visible: Boolean(parent.itemInfo && parent.itemInfo.hasThumbnail)
            source: visible ? parent.itemInfo.thumbnailUrl : ""
            sourceSize.width: 64
            sourceSize.height: 64
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            cache: false
          }

          Kirigami.Icon {
            anchors.centerIn: parent
            width: 30
            height: 30
            visible: !(parent.itemInfo && parent.itemInfo.hasThumbnail)
            source: (parent.itemInfo && parent.itemInfo.iconName) ? parent.itemInfo.iconName : "folder-drag-accept"
          }
        }
      }

      Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        visible: deckCard.host.model.count > 1
        width: 24
        height: 24
        radius: 12
        color: Kirigami.Theme.highlightColor

        QQC2.Label {
          anchors.centerIn: parent
          text: deckCard.host.model.count
          font.pixelSize: 11
          font.bold: true
          color: Kirigami.Theme.highlightedTextColor
        }
      }
    }

    QQC2.Label {
      Layout.alignment: Qt.AlignHCenter
      Layout.maximumWidth: deckCard.width - 28
      elide: Text.ElideMiddle
      readonly property var firstInfo: {
        const _rev = deckCard.host.model.count
        return deckCard.host.model.count === 1 ? deckCard.host.model.itemInfoAt(0) : null
      }
      text: deckCard.host.model.count === 1
        ? ((firstInfo && firstInfo.name) ? firstInfo.name : qsTr("1 staged item"))
        : qsTr("Drag out all %1 items").arg(deckCard.host.model.count)
      font.weight: Font.DemiBold
      font.pixelSize: 13
      color: Kirigami.Theme.textColor
    }

    QQC2.Label {
      Layout.alignment: Qt.AlignHCenter
      text: qsTr("Drag to move out • Click to inspect")
      font.pixelSize: 10
      color: Kirigami.Theme.disabledTextColor
    }
  }
}
