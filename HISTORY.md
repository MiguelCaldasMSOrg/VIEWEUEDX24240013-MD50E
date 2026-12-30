# History

## 2026-12-29

- Initialized the project repository.
- Added a demo sketch with reusable display, encoder and button scaffolding, host tests and a README.
- Added the board specification and schematic to `docs/`, and linked the manufacturer's repository and the LVGL Image Converter from the README.
- Reviewed the manufacturer's examples and added encoder control of backlight brightness.
- Fixed the backlight polarity (active-low) and added the display reset on GPIO2, following the schematic. Added the TE pin and click, double-click and long-press button events.
- Backed up the board's original firmware and uploaded the demo (upload verified).
- Upgraded the demo to LVGL 9 with a menu, countdown timer and device info screen, and moved encoder decoding to interrupts.
- Uploaded the LVGL build to the board (upload verified).
- Committed the project and pushed it to GitHub.
- Updated the README to match the project and recorded this history.
- Added a Wi-Fi status screen with network time and a Bluetooth LE service for the demo value and brightness, with passkey-protected writes. Credentials came from a Git-ignored `secrets.h`, and the app partition grew to 3MB to fit.

## 2026-12-30

- Replaced `secrets.h` with Wi-Fi setup from a phone: the board opens its own access point (MiguelKnobAP) and saves the network, in its own flash partition, only after connecting. The Wi-Fi menu can configure, connect or disconnect, list networks and clear the credentials, and the board connects at boot.
- Made the Bluetooth name (default MiguelKnobBLE) editable on the setup page; pairing codes are now random and shown on screen.
- Added a list of the networks the knob can see to the setup page, and limited the page to devices on the setup network.
- Uploaded the Wi-Fi setup build to the board (upload verified). The setup network and Bluetooth device appeared, and the Bluetooth values could be read.
- Committed and pushed the Wi-Fi and Bluetooth work to GitHub.
- The owner checked all functionality on the board by hand; everything works without issues.
