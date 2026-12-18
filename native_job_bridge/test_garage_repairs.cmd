@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist build\garage-tests mkdir build\garage-tests
call build_garage_repairs.cmd build\garage-tests
if errorlevel 1 exit /b 1
set "SAG=vendor\service_at_garage"
cl /nologo /O2 /MT /W4 /WX /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /I "%SAG%\include" /I vendor\scs_sdk_1_16\include garage_repairs_test.cpp build\garage-tests\garage_repairs.lib /Fobuild\garage-tests\garage_test.obj /Febuild\garage-tests\garage_test.exe
if errorlevel 1 exit /b 1
build\garage-tests\garage_test.exe
if errorlevel 1 exit /b 1
cl /nologo /O2 /MT /W3 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /D_CRT_SECURE_NO_WARNINGS /I "%SAG%\include" "%SAG%\tests\sig_test.cpp" build\garage-tests\garage_repairs.lib /Fobuild\garage-tests\sig_test.obj /Febuild\garage-tests\sig_test.exe
if errorlevel 1 exit /b 1
build\garage-tests\sig_test.exe "C:\Program Files (x86)\Steam\steamapps\common\American Truck Simulator\bin\win_x64\amtrucks.exe" "C:\Program Files (x86)\Steam\steamapps\common\Euro Truck Simulator 2\bin\win_x64\eurotrucks2.exe"
exit /b %errorlevel%
