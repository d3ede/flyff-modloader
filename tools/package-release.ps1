param([Parameter(Mandatory)][string]$Compiler,[Parameter(Mandatory)][ValidatePattern('^f[1-9][0-9]*$')][string]$Version)
$ErrorActionPreference='Stop'
$repo=Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $repo
try {
    $changes=git status --porcelain
    if($LASTEXITCODE -or $changes){throw 'Commit source changes before packaging'}
    $revision=git rev-parse HEAD
    if($LASTEXITCODE){throw 'Cannot determine source revision'}
    $work=Join-Path $repo ('build/release-'+[guid]::NewGuid().ToString('N'))
    $stage=Join-Path $work 'package'
    & (Join-Path $repo 'build.ps1') -Compiler $Compiler -Tests -OutputDirectory (Join-Path $work 'bin')
    if($LASTEXITCODE){throw 'Release checks failed'}
    New-Item -ItemType Directory -Force -Path $stage | Out-Null
    $files=@('d3d9.dll','README.md','README.ru.md','LICENSE','docs/MODS.md','docs/UPDATES.md','include/flyff_mod_updates.h')
    $files+=@(Get-ChildItem -LiteralPath (Join-Path $repo 'licenses') -File | ForEach-Object {'licenses/'+$_.Name})
    foreach($relative in $files){
        $source=if($relative -eq 'd3d9.dll'){Join-Path $work 'bin/d3d9.dll'}else{Join-Path $repo $relative}
        $target=Join-Path $stage $relative
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $target) | Out-Null
        Copy-Item -LiteralPath $source -Destination $target
    }
    [ordered]@{version=$Version;revision=$revision.Trim();platform='windows-x86';dllSha256=(Get-FileHash -LiteralPath (Join-Path $stage 'd3d9.dll')).Hash} | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $stage 'build-info.json') -Encoding utf8
    $files+='build-info.json'
    $actual=@(Get-ChildItem -LiteralPath $stage -File -Recurse | ForEach-Object {[IO.Path]::GetRelativePath($stage,$_.FullName).Replace('\','/')})
    if(Compare-Object ($files | Sort-Object) ($actual | Sort-Object)){throw 'Package allowlist mismatch'}
    if(@($actual | Where-Object {($_ -match '\.(dll|asi|exe)$') -and $_ -ne 'd3d9.dll'}).Count){throw 'Package contains a mod or executable'}
    New-Item -ItemType Directory -Force -Path artifacts | Out-Null
    $archive=Join-Path $repo "artifacts/flyff-modloader-$Version-windows-x86.zip"
    if(Test-Path -LiteralPath $archive){throw 'Release archive already exists; preserve the previous build'}
    Compress-Archive -LiteralPath @(Get-ChildItem -LiteralPath $stage | ForEach-Object {$_.FullName}) -DestinationPath $archive
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip=[IO.Compression.ZipFile]::OpenRead($archive)
    try {
        $entries=@($zip.Entries | Where-Object {-not $_.FullName.EndsWith('/')} | ForEach-Object {$_.FullName.Replace('\','/')})
        if(Compare-Object ($files | Sort-Object) ($entries | Sort-Object)){throw 'Archive allowlist mismatch'}
        foreach($entry in $zip.Entries | Where-Object {-not $_.FullName.EndsWith('/')}){
            $stream=$entry.Open()
            try {$hasher=[Security.Cryptography.SHA256]::Create();try {$hash=[Convert]::ToHexString($hasher.ComputeHash($stream))}finally{$hasher.Dispose()}}finally{$stream.Dispose()}
            if($hash -ne (Get-FileHash -LiteralPath (Join-Path $stage $entry.FullName)).Hash){throw 'Archive entry hash mismatch'}
        }
    } finally {$zip.Dispose()}
    $sum=(Get-FileHash -LiteralPath $archive).Hash.ToLowerInvariant()+'  '+[IO.Path]::GetFileName($archive)
    [IO.File]::WriteAllText($archive+'.sha256',$sum+"`n",[Text.UTF8Encoding]::new($false))
    Write-Output "Verified clean release: $archive ($revision)"
} finally {Pop-Location}
