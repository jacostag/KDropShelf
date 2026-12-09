var enabled = true;
var trackCursor = true;
var requiredReversals = 3;
var windowMs = 500;
var minDistancePx = 40;
var cooldownMs = 700;

var lastX = -1;
var lastY = -1;
var lastDirX = 0;
var lastDirY = 0;
var legDistanceX = 0;
var legDistanceY = 0;
var reversalTimestamps = [];
var lastTriggerMs = 0;
var lastCursorSyncMs = 0;

function readBoolConfig(key, fallback) {
  var val = readConfig(key, fallback);
  if (typeof val === "boolean") {
    return val;
  }
  if (typeof val === "string") {
    return val.toLowerCase() === "true" || val === "1";
  }
  return Boolean(val);
}

function readIntConfig(key, fallback) {
  var val = parseInt(readConfig(key, fallback), 10);
  return isFinite(val) ? val : fallback;
}

function reloadSettings() {
  enabled = readBoolConfig("enabled", true);
  trackCursor = readBoolConfig("trackCursor", true);
  requiredReversals = readIntConfig("reversals", 3);
  windowMs = readIntConfig("windowMs", 500);
  minDistancePx = readIntConfig("minDistancePx", 40);
  cooldownMs = readIntConfig("cooldownMs", 700);
}

function sendCursorPos(x, y) {
  callDBus(
    "org.kde.kdropshelf",
    "/Shelf",
    "org.kde.kdropshelf.Shelf",
    "UpdateCursorPos",
    Math.round(x),
    Math.round(y)
  );
}

function recordReversal(now, pos) {
  reversalTimestamps.push(now);
  var cutoff = now - windowMs;
  var kept = [];
  for (var i = 0; i < reversalTimestamps.length; ++i) {
    if (reversalTimestamps[i] >= cutoff) {
      kept.push(reversalTimestamps[i]);
    }
  }
  reversalTimestamps = kept;

  if (reversalTimestamps.length >= requiredReversals && (now - lastTriggerMs) >= cooldownMs) {
    lastTriggerMs = now;
    reversalTimestamps = [];
    callDBus(
      "org.kde.kdropshelf",
      "/Shelf",
      "org.kde.kdropshelf.Shelf",
      "SummonAt",
      Math.round(pos.x),
      Math.round(pos.y)
    );
  }
}

function onCursorPosChanged() {
  var pos = workspace.cursorPos;
  var now = Date.now();

  if (trackCursor && (now - lastCursorSyncMs) >= 75) {
    lastCursorSyncMs = now;
    sendCursorPos(pos.x, pos.y);
  }

  if (!enabled) {
    return;
  }

  if (lastX < 0) {
    lastX = pos.x;
    lastY = pos.y;
    return;
  }

  var dx = pos.x - lastX;
  var dy = pos.y - lastY;
  lastX = pos.x;
  lastY = pos.y;

  if (Math.abs(dx) >= 2) {
    var dirX = dx > 0 ? 1 : -1;
    if (lastDirX === 0 || dirX === lastDirX) {
      legDistanceX += Math.abs(dx);
      lastDirX = dirX;
    } else {
      if (legDistanceX >= minDistancePx) {
        recordReversal(now, pos);
      }
      lastDirX = dirX;
      legDistanceX = Math.abs(dx);
    }
  }

  if (Math.abs(dy) >= 2) {
    var dirY = dy > 0 ? 1 : -1;
    if (lastDirY === 0 || dirY === lastDirY) {
      legDistanceY += Math.abs(dy);
      lastDirY = dirY;
    } else {
      if (legDistanceY >= minDistancePx) {
        recordReversal(now, pos);
      }
      lastDirY = dirY;
      legDistanceY = Math.abs(dy);
    }
  }
}

reloadSettings();
options.configChanged.connect(reloadSettings);
workspace.cursorPosChanged.connect(onCursorPosChanged);

if (trackCursor && workspace.cursorPos) {
  sendCursorPos(workspace.cursorPos.x, workspace.cursorPos.y);
}
