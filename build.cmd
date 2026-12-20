@echo off
setlocal

set "version=0.1.0"
set "platform=windows-x64"
set "name=Alcor-Viewer-%version%-%platform%"
set "folder=build/%name%"

cmake --preset release || exit /b 1
cmake --build --preset release || exit /b 1
cmake --install build/release --prefix %folder% --component Runtime