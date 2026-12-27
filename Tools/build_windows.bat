@echo off
rem Usage: Tools\build_windows.bat "C:\Program Files\Epic Games\UE_5.8"
rem Compiles, creates the materials and packages a Windows build into Build\Windows.
setlocal
if "%~1"=="" (echo Give the Unreal Engine folder as the first argument.& exit /b 1)
set "UE=%~1"
pushd "%~dp0.."
set "PROJECT=%CD%\Droub.uproject"
call "%UE%\Engine\Build\BatchFiles\Build.bat" DroubEditor Win64 Development -Project="%PROJECT%" -WaitMutex || goto :fail
"%UE%\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "%PROJECT%" -run=pythonscript -script="%CD%\Content\Python\droub_setup.py" -unattended -nosplash || goto :fail
call "%UE%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="%PROJECT%" -noP4 -platform=Win64 -clientconfig=Development -build -cook -stage -pak -archive -archivedirectory="%CD%\Build" || goto :fail
echo Done: Build\Windows\Droub.exe
popd & exit /b 0
:fail
echo Build failed. Send the first line that says "error".
popd & exit /b 1
