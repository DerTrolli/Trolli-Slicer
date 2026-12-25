@REM Trolli Slicer: the same cmake call as build_release_vs2022.bat, without crash reports, tools and debug symbols
@echo off
if not exist build mkdir build
cd build
set DEPS=%CD%\..\deps\build\OrcaSlicer_dep
if "%WindowsSDKVersion%"=="" for /f %%d in ('dir /b /ad /on "%WindowsSdkDir%Include\10.*"') do set WindowsSDKVersion=%%d\
echo SDK %WindowsSDKVersion%
cmake .. -G "Visual Studio 17 2022" -A x64 -DBBL_RELEASE_TO_PUBLIC=1 -DORCA_TOOLS=OFF -DSLIC3R_SENTRY=OFF -DSLIC3R_MSVC_PDB=OFF -DSLIC3R_BUILD_PERF_TEST=OFF -DTROLLI_NO_COMMIT_HASH=ON -DCMAKE_PREFIX_PATH="%DEPS%/usr/local" -DOPENSSL_ROOT_DIR="%DEPS%/usr/local" -DCMAKE_INSTALL_PREFIX="./Snapmaker_Orca" -DCMAKE_BUILD_TYPE=Release -DWIN10SDK_PATH="%WindowsSdkDir%Include\%WindowsSDKVersion%\"
