param(
    [ValidateSet('info', 'build', 'editor', 'game', 'sandbox', 'shard', 'hut', 'hut-interactions', 'shade', 'stove', 'items', 'tree', 'stove-fx', 'night', 'safe', 'ritual', 'pistol', 'rifle', 'training', 'combat', 'package')]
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
    'package' {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd, TestFPS, TestFPS-Win64-Development -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor and the packaged game before packaging.'
        }
        $projectDir = Split-Path -Parent $project
        $uat = Join-Path $engine 'Engine\Build\BatchFiles\RunUAT.bat'
        $archive = Join-Path $projectDir 'Saved\Builds\Win64-Development'
        if (-not (Test-Path -LiteralPath $uat -PathType Leaf)) { throw 'RunUAT.bat not found.' }
        foreach ($mapFile in @('Content\Shard\Lvl_Shard.umap', 'Content\Awakening\Lvl_Awakening.umap')) {
            if (-not (Test-Path -LiteralPath (Join-Path $projectDir $mapFile) -PathType Leaf)) {
                throw "Missing demo map: $mapFile"
            }
        }
        # Real game target, cook both demo maps (including the runtime OpenLevel destination).
        # Output under Saved/ is ignored by Git. Development preserves useful logs for the first smoke test.
        & $uat BuildCookRun "-project=$project" '-target=TestFPS' '-platform=Win64' '-clientconfig=Development' '-noP4' '-build' '-cook' '-stage' '-package' '-pak' '-archive' "-archivedirectory=$archive" '-map=/Game/Shard/Lvl_Shard+/Game/Awakening/Lvl_Awakening' '-prereqs' '-unattended' '-utf8output'
        $result = $LASTEXITCODE
        if ($result -ne 0) { throw "Packaging failed (exit $result); see UAT output above." }
        $exe = @('Windows\TestFPS.exe', 'WindowsNoEditor\TestFPS.exe', 'TestFPS.exe') | ForEach-Object {
            Join-Path $archive $_
        } | Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
        if (-not $exe) { throw "UAT succeeded but the root TestFPS.exe was not found under $archive." }
        Write-Host "PACKAGE OK: $exe"
        Write-Host 'To share the game, archive the whole platform folder, not just the EXE.'
    }
    'editor' {
        Start-Process -FilePath $editor -ArgumentList (('"{0}"' -f $project) + $mapArg) -WorkingDirectory (Split-Path -Parent $project)
    }
    'game' {
        Start-Process -FilePath $editor -ArgumentList (('"{0}"' -f $project) + $mapArg + ' -game -log') -WorkingDirectory (Split-Path -Parent $project)
    }
    { $_ -in @('hut', 'hut-interactions', 'shade', 'stove', 'items', 'tree', 'safe', 'pistol', 'rifle') } {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before asset generation.'
        }
        $projectDir = Split-Path -Parent $project
        $out = Join-Path $projectDir $(if ($Action -eq 'rifle') { 'Saved\Automation\RifleV0' } elseif ($Action -eq 'pistol') { 'Saved\Automation\PistolV0' } elseif ($Action -eq 'safe') { 'Saved\Automation\SafeV0' } elseif ($Action -eq 'tree') { 'Saved\Automation\TreeV0' } elseif ($Action -eq 'items') { 'Saved\Automation\ItemsV0' } elseif ($Action -eq 'stove') { 'Saved\Automation\StoveV0' } elseif ($Action -eq 'shade') { 'Saved\Automation\ShadeV0' } else { 'Saved\Automation\HutV1' })
        $blender = $env:BLENDER_EXE
        if (-not $blender) {
            $command = Get-Command blender.exe -ErrorAction SilentlyContinue
            if ($command) { $blender = $command.Source }
        }
        if (-not $blender) {
            $roots = @((Join-Path $env:ProgramFiles 'Blender Foundation'), (Join-Path $env:LOCALAPPDATA 'Programs\Blender Foundation'))
            foreach ($root in $roots) {
                if (Test-Path -LiteralPath $root) {
                    $found = Get-ChildItem -LiteralPath $root -Filter blender.exe -Recurse -File | Sort-Object FullName -Descending | Select-Object -First 1
                    if ($found) { $blender = $found.FullName; break }
                }
            }
        }
        if (-not $blender -or -not (Test-Path -LiteralPath $blender -PathType Leaf)) {
            throw 'Blender not found. Set BLENDER_EXE to the full path of blender.exe.'
        }
        $blenderMarker = Join-Path $out 'blender.ok'
        $ueMarker = Join-Path $out $(if ($Action -eq 'hut-interactions') { 'interactions.ok' } else { 'unreal.ok' })
        foreach ($marker in @($blenderMarker, $ueMarker)) {
            if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        }
        $modelScript = Join-Path $PSScriptRoot $(if ($Action -eq 'rifle') { 'Blender\build_rifle.py' } elseif ($Action -eq 'pistol') { 'Blender\build_pistol.py' } elseif ($Action -eq 'safe') { 'Blender\build_safe.py' } elseif ($Action -eq 'tree') { 'Blender\build_tree.py' } elseif ($Action -eq 'items') { 'Blender\build_items.py' } elseif ($Action -eq 'stove') { 'Blender\build_stove.py' } elseif ($Action -eq 'shade') { 'Blender\build_shade.py' } else { 'Blender\build_hut.py' })
        Write-Host "Blender: $blender"
        & $blender --background --factory-startup --python-exit-code 1 --python $modelScript
        if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $blenderMarker)) { throw 'Blender asset generation failed.' }
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $script = Join-Path $PSScriptRoot $(if ($Action -eq 'rifle') { 'Editor\import_rifle.py' } elseif ($Action -eq 'pistol') { 'Editor\import_pistol.py' } elseif ($Action -eq 'safe') { 'Editor\import_safe.py' } elseif ($Action -eq 'tree') { 'Editor\import_tree.py' } elseif ($Action -eq 'items') { 'Editor\import_items.py' } elseif ($Action -eq 'stove') { 'Editor\import_stove.py' } elseif ($Action -eq 'shade') { 'Editor\import_shade.py' } elseif ($Action -eq 'hut-interactions') { 'Editor\setup_hut_interactions.py' } else { 'Editor\import_hut.py' })
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $ueMarker)) {
            throw "Asset import failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        if ($Action -eq 'rifle') { Write-Host 'RIFLE OK: /Game/Awakening/Lvl_Awakening' } elseif ($Action -eq 'pistol') { Write-Host 'PISTOL OK: /Game/Awakening/Lvl_Awakening' } elseif ($Action -eq 'safe') { Write-Host 'SAFE OK: /Game/Shard/Lvl_Shard' } elseif ($Action -eq 'tree') { Write-Host 'TREE OK: /Game/Shard/Lvl_Shard' } elseif ($Action -eq 'items') { Write-Host 'ITEMS OK: /Game/Shard/Lvl_Shard' } elseif ($Action -eq 'stove') { Write-Host 'STOVE OK: /Game/Shard/Lvl_Shard' } elseif ($Action -eq 'shade') { Write-Host 'SHADE OK: /Game/Shard/Lvl_Shard' } elseif ($Action -eq 'hut-interactions') { Write-Host 'HUT INTERACTIONS OK: /Game/Shard/Lvl_Shard' } else { Write-Host 'HUT OK: /Game/Shard/Lvl_Shard' }
    }
    'stove-fx' {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before installing stove FX.'
        }
        $projectDir = Split-Path -Parent $project
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $script = Join-Path $PSScriptRoot 'Editor\setup_stove_fx.py'
        $marker = Join-Path $projectDir 'Saved\Automation\StoveFX\unreal.ok'
        if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $marker)) {
            throw "Stove FX installation failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        Write-Host 'STOVE FX OK: /Game/Shard/Lvl_Shard'
    }
    'night' {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before installing night.'
        }
        $projectDir = Split-Path -Parent $project
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $script = Join-Path $PSScriptRoot 'Editor\setup_shard_night.py'
        $marker = Join-Path $projectDir 'Saved\Automation\NightV0\unreal.ok'
        if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $marker)) {
            throw "Night installation failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        Write-Host 'NIGHT OK: /Game/Shard/Lvl_Shard'
    }
    'ritual' {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before installing ritual.'
        }
        $projectDir = Split-Path -Parent $project
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $script = Join-Path $PSScriptRoot 'Editor\setup_ritual.py'
        $marker = Join-Path $projectDir 'Saved\Automation\RitualV0\unreal.ok'
        if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $marker)) {
            throw "Ritual installation failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        Write-Host 'RITUAL OK: /Game/Awakening/Lvl_Awakening'
    }
    'training' {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before installing training targets.'
        }
        $projectDir = Split-Path -Parent $project
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $script = Join-Path $PSScriptRoot 'Editor\setup_training.py'
        $marker = Join-Path $projectDir 'Saved\Automation\TrainingV0\unreal.ok'
        if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $marker)) {
            throw "Training installation failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        Write-Host 'TRAINING OK: /Game/Awakening/Lvl_Awakening'
    }
    'combat' {
        if (Get-Process -Name UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue) {
            throw 'Close Unreal Editor before installing combat arena.'
        }
        $projectDir = Split-Path -Parent $project
        $cmdEditor = Join-Path $engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
        $script = Join-Path $PSScriptRoot 'Editor\setup_combat_arena.py'
        $marker = Join-Path $projectDir 'Saved\Automation\CombatArena\unreal.ok'
        if (Test-Path -LiteralPath $marker) { Remove-Item -LiteralPath $marker -Force }
        $editorArgs = '"{0}" -ExecutePythonScript="{1}" -unattended -nosplash -NoSound -stdout -FullStdOutLogOutput' -f $project, $script
        $process = Start-Process -FilePath $cmdEditor -ArgumentList $editorArgs -WorkingDirectory $projectDir -Wait -PassThru -NoNewWindow
        if ($process.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $marker)) {
            throw "Combat arena installation failed (exit $($process.ExitCode)). See Saved/Logs/TestFPS.log."
        }
        Write-Host 'COMBAT ARENA OK: /Game/Awakening/Lvl_Awakening'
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
