/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
#ifndef GCC_F64_OPTS_H
#define GCC_F64_OPTS_H
enum f64_abi_type { ABI_LP64, ABI_LP64D_F64 };
enum f64_cmodel_type { CMODEL_SMALL, CMODEL_MEDIUM };
enum f64_tune_type { F64_TUNE_INORDER, F64_TUNE_OOO, F64_TUNE_DEFAULT };
#endif
