# Search Linux

Native Linux port of the [Search browser](https://github.com/driceroland/Search).
GTK3 + WebKitGTK 4.1, written in C. No Swift, no macOS frameworks.

This is a fork. The original Search and its icon belong to Office Commun;
this fork is renamed "Search Linux" and uses its own app ID.

## Features

- Tabs with pinning, session restore, and reopen-closed-tab
- Address bar with search-engine fallback and history suggestions
- Tracker/ad shield via WebKit content filters
- Reading mode and click-to-hide element picker
- Split view and float-video pop-out
- Find-in-page, history, bookmarks, and password storage (libsecret)
- Light, dark, and system themes; tabs on left or top

## Releases

- Source fork: https://github.com/fakerdoeslinux/Search (branch `linux-port`)
- AppImage and Flatpak bundles: https://github.com/fakerdoeslinux/Search/releases

## Build

Dependencies (Debian/Ubuntu):

```bash
sudo apt install build-essential pkg-config \
    libgtk-3-dev libwebkit2gtk-4.1-dev \
    libjson-glib-dev libsecret-1-dev
```

Build and run:

```bash
cd linux
make
./search-browser
```

Install to the system:

```bash
sudo make install
```

## Packaging

### AppImage

Requires `linuxdeploy` or `appimagetool` on PATH.

```bash
cd linux/packaging
./build-appimage.sh /tmp/search-browser
```

Produces `/tmp/search-browser.AppImage`.

### Flatpak

Requires `flatpak-builder` and the GNOME 47 SDK/Platform.

```bash
flatpak install flathub org.flatpak.Builder io.gnome.Platform/x86_64/47 io.gnome.Sdk/x86_64/47
flatpak run org.flatpak.Builder --force-clean --user \
    --install-deps-from=flathub \
    --repo=/tmp/search-repo /tmp/search-build \
    linux/packaging/io.github.fakerdoeslinux.SearchLinux.yml
flatpak --user remote-add --if-not-exists search-repo /tmp/search-repo
flatpak --user install search-repo io.github.fakerdoeslinux.SearchLinux
```

## Keyboard shortcuts

| Shortcut | Action |
|---|---|
| Ctrl+T | New tab |
| Ctrl+Shift+N | Private tab |
| Ctrl+W | Close tab |
| Ctrl+Shift+T | Reopen closed tab |
| Ctrl+L | Focus address bar |
| Ctrl+R / Ctrl+Alt+R | Reload / hard reload |
| Ctrl+F | Find in page |
| Ctrl+D | Bookmark |
| Ctrl+1..9 | Jump to tab |
| Ctrl+PageUp / PageDown | Previous / next tab |
| Ctrl+K | Split view |
| Ctrl+, | Settings |
| Escape | Close find bar / popovers |

## Data locations

- Settings: `~/.config/SearchLinux/settings.json`
- History, bookmarks, session, hidden elements: `~/.local/share/SearchLinux/`
- Passwords: system keyring via libsecret

## License

MIT, same as upstream.
