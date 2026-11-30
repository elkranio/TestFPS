param(
    [ValidateSet('info', 'build', 'editor', 'game', 'sandbox', 'shard')]
    [string]$Action = 'info',
    [string]$Map = ''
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

if ($Map -and ($Action -notin @('editor', 'game') -or $Map -notmatch '^/Game/[A-Za-z0-9_/]+$')) {
    throw 'Map must be a /Game/... package path and is only supported for editor/game.'
}
$mapArg = if ($Map) { ' ' + $Map } else { '' }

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
        Start-Process -FilePath $editor -ArgumentList (('"{0}"' -f $project) + $mapArg) -WorkingDirectory (Split-Path -Parent $project)
    }
    'game' {
        Start-Process -FilePath $editor -ArgumentList (('"{0}"' -f $project) + $mapArg + ' -game -log') -WorkingDirectory (Split-Path -Parent $project)
    }
    { $_ -in @('sandbox', 'shard') } {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before generating a map.'
        }
        $projectDir = Split-Path -Parent $project
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        if ($Action -eq 'shard') {
            $script = Join-Path $PSScriptRoot 'Editor\build_shard.py'
            $marker = Join-Path $projectDir 'Saved\Automation\UE01B.ok'
            $mapFile = Join-Path $projectDir 'Content\Shard\Lvl_Shard.umap'
            $mapPackage = '/Game/Shard/Lvl_Shard'
        } else {
            $script = Join-Path $PSScriptRoot 'Editor\build_sandbox.py'
            $marker = Join-Path $projectDir 'Saved\Automation\UE00B.ok'
            $mapFile = Join-Path $projectDir 'Content\Sandbox\Lvl_Sandbox.umap'
            $mapPackage = '/Game/Sandbox/Lvl_Sandbox'
        }
        if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        if (Test-Path -LiteralPath $mapFile) {
            throw "$mapPackage already exists. Refusing to overwrite it."
        }
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $marker) -or -not (Test-Path -LiteralPath $mapFile)) {
            throw "$Action generation failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        Write-Host ("{0} OK: {1}" -f $Action.ToUpperInvariant(), $mapPackage)
    }
}
