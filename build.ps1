
param(
    [string]$Project = "Assignment2"
)

$root = $PSScriptRoot
$source = Join-Path $root $Project
$build = Join-Path $source "build"

if (!(Test-Path "$source/CMakeLists.txt")) {
    throw "没有找到 $source/CMakeLists.txt"
}

cmake -S $source -B $build `
    -G "Visual Studio 16 2019" -A x64 `
    -DCMAKE_TOOLCHAIN_FILE="D:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake" `
    -DVCPKG_TARGET_TRIPLET=x64-windows `
    -DCMAKE_PREFIX_PATH="D:/dev/vcpkg/installed/x64-windows"

if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

cmake --build $build --config Release
exit $LASTEXITCODE
