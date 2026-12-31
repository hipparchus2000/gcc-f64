/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
#ifndef GCC_F64_PROTOS_H
#define GCC_F64_PROTOS_H
extern void f64_expand_prologue (void);
extern void f64_expand_epilogue (void);
extern void f64_expand_eh_epilogue (void);
extern void f64_expand_sibcall_epilogue (void);
extern bool f64_legitimate_address_p (machine_mode, rtx, bool, code_helper);
extern void f64_cpu_cpp_builtins (void *);
extern const char *f64_output_branch (rtx *, rtx_insn *);
extern long f64_initial_elimination_offset (int, int);
extern const char *f64_output_cstore (rtx *);
extern const char *f64_output_movdi (rtx *, int);
#endif
