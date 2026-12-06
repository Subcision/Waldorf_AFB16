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

set "ROOT=%~dp0"
set "BIN=%ROOT%bin"
if not exist "%BIN%" mkdir "%BIN%"
if not exist "%BIN%\obj" mkdir "%BIN%\obj"

call "%VCVARS%" x64
if errorlevel 1 exit /b 1

echo.
echo [*] Compiling KUPFER Core DSP, Direct2D GUI, and AFB16 SDK Loader ...
cl /nologo /W3 /EHsc /std:c++17 /O2 /GL- /c "%ROOT%src\kupfer_dsp.cpp" "%ROOT%src\kupfer_gui.cpp" /I"%ROOT%..\sdk\include" /I"%ROOT%src" /Fo"%BIN%\obj\\"
if errorlevel 1 exit /b 1
cl /nologo /W3 /O2 /GL- /c "%ROOT%..\sdk\src\afblib.c" /I"%ROOT%..\sdk\include" /Fo"%BIN%\obj\\"
if errorlevel 1 exit /b 1

echo.
echo [*] Linking 64-Bit VST3 Plug-In: Waldorf_AFB16_Kupfer.vst3 ...
cl /nologo /W3 /EHsc /std:c++17 /O2 /GL- /LD "%ROOT%src\kupfer_vst3.cpp" "%BIN%\obj\kupfer_dsp.obj" "%BIN%\obj\kupfer_gui.obj" "%BIN%\obj\afblib.obj" /I"%ROOT%..\sdk\include" /I"%ROOT%src" /Fo"%BIN%\obj\\" /Fe"%BIN%\Waldorf_AFB16_Kupfer.vst3" /link d2d1.lib dwrite.lib user32.lib gdi32.lib ole32.lib
if errorlevel 1 exit /b 1

echo.
echo [*] Creating Standard VST3 Bundle Folder: Waldorf_AFB16_Kupfer.vst3 (Bundle) ...
if not exist "%BIN%\VST3_Bundle\Waldorf_AFB16_Kupfer.vst3\Contents\x86_64-win" mkdir "%BIN%\VST3_Bundle\Waldorf_AFB16_Kupfer.vst3\Contents\x86_64-win"
copy /y "%BIN%\Waldorf_AFB16_Kupfer.vst3" "%BIN%\VST3_Bundle\Waldorf_AFB16_Kupfer.vst3\Contents\x86_64-win\Waldorf_AFB16_Kupfer.vst3" >nul

echo.
echo [*] Linking 64-Bit VST2 Plug-In: Waldorf_AFB16_Kupfer_VST2_x64.dll ...
cl /nologo /W3 /EHsc /std:c++17 /O2 /GL- /LD "%ROOT%src\kupfer_vst2.cpp" "%BIN%\obj\kupfer_dsp.obj" "%BIN%\obj\kupfer_gui.obj" "%BIN%\obj\afblib.obj" /I"%ROOT%..\sdk\include" /I"%ROOT%src" /Fo"%BIN%\obj\\" /Fe"%BIN%\Waldorf_AFB16_Kupfer_VST2_x64.dll" /link /EXPORT:main=VSTPluginMain d2d1.lib dwrite.lib user32.lib gdi32.lib ole32.lib
if errorlevel 1 exit /b 1

echo.
echo [*] Linking Standalone Desktop Workstation: AFB16_Kupfer_Standalone.exe ...
cl /nologo /W3 /EHsc /std:c++17 /O2 /GL- "%ROOT%src\kupfer_standalone.cpp" "%BIN%\obj\kupfer_dsp.obj" "%BIN%\obj\kupfer_gui.obj" "%BIN%\obj\afblib.obj" /I"%ROOT%..\sdk\include" /I"%ROOT%src" /Fo"%BIN%\obj\\" /Fe"%BIN%\AFB16_Kupfer_Standalone.exe" /link /SUBSYSTEM:WINDOWS d2d1.lib dwrite.lib winmm.lib user32.lib gdi32.lib ole32.lib
if errorlevel 1 exit /b 1

if exist "%ROOT%..\driver_x64\bin\x64\afb16.dll" (
    copy /y "%ROOT%..\driver_x64\bin\x64\afb16.dll" "%BIN%\afb16.dll" >nul
)
rmdir /s /q "%BIN%\obj" 2>nul

echo.
echo [+] ALL 3 TARGETS BUILT SUCCESSFULLY IN: %BIN%
