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
    anchors.margins: 8
    spacing: 6

    QQC2.ScrollView {
      Layout.fillWidth: true
      Layout.fillHeight: true
      clip: true

      QQC2.TextArea {
        id: snippetEditorArea
        text: root.host.editingSnippetText
        placeholderText: root.host.creatingNewSnippet ? qsTr("Write a note or snippet…") : ""
        wrapMode: TextEdit.Wrap
        font.pixelSize: 12
        selectByMouse: true
        Component.onCompleted: forceActiveFocus()
        Keys.onEscapePressed: {
          root.host.editingSnippetIndex = -1
          root.host.creatingNewSnippet = false
        }
        Keys.onReturnPressed: function(event) {
          if (event.modifiers & Qt.ControlModifier) {
            if (root.host.creatingNewSnippet) {
              if (root.host.model.addText(snippetEditorArea.text)) {
                root.host.creatingNewSnippet = false
              }
            } else if (root.host.model.updateTextAt(root.host.editingSnippetIndex, snippetEditorArea.text)) {
              root.host.editingSnippetIndex = -1
            }
            event.accepted = true
          } else {
            event.accepted = false
          }
        }
      }
    }

    RowLayout {
      Layout.fillWidth: true
      spacing: 4

      QQC2.Button {
        text: qsTr("Save")
        icon.name: "dialog-ok-apply"
        onClicked: {
          if (root.host.creatingNewSnippet) {
            if (root.host.model.addText(snippetEditorArea.text)) {
              root.host.creatingNewSnippet = false
            }
          } else if (root.host.model.updateTextAt(root.host.editingSnippetIndex, snippetEditorArea.text)) {
            root.host.editingSnippetIndex = -1
          }
        }
      }

      QQC2.Button {
        text: qsTr(".txt")
        icon.name: "document-save"
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Save snippet as .txt file")
        onClicked: {
          if (root.host.creatingNewSnippet) {
            if (root.host.model.addText(snippetEditorArea.text)) {
              root.host.actions.saveTextItemAsFile(root.host.model.count - 1, "txt", snippetEditorArea.text)
              root.host.creatingNewSnippet = false
            }
          } else {
            root.host.actions.saveTextItemAsFile(root.host.editingSnippetIndex, "txt", snippetEditorArea.text)
            root.host.editingSnippetIndex = -1
          }
        }
      }

      QQC2.Button {
        text: qsTr(".md")
        icon.name: "document-save-as"
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Save snippet as .md file")
        onClicked: {
          if (root.host.creatingNewSnippet) {
            if (root.host.model.addText(snippetEditorArea.text)) {
              root.host.actions.saveTextItemAsFile(root.host.model.count - 1, "md", snippetEditorArea.text)
              root.host.creatingNewSnippet = false
            }
          } else {
            root.host.actions.saveTextItemAsFile(root.host.editingSnippetIndex, "md", snippetEditorArea.text)
            root.host.editingSnippetIndex = -1
          }
        }
      }

      Item { Layout.fillWidth: true }

      QQC2.ToolButton {
        icon.name: "dialog-cancel"
        display: QQC2.AbstractButton.IconOnly
        QQC2.ToolTip.visible: hovered
        QQC2.ToolTip.text: qsTr("Cancel")
        onClicked: {
          root.host.editingSnippetIndex = -1
          root.host.creatingNewSnippet = false
        }
      }
    }
  }
}
