param([Parameter(Mandatory=$true)][string]$Archive)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("DeadAirDLSS-" + [Guid]::NewGuid().ToString("N"))
try {
    Expand-Archive -LiteralPath $Archive -DestinationPath $Tmp
    $Candidates = @(Get-ChildItem -LiteralPath $Tmp -Recurse -Filter DLSS.uplugin -File)
    if ($Candidates.Count -ne 1) { throw "Expected one DLSS.uplugin in the official UE 5.8 zip" }
    $Folder = $Candidates[0].Directory
    $Plugins = Join-Path $Root "Plugins"
    New-Item -ItemType Directory -Force $Plugins | Out-Null
    $Source = $Folder.Parent.FullName
    $Names = @("DLSS","StreamlineCore","StreamlineDLSSG","StreamlineReflex")
    foreach ($Name in $Names) {
        $Dir = Join-Path $Source $Name
        if (Test-Path (Join-Path $Dir "$Name.uplugin")) {
            $Dest = Join-Path $Plugins $Name
            if (Test-Path $Dest) { throw "Existing $Dest; remove or back up before installing a different release" }
        }
    }
    foreach ($Name in $Names) {
        $Dir = Join-Path $Source $Name
        if (Test-Path (Join-Path $Dir "$Name.uplugin")) { Copy-Item -LiteralPath $Dir -Destination $Plugins -Recurse }
    }
    Write-Host "Vendor plugin copied. Enable DLSS in the editor if not auto-enabled. Run Setup.ps1 again."
} finally {
    if (Test-Path $Tmp) { Remove-Item -LiteralPath $Tmp -Recurse -Force }
}
