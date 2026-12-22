#requires -Version 7.0
[CmdletBinding()]
param(
    [string]$QtRoot = 'C:\Qt\Qt5.12.9\5.12.9\msvc2017_64',
    [string]$VsRoot = 'C:\Program Files (x86)\Microsoft Visual Studio\2017\Community',
    [string]$CMake = 'C:\Program Files\CMake\bin\cmake.exe',
    [string]$RuntimeDir = 'C:\Program Files\Microsoft Visual Studio\18\Community\VC\Redist\MSVC\14.51.36231\x64\Microsoft.VC145.CRT',
    [string]$PackageName = 'TokenUsage'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$manifest = Get-Content -LiteralPath (Join-Path $root 'third_party\tokscale\manifest.json') -Raw | ConvertFrom-Json
$scanner = Join-Path $root 'third_party\tokscale\tokscale.exe'
if (-not (Test-Path -LiteralPath $scanner)) {
    $installed = Join-Path $env:LOCALAPPDATA 'Programs\Token Monitor\resources\app.asar.unpacked\node_modules\@tokscale\cli-win32-x64-msvc\bin\tokscale.exe'
    if (Test-Path -LiteralPath $installed) {
        Copy-Item -LiteralPath $installed -Destination $scanner
    }
    else {
        Invoke-WebRequest -Uri $manifest.downloadUrl -OutFile $scanner
    }
}
if ((Get-FileHash -LiteralPath $scanner -Algorithm SHA256).Hash -ine $manifest.sha256) {
    throw '统计核心 SHA-256 与固定版本不符，请检查 third_party\tokscale\tokscale.exe。'
}

$vcvars = Join-Path $VsRoot 'VC\Auxiliary\Build\vcvars64.bat'
$startInfo = [System.Diagnostics.ProcessStartInfo]::new()
$startInfo.FileName = $env:ComSpec
$startInfo.Arguments = '/d /s /c "chcp 65001 >nul && call "{0}" >nul && set"' -f $vcvars
$startInfo.UseShellExecute = $false
$startInfo.RedirectStandardOutput = $true
$startInfo.StandardOutputEncoding = [System.Text.Encoding]::UTF8
$compilerEnvironment = [System.Diagnostics.Process]::Start($startInfo)
$environment = $compilerEnvironment.StandardOutput.ReadToEnd() -split "\r?\n"
$compilerEnvironment.WaitForExit()
$environmentExitCode = $compilerEnvironment.ExitCode
$compilerEnvironment.Dispose()
if ($environmentExitCode -ne 0) {
    throw '无法载入 MSVC x64 编译环境。'
}
foreach ($line in $environment) {
    $separator = $line.IndexOf('=')
    if ($separator -gt 0) {
        [Environment]::SetEnvironmentVariable($line.Substring(0, $separator), $line.Substring($separator + 1), 'Process')
    }
}

$build = Join-Path $root 'build'
& $CMake -S $root -B $build -G 'NMake Makefiles' "-DCMAKE_PREFIX_PATH=$QtRoot" '-DCMAKE_BUILD_TYPE=Release'
if ($LASTEXITCODE -ne 0) {
    throw 'CMake 配置失败。'
}
& $CMake --build $build
if ($LASTEXITCODE -ne 0) {
    throw '编译失败。'
}

$releaseRoot = Join-Path $root 'dist'
$dist = Join-Path $releaseRoot $PackageName
New-Item -ItemType Directory -Path $dist -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $build 'TokenUsage.exe') -Destination $dist
Copy-Item -LiteralPath (Join-Path $build 'engine') -Destination $dist -Recurse -Force
& (Join-Path $QtRoot 'bin\windeployqt.exe') --release --compiler-runtime --no-translations (Join-Path $dist 'TokenUsage.exe')
if ($LASTEXITCODE -ne 0) {
    throw 'Qt 运行依赖打包失败。'
}
foreach ($runtime in Get-ChildItem -LiteralPath $RuntimeDir -Filter '*.dll' -File) {
    Copy-Item -LiteralPath $runtime.FullName -Destination $dist
    Copy-Item -LiteralPath $runtime.FullName -Destination (Join-Path $dist 'engine')
}
Copy-Item -LiteralPath (Join-Path $root 'README.md'), (Join-Path $root 'LICENSE'), (Join-Path $root 'THIRD_PARTY_NOTICES.md') -Destination $dist
Copy-Item -LiteralPath (Join-Path $root 'licenses') -Destination $dist -Recurse -Force
Copy-Item -LiteralPath (Join-Path $root 'third_party\tokscale\manifest.json') -Destination (Join-Path $dist 'engine\manifest.json')
$archive = Join-Path $root "dist\$PackageName-win64.zip"
Compress-Archive -Path $dist -DestinationPath $archive -Force
$sourceArchive = Join-Path $root "dist\$PackageName-source.zip"
$sourceItems = @('src', 'assets', 'resources', 'scripts', 'licenses', 'CMakeLists.txt', '.gitignore', '.gitattributes', 'README.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md') |
    ForEach-Object { Join-Path $root $_ }
Compress-Archive -LiteralPath $sourceItems -DestinationPath $sourceArchive -Force
Add-Type -AssemblyName System.IO.Compression.FileSystem
$sourceZip = [System.IO.Compression.ZipFile]::Open($sourceArchive, 'Update')
try {
    [System.IO.Compression.ZipFileExtensions]::CreateEntryFromFile($sourceZip,
        (Join-Path $root 'third_party\tokscale\manifest.json'), 'third_party/tokscale/manifest.json') | Out-Null
}
finally {
    $sourceZip.Dispose()
}
$keepNames = @($PackageName, "$PackageName-win64.zip", "$PackageName-source.zip")
$obsolete = @(Get-ChildItem -LiteralPath $releaseRoot | Where-Object {
    $_.Name -match '^TokenUsage(?:Lite)?(?:-\d+\.\d+\.\d+(?:-[a-z0-9-]+)?)?(?:-(?:win64|source)\.zip)?$' -and
        $_.Name -notin $keepNames
})
foreach ($item in $obsolete) {
    Remove-Item -LiteralPath $item.FullName -Recurse -Force
}
Write-Host "已清理旧发布产物：$($obsolete.Count) 项，仅保留本次运行目录及运行／源码压缩包。"
Write-Host "程序：$(Join-Path $dist 'TokenUsage.exe')"
Write-Host "压缩包：$archive"
Write-Host "源码包：$sourceArchive"
