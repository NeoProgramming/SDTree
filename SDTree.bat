@echo off
setlocal
set PATH=%PATH%;c:\Qt\Qt5.14.2\5.14.2\msvc2017\bin;C:\Qt\Qt5.14.2\5.14.2\msvc2017\plugins
start "" "%~dp0Debug\SDTree.exe" %*
