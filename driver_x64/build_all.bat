@echo off
setlocal

set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvarsall.bat"
if not exist "%VCVARS%" (
    for %%E in (Professional Enterprise BuildTools) do (
        if exist "C:\Program Files\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvarsall.bat" (
            set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\%%E\VC\Auxiliary\Build\vcvarsall.bat"
        )
    )
)

echo [*] Building 64-bit (x64) afb16.dll and afb16_tool.exe ...
if not exist "%~dp0bin\x64" mkdir "%~dp0bin\x64"
cmd /c "call "%VCVARS%" x64 && cl /nologo /W3 /O2 /LD "%~dp0src\afb16_winusb.c" /I"%~dp0..\sdk\include" /Fo"%~dp0bin\x64\\" /Fe"%~dp0bin\x64\afb16.dll" /link /DEF:"%~dp0src\afb16.def" winusb.lib setupapi.lib advapi32.lib user32.lib ole32.lib && cl /nologo /W3 /O1 "%~dp0..\sdk\examples\afb_vst_example.c" "%~dp0..\sdk\src\afblib.c" /I"%~dp0..\sdk\include" /Fo"%~dp0bin\x64\\" /Fe"%~dp0bin\x64\afb16_tool.exe""
if errorlevel 1 exit /b 1

echo.
echo [*] Building 32-bit (x86 / SysWOW64) afb16.dll and afb16_tool.exe ...
if not exist "%~dp0bin\x86" mkdir "%~dp0bin\x86"
cmd /c "call "%VCVARS%" x86 && cl /nologo /W3 /O2 /LD "%~dp0src\afb16_winusb.c" /I"%~dp0..\sdk\include" /Fo"%~dp0bin\x86\\" /Fe"%~dp0bin\x86\afb16.dll" /link /DEF:"%~dp0src\afb16.def" winusb.lib setupapi.lib advapi32.lib user32.lib ole32.lib && cl /nologo /W3 /O2 "%~dp0..\sdk\examples\afb_vst_example.c" "%~dp0..\sdk\src\afblib.c" /I"%~dp0..\sdk\include" /Fo"%~dp0bin\x86\\" /Fe"%~dp0bin\x86\afb16_tool.exe""
if errorlevel 1 exit /b 1

del /q "%~dp0bin\x64\*.obj" "%~dp0bin\x86\*.obj" 2>nul
echo.
echo [+] Build succeeded: bin\x64\afb16.dll and bin\x86\afb16.dll ready!
