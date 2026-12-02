param([Parameter(Mandatory)][string]$Compiler,[Parameter(Mandatory)][string]$GraphicsMod,[string]$FTools,
    [string]$Proxy=(Join-Path $PSScriptRoot '../dist/d3d9.dll'))
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
$fixture=Join-Path $repo ('build/graphics-fixtures/'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path "$fixture/mods" | Out-Null
& $Compiler -std=c++20 -O2 -static -UNDEBUG (Join-Path $repo 'tests/graphics_integration.cpp') -ld3d9 -ldxguid -o "$fixture/Neuz.exe"
if($LASTEXITCODE){throw 'Graphics integration build failed'}
& $Compiler -std=c++20 -O2 -static -shared (Join-Path $repo 'tests/factory_audit.cpp') '-Wl,--kill-at' -o "$fixture/mods/ZZ-graphics-check.dll"
if($LASTEXITCODE){throw 'Factory audit build failed'}
Copy-Item -LiteralPath $Proxy -Destination "$fixture/d3d9.dll"
Copy-Item -LiteralPath $GraphicsMod -Destination "$fixture/mods/FENB.dll"
if($FTools){Copy-Item -LiteralPath $FTools -Destination "$fixture/mods/FTools.dll"}
[IO.File]::WriteAllText("$fixture/FENB.ini","[FENB]`nopen_on_start=0`n")
[IO.File]::WriteAllText("$fixture/flyff-modloader.diagnostics",'')
$arguments=if($FTools){'with-ftools'}else{'fenb'}
$process=Start-Process -FilePath "$fixture/Neuz.exe" -ArgumentList $arguments -WindowStyle Hidden -PassThru `
    -RedirectStandardOutput "$fixture/result.log" -RedirectStandardError "$fixture/error.log"
if(-not $process.WaitForExit(60000)){$process.Kill();throw 'Graphics integration timed out'}
Get-Content -LiteralPath "$fixture/result.log"
Get-Content -LiteralPath "$fixture/flyff-modloader.log"
if($process.ExitCode){Get-Content -LiteralPath "$fixture/error.log";throw "Graphics integration failed: $($process.ExitCode)"}
