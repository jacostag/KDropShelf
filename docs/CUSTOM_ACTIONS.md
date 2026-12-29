# Custom Actions

Each custom action is stored as its own JSON file in **`~/.config/kdropshelf/actions/*.json`** and hot-reloads automatically whenever you save, add, or remove a file.

In **Settings → Custom Actions**, you can add, edit, enable/disable, remove, and test actions, or click **Open Folder** to manage the JSON files directly. When one or more actions are enabled, they appear under the shelf's `⋯` **Tools → Custom Actions…** menu.

## File Format (JSON)

Example: `~/.config/kdropshelf/actions/optimize-images.json`

```json
{
  "id": "preset-optimize-images",
  "name": "Optimize Images",
  "command": "for f in %F; do magick \"$f\" -strip -quality 82 \"$f\"; done && echo \"Optimized\"",
  "enabled": false,
  "iconKey": "image-x-generic",
  "matchRegex": "image/|\\.(png|jpe?g|webp)$",
  "outputBehavior": "notify",
  "order": 1
}
```

### Fields

| Field | Type | Default | Description |
| :--- | :--- | :--- | :--- |
| `id` | string | filename | Unique identifier (also used as the `.json` filename) |
| `name` | string | `""` | Label shown in **Settings** and the shelf menu |
| `command` | string | `""` | Command executed via `/bin/sh -c "<command>"` |
| `enabled` | bool | `false` | Shows the action in the shelf menu when `true` |
| `iconKey` | string | `"utilities-terminal"` | Theme icon name shown beside the action |
| `matchRegex` | string | `""` | Optional regex matched against each item's `name mimeType localPath`; empty matches everything |
| `outputBehavior` | string | `"auto"` | How stdout is handled: `auto`, `copy`, `notify`, or `none` |
| `order` | int | `10000` | Sort order in the list and menu (lower comes first) |

## How It Works

1. KDropShelf materializes all staged (or selected) items — including clipboard images and text snippets — to local paths.
2. Placeholders are replaced with safely POSIX single-quoted paths:
   - `%F` — **all** staged file paths, space-separated (e.g. `'/tmp/a.png' '/tmp/b.pdf'`)
   - `%f` — the **first** staged file path (e.g. `'/tmp/a.png'`)
3. Two environment variables are also set for convenience:
   - `KDROPSHELF_FILE` — the first local path
   - `KDROPSHELF_FILES` — all local paths, newline-separated
4. Output is handled according to `outputBehavior`:
   - `auto` — if stdout contains an `http://` or `https://` URL, copies it to the clipboard and shows a toast; otherwise displays stdout (or stderr on failure)
   - `copy` — always copies stdout to the clipboard on exit `0`
   - `notify` — shows stdout in a toast notification
   - `none` — stays silent on success (errors are still reported)
5. The built-in **Test** button in **Settings → Custom Actions** checks your `matchRegex` and runs the command against a sample path with a 2-second timeout.

## Built-In Starter Presets

KDropShelf seeds 4 disabled JSON presets on first launch:

| File ID | Name | `matchRegex` | `outputBehavior` | Command |
| :--- | :--- | :--- | :--- | :--- |
| `preset-0x0` | `Upload to 0x0.st` | *(any)* | `auto` | `curl -sF file=@%f https://0x0.st` |
| `preset-optimize-images` | `Optimize Images` | `image/\|\.(png\|jpe?g\|webp)$` | `notify` | `for f in %F; do magick "$f" -strip -quality 82 "$f"; done && echo "Optimized"` |
| `preset-kate` | `Open in Kate` | *(any)* | `none` | `kate %F` |
| `preset-sha256` | `Copy SHA-256` | *(any)* | `copy` | `sha256sum %F` |
