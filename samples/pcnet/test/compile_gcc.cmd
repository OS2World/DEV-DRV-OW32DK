@echo off
rem compile_gcc.cmd - build the PCnet network sample status tool (GCC 9 for OS/2, kLIBC); run from the test directory
set UNIXROOT=C:
set PATH=C:\usr\bin;%PATH%
set C_INCLUDE_PATH=C:/usr/include
set LIBRARY_PATH=C:/usr/lib
set EMXOMFLD_TYPE=WLINK
set EMXOMFLD_LINKER=wl.exe
set EMXOMFLD_PRELINK=0
gcc -Zomf -O1 -Wall -o pcnstat.exe pcnstat.c > compile_gcc.log 2>&1
if errorlevel 1 goto failed
echo OK: pcnstat.exe
dir pcnstat.exe
exit 0
:failed
type compile_gcc.log
echo FAILED: see compile_gcc.log
exit 1
