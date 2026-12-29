# CLI & D-Bus Control

## Command-Line Flags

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

Service: `org.kde.kdropshelf` · Object: `/Shelf` · Interface: `org.kde.kdropshelf.Shelf`

```bash
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.Toggle
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.AddText "Note text"
qdbus6 org.kde.kdropshelf /Shelf org.kde.kdropshelf.Shelf.StatusJson
```

Available methods include `Toggle`, `Show`, `Hide`, `Summon`, `Add`, `AddText`, `Paste`, `Clear`, `NewShelf`, `OpenSettings`, and `StatusJson` (used by the Plasma 6 panel widget to display live item count and paused state).
