# Tests windows-installer.nsi with two small stand-in versions of the program: install, update while it runs, refuse, uninstall.
# windows-installer-test.ps1 -Out <folder for the pictures>. Only for a test machine: it uses the real folders of the user.
param([string]$Out = "installer-test")
$ErrorActionPreference = 'Stop'
$here = $PSScriptRoot
$Out = (New-Item -ItemType Directory -Force $Out).FullName
$work = Join-Path $env:TEMP 'trolli-installer-test'
$icon = (Resolve-Path (Join-Path $here '..\..\..\resources\images\Snapmaker_Orca.ico')).Path
$license = (Resolve-Path (Join-Path $here '..\..\..\LICENSE.txt')).Path
$dir = Join-Path $env:LOCALAPPDATA 'Programs\Trolli Slicer'
$settings = Join-Path $env:APPDATA 'Trolli Slicer'
$reg = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Trolli Slicer'
$startmenu = Join-Path ([Environment]::GetFolderPath('Programs')) 'Trolli Slicer.lnk'
$desktop = Join-Path ([Environment]::GetFolderPath('Desktop')) 'Trolli Slicer.lnk'
$exe = Join-Path $dir 'Trolli Slicer.exe'
$bad = 0
function Check($what, $ok) { if ($ok) { "ok     $what" } else { "::error::FAILED $what"; $script:bad++ } }
if (Test-Path $dir) { throw "$dir exists already" }

$csc = "$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe"
foreach ($v in '1.0.0', '1.0.1') {
    $s = (New-Item -ItemType Directory -Force "$work\$v\resources\sub folder").FullName
    # runs for as many seconds as its parameter says, and notes its start
    "class P { static void Main(string[] a) { System.IO.File.AppendAllText(System.IO.Path.GetTempPath() + `"trolli-started.txt`", `"$v\n`"); System.Threading.Thread.Sleep(1000 * (a.Length > 0 ? int.Parse(a[0]) : 2)); } }" | Set-Content "$work\$v.cs"
    & $csc /nologo /target:winexe "/out:$work\$v\Trolli Slicer.exe" "$work\$v.cs"
    if ($LASTEXITCODE) { throw 'csc' }
    $v | Set-Content "$s\version.txt"
    $v | Set-Content "$work\$v\resources\only $v.txt"
    Copy-Item $license "$work\$v\LICENSE.txt"
    & "$here\windows-installer.ps1" -Source "$work\$v" -Version $v -Output "$work\setup-$v.exe" -Icon $icon
}
function Setup($v, $arguments) { $p = Start-Process "$work\setup-$v.exe" -ArgumentList $arguments -PassThru; $null = $p.Handle; $p }
function Version { Get-Content "$dir\resources\sub folder\version.txt" -ErrorAction SilentlyContinue }

# 1. install
$p = Setup '1.0.0' '/S'; $p.WaitForExit()
Check 'install: exit code 0' ($p.ExitCode -eq 0)
Check 'install: files' ((Version) -eq '1.0.0' -and (Test-Path $exe) -and (Test-Path "$dir\Uninstall.exe") -and (Get-Content "$dir\installed.txt") -eq '1.0.0')
Check 'install: shortcuts' ((Test-Path $startmenu) -and (Test-Path $desktop))
Check 'install: listed under Apps' ((Get-ItemProperty $reg).DisplayVersion -eq '1.0.0')

# 2. update while the program is still closing
New-Item -ItemType Directory -Force $settings | Out-Null
'mine' | Set-Content "$settings\my preset.txt"
'mine' | Set-Content "$dir\my file.txt"
Remove-Item $desktop
$log = "$env:TEMP\trolli-started.txt"; if (Test-Path $log) { Remove-Item $log }
$app = Start-Process $exe -ArgumentList '6' -PassThru
Start-Sleep 1
$p = Setup '1.0.1' '/UPDATE'
Start-Sleep 3
Check 'update: waits for the program' (-not $p.HasExited -and (Version) -eq '1.0.0')
Check 'update: finished' ($p.WaitForExit(60000))
Start-Sleep 1
Check 'update: exit code 0' ($p.ExitCode -eq 0)
Check 'update: new files' ((Version) -eq '1.0.1' -and (Test-Path "$dir\resources\only 1.0.1.txt"))
Check 'update: old files are gone' (-not (Test-Path "$dir\resources\only 1.0.0.txt"))
Check 'update: own files and settings stay' ((Test-Path "$dir\my file.txt") -and (Test-Path "$settings\my preset.txt"))
Check 'update: deleted shortcut stays deleted' (-not (Test-Path $desktop))
Check 'update: started again' ((Get-Content $log | Select-Object -Last 1) -eq '1.0.1')
Check 'update: listed under Apps' ((Get-ItemProperty $reg).DisplayVersion -eq '1.0.1')
Start-Sleep 3

# 3. refuses
$app = Start-Process $exe -ArgumentList '8' -PassThru
Start-Sleep 1
$p = Setup '1.0.0' '/S'; $p.WaitForExit()
Check 'running program: refused' ($p.ExitCode -eq 5 -and (Version) -eq '1.0.1')
$app.WaitForExit()
New-Item -ItemType Directory -Force "$work\foreign" | Out-Null
'x' | Set-Content "$work\foreign\x.txt"
$p = Setup '1.0.0' "/S /D=$work\foreign"; $p.WaitForExit()
Check 'folder with other files: refused' ($p.ExitCode -eq 4 -and (Get-ChildItem "$work\foreign").Count -eq 1)

# 4. how it looks
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$p = Setup '1.0.1' '/NCRC'; Start-Sleep 4
$b = [Windows.Forms.SystemInformation]::VirtualScreen
$i = New-Object Drawing.Bitmap $b.Width, $b.Height
$g = [Drawing.Graphics]::FromImage($i)
try { $g.CopyFromScreen($b.Left, $b.Top, 0, 0, $i.Size); $i.Save("$Out\welcome.png") } catch { "::warning::no picture: $_" }
Check 'window: open' (-not $p.HasExited)
$p.Kill(); $p.WaitForExit()

# 5. uninstall
$p = Start-Process "$dir\Uninstall.exe" -ArgumentList '/S' -PassThru; $p.WaitForExit()
for ($n = 0; $n -lt 40 -and (Test-Path $reg); $n++) { Start-Sleep -Milliseconds 500 } # it goes on as a copy
Start-Sleep 1
Check 'uninstall: program gone' (-not (Test-Path $exe) -and -not (Test-Path "$dir\resources") -and -not (Test-Path "$dir\Uninstall.exe"))
Check 'uninstall: own files and settings stay' ((Test-Path "$dir\my file.txt") -and (Test-Path "$settings\my preset.txt"))
Check 'uninstall: no longer listed' (-not (Test-Path $reg) -and -not (Test-Path $startmenu))
"$bad failed"
exit $bad
