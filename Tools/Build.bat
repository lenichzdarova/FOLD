@echo off
setlocal
if not defined UE_ROOT (
  echo Set UE_ROOT to the UE 5.8 installation directory.
  exit /b 2
)
python "%~dp0Verify.py" --setup-only
if errorlevel 1 exit /b 1
call "%UE_ROOT%\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun ^
-project="%~dp0..\FalloutOld.uproject" ^
-platform=Win64 -clientconfig=Development ^
-archivedirectory="%~dp0..\Build" ^
-build -cook -stage -archive -pak -package -allmaps
exit /b %errorlevel%
