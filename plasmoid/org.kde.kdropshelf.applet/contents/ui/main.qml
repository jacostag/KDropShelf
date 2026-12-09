import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.plasmoid
import org.kde.plasma.plasma5support as Plasma5Support

PlasmoidItem {
  id: root

  toolTipMainText: qsTr("KDropShelf")
  toolTipSubText: qsTr("Click to toggle • Drop files here to stage")

  Plasma5Support.DataSource {
    id: runner
    engine: "executable"
    connectedSources: []
    onNewData: function(sourceName) {
      disconnectSource(sourceName)
    }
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
      source: "folder-drag-accept"
      active: compactMouse.containsMouse || panelDropArea.containsDrag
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
        } else if (drop.hasText) {
          root.runCmd("kdropshelf --paste")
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
      text: qsTr("KDropShelf")
    }

    QQC2.Button {
      Layout.fillWidth: true
      text: qsTr("Toggle Floating Shelf")
      icon.name: "folder-drag-accept"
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
