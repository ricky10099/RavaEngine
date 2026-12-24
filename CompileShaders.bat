@echo off
rem Double-click: compiles every shader, then waits for a key.
rem With a file name: compiles only that shader. The Visual Studio build uses this.
setlocal
set "SOURCE_DIR=%~dp0Engine\Shaders"
set "OUTPUT_DIR=%~dp0Assets\Shaders"
set RESULT=0

if not exist "%VULKAN_SDK%\Bin\glslc.exe" (
	echo CompileShaders : error : glslc.exe not found, please install the Vulkan SDK
	set RESULT=1
	goto End
)
if not exist "%OUTPUT_DIR%" mkdir "%OUTPUT_DIR%"

if not "%~1"=="" (
	call :Compile "%~1"
) else (
	for %%f in ("%SOURCE_DIR%\*.glsl") do call :Compile "%%f"
)

:End
if "%~1"=="" pause
exit /b %RESULT%

:Compile
echo %~nx1
"%VULKAN_SDK%\Bin\glslc.exe" "%~f1" -o "%OUTPUT_DIR%\%~n1.spv"
if errorlevel 1 set RESULT=1
exit /b 0
