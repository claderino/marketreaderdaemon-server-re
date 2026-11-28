# MarketReaderDaemon reconstruction (C++17) - SUMMARY

## What the original is

`D:\service\MarketReaderDaemon\bin\MarketReaderDaemon.exe` (NCSoft Blade & Soul, version
0.0.210.353, x64, VS2010 CRT, IOCP + ODBC) is the market *reader* daemon. It listens on one TCP
port (production 20400) for market agents, authenticates them with a hello packet, and answers two
requests: paginated item searches (`usp_SearchItemByDataID_SalePrice` /
`usp_SearchItemByDataID_UnitPrice`) and instant-sale lowest price lookups
(`usp_RetrieveInstantSaleItemLowestPrice`) against SQL Server `MarketDB`. The debug port from the
config (30400) is **not** opened by the daemon (verified: only 20400 is listening in production).

## How it was reverse engineered

- The exe is packed (`.text`/`.rdata` raw size 0, compressed `.bns0/.bns1`). An **in-memory,
  read-only** snapshot of the already running production process (PID 772) was taken with
  `analysis/dump_process.py` (VirtualQueryEx + ReadProcessMemory only); `analysis/rebuild_pe.py`
  rebuilt a loadable PE with the original imports/pdata/relocs
  (`analysis/MarketReaderDaemon.unpacked.exe`, plus an oracle DLL at the same RVAs).
- Ghidra 12.2 headless decompiled all 646 functions into `analysis/decomp/*.c`; `analyze.py` and
  `showfn.py` recovered 28 named functions and all string literal references. The application
  code is at RVA 0x2820..0x6B00; everything after 0x6E10 is the shared BloodLib framework (the
  same framework reconstructed earlier for `ranking/`, reused here).
- The three stored procedures were captured read-only from `localhost\SQLEXPRESS\MarketDB` into
  `analysis/db/procs/`. All test writes went to a backup/restore copy `MarketDB_RE`.
- The original was also run **from a private test directory** with test ports 21400/31400 and a
  test cert file (never from `D:\service\`, never on production ports). Its replies were used as
  a wire-level oracle.

## Reconstruction layout (`C:\serverside_re\marketreader`)

- `MarketReaderDaemon/src/BloodLib` - shared framework from the `ranking/` reconstruction
  (IOCP, packets, logging, timers, ODBC, config/XmlReader interface). Config definitions and
  the log-file record format were adapted to this daemon's binary layout.
- `MarketReaderDaemon/src/MarketReader` - `MarketReaderDaemon` (life cycle), `AgentChannel`
  (port handler, hello + handlers 4/7), `JobContext` (request decode / reply compose),
  `MarketDB` (stored procedures).
- `MarketReaderDaemon/build.bat` - MSVC 14.44 / C++17 / /O2 /MT -> `build/MarketReaderDaemon.exe`.
- `bsConsole_sv64/` - the window-console DLL source, adapted so the double-click window matches
  the original's title, log-line positions and control panel layout.
- `release/` - the finished exe, rebuilt `XmlReader_sv64.dll` + `bsConsole_sv64.dll`,
  `dbghelp.dll`, and a **byte-identical** copy of the production `market_readerd.config.xml`
  (absolute `D:\...` paths, ports 20400/30400, cert `D:\service\DBConfig\Market_readerd.cfg`).
- `tests/e2e/compare_daemons.py` - differential client run against the original (21400) and the
  reconstruction (21440), both on `MarketDB_RE`.

## Verification

`tests/e2e/compare_daemons.py`: **17/17 scenarios PASS** (hello success/failure, all four search
modes incl. ascending/descending/next/prev with 1-3 result rows, invalid parameters, lowest price
success/failure, unauthorized session). Replies are byte-for-byte identical except for the
seconds-until-expiration field, which legitimately decreases with wall-clock time.
`--version` output is byte-for-byte identical. A separate no-argument ("double-click") run of
both executables left idle for two minutes produced the same 7 log records line by line after
normalizing timestamps, the test port and startup milliseconds — see
`analysis/doubleclick_log_compare.txt`. The double-click **window** was also captured from both
executables: same title, same four log lines at the same pixel rows and the same control-panel
layout (`analysis/window_compare.md`, `tests/window_*.png`). See `analysis/verification.md`.

## Safety

`D:\service\` was read-only throughout; the live MarketReaderDaemon (PID 772) was never stopped or
restarted, and production ports 20400/30400 were never bound. Test runs used 21400/21440 and the
`MarketDB_RE` copy; production `MarketDB` was never written to.
