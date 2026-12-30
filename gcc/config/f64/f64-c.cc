/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "tm.h"
#include "tree.h"
#include "c-family/c-common.h"
#include "cpplib.h"
#include "target.h"
#define builtin_define(TXT) cpp_define (pfile, TXT)
void f64_cpu_cpp_builtins (void *pfile_) { cpp_reader *pfile = (cpp_reader *) pfile_;
  builtin_define ("__f64__");
  builtin_define ("__LP64__");
  if (TARGET_HARD_FLOAT) builtin_define ("__F64_HARD_FLOAT");
}
