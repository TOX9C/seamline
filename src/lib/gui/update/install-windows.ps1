# SPDX-FileCopyrightText: (C) 2026 Seamline contributors
# SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

$ErrorActionPreference = 'Stop'
# Windows Installer returns 1619 for Qt-style forward slashes, even when
# PowerShell can open and hash the same file.
$installer = [IO.Path]::GetFullPath($env:SEAMLINE_UPDATE_FILE)
$work = Split-Path -LiteralPath $installer
$original = $env:SEAMLINE_UPDATE_EXE
$lock = $null

function Get-InstallDir {
    $service = Get-ItemProperty -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Services\seamline-daemon' -ErrorAction SilentlyContinue
    if ($service.ImagePath -match '^\s*"?(.+?\\seamline-daemon\.exe)(?:"|\s|$)') {
        return Split-Path -LiteralPath ([Environment]::ExpandEnvironmentVariables($Matches[1]))
    }
    return Join-Path $env:ProgramFiles 'Seamline'
}

try {
    $gui = Get-Process -Id ([int]$env:SEAMLINE_UPDATE_PID) -ErrorAction SilentlyContinue
    if ($gui -and !$gui.WaitForExit(60000)) {
        throw 'Seamline did not quit. Try the update again.'
    }

    $lock = [IO.File]::Open($installer, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
    $digest = (Get-FileHash -InputStream $lock -Algorithm SHA256).Hash
    if ($digest -ne $env:SEAMLINE_UPDATE_SHA256) {
        throw 'The downloaded installer failed verification.'
    }

    $target = Get-InstallDir
    $arguments = '/i "{0}" /passive /norestart INSTALL_ROOT="{1}"' -f $installer, $target.TrimEnd('\')
    $result = Start-Process -FilePath "$env:SystemRoot\System32\msiexec.exe" -ArgumentList $arguments -Verb RunAs -Wait -PassThru
    if ($result.ExitCode -eq 3010) {
        throw 'Windows needs to restart to finish installing Seamline.'
    }
    if ($result.ExitCode -eq 1619) {
        throw 'Windows could not open the update. Download the Windows x64 MSI from the Seamline release and run it directly.'
    }
    if ($result.ExitCode -ne 0) {
        throw "Windows Installer returned $($result.ExitCode)."
    }
    Start-Process -FilePath (Join-Path (Get-InstallDir) 'seamline.exe')
} catch {
    Add-Type -AssemblyName System.Windows.Forms
    [void][System.Windows.Forms.MessageBox]::Show($_.Exception.Message, 'Seamline update failed')
    if (Test-Path -LiteralPath $original -PathType Leaf) {
        Start-Process -FilePath $original
    }
} finally {
    if ($lock) { $lock.Dispose() }
    Set-Location -LiteralPath $env:TEMP
    Remove-Item -LiteralPath $work -Recurse -Force
}
