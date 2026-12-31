import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Window {
  id: shelfWindow

  width: 348
  height: (previewIndex >= 0
    ? 418
    : (shelfWindow.actions.lanShareActive
      ? 392
      : ((snippetEditorActive || renamingActive)
        ? 356
        : (expandedList ? Math.min(460, Math.max(220, 118 + shelfWindow.model.count * 53)) : (showOnboarding ? 314 : 284)))))
    + (shelfController.triggersPaused ? 30 : 0)
    + (expandedList && shelfWindow.model.selectedCount > 0 && !overlayActive ? 30 : 0)
    + (toastText.length > 0 ? 34 : 0)
  visible: false
  color: "transparent"
  flags: Qt.FramelessWindowHint | Qt.Tool | Qt.WindowStaysOnTopHint
  title: shelfWindow.shelfTitle

  property int shelfId: 0
  property bool isSecondary: false
  property string shelfTitle: qsTr("KDropShelf")
  property var model: shelfModel
  property var actions: actionEngine
  property bool localPinned: false
  readonly property bool effectivePinned: isSecondary ? localPinned : appSettings.pinned
  readonly property bool moveMode: appSettings.defaultDragAction === "move"
  property bool editingTitle: false
  property int editingSnippetIndex: -1
  property bool creatingNewSnippet: false
  property string editingSnippetText: ""
  readonly property bool snippetEditorActive: editingSnippetIndex >= 0 || creatingNewSnippet
  onSnippetEditorActiveChanged: {
    if (!snippetEditorActive) {
      editingSnippetText = ""
      if (visible && !editingTitle && !renamingActive) {
        card.forceActiveFocus()
      }
    }
  }
  property bool renamingActive: false
  onRenamingActiveChanged: {
    if (!renamingActive && visible && !editingTitle && !snippetEditorActive) {
      card.forceActiveFocus()
    }
  }
  property int previewIndex: -1
  property var previewData: ({})
  readonly property bool overlayActive: snippetEditorActive || renamingActive || previewIndex >= 0 || shelfWindow.actions.lanShareActive
  readonly property bool showOnboarding: !isSecondary && !appSettings.onboardingDismissed && shelfWindow.model.count === 0 && !overlayActive
  property bool expandedList: false
  onExpandedListChanged: {
    if (!expandedList && shelfWindow.model) {
      shelfWindow.model.clearSelection()
    }
  }
  property int selectedIndex: -1
  property string toastText: ""
  property bool toastIsError: false
  property bool toastCanUndo: false

  function openPreview(idx) {
    if (idx < 0 || idx >= shelfWindow.model.count) {
      shelfWindow.previewIndex = -1
      shelfWindow.previewData = ({})
      return
    }
    shelfWindow.editingSnippetIndex = -1
    shelfWindow.renamingActive = false
    shelfWindow.selectedIndex = idx
    shelfWindow.previewData = shelfWindow.actions.buildPreview(idx)
    shelfWindow.previewIndex = idx
    card.forceActiveFocus()
  }

  readonly property color borderColor: Qt.rgba(
    Kirigami.Theme.textColor.r,
    Kirigami.Theme.textColor.g,
    Kirigami.Theme.textColor.b,
    0.18
  )
  readonly property color subtleBgColor: Qt.rgba(
    Kirigami.Theme.backgroundColor.r,
    Kirigami.Theme.backgroundColor.g,
    Kirigami.Theme.backgroundColor.b,
    appSettings.enableBlur ? 0.78 : 0.96
  )

  onVisibleChanged: {
    if (visible && !editingTitle && !snippetEditorActive && !renamingActive) {
      card.forceActiveFocus()
    }
  }

  onActiveChanged: {
    if (active && !editingTitle && !snippetEditorActive && !renamingActive) {
      card.forceActiveFocus()
    }
  }

  Shortcut {
    sequence: "Space"
    context: Qt.WindowShortcut
    enabled: !shelfWindow.editingTitle && !shelfWindow.snippetEditorActive && !shelfWindow.renamingActive
    onActivated: {
      if (shelfWindow.previewIndex >= 0) {
        shelfWindow.previewIndex = -1
        shelfWindow.previewData = ({})
      } else if (shelfWindow.model.count > 0) {
        const idx = (shelfWindow.selectedIndex >= 0 && shelfWindow.selectedIndex < shelfWindow.model.count)
          ? shelfWindow.selectedIndex
          : 0
        shelfWindow.openPreview(idx)
      }
    }
  }

  Shortcut {
    sequences: [StandardKey.Undo]
    context: Qt.WindowShortcut
    enabled: !shelfWindow.editingTitle && !shelfWindow.snippetEditorActive && !shelfWindow.renamingActive && shelfWindow.model.canUndo
    onActivated: {
      if (shelfWindow.model.undoLastRemoval()) {
        shelfWindow.toastCanUndo = false
        shelfWindow.toastText = qsTr("Restored")
        shelfWindow.toastIsError = false
        toastTimer.interval = 2200
        toastTimer.restart()
      }
    }
  }

  Behavior on height {
    NumberAnimation { duration: 150; easing.type: Easing.OutCubic }
  }

  Connections {
    target: shelfWindow.model
    function onCountChanged() {
      if (shelfWindow.model.count === 0) {
        shelfWindow.selectedIndex = -1
        shelfWindow.previewIndex = -1
        shelfWindow.previewData = ({})
      } else {
        if (!shelfWindow.isSecondary && !appSettings.onboardingDismissed) {
          appSettings.onboardingDismissed = true
        }
        if (shelfWindow.selectedIndex >= shelfWindow.model.count) {
          shelfWindow.selectedIndex = shelfWindow.model.count - 1
        }
        if (shelfWindow.previewIndex >= shelfWindow.model.count) {
          shelfWindow.openPreview(shelfWindow.model.count - 1)
        }
      }
    }
    function onItemsRemovedForUndo(removedCount, wasClear) {
      shelfWindow.toastText = wasClear
        ? qsTr("Cleared %1 item(s)").arg(removedCount)
        : qsTr("Removed %1 item(s)").arg(removedCount)
      shelfWindow.toastIsError = false
      shelfWindow.toastCanUndo = true
      toastTimer.interval = 6000
      toastTimer.restart()
    }
  }

  Connections {
    target: shelfWindow.actions
    function onToastMessage(message, isError) {
      shelfWindow.toastCanUndo = false
      shelfWindow.toastText = message
      shelfWindow.toastIsError = isError
      toastTimer.interval = 2800
      toastTimer.restart()
    }
  }

  Timer {
    id: toastTimer
    interval: 2800
    onTriggered: {
      shelfWindow.toastText = ""
      shelfWindow.toastCanUndo = false
    }
  }

  QQC2.Menu {
    id: kdeConnectMenu
    title: qsTr("Send via KDE Connect")

    Instantiator {
      model: shelfWindow.actions.kdeConnectDevices
      delegate: QQC2.MenuItem {
        required property var modelData
        text: modelData.name
        icon.name: "smartphone"
        onTriggered: shelfWindow.actions.shareViaKdeConnect(modelData.id)
      }
      onObjectAdded: function(index, object) { kdeConnectMenu.insertItem(index, object) }
      onObjectRemoved: function(index, object) { kdeConnectMenu.removeItem(object) }
    }

    QQC2.MenuItem {
      visible: shelfWindow.actions.kdeConnectDevices.length === 0
      enabled: false
      text: qsTr("No reachable devices")
    }

    QQC2.MenuSeparator {}

    QQC2.MenuItem {
      text: qsTr("Refresh devices")
      icon.name: "view-refresh"
      onTriggered: shelfWindow.actions.refreshKdeConnectDevices()
    }

    QQC2.MenuSeparator {}

    QQC2.MenuItem {
      text: shelfWindow.actions.lanShareActive ? qsTr("Stop LAN Share") : qsTr("Temporary LAN Share (QR Code)")
      icon.name: "network-wireless"
      onTriggered: {
        if (shelfWindow.actions.lanShareActive) {
          shelfWindow.actions.stopLanShare()
        } else {
          shelfWindow.editingSnippetIndex = -1
          shelfWindow.renamingActive = false
          shelfWindow.actions.startLanShare()
        }
      }
    }
  }

  QQC2.Menu {
    id: customActionsMenu
    title: qsTr("Custom Actions")

    Instantiator {
      model: appSettings.enabledCustomActions
      delegate: QQC2.MenuItem {
        required property var modelData
        text: modelData.name
        icon.name: modelData.iconKey || "utilities-terminal"
        enabled: shelfWindow.actions.customActionMatchesShelf(modelData.id)
        onTriggered: shelfWindow.actions.runCustomActionById(modelData.id)
      }
      onObjectAdded: function(index, object) { customActionsMenu.insertItem(index, object) }
      onObjectRemoved: function(index, object) { customActionsMenu.removeItem(object) }
    }
  }

  QQC2.Menu {
    id: moreToolsMenu
    title: qsTr("Tools")

    QQC2.MenuItem {
      visible: shelfWindow.model.hasImages
      height: visible ? implicitHeight : 0
      text: qsTr("Image Tools…")
      icon.name: "transform-scale"
      onTriggered: {
        imageToolsMenu.targetIndex = -1
        imageToolsMenu.popup(actionBar.moreToolsAnchor, 0, -imageToolsMenu.implicitHeight)
      }
    }

    QQC2.MenuItem {
      enabled: shelfWindow.model.count > 0
      text: qsTr("Batch Rename…")
      icon.name: "edit-rename"
      onTriggered: {
        shelfWindow.editingSnippetIndex = -1
        shelfWindow.creatingNewSnippet = false
        shelfWindow.renamingActive = !shelfWindow.renamingActive
      }
    }

    QQC2.MenuItem {
      text: qsTr("New Note…")
      icon.name: "document-new"
      onTriggered: {
        shelfWindow.renamingActive = false
        shelfWindow.previewIndex = -1
        shelfWindow.editingSnippetIndex = -1
        shelfWindow.editingSnippetText = ""
        shelfWindow.creatingNewSnippet = true
      }
    }

    QQC2.MenuItem {
      text: qsTr("Add Files…")
      icon.name: "document-open"
      onTriggered: shelfWindow.actions.pickAndAddFiles()
    }

    QQC2.MenuSeparator {
      visible: appSettings.hasEnabledCustomActions
      height: visible ? implicitHeight : 0
    }

    QQC2.MenuItem {
      visible: appSettings.hasEnabledCustomActions
      height: visible ? implicitHeight : 0
      enabled: shelfWindow.model.count > 0 && !shelfWindow.actions.busy
      text: qsTr("Custom Actions…")
      icon.name: "code-context"
      onTriggered: customActionsMenu.popup(actionBar.moreToolsAnchor, 0, -customActionsMenu.implicitHeight)
    }
  }

  QQC2.Menu {
    id: imageToolsMenu
    title: qsTr("Image Tools")
    property int targetIndex: -1

    QQC2.MenuItem {
      text: qsTr("Convert to PNG")
      icon.name: "image-png"
      onTriggered: shelfWindow.actions.processImages("png", imageToolsMenu.targetIndex)
    }

    QQC2.MenuItem {
      text: qsTr("Convert to JPEG")
      icon.name: "image-jpeg"
      onTriggered: shelfWindow.actions.processImages("jpeg", imageToolsMenu.targetIndex)
    }

    QQC2.MenuItem {
      visible: shelfWindow.actions.webpSupported
      text: qsTr("Convert to WebP")
      icon.name: "image-x-generic"
      onTriggered: shelfWindow.actions.processImages("webp", imageToolsMenu.targetIndex)
    }

    QQC2.MenuSeparator {}

    QQC2.MenuItem {
      text: qsTr("Shrink for Chat (max 1600px)")
      icon.name: "transform-scale"
      onTriggered: shelfWindow.actions.processImages("shrink", imageToolsMenu.targetIndex)
    }

    QQC2.MenuItem {
      text: qsTr("Strip EXIF Metadata")
      icon.name: "security-high"
      onTriggered: shelfWindow.actions.processImages("strip-exif", imageToolsMenu.targetIndex)
    }

    QQC2.MenuSeparator {}

    QQC2.MenuItem {
      text: imageToolsMenu.targetIndex >= 0 ? qsTr("Export Image as PDF") : qsTr("Combine Images to PDF")
      icon.name: "application-pdf"
      onTriggered: shelfWindow.actions.combineImagesToPdf(imageToolsMenu.targetIndex)
    }
  }

  Rectangle {
    id: card
    anchors.fill: parent
    radius: 14
    color: shelfWindow.subtleBgColor
    border.width: dropArea.containsDrag ? 2 : 1
    border.color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : shelfWindow.borderColor
    opacity: shelfWindow.model.isDraggingOut ? 0.35 : 1.0
    focus: !shelfWindow.editingTitle && shelfWindow.editingSnippetIndex < 0 && !shelfWindow.renamingActive

    Keys.onPressed: function(event) {
      if (shelfWindow.editingTitle || shelfWindow.editingSnippetIndex >= 0 || shelfWindow.renamingActive) {
        return
      }

      const ctrl = (event.modifiers & Qt.ControlModifier) !== 0
      const shift = (event.modifiers & Qt.ShiftModifier) !== 0

      if (event.key === Qt.Key_Escape) {
        if (shelfWindow.previewIndex >= 0) {
          shelfWindow.previewIndex = -1
          shelfWindow.previewData = ({})
        } else if (shelfWindow.actions.lanShareActive) {
          shelfWindow.actions.stopLanShare()
        } else if (shelfWindow.model.selectedCount > 0) {
          shelfWindow.model.clearSelection()
        } else {
          shelfController.hideShelfFor(shelfWindow.shelfId)
        }
        event.accepted = true
        return
      }

      if (event.key === Qt.Key_Space && !ctrl && !shift) {
        if (shelfWindow.previewIndex >= 0) {
          shelfWindow.previewIndex = -1
          shelfWindow.previewData = ({})
        } else if (shelfWindow.model.count > 0) {
          const idx = (shelfWindow.selectedIndex >= 0 && shelfWindow.selectedIndex < shelfWindow.model.count)
            ? shelfWindow.selectedIndex
            : 0
          shelfWindow.openPreview(idx)
        }
        event.accepted = true
        return
      }

      if (shelfWindow.previewIndex >= 0) {
        if (event.key === Qt.Key_Left || event.key === Qt.Key_Up) {
          if (shelfWindow.previewIndex > 0) {
            shelfWindow.openPreview(shelfWindow.previewIndex - 1)
          }
          event.accepted = true
          return
        }
        if (event.key === Qt.Key_Right || event.key === Qt.Key_Down) {
          if (shelfWindow.previewIndex < shelfWindow.model.count - 1) {
            shelfWindow.openPreview(shelfWindow.previewIndex + 1)
          }
          event.accepted = true
          return
        }
      }

      if (ctrl && event.key === Qt.Key_V) {
        shelfWindow.actions.pasteClipboard()
        event.accepted = true
        return
      }

      if (ctrl && event.key === Qt.Key_A) {
        if (shelfWindow.model.count > 0) {
          shelfWindow.expandedList = true
          shelfWindow.model.selectAll()
        }
        event.accepted = true
        return
      }

      if (ctrl && event.key === Qt.Key_C) {
        if (shelfWindow.model.selectedCount > 1) {
          shelfWindow.actions.copyPaths()
        } else if (shelfWindow.expandedList && shelfWindow.selectedIndex >= 0 && shelfWindow.selectedIndex < shelfWindow.model.count) {
          shelfWindow.actions.copyItem(shelfWindow.selectedIndex)
        } else if (shelfWindow.model.count > 0) {
          shelfWindow.actions.copyPaths()
        }
        event.accepted = true
        return
      }

      if (ctrl && event.key === Qt.Key_N) {
        shelfController.createShelf("", shelfWindow.shelfId)
        event.accepted = true
        return
      }

      if (event.key === Qt.Key_Tab || (ctrl && event.key === Qt.Key_L)) {
        if (shelfWindow.model.count > 0) {
          shelfWindow.expandedList = !shelfWindow.expandedList
          if (shelfWindow.expandedList && shelfWindow.selectedIndex < 0) {
            shelfWindow.selectedIndex = 0
          }
        }
        event.accepted = true
        return
      }

      if (event.key === Qt.Key_Down) {
        if (shelfWindow.model.count > 0) {
          if (!shelfWindow.expandedList) {
            shelfWindow.expandedList = true
            shelfWindow.selectedIndex = 0
          } else {
            shelfWindow.selectedIndex = Math.min(shelfWindow.model.count - 1, shelfWindow.selectedIndex + 1)
          }
          itemListView.positionViewAtIndex(shelfWindow.selectedIndex, ListView.Contain)
        }
        event.accepted = true
        return
      }

      if (event.key === Qt.Key_Up) {
        if (shelfWindow.model.count > 0) {
          if (!shelfWindow.expandedList) {
            shelfWindow.expandedList = true
            shelfWindow.selectedIndex = shelfWindow.model.count - 1
          } else {
            shelfWindow.selectedIndex = Math.max(0, shelfWindow.selectedIndex - 1)
          }
          itemListView.positionViewAtIndex(shelfWindow.selectedIndex, ListView.Contain)
        }
        event.accepted = true
        return
      }

      if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
        if (shelfWindow.expandedList && shelfWindow.selectedIndex >= 0 && shelfWindow.selectedIndex < shelfWindow.model.count) {
          shelfWindow.actions.openItem(shelfWindow.selectedIndex)
        } else if (shelfWindow.model.count > 0) {
          shelfWindow.expandedList = true
          shelfWindow.selectedIndex = 0
        }
        event.accepted = true
        return
      }

      if (event.key === Qt.Key_Delete || event.key === Qt.Key_Backspace) {
        if (ctrl && shift && shelfWindow.model.count > 0) {
          shelfWindow.model.clear()
        } else if (shelfWindow.expandedList && shelfWindow.model.selectedCount > 0) {
          shelfWindow.model.removeSelected()
        } else if (shelfWindow.expandedList && shelfWindow.selectedIndex >= 0 && shelfWindow.selectedIndex < shelfWindow.model.count) {
          shelfWindow.model.removeAt(shelfWindow.selectedIndex)
        }
        event.accepted = true
        return
      }
    }

    Behavior on opacity {
      NumberAnimation { duration: 120 }
    }

    DropArea {
      id: dropArea
      anchors.fill: parent
      onDropped: function(drop) {
        let added = 0
        if (drop.hasUrls) {
          added += shelfWindow.model.addUrls(drop.urls)
        }
        if (added === 0 && drop.hasText) {
          if (shelfWindow.model.addText(drop.text)) {
            added += 1
          }
        }
        if (added > 0) {
          drop.acceptProposedAction()
        }
      }
    }

    ColumnLayout {
      anchors.fill: parent
      anchors.margins: 10
      spacing: 8

      // Draggable Header Bar
      ShelfHeaderBar {
        Layout.fillWidth: true
        Layout.preferredHeight: 30
        host: shelfWindow
        focusTarget: card
      }

      // Subtle Triggers Paused Banner (when opened manually while paused)
      Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 24
        visible: shelfController.triggersPaused
        radius: 6
        color: Qt.rgba(Kirigami.Theme.neutralTextColor.r, Kirigami.Theme.neutralTextColor.g, Kirigami.Theme.neutralTextColor.b, 0.16)
        border.width: 1
        border.color: Qt.rgba(Kirigami.Theme.neutralTextColor.r, Kirigami.Theme.neutralTextColor.g, Kirigami.Theme.neutralTextColor.b, 0.45)

        RowLayout {
          anchors.fill: parent
          anchors.leftMargin: 8
          anchors.rightMargin: 4
          spacing: 6

          Kirigami.Icon {
            source: "media-playback-pause"
            Layout.preferredWidth: 13
            Layout.preferredHeight: 13
            color: Kirigami.Theme.neutralTextColor
          }

          QQC2.Label {
            Layout.fillWidth: true
            text: qsTr("Triggers paused")
            font.pixelSize: 10
            font.weight: Font.Medium
            color: Kirigami.Theme.textColor
          }

          QQC2.ToolButton {
            text: qsTr("Resume")
            font.pixelSize: 10
            implicitHeight: 20
            onClicked: shelfController.toggleTriggersPaused()
          }
        }
      }

      // Main Content: Empty / Stacked Deck / Expanded List
      Item {
        Layout.fillWidth: true
        Layout.fillHeight: true

        // Empty State
        Rectangle {
          anchors.fill: parent
          visible: shelfWindow.model.count === 0 && !shelfWindow.overlayActive
          radius: 10
          color: dropArea.containsDrag
            ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.16)
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.04)
          border.width: 1
          border.color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : shelfWindow.borderColor

          MouseArea {
            anchors.fill: parent
            cursorShape: Qt.SizeAllCursor
            preventStealing: true
            property point lastPos: Qt.point(0, 0)

            onPressed: function(mouse) {
              lastPos = Qt.point(mouse.x, mouse.y)
              shelfController.beginWindowDragFor(shelfWindow.shelfId)
            }
            onPositionChanged: function(mouse) {
              if (pressed) {
                const dx = Math.round(mouse.x - lastPos.x)
                const dy = Math.round(mouse.y - lastPos.y)
                if (dx !== 0 || dy !== 0) {
                  shelfController.moveByFor(shelfWindow.shelfId, dx, dy)
                }
              }
            }
            onReleased: shelfController.endWindowDragFor(shelfWindow.shelfId)
            onCanceled: shelfController.endWindowDragFor(shelfWindow.shelfId)
          }

          ColumnLayout {
            anchors.centerIn: parent
            visible: !shelfWindow.showOnboarding
            spacing: 6

            Kirigami.Icon {
              Layout.alignment: Qt.AlignHCenter
              source: "document-import"
              width: 34
              height: 34
              color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : Kirigami.Theme.disabledTextColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: dropArea.containsDrag ? qsTr("Release to stage items") : qsTr("Drop files, images, or text here")
              font.weight: Font.Medium
              font.pixelSize: 12
              color: Kirigami.Theme.textColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: qsTr("Or paste from clipboard • Meta+Shift+D")
              font.pixelSize: 10
              color: Kirigami.Theme.disabledTextColor
            }

            RowLayout {
              Layout.alignment: Qt.AlignHCenter
              Layout.topMargin: 4
              spacing: 6

              QQC2.Button {
                text: qsTr("Add Files…")
                icon.name: "document-open"
                font.pixelSize: 11
                implicitHeight: 26
                flat: true
                onClicked: shelfWindow.actions.pickAndAddFiles()
              }

              QQC2.Button {
                text: qsTr("New Note")
                icon.name: "document-new"
                font.pixelSize: 11
                implicitHeight: 26
                flat: true
                onClicked: {
                  shelfWindow.renamingActive = false
                  shelfWindow.previewIndex = -1
                  shelfWindow.editingSnippetIndex = -1
                  shelfWindow.editingSnippetText = ""
                  shelfWindow.creatingNewSnippet = true
                }
              }
            }
          }

          // First-Run Onboarding Card (lazy-loaded only while shown)
          Loader {
            anchors.fill: parent
            active: shelfWindow.showOnboarding
            visible: active
            sourceComponent: Component {
              OnboardingCardOverlay { containsDrag: dropArea.containsDrag }
            }
          }
        }

        // Compact Stacked-Card Deck View
        ShelfDeckView {
          anchors.fill: parent
          visible: shelfWindow.model.count > 0 && !shelfWindow.expandedList && !shelfWindow.overlayActive
          host: shelfWindow
        }

        // Expandable Item List View (with optional Multi-Select Bar)
        ColumnLayout {
          anchors.fill: parent
          visible: shelfWindow.model.count > 0 && shelfWindow.expandedList && !shelfWindow.overlayActive
          spacing: 5

          Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 25
            visible: shelfWindow.model.selectedCount > 0
            radius: 6
            color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.16)
            border.width: 1
            border.color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.45)

            RowLayout {
              anchors.fill: parent
              anchors.leftMargin: 8
              anchors.rightMargin: 4
              spacing: 4

              QQC2.Label {
                Layout.fillWidth: true
                text: qsTr("%1 of %2 selected • actions apply to selection")
                  .arg(shelfWindow.model.selectedCount)
                  .arg(shelfWindow.model.count)
                font.pixelSize: 10
                font.weight: Font.DemiBold
                elide: Text.ElideRight
                color: Kirigami.Theme.textColor
              }

              QQC2.ToolButton {
                visible: shelfWindow.model.selectedCount < shelfWindow.model.count
                text: qsTr("All")
                flat: true
                font.pixelSize: 10
                implicitHeight: 20
                onClicked: shelfWindow.model.selectAll()
              }

              QQC2.ToolButton {
                icon.name: "window-close"
                display: QQC2.AbstractButton.IconOnly
                flat: true
                implicitWidth: 20
                implicitHeight: 20
                QQC2.ToolTip.visible: hovered
                QQC2.ToolTip.text: qsTr("Clear selection (Esc)")
                onClicked: shelfWindow.model.clearSelection()
              }
            }
          }

          QQC2.ScrollView {
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ListView {
              id: itemListView
              model: shelfWindow.model
              spacing: 5
              delegate: ItemDelegate {
                width: itemListView.width
                selected: model.selected || (shelfWindow.model.selectedCount === 0 && index === shelfWindow.selectedIndex)
                canShowInFolder: shelfWindow.actions.canShowInFolder(index)
                onClicked: function(rowIndex, modifiers) {
                  const ctrl = (modifiers & Qt.ControlModifier) !== 0
                  const shift = (modifiers & Qt.ShiftModifier) !== 0
                  if (ctrl) {
                    shelfWindow.model.toggleSelect(rowIndex)
                  } else if (shift) {
                    shelfWindow.model.selectRange(rowIndex)
                  } else {
                    shelfWindow.model.selectSingle(rowIndex)
                  }
                  shelfWindow.selectedIndex = rowIndex
                  card.forceActiveFocus()
                }
                onPreviewRequested: function(rowIndex) {
                  shelfWindow.openPreview(rowIndex)
                }
                onDragRequested: function(rowIndex) {
                  if (shelfWindow.model.isSelected(rowIndex) && shelfWindow.model.selectedCount > 1) {
                    shelfWindow.model.startDragSelected(shelfWindow.moveMode)
                  } else {
                    shelfWindow.model.startDragSingle(rowIndex, shelfWindow.moveMode)
                  }
                }
                onOpenRequested: function(rowIndex) { shelfWindow.actions.openItem(rowIndex) }
                onShowInFolderRequested: function(rowIndex) { shelfWindow.actions.showInFolder(rowIndex) }
                onCopyPathRequested: function(rowIndex) { shelfWindow.actions.copyItem(rowIndex) }
                onEditRequested: function(rowIndex) {
                  shelfWindow.creatingNewSnippet = false
                  shelfWindow.editingSnippetText = shelfWindow.model.rawTextAt(rowIndex)
                  shelfWindow.editingSnippetIndex = rowIndex
                }
                onImageActionRequested: function(rowIndex) {
                  imageToolsMenu.targetIndex = rowIndex
                  imageToolsMenu.popup()
                }
                onRemoveRequested: function(rowIndex) { shelfWindow.model.removeAt(rowIndex) }
              }
            }
          }
        }

        // Inline Text Snippet Editor (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.snippetEditorActive
          visible: active
          sourceComponent: Component {
            SnippetEditorOverlay { host: shelfWindow }
          }
        }

        // Inline Batch Rename Panel (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.renamingActive && !shelfWindow.actions.lanShareActive
          visible: active
          sourceComponent: Component {
            BatchRenameOverlay { host: shelfWindow }
          }
        }

        // Inline Temporary LAN Share (QR Code) Panel (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.actions.lanShareActive
          visible: active
          sourceComponent: Component {
            LanShareOverlay { host: shelfWindow }
          }
        }

        // Inline Quick Look Preview Panel (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.previewIndex >= 0 && !shelfWindow.actions.lanShareActive
          visible: active
          sourceComponent: Component {
            QuickLookOverlay { host: shelfWindow }
          }
        }

        // Translucent "Drop to add" overlay on non-empty shelves
        Rectangle {
          anchors.fill: parent
          visible: dropArea.containsDrag && shelfWindow.model.count > 0
          radius: 10
          z: 10
          color: Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.22)
          border.width: 2
          border.color: Kirigami.Theme.highlightColor

          ColumnLayout {
            anchors.centerIn: parent
            spacing: 4

            Kirigami.Icon {
              Layout.alignment: Qt.AlignHCenter
              source: "list-add"
              width: 28
              height: 28
              color: Kirigami.Theme.highlightColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: qsTr("Drop to add to shelf")
              font.weight: Font.DemiBold
              font.pixelSize: 12
              color: Kirigami.Theme.textColor
            }
          }
        }
      }

      // Toast Notification Banner
      Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 26
        visible: shelfWindow.toastText.length > 0
        radius: 6
        color: shelfWindow.toastIsError
          ? Qt.rgba(Kirigami.Theme.negativeTextColor.r, Kirigami.Theme.negativeTextColor.g, Kirigami.Theme.negativeTextColor.b, 0.22)
          : Qt.rgba(Kirigami.Theme.positiveTextColor.r, Kirigami.Theme.positiveTextColor.g, Kirigami.Theme.positiveTextColor.b, 0.22)

        RowLayout {
          anchors.fill: parent
          anchors.leftMargin: 8
          anchors.rightMargin: 4
          spacing: 6

          QQC2.Label {
            Layout.fillWidth: true
            verticalAlignment: Text.AlignVCenter
            text: shelfWindow.toastText
            font.pixelSize: 11
            elide: Text.ElideRight
            color: Kirigami.Theme.textColor
          }

          QQC2.ToolButton {
            visible: shelfWindow.toastCanUndo && shelfWindow.model.canUndo
            text: qsTr("Undo")
            flat: true
            font.pixelSize: 11
            font.bold: true
            implicitHeight: 22
            onClicked: {
              if (shelfWindow.model.undoLastRemoval()) {
                shelfWindow.toastCanUndo = false
                shelfWindow.toastText = qsTr("Restored")
                shelfWindow.toastIsError = false
                toastTimer.interval = 2200
                toastTimer.restart()
              }
            }
          }
        }
      }

      // Bottom Quick Action Bar
      ShelfActionBar {
        id: actionBar
        Layout.fillWidth: true
        Layout.preferredHeight: 38
        host: shelfWindow
        kdeConnectMenu: kdeConnectMenu
        moreToolsMenu: moreToolsMenu
      }
    }
  }

}
