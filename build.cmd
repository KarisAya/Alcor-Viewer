@echo off
setlocal
cd %~dp0 || exit /b 1
cmake --preset release || exit /b 1
cmake --build --preset release || exit /b 1
cpack --preset release