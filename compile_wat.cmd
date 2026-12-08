@echo off
rem compile_wat.cmd - build the OW32DK samples with Open Watcom 2 (run from the project root)
rem   compile_wat.cmd         build, log in compile.log
rem   compile_wat.cmd clean   remove bin\ and compile.log
set WATCOM=C:\WATCOM
set PATH=%WATCOM%\BINP;%WATCOM%\BINW;%PATH%
set EDPATH=%WATCOM%\EDDAT

if not exist "%WATCOM%\BINP\WMAKE.EXE" goto missing_wmake
if "%1"=="clean" goto clean

echo Building the OW32DK samples ...
"%WATCOM%\BINP\WMAKE.EXE" -a -z -f Makefile.wat > compile.log 2>&1
if errorlevel 1 goto build_failed
if not exist bin\pdd\ow32pdd.sys goto missing_output
if not exist bin\ifs\sample32.ifs goto missing_output
if not exist bin\ramdisk\ow32ram.sys goto missing_output
if not exist bin\serial\ow32ser.sys goto missing_output
if not exist bin\idc\ow32idcp.sys goto missing_output
if not exist bin\idc\ow32idcc.sys goto missing_output
if not exist bin\usb\ow32usb.sys goto missing_output
if not exist bin\notify\ow32ntf.sys goto missing_output
if not exist bin\ndis\ow32nic.sys goto missing_output
if not exist bin\pcidma\ow32dma.sys goto missing_output
if not exist bin\kitsvc\ow32svc.sys goto missing_output
if not exist bin\pcnet\ow32pcn.sys goto missing_output
if not exist bin\gradd\ogexampl.dll goto missing_output
if not exist bin\gradd\ogtest.exe goto missing_output
echo OK: bin\pdd\ow32pdd.sys bin\ifs\sample32.ifs bin\ramdisk\ow32ram.sys bin\serial\ow32ser.sys bin\idc\ow32idcp.sys bin\idc\ow32idcc.sys bin\usb\ow32usb.sys bin\notify\ow32ntf.sys bin\ndis\ow32nic.sys bin\pcidma\ow32dma.sys bin\kitsvc\ow32svc.sys bin\pcnet\ow32pcn.sys bin\gradd\ogexampl.dll bin\gradd\ogtest.exe
dir bin\pdd\ow32pdd.sys
dir bin\ifs\sample32.ifs
dir bin\ramdisk\ow32ram.sys
dir bin\serial\ow32ser.sys
dir bin\idc\ow32idcp.sys
dir bin\idc\ow32idcc.sys
dir bin\usb\ow32usb.sys
dir bin\notify\ow32ntf.sys
dir bin\ndis\ow32nic.sys
dir bin\pcidma\ow32dma.sys
dir bin\kitsvc\ow32svc.sys
dir bin\pcnet\ow32pcn.sys
dir bin\gradd\ogexampl.dll
dir bin\gradd\ogtest.exe
echo Build log: compile.log
exit 0

:clean
"%WATCOM%\BINP\WMAKE.EXE" -f Makefile.wat clean
if exist compile.log del compile.log
echo OK: cleaned.
exit 0

:missing_wmake
echo FAILED: Open Watcom wmake was not found at %WATCOM%\BINP\WMAKE.EXE.
exit 1

:build_failed
type compile.log
echo FAILED: Open Watcom build failed. See compile.log.
exit 1

:missing_output
echo FAILED: a driver was not produced. See compile.log.
exit 1
