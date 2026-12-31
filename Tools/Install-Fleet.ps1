# Prepare the local models without placing editable source art in Git.
param(
    [string]$Blender,
    [string]$Editor = "$HOME/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe",
    [switch]$CheckOnly
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (!$Blender) {
    $Blender = (Get-ChildItem "$HOME/AppData/Local/Programs/Blender Foundation/*/blender.exe" |
        Sort-Object FullName | Select-Object -Last 1).FullName
}
function Invoke-FleetBlender([string]$Script, [string[]]$Options) {
    & $Blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P "$PSScriptRoot/$Script" -- @Options
    if ($LASTEXITCODE) { throw "Blender failed in $Script" }
}
function Get-FleetKeys([string]$Header) {
    $text = Get-Content -Raw -LiteralPath "$root/Source/RivWay/$Header"
    [regex]::Matches($text,'(?m)^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},') |
        ForEach-Object { $_.Groups[1].Value }
}
Push-Location -LiteralPath $root
$oldTask = $env:RIVWAY_TASK
$oldAssets = $env:RIVWAY_ASSETS
$oldDense = $env:RIVWAY_DENSE_PANELS
try {
    $game = @(Get-FleetKeys 'Garage.h')
    $traffic = @(Get-FleetKeys 'CivilFleet.h')
    if ($game.Count -ne 20 -or $traffic.Count -ne 10) { throw 'Unexpected roster' }
    $all = $game + $traffic
    $work = Join-Path $root 'Saved/FleetAM'
    $pack = Join-Path $root 'Content/Models/Vehicles/Fleet'
    if (!$CheckOnly) {
        New-Item -ItemType Directory -Force -Path "$work/src" | Out-Null
        $records = Get-Content -Raw -LiteralPath "$PSScriptRoot/autoshop/sources.json" | ConvertFrom-Json
        foreach ($record in $records.PSObject.Properties.Value) {
            $vehicle = if ($record.vehicle) { $record.vehicle } else { $record.key }
            if ($vehicle -notin $all -or $record.key -notmatch '^[A-Za-z0-9]+$') {
                throw 'Unknown vehicle in sources.json'
            }
            $glb = $record.url.EndsWith('.glb')
            $ext = if ($glb) { '.glb' } else { '.blend' }
            $path = "$work/src/" + $record.key + $ext
            if (!(Test-Path -LiteralPath $path)) {
                $url = $record.url
                if (!$glb) {
                    $ticket = Invoke-RestMethod -Uri ($url + '?scene_uuid=' + [guid]::NewGuid())
                    $url = $ticket.filePath
                }
                if (([uri]$url).Scheme -ne 'https') { throw "Invalid source URL for $path" }
                Invoke-WebRequest -UseBasicParsing -Uri $url -OutFile "$path.part"
                if ((Get-FileHash -LiteralPath "$path.part").Hash -ne $record.sha256) {
                    throw "Unexpected download for $path"
                }
                Move-Item -LiteralPath "$path.part" -Destination $path
            }
            if ((Get-FileHash -LiteralPath $path).Hash -ne $record.sha256) {
                throw "Source revision mismatch for $path"
            }
        }
        & npm.cmd install --ignore-scripts --no-fund --no-audit --prefix $work meshoptimizer@0.25.0
        if ($LASTEXITCODE) { throw 'meshoptimizer setup failed' }
        # Build original wheels and portraits first. Dense panels are a
        # derived export and must never be read as their own input.
        $env:RIVWAY_DENSE_PANELS = '0'
        & "$PSScriptRoot/Install-Revuelto.ps1" -Blender $Blender -Editor $Editor
        Invoke-FleetBlender 'prepare_fleet.py' @()
        Invoke-FleetBlender 'fleet_preview.py' (@('fleetam','gpu') + @($game | Where-Object { $_ -ne 'Revuelto' }))
        Invoke-FleetBlender 'dense_panels.py' @()
        $env:RIVWAY_DENSE_PANELS = '1'
        Invoke-FleetBlender 'check_fbx_fleet.py' (@($all | ForEach-Object { $_ + 'AM' }) + 'WheelRevueltoAM')
        $env:RIVWAY_ASSETS = $root
        $env:RIVWAY_TASK = 'FleetFinalize'
        & $Editor "$root/RivWay.uproject" -run=pythonscript "-script=$PSScriptRoot/import_fleet.py" `
            '-ini:Engine:[ConsoleVariables]:Interchange.FeatureFlags.Import.FBX=0' `
            -nullrhi -unattended -nop4 -nosplash -NoSound -stdout -FullStdOutLogOutput
        if ($LASTEXITCODE) { throw 'Unreal import failed' }
    }
    $packages = @($all | ForEach-Object { 'SM_' + $_ + 'AM' })
    $packages += 'SM_WheelRevueltoAM'
    $packages += @($game | ForEach-Object { 'T_' + $_ + 'AM' })
    foreach ($name in $packages) {
        if ((Get-Item -LiteralPath "$pack/$name.uasset").Length -lt 1024) {
            throw "Incomplete package $name"
        }
    }
    Write-Output "RIVWAY FLEET PACK PASS $($packages.Count) packages"
} finally {
    $env:RIVWAY_DENSE_PANELS = $oldDense
    $env:RIVWAY_TASK = $oldTask
    $env:RIVWAY_ASSETS = $oldAssets
    Pop-Location
}
