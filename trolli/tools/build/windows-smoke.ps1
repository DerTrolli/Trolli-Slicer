# Trolli Slicer on Windows: slices two projects without a window and compares them with the Linux results,
# then opens the window and takes pictures.   windows-smoke.ps1 -App <program folder> -Out <folder for the results>
param([Parameter(Mandatory)][string]$App, [string]$Out = "smoke")
$ErrorActionPreference = 'Stop'
$Out = (New-Item -ItemType Directory -Force $Out).FullName
$tests = Join-Path $PSScriptRoot 'windows-tests'
$bad = 0

# a copy in a folder with a space and an umlaut, like on a real PC; the packed program stays untouched
$run = Join-Path $env:RUNNER_TEMP ("Papas Drucker " + [char]0xDC)
if (-not $env:RUNNER_TEMP) { $run = Join-Path $env:TEMP ("Papas Drucker " + [char]0xDC) }
New-Item -ItemType Directory -Force $run | Out-Null
Copy-Item $App $run -Recurse
$dir = Join-Path $run (Split-Path $App -Leaf)
$exe = Join-Path $dir 'Trolli Slicer.exe'

function Slice($name, $grams, $time, $changes) {
    $o = (New-Item -ItemType Directory -Force "$Out\$name").FullName
    $d = Join-Path $env:TEMP "slice-$name"
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process $exe -PassThru -ArgumentList @('--datadir', "`"$d`"", '--slice', '0', '--outputdir', "`"$o`"", '--debug', '3', "`"$tests\$name.3mf`"") -RedirectStandardOutput "$o\log.txt" -RedirectStandardError "$o\err.txt"
    $null = $p.Handle
    if (-not $p.WaitForExit(900000)) { $p.Kill(); Write-Host "::error::${name}: not finished after 15 minutes"; $script:bad++; return }
    $g = "$o\plate_1.gcode"
    if ($p.ExitCode -ne 0 -or -not (Test-Path $g)) {
        Write-Host "::error::${name}: exit code $($p.ExitCode), no G-code"; Get-Content "$o\log.txt", "$o\err.txt" -Tail 30; $script:bad++; return
    }
    $t = Get-Content $g -Raw
    $gr = [double]::Parse([regex]::Match($t, '; total filament used \[g\] = ([\d.]+)').Groups[1].Value, [cultureinfo]::InvariantCulture)
    $ti = [regex]::Match($t, '; estimated printing time \(normal mode\) = (.*)').Groups[1].Value.Trim()
    $ch = [regex]::Match($t, '; total filament change = (\d+)').Groups[1].Value
    Write-Host ("{0}: {1:n0} s, {2} g (Linux {3}), {4} (Linux {5}), changes {6} (Linux {7}), {8} lines" -f $name, $sw.Elapsed.TotalSeconds, $gr, $grams, $ti, $time, $ch, $changes, ($t -split "`n").Count)
    if ([math]::Abs($gr - $grams) -gt 0.01 * $grams) { Write-Host "::error::${name}: other weight than on Linux"; $script:bad++ }
}
Slice 'vyper' 1.97 '9m 34s' ''
Slice 'gradient' 73.98 '5h 17m 47s' '540'

Add-Type -AssemblyName System.Windows.Forms, System.Drawing, Microsoft.VisualBasic
function Picture($file) {
    $b = [Windows.Forms.SystemInformation]::VirtualScreen
    $i = New-Object Drawing.Bitmap $b.Width, $b.Height
    $gfx = [Drawing.Graphics]::FromImage($i)
    try { $gfx.CopyFromScreen($b.Left, $b.Top, 0, 0, $i.Size); $i.Save("$Out\$file.png") } catch { Write-Host "::warning::no picture: $_" }
    $gfx.Dispose(); $i.Dispose()
}
# $keys: pressed one after the other once the window is open, with a picture 25 seconds after each
function Window($name, $arguments, $seconds, $keys) {
    $p = if ($arguments) { Start-Process $exe -PassThru -ArgumentList $arguments } else { Start-Process $exe -PassThru }
    $null = $p.Handle
    foreach ($s in $seconds) {
        Start-Sleep $s
        Picture "$name-$s"
        if ($p.HasExited) { Write-Host "::error::window ${name}: closed by itself with code $($p.ExitCode)"; $script:bad++; return }
        $p.Refresh()
        Write-Host "window ${name}: running, title '$($p.MainWindowTitle)', answers: $($p.Responding), $([int]($p.WorkingSet64/1MB)) MB"
    }
    $n = 0
    foreach ($k in $keys) {
        $n++
        try { [Microsoft.VisualBasic.Interaction]::AppActivate($p.Id) } catch { Write-Host "::warning::window ${name}: not in front" }
        Start-Sleep 1; [Windows.Forms.SendKeys]::SendWait($k); Start-Sleep 25
        Picture "$name-key$n"
        if ($p.HasExited) { Write-Host "::error::window ${name}: closed after the keys '$k' with code $($p.ExitCode)"; $script:bad++; return }
        $p.Refresh(); Write-Host "window ${name}: after '$k' answers: $($p.Responding), $([int]($p.WorkingSet64/1MB)) MB"
    }
    $null = $p.CloseMainWindow(); Start-Sleep 5
    if (-not $p.HasExited) { $p.Kill() }
    Start-Sleep 3
}
# The setup assistant is a web page: its buttons are pressed through the debugging port of WebView2.
function Page($script) {
    $t = (Invoke-RestMethod 'http://127.0.0.1:9222/json') | Where-Object { $_.url -like '*guide*' } | Select-Object -First 1
    if (-not $t) { return $null }
    $ws = [Net.WebSockets.ClientWebSocket]::new(); $no = [Threading.CancellationToken]::None
    $ws.ConnectAsync($t.webSocketDebuggerUrl, $no).Wait()
    $q = @{ id = 1; method = 'Runtime.evaluate'; params = @{ expression = $script; returnByValue = $true } } | ConvertTo-Json -Depth 5 -Compress
    $ws.SendAsync([ArraySegment[byte]]::new([Text.Encoding]::UTF8.GetBytes($q)), [Net.WebSockets.WebSocketMessageType]::Text, $true, $no).Wait()
    $buf = [byte[]]::new(1MB); $text = ''
    do { $r = $ws.ReceiveAsync([ArraySegment[byte]]::new($buf), $no).Result; $text += [Text.Encoding]::UTF8.GetString($buf, 0, $r.Count) } until ($r.EndOfMessage)
    $ws.Dispose()
    $a = ($text | ConvertFrom-Json).result
    if ($a.exceptionDetails) { return "ERROR $($a.exceptionDetails.exception.description)" }
    $a.result.value
}
function Assistant($printer) {
    $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = '--remote-debugging-port=9222 --remote-allow-origins=*'
    $p = Start-Process $exe -PassThru; $null = $p.Handle
    Start-Sleep 30; Picture 'assistant-1'
    $steps = @(
        "document.querySelector('#StartBtn').click(); location.pathname",
        "ChooseRegion('Europe'); document.querySelector('#AcceptBtn').click(); location.pathname",
        "var b = document.querySelectorAll('input[model=`"$printer`"]'); b.forEach(x => { x.scrollIntoView(); if (!x.checked) x.click(); }); b.length + ' printers, ' + location.pathname",
        "document.querySelector('#AcceptBtn').click(); location.pathname",
        "document.querySelectorAll('input[filalist]').length + ' filaments, ' + Array.from(document.querySelectorAll('input[filalist]')).filter(x => x.checked).length + ' chosen, ' + location.pathname",
        "FinishGuide(); location.pathname")
    $n = 1
    foreach ($s in $steps) {
        $n++; Write-Host "assistant ${n}: $(Page $s)"; Start-Sleep 6; Picture "assistant-$n"
        if ($p.HasExited) { Write-Host "::error::assistant: the program ended with code $($p.ExitCode)"; $script:bad++; return }
    }
    Start-Sleep 15; Picture 'assistant-end'
    $null = $p.CloseMainWindow(); Start-Sleep 5
    if (-not $p.HasExited) { Write-Host "::warning::assistant: had to be ended"; $p.Kill() }
    $env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = $null
    Start-Sleep 3
    $c = Get-Content "$dir\data_dir\Snapmaker_Orca.conf" -Raw
    if ($c -notmatch [regex]::Escape($printer)) { Write-Host "::error::assistant: $printer is not in the settings"; $script:bad++ }
}
# what happens at a new user's: choose the printer, then open a model and slice it
Assistant 'Anycubic Vyper'
Window 'model' "`"$dir\resources\handy_models\OrcaToleranceTest.stl`"" @(25) @('^r')
Window 'project' "`"$tests\vyper.3mf`"" @(25) @('{ENTER}', '^r')
Window 'gradient' "`"$tests\gradient.3mf`"" @(25) @('{ENTER}', '^r')
Get-ChildItem "$dir\data_dir" -Recurse -Depth 1 | Select-Object -First 40 | Format-Table FullName, Length
Copy-Item "$dir\data_dir\log" "$Out\log" -Recurse -ErrorAction SilentlyContinue
if (Test-Path "$env:APPDATA\Snapmaker_Orca") { Write-Host "::warning::the program also wrote to $env:APPDATA\Snapmaker_Orca" }
Get-WinEvent -FilterHashtable @{LogName='Application'; Id=1000} -MaxEvents 5 -ErrorAction SilentlyContinue | Format-List TimeCreated, Message
exit $bad
