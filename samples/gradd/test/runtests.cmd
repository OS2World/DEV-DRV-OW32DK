@echo off
rem SPDX-License-Identifier: BSD-3-Clause
rem Copyright (c) 2026, OpenGRADD contributors
rem Console tests of the OpenGRADD sample. They never change the display.
rem Usage, after compile_wat.cmd:   samples\gradd\test\runtests.cmd C:\full\path\of\the\project\root
rem To keep a log:                  samples\gradd\test\runtests.cmd C:\root > C:\root\bin\gradd\runtests.log
if "%1"=="" goto usage
set BEGINLIBPATH=%1\bin\gradd;
set OG_LOG=%1\bin\gradd\chaincfg.log
del %1\bin\gradd\chaincfg.log < NUL
set T=%1\bin\gradd\ogtest.exe
echo ### no OPENGRADD_FB
set OPENGRADD_FB=
%T% conf
%T% initfail OGEXAMPL
echo ### bad OPENGRADD_FB
set OPENGRADD_FB=0xE0000000,1024,768,8,1024
%T% initfail OGEXAMPL
echo ### good OPENGRADD_FB
set OPENGRADD_FB=0xE0000000,1024,768,32,4096
set OPENGRADD_LOG=%1\bin\gradd\core-note.log
del %1\bin\gradd\core-note.log < NUL
%T% dll OGEXAMPL -p
%T% robust OGEXAMPL
set OPENGRADD_LOG=
%T% chain
%T% initfail OGFAIL
%T% wrap
%T% pci
%T% lock
goto end
:usage
echo usage: runtests.cmd C:\full\path\of\the\project\root
:end
