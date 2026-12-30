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

## Planned

- A single downloadable file that opens a Windows-style install wizard on Linux.
- An update check and install from inside the browser.

## Dependencies

Qt and Qt WebEngine 6.12+, KF6, libudev, and:

| Library | Source | CMake target | Licence |
| --- | --- | --- | --- |
| libAeroQt | gitgud.io/atmk/libaero-qt (built at 7de22e7) | `AeroQt::AeroQt` | AGPL-3.0 |
| SARibbon | github.com/czyt1988/SARibbon (built with 2.9.0) | `SARibbonBar::SARibbonBar` | MIT |

## Removed from the default toolbar

Reload, AdBlock and the tools button can be added back through Customize.
