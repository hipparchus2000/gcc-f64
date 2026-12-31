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
#include "expmed.h"
#include "optabs.h"
#include "optabs-libfuncs.h"
#include "targhooks.h"
#include "target-def.h"

struct GTY(()) machine_function {
  int varargs_size; /* callee-allocated reg varargs save area, top of frame */
};
static struct machine_function *f64_init_machine_status (void)
{ return ggc_cleared_alloc<machine_function> (); }
int f64_tune_attr = F64_TUNE_INORDER;
static int f64_sched_issue_rate (void) { return f64_tune_attr == F64_TUNE_OOO ? 2 : 1; }
static void f64_trampoline_init (rtx m_tramp, tree fndecl, rtx chain_value)
{
  static const uint32_t code[4] = { 0x16700000, 0x36538018, 0x36738010, 0x5e028000 };
  for (int i = 0; i < 4; i++)
    emit_move_insn (adjust_address (m_tramp, SImode, i * 4), gen_int_mode (code[i], SImode));
  emit_move_insn (adjust_address (m_tramp, Pmode, 16), chain_value);
  emit_move_insn (adjust_address (m_tramp, Pmode, 24), XEXP (DECL_RTL (fndecl), 0));
  rtx addr = force_reg (Pmode, XEXP (m_tramp, 0));
  rtx end = gen_reg_rtx (Pmode);
  emit_insn (gen_adddi3 (end, addr, GEN_INT (TRAMPOLINE_SIZE)));
  emit_insn (gen_clear_cache (addr, end));
}
void f64_option_override (void)
{
  f64_tune_attr = (f64_tune == F64_TUNE_DEFAULT)
    ? (TARGET_HARD_FLOAT ? F64_TUNE_OOO : F64_TUNE_INORDER) : (int) f64_tune;
  init_machine_status = &f64_init_machine_status;
  /* GD/LD TLS (31 Dec 2026): flag_tls_default stays
     global-dynamic, so decl_default_tls_model gives GD for
     shared-library globals, LD for shared-library locals at -O,
     and IE/LE for non-shared code, as on other ELF targets.
     Explicit -ftls-model is a floor, not a force, likewise.  */
  if (f64_arch_string && strcmp (f64_arch_string, "f64") != 0)
    error ("unknown architecture %qs; only %<f64%> is supported in slice 1",
           f64_arch_string);
}
void f64_asm_function_prologue (FILE *) { }
bool f64_vector_mode_p (machine_mode mode)
{
  return mode == V16QImode || mode == V8HImode || mode == V4SImode
    || mode == V2DImode || mode == V4SFmode || mode == V2DFmode;
}
bool f64_mask_mode_p (machine_mode mode)
{
  return mode == V16BImode || mode == V8BImode || mode == V4BImode
    || mode == V2BImode;
}
bool f64_legitimate_address_p (machine_mode mode, rtx x, bool, code_helper)
{
  if (REG_P (x)) return REGNO (x) >= FIRST_PSEUDO_REGISTER || REGNO (x) < 32;
  if (GET_CODE (x) == PLUS)
    {
      rtx a = XEXP (x, 0), b = XEXP (x, 1);
      if (REG_P (b) && CONST_INT_P (a)) { rtx t = a; a = b; b = t; }
      if (REG_P (a) && CONST_INT_P (b))
        {
          if (f64_vector_mode_p (mode))
            /* vld/vst: imm12 << 4, 16-byte alignment required.  */
            return INTVAL (b) % 16 == 0
              && INTVAL (b) >= -32768 && INTVAL (b) <= 32752;
          return INTVAL (b) >= -16384 && INTVAL (b) <= 16383;
        }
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
f64_output_amo (rtx *operands)
{
  /* operands[3] = AMO operation code (ISA funct[4:0]).  */
  static const char *names[] = { "amoadd", "amoswap", "amoxor",
    "amoand", "amoor", "amomin", "amomax", "amominu", "amomaxu" };
  static char buf[64];
  snprintf (buf, sizeof buf, "%s.%s %%0, %%2, %%A1",
            names[INTVAL (operands[3])],
            GET_MODE (operands[0]) == SImode ? "w" : "d");
  return buf;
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
    case 6: return "fmv.x.d %0, %1";
    case 7: return "fmv.d.x %0, %1";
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
    {
      /* GD/LD addresses are materialised only by the
	 __tls_get_addr libcall in f64_expand_tls_address during
	 expansion; a bare symbol here would give the GOT pair
	 address, not the variable address.  Fail loudly.  */
      error ("F64 TLS: global/local-dynamic address reached "
	     "movdi output without __tls_get_addr expansion");
      return "la.tls.gd %0, %1";
    }
  if (flag_pic && SYMBOL_REF_P (x) && SYMBOL_REF_LOCAL_P (x))
    return "la.pic %0, %1";
  if (flag_pic && SYMBOL_REF_P (x))
    return "ld.got %0, %1";
  if (flag_pic && LABEL_REF_P (x))
    return "la.pic %0, %1";
  return "la %0, %1";
}
void f64_print_operand (FILE *file, rtx x, int code)
{
  if (code == 'A' && MEM_P (x))
    { fprintf (file, "(%s)", reg_names[REGNO (XEXP (x, 0))]); return; }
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
/* Saved v16-v23 slots are 16 bytes: scalar FP writes destroy the
   upper 64 bits of a v register, so preserving a callee-saved v
   register means preserving all 128 bits (vst/vld).  The hard ABI
   therefore requires sstatus FS and VS both enabled.  Slots are
   16-aligned from sp for vst/vld.  */
static HOST_WIDE_INT f64_fp_save_base (void)
{
  HOST_WIDE_INT base = crtl->outgoing_args_size
    + 8 * f64_saved_reg_count ();
  return (base + 15) & ~15;
}
static HOST_WIDE_INT f64_frame_size (void)
{
  HOST_WIDE_INT size = get_frame_size () + crtl->outgoing_args_size;
  if (size || f64_saved_reg_count () || f64_saved_fp_count ()
      || !crtl->is_leaf || crtl->calls_eh_return || f64_top_area ())
    {
      HOST_WIDE_INT saved = f64_fp_save_base ()
        + 16 * f64_saved_fp_count () + 8 - crtl->outgoing_args_size;
      size += saved;
    }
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
  bool vec_p = f64_vector_mode_p (mode);
  if (vec_p ? (offset % 16 == 0 && offset >= -32768 && offset <= 32752)
            : (offset >= -16384 && offset <= 16383))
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
  return f64_fp_save_base () + 16 * f64_saved_fp_count ();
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
  slot = 0;
  for (int regno = 48; regno < 56; regno++)
    if (fmask & (1u << (regno - 48)))
      f64_emit_save_restore (regno, V2DImode,
                             f64_fp_save_base () + 16 * slot++, false);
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
  slot = 0;
  for (int regno = 48; regno < 56; regno++)
    if (fmask & (1u << (regno - 48)))
      f64_emit_save_restore (regno, V2DImode,
                             f64_fp_save_base () + 16 * slot++, true);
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
  if (regno < 32) return GET_MODE_SIZE (mode) <= 8 && !f64_mask_mode_p (mode);
  if (regno < 64)
    /* SI/DI allowed: movdi/movsi f alternatives are fmv.x.d/fmv.d.x
       bit moves.  Without this LRA loops reloading a DI constant
       (torture 20011019-1, hard ABI).  */
    return TARGET_HARD_FLOAT
      && (mode == SFmode || mode == DFmode || f64_vector_mode_p (mode));
  if (regno < 72) return TARGET_HARD_FLOAT && f64_mask_mode_p (mode);
  return false;
}
static unsigned int
f64_hard_regno_nregs (unsigned regno, machine_mode mode)
{
  if (regno >= 32) return 1; /* v (128-bit) and k (16-bit) regs */
  return (GET_MODE_SIZE (mode) + 7) / 8;
}
static bool
f64_vector_mode_supported_p (machine_mode mode)
{
  return TARGET_HARD_FLOAT && f64_vector_mode_p (mode);
}
static opt_machine_mode
f64_get_mask_mode (machine_mode mode)
{
  if (!TARGET_HARD_FLOAT)
    return default_get_mask_mode (mode);
  switch (mode)
    {
    case V16QImode: return V16BImode;
    case V8HImode: return V8BImode;
    case V4SImode: case V4SFmode: return V4BImode;
    case V2DImode: case V2DFmode: return V2BImode;
    default: return default_get_mask_mode (mode);
    }
}
static void
f64_conditional_register_usage (void)
{
  /* v and k regs are usable only in the hard-float ABI (which
     requires FS+VS enabled).  k0 is hardwired all-ones: never
     allocate it.  */
  for (int regno = 32; regno < 64; regno++)
    fixed_regs[regno] = TARGET_HARD_FLOAT ? 0 : 1;
  fixed_regs[64] = 1;
  for (int regno = 65; regno < 72; regno++)
    fixed_regs[regno] = TARGET_HARD_FLOAT ? 0 : 1;
}
/* Materialise the address of TLS symbol SYM into DEST.
   LE/IE are single GAS pseudo sequences.  GD/LD load the address
   of the GOT pair (DTPMOD, DTPREL) into a0 with la.tls.gd/ld and
   call __tls_get_addr, modelled as a const libcall block (as in
   the RISC-V backend) so CSE, regalloc and frame layout see the
   call.  The F64 GOT pair always carries the variable's own
   DTPREL offset, including for LD, so the call result is the
   variable address directly; LD differs from GD only in the
   input relocation (R_F64_TLS_LD_HI20) and in that the symbol
   binds locally.  */
static GTY(()) rtx f64_tls_get_addr_libfunc;
void
f64_expand_tls_address (rtx dest, rtx sym)
{
  enum tls_model model = SYMBOL_REF_TLS_MODEL (sym);
  if (model == TLS_MODEL_LOCAL_EXEC
      || (model == TLS_MODEL_INITIAL_EXEC && SYMBOL_REF_LOCAL_P (sym)))
    emit_insn (gen_f64_tls_le (dest, sym));
  else if (model == TLS_MODEL_INITIAL_EXEC)
    emit_insn (gen_f64_tls_ie (dest, sym));
  else if (model == TLS_MODEL_GLOBAL_DYNAMIC
	   || model == TLS_MODEL_LOCAL_DYNAMIC)
    {
      rtx a0 = gen_rtx_REG (Pmode, 10);
      if (!f64_tls_get_addr_libfunc)
	f64_tls_get_addr_libfunc = init_one_libfunc ("__tls_get_addr");
      rtx func = gen_rtx_MEM (FUNCTION_MODE, f64_tls_get_addr_libfunc);
      start_sequence ();
      if (model == TLS_MODEL_GLOBAL_DYNAMIC)
	emit_insn (gen_f64_tls_gd (a0, sym));
      else
	emit_insn (gen_f64_tls_ld (a0, sym));
      rtx_insn *insn = emit_call_insn (gen_call_value (a0, func,
						      const0_rtx,
						      NULL_RTX));
      RTL_CONST_CALL_P (insn) = 1;
      use_reg (&CALL_INSN_FUNCTION_USAGE (insn), a0);
      rtx_insn *seq = end_sequence ();
      emit_libcall_block (seq, dest, a0, sym);
    }
  else
    gcc_unreachable ();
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
	f64_expand_tls_address (reg, x); /* GD/LD via __tls_get_addr */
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
static bool f64_modes_tieable_p (machine_mode mode1, machine_mode mode2)
{
  if (f64_vector_mode_p (mode1) || f64_vector_mode_p (mode2)
      || f64_mask_mode_p (mode1) || f64_mask_mode_p (mode2))
    return mode1 == mode2
      || (f64_vector_mode_p (mode1) && f64_vector_mode_p (mode2));
  return true;
}
static unsigned char f64_class_max_nregs (reg_class_t rclass,
                                          machine_mode mode)
{
  if (rclass == FP_REGS || rclass == MASK_REGS) return 1;
  return (GET_MODE_SIZE (mode) + 7) / 8;
}
static bool f64_can_eliminate (const int, const int) { return true; }
static bool f64_frame_pointer_required (void) { return false; }
#undef TARGET_TRAMPOLINE_INIT
#define TARGET_TRAMPOLINE_INIT f64_trampoline_init
#undef TARGET_SCHED_ISSUE_RATE
#define TARGET_SCHED_ISSUE_RATE f64_sched_issue_rate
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
#undef TARGET_HARD_REGNO_NREGS
#define TARGET_HARD_REGNO_NREGS f64_hard_regno_nregs
#undef TARGET_VECTOR_MODE_SUPPORTED_P
#define TARGET_VECTOR_MODE_SUPPORTED_P f64_vector_mode_supported_p
#undef TARGET_VECTORIZE_GET_MASK_MODE
#define TARGET_VECTORIZE_GET_MASK_MODE f64_get_mask_mode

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
  if (TARGET_HARD_FLOAT && named && f64_vector_mode_p (mode))
    {
      if (info->fpr_offset < 8)
        {
          info->num_fprs = 1;
          return gen_rtx_REG (mode, fpr_base + info->fpr_offset);
        }
      /* FP regs exhausted: whole vector on the stack.  */
      info->stack_p = true;
      return NULL_RTX;
    }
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
  if (TARGET_HARD_FLOAT
      && ((GET_MODE_CLASS (mode) == MODE_FLOAT
           && GET_MODE_SIZE (mode) <= 8)
          || f64_vector_mode_p (mode)))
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
  if (f64_vector_mode_p (mode) || f64_mask_mode_p (mode)) return mode;
  if (type != NULL_TREE) return promote_mode (type, mode, punsignedp);
  int unsignedp = *punsignedp;
  scalar_mode smode = as_a <scalar_mode> (mode);
  PROMOTE_MODE (smode, unsignedp, type);
  *punsignedp = unsignedp;
  return smode;
}
static bool
f64_legitimate_constant_p (machine_mode, rtx x)
{
  /* const(symbol+offset) has no movdi alternative (S is a bare
     symbol): it must go through the constant pool.  Claiming it
     legitimate makes LRA loop reloading it (torture 20011019-1).  */
  return GET_CODE (x) != CONST;
}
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
/* GNU indirect functions: GAS accepts %gnu_indirect_function and
   BFD generates R_F64_IRELATIVE for defined ifunc PLT/GOT slots
   in shared, PIE and static links (31 Dec 2026).  The dynamic
   linker / static __rela_iplt processing is libc's part.  */
#undef TARGET_HAS_IFUNC_P
#define TARGET_HAS_IFUNC_P hook_bool_void_true
#undef TARGET_LEGITIMATE_CONSTANT_P
#define TARGET_LEGITIMATE_CONSTANT_P f64_legitimate_constant_p
#undef TARGET_ASM_ALIGNED_DI_OP
#define TARGET_ASM_ALIGNED_DI_OP "\t.8byte\t"

/* ---- Slice 7: 128-bit vector / mask expand helpers ----------------
   Vector values live in one v register (hard ABI only).  Mask
   values live in one k register, one bit per lane; k0 is the
   hardwired all-ones mask and is never allocated.  Masked vector
   ops are undisturbed, which the patterns model with a match_dup
   destination operand.  */
static machine_mode
f64_mask_mode_for (machine_mode mode)
{
  switch (mode)
    {
    case V16QImode: return V16BImode;
    case V8HImode: return V8BImode;
    case V4SImode: case V4SFmode: return V4BImode;
    case V2DImode: case V2DFmode: return V2BImode;
    default: gcc_unreachable ();
    }
}
static void
f64_emit_mov_vec (machine_mode mode, rtx dst, rtx src)
{
  switch (mode)
    {
    case V16QImode: emit_insn (gen_f64_movv16qi (dst, src)); break;
    case V8HImode: emit_insn (gen_f64_movv8hi (dst, src)); break;
    case V4SImode: emit_insn (gen_f64_movv4si (dst, src)); break;
    case V2DImode: emit_insn (gen_f64_movv2di (dst, src)); break;
    case V4SFmode: emit_insn (gen_f64_movv4sf (dst, src)); break;
    case V2DFmode: emit_insn (gen_f64_movv2df (dst, src)); break;
    default: gcc_unreachable ();
    }
}
static void
f64_emit_vsplat (machine_mode mode, rtx dst, HOST_WIDE_INT imm)
{
  rtx x = GEN_INT (imm);
  switch (mode)
    {
    case V16QImode: emit_insn (gen_f64_vsplatv16qi (dst, x)); break;
    case V8HImode: emit_insn (gen_f64_vsplatv8hi (dst, x)); break;
    case V4SImode: emit_insn (gen_f64_vsplatv4si (dst, x)); break;
    case V2DImode: emit_insn (gen_f64_vsplatv2di (dst, x)); break;
    default: gcc_unreachable ();
    }
}
static void
f64_emit_vbcast_gpr (machine_mode mode, rtx dst, rtx src)
{
  switch (mode)
    {
    case V16QImode: emit_insn (gen_f64_vbcast_gprv16qi (dst, src)); break;
    case V8HImode: emit_insn (gen_f64_vbcast_gprv8hi (dst, src)); break;
    case V4SImode: emit_insn (gen_f64_vbcast_gprv4si (dst, src)); break;
    case V2DImode: emit_insn (gen_f64_vbcast_gprv2di (dst, src)); break;
    default: gcc_unreachable ();
    }
}
static void
f64_emit_vbcast_fp (machine_mode mode, rtx dst, rtx src)
{
  if (mode == V4SFmode) emit_insn (gen_f64_vbcast_fpv4sf (dst, src));
  else emit_insn (gen_f64_vbcast_fpv2df (dst, src));
}
static void
f64_emit_vbcast_elem (machine_mode mode, rtx dst, rtx src, int idx)
{
  rtx x = GEN_INT (idx);
  switch (mode)
    {
    case V16QImode: emit_insn (gen_f64_vbcast_elemv16qi (dst, src, x)); break;
    case V8HImode: emit_insn (gen_f64_vbcast_elemv8hi (dst, src, x)); break;
    case V4SImode: emit_insn (gen_f64_vbcast_elemv4si (dst, src, x)); break;
    case V2DImode: emit_insn (gen_f64_vbcast_elemv2di (dst, src, x)); break;
    case V4SFmode: emit_insn (gen_f64_vbcast_elemv4sf (dst, src, x)); break;
    case V2DFmode: emit_insn (gen_f64_vbcast_elemv2df (dst, src, x)); break;
    default: gcc_unreachable ();
    }
}
static rtx
f64_mask_reg (machine_mode vmode)
{
  return gen_reg_rtx (f64_mask_mode_for (vmode));
}
static void
f64_emit_kmov_k_x (machine_mode mmode, rtx dst, rtx src)
{
  switch (mmode)
    {
    case V16BImode: emit_insn (gen_f64_kmov_k_xv16bi (dst, src)); break;
    case V8BImode: emit_insn (gen_f64_kmov_k_xv8bi (dst, src)); break;
    case V4BImode: emit_insn (gen_f64_kmov_k_xv4bi (dst, src)); break;
    case V2BImode: emit_insn (gen_f64_kmov_k_xv2bi (dst, src)); break;
    default: gcc_unreachable ();
    }
}
static void
f64_emit_kmov_x_k (machine_mode mmode, rtx dst, rtx src)
{
  switch (mmode)
    {
    case V16BImode: emit_insn (gen_f64_kmov_x_kv16bi (dst, src)); break;
    case V8BImode: emit_insn (gen_f64_kmov_x_kv8bi (dst, src)); break;
    case V4BImode: emit_insn (gen_f64_kmov_x_kv4bi (dst, src)); break;
    case V2BImode: emit_insn (gen_f64_kmov_x_kv2bi (dst, src)); break;
    default: gcc_unreachable ();
    }
}
/* Set mask register K to the single lane bit IDX.  */
static void
f64_emit_mask_bit (machine_mode vmode, rtx k, int idx)
{
  rtx bits = gen_reg_rtx (DImode);
  emit_insn (gen_movdi (bits, GEN_INT (1 << idx)));
  f64_emit_kmov_k_x (f64_mask_mode_for (vmode), k, bits);
}
/* Broadcast scalar SRC (already in a register of the inner mode)
   to every lane of DST.  */
static void
f64_emit_broadcast_reg (machine_mode mode, rtx dst, rtx src)
{
  if (GET_MODE_CLASS (mode) == MODE_VECTOR_FLOAT)
    f64_emit_vbcast_fp (mode, dst, src);
  else
    {
      rtx g = src;
      if (GET_MODE (g) != DImode)
        {
          g = gen_reg_rtx (DImode);
          emit_move_insn (g, gen_rtx_SIGN_EXTEND (DImode, src));
        }
      f64_emit_vbcast_gpr (mode, dst, g);
    }
}
void
f64_expand_vec_broadcast (machine_mode mode, rtx dst, rtx src)
{
  scalar_mode inner = GET_MODE_INNER (mode);
  if (!REG_P (src))
    src = force_reg (inner, src);
  f64_emit_broadcast_reg (mode, dst, src);
}
/* Materialise a constant vector into DST (a register).  */
static void
f64_emit_const_vector (machine_mode mode, rtx dst, rtx src)
{
  if (const_vec_duplicate_p (src))
    {
      rtx elt = CONST_VECTOR_ELT (src, 0);
      if (GET_MODE_CLASS (mode) == MODE_VECTOR_FLOAT)
        {
          scalar_mode inner = GET_MODE_INNER (mode);
          rtx s = gen_reg_rtx (inner);
          emit_move_insn (s, elt);
          f64_emit_vbcast_fp (mode, dst, s);
        }
      else if (CONST_INT_P (elt)
               && INTVAL (elt) >= -16 && INTVAL (elt) <= 15)
        f64_emit_vsplat (mode, dst, INTVAL (elt));
      else
        {
          rtx g = gen_reg_rtx (DImode);
          emit_move_insn (g, elt);
          f64_emit_vbcast_gpr (mode, dst, g);
        }
      return;
    }
  rtx mem = force_const_mem (mode, src);
  rtx addr = gen_reg_rtx (Pmode);
  emit_move_insn (addr, XEXP (mem, 0));
  f64_emit_mov_vec (mode, dst, gen_frame_mem (mode, addr));
}
void
f64_expand_mov_vector (machine_mode mode, rtx dst, rtx src)
{
  if (GET_CODE (src) == VEC_DUPLICATE)
    {
      /* e.g. CONST0_RTX of a vector mode is (vec_duplicate 0).  */
      rtx elt = XEXP (src, 0);
      rtx tmp = REG_P (dst) ? dst : gen_reg_rtx (mode);
      if (CONST_INT_P (elt) && INTVAL (elt) >= -16 && INTVAL (elt) <= 15
          && GET_MODE_CLASS (mode) != MODE_VECTOR_FLOAT)
        f64_emit_vsplat (mode, tmp, INTVAL (elt));
      else
        f64_expand_vec_broadcast (mode, tmp, elt);
      if (tmp != dst)
        f64_expand_mov_vector (mode, dst, tmp);
      return;
    }
  if (CONST_VECTOR_P (src))
    {
      if (REG_P (dst))
        f64_emit_const_vector (mode, dst, src);
      else
        {
          rtx tmp = gen_reg_rtx (mode);
          f64_emit_const_vector (mode, tmp, src);
          f64_expand_mov_vector (mode, dst, tmp);
        }
      return;
    }
  /* Unaligned memory: go through two DI halves.  Aligned memory
     and register moves are the single vld/vst/vand pattern.  */
  if (MEM_P (src) && MEM_ALIGN (src) < 128 && REG_P (dst))
    {
      rtx addr = force_reg (Pmode, XEXP (src, 0));
      rtx lo = gen_reg_rtx (DImode), hi = gen_reg_rtx (DImode);
      emit_move_insn (lo, gen_frame_mem (DImode, addr));
      emit_move_insn (hi, gen_frame_mem (DImode,
                                         plus_constant (Pmode, addr, 8)));
      f64_emit_vbcast_gpr (V2DImode, gen_rtx_SUBREG (V2DImode, dst, 0), lo);
      rtx k = f64_mask_reg (V2DImode);
      f64_emit_mask_bit (V2DImode, k, 1);
      emit_insn (gen_f64_vbcast_gpr_maskedv2di
                 (gen_rtx_SUBREG (V2DImode, dst, 0), hi, k));
      return;
    }
  if (MEM_P (dst) && MEM_ALIGN (dst) < 128 && REG_P (src))
    {
      rtx addr = force_reg (Pmode, XEXP (dst, 0));
      for (int i = 0; i < 2; i++)
        {
          rtx tmp = gen_reg_rtx (V2DImode);
          f64_emit_vbcast_elem (V2DImode, tmp,
                                gen_rtx_SUBREG (V2DImode, src, 0), i);
          rtx g = gen_reg_rtx (DImode);
          emit_move_insn (g, gen_rtx_SUBREG (DImode, tmp, 0));
          emit_move_insn (gen_frame_mem (DImode,
                                         plus_constant (Pmode, addr,
                                                        8 * i)), g);
        }
      return;
    }
  if (MEM_P (dst) && !REG_P (src))
    src = force_reg (mode, src);
  f64_emit_mov_vec (mode, dst, src);
}
void
f64_expand_mov_mask (machine_mode mode, rtx dst, rtx src)
{
  if (REG_P (dst) && REG_P (src))
    {
      /* kand dst, src, k0 (k0 is all-ones).  */
      rtx k0 = gen_rtx_REG (mode, 64);
      switch (mode)
        {
        case V16BImode: emit_insn (gen_andv16bi3 (dst, src, k0)); break;
        case V8BImode: emit_insn (gen_andv8bi3 (dst, src, k0)); break;
        case V4BImode: emit_insn (gen_andv4bi3 (dst, src, k0)); break;
        case V2BImode: emit_insn (gen_andv2bi3 (dst, src, k0)); break;
        default: gcc_unreachable ();
        }
      return;
    }
  if (REG_P (dst) && CONST_INT_P (src))
    {
      rtx g = gen_reg_rtx (DImode);
      emit_move_insn (g, src);
      f64_emit_kmov_k_x (mode, dst, g);
      return;
    }
  if (REG_P (dst) && MEM_P (src))
    {
      rtx g = gen_reg_rtx (DImode);
      rtx h = gen_reg_rtx (HImode);
      emit_move_insn (h, src);
      emit_move_insn (g, gen_rtx_ZERO_EXTEND (DImode, h));
      f64_emit_kmov_k_x (mode, dst, g);
      return;
    }
  if (MEM_P (dst) && REG_P (src))
    {
      rtx g = gen_reg_rtx (DImode);
      f64_emit_kmov_x_k (mode, g, src);
      rtx h = gen_reg_rtx (HImode);
      emit_move_insn (h, gen_rtx_SUBREG (HImode, g, 0));
      emit_move_insn (dst, h);
      return;
    }
  gcc_unreachable ();
}
/* Emit vcmp into a fresh mask register; returns it.  CODE is EQ or
   LT (signed/FP); other codes are reduced to these by the caller.  */
static rtx
f64_emit_vcmp (machine_mode mode, rtx_code code, rtx a, rtx b)
{
  rtx k = f64_mask_reg (mode);
  if (code == EQ)
    switch (mode)
      {
      case V16QImode: emit_insn (gen_f64_vcmp_eqv16qi (k, a, b)); break;
      case V8HImode: emit_insn (gen_f64_vcmp_eqv8hi (k, a, b)); break;
      case V4SImode: emit_insn (gen_f64_vcmp_eqv4si (k, a, b)); break;
      case V2DImode: emit_insn (gen_f64_vcmp_eqv2di (k, a, b)); break;
      case V4SFmode: emit_insn (gen_f64_vcmp_eqv4sf (k, a, b)); break;
      case V2DFmode: emit_insn (gen_f64_vcmp_eqv2df (k, a, b)); break;
      default: gcc_unreachable ();
      }
  else
    switch (mode)
      {
      case V16QImode: emit_insn (gen_f64_vcmp_ltv16qi (k, a, b)); break;
      case V8HImode: emit_insn (gen_f64_vcmp_ltv8hi (k, a, b)); break;
      case V4SImode: emit_insn (gen_f64_vcmp_ltv4si (k, a, b)); break;
      case V2DImode: emit_insn (gen_f64_vcmp_ltv2di (k, a, b)); break;
      case V4SFmode: emit_insn (gen_f64_vcmp_ltv4sf (k, a, b)); break;
      case V2DFmode: emit_insn (gen_f64_vcmp_ltv2df (k, a, b)); break;
      default: gcc_unreachable ();
      }
  return k;
}
static rtx
f64_emit_knot (machine_mode mmode, rtx src)
{
  rtx dst = gen_reg_rtx (mmode);
  switch (mmode)
    {
    case V16BImode: emit_insn (gen_f64_knotv16bi (dst, src)); break;
    case V8BImode: emit_insn (gen_f64_knotv8bi (dst, src)); break;
    case V4BImode: emit_insn (gen_f64_knotv4bi (dst, src)); break;
    case V2BImode: emit_insn (gen_f64_knotv2bi (dst, src)); break;
    default: gcc_unreachable ();
    }
  return dst;
}
/* Mask register for A CODE B (vector compare).  UNSIGNED_P applies
   to integer LT-family codes (bias by the sign bit).  */
static rtx
f64_vec_cmp_mask (machine_mode mode, rtx_code code, rtx a, rtx b,
                  bool unsigned_p)
{
  bool invert = false;
  if (GET_MODE_CLASS (mode) == MODE_VECTOR_FLOAT
      && (code == GE || code == LE))
    {
      /* NaN-correct: a>=b is (b<a)|(a==b); a<=b is (a<b)|(a==b).
         Inverting LT would give true for NaN.  */
      rtx klt = (code == GE) ? f64_emit_vcmp (mode, LT, b, a)
                             : f64_emit_vcmp (mode, LT, a, b);
      rtx keq = f64_emit_vcmp (mode, EQ, a, b);
      rtx k = gen_reg_rtx (f64_mask_mode_for (mode));
      switch (f64_mask_mode_for (mode))
        {
        case V4BImode: emit_insn (gen_iorv4bi3 (k, klt, keq)); break;
        case V2BImode: emit_insn (gen_iorv2bi3 (k, klt, keq)); break;
        default: gcc_unreachable ();
        }
      return k;
    }
  if (code == NE) { code = EQ; invert = true; }
  else if (code == GT || code == GTU) { std::swap (a, b); code = LT; }
  else if (code == GE || code == GEU) { code = LT; invert = true; }
  else if (code == LE || code == LEU)
    { std::swap (a, b); code = LT; invert = true; }
  else if (code == LTU) code = LT;
  if (unsigned_p && code == LT
      && GET_MODE_CLASS (mode) == MODE_VECTOR_INT)
    {
      /* a <u b  <=>  (a ^ signbit) <s (b ^ signbit).  */
      scalar_mode inner = GET_MODE_INNER (mode);
      HOST_WIDE_INT signbit = HOST_WIDE_INT_1
        << (GET_MODE_BITSIZE (inner) - 1);
      rtx bias = gen_reg_rtx (mode);
      f64_emit_const_vector (mode, bias,
                             gen_const_vec_duplicate (mode, GEN_INT (signbit)));
      rtx a2 = gen_reg_rtx (mode), b2 = gen_reg_rtx (mode);
      emit_insn (gen_xorv16qi3 (gen_rtx_SUBREG (V16QImode, a2, 0),
                                gen_rtx_SUBREG (V16QImode, a, 0),
                                gen_rtx_SUBREG (V16QImode, bias, 0)));
      emit_insn (gen_xorv16qi3 (gen_rtx_SUBREG (V16QImode, b2, 0),
                                gen_rtx_SUBREG (V16QImode, b, 0),
                                gen_rtx_SUBREG (V16QImode, bias, 0)));
      a = a2; b = b2;
    }
  rtx k = f64_emit_vcmp (mode, code, a, b);
  if (invert)
    k = f64_emit_knot (f64_mask_mode_for (mode), k);
  return k;
}
void
f64_expand_vec_cmp (machine_mode mode, rtx dst, rtx_code code,
                    rtx a, rtx b, bool unsigned_p)
{
  if (!REG_P (a)) a = force_reg (mode, a);
  if (!REG_P (b)) b = force_reg (mode, b);
  rtx k = f64_vec_cmp_mask (mode, code, a, b, unsigned_p);
  if (f64_mask_mode_p (GET_MODE (dst)))
    {
      f64_expand_mov_mask (GET_MODE (dst), dst, k);
      return;
    }
  /* Vector result: all-ones lanes where the compare held.  */
  if (GET_MODE_CLASS (mode) == MODE_VECTOR_FLOAT)
    {
      rtx s = gen_reg_rtx (GET_MODE_INNER (mode));
      emit_move_insn (s, CONST0_RTX (GET_MODE_INNER (mode)));
      f64_emit_vbcast_fp (mode, dst, s);
      rtx ones = gen_reg_rtx (mode);
      f64_emit_const_vector (mode, ones,
                             gen_const_vec_duplicate (mode, GEN_INT (-1)));
      switch (mode)
        {
        case V4SFmode:
          emit_insn (gen_f64_vand_maskedv4sf (dst, ones, k)); break;
        case V2DFmode:
          emit_insn (gen_f64_vand_maskedv2df (dst, ones, k)); break;
        default: gcc_unreachable ();
        }
    }
  else
    {
      f64_emit_vsplat (mode, dst, 0);
      switch (mode)
        {
        case V16QImode:
          emit_insn (gen_f64_vsplat_maskedv16qi (dst, GEN_INT (-1), k));
          break;
        case V8HImode:
          emit_insn (gen_f64_vsplat_maskedv8hi (dst, GEN_INT (-1), k));
          break;
        case V4SImode:
          emit_insn (gen_f64_vsplat_maskedv4si (dst, GEN_INT (-1), k));
          break;
        case V2DImode:
          emit_insn (gen_f64_vsplat_maskedv2di (dst, GEN_INT (-1), k));
          break;
        default: gcc_unreachable ();
        }
    }
}
void
f64_expand_vcond_mask (machine_mode mode, rtx dst, rtx a, rtx b, rtx mask)
{
  if (!REG_P (a)) a = force_reg (mode, a);
  if (!REG_P (b)) b = force_reg (mode, b);
  rtx k;
  if (f64_mask_mode_p (GET_MODE (mask)))
    k = mask;
  else
    {
      /* Mask vector of all-ones/zero lanes: k = (mask == -1).  */
      if (!REG_P (mask)) mask = force_reg (mode, mask);
      rtx ones = gen_reg_rtx (mode);
      f64_emit_const_vector (mode, ones,
                             gen_const_vec_duplicate (mode, GEN_INT (-1)));
      k = f64_emit_vcmp (mode, EQ, mask, ones);
    }
  f64_expand_mov_vector (mode, dst, b);
  switch (mode)
    {
    case V16QImode: emit_insn (gen_f64_vand_maskedv16qi (dst, a, k)); break;
    case V8HImode: emit_insn (gen_f64_vand_maskedv8hi (dst, a, k)); break;
    case V4SImode: emit_insn (gen_f64_vand_maskedv4si (dst, a, k)); break;
    case V2DImode: emit_insn (gen_f64_vand_maskedv2di (dst, a, k)); break;
    case V4SFmode: emit_insn (gen_f64_vand_maskedv4sf (dst, a, k)); break;
    case V2DFmode: emit_insn (gen_f64_vand_maskedv2df (dst, a, k)); break;
    default: gcc_unreachable ();
    }
}
void
f64_expand_vec_extract (machine_mode mode, rtx dst, rtx src, rtx idx)
{
  scalar_mode inner = GET_MODE_INNER (mode);
  if (!REG_P (src)) src = force_reg (mode, src);
  if (!CONST_INT_P (idx))
    {
      /* Variable index: store to a stack slot and load the lane.  */
      rtx slot = assign_stack_temp (mode, 16);
      f64_expand_mov_vector (mode, slot, src);
      rtx addr = force_reg (Pmode, XEXP (slot, 0));
      rtx off = gen_reg_rtx (DImode);
      emit_move_insn (off, gen_rtx_SIGN_EXTEND (DImode, idx));
      rtx scaled = gen_reg_rtx (DImode);
      emit_insn (gen_ashldi3 (scaled, off,
                              GEN_INT (exact_log2 (GET_MODE_SIZE (inner)))));
      rtx lane_addr = gen_reg_rtx (Pmode);
      emit_insn (gen_adddi3 (lane_addr, addr, scaled));
      emit_move_insn (dst, gen_frame_mem (inner, lane_addr));
      return;
    }
  rtx tmp = gen_reg_rtx (mode);
  f64_emit_vbcast_elem (mode, tmp, src, (int) INTVAL (idx));
  emit_move_insn (dst, gen_rtx_SUBREG (inner, tmp, 0));
}
void
f64_expand_vec_set (machine_mode mode, rtx dst, rtx src, rtx idx)
{
  scalar_mode inner = GET_MODE_INNER (mode);
  if (!CONST_INT_P (idx))
    {
      rtx slot = assign_stack_temp (mode, 16);
      f64_expand_mov_vector (mode, slot, dst);
      rtx addr = force_reg (Pmode, XEXP (slot, 0));
      rtx off = gen_reg_rtx (DImode);
      emit_move_insn (off, gen_rtx_SIGN_EXTEND (DImode, idx));
      rtx scaled = gen_reg_rtx (DImode);
      emit_insn (gen_ashldi3 (scaled, off,
                              GEN_INT (exact_log2 (GET_MODE_SIZE (inner)))));
      rtx lane_addr = gen_reg_rtx (Pmode);
      emit_insn (gen_adddi3 (lane_addr, addr, scaled));
      if (!REG_P (src)) src = force_reg (inner, src);
      emit_move_insn (gen_frame_mem (inner, lane_addr), src);
      f64_expand_mov_vector (mode, dst, slot);
      return;
    }
  rtx k = f64_mask_reg (mode);
  f64_emit_mask_bit (mode, k, (int) INTVAL (idx));
  if (!REG_P (src)) src = force_reg (inner, src);
  if (GET_MODE_CLASS (mode) == MODE_VECTOR_FLOAT)
    {
      if (mode == V4SFmode)
        emit_insn (gen_f64_vbcast_fp_maskedv4sf (dst, src, k));
      else
        emit_insn (gen_f64_vbcast_fp_maskedv2df (dst, src, k));
    }
  else
    {
      rtx g = src;
      if (GET_MODE (g) != DImode)
        {
          g = gen_reg_rtx (DImode);
          emit_move_insn (g, gen_rtx_SIGN_EXTEND (DImode, src));
        }
      switch (mode)
        {
        case V16QImode:
          emit_insn (gen_f64_vbcast_gpr_maskedv16qi (dst, g, k)); break;
        case V8HImode:
          emit_insn (gen_f64_vbcast_gpr_maskedv8hi (dst, g, k)); break;
        case V4SImode:
          emit_insn (gen_f64_vbcast_gpr_maskedv4si (dst, g, k)); break;
        case V2DImode:
          emit_insn (gen_f64_vbcast_gpr_maskedv2di (dst, g, k)); break;
        default: gcc_unreachable ();
        }
    }
}
void
f64_expand_vec_init (machine_mode mode, rtx dst, rtx vals)
{
  scalar_mode inner = GET_MODE_INNER (mode);
  int nunits = GET_MODE_NUNITS (mode);
  /* All-same or all-constant goes through the constant path.  */
  bool all_const = true;
  for (int i = 0; i < nunits; i++)
    if (!CONSTANT_P (XVECEXP (vals, 0, i))) all_const = false;
  if (all_const)
    {
      rtx cv = gen_rtx_CONST_VECTOR (mode, XVEC (vals, 0));
      f64_emit_const_vector (mode, dst, cv);
      return;
    }
  if (GET_MODE_CLASS (mode) == MODE_VECTOR_FLOAT)
    {
      rtx s = gen_reg_rtx (inner);
      emit_move_insn (s, CONST0_RTX (inner));
      f64_emit_vbcast_fp (mode, dst, s);
    }
  else
    f64_emit_vsplat (mode, dst, 0);
  for (int i = 0; i < nunits; i++)
    {
      rtx elt = XVECEXP (vals, 0, i);
      if (elt == CONST0_RTX (inner)) continue;
      f64_expand_vec_set (mode, dst, elt, GEN_INT (i));
    }
}
void
f64_expand_vec_perm (machine_mode mode, rtx dst, rtx a, rtx b, rtx sel)
{
  int nunits = GET_MODE_NUNITS (mode);
  if (!REG_P (a)) a = force_reg (mode, a);
  if (!REG_P (b)) b = force_reg (mode, b);
  if (GET_CODE (sel) != CONST_VECTOR)
    {
      /* Variable selector: stage a||b in a 32-byte stack slot and
         load each selected lane.  Selector lane i is extracted from
         the related-int-vector selector register.  */
      scalar_mode inner = GET_MODE_INNER (mode);
      machine_mode selmode = GET_MODE (sel);
      if (!REG_P (sel)) sel = force_reg (selmode, sel);
      rtx slot = assign_stack_temp (mode, 32);
      f64_expand_mov_vector (mode, slot, a);
      f64_expand_mov_vector (mode, adjust_address (slot, mode, 16), b);
      rtx base_addr = force_reg (Pmode, XEXP (slot, 0));
      rtx tmp = gen_reg_rtx (mode);
      f64_expand_mov_vector (mode, tmp, a);
      for (int i = 0; i < nunits; i++)
        {
          rtx selt = gen_reg_rtx (GET_MODE_INNER (selmode));
          f64_expand_vec_extract (selmode, selt, sel, GEN_INT (i));
          rtx off = gen_reg_rtx (DImode);
          emit_move_insn (off, gen_rtx_SIGN_EXTEND (DImode, selt));
          rtx scaled = gen_reg_rtx (DImode);
          emit_insn (gen_ashldi3
                     (scaled, off,
                      GEN_INT (exact_log2 (GET_MODE_SIZE (inner)))));
          rtx lane_addr = gen_reg_rtx (Pmode);
          emit_insn (gen_adddi3 (lane_addr, base_addr, scaled));
          rtx elt = gen_reg_rtx (inner);
          emit_move_insn (elt, gen_frame_mem (inner, lane_addr));
          f64_expand_vec_set (mode, tmp, elt, GEN_INT (i));
        }
      f64_expand_mov_vector (mode, dst, tmp);
      return;
    }
  /* Byte shuffle fast path: selector picks only from A.  */
  bool from_a = true;
  for (int i = 0; i < nunits; i++)
    if (INTVAL (CONST_VECTOR_ELT (sel, i)) >= nunits) from_a = false;
  if (from_a)
    {
      int lane_bytes = GET_MODE_SIZE (GET_MODE_INNER (mode));
      rtx idxv = gen_reg_rtx (V16QImode);
      rtvec v = rtvec_alloc (16);
      for (int byte = 0; byte < 16; byte++)
        {
          int lane = byte / lane_bytes;
          int within = byte % lane_bytes;
          int src_lane = (int) INTVAL (CONST_VECTOR_ELT (sel, lane));
          RTVEC_ELT (v, byte) = GEN_INT (src_lane * lane_bytes + within);
        }
      f64_emit_const_vector (V16QImode, idxv,
                             gen_rtx_CONST_VECTOR (V16QImode, v));
      emit_insn (gen_f64_vshufflev16qi
                 (gen_rtx_SUBREG (V16QImode, dst, 0),
                  gen_rtx_SUBREG (V16QImode, a, 0), idxv));
      return;
    }
  /* General two-vector permute via extract/insert.  */
  rtx tmp = gen_reg_rtx (mode);
  f64_expand_mov_vector (mode, tmp, a);
  for (int i = 0; i < nunits; i++)
    {
      int s = (int) INTVAL (CONST_VECTOR_ELT (sel, i));
      rtx src = s < nunits ? a : b;
      int lane = s % nunits;
      if (src == a && lane == i) continue;
      rtx elt = gen_reg_rtx (GET_MODE_INNER (mode));
      f64_expand_vec_extract (mode, elt, src, GEN_INT (lane));
      f64_expand_vec_set (mode, tmp, elt, GEN_INT (i));
    }
  f64_expand_mov_vector (mode, dst, tmp);
}
void
f64_expand_reduc (machine_mode mode, rtx dst, rtx src, rtx_code code)
{
  scalar_mode inner = GET_MODE_INNER (mode);
  int nunits = GET_MODE_NUNITS (mode);
  if (!REG_P (src)) src = force_reg (mode, src);
  rtx acc = gen_reg_rtx (inner);
  f64_expand_vec_extract (mode, acc, src, GEN_INT (0));
  for (int i = 1; i < nunits; i++)
    {
      rtx elt = gen_reg_rtx (inner);
      f64_expand_vec_extract (mode, elt, src, GEN_INT (i));
      optab op = code == PLUS ? add_optab
        : code == AND ? and_optab
        : code == IOR ? ior_optab
        : code == XOR ? xor_optab
        : code == SMIN ? smin_optab
        : code == SMAX ? smax_optab
        : code == UMIN ? umin_optab : umax_optab;
      acc = expand_binop (inner, op, acc, elt, NULL_RTX, 0,
                          OPTAB_LIB_WIDEN);
    }
  emit_move_insn (dst, acc);
}

void
f64_expand_vec_scalar_binop (machine_mode mode, rtx dst, rtx a, rtx b,
                             rtx_code code)
{
  /* No vector div/mod in the ISA: scalarise lane by lane.  */
  scalar_mode inner = GET_MODE_INNER (mode);
  int nunits = GET_MODE_NUNITS (mode);
  bool uns = (code == UDIV || code == UMOD);
  if (!REG_P (a)) a = force_reg (mode, a);
  if (!REG_P (b)) b = force_reg (mode, b);
  rtx tmp = gen_reg_rtx (mode);
  emit_move_insn (tmp, CONST0_RTX (mode));
  for (int i = 0; i < nunits; i++)
    {
      rtx ea = gen_reg_rtx (inner), eb = gen_reg_rtx (inner);
      f64_expand_vec_extract (mode, ea, a, GEN_INT (i));
      f64_expand_vec_extract (mode, eb, b, GEN_INT (i));
      machine_mode wmode = inner;
      rtx wa = ea, wb = eb;
      if (GET_MODE_CLASS (inner) == MODE_INT
          && GET_MODE_SIZE (inner) < 4)
        {
          wmode = SImode;
          wa = gen_reg_rtx (SImode); wb = gen_reg_rtx (SImode);
          emit_move_insn (wa, gen_rtx_fmt_e (uns ? ZERO_EXTEND : SIGN_EXTEND,
                                             SImode, ea));
          emit_move_insn (wb, gen_rtx_fmt_e (uns ? ZERO_EXTEND : SIGN_EXTEND,
                                             SImode, eb));
        }
      optab op = code == DIV ? sdiv_optab
        : code == MOD ? smod_optab
        : code == UDIV ? udiv_optab : umod_optab;
      rtx r = expand_binop (wmode, op, wa, wb, NULL_RTX, uns,
                            OPTAB_LIB_WIDEN);
      rtx elt = gen_reg_rtx (inner);
      if (wmode != inner)
        emit_move_insn (elt, gen_rtx_TRUNCATE (inner, r));
      else
        emit_move_insn (elt, r);
      f64_expand_vec_set (mode, tmp, elt, GEN_INT (i));
    }
  emit_move_insn (dst, tmp);
}

struct gcc_target targetm = TARGET_INITIALIZER;
#include "gt-f64.h"
