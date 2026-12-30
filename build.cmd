@echo off
setlocal
cd /d "%~dp0" || exit /b
cmake --preset windows-release -DALCOR_BUILD_INSTALLER=ON || exit /b
cmake --build --preset windows-release || exit /b
cpack --preset windows-release