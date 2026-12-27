# Build and test the standalone C ABI probe using the installed x64 MSVC toolchain.
[CmdletBinding()]
param([switch]$PredictionTest, [switch]$Diagnostics)
$ErrorActionPreference = 'Stop'
# Prediction experiments retain the detailed diagnostics needed to inspect their behavior.
$diagnosticsEnabled = [bool]($Diagnostics -or $PredictionTest)
$projectRoot = Split-Path -Parent $PSScriptRoot
& node (Join-Path $PSScriptRoot 'Generate-GameBindings.cjs') --check | Out-Host
if ($LASTEXITCODE -ne 0) { throw 'Regenerate the reviewed game binding profile before building.' }
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
$vsPath = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vsPath) { throw 'Install Desktop development with C++, including MSVC x64 and Windows SDK.' }
& (Join-Path $vsPath 'Common7\Tools\Launch-VsDevShell.ps1') -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Host
$output = Join-Path $projectRoot ('..\agent\codex\EnemyWaveIndicator\native-probe-build-' + (Get-Date -Format 'yyyyMMdd-HHmmss-fff'))
New-Item -ItemType Directory -Path $output | Out-Null
# Reuse one location for the offline executables under the project build lock.
$testBin = [IO.Path]::GetFullPath((Join-Path $projectRoot '..\agent\codex\EnemyWaveIndicator\native-tests'))
New-Item -ItemType Directory -Force -Path $testBin | Out-Null
Push-Location $output
try {
    $vendor = Join-Path $projectRoot 'third_party\MinHook'
    $vendorSources = @('src\buffer.c','src\hook.c','src\trampoline.c','src\hde\hde64.c') | ForEach-Object { Join-Path $vendor $_ }
    & cl.exe /nologo /O2 /MT /W3 /c @vendorSources 2>&1 | Tee-Object build-minhook.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Pinned MinHook build failed.' }
    $hookObjects = @('buffer.obj','hook.obj','trampoline.obj','hde64.obj')
    $nativeSources = @('main.cpp','GameCapture.cpp','AutomaticPresentation.cpp') | ForEach-Object { Join-Path $projectRoot ('mods\EnemyWaveNativeProbe\' + $_) }
    # Static CRT avoids passing STL/CRT ownership across the module boundary or shipping new runtimes.
    $nativeDefines = @("/DEWI_DIAGNOSTICS=$([int]$diagnosticsEnabled)", "/DEWI_NORMAL_PREDICTION=$([int][bool]$PredictionTest)")
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines /LD /Zi @nativeSources @hookObjects /link /OUT:main.dll /DEBUG /INCREMENTAL:NO 2>&1 | Tee-Object build-dll.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Native probe compilation failed.' }
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-game-bindings.cpp') "/Fe:$testBin\bindings-test.exe" 2>&1 | Tee-Object build-bindings-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Binding resolver test compilation failed.' }
    & "$testBin\bindings-test.exe" | Tee-Object bindings-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Structural binding discovery/rejection tests failed.' }
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-probe-host.cpp') "/Fe:$testBin\probe-host.exe" 2>&1 | Tee-Object build-host.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Standalone test host compilation failed.' }
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-dispatch-probe.cpp') "/Fe:$testBin\dispatch-test.exe" 2>&1 | Tee-Object build-dispatch-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Dispatch test compilation failed.' }
    & "$testBin\dispatch-test.exe" | Tee-Object dispatch-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Dispatch state/lifetime tests failed.' }
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-presentation-bootstrap.cpp') "/Fe:$testBin\presentation-test.exe" 2>&1 | Tee-Object build-presentation-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Presentation test compilation failed.' }
    & "$testBin\presentation-test.exe" | Tee-Object presentation-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Presentation bootstrap tests failed.' }
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-world-role.cpp') "/Fe:$testBin\world-role-test.exe" 2>&1 | Tee-Object build-world-role-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'World role bridge test compilation failed.' }
    & "$testBin\world-role-test.exe" | Tee-Object world-role-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'World role reflection contract tests failed.' }
    if ($PredictionTest) {
        & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-normal-prediction.cpp') "/Fe:$testBin\prediction-test.exe" 2>&1 | Tee-Object build-prediction-test.txt | Out-Host
        if ($LASTEXITCODE -ne 0) { throw 'Normal-wave prediction tests failed to compile.' }
        & "$testBin\prediction-test.exe" | Tee-Object prediction-test.txt | Out-Host
        if ($LASTEXITCODE -ne 0) { throw 'Normal-wave prediction geometry/gate tests failed.' }
    }
    & cl.exe /nologo /std:c++17 /O2 /MT /EHsc /W4 /WX /utf-8 @nativeDefines (Join-Path $projectRoot 'tests\native-game-capture.cpp') GameCapture.obj @hookObjects "/Fe:$testBin\capture-test.exe" /link /OPT:NOICF 2>&1 | Tee-Object build-capture-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Native capture ABI harness failed to compile.' }
    & "$testBin\capture-test.exe" | Tee-Object capture-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Actual trampoline/ABI and capture integration tests failed.' }
    & dumpbin.exe /headers /exports /imports main.dll | Set-Content pe-inspection.txt -Encoding utf8
    if ($LASTEXITCODE -ne 0) { throw 'PE inspection failed.' }
    & "$testBin\probe-host.exe" (Join-Path $output 'main.dll') | Tee-Object standalone-test.txt | Out-Host
    if ($LASTEXITCODE -ne 0) { throw 'Standalone lifecycle test failed.' }
    # The last writable session replaces the bounded support log; the host also verifies a denied log open.
    $logs = @(Get-ChildItem -Filter 'probe-*.jsonl')
    if ($logs.Count -ne 1 -or $logs[0].Name -ne 'probe-latest.jsonl') { throw 'Expected one bounded support log.' }
    $events = @(Get-Content -LiteralPath $logs[0].FullName | ForEach-Object { $_ | ConvertFrom-Json })
    if (!$events.Count -or $events[0].event -ne 'start' -or $events[-1].event -ne 'uninstall') { throw 'Missing standalone lifecycle log boundaries.' }
    $toolchain = (Get-Command cl.exe).Source
    $verification = [ordered]@{
        Description = 'Synthetic standalone host only; not an in-game compatibility result.'
        BuildDirectory = $output; Compiler = $toolchain; WindowsSdk = $env:WindowsSDKVersion
        SHA256 = (Get-FileHash main.dll -Algorithm SHA256).Hash
        SourceSHA256 = (Get-FileHash (Join-Path $projectRoot 'mods\EnemyWaveNativeProbe\main.cpp')).Hash
        HeaderSHA256 = (Get-FileHash (Join-Path $projectRoot 'mods\EnemyWaveNativeProbe\DispatchProbe.h')).Hash
        EngineHeaderSHA256 = (Get-FileHash (Join-Path $projectRoot 'mods\EnemyWaveNativeProbe\EngineThreadIdentity.h')).Hash
        PresentationHeaderSHA256 = (Get-FileHash (Join-Path $projectRoot 'mods\EnemyWaveNativeProbe\PresentationBootstrap.h')).Hash
        WorldHeaderSHA256 = (Get-FileHash (Join-Path $projectRoot 'mods\EnemyWaveNativeProbe\ActiveWorld.h')).Hash
        ProbeVersion = if ($PredictionTest) { '0.9.4-prediction-test.6' } else { '1.2.2' }
        DiagnosticsEnabled = $diagnosticsEnabled
        DispatchOfflinePassed = $true; PresentationOfflinePassed = $true; WorldRoleOfflinePassed = $true; CaptureOfflinePassed = $true; BindingOfflinePassed = $true
        SourceFiles = @(@(Get-ChildItem (Join-Path $projectRoot 'mods\EnemyWaveNativeProbe') -File | Where-Object Extension -in '.cpp','.h','.json') + @(Get-Item (Join-Path $projectRoot 'engine\Authoring\EwiAuthoring\Source\EwiAuthoring\Public\EwiWaveTypes.h')) + @(Get-ChildItem $vendor -File -Recurse) | Get-FileHash)
        OfflinePassed = $true; InGameVerified = $false; GameThreadVerified = $false
        NormalRuns = 2; NormalUpdates = if ($diagnosticsEnabled) { 20001 } else { 20000 }
        LogOpenFailureTestPassed = $true
    }
    if ($PredictionTest) {
        $verification.PredictionTest = $true
        $verification.PredictionOfflinePassed = $true
    }
    $verification | ConvertTo-Json | Set-Content verification.json -Encoding utf8
} finally { Pop-Location }
Write-Output $output


