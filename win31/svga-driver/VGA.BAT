@echo off
rem Windows 3.1 with the standard VGA driver again (16 colours).
rem   VGA [directory of Windows]
set WINDIR1=%1
if "%1"=="" set WINDIR1=C:\WINDOWS
if not exist %WINDIR1%\SYSTEM.INI goto none
C:\SVGA\SETDRV %WINDIR1%\SYSTEM.INI vga.drv
if errorlevel 1 goto end
echo Windows will start with 16 colours.
goto end
:none
echo No Windows in %WINDIR1%. Give its directory:  VGA D:\WINDOWS
:end
set WINDIR1=
