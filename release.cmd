@echo off
setlocal
set "version=v0.1.0"

cd /d "%~dp0" || exit /b
git tag -a "%version%" -m "Release %version%" || exit /b
git push origin "refs/tags/%version%"
