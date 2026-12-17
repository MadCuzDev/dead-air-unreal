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
$Inputs = @((Join-Path $PSScriptRoot 'ExportWeaver.gd'),(Join-Path $PSScriptRoot 'ExportDeck.gd'),(Join-Path $PSScriptRoot 'PrepareModels.ps1'),(Join-Path $Legacy 'weaver.gd'),(Join-Path $Legacy 'weaver_leg.gd'),(Join-Path $Legacy 'world.gd'),(Join-Path $Legacy 'sim.gd'))
$Fingerprint = (($Inputs | ForEach-Object { (Get-FileHash -LiteralPath $_ -Algorithm SHA256).Hash }) -join ':')
$Stamp = Join-Path $Models 'weaver-source.sha256'
$Generated = @($Manifest.generated) + @($Manifest.generated_layout)
$Missing = @($Generated | Where-Object { !(Test-Path -LiteralPath (Join-Path $Models $_)) })
if ($Missing.Count -eq 0 -and (Test-Path -LiteralPath $Stamp) -and (Get-Content -LiteralPath $Stamp -Raw).Trim() -eq $Fingerprint) {
    Write-Host 'Models: 27 byte-identical originals, cached Weaver meshes and original station layout.'
    return
}
if (!$GodotExe) {
    # A Godot download is usually unzipped into a folder that carries the executable's own
    # name, so a bare Test-Path accepts the folder and Start-Process then fails with an
    # opaque Win32 message. Search for files only, one level down as well as beside.
    $Look = @((Join-Path $env:USERPROFILE 'Documents'), $env:USERPROFILE, (Join-Path $env:LOCALAPPDATA 'Programs'), 'C:\Program Files')
    $Candidates = foreach ($Dir in $Look) {
        if (!(Test-Path -LiteralPath $Dir)) { continue }
        Get-ChildItem -LiteralPath $Dir -Filter 'Godot*console.exe' -File -Depth 1 -ErrorAction SilentlyContinue
        Get-ChildItem -LiteralPath $Dir -Filter 'Godot*win64.exe' -File -Depth 1 -ErrorAction SilentlyContinue
    }
    # Prefer the main build over the console wrapper: Start-Process -Wait then waits on the
    # process that actually runs the export and returns its exit code.
    $Files = @($Candidates | Where-Object { $_ -and -not $_.PSIsContainer })
    $Chosen = @($Files | Where-Object { $_.Name -notmatch 'console' } | Sort-Object FullName -Descending | Select-Object -First 1)
    if (!$Chosen) { $Chosen = @($Files | Sort-Object FullName -Descending | Select-Object -First 1) }
    $GodotExe = if ($Chosen) { $Chosen[0].FullName } else { $null }
}
if (!$GodotExe) {
    $Command = Get-Command godot4,godot -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($Command) { $GodotExe = $Command.Source }
}
if (!$GodotExe -or !(Test-Path -LiteralPath $GodotExe -PathType Leaf)) {
    throw 'Weaver export requires Godot 4.x once. Set DEADAIR_GODOT to the path of Godot.exe.'
}
Write-Host "Models:  exporting with $GodotExe"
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
    # Copy only source dependencies, not the original project or any generated state.
    Get-ChildItem -LiteralPath $Legacy -File | Where-Object { $_.Extension -in '.gd','.gdshader' } | Copy-Item -Destination $Temp
    Copy-Item -Path (Join-Path $Legacy 'art/*') -Destination (Join-Path $Temp 'art') -Recurse
    Copy-Item -LiteralPath (Join-Path $Legacy 'fonts') -Destination $Temp -Recurse
    foreach ($Name in @('ExportWeaver.gd','ExportDeck.gd')) { Copy-Item -LiteralPath (Join-Path $PSScriptRoot $Name) -Destination $Temp }
    # Capture pre-render SurfaceTool arrays without changing any generator
    # calculations or RNG calls. Never modify the checked-out Godot source.
    $Staged = Join-Path $Temp 'weaver.gd'
    $Source = Get-Content -LiteralPath $Staged -Raw
    if ([regex]::Matches($Source,'st\.commit\(\)').Count -ne 3) { throw 'Unexpected Weaver generator; review the export instrumentation.' }
    $Source = $Source.Replace('st.commit()','_export_commit()') + @'

var export_arrays={}
func _export_commit():
 var arrays=st.commit_to_arrays()
 var mesh=st.commit()
 export_arrays[mesh.get_instance_id()]=arrays
 return mesh
'@
    [System.IO.File]::WriteAllText($Staged,$Source,[System.Text.UTF8Encoding]::new($false))
    $Log = Join-Path $Root 'Saved/WeaverExport.log'
    New-Item -ItemType Directory -Force (Split-Path -Parent $Log) | Out-Null
    $Import = Start-Process -FilePath $GodotExe -ArgumentList @('--headless','--editor','--path',('"' + $Temp + '"'),'--import','--log-file',('"' + $Log + '"')) -Wait -PassThru
    if ($Import.ExitCode -ne 0) { throw "Godot import failed; see $Log" }
    $Export = Start-Process -FilePath $GodotExe -ArgumentList @('--headless','--path',('"' + $Temp + '"'),'--script','res://ExportWeaver.gd','--quit-after','600','--log-file',('"' + $Log + '"'),'--',('"' + $Out + '"')) -Wait -PassThru
    if ($Export.ExitCode -ne 0) { throw "Weaver export failed; see $Log" }
    foreach ($Name in $Generated) {
        $File = Join-Path $Out $Name
        if (!(Test-Path -LiteralPath $File) -or (Get-Item -LiteralPath $File).Length -lt 60) { throw "Missing $Name; see $Log" }
    }
    foreach ($Name in $Generated) { Copy-Item -LiteralPath (Join-Path $Out $Name) -Destination $Models -Force }
    Set-Content -LiteralPath $Stamp -Value $Fingerprint -Encoding ASCII
    Write-Host 'Models: 27 original files, 10 source-generated Weaver meshes, original quad and station layout.'
} finally { Remove-Item -LiteralPath $Temp -Recurse -Force }
