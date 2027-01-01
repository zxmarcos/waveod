# Contract: the page to the app on a phone

The screens (`studio/ui/src/phone/`) call the app the way they do on iOS:

```ts
window.webkit.messageHandlers.bridge.postMessage({ name, args })    // Promise<{ ok, result, code, message }>
window.webkit.messageHandlers.scan.postMessage({ host, port, tls }) // Promise<string[]>: the addresses that answer
```

Android has no `window.webkit`: `MainActivity.kt` adds it at document start, over `addWebMessageListener`, so the
page is the same file on both. Events arrive as `CustomEvent('waveod', { detail: { event, data } })`.

The names and their arguments are those of `specs/008-ios-app/contracts/bridge.md`. `Shell.kt` answers
`appearance`, `pair`, `set_port`, `reconnect` and `forget` itself, passes `status`, `presets`, `block`, `load`,
`edit`, `run_action` and `call` to `studio/waveod_studio/mobile/host.py`, and refuses every other name.

## Rules

- Only the bundled page, at `https://appassets.androidplatform.net`, gets the bridge, and only its main frame is
  answered. Other links open in the browser.
- The credentials are encrypted with an Android Keystore key and never reach the page. Backups are off.
- The scan sends nothing, and tries only the 254 addresses around this device's private Wi-Fi or Ethernet address,
  or the one address typed.
- Calls run off the UI thread; `status` does not wait behind a long call.
- The app connects to the paired computer at start and again when it returns to the foreground.

## Files (not built yet)

`pick_*` and save operations use Android's picker. The host copies the chosen file into the cache and gives
`Api` that path; a saved file is written to the cache and then copied to the chosen place. A cancelled picker
returns `null`, as on the desktop.

Until then `Shell.kt` answers `call` with `remote.not_allowed` for the operations that open a file dialog, and for
one whose reply carries saved files, which it removes. The page then says it can only be done on the computer.
