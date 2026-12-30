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

void f64_option_override (void)
{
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
static HOST_WIDE_INT f64_frame_size (void)
{
  HOST_WIDE_INT size = get_frame_size () + crtl->outgoing_args_size;
  if (size || f64_saved_reg_count () || !crtl->is_leaf
      || crtl->calls_eh_return)
    size += 8 * (1 + f64_saved_reg_count ()); /* ra + callee-saved */
  return (size + 15) & ~15;
}
long
f64_initial_elimination_offset (int, int)
{
  return (long) f64_frame_size ();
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
                           sp, GEN_INT (size)));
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

static rtx f64_function_arg (cumulative_args_t cum_v, const function_arg_info &arg)
{
  CUMULATIVE_ARGS *cum = get_cumulative_args (cum_v);
  if (arg.end_marker_p () || cum->num_gprs >= 8) return NULL_RTX;
  return gen_rtx_REG (arg.mode, 10 + cum->num_gprs);
}
static void f64_function_arg_advance (cumulative_args_t cum_v, const function_arg_info &)
{ get_cumulative_args (cum_v)->num_gprs += 1; }
static rtx f64_function_value (const_tree ret_type, const_tree, bool)
{ return gen_rtx_REG (TYPE_MODE (ret_type), 10); }
static rtx f64_libcall_value (machine_mode mode, const_rtx)
{ return gen_rtx_REG (mode, 10); }
static bool f64_function_value_regno_p (const unsigned int regno)
{ return regno == 10 || regno == 11; }
static bool f64_return_in_memory (const_tree type, const_tree)
{ return TYPE_MODE (type) == BLKmode && int_size_in_bytes (type) > 16; }
static bool f64_legitimate_constant_p (machine_mode, rtx) { return true; }
#undef TARGET_FUNCTION_ARG
#define TARGET_FUNCTION_ARG f64_function_arg
#undef TARGET_FUNCTION_ARG_ADVANCE
#define TARGET_FUNCTION_ARG_ADVANCE f64_function_arg_advance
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
