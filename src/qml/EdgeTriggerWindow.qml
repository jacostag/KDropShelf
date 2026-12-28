import QtQuick
import org.kde.kirigami as Kirigami

Window {
  id: edgeWindow

  width: 10
  height: 600
  visible: false
  color: "transparent"
  flags: Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint

  property real hoverX: 0
  property real hoverY: 0
  property real dwellProgress: 0.0

  NumberAnimation on dwellProgress {
    id: dwellAnim
    from: 0.0
    to: 1.0
    duration: Math.max(80, appSettings.edgeHoverDwellMs)
    easing.type: Easing.OutCubic
    running: false
  }

  Timer {
    id: dwellTimer
    interval: appSettings.edgeHoverDwellMs
    repeat: false
    onTriggered: {
      edgeWindow.dwellProgress = 0.0
      shelfController.summonAtEdge(Math.round(edgeWindow.hoverX), Math.round(edgeWindow.hoverY))
    }
  }

  DropArea {
    id: edgeDropArea
    anchors.fill: parent

    onEntered: function(drag) {
      edgeWindow.hoverX = drag.x
      edgeWindow.hoverY = drag.y
      dwellAnim.restart()
      dwellTimer.restart()
    }

    onPositionChanged: function(drag) {
      edgeWindow.hoverX = drag.x
      edgeWindow.hoverY = drag.y
    }

    onExited: {
      dwellTimer.stop()
      dwellAnim.stop()
      edgeWindow.dwellProgress = 0.0
    }

    onDropped: function(drop) {
      dwellTimer.stop()
      dwellAnim.stop()
      edgeWindow.dwellProgress = 0.0
      let added = 0
      if (drop.hasUrls) {
        added += shelfModel.addUrls(drop.urls)
      }
      if (added === 0 && drop.hasText) {
        if (shelfModel.addText(drop.text)) {
          added += 1
        }
      }
      if (added > 0) {
        drop.acceptProposedAction()
      }
      shelfController.summonAtEdge(Math.round(drop.x), Math.round(drop.y))
    }
  }

  Rectangle {
    visible: edgeDropArea.containsDrag
    radius: 5
    color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.28)
    border.width: 1
    border.color: Kirigami.Theme.highlightColor
    clip: true

    readonly property bool isTop: appSettings.edgeAnchor === "top"
    width: isTop ? 104 : parent.width
    height: isTop ? parent.height : 104
    x: isTop ? Math.max(0, Math.min(parent.width - width, edgeWindow.hoverX - width / 2)) : 0
    y: isTop ? 0 : Math.max(0, Math.min(parent.height - height, edgeWindow.hoverY - height / 2))

    Rectangle {
      radius: 4
      color: Kirigami.Theme.highlightColor
      opacity: 0.9
      width: parent.isTop ? parent.width * edgeWindow.dwellProgress : parent.width
      height: parent.isTop ? parent.height : parent.height * edgeWindow.dwellProgress
      x: parent.isTop ? (parent.width - width) / 2 : 0
      y: parent.isTop ? 0 : (parent.height - height) / 2
    }
  }
}
