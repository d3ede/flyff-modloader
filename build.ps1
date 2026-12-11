param([Parameter(Mandatory)][string]$Compiler,[switch]$Tests,[string]$OutputDirectory='dist')
$ErrorActionPreference='Stop'
Push-Location -LiteralPath $PSScriptRoot
try {
    New-Item -ItemType Directory -Force -Path $OutputDirectory,build | Out-Null
    $options=@('-std=c++20','-O2','-static','-Wall','-Wextra','-Isrc','-Iinclude','-UNDEBUG')
    & $Compiler @options -shared src/loader.cpp src/proxy.cpp src/system.cpp src/factories.cpp src/updates.cpp src/update_network.cpp src/d3d9.def '-Wl,--kill-at,--exclude-all-symbols' -lwinhttp -lbcrypt -o "$OutputDirectory/d3d9.dll"
    if($LASTEXITCODE){throw 'Modloader build failed'}
    node tools/verify-binary.mjs "$OutputDirectory/d3d9.dll"
    if($LASTEXITCODE){throw 'Modloader binary verification failed'}
    Copy-Item -LiteralPath README.md,README.ru.md,LICENSE -Destination $OutputDirectory -Force
    Copy-Item -LiteralPath licenses -Destination $OutputDirectory -Recurse -Force
    New-Item -ItemType Directory -Force -Path "$OutputDirectory/mods" | Out-Null
    if($Tests) {
        & $Compiler @options tests/forwarding_abi.cpp src/proxy.cpp -o build/forwarding-abi.exe
        if($LASTEXITCODE){throw 'Forwarding ABI fixture build failed'}
        & './build/forwarding-abi.exe'
        if($LASTEXITCODE){throw 'Forwarding ABI fixture failed'}
        & $Compiler @options -shared tests/plugin.cpp '-Wl,--kill-at' -o build/fixture.dll
        if($LASTEXITCODE){throw 'Plugin fixture build failed'}
        & $Compiler @options tests/integration.cpp -ld3d9 -o build/fixture.exe
        if($LASTEXITCODE){throw 'Integration fixture build failed'}
        & $Compiler @options -shared tests/update_plugin.cpp '-Wl,--kill-at' -o build/update-plugin.dll
        if($LASTEXITCODE){throw 'Update ABI fixture build failed'}
        & $Compiler @options -shared tests/failing_update.cpp -o build/failing-mod.dll
        if($LASTEXITCODE){throw 'Failing module fixture build failed'}
        & $Compiler @options tests/updates_test.cpp src/updates.cpp src/update_network.cpp -lwinhttp -lbcrypt -o build/mod-contract-tests.exe
        if($LASTEXITCODE){throw 'Update transaction fixture build failed'}
        $updateRoot=Join-Path $PSScriptRoot ('build/update-fixtures/'+[guid]::NewGuid().ToString('N'))
        & './build/mod-contract-tests.exe' $updateRoot (Join-Path $PSScriptRoot 'build/fixture.dll') (Join-Path $PSScriptRoot 'build/update-plugin.dll') (Join-Path $PSScriptRoot 'build/failing-mod.dll')
        if($LASTEXITCODE){throw 'Update transaction fixture failed'}
        foreach($mode in @('empty','populated','managed','inert')) {
            # A fresh unique test root preserves all previous local files and data.
            $folder=Join-Path $PSScriptRoot ('build/fixtures/'+[guid]::NewGuid().ToString('N')+'/проверка')
            New-Item -ItemType Directory -Force -Path $folder | Out-Null
            Copy-Item -LiteralPath "$OutputDirectory/d3d9.dll" -Destination $folder
            $name=if($mode -eq 'inert'){'launcher.exe'}else{'Neuz.exe'}
            Copy-Item -LiteralPath build/fixture.exe -Destination (Join-Path $folder $name)
            if($mode -eq 'populated' -or $mode -eq 'managed') {
                if($mode -eq 'managed'){[IO.File]::WriteAllText("$folder/flyff-modloader.updates",'')}
                New-Item -ItemType Directory -Force -Path "$folder/mods/subdirectory" | Out-Null
                [IO.File]::WriteAllText("$folder/flyff-modloader.diagnostics",'')
                [IO.File]::WriteAllText("$folder/mods/00-broken.dll",'invalid PE fixture')
                foreach($plugin in @('Z-last.DLL','2-beta.dll','10-alpha.ASI','Я.asi','ignored.txt','subdirectory/not-loaded.dll')) {
                    Copy-Item -LiteralPath build/fixture.dll -Destination (Join-Path "$folder/mods" $plugin)
                }
            }
            $process=Start-Process -FilePath (Join-Path $folder $name) -ArgumentList $mode -WorkingDirectory $PSScriptRoot -WindowStyle Hidden -PassThru
            if(-not $process.WaitForExit(20000)){$process.Kill();throw "Fixture timed out: $mode"}
            if($process.ExitCode){throw "Fixture failed: $mode ($($process.ExitCode))"}
            Write-Output "Import-time integration passed: $mode"
        }
    }
} finally {Pop-Location}
