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
    # A headless upgrade has no GUI to relaunch or desktop for prompts.
    $ui = if ($original) { '/passive' } else { '/qn' }
    $arguments = '/i "{0}" {1} /norestart /L*v "{2}" INSTALL_ROOT="{3}"' -f $installer, $ui, $log, $target.TrimEnd('\')

    # Hash by path so the file handle is closed before Windows Installer opens the MSI.
    if ((Get-FileHash -LiteralPath $installer -Algorithm SHA256).Hash -ne $env:SEAMLINE_UPDATE_SHA256) {
        throw 'The downloaded installer failed verification.'
    }
    $options = @{}
    if ($original) { $options.Verb = 'RunAs' }
    $result = Start-Process -FilePath "$env:SystemRoot\System32\msiexec.exe" -ArgumentList $arguments @options -Wait -PassThru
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
