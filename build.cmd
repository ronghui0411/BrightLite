@echo off
cd /d "%~dp0"
g++ BrightLite.cpp -o BrightLite.exe -Os -s -static -municode -mwindows -ldxva2 -lcomctl32 -lgdi32 -Wall -lgdiplus -ldwmapi -lcomdlg32


