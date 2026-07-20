<#
    このファイルは UTF-8 (BOM 付き) で保存すること。BOM がないと Windows PowerShell 5.1 が
    CP932 として読み、日本語コメントが化けて構文エラーになる。

.SYNOPSIS
    Windows でビルドして起動する。

.DESCRIPTION
    Qt のインストール先を自動検出し、CMake (Ninja) で構成・ビルドして実行する。
    環境変数 QTDIR、または -QtDir で明示的に指定することもできる。

.EXAMPLE
    .\run.ps1
    .\run.ps1 -QtDir C:\Qt\6.11.1\msvc2022_64 -BuildType Debug
#>
[CmdletBinding()]
param(
    [string]$QtDir = $env:QTDIR,
    [ValidateSet("Release", "Debug")]
    [string]$BuildType = "Release",
    [switch]$NoRun
)

$ErrorActionPreference = "Stop"
$root = $PSScriptRoot

function Find-QtDir {
    foreach ($base in @("C:\Qt", "D:\Qt", "$env:USERPROFILE\Qt")) {
        if (-not (Test-Path $base)) { continue }
        $versions = Get-ChildItem $base -Directory -ErrorAction SilentlyContinue |
            Where-Object { $_.Name -match '^6\.\d+' } |
            Sort-Object { [version]$_.Name } -Descending
        foreach ($v in $versions) {
            foreach ($kit in @("mingw_64", "msvc2022_64", "msvc2019_64")) {
                $candidate = Join-Path $v.FullName $kit
                if (Test-Path (Join-Path $candidate "bin\Qt6Core.dll")) { return $candidate }
            }
        }
    }
    return $null
}

if (-not $QtDir) { $QtDir = Find-QtDir }
if (-not $QtDir -or -not (Test-Path $QtDir)) {
    throw "Qt 6 が見つかりません。-QtDir か環境変数 QTDIR で指定してください（例: C:\Qt\6.11.1\mingw_64）。"
}
Write-Host "Qt: $QtDir" -ForegroundColor Cyan

# Qt に同梱の CMake / Ninja / MinGW をあれば使う。
$qtRoot = Split-Path (Split-Path $QtDir -Parent) -Parent
$toolPaths = @(
    (Join-Path $QtDir "bin"),
    (Join-Path $qtRoot "Tools\Ninja"),
    (Join-Path $qtRoot "Tools\CMake_64\bin")
)
if ($QtDir -like "*mingw*") {
    $mingw = Get-ChildItem (Join-Path $qtRoot "Tools") -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like "mingw*" } | Select-Object -First 1
    if ($mingw) { $toolPaths += (Join-Path $mingw.FullName "bin") }
}
$env:PATH = ($toolPaths | Where-Object { Test-Path $_ }) -join ";" | ForEach-Object { "$_;$env:PATH" }

$buildDir = Join-Path $root "build\$($BuildType.ToLower())"
# -D... は必ず全体を引用符で囲む。囲まないと PowerShell はトークン全体を
# パラメータ名とみなし、中の $BuildType が展開されないまま cmake に渡る。
cmake -S $root -B $buildDir -G Ninja `
    "-DCMAKE_BUILD_TYPE=$BuildType" `
    "-DCMAKE_PREFIX_PATH=$($QtDir -replace '\\', '/')"
if ($LASTEXITCODE -ne 0) { throw "cmake の構成に失敗しました。" }

cmake --build $buildDir
if ($LASTEXITCODE -ne 0) { throw "ビルドに失敗しました。" }

if (-not $NoRun) {
    & (Join-Path $buildDir "three-body.exe")
}
