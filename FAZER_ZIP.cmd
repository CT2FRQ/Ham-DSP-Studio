@echo off
setlocal
cd /d "%~dp0"
rem Faz o ZIP para publicar numa Release do GitHub. O COMPILAR.cmd chama-o no fim.
rem A versao vem de src\buildstamp.cpp (nrVersion), a mesma que aparece no titulo.
rem Fica fora: config, gravacoes, session.json e os modelos rnnoise_weights_*.bin.
rem V2.7.16: tambem ficam fora o OpenGL por software, os compiladores de shaders e o instalador
rem vc_redist (o programa nao usa OpenGL e as DLL do Visual C++ ja vao na pasta).
set "PAUSA=1"
if /i "%~1"=="--sem-pausa" set "PAUSA="
if not exist "Ham-DSP-Studio\HamDSPStudio.exe" (
  echo Falta compilar primeiro ^(COMPILAR.cmd^).
  goto fim
)
set "VER="
for /f tokens^=2^ delims^=^" %%V in ('findstr /c:"nrVersion()" "src\buildstamp.cpp"') do set "VER=%%V"
if "%VER%"=="" (
  echo Nao encontrei a versao em src\buildstamp.cpp.
  goto fim
)
set "TMPD=%TEMP%\HamDSP_zip"
if exist "%TMPD%" rmdir /s /q "%TMPD%"
robocopy "Ham-DSP-Studio" "%TMPD%\Ham-DSP-Studio-%VER%" /E /XD config Gravacoes /XF rnnoise_weights_*.bin session.json *.log opengl32sw.dll d3dcompiler_47.dll dxcompiler.dll dxil.dll vc_redist.x64.exe /NFL /NDL /NJH /NJS >nul
if not exist "Releases" mkdir "Releases"
set "ZIP=Releases\Ham-DSP-Studio-%VER%-win64.zip"
if exist "%ZIP%" del "%ZIP%"
powershell -NoProfile -Command "Compress-Archive -Path '%TMPD%\Ham-DSP-Studio-%VER%' -DestinationPath '%ZIP%'"
rmdir /s /q "%TMPD%"
if exist "%ZIP%" (
  echo ZIP PRONTO: %ZIP%
) else (
  echo NAO FEZ O ZIP
)
:fim
if defined PAUSA pause
