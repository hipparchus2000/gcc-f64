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
(define_mode_iterator VECI [V16QI V8HI V4SI V2DI])
(define_mode_iterator VECF [V4SF V2DF])
(define_mode_iterator VEC [V16QI V8HI V4SI V2DI V4SF V2DF])
(define_mode_attr vsuffix [(V16QI "i8") (V8HI "i16") (V4SI "i32")
                           (V2DI "i64") (V4SF "f32") (V2DF "f64")])
(define_mode_attr vscalar [(V16QI "QI") (V8HI "HI") (V4SI "SI")
                           (V2DI "DI") (V4SF "SF") (V2DF "DF")])
(define_mode_attr selmode [(V16QI "V16QI") (V8HI "V8HI") (V4SI "V4SI")
                           (V2DI "V2DI") (V4SF "V4SI") (V2DF "V2DI")])
(define_mode_attr maskname [(V16QI "v16bi") (V8HI "v8bi") (V4SI "v4bi")
                             (V2DI "v2bi") (V4SF "v4bi") (V2DF "v2bi")])
(define_mode_iterator VMASK [V16BI V8BI V4BI V2BI])
(define_mode_attr maskmode [(V16QI "V16BI") (V8HI "V8BI") (V4SI "V4BI")
                             (V2DI "V2BI") (V4SF "V4BI") (V2DF "V2BI")])
(define_mode_iterator AMO [SI DI])
(define_mode_attr amosuffix [(SI "w") (DI "d")])
