import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Rectangle {
  id: root
  required property var host

  radius: 10
  color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
  border.width: 1
  border.color: root.host.borderColor

  ColumnLayout {
    anchors.fill: parent
    anchors.margins: 10
    spacing: 6

    QQC2.Label {
      text: qsTr("Batch Rename (Non-Destructive)")
      font.weight: Font.DemiBold
      font.pixelSize: 12
      color: Kirigami.Theme.textColor
    }

    RowLayout {
      Layout.fillWidth: true
      spacing: 6

      QQC2.TextField {
        id: renamePrefixField
        Layout.fillWidth: true
        placeholderText: qsTr("Prefix (e.g. photo)")
        font.pixelSize: 11
      }

      QQC2.TextField {
        id: renameSuffixField
        Layout.fillWidth: true
        placeholderText: qsTr("Suffix (optional)")
        font.pixelSize: 11
      }
    }

    RowLayout {
      Layout.fillWidth: true
      spacing: 10

      QQC2.CheckBox {
        id: renameSeqCheck
        text: qsTr("Sequential (01, 02...)")
        checked: true
        font.pixelSize: 11
      }

      QQC2.CheckBox {
        id: renameNormCheck
        text: qsTr("Normalize")
        checked: true
        font.pixelSize: 11
      }
    }

    QQC2.Label {
      Layout.fillWidth: true
      text: root.host.actions.previewBatchRename(
        renamePrefixField.text,
        renameSuffixField.text,
        renameSeqCheck.checked,
        renameNormCheck.checked
      )
      font.pixelSize: 10
      elide: Text.ElideMiddle
      color: Kirigami.Theme.disabledTextColor
    }

    Item { Layout.fillHeight: true }

    RowLayout {
      Layout.fillWidth: true
      spacing: 6

      QQC2.Button {
        text: qsTr("Apply Rename")
        icon.name: "dialog-ok-apply"
        onClicked: {
          root.host.actions.batchRename(
            renamePrefixField.text,
            renameSuffixField.text,
            renameSeqCheck.checked,
            renameNormCheck.checked
          )
          root.host.renamingActive = false
        }
      }

      Item { Layout.fillWidth: true }

      QQC2.ToolButton {
        icon.name: "dialog-cancel"
        display: QQC2.AbstractButton.IconOnly
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Cancel")
        onClicked: root.host.renamingActive = false
      }
    }
  }
}
