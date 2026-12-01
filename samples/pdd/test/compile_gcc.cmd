@echo off
rem compile_gcc.cmd - build the test program (GCC 9 for OS/2, kLIBC); run from the test directory
set UNIXROOT=C:
set PATH=C:\usr\bin;%PATH%
set C_INCLUDE_PATH=C:/usr/include
set LIBRARY_PATH=C:/usr/lib
set EMXOMFLD_TYPE=WLINK
set EMXOMFLD_LINKER=wl.exe
set EMXOMFLD_PRELINK=0
gcc -Zomf -O1 -Wall -o pddtest.exe pddtest.c > compile_gcc.log 2>&1
if errorlevel 1 goto failed
gcc -Zomf -O1 -Wall -o timertest.exe timertest.c >> compile_gcc.log 2>&1
if errorlevel 1 goto failed
gcc -Zomf -O1 -Wall -o pcitest.exe pcitest.c >> compile_gcc.log 2>&1
if errorlevel 1 goto failed
gcc -Zomf -O1 -Wall -o smptest.exe smptest.c >> compile_gcc.log 2>&1
if errorlevel 1 goto failed
gcc -Zomf -O1 -Wall -o sscheck.exe sscheck.c >> compile_gcc.log 2>&1
if errorlevel 1 goto failed
echo OK: pddtest.exe timertest.exe pcitest.exe smptest.exe sscheck.exe
dir pddtest.exe timertest.exe pcitest.exe smptest.exe sscheck.exe
exit 0
:failed
type compile_gcc.log
echo FAILED: see compile_gcc.log
exit 1
