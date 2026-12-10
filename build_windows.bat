@echo off
REM Compile Noise Match EQ en VST3 (necessite Visual Studio 2022 + CMake + Git)
cmake -B build -G "Visual Studio 17 2022" -A x64
if errorlevel 1 goto :err
cmake --build build --config Release --target NoiseMatchEQ_VST3
if errorlevel 1 goto :err
echo.
echo Termine. Copie le DOSSIER suivant dans C:\Program Files\Common Files\VST3 :
echo   build\NoiseMatchEQ_artefacts\Release\VST3\Noise Match EQ.vst3
goto :end
:err
echo Erreur pendant la compilation.
:end
pause
