@echo off
py -3 "%~dp0postbuild.py" --release
exit /b %errorlevel%
