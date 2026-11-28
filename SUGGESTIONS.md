# SUGGESTIONS — reusable techniques for reconstructing server daemons

This is a general playbook. It intentionally avoids the constants, ports and protocol details of
any one module; record those in that module's own `SUMMARY.md` / `WIRE_PROTOCOL.md` instead. The
techniques below apply to packed Windows server EXEs with a shared framework, network listeners,
ODBC/SQL storage, config XML and a custom console window.

## 1. Safety and scope come first

- Treat the live installation as **read-only**. Never stop, restart, patch or reconfigure a
  production process. Snapshot it read-only if you need its unpacked image.
- Never bind production ports. Pick unused test offsets and **verify they are free** before each
  run (`Get-NetTCPConnection -LocalPort <p> -State Listen`) — another production service may own
  the "obvious" offset.
- Never write to a production database. Back it up and restore it under a `_RE` name; point test
  config/cert files at that copy. Treat production credential files as secrets: never print them
  into logs, transcripts or commits. Keep a private test cert with a local connection string.
- Kill only processes you started, identified by their test port. At the end, confirm the
  production PID and ports are still intact.
- Copy the original binaries into a private test directory rather than running them in place.

## 2. Learn the environment's traps once

- Windows + PowerShell in this harness: no heredocs, no `&&`/`||`, no `sed`/`grep`; use
  `Select-String`, the dedicated file tools, and explicit paths. Set
  `$env:PYTHONIOENCODING='utf-8'` for Python scripts with non-ASCII strings.
- Processes spawned without a console may take a different run mode (service instead of
  window/text). `Start-Process -WindowStyle Hidden` gives a child a console; plain
  `Start-Process` is the double-click case. Document which one your tests use.
- Background test processes sometimes die when the launching shell exits. Start the daemon and
  run the client in the **same shell command**, or use a single runner script.
- Stop a test daemon before rebuilding, or the linker cannot overwrite the locked EXE.
- Do not let two commands write the same result file (`Tee-Object` file locks).

## 3. Recovering a packed executable

- If `.text`/`.rdata` have zero raw size and the payload is in compressed sections, do not try to
  unpack from disk. Take a **read-only in-memory snapshot** of an already running instance using
  `OpenProcess(PROCESS_QUERY_INFORMATION|PROCESS_VM_READ)` + `VirtualQueryEx` + `ReadProcessMemory`.
  No suspension, no writes.
- Rebuild a loadable PE from the dump: restore imports on the program's original IAT slots,
  regenerate `.pdata` from the exception directory, regenerate relocations by scanning for
  in-image pointers, and place data directories contiguously so the loader accepts the image.
- Keep the rebuilt image at the **original RVAs**, and also emit a DLL-flavoured "oracle" copy so
  tests can call original functions directly by RVA. This is the single most valuable asset for
  differential testing.

## 4. Mapping binary back to source

- Run Ghidra headless and export pseudo-C grouped by module; add a name table recovered from
  string literals. Logging macros usually pass `__FUNCTION__` and `__FILE__` — scan for those
  literals to recover function names and source-file attribution automatically.
- Annotated assembly with RIP-relative operand resolution beats pseudo-C whenever you need exact
  constants, stack-varargs or vtable slots. Decompilers routinely hide variadic arguments.
- Build an anchor table: for each recovered anchor function note its RVA and source file; the
  linker lays object files contiguously, so unlabelled functions can be attributed by their
  nearest anchor. Verify a few anchors before trusting the interpolation.
- These daemons share a common framework across siblings. **Copy the already reconstructed
  framework from a sibling and adapt it** rather than rewriting it; only the application layer is
  genuinely new. Keep the same source-file names, log levels, tags and line numbers where the
  original used them.

## 5. Deriving behaviour from externally visible strings

- Dump every string literal with its RVA, then grep for: config option names, SQL statements,
  log formats, packet format strings, service names, file names and version banners.
- Log format strings are a specification: preserve them verbatim, including `[%s], %s;` prefixes
  and the numeric source line from each call site. A line-by-line comparable log is worth more
  than a cleaner rewrite.
- `--version` is often handled before the console check, so it is an easy, exact oracle: run the
  original once and reproduce every line byte-for-byte.
- Use the original's own log file to discover which records belong in the file, which belong in
  the console, and in what order media are registered.

## 6. Wire protocol: prefer probing to reading assembly alone

- Run the original **from a private copy** with a test config/cert and test ports. Write a small
  client that sends candidate packets and dumps raw reply hex. This turns protocol recovery into
  an experiment instead of a decompilation exercise.
- Determine framing first (length word, command word, fragment headers and flags), then the
  request format characters, then the reply format and command numbering.
- Field engines in this family describe packets with ASCII format strings. Learn the character
  set from the framework (byte/word/dword/qword/string/bytes/repeat-block) and use the same engine
  in the reconstruction; do not hand-roll serialisation.
- Watch for fields whose values are genuinely dynamic (timestamps, countdowns, IDs). Normalize
  them in the comparison harness instead of expecting byte equality.
- Handshake/version numbers often appear both in the binary constants and in `--version`; use one
  to confirm the other.
- Differential test many scenarios: success, each failure reason, pagination/reverse order,
  empty results, multiple rows, and commands sent before authentication. Byte-for-byte replies
  across all of them are the real definition of "feature equivalent".

## 7. Database layer

- Capture schema and stored procedures **read-only** from the local SQL Server into the repo.
  Restore a test copy, insert a handful of realistic rows, and use the original daemon as the
  oracle for result mapping.
- Recover parameter order from the SQL text plus the bind calls; note which inputs select between
  alternative procedures.
- Give every `BindParam`/`BindCol` its own `SQLLEN` indicator; aliasing indicators corrupts wide
  strings and NULL detection.
- Validate inputs the way the stored procedures do — passing empty/zero values often raises a
  SQL error rather than returning an empty set.
- When a reply echoes a "first" and "last" row, determine whether that means first/last *fetched*
  or first/last *composed* (reverse pagination flips them). Probe with multiple rows.

## 8. Config and lifecycle

- Recover the packed config layout from the offsets the code reads (`config+0xNN`) rather than
  guessing from the XML order. Note fixed size, group headers, required flags and defaults.
- `cert-file` in this family is usually a plain text ODBC connection string, not a certificate.
- Reproduce run modes exactly: console presence gates argument parsing; `--version` is typically
  the exception. Do not add conveniences (e.g. a headless `--help`) that the original lacks.
- Some config options are parsed but unused (e.g. a debug port that no listener opens). Verify
  with `Get-NetTCPConnection` rather than assuming from the option name.

## 9. Log and console fidelity

- Compare log files with a normalizer that masks only timestamps, PIDs, test-specific ports and
  startup milliseconds. Anything else that differs is a real bug.
- Common sources of divergence:
  - config dumps written to the log file when the original wrote them to the console (or nowhere);
  - framework diagnostics (perf counters, idle watchdogs) that this daemon does not emit;
  - trailing NUL bytes or wrong line endings in log records;
  - suppress `Console::Print` banners if the original's window does not show them.
- For the window console, use the screenshot as the oracle: capture both windows with
  `PrintWindow` (works even when occluded), then measure text row positions and control rows, not
  just eyeball them. Fix font height/line pitch and control layout from those measurements.
  - If the original console DLL is shared with a sibling, our rebuilt DLL may be ABI-compatible
    only with our host; swapping in the original binary can crash. Prefer adapting our DLL source.
  - If window lines include timestamps but the DLL only passes a text buffer, enqueue a
    short-lived copy of the log record with the prefix already in its text. Do not overwrite
    reserved fields of the live record.

## 10. Implementation strategy

- Reuse the sibling framework; implement only the application layer: daemon lifecycle, channel /
  session manager, packet handlers, jobs, DB wrapper.
- Keep original source-file names and line numbers in logs. If you merge several original files
  into one translation unit, record that as a known limitation — it is visible under load.
- Build with the same compiler settings as the sibling (`/O2 /MT /std:c++17`), and keep separate,
  small build scripts for the auxiliary DLLs.
- Ship a release folder with the rebuilt EXE, the DLLs actually referenced (prove the others are
  unused from the import table), and a config copy. If the original config uses absolute paths,
  keep it byte-identical but warn that it targets production.

## 11. Verification discipline

- Build a repeatable differential harness that runs original and reconstruction on two test
  ports against the same test DB and compares parsed replies field by field.
- Add a second harness for no-argument ("double-click") idle runs of a couple of minutes: compare
  normalized log files and captured windows. Idle behaviour is where framework differences show
  up most clearly.
- Record results in the repo (`analysis/verification.md`, result files, screenshots) — evidence
  is what makes the work reviewable.
- After **every** change, rerun the whole suite; log/UI changes can silently regress the network
  path or vice versa.
- Commit and push small, descriptive commits. Document known limitations honestly instead of
  claiming more than was tested.

## 12. General principles

- Trust experiments over decompiler output when they disagree.
- One variable at a time: change one thing, rerun, observe.
- Preserve observable behaviour (bytes, logs, pixels) even when the internal structure differs;
  "same behaviour" is the requirement, not "same source".
- Never let test artifacts, credentials or production binaries into the repository.
