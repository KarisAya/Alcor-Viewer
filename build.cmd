@echo off
setlocal
cd /d "%~dp0" || exit /b 1
cmake --preset windows-release -DALCOR_BUILD_INSTALLER=ON || exit /b 1
cmake --build --preset windows-release || exit /b 1
cpack --preset windows-release || exit /b 1
cmake --build --preset windows-release --target third_party_sources || exit /b 1
endlocal
