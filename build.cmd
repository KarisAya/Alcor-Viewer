@echo off
setlocal
where cmake >nul 2>nul || set "PATH=C:\Qt\Tools\CMake_64\bin;%PATH%"
cmake -P "%~dp0build.cmake"
exit /b %errorlevel%
