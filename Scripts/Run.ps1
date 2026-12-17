#!/usr/bin/env pwsh
# Scripts/Run.ps1
# CPM Project
# Copyright (C) 2026 CPM Developer kljj04

param(
    [Parameter(Position = 0)]
    [ValidateSet('--build', '--rebuild', '--clean', '--format', '--help')]
    [string]$Command = '--build',

    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$Arguments = @()
)

$ErrorActionPreference = 'Stop'
$ProjectDir = Split-Path -Parent $PSScriptRoot
$InstallDir = if ($env:CPM_INSTALL_DIR) { $env:CPM_INSTALL_DIR } else { Join-Path $env:LOCALAPPDATA 'Programs/CPM' }
$CpmPath = Join-Path $ProjectDir 'Build/Binaries/cpm.exe'
$Jobs = [Environment]::ProcessorCount
$Target = 'CPMAll'
$MakeArgs = @()

foreach ($Argument in $Arguments) {
    switch ($Argument) {
        '--all' {
            $Target = 'CPMAll'
        }
        '--linux' {
            $Target = 'CPMLinux'
        }
        '--windows' {
            $Target = 'CPMWindows'
        }
        default {
            $MakeArgs += $Argument
        }
    }
}

function Invoke-Make([string]$MakeTarget) {
    $WslProjectDir = (wsl.exe --exec wslpath -a "$ProjectDir").Trim()

    if ($LASTEXITCODE -ne 0 -or -not $WslProjectDir) {
        throw 'Could not resolve the project path inside WSL.'
    }

    $WslArgs = @(
        '--cd'
        $WslProjectDir
        '--exec'
        'make'
        '--no-print-directory'
        '--silent'
        '-f'
        'Makefiles/Makefile'
        "-j$Jobs"
        '-Otarget'
        $MakeTarget
    ) + $MakeArgs

    & wsl.exe @WslArgs

    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

function Install-Cpm {
    if ($Target -eq 'CPMLinux') {
        return
    }

    if (-not (Test-Path -LiteralPath $CpmPath -PathType Leaf)) {
        throw 'CPM executable not found.'
    }

    New-Item -ItemType Directory -Path $InstallDir -Force | Out-Null
    Copy-Item -LiteralPath $CpmPath -Destination (Join-Path $InstallDir 'cpm.exe') -Force

    $UserPath = [Environment]::GetEnvironmentVariable('Path', 'User')
    $PathEntries = @($UserPath -split ';' | Where-Object { $_ })

    if ($PathEntries -notcontains $InstallDir) {
        $NewUserPath = (@($PathEntries) + $InstallDir) -join ';'
        [Environment]::SetEnvironmentVariable('Path', $NewUserPath, 'User')
    }

    if (($env:Path -split ';') -notcontains $InstallDir) {
        $env:Path = "$InstallDir;$env:Path"
    }
}

Push-Location $ProjectDir

try {
    switch ($Command) {
        '--build' {
            Invoke-Make $Target
            Install-Cpm
        }
        '--rebuild' {
            Invoke-Make 'Clean'
            Invoke-Make $Target
            Install-Cpm
        }
        '--clean' {
            Invoke-Make 'Clean'
            Remove-Item (Join-Path $InstallDir 'cpm.exe') -Force -ErrorAction SilentlyContinue
        }
        '--format' {
            Invoke-Make 'Format'
        }
        '--help' {
            Write-Output 'Usage: ./Scripts/Run.ps1 <command> [target] [args...]'
            Write-Output ''
            Write-Output 'Commands:'
            Write-Output '  --build             Build CPM (default)'
            Write-Output '  --rebuild           Clean and rebuild CPM'
            Write-Output '  --format            Format all C/H source files'
            Write-Output '  --clean             Remove build artifacts'
            Write-Output '  --help              Show this help message'
            Write-Output ''
            Write-Output 'Targets:'
            Write-Output '  --all               Build Linux and Windows (default)'
            Write-Output '  --linux             Build Linux only'
            Write-Output '  --windows           Build Windows only'
        }
    }
}
finally {
    Pop-Location
}