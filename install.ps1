# Installs the built Boxworks.vst3 into the system VST3 folder, removing any
# old Fogbank.vst3 bundle (same plugin ID — only one may exist).
# Close Ableton Live first (a loaded plugin binary can't be replaced).
$src = Join-Path $PSScriptRoot "build\Fogbank_artefacts\Release\VST3\Boxworks.vst3"
$dst = "C:\Program Files\Common Files\VST3"
if (-not (Test-Path $src)) { Write-Error "Build not found - run the build first (see README)"; exit 1 }
$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) {
    Start-Process powershell -Verb RunAs -ArgumentList "-ExecutionPolicy", "Bypass", "-File", "`"$PSCommandPath`""
    exit
}
$old = Join-Path $dst "Fogbank.vst3"
if (Test-Path $old) { Remove-Item $old -Recurse -Force }
Copy-Item $src $dst -Recurse -Force
Write-Host "Installed Boxworks. Rescan plug-ins in Live if it doesn't appear."
