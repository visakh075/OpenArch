param(
    [string]$Preset = "win-mingw-release"
)
$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
python "$ScriptDir\qtbuild.py" build --preset $Preset
