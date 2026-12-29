# CLI & D-Bus Control

> [!WARNING]
> Disabling **IPC** in Settings (`General/EnableIpc=false` in `kdropshelfrc`) unregisters the entire `org.kde.kdropshelf` Session D-Bus service. KWin cursor-shake/tracking triggers, the Plasma 6 panel widget, and CLI/D-Bus commands will stop working until IPC is re-enabled.

## CLI Subcommands

Subcommands forward directly to the running instance over `/Control` (`org.kde.kdropshelf.Control`) and exit with code `1` if KDropShelf is not running or IPC is disabled (they never auto-spawn the app).

| Command | Description |
| :--- | :--- |
| `kdropshelf toggle [--shelf <id>]` | Toggle shelf visibility (default shelf `0`) |
| `kdropshelf show [--shelf <id>]` | Show shelf |
| `kdropshelf hide [--shelf <id>]` | Hide shelf |
| `kdropshelf add <uri...> [--shelf <id>]` | Stage one or more files or URIs |
| `kdropshelf add-text <text> [--shelf <id>]` | Stage a plain-text snippet |
| `kdropshelf list [--shelf <id>] [--json]` | List staged items (TSV by default, or JSON) |
| `kdropshelf remove <index\|id> [--shelf <id>]` | Remove an item by row index or item ID |
| `kdropshelf clear [--shelf <id>]` | Clear all items from a shelf |
| `kdropshelf undo [--shelf <id>]` | Undo the last removal or clear |
| `kdropshelf pin [on\|off] [--shelf <id>]` | Pin or unpin a shelf (default `on`) |
| `kdropshelf pause [on\|off\|toggle]` | Pause or resume triggers (default `toggle`) |
| `kdropshelf shelves [--json]` | List open shelves with item counts and state |
| `kdropshelf status [--json]` | Show overall visibility, counts, pause, and IPC state |
| `kdropshelf new-shelf [title]` | Spawn a secondary shelf and print its ID |
| `kdropshelf reload-config` | Reload `kdropshelfrc` from disk |

```bash
kdropshelf add /path/to/a.png /path/b.pdf --shelf 0
kdropshelf list --shelf 0 --json
kdropshelf status --json
kdropshelf new-shelf "Scratch"
```

## Legacy Command-Line Flags

Existing flags remain supported for backwards compatibility:

```bash
kdropshelf --toggle                         # Toggle visible shelves
kdropshelf --show                           # Show shelf
kdropshelf --hide                           # Hide shelf
kdropshelf --summon 640,400                 # Summon shelf at screen coordinates
kdropshelf --add /path/to/a.png /path/b.pdf # Stage one or more files
kdropshelf --add-text "hello world"         # Stage a plain-text snippet
kdropshelf --paste                          # Stage current clipboard contents
kdropshelf --clear                          # Clear primary shelf
kdropshelf --new-shelf "Slides"             # Spawn a named secondary shelf
kdropshelf --settings                       # Open Kirigami 6 Settings window
kdropshelf --version                        # Print version and exit
```

## Session D-Bus API

### Control Interface (`/Control`)

Service: `org.kde.kdropshelf` · Object: `/Control` · Interface: `org.kde.kdropshelf.Control`

```bash
qdbus6 org.kde.kdropshelf /Control org.kde.kdropshelf.Control.Show 0
qdbus6 org.kde.kdropshelf /Control org.kde.kdropshelf.Control.ListItemsJson 0
qdbus6 org.kde.kdropshelf /Control org.kde.kdropshelf.Control.ListShelvesJson
qdbus6 org.kde.kdropshelf /Control org.kde.kdropshelf.Control.SetTriggersPaused true
qdbus6 org.kde.kdropshelf /Control org.kde.kdropshelf.Control.ReloadConfig
```

Available methods: `Show(shelfId)`, `Hide(shelfId)`, `Toggle(shelfId)`, `NewShelf(title)`, `AddUris(shelfId, uris)`, `AddText(shelfId, text)`, `ListItemsJson(shelfId)`, `ListShelvesJson()`, `RemoveAt(shelfId, index)`, `RemoveById(shelfId, id)`, `Clear(shelfId)`, `Undo(shelfId)`, `SetPinned(shelfId, pinned)`, `SetTriggersPaused(paused)`, `ToggleTriggersPaused()`, `ReloadConfig()`, and `StatusJson()`.

### Legacy Shelf Interface (`/Shelf`)

Service: `org.kde.kdropshelf` · Object: `/Shelf` · Interface: `org.kde.kdropshelf.Shelf`

Kept unchanged for backwards compatibility with existing scripts, the KWin helper, and the Plasma 6 panel widget:

```bash
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.Toggle
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.AddText "Note text"
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.StatusJson
```

Available methods: `SummonAt(x, y)`, `UpdateCursorPos(x, y)`, `Toggle()`, `Show()`, `Hide()`, `AddUris(uris)`, `AddText(text)`, `StatusJson()`, `Clear()`, `PasteClipboard()`, `NewShelf(title)`, and `OpenSettings()`.
