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

  Timer {
    id: dwellTimer
    interval: appSettings.edgeHoverDwellMs
    repeat: false
    onTriggered: {
      shelfController.summonAtEdge(Math.round(edgeWindow.hoverX), Math.round(edgeWindow.hoverY))
    }
  }

  DropArea {
    id: edgeDropArea
    anchors.fill: parent

    onEntered: function(drag) {
      edgeWindow.hoverX = drag.x
      edgeWindow.hoverY = drag.y
      dwellTimer.restart()
    }

    onPositionChanged: function(drag) {
      edgeWindow.hoverX = drag.x
      edgeWindow.hoverY = drag.y
    }

    onExited: {
      dwellTimer.stop()
    }

    onDropped: function(drop) {
      dwellTimer.stop()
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
    radius: 4
    color: Kirigami.Theme.highlightColor
    opacity: 0.85

    readonly property bool isTop: appSettings.edgeAnchor === "top"
    width: isTop ? 96 : parent.width
    height: isTop ? parent.height : 96
    x: isTop ? Math.max(0, Math.min(parent.width - width, edgeWindow.hoverX - width / 2)) : 0
    y: isTop ? 0 : Math.max(0, Math.min(parent.height - height, edgeWindow.hoverY - height / 2))
  }
}
