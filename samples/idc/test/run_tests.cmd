@echo off
rem run_tests.cmd - test the loaded IDC sample drivers (OW32IDCP.SYS and OW32IDCC.SYS); run from this directory
rem   writes run_tests.log; the last line says "RESULT: all good (0 bad)" when everything passed
idctest.exe > run_tests.log 2>&1
type run_tests.log
