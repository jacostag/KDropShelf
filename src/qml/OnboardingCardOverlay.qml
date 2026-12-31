import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

ColumnLayout {
  required property bool containsDrag

  anchors.fill: parent
  anchors.margins: 10
  spacing: 5

  QQC2.Label {
    Layout.fillWidth: true
    text: containsDrag ? qsTr("Release to stage your first items") : qsTr("Welcome to KDropShelf")
    font.weight: Font.DemiBold
    font.pixelSize: 13
    color: containsDrag ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
  }

  QQC2.Label {
    Layout.fillWidth: true
    text: qsTr("Drop files here anytime, or summon the shelf with:")
    font.pixelSize: 10
    color: Kirigami.Theme.disabledTextColor
    wrapMode: Text.WordWrap
  }

  ColumnLayout {
    Layout.fillWidth: true
    Layout.topMargin: 2
    spacing: 4

    Repeater {
      model: [
        { icon: "preferences-desktop-keyboard", text: qsTr("Meta+Shift+D to toggle • Meta+Shift+V to paste") },
        { icon: "input-mouse", text: qsTr("Shake cursor rapidly to summon beside pointer") },
        { icon: "preferences-desktop-gestures-screenedges", text: qsTr("Drag files to the screen edge hot-strip") },
        { icon: "plasma", text: qsTr("Add the KDropShelf widget to your Plasma panel") }
      ]
      delegate: RowLayout {
        required property var modelData
        Layout.fillWidth: true
        spacing: 6

        Kirigami.Icon {
          source: modelData.icon
          Layout.preferredWidth: 14
          Layout.preferredHeight: 14
          color: Kirigami.Theme.highlightColor
        }

        QQC2.Label {
          Layout.fillWidth: true
          text: modelData.text
          font.pixelSize: 10
          elide: Text.ElideRight
          color: Kirigami.Theme.textColor
        }
      }
    }
  }

  Item { Layout.fillHeight: true }

  RowLayout {
    Layout.fillWidth: true
    spacing: 6

    Item { Layout.fillWidth: true }

    QQC2.Button {
      text: qsTr("Settings…")
      flat: true
      font.pixelSize: 11
      implicitHeight: 26
      onClicked: {
        appSettings.onboardingDismissed = true
        shelfController.openSettings()
      }
    }

    QQC2.Button {
      text: qsTr("Got it")
      highlighted: true
      font.pixelSize: 11
      implicitHeight: 26
      onClicked: appSettings.onboardingDismissed = true
    }
  }
}
