@echo off
setlocal

set "GIT_EXE="
for /f "delims=" %%i in ('where git.exe 2^>nul') do (
    if not defined GIT_EXE set "GIT_EXE=%%i"
)

if not defined GIT_EXE (
    if exist "C:\Program Files\Git\cmd\git.exe" (
        set "GIT_EXE=C:\Program Files\Git\cmd\git.exe"
    )
)

if not defined GIT_EXE (
    set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
    if exist "%VSWHERE%" (
        for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -property installationPath`) do (
            if exist "%%i\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe" (
                set "GIT_EXE=%%i\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe"
            )
        )
    )
)

if not defined GIT_EXE (
    if exist "C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe" (
        set "GIT_EXE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\TeamFoundation\Team Explorer\Git\cmd\git.exe"
    )
)

if not defined GIT_EXE (
    echo git.exe not found. 1>&2
    exit /b 1
)

"%GIT_EXE%" %*
exit /b %ERRORLEVEL%
