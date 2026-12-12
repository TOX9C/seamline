# SPDX-FileCopyrightText: (C) 2026 Seamline contributors
# SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception

$ErrorActionPreference = 'Stop'
$base = 'https://github.com/TOX9C/seamline/releases/download/continuous'
$previous = Invoke-RestMethod "$base/latest.json"
$asset = $previous.assets.'windows-x64'
$url = "$base/seamline-$($previous.build).$($previous.attempt)-windows-x64.msi"
if ($asset.url -ne $url -or $previous.build -ge [int]$env:GITHUB_RUN_NUMBER) {
    throw 'Expected a previous Seamline Windows release.'
}

$msi = Join-Path $env:RUNNER_TEMP 'previous.msi'
Invoke-WebRequest -Uri $url -OutFile $msi
if ((Get-FileHash -LiteralPath $msi -Algorithm SHA256).Hash -ne $asset.sha256) {
    throw 'Previous MSI failed verification.'
}

$log = "$msi.log"
try {
    Write-Host "Installing build $($previous.build) before testing the upgrade to $env:GITHUB_RUN_NUMBER"
    $arguments = '/i "{0}" /qn /norestart /L*v "{1}"' -f $msi, $log
    $install = Start-Process msiexec.exe -ArgumentList $arguments -Wait -PassThru
    if ($install.ExitCode -ne 0) { throw "Initial install returned $($install.ExitCode)." }

    # Match Updater.cpp, including Windows PowerShell 5.1 and the encoded command.
    $work = Join-Path $env:RUNNER_TEMP 'Seamline update test'
    $null = New-Item -ItemType Directory -Path $work
    # QTemporaryDir lets other users read attributes but not file data.
    # Ordinary CI temp folders grant LocalSystem access and mask MSI error 110.
    $ownerSid = [Security.Principal.WindowsIdentity]::GetCurrent().User.Value
    & icacls.exe $work /inheritance:r /grant "*$($ownerSid):(OI)(CI)F" '*S-1-1-0:(OI)(CI)(RC,S,RA)' | Out-Null
    if ($LASTEXITCODE -ne 0) { throw 'Could not create a private update directory.' }
    $log = "$work.log"
    $env:SEAMLINE_UPDATE_FILE = Join-Path $work 'update.msi'
    $installed = Join-Path $env:ProgramFiles 'Seamline\seamline.exe'
    if (!(Test-Path $installed)) { throw 'Missing executable after initial install.' }
    $env:SEAMLINE_UPDATE_EXE = $null # Report errors to CI and skip GUI relaunch.
    $env:SEAMLINE_UPDATE_PID = $install.Id # Already exited.
    $package = Get-Item 'build/seamline-*.msi'
    $env:SEAMLINE_UPDATE_SHA256 = (Get-FileHash -LiteralPath $package.FullName -Algorithm SHA256).Hash
    [IO.File]::WriteAllBytes($env:SEAMLINE_UPDATE_FILE, [IO.File]::ReadAllBytes($package.FullName))
    $rules = (Get-Acl -LiteralPath $env:SEAMLINE_UPDATE_FILE).GetAccessRules($true, $true, [Security.Principal.SecurityIdentifier])
    $readers = @($rules | Where-Object { $_.FileSystemRights -band [Security.AccessControl.FileSystemRights]::ReadData })
    if ($readers.Count -ne 1 -or $readers[0].IdentityReference.Value -ne $ownerSid) {
        throw 'The test MSI must start with only the downloading user granted access.'
    }
    $script = Get-Content -Raw -Encoding UTF8 'src/lib/gui/update/install-windows.ps1'
    $command = [Convert]::ToBase64String([Text.Encoding]::Unicode.GetBytes($script))
    $helper = Start-Process powershell.exe -WorkingDirectory "$env:SystemRoot\System32" -PassThru -NoNewWindow `
        -ArgumentList "-NoProfile -NonInteractive -EncodedCommand $command"
    if (!$helper.WaitForExit(120000)) {
        $helper.Kill()
        throw 'Update timed out.'
    }
    if ($helper.ExitCode -ne 0 -or (Test-Path $work) -or (Test-Path $log)) {
        throw "Update helper failed or left temporary files (exit $($helper.ExitCode))."
    }

    $expected = Get-ChildItem 'tmp/seamline-pkg' -Recurse -Filter 'seamline.exe'
    if ((Get-FileHash $installed).Hash -ne (Get-FileHash $expected.FullName).Hash) {
        throw 'Installed executable does not match the new build.'
    }
    Write-Host 'MSI upgrade and cleanup passed.'
} catch {
    if (Test-Path $log) { Get-Content $log -Tail 80 }
    throw
}
