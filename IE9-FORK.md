# IE9 fork: status

Falkon 26.12.0 with an Internet Explorer 9 look.

## What is in place

- Glass window frame (`Aero::makeInsetWindow`), with the address bar and tabs on
  one row, round Back and Forward buttons, and Home, Favorites and Tools on the
  right.
- A SARibbon command ribbon instead of the menu bar, shown with Alt
  (`src/lib/navigation/commandribbon.cpp`).
- Search, reload and stop inside the address bar.
- `themes/ie9`, the default theme on Linux.
- The USB passkey dialog as an internal plugin (`src/lib/usbpasskey`).
- "Show tabs on a separate row" replaces "Tabs on top".

## Checked, and not checked

Checked by screenshot on an Aero desktop (KWin, Wayland): window frame, header
row, tab spacing and close button, ribbon pages.

Not checked:

- The Favorites and Tools menus did not open under automated input.
- The passkey plugin builds, but its listing in Preferences and its dialog with a
  real security key are untested.
- Fullscreen and right-to-left layout need another look.
- With many tabs they are still about 60 px wide; `overflowedWidth` in the theme
  does not change that.

## Installer and updates

- `installer/` is a setup wizard. `installer/build-release.sh` packs it with the
  browser into one `falkon-aero-setup-VERSION-x86_64.run` file (Arch Linux). It
  installs for the current user into `~/.local/opt/falkon-aero`. A downloaded
  file has to be marked executable before it can be opened.
- Help > Check for Updates reads the latest GitHub release of this repository and
  runs its installer after verifying the SHA-256 that GitHub reports.
- `.github/workflows/release.yml` builds and publishes a release when a `v*` tag
  is pushed. The tag has to match `FALKON_AERO_VERSION` in `CMakeLists.txt`.

Tested: the wizard and the updater's reading of release data, with a stand-in
payload. Not yet tested: the release build itself, the browser compiled with the
update menu item, and a real update. While this repository is private the updater
cannot see its releases.

## Dependencies

Qt and Qt WebEngine 6.12+, KF6, libudev, and:

| Library | Source | CMake target | Licence |
| --- | --- | --- | --- |
| libAeroQt | gitgud.io/atmk/libaero-qt (built at 7de22e7) | `AeroQt::AeroQt` | AGPL-3.0 |
| SARibbon | github.com/czyt1988/SARibbon (built with 2.9.0) | `SARibbonBar::SARibbonBar` | MIT |

## Removed from the default toolbar

Reload, AdBlock and the tools button can be added back through Customize.
