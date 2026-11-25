/*
 * ifs32.h - operations shared by the 16-bit part (sample.c) and the 32-bit core (core32.c) of the file system sample.
 * Copyright (c) 2026 OS2World.  BSD 3-clause license, see LICENSE.
 */
#ifndef IFS32_H_INCLUDED
#define IFS32_H_INCLUDED

#include "ow32dk.h"

/* operations of core_dispatch */
#define OP_TEST      0
#define OP_FILEINFO  1
#define OP_FSINFO    2
#define OP_PATHINFO  3
#define OP_FIND      4

#endif
