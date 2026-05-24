param(
    [string]$QtDir = "D:\Qt\6.11.1\msvc2022_64",
    [string]$VcVars = "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat",
    [string]$CMakeExe = "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe",
    [string]$JomDir = "D:\Qt\Tools\QtCreator\bin\jom",
    [string]$BuildDir = "build\msvc-release",
    [string]$DistDir = "dist",
    [string]$PackageName = "",
    [switch]$IncludeCompilerRuntime
)

$ErrorActionPreference = "Stop"

if ([string]::IsNullOrWhiteSpace($PackageName)) {
    $PackageName = -join ([char[]](0x5C0F, 0x9ED1, 0x4E0D, 0x9ED1, 0x005F, 0x004F, 0x0045, 0x004D, 0x68C0, 0x7D22, 0x5DE5, 0x5177))
}

function Resolve-FromRepo([string]$PathValue) {
    if ([System.IO.Path]::IsPathRooted($PathValue)) {
        return $PathValue
    }
    return Join-Path $PSScriptRoot "..\$PathValue"
}

function Import-VcVars([string]$VcVarsPath) {
    $environmentDump = cmd /c "call `"$VcVarsPath`" >nul && set"
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to load MSVC environment: $VcVarsPath"
    }

    foreach ($line in $environmentDump) {
        $separator = $line.IndexOf("=")
        if ($separator -le 0) {
            continue
        }

        $name = $line.Substring(0, $separator)
        $value = $line.Substring($separator + 1)
        Set-Item -Path "Env:$name" -Value $value
    }
}

function Invoke-Native([string]$Description, [string]$ExePath, [string[]]$Arguments) {
    Write-Host $Description
    & $ExePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Description failed with exit code $LASTEXITCODE."
    }
}

function Copy-IfExists([string]$SourcePath, [string]$DestinationPath) {
    if (Test-Path -LiteralPath $SourcePath) {
        Copy-Item -LiteralPath $SourcePath -Destination $DestinationPath -Force
        return $true
    }
    return $false
}

function Remove-UnusedSqlDrivers([string]$PackagePath) {
    $sqlDriversPath = Join-Path $PackagePath "sqldrivers"
    if (-not (Test-Path -LiteralPath $sqlDriversPath)) {
        return
    }

    Get-ChildItem -LiteralPath $sqlDriversPath -Filter "*.dll" |
        Where-Object { $_.Name -ne "qsqlite.dll" } |
        Remove-Item -Force
}

function Copy-LicenseTexts([string]$RepoRoot, [string]$QtDir, [string]$PackagePath) {
    $licensePath = Join-Path $PackagePath "licenses"
    New-Item -ItemType Directory -Force -Path $licensePath | Out-Null

    Copy-IfExists (Join-Path $RepoRoot "LICENSE") (Join-Path $PackagePath "LICENSE") | Out-Null
    Copy-IfExists (Join-Path $RepoRoot "NOTICE.md") (Join-Path $PackagePath "NOTICE.md") | Out-Null

    $qtVersionRoot = Split-Path -Parent $QtDir
    $qtInstallRoot = Split-Path -Parent $qtVersionRoot
    $qtLicenseCandidates = @(
        (Join-Path $qtVersionRoot "Src\qtbase\LICENSES"),
        (Join-Path $qtVersionRoot "Src\LICENSES"),
        (Join-Path $qtVersionRoot "LICENSES"),
        (Join-Path $qtInstallRoot "Licenses")
    )

    foreach ($candidate in $qtLicenseCandidates) {
        if (Test-Path -LiteralPath $candidate) {
            Get-ChildItem -LiteralPath $candidate |
                Copy-Item -Destination $licensePath -Recurse -Force
            return
        }
    }

    Write-Warning "No Qt license directory found. Add Qt license texts to $licensePath before publishing."
}

function Write-LegalNotice([string]$PackagePath, [bool]$CompilerRuntimeIncluded) {
    $runtimeText = if ($CompilerRuntimeIncluded) {
        "This package was built with compiler runtime deployment enabled. Check the Microsoft Visual C++ Redistributable terms before publishing."
    } else {
        "This package does not bundle Microsoft Visual C++ runtime files. Install the official Microsoft Visual C++ Redistributable on target machines if needed."
    }

    $notice = @"
Xiaohei OEM Finder

This application is free software licensed under GPL-3.0-or-later. See LICENSE.

This package uses Qt open source libraries through dynamic linking. Users may replace the Qt DLLs and plugins in this package with compatible versions, subject to Qt and system ABI compatibility.

Qt and third-party components bundled with Qt are licensed under their own terms. Available license texts are included in the licenses directory.

$runtimeText

This notice is provided for license transparency and is not legal advice.
"@

    Set-Content -LiteralPath (Join-Path $PackagePath "LEGAL_NOTICE.txt") -Value $notice -Encoding UTF8
}

function Write-QtDependencyList([string]$PackagePath) {
    $resolvedPackagePath = (Resolve-Path -LiteralPath $PackagePath).Path
    $packagePathPrefix = $resolvedPackagePath.TrimEnd("\") + "\"
    $dependencyFile = Join-Path $resolvedPackagePath "QT_DEPENDENCIES.txt"
    $items = Get-ChildItem -LiteralPath $resolvedPackagePath -Recurse -File |
        Where-Object {
            $_.Name -like "Qt6*.dll" -or
            $_.FullName -like "*\platforms\*.dll" -or
            $_.FullName -like "*\sqldrivers\*.dll" -or
            $_.FullName -like "*\imageformats\*.dll" -or
            $_.FullName -like "*\iconengines\*.dll" -or
            $_.FullName -like "*\styles\*.dll" -or
            $_.FullName -like "*\tls\*.dll" -or
            $_.FullName -like "*\networkinformation\*.dll" -or
            $_.FullName -like "*\generic\*.dll"
        } |
        Sort-Object FullName |
        ForEach-Object {
            if ($_.FullName.StartsWith($packagePathPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
                $_.FullName.Substring($packagePathPrefix.Length)
            } else {
                $_.FullName
            }
        }

    $content = @(
        "Qt runtime files included in this package:",
        "",
        $items
    )

    Set-Content -LiteralPath $dependencyFile -Value $content -Encoding UTF8
}

$repoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$buildPath = Resolve-FromRepo $BuildDir
$distRoot = Resolve-FromRepo $DistDir
$packagePath = Join-Path $distRoot $PackageName
$zipPath = Join-Path $distRoot "$PackageName.zip"
$qtBin = Join-Path $QtDir "bin"
$windeployqt = Join-Path $qtBin "windeployqt.exe"
$qtCMakePrefix = Join-Path $QtDir "lib\cmake\Qt6"
$sourceExe = Join-Path $buildPath "OemFinder.exe"
$releaseExe = Join-Path $packagePath "$PackageName.exe"

foreach ($required in @($QtDir, $VcVars, $CMakeExe, $windeployqt)) {
    if (-not (Test-Path -LiteralPath $required)) {
        throw "Required path not found: $required"
    }
}

New-Item -ItemType Directory -Force -Path $buildPath, $distRoot | Out-Null

Import-VcVars $VcVars
$env:Path = "$JomDir;$qtBin;$env:Path"

Invoke-Native "Configuring MSVC Release build" $CMakeExe @(
    "-S", $repoRoot,
    "-B", $buildPath,
    "-G", "NMake Makefiles JOM",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_PREFIX_PATH=$qtCMakePrefix"
)

Invoke-Native "Building MSVC Release" $CMakeExe @(
    "--build", $buildPath,
    "--config", "Release"
)

if (Test-Path -LiteralPath $packagePath) {
    Remove-Item -LiteralPath $packagePath -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $packagePath | Out-Null

Copy-Item -LiteralPath $sourceExe -Destination $releaseExe -Force
Copy-Item -LiteralPath (Join-Path $repoRoot "README.md") -Destination (Join-Path $packagePath "README.md") -Force
Copy-Item -LiteralPath (Join-Path $repoRoot "resources\logo.png") -Destination (Join-Path $packagePath "logo.png") -Force

$deployArguments = @(
    "--release",
    "--no-opengl-sw",
    "--dir", $packagePath,
    $releaseExe
)

if ($IncludeCompilerRuntime) {
    $deployArguments = @("--compiler-runtime") + $deployArguments
} else {
    $deployArguments = @("--no-compiler-runtime") + $deployArguments
}

Invoke-Native "Collecting Qt runtime files" $windeployqt $deployArguments

Remove-UnusedSqlDrivers $packagePath
Copy-LicenseTexts $repoRoot $QtDir $packagePath
Write-LegalNotice $packagePath $IncludeCompilerRuntime.IsPresent
Write-QtDependencyList $packagePath

if (Test-Path -LiteralPath $zipPath) {
    Remove-Item -LiteralPath $zipPath -Force
}
Compress-Archive -LiteralPath $packagePath -DestinationPath $zipPath -Force

Write-Host "Package folder: $packagePath"
Write-Host "Package zip:    $zipPath"
