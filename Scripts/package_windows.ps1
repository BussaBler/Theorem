param(
    [ValidateSet("vulkan", "dx12")]
    [string]$Renderer = "vulkan"
)

$ErrorActionPreference = "Stop"

$Root = Resolve-Path (Join-Path $PSScriptRoot "..")
$BuildDir = Join-Path $Root "build-shipping"
$DistDir = Join-Path $Root "dist"
$ZipPath = Join-Path $DistDir "Theorem-Windows-x64.zip"

cmake -S $Root -B $BuildDir -DAX_RENDERER=$Renderer -DAX_SHIPPING=ON
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed" }
cmake --build $BuildDir --config Release
if ($LASTEXITCODE -ne 0) { throw "Build failed" }

$Exe = Get-ChildItem -Path (Join-Path $BuildDir "Bin/Runtime") -Recurse -Filter "Theorem.exe" | Select-Object -First 1
if (-not $Exe) { throw "Theorem.exe was not produced" }
$OutputDir = $Exe.DirectoryName

if (-not (Test-Path (Join-Path $OutputDir "Axiom/Packages/Packages.json"))) {
    throw "Engine packages were not copied next to Theorem.exe"
}

$Staging = Join-Path $DistDir "Theorem"
if (Test-Path $Staging) { Remove-Item $Staging -Recurse -Force }
New-Item -ItemType Directory -Path $Staging | Out-Null
Copy-Item $Exe.FullName $Staging
Get-ChildItem -Path $OutputDir -Filter "*.dll" | Copy-Item -Destination $Staging
Copy-Item (Join-Path $OutputDir "Axiom") $Staging -Recurse

if (Test-Path $ZipPath) { Remove-Item $ZipPath -Force }
Compress-Archive -Path $Staging -DestinationPath $ZipPath
Remove-Item $Staging -Recurse -Force

Write-Host "Created $ZipPath"
