@echo off
setlocal
cd /d "%~dp0"
set PYTHONUTF8=1
set PY=
py -3 -c "import sys" >nul 2>nul && set PY=py -3
if not defined PY python -c "import sys" >nul 2>nul && set PY=python
if not defined PY (
  echo No encuentro Python 3. Instalalo desde https://www.python.org y vuelve a abrir este archivo.
  if not defined CONVERTIR_SIN_PAUSA pause
  exit /b 1
)
%PY% tools\convertir.py %*
set R=%ERRORLEVEL%
if not defined CONVERTIR_SIN_PAUSA pause
exit /b %R%
