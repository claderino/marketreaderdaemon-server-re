# Start the two TEST daemons (original 21400, reconstruction 21440), run the differential
# client, then stop only the test processes. Never touches the production installation.
param([switch]$KeepRunning)
$env:PYTHONIOENCODING = 'utf-8'
$orig = 'C:\serverside_re\marketreader\tests\orig_run'
$ours = 'C:\serverside_re\marketreader\tests\our_run'
$procs = @()
$procs += Start-Process -FilePath "$orig\MarketReaderDaemon.exe" -ArgumentList '--text',"--conf=$orig" `
    -WorkingDirectory $orig -WindowStyle Hidden -RedirectStandardOutput "$orig\stdout.log" `
    -RedirectStandardError "$orig\stderr.log" -PassThru
$procs += Start-Process -FilePath "$ours\MarketReaderDaemon.exe" -ArgumentList '--text',"--conf=$ours" `
    -WorkingDirectory $ours -WindowStyle Hidden -RedirectStandardOutput "$ours\stdout.log" `
    -RedirectStandardError "$ours\stderr.log" -PassThru
Start-Sleep -Seconds 5
try {
    python 'C:\serverside_re\marketreader\tests\e2e\compare_daemons.py' | Tee-Object `
        -FilePath 'C:\serverside_re\marketreader\analysis\e2e_result.txt'
} finally {
    if (-not $KeepRunning) { $procs | Stop-Process -Force -ErrorAction SilentlyContinue }
}
