[CmdletBinding()]
param(
    [ValidateSet('Debug', 'Release', 'All')]
    [string]$Configuration = 'All'
)

$ErrorActionPreference = 'Stop'
$solution = Join-Path $PSScriptRoot '..\driver\Edr.sln'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (!(Test-Path -LiteralPath $vswhere)) {
    throw 'Visual Studio Installer discovery tool (vswhere.exe) is missing.'
}

$msbuild = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find 'MSBuild\Current\Bin\amd64\MSBuild.exe'
if ($LASTEXITCODE -ne 0 -or !$msbuild) {
    throw 'Could not locate x64 MSBuild with Visual Studio C++ tools.'
}

$configurations = if ($Configuration -eq 'All') { 'Debug', 'Release' } else { $Configuration }
foreach ($name in $configurations) {
    Write-Host "Building $name x64 using $msbuild"
    & $msbuild $solution /t:Build "/p:Configuration=$name" /p:Platform=x64 /p:SignMode=Off /nologo /v:minimal /clp:Summary
    if ($LASTEXITCODE -ne 0) {
        throw "MSBuild failed for $name x64 (exit $LASTEXITCODE)."
    }
    Get-Item -LiteralPath (Join-Path $PSScriptRoot "..\driver\build\x64\$name\Edr.sys") |
        Select-Object FullName, Length
}
