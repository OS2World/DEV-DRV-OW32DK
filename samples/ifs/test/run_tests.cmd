@echo off
rem run_tests.cmd - run the self-test and the large-file test against the loaded SAMPLE32 file system
rem   usage: run_tests [drive letter]   (default Y, must be a free drive letter)
rem   writes run_tests.log; the last line of it says "RESULT: all good (0 bad)" when everything passed
echo ==== fsc32 (expect rc=1246) > run_tests.log
fsc32.exe >> run_tests.log 2>&1
echo ==== bigtest32 >> run_tests.log
bigtest32.exe %1 >> run_tests.log 2>&1
type run_tests.log
