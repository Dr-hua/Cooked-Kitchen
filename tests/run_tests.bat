@echo off
setlocal
cd /d "%~dp0"
set VCVARS=C:\\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars32.bat
call "%VCVARS%" >nul 2>&1
if errorlevel 1 (echo [FAIL] no Visual Studio build env & exit /b 1)

set RC=0

echo === build core_test ===
cl @core.rsp >nul 2>&1
if errorlevel 1 (echo [FAIL] core_test build failed & exit /b 1)

echo === build full_round_test ===
cl @round.rsp >nul 2>&1
if errorlevel 1 (echo [FAIL] full_round_test build failed & exit /b 1)

echo === build input_test ===
cl @input.rsp >nul 2>&1
if errorlevel 1 (echo [FAIL] input_test build failed & exit /b 1)

echo === build input_flow_test ===
cl @flow.rsp >nul 2>&1
if errorlevel 1 (echo [FAIL] input_flow_test build failed & exit /b 1)

echo.
echo === core logic test ===
core_test.exe ..\Resources\res\kitchen.json
if errorlevel 1 set RC=1

echo.
echo === end-to-end single dish ===
full_round_test.exe ..\Resources\res\kitchen.json
if errorlevel 1 set RC=1

echo.
echo === keyboard edge + keymap ===
input_test.exe
if errorlevel 1 set RC=1

echo.
echo === keyboard drives world ===
input_flow_test.exe ..\Resources\res\kitchen.json
if errorlevel 1 set RC=1

echo.
if "%RC%"=="0" (echo [OK] all passed) else (echo [FAIL] see above)
exit /b %RC%
