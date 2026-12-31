/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
#define IN_TARGET_CODE 1
#include "config.h"
#include "system.h"
#include "coretypes.h"
#include "target.h"
#include "backend.h"
#include "tm.h"
#include "rtl.h"
#include "regs.h"
#include "insn-config.h"
#include "insn-attr.h"
#include "recog.h"
#include "output.h"
#include "tree.h"
#include "stringpool.h"
#include "attribs.h"
#include "alias.h"
#include "stor-layout.h"
#include "calls.h"
#include "function.h"
#include "explow.h"
#include "memmodel.h"
#include "emit-rtl.h"
#include "reload.h"
#include "tm_p.h"
#include "basic-block.h"
#include "expr.h"
#include "df.h"
#include "diagnostic-core.h"
#include "cfgrtl.h"
#include "toplev.h"
#include "varasm.h"
#include "builtins.h"
#include "targhooks.h"
#include "target-def.h"

struct GTY(()) machine_function {
  int varargs_size; /* callee-allocated reg varargs save area, top of frame */
};
static struct machine_function *f64_init_machine_status (void)
{ return ggc_cleared_alloc<machine_function> (); }
void f64_option_override (void)
{
  init_machine_status = &f64_init_machine_status;
  if (f64_arch_string && strcmp (f64_arch_string, "f64") != 0)
    error ("unknown architecture %qs; only %<f64%> is supported in slice 1",
           f64_arch_string);
}
void f64_asm_function_prologue (FILE *) { }
bool f64_legitimate_address_p (machine_mode, rtx x, bool, code_helper)
{
  if (REG_P (x)) return REGNO (x) >= FIRST_PSEUDO_REGISTER || REGNO (x) < 32;
  if (GET_CODE (x) == PLUS)
    {
      rtx a = XEXP (x, 0), b = XEXP (x, 1);
      if (REG_P (a) && CONST_INT_P (b))
        return INTVAL (b) >= -16384 && INTVAL (b) <= 16383;
      if (REG_P (b) && CONST_INT_P (a))
        return INTVAL (a) >= -16384 && INTVAL (a) <= 16383;
    }
  return false;
}
static bool f64_legitimate_address_p_hook (machine_mode mode, rtx x, bool strict,
                                           code_helper c = ERROR_MARK)
{ return f64_legitimate_address_p (mode, x, strict, c); }

const char *
f64_output_branch (rtx *operands, rtx_insn *)
{
  switch (GET_CODE (operands[0]))
    {
    case EQ: return "beq %1, %2, %l3";
    case NE: return "bne %1, %2, %l3";
    case LT: return "blt %1, %2, %l3";
    case GE: return "bge %1, %2, %l3";
    case LTU: return "bltu %1, %2, %l3";
    case GEU: return "bgeu %1, %2, %l3";
    /* Optimisers may reverse a branch after expansion.  */
    case GT: return "blt %2, %1, %l3";
    case LE: return "bge %2, %1, %l3";
    case GTU: return "bltu %2, %1, %l3";
    case LEU: return "bgeu %2, %1, %l3";
    default: gcc_unreachable ();
    }
}

const char *
f64_output_cstore (rtx *operands)
{
  switch (GET_CODE (operands[1]))
    {
    case LT:  return "slt %0, %2, %3";
    case LTU: return "sltu %0, %2, %3";
    case GT:  return "slt %0, %3, %2";
    case GTU: return "sltu %0, %3, %2";
    case LE:  return "slt %0, %3, %2\n\txori %0, %0, 1";
    case LEU: return "sltu %0, %3, %2\n\txori %0, %0, 1";
    case GE:  return "slt %0, %2, %3\n\txori %0, %0, 1";
    case GEU: return "sltu %0, %2, %3\n\txori %0, %0, 1";
    case EQ:  return "xor %0, %2, %3\n\tsltiu %0, %0, 1";
    case NE:  return "xor %0, %2, %3\n\tsltu %0, zero, %0";
    default: gcc_unreachable ();
    }
}
void f64_print_operand (FILE *file, rtx x, int)
{
  if (REG_P (x)) fprintf (file, "%s", reg_names[REGNO (x)]);
  else if (MEM_P (x)) output_address (GET_MODE (x), XEXP (x, 0));
  else if (CONST_INT_P (x)) fprintf (file, HOST_WIDE_INT_PRINT_DEC, INTVAL (x));
  else output_addr_const (file, x);
}
void f64_print_operand_address (FILE *file, rtx x)
{
  if (REG_P (x)) fprintf (file, "0(%s)", reg_names[REGNO (x)]);
  else if (GET_CODE (x) == PLUS)
    {
      rtx a = XEXP (x, 0), b = XEXP (x, 1);
      if (CONST_INT_P (a)) { rtx t = a; a = b; b = t; }
      fprintf (file, HOST_WIDE_INT_PRINT_DEC "(%s)",
               CONST_INT_P (b) ? INTVAL (b) : 0, reg_names[REGNO (a)]);
    }
  else output_addr_const (file, x);
}
static unsigned int
f64_saved_reg_mask (void)
{
  unsigned int mask = 0;
  for (int regno = 8; regno < 32; regno++)
    if (!call_used_regs[regno] && df_regs_ever_live_p (regno))
      mask |= 1u << (regno - 8);
  return mask;
}
static int
f64_saved_reg_count (void)
{
  return __builtin_popcount (f64_saved_reg_mask ());
}
static HOST_WIDE_INT f64_top_area (void) /* varargs save + pretend, above locals */
{
  HOST_WIDE_INT top = crtl->args.pretend_args_size;
  if (cfun && cfun->machine) top += cfun->machine->varargs_size;
  return top;
}
static HOST_WIDE_INT f64_frame_size (void)
{
  HOST_WIDE_INT size = get_frame_size () + crtl->outgoing_args_size;
  if (size || f64_saved_reg_count () || !crtl->is_leaf
      || crtl->calls_eh_return || f64_top_area ())
    size += 8 * (1 + f64_saved_reg_count ()); /* ra + callee-saved */
  size += f64_top_area ();
  return (size + 15) & ~15;
}
long
f64_initial_elimination_offset (int from, int to)
{
  HOST_WIDE_INT total = f64_frame_size ();
  if (to == HARD_FRAME_POINTER_REGNUM)
    return (long) (from == ARG_POINTER_REGNUM
                     ? (cfun && cfun->machine ? cfun->machine->varargs_size : 0)
                     : 0);
  /* to stack pointer: arg pointer sits below pretend area */
  if (from == ARG_POINTER_REGNUM)
    return (long) (total - crtl->args.pretend_args_size);
  return (long) (total - f64_top_area ());
}
void f64_expand_prologue (void)
{
  HOST_WIDE_INT size = f64_frame_size ();
  if (!size) return;
  rtx sp = gen_rtx_REG (Pmode, STACK_POINTER_REGNUM);
  rtx ra = gen_rtx_REG (Pmode, RETURN_ADDR_REGNUM);
  emit_insn (gen_adddi3 (sp, sp, GEN_INT (-size)));
  /* Layout from sp: outgoing args, saved regs, locals (below fp).
     Saved slots sit above outgoing, below locals -- not at the top,
     which is where locals live.  */
  HOST_WIDE_INT saved_base = crtl->outgoing_args_size;
  emit_move_insn (gen_rtx_MEM (Pmode, plus_constant (Pmode, sp,
                                                     saved_base
                                                     + 8 * f64_saved_reg_count ())),
                  ra);
  int slot = 0;
  unsigned int mask = f64_saved_reg_mask ();
  for (int regno = 8; regno < 32; regno++)
    if (mask & (1u << (regno - 8)))
      {
        emit_move_insn (gen_rtx_MEM (Pmode,
                                     plus_constant (Pmode, sp,
                                                    saved_base + 8 * slot)),
                        gen_rtx_REG (Pmode, regno));
        slot++;
      }
  if (frame_pointer_needed)
    emit_insn (gen_adddi3 (gen_rtx_REG (Pmode, HARD_FRAME_POINTER_REGNUM),
                           sp, GEN_INT (size - f64_top_area ())));
}
void f64_expand_epilogue (void)
{
  HOST_WIDE_INT size = f64_frame_size ();
  if (!size) { emit_jump_insn (gen_return ()); return; }
  rtx sp = gen_rtx_REG (Pmode, STACK_POINTER_REGNUM);
  rtx ra = gen_rtx_REG (Pmode, RETURN_ADDR_REGNUM);
  HOST_WIDE_INT saved_base = crtl->outgoing_args_size;
  int slot = 0;
  unsigned int mask = f64_saved_reg_mask ();
  for (int regno = 8; regno < 32; regno++)
    if (mask & (1u << (regno - 8)))
      {
        emit_move_insn (gen_rtx_REG (Pmode, regno),
                        gen_rtx_MEM (Pmode,
                                     plus_constant (Pmode, sp,
                                                    saved_base + 8 * slot)));
        slot++;
      }
  emit_move_insn (ra, gen_rtx_MEM (Pmode, plus_constant (Pmode, sp,
                                                         saved_base
                                                         + 8 * f64_saved_reg_count ())));
  emit_insn (gen_adddi3 (sp, sp, GEN_INT (size)));
  emit_jump_insn (gen_return ());
}
void f64_expand_eh_epilogue (void)
{
  /* ra already holds the handler address (set by eh_return expander);
     restore callee-saved, pop frame plus eh stack adjustment in a4.  */
  HOST_WIDE_INT size = f64_frame_size ();
  rtx sp = gen_rtx_REG (Pmode, STACK_POINTER_REGNUM);
  rtx ra = gen_rtx_REG (Pmode, RETURN_ADDR_REGNUM);
  if (size)
    {
      HOST_WIDE_INT saved_base = crtl->outgoing_args_size;
      int slot = 0;
      unsigned int mask = f64_saved_reg_mask ();
      for (int regno = 8; regno < 32; regno++)
        if (mask & (1u << (regno - 8)))
          {
            emit_move_insn (gen_rtx_REG (Pmode, regno),
                            gen_rtx_MEM (Pmode,
                                         plus_constant (Pmode, sp,
                                                        saved_base + 8 * slot)));
            slot++;
          }
      emit_insn (gen_adddi3 (sp, sp, GEN_INT (size)));
    }
  emit_insn (gen_adddi3 (sp, sp, gen_rtx_REG (Pmode, 14)));
  emit_jump_insn (gen_indirect_jump (ra));
}
static bool f64_hard_regno_mode_ok (unsigned regno, machine_mode mode)
{
  if (regno < 32) return GET_MODE_SIZE (mode) <= 8;
  return false; /* v/k fixed in slice 1 */
}
static bool f64_modes_tieable_p (machine_mode, machine_mode) { return true; }
static unsigned char f64_class_max_nregs (reg_class_t, machine_mode mode)
{ return (GET_MODE_SIZE (mode) + 7) / 8; }
static bool f64_can_eliminate (const int, const int) { return true; }
static bool f64_frame_pointer_required (void) { return false; }
#undef TARGET_LEGITIMATE_ADDRESS_P
#define TARGET_LEGITIMATE_ADDRESS_P f64_legitimate_address_p_hook
#undef TARGET_HARD_REGNO_MODE_OK
#define TARGET_HARD_REGNO_MODE_OK f64_hard_regno_mode_ok
#undef TARGET_MODES_TIEABLE_P
#define TARGET_MODES_TIEABLE_P f64_modes_tieable_p
#undef TARGET_CLASS_MAX_NREGS
#define TARGET_CLASS_MAX_NREGS f64_class_max_nregs
#undef TARGET_CAN_ELIMINATE
#define TARGET_CAN_ELIMINATE f64_can_eliminate
#undef TARGET_FRAME_POINTER_REQUIRED
#define TARGET_FRAME_POINTER_REQUIRED f64_frame_pointer_required

/* Slice 3: aggregates/varargs, RISC-V psABI rules adapted (soft-FP:
   float/double are SI/DI GPR args; hard-FP classification later slice).
   Aggregates <=16B in 1-2 GPRs (split reg/stack if only one left),
   >16B or TFmode by reference; return mirrors, >16B sret.  */
static HOST_WIDE_INT
f64_arg_bytes (const function_arg_info &arg)
{
  if (arg.type && int_size_in_bytes (arg.type) >= 0)
    return int_size_in_bytes (arg.type);
  return GET_MODE_SIZE (arg.mode);
}
static bool
f64_pass_by_reference (cumulative_args_t, const function_arg_info &arg)
{
  if (GET_MODE_CLASS (arg.mode) == MODE_FLOAT && GET_MODE_SIZE (arg.mode) > 8) return true;
  HOST_WIDE_INT size = f64_arg_bytes (arg);
  return size > 16;
}
static int
f64_arg_words (const function_arg_info &arg)
{
  if (f64_pass_by_reference (cumulative_args_t (), arg)) return 1;
  HOST_WIDE_INT size = f64_arg_bytes (arg);
  if (size <= 0) size = GET_MODE_SIZE (arg.mode);
  return (int) ((size + 7) / 8);
}
static int
f64_arg_gpr_offset (CUMULATIVE_ARGS *cum, const function_arg_info &arg)
{
  int off = cum->num_gprs;
  /* Doubleword-aligned unnamed (vararg) args start on even boundary.  */
  if (!arg.named && f64_arg_bytes (arg) > 8
      && arg.type && TYPE_ALIGN (arg.type) > 64)
    off += off & 1;
  return off;
}
static rtx f64_function_arg (cumulative_args_t cum_v, const function_arg_info &arg)
{
  CUMULATIVE_ARGS *cum = get_cumulative_args (cum_v);
  if (arg.end_marker_p ()) return NULL_RTX;
  int off = f64_arg_gpr_offset (cum, arg);
  if (off >= 8) return NULL_RTX;
  machine_mode mode = f64_pass_by_reference (cum_v, arg) ? Pmode : arg.mode;
  return gen_rtx_REG (mode, 10 + off);
}
static void f64_function_arg_advance (cumulative_args_t cum_v,
                                      const function_arg_info &arg)
{
  CUMULATIVE_ARGS *cum = get_cumulative_args (cum_v);
  int off = f64_arg_gpr_offset (cum, arg);
  int words = f64_arg_words (arg);
  cum->num_gprs = off + words;
  if (cum->num_gprs > 8) cum->num_gprs = 8;
}
static int
f64_arg_partial_bytes (cumulative_args_t cum_v, const function_arg_info &arg)
{
  CUMULATIVE_ARGS *cum = get_cumulative_args (cum_v);
  int off = f64_arg_gpr_offset (cum, arg);
  int words = f64_arg_words (arg);
  if (off < 8 && off + words > 8) return (8 - off) * 8;
  return 0;
}
static unsigned int
f64_function_arg_boundary (machine_mode mode, const_tree type)
{
  unsigned int alignment = type ? TYPE_ALIGN (type)
                                : GET_MODE_ALIGNMENT (mode);
  return MIN (128, MAX (64, alignment));
}
static rtx f64_function_value (const_tree ret_type, const_tree fn, bool)
{
  int unsigned_p = TYPE_UNSIGNED (ret_type);
  machine_mode mode = promote_function_mode (ret_type, TYPE_MODE (ret_type),
                                             &unsigned_p, fn, 1);
  return gen_rtx_REG (mode, 10);
}
static rtx f64_libcall_value (machine_mode mode, const_rtx)
{ return gen_rtx_REG (mode, 10); }
static bool f64_function_value_regno_p (const unsigned int regno)
{ return regno == 10 || regno == 11; }
static bool f64_return_in_memory (const_tree type, const_tree)
{
  if (GET_MODE_CLASS (TYPE_MODE (type)) == MODE_FLOAT && GET_MODE_SIZE (TYPE_MODE (type)) > 8) return true;
  return int_size_in_bytes (type) > 16;
}
static void
f64_setup_incoming_varargs (cumulative_args_t cum,
                            const function_arg_info &arg,
                            int *, int no_rtl)
{
  CUMULATIVE_ARGS local_cum = *get_cumulative_args (cum);
  if (!TYPE_NO_NAMED_ARGS_STDARG_P (TREE_TYPE (current_function_decl))
      || arg.type != NULL_TREE)
    f64_function_arg_advance (pack_cumulative_args (&local_cum), arg);
  int gp_saved = 8 - local_cum.num_gprs;
  if (gp_saved < 0) gp_saved = 0;
  cfun->machine->varargs_size = gp_saved * 8;
  if (!no_rtl && gp_saved > 0)
    {
      /* Save area sits below pretend area, contiguous above with the
         incoming stack args once va_start adjusts past pretend.  */
      rtx ptr = plus_constant (Pmode, virtual_incoming_args_rtx,
                               -gp_saved * 8);
      rtx mem = gen_frame_mem (BLKmode, ptr);
      set_mem_alias_set (mem, get_varargs_alias_set ());
      move_block_from_reg (10 + local_cum.num_gprs, mem, gp_saved);
    }
}
static void
f64_va_start (tree valist, rtx nextarg)
{
  nextarg = plus_constant (Pmode, nextarg, -cfun->machine->varargs_size);
  std_expand_builtin_va_start (valist, nextarg);
}
static machine_mode
f64_promote_function_mode (const_tree type, machine_mode mode,
                           int *punsignedp, const_tree, int)
{
  if (type != NULL_TREE) return promote_mode (type, mode, punsignedp);
  int unsignedp = *punsignedp;
  scalar_mode smode = as_a <scalar_mode> (mode);
  PROMOTE_MODE (smode, unsignedp, type);
  *punsignedp = unsignedp;
  return smode;
}
static bool f64_legitimate_constant_p (machine_mode, rtx) { return true; }
#undef TARGET_FUNCTION_ARG
#define TARGET_FUNCTION_ARG f64_function_arg
#undef TARGET_FUNCTION_ARG_ADVANCE
#define TARGET_FUNCTION_ARG_ADVANCE f64_function_arg_advance
#undef TARGET_ARG_PARTIAL_BYTES
#define TARGET_ARG_PARTIAL_BYTES f64_arg_partial_bytes
#undef TARGET_FUNCTION_ARG_BOUNDARY
#define TARGET_FUNCTION_ARG_BOUNDARY f64_function_arg_boundary
#undef TARGET_PASS_BY_REFERENCE
#define TARGET_PASS_BY_REFERENCE f64_pass_by_reference
#undef TARGET_SETUP_INCOMING_VARARGS
#define TARGET_SETUP_INCOMING_VARARGS f64_setup_incoming_varargs
#undef TARGET_EXPAND_BUILTIN_VA_START
#define TARGET_EXPAND_BUILTIN_VA_START f64_va_start
#undef TARGET_MUST_PASS_IN_STACK
#define TARGET_MUST_PASS_IN_STACK must_pass_in_stack_var_size
#undef TARGET_STRICT_ARGUMENT_NAMING
#define TARGET_STRICT_ARGUMENT_NAMING hook_bool_CUMULATIVE_ARGS_true
#undef TARGET_PROMOTE_FUNCTION_MODE
#define TARGET_PROMOTE_FUNCTION_MODE f64_promote_function_mode
#undef TARGET_FUNCTION_VALUE
#define TARGET_FUNCTION_VALUE f64_function_value
#undef TARGET_LIBCALL_VALUE
#define TARGET_LIBCALL_VALUE f64_libcall_value
#undef TARGET_FUNCTION_VALUE_REGNO_P
#define TARGET_FUNCTION_VALUE_REGNO_P f64_function_value_regno_p
#undef TARGET_RETURN_IN_MEMORY
#define TARGET_RETURN_IN_MEMORY f64_return_in_memory
#undef TARGET_LEGITIMATE_CONSTANT_P
#define TARGET_LEGITIMATE_CONSTANT_P f64_legitimate_constant_p
#undef TARGET_ASM_ALIGNED_DI_OP
#define TARGET_ASM_ALIGNED_DI_OP "\t.8byte\t"
struct gcc_target targetm = TARGET_INITIALIZER;
#include "gt-f64.h"
