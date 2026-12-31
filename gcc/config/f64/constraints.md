/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
(define_register_constraint "f" "FP_REGS" "A vector/FP register.")
(define_register_constraint "k" "MASK_REGS" "A mask register.")
(define_constraint "I" "Signed 15-bit immediate."
  (and (match_code "const_int") (match_test "ival >= -16384 && ival <= 16383")))
(define_constraint "J" "Integer zero."
  (and (match_code "const_int") (match_test "ival == 0")))
(define_constraint "S" "A symbol reference."
  (match_code "symbol_ref,label_ref"))
(define_memory_constraint "A"
  "An address that is held in a general-purpose register (atomic operand)."
  (match_operand 0 "f64_atomic_memory_operand"))
