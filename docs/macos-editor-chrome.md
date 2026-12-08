# macOS editor chrome

The normal macOS app uses NSApplication.mainMenu and a unified compact NSToolbar in the NSWindow title bar. File > New shot and Examples > Wave example occur once. Tool Box starts hidden on macOS; Window > Tool Box can restore it. Shot name, end and FPS remain in the content properties row. The web runtime retains ImGui menus and toolbar.

`Editor::menu_commands()` supplies behavior, enabled and selected state to both adapters. AppKit code stays in platform/macos/editor_chrome.mm. System menu shortcuts include Command-N/O/S/I, Command-Z, Command-Shift-Z, Q/W/E/R and Space. StudioMainMenu passes keyboard events to the ImGui text receiver while WantTextInput is set, so menu equivalents cannot consume typed letters or editing chords. Native tool and playback keys are handled once by AppKit.

## Verification

Build the desktop with `sh scripts/build-native-desktop.sh`; build the web runtime with `sh scripts/build-wasm-runtime.sh`. Run `node --test tests/architecture.test.mjs`, `node scripts/verify-file-examples-native.mjs`, and the file-examples Playwright test against a server for this checkout.

For an opt-in integration probe, launch a separate app instance with STUDIO_CHROME_PROOF pointing to an output JSON path and a dedicated --recovery path. It invokes real NSMenuItem actions, checks selected and disabled states, routes NSEvent key equivalents including text ownership, and resizes the actual window to 860 x 600. STUDIO_CHROME_FULLSCREEN=1 also enters and exits actual macOS fullscreen and writes a companion .fullscreen JSON. This probe restores the project snapshot, then displays frame 142 for a lamp demonstration. Ordinary launches do not run the probe. Legacy --self-test keeps the ImGui adapter for existing coordinate-based regression fixtures.

## Local verification limitation

On this Mac the permission inventory reported Accessibility granted, while actual Orca Computer Use operations returned permission_denied and osascript returned error -1719. Actual app-window screenshots were captured successfully with screencapture -l. A system File menu-open screenshot and external keyboard typing could not be verified through these denied OS automation paths; no substitute popup or fabricated screenshot is presented as evidence. Fullscreen and native key-equivalent dispatch are tested in the app process. Distribution signing and notarization remain deferred; builds use local ad-hoc signing only.
