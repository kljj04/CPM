#!/usr/bin/env pwsh
param(
    [Parameter(Position = 0)]
    [ValidateSet('--build', '--rebuild', '--clean', '--format', '--help')]
    [string]$Command = '--build',

    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$MakeArgs = @()
)

$ErrorActionPreference = 'Stop'
$ProjectDir = Split-Path -Parent $PSScriptRoot
$InstallDir = if ($env:CPM_INSTALL_DIR) { $env:CPM_INSTALL_DIR } else { Join-Path $env:LOCALAPPDATA 'Programs/CPM' }
$CpmPath = Join-Path $ProjectDir 'Build/Binaries/cpm'
$Jobs = [Environment]::ProcessorCount

function Invoke-Make([string]$Target) {
    $WslProjectDir = (wsl.exe wslpath -a "$ProjectDir").Trim()
    if (-not $WslProjectDir) {
        throw 'Could not resolve the project path inside WSL.'
    }
    $WslArgs = @('-C', $WslProjectDir, 'make', '--no-print-directory', '--silent', '-f', 'Makefiles/Makefile', "-j$Jobs", '-Otarget', $Target) + $MakeArgs
    & wsl.exe @WslArgs
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

function Install-Cpm {
    $WslProjectDir = (wsl.exe wslpath -a "$ProjectDir").Trim()
    $WslCpmPath = "$WslProjectDir/Build/Binaries/cpm"
    $WslInstallDir = (wsl.exe wslpath -a "$InstallDir").Trim()
    if (-not $WslProjectDir -or -not $WslInstallDir) {
        throw 'Could not resolve project or install path inside WSL.'
    }

    & wsl.exe bash -lc "mkdir -p '$WslInstallDir' && ln -sf '$WslCpmPath' '$WslInstallDir/cpm'"
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }

    $UserPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $PathEntries = @($UserPath -split ';' | Where-Object { $_ })
    if ($PathEntries -notcontains $InstallDir) {
        $NewUserPath = (@($PathEntries) + $InstallDir) -join ';'
        [Environment]::SetEnvironmentVariable('Path', $NewUserPath, 'User')
        $env:Path = "$InstallDir;$env:Path"
    }
}

Push-Location $ProjectDir
try {
    switch ($Command) {
        '--build' {
            Invoke-Make 'All'
            Install-Cpm
        }
        '--rebuild' {
            Invoke-Make 'Clean'
            Invoke-Make 'All'
            Install-Cpm
        }
        '--clean' {
            Invoke-Make 'Clean'
            Remove-Item (Join-Path $InstallDir 'cpm') -Force -ErrorAction SilentlyContinue
        }
        '--format' { Invoke-Make 'Format' }
        '--help' {
            Write-Output 'Usage: ./Scripts/Run.ps1 [--build|--rebuild|--format|--clean|--help]'
        }
    }
}
finally {
    Pop-Location
}
