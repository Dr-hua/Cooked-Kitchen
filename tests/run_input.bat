@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat" >nul
if errorlevel 1 echo [ERR] vcvars32 failed & exit /b 1
cl @input.rsp
if errorlevel 1 echo [ERR] compile failed & exit /b 1
input_test.exe
exit /b %errorlevel%
