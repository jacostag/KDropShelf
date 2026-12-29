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
        imageToolsMenu.popup(moreToolsBtn, 0, -imageToolsMenu.implicitHeight)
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
      onTriggered: customActionsMenu.popup(moreToolsBtn, 0, -customActionsMenu.implicitHeight)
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
      Item {
        Layout.fillWidth: true
        Layout.preferredHeight: 30

        MouseArea {
          id: dragHeaderArea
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
          onDoubleClicked: {
            shelfWindow.editingTitle = true
            titleEditField.text = shelfWindow.shelfTitle
            titleEditField.forceActiveFocus()
            titleEditField.selectAll()
          }
        }

        RowLayout {
          anchors.fill: parent
          spacing: 4

          Kirigami.Icon {
            source: "folder-drag-accept"
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
          }

          QQC2.Label {
            visible: !shelfWindow.editingTitle
            text: shelfWindow.model.count === 0
              ? shelfWindow.shelfTitle
              : qsTr("%1 • %2 (%3)").arg(shelfWindow.shelfTitle).arg(shelfWindow.model.count).arg(shelfWindow.model.formattedTotalSize)
            font.weight: Font.DemiBold
            font.pixelSize: 12
            color: Kirigami.Theme.textColor
            elide: Text.ElideRight
            Layout.fillWidth: true
          }

          QQC2.TextField {
            id: titleEditField
            visible: shelfWindow.editingTitle
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            font.pixelSize: 11
            topPadding: 2
            bottomPadding: 2
            onAccepted: {
              const trimmed = text.trim()
              if (trimmed.length > 0) {
                shelfWindow.shelfTitle = trimmed
                shelfController.setShelfTitle(shelfWindow.shelfId, trimmed)
              }
              shelfWindow.editingTitle = false
            }
            onActiveFocusChanged: {
              if (!activeFocus && shelfWindow.editingTitle) {
                const trimmed = text.trim()
                if (trimmed.length > 0) {
                  shelfWindow.shelfTitle = trimmed
                  shelfController.setShelfTitle(shelfWindow.shelfId, trimmed)
                }
                shelfWindow.editingTitle = false
              }
            }
            Keys.onEscapePressed: shelfWindow.editingTitle = false
          }

          QQC2.ToolButton {
            icon.name: "list-add"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("New floating shelf")
            onClicked: shelfController.createShelf("", shelfWindow.shelfId)
          }

          QQC2.ToolButton {
            icon.name: shelfWindow.effectivePinned ? "pin" : "window-pin"
            checkable: true
            checked: shelfWindow.effectivePinned
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: shelfWindow.effectivePinned ? qsTr("Unpin shelf") : qsTr("Pin shelf open")
            onToggled: {
              if (shelfWindow.isSecondary) {
                shelfWindow.localPinned = checked
                shelfController.setShelfPinned(shelfWindow.shelfId, checked)
              } else {
                appSettings.pinned = checked
              }
            }
          }

          QQC2.ToolButton {
            icon.name: shelfWindow.expandedList ? "view-grid" : "view-list-details"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            focusPolicy: Qt.NoFocus
            implicitWidth: 24
            implicitHeight: 24
            enabled: shelfWindow.model.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: shelfWindow.expandedList ? qsTr("Stacked deck view") : qsTr("Expand item list")
            onClicked: {
              shelfWindow.expandedList = !shelfWindow.expandedList
              card.forceActiveFocus()
            }
          }

          QQC2.ToolButton {
            icon.name: "configure"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Settings")
            onClicked: shelfController.openSettings()
          }

          QQC2.ToolButton {
            icon.name: "window-close"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: shelfWindow.isSecondary ? qsTr("Close temporary shelf") : qsTr("Hide shelf")
            onClicked: shelfController.closeShelf(shelfWindow.shelfId)
          }
        }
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
            sourceComponent: onboardingCardComponent
          }
        }

        // Compact Stacked-Card Deck View
        Rectangle {
          id: deckCard
          anchors.fill: parent
          visible: shelfWindow.model.count > 0 && !shelfWindow.expandedList && !shelfWindow.overlayActive
          radius: 10
          color: deckMouse.containsMouse
            ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.12)
            : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
          border.width: 1
          border.color: deckMouse.containsMouse ? Kirigami.Theme.highlightColor : shelfWindow.borderColor

          MouseArea {
            id: deckMouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.OpenHandCursor

            property real pressX: 0
            property real pressY: 0
            property bool dragStarted: false

            onPressed: function(mouse) {
              pressX = mouse.x
              pressY = mouse.y
              dragStarted = false
            }

            onPositionChanged: function(mouse) {
              if (pressed && !dragStarted) {
                const dx = mouse.x - pressX
                const dy = mouse.y - pressY
                if ((dx * dx + dy * dy) > 64) {
                  dragStarted = true
                  shelfWindow.model.startDragAll(shelfWindow.moveMode)
                }
              }
            }

            onReleased: {
              if (!dragStarted) {
                shelfWindow.expandedList = true
              }
            }
          }

          ColumnLayout {
            anchors.centerIn: parent
            spacing: 8

            Item {
              Layout.alignment: Qt.AlignHCenter
              Layout.preferredWidth: 118
              Layout.preferredHeight: 70

              Repeater {
                model: Math.min(3, shelfWindow.model.count)
                delegate: Rectangle {
                  required property int index
                  readonly property int cardCount: Math.min(3, shelfWindow.model.count)
                  readonly property int itemIdx: (cardCount - 1) - index
                  readonly property var itemInfo: {
                    const _rev = shelfWindow.model.count
                    return shelfWindow.model.itemInfoAt(itemIdx)
                  }
                  width: 58
                  height: 58
                  radius: 10
                  clip: true
                  x: 28 + (index - (cardCount - 1) / 2.0) * 16
                  y: 6 + (cardCount - 1 - index) * 2
                  rotation: (index - (cardCount - 1) / 2.0) * 8
                  color: Kirigami.Theme.backgroundColor
                  border.width: 1
                  border.color: shelfWindow.borderColor

                  Image {
                    anchors.fill: parent
                    anchors.margins: 2
                    visible: Boolean(parent.itemInfo && parent.itemInfo.hasThumbnail)
                    source: visible ? parent.itemInfo.thumbnailUrl : ""
                    sourceSize.width: 64
                    sourceSize.height: 64
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    cache: false
                  }

                  Kirigami.Icon {
                    anchors.centerIn: parent
                    width: 30
                    height: 30
                    visible: !(parent.itemInfo && parent.itemInfo.hasThumbnail)
                    source: (parent.itemInfo && parent.itemInfo.iconName) ? parent.itemInfo.iconName : "folder-drag-accept"
                  }
                }
              }

              Rectangle {
                anchors.right: parent.right
                anchors.top: parent.top
                visible: shelfWindow.model.count > 1
                width: 24
                height: 24
                radius: 12
                color: Kirigami.Theme.highlightColor

                QQC2.Label {
                  anchors.centerIn: parent
                  text: shelfWindow.model.count
                  font.pixelSize: 11
                  font.bold: true
                  color: Kirigami.Theme.highlightedTextColor
                }
              }
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              Layout.maximumWidth: deckCard.width - 28
              elide: Text.ElideMiddle
              readonly property var firstInfo: {
                const _rev = shelfWindow.model.count
                return shelfWindow.model.count === 1 ? shelfWindow.model.itemInfoAt(0) : null
              }
              text: shelfWindow.model.count === 1
                ? ((firstInfo && firstInfo.name) ? firstInfo.name : qsTr("1 staged item"))
                : qsTr("Drag out all %1 items").arg(shelfWindow.model.count)
              font.weight: Font.DemiBold
              font.pixelSize: 13
              color: Kirigami.Theme.textColor
            }

            QQC2.Label {
              Layout.alignment: Qt.AlignHCenter
              text: qsTr("Drag to move out • Click to inspect")
              font.pixelSize: 10
              color: Kirigami.Theme.disabledTextColor
            }
          }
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
          sourceComponent: snippetEditorComponent
        }

        // Inline Batch Rename Panel (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.renamingActive && !shelfWindow.actions.lanShareActive
          visible: active
          sourceComponent: batchRenameComponent
        }

        // Inline Temporary LAN Share (QR Code) Panel (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.actions.lanShareActive
          visible: active
          sourceComponent: lanShareComponent
        }

        // Inline Quick Look Preview Panel (lazy-loaded)
        Loader {
          anchors.fill: parent
          active: shelfWindow.previewIndex >= 0 && !shelfWindow.actions.lanShareActive
          visible: active
          sourceComponent: quickLookComponent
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
      Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: 38
        radius: 9
        color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.06)
        border.width: 1
        border.color: shelfWindow.borderColor

        RowLayout {
          anchors.fill: parent
          anchors.leftMargin: 6
          anchors.rightMargin: 6
          spacing: 4

          QQC2.ToolButton {
            icon.name: "archive-insert"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfWindow.model.count > 0 && !shelfWindow.actions.busy
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Compress as %1").arg(appSettings.defaultArchiveFormat)
            onClicked: shelfWindow.actions.createArchive()
          }

          QQC2.BusyIndicator {
            visible: shelfWindow.actions.busy
            running: shelfWindow.actions.busy
            Layout.preferredWidth: 18
            Layout.preferredHeight: 18
          }

          QQC2.ToolButton {
            icon.name: "edit-copy"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfWindow.model.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Copy paths (%1)").arg(appSettings.pathCopyFormat)
            onClicked: shelfWindow.actions.copyPaths()
          }

          QQC2.ToolButton {
            icon.name: "edit-paste"
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Paste from clipboard")
            onClicked: shelfWindow.actions.pasteClipboard()
          }

          QQC2.ToolButton {
            id: kdeConnectBtn
            icon.name: "document-share"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfWindow.model.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: appSettings.kdeConnectMode === "auto-first"
              ? qsTr("Send to first KDE Connect device (Right-click for menu & LAN QR)")
              : qsTr("Share (KDE Connect, LAN QR)")
            onClicked: {
              if (appSettings.kdeConnectMode === "auto-first" && !shelfWindow.actions.lanShareActive) {
                shelfWindow.actions.shareViaKdeConnect()
              } else {
                shelfWindow.actions.refreshKdeConnectDevices()
                kdeConnectMenu.popup(kdeConnectBtn, 0, -kdeConnectMenu.implicitHeight)
              }
            }

            MouseArea {
              anchors.fill: parent
              acceptedButtons: Qt.RightButton
              onClicked: {
                shelfWindow.actions.refreshKdeConnectDevices()
                kdeConnectMenu.popup(kdeConnectBtn, 0, -kdeConnectMenu.implicitHeight)
              }
            }
          }

          QQC2.ToolButton {
            id: moreToolsBtn
            icon.name: "overflow-menu"
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("More tools (Image Tools, Batch Rename, New Note, Custom Actions)")
            onClicked: moreToolsMenu.popup(moreToolsBtn, 0, -moreToolsMenu.implicitHeight)
          }

          Item { Layout.fillWidth: true }

          Rectangle {
            radius: 6
            implicitHeight: 24
            implicitWidth: modePillLabel.implicitWidth + 16
            color: shelfWindow.moveMode
              ? Qt.rgba(Kirigami.Theme.highlightColor.r, Kirigami.Theme.highlightColor.g, Kirigami.Theme.highlightColor.b, 0.22)
              : Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.08)
            border.width: 1
            border.color: shelfWindow.moveMode ? Kirigami.Theme.highlightColor : shelfWindow.borderColor

            QQC2.Label {
              id: modePillLabel
              anchors.centerIn: parent
              text: shelfWindow.moveMode ? qsTr("Move") : qsTr("Copy")
              font.pixelSize: 10
              font.weight: Font.DemiBold
              color: shelfWindow.moveMode ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
            }

            MouseArea {
              id: modePillMouse
              anchors.fill: parent
              hoverEnabled: true
              cursorShape: Qt.PointingHandCursor
              onClicked: appSettings.defaultDragAction = shelfWindow.moveMode ? "copy" : "move"
              QQC2.ToolTip.visible: containsMouse
              QQC2.ToolTip.text: shelfWindow.moveMode
                ? qsTr("Drag-out mode: Move (hold Shift to Copy)")
                : qsTr("Drag-out mode: Copy (hold Shift to Move)")
            }
          }

          QQC2.ToolButton {
            icon.name: "edit-clear-all"
            display: QQC2.AbstractButton.IconOnly
            enabled: shelfWindow.model.count > 0
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Clear shelf")
            onClicked: shelfWindow.model.clear()
          }
        }
      }
    }
  }

  Component {
    id: onboardingCardComponent

    ColumnLayout {
      anchors.fill: parent
      anchors.margins: 10
      spacing: 5

      QQC2.Label {
        Layout.fillWidth: true
        text: dropArea.containsDrag ? qsTr("Release to stage your first items") : qsTr("Welcome to KDropShelf")
        font.weight: Font.DemiBold
        font.pixelSize: 13
        color: dropArea.containsDrag ? Kirigami.Theme.highlightColor : Kirigami.Theme.textColor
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
  }

  Component {
    id: snippetEditorComponent

    Rectangle {
      radius: 10
      color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
      border.width: 1
      border.color: shelfWindow.borderColor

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
            text: shelfWindow.editingSnippetText
            placeholderText: shelfWindow.creatingNewSnippet ? qsTr("Write a note or snippet…") : ""
            wrapMode: TextEdit.Wrap
            font.pixelSize: 12
            selectByMouse: true
            Component.onCompleted: forceActiveFocus()
            Keys.onEscapePressed: {
              shelfWindow.editingSnippetIndex = -1
              shelfWindow.creatingNewSnippet = false
            }
            Keys.onReturnPressed: function(event) {
              if (event.modifiers & Qt.ControlModifier) {
                if (shelfWindow.creatingNewSnippet) {
                  if (shelfWindow.model.addText(snippetEditorArea.text)) {
                    shelfWindow.creatingNewSnippet = false
                  }
                } else if (shelfWindow.model.updateTextAt(shelfWindow.editingSnippetIndex, snippetEditorArea.text)) {
                  shelfWindow.editingSnippetIndex = -1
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
              if (shelfWindow.creatingNewSnippet) {
                if (shelfWindow.model.addText(snippetEditorArea.text)) {
                  shelfWindow.creatingNewSnippet = false
                }
              } else if (shelfWindow.model.updateTextAt(shelfWindow.editingSnippetIndex, snippetEditorArea.text)) {
                shelfWindow.editingSnippetIndex = -1
              }
            }
          }

          QQC2.Button {
            text: qsTr(".txt")
            icon.name: "document-save"
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Save snippet as .txt file")
            onClicked: {
              if (shelfWindow.creatingNewSnippet) {
                if (shelfWindow.model.addText(snippetEditorArea.text)) {
                  shelfWindow.actions.saveTextItemAsFile(shelfWindow.model.count - 1, "txt", snippetEditorArea.text)
                  shelfWindow.creatingNewSnippet = false
                }
              } else {
                shelfWindow.actions.saveTextItemAsFile(shelfWindow.editingSnippetIndex, "txt", snippetEditorArea.text)
                shelfWindow.editingSnippetIndex = -1
              }
            }
          }

          QQC2.Button {
            text: qsTr(".md")
            icon.name: "document-save-as"
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Save snippet as .md file")
            onClicked: {
              if (shelfWindow.creatingNewSnippet) {
                if (shelfWindow.model.addText(snippetEditorArea.text)) {
                  shelfWindow.actions.saveTextItemAsFile(shelfWindow.model.count - 1, "md", snippetEditorArea.text)
                  shelfWindow.creatingNewSnippet = false
                }
              } else {
                shelfWindow.actions.saveTextItemAsFile(shelfWindow.editingSnippetIndex, "md", snippetEditorArea.text)
                shelfWindow.editingSnippetIndex = -1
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
              shelfWindow.editingSnippetIndex = -1
              shelfWindow.creatingNewSnippet = false
            }
          }
        }
      }
    }
  }

  Component {
    id: batchRenameComponent

    Rectangle {
      radius: 10
      color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
      border.width: 1
      border.color: shelfWindow.borderColor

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
          text: shelfWindow.actions.previewBatchRename(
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
              shelfWindow.actions.batchRename(
                renamePrefixField.text,
                renameSuffixField.text,
                renameSeqCheck.checked,
                renameNormCheck.checked
              )
              shelfWindow.renamingActive = false
            }
          }

          Item { Layout.fillWidth: true }

          QQC2.ToolButton {
            icon.name: "dialog-cancel"
            display: QQC2.AbstractButton.IconOnly
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Cancel")
            onClicked: shelfWindow.renamingActive = false
          }
        }
      }
    }
  }

  Component {
    id: lanShareComponent

    Rectangle {
      radius: 10
      color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
      border.width: 1
      border.color: Kirigami.Theme.highlightColor

      ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6

        QQC2.Label {
          Layout.alignment: Qt.AlignHCenter
          text: qsTr("Scan QR on Wi-Fi to Download")
          font.weight: Font.DemiBold
          font.pixelSize: 12
          color: Kirigami.Theme.textColor
        }

        Image {
          Layout.alignment: Qt.AlignHCenter
          Layout.preferredWidth: 146
          Layout.preferredHeight: 146
          source: shelfWindow.actions.lanShareQrDataUrl
          fillMode: Image.PreserveAspectFit
          smooth: false
          cache: false
        }

        QQC2.Label {
          Layout.fillWidth: true
          horizontalAlignment: Text.AlignHCenter
          text: shelfWindow.actions.lanShareUrl
          font.pixelSize: 10
          elide: Text.ElideMiddle
          color: Kirigami.Theme.disabledTextColor
        }

        RowLayout {
          Layout.fillWidth: true
          spacing: 6

          QQC2.Button {
            Layout.fillWidth: true
            text: qsTr("Copy URL")
            icon.name: "edit-copy"
            onClicked: shelfWindow.actions.copyLanShareUrl()
          }

          QQC2.Button {
            Layout.fillWidth: true
            text: qsTr("Stop Share")
            icon.name: "media-playback-stop"
            onClicked: shelfWindow.actions.stopLanShare()
          }
        }
      }
    }
  }

  Component {
    id: quickLookComponent

    Rectangle {
      radius: 10
      color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.05)
      border.width: 1
      border.color: Kirigami.Theme.highlightColor

      ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 6

        RowLayout {
          Layout.fillWidth: true
          spacing: 4

          QQC2.Label {
            Layout.fillWidth: true
            text: shelfWindow.previewData.title || ""
            font.weight: Font.DemiBold
            font.pixelSize: 12
            elide: Text.ElideMiddle
            color: Kirigami.Theme.textColor
          }

          QQC2.Label {
            visible: shelfWindow.model.count > 1
            text: qsTr("%1/%2").arg(shelfWindow.previewIndex + 1).arg(shelfWindow.model.count)
            font.pixelSize: 10
            color: Kirigami.Theme.disabledTextColor
          }

          QQC2.ToolButton {
            visible: shelfWindow.model.count > 1
            enabled: shelfWindow.previewIndex > 0
            icon.name: "go-previous"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            onClicked: shelfWindow.openPreview(shelfWindow.previewIndex - 1)
          }

          QQC2.ToolButton {
            visible: shelfWindow.model.count > 1
            enabled: shelfWindow.previewIndex < shelfWindow.model.count - 1
            icon.name: "go-next"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            onClicked: shelfWindow.openPreview(shelfWindow.previewIndex + 1)
          }

          QQC2.ToolButton {
            icon.name: "document-open"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Open / Copy")
            onClicked: shelfWindow.actions.openItem(shelfWindow.previewIndex)
          }

          QQC2.ToolButton {
            icon.name: "window-close"
            display: QQC2.AbstractButton.IconOnly
            flat: true
            implicitWidth: 24
            implicitHeight: 24
            QQC2.ToolTip.visible: hovered
            QQC2.ToolTip.text: qsTr("Close preview (Space / Esc)")
            onClicked: {
              shelfWindow.previewIndex = -1
              shelfWindow.previewData = ({})
            }
          }
        }

        // Image or PDF Page 1 preview
        Rectangle {
          Layout.fillWidth: true
          Layout.fillHeight: true
          visible: shelfWindow.previewData.mode === "image"
          radius: 8
          clip: true
          color: Qt.rgba(0, 0, 0, 0.25)

          Image {
            anchors.fill: parent
            anchors.margins: 4
            source: shelfWindow.previewData.imageSource || ""
            sourceSize.width: 640
            sourceSize.height: 640
            fillMode: Image.PreserveAspectFit
            asynchronous: true
            cache: false
          }
        }

        // Text / Code snippet preview
        QQC2.ScrollView {
          Layout.fillWidth: true
          Layout.fillHeight: true
          visible: shelfWindow.previewData.mode === "text"
          clip: true

          QQC2.TextArea {
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.Wrap
            font.pixelSize: 11
            text: shelfWindow.previewData.textContent || ""
          }
        }

        // Generic file / folder / URL metadata card
        ColumnLayout {
          Layout.fillWidth: true
          Layout.fillHeight: true
          visible: shelfWindow.previewData.mode === "meta"
          spacing: 8

          Item { Layout.fillHeight: true }

          Kirigami.Icon {
            Layout.alignment: Qt.AlignHCenter
            source: shelfWindow.previewData.iconName || "application-octet-stream"
            width: 48
            height: 48
          }

          QQC2.Label {
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            text: shelfWindow.previewData.detail || ""
            font.pixelSize: 10
            wrapMode: Text.WrapAnywhere
            maximumLineCount: 3
            elide: Text.ElideMiddle
            color: Kirigami.Theme.disabledTextColor
          }

          Item { Layout.fillHeight: true }
        }

        QQC2.Label {
          Layout.fillWidth: true
          text: shelfWindow.previewData.subtitle || ""
          font.pixelSize: 10
          elide: Text.ElideRight
          color: Kirigami.Theme.disabledTextColor
        }
      }
    }
  }
}
