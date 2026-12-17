param([string]$GodotExe = $env:DEADAIR_GODOT)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Legacy = Join-Path $Root 'Legacy/game'
$Raw = Join-Path $Root 'Content/LegacyRaw'
$Models = Join-Path $Raw 'models'
$Manifest = Get-Content (Join-Path $PSScriptRoot 'ModelManifest.json') -Raw | ConvertFrom-Json
if (!(Test-Path (Join-Path $Legacy 'models'))) { throw 'Run git submodule update --init --recursive first.' }
New-Item -ItemType Directory -Force $Models | Out-Null
foreach ($Entry in $Manifest.original) {
    $Source = Join-Path (Join-Path $Legacy 'models') $Entry.name
    $Dest = Join-Path $Models $Entry.name
    if (!(Test-Path -LiteralPath $Source)) { throw "Missing original model $Source" }
    if ((Get-Item -LiteralPath $Source).Length -ne $Entry.bytes) { throw "Unexpected original model size: $Source" }
    $GitHash = & git -C (Join-Path $Root 'Legacy') hash-object -- "game/models/$($Entry.name)"
    if ($LASTEXITCODE -ne 0 -or $GitHash -ne $Entry.git_blob) { throw "Model differs from pinned original: $Source" }
    $Hash = (Get-FileHash -LiteralPath $Source -Algorithm SHA256).Hash
    if (!(Test-Path -LiteralPath $Dest) -or (Get-FileHash -LiteralPath $Dest -Algorithm SHA256).Hash -ne $Hash) {
        Copy-Item -LiteralPath $Source -Destination $Dest -Force
    }
    if ((Get-FileHash -LiteralPath $Dest -Algorithm SHA256).Hash -ne $Hash) { throw "Model copy mismatch: $Dest" }
}
Copy-Item -LiteralPath (Join-Path $Legacy 'CREDITS.txt') -Destination $Raw -Force
$Inputs = @((Join-Path $PSScriptRoot 'ExportWeaver.gd'),(Join-Path $Legacy 'weaver.gd'),(Join-Path $Legacy 'weaver_leg.gd'))
$Fingerprint = (($Inputs | ForEach-Object { (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash }) -join ':')
$Stamp = Join-Path $Models 'weaver-source.sha256'
$Missing = @($Manifest.generated | Where-Object { !(Test-Path -LiteralPath (Join-Path $Models $_)) })
if ($Missing.Count -eq 0 -and (Test-Path -LiteralPath $Stamp) -and (Get-Content -LiteralPath $Stamp -Raw).Trim() -eq $Fingerprint) {
    Write-Host 'Models: 27 byte-identical original files + 10 cached Weaver meshes.'
    return
}
if (!$GodotExe) {
    $Candidates = @(
        (Join-Path $env:USERPROFILE 'Documents/Godot_v4.8-stable_win64_console.exe'),
        (Join-Path $env:USERPROFILE 'Documents/Godot_v4.8-stable_win64.exe')
    )
    $GodotExe = $Candidates | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
if (!$GodotExe) {
    $Command = Get-Command godot4,godot -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($Command) { $GodotExe = $Command.Source }
}
if (!$GodotExe -or !(Test-Path -LiteralPath $GodotExe)) {
    throw 'Weaver export requires Godot 4.x once. Set DEADAIR_GODOT to the path of Godot.exe.'
}
$Temp = Join-Path ([System.IO.Path]::GetTempPath()) ("DeadAirMeshExport-" + [Guid]::NewGuid().ToString("N"))
$Out = Join-Path $Temp 'export'
New-Item -ItemType Directory -Force $Out,(Join-Path $Temp 'art') | Out-Null
try {
    @'
config_version=5
[application]
config/name="DeadAir Asset Export"
[rendering]
renderer/rendering_method="gl_compatibility"
'@ | Set-Content -LiteralPath (Join-Path $Temp 'project.godot') -Encoding ASCII
    foreach ($Name in @('weaver.gd','weaver_leg.gd','weaver_coat.gdshader','weaver_eye.gdshader')) {
        Copy-Item -LiteralPath (Join-Path $Legacy $Name) -Destination $Temp
    }
    Copy-Item -LiteralPath (Join-Path $Legacy 'art/patina.jpg') -Destination (Join-Path $Temp 'art')
    Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'ExportWeaver.gd') -Destination $Temp
    $Log = Join-Path $Root 'Saved/WeaverExport.log'
    New-Item -ItemType Directory -Force (Split-Path -Parent $Log) | Out-Null
    $Import = Start-Process -FilePath $GodotExe -ArgumentList @('--headless','--editor','--path',('"' + $Temp + '"'),'--import','--log-file',('"' + $Log + '"')) -Wait -PassThru
    if ($Import.ExitCode -ne 0) { throw "Godot import failed; see $Log" }
    $Export = Start-Process -FilePath $GodotExe -ArgumentList @('--headless','--path',('"' + $Temp + '"'),'--script','res://ExportWeaver.gd','--log-file',('"' + $Log + '"'),'--',('"' + $Out + '"')) -Wait -PassThru
    if ($Export.ExitCode -ne 0) { throw "Weaver export failed; see $Log" }
    foreach ($Name in $Manifest.generated) {
        $File = Join-Path $Out $Name
        if (!(Test-Path -LiteralPath $File) -or (Get-Item -LiteralPath $File).Length -lt 60) { throw "Missing $Name; see $Log" }
    }
    foreach ($Name in $Manifest.generated) { Copy-Item -LiteralPath (Join-Path $Out $Name) -Destination $Models -Force }
    Set-Content -LiteralPath $Stamp -Value $Fingerprint -Encoding ASCII
    Write-Host 'Models: 27 byte-identical original files + 10 meshes exported by the original Weaver generator.'
} finally { Remove-Item -LiteralPath $Temp -Recurse -Force }
