# MarketReaderDaemon reconstruction

Clean-room C++17 reconstruction of NCSoft Blade&Soul's `MarketReaderDaemon.exe` 0.0.210.353.

## Build

```
cd MarketReaderDaemon && build.bat
```

Output: `MarketReaderDaemon/build/MarketReaderDaemon.exe` (plus a placeholder config).
MSVC 14.44 / Windows SDK 10.0.26100, static CRT, x64.

## Run

```
MarketReaderDaemon.exe --text --conf=<dir-with-market_readerd.config.xml>
```

Modes are identical to the original: `--text`, `--window` (default when a console exists),
`--install`/`--uninstall`, `--conf=<dir>`, `--version` (handled before the console check).
Without a console window the daemon starts as a Windows service and never parses other arguments.
The config keys are `root-path`, `log-path`, `cert-file` (plain-text ODBC connection string),
`worker-thread`, `max-agent-session-count`, `dump-type`, `listen-port`, `manage-port`,
`service-world-id`, `max-search-count`. Only `listen-port` is opened (one agent port, id 1).

`release/` is the deployable folder: exe + XmlReader/bsConsole DLLs + dbghelp.dll + the original
config (production paths/ports). Replace the config/cert at install time as with the original.

## Verification

`python tests/e2e/compare_daemons.py` starts two test daemons (original on 21400, ours on 21440,
both against the `MarketDB_RE` test copy) and compares 17 network scenarios. See
`analysis/verification.md` for the result table and `analysis/WIRE_PROTOCOL.md` for the wire
format and SQL parameter order.
