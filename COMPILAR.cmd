@echo off
setlocal EnableExtensions
chcp 65001 >nul
cd /d "%~dp0"
title Ham DSP Studio - compilar
rem Outra versao do Qt: definir QT_DIR antes de abrir este ficheiro.
if not defined QT_DIR set "QT_DIR=C:\Qt\6.12.0\msvc2022_64"
if not exist "%QT_DIR%\bin\Qt6Core.dll" (
 echo ERRO: Qt nao encontrado em "%QT_DIR%".
 goto falhou
)
if defined VSCMD_VER goto ambiente
set "VCVARS="
for %%P in (
 "C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools"
 "C:\Program Files\Microsoft Visual Studio\18\Community"
 "C:\Program Files\Microsoft Visual Studio\18\Professional"
 "C:\Program Files\Microsoft Visual Studio\2022\Community"
 "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
) do if not defined VCVARS if exist "%%~P\VC\Auxiliary\Build\vcvars64.bat" set "VCVARS=%%~P\VC\Auxiliary\Build\vcvars64.bat"
if not defined VCVARS (
 echo ERRO: Visual Studio com C++ nao encontrado.
 goto falhou
)
call "%VCVARS%"
if errorlevel 1 goto falhou
:ambiente
set "PATH=%VSINSTALLDIR%Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VSINSTALLDIR%Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%QT_DIR%\bin;%PATH%"
set "SAIDA=%~dp0Ham-DSP-Studio"
rem V27.11: a pasta antiga NR-DSP-Portable passa a chamar-se Ham-DSP-Studio (mantem DLL, modelos e licencas).
if not exist "%SAIDA%" if exist "%~dp0NR-DSP-Portable" ren "%~dp0NR-DSP-Portable" "Ham-DSP-Studio"
if not exist "%SAIDA%" mkdir "%SAIDA%"
set "LOG=%~dp0build-log.txt"
echo Ham DSP Studio %DATE% %TIME% > "%LOG%"

echo [1/4] Preparar bibliotecas...
cmake -S cmake -B build-deps -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 >> "%LOG%" 2>&1
if errorlevel 1 goto falhou
echo [2/4] Compilar bibliotecas DSP (os modelos NR5 demoram uns minutos)...
cmake --build build-deps --target wdsp rnnoise_modern --parallel >> "%LOG%" 2>&1
if errorlevel 1 goto falhou
for %%F in (wdsp.dll rnnoise-modern.dll) do (
 copy /y "build-deps\bin\%%F" "%SAIDA%\%%F" >> "%LOG%" 2>&1
 if errorlevel 1 goto falhou
)
rem Numa copia limpa do GitHub faltam as restantes DLL: compilar e juntar so nesse caso.
if not exist "%SAIDA%\specbleach.dll" (
 cmake --build build-deps --target rnnoise libspecbleach --parallel >> "%LOG%" 2>&1
 if errorlevel 1 goto falhou
 copy /y "build-deps\bin\rnnoise.dll" "%SAIDA%\rnnoise.dll" >> "%LOG%" 2>&1
 for %%F in (build-deps\bin\*specbleach*.dll) do copy /y "%%F" "%SAIDA%\specbleach.dll" >> "%LOG%" 2>&1
)
if not exist "%SAIDA%\fftw3.dll" for /r build-deps %%F in (fftw3.dll) do if exist "%%F" copy /y "%%F" "%SAIDA%\fftw3.dll" >> "%LOG%" 2>&1
echo [3/4] Compilar o programa...
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_PREFIX_PATH=%QT_DIR%" -DNR_FETCH_PORTAUDIO=OFF "-DNR_RUNTIME_DIR=%SAIDA%" >> "%LOG%" 2>&1
if errorlevel 1 goto falhou
cmake --build build --target RecordingCodecs NRDSPStudio NRClockSyncTest NRLatencyRecoveryTest NRRxLevelerTest NRSpectrumTest NRInputControlTest NRAudioMonitorTest NROutputGateTest NRLevelerHangTest NRRecorderTest NRFFTCodecTest --parallel >> "%LOG%" 2>&1
if errorlevel 1 goto falhou
copy /y "build\HamDSPStudio.exe" "%SAIDA%\HamDSPStudio.exe" >> "%LOG%" 2>&1
if errorlevel 1 (
 echo Fecha o Ham DSP Studio e tenta outra vez.
 goto falhou
)
if exist "%SAIDA%\NRDSPStudio.exe" del "%SAIDA%\NRDSPStudio.exe" >> "%LOG%" 2>&1
rem V2.7.15: o aviso de versao nova usa o Qt Network (e o plugin tls); instalar se faltar.
set "DEPLOY="
if not exist "%SAIDA%\Qt6Core.dll" set "DEPLOY=1"
if not exist "%SAIDA%\Qt6Network.dll" set "DEPLOY=1"
if not exist "%SAIDA%\tls" set "DEPLOY=1"
if defined DEPLOY windeployqt --release --no-translations "%SAIDA%\HamDSPStudio.exe" >> "%LOG%" 2>&1
rem V2.7.16: o windeployqt junta ~60 MB que o programa nao usa (OpenGL por software, shaders, vc_redist).
for %%F in (opengl32sw.dll d3dcompiler_47.dll dxcompiler.dll dxil.dll vc_redist.x64.exe) do if exist "%SAIDA%\%%F" del "%SAIDA%\%%F" >> "%LOG%" 2>&1
echo [4/4] Testes automaticos...
ctest --test-dir build --output-on-failure >> "%LOG%" 2>&1
if errorlevel 1 (
 echo.
 echo ATENCAO: compilou, mas algum teste falhou. Ver build-log.txt
 if /i not "%~1"=="--sem-pausa" pause
 exit /b 2
)
echo.
echo PRONTO. O programa esta em:
echo   %SAIDA%\HamDSPStudio.exe
echo.
echo [ZIP] Criar o ZIP para as Releases...
call "%~dp0FAZER_ZIP.cmd" --sem-pausa
if /i not "%~1"=="--sem-pausa" pause
exit /b 0
:falhou
echo.
echo NAO COMPILOU. O motivo esta no fim do ficheiro build-log.txt
if /i not "%~1"=="--sem-pausa" pause
exit /b 1
