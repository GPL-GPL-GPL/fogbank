# Installs the built Fogbank.vst3 into the system VST3 folder.
# Close Ableton Live first (a loaded plugin binary can't be replaced).
# Right-click > Run with PowerShell, or run from an elevated prompt.
$src = Join-Path $PSScriptRoot "build\Fogbank_artefacts\Release\VST3\Fogbank.vst3"
$dst = "C:\Program Files\Common Files\VST3"
if (-not (Test-Path $src)) { Write-Error "Build not found - run the build first (see README)"; exit 1 }
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell -Verb RunAs -ArgumentList "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`""
    exit
}
Copy-Item $src $dst -Recurse -Force
Write-Host "Installed. Rescan plug-ins in Live if it doesn't appear."
