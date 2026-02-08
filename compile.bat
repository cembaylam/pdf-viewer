@echo off
setlocal EnableDelayedExpansion

cd /d "%~dp0"

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

set WV2=packages\Microsoft.Web.WebView2.1.0.3719.77
set WINSDK=C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0

echo Compiling resources...
"C:\Program Files (x86)\Windows Kits\10\bin\10.0.26100.0\x64\rc.exe" /nologo /fo resource.res resource.rc
if %ERRORLEVEL% neq 0 (
    echo Resource compilation failed!
    exit /b 1
)

echo Compiling...
cl.exe /nologo /O2 /Oi /GL /MT /DUNICODE /D_UNICODE /DCOBJMACROS /DCINTERFACE ^
    /I"%WV2%\build\native\include" /I"%WINSDK%\winrt" ^
    src\main.c resource.res ^
    /Fe:OceccoPDFViewer.exe ^
    /link /SUBSYSTEM:WINDOWS /ENTRY:wWinMainCRTStartup ^
    /LTCG /OPT:REF /OPT:ICF ^
    /LIBPATH:"%WV2%\build\native\x64" ^
    WebView2LoaderStatic.lib user32.lib gdi32.lib shell32.lib ^
    comdlg32.lib ole32.lib shlwapi.lib advapi32.lib version.lib

if %ERRORLEVEL% equ 0 (
    echo.
    echo Build successful!
    del /q *.obj 2>nul
    del /q resource.res 2>nul
) else (
    echo.
    echo Build failed!
    exit /b 1
)

endlocal
