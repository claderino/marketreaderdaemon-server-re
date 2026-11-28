# Verification

## Differential end-to-end (17/17 PASS)

Command:

```
# test daemons: original 127.0.0.1:21400, reconstruction 127.0.0.1:21440
# both use the MarketDB_RE backup/restore copy; test cert uses ODBC Driver 17 + localhost
python tests/e2e/compare_daemons.py
```

Each scenario opens a fresh TCP connection, performs the hello handshake where needed, sends the
request(s), and compares the parsed replies field by field. The only field allowed to differ is
the seconds-until-expiration integer, which changes with wall-clock time between the two runs.

| # | scenario | result |
|---|----------|--------|
| 1 | hello success | PASS |
| 2 | hello wrong marketreader version | PASS |
| 3 | hello wrong economy-common version | PASS |
| 4 | hello short packet (decompose failure) | PASS |
| 5 | search first page (3 rows) | PASS |
| 6 | search by unit price | PASS |
| 7 | search prev/reverse (empty result) | PASS |
| 8 | search next page (empty result) | PASS |
| 9 | search invalid type (reason 5) | PASS |
| 10 | search invalid key (reason 5) | PASS |
| 11 | search descending order | PASS |
| 12 | search prev with 3 rows | PASS |
| 13 | search next with 2 rows | PASS |
| 14 | search unit-price descending | PASS |
| 15 | lowest price success | PASS |
| 16 | lowest price invalid id (reason 6) | PASS |
| 17 | request before hello (unauthorized) | PASS |

Raw byte example (search first page, 1 row): the original and the reconstruction produced
identical 173-byte packets; only the expiration countdown field decreased by the elapsed seconds.

## Other checks

- `--version`: output byte-for-byte identical (5 lines, version 0.0.210.353).
- Startup log sequence: both daemons log config dump, `initialize`, `initNetwork` (port id 1,
  configured port), `onStart`, `start` on the same original file names and line numbers.
- Only one listen port is opened by each daemon; the `manage-port` option is parsed but unused.
- `release/market_readerd.config.xml` is byte-identical (SHA-256) to the production config.

## Known limitations

- The log-file writer in the shared framework was changed to omit the trailing NUL record byte
  that the ranking daemon writes; the MarketReader original writes CRLF only (verified in the
  captured production-format log).
- Job functions are compiled into `AgentChannel.cpp`, so their log records carry that file name
  rather than the original `JobContext.cpp`; the message text, tags, function names and line
  numbers are preserved.
- Stress/teardown behaviour with many concurrent sessions was not exhaustively compared (the
  ranking sibling documents a use-after-free in the shared framework at worker-thread > 1;
  tests here used `worker-thread=1`).
