param(
    [Parameter(Mandatory=$true)][string]$EngineRoot,
    [switch]$NoLaunch
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
function Check-Native([string]$Stage) { if ($LASTEXITCODE -ne 0) { throw "$Stage failed (exit $LASTEXITCODE)." } }
git submodule update --init --recursive
Check-Native "Legacy checkout"
if (-not (Test-Path "Legacy/game/models")) { throw "Original mesh data missing" }
$Raw = Join-Path $Root 'Content/LegacyRaw'
New-Item -ItemType Directory -Force $Raw | Out-Null
Copy-Item -Path "Legacy/game/models" -Destination $Raw -Recurse -Force
Copy-Item -Path "Legacy/game/CREDITS.txt" -Destination $Raw -Force
$Project = Join-Path $Root 'DeadAir.uproject'
$Build = Join-Path $EngineRoot 'Engine/Build/BatchFiles/Build.bat'
$EditorCmd = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$Editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe'
foreach($Tool in @($Build,$EditorCmd,$Editor)) { if (!(Test-Path $Tool)) { throw "Missing $Tool" } }
& $Build DeadAirEditor Win64 Development "-Project=$Project" -WaitMutex
Check-Native "Unreal editor build"
$Import = Join-Path $PSScriptRoot 'ImportLegacy.py'
& $EditorCmd $Project -run=pythonscript "-script=$Import" -unattended -nop4 -nosplash
Check-Native "Legacy asset and map import"
if (!(Test-Path (Join-Path $Root 'Content/Maps/Station06.umap'))) { throw "Generated map missing; inspect Saved/Logs." }
if (-not $NoLaunch) { Start-Process -FilePath $Editor -ArgumentList ('"' + $Project + '"') }
