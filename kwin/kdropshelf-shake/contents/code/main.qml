import QtQuick
import org.kde.kwin

Item {
  id: root

  property bool enabled: KWin.readConfig("enabled", true)
  property bool trackCursor: KWin.readConfig("trackCursor", true)
  property int requiredReversals: KWin.readConfig("reversals", 4)
  property int windowMs: KWin.readConfig("windowMs", 420)
  property int minDistancePx: KWin.readConfig("minDistancePx", 55)
  property int cooldownMs: KWin.readConfig("cooldownMs", 700)

  property real lastX: -1
  property real lastY: -1
  property real pendingCursorX: -1
  property real pendingCursorY: -1
  property int lastDirX: 0
  property real legDistance: 0
  property var reversalTimestamps: []
  property double lastTriggerMs: 0

  function sendCursorPos(x, y) {
    callDBus(
      "org.kde.kdropshelf",
      "/Shelf",
      "org.kde.kdropshelf.Shelf",
      "UpdateCursorPos",
      Math.round(x),
      Math.round(y)
    )
  }

  function reloadSettings() {
    enabled = KWin.readConfig("enabled", true)
    trackCursor = KWin.readConfig("trackCursor", true)
    requiredReversals = KWin.readConfig("reversals", 4)
    windowMs = KWin.readConfig("windowMs", 420)
    minDistancePx = KWin.readConfig("minDistancePx", 55)
    cooldownMs = KWin.readConfig("cooldownMs", 700)
  }

  Component.onCompleted: {
    if (root.trackCursor && workspace.cursorPos) {
      root.sendCursorPos(workspace.cursorPos.x, workspace.cursorPos.y)
    }
  }

  Timer {
    id: cursorSyncTimer
    interval: 75
    repeat: false
    onTriggered: {
      if (root.trackCursor && root.pendingCursorX >= 0 && root.pendingCursorY >= 0) {
        root.sendCursorPos(root.pendingCursorX, root.pendingCursorY)
      }
    }
  }

  Connections {
    target: KWin
    function onConfigChanged() {
      root.reloadSettings()
    }
  }

  Connections {
    target: workspace

    function onCursorPosChanged() {
      const pos = workspace.cursorPos

      if (root.trackCursor) {
        root.pendingCursorX = pos.x
        root.pendingCursorY = pos.y
        if (!cursorSyncTimer.running) {
          cursorSyncTimer.start()
        }
      }

      if (!root.enabled) {
        return
      }

      const now = Date.now()

      if (root.lastX < 0) {
        root.lastX = pos.x
        root.lastY = pos.y
        return
      }

      const dx = pos.x - root.lastX
      const dy = pos.y - root.lastY
      root.lastX = pos.x
      root.lastY = pos.y

      if (Math.abs(dx) < 3 && Math.abs(dy) < 3) {
        return
      }

      const dirX = dx > 0 ? 1 : (dx < 0 ? -1 : 0)
      if (dirX === 0) {
        return
      }

      if (root.lastDirX === 0 || dirX === root.lastDirX) {
        root.legDistance += Math.abs(dx)
        root.lastDirX = dirX
        return
      }

      // Direction reversed along X axis
      if (root.legDistance >= root.minDistancePx) {
        root.reversalTimestamps.push(now)
        root.reversalTimestamps = root.reversalTimestamps.filter(function(ts) {
          return (now - ts) <= root.windowMs
        })

        if (root.reversalTimestamps.length >= root.requiredReversals
            && (now - root.lastTriggerMs) >= root.cooldownMs) {
          root.lastTriggerMs = now
          root.reversalTimestamps = []
          callDBus(
            "org.kde.kdropshelf",
            "/Shelf",
            "org.kde.kdropshelf.Shelf",
            "SummonAt",
            Math.round(pos.x),
            Math.round(pos.y)
          )
        }
      }

      root.lastDirX = dirX
      root.legDistance = Math.abs(dx)
    }
  }
}
