# Contract: browser to box

Draft. The phone apps use specification 010's `remote-api.md` as it is; this is only what a browser needs on top.

- HTTPS on port 443, the box's self-signed certificate (the same key). The browser warns once. The box's screen
  shows the certificate's SHA-256 for comparing with what the browser shows.
- `GET /` serves the page from flash, only while network services are on.
- `GET /api` upgrades to a WebSocket. One text frame is one message of `remote-api.md`, without the newline.
  Refused unless `Host` is a local address or a `.local` name, `Origin` is the same, and the cookie names a paired
  device. No CORS headers.
- **Pairing**: the person opens the window on the box, which shows a 6 digit one-time code. The page sends
  `POST /pair` with `{"code", "name"}` (same origin); the box shows the name and code and asks Allow or Refuse, and
  answers when the person has. Three wrong codes close the window. Success sets the cookie `wv_box` (`Secure`,
  `HttpOnly`, `SameSite=Strict`) holding the device id and token; level `play`, `edit` given on the box.
  `POST /forget` clears the cookie. `GET /strings` gives the page its texts in the box's language.
- A later connection authenticates by the cookie; `remote.hello` carries only `contract` and `app`.
- Weaker than the apps: a browser cannot pin the certificate or derive the pairing code from it, so someone who
  sits between them at first visit is caught only if the person compares fingerprints.

## Signing in with the box password

`GET /login` answers `{"password": bool, "admin": bool}`. `POST /login` with `{"password", "name"}` (same origin)
answers with the cookie, 403 for a wrong or unset password, 429 after too many tries. A signed-in browser may use
`/setup`, `/setup/state` and `/setup/do` (whose `password` action, `args: [new]`, sets the password).
