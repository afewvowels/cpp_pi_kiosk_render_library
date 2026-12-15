# build_windows.ps1 - build the library and examples on Windows, for working on a project at the
# desktop before it goes to a Pi. Needs Visual Studio 2022 (C++ workload) or its Build Tools, and
# CMake (both come with Visual Studio). SDL2 is downloaded and built the first time (a few minutes).
#   .\build_windows.ps1      then   .\build\examples\hello_kiosk\Release\hello_kiosk.exe --WINDOWED=1
$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot
cmake -S . -B build
cmake --build build --config Release --parallel
Push-Location build
ctest -C Release --output-on-failure
Pop-Location
Write-Host ""
Write-Host "Built. Try:  .\build\examples\hello_kiosk\Release\hello_kiosk.exe --WINDOWED=1 --STATS=1"
