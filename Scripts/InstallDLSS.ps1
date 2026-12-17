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
    $Project = Join-Path $Root "DeadAir.uproject"
    $Json = Get-Content -LiteralPath $Project -Raw | ConvertFrom-Json
    foreach ($Name in $Names) {
        if (Test-Path (Join-Path (Join-Path $Plugins $Name) "$Name.uplugin")) {
            $Existing = @($Json.Plugins | Where-Object Name -eq $Name)
            if ($Existing.Count -eq 0) { $Json.Plugins = @($Json.Plugins) + @([PSCustomObject]@{Name=$Name;Enabled=$true;PlatformAllowList=@("Win64")}) }
            else { $Existing | ForEach-Object { $_.Enabled = $true } }
        }
    }
    [System.IO.File]::WriteAllText($Project, ($Json | ConvertTo-Json -Depth 20), [System.Text.UTF8Encoding]::new($false))
    Write-Host "Vendor plugins copied and enabled locally. Run Setup.ps1 again. Do not commit local plugin-enable entries unless teammates also install the vendor ZIP."
} finally {
    if (Test-Path $Tmp) { Remove-Item -LiteralPath $Tmp -Recurse -Force }
}
