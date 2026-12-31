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
  /* Slice 6: IE+LE TLS only (Jeff ABI decision 5); GD/LD deferred,
     so the default TLS model is initial-exec, not global-dynamic.  */
  if (flag_tls_default == TLS_MODEL_GLOBAL_DYNAMIC)
    flag_tls_default = TLS_MODEL_INITIAL_EXEC;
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
const char *
f64_output_movdi (rtx *operands, int which_alternative)
{
  switch (which_alternative)
    {
    case 0: return "addi %0, %1, 0";
    case 1: return "ld %0, %1";
    case 2: return "sd %1, %0";
    case 3: return "addi %0, zero, %1";
    case 5: return "li %0, %1";
    default: break;
    }
  /* Reload/optimiser path for symbol addresses (slice 6): PIC goes
     via GOT, TLS via IE/LE sequences, otherwise absolute la.  */
  rtx x = operands[1];
  if (SYMBOL_REF_P (x) && SYMBOL_REF_TLS_MODEL (x) == TLS_MODEL_LOCAL_EXEC)
    return "la.tls.le %0, %1";
  if (SYMBOL_REF_P (x) && SYMBOL_REF_TLS_MODEL (x) == TLS_MODEL_INITIAL_EXEC
      && !SYMBOL_REF_LOCAL_P (x))
    return "ld.tls.ie %0, %1";
  if (SYMBOL_REF_P (x) && SYMBOL_REF_TLS_MODEL (x) == TLS_MODEL_INITIAL_EXEC)
    return "la.tls.le %0, %1";
  if (SYMBOL_REF_P (x) && SYMBOL_REF_TLS_MODEL (x) != 0)
    return "la.tls.le %0, %1"; /* GD/LD rejected at expand */
  if (flag_pic && SYMBOL_REF_P (x) && SYMBOL_REF_LOCAL_P (x))
    return "la.pic %0, %1";
  if (flag_pic && SYMBOL_REF_P (x))
    return "ld.got %0, %1";
  if (flag_pic && LABEL_REF_P (x))
    return "la.pic %0, %1";
  return "la %0, %1";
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
static unsigned int
f64_saved_fp_mask (void)
{
  unsigned int mask = 0;
  if (!TARGET_HARD_FLOAT) return 0;
  for (int regno = 48; regno < 56; regno++) /* v16-v23 callee-saved */
    if (df_regs_ever_live_p (regno))
      mask |= 1u << (regno - 48);
  return mask;
}
static int
f64_saved_fp_count (void)
{
  return __builtin_popcount (f64_saved_fp_mask ());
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
  if (size || f64_saved_reg_count () || f64_saved_fp_count ()
      || !crtl->is_leaf || crtl->calls_eh_return || f64_top_area ())
    size += 8 * (1 + f64_saved_reg_count () + f64_saved_fp_count ());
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
/* Add DELTA to SRC into DST, materialising DELTA in t0 when it does
   not fit imm15 (big frames).  t0 is caller-saved and dead in the
   prologue/epilogue.  Returns the final add insn.  */
static rtx_insn *
f64_emit_add_imm (rtx dst, rtx src, HOST_WIDE_INT delta)
{
  if (delta >= -16384 && delta <= 16383)
    return emit_insn (gen_adddi3 (dst, src, GEN_INT (delta)));
  rtx t0 = gen_rtx_REG (Pmode, 5);
  emit_move_insn (t0, GEN_INT (delta));
  return emit_insn (gen_adddi3 (dst, src, t0));
}
static void
f64_emit_sp_adjust (HOST_WIDE_INT delta, bool cfi_p)
{
  rtx sp = gen_rtx_REG (Pmode, STACK_POINTER_REGNUM);
  rtx_insn *insn = f64_emit_add_imm (sp, sp, delta);
  if (cfi_p)
    {
      RTX_FRAME_RELATED_P (insn) = 1;
      rtx adjust = gen_rtx_SET (sp, gen_rtx_PLUS (Pmode, sp,
                                                  GEN_INT (delta)));
      REG_NOTES (insn) = alloc_reg_note (REG_CFA_ADJUST_CFA, adjust,
                                         REG_NOTES (insn));
    }
}
/* Save (SAVE_P) or restore REGNO at OFFSET from sp.  Offsets beyond
   imm15 (huge outgoing-args area) go via t0.  Saves are frame-related
   with a REG_CFA_OFFSET note so the FDE describes the slot.  */
static void
f64_emit_save_restore (int regno, machine_mode mode, HOST_WIDE_INT offset,
                       bool save_p)
{
  rtx sp = gen_rtx_REG (Pmode, STACK_POINTER_REGNUM);
  rtx reg = gen_rtx_REG (mode, regno);
  rtx addr;
  if (offset >= -16384 && offset <= 16383)
    addr = plus_constant (Pmode, sp, offset);
  else
    {
      rtx t0 = gen_rtx_REG (Pmode, 5);
      emit_move_insn (t0, GEN_INT (offset));
      emit_insn (gen_adddi3 (t0, sp, t0));
      addr = t0;
    }
  rtx mem = gen_frame_mem (mode, addr);
  rtx_insn *insn = save_p ? emit_move_insn (mem, reg)
                          : emit_move_insn (reg, mem);
  if (save_p)
    {
      RTX_FRAME_RELATED_P (insn) = 1;
      rtx cfa_mem = gen_frame_mem (mode, plus_constant (Pmode, sp, offset));
      rtx set = gen_rtx_SET (cfa_mem, reg);
      REG_NOTES (insn) = alloc_reg_note (REG_CFA_OFFSET, set,
                                         REG_NOTES (insn));
    }
}
/* Slot layout from sp: outgoing args, saved GPRs, saved FPs, ra.  */
static HOST_WIDE_INT
f64_ra_offset (void)
{
  return crtl->outgoing_args_size
    + 8 * (f64_saved_reg_count () + f64_saved_fp_count ());
}
static void
f64_restore_saved (void)
{
  HOST_WIDE_INT base = crtl->outgoing_args_size;
  int slot = 0;
  unsigned int mask = f64_saved_reg_mask ();
  for (int regno = 8; regno < 32; regno++)
    if (mask & (1u << (regno - 8)))
      f64_emit_save_restore (regno, Pmode, base + 8 * slot++, false);
  unsigned int fmask = f64_saved_fp_mask ();
  for (int regno = 48; regno < 56; regno++)
    if (fmask & (1u << (regno - 48)))
      f64_emit_save_restore (regno, DFmode, base + 8 * slot++, false);
}
void f64_expand_prologue (void)
{
  HOST_WIDE_INT size = f64_frame_size ();
  if (!size) return;
  f64_emit_sp_adjust (-size, true);
  HOST_WIDE_INT base = crtl->outgoing_args_size;
  int slot = 0;
  unsigned int mask = f64_saved_reg_mask ();
  for (int regno = 8; regno < 32; regno++)
    if (mask & (1u << (regno - 8)))
      f64_emit_save_restore (regno, Pmode, base + 8 * slot++, true);
  unsigned int fmask = f64_saved_fp_mask ();
  for (int regno = 48; regno < 56; regno++)
    if (fmask & (1u << (regno - 48)))
      f64_emit_save_restore (regno, DFmode, base + 8 * slot++, true);
  f64_emit_save_restore (RETURN_ADDR_REGNUM, Pmode, f64_ra_offset (), true);
  if (frame_pointer_needed)
    f64_emit_add_imm (gen_rtx_REG (Pmode, HARD_FRAME_POINTER_REGNUM),
                      gen_rtx_REG (Pmode, STACK_POINTER_REGNUM),
                      size - f64_top_area ());
}
void f64_expand_epilogue (void)
{
  HOST_WIDE_INT size = f64_frame_size ();
  if (!size) { emit_jump_insn (gen_return ()); return; }
  f64_restore_saved ();
  f64_emit_save_restore (RETURN_ADDR_REGNUM, Pmode, f64_ra_offset (), false);
  f64_emit_sp_adjust (size, false);
  emit_jump_insn (gen_return ());
}
void f64_expand_sibcall_epilogue (void)
{
  /* Restore callee-saved/ra and pop the frame, but do not return:
     the sibling call jumps with ra already restored.  */
  HOST_WIDE_INT size = f64_frame_size ();
  if (!size) return;
  f64_restore_saved ();
  f64_emit_save_restore (RETURN_ADDR_REGNUM, Pmode, f64_ra_offset (), false);
  f64_emit_sp_adjust (size, false);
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
      f64_restore_saved ();
      f64_emit_sp_adjust (size, false);
    }
  emit_insn (gen_adddi3 (sp, sp, gen_rtx_REG (Pmode, 14)));
  emit_jump_insn (gen_indirect_jump (ra));
}
static bool f64_hard_regno_mode_ok (unsigned regno, machine_mode mode)
{
  if (regno < 32) return GET_MODE_SIZE (mode) <= 8;
  if (regno < 64) return mode == SFmode || mode == DFmode;
  return false; /* k regs: no scalar mode yet */
}
static void
f64_conditional_register_usage (void)
{
  /* v regs hold scalar FP only in the hard-float ABI.  */
  for (int regno = 32; regno < 64; regno++)
    fixed_regs[regno] = TARGET_HARD_FLOAT ? 0 : 1;
}
static rtx
f64_legitimize_address (rtx x, rtx, machine_mode)
{
  /* Slice 6: PIC/GOT and TLS symbol addresses go through the
     unspec patterns, not the absolute la in movdi_internal.
     Only during RTL expansion: later passes must not emit here.  */
  if (currently_expanding_to_rtl && SYMBOL_REF_P (x)
      && (SYMBOL_REF_TLS_MODEL (x) != 0 || flag_pic))
    {
      rtx reg = gen_reg_rtx (Pmode);
      if (SYMBOL_REF_TLS_MODEL (x) == TLS_MODEL_LOCAL_EXEC)
	emit_insn (gen_f64_tls_le (reg, x));
      else if (SYMBOL_REF_TLS_MODEL (x) == TLS_MODEL_INITIAL_EXEC
	       && !SYMBOL_REF_LOCAL_P (x))
	emit_insn (gen_f64_tls_ie (reg, x));
      else if (SYMBOL_REF_TLS_MODEL (x) == TLS_MODEL_INITIAL_EXEC)
	emit_insn (gen_f64_tls_le (reg, x)); /* local: LE, no GOT */
      else if (SYMBOL_REF_TLS_MODEL (x) != 0)
	error ("F64 TLS: only initial-exec and local-exec models "
	       "are supported (global/local-dynamic deferred)");
      else if (SYMBOL_REF_LOCAL_P (x))
	emit_insn (gen_f64_pic_addr (reg, x)); /* local: PC-rel, no GOT */
      else
	emit_insn (gen_f64_got_load (reg, x));
      return reg;
    }
  /* Big frames: reg + offset beyond imm15 -> compute the address.  */
  if (GET_CODE (x) == PLUS && REG_P (XEXP (x, 0))
      && CONST_INT_P (XEXP (x, 1))
      && (INTVAL (XEXP (x, 1)) < -16384 || INTVAL (XEXP (x, 1)) > 16383))
    {
      rtx reg = gen_reg_rtx (Pmode);
      emit_insn (gen_adddi3 (reg, XEXP (x, 0), XEXP (x, 1)));
      return reg;
    }
  return x;
}
static int
f64_register_move_cost (machine_mode, reg_class_t from, reg_class_t to)
{
  if ((from == FP_REGS) != (to == FP_REGS)) return 4; /* fmv */
  return 2;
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
#undef TARGET_CONDITIONAL_REGISTER_USAGE
#define TARGET_CONDITIONAL_REGISTER_USAGE f64_conditional_register_usage
#undef TARGET_LEGITIMIZE_ADDRESS
#define TARGET_LEGITIMIZE_ADDRESS f64_legitimize_address
#undef TARGET_REGISTER_MOVE_COST
#define TARGET_REGISTER_MOVE_COST f64_register_move_cost

/* Aggregates/varargs/hard-FP classification.  RISC-V psABI rules
   adapted to the F64 register file (Jeff, 30 Dec 2026): named
   float/double args in v8-v15, v16-v23 callee-saved, unnamed
   (vararg) FP in GPRs/stack so va_list stays a plain pointer.
   Aggregates <=16B in 1-2 GPRs (split reg/stack if only one left),
   >16B or TFmode by reference; return mirrors, >16B sret.
   Hard-FP: one/two-float aggregates in FP regs, one-float+one-int
   aggregates in an FP+GPR pair; if the FP regs run out the whole
   argument falls back to the GPR/stack partition.  */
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
static bool f64_return_in_memory (const_tree, const_tree);
struct f64_agg_field { const_tree type; HOST_WIDE_INT offset; };
/* Flatten an aggregate to at most two scalar fields; -1 if it is
   not a candidate for FP-register passing.  */
static int
f64_flatten_aggregate (const_tree type, f64_agg_field *fields, int n,
                       HOST_WIDE_INT offset)
{
  switch (TREE_CODE (type))
    {
    case RECORD_TYPE:
      if (!COMPLETE_TYPE_P (type)
          || TREE_CODE (TYPE_SIZE (type)) != INTEGER_CST)
        return -1;
      for (tree f = TYPE_FIELDS (type); f; f = DECL_CHAIN (f))
        if (TREE_CODE (f) == FIELD_DECL)
          {
            if (DECL_BIT_FIELD (f)
                && (DECL_SIZE (f) == NULL_TREE
                    || integer_zerop (DECL_SIZE (f))))
              continue; /* zero-width bit-field: C/C++ compatible */
            n = f64_flatten_aggregate (TREE_TYPE (f), fields, n,
                                       offset + int_byte_position (f));
            if (n < 0) return -1;
          }
      return n;
    case ARRAY_TYPE:
      {
        f64_agg_field sub[2];
        int n_sub = f64_flatten_aggregate (TREE_TYPE (type), sub, 0, offset);
        tree index = TYPE_DOMAIN (type);
        tree elt_size = TYPE_SIZE_UNIT (TREE_TYPE (type));
        if (n_sub <= 0 || !COMPLETE_TYPE_P (type) || !index
            || !TYPE_MAX_VALUE (index) || !TYPE_MIN_VALUE (index)
            || TREE_CODE (TYPE_MAX_VALUE (index)) != INTEGER_CST
            || TREE_CODE (TYPE_MIN_VALUE (index)) != INTEGER_CST
            || !tree_fits_uhwi_p (elt_size))
          return -1;
        HOST_WIDE_INT n_elts = tree_to_shwi (TYPE_MAX_VALUE (index))
          - tree_to_shwi (TYPE_MIN_VALUE (index)) + 1;
        for (HOST_WIDE_INT i = 0; i < n_elts; i++)
          for (int j = 0; j < n_sub; j++)
            {
              if (n >= 2) return -1;
              fields[n] = sub[j];
              fields[n++].offset += i * tree_to_shwi (elt_size);
            }
        return n;
      }
    case COMPLEX_TYPE:
      {
        const_tree elt = TREE_TYPE (type);
        if (n != 0 || !SCALAR_FLOAT_TYPE_P (elt)
            || GET_MODE_SIZE (TYPE_MODE (elt)) > 8)
          return -1;
        fields[0].type = elt; fields[0].offset = offset;
        fields[1].type = elt;
        fields[1].offset = offset + GET_MODE_SIZE (TYPE_MODE (elt));
        return 2;
      }
    default:
      if (n < 2
          && ((SCALAR_FLOAT_TYPE_P (type)
               && GET_MODE_SIZE (TYPE_MODE (type)) <= 8)
              || (INTEGRAL_TYPE_P (type)
                  && GET_MODE_SIZE (TYPE_MODE (type)) <= 8)))
        {
          fields[n].type = type;
          fields[n].offset = offset;
          return n + 1;
        }
      return -1;
    }
}
struct f64_arg_info
{
  int gpr_offset, fpr_offset, num_gprs, num_fprs;
  bool stack_p;
};
static rtx
f64_pass_pair (machine_mode mode, int regno1, machine_mode mode1,
               HOST_WIDE_INT offset1, int regno2, machine_mode mode2,
               HOST_WIDE_INT offset2)
{
  return gen_rtx_PARALLEL
    (mode, gen_rtvec (2,
      gen_rtx_EXPR_LIST (VOIDmode, gen_rtx_REG (mode1, regno1),
                         GEN_INT (offset1)),
      gen_rtx_EXPR_LIST (VOIDmode, gen_rtx_REG (mode2, regno2),
                         GEN_INT (offset2))));
}
static rtx
f64_get_arg_info (f64_arg_info *info, const CUMULATIVE_ARGS *cum,
                  machine_mode mode, const_tree type, bool named,
                  bool return_p)
{
  memset (info, 0, sizeof (*info));
  info->gpr_offset = cum->num_gprs;
  info->fpr_offset = cum->num_fprs;
  int gpr_base = 10, fpr_base = 40; /* a0 / v8, args and return alike */
  if (TARGET_HARD_FLOAT && named)
    {
      f64_agg_field fields[2];
      int n = (type && TREE_CODE (type) == RECORD_TYPE)
        ? f64_flatten_aggregate (type, fields, 0, 0) : -1;
      int n_float = 0, n_int = 0;
      for (int i = 0; i < n; i++)
        (SCALAR_FLOAT_TYPE_P (fields[i].type) ? n_float : n_int)++;
      /* One/two-float aggregate in FP regs.  */
      if (n > 0 && n_int == 0 && info->fpr_offset + n <= 8)
        {
          info->num_fprs = n;
          if (n == 1)
            {
              rtx x = gen_rtx_REG (TYPE_MODE (fields[0].type),
                                   fpr_base + info->fpr_offset);
              if (mode != TYPE_MODE (fields[0].type))
                x = gen_rtx_PARALLEL
                  (mode, gen_rtvec (1, gen_rtx_EXPR_LIST
                    (VOIDmode, x, GEN_INT (fields[0].offset))));
              return x;
            }
          return f64_pass_pair (mode,
                                fpr_base + info->fpr_offset,
                                TYPE_MODE (fields[0].type), fields[0].offset,
                                fpr_base + info->fpr_offset + 1,
                                TYPE_MODE (fields[1].type), fields[1].offset);
        }
      /* Scalar / complex float in FP regs.  */
      int n_fpr = (GET_MODE_CLASS (mode) == MODE_FLOAT
                   && GET_MODE_SIZE (mode) <= 8) ? 1
        : (GET_MODE_CLASS (mode) == MODE_COMPLEX_FLOAT
           && GET_MODE_UNIT_SIZE (mode) <= 8) ? 2 : 0;
      if (n_fpr && info->fpr_offset + n_fpr <= 8)
        {
          info->num_fprs = n_fpr;
          if (n_fpr == 1)
            return gen_rtx_REG (mode, fpr_base + info->fpr_offset);
          return f64_pass_pair (mode, fpr_base + info->fpr_offset,
                                GET_MODE_INNER (mode), 0,
                                fpr_base + info->fpr_offset + 1,
                                GET_MODE_INNER (mode),
                                GET_MODE_UNIT_SIZE (mode));
        }
      /* One float + one int aggregate in an FP+GPR pair.  */
      if (n == 2 && n_float == 1 && n_int == 1
          && info->gpr_offset < 8 && info->fpr_offset < 8)
        {
          info->num_gprs = 1;
          info->num_fprs = 1;
          int regno[2];
          for (int i = 0; i < 2; i++)
            regno[i] = SCALAR_FLOAT_TYPE_P (fields[i].type)
              ? fpr_base + info->fpr_offset
              : gpr_base + info->gpr_offset;
          return f64_pass_pair (mode, regno[0],
                                TYPE_MODE (fields[0].type), fields[0].offset,
                                regno[1],
                                TYPE_MODE (fields[1].type), fields[1].offset);
        }
    }
  /* GPR/stack partition (soft-float, varargs, FP regs exhausted).  */
  HOST_WIDE_INT size = type && int_size_in_bytes (type) >= 0
    ? int_size_in_bytes (type) : GET_MODE_SIZE (mode);
  int words = (int) ((size + 7) / 8);
  /* Doubleword-aligned unnamed (vararg) args start on an even boundary.  */
  if (!named && size > 8 && type && TYPE_ALIGN (type) > 64)
    info->gpr_offset += info->gpr_offset & 1;
  info->num_gprs = info->gpr_offset < 8
    ? MIN (words, 8 - info->gpr_offset) : 0;
  info->stack_p = words > info->num_gprs;
  if (info->num_gprs || return_p)
    return gen_rtx_REG (mode, gpr_base + info->gpr_offset);
  return NULL_RTX;
}
static void
f64_arg_info_for (f64_arg_info *info, const CUMULATIVE_ARGS *cum,
                  const function_arg_info &arg, rtx *result)
{
  if (f64_pass_by_reference (cumulative_args_t (), arg))
    *result = f64_get_arg_info (info, cum, Pmode, NULL_TREE,
                                arg.named, false);
  else
    *result = f64_get_arg_info (info, cum, arg.mode, arg.type,
                                arg.named, false);
}
static rtx f64_function_arg (cumulative_args_t cum_v, const function_arg_info &arg)
{
  if (arg.end_marker_p ()) return NULL_RTX;
  f64_arg_info info; rtx result;
  f64_arg_info_for (&info, get_cumulative_args (cum_v), arg, &result);
  return result;
}
static void f64_function_arg_advance (cumulative_args_t cum_v,
                                      const function_arg_info &arg)
{
  CUMULATIVE_ARGS *cum = get_cumulative_args (cum_v);
  f64_arg_info info; rtx result;
  f64_arg_info_for (&info, cum, arg, &result);
  cum->num_gprs = MIN (8, info.gpr_offset + info.num_gprs);
  cum->num_fprs = MIN (8, info.fpr_offset + info.num_fprs);
}
static int
f64_arg_partial_bytes (cumulative_args_t cum_v, const function_arg_info &arg)
{
  f64_arg_info info; rtx result;
  f64_arg_info_for (&info, get_cumulative_args (cum_v), arg, &result);
  if (info.stack_p && info.num_gprs > 0) return info.num_gprs * 8;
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
  if (TARGET_HARD_FLOAT && !f64_return_in_memory (ret_type, fn))
    {
      CUMULATIVE_ARGS cum = { 0, 0 };
      f64_arg_info info;
      rtx result = f64_get_arg_info (&info, &cum, TYPE_MODE (ret_type),
                                     ret_type, true, true);
      if (result && (GET_CODE (result) == PARALLEL
                     || (REG_P (result) && REGNO (result) >= 40)))
        return result;
    }
  int unsigned_p = TYPE_UNSIGNED (ret_type);
  machine_mode mode = promote_function_mode (ret_type, TYPE_MODE (ret_type),
                                             &unsigned_p, fn, 1);
  return gen_rtx_REG (mode, 10);
}
static rtx f64_libcall_value (machine_mode mode, const_rtx)
{
  if (TARGET_HARD_FLOAT && GET_MODE_CLASS (mode) == MODE_FLOAT
      && GET_MODE_SIZE (mode) <= 8)
    return gen_rtx_REG (mode, 40);
  return gen_rtx_REG (mode, 10);
}
static bool f64_function_value_regno_p (const unsigned int regno)
{ return regno == 10 || regno == 11 || regno == 40 || regno == 41; }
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
         incoming stack args once va_start adjusts past pretend.
         Unnamed FP args arrive in GPRs, so no FP save area.  */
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
static bool
f64_function_ok_for_sibcall (tree, tree)
{
  /* Varargs callees expect the register save area layout of a normal
     call frame; keep those as ordinary calls.  PIC/GOT is not yet
     supported, so no PLT restriction is needed here.  */
  return !(cfun && cfun->machine && cfun->machine->varargs_size);
}
static bool
f64_rtx_costs (rtx x, machine_mode, int, int, int *total, bool speed)
{
  if (!speed) return false;
  switch (GET_CODE (x))
    {
    case DIV: case UDIV: case MOD: case UMOD:
      *total = COSTS_N_INSNS (20); return true;
    case MULT: *total = COSTS_N_INSNS (3); return true;
    case SQRT: *total = COSTS_N_INSNS (16); return true;
    case CALL: *total = COSTS_N_INSNS (8); return true;
    case MEM: *total = COSTS_N_INSNS (2); return true;
    default: return false;
    }
}
static int
f64_address_cost (rtx, machine_mode, addr_space_t, bool)
{ return 1; }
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
#undef TARGET_FUNCTION_OK_FOR_SIBCALL
#define TARGET_FUNCTION_OK_FOR_SIBCALL f64_function_ok_for_sibcall
#undef TARGET_RTX_COSTS
#define TARGET_RTX_COSTS f64_rtx_costs
#undef TARGET_ADDRESS_COST
#define TARGET_ADDRESS_COST f64_address_cost
static bool
f64_cannot_force_const_mem (machine_mode, rtx x)
{
  /* TLS/PIC symbol addresses must not be constant-pooled.  */
  if (SYMBOL_REF_P (x))
    return flag_pic || SYMBOL_REF_TLS_MODEL (x) != 0;
  if (GET_CODE (x) == CONST)
    return f64_cannot_force_const_mem (VOIDmode, XEXP (x, 0));
  if (GET_CODE (x) == PLUS)
    return f64_cannot_force_const_mem (VOIDmode, XEXP (x, 0))
	   || f64_cannot_force_const_mem (VOIDmode, XEXP (x, 1));
  return false;
}
#undef TARGET_CANNOT_FORCE_CONST_MEM
#define TARGET_CANNOT_FORCE_CONST_MEM f64_cannot_force_const_mem
#undef TARGET_HAVE_TLS
#define TARGET_HAVE_TLS 1
#undef TARGET_LEGITIMATE_CONSTANT_P
#define TARGET_LEGITIMATE_CONSTANT_P f64_legitimate_constant_p
#undef TARGET_ASM_ALIGNED_DI_OP
#define TARGET_ASM_ALIGNED_DI_OP "\t.8byte\t"
struct gcc_target targetm = TARGET_INITIALIZER;
#include "gt-f64.h"
