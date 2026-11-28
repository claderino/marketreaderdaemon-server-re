# Double-click window comparison (visual)

Both executables were launched with **no command-line arguments** from their private test
directories (double-click semantics: a console exists → runMode 2 → window console). The window
pixels were captured with `PrintWindow` after startup:

- `tests/window_original.png` — original `MarketReaderDaemon.exe`
- `tests/window_reconstruction.png` — reconstructed `release/MarketReaderDaemon.exe`

Both windows are 1024×480, titled **BnS Console**, and show the same four notice lines:

```
2026/...,[market readerd], MarketReaderDaemon::initialize; daemon initialization success
2026/...,[market readerd], MarketReaderDaemon::initNetwork; opened agent port successfully, portId:1, portNumber:<port>
2026/...,[market readerd], MarketReaderDaemon::initNetwork; network initialization success
2026/...,[market readerd], MarketReaderDaemon::onStart; service ready
```

Measured blue-text row positions (screen y, inclusive):

| line | original | reconstruction |
|------|----------|----------------|
| 1 | 37–46 | 37–46 |
| 2 | 53–62 | 53–62 |
| 3 | 69–78 | 69–78 |
| 4 | 85–94 | 85–94 |

The control panel also lines up: counter row at y≈330, filter row at y≈382, buttons
`Setting / Save / Reload / Shutdown` at y≈426, status bar `RUNNING` at y≈457. A pixel diff over
the control region shows ~6–13% differing pixels (control font/edge rounding); the differing
pixels in the text region are the wall-clock timestamps and the test port number (21400 vs
21440). Overall 7.1% of pixels differ; layout, text locations and colours match.

Fixes required to reach this state (all verified by re-capture):
- pass `BnS Console` as the window title and ignore later `SetTitle` calls;
- move the filter/counter/button controls below the log view (the DLL's default put a toolbar on
  top) and match the original three rows and the status-bar dividers;
- use the original's 16-pixel log line pitch and a two-pixel top margin;
- prefix window lines with the record timestamp, but keep debug/trace records in the log file
  only (the original window shows only the four notice lines during an idle run);
- do not print the config dump or daemon-level `Starting`/`start` lines into the window.

The log **file** remains identical to the original's (7 records, normalized line-by-line — see
`analysis/verification.md`).
