import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Layouts
import org.kde.kirigami as Kirigami

Kirigami.ApplicationWindow {
  id: settingsWindow

  title: qsTr("KDropShelf Settings")
  width: 620
  height: 580
  minimumWidth: 520
  minimumHeight: 460
  visible: false

  onVisibleChanged: {
    if (visible) {
      appSettings.refreshAutostartState()
    }
  }

  Component.onDestruction: {
    updateChecker.reset()
  }

  Connections {
    target: updateChecker
    function onStateChanged() {
      updateStatusBanner.visible = updateChecker.statusMessage.length > 0
    }
  }

  pageStack.initialPage: Kirigami.Page {
    title: qsTr("Preferences")
    padding: 0

    actions: [
      Kirigami.Action {
        text: qsTr("Reset Defaults")
        icon.name: "edit-undo"
        onTriggered: appSettings.resetDefaults()
      }
    ]

    header: QQC2.TabBar {
      id: settingsTabs
      width: parent.width

      QQC2.TabButton {
        text: qsTr("General & Shelf")
        icon.name: "configure"
      }

      QQC2.TabButton {
        text: qsTr("Triggers")
        icon.name: "preferences-desktop-gestures-screenedges"
      }

      QQC2.TabButton {
        text: qsTr("Quick Actions")
        icon.name: "archive-insert"
      }

      QQC2.TabButton {
        text: qsTr("Custom Actions")
        icon.name: "utilities-terminal"
      }
    }

    StackLayout {
      anchors.fill: parent
      currentIndex: settingsTabs.currentIndex

      // Tab 0: General & Shelf
      QQC2.ScrollView {
        id: generalTab
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        Kirigami.FormLayout {
          width: generalTab.availableWidth
          anchors.margins: Kirigami.Units.largeSpacing

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("General")
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Autostart:")
            text: qsTr("Start KDropShelf automatically at login")
            checked: appSettings.autostart
            onToggled: appSettings.autostart = checked
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("IPC:")
            text: qsTr("Enable D-Bus IPC and CLI control")
            checked: appSettings.enableIpc
            onToggled: appSettings.enableIpc = checked
          }

          Kirigami.InlineMessage {
            Layout.fillWidth: true
            type: Kirigami.MessageType.Warning
            visible: !appSettings.enableIpc
            text: qsTr("Disabling IPC unregisters the org.kde.kdropshelf D-Bus service. KWin cursor-shake/tracking triggers, the Plasma widget, and CLI commands will stop working until IPC is re-enabled.")
          }

          RowLayout {
            Kirigami.FormData.label: qsTr("Updates:")
            spacing: 8

            QQC2.Label {
              text: qsTr("v%1").arg(updateChecker.currentVersion)
              color: Kirigami.Theme.disabledTextColor
            }

            QQC2.Button {
              text: updateChecker.checking ? qsTr("Checking…") : qsTr("Check Now")
              icon.name: "view-refresh"
              enabled: !updateChecker.checking
              onClicked: updateChecker.checkNow()
            }

            QQC2.Button {
              visible: updateChecker.updateAvailable
              highlighted: true
              text: qsTr("Open v%1 Release").arg(updateChecker.latestVersion)
              icon.name: "download"
              onClicked: updateChecker.openLatestRelease()
            }
          }

          Kirigami.InlineMessage {
            id: updateStatusBanner
            Layout.fillWidth: true
            visible: false
            text: updateChecker.statusMessage
            type: updateChecker.statusKind === "error"
              ? Kirigami.MessageType.Error
              : (updateChecker.statusKind === "positive"
                ? Kirigami.MessageType.Positive
                : Kirigami.MessageType.Information)
            showCloseButton: true
            onVisibleChanged: {
              if (!visible && updateChecker.statusMessage.length > 0) {
                updateChecker.dismissStatus()
              }
            }
          }

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Shelf Behavior & Appearance")
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Placement:")
            text: qsTr("Always appear next to mouse cursor")
            checked: appSettings.spawnNearCursor
            onToggled: appSettings.spawnNearCursor = checked
          }

          QQC2.ComboBox {
            Kirigami.FormData.label: qsTr("Default drag-out mode:")
            model: [
              { text: qsTr("Copy files (hold Shift to Move)"), value: "copy" },
              { text: qsTr("Move files (hold Shift to Copy)"), value: "move" }
            ]
            textRole: "text"
            valueRole: "value"
            currentIndex: Math.max(0, indexOfValue(appSettings.defaultDragAction))
            onActivated: appSettings.defaultDragAction = currentValue
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Auto-clear:")
            text: qsTr("Remove staged items automatically after dragging out")
            checked: appSettings.autoClearAfterDragOut
            onToggled: appSettings.autoClearAfterDragOut = checked
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Auto-hide:")
            text: qsTr("Hide shelf automatically after dragging items out")
            checked: appSettings.autoHideAfterDragOut
            onToggled: appSettings.autoHideAfterDragOut = checked
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Session persistence:")
            text: qsTr("Restore shelves and staged items across restarts")
            checked: appSettings.persistSession
            onToggled: appSettings.persistSession = checked
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("KWin blur-behind:")
            text: qsTr("Enable frosted translucent background")
            checked: appSettings.enableBlur
            onToggled: appSettings.enableBlur = checked
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Pin shelf:")
            text: qsTr("Keep shelf pinned open")
            checked: appSettings.pinned
            onToggled: appSettings.pinned = checked
          }
        }
      }

      // Tab 1: Triggers
      QQC2.ScrollView {
        id: triggersTab
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        Kirigami.FormLayout {
          width: triggersTab.availableWidth
          anchors.margins: Kirigami.Units.largeSpacing

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Shortcuts & Clipboard")
          }

          RowLayout {
            Kirigami.FormData.label: qsTr("Global shortcut:")
            spacing: 8

            QQC2.CheckBox {
              text: qsTr("Enable (Meta+Shift+D toggle, Meta+Shift+V paste)")
              checked: appSettings.enableGlobalShortcut
              onToggled: appSettings.enableGlobalShortcut = checked
            }

            QQC2.Button {
              text: qsTr("Configure in Plasma...")
              icon.name: "configure-shortcuts"
              onClicked: appSettings.openGlobalShortcutsKcm()
            }
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Clipboard watch:")
            text: qsTr("Auto-stage and summon shelf when copying to clipboard")
            checked: appSettings.autoSummonOnClipboard
            onToggled: appSettings.autoSummonOnClipboard = checked
          }

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Cursor Shake (KWin 6)")
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Cursor shake:")
            text: qsTr("Summon shelf when shaking cursor rapidly")
            checked: appSettings.enableCursorShake
            onToggled: appSettings.enableCursorShake = checked
          }

          RowLayout {
            Kirigami.FormData.label: qsTr("Shake reversals:")
            enabled: appSettings.enableCursorShake
            spacing: 8

            QQC2.SpinBox {
              from: 2
              to: 10
              value: appSettings.shakeReversals
              onValueModified: appSettings.shakeReversals = value
            }

            QQC2.Label {
              text: qsTr("within %1 ms").arg(appSettings.shakeWindowMs)
              color: Kirigami.Theme.disabledTextColor
            }
          }

          QQC2.SpinBox {
            Kirigami.FormData.label: qsTr("Shake time window (ms):")
            enabled: appSettings.enableCursorShake
            from: 150
            to: 1500
            stepSize: 20
            value: appSettings.shakeWindowMs
            onValueModified: appSettings.shakeWindowMs = value
          }

          QQC2.SpinBox {
            Kirigami.FormData.label: qsTr("Shake min travel (px):")
            enabled: appSettings.enableCursorShake
            from: 15
            to: 300
            stepSize: 5
            value: appSettings.shakeMinDistancePx
            onValueModified: appSettings.shakeMinDistancePx = value
          }

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Screen-Edge Hot-Strip")
          }

          QQC2.CheckBox {
            Kirigami.FormData.label: qsTr("Hot-strip:")
            text: qsTr("Reveal shelf when dragging files to screen edge")
            checked: appSettings.enableEdgeZone
            onToggled: appSettings.enableEdgeZone = checked
          }

          QQC2.ComboBox {
            Kirigami.FormData.label: qsTr("Edge anchor:")
            enabled: appSettings.enableEdgeZone
            model: [
              { text: qsTr("Right edge"), value: "right" },
              { text: qsTr("Left edge"), value: "left" },
              { text: qsTr("Top edge"), value: "top" }
            ]
            textRole: "text"
            valueRole: "value"
            currentIndex: Math.max(0, indexOfValue(appSettings.edgeAnchor))
            onActivated: appSettings.edgeAnchor = currentValue
          }

          QQC2.SpinBox {
            Kirigami.FormData.label: qsTr("Edge strip width (px):")
            enabled: appSettings.enableEdgeZone
            from: 4
            to: 32
            value: appSettings.edgeStripWidthPx
            onValueModified: appSettings.edgeStripWidthPx = value
          }

          QQC2.SpinBox {
            Kirigami.FormData.label: qsTr("Edge hover dwell (ms):")
            enabled: appSettings.enableEdgeZone
            from: 50
            to: 1500
            stepSize: 20
            value: appSettings.edgeHoverDwellMs
            onValueModified: appSettings.edgeHoverDwellMs = value
          }
        }
      }

      // Tab 2: Quick Actions
      QQC2.ScrollView {
        id: quickActionsTab
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        Kirigami.FormLayout {
          width: quickActionsTab.availableWidth
          anchors.margins: Kirigami.Units.largeSpacing

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Archive & Paths")
          }

          QQC2.ComboBox {
            Kirigami.FormData.label: qsTr("Archive format:")
            model: [
              { text: qsTr("Zstandard tarball (.tar.zst)"), value: "tar.zst" },
              { text: qsTr("ZIP archive (.zip)"), value: "zip" }
            ]
            textRole: "text"
            valueRole: "value"
            currentIndex: Math.max(0, indexOfValue(appSettings.defaultArchiveFormat))
            onActivated: appSettings.defaultArchiveFormat = currentValue
          }

          QQC2.SpinBox {
            Kirigami.FormData.label: qsTr("Zstd compression level:")
            enabled: appSettings.defaultArchiveFormat === "tar.zst"
            from: 1
            to: 19
            value: appSettings.zstdCompressionLevel
            onValueModified: appSettings.zstdCompressionLevel = value
          }

          QQC2.TextField {
            Kirigami.FormData.label: qsTr("Archive output folder:")
            Layout.fillWidth: true
            text: appSettings.archiveOutputDir
            onEditingFinished: appSettings.archiveOutputDir = text
          }

          QQC2.ComboBox {
            Kirigami.FormData.label: qsTr("Copy paths format:")
            model: [
              { text: qsTr("Newline-separated"), value: "newline" },
              { text: qsTr("Shell-quoted (space-separated)"), value: "quoted" },
              { text: qsTr("file:// URI list"), value: "uri" }
            ]
            textRole: "text"
            valueRole: "value"
            currentIndex: Math.max(0, indexOfValue(appSettings.pathCopyFormat))
            onActivated: appSettings.pathCopyFormat = currentValue
          }

          Kirigami.Separator {
            Kirigami.FormData.isSection: true
            Kirigami.FormData.label: qsTr("Sharing")
          }

          QQC2.ComboBox {
            Kirigami.FormData.label: qsTr("KDE Connect sharing:")
            model: [
              { text: qsTr("Show device picker menu"), value: "picker" },
              { text: qsTr("Auto-send to first reachable device"), value: "auto-first" }
            ]
            textRole: "text"
            valueRole: "value"
            currentIndex: Math.max(0, indexOfValue(appSettings.kdeConnectMode))
            onActivated: appSettings.kdeConnectMode = currentValue
          }
        }
      }

      // Tab 3: Custom Actions
      QQC2.ScrollView {
        id: customActionsTab
        Layout.fillWidth: true
        Layout.fillHeight: true
        contentWidth: availableWidth
        clip: true

        ColumnLayout {
          width: customActionsTab.availableWidth - Kirigami.Units.largeSpacing * 2
          x: Kirigami.Units.largeSpacing
          y: Kirigami.Units.largeSpacing
          spacing: 10

          QQC2.Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 11
            color: Kirigami.Theme.disabledTextColor
            text: qsTr("Each custom action is stored as JSON in ~/.config/kdropshelf/actions/ (hot-reloaded). Use %F/%f (escaped) or $KDROPSHELF_FILES / $KDROPSHELF_FILE.")
          }

          Repeater {
            model: appSettings.customActions

            delegate: Rectangle {
              required property var modelData
              required property int index
              property bool showTest: false
              property var testResult: null

              Layout.fillWidth: true
              implicitHeight: actionCardCol.implicitHeight + 16
              radius: 6
              color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.04)
              border.width: 1
              border.color: Qt.rgba(Kirigami.Theme.textColor.r, Kirigami.Theme.textColor.g, Kirigami.Theme.textColor.b, 0.14)

              readonly property var iconChoices: [
                "utilities-terminal", "cloud-upload", "image-x-generic",
                "document-edit", "security-high", "archive-insert",
                "edit-copy", "system-file-manager", "globe", "code-context"
              ]
              readonly property var behaviorChoices: [
                { label: qsTr("Auto (copy URLs, toast text)"), value: "auto" },
                { label: qsTr("Copy stdout"), value: "copy" },
                { label: qsTr("Notify stdout"), value: "notify" },
                { label: qsTr("None (completion toast)"), value: "none" }
              ]

              function saveCard() {
                appSettings.updateCustomAction(
                  index,
                  actionNameField.text,
                  actionCmdField.text,
                  actionEnabledBox.checked,
                  iconCombo.currentText,
                  actionRegexField.text,
                  behaviorChoices[Math.max(0, behaviorCombo.currentIndex)].value,
                  true
                )
              }

              ColumnLayout {
                id: actionCardCol
                anchors.fill: parent
                anchors.margins: 8
                spacing: 6

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 6

                  QQC2.CheckBox {
                    id: actionEnabledBox
                    checked: modelData.enabled
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: qsTr("Enable this custom action")
                    onToggled: appSettings.setCustomActionEnabled(index, checked)
                  }

                  QQC2.TextField {
                    id: actionNameField
                    Layout.fillWidth: true
                    text: modelData.name
                    placeholderText: qsTr("Action name (e.g. Upload to 0x0.st)")
                    onEditingFinished: saveCard()
                  }

                  QQC2.ToolButton {
                    icon.name: "run-build"
                    display: QQC2.AbstractButton.IconOnly
                    checkable: true
                    checked: showTest
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: qsTr("Test regex & command")
                    onClicked: showTest = !showTest
                  }

                  QQC2.ToolButton {
                    icon.name: "edit-delete"
                    display: QQC2.AbstractButton.IconOnly
                    QQC2.ToolTip.visible: hovered
                    QQC2.ToolTip.text: qsTr("Remove custom action")
                    onClicked: appSettings.removeCustomAction(index)
                  }
                }

                QQC2.TextField {
                  id: actionCmdField
                  Layout.fillWidth: true
                  text: modelData.command
                  font.family: "monospace"
                  placeholderText: qsTr("Shell command (e.g. curl -sF file=@%f https://0x0.st)")
                  onEditingFinished: saveCard()
                }

                RowLayout {
                  Layout.fillWidth: true
                  spacing: 6

                  QQC2.ComboBox {
                    id: iconCombo
                    Layout.preferredWidth: 165
                    model: iconChoices
                    currentIndex: Math.max(0, iconChoices.indexOf(modelData.iconKey || "utilities-terminal"))
                    onActivated: saveCard()
                  }

                  QQC2.ComboBox {
                    id: behaviorCombo
                    Layout.preferredWidth: 195
                    textRole: "label"
                    model: behaviorChoices
                    currentIndex: {
                      const b = modelData.outputBehavior || "auto"
                      for (let i = 0; i < behaviorChoices.length; ++i) {
                        if (behaviorChoices[i].value === b) return i
                      }
                      return 0
                    }
                    onActivated: saveCard()
                  }

                  QQC2.TextField {
                    id: actionRegexField
                    Layout.fillWidth: true
                    text: modelData.matchRegex || ""
                    font.family: "monospace"
                    placeholderText: qsTr("Optional regex (name / MIME)")
                    onEditingFinished: saveCard()
                  }
                }

                RowLayout {
                  visible: showTest
                  Layout.fillWidth: true
                  spacing: 6

                  QQC2.TextField {
                    id: samplePathField
                    Layout.fillWidth: true
                    placeholderText: qsTr("Sample path (e.g. /tmp/photo.png)")
                    text: "/tmp/sample.txt"
                  }

                  QQC2.Button {
                    text: qsTr("Test")
                    icon.name: "media-playback-start"
                    onClicked: testResult = actionEngine.testCustomAction(actionRegexField.text, actionCmdField.text, samplePathField.text)
                  }
                }

                QQC2.Label {
                  visible: showTest && testResult !== null
                  Layout.fillWidth: true
                  wrapMode: Text.WordWrap
                  font.family: "monospace"
                  font.pixelSize: 11
                  color: (testResult && testResult.ok && testResult.regexValid) ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.negativeTextColor
                  text: {
                    if (!testResult) return ""
                    if (!testResult.regexValid) return qsTr("Invalid regex")
                    const m = testResult.regexMatched ? qsTr("matched") : qsTr("no match")
                    const body = testResult.ok ? (testResult.stdout || qsTr("(empty stdout)")) : (testResult.stderr || qsTr("failed"))
                    return qsTr("Regex: %1 | %2").arg(m, body)
                  }
                }
              }
            }
          }

          RowLayout {
            Layout.fillWidth: true
            spacing: 8

            QQC2.Button {
              text: qsTr("Add Custom Action")
              icon.name: "list-add"
              onClicked: appSettings.addCustomAction("", "", true)
            }

            QQC2.Button {
              text: qsTr("Open Folder")
              icon.name: "folder-open"
              onClicked: appSettings.openCustomActionsDir()
            }
          }

          Item {
            Layout.preferredHeight: Kirigami.Units.largeSpacing
          }
        }
      }
    }
  }
}
