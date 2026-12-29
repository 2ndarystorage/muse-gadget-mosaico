@echo off
setlocal
cd /d "%~dp0"
where py >nul 2>&1
if errorlevel 1 (
    python -X utf8 claude_web_setup.py
) else (
    py -3 -X utf8 claude_web_setup.py
)
if errorlevel 1 pause
