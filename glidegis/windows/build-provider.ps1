# SPDX-License-Identifier: GPL-2.0-or-later
# Build the optional pilot in a new directory. No installed profile is modified.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)] [string] $ToolchainRoot,
    [Parameter(Mandatory=$true)] [string] $OutputDirectory
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$build = (Resolve-Path -LiteralPath $ToolchainRoot).Path
$vc = Join-Path $build 'msvc'
$tools = Join-Path $vc 'bin\Hostx64\x64'
$qt = Join-Path $build 'osgeo\apps\Qt5'
$gis = Join-Path $build 'osgeo\apps\qgis-ltr'
$sdk = Join-Path $build 'sdk\Include\10.0.26100.0'
$src = (Resolve-Path -LiteralPath (Join-Path $root '..\..\src\analysis\processing')).Path
if (Test-Path -LiteralPath $OutputDirectory) { throw 'Choose a new, empty output location.' }
if (!(Test-Path -LiteralPath "$tools\cl.exe")) { throw 'Expected MSVC under ToolchainRoot\msvc' }
$out = (New-Item -ItemType Directory -Path $OutputDirectory).FullName
$oldPath,$oldInclude,$oldLib = $env:PATH,$env:INCLUDE,$env:LIB
Push-Location $out
try {
    $env:PATH = "$tools;$oldPath"
    $env:INCLUDE = "$src;$gis\include;$build\osgeo\include;$qt\include;$qt\include\QtCore;$qt\include\QtGui;$qt\include\QtWidgets;$qt\include\QtXml;$qt\include\QtNetwork;$qt\include\QtSql;$qt\include\QtConcurrent;$qt\include\QtSvg;$qt\include\QtPrintSupport;$vc\include;$sdk\ucrt;$sdk\shared;$sdk\um;$sdk\winrt"
    $env:LIB = "$gis\lib;$qt\lib;$vc\lib\x64;$build\sdk\um\x64;$build\sdk\ucrt\x64"
    $flags = @('/nologo','/std:c++17','/Zc:__cplusplus','/permissive-','/EHsc','/utf-8','/MD','/O2','/MP3','/bigobj','/DNDEBUG','/DWIN32','/D_WINDOWS','/DNOMINMAX','/D_USE_MATH_DEFINES','/DQT_NO_DEBUG','/DUNICODE','/D_UNICODE','/LD')
    & "$tools\cl.exe" @flags "$root\provider.cpp" "$src\qgsalgorithmjoinbyattribute.cpp" "$src\qgsalgorithmjoinbylocation.cpp" /link /OUT:ltrjoins.dll /INCREMENTAL:NO /OPT:REF /OPT:ICF qgis_core.lib Qt5Core.lib Qt5Gui.lib Qt5Widgets.lib Qt5Xml.lib Qt5Network.lib
    if ($LASTEXITCODE -ne 0) { throw "Compiler or linker failed for the pilot" }
    $digest = (Get-FileHash -LiteralPath "$out\ltrjoins.dll" -Algorithm SHA256).Hash.ToLowerInvariant()
    $dest = Join-Path $out 'ltr_pilot'
    Copy-Item -LiteralPath (Join-Path $root 'ltr_pilot') -Destination $dest -Recurse
    Copy-Item -LiteralPath "$out\ltrjoins.dll" -Destination $dest
    $loader = Join-Path $dest '__init__.py'
    $source = [IO.File]::ReadAllText($loader)
    $original = 'b74d53596a41ab0bb1b4e103229b16c92a3d0e7aa80bd256b23a28aae8e733eb'
    if (!$source.Contains($original)) { throw 'Unexpected provider loader' }
    [IO.File]::WriteAllText($loader, $source.Replace($original,$digest), [Text.UTF8Encoding]::new($false))
    Write-Output "Plugin directory $dest"
    Write-Output "Provider SHA-256 $digest"
} finally {
    $env:PATH,$env:INCLUDE,$env:LIB = $oldPath,$oldInclude,$oldLib
    Pop-Location
}
