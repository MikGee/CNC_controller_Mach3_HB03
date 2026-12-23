@echo off
REM ShuttlePro HB03 plugin build script

setlocal enabledelayedexpansion

REM Set paths to VS2022 BuildTools (has MFC headers)
set "vcvars=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat"
set "msbuild=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"

REM Call vcvars to set up environment
call "%vcvars%"

REM Run msbuild with modern solution format
cd /d "%~dp0"
"%msbuild%" "mach3_info\SDK\ShuttlePro\MachDevice_Modern.sln" /t:Build /p:Configuration=Release /p:Platform=Win32 /v:normal /m

endlocal
