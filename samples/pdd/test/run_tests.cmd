@echo off
rem run_tests.cmd - run the test of OW32PDD.SYS (the driver must be loaded); run from this directory
rem   writes run_tests.log; the last line says "RESULT: all good (0 bad)" when everything passed
pddtest.exe > run_tests.log 2>&1
type run_tests.log
