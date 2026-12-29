# Custom Actions

In **Settings → Custom Actions**, you can add as many custom shell actions as you want, toggle each one on/off with a checkbox, or start from the 4 pre-populated disabled examples. When one or more actions are enabled, they appear under the shelf's `⋯` **Tools → Custom Actions…** menu.

## How It Works

1. KDropShelf materializes all staged items (including clipboard images and text snippets) to local paths.
2. Placeholders are replaced with safely POSIX single-quoted paths:
   - `%F` — **all** staged file paths, space-separated (e.g. `'/tmp/a.png' '/tmp/b.pdf'`)
   - `%f` — the **first** staged file path (e.g. `'/tmp/a.png'`)
3. The command runs asynchronously via `/bin/sh -c "<command>"`.
4. If the command exits `0` and prints an `http://` or `https://` URL to stdout, KDropShelf **automatically copies the URL to your clipboard** and shows a toast; otherwise it displays stdout (or stderr on failure).

## Examples

| Use case | Label | Command |
| :--- | :--- | :--- |
| **Upload first file to 0x0.st** (auto-copies link) | `Upload to 0x0.st` | `curl -sF file=@%f https://0x0.st` |
| **Upload via rclone** (Nextcloud / S3 / Drive) | `Upload to Cloud` | `rclone copy %F remote:DropShelf/` |
| **Optimize PNG/JPEG images in place** | `Optimize Images` | `for f in %F; do magick "$f" -strip -quality 82 "$f"; done && echo "Optimized"` |
| **Send all files over `scp`** | `SCP to Server` | `scp %F user@myserver:~/inbox/ && echo "Uploaded to server"` |
| **Open staged files in Kate** | `Open in Kate` | `kate %F` |
| **Compute SHA-256 checksums & copy** | `Copy SHA-256` | `sha256sum %F \| wl-copy && echo "SHA-256 copied"` |
| **Run your own script** | `My Workflow` | `~/bin/process-drop.sh %F` |
