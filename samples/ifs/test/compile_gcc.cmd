@echo off
rem compile_gcc.cmd - build the test programs (GCC 9 for OS/2, kLIBC); run from the test directory
rem   writes compile_gcc.log
set UNIXROOT=C:
set PATH=C:\usr\bin;%PATH%
set C_INCLUDE_PATH=C:/usr/include
set LIBRARY_PATH=C:/usr/lib
set EMXOMFLD_TYPE=WLINK
set EMXOMFLD_LINKER=wl.exe
set EMXOMFLD_PRELINK=0
echo Building the test programs ... > compile_gcc.log
gcc -Zomf -O1 -w -o bigtest32.exe bigtest32.c >> compile_gcc.log 2>&1
if errorlevel 1 goto failed
gcc -Zomf -O1 -w -o fsc32.exe fsc32.c >> compile_gcc.log 2>&1
if errorlevel 1 goto failed
echo OK: bigtest32.exe fsc32.exe
dir bigtest32.exe fsc32.exe
exit 0
:failed
type compile_gcc.log
echo FAILED: see compile_gcc.log
exit 1
