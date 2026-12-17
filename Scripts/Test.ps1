param([Parameter(Mandatory=$true)][string]$EngineRoot)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'DeadAir.uproject'
$Editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
if (!(Test-Path $Editor)) { throw "UnrealEditor-Cmd.exe not found" }
if (!(Test-Path (Join-Path $Root 'Content/Maps/Station06.umap'))) { throw "Run Setup.ps1 first" }
& $Editor $Project -unattended -nop4 -nosplash -NullRHI -ExecCmds="Automation RunTests DeadAir.Rules" -TestExit="Automation Test Queue Empty" -log
if ($LASTEXITCODE -ne 0) { throw "Unreal automation exited $LASTEXITCODE" }
Write-Host "Inspect Saved/Logs/DeadAir.log for individual automation results."
