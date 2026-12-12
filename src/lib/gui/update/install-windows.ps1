# SPDX-FileCopyrightText: (C) 2026 Seamline contributors
# SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

$ErrorActionPreference = 'Stop'
# Windows Installer returns 1619 for Qt-style forward slashes, even when
# PowerShell can open and hash the same file.
$installer = [IO.Path]::GetFullPath($env:SEAMLINE_UPDATE_FILE)
$work = Split-Path -LiteralPath $installer
$original = $env:SEAMLINE_UPDATE_EXE
# Keep a failed install's log outside the temporary directory we remove.
$log = "$work.log"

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

    $target = Get-InstallDir
    $arguments = '/i "{0}" /passive /norestart /L*v "{1}" INSTALL_ROOT="{2}"' -f $installer, $log, $target.TrimEnd('\')

    # Get-FileHash may be unavailable when Windows PowerShell inherits another module path.
    $sha256 = [Security.Cryptography.SHA256]::Create()
    $stream = $null
    try {
        $stream = [IO.File]::OpenRead($installer)
        $digest = [BitConverter]::ToString($sha256.ComputeHash($stream)).Replace('-', '')
    } finally {
        # Windows Installer needs to reopen the MSI without our verification handle.
        if ($stream) { $stream.Dispose() }
        $sha256.Dispose()
    }
    if ($digest -ne $env:SEAMLINE_UPDATE_SHA256) {
        throw 'The downloaded installer failed verification.'
    }

    # QTemporaryDir gives only the current user access. Windows Installer
    # reopens the MSI as LocalSystem, even when the client is elevated.
    $icacls = "$env:SystemRoot\System32\icacls.exe"
    & $icacls $work /grant '*S-1-5-18:(RX)' | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Could not grant Windows Installer access to the update folder.' }
    & $icacls $installer /grant '*S-1-5-18:(R)' | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Could not grant Windows Installer read access to the update.' }

    $result = Start-Process -FilePath "$env:SystemRoot\System32\msiexec.exe" -ArgumentList $arguments -Verb RunAs -Wait -PassThru
    if ($result.ExitCode -eq 3010) {
        throw 'Windows needs to restart to finish installing Seamline.'
    }
    if ($result.ExitCode -in 110, 1619) {
        throw "Windows could not open the update (error $($result.ExitCode)). Download the Windows x64 MSI from the Seamline release and run it directly."
    }
    if ($result.ExitCode -ne 0) {
        throw "Windows Installer returned $($result.ExitCode)."
    }
    Remove-Item -LiteralPath $log -ErrorAction SilentlyContinue
    if ($original) { Start-Process -FilePath (Join-Path (Get-InstallDir) 'seamline.exe') }
} catch {
    if (!$original) { throw }
    $message = $_.Exception.Message
    if (Test-Path -LiteralPath $log -PathType Leaf) {
        $message += "`n`nInstaller log: $log"
    }
    Add-Type -AssemblyName System.Windows.Forms
    [void][System.Windows.Forms.MessageBox]::Show($message, 'Seamline update failed')
    if (Test-Path -LiteralPath $original -PathType Leaf) {
        Start-Process -FilePath $original
    }
} finally {
    Remove-Item -LiteralPath $work -Recurse -Force
}
