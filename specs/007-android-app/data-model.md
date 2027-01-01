# Data model: waveod for Android

The app adds no data formats. Presets, packs, backups, favorites, themes, the vault and the preferences are
Studio's, and `studio/ui/src/lib/types.ts` types everything the screens receive.

## Connection to the pedal (`status().phase`, as in `webapp.py`)

`searching` -> `connected` -> `searching` (unplugged). From `searching`: `busy`, `silent`, `boot`, `old`.

| Phase | On a phone it means | The screen says |
|---|---|---|
| searching | no pedal port | check the cable, the adapter and the pedal's "Channels" setting |
| busy | another app holds the port | close it |
| silent | no answer | the pedal may run another firmware |
| boot | update mode | finish the update on a computer |
| old | protocol older than 8 | update the firmware |
| connected | ready | nothing |

## Through a computer

From `specs/010-remote-service/contracts/remote-api.md` (draft). The screen must tell apart: `remote.unreachable`,
`remote.identity`, `remote.auth`, `remote.contract`, `remote.not_allowed`, `remote.busy`, `remote.pedal_busy`, pairing closed or refused, and the pedal
states above. The pairing record (computer id, name, fingerprint, device id, token, addresses, `secure`) is kept in secure
storage. The port can be edited. Without encryption the fingerprint is empty, and the token only works over the kind
of connection it was paired on. A device has the level `play` or `edit`.

## Phone-only state

| Item | Where | Default |
|---|---|---|
| Keep screen on | Studio's preferences | on while connected |
| Last open view | the app | Presets |
| Computer or cable, paired computer | the app | computer |
| Picked file | a copy in the app's cache, deleted after use | |
