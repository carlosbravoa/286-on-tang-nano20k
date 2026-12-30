@echo off
rem Windows 3.1 in 640x480 with 256 colours, from the next start on. VGA.BAT goes back.
rem   SVGA [directory of Windows]
set WINDIR1=%1
if "%1"=="" set WINDIR1=C:\WINDOWS
if not exist %WINDIR1%\SYSTEM.INI goto none
copy %WINDIR1%\SYSTEM.INI %WINDIR1%\SYSTEM.BAK > nul
copy C:\SVGA\286SVGA.DRV %WINDIR1%\SYSTEM > nul
if not exist %WINDIR1%\SYSTEM\286SVGA.DRV goto nocopy
C:\SVGA\SETDRV %WINDIR1%\SYSTEM.INI 286svga.drv
if errorlevel 1 goto end
echo Windows will start with 256 colours. C:\SVGA\VGA goes back to 16.
goto end
:nocopy
echo The driver could not be copied to %WINDIR1%\SYSTEM
goto end
:none
echo No Windows in %WINDIR1%. Give its directory:  SVGA D:\WINDOWS
:end
set WINDIR1=
