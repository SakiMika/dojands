param(
    [Parameter(Mandatory = $true)][string]$DkpRoot,
    [string]$LogPath = (Join-Path $PSScriptRoot 'last_build.log')
)

Set-Location -LiteralPath $PSScriptRoot
$make = Join-Path $DkpRoot 'msys2\usr\bin\make.exe'
$cygpath = Join-Path $DkpRoot 'msys2\usr\bin\cygpath.exe'
if (-not (Test-Path -LiteralPath $make)) {
    "[ERROR] Missing make.exe: $make" | Set-Content -LiteralPath $LogPath -Encoding UTF8
    exit 1
}

$dkpPosix = $null
if (Test-Path -LiteralPath $cygpath) {
    $dkpPosix = (& $cygpath -u $DkpRoot 2>$null | Select-Object -First 1)
    if ($null -ne $dkpPosix) { $dkpPosix = $dkpPosix.ToString().Trim() }
}
if ([string]::IsNullOrWhiteSpace($dkpPosix)) {
    $drive = [System.IO.Path]::GetPathRoot($DkpRoot).Substring(0, 1).ToLowerInvariant()
    $tail = $DkpRoot.Substring(3).Replace('\', '/')
    $dkpPosix = "/$drive/$tail"
}

$env:PATH = "$(Join-Path $DkpRoot 'msys2\usr\bin');$(Join-Path $DkpRoot 'devkitARM\bin');$(Join-Path $DkpRoot 'tools\bin');$env:PATH"
$env:DEVKITPRO = $dkpPosix
$env:DEVKITARM = "$dkpPosix/devkitARM"

Remove-Item -LiteralPath $LogPath -Force -ErrorAction SilentlyContinue
function Log([string]$Text) { $Text | Tee-Object -FilePath $LogPath -Append }
function Run-Make([string[]]$Arguments) {
    # PowerShell 5 wraps native stderr records as NativeCommandError when they
    # reach formatting/tee unchanged. Convert every record to plain text first.
    & $make @Arguments 2>&1 | ForEach-Object {
        if ($_ -is [System.Management.Automation.ErrorRecord]) { $_.Exception.Message }
        else { $_.ToString() }
    } | Tee-Object -FilePath $LogPath -Append | Out-Host
    $nativeCode = [int]$LASTEXITCODE
    return $nativeCode
}

Log 'DoJa v169 Monster Hunter build log'
Log ("Started: {0}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
Log ("DEVKITPRO: {0}" -f $DkpRoot)
Log ("DEVKITPRO_POSIX: {0}" -f $dkpPosix)

$blob = Join-Path $PSScriptRoot 'embedded\doja_scratchpad.lz7b'
if (-not (Test-Path -LiteralPath $blob)) {
    Log '[ERROR] Missing embedded/doja_scratchpad.lz7b. Run build-doja.bat first.'
    exit 2
}
Log ("[CHECK] Embedded ScratchPad wrapper: {0} bytes" -f (Get-Item -LiteralPath $blob).Length)
Log '[CHECK] Runtime expands Nintendo LZ77 before KVM; NitroFS is not used.'
Log '[1/2] Cleaning...'
$code = Run-Make @('clean')
if ($code -ne 0) { Log ("[ERROR] Clean failed: {0}" -f $code); exit $code }

Log '[2/2] Building Nintendo DS ROM...'
$code = Run-Make @()
if ($code -eq 0) { Log '[OK] Build completed.' } else { Log ("[ERROR] Build failed: {0}" -f $code) }
Log ("Finished: {0}" -f (Get-Date -Format 'yyyy-MM-dd HH:mm:ss'))
exit $code
