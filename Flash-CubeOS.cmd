@echo off
setlocal
pushd "%~dp0" || exit /b 1
set "PYTHONUTF8=1"
if not defined CUBEOS_PYTHON set "CUBEOS_PYTHON=python"
if not defined VIRTUAL_ENV if not defined CONDA_PREFIX if "%CUBEOS_PYTHON%"=="python" if exist ".venv\Scripts\python.exe" set "CUBEOS_PYTHON=.venv\Scripts\python.exe"
"%CUBEOS_PYTHON%" -B -X utf8 tools\flash_cube.py %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" echo Check Python and dependencies: python -m pip install -r requirements-flash.txt
popd
if "%~1"=="" pause
exit /b %RC%
