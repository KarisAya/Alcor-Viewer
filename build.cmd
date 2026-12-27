@echo off
setlocal
cd %~dp0 || exit /b 1
cmake --preset windows-release || exit /b 1
cmake --build --preset windows-release || exit /b 1
cpack --preset windows-release || exit /b 1