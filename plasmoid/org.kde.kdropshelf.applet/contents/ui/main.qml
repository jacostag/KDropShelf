import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
  id: root

  property int stagedItemCount: 0
  property bool triggersPaused: false

  readonly property string statusQueryCmd: "qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.StatusJson 2>/dev/null || gdbus call --session --dest org.kde.kdropshelf --object-path /Shelf --method org.kde.kdropshelf.Shelf.StatusJson 2>/dev/null | sed -n \"s/^('\\(.*\\)',)$/\\1/p\""

  toolTipMainText: root.triggersPaused ? qsTr("KDropShelf (Paused)") : qsTr("KDropShelf")
  toolTipSubText: {
    const countText = root.stagedItemCount > 0
      ? qsTr("%1 item(s) staged").arg(root.stagedItemCount)
      : qsTr("Drop files or text here to stage")
    return root.triggersPaused
      ? countText + " • " + qsTr("Triggers paused")
      : countText + " • " + qsTr("Click to toggle")
  }

  Plasma5Support.DataSource {
    id: runner
    engine: "executable"
    connectedSources: []
    onNewData: function(sourceName, data) {
      if (sourceName === root.statusQueryCmd) {
        const raw = String(data.stdout || "").trim()
        if (raw.length > 0) {
          try {
            const parsed = JSON.parse(raw)
            root.stagedItemCount = Number(parsed.itemCount || 0)
            root.triggersPaused = Boolean(parsed.triggersPaused)
          } catch (e) {
            // ignore malformed output when daemon is stopping
          }
        } else {
          root.stagedItemCount = 0
          root.triggersPaused = false
        }
      } else {
        refreshTimer.restart()
      }
      disconnectSource(sourceName)
    }
  }

  Timer {
    id: statusPollTimer
    interval: 3000
    repeat: true
    running: true
    triggeredOnStart: true
    onTriggered: runner.connectSource(root.statusQueryCmd)
  }

  Timer {
    id: refreshTimer
    interval: 250
    repeat: false
    onTriggered: runner.connectSource(root.statusQueryCmd)
  }

  function runCmd(cmd) {
    runner.connectSource(cmd)
  }

  function shellQuote(str) {
    return "'" + String(str).replace(/'/g, "'\\''") + "'"
  }

  compactRepresentation: Item {
    Layout.minimumWidth: Kirigami.Units.iconSizes.medium
    Layout.minimumHeight: Kirigami.Units.iconSizes.medium

    Kirigami.Icon {
      anchors.fill: parent
      source: "kdropshelf"
      opacity: root.triggersPaused ? 0.45 : 1.0
      active: compactMouse.containsMouse || panelDropArea.containsDrag
    }

    Rectangle {
      visible: root.stagedItemCount > 0
      anchors.right: parent.right
      anchors.top: parent.top
      width: Math.max(14, countLabel.implicitWidth + 6)
      height: 14
      radius: 7
      color: root.triggersPaused ? Kirigami.Theme.disabledTextColor : Kirigami.Theme.highlightColor

      QQC2.Label {
        id: countLabel
        anchors.centerIn: parent
        text: root.stagedItemCount > 99 ? "99+" : String(root.stagedItemCount)
        font.pixelSize: 9
        font.bold: true
        color: Kirigami.Theme.highlightedTextColor
      }
    }

    MouseArea {
      id: compactMouse
      anchors.fill: parent
      hoverEnabled: true
      acceptedButtons: Qt.LeftButton | Qt.MiddleButton
      onClicked: function(mouse) {
        if (mouse.button === Qt.MiddleButton) {
          root.runCmd("kdropshelf --paste")
        } else {
          root.runCmd("kdropshelf --toggle")
        }
      }
    }

    DropArea {
      id: panelDropArea
      anchors.fill: parent
      onDropped: function(drop) {
        if (drop.hasUrls && drop.urls.length > 0) {
          let args = []
          for (let i = 0; i < drop.urls.length; ++i) {
            args.push(root.shellQuote(drop.urls[i]))
          }
          root.runCmd("kdropshelf --add " + args.join(" "))
          drop.acceptProposedAction()
        } else if (drop.hasText && drop.text.length > 0) {
          root.runCmd("kdropshelf --add-text " + root.shellQuote(drop.text))
          drop.acceptProposedAction()
        }
      }
    }
  }

  fullRepresentation: ColumnLayout {
    Layout.preferredWidth: 220
    Layout.margins: 8
    spacing: 6

    Kirigami.Heading {
      level: 4
      text: root.triggersPaused ? qsTr("KDropShelf (Paused)") : qsTr("KDropShelf")
    }

    QQC2.Button {
      Layout.fillWidth: true
      text: qsTr("Toggle Floating Shelf")
      icon.name: "kdropshelf"
      onClicked: {
        root.runCmd("kdropshelf --toggle")
        root.expanded = false
      }
    }

    QQC2.Button {
      Layout.fillWidth: true
      text: qsTr("New Floating Shelf")
      icon.name: "list-add"
      onClicked: {
        root.runCmd("kdropshelf --new-shelf ''")
        root.expanded = false
      }
    }

    QQC2.Button {
      Layout.fillWidth: true
      text: qsTr("Paste from Clipboard")
      icon.name: "edit-paste"
      onClicked: {
        root.runCmd("kdropshelf --paste")
        root.expanded = false
      }
    }

    QQC2.Button {
      Layout.fillWidth: true
      text: qsTr("Clear Shelf")
      icon.name: "edit-clear-all"
      onClicked: {
        root.runCmd("kdropshelf --clear")
        root.expanded = false
      }
    }

    QQC2.Button {
      Layout.fillWidth: true
      text: qsTr("Settings...")
      icon.name: "configure"
      onClicked: {
        root.runCmd("kdropshelf --settings")
        root.expanded = false
      }
    }
  }
}
