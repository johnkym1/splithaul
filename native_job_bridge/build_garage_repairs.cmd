@echo off
rem Called after vcvars64, with the target's isolated output directory.
if "%~1"=="" exit /b 2
set "SAG=vendor\service_at_garage"
set "SAGOBJ=%~1\garage"
if not exist "%SAGOBJ%" mkdir "%SAGOBJ%"
cl /nologo /c /O2 /MT /W3 /EHsc /std:c++17 /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I "%SAG%\include" /I "%SAG%\third_party\minhook\include" /I vendor\scs_sdk_1_16\include garage_repairs.cpp "%SAG%\src\common.cpp" "%SAG%\src\ini_upgrade.cpp" "%SAG%\src\signatures.cpp" "%SAG%\src\world.cpp" "%SAG%\src\bay.cpp" "%SAG%\src\icon.cpp" "%SAG%\third_party\minhook\src\buffer.c" "%SAG%\third_party\minhook\src\hook.c" "%SAG%\third_party\minhook\src\trampoline.c" "%SAG%\third_party\minhook\src\hde\hde64.c" /Fo"%SAGOBJ%\\"
if errorlevel 1 exit /b 1
lib /nologo /OUT:"%~1\garage_repairs.lib" "%SAGOBJ%\*.obj"
exit /b %errorlevel%
