/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
#undef LINK_SPEC
#define LINK_SPEC "-m elf64f64 %{shared} %{static:-Bstatic} %{!static:-Bdynamic}"
#undef ASM_SPEC
#define ASM_SPEC "%{mabi=lp64d-f64:-mabi=lp64d-f64} %{mabi=lp64:-mabi=lp64}"
#undef STARTFILE_SPEC
#define STARTFILE_SPEC "crtbegin%O%s"
#undef ENDFILE_SPEC
#define ENDFILE_SPEC "crtend%O%s"
#undef LIB_SPEC
#define LIB_SPEC "-lc -lgcc"
