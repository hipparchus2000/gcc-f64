/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
(define_predicate "imm15_operand"
  (and (match_code "const_int")
       (match_test "INTVAL (op) >= -16384 && INTVAL (op) <= 16383")))
(define_predicate "reg_or_zero_operand"
  (ior (match_operand 0 "register_operand")
       (and (match_code "const_int") (match_test "INTVAL (op) == 0"))))
(define_predicate "call_insn_operand"
  (ior (match_code "symbol_ref,label_ref")
       (match_operand 0 "register_operand")))
(define_predicate "reg_or_imm15_operand"
  (ior (match_operand 0 "register_operand")
       (match_operand 0 "imm15_operand")))
(define_predicate "symbol_operand"
  (match_code "symbol_ref,label_ref"))
(define_predicate "f64_atomic_memory_operand"
  (and (match_operand 0 "memory_operand")
       (match_test "register_operand (XEXP (op, 0), Pmode)")))
