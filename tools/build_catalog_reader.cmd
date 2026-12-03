@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0"
if not exist "catalog-build" mkdir "catalog-build"
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /w /D_CRT_SECURE_NO_WARNINGS /I vendor\sii-decrypt\src\core /I vendor\sii-decrypt\src\crypto /I vendor\sii-decrypt\src\compress catalog_sii_read.cpp vendor\sii-decrypt\src\core\*.cpp vendor\sii-decrypt\src\crypto\*.cpp vendor\sii-decrypt\src\compress\*.cpp /Fo:catalog-build\ /Fe:catalog-build\CatalogSiiRead.exe
exit /b %errorlevel%
