# Reproduce the local royalty-free pack without distributing the model in Git.
# See Docs/Revuelto.md. The normal game build never accesses the asset service.
param(
    [string]$Blender,
    [string]$Editor = "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe",
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Blender) {
    $Blender = (Get-ChildItem "$HOME/AppData/Local/Programs/Blender Foundation/*/blender.exe" |
        Sort-Object FullName | Select-Object -Last 1).FullName
}
function Invoke-VehicleBlender([string]$Script, [string[]]$Options) {
    & $Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$PSScriptRoot/$Script" -- @Options
    if ($LASTEXITCODE) { throw "Blender failed in $Script" }
}
Push-Location -LiteralPath $root
try {
    $source = Join-Path $root 'Saved/Rev/Revuelto.blend'
    if (!$CheckOnly -and !(Test-Path -LiteralPath $source)) {
        New-Item -ItemType Directory -Force -Path (Split-Path $source) | Out-Null
        $url = 'https://www.blendkit.com/api/v1/downloads/2f839364-5566-4f13-a95a-1d23cbbd1886/'
        $ticket = Invoke-RestMethod -Uri ($url + '?scene_uuid=' + [guid]::NewGuid())
        if (([uri]$ticket.filePath).Scheme -ne 'https') { throw 'Expected Blendkit HTTPS download' }
        $temp = "$source.part"
        Invoke-WebRequest -UseBasicParsing -Uri $ticket.filePath -OutFile $temp
        $recipe = Get-Content -Raw -LiteralPath "$PSScriptRoot/autoshop/revuelto.py"
        $expected = [regex]::Match($recipe, "SHA256 = '([0-9a-f]{64})'").Groups[1].Value
        if ((Get-FileHash -LiteralPath $temp -Algorithm SHA256).Hash -ne $expected) {
            throw 'Unexpected Blendkit source revision'
        }
        Move-Item -LiteralPath $temp -Destination $source
    }
    if (!$CheckOnly) {
        Invoke-VehicleBlender 'prepare_revuelto.py' @()
        Invoke-VehicleBlender 'fleet_preview.py' @('Revuelto', 'amjviz', 'gpu')
    }
    Invoke-VehicleBlender 'check_fbx_fleet.py' @('RevueltoAM','WheelRevueltoAM')
    Invoke-VehicleBlender 'check_revuelto.py' @()
    Invoke-VehicleBlender 'check_carriers.py' @('RevueltoAM')
    if (!$CheckOnly) {
        $previous = $env:RIVWAY_TASK
        $assetRoot = $env:RIVWAY_ASSETS
        try {
            $env:RIVWAY_TASK = 'RevueltoAM'
            $env:RIVWAY_ASSETS = $root
            & $Editor "$root/RivWay.uproject" -run=pythonscript "-script=$PSScriptRoot/import_fleet.py" `
                '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0' `
                -nullrhi -unattended -nop4 -nosplash -NoSound -stdout -FullStdOutLogOutput
            if ($LASTEXITCODE) { throw 'Unreal import failed' }
        } finally {
            $env:RIVWAY_TASK = $previous
            $env:RIVWAY_ASSETS = $assetRoot
        }
    }
    foreach ($package in 'SM_RevueltoAM','SM_WheelRevueltoAM','T_RevueltoAM') {
        Get-Item -LiteralPath "$root/Content/Models/Vehicles/Fleet/$package.uasset" | Select-Object Name,Length
    }
} finally {
    Pop-Location
}
