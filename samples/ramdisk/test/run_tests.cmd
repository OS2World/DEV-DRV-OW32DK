@echo off
rem run_tests.cmd - test the loaded RAM disk (OW32RAM.SYS); run from this directory
rem   writes run_tests.log (and chkdsk.log); the last line says "RESULT: all good (0 bad)" when everything passed
rem   the test leaves files on the RAM disk (it is gone at the next restart)
ramtest.exe > run_tests.log 2>&1
type run_tests.log
