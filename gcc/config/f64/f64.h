/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
#ifndef GCC_F64_H
#define GCC_F64_H
#include "config/f64/f64-opts.h"
#define TARGET_HARD_FLOAT (f64_abi == ABI_LP64D_F64)
#ifndef MULTILIB_DEFAULTS
#define MULTILIB_DEFAULTS { "mabi=lp64" }
#endif
#define BITS_BIG_ENDIAN 0
#define BYTES_BIG_ENDIAN 0
#define WORDS_BIG_ENDIAN 0
#define UNITS_PER_WORD 8
#define POINTER_SIZE 64
#define Pmode DImode
#define FUNCTION_MODE QImode
#define STRICT_ALIGNMENT 1
#define MOVE_MAX 8
#define SHORT_IMMEDIATES_SIGN_EXTEND 1
#define INT_TYPE_SIZE 32
#define SHORT_TYPE_SIZE 16
#define LONG_TYPE_SIZE 64
#define LONG_LONG_TYPE_SIZE 64
#define CHAR_TYPE_SIZE 8
#define DEFAULT_SIGNED_CHAR 1
#undef SIZE_TYPE
#define SIZE_TYPE "long unsigned int"
#undef PTRDIFF_TYPE
#define PTRDIFF_TYPE "long int"
#undef WCHAR_TYPE
#define WCHAR_TYPE "int"
#undef WCHAR_TYPE_SIZE
#define WCHAR_TYPE_SIZE 32
#define STACK_BOUNDARY 128
#define FUNCTION_BOUNDARY 32
#define BIGGEST_ALIGNMENT 128
#define STRUCTURE_SIZE_BOUNDARY 8
#define EMPTY_FIELD_BOUNDARY 8
#define FIRST_PSEUDO_REGISTER 74
#define REGISTER_NAMES { \
  "zero","ra","sp","gp","tp","t0","t1","t2", \
  "fp","s1","a0","a1","a2","a3","a4","a5", \
  "a6","a7","s2","s3","s4","s5","s6","s7", \
  "s8","s9","s10","s11","t3","t4","t5","t6", \
  "v0","v1","v2","v3","v4","v5","v6","v7", \
  "v8","v9","v10","v11","v12","v13","v14","v15", \
  "v16","v17","v18","v19","v20","v21","v22","v23", \
  "v24","v25","v26","v27","v28","v29","v30","v31", \
  "k0","k1","k2","k3","k4","k5","k6","k7", "argp","framep" }
#define ADDITIONAL_REGISTER_NAMES { { "s0", 8 } }
enum reg_class { NO_REGS, GENERAL_REGS, FP_REGS, MASK_REGS, ALL_REGS, LIM_REG_CLASSES };
#define N_REG_CLASSES (int) LIM_REG_CLASSES
#define REG_CLASS_NAMES { "NO_REGS", "GENERAL_REGS", "FP_REGS", "MASK_REGS", "ALL_REGS" }
/* Contents are 32-bit words: GPR 0-31, v 32-63, k 64-71.  */
#define REG_CLASS_CONTENTS { \
  { 0x00000000, 0x00000000, 0x00000000 }, \
  { 0xffffffff, 0x00000000, 0x00000000 }, \
  { 0x00000000, 0xffffffff, 0x00000000 }, \
  { 0x00000000, 0x00000000, 0x000000ff }, \
  { 0xffffffff, 0xffffffff, 0x000000ff } }
#define REGNO_REG_CLASS(R) ((R) < 32 ? GENERAL_REGS : ((R) < 64 ? FP_REGS : MASK_REGS))
#define REG_ALLOC_ORDER { \
  10,11,12,13,14,15,16,17, 5,6,7,28,29,30,31, 1, \
  9,18,19,20,21,22,23,24,25,26,27, 8, \
  0,2,3,4, \
  40,41,42,43,44,45,46,47, 32,33,34,35,36,37,38,39, \
  56,57,58,59,60,61,62,63, 48,49,50,51,52,53,54,55, \
  64,65,66,67,68,69,70,71, 72,73 }
/* v regs are fixed in the soft-float ABI; conditional_register_usage
   unfixed them for lp64d-f64.  v16-v23 are callee-saved there.  */
#define FIXED_REGISTERS { \
  1,0,1,1,1,0,0,0, 0,0,0,0,0,0,0,0, \
  0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0, \
  1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, \
  1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, \
  1,1,1,1,1,1,1,1, 1,1 }
#define CALL_USED_REGISTERS { \
  1,1,1,1,1,1,1,1, 0,0,1,1,1,1,1,1, \
  1,1,0,0,0,0,0,0, 0,0,0,0,1,1,1,1, \
  1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1, \
  0,0,0,0,0,0,0,0, 1,1,1,1,1,1,1,1, \
  1,1,1,1,1,1,1,1, 1,1 }
#define STACK_POINTER_REGNUM 2
#define FRAME_POINTER_REGNUM 73
#define HARD_FRAME_POINTER_REGNUM 8
#define ARG_POINTER_REGNUM 72
#define RETURN_ADDR_REGNUM 1
#define EH_RETURN_DATA_REGNO(N) ((N) < 4 ? (N) + 10 : INVALID_REGNUM)
#define EH_RETURN_STACKADJ_RTX gen_rtx_REG (Pmode, 14)
#define EPILOGUE_USES(REGNO) \
  ((REGNO) == RETURN_ADDR_REGNUM || (REGNO) == STACK_POINTER_REGNUM)
#define INCOMING_RETURN_ADDR_RTX gen_rtx_REG (Pmode, RETURN_ADDR_REGNUM)
#define DWARF_FRAME_REGISTERS 72
#define DWARF2_UNWIND_INFO 1
#define DWARF_REG_TO_UNWIND_COLUMN(R) (R)
#define REGNO_TO_DWARF_REGNO(R) (R)
#define STACK_GROWS_DOWNWARD 1
#define FRAME_GROWS_DOWNWARD 1
#define FIRST_PARM_OFFSET(FNDECL) 0
#define ACCUMULATE_OUTGOING_ARGS 1
#define ELIMINABLE_REGS { { ARG_POINTER_REGNUM, STACK_POINTER_REGNUM }, \
                          { ARG_POINTER_REGNUM, HARD_FRAME_POINTER_REGNUM }, \
                          { FRAME_POINTER_REGNUM, STACK_POINTER_REGNUM }, \
                          { FRAME_POINTER_REGNUM, HARD_FRAME_POINTER_REGNUM } }
#define PROMOTE_MODE(MODE, UNSIGNEDP, TYPE) \
  if (GET_MODE_CLASS (MODE) == MODE_INT && GET_MODE_SIZE (MODE) < UNITS_PER_WORD) \
    { if ((MODE) == SImode) (UNSIGNEDP) = 0; (MODE) = word_mode; }
#define INITIAL_ELIMINATION_OFFSET(FROM, TO, OFFSET) \
  ((OFFSET) = f64_initial_elimination_offset ((FROM), (TO)))
typedef struct { int num_gprs; int num_fprs; } CUMULATIVE_ARGS;
#define INIT_CUMULATIVE_ARGS(CUM,FNTYPE,LIBNAME,INDIRECT,N_NAMED) \
  do { (CUM).num_gprs = 0; (CUM).num_fprs = 0; } while (0)
#define SLOW_BYTE_ACCESS 0
#define FUNCTION_PROFILER(FILE, LABELNO) do { } while (0)
#define NO_PROFILE_COUNTERS 1
#define TARGET_CPU_CPP_BUILTINS() f64_cpu_cpp_builtins (pfile)
#define PARM_BOUNDARY 64
#define BASE_REG_CLASS GENERAL_REGS
#define INDEX_REG_CLASS NO_REGS
#define REGNO_OK_FOR_BASE_P(N) ((N) < 32)
#define REGNO_OK_FOR_INDEX_P(N) 0
#define STATIC_CHAIN_REGNUM 7 /* t2, as RV64; t0 is prologue scratch */
#define TRAMPOLINE_CODE_SIZE 16
#define TRAMPOLINE_SIZE (TRAMPOLINE_CODE_SIZE + 16)
#define TRAMPOLINE_ALIGNMENT 64
extern int f64_tune_attr;
#define FUNCTION_ARG_REGNO_P(N) \
  (((N) >= 10 && (N) <= 17) \
   || (TARGET_HARD_FLOAT && (N) >= 40 && (N) <= 47))
#define GLOBAL_ASM_OP "\t.globl\t"
#define ASM_COMMENT_START "#"
#define ASM_APP_ON ""
#define ASM_APP_OFF ""
#define TEXT_SECTION_ASM_OP "\t.text"
#define DATA_SECTION_ASM_OP "\t.data"
#define BSS_SECTION_ASM_OP "\t.bss"
#define ASM_OUTPUT_ALIGN(STREAM, POWER) \
  fprintf (STREAM, "\t.p2align\t%d\n", (POWER))
#define LOCAL_LABEL_PREFIX "."
#define USER_LABEL_PREFIX ""
#define REGISTER_PREFIX ""
#define TARGET_ASM_FUNCTION_PROLOGUE f64_asm_function_prologue
#ifndef USED_FOR_TARGET
extern void f64_asm_function_prologue (FILE *);
#endif
#define CASE_VECTOR_MODE DImode
#define ASM_OUTPUT_ADDR_VEC_ELT(STREAM, VALUE) \
  fprintf (STREAM, "\t.8byte\t%sL%d\n", LOCAL_LABEL_PREFIX, VALUE)
#define JUMP_TABLES_IN_TEXT_SECTION 0
#define MAX_REGS_PER_ADDRESS 1
#define REG_OK_FOR_BASE_P(X) \
  (REG_P (X) && REGNO (X) < 32)
#define REG_OK_FOR_INDEX_P(X) 0
#define GO_IF_LEGITIMATE_ADDRESS(MODE, X, ADDR) \
  do { if (f64_legitimate_address_p ((MODE), (X), false, ERROR_MARK)) goto ADDR; } while (0)
#define PRINT_OPERAND(STREAM, X, CODE) f64_print_operand (STREAM, X, CODE)
#ifndef USED_FOR_TARGET
extern void f64_print_operand (FILE *, rtx, int);
#endif
#define PRINT_OPERAND_ADDRESS(STREAM, X) f64_print_operand_address (STREAM, X)
#ifndef USED_FOR_TARGET
extern void f64_print_operand_address (FILE *, rtx);
#endif
#define TARGET_OPTION_OVERRIDE f64_option_override
extern void f64_option_override (void);
#endif
