param(
    [ValidateSet('info', 'build', 'editor', 'game')]
    [string]$Action = 'info'
)

$ErrorActionPreference = 'Stop'
$project = (Resolve-Path (Join-Path $PSScriptRoot '..\TestFPS.uproject')).Path
$association = (Get-Content -Raw -LiteralPath $project | ConvertFrom-Json).EngineAssociation

function Test-EngineRoot([string]$Root) {
    if (-not $Root) { return $false }
    return ((Test-Path -LiteralPath (Join-Path $Root 'Engine\Build\BatchFiles\Build.bat') -PathType Leaf) -and
            (Test-Path -LiteralPath (Join-Path $Root 'Engine\Binaries\Win64\UnrealEditor.exe') -PathType Leaf))
}

function Find-EngineRoot {
    if ($env:UE_ROOT) {
        if (Test-EngineRoot $env:UE_ROOT) { return $env:UE_ROOT }
        throw "UE_ROOT is invalid: $env:UE_ROOT"
    }

    $manifest = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
    if (Test-Path -LiteralPath $manifest) {
        try {
            $entries = (Get-Content -Raw -LiteralPath $manifest | ConvertFrom-Json).InstallationList
            foreach ($entry in $entries) {
                if (($entry.AppName -eq "UE_$association" -or $entry.ArtifactId -eq "UE_$association") -and
                    (Test-EngineRoot $entry.InstallLocation)) {
                    return $entry.InstallLocation
                }
            }
        } catch { Write-Warning "Cannot read Launcher manifest: $_" }
    }

    $keys = @(
        "HKLM:\SOFTWARE\EpicGames\Unreal Engine\$association",
        "HKLM:\SOFTWARE\WOW6432Node\EpicGames\Unreal Engine\$association"
    )
    foreach ($key in $keys) {
        $entry = Get-ItemProperty -LiteralPath $key -ErrorAction SilentlyContinue
        if ($entry -and (Test-EngineRoot $entry.InstalledDirectory)) {
            return $entry.InstalledDirectory
        }
    }

    $default = Join-Path $env:ProgramFiles "Epic Games\UE_$association"
    if (Test-EngineRoot $default) { return $default }
    throw "UE $association not found. Set UE_ROOT to the installation root (the directory containing Engine)."
}

$engine = (Resolve-Path -LiteralPath (Find-EngineRoot)).Path
$build = Join-Path $engine 'Engine\Build\BatchFiles\Build.bat'
$editor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor.exe'
$versionFile = Join-Path $engine 'Engine\Build\Build.version'
if (Test-Path -LiteralPath $versionFile) {
    $v = Get-Content -Raw -LiteralPath $versionFile | ConvertFrom-Json
    $version = "$($v.MajorVersion).$($v.MinorVersion).$($v.PatchVersion)"
    if ("$($v.MajorVersion).$($v.MinorVersion)" -ne $association) {
        throw "Engine version $version does not match project association $association."
    }
} else { $version = $association }

Write-Host "Project: $project"
Write-Host "Engine:  $engine"
Write-Host "Version: $version"
Write-Host "Action:  $Action"

switch ($Action) {
    'info' { exit 0 }
    'build' {
        if (Get-Process -Name UnrealEditor -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before building (avoid Live Coding and locked DLLs).'
        }
        & $build TestFPSEditor Win64 Development $project '-WaitMutex' '-NoHotReload'
        $result = $LASTEXITCODE
        if ($result -ne 0) { Write-Host "BUILD FAILED ($result)"; exit $result }
        Write-Host 'BUILD OK'
    }
    'editor' {
        Start-Process -FilePath $editor -ArgumentList ('"{0}"' -f $project) -WorkingDirectory (Split-Path -Parent $project)
    }
    'game' {
        Start-Process -FilePath $editor -ArgumentList ('"{0}" -game -log' -f $project) -WorkingDirectory (Split-Path -Parent $project)
    }
}
