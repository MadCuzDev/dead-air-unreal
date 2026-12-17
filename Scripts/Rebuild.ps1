<#
.SYNOPSIS
    Keep a built copy of Dead Air honest about the sources it came from.

.DESCRIPTION
    Compares write times to decide two things, then repairs whichever one fell behind:

      module - Binaries/Win64/UnrealEditor-DeadAir.dll against every source the
               Unreal Build Tool reads (Source/**, DeadAir.uproject, Plugins/**).
               A `git pull` rewrites those write times, so a pull makes this stale
               on its own, which is exactly the intent.

      content - Content/Maps/Station06.umap plus Content/DeadAirImported and
               Content/LegacyRaw against Scripts/ImportLegacy.py and the original
               mesh data under Legacy/game/models.

    Config/*.ini is deliberately not a build input: those are read at run time, so
    engine-generated config churn must not trigger a recompile.

    Exits 0 when everything is current or was refreshed, 1 when the build failed,
    2 when the asset import failed, 3 when a refresh is needed but a running game
    or editor holds the module open. Play.cmd uses that to decide whether to launch.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File Scripts\Rebuild.ps1 -EngineRoot "C:\Users\you\Epic Games\UE_5.8"
    Build and import only what fell behind, then return.

.EXAMPLE
    powershell -ExecutionPolicy Bypass -File Scripts\Rebuild.ps1 -EngineRoot "..." -CheckOnly
    Report what is stale without touching anything.
#>
param(
    [Parameter(Mandatory=$true)][string]$EngineRoot,
    [switch]$Force,
    [switch]$CheckOnly,
    [switch]$NoImport
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$Dll       = Join-Path $Root 'Binaries/Win64/UnrealEditor-DeadAir.dll'
$Map       = Join-Path $Root 'Content/Maps/Station06.umap'
$Imported  = Join-Path $Root 'Content/DeadAirImported'
$Raw       = Join-Path $Root 'Content/LegacyRaw'
$Models    = Join-Path $Root 'Legacy/game/models'
$Project   = Join-Path $Root 'DeadAir.uproject'
$Import    = Join-Path $PSScriptRoot 'ImportLegacy.py'
$Build     = Join-Path $EngineRoot 'Engine/Build/BatchFiles/Build.bat'
$EditorCmd = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$BuildLog  = Join-Path $Root 'Saved/Build.log'

function Get-Newest {
    param([string[]]$Paths, [string[]]$Include)
    $files = New-Object System.Collections.Generic.List[object]
    foreach ($p in $Paths) {
        if (-not (Test-Path -LiteralPath $p)) { continue }
        if ((Get-Item -LiteralPath $p).PSIsContainer) {
            $found = if ($Include) { Get-ChildItem -LiteralPath $p -Recurse -File -Include $Include }
                     else          { Get-ChildItem -LiteralPath $p -Recurse -File }
            $files.AddRange([object[]]@($found))
        } else {
            $files.Add((Get-Item -LiteralPath $p))
        }
    }
    if ($files.Count -eq 0) { return $null }
    return ($files | Sort-Object LastWriteTime -Descending | Select-Object -First 1)
}

function Describe($File) {
    if (-not $File) { return 'none' }
    return "{0}  {1:yyyy-MM-dd HH:mm:ss}" -f $File.Name, $File.LastWriteTime
}

foreach ($Tool in @($Build, $EditorCmd)) {
    if (-not (Test-Path -LiteralPath $Tool)) { Write-Host "engine : not found at $Tool"; exit 1 }
}

# ---- module freshness -------------------------------------------------------
$SourceNewest = Get-Newest -Paths @((Join-Path $Root 'Source'), $Project, (Join-Path $Root 'Plugins')) `
                           -Include @('*.cpp','*.c','*.h','*.inl','*.cs','*.uplugin','*.uproject')
$DllItem = if (Test-Path -LiteralPath $Dll) { Get-Item -LiteralPath $Dll } else { $null }
$NeedBuild = $Force.IsPresent
$Why = if ($Force.IsPresent) { 'refresh forced' } else { '' }
if (-not $DllItem) {
    $NeedBuild = $true; $Why = 'never compiled'
} elseif (-not $SourceNewest) {
    $Why = 'no sources found'
} elseif ($SourceNewest.LastWriteTime -gt $DllItem.LastWriteTime) {
    $NeedBuild = $true; $Why = 'newer than the module'
}
Write-Host ("module : {0}" -f $(if ($NeedBuild) { "STALE  ($Why)" } else { 'up to date' }))
Write-Host ("         newest input : {0}" -f (Describe $SourceNewest))
if ($DllItem) { Write-Host ("         compiled module: {0}" -f (Describe $DllItem)) }

# ---- imported content freshness --------------------------------------------
$AssetNewest = Get-Newest -Paths @($Map, $Imported, $Raw)
$ModelNewest = Get-Newest -Paths @($Models)
$ImportItem  = Get-Item -LiteralPath $Import
$NeedImport  = $Force.IsPresent
$AssetWhy    = if ($Force.IsPresent) { 'refresh forced' } else { '' }
$Manifest = Get-Content (Join-Path $PSScriptRoot 'ModelManifest.json') -Raw | ConvertFrom-Json
$MissingModels = @( (@($Manifest.original | ForEach-Object {$_.name}) + @($Manifest.generated) + @($Manifest.generated_layout)) | Where-Object { !(Test-Path (Join-Path $Raw "models/$_")) })
$MeshInputs = Get-Newest -Paths @((Join-Path $PSScriptRoot 'ExportWeaver.gd'),(Join-Path $PSScriptRoot 'ExportDeck.gd'),(Join-Path $PSScriptRoot 'PrepareModels.ps1'),(Join-Path $PSScriptRoot 'ModelManifest.json'),(Join-Path $Root 'Legacy/game/weaver.gd'),(Join-Path $Root 'Legacy/game/weaver_leg.gd'),(Join-Path $Root 'Legacy/game/world.gd'),(Join-Path $Root 'Legacy/game/sim.gd'))
$MeshStamp = Get-Newest -Paths @((Join-Path $Raw 'models/weaver-source.sha256'))
$MissingFonts = @('DMMono_400Regular.ttf','BarlowCondensed_700Bold.ttf','BebasNeue_400Regular.ttf' | Where-Object { -not (Test-Path (Join-Path $Raw "fonts/$_")) })
if (-not (Test-Path -LiteralPath $Map)) {
    $NeedImport = $true; $AssetWhy = 'Station06 map missing'
} elseif ($MissingModels.Count -gt 0 -or !$MeshStamp -or ($MeshInputs -and $MeshInputs.LastWriteTime -gt $MeshStamp.LastWriteTime)) {
    $NeedImport = $true; $AssetWhy = 'original model export/copy missing or stale'
} elseif ($MissingFonts.Count -gt 0) {
    $NeedImport = $true; $AssetWhy = 'legacy menu fonts missing'
} elseif (-not $AssetNewest) {
    $NeedImport = $true; $AssetWhy = 'no imported content found'
} elseif ($AssetNewest.LastWriteTime -lt $ImportItem.LastWriteTime) {
    $NeedImport = $true; $AssetWhy = 'ImportLegacy.py is newer than the content it wrote'
} elseif ($ModelNewest -and ($ModelNewest.LastWriteTime -gt $AssetNewest.LastWriteTime)) {
    $NeedImport = $true; $AssetWhy = 'original mesh data is newer than the copy it fed'
}
Write-Host ("content: {0}" -f $(if ($NeedImport) { "STALE  ($AssetWhy)" } else { 'up to date' }))
Write-Host ("         newest content : {0}" -f (Describe $AssetNewest))
Write-Host ("         import script  : {0}" -f (Describe $ImportItem))

if ($CheckOnly.IsPresent) {
    Write-Host $(if ($NeedBuild -or $NeedImport) { 'action   : rebuild needed, nothing done (-CheckOnly)' } else { 'action   : nothing to do' })
    exit 0
}

# ---- repair the module ------------------------------------------------------
# A running game or editor keeps the module mapped, so the linker cannot replace
# it. Say so plainly instead of letting the build die in a link error.
$Holders = @(Get-Process -Name UnrealEditor,UnrealEditor-Cmd -ErrorAction SilentlyContinue)
if (($NeedBuild -or ($NeedImport -and !$NoImport.IsPresent)) -and $Holders.Count -gt 0) {
    $Pids = ($Holders | ForEach-Object { $_.Id }) -join ', '
    Write-Host "build    : BLOCKED - UnrealEditor is running (pid $Pids) and holds UnrealEditor-DeadAir.dll open."
    Write-Host "           Close that window and run this again, or launch with /nobuild to start the stale build as-is."
    exit 3
}
if ($NeedBuild) {
    Write-Host 'building : DeadAirEditor Win64 Development'
    New-Item -ItemType Directory -Force (Split-Path -Parent $BuildLog) | Out-Null
    & $Build DeadAirEditor Win64 Development "-Project=$Project" -WaitMutex *>&1 | Tee-Object -FilePath $BuildLog | Out-Null
    if ($LASTEXITCODE -ne 0) {
        Write-Host "build    : FAILED (exit $LASTEXITCODE), full output in $BuildLog"
        Select-String -Path $BuildLog -Pattern 'error C|fatal error|Result:' |
            Select-Object -First 20 | ForEach-Object { Write-Host "           $($_.Line.Trim())" }
        exit 1
    }
    Write-Host 'build    : ok'
}

# ---- repair imported content ------------------------------------------------
if ($NeedImport -and -not $NoImport.IsPresent) {
    try { & (Join-Path $PSScriptRoot 'PrepareModels.ps1') } catch { Write-Host $_; exit 2 }
    Write-Host 'importing: legacy assets and Station06 map'
    & $EditorCmd $Project -run=pythonscript "-script=$Import" -unattended -nop4 -nosplash
    if ($LASTEXITCODE -ne 0) {
        Write-Host "import   : FAILED (exit $LASTEXITCODE), see Saved/Logs/DeadAir.log"
        exit 2
    }
    if (-not (Test-Path -LiteralPath $Map)) {
        Write-Host 'import   : FAILED (Station06 map still missing)'
        exit 2
    }
    Write-Host 'import   : ok'
} elseif ($NeedImport) {
    Write-Host 'import   : stale but skipped (-NoImport)'
}

if (-not $NeedBuild -and -not $NeedImport) { Write-Host 'action   : nothing was out of date' }
exit 0
