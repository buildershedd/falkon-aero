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

Also checked in a release build on Arch Linux (offscreen, so without the glass
frame): the Favorites and Tools menus, "Check for Updates" in the Help menu, and
the passkey plugin listed and enabled under Extensions.

Not checked:

- The passkey dialog with a real security key.
- Fullscreen and right-to-left layout need another look.
- With many tabs, or in a narrow window, the tabs get very small.

## Installer and updates

- `installer/` is a setup wizard. `installer/build-release.sh` packs it with the
  browser into one `falkon-aero-setup-VERSION-x86_64.run` file (Arch Linux). It
  installs for the current user into `~/.local/opt/falkon-aero`. A downloaded
  file has to be marked executable before it can be opened.
- Help > Check for Updates reads the latest GitHub release of this repository and
  runs its installer after verifying the SHA-256 that GitHub reports.
- `.github/workflows/release.yml` builds and publishes a release when a `v*` tag
  is pushed. The tag has to match `FALKON_AERO_VERSION` in `CMakeLists.txt`.

Tested: the release build, a silent install of its result and the start of the
installed browser; the wizard pages and the updater's reading of release data.
Not yet tested: the GitHub workflow and a real update. While this repository is
private the updater cannot see its releases.

## Dependencies

Qt and Qt WebEngine 6.12+, KF6, libudev, and:

| Library | Source | CMake target | Licence |
| --- | --- | --- | --- |
| libAeroQt | gitgud.io/atmk/libaero-qt (built at 7de22e7) | `AeroQt::AeroQt` | AGPL-3.0 |
| SARibbon | github.com/czyt1988/SARibbon (built with 2.9.0) | `SARibbonBar::SARibbonBar` | MIT |

## Removed from the default toolbar

Reload, AdBlock and the tools button can be added back through Customize.
