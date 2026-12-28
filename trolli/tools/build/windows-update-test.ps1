# The real setup on a clean Windows computer: install, first start, update message, "Update now", uninstall.
#   windows-update-test.ps1 -Setup <setup.exe> -Release <release.json> -Expect installs|fails -Out <folder for pictures>
# <release.json> is what GitHub would answer about the newest release; the program reads it instead of asking GitHub.
# "fails": the file named in it does not exist, so the program has to say so and change nothing.
# "installs": without <release.json>. The version number inside the installed program is lowered to 0.5.2 first; then it
# asks GitHub like at every user, and has to download and install the newest public release and start it again.
param([Parameter(Mandatory)][string]$Setup, [string]$Release = '', [string]$Expect = 'fails', [string]$Out = 'update-test')
$ErrorActionPreference = 'Stop'
$Out = (New-Item -ItemType Directory -Force $Out).FullName
$dir = Join-Path $env:LOCALAPPDATA 'Programs\Trolli Slicer'; $exe = Join-Path $dir 'Trolli Slicer.exe'
$settings = Join-Path $env:APPDATA 'Trolli Slicer'; $conf = Join-Path $settings 'Snapmaker_Orca.conf'
$reg = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Trolli Slicer'
$bad = 0
function Check($what, $ok) { if ($ok) { Write-Host "ok     $what" } else { Write-Host "::error::FAILED $what"; $script:bad++ } }
if (Test-Path $dir) { throw "$dir exists already" }
Add-Type -AssemblyName System.Windows.Forms, System.Drawing, Microsoft.VisualBasic
Add-Type @'
using System; using System.Text; using System.Collections.Generic; using System.Runtime.InteropServices;
public static class Win {
  delegate bool Each(IntPtr h, IntPtr p); [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Rt, B; }
  [DllImport("user32.dll")] static extern bool EnumWindows(Each e, IntPtr p);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr h, out uint p);
  [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] static extern void mouse_event(uint f, uint x, uint y, uint d, IntPtr e);
  public static List<string> Of(uint pid) { var l = new List<string>(); EnumWindows((h, p) => { uint q; GetWindowThreadProcessId(h, out q); if (q == pid && IsWindowVisible(h)) { var s = new StringBuilder(300); GetWindowText(h, s, 300); R r; GetWindowRect(h, out r); if (r.Rt - r.L > 60) l.Add(h + "|" + s + "|" + r.L + "|" + r.T + "|" + r.Rt + "|" + r.B); } return true; }, IntPtr.Zero); return l; }
  public static void Click(long h, int x, int y) { SetForegroundWindow(new IntPtr(h)); System.Threading.Thread.Sleep(400); SetCursorPos(x, y); System.Threading.Thread.Sleep(300); mouse_event(2, 0, 0, 0, IntPtr.Zero); System.Threading.Thread.Sleep(80); mouse_event(4, 0, 0, 0, IntPtr.Zero); }
}
'@
function Picture($file) {
    $b = [Windows.Forms.SystemInformation]::VirtualScreen; $i = New-Object Drawing.Bitmap $b.Width, $b.Height; $g = [Drawing.Graphics]::FromImage($i)
    try { $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $i.Size); $i.Save("$Out\$file.png") } catch { Write-Host "::warning::no picture: $_" }
}
function Find($process, $title, $seconds) {
    for ($n = 0; $n -lt 2 * $seconds; $n++) {
        if ($process.HasExited) { return $null }
        $w = [Win]::Of($process.Id) | Where-Object { $_.Split('|')[1] -like $title } | Select-Object -First 1
        if ($w) { return $w.Split('|') }
        Start-Sleep -Milliseconds 500
    }
}
function Page($script) {
    $t = (Invoke-RestMethod 'http://127.0.0.1:9222/json') | Where-Object { $_.url -like '*guide*' } | Select-Object -First 1
    if (-not $t) { return $null }
    $ws = [Net.WebSockets.ClientWebSocket]::new(); $no = [Threading.CancellationToken]::None
    $ws.ConnectAsync($t.webSocketDebuggerUrl, $no).Wait()
    $q = @{ id = 1; method = 'Runtime.evaluate'; params = @{ expression = $script; returnByValue = $true } } | ConvertTo-Json -Depth 5 -Compress
    $ws.SendAsync([ArraySegment[byte]]::new([Text.Encoding]::UTF8.GetBytes($q)), [Net.WebSockets.WebSocketMessageType]::Text, $true, $no).Wait()
    $buf = [byte[]]::new(1MB); $null = $ws.ReceiveAsync([ArraySegment[byte]]::new($buf), $no).Result; $ws.Dispose()
}

# 1. install, like a double click but without the pages
$p = Start-Process $Setup -ArgumentList '/S' -PassThru; $null = $p.Handle; $p.WaitForExit()
Check 'setup: exit code 0' ($p.ExitCode -eq 0)
$version = (Get-Content "$dir\installed.txt").Trim(); Write-Host "installed: $version, $((Get-ChildItem $dir -Recurse -File).Count) files"
Check 'setup: program is there' (Test-Path $exe)
Check 'setup: no settings folder next to the program' (-not (Test-Path "$dir\data_dir"))

$original = Get-ChildItem $dir -File | Where-Object { $_.Extension -in '.exe', '.dll' } | Get-FileHash
if ($Expect -eq 'installs') {
    $one = [Text.Encoding]::GetEncoding(28591); $n = 0
    foreach ($f in Get-ChildItem $dir -File | Where-Object { $_.Extension -in '.exe', '.dll' -and $_.Name -ne 'Uninstall.exe' }) {
        $b = $one.GetString([IO.File]::ReadAllBytes($f.FullName)); $c = $b
        foreach ($q in "$version`0", (($version.ToCharArray() -join "`0") + "`0`0`0")) { $c = $c.Replace($q, $q.Substring(0, $q.LastIndexOf('3')) + '2' + $q.Substring($q.LastIndexOf('3') + 1)) }
        if (-not [string]::Equals($b, $c, 'Ordinal')) { [IO.File]::WriteAllBytes($f.FullName, $one.GetBytes($c)); $n++; Write-Host "made older: $($f.Name)" }
    }
    '0.5.2' | Set-Content "$dir\installed.txt"
    Check 'the installed program was made older' ($n -gt 0)
}

# 2. first start: the assistant, with the Anycubic Vyper
$env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = '--remote-debugging-port=9222 --remote-allow-origins=*'
$p = Start-Process $exe -PassThru; $null = $p.Handle; Start-Sleep 30; Picture '1-first-start'
foreach ($s in "document.querySelector('#StartBtn').click()", "ChooseRegion('Europe'); document.querySelector('#AcceptBtn').click()",
    "document.querySelectorAll('input[model=`"Anycubic Vyper`"]').forEach(x => { if (!x.checked) x.click(); })", "document.querySelector('#AcceptBtn').click()", "1", "FinishGuide()") { Page $s; Start-Sleep 6 }
Start-Sleep 10; Picture '2-after-assistant'
$null = $p.CloseMainWindow(); if (-not $p.WaitForExit(15000)) { $p.Kill() }
$env:WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS = $null
Check 'settings are in %APPDATA%\Trolli Slicer' (Test-Path $conf)
Check 'nothing in the folder of Snapmaker Orca' (-not (Test-Path "$env:APPDATA\Snapmaker_Orca"))
Check 'the assistant saved the Vyper' ((Get-Content $conf -Raw) -match 'Anycubic Vyper')

# 3. the update message at the start
$t = Get-Content $conf -Raw; $t = $t.Substring(0, $t.LastIndexOf('}') + 1); $j = $t | ConvertFrom-Json -AsHashtable
if ($Release) { $j.app.update_check_url = 'file:///' + (Resolve-Path $Release).Path.Replace('\', '/') }
[IO.File]::WriteAllText($conf, ($j | ConvertTo-Json -Depth 30) + "`n")
'mine' | Set-Content "$settings\my file.txt"
$first = Start-Process $exe -PassThru; $null = $first.Handle
$w = Find $first 'Update available*' 60; Start-Sleep 3; Picture '3-update-message'
[Win]::Of($first.Id) | ForEach-Object { Write-Host "window: $_" }
Check 'the update message comes by itself' ($null -ne $w)
if ($w) {
    # "Update now" is the left one of the two buttons at the lower right
    $r = [int]$w[4]; $b = [int]$w[5]; [Win]::Click([long]$w[0], $r - $env:BUTTON_X, $b - $env:BUTTON_Y); Start-Sleep 2; Picture '4-after-click'
    if ($Expect -eq 'fails') {
        $m = Find $first 'Update' 60; Start-Sleep 1; Picture '5-failed'
        Check 'says that the download did not work' ($null -ne $m)
        Check 'program still runs' (-not $first.HasExited)
        Check 'nothing was changed' ((Get-Content "$dir\installed.txt").Trim() -eq $version)
        $first.Kill(); $first.WaitForExit()
    } else {
        $stamp = (Get-Item "$dir\installed.txt").LastWriteTimeUtc
        for ($n = 1; $n -le 6 -and -not $first.HasExited; $n++) { Start-Sleep 10; Picture "5-download-$n" }
        Check 'the old program closed itself' ($first.WaitForExit(120000))
        Start-Sleep 5; Picture '6-installing'
        $new = $null; for ($n = 0; $n -lt 90 -and -not $new; $n++) { Start-Sleep 2; $new = Get-Process 'Trolli Slicer' -ErrorAction SilentlyContinue | Select-Object -First 1 }
        Check "version $version is installed" ((Get-Content "$dir\installed.txt").Trim() -eq $version)
        $now = Get-ChildItem $dir -File | Where-Object { $_.Extension -in '.exe', '.dll' } | Get-FileHash
        Check 'all program files are the real ones again' (-not (Compare-Object ($original | ForEach-Object { "$($_.Path) $($_.Hash)" }) ($now | ForEach-Object { "$($_.Path) $($_.Hash)" })))
        Check 'the setup ran' ((Get-Item "$dir\installed.txt").LastWriteTimeUtc -gt $stamp)
        Check 'the new program started by itself' ($null -ne $new)
        Start-Sleep 30; Picture '7-after-update'
        Check 'own settings are still there' ((Test-Path "$settings\my file.txt") -and (Get-Content $conf -Raw) -match 'Anycubic Vyper')
        if ($new) { $new.Kill(); $new.WaitForExit() }
    }
}
Copy-Item "$settings\log" "$Out\log" -Recurse -ErrorAction SilentlyContinue

# 4. uninstall
Get-Process 'Trolli Slicer' -ErrorAction SilentlyContinue | Stop-Process -Force; Start-Sleep 2
$p = Start-Process "$dir\Uninstall.exe" -ArgumentList '/S' -PassThru; $p.WaitForExit()
for ($n = 0; $n -lt 120 -and (Test-Path $reg); $n++) { Start-Sleep -Milliseconds 500 }
Start-Sleep 2
Check 'uninstall: program gone' (-not (Test-Path $exe) -and -not (Test-Path "$dir\resources"))
Check 'uninstall: settings stay' (Test-Path $conf)
Write-Host "$bad failed"
exit $bad
