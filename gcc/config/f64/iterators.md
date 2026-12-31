/* F64 target definitions. Copyright (C) 2026 Free Software Foundation, Inc.
   This file is part of GCC. GCC is free software; you can redistribute
   it and/or modify it under the terms of the GNU General Public License
   as published by the Free Software Foundation; either version 3, or
   (at your option) any later version.  */
(define_mode_iterator GPR [QI HI SI DI])
(define_mode_attr load_insn [(QI "lb") (HI "lh") (SI "lw") (DI "ld")])
(define_mode_attr store_insn [(QI "sb") (HI "sh") (SI "sw") (DI "sd")])
(define_mode_iterator ANYF [SF DF])
(define_mode_attr fmt [(SF "s") (DF "d")])
