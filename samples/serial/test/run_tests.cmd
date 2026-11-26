@echo off
rem run_tests.cmd - test the loaded serial sample (OW32SER.SYS, COM1); run from this directory
rem   writes run_tests.log; the last line says "RESULT: all good (0 bad)" when everything passed
sertest.exe > run_tests.log 2>&1
type run_tests.log
