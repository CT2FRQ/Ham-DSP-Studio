@echo off
setlocal
cd /d "%~dp0"
rem Faz o ZIP para publicar numa Release do GitHub.
rem Fica fora: config, gravacoes, session.json e os modelos rnnoise_weights_*.bin.
if not exist "Ham-DSP-Studio\HamDSPStudio.exe" (
  echo Falta compilar primeiro ^(COMPILAR.cmd^).
  pause
  exit /b 1
)
set "VER=%~1"
if "%VER%"=="" set /p "VER=Versao (ex: 2.7.12): "
if "%VER%"=="" exit /b 1
set "TMPD=%TEMP%\HamDSP_zip"
if exist "%TMPD%" rmdir /s /q "%TMPD%"
robocopy "Ham-DSP-Studio" "%TMPD%\Ham-DSP-Studio-%VER%" /E /XD config Gravacoes /XF rnnoise_weights_*.bin session.json *.log /NFL /NDL /NJH /NJS >nul
if not exist "Releases" mkdir "Releases"
set "ZIP=Releases\Ham-DSP-Studio-%VER%-win64.zip"
if exist "%ZIP%" del "%ZIP%"
powershell -NoProfile -Command "Compress-Archive -Path '%TMPD%\Ham-DSP-Studio-%VER%' -DestinationPath '%ZIP%'"
rmdir /s /q "%TMPD%"
if exist "%ZIP%" (
  echo PRONTO: %ZIP%
) else (
  echo NAO FEZ O ZIP
)
pause
