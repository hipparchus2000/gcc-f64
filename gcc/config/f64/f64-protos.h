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
extern const char *f64_output_amo (rtx *);
extern void f64_expand_tls_address (rtx, rtx);
extern bool f64_vector_mode_p (machine_mode);
extern bool f64_mask_mode_p (machine_mode);
extern void f64_expand_mov_vector (machine_mode, rtx, rtx);
extern void f64_expand_mov_mask (machine_mode, rtx, rtx);
extern void f64_expand_vec_cmp (machine_mode, rtx, rtx_code, rtx, rtx, bool);
extern void f64_expand_vcond_mask (machine_mode, rtx, rtx, rtx, rtx);
extern void f64_expand_vec_extract (machine_mode, rtx, rtx, rtx);
extern void f64_expand_vec_set (machine_mode, rtx, rtx, rtx);
extern void f64_expand_vec_init (machine_mode, rtx, rtx);
extern void f64_expand_vec_perm (machine_mode, rtx, rtx, rtx, rtx);
extern void f64_expand_reduc (machine_mode, rtx, rtx, rtx_code);
extern void f64_expand_vec_broadcast (machine_mode, rtx, rtx);
extern void f64_expand_vec_scalar_binop (machine_mode, rtx, rtx, rtx, rtx_code);
#endif
