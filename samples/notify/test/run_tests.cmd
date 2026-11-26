@echo off
rem run_tests.cmd - test the loaded notification sample driver (OW32NTF.SYS); run from this directory
rem   writes run_tests.log; the last line says "RESULT: all good (0 bad)" when everything passed
ntftest.exe > run_tests.log 2>&1
type run_tests.log
