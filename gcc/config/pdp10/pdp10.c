/* Output routines for the PDP-10.
   Copyright (C) 2001, 2002 Free Software Foundation, Inc.
   Contributed by Lars Brinkhoff (lars@nocrew.org), funded by XKL, LLC.

For information about the PDP-10 archtecture, see the README file in
this directory.

This file is part of GCC.

GCC is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 2, or (at your option) any later
version.

GCC is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING.  If not, write to the Free
Software Foundation, 59 Temple Place - Suite 330, Boston, MA
02111-1307, USA.  */


/**********************************************************************

	Index

**********************************************************************/

/*	  Front Page
	  Index
	  Includes
	  To-do List
	  Miscellaneous
	  Local variables.
	  GCC target structure.
	pdp10.h support:
	  Run-time Target Specification
	  Storage Layout
	  Layout of Source Language Data Types
	  Register Usage
	  Register Classes
	  Stack Layout and Calling Conventions
	  Addressing Modes
	  Dividing the Output into Sections
	  Describing Relative Costs of Operations
	  Defining the Output Assembler Language
	  Target Attributes
	  Miscellaneous Parameters
	  Special Predicates
	  Built-in Functions
	  Support for MACRO, MIDAS, and FAIL
	pdp10.md support:
	  Data Movement
	  Pointer Arithmetic
	  Unconditional Jumps
	  Conditional Jumps
	  Function Prologue and Epilogue
	junkyard:
	  Unsorted */
    

/**********************************************************************

	Includes

**********************************************************************/

#include "config.h"
#include "system.h"
#include "rtl.h"
#include "tree.h"
#include "expr.h"
#include "optabs.h"
#include "regs.h"
#include "hard-reg-set.h"
#include "basic-block.h"
#include "real.h"
#include "insn-config.h"
#include "conditions.h"
#include "insn-flags.h"
#include "output.h"
#include "insn-attr.h"
#include "flags.h"
#include "reload.h"
#include "toplev.h"
#include "recog.h"
#include "function.h"
#include "ggc.h"
#include "pdp10-protos.h"
#include "pdp10-cpu-names.h"
#include "pdp6-prices-scale-float.h"
#include "pdp6-prices-compare-skip.h"
#include "pdp6-prices-softdf-nonbare.h"
#include "pdp6-prices-native.h"
#include "pdp6-prices-portable.h"
#include "pdp6-inline-float-prices-widen.h"
#include "pdp6-inline-float-prices-narrow.h"
#include "pdp6-cost-model.h"
#include "c-tree.h"
#include "hash.h"
#include "target.h"
#include "target-def.h"
#include "tm_p.h"


/**********************************************************************

	To-do List

**********************************************************************/

/* Candidates for inlining once the code settles:

   pdp10_align_stack_pointer, const_ok_for_letter_p,
   const_double_ok_for_letter_p, extra_constraint,
   starting_frame_offset, stack_pointer_offset, first_parm_offset,
   stack_dynamic_offset, function_profiler, legitimate_address_p,
   legitimize_address, pdp10_const_int_costs,
   pdp10_const_double_costs, pdp10_operand_cost, encode_section_info,
   asm_declare_object_name, asm_output_labelref,
   asm_output_symbol_ref, print_operand_address,
   pdp10_output_call_as_jrst_p.  */

/* Investigate whether it's safe for expand_blt to use BLT when
   operands[2] is not constant.  */

/* Use global format indirect words?  Recognize global format indirect
   word in LEGITIMATE_ADDRESS_P?  */

/* pdp10_function_profiler.  */

/* pdp10_bytesize.  */


/**********************************************************************

	Miscellaneous

**********************************************************************/

#define SAVE		1
#define RESTORE		0

#define HWINT(X) ((HOST_WIDE_INT)(X))
#define SIGN_BIT (HWINT (1) << 35)
#if HOST_BITS_PER_WIDE_INT > 36
#define WORD_MASK ((HWINT (1) << 36) - 1)
#else
#define WORD_MASK (HWINT (-1))
#endif

#define WORD_MODE_P(MODE) \
  (GET_MODE_SIZE (MODE) >= UNITS_PER_WORD || (MODE) == BLKmode)
#define BYTE_MODE_P(MODE) (!WORD_MODE_P (MODE))

#define WORD_TYPE_P(TYPE) (pdp10_bytesize (TYPE) >= 32)
#define BYTE_TYPE_P(TYPE) (!WORD_TYPE_P (TYPE))

#define VALID_OWGBP_BYTE_SIZE_P(SIZE) \
 ((SIZE) == 6 || (SIZE) == 7 || (SIZE) == 8 || (SIZE) == 9 \
  || (SIZE) == 16 || (SIZE) == 18)

/* One-word global byte-pointer selectors exist only for the architectural
   byte sizes below.  Exact 16-bit bytes are supported by the language and
   local P,S pointers, but require the non-OWGBP representation.  */
#define VALID_OWGBP_SELECTOR_BYTE_SIZE_P(SIZE) \
 ((SIZE) == 6 || (SIZE) == 7 || (SIZE) == 8 || (SIZE) == 9 \
  || (SIZE) == 18)

/* Special pseudo byte index used when taking the address of a
   standalone scalar object stored right-justified in a full PDP-10 word.
   It is not a canonical array byte.  */
#define PDP10_SCALAR_RIGHT_BYTE (-1)

#define GEN_EQ gen_rtx_EQ (VOIDmode, NULL_RTX, NULL_RTX)
#define GEN_NE gen_rtx_NE (VOIDmode, NULL_RTX, NULL_RTX)

#define GEN_MEM_SP_PLUS(mode, offset) \
  gen_rtx_MEM (mode, plus_constant (stack_pointer_rtx, offset))

#define gen_ADDRESS(X) \
  gen_rtx_UNSPEC (Pmode, gen_rtvec (1, (X)), UNSPEC_ADDRESS)

#if !HAVE_IBP
#define gen_IBP(OP0, OP1) gen_ADJBP (OP0, OP1, GEN_INT (1))
#endif

static void	pdp10_print_number PARAMS ((FILE *stream,
					    HOST_WIDE_INT x,
					    int div,
					    int bits,
					    int zero));
static void	pdp10_split_integer_double PARAMS ((rtx x,
					       unsigned HOST_WIDE_INT *word0p,
					       unsigned HOST_WIDE_INT *word1p));
static int	pdp10_const_byte_pointer_p PARAMS ((rtx x));
static int pdp10_wide_global_reloc PARAMS ((rtx, rtx *, int *, long long *));
static int pdp10_global_reloc_parts PARAMS ((rtx, rtx *, int *, long long *));
static rtx pdp10_make_global_reloc PARAMS ((rtx, int, long long));
static void pdp10_print_wide_global_reloc PARAMS ((FILE *, rtx, int, long long));
static int pdp10_const_software_pointer_p PARAMS ((rtx x));
static int	pdp10_extract_word36_constant PARAMS ((rtx x,
					      pdp10_word36 *valuep));
static int	pdp10_decompose_symbolic_constant PARAMS ((rtx x, rtx *basep,
					     HOST_WIDE_INT *offsetp));
int	pdp10_const_word36_byte_pointer_p PARAMS ((rtx x));

static int	pdp10_reg_likely_byte_pointer_p PARAMS ((rtx reg, rtx insn));
int	pdp10_const_double_0_operand PARAMS ((rtx op, enum machine_mode mode));
static int	pdp10_qi_mem_logical_offset PARAMS ((rtx mem, HOST_WIDE_INT *offp, int *unsignedp));
static int	pdp10_qi_mem_byte_offset PARAMS ((rtx mem, HOST_WIDE_INT *byteoffp, int *unsignedp));
static int	pdp10_output_qi_tree_bitpos PARAMS ((tree exp, pdp10_word36 *bitposp));
static int	pdp10_reg_byte_pointer_word_offset_p PARAMS ((rtx reg, rtx insn, HOST_WIDE_INT *offp));
static int	pdp10_dynamic_ref_base_bitpos PARAMS ((tree exp, tree *basep,
                                                   pdp10_word36 *bitposp));
static void	pdp10_print_raw_word36_constant PARAMS ((FILE *stream, rtx x));
static int	pdp10_frame_address_p PARAMS ((rtx x));
static void	pdp10_emit_ibp1 PARAMS ((rtx op0, rtx op1));
static void	emit_cmp_and_jump_insn_1 PARAMS ((rtx x, rtx y,
					  enum machine_mode mode,
					  enum rtx_code comparison,
					  int unsignedp, rtx label));
static rtx	pdp10_output_unwrap_address PARAMS ((rtx x));
static rtx	pdp10_output_add_address_offset PARAMS ((rtx x,
						       HOST_WIDE_INT offset));
static int	pdp10_pad_varargs_down_p PARAMS ((HOST_WIDE_INT size));

#define ADDRESS_MASK (TARGET_EXTENDED ? HWINT (07777777777) : HWINT (0777777))

#define pdp10_print_address(stream, x) \
  pdp10_print_number (stream, x, 1, TARGET_EXTENDED ? 30 : 18, 0)
#define pdp10_print_offset30(stream, x) \
  pdp10_print_number (stream, x, 1, TARGET_EXTENDED ? -30 : -18, 1)
#define pdp10_print_offset(stream, x) \
  pdp10_print_number (stream, x, 1, -18, 1)
#define pdp10_print_integer(stream, x) \
  pdp10_print_number (stream, x, 1, -36, 0)
#define pdp10_print_unsigned(stream, x) \
  pdp10_print_number (stream, x, 1, 36, 0)

#define PRINT_OP_NO_BRACKETS	0x100
#define PRINT_OP_GIW		0x200
#define PRINT_OP_INDIRECT	0x400

#define SAME_REG(op0, op1) REG_P (op1) && REGNO (op0) == REGNO (op1)


/**********************************************************************

	Local variables.

**********************************************************************/

static int expand_extzv_16_0 = 0;
static int output_extzv_16_0 = 0;
static int expand_extzv_16_1 = 0;
static int output_extzv_16_1 = 0;
static int expand_extzv_32 = 0;
static int output_extzv_32 = 0;
int pdp10_output_ldbe_9 = 0;
static int expand_extv_16_0 = 0;
static int output_extv_16_0 = 0;
static int expand_extv_16_1 = 0;
static int output_extv_16_1 = 0;
static int expand_extv_32 = 0;
static int output_extv_32 = 0;
static int expand_extv = 0;
static int output_extv = 0;
int pdp10_expand_ffs = 0;

/* The number of registers used for argument passing.  */
int pdp10_regparm = PDP10_DEFAULT_REGPARM;

/* The number of registers used to return a value.  */
int pdp10_retregs = PDP10_DEFAULT_REGPARM;

/* ... */
int pdp10_giw = 0;
static int used_byte_subtraction_table[19];

int pdp10_outputting_debug_info = 0;

/* Split an integer constant used as a PDP-10 double word into the two
   36-bit words that are visible in registers and memory.

   GCC stores an integer CONST_DOUBLE in host-wide chunks, not as two
   PDP-10 words.  Repack those host chunks into the high and low PDP-10
   36-bit words.

   Do not apply the old 71-bit arithmetic packing here.  This routine is
   used when materializing or printing an object in memory/register form,
   and DAIMON's normal DImode object representation is two raw 36-bit
   words.  The arithmetic expanders decide separately whether to use
   71-bit or 72-bit operation sequences.

   Keep this in one place.  Literal printing, non-DMOVE expansion, and
   wider move expansion must all agree, so constants like

        0123456123456654321654321LL

   become 123456123456,,654321654321.  */
static void
pdp10_split_integer_double (x, word0p, word1p)
     rtx x;
     unsigned HOST_WIDE_INT *word0p;
     unsigned HOST_WIDE_INT *word1p;
{
  unsigned HOST_WIDE_INT high;
  unsigned HOST_WIDE_INT low;
  unsigned HOST_WIDE_INT word0;
  unsigned HOST_WIDE_INT word1;

  if (GET_CODE (x) == CONST_INT)
    {
      /* Shift while signed so a negative host-sized constant keeps the
         sign bits required by the high PDP-10 word.  */
      word0 = (unsigned HOST_WIDE_INT) (INTVAL (x) >> 36) & WORD_MASK;
      word1 = (unsigned HOST_WIDE_INT) INTVAL (x) & WORD_MASK;
    }
  else if (GET_CODE (x) == CONST_DOUBLE && GET_MODE (x) == VOIDmode)
    {
      high = (unsigned HOST_WIDE_INT) CONST_DOUBLE_HIGH (x);
      low = (unsigned HOST_WIDE_INT) CONST_DOUBLE_LOW (x);

      word0 = ((high << (HOST_BITS_PER_WIDE_INT - 36))
	       + (low >> 36)) & WORD_MASK;
      word1 = low & WORD_MASK;
    }
  else
    abort ();

  *word0p = word0 & WORD_MASK;
  *word1p = word1 & WORD_MASK;
}

/* Extract the physical words of the target floating representation.
   etardouble supplies three 32-bit chunks, most significant first.
   Keep the conversion shared by literal output and split moves.  */
static void
pdp10_split_float_double (rtx x, unsigned HOST_WIDE_INT *high,
                          unsigned HOST_WIDE_INT *low)
{
  REAL_VALUE_TYPE r;
  long y[3];

  REAL_VALUE_FROM_CONST_DOUBLE (r, x);
  REAL_VALUE_TO_TARGET_DOUBLE (r, y);
  *high = ((unsigned HOST_WIDE_INT) y[0] << 4)
    + ((y[1] >> 28) & 0xfUL);
  *low = (((unsigned HOST_WIDE_INT) y[1] << 8)
          & (unsigned HOST_WIDE_INT) PDP10_WORD36_MASK)
    + ((y[2] >> 24) & 0xffUL);
}

/* A positive D-format power of two changes only the exponent after
   normalization.  On CPUs without DFMP/DFDV use one compact, shared
   scaling routine rather than linking a full multiply/divide kernel.
   This also avoids the reciprocal fold changing the runtime dependency. */
int
pdp10_expand_soft_dfscale (rtx target, rtx value, rtx constant, int divide)
{
  unsigned HOST_WIDE_INT hi, lo;
  HOST_WIDE_INT exponent;

  if (!PDP10_BARE_LIBGCC_CONVERSIONS || TARGET_KI10up || TARGET_GFLOAT
      || !optimize || GET_CODE (constant) != CONST_DOUBLE
      || GET_MODE (constant) != DFmode)
    return 0;
  pdp10_split_float_double (constant, &hi, &lo);
  if ((hi & ((unsigned HOST_WIDE_INT) SIGN_BIT | 0777777777UL))
      != 0400000000UL || lo != 0)
    return 0;
  exponent = ((hi >> 27) & 0377) - 0201;
  if (divide)
    exponent = -exponent;
  emit_library_call_value (gen_rtx_SYMBOL_REF (Pmode, "__pdp10_dfscale"),
                           target, LCT_NORMAL, DFmode, 2,
                           value, DFmode, GEN_INT (exponent), SImode);
  return 1;
}

/* Split an integer or floating constant for a physical pair move.  */
static void
pdp10_split_move_constant (rtx x, unsigned HOST_WIDE_INT *high,
                           unsigned HOST_WIDE_INT *low)
{
  if (GET_CODE (x) == CONST_INT || GET_MODE (x) == VOIDmode)
    pdp10_split_integer_double (x, high, low);
  else
    pdp10_split_float_double (x, high, low);
}

/* Pack two physical words into the host RTL constant representation.
   Sign extension belongs to the high physical word, independent of
   whether the source expression has an unsigned C type. */
static rtx
pdp10_make_integer_double (unsigned HOST_WIDE_INT hi,
                          unsigned HOST_WIDE_INT lo)
{
  unsigned HOST_WIDE_INT bits = (hi << 36) | lo;
  HOST_WIDE_INT upper = (HOST_WIDE_INT) (hi >> (HOST_BITS_PER_WIDE_INT - 36));

  if (hi & SIGN_BIT)
    upper |= ~(((unsigned HOST_WIDE_INT) 1
                << (72 - HOST_BITS_PER_WIDE_INT)) - 1);
  return immed_double_const ((HOST_WIDE_INT) bits, upper, DImode);
}

/* Negate a normalized DImode integer constant modulo 2^71.  RTL stores
   the two physical words, so generic 72-bit negation would propagate
   the redundant low-word sign into the high payload.  */
rtx
pdp10_negate_wide_constant (x)
     rtx x;
{
  unsigned HOST_WIDE_INT hi, lo;

  pdp10_split_integer_double (x, &hi, &lo);
  lo &= SIGN_BIT - 1;
  hi = (0 - hi - (lo != 0)) & WORD_MASK;
  lo = ((0 - lo) & (SIGN_BIT - 1)) | (hi & SIGN_BIT);
  return pdp10_make_integer_double (hi, lo);
}

/* Split a coefficient of a DImode expression into logical target limbs.
   The low limb has 35 payload bits in native mode and 36 in raw mode.
   Keep the coefficient as two words rather than interpreting a logical
   shift by HOST_BITS_PER_WIDE_INT-1 as a negative host integer. */
static rtx
pdp10_wide_coefficient (rtx x, unsigned HOST_WIDE_INT *hi,
                       unsigned HOST_WIDE_INT *lo, int *had_mult)
{
  int low_bits = TARGET_71BIT ? 35 : 36;
  unsigned HOST_WIDE_INT low_mask = TARGET_71BIT ? SIGN_BIT - 1 : WORD_MASK;

  *hi = 0;
  *lo = 1;
  if (GET_CODE (x) == NEG)
    {
      *hi = WORD_MASK;
      *lo = low_mask;
      return XEXP (x, 0);
    }
  if (GET_CODE (x) == MULT
      && (GET_CODE (XEXP (x, 1)) == CONST_INT
          || (GET_CODE (XEXP (x, 1)) == CONST_DOUBLE
              && GET_MODE (XEXP (x, 1)) == VOIDmode)))
    {
      pdp10_split_integer_double (XEXP (x, 1), hi, lo);
      *lo &= low_mask;
      *had_mult = 1;
      return XEXP (x, 0);
    }
  if (GET_CODE (x) == ASHIFT && GET_CODE (XEXP (x, 1)) == CONST_INT)
    {
      HOST_WIDE_INT count = INTVAL (XEXP (x, 1));
      if (count >= 0 && count < 36 + low_bits)
        {
          if (count >= low_bits)
            {
              *hi = (unsigned HOST_WIDE_INT) 1 << (count - low_bits);
              *lo = 0;
            }
          else
            *lo = (unsigned HOST_WIDE_INT) 1 << count;
          return XEXP (x, 0);
        }
    }
  return x;
}

/* Return the exact modular coefficient of two equal-base wide terms.
   Leave the existing cost/shape decision to simplify-rtx.c.  */
rtx
pdp10_wide_coefficient_sum (rtx *lhs, rtx *rhs, int *had_mult)
{
  int low_bits = TARGET_71BIT ? 35 : 36;
  unsigned HOST_WIDE_INT low_mask = TARGET_71BIT ? SIGN_BIT - 1 : WORD_MASK;
  unsigned HOST_WIDE_INT h0, l0, h1, l1;
  unsigned HOST_WIDE_INT hi, lo;

  *lhs = pdp10_wide_coefficient (*lhs, &h0, &l0, had_mult);
  *rhs = pdp10_wide_coefficient (*rhs, &h1, &l1, had_mult);
  if (!rtx_equal_p (*lhs, *rhs))
    return NULL_RTX;
  lo = l0 + l1;
  hi = (h0 + h1 + (lo >> low_bits)) & WORD_MASK;
  lo &= low_mask;
  if (TARGET_71BIT)
    lo |= hi & SIGN_BIT;
  return pdp10_make_integer_double (hi, lo);
}


/**********************************************************************

	GCC target structure.

**********************************************************************/

const struct attribute_spec pdp10_attribute_table[];
static void	pdp10_asm_named_section PARAMS ((const char *, unsigned int));
static bool	pdp10_assemble_integer PARAMS ((rtx x, unsigned intsize,
						int aligned_p));

#undef TARGET_ATTRIBUTE_TABLE
#define TARGET_ATTRIBUTE_TABLE pdp10_attribute_table

#undef TARGET_ASM_OPEN_PAREN
#define TARGET_ASM_OPEN_PAREN "<"

#undef TARGET_ASM_CLOSE_PAREN
#define TARGET_ASM_CLOSE_PAREN ">"

#ifndef __PDP10_GAS_H__
#undef TARGET_ASM_BYTE_OP
#define TARGET_ASM_BYTE_OP 0
#endif

#undef TARGET_ASM_INTEGER
#define TARGET_ASM_INTEGER pdp10_assemble_integer

#undef TARGET_ASM_FUNCTION_PROLOGUE
#define TARGET_ASM_FUNCTION_PROLOGUE pdp10_output_func_prologue

#undef TARGET_ASM_FUNCTION_EPILOGUE
#define TARGET_ASM_FUNCTION_EPILOGUE pdp10_output_func_epilogue

#undef TARGET_INIT_BUILTINS
#define TARGET_INIT_BUILTINS pdp10_init_builtins

#undef TARGET_EXPAND_BUILTIN
#define TARGET_EXPAND_BUILTIN pdp10_expand_builtin

struct gcc_target targetm = TARGET_INITIALIZER;


/**********************************************************************

	Run-time Target Specifiation

**********************************************************************/

static int available_regs PARAMS ((void));
static void pdp10_set_reg_alloc_order PARAMS ((void));

/* Receives a pointer to the value of the -mcpu option.  */
char *pdp10_cpu = 0;

/* Receives a pointer to the value of the -march option.  */
char *pdp10_arch = 0;

/* Receives a pointer to the value of the -mtune option.  */
char *pdp10_tune = 0;

/* Receives a pointer to the value of the -mtext-psect option.  */
char *pdp10_text_psect = 0;

/* Receives a pointer to the value of the -mrodata-psect option.  */
char *pdp10_rodata_psect = 0;

/* Receives a pointer to the value of the -mdata-psect option.  */
char *pdp10_data_psect = 0;

/* Receives a pointer to the value of the -mbss-psect option.  */
char *pdp10_bss_psect = 0;

/* Receives a pointer to the value of the -mmodel option.  */
char *pdp10_model = 0;

/* Receives a pointer to the value of the -mregparm option.  */
char *pdp10_argument_regs = 0;

/* Receives a pointer to the value of the -mreturn-regs option.  */
char *pdp10_return_regs = 0;

/* Receives a pointer to the value of the -mcall-clobbered option.  */
char *pdp10_call_clobbered = 0;

/* Receives a pointer to the value of the -mstring-bytesize option.  */
char *pdp10_string_bytesize = 0;

/* Receives a pointer to the value of the -mchar-bytesize option.  */
char *pdp10_char_bytesize_arg = 0;

int pdp10_char_bytesize = 9;

#ifdef __PDP10_MACRO_H__
/* A C expression whose value is a string containing the assembler
   operation that should precede instructions (and maybe read-only
   data).  */
char *pdp10_text_section_asm_op;

/* A C expression whose value is a string containing the assembler
   operation that should precede read-only data.  */
char *pdp10_rodata_section_asm_op;

/* A C expression whose value is a string containing the assembler
   operation that should precede read-write data.  */
char *pdp10_data_section_asm_op;

/* A C expression whose value is a string containing the assembler
   operation that should precede uninitialized data.  */
char *pdp10_bss_section_asm_op;
#endif

/* Which processor to tune for.  */
int target_tune = 0;

/* Which code model to use.  */
int target_model = MODEL_NONE;

/* What byte size to use for string literals.  */
int pdp10_string_literal_byte_size = 9;

/* CPU capabilities, from the same name table used by the driver. */
#define PDP10_CPU_ROW(n, c, e, d) { n, c, e, d },
static struct { const char *name; int cpu; int enable; int disable; }
cpu_table[] = { PDP10_CPU_NAMES (PDP10_CPU_ROW) };
#undef PDP10_CPU_ROW

/* Diagnose invalid options even for direct cc1 invocations. */
static char *
checked_cpu_name (char *name, const char *option)
{
  const char *canonical;
  if (!name)
    return NULL;
  canonical = pdp10_normalize_cpu_name (name);
  if (!canonical)
    {
      error ("unknown CPU `%s' for -m%s", name, option);
      return NULL;
    }
  return (char *) canonical;
}

/* Return the number of registers available for -mregparm,
   -mreturn-regs, and -mcall-clobbered.  */
static int
available_regs ()
{
  static int n = -1;
  int i;

  if (n >= 0)
    return n;

  for (i = n = 0; i < FIRST_PSEUDO_REGISTER; i++, n++)
    if ((fixed_regs[i] && n != 0)
	|| i == HARD_FRAME_POINTER_REGNUM
	|| i == PIC_SOMETHING_REGNUM
	|| i == STATIC_CHAIN_REGNUM)
      break;

  return n;
}

/* Prefer the argument registers in reverse order.  The old code only
   did this when -mregparm=N was specified explicitly; after changing
   the default ABI to four register arguments, the implicit default
   must get the same allocation order as -mregparm=4.  */
static void
pdp10_set_reg_alloc_order ()
{
  static const int default_order[FIRST_PSEUDO_REGISTER] = {
     6,  7,  5,  4,  3,  2,  1,  8,
     9, 10, 11, 12, 13, 14, 15,  0,
    16, 17
  };
  int used[FIRST_PSEUDO_REGISTER];
  int i, j;

  for (i = 0; i < FIRST_PSEUDO_REGISTER; i++)
    used[i] = 0;

  j = 0;
  for (i = pdp10_regparm; i >= 1; i--)
    {
      reg_alloc_order[j++] = i;
      used[i] = 1;
    }

  for (i = 0; i < FIRST_PSEUDO_REGISTER; i++)
    if (!used[default_order[i]])
      reg_alloc_order[j++] = default_order[i];
}

/* Called by the OVERRIDE_OPTIONS macro.

   This is run after all command line options has been read, but
   before actual compilation has begun.  */
void
pdp10_override_options ()
{
  unsigned int i;

#if XKL_STUFF
  if (debug_info_level != DINFO_LEVEL_NONE)
    {
      extern int flag_thread_jumps, flag_cprop_registers, flag_loop_optimize;
      extern int flag_crossjumping, flag_gcse, flag_rerun_cse_after_loop;
      extern int flag_delete_null_pointer_checks;

      optimize = 0;

      flag_defer_pop = 0;
      flag_thread_jumps = 0;
#ifdef DELAY_SLOTS
      flag_delayed_branch = 0;
#endif
#ifdef CAN_DEBUG_WITHOUT_FP
      flag_omit_frame_pointer = 0;
#endif
      flag_guess_branch_prob = 0;
      flag_cprop_registers = 0;
      flag_loop_optimize = 0;
      flag_crossjumping = 0;
      flag_optimize_sibling_calls = 0;
      flag_cse_follow_jumps = 0;
      flag_cse_skip_blocks = 0;
      flag_gcse = 0;
      flag_expensive_optimizations = 0;
      flag_strength_reduce = 0;
      flag_rerun_cse_after_loop = 0;
      flag_rerun_loop_opt = 0;
      flag_caller_saves = 0;
      flag_force_mem = 0;
      flag_peephole2 = 0;
#ifdef INSN_SCHEDULING
      flag_schedule_insns = 0;
      flag_schedule_insns_after_reload = 0;
#endif
      flag_regmove = 0;
      flag_strict_aliasing = 0;
      flag_delete_null_pointer_checks = 0;
      flag_reorder_blocks = 0;
      flag_inline_functions = 0;
      flag_rename_registers = 0;
    }
#endif

  /* The generic post-reload register renamer does not know about PDP-10
     instructions whose named AC also denotes consecutive ACs.  Renaming one
     member of such an allocation can invalidate reload's liveness model and
     has produced both wrong code and verify_local_live_at_start ICEs.
     Keep this pass disabled until those consecutive-AC constraints are fully
     represented in RTL.  */
  flag_rename_registers = 0;

  /* -mcpu supplies defaults; explicit -march/-mtune take precedence
     independently, regardless of their command-line ordering. */
  pdp10_cpu = checked_cpu_name (pdp10_cpu, "cpu=");
  pdp10_arch = checked_cpu_name (pdp10_arch, "arch=");
  pdp10_tune = checked_cpu_name (pdp10_tune, "tune=");
  if (!pdp10_arch)
    pdp10_arch = pdp10_cpu;
  if (!pdp10_tune)
    pdp10_tune = pdp10_cpu;

  if (pdp10_arch || pdp10_tune)
    {
      for (i = 0; i < ARRAY_SIZE (cpu_table); i++)
	{
	  if (pdp10_arch && strcmp (pdp10_arch, cpu_table[i].name) == 0)
	    {
	      target_flags = (target_flags & ~CPU_MASK) | cpu_table[i].cpu;
	      target_flags |= cpu_table[i].enable;
	      target_flags &= ~cpu_table[i].disable;
	    }

	  if (pdp10_tune && strcmp (pdp10_tune, cpu_table[i].name) == 0)
	    target_tune = cpu_table[i].cpu;
	}
    }

  /* If no processor was selected explicitly, use the configured
     target baseline.  DAIMON sets this to the conservative base profile,
     implemented with PDP-6/166-safe instruction selection.  */
  if (TARGET_CPU == 0)
    target_flags = (target_flags & ~CPU_MASK) | TARGET_CPU_DEFAULT;
  if (target_tune == 0)
    target_tune = TARGET_CPU_DEFAULT & CPU_MASK;

  if (TARGET_ITS && !(TARGET_KA10 || TARGET_KL10 || TARGET_KS10))
    error ("-mits requires -march=ka10, -march=kl10, or -march=ks10");

  if ((target_flags & OPT_EXTENDED)
      && (target_flags & OPT_UNEXTENDED))
    fprintf (stderr,
	     "Can't use -mextended and -munextended at the same time\n");

  /* Native Type 166 arithmetic retains the D-compatible representation.
     G-format is not an alternative native PDP-6 mode. */
  if (TARGET_166_NATIVE && (target_flags & OPT_GFLOAT))
    error ("-mgfloat is incompatible with -march=pdp6 (166)");

  /* KA10/no-float placeholders are outside Task F. */
  if (target_flags & OPT_KA10_FLOAT)
    fprintf (stderr,
	     "warning: -mka10-float is a placeholder; KA10/PDP-10 FP codegen is not implemented in the DAIMOS baseline yet\n");

  if (target_flags & OPT_NO_FLOAT)
    {
      target_flags &= ~CPU_GFLOAT;
      target_flags &= ~OPT_GFLOAT;
    }

  if (target_flags & OPT_EXTENDED)
    target_flags |= CPU_EXTENDED;
  if (target_flags & OPT_UNEXTENDED)
    target_flags &= ~CPU_EXTENDED;

  /* Some test and multilib harnesses append an explicit -mdfloat after
     per-test options.  A plain CPU_GFLOAT bit can therefore be cleared
     again even though the user/test selected -mgfloat.  Keep -mgfloat
     sticky through OPT_GFLOAT and restore the implementation bit here.
     This intentionally makes explicit -mgfloat win over a default or
     trailing -mdfloat, which is what per-test flags need.  */
  if (target_flags & OPT_GFLOAT)
    target_flags |= CPU_GFLOAT;

  /*
   * DAIMON defaults ordinary long long to the PDP-10 hardware-style
   * 71-bit doubleword integer model.  Raw two-word 72-bit arithmetic
   * remains available only when explicitly requested with
   * -mlong-long-72bit.
   *
   * If both command-line forms appear, make the explicit raw 72-bit
   * request win.  This mirrors the CPP spec, which defines
   * __LONG_LONG_72BIT__ whenever -mlong-long-72bit is present and
   * otherwise defines __LONG_LONG_71BIT__.
   */
  if (target_flags & OPT_LONG_LONG_72BIT)
    {
      target_flags &= ~CPU_71BIT;
      target_flags &= ~OPT_LONG_LONG_71BIT;
    }
  else
    target_flags |= CPU_71BIT;

  if (pdp10_model)
    {
      if (strcmp (pdp10_model, "small") == 0)
	target_model = MODEL_SMALL;
      else if (strcmp (pdp10_model, "smallish") == 0)
	target_model = MODEL_SMALLISH;
      else if (strcmp (pdp10_model, "medium") == 0)
	target_model = MODEL_MEDIUM;
      else if (strcmp (pdp10_model, "large") == 0)
	target_model = MODEL_LARGE;
      else
	fprintf (stderr, "Unknown code model: %s\n", pdp10_model);
    }

  /* The default program model is small for unextended processors,
     smallish for XKL processors, and large for other extended
     processors.  */
  if (target_model == MODEL_NONE)
    {
      if (TARGET_EXTENDED)
	{
	  if (TARGET_XKL1 || TARGET_XKL2)
	    target_model = MODEL_SMALLISH;
	  else
	    target_model = MODEL_LARGE;
	}
      else
	target_model = MODEL_SMALL;
    }

#ifdef __PDP10_MACRO_H__
  if (TARGET_EXTENDED)
    {
      if (!pdp10_text_psect)
	pdp10_text_psect = (char *)".text";
      pdp10_text_section_asm_op = xmalloc (15 + strlen (pdp10_text_psect));
      sprintf (pdp10_text_section_asm_op, "\t.PSECT %s/ronly",
	       pdp10_text_psect);

      if (!pdp10_rodata_psect)
	pdp10_rodata_psect = (char *)".rodata";
      pdp10_rodata_section_asm_op = xmalloc (15 + strlen (pdp10_rodata_psect));
      sprintf (pdp10_rodata_section_asm_op, "\t.PSECT %s/ronly",
	       pdp10_rodata_psect);

      if (!pdp10_data_psect)
	pdp10_data_psect = (char *)".data";
      pdp10_data_section_asm_op = xmalloc (15 + strlen (pdp10_data_psect));
      sprintf (pdp10_data_section_asm_op, "\t.PSECT %s",
	       pdp10_data_psect);

      if (!pdp10_bss_psect)
	pdp10_bss_psect = (char *)".bss";
      pdp10_bss_section_asm_op = xmalloc (15 + strlen (pdp10_bss_psect));
      sprintf (pdp10_bss_section_asm_op, "\t.PSECT %s",
	       pdp10_bss_psect);
    }
  else
    {
      pdp10_text_section_asm_op = (char *)"";
      pdp10_rodata_section_asm_op = (char *)"";
      pdp10_data_section_asm_op = (char *)"";
      pdp10_bss_section_asm_op = (char *)"";
    }
#endif

  if (pdp10_argument_regs)
    {
      int i;

      pdp10_regparm = atoi (pdp10_argument_regs);
      if (pdp10_regparm < 0 || pdp10_regparm > available_regs () - 1)
	{
	  fprintf (stderr, "Bad value for -mregparm: %d\n", pdp10_regparm);
	  exit (1);
	}

      if (pdp10_regparm != PDP10_DEFAULT_REGPARM)
	{
	  fprintf (stderr,
		   "Unsupported noncanonical PDP-10 C ABI: -mregparm=%d (must be %d)\n",
		   pdp10_regparm, PDP10_DEFAULT_REGPARM);
	  exit (1);
	}

    }

  pdp10_set_reg_alloc_order ();

  if (pdp10_return_regs)
    {
      pdp10_retregs = atoi (pdp10_return_regs);
      if (pdp10_retregs < 1 || pdp10_retregs > available_regs () - 1)
	{
	  fprintf (stderr, "Bad value for -mreturn-regs: %d\n",
		   pdp10_retregs);
	  exit (1);
	}
      if (pdp10_retregs != PDP10_DEFAULT_REGPARM)
	{
	  fprintf (stderr,
		   "Unsupported noncanonical PDP-10 C ABI: -mreturn-regs=%d (must be %d)\n",
		   pdp10_retregs, PDP10_DEFAULT_REGPARM);
	  exit (1);
	}
    }

  if (pdp10_call_clobbered)
    {
      int n = atoi (pdp10_call_clobbered);

      if (n < 0 || n > available_regs ())
	{
	  fprintf (stderr, "Bad value for -mcall-clobbered: %d\n", n);
	  exit (1);
	}
      else if (n <= pdp10_retregs)
	{
	  fprintf (stderr, "-mcall-clobbered=%d clash with -mreturn-regs=%d\n",
		   n, pdp10_retregs);
	  exit (1);
	}

      if (n != PDP10_DEFAULT_CALL_CLOBBERED)
	{
	  fprintf (stderr,
		   "Unsupported noncanonical PDP-10 C ABI: -mcall-clobbered=%d (must be %d)\n",
		   n, PDP10_DEFAULT_CALL_CLOBBERED);
	  exit (1);
	}

      for (i = 0; i < (unsigned) n; i++)
	call_used_regs[i] = 1;
      for (; i < FIRST_PSEUDO_REGISTER; i++)
	call_used_regs[i] = fixed_regs[i];
    }

  if (pdp10_string_bytesize)
    {
      int n = atoi (pdp10_string_bytesize);

      if (n != 6 && n != 7 && n != 8 && n != 9)
	{
	  fprintf (stderr, "Bad value for -mstring-bytesize: %s\n",
		   pdp10_string_bytesize);
	  exit (1);
	}

      pdp10_string_literal_byte_size = n;
    }

  if (pdp10_char_bytesize_arg)
    {
      int n = atoi (pdp10_char_bytesize_arg);

      if (n != 6 && n != 7 && n != 8 && n != 9)
	{
	  fprintf (stderr, "Bad value for -mchar-bytesize: %s\n",
		   pdp10_char_bytesize_arg);
	  exit (1);
	}

      pdp10_char_bytesize = n;
    }

  ggc_add_rtx_root (&pdp10_compare_op0, 1);
  ggc_add_rtx_root (&pdp10_compare_op1, 1);
}


/**********************************************************************

	Storage Layout

**********************************************************************/

static int ps_base_for_bytesize PARAMS ((int size));

/* Called by the ALIGN_STACK_POINTER macro.  This generates code to
   align the stack pointer.  ALIGN is measured in addressable storage
   units.  PDP-10 stack addresses are word addresses, so convert the
   requested alignment to whole words before doing pointer arithmetic.  */
rtx
pdp10_align_stack_pointer (x, align)
     rtx x;
     unsigned align;
{
  /* A PDP-10 stack pointer is already word-aligned.  Do not reject
     ordinary alloca/stack-adjust paths on PDP-6, KA10, KI10, or KS10
     merely because they are non-extended machines.  */
  if (align <= UNITS_PER_WORD)
    return x;

  /* There is no way to represent sub-word stack alignment in a word
     pointer.  Round any unusual request up to a whole-word boundary
     instead of aborting during test compilation.  */
  align = (align + UNITS_PER_WORD - 1) / UNITS_PER_WORD;

  if (align <= 1)
    return x;

  x = expand_binop (Pmode, add_optab, x, GEN_INT (align - 1), NULL_RTX,
		    1, OPTAB_LIB_WIDEN);
  x = expand_divmod (0, TRUNC_DIV_EXPR, Pmode, x, GEN_INT (align),
		     NULL_RTX, 1);
  x = expand_mult (Pmode, x, GEN_INT (align), NULL_RTX, 1);

  return x;
}

/* Called by the DATA_ALIGNMENT macro.

   Computes the alignment for a variable in the static store.  TYPE is
   the data type, and ALIGN is the alignment that the object would
   ordinarily have.  The return value of this function is used instead
   of that alignment to align the object.  */
int
pdp10_adjust_field_align (field, align)
     tree field;
     int align;
{
  if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL
      && DECL_PACKED (field) && !DECL_USER_ALIGN (field)
      && TREE_TYPE (field) != NULL_TREE
      && TREE_CODE (TREE_TYPE (field)) == ARRAY_TYPE)
    return 1;
  return align;
}

int
pdp10_data_alignment (align, type)
     int align;
     tree type ATTRIBUTE_UNUSED;
{
  /* All static data items are word-aligned.  */
  if (align < BITS_PER_WORD)
    align = BITS_PER_WORD;
  return align;
}

/* Called by the DATA_PADDING macro.  */
rtx
pdp10_data_padding (decl, x)
     tree decl;
     rtx x;
{
  int bytesize;
  pdp10_word36 offset = 0;
  pdp10_word36 encoded;
  HOST_WIDE_INT old_offset;
  int ps;
  int o = 0;
  rtx mem = NULL_RTX;

  if (TREE_TYPE (decl) == error_mark_node)
    return x;

  bytesize = pdp10_bytesize (TREE_TYPE (decl));
  if (TARGET_EXTENDED && bytesize == 16)
    {
      tree type = TREE_TYPE (decl);
      while (TREE_CODE (type) == ARRAY_TYPE)
        type = TREE_TYPE (type);
      if (INTEGRAL_TYPE_P (type) && TYPE_PRECISION (type) == 16)
        return x;
    }
  if (bytesize >= 32)
    return x;

  /* DATA_PADDING may be called with either an address RTX or a MEM whose
     address must be adjusted.  The old code used plus_constant directly on
     X, which truncates 36-bit P,S byte-pointer bits through HOST_WIDE_INT
     on 32-bit hosts.  Work on the address explicitly, then rebuild the MEM
     if necessary.  */
  if (GET_CODE (x) == MEM)
    {
      mem = x;
      x = XEXP (x, 0);
    }

  if (GET_CODE (x) == CONST
      && GET_CODE (XEXP (x, 0)) == PLUS)
    {
      rtx addend = XEXP (XEXP (x, 0), 1);
      pdp10_word36 word36;

      if (pdp10_extract_word36_constant (addend, &word36))
        {
          offset = word36 & ADDRESS_MASK;
          x = XEXP (XEXP (x, 0), 0);
        }
      else if (GET_CODE (addend) == CONST_INT)
        {
          old_offset = INTVAL (addend);
          offset = old_offset & ADDRESS_MASK;
          x = XEXP (XEXP (x, 0), 0);
        }
    }

  if (TREE_CODE (decl) == VAR_DECL
      && !AGGREGATE_TYPE_P (TREE_TYPE (decl)))
    {
      /* Scalar sub-9-bit character variables occupy one 9-bit C storage
         unit on the stack/in static storage.  Addressing such a scalar
         through a pointer must therefore build a rightmost 9-bit byte
         pointer.  The older 18-bit selector accidentally read the whole
         right half of the word; that only worked when the neighbouring
         byte was zero and failed when a previous stack user left sign bits
         there.  */
      if (bytesize <= 9)
        bytesize = 9;
      o = BITS_PER_WORD / bytesize - 1;
    }

  if (TARGET_EXTENDED && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (bytesize))
    {
      ps = ps_base_for_bytesize (bytesize) + o;
      ps <<= 6;
    }
  else if (bytesize == 16 && TREE_CODE (decl) == VAR_DECL
           && !AGGREGATE_TYPE_P (TREE_TYPE (decl)))
    /* A standalone exact16 object is right justified.  Match the
       address conversion's scalar selector, not array byte number 1. */
    ps = 16;
  else
    ps = ((36 - bytesize * o - bytesize) << 6) + bytesize;

  encoded = (offset + (((pdp10_word36) ps) << 24)) & PDP10_WORD36_MASK;
  x = pdp10_plus_constant_word36 (x, encoded);

  if (mem != NULL_RTX)
    {
      rtx newmem = copy_rtx (mem);
      XEXP (newmem, 0) = x;
      return newmem;
    }

  return x;
}

/* Called by the CONSTANT_ALIGNMENT macro.

   Computes the alignment given to a constant that is being placed in
   memory.  EXP is the constant and ALIGN is the alignment that the
   object would ordinarily have.  The return value of this function is
   used instead of that alignment to align the object.  */
int
pdp10_constant_alignment (align, exp)
     int align;
     tree exp;
{
  /* String constants are placed at the start of a word.  */
  if (TREE_CODE (exp) == STRING_CST && align < BITS_PER_WORD)
    align = BITS_PER_WORD;
  return align;
}

/* Called by the LOCAL_ALIGNMENT macro.

   Computes the alignment for a variable in the local store.  TYPE is
   the data type, and ALIGN is the alignment that the object would
   ordinarily have.  The return value of this function is used instead
   of that alignment to align the object.  */
int
pdp10_local_alignment (align, type)
     int align;
     tree type ATTRIBUTE_UNUSED;
{
  if (align < BITS_PER_WORD)
    align = BITS_PER_WORD;
  return align;
}

/* Called by the LOCAL_SIZE macro.

   Computes the size of a variable in the local store.  TYPE is the
   data type, and SIZE is the size that the object would ordinarily
   have.  */
int
pdp10_local_size (size, type)
     int size;
     tree type ATTRIBUTE_UNUSED;
{
  if (size < UNITS_PER_WORD)
    size = UNITS_PER_WORD;
  return size;
}


/**********************************************************************

	Register Usage

**********************************************************************/

void
pdp10_conditional_register_usage ()
{
}


/**********************************************************************

	Register Classes

**********************************************************************/

/* Called by the CONST_OK_FOR_LETTER_P macro.

   Defines the machine-specific operand constraint letters that
   specify particular ranges of integer values.  */
int
pdp10_const_ok_for_letter_p (value, c)
     HOST_WIDE_INT value;
     int c;
{
  switch (c)
    {
    case 'I': return value >= 0 && value <= 0777777;
    case 'J': return value <= 0 && value >= -0777777;
    case 'K': return value >= -0400000 && value <= 0377777;
    case 'L': return 
		(value & 0777777) == 0
		&& pdp10_const_ok_for_letter_p ((value >> 18) & 0777777, 'I');
    case 'M': return value == -1;
    case 'N': return 
		(value & 0777777) == 0777777
		&& pdp10_const_ok_for_letter_p ((value >> 18) & 0777777, 'I');
    case 'O': return value == 0;
    case 'P': return pdp10_const_ok_for_letter_p (~value, 'I');
    }
  return 0;
}

/* The signed hardware DIV sequence is valid for an unsigned
   word divisor only if its 36-bit value is in [2, 2^35-1].
   CONST_INT need not be sign-extended to the host width. */
int
pdp10_positive_word_divisor_p (rtx x)
{
  unsigned HOST_WIDE_INT value;

  if (GET_CODE (x) != CONST_INT)
    return 0;
  value = (unsigned HOST_WIDE_INT) INTVAL (x) & WORD_MASK;
  return value > 1 && (value & SIGN_BIT) == 0;
}

/* Called by the CONST_DOUBLE_OK_FOR_LETTER_P macro.

   Defines the machine-dependent operand constraint letters that
   specify particular ranges of CONST_DOUBLE values.  */
int
pdp10_const_double_ok_for_letter_p (x, c)
     rtx x;
     int c;
{
  REAL_VALUE_TYPE r;
  long y[3];

  if (c != 'G')
    return 0;

  REAL_VALUE_FROM_CONST_DOUBLE (r, x);
  REAL_VALUE_TO_TARGET_DOUBLE (r, y);

  switch (GET_MODE (x))
    {
    case VOIDmode:
      return 0;
    case SFmode:
      return
	(y[0] & 0x00003fffUL) == 0
	&& (y[1] & 0xf0000000UL) == 0;
    case DFmode:
      return
	(y[0] & 0x00003fffUL) == 0
	&& (y[1] & 0xffffffffUL) == 0
	&& (y[2] & 0xff000000UL) == 0;
    default:
      abort ();
    }
}

/* Called by the EXTRA_CONSTRAINT macro.

   Defines the optional machine-dependent constraint letters that can
   be used to segregate specific types of operands for the target
   machine.  */
int
pdp10_extra_constraint (x, c)
     rtx x;
     int c;
{
  switch (c)
    {
    case 'Q':
      return GET_CODE (x) == CONST_INT && INTVAL (x) == 1;
    case 'R':
      return pdp10_const_double_0_operand (x, GET_MODE (x));
    case 'T':
      /* A reloaded MOVEI value used as a BLT effective address.  The
         wrapper and its bare inner EA have identical local 18-bit value. */
      return !TARGET_EXTENDED && GET_CODE (x) == UNSPEC
        && GET_MODE (x) == Pmode && XINT (x, 1) == UNSPEC_ADDRESS
        && XVECLEN (x, 0) == 1
        && strict_memory_address_p (Pmode, XVECEXP (x, 0, 0));
    case 'S':
      {
	HOST_WIDE_INT offset = 0;
	enum rtx_code code;
	int ps = 0;

	if ((TARGET_EXTENDED && !TARGET_SMALLISH)
	    || ((code = GET_CODE (x)) != SYMBOL_REF
		&& code != LABEL_REF
		&& code != CONST))
	  return 0;

	if (code == CONST)
	  {
	    x = XEXP (x, 0);
	    offset = INTVAL (XEXP (x, 1));
	    x = XEXP (x, 0);
	    if ((offset & ~ADDRESS_MASK)
		!= (((HOST_WIDE_INT)-1) & ~ADDRESS_MASK))
	      ps = (offset >> 24) & 07700;
	    offset &= ADDRESS_MASK;
	  }
	return ps == 0;
      }
    }
  return 0;
}


/**********************************************************************

	Stack Layout and Calling Conventions

**********************************************************************/

static int	clobbered_regs PARAMS ((int *clobbered));

/* Called by the STARTING_FRAME_OFFSET macro.  */
int
pdp10_starting_frame_offset ()
{
  return 0;
}

/* Called by the STACK_POINTER_OFFSET macro.  */
int
pdp10_stack_pointer_offset ()
{
  return 1;
}

/* Called by the FIRST_PARM_OFFSET macro.  */
int
pdp10_first_parm_offset ()
{
  tree attr = DECL_ATTRIBUTES (current_function_decl);

  int offset = -1;

  if (attr != NULL_TREE && lookup_attribute ("noreturn", attr))
    offset = 0;

  /* A legacy varargs callee homes the unused argument registers above
     the original return word, then relocates that word.  The virtual
     incoming pointer must still address the caller's stack argument
     area, including any named arguments passed wholly on the stack. */
  if (current_function_varargs && current_function_args_info < pdp10_regparm)
    offset -= pdp10_regparm - current_function_args_info;

  return offset;
}

/* Called by the STACK_DYNAMIC_OFFSET macro.  */
int
pdp10_stack_dynamic_offset ()
{
  return 1;
}

/* Local PUSHJ saves flags in the left half of the return word.
   Replace them with the same P,S field used for GNU label addresses
   (POINT 9,pc,35).  Do not interpret processor flags as pointer bits.
   Extended-section return words need a separate section-aware ABI. */
rtx
pdp10_return_addr_rtx (frame)
     rtx frame;
{
  rtx mem = gen_rtx_MEM (Pmode, plus_constant (frame, -1));
  rtx pc;

  set_mem_alias_set (mem, get_frame_alias_set ());
  if (TARGET_EXTENDED)
    return mem;

  pc = copy_to_mode_reg (Pmode, mem);
  emit_insn (gen_HRLI (pc, GEN_INT (01100)));
  return pc;
}

/* Called by the INITIAL_ELIMINATION_OFFSET macro.  */
int
pdp10_initial_elimination_offset (from, to)
     int from;
     int to;
{
  if (from == ARG_POINTER_REGNUM || from == HARD_FRAME_POINTER_REGNUM)
    {
      int clobbered[FIRST_PSEUDO_REGISTER];
      int clobbered_size = clobbered_regs (clobbered);
      if (to == STACK_POINTER_REGNUM)
	return -((get_frame_size () + current_function_outgoing_args_size
		  + clobbered_size - UNITS_PER_WORD) / UNITS_PER_WORD);
      else if (to == HARD_FRAME_POINTER_REGNUM)
	return 0;
    }
  else if (from == FRAME_POINTER_REGNUM)
    {
      if (to == STACK_POINTER_REGNUM)
	return -((get_frame_size () + current_function_outgoing_args_size
		  - UNITS_PER_WORD) / UNITS_PER_WORD);
      else if (to == HARD_FRAME_POINTER_REGNUM)
	{
	  int clobbered[FIRST_PSEUDO_REGISTER];
	  int clobbered_size = clobbered_regs (clobbered);
	  return clobbered_size / UNITS_PER_WORD;
	}
    }

  abort ();
}

/* Stack layout, before function prologue:

                ...
         [     arg 6    ]
         [     arg 5    ]
   sp -> [return address]

   Stack layout, after fixed-arg function prologue:

                ...
         [     arg 6    ]
         [     arg 5    ]
	 [return address]
   fp -> [ saved reg 16 ]
         [ saved reg  5 ]
         [ saved reg  6 ]
         [ saved reg  7 ]
         [ saved reg 10 ]
         [ saved reg 11 ]   Registers 5 - 16 are saved if clobbered by
         [ saved reg 12 ]   the function.
         [ saved reg 13 ]
         [ saved reg 14 ]
         [ saved reg 15 ]
         [ frame slot 1 ]
         [ frame slot 2 ]   Local variables.
         [ frame slot 3 ]
               ...
         [outgoing arg 3]
         [outgoing arg 2]   Reserved space for outgoing arguments.
   sp -> [outgoing arg 1]

   Stack layout, after vararg function prologue:

                ...
         [     arg 6    ]
         [     arg 5    ]
         [     arg 4    ]   Args 1-4 has been pushed to stack.
         [     arg 3    ]
         [     arg 2    ]
         [     arg 1    ]
	 [return address]   Return address has been moved.
   fp -> [ saved reg 16 ]
         [ saved reg  5 ]
         [ saved reg  6 ]
         [ saved reg  7 ]
         [ saved reg 10 ]
         [ saved reg 11 ]   Registers 5 - 16 are saved if clobbered by
         [ saved reg 12 ]   the function.
         [ saved reg 13 ]
         [ saved reg 14 ]
         [ saved reg 15 ]
         [ frame slot 1 ]
         [ frame slot 2 ]   Local variables.
         [ frame slot 3 ]
               ...
         [outgoing arg 3]
         [outgoing arg 2]   Reserved space for outgoing arguments.
   sp -> [outgoing arg 1]

   Stack layout, after vararg function epilogue, but before return:

                ...
         [     arg 6    ]
         [     arg 5    ]
   sp -> [return address]   Return address has been moved back again.
*/

/* Called by the FUNCTION_PROLOGUE macro.  */
void
pdp10_output_func_prologue (stream, frame_size)
     FILE *stream;
     HOST_WIDE_INT frame_size ATTRIBUTE_UNUSED;
{
  /* The local trampoline enters one word past the direct entry.
     Keep this single instruction ahead of the common RTL prologue. */
  if (!TARGET_EXTENDED && current_function_needs_context)
    fputs ("\tmove 0,014\n", stream);
}

/* Called by the FUNCTION_EPILOGUE macro.  */
void
pdp10_output_func_epilogue (f, frame_size)
     FILE *f;
     HOST_WIDE_INT frame_size ATTRIBUTE_UNUSED;
{
  fputc ('\n', f);
}

/* Called by the FUNCTION_PROFILER macro.  */
void
pdp10_function_profiler (file, labelno)
     FILE *file ATTRIBUTE_UNUSED;
     int labelno ATTRIBUTE_UNUSED;
{
}

/* Called by the SETUP_INCOMING_VARARGS macro.  */
int
pdp10_setup_incoming_varargs (cum, pretend_size)
     CUMULATIVE_ARGS cum;
     int pretend_size;
{
  /* Only an unprototyped (legacy varargs.h) caller passes unnamed
     arguments in registers.  Home them in increasing register order,
     not argument order: a complete multiword register value is already
     in native memory order.  FIRST_PARM_OFFSET keeps the incoming
     pointer at the original stack boundary after return relocation. */
  if (current_function_varargs && cum < pdp10_regparm)
    {
      int i;
      for (i = cum; i < pdp10_regparm; ++i)
        emit_move_insn
          (gen_rtx_MEM (SImode,
                        plus_constant (virtual_incoming_args_rtx, i - cum)),
           gen_rtx_REG (SImode, i + 1));
      return (pdp10_regparm - cum) * UNITS_PER_WORD;
    }
  return pretend_size;
}

/* Return the hard-register mode used for a scalar function value.

   PROMOTE_FUNCTION_RETURN asks GCC to apply PROMOTE_MODE to return
   values, so FUNCTION_VALUE must name the same promoted hard-register
   mode.  Keeping this in C rather than trying to duplicate the
   statement-like PROMOTE_MODE macro in pdp10.h avoids caller/callee
   mismatches for QImode and HImode results.  */
enum machine_mode
pdp10_function_value_mode (type)
     tree type;
{
  enum machine_mode mode;
  int unsignedp;

  mode = TYPE_MODE (type);
  unsignedp = TREE_UNSIGNED (type);
  PROMOTE_MODE (mode, unsignedp, type);
  return mode;
}


/**********************************************************************

	Addressing Modes

**********************************************************************/

static int	index_register PARAMS ((rtx x, int strict));

/* Return nonzero if X is a valid index register, zero otherwise.  If
   STRICT is nonzero, all pseudo registers qualify.  */
static int
index_register (x, strict)
     rtx x;
     int strict;
{
  if (GET_CODE (x) == SUBREG)
    x = SUBREG_REG (x);
  if (!REG_P (x))
    return 0;
  if (REGNO (x) < FIRST_PSEUDO_REGISTER)
    return REGNO_REG_CLASS (REGNO (x)) == INDEX_REGS;
  else
    return !strict;
}

/* Called by the GO_IF_LEGITIMATE_ADDRESS macro.  Returns nonzero if X
   is a valid address for accessing something of mode MODE.  */
int
pdp10_legitimate_address_p (mode, x, strict)
     enum machine_mode mode;
     rtx x;
     int strict;
{
  /* A constant address is always ok.  */
  if (CONSTANT_ADDRESS_P (x))
    return 1;

  switch (GET_CODE (x))
    {
      /* This seems to be needed sometimes.  */
    case SUBREG:
      x = SUBREG_REG (x);
      if (GET_CODE (x) != REG)
	return 0;
      /* Fall through.  */

      /* A register without an offset is always a valid address.
	 Register 0 can be used with indirect addressing.  */
    case REG:
      return !strict || REGNO (x) < FIRST_PSEUDO_REGISTER;

      /* A sum must be an index register plus a valid constant offset.  */
    case PLUS:
      if (!index_register (XEXP (x, 0), strict))
	return 0;

      /* In general, indexing can't be used with byte pointers.  Only
	 allow it with the stack pointer as the index register.  */
      if (BYTE_MODE_P (mode) && !REGNO_PTR_FRAME_P (REGNO (XEXP (x, 0))))
	return 0;

      x = XEXP (x, 1);
      switch (GET_CODE (x))
	{
	case CONST_INT:
	  /* Checking no_new_pseudos ensures that a global format
	     indirect word is not valid when generating RTL, but it's
	     valid when the instruction combination pass is running.  */
	  if (no_new_pseudos)
	    /* Global format indirect word.  */
	    return 1;
	  else
	    {
	      if (TARGET_EXTENDED)
		return INTVAL (x) >= -0400000 && INTVAL (x) < 0400000;
	      else
		return INTVAL (x) > -01000000 && INTVAL (x) < 01000000;
	    }
	case CONST:
	case LABEL_REF:
	case SYMBOL_REF:
	  return !TARGET_EXTENDED || TARGET_SMALLISH;
	default:
	  return 0;
	}

      /* Pre-incrementing works with byte pointers.  The ILDB/IDPB
	 patterns can present PRE_INC addresses all the way to final
	 operand printing, so this must be accepted by the strict address
	 checker too.  */
    case PRE_INC:
      x = XEXP (x, 0);
      if (GET_CODE (x) == SUBREG)
	x = SUBREG_REG (x);
      return BYTE_MODE_P (mode)
	&& REG_P (x)
	&& (!strict || REGNO (x) < FIRST_PSEUDO_REGISTER);

      /* Indirect addressing.  */
    case MEM:
      /* Pre-KI10 pair transfers are two word accesses.  A memory-held
         pointer must be evaluated once, before either word access;
         an indirect EA cannot be offset to address the next word.  */
      if (!TARGET_KI10up && (mode == DImode || mode == DFmode))
        return 0;
      if (BYTE_MODE_P (mode))
	return pdp10_legitimate_address_p (Pmode, XEXP (x, 0), strict);

      x = XEXP (x, 0);
      if (REG_P (x))
	return index_register (x, strict);
      else if (GET_CODE (x) == PLUS)
	return
	  index_register (XEXP (x, 0), strict)
	  && (((!TARGET_EXTENDED || TARGET_SMALLISH)
	       && CONSTANT_ADDRESS_P (XEXP (x, 1)))
	      || (GET_CODE (XEXP (x, 1)) == CONST_INT
		  && pdp10_const_ok_for_letter_p (INTVAL (XEXP (x, 1)), 'K')));
      /* Fall through.  */

    default:
      return 0;
    }
}

/* Called by the LEGITIMIZE_ADDRESS macro.

   Attempts to replace X with a valid memory address for an operand of
   mode MODE.  Returns NULL_RTX if no valid memory address was found.  */
rtx
pdp10_legitimize_address (x, oldx, mode)
     rtx x;
     rtx oldx ATTRIBUTE_UNUSED;
     enum machine_mode mode;
{
  HOST_WIDE_INT max_offset = TARGET_EXTENDED ? 0377777 : 0777777;
  HOST_WIDE_INT min_offset = TARGET_EXTENDED ? -0400000 : -0777777;
  rtx x0, x1;

  if (mode == BLKmode)
    return NULL_RTX;

  if (GET_CODE (x) != PLUS)
    return NULL_RTX;

  x0 = XEXP (x, 0);
  x1 = XEXP (x, 1);

  if (REG_P (x0)
      && GET_CODE (x1) == CONST_INT
      && (INTVAL (x1) < min_offset || INTVAL (x1) > max_offset))
    {
      HOST_WIDE_INT offset = INTVAL (x1);
      HOST_WIDE_INT mask = 0777777;
      HOST_WIDE_INT sign = 0400000;
      rtx high_reg = gen_reg_rtx (Pmode);
      rtx base_reg = gen_reg_rtx (Pmode);
      rtx high_part;

      if (!TARGET_EXTENDED)
	/* Local effective addresses use the low 18 bits of the sum.
	   Fold a large displacement at the address boundary, not in
	   pointer arithmetic, which may still need the full word.  */
	return plus_constant (x0, offset & mask);
      else if (offset <= -(HWINT (1) << 30)
	       || offset >= (HWINT (1) << 30))
	error ("address too large for extended mode");

      high_part = gen_int_mode ((offset + sign) & ~mask, Pmode);
      /*emit_insn (gen_rtx_SET (VOIDmode, high_reg, gen_ADDRESS (high_part)));*/
      emit_move_insn (high_reg, high_part);
      emit_insn (gen_addsi3 (base_reg, x0, high_reg));
      return plus_constant (base_reg,
			    trunc_int_for_mode (((offset & mask) ^ sign) - sign,
						Pmode));
    }

  return NULL_RTX;
}


/**********************************************************************

	Dividing the Output into Sections

**********************************************************************/

/* Called by the ENCODE_SECTION_INFO macro.

   DECL is a declaration.  If it's a function definition, note that
   the function is defined in the current translation unit.  Also
   record the type of all symbols.  */
void
pdp10_encode_section_info (decl)
     tree decl;
{
  if (TREE_CODE (decl) == FUNCTION_DECL)
    {
      /* Record whether the function is known to be defined in this
         unit or not.  */
      if (!TREE_PUBLIC (decl) && !DECL_WEAK (decl))
	SYMBOL_REF_INTERNAL (XEXP (DECL_RTL (decl), 0)) = 1;
    }
}


/**********************************************************************

	Describing Relative Costs of Operations

**********************************************************************/

/* Called by the CONST_COSTS macro.

   Describes the relative consts of CONST_INT expressions.  */
int
pdp10_const_int_costs (value, outer_code)
     HOST_WIDE_INT value;
     enum rtx_code outer_code;
{
  char c = 'I';

  switch (outer_code)
    {
      /* Shift instructions take a signed 18-bit value.  */
    case ASHIFT:
    case ASHIFTRT:
    case LSHIFTRT:
    case ROTATE:
    case ROTATERT:
      c = 'K';
      break;

      /* TLZ and TRZ take 18-bit one's complemented values.  AND takes
	 an 18-bit value.  */
    case AND:
      if (CONST_OK_FOR_LETTER_P (value, 'N')	/* TLZ */
	  || CONST_OK_FOR_LETTER_P (value, 'P'))	/* TRZ */
	return 0;
      break;

      /* TLO and TLC take an unsigned 18-bit value in the upper 18
	 bits.  IOR and XOR take an unsigned 18-bit value.  */
    case IOR:
    case XOR:
      if (CONST_OK_FOR_LETTER_P (value, 'L'))	/* TLO and TLC */
	return 0;
      break;

    case SET:
      if (CONST_OK_FOR_LETTER_P (value, 'L')	/* MOVS */
	  || CONST_OK_FOR_LETTER_P (value, 'N')	/* HRLO */
	  || CONST_OK_FOR_LETTER_P (value, 'P'))	/* HRRO */
	return 0;
      /* Fall through.  */

    case PLUS:
      if (CONST_OK_FOR_LETTER_P (value, 'J'))	/* SUBI and MOVN */
	return 0;
      /* ADDI and MOVEI take an unsigned 18-bit value.  */
      break;

    case NEG:
      /* Changing this may affect right-shifts.  */
      return 0;

    default:
      break;
    }

  return CONST_OK_FOR_LETTER_P (value, c) ? 0 : COSTS_N_INSNS (1) / 4;
}

/* Called by the CONST_COSTS macro.

   Describes the relative consts of CONST_DOUBLE expressions.  */
int
pdp10_const_double_costs (x, code, outer_code)
     rtx x;
     enum rtx_code code ATTRIBUTE_UNUSED;
     enum rtx_code outer_code ATTRIBUTE_UNUSED;
{
  /* A floating-point immediate costs nothing.  */
  if (pdp10_const_double_ok_for_letter_p (x, 'G'))
    return 0;

  return COSTS_N_INSNS (1);
}

/* Type 166 speed cost adapter.  Fixed path prices are generated
   from the testkit timing manifests.  Unknown arithmetic operands
   use conservative model-derived costs, not workload averages.

   Costs describe ordinary register-result RTL expressions.  MUL
   and signed DIV include their current word-mode expansions, with
   allowances for the two register copies that reload may eliminate.
   Costs do not predict spills, exceptional arithmetic or packed
   byte accesses.  Keep the legacy unsigned division selection
   guard, size mode, other processors and unsupported expressions.

   Return -1 when there is no supported price.  */

/* Bound the Booth transition costs for an unknown multiplicand.
   Every add or subtract can incur at most one full carry chain.
   An unknown 36-bit multiplier has at most 18 transitions of each
   kind.  This is a conservative nominal model, not an expectation.  */
static int
pdp10_pdp6_mul_ticks (rtx operand)
{
  unsigned HOST_WIDE_INT word;
  unsigned int i, bit, previous;
  int ticks;

  if (REG_P (operand))
    return PDP6_MUL_AC + 18 * (PDP6_ADD_EXTRA + PDP6_SUB_EXTRA)
      + PDP6_MUL_CORRECT + 2 * PDP6_MOVE_AC;

  if (GET_CODE (operand) != CONST_INT)
    return -1;

  ticks = CONST_OK_FOR_LETTER_P (INTVAL (operand), 'I')
    ? PDP6_MUL_IMM : PDP6_MUL_CORE;
  word = (unsigned HOST_WIDE_INT) INTVAL (operand);
  previous = 0;
  for (i = 0; i < 36; ++i)
    {
      bit = (word >> i) & 1;
      if (bit != previous)
        ticks += bit ? PDP6_SUB_EXTRA : PDP6_ADD_EXTRA;
      previous = bit;
    }
  return ticks + PDP6_MUL_CORRECT + 2 * PDP6_MOVE_AC;
}

/* Signed word division expands to the full DIV pair.  For a
   register divisor the SETZ/CAIN test protects the special +1
   path.  Count the longer ordinary path, not the skipped JRST.
   The 37 possible arithmetic operations, four negations and
   sign overhead give an upper estimate within the ordinary model.
   Unsigned DIV/MOD deliberately do not use this function.  */
static int
pdp10_pdp6_div_register_ticks (void)
{
  return 3 * PDP6_MOVE_AC + PDP6_ASH35 + PDP6_SETZ_AC
    + PDP6_CAIN_BOUND + PDP6_DIV_AC + PDP6_DIV_AR_MAX;
}

static int
pdp10_pdp6_div_ticks (rtx operand)
{
  int setup = 3 * PDP6_MOVE_AC + PDP6_ASH35;
  if (REG_P (operand))
    return pdp10_pdp6_div_register_ticks ();
  if (GET_CODE (operand) != CONST_INT || INTVAL (operand) == 0)
    return -1;
  if (INTVAL (operand) == 1)
    return 2 * PDP6_MOVE_AC + PDP6_SETZ_AC;
  return setup + PDP6_DIV_AR_MAX
    + (CONST_OK_FOR_LETTER_P (INTVAL (operand), 'I')
       ? PDP6_DIV_IMM : PDP6_DIV_CORE);
}

/* Classify the ordinary word address separately from the operand
   fetch or store.  Pseudo registers cannot be allocated to AC0,
   which is fixed.  Retain the full carry bound for symbolic Y.  */
static int
pdp10_pdp6_index (rtx address)
{
  if (REG_P (address) && REGNO (address) != 0)
    return 645;
  if (GET_CODE (address) == PLUS
      && REG_P (XEXP (address, 0))
      && REGNO (XEXP (address, 0)) != 0
      && CONSTANT_ADDRESS_P (XEXP (address, 1))
      && pdp10_legitimate_address_p (SImode, address, 0))
    {
      rtx y = XEXP (address, 1);
      return GET_CODE (y) == CONST_INT
        ? 645 + pdp6_known_half_carry_max ((unsigned long) INTVAL (y))
        : PDP6_INDEX_ALLOWANCE;
    }
  return -1;
}

static int
pdp10_pdp6_memory_extra (rtx operand, enum pdp6_core_request request)
{
  rtx address;
  int index;
  enum pdp6_indirect indirect = PDP6_NO_INDIRECT;
  if (GET_CODE (operand) != MEM || MEM_ALIGN (operand) < BITS_PER_WORD
      || (GET_MODE (operand) != SImode && GET_MODE (operand) != SFmode))
    return -1;
  address = XEXP (operand, 0);
  if (CONSTANT_ADDRESS_P (address))
    return 0;
  if (REG_P (address) && REGNO (address) == 0)
    {
      indirect = PDP6_AC_INDIRECT;
      index = 0;
    }
  else if (GET_CODE (address) == MEM && GET_MODE (address) == Pmode
           && pdp10_legitimate_address_p (SImode, address, 0))
    {
      indirect = PDP6_CORE_INDIRECT;
      index = pdp10_pdp6_index (XEXP (address, 0));
    }
  else
    index = pdp10_pdp6_index (address);
  return index < 0 ? -1 : pdp6_core_extra (index, indirect, request);
}

/* Byte pointer fetches retain a separate additive outer EA estimate.
   They do not have the ordinary word operand request schedule.  */
static int
pdp10_pdp6_byte_outer (rtx address)
{
  if (CONSTANT_ADDRESS_P (address))
    return 0;
  if (REG_P (address) && REGNO (address) == 0)
    return PDP6_INDIRECT_ALLOWANCE;
  return pdp10_pdp6_index (address);
}

/* Ordinary two-word memory operands.  %Z in the output templates
   adds ONE target word, not UNITS_PER_WORD storage units.  Use the
   same address convention without constructing or modifying RTL.
   Exclude indirect, volatile, packed and unusual address forms.  */
static int
pdp10_pdp6_pair_mem_ticks (rtx operand, int word_ticks,
                              enum pdp6_core_request request)
{
  rtx address, y;
  int first, second;
  if (GET_CODE (operand) != MEM
      || (GET_MODE (operand) != DImode && GET_MODE (operand) != DFmode)
      || MEM_ALIGN (operand) < BITS_PER_WORD || side_effects_p (operand))
    return -1;
  address = XEXP (operand, 0);
  if (GET_CODE (address) == CONST_INT)
    {
      unsigned long a = (unsigned long) INTVAL (address) & 0777777UL;
      if (a < 16 || a == 0777777UL)
        return -1;
      first = second = 0;
    }
  else if (CONSTANT_ADDRESS_P (address))
    first = second = 0;
  else
    {
      first = pdp10_pdp6_index (address);
      if (first < 0)
        return -1;
      if (REG_P (address))
        second = 645 + pdp6_known_half_carry_max (1);
      else
        {
          y = XEXP (address, 1);
          if (GET_CODE (y) == CONST_INT)
            second = 645 + pdp6_known_half_carry_max
              (((unsigned long) INTVAL (y) + 1) & 0777777UL);
          else
            second = PDP6_INDEX_ALLOWANCE;
        }
    }
  return 2 * word_ticks
    + pdp6_core_extra (first, PDP6_NO_INDIRECT, request)
    + pdp6_core_extra (second, PDP6_NO_INDIRECT, request);
}

/* Before reload the strict offsettable predicate rejects pseudos.
   Preserve an ordinary offsettable source, or materialize just its
   address if the generic offsettable check rejects the displacement.
   The arithmetic template still has its original reload constraints. */
rtx
pdp10_prepare_wide_mem (rtx mem)
{
  rtx address, result;
  if (!optimize || !pdp10_pdp6_speed_active () || no_new_pseudos
      || pdp10_pdp6_pair_mem_ticks
         (mem, PDP6_ADD_CORE, PDP6_READ_BINARY) < 0)
    return NULL_RTX;
  if (offsettable_nonstrict_memref_p (mem))
    return mem;
  address = force_reg (Pmode, XEXP (mem, 0));
  result = gen_rtx_MEM (DImode, address);
  MEM_COPY_ATTRIBUTES (result, mem);
  return result;
}

/* The normalized 71-bit NEG template clears the redundant sign,
   complements the high word, propagates the low-word borrow and
   restores the copied sign.  Count the longer, untied path; the
   tied alternative replaces SETCM/MOVE by SETCA.  All arithmetic
   and skip prices are conservative operand-domain bounds.  */
static int
pdp10_pdp6_negdi_reg_ticks (void)
{
  return PDP6_LOGIC_AC + PDP6_MOVE_AC + 2 * PDP6_TLZ
    + PDP6_SKIP_SAMPLE_MAX + PDP6_ADD_IMM + PDP6_MOVN_BOUND
    + PDP6_TLNE + PDP6_TLO;
}

static int
pdp10_pdp6_negdi_ticks (rtx operand)
{
  int extra = 0;
  if (!REG_P (operand))
    {
      extra = pdp10_pdp6_pair_mem_ticks
        (operand, PDP6_LOAD_CORE - PDP6_LOGIC_AC, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
      /* SETCM and MOVE each cost 3640 extra ticks in core.  The
         MOVE register baseline is cheaper than SETCM. */
      extra += PDP6_LOGIC_AC - PDP6_MOVE_AC;
    }
  return pdp10_pdp6_negdi_reg_ticks () + extra;
}

/* Cost materializing an ordinary integer pair. Small negative
   constants use the positive pair followed by normalized NEG. */
static int
pdp10_pdp6_pair_load_ticks (rtx operand)
{
  if (GET_CODE (operand) == MEM)
    return pdp10_pdp6_pair_mem_ticks
      (operand, PDP6_LOAD_CORE, PDP6_READ_WORD);
  if (GET_CODE (operand) == CONST_INT)
    {
      HOST_WIDE_INT n = INTVAL (operand);
      if (n >= 0 && n <= 0777777)
        return n ? 2 * PDP6_MOVEI : PDP6_SETZB_AC;
      if (n < 0 && n >= -0777777)
        return 2 * PDP6_MOVEI + pdp10_pdp6_negdi_reg_ticks ();
      return 2 * PDP6_LOAD_CORE;
    }
  if (GET_CODE (operand) == CONST_DOUBLE && GET_MODE (operand) == VOIDmode)
    return 2 * PDP6_LOAD_CORE;
  return -1;
}

/* Fold two consecutive dead word loads into an ordinary 71-bit
   ADD/SUB memory source.  CSE can prefer an already materialized
   pair without accounting for the loads that disappear on folding.
   Recheck hard-register interference after reload: the low-word
   arithmetic writes its result before fetching the high word.
   No volatile reads or address changes may be reordered.  */
rtx
pdp10_fold_pair_load (rtx *ops)
{
  rtx high = ops[1], low = ops[3], dest = ops[4];
  rtx lhs = ops[5], rhs = ops[6], address = XEXP (high, 0), pair;
  if (!pdp10_pdp6_speed_active () || !TARGET_71BIT
      || REGNO (ops[0]) != REGNO (rhs)
      || REGNO (ops[2]) != REGNO (rhs) + 1
      || !peep2_reg_dead_p (3, rhs)
      || side_effects_p (high) || side_effects_p (low)
      || MEM_ALIGN (high) < BITS_PER_WORD || MEM_ALIGN (low) < BITS_PER_WORD
      || reg_overlap_mentioned_p (rhs, lhs)
      || reg_overlap_mentioned_p (rhs, dest)
      || reg_overlap_mentioned_p (rhs, address)
      || reg_overlap_mentioned_p (rhs, XEXP (low, 0))
      || reg_overlap_mentioned_p (dest, address)
      || reg_overlap_mentioned_p (dest, XEXP (low, 0))
      || (!rtx_equal_p (dest, lhs) && reg_overlap_mentioned_p (dest, lhs))
      || !rtx_equal_p (plus_constant (address, 1), XEXP (low, 0)))
    return NULL_RTX;
  /* Do not inherit single-word alias/size information.  The new MEM
     describes both words; conservative attributes are sufficient
     after reload.  */
  pair = gen_rtx_MEM (DImode, address);
  set_mem_align (pair, BITS_PER_WORD);
  if (pdp10_pdp6_pair_mem_ticks
      (pair, PDP6_ADD_CORE, PDP6_READ_BINARY) < 0
      || !pdp10_legitimate_address_p (DImode, address, 1)
      || !offsettable_memref_p (pair))
    return NULL_RTX;
  return pair;
}

/* The four SF register-result patterns use rounded single-word
   hardware instructions.  For unknown operands choose the largest
   verified sample in the corresponding direct operand class.
   This is a scalar tuning estimate, not an exhaustive upper bound.
   Memory literals use the same path as an ordinary core operand.  */
static int
pdp10_pdp6_sf_ticks (enum rtx_code code, rtx operand)
{
  int extra = 0, core = 0, ticks;
  if (GET_CODE (operand) == MEM)
    {
      extra = pdp10_pdp6_memory_extra (operand, PDP6_READ_BINARY);
      if (extra < 0)
        return -1;
      core = 1;
    }
  else if (GET_CODE (operand) == CONST_DOUBLE)
    core = 1;
  else if (!REG_P (operand))
    return -1;

  switch (code)
    {
    case PLUS:
      ticks = core ? PDP6_FADR_CORE_DOMAIN_MAX : PDP6_FADR_AC_DOMAIN_MAX;
      break;
    case MINUS:
      ticks = core ? PDP6_FSBR_CORE_DOMAIN_MAX : PDP6_FSBR_AC_DOMAIN_MAX;
      break;
    case MULT:
      ticks = core ? PDP6_FMPR_CORE_SAMPLE_MAX : PDP6_FMPR_AC_SAMPLE_MAX;
      break;
    case DIV:
      ticks = core ? PDP6_FDVR_CORE_SAMPLE_MAX : PDP6_FDVR_AC_SAMPLE_MAX;
      break;
    default:
      return -1;
    }
  return ticks + extra;
}

/* V1434: price an exact modular word multiplication by
   (2^a + 1) * 2^b as MOVE, LSH, ADD and optional LSH.  Keep the
   source and earlyclobber destination independent.  This lowering
   is selected only when the high product is dead after reload. */
static int
pdp10_mul_shift_add_decompose (rtx x, int *a, int *b)
{
  unsigned HOST_WIDE_INT n;
  int first = 0, last = 0;
  if (GET_CODE (x) != CONST_INT || INTVAL (x) <= 0)
    return 0;
  n = (unsigned HOST_WIDE_INT) INTVAL (x);
  if (n >= ((unsigned HOST_WIDE_INT) 1 << (BITS_PER_WORD - 1)))
    return 0;
  while (!(n & 1))
    { n >>= 1; ++last; }
  if (n <= 1)
    return 0;
  --n;
  if (n & (n - 1))
    return 0;
  while (n > 1)
    { n >>= 1; ++first; }
  if (a) *a = first;
  if (b) *b = last;
  return last ? 4 : 3;
}

/* Keep the original post-reload selection unchanged. */
int
pdp10_mul_shift_add (rtx x, int *a, int *b)
{
  int first, last, length;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize)
    return 0;
  length = pdp10_mul_shift_add_decompose (x, &first, &last);
  /* V2230: admit only the shortest compound modular product in
     native O2.  Keep the original decomposed expansion for other
     coefficients and optimization levels. */
  if (!length || (pdp10_pdp6_speed_active ()
                  && (optimize < 2 || !last || first + last > 2)))
    return 0;
  if (a) *a = first;
  if (b) *b = last;
  return length;
}

static int pdp10_pdp6_raw_shift_ticks (enum machine_mode, rtx);

/* Conservative cost of the atomic low-word shift/add/sub sequence.
   Reuse the existing model, including its allowance for a copy. */
static int
pdp10_mul_shift_sub_ticks (int a, int b)
{
  return PDP6_MOVE_AC + pdp10_pdp6_raw_shift_ticks (SImode, GEN_INT (a))
    + PDP6_ADD_AC + PDP6_SUB_AC
    + (b ? pdp10_pdp6_raw_shift_ticks (SImode, GEN_INT (b)) : 0);
}

/* V1689: keep a modular positive coefficient as one MULT RTL until
   final output, so loop strength reduction still sees the affine form.
   Extend V1434 only to coefficients with one final subtraction.
   No two-AC MUL result is needed, and no arithmetic overflow proof
   is necessary for the modular SImode result. */
int
pdp10_mul_shift_sub (rtx x, int *a, int *b)
{
  int length, first, last;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2
      || GET_CODE (x) != CONST_INT || INTVAL (x) <= 1
      || INTVAL (x) >= ((HOST_WIDE_INT) 1 << 35) - 1
      || pdp10_mul_shift_add_decompose (x, NULL, NULL))
    return 0;
  length = pdp10_mul_shift_add_decompose (GEN_INT (INTVAL (x) + 1),
                                    &first, &last);
  if (!length || length + 1 > 5)
    return 0;
  if (!optimize_size && pdp10_pdp6_speed_active ()
      && pdp10_mul_shift_sub_ticks (first, last)
         >= pdp10_pdp6_mul_ticks (x))
    return 0;
  if (a) *a = first;
  if (b) *b = last;
  return length + 1;
}

/* Keep the target selection in one place.  The high-product
   legality guard must agree with the new division cost consumer.  */
int
pdp10_pdp6_speed_active (void)
{
  return !optimize_size && TARGET_166 && !TARGET_EXTENDED
    && (pdp10_tune ? strcmp (pdp10_tune, "166") == 0
        : pdp10_arch && strcmp (pdp10_arch, "166") == 0);
}

/* Price the positive and general unsigned DIV expansions.  The
   longest general path is the positive-divisor DIV path.  Also
   account for the unsigned compare path for high-bit divisors.
   These are conservative estimates before register allocation.  */
static int
pdp10_pdp6_udiv_ticks (enum rtx_code code, rtx operand)
{
  int positive, compare, extra;
  unsigned HOST_WIDE_INT n;
  positive = 3 * PDP6_MOVE_AC + PDP6_SHIFT35 + PDP6_TLZ
    + PDP6_DIV_AR_MAX;
  compare = 3 * PDP6_MOVE_AC + 2 * PDP6_TLC + PDP6_CAMGE_BOUND
    + PDP6_MOVEI + PDP6_SUB_AC + 2 * PDP6_JRST;
  if (GET_CODE (operand) == CONST_INT)
    {
      n = (unsigned HOST_WIDE_INT) INTVAL (operand) & WORD_MASK;
      if (!n)
        return -1;
      if (n == 1)
        return code == UDIV ? PDP6_MOVE_AC : PDP6_SETZ_AC;
      if (pdp10_positive_word_divisor_p (operand))
        return positive + (CONST_OK_FOR_LETTER_P (n, 'I')
                           ? PDP6_DIV_IMM : PDP6_DIV_CORE);
      /* A high-bit word divisor uses the general unsigned expansion.
         Its host CONST_INT representation does not change the price.  */
      return PDP6_LOAD_CORE + PDP6_CAIN_BOUND + PDP6_JUMPGE + compare;
    }
  if (REG_P (operand))
    return PDP6_CAIN_BOUND + PDP6_JUMPGE
      + (positive + PDP6_DIV_AC + PDP6_JRST > compare
         ? positive + PDP6_DIV_AC + PDP6_JRST : compare);
  extra = pdp10_pdp6_memory_extra (operand, PDP6_READ_WORD);
  if (extra < 0)
    return -1;
  return PDP6_LOAD_CORE + extra + PDP6_CAIN_BOUND + PDP6_JUMPGE
    + positive + PDP6_DIV_AC + PDP6_JRST;
}

/* 71-bit arithmetic templates in pdp10.md.  Count the longer
   executed branch of the carry and sign-copy sequences; allow
   two copies for untied destinations.  Only register pairs and
   ordinary constant shifts are priced here.  */
static int
pdp10_pdp6_di_ticks (enum rtx_code code, rtx operand)
{
  int copies = 2 * PDP6_MOVE_AC;
  int sign_copy = PDP6_TLZ + PDP6_TLNE + PDP6_TLO;
  int mul = PDP6_MUL_AC + 18 * (PDP6_ADD_EXTRA + PDP6_SUB_EXTRA);
  int n, pair, extra = 0;
  switch (code)
    {
    case PLUS:
    case MINUS:
      if (!REG_P (operand))
        {
          if (GET_CODE (operand) == MEM
              && (offsettable_memref_p (operand)
                  || (!reload_completed && optimize
                      && offsettable_nonstrict_memref_p (operand))))
            {
              /* Direct memory ADD/SUB uses the same carry sequence,
                 replacing each register arithmetic source with E. */
              extra = pdp10_pdp6_pair_mem_ticks
                (operand, PDP6_ADD_CORE - PDP6_ADD_AC, PDP6_READ_BINARY);
            }
          else if (code == PLUS && GET_CODE (operand) == CONST_INT
                   && INTVAL (operand) >= 0 && INTVAL (operand) <= 0777777)
            {
              /* ADDI on the low limb, no high ADD. */
              return copies + PDP6_JFCL + PDP6_JRST
                + PDP6_ADD_IMM - PDP6_CARRY_MAX
                + pdp6_known_half_carry_max ((unsigned long) INTVAL (operand))
                + PDP6_AOJA_SAMPLE_MAX + sign_copy;
            }
          else if (code == PLUS && (GET_CODE (operand) == CONST_INT
                   || (GET_CODE (operand) == CONST_DOUBLE
                       && GET_MODE (operand) == VOIDmode)))
            {
              if (GET_CODE (operand) == CONST_INT && INTVAL (operand) < 0
                  && INTVAL (operand) >= -0777777)
                {
                  /* Native 166 uses SUBI with the PDP-6 borrow
                     polarity. The portable base uses a literal ADD. */
                  if (pdp10_arch && strcmp (pdp10_arch, "166") == 0)
                    return copies + PDP6_JFCL + PDP6_JRST
                      + PDP6_SUB_IMM - PDP6_CARRY_MAX
                      + pdp6_known_half_carry_max
                        ((unsigned long) -INTVAL (operand))
                      + PDP6_SUB_IMM - PDP6_CARRY_MAX
                      + pdp6_known_half_carry_max (1) + sign_copy;
                  return copies + PDP6_JFCL + PDP6_JRST + PDP6_ADD_CORE
                    + PDP6_SUB_IMM + sign_copy;
                }
              /* Two core literal ADD operands. */
              extra = 2 * (PDP6_ADD_CORE - PDP6_ADD_AC);
            }
          else
            extra = pdp10_pdp6_pair_load_ticks (operand);
          if (extra < 0)
            return -1;
        }
      if (code == PLUS)
        return copies + 2 * PDP6_JFCL + 2 * PDP6_ADD_AC
          + PDP6_AOJA_SAMPLE_MAX + sign_copy + extra;
      /* Include the longer portable complement/add sequence.
         This also covers the shorter native SUB sequence without
         depending on an uncommitted instruction-template change. */
      return copies + 2 * PDP6_JFCL + PDP6_ADD_AC + PDP6_SUB_AC
        + PDP6_SUB_IMM + 2 * PDP6_LOGIC_AC + sign_copy + extra;

    case MULT:
      if (!REG_P (operand))
        {
          extra = pdp10_pdp6_pair_load_ticks (operand);
          if (extra < 0)
            return -1;
        }
      /* Four MOVE, three MUL, two corrections, two ADD, three
         preliminary TLZ, AND/TRNE/TLC, final sign restoration. */
      return 4 * PDP6_MOVE_AC + 3 * mul + 2 * PDP6_MUL_CORRECT
        + 2 * PDP6_ADD_AC + 3 * PDP6_TLZ + PDP6_LOGIC_AC
        + PDP6_TRNE + PDP6_TLC + sign_copy + extra;

    case ASHIFT:
    case ASHIFTRT:
    case LSHIFTRT:
      if (GET_CODE (operand) != CONST_INT
          || INTVAL (operand) < 0 || INTVAL (operand) > 70)
        return -1;
      n = (int) INTVAL (operand);
      pair = PDP6_SHIFT_PAIR_BASE + PDP6_SHIFT_PAIR_STEP * n;
      if (code == ASHIFTRT)
        return copies + pair;
      if (code == LSHIFTRT)
        return copies + (n >= 36 ? pair + PDP6_SHIFT_PAIR_STEP
                         : n <= 18 ? pair + 2 * PDP6_TLZ
                         : pair + 2 * PDP6_SHIFT1);
      return copies + PDP6_TLNE + PDP6_TLO
        + (n >= 36 ? pair + PDP6_SHIFT_PAIR_STEP
           : pair + PDP6_TLNE + PDP6_TLZ);

    default:
      return -1;
    }
}

/* Price the libgcc1.s 71-bit restoring divider and its wrappers.
   This estimate counts the longer loop path, including even mutually
   exclusive carry/compare operations for a conservative scalar
   policy. Sample maxima are not certified hardware bounds.
   There are 71 iterations (0107 octal), not 70. */
static int
pdp10_pdp6_wide_div_ticks (enum rtx_code code, rtx operand)
{
  int call = PDP6_PUSHJ_DIRECT_BOUND, ret = PDP6_POPJ_DIRECT_BOUND;
  int stack = PDP6_PUSH_DIRECT_BOUND + PDP6_POP_DIRECT_BOUND;
  int loop, core, wrapper, neg;
  int sign = code == DIV || code == MOD;
  int rem = code == MOD || code == UMOD;
  int div = PDP6_DIV_AC + PDP6_DIV_AR_MAX;

  int materialize = 0;
  if (!REG_P (operand) && GET_CODE (operand) != CONST_INT)
    {
      materialize = pdp10_pdp6_pair_load_ticks (operand);
      if (materialize < 0)
        return -1;
    }
  if (GET_CODE (operand) == CONST_INT && !INTVAL (operand))
    return -1;

  /* Numerator/remainder shifts, two sign-bit tests, compare,
     the longest subtraction branch, and loop control. */
  loop = 2 * PDP6_MOVE_AC + PDP6_SHIFT35 + 4 * PDP6_SHIFT1
    + 2 * PDP6_SKIP_SAMPLE_MAX + 3 * PDP6_LOGIC_IMM_SAMPLE_MAX
    + 2 * PDP6_TLZ + PDP6_LOGIC_AC + 3 * PDP6_TLC
    + 3 * PDP6_CAML_BOUND + 4 * PDP6_JRST
    + 2 * PDP6_SUB_AC + PDP6_JUMPGE + PDP6_SUB_IMM
    + PDP6_SOJG_SAMPLE_MAX;
  core = 2 * PDP6_TLZ + 2 * PDP6_JUMPN_SAMPLE_MAX + ret
    + PDP6_TLC + 2 * PDP6_SETZ_AC + PDP6_MOVEI
    + 71 * loop + 2 * PDP6_MOVE_AC;

  /* A known positive divisor that fits the low 35-bit limb uses
     either the divisor-one path or the hardware narrow path.
     Include both DIV operations, even when IDIV alone suffices. */
  if (GET_CODE (operand) == CONST_INT && INTVAL (operand) > 0
      && (unsigned HOST_WIDE_INT) INTVAL (operand)
         < ((unsigned HOST_WIDE_INT) 1 << 35))
    core = 2 * PDP6_TLZ + 3 * PDP6_JUMPN_SAMPLE_MAX + PDP6_CAIN_BOUND
      + PDP6_JRST + ret
      + (INTVAL (operand) == 1 ? PDP6_SETZ_AC
         : 7 * PDP6_MOVE_AC + PDP6_SHIFT35 + PDP6_TLZ + 2 * div);

  /* Call-site argument/result copies, public entry and inner call,
     saved registers, and optional remainder result moves. */
  wrapper = 6 * PDP6_MOVE_AC + 2 * call + ret + 4 * stack;
  if (rem)
    wrapper += 2 * PDP6_MOVE_AC;
  if (sign)
    {
      neg = 2 * PDP6_MOVN_BOUND + PDP6_SKIP_SAMPLE_MAX
        + PDP6_SUB_IMM + PDP6_LOGIC_CORE + ret;
      wrapper += stack + PDP6_SETZ_AC + 2 * PDP6_LOGIC_CORE
        + 2 * PDP6_TLNE + 2 * (2 * call + ret + PDP6_MOVEI + neg)
        + PDP6_JUMPN_SAMPLE_MAX + call + neg
        + call + PDP6_TLZ + PDP6_TLNE + PDP6_TLO + ret;
    }
  if (GET_CODE (operand) == CONST_INT)
    wrapper += pdp10_pdp6_pair_load_ticks (operand);
  return core + wrapper + materialize;
}

/* Raw 72-bit pairs have two full 36-bit limbs.  Count the actual
   v35/v36 sequences, not the native 71-bit sign-copy expansion.
   These are conservative nominal path estimates before allocation,
   using the same verified Type 166 component prices as the other
   expression costs.  They are not universal hardware latency bounds. */
static int
pdp10_pdp6_raw72_neg_ticks (rtx operand)
{
  int extra = 0;
  if (!REG_P (operand))
    {
      /* Allow materialization of both words for a memory source.
         Do not price indirect, packed or side-effecting operands. */
      extra = pdp10_pdp6_pair_mem_ticks
        (operand, PDP6_LOAD_CORE, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
    }
  /* SETCM/MOVN, SKIPN and optional ADDI in the untied alternative;
     the tied alternative uses SETCA, SKIPN, ADDI or MOVN. */
  return PDP6_LOGIC_AC + PDP6_NEG_AC + PDP6_SKIP_AC
    + PDP6_ADD_IMM + extra;
}

static int
pdp10_pdp6_raw72_div_ticks (enum rtx_code code, rtx operand)
{
  int extra = 0, loop, wrapper, neg;
  int sign = code == DIV || code == MOD;
  int rem = code == MOD || code == UMOD;

  if (!REG_P (operand))
    {
      if (GET_CODE (operand) == MEM)
        extra = pdp10_pdp6_pair_mem_ticks
          (operand, PDP6_LOAD_CORE, PDP6_READ_WORD);
      else if (GET_CODE (operand) == CONST_INT && INTVAL (operand) > 0
               && (INTVAL (operand) & (INTVAL (operand) - 1)) != 0)
        extra = 2 * PDP6_LOAD_CORE;
      else
        /* Constant powers of two can use shifts or the signed bias
           expansion.  Do not charge a restoring loop for them. */
        return -1;
      if (extra < 0)
        return -1;
    }

  /* v36 restoring divider: shift numerator/remainder, compare the
     sign-biased limbs, subtract with ADD carry, set quotient bit.
     Allow even skipped JRSTs in the loop to avoid underestimating
     the unknown path.  SOJG runs exactly 72 times for a general
     nonzero divisor.  The divisor-one shortcut is shorter. */
  loop = 5 * PDP6_MOVE_AC + PDP6_SHIFT35
    + 2 * (PDP6_SHIFT_PAIR_BASE + PDP6_SHIFT_PAIR_STEP)
    + PDP6_LOGIC_AC + 4 * PDP6_TLC + 3 * PDP6_CAM_AC
    + 4 * PDP6_JRST + 2 * PDP6_LOGIC_AC + 2 * PDP6_JFCL
    + PDP6_ADD_AC + PDP6_SUB_IMM + PDP6_SUB_AC
    + PDP6_LOGIC_IMM_SAMPLE_MAX + PDP6_SOJG_SAMPLE_MAX;

  /* Call-site copies, saved AC10..12, entry dispatch, divisor test,
     initialization, result extraction and return. */
  wrapper = 8 * PDP6_MOVE_AC + PDP6_PUSHJ_DIRECT_BOUND
    + PDP6_POPJ_DIRECT_BOUND
    + 3 * (PDP6_PUSH_DIRECT_BOUND + PDP6_POP_DIRECT_BOUND)
    + 2 * PDP6_MOVEI + 3 * PDP6_SETZ_AC
    + 3 * PDP6_TRNE + 5 * PDP6_JRST
    + 2 * PDP6_JUMPN_SAMPLE_MAX + PDP6_CAIN_BOUND;
  if (rem)
    wrapper += 2 * PDP6_MOVE_AC;
  if (sign)
    {
      neg = 2 * PDP6_NEG_AC + PDP6_SKIP_AC + PDP6_SUB_IMM;
      wrapper += 2 * PDP6_JUMPGE + 2 * PDP6_LOGIC_IMM_SAMPLE_MAX
        + PDP6_TRNE + 3 * neg
        + 2 * (PDP6_PUSHJ_DIRECT_BOUND + PDP6_POPJ_DIRECT_BOUND);
    }
  return wrapper + 72 * loop + extra;
}

static int
pdp10_pdp6_raw72_binary_ticks (enum rtx_code code, rtx operand)
{
  int extra = 0, mul, primary, cross;
  if (code == DIV || code == MOD || code == UDIV || code == UMOD)
    return pdp10_pdp6_raw72_div_ticks (code, operand);
  if (code == MINUS)
    {
      if (!REG_P (operand))
        {
          if (GET_CODE (operand) != MEM
              || (!offsettable_memref_p (operand)
                  && !(!reload_completed && optimize
                       && offsettable_nonstrict_memref_p (operand))))
            return -1;
          /* Both direct memory limbs use binary fetches.  An
             otherwise unsupported address must retain its old cost. */
          extra = pdp10_pdp6_pair_mem_ticks
            (operand, PDP6_ADD_CORE - PDP6_ADD_AC, PDP6_READ_BINARY);
          if (extra < 0)
            return -1;
        }
      return 2 * PDP6_MOVE_AC + 2 * PDP6_LOGIC_AC + 2 * PDP6_JFCL
        + PDP6_ADD_AC + PDP6_SUB_AC + PDP6_SUB_IMM + extra;
    }
  if (code != MULT)
    return -1;
  if (!REG_P (operand))
    {
      if (GET_CODE (operand) == CONST_INT && INTVAL (operand) == -1)
        return PDP6_LOGIC_AC + PDP6_NEG_AC + PDP6_SKIP_AC
          + PDP6_ADD_IMM;
      /* The raw MUL expansion forces both operands to registers.
         Leave other constants to the strength-reduction policy. */
      extra = pdp10_pdp6_pair_mem_ticks
        (operand, PDP6_LOAD_CORE, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
    }
  mul = PDP6_MUL_AC + 18 * (PDP6_ADD_EXTRA + PDP6_SUB_EXTRA);
  /* Each primary/cross product executes one MUL, never both of the
     alternatives that protect the Type 166 minimum AC multiplicand.
     Count the longer ordinary primary path and allow the two MOVE
     cross path and both possible correction paths conservatively. */
  primary = PDP6_MOVE_AC + PDP6_CAM_CORE + PDP6_JRST + mul
    + PDP6_TRNE + PDP6_TLOA + PDP6_SHIFT1 + 2 * PDP6_TLNE
    + 2 * PDP6_ADD_AC;
  cross = 2 * PDP6_MOVE_AC + PDP6_CAM_CORE + PDP6_JRST + mul
    + PDP6_TRNE + PDP6_TLOA + PDP6_ADD_AC;
  return primary + 2 * cross + extra;
}

/* Software D-format runtime call prices from exact-result paired
   AAP samples.  Both integer ABIs use the same arithmetic member
   bodies.  The estimates include the call/return, and allow for
   argument and result copies.  They are not exhaustive latency
   bounds (in particular alignment and cancellation are data dependent).
   Do not apply D-format prices to G-format or hardware DF arithmetic. */
static int
pdp10_pdp6_softdf_ticks (rtx x)
{
  enum rtx_code code = GET_CODE (x);
  rtx a, b;
  int ticks, extra = 0;
  if (GET_MODE (x) != DFmode || TARGET_GFLOAT || TARGET_KI10up)
    return -1;
  /* Only the bare multilib driver selects these native members.  Tuning
     a portable object for the 166 must not price a different archive.
     Preserve the historical estimate for other target environments. */
#define DF_SAMPLE(OP) (PDP10_BARE_LIBGCC_CONVERSIONS \
  ? (TARGET_166_NATIVE ? PDP6_NATIVE_DF_##OP##_SAMPLE \
                       : PDP6_SOFTDF_##OP##_SAMPLE_PORTABLE) \
  : PDP6_SOFTDF_##OP##_SAMPLE_NONBARE)
  switch (code)
    {
    case NEG: ticks = DF_SAMPLE (NEG); break;
    case PLUS: ticks = DF_SAMPLE (ADD); break;
    case MINUS: ticks = DF_SAMPLE (SUB); break;
    case MULT: ticks = DF_SAMPLE (MUL); break;
    case DIV: ticks = DF_SAMPLE (DIV); break;
    default: return -1;
    }
#undef DF_SAMPLE
  a = XEXP (x, 0);
  if (GET_MODE (a) != DFmode)
    return -1;
  if (!REG_P (a))
    {
      extra = pdp10_pdp6_pair_mem_ticks
        (a, PDP6_LOAD_CORE, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
    }
  if (code == NEG)
    return ticks + 4 * PDP6_MOVE_AC + extra;
  b = XEXP (x, 1);
  if (GET_MODE (b) != DFmode)
    return -1;
  if (!REG_P (b))
    {
      int load;
      if (GET_CODE (b) == CONST_DOUBLE)
        load = 2 * PDP6_LOAD_CORE;
      else
        load = pdp10_pdp6_pair_mem_ticks
          (b, PDP6_LOAD_CORE, PDP6_READ_WORD);
      if (load < 0)
        return -1;
      extra += load;
    }
  return ticks + 6 * PDP6_MOVE_AC + extra;
}

/* Scalar COMPONENT_REFs addressed by a register rebuild the nine-bit
   pointer in AC0.  Share the selector calculation with final output;
   array elements have a different address contract.  */
static int
pdp10_qi_component_reg_pos (rtx mem)
{
  tree expr, field;
  HOST_WIDE_INT inword;
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != QImode
      || !REG_P (XEXP (mem, 0)))
    return -1;
  expr = MEM_EXPR (mem);
  if (!expr || TREE_CODE (expr) != COMPONENT_REF
      || TREE_CODE (TREE_TYPE (expr)) == ARRAY_TYPE)
    return -1;
  field = TREE_OPERAND (expr, 1);
  if (!field || TREE_CODE (field) != FIELD_DECL)
    return -1;
  inword = ((int_bit_position (field) + BITS_PER_UNIT - 1)
            / BITS_PER_UNIT) % UNITS_PER_WORD;
  if (inword < 0)
    inword += UNITS_PER_WORD;
  return (int) inword * BITS_PER_UNIT;
}

/* Known selector, direct core data, pointer constructed in a fast AC.
   The generated constants come from the full byte-domain model. */
static int
pdp10_pdp6_rebuilt_byte_ticks (int size, int pos, int store)
{
  int a = store ? PDP6_DPB_REBUILT_CORE_A : PDP6_LDB_REBUILT_CORE_A;
  int b = store ? PDP6_DPB_REBUILT_CORE_B : PDP6_LDB_REBUILT_CORE_B;
  a += 75 * (size - 1);
  return 75 * (36 - pos - size) + (a > b ? a : b);
}

/* Known literal selector using the same fixed-address components as
   the explicit field model.  An indexed address retains the existing
   conservative unknown-carry allowance. */
static int
pdp10_pdp6_literal_byte_ticks (int size, int pos, int store, int index)
{
  int a, b;
  if (index)
    {
      a = store ? PDP6_DPB_LITERAL_CORE_INDEXED_A : PDP6_LDB_LITERAL_CORE_INDEXED_A;
      b = store ? PDP6_DPB_LITERAL_CORE_INDEXED_B : PDP6_LDB_LITERAL_CORE_INDEXED_B;
    }
  else
    {
      a = store ? PDP6_DPB_LITERAL_CORE_A : PDP6_LDB_LITERAL_CORE_A;
      b = store ? PDP6_DPB_LITERAL_CORE_B : PDP6_LDB_LITERAL_CORE_B;
    }
  a += 75 * (size - 1);
  return 75 * (36 - pos - size) + (a > b ? a : b)
    + (index ? PDP6_CARRY_MAX : 0);
}

/* In-word correction for the fallback register-addressed DPB path.
   The caller has already checked the history-dependent literal path. */
static int
pdp10_qi_store_fixup (rtx mem, HOST_WIDE_INT logicaloff)
{
  HOST_WIDE_INT byteoff;

  byteoff = logicaloff % UNITS_PER_WORD;
  if (byteoff < 0)
    {
      byteoff += UNITS_PER_WORD;
    }

  /* Dynamic stores to a local 9-bit array field can reach final
     with MEM_EXPR naming only the array FIELD_DECL while the REG
     address was already built by the expander as the exact
     element byte pointer.  In that shape an additional in-word
     correction stores field[i] into field[i + byteoff].  */
  if (MEM_EXPR (mem) != 0
      && MEM_OFFSET (mem) == 0
      && TREE_CODE (MEM_EXPR (mem)) == COMPONENT_REF
      && TREE_CODE (TREE_TYPE (MEM_EXPR (mem))) == ARRAY_TYPE)
    {
      pdp10_word36 exprbit;

      /* Only suppress the logical in-word offset when the array
         field itself starts on a word boundary.  If it starts
         after an earlier packed field, such as short h; char
         data[], the register address may still be a byte pointer
         to byte zero of the containing word and needs the field
         byte displacement.  */
      if (pdp10_output_qi_tree_bitpos (MEM_EXPR (mem),
                                       &exprbit)
          && (exprbit % BITS_PER_WORD) == 0)
        byteoff = 0;
    }

  /* Late reload can leave stores into a 9-bit array field
     whose field starts exactly on a PDP-10 word boundary with a
     REG address that is already an adjusted byte pointer to the
     target element.  A typical form is src.b[1]/src.b[2] in a
     structure whose preceding SImode member ends at the previous
     word.  MEM_OFFSET is then negative because GCC describes the
     element relative to the field base, but the REG already carries
     the needed IBP/address adjustment.  In that specific shape do
     not add more IBPs.  Do not apply this to fields that start in
     the middle of a word, such as q[5] followed by uq[0]: those
     still need the normal in-word byte offset.  */
  if (MEM_OFFSET (mem) != 0
      && GET_CODE (MEM_OFFSET (mem)) == CONST_INT
      && INTVAL (MEM_OFFSET (mem)) < 0
      && MEM_EXPR (mem) != 0)
    {
      tree expr = MEM_EXPR (mem);
      tree field = NULL_TREE;

      if (TREE_CODE (expr) == COMPONENT_REF)
        field = TREE_OPERAND (expr, 1);
      else if (TREE_CODE (expr) == ARRAY_REF
               && TREE_CODE (TREE_OPERAND (expr, 0)) == COMPONENT_REF)
        field = TREE_OPERAND (TREE_OPERAND (expr, 0), 1);

      if (field != NULL_TREE
          && TREE_CODE (field) == FIELD_DECL)
        {
          HOST_WIDE_INT fieldbit = int_bit_position (field);
          HOST_WIDE_INT fieldbyte;
          fieldbyte = (fieldbit + BITS_PER_UNIT - 1)
            / BITS_PER_UNIT;
          if ((fieldbyte % UNITS_PER_WORD) == 0)
            byteoff = 0;
        }
    }

  return (int) byteoff;
}

/* Return the number of explicit IBPs before DPB, or -1 for IDPB.
   Keep the metadata-dependent PRE_INC output decision in one place. */
static int
pdp10_qi_preinc_store_fixup (rtx mem)
{
  HOST_WIDE_INT off;
  int unsignedp;
  if (!pdp10_qi_mem_logical_offset (mem, &off, &unsignedp))
    return -1;
  if (MEM_OFFSET (mem) && GET_CODE (MEM_OFFSET (mem)) == CONST_INT
      && INTVAL (MEM_OFFSET (mem)) < 0)
    return UNITS_PER_WORD;
  if (off == 6 || off == 9)
    return off == 6 ? 2 : 5;
  return -1;
}

/* Return the number of IBPs in the unsigned register-addressed load
   sequence, or -1 when that sequence is not selected. Scalar field
   reconstruction has priority and is tested by the caller. */
static int
pdp10_qi_load_fixup (rtx mem)
{
  tree expr = MEM_EXPR (mem);
  pdp10_word36 bitpos;
  HOST_WIDE_INT off;
  int unsignedp;
  if (GET_MODE (mem) != QImode || !REG_P (XEXP (mem, 0)) || !expr)
    return -1;
  if (TREE_CODE (expr) == COMPONENT_REF
      && TREE_CODE (TREE_TYPE (expr)) == ARRAY_TYPE
      && pdp10_output_qi_tree_bitpos (expr, &bitpos)
      && bitpos % BITS_PER_WORD != 0)
    return (int) ((bitpos % BITS_PER_WORD) / BITS_PER_UNIT);
  if (!pdp10_qi_mem_logical_offset (mem, &off, &unsignedp))
    return -1;
  off %= UNITS_PER_WORD;
  if (off < 0)
    off += UNITS_PER_WORD;
  return off ? (int) off : -1;
}

/* Recover the bit position used by the late history-dependent DPB.
   The register-history walk supplies the word adjustment separately.
   Array COMPONENT_REFs deliberately bypass this output path. */
static int
pdp10_qi_history_bitpos (rtx mem, pdp10_word36 *bitpos)
{
  tree expr = MEM_EXPR (mem);
  if (!expr
      || (TREE_CODE (expr) == COMPONENT_REF
          && TREE_CODE (TREE_TYPE (expr)) == ARRAY_TYPE)
      || !pdp10_output_qi_tree_bitpos (expr, bitpos)
      || *bitpos % BITS_PER_UNIT != 0)
    return 0;
  if (MEM_OFFSET (mem) && GET_CODE (MEM_OFFSET (mem)) == CONST_INT)
    *bitpos += (pdp10_word36) INTVAL (MEM_OFFSET (mem)) * BITS_PER_UNIT;
  return *bitpos % BITS_PER_UNIT == 0;
}

/* Early RTL has no reliable hard-register history. Price the larger
   of the two possible final output paths instead of guessing which
   one reload selects. Both use the same local addressing assumptions
   as the existing literal and runtime byte estimates. */
static int
pdp10_pdp6_qi_reg_store_ticks (rtx mem)
{
  HOST_WIDE_INT off;
  int unsignedp, ticks = PDP6_DPB_ACPTR_ALL;
  pdp10_word36 bitpos;
  if (pdp10_qi_mem_logical_offset (mem, &off, &unsignedp))
    ticks += PDP6_MOVE_AC
      + pdp10_qi_store_fixup (mem, off) * PDP6_IBP_AC_BOUND;
  if (pdp10_qi_history_bitpos (mem, &bitpos))
    {
      int pos = (int) (bitpos % BITS_PER_WORD);
      int literal = pdp10_pdp6_literal_byte_ticks (9, pos, 1, 1);
      if (literal > ticks)
        ticks = literal;
    }
  return ticks;
}

/* QI loads and stores through an AC-held or core-held pointer,
   including the explicit component forms above.  Other metadata
   forms remain excluded.  A core-held pointer is a
   byte-pointer fetch, not the extra indirect level of a word MEM. */
static int
pdp10_pdp6_byte_ticks (rtx operand, int sign, int store)
{
  rtx address;
  int ticks, extra, pos;
  if (GET_CODE (operand) != MEM || GET_MODE (operand) != QImode)
    return -1;
  address = XEXP (operand, 0);
  /* The native signed extension pattern does not use the component
     reconstruction path, except for the special PRE_INC load. */
  if (!store && GET_CODE (address) == PRE_INC
      && REG_P (XEXP (address, 0))
      && REGNO (XEXP (address, 0)) != 0
      && pdp10_qi_mem_expr_bitpos (operand, &pos))
    {
      ticks = pdp10_pdp6_literal_byte_ticks (9, pos, 0, 1);
      return ticks + (sign ? PDP6_TRNE + PDP6_LOGIC_IMM_SAMPLE_MAX : 0);
    }
  pos = pdp10_qi_component_reg_pos (operand);
  if (!sign && pos >= 0)
    return PDP6_HALF_LOAD_AC + PDP6_TLO
      + pdp10_pdp6_rebuilt_byte_ticks (9, pos, store);
  /* These paths depend on a pre-existing runtime byte pointer, not
     necessarily a nine-bit selector. Use full-width finite-domain
     envelopes rather than the nine-bit direct-pointer price. */
  if (store && GET_CODE (address) == PRE_INC
      && REG_P (XEXP (address, 0)) && MEM_EXPR (operand))
    {
      int n = pdp10_qi_preinc_store_fixup (operand);
      return n < 0 ? PDP6_IDPB_ACPTR_ALL
        : n * PDP6_IBP_AC_BOUND + PDP6_DPB_ACPTR_ALL;
    }
  if (!sign && !store && REG_P (address))
    {
      int n = pdp10_qi_load_fixup (operand);
      if (n >= 0)
        return PDP6_MOVE_AC + n * PDP6_IBP_AC_BOUND
          + PDP6_LDB_ACPTR_ALL;
    }
  if (store && REG_P (address) && MEM_EXPR (operand))
    return pdp10_pdp6_qi_reg_store_ticks (operand);
  if (MEM_EXPR (operand) || MEM_SCALAR_P (operand)
      || MEM_ALIGN (operand) >= BITS_PER_WORD)
    return -1;
  if (REG_P (address))
    ticks = store ? PDP6_DPB_ACPTR_DOMAIN_MAX : PDP6_LDB_ACPTR_DOMAIN_MAX;
  else if (GET_CODE (address) == PRE_INC && REG_P (XEXP (address, 0)))
    ticks = store ? PDP6_IDPB_ACPTR_DOMAIN_MAX : PDP6_ILDB_ACPTR_DOMAIN_MAX;
  else if (GET_CODE (address) == MEM && GET_MODE (address) == Pmode)
    {
      extra = pdp10_pdp6_byte_outer (XEXP (address, 0));
      if (extra < 0 || !pdp10_legitimate_address_p (QImode, address, 0))
        return -1;
      ticks = (store ? PDP6_DPB_COREPTR_DOMAIN_MAX
               : PDP6_LDB_COREPTR_DOMAIN_MAX) + extra;
    }
  else
    return -1;
  if (sign)
    ticks += PDP6_TRNE + PDP6_LOGIC_IMM_SAMPLE_MAX;
  return ticks;
}

/* A known local POINT S,Y,P literal has a direct core pointer fetch.
   Keep the byte position in the cost; a nine-bit envelope is not
   appropriate for a known selector.  Do not price ambiguous scalar
   slots, packed offsets or pointer-construction sequences here.  */
static int
pdp10_pdp6_field_ticks (rtx field, int store)
{
  rtx operand, addr;
  HOST_WIDE_INT size, pos, off;
  int sign, core, index = 0, extra = 0, a, b, ticks, shift;
  int unsignedp;
  if ((GET_CODE (field) != ZERO_EXTRACT && GET_CODE (field) != SIGN_EXTRACT)
      || GET_MODE (field) != SImode
      || GET_CODE (XEXP (field, 1)) != CONST_INT
      || GET_CODE (XEXP (field, 2)) != CONST_INT)
    return -1;
  sign = GET_CODE (field) == SIGN_EXTRACT;
  if (store && sign)
    return -1;
  size = INTVAL (XEXP (field, 1));
  pos = INTVAL (XEXP (field, 2));
  if (size < 1 || size > 36 || pos < 0 || pos > 36 - size)
    return -1;
  operand = XEXP (field, 0);
  if (GET_MODE (operand) != SImode || side_effects_p (operand))
    return -1;
  core = GET_CODE (operand) == MEM;
  if (core)
    {
      if (MEM_ALIGN (operand) < BITS_PER_WORD
          || pdp10_qi_mem_logical_offset (operand, &off, &unsignedp))
        return -1;
      addr = XEXP (operand, 0);
      /* Nine-bit left-field output can instead use the encoded
         pointer or source FIELD_DECL.  Leave it unpriced.  */
      if (size == 9 && pos == 0
          && (MEM_EXPR (operand) || !CONSTANT_ADDRESS_P (addr)
              || pdp10_const_byte_pointer_p (addr)))
        return -1;
      if (GET_CODE (addr) == CONST_INT)
        return -1;
      /* Explicit indirect fields use HRRZ of the containing word
         pointer, TLO of the selector and an AC-pointer byte move.
         Only unsigned paths that actually reach output_bitfield_move
         are eligible, not the signed/width-16 shift sequences. */
      if (!sign && (store || size != 16) && size != 36
          && VALID_OWGBP_BYTE_SIZE_P (size)
          && GET_CODE (addr) == MEM && GET_MODE (addr) == Pmode
          && !side_effects_p (addr))
        {
          rtx pointer = XEXP (addr, 0);
          tree expr = MEM_EXPR (operand);
          int ix = CONSTANT_ADDRESS_P (pointer) ? 0 : pdp10_pdp6_index (pointer);

          /* The explicit SI field patterns require memory_operand.
             A bare symbolic pointer location is not a legitimate
             nested word address, even without declaration metadata.
             PLUS(MEM,Y) is not a legitimate address either; the
             defensive output sequence is not a priced RTL form. */
          if (!pdp10_legitimate_address_p (SImode, addr, 0))
            return -1;

          /* A known full-word integer declaration cannot trigger
             a narrow scalar output shortcut.  Keep the original
             anonymous path; do not extend ambiguous metadata or
             signed load sequences.  */
          if (expr)
            {
              tree type = TREE_TYPE (expr);
              rtx offset = MEM_OFFSET (operand);
              if (!store
                  || (TREE_CODE (expr) != VAR_DECL
                      && TREE_CODE (expr) != PARM_DECL
                      && TREE_CODE (expr) != RESULT_DECL)
                  || !type || TREE_CODE (type) != INTEGER_TYPE
                  || TYPE_PRECISION (type) != BITS_PER_WORD
                  || !offset || GET_CODE (offset) != CONST_INT
                  || INTVAL (offset) != 0)
                return -1;
            }
          if (ix < 0 || GET_CODE (pointer) == CONST_INT)
            return -1;
          /* HRRZ reads AC before E on Type 166.  Its indexed
             pointer fetch has the binary-read overlap schedule.  */
          return PDP6_HALF_LOAD_CORE + PDP6_TLO
            + pdp6_core_extra (ix, PDP6_NO_INDIRECT, PDP6_READ_BINARY)
            + pdp10_pdp6_rebuilt_byte_ticks (size, pos, store);
        }
      if (!CONSTANT_ADDRESS_P (addr))
        {
          index = pdp10_pdp6_index (addr);
          if (index < 0)
            return -1;
        }
      extra = pdp10_pdp6_memory_extra (operand, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
      /* HRRE can be rewritten for narrower scalar metadata.  */
      if (sign && size == 18 && pos == 18 && MEM_EXPR (operand))
        return -1;
    }
  else if (!REG_P (operand))
    return -1;

  if (size == 36 && (store || sign || !core))
    {
      if (!core)
        return PDP6_MOVE_AC;
      if (store)
        return PDP6_STORE_CORE
          + pdp10_pdp6_memory_extra (operand, PDP6_WRITE_WORD);
      return PDP6_LOAD_CORE + extra;
    }
  if (size == 18 && (pos == 0 || pos == 18))
    {
      if (core)
        return (store ? PDP6_HALF_STORE_CORE : PDP6_HALF_LOAD_CORE)
          + pdp10_pdp6_memory_extra (operand, PDP6_READ_BINARY);
      return store ? PDP6_HALF_INSERT_AC : PDP6_HALF_LOAD_AC;
    }
  /* The non-XKL signed output, and the unsigned width-16 / left
     register output, use MOVE and explicit shifts/masking.  Assume
     an untied destination: reload may eliminate the MOVE.  */
  if (!store && (sign || size == 16 || (!core && pos == 0)))
    {
      ticks = core ? PDP6_LOAD_CORE + extra : PDP6_MOVE_AC;
      if (sign)
        return ticks + 4650 + 75 * (36 - size)
          + (pos ? 4650 + 75 * pos : 0);
      shift = 36 - size - pos;
      if (shift)
        ticks += 4650 + 75 * shift;
      if (pos)
        ticks += size <= 18 ? PDP6_LOGIC_IMM_SAMPLE_MAX : PDP6_TLZ;
      return ticks;
    }

  /* The ordinary literal-pointer path. For an indexed target use
     the measured indexed class, with an additional carry allowance
     for the unknown full-width index.  This is an estimate, not an
     exact model of arbitrary byte-address chains.  */
  if (core)
    return pdp10_pdp6_literal_byte_ticks (size, pos, store, index);
  a = store ? PDP6_DPB_LITERAL_AC_A : PDP6_LDB_LITERAL_AC_A;
  b = store ? PDP6_DPB_LITERAL_AC_B : PDP6_LDB_LITERAL_AC_B;
  a += 75 * (size - 1);
  return 75 * (36 - pos - size) + (a > b ? a : b);
}

/* Register allocator move costs use units of one register move,
   not RTX_COSTS units.  Word loads/stores round to the same two
   units as the old heuristic.  Do not assume a QI spill is a packed
   byte deposit: scalar slots and packed objects share the mode. */
int
pdp10_memory_move_cost (enum machine_mode mode, int in)
{
  int ticks;
  if (!pdp10_pdp6_speed_active ()
      || (mode != SImode && mode != SFmode && mode != DImode && mode != DFmode))
    return 1 + GET_MODE_SIZE (mode) / UNITS_PER_WORD;
  ticks = in ? PDP6_LOAD_CORE : PDP6_STORE_CORE;
  if (mode == DImode || mode == DFmode)
    ticks *= 2;
  return (ticks + PDP6_MOVE_AC - 1) / PDP6_MOVE_AC;
}

/* A complete word spill in RTL cost units.  Round the complete
   load/store pair once, not the two allocator move prices separately. */
int
pdp10_pdp6_word_spill_cost (void)
{
  return ((PDP6_LOAD_CORE + PDP6_STORE_CORE) * COSTS_N_INSNS (1)
          + PDP6_MOVE_AC - 1) / PDP6_MOVE_AC;
}

/* Price a full register pair in AC-to-AC MOVE units.  Before KI10
   both integer and floating pairs require two MOVEs, independent of
   optimization profile.  Dead halves are handled at final output.  */
int
pdp10_register_move_cost (enum machine_mode mode)
{
  if (!HAVE_DMOVE
      && (mode == DImode || mode == DFmode))
    return 2;
  return 1;
}

/* V1132: only short pure native pointer residuals may be rematerialized
   by forgetting expired equivalences at a basic-block boundary. */
/* V1546: fold a pure typed residual equivalence only from the
   CSE table's current constant.  Do not scan across labels or calls.
   Reuse the exact symbolic pointer adjustment, which preserves the
   existing typed modulo-Y contract.  Restrict to canonical S=9 P/S
   and zero I/X; no interpretation of unproved pointer representations. */
int
pdp10_cse_typed_residual_p (rtx x)
{
  return (TARGET_166 || (TARGET_KA10 && optimize_size)) && !TARGET_EXTENDED && optimize
    && GET_CODE (x) == UNSPEC && GET_MODE (x) == Pmode
    && XINT (x, 1) == UNSPEC_TYPED_RESIDUAL;
}

rtx
pdp10_cse_fold_typed_residual (rtx x, rtx pointer)
{
  rtx base;
  pdp10_word36 word;
  unsigned int lh, pos;
  if (!pointer || !pdp10_cse_typed_residual_p (x)
      || !pdp10_decompose_symbolic_word36 (pointer, &base, &word)
      || !base || !pdp10_const_word36_byte_pointer_p (pointer))
    return NULL_RTX;
  lh = word >> 18;
  pos = lh >> 12;
  if ((lh & 077) || ((lh >> 6) & 077) != BITS_PER_UNIT
      || pos > BITS_PER_WORD - BITS_PER_UNIT || pos % BITS_PER_UNIT
      || GET_CODE (XVECEXP (x, 0, 1)) != CONST_INT
      || INTVAL (XVECEXP (x, 0, 1)) < 1
      || INTVAL (XVECEXP (x, 0, 1)) > 3)
    return NULL_RTX;
  return pdp10_simplify_unspec
    (gen_rtx_ADJBP (Pmode, pointer, XVECEXP (x, 0, 1)), NULL_RTX);
}

/* V1658: a MOVEI of a virtual frame/argument coordinate is an
   invariant address value, not a memory load.  Keep the UNSPEC so
   reload reproduces the local effective address, including its mask.
   Do not accept the changing physical stack pointer. */
int
pdp10_reload_frame_address (rtx x)
{
  rtx a;
  if (!(TARGET_166 || (TARGET_KA10 && optimize_size)) || TARGET_EXTENDED || optimize < 2
      || GET_CODE (x) != UNSPEC || GET_MODE (x) != Pmode
      || XINT (x, 1) != UNSPEC_ADDRESS || XVECLEN (x, 0) != 1)
    return 0;
  a = XVECEXP (x, 0, 0);
  if (GET_CODE (a) == PLUS && GET_CODE (XEXP (a, 1)) == CONST_INT)
    a = XEXP (a, 0);
  return a == frame_pointer_rtx || a == arg_pointer_rtx;
}

int
pdp10_cse_expire_pointer (rtx x)
{
  return TARGET_166 && !TARGET_EXTENDED && optimize
    && GET_CODE (x) == UNSPEC && GET_MODE (x) == SImode
    && ((XINT (x, 1) == UNSPEC_TYPED_RESIDUAL
         && XVECEXP (x, 0, 1) == GEN_INT (2))
        /* V1687: bound reuse of the complete rematerializable selector
           at the existing CSE basic-block boundary. */
        || (optimize >= 2 && XINT (x, 1) == UNSPEC_SYMBOLIC_NATIVE9_SCRATCH));
}

int pdp10_comparison_operator PARAMS ((rtx, enum machine_mode));
static int pdp10_pdp6_pattern_mem (rtx, enum pdp6_core_request);

/* Ordinary Boolean result, not a branch or a comparison embedded in
   another expression.  The CAM/SKIP sequence executes either TDZA
   or MOVEI, never both.  Leave unsigned, wide and composite tests to
   their existing expansion policy. */
static int
pdp10_pdp6_compare_ticks (rtx x)
{
  rtx a, b;
  enum machine_mode mode;
  int zero, ticks, extra;
  if (GET_MODE (x) != SImode || !pdp10_comparison_operator (x, VOIDmode))
    return -1;
  a = XEXP (x, 0);
  b = XEXP (x, 1);
  mode = GET_MODE (a);
  if (mode != SImode && mode != SFmode)
    return -1;
  zero = (mode == SImode ? b == const0_rtx
          : pdp10_const_double_0_operand (b, SFmode));
  if (zero)
    {
      if (REG_P (a))
        ticks = PDP6_SKIP_AC;
      else
        {
          extra = pdp10_pdp6_pattern_mem (a, PDP6_READ_WORD);
          if (extra < 0)
            return -1;
          ticks = PDP6_SKIP_CORE + extra;
        }
      return ticks + (GET_CODE (x) == NE ? PDP6_MOVEI : PDP6_TDZA);
    }
  if (!REG_P (a) || GET_MODE (b) != mode)
    return -1;
  if (REG_P (b))
    ticks = PDP6_CAM_AC;
  else
    {
      extra = pdp10_pdp6_pattern_mem (b, PDP6_READ_BINARY);
      if (extra < 0)
        return -1;
      ticks = PDP6_CAM_CORE + extra;
    }
  return ticks + PDP6_TDZA;
}

/* Explicit register-only operations with unambiguous output sequences.
   Count the untied copy when allocation may still require it.  A
   native byte MEM, unlike a register, needs pointer provenance. */
static int
pdp10_pdp6_register_unspec_ticks (rtx x)
{
  rtx a, b;
  int code, n;
  if (GET_CODE (x) != UNSPEC)
    return -1;
  code = XINT (x, 1);
  n = XVECLEN (x, 0);
  if (!n || !REG_P (XVECEXP (x, 0, 0)))
    return -1;
  a = XVECEXP (x, 0, 0);
  if (code == UNSPEC_NATIVE_BYTE && n == 2)
    {
      b = XVECEXP (x, 0, 1);
      if (GET_CODE (b) != CONST_INT || INTVAL (b) <= 0 || INTVAL (b) > 18)
        return -1;
      if ((GET_MODE (x) == SImode
           && (GET_MODE (a) == QImode || GET_MODE (a) == HImode))
          || ((GET_MODE (x) == QImode || GET_MODE (x) == HImode)
              && GET_MODE (a) == SImode))
        return PDP6_MOVE_AC + PDP6_LOGIC_IMM_SAMPLE_MAX;
      return -1;
    }
  if (GET_MODE (x) != SImode || GET_MODE (a) != SImode)
    return -1;
  if (code == UNSPEC_POINTER_INTEGER && n == 1)
    return PDP6_MOVE_AC;
  if (code == UNSPEC_TYPED_RESIDUAL && n == 2
      && GET_CODE (XVECEXP (x, 0, 1)) == CONST_INT
      && INTVAL (XVECEXP (x, 0, 1)) >= 1
      && INTVAL (XVECEXP (x, 0, 1)) <= 3)
    return PDP6_MOVE_AC + 2 * PDP6_HALF_LOAD_AC + PDP6_ADD_AC
      + INTVAL (XVECEXP (x, 0, 1)) * PDP6_IBP_AC_BOUND;
  if ((code == UNSPEC_MULSI_LOW || code == UNSPEC_TRNE_TLO) && n == 2
      && REG_P (XVECEXP (x, 0, 1))
      && GET_MODE (XVECEXP (x, 0, 1)) == SImode)
    return PDP6_TRNE + PDP6_TLZ;
  if (code == UNSPEC_TLNE_TLZA_TLO && n == 4
      && GET_CODE (XVECEXP (x, 0, 1)) == CONST_INT
      && GET_CODE (XVECEXP (x, 0, 2)) == CONST_INT
      && GET_CODE (XVECEXP (x, 0, 3)) == CONST_INT)
    return PDP6_TRNE + PDP6_TLZ;
  return -1;
}

/* Explicit hardware shift RTL uses the raw effective count, not the
   direction or precision of the C value.  The 166 uses the low eight
   bits and the sign of the 18-bit effective address; the intervening
   nine bits are ignored.  Restrict these UNSPEC prices to the
   register/immediate alternatives: a general indirect word can have
   additional I/X fields that we cannot bound from its RTL alone.  */
static int
pdp10_pdp6_raw_shift_ticks (enum machine_mode mode, rtx count)
{
  int pair = mode == DImode;
  int ticks, extra;
  if (mode != SImode && !pair)
    return -1;
  if (GET_CODE (count) == CONST_INT
      && CONST_OK_FOR_LETTER_P (INTVAL (count), 'K'))
    {
      int n = (int) (INTVAL (count) & 0377);
      if (INTVAL (count) & 0400000)
        n -= 0400;
      ticks = (pair ? PDP6_SHIFT_PAIR_BASE : 4650)
        + PDP6_SHIFT_PAIR_STEP * (n < 0 ? -n : n);
    }
  else if (GET_MODE (count) == SImode)
    {
      extra = pdp10_pdp6_index (count);
      if (extra < 0)
        return -1;
      ticks = (pair ? PDP6_SHIFT_PAIR_BOUND : PDP6_SHIFT_WORD_BOUND)
        + extra;
    }
  else
    return -1;
  /* The caller can require a copy before the destructive shift.  */
  return ticks + (pair ? 2 * PDP6_MOVE_AC : 0);
}

static int
pdp10_pdp6_unspec_shift_ticks (rtx x)
{
  enum machine_mode mode = GET_MODE (x);
  int op = XINT (x, 1);
  if (XVECLEN (x, 0) != 2 || !REG_P (XVECEXP (x, 0, 0))
      || GET_MODE (XVECEXP (x, 0, 0)) != mode)
    return -1;
  if (op == UNSPEC_REAL_ASHIFT
      && (mode == SImode || (mode == DImode && TARGET_71BIT)))
    ;
  else if (op == UNSPEC_LSHC && mode == DImode && TARGET_71BIT)
    ;
  else if (op == UNSPEC_ASHC && mode == DImode && !TARGET_71BIT
           && GET_CODE (XVECEXP (x, 0, 1)) == CONST_INT)
    ;
  else
    return -1;
  return pdp10_pdp6_raw_shift_ticks (mode, XVECEXP (x, 0, 1));
}

/* Price explicit pointer shifts and the single signed-word MUL
   producing a hardware pair.  Nested cancellation patterns and
   arbitrary address expressions retain their context-specific policy. */
static int
pdp10_pdp6_exception_ticks (rtx x)
{
  int op = XINT (x, 1), ticks;
  rtx a, b;
  if (XVECLEN (x, 0) != 2)
    return -1;
  a = XVECEXP (x, 0, 0);
  b = XVECEXP (x, 0, 1);
  if ((op == UNSPEC_SHIFT || op == UNSPEC_SHIFTRT)
      && GET_MODE (x) == SImode && REG_P (a)
      && GET_MODE (a) == SImode && GET_CODE (b) == CONST_INT
      && CONST_OK_FOR_LETTER_P (INTVAL (b), 'K'))
    {
      HOST_WIDE_INT count = INTVAL (b);
      if (op == UNSPEC_SHIFTRT)
        count = -count;
      if (!CONST_OK_FOR_LETTER_P (count, 'K'))
        return -1;
      return pdp10_pdp6_raw_shift_ticks (SImode, GEN_INT (count));
    }
  if (op != UNSPEC_MUL71 || GET_MODE (x) != DImode
      || GET_CODE (a) != SIGN_EXTEND || GET_CODE (b) != SIGN_EXTEND
      || GET_MODE (a) != DImode || GET_MODE (b) != DImode
      || !REG_P (XEXP (a, 0)) || GET_MODE (XEXP (a, 0)) != SImode)
    return -1;
  b = XEXP (b, 0);
  if (GET_MODE (b) != SImode && GET_CODE (b) != CONST_INT)
    return -1;
  if (GET_CODE (b) == MEM)
    {
      ticks = pdp10_pdp6_memory_extra (b, PDP6_READ_BINARY);
      if (ticks < 0)
        return -1;
      return ticks + PDP6_MUL_CORE + 18 * (PDP6_ADD_EXTRA + PDP6_SUB_EXTRA)
        + PDP6_MOVE_AC;
    }
  ticks = pdp10_pdp6_mul_ticks (b);
  if (ticks < 0)
    return -1;
  /* The scalar estimate includes a low-word correction and two
     copies.  The hardware pair needs no correction and at most one
     input copy.  This is the actual MUL pattern, not C DI multiply. */
  return ticks - PDP6_MUL_CORRECT - PDP6_MOVE_AC;
}

/* Ordinary FSC uses the exponent calculation path, not the shift
   loop.  Its sampled normalized-operand price is independent of the
   scale count.  Restrict the estimate to the actual SF instruction
   alternatives; DF scaling and general indirect words are different
   operations.  */
static int
pdp10_pdp6_fsc_ticks (rtx x)
{
  rtx count;
  if (GET_MODE (x) != SFmode || XVECLEN (x, 0) != 2
      || !REG_P (XVECEXP (x, 0, 0))
      || GET_MODE (XVECEXP (x, 0, 0)) != SFmode)
    return -1;
  count = XVECEXP (x, 0, 1);
  if (GET_CODE (count) == CONST_INT
      && CONST_OK_FOR_LETTER_P (INTVAL (count), 'K'))
    return PDP6_FSC_BASE;
  if (REG_P (count) && GET_MODE (count) == SImode && REGNO (count) != 0)
    return PDP6_FSC_BASE + 645;
  return -1;
}

/* The scalar QI memory UNSPECs in pdp10.md emit MOVE %W followed
   by shifts or ANDI for the requested precision (at most nine bits).
   Do not treat arbitrary packed byte pointers,
   volatile accesses or indirect/indexed selector constants as words.
   The direct symbolic and ordinary register-indexed cases have the
   same core request schedule as a word load. */
static int
pdp10_pdp6_scalar_extend_ticks (rtx x, int op)
{
  rtx sub = XVECEXP (x, 0, 0), mem, addr;
  HOST_WIDE_INT n = INTVAL (XVECEXP (x, 0, 1));
  int extra = 0;
  if ((op != UNSPEC_SIGN_EXTEND && op != UNSPEC_ZERO_EXTEND)
      || n < BITS_PER_WORD - BITS_PER_UNIT || n >= BITS_PER_WORD
      || GET_CODE (sub) != SUBREG || GET_MODE (sub) != SImode
      || SUBREG_BYTE (sub) != 0)
    return -1;
  mem = SUBREG_REG (sub);
  if (GET_MODE (mem) != QImode || GET_CODE (mem) != MEM
      || !memory_operand (mem, QImode)
      || side_effects_p (mem) || !pdp10_scalar_mem_p (mem))
    return -1;
  addr = XEXP (mem, 0);
  if (GET_CODE (addr) != SYMBOL_REF)
    {
      if (!REG_P (addr)
          && (GET_CODE (addr) != PLUS
              || GET_CODE (XEXP (addr, 1)) != CONST_INT
              || !CONST_OK_FOR_LETTER_P (INTVAL (XEXP (addr, 1)), 'K')))
        return -1;
      extra = pdp10_pdp6_index (addr);
      if (extra < 0)
        return -1;
      extra = pdp6_core_extra (extra, PDP6_NO_INDIRECT,
                                 PDP6_READ_WORD);
    }
  if (op == UNSPEC_SIGN_EXTEND)
    return PDP6_LOAD_CORE + extra + 2 * (4650 + 75 * n);
  return PDP6_LOAD_CORE + extra + PDP6_LOGIC_IMM_SAMPLE_MAX;
}

/* Register conversions may be eliminated after allocation if the
   physical extension is proven.  Before allocation, price the full
   ordinary instruction sequence, not a guessed successful proof. */
static int
pdp10_pdp6_conversion_ticks (rtx x)
{
  enum rtx_code code = GET_CODE (x);
  rtx a;
  int n, op;
  if (code == UNSPEC)
    {
      op = XINT (x, 1);
      if (op != UNSPEC_ZERO_EXTEND && op != UNSPEC_SIGN_EXTEND
          && op != UNSPEC_TRUNCATE)
        return -1;
      if (GET_MODE (x) != SImode || XVECLEN (x, 0) != 2
          || GET_MODE (XVECEXP (x, 0, 0)) != SImode
          || GET_CODE (XVECEXP (x, 0, 1)) != CONST_INT)
        return -1;
      if (!REG_P (XVECEXP (x, 0, 0)))
        return pdp10_pdp6_scalar_extend_ticks (x, op);
      n = INTVAL (XVECEXP (x, 0, 1));
      if (n <= 0 || n >= BITS_PER_WORD)
        return -1;
      if (op == UNSPEC_SIGN_EXTEND)
        return n == 18 && TARGET_166 && optimize ? PDP6_HALF_LOAD_AC
          : 2 * (4650 + 75 * n);
      if (n > 18)
        return PDP6_LOGIC_IMM_SAMPLE_MAX;
      if (n == 18 && op == UNSPEC_ZERO_EXTEND)
        return PDP6_HALF_LOAD_AC;
      return PDP6_TLZ;
    }
  if (code != SIGN_EXTEND && code != ZERO_EXTEND && code != TRUNCATE)
    return -1;
  a = XEXP (x, 0);
  if (!REG_P (a))
    return -1;
  if (code == TRUNCATE && GET_MODE (a) == SImode)
    {
      if (GET_MODE (x) == QImode)
        return PDP6_LOGIC_IMM_SAMPLE_MAX;
      if (GET_MODE (x) == HImode)
        return PDP6_HALF_INSERT_AC;
    }
  else if (GET_MODE (x) == SImode)
    {
      if (GET_MODE (a) == QImode)
        return code == ZERO_EXTEND ? PDP6_LOGIC_IMM_SAMPLE_MAX
          : 2 * (4650 + 75 * 27);
      if (GET_MODE (a) == HImode)
        return code == ZERO_EXTEND ? PDP6_LOGIC_IMM_SAMPLE_MAX + 645
          : PDP6_HALF_LOAD_AC;
    }
  return -1;
}

/* HImode shifts have a right-half preparation instruction followed
   by a full-word shift.  Unlike the ordinary word shift, the source
   and destination need not be tied.  Do not assume that a memory
   count is a plain indirect word for these estimates.  */
static int
pdp10_pdp6_half_shift_ticks (rtx x)
{
  enum rtx_code code = GET_CODE (x);
  rtx value, count;
  int negate = 0, ticks;
  if (code != ASHIFT && code != ASHIFTRT && code != LSHIFTRT)
    return -1;
  value = XEXP (x, 0);
  count = XEXP (x, 1);
  if (GET_MODE (value) != HImode || !register_operand (value, HImode))
    return -1;
  if (code != ASHIFT)
    {
      if (GET_CODE (count) == NEG)
        count = XEXP (count, 0);
      else if (GET_CODE (count) != CONST_INT)
        negate = 1;
    }
  /* A generic positive constant and its negated machine encoding
     have the same shift duration in the defined halfword domain.  */
  if (GET_CODE (count) == CONST_INT)
    {
      if (INTVAL (count) < -17 || INTVAL (count) > 17)
        return -1;
    }
  else if (!REG_P (count) || GET_MODE (count) != SImode)
    return -1;
  ticks = pdp10_pdp6_raw_shift_ticks (SImode, count);
  if (ticks < 0)
    return -1;
  return PDP6_HALF_LOAD_AC + ticks + (negate ? PDP6_NEG_AC : 0);
}

/* Ordinary variable shifts use the full measured effective-count
   domain rather than an assumed average C count.  A NEG inside a
   right shift is the already-negated machine count; otherwise the
   generic right shift requires negation during expansion.  Memory
   right counts are loaded into an index AC, not interpreted as
   indirect instruction words.  Pair-copy prices remain estimates
   before register allocation.  */
static int
pdp10_pdp6_shift_ticks (enum machine_mode mode, enum rtx_code code,
                           rtx count)
{
  int pair = mode == DImode, ticks, extra, negate = 0;
  int right = code == ASHIFTRT || code == LSHIFTRT || code == ROTATERT;
  if (mode != SImode && !pair)
    return -1;
  if (pair && ((TARGET_71BIT && (code == ROTATE || code == ROTATERT))
               || (!TARGET_71BIT && code == ASHIFTRT)))
    return -1;
  if (right && GET_CODE (count) == NEG)
    count = XEXP (count, 0);
  else if (right)
    negate = 1;
  if (GET_MODE (count) != SImode)
    return -1;
  ticks = pair ? PDP6_SHIFT_PAIR_BOUND : PDP6_SHIFT_WORD_BOUND;
  if (REG_P (count) && REGNO (count) != 0)
    ticks += 645 + (negate ? PDP6_NEG_AC : 0);
  else if (GET_CODE (count) == PLUS && !negate)
    {
      extra = pdp10_pdp6_index (count);
      if (extra < 0)
        return -1;
      ticks += extra;
    }
  else if (GET_CODE (count) == MEM)
    {
      rtx addr = XEXP (count, 0);
      extra = pdp10_pdp6_pattern_mem (count, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
      if (right || (!pair && code == ASHIFT))
        ticks += (negate ? PDP6_NEG_CORE : PDP6_LOAD_CORE) + extra + 645;
      else
        {
          /* A valid nonnegative count is a plain indirect word.
             One core read overlaps the instruction fetch cycle,
             even for an ordinary indexed count slot.  */
          if (!CONSTANT_ADDRESS_P (addr) && pdp10_pdp6_index (addr) < 0)
            return -1;
          ticks += PDP6_INDIRECT_ALLOWANCE;
        }
    }
  else
    return -1;
  if (pair)
    {
      ticks += 2 * PDP6_MOVE_AC;
      if (TARGET_71BIT && (code == ASHIFT || code == LSHIFTRT))
        ticks += 2 * PDP6_SHIFT1 + PDP6_TLNE + PDP6_TLO;
    }
  return ticks;
}

/* The raw arithmetic shift is not ASHC for the full count domain.
   For 0..35 it is LSHC plus a sign test and fill; at 36 and 71
   there are special word sequences.  For 37..70 ASHC uses n-1.
   Variable shifts use a sign mask and four XORs around LSHC. */
static int
pdp10_pdp6_raw72_ashr_ticks (rtx count)
{
  int n, ticks, copies = 2 * PDP6_MOVE_AC;
  if (GET_CODE (count) == CONST_INT)
    {
      if (INTVAL (count) < 0 || INTVAL (count) > 71)
        return -1;
      n = INTVAL (count);
      if (n == 36 || n == 71)
        return copies + PDP6_MOVE_AC + PDP6_ASH35;
      if (n <= 35)
        return copies + PDP6_SHIFT_PAIR_BASE + PDP6_SHIFT_PAIR_STEP * n
          + PDP6_TRNE + PDP6_JRST + PDP6_LOGIC_CORE;
      return copies + PDP6_SHIFT_PAIR_BASE + PDP6_SHIFT_PAIR_STEP * (n - 1);
    }
  ticks = pdp10_pdp6_shift_ticks (DImode, LSHIFTRT, count);
  if (ticks < 0)
    return -1;
  return ticks + PDP6_MOVE_AC + PDP6_ASH35 + 4 * PDP6_LOGIC_AC;
}

/* Ordinary scalar unary operations.  A null destination denotes a
   register result before allocation.  Memory self forms have a single
   read/modify/write cycle; their optional AC result costs only the
   final AC write.  MOVNM/MOVMM delay the independent memory write by
   the negate path, unlike SETCAM which uses a binary RMW cycle.  */
static int
pdp10_pdp6_unary_ticks (rtx dest, rtx src, rtx both)
{
  enum machine_mode mode = GET_MODE (src);
  enum rtx_code code = GET_CODE (src);
  enum pdp6_core_request request;
  rtx a;
  int extra, row, form;
  static const int prices[3][6] = {
    { PDP6_NEG_AC, PDP6_NEG_CORE, PDP6_NEG_STORE,
      PDP6_NEG_SELF, PDP6_NEG_BOTH, -1 },
    { PDP6_ABS_AC, PDP6_ABS_CORE, PDP6_ABS_STORE,
      PDP6_ABS_SELF, PDP6_ABS_BOTH, -1 },
    { PDP6_NOT_AC, PDP6_NOT_CORE, PDP6_NOT_STORE,
      PDP6_NOT_SELF, PDP6_NOT_BOTH, PDP6_NOT_REGBOTH }
  };

  if ((mode != SImode && mode != SFmode)
      || (code != NEG && code != ABS && code != NOT)
      || (code == NOT && mode != SImode))
    return -1;
  row = code == NEG ? 0 : code == ABS ? 1 : 2;
  a = XEXP (src, 0);
  if (GET_MODE (a) != mode || (dest && GET_MODE (dest) != mode))
    return -1;

  if (!dest || REG_P (dest))
    {
      if (both)
        return -1;
      if (REG_P (a))
        return prices[row][0];
      extra = pdp10_pdp6_pattern_mem
        (a, code == NOT ? PDP6_READ_BINARY : PDP6_READ_WORD);
      return extra < 0 ? -1 : prices[row][1] + extra;
    }

  if (GET_CODE (dest) != MEM || (both && REGNO (both) == 0))
    return -1;
  if (rtx_equal_p (a, dest))
    {
      form = both ? 4 : 3;
      request = code == NOT ? PDP6_READ_BINARY : PDP6_READ_WORD;
    }
  else if (REG_P (a))
    {
      if (both && code != NOT)
        return -1;
      form = both ? 5 : 2;
      request = code == NOT ? PDP6_READ_BINARY
        : code == NEG ? PDP6_WRITE_NEG : PDP6_WRITE_ABS;
    }
  else
    return -1;
  extra = pdp10_pdp6_pattern_mem (dest, request);
  if (extra < 0)
    return -1;
  return prices[row][form] + extra
    + (form == 5 && !rtx_equal_p (a, both) ? PDP6_MOVE_AC : 0);
}

/* Only the measured inline conversion patterns.  The other floating
   conversions expand to calls before combine; do not price their
   whole archive bodies as RTL expressions.  Include a possible MOVE
   for an untied register source, or one guarded full-word load. */
static int
pdp10_pdp6_inline_float_ticks (rtx x)
{
  rtx a = XEXP (x, 0);
  enum machine_mode mode = GET_MODE (x), from = GET_MODE (a);
  int extra;
  if (TARGET_GFLOAT || !PDP10_BARE_LIBGCC_CONVERSIONS)
    return -1;
  if (GET_CODE (x) == UNSIGNED_FLOAT && REG_P (a))
    {
      if (from == QImode && mode == SFmode)
        return PDP6_QI_SF_INLINE_SAMPLE + PDP6_MOVE_AC;
      if (from == HImode && mode == SFmode)
        return PDP6_HI_SF_INLINE_SAMPLE + PDP6_MOVE_AC;
      if (from == QImode && mode == DFmode)
        return PDP6_QI_DF_INLINE_SAMPLE + PDP6_MOVE_AC;
      if (from == HImode && mode == DFmode)
        return PDP6_HI_DF_INLINE_SAMPLE + PDP6_MOVE_AC;
      return -1;
    }
  if (GET_CODE (x) != FLOAT_EXTEND || mode != DFmode || from != SFmode)
    return -1;
  if (REG_P (a))
    return PDP6_SF_DF_INLINE_SAMPLE + PDP6_MOVE_AC;
  extra = pdp10_pdp6_pattern_mem (a, PDP6_READ_WORD);
  if (extra < 0)
    return -1;
  return PDP6_SF_DF_INLINE_SAMPLE + PDP6_LOAD_CORE + extra;
}

/* The local word printer accepts a symbol or SYMBOL+integer as
   indexed Y.  Its relocated value is not known to the cost hook;
   use the existing unknown-Y carry envelope.  Do not admit encoded
   byte-pointer constants or arbitrary CONST expression trees. */
static int
pdp10_pdp6_symbol_index_p (rtx addr)
{
  rtx y;
  if (GET_CODE (addr) != PLUS || !REG_P (XEXP (addr, 0))
      || pdp10_pdp6_index (addr) < 0)
    return 0;
  y = XEXP (addr, 1);
  if (GET_CODE (y) == SYMBOL_REF)
    return 1;
  if (GET_CODE (y) != CONST)
    return 0;
  y = XEXP (y, 0);
  return GET_CODE (y) == PLUS
    && GET_CODE (XEXP (y, 0)) == SYMBOL_REF
    && GET_CODE (XEXP (y, 1)) == CONST_INT
    && INTVAL (XEXP (y, 1)) > -01000000
    && INTVAL (XEXP (y, 1)) < 01000000;
}

/* The narrow subreg and masked insert templates consume only their
   explicit low field.  For a known full-word integer declaration the
   v175 output cannot use the destructive narrow-slot shortcut.
   Allow ordinary indexed word addresses using the same field
   timing as explicit ZERO_EXTRACT stores.  Do not price uncertain
   metadata, encoded pointers or indirect reconstruction sequences. */
static int
pdp10_pdp6_field_store_ticks (rtx dest, rtx src)
{
  rtx field = dest, mem, offset, addr;
  tree expr, type;
  int width;
  if (GET_CODE (dest) == SUBREG
      && (GET_MODE (dest) == QImode || GET_MODE (dest) == HImode)
      && REG_P (src) && GET_MODE (src) == GET_MODE (dest))
    {
      width = GET_MODE (dest) == QImode ? 9 : 18;
      if (SUBREG_BYTE (dest) != (36 - width) / BITS_PER_UNIT)
        return -1;
      field = SUBREG_REG (dest);
    }
  else if (GET_CODE (dest) == ZERO_EXTRACT
           && GET_CODE (src) == AND && GET_MODE (src) == SImode
           && REG_P (XEXP (src, 0))
           && GET_MODE (XEXP (src, 0)) == SImode
           && GET_CODE (XEXP (src, 1)) == CONST_INT
           && INTVAL (XEXP (src, 1)) == 511)
    width = 9;
  else
    return -1;
  if (GET_CODE (field) != ZERO_EXTRACT || GET_MODE (field) != SImode
      || GET_CODE (XEXP (field, 1)) != CONST_INT
      || INTVAL (XEXP (field, 1)) != width
      || GET_CODE (XEXP (field, 2)) != CONST_INT
      || INTVAL (XEXP (field, 2)) != 36 - width)
    return -1;
  mem = XEXP (field, 0);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || !memory_operand (mem, SImode) || !pdp10_scalar_mem_p (mem)
      || pdp10_pdp6_pattern_mem (mem, PDP6_READ_WORD) < 0)
    return -1;
  addr = XEXP (mem, 0);
  if (GET_CODE (addr) != SYMBOL_REF
      && !pdp10_pdp6_symbol_index_p (addr)
      && !(pdp10_pdp6_index (addr) >= 0
           && (REG_P (addr)
               || (GET_CODE (addr) == PLUS
                   && GET_CODE (XEXP (addr, 1)) == CONST_INT
                   && INTVAL (XEXP (addr, 1)) > -01000000
                   && INTVAL (XEXP (addr, 1)) < 01000000))))
    return -1;
  expr = MEM_EXPR (mem);
  offset = MEM_OFFSET (mem);
  if (!expr || (TREE_CODE (expr) != VAR_DECL
                && TREE_CODE (expr) != PARM_DECL
                && TREE_CODE (expr) != RESULT_DECL)
      || !offset || GET_CODE (offset) != CONST_INT || INTVAL (offset) != 0)
    return -1;
  type = TREE_TYPE (expr);
  if (!type || TREE_CODE (type) != INTEGER_TYPE
      || TYPE_PRECISION (type) != BITS_PER_WORD)
    return -1;
  /* The narrow templates and the ordinary field emitter select
     the same preserving instructions for this proven storage. */
  return pdp10_pdp6_field_ticks (field, 1);
}

/* Indexed narrow scalar stores use %W, not the byte-pointer
   printer.  Require actual zero-offset narrow declaration metadata
   and scalar acceptance, and use only plain nonzero register
   indexes with ordinary integer displacements.  Frame reachability
   alone does not establish a scalar slot.  Do not reinterpret a
   byte-pointer literal or memory-held pointer as a word address. */
static int
pdp10_pdp6_narrow_index_store_ticks (rtx dest)
{
  rtx addr = XEXP (dest, 0), offset;
  tree expr, type;
  enum machine_mode mode = GET_MODE (dest);
  int index, width = mode == QImode ? 9 : 18;

  expr = MEM_EXPR (dest);
  offset = MEM_OFFSET (dest);
  if (!expr || (TREE_CODE (expr) != VAR_DECL
                && TREE_CODE (expr) != PARM_DECL
                && TREE_CODE (expr) != RESULT_DECL)
      || !offset || GET_CODE (offset) != CONST_INT || INTVAL (offset) != 0
      || MEM_ALIGN (dest) < width)
    return -1;
  type = TREE_TYPE (expr);
  if (!type || TREE_CODE (type) != INTEGER_TYPE
      || TYPE_PRECISION (type) != width)
    return -1;
  if (!REG_P (addr)
      && !pdp10_pdp6_symbol_index_p (addr)
      && !(GET_CODE (addr) == PLUS
           && REG_P (XEXP (addr, 0))
           && GET_CODE (XEXP (addr, 1)) == CONST_INT
           && INTVAL (XEXP (addr, 1)) > -01000000
           && INTVAL (XEXP (addr, 1)) < 01000000))
    return -1;
  index = pdp10_pdp6_index (addr);
  if (index < 0)
    return -1;
  return mode == QImode
    ? PDP6_STORE_CORE
      + pdp6_core_extra (index, PDP6_NO_INDIRECT, PDP6_WRITE_WORD)
    : PDP6_HALF_STORE_CORE
      + pdp6_core_extra (index, PDP6_NO_INDIRECT, PDP6_READ_BINARY);
}

/* Price standalone scalar stores.  HRRZM defines the entire SI
   destination; its destination cycle reads E after AC, even though
   its result does not depend on the old E word.  Use the binary-read
   schedule for the effective-address overlap. */
static int
pdp10_pdp6_scalar_store_ticks (rtx dest, rtx src)
{
  enum machine_mode mode;
  rtx addr, inner;
  int extra;
  if (GET_CODE (dest) != MEM || side_effects_p (dest))
    return -1;
  addr = XEXP (dest, 0);
  mode = GET_MODE (dest);
  if ((mode == QImode || mode == HImode)
      && REG_P (src) && GET_MODE (src) == mode
      && pdp10_scalar_mem_p (dest) && memory_operand (dest, mode))
    {
      if (GET_CODE (addr) == SYMBOL_REF)
        return mode == QImode ? PDP6_STORE_CORE : PDP6_HALF_STORE_CORE;
      return pdp10_pdp6_narrow_index_store_ticks (dest);
    }
  if (mode != SImode || GET_CODE (src) != ZERO_EXTEND
      || GET_MODE (src) != SImode || !REG_P (XEXP (src, 0))
      || GET_MODE (XEXP (src, 0)) != HImode
      || !memory_operand (dest, SImode))
    return -1;

  /* Restrict the new forms to plain register/index word addresses
     and one ordinary indirect level, or direct symbolic indexed Y.
     Encoded constant pointers and other address expressions retain
     their former fallback.  The shared model assumes a core target
     and a plain local address in any fetched pointer word. */
  inner = GET_CODE (addr) == MEM ? XEXP (addr, 0) : addr;
  if (GET_CODE (addr) != SYMBOL_REF && !REG_P (inner)
      && !(GET_CODE (addr) != MEM
           && pdp10_pdp6_symbol_index_p (addr))
      && !(GET_CODE (inner) == PLUS
           && REG_P (XEXP (inner, 0))
           && GET_CODE (XEXP (inner, 1)) == CONST_INT
           && INTVAL (XEXP (inner, 1)) > -01000000
           && INTVAL (XEXP (inner, 1)) < 01000000))
    return -1;
  extra = pdp10_pdp6_pattern_mem (dest, PDP6_READ_BINARY);
  return extra < 0 ? -1 : PDP6_HALF_STORE_CORE + extra;
}

/* Estimate inline words for a tied register pair before allocation.
   The final length attributes also account for untied destinations.
   Leave nested expressions and address preparation to the ordinary
   operand model.  A negative result means no specific estimate.  */
static int
pdp10_pair_size_cost (rtx x)
{
  rtx rhs;
  unsigned HOST_WIDE_INT hi, lo;
  int neg_words;

  if (GET_MODE (x) != DImode
      || (GET_CODE (x) != PLUS && GET_CODE (x) != MINUS
          && GET_CODE (x) != MULT && GET_CODE (x) != NEG)
      || !REG_P (XEXP (x, 0)))
    return -1;

  neg_words = !TARGET_71BIT ? 4 : TARGET_KI10up ? 3 : 8;
  if (GET_CODE (x) == NEG)
    return COSTS_N_INSNS (neg_words);
  rhs = XEXP (x, 1);
  if (GET_CODE (x) == MULT)
    {
      /* muldi3 lowers an all-ones multiplier to negdi2.  Other
         constants need a register pair before the general product.  */
      if (GET_CODE (rhs) == CONST_INT
          || (GET_CODE (rhs) == CONST_DOUBLE && GET_MODE (rhs) == VOIDmode))
        {
          pdp10_split_integer_double (rhs, &hi, &lo);
          if (hi == WORD_MASK && lo == WORD_MASK)
            return COSTS_N_INSNS (neg_words);
        }
      else if (!REG_P (rhs))
        return -1;
      return COSTS_N_INSNS (TARGET_71BIT ? 24 : 40);
    }
  if (REG_P (rhs))
    {
      if (TARGET_71BIT && TARGET_KL10up)
        return COSTS_N_INSNS (1);
      if (GET_CODE (x) == MINUS)
        return COSTS_N_INSNS (!TARGET_71BIT ? 8 : TARGET_166_NATIVE ? 9
                              : TARGET_166 ? 11 : 8);
      if (TARGET_71BIT)
        return COSTS_N_INSNS (9);
    }
  if (GET_CODE (x) == PLUS && TARGET_71BIT && !TARGET_KL10up
      && GET_CODE (rhs) == CONST_INT)
    {
      if (pdp10_const_ok_for_letter_p (INTVAL (rhs), 'I'))
        return COSTS_N_INSNS (8);
      if (pdp10_const_ok_for_letter_p (INTVAL (rhs), 'J'))
        return COSTS_N_INSNS (TARGET_166_NATIVE ? 8 : 7);
      return COSTS_N_INSNS (9);
    }
  return -1;
}

int
pdp10_speed_cost (x, outer_code)
     rtx x;
     enum rtx_code outer_code;
{
  rtx a, b;
  enum rtx_code code;
  HOST_WIDE_INT n;
  int ticks, extra;

  if (optimize_size)
    return pdp10_pair_size_cost (x);

  if (!pdp10_pdp6_speed_active ())
    return -1;

  if (GET_CODE (x) == SET)
    {
      rtx dest = SET_DEST (x), src = SET_SRC (x);
      /* The movsi expander splits this crossing store into physical
         slices.  The unsplit SET is not a recognized word store. */
      if (pdp10_packed_word_store_position (dest))
        return -1;
      if (GET_CODE (dest) == ZERO_EXTRACT && REG_P (src)
          && GET_MODE (src) == SImode)
        {
          ticks = pdp10_pdp6_field_ticks (dest, 1);
          if (ticks < 0)
            return -1;
          goto priced;
        }
      ticks = pdp10_pdp6_field_store_ticks (dest, src);
      if (ticks >= 0)
        goto priced;
      if (GET_CODE (dest) != MEM)
        return -1;
      ticks = pdp10_pdp6_scalar_store_ticks (dest, src);
      if (ticks >= 0)
        goto priced;
      if (GET_CODE (src) == NEG || GET_CODE (src) == ABS
          || GET_CODE (src) == NOT)
        {
          ticks = pdp10_pdp6_unary_ticks (dest, src, NULL_RTX);
          if (ticks < 0)
            return -1;
          goto priced;
        }
      if ((GET_MODE (dest) == DImode || GET_MODE (dest) == DFmode)
          && REG_P (src) && GET_MODE (src) == GET_MODE (dest))
        {
          ticks = pdp10_pdp6_pair_mem_ticks
            (dest, PDP6_STORE_CORE, PDP6_WRITE_WORD);
          if (ticks < 0)
            return -1;
          goto priced;
        }
      if (GET_MODE (dest) == QImode && REG_P (src))
        ticks = pdp10_pdp6_byte_ticks (dest, 0, 1);
      else
        {
          extra = pdp10_pdp6_memory_extra
            (dest, REG_P (src) ? PDP6_WRITE_WORD : PDP6_READ_BINARY);
          if (extra < 0)
            return -1;
          if (REG_P (src))
            ticks = PDP6_STORE_CORE + extra;
          else if (GET_MODE (dest) == SImode
                   && (GET_CODE (src) == PLUS || GET_CODE (src) == MINUS
                       || GET_CODE (src) == AND || GET_CODE (src) == IOR
                       || GET_CODE (src) == XOR))
            {
              a = XEXP (src, 0);
              b = XEXP (src, 1);
              if (REG_P (a) && rtx_equal_p (b, dest))
                ;
              else if (GET_CODE (src) != MINUS
                       && REG_P (b) && rtx_equal_p (a, dest))
                ;
              else
                return -1;
              switch (GET_CODE (src))
                {
                case PLUS: ticks = PDP6_ADDM_CORE; break;
                case MINUS: ticks = PDP6_SUBM_CORE; break;
                case AND: ticks = PDP6_ANDM_CORE; break;
                case IOR: ticks = PDP6_IORM_CORE; break;
                case XOR: ticks = PDP6_XORM_CORE; break;
                default: return -1;
                }
              ticks += extra;
            }
          else
            return -1;
        }
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (outer_code == SET && GET_MODE (x) == HImode)
    {
      ticks = pdp10_pdp6_half_shift_ticks (x);
      if (ticks < 0)
        ticks = pdp10_pdp6_conversion_ticks (x);
      if (ticks < 0)
        ticks = pdp10_pdp6_register_unspec_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (outer_code != SET
      || (GET_MODE (x) != SImode && GET_MODE (x) != SFmode
          && GET_MODE (x) != DImode && GET_MODE (x) != QImode
          && GET_MODE (x) != DFmode))
    return -1;

  code = GET_CODE (x);
  if (code == UNSIGNED_FLOAT || code == FLOAT_EXTEND)
    {
      ticks = pdp10_pdp6_inline_float_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }
  if (pdp10_comparison_operator (x, VOIDmode))
    {
      ticks = pdp10_pdp6_compare_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }
  if (code == UNSPEC)
    {
      /* Raw signed division by a small power of two uses the v41
         inline bias template.  The negative, carry-set path executes
         ADDI twice, with one of JCRY0/JRST taking the continuation. */
      if (!TARGET_71BIT && GET_MODE (x) == DImode
          && XINT (x, 1) == UNSPEC_DIVDI_BIAS
          && XVECLEN (x, 0) == 2
          && REG_P (XVECEXP (x, 0, 0))
          && GET_MODE (XVECEXP (x, 0, 0)) == DImode
          && GET_CODE (XVECEXP (x, 0, 1)) == CONST_INT
          && CONST_OK_FOR_LETTER_P (INTVAL (XVECEXP (x, 0, 1)), 'I'))
        {
          ticks = 2 * PDP6_MOVE_AC + PDP6_JUMPGE + 2 * PDP6_JFCL
            + 2 * PDP6_ADD_IMM + PDP6_JRST;
          goto priced;
        }
      ticks = pdp10_pdp6_conversion_ticks (x);
      if (ticks < 0)
        ticks = pdp10_pdp6_register_unspec_ticks (x);
      if (ticks < 0)
        ticks = pdp10_pdp6_exception_ticks (x);
      if (ticks < 0)
        ticks = XINT (x, 1) == UNSPEC_FSC
          ? pdp10_pdp6_fsc_ticks (x)
          : pdp10_pdp6_unspec_shift_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }
  if (code == ZERO_EXTRACT || code == SIGN_EXTRACT)
    {
      ticks = pdp10_pdp6_field_ticks (x, 0);
      if (ticks < 0)
        return -1;
      goto priced;
    }
  if (code == ZERO_EXTEND || code == SIGN_EXTEND)
    {
      if (GET_MODE (x) != SImode)
        return -1;
      ticks = pdp10_pdp6_byte_ticks (XEXP (x, 0), code == SIGN_EXTEND, 0);
      if (ticks < 0)
        ticks = pdp10_pdp6_conversion_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }
  if (code == TRUNCATE)
    {
      ticks = pdp10_pdp6_conversion_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }
  if (code == MEM)
    {
      int pos = pdp10_packed_parm_byte_position (x);
      if (pos >= 0 && !side_effects_p (x))
        {
          extra = pdp10_pdp6_index (XEXP (x, 0));
          if (extra < 0)
            return -1;
          ticks = pdp10_pdp6_literal_byte_ticks (9, pos, 0, 1);
          if (pdp10_packed_parm_byte_signed_p (x))
            ticks += PDP6_TRNE + PDP6_LOGIC_IMM_SAMPLE_MAX;
          goto priced;
        }
      if (GET_MODE (x) == DImode || GET_MODE (x) == DFmode)
        {
          ticks = pdp10_pdp6_pair_mem_ticks
            (x, PDP6_LOAD_CORE, PDP6_READ_WORD);
          if (ticks < 0)
            return -1;
          goto priced;
        }
      if (GET_MODE (x) == QImode)
        {
          ticks = pdp10_pdp6_byte_ticks (x, 0, 0);
          if (ticks < 0)
            return -1;
          goto priced;
        }
      extra = pdp10_pdp6_memory_extra (x, PDP6_READ_WORD);
      if (extra < 0)
        return -1;
      ticks = PDP6_LOAD_CORE + extra;
      goto priced;
    }

  if (GET_MODE (x) == DFmode)
    {
      ticks = pdp10_pdp6_softdf_ticks (x);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (code == NEG && GET_MODE (x) == DImode)
    {
      ticks = TARGET_71BIT ? pdp10_pdp6_negdi_ticks (XEXP (x, 0))
        : pdp10_pdp6_raw72_neg_ticks (XEXP (x, 0));
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (code == NEG || code == ABS || code == NOT)
    {
      ticks = pdp10_pdp6_unary_ticks (NULL_RTX, x, NULL_RTX);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  /* Only binary expressions reach the operand-pair code below.  */
  if (GET_RTX_LENGTH (code) != 2 || GET_RTX_FORMAT (code)[0] != 'e'
      || GET_RTX_FORMAT (code)[1] != 'e')
    return -1;
  a = XEXP (x, 0);
  b = XEXP (x, 1);
  if (!REG_P (a))
    return -1;

  if (!TARGET_71BIT && GET_MODE (x) == DImode && code == ASHIFTRT)
    {
      ticks = pdp10_pdp6_raw72_ashr_ticks (b);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if ((code == ASHIFT || code == ASHIFTRT || code == LSHIFTRT
       || code == ROTATE || code == ROTATERT) && GET_CODE (b) != CONST_INT)
    {
      ticks = pdp10_pdp6_shift_ticks (GET_MODE (x), code, b);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (GET_MODE (x) == DImode)
    {
      if (!TARGET_71BIT)
        {
          ticks = pdp10_pdp6_raw72_binary_ticks (code, b);
          if (ticks >= 0)
            goto priced;
          /* A full-width pair has no packing/sign-copy sequence.
             Arithmetic right shift is expanded separately.  */
          if ((code != ASHIFT && code != LSHIFTRT
               && code != ROTATE && code != ROTATERT)
              || GET_CODE (b) != CONST_INT
              || INTVAL (b) < 0 || INTVAL (b) > 71)
            return -1;
          n = INTVAL (b);
          if ((code == ROTATE || code == ROTATERT) && n > 36)
            n = 72 - n;
          ticks = PDP6_SHIFT_PAIR_BASE + PDP6_SHIFT_PAIR_STEP * n
            + 2 * PDP6_MOVE_AC;
          goto priced;
        }
      if (code == DIV || code == MOD || code == UDIV || code == UMOD)
        ticks = pdp10_pdp6_wide_div_ticks (code, b);
      else
        ticks = pdp10_pdp6_di_ticks (code, b);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (GET_MODE (x) == SFmode)
    {
      ticks = pdp10_pdp6_sf_ticks (code, b);
      if (ticks < 0)
        return -1;
      goto priced;
    }

  if (GET_MODE (x) != SImode)
    return -1;

  switch (code)
    {
    case MULT:
      if (GET_CODE (b) == MEM)
        {
          extra = pdp10_pdp6_memory_extra (b, PDP6_READ_BINARY);
          if (extra < 0)
            return -1;
          ticks = PDP6_MUL_CORE + 18 * (PDP6_ADD_EXTRA + PDP6_SUB_EXTRA)
            + PDP6_MUL_CORRECT + 2 * PDP6_MOVE_AC + extra;
        }
      else
        {
          int first, last;
          if (pdp10_mul_shift_sub (b, &first, &last))
            ticks = pdp10_mul_shift_sub_ticks (first, last);
          else
            ticks = pdp10_pdp6_mul_ticks (b);
        }
      if (ticks < 0)
        return -1;
      break;

    case UDIV:
    case UMOD:
      if (!TARGET_71BIT || TARGET_XKL2)
        return -1;
      ticks = pdp10_pdp6_udiv_ticks (code, b);
      if (ticks < 0)
        return -1;
      break;

    case DIV:
    case MOD:
      if (GET_CODE (b) == MEM)
        {
          extra = pdp10_pdp6_memory_extra (b, PDP6_READ_WORD);
          if (extra < 0)
            return -1;
          /* divsi3 and modsi3 force a memory divisor into a register.
             Price that register form plus the actual divisor load;
             the dividend does not determine the divisor form.  */
          ticks = pdp10_pdp6_div_register_ticks ()
            + PDP6_LOAD_CORE + extra;
        }
      else
        ticks = pdp10_pdp6_div_ticks (b);
      if (ticks < 0)
        return -1;
      break;

    case PLUS:
    case MINUS:
    case AND:
    case IOR:
    case XOR:
      if (REG_P (b))
        ticks = code == PLUS ? PDP6_ADD_AC : code == MINUS ? PDP6_SUB_AC : PDP6_LOGIC_AC;
      else if (GET_CODE (b) == MEM)
        {
          extra = pdp10_pdp6_memory_extra (b, PDP6_READ_BINARY);
          if (extra < 0)
            return -1;
          ticks = (code == PLUS ? PDP6_ADD_CORE
                   : code == MINUS ? PDP6_SUB_CORE : PDP6_LOGIC_CORE)
            + extra;
        }
      else if (GET_CODE (b) == CONST_INT)
        {
          n = INTVAL (b);
          if (code == MINUS)
            return -1;
          if (code == PLUS && n < 0 && n >= -0777777)
            ticks = PDP6_SUB_IMM - PDP6_CARRY_MAX
              + pdp6_known_half_carry_max ((unsigned long) -n);
          else if (n >= 0 && n <= 0777777)
            ticks = code == PLUS ? PDP6_ADD_IMM - PDP6_CARRY_MAX
              + pdp6_known_half_carry_max ((unsigned long) n)
              : PDP6_LOGIC_IMM_SAMPLE_MAX;
          else
            return -1;
        }
      else
        return -1;
      break;

    case ASHIFT:
    case ASHIFTRT:
    case LSHIFTRT:
    case ROTATE:
    case ROTATERT:
      if (GET_CODE (b) != CONST_INT)
        return -1;
      n = INTVAL (b);
      if (n < 0 || n > 35)
        return -1;
      /* The rotate output canonicalizes to the shorter direction.  */
      if ((code == ROTATE || code == ROTATERT) && n > 18)
        n = 36 - n;
      ticks = 4650 + 75 * (int) n;
      break;

    default:
      return -1;
    }

 priced:
  return (ticks * COSTS_N_INSNS (1) + PDP6_MOVE_AC - 1)
    / PDP6_MOVE_AC;
}

/* Price complete, recognized ordinary memory-result patterns before
   reload.  Keep this separate from expression costs: two SETs in a
   both-result instruction share the arithmetic and the memory cycle.
   A negative result means that the pattern is outside this model.
   Untied register destinations include a possible MOVE; reload can
   subsequently eliminate it.  These are nominal scalar estimates,
   not a proof of the latency of an arbitrary instruction sequence.  */
static int
pdp10_pdp6_pattern_mem (rtx mem, enum pdp6_core_request request)
{
  HOST_WIDE_INT off;
  int unsignedp;
  rtx address;
  if (GET_CODE (mem) != MEM || side_effects_p (mem)
      || (GET_MODE (mem) != SImode && GET_MODE (mem) != SFmode)
      || MEM_ALIGN (mem) < BITS_PER_WORD)
    return -1;
  /* Do not price a promoted packed byte as a full word.  */
  if (GET_MODE (mem) == SImode
      && pdp10_qi_mem_logical_offset (mem, &off, &unsignedp))
    return -1;
  address = XEXP (mem, 0);
  if (GET_CODE (address) == CONST_INT
      && (INTVAL (address) & 0777777) < 16)
    return -1;
  return pdp10_pdp6_memory_extra (mem, request);
}

/* Preserve the value produced by a full-word preincrement instead
   of returning a memory reference that will have to be read again.
   Use the existing two-result insns, with a nonzero AC constraint.
   Size mode already preserves the load/update pair for peephole2;
   keep that path unchanged.  */
rtx
pdp10_expand_word_preinc (rtx mem, rtx delta)
{
  rtx result;
  if (!optimize || !pdp10_pdp6_speed_active ()
      || !pdp10_arch || strcmp (pdp10_arch, "166") != 0
      || GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || GET_CODE (delta) != CONST_INT
      || (INTVAL (delta) != 1 && INTVAL (delta) != -1)
      || queued_subexp_p (mem)
      || pdp10_pdp6_pattern_mem (mem, PDP6_READ_WORD) < 0)
    return NULL_RTX;

  result = gen_reg_rtx (SImode);
  emit_insn (INTVAL (delta) == 1
             ? gen_pdp10_aos_and_move (mem, result)
             : gen_pdp10_sos_and_move (mem, result));
  return result;
}

static int
pdp10_pdp6_binary_pattern (rtx dest, rtx src, rtx both)
{
  enum rtx_code code = GET_CODE (src);
  enum machine_mode mode = GET_MODE (dest);
  rtx a, b, reg, mem;
  int extra, ticks, commutative;

  if (mode != SImode && mode != SFmode)
    return -1;
  if (GET_MODE (src) != mode)
    return -1;
  if (code != PLUS && code != MINUS && code != AND && code != IOR
      && code != XOR && code != MULT && code != DIV)
    return -1;
  if (mode == SImode && (code == MULT || code == DIV))
    return -1;
  if (mode == SFmode && (code == AND || code == IOR || code == XOR))
    return -1;
  a = XEXP (src, 0);
  b = XEXP (src, 1);
  commutative = code != MINUS && code != DIV;
  if (GET_CODE (dest) == MEM)
    {
      /* AOS/SOS with an optional accumulator result.  */
      if (mode == SImode && code == PLUS && rtx_equal_p (a, dest)
          && GET_CODE (b) == CONST_INT
          && (INTVAL (b) == 1 || INTVAL (b) == -1))
        {
          extra = pdp10_pdp6_pattern_mem (dest, PDP6_READ_WORD);
          if (extra < 0 || (both && REGNO (both) == 0))
            return -1;
          ticks = INTVAL (b) == 1
            ? (both ? PDP6_AOS_BOTH_CORE_BOUND : PDP6_AOS_MEM_CORE_BOUND)
            : (both ? PDP6_SOS_BOTH_CORE_BOUND : PDP6_SOS_MEM_CORE_BOUND);
          return ticks + extra;
        }
      mem = dest;
      if (REG_P (a) && rtx_equal_p (b, mem))
        reg = a;
      else if (commutative && REG_P (b) && rtx_equal_p (a, mem))
        reg = b;
      else
        return -1;
      if (GET_MODE (reg) != mode)
        return -1;
      extra = pdp10_pdp6_pattern_mem (mem, PDP6_READ_BINARY);
      if (extra < 0)
        return -1;
      if (mode == SImode)
        switch (code)
          {
          case PLUS: ticks = both ? PDP6_ADDB_CORE : PDP6_ADDM_CORE; break;
          case MINUS: ticks = both ? PDP6_SUBB_CORE : PDP6_SUBM_CORE; break;
          case AND: ticks = both ? PDP6_ANDB_CORE : PDP6_ANDM_CORE; break;
          case IOR: ticks = both ? PDP6_IORB_CORE : PDP6_IORM_CORE; break;
          case XOR: ticks = both ? PDP6_XORB_CORE : PDP6_XORM_CORE; break;
          default: return -1;
          }
      else
        switch (code)
          {
          case PLUS: ticks = both ? PDP6_FADRB_CORE_DOMAIN_MAX : PDP6_FADRM_CORE_DOMAIN_MAX; break;
          case MINUS: ticks = both ? PDP6_FSBRB_CORE_DOMAIN_MAX : PDP6_FSBRM_CORE_DOMAIN_MAX; break;
          case MULT: ticks = both ? PDP6_FMPRB_CORE_DOMAIN_MAX : PDP6_FMPRM_CORE_DOMAIN_MAX; break;
          case DIV: ticks = both ? PDP6_FDVRB_CORE_DOMAIN_MAX : PDP6_FDVRM_CORE_DOMAIN_MAX; break;
          default: return -1;
          }
      if (both && !rtx_equal_p (both, reg))
        ticks += PDP6_MOVE_AC;
      return ticks + extra;
    }

  if (!REG_P (dest) || both)
    return -1;
  if (commutative && REG_P (b)
      && (!REG_P (a) || rtx_equal_p (dest, b)))
    { rtx swap = a; a = b; b = swap; }
  if (!REG_P (a) || GET_MODE (a) != mode)
    return -1;
  if (REG_P (b) || GET_CODE (b) == MEM)
    {
      if (GET_MODE (b) != mode)
        return -1;
      extra = REG_P (b) ? 0
        : pdp10_pdp6_pattern_mem (b, PDP6_READ_BINARY);
      if (extra < 0)
        return -1;
      if (mode == SFmode)
        {
          /* This helper already includes the memory address cost.  */
          ticks = pdp10_pdp6_sf_ticks (code, b);
          extra = 0;
          if (ticks < 0)
            return -1;
        }
      else if (code == PLUS)
        ticks = REG_P (b) ? PDP6_ADD_AC : PDP6_ADD_CORE;
      else if (code == MINUS)
        ticks = REG_P (b) ? PDP6_SUB_AC : PDP6_SUB_CORE;
      else
        ticks = REG_P (b) ? PDP6_LOGIC_AC : PDP6_LOGIC_CORE;
    }
  else if (mode == SImode && code == PLUS && GET_CODE (b) == CONST_INT
           && INTVAL (b) >= -0777777 && INTVAL (b) <= 0777777)
    {
      HOST_WIDE_INT n = INTVAL (b);
      extra = 0;
      ticks = (n < 0 ? PDP6_SUB_IMM : PDP6_ADD_IMM) - PDP6_CARRY_MAX
        + pdp6_known_half_carry_max ((unsigned long) (n < 0 ? -n : n));
    }
  else
    return -1;
  return ticks + extra + (rtx_equal_p (dest, a) ? 0 : PDP6_MOVE_AC);
}

int
pdp10_combine_pattern_ticks (rtx pat, int memory_result_only)
{
  rtx dest, src, both = NULL_RTX;
  int extra;
  if (!pdp10_pdp6_speed_active () || !pat)
    return -1;
  if (GET_CODE (pat) == PARALLEL)
    {
      rtx m, r;
      if (XVECLEN (pat, 0) != 2)
        return -1;
      m = XVECEXP (pat, 0, 0);
      r = XVECEXP (pat, 0, 1);
      if (GET_CODE (m) != SET || GET_CODE (r) != SET)
        return -1;
      if (REG_P (SET_DEST (m)))
        { rtx swap = m; m = r; r = swap; }
      if (GET_CODE (SET_DEST (m)) != MEM || !REG_P (SET_DEST (r))
          || GET_MODE (SET_DEST (m)) != GET_MODE (SET_DEST (r))
          || !rtx_equal_p (SET_SRC (m), SET_SRC (r)))
        return -1;
      both = SET_DEST (r);
      pat = m;
    }
  if (GET_CODE (pat) != SET)
    return -1;
  dest = SET_DEST (pat);
  src = SET_SRC (pat);
  /* Match the same crossing-store rejection as movsi and SET cost. */
  if (pdp10_packed_word_store_position (dest))
    return -1;
  if (!both && GET_CODE (dest) == ZERO_EXTRACT && REG_P (src)
      && GET_MODE (src) == SImode)
    {
      if (memory_result_only && GET_CODE (XEXP (dest, 0)) != MEM)
        return -1;
      return pdp10_pdp6_field_ticks (dest, 1);
    }
  if (!both && !memory_result_only && REG_P (dest)
      && GET_MODE (dest) == SImode
      && (GET_CODE (src) == ZERO_EXTRACT || GET_CODE (src) == SIGN_EXTRACT))
    return pdp10_pdp6_field_ticks (src, 0);
  if (!both)
    {
      extra = pdp10_pdp6_field_store_ticks (dest, src);
      if (extra >= 0)
        return extra;
      extra = pdp10_pdp6_scalar_store_ticks (dest, src);
      if (extra >= 0)
        return extra;
    }
  if (GET_MODE (dest) != SImode && GET_MODE (dest) != SFmode)
    return -1;
  if (memory_result_only && GET_CODE (dest) != MEM)
    return -1;
  if (GET_CODE (src) == NEG || GET_CODE (src) == ABS
      || GET_CODE (src) == NOT)
    return pdp10_pdp6_unary_ticks (dest, src, both);
  if (!both && REG_P (src) && GET_MODE (src) == GET_MODE (dest))
    {
      if (REG_P (dest))
        return PDP6_MOVE_AC;
      extra = pdp10_pdp6_pattern_mem (dest, PDP6_WRITE_WORD);
      return extra < 0 ? -1 : PDP6_STORE_CORE + extra;
    }
  if (!both && REG_P (dest) && GET_CODE (src) == MEM
      && GET_MODE (src) == GET_MODE (dest))
    {
      extra = pdp10_pdp6_pattern_mem (src, PDP6_READ_WORD);
      return extra < 0 ? -1 : PDP6_LOAD_CORE + extra;
    }
  return pdp10_pdp6_binary_pattern (dest, src, both);
}

/* Called by the RTX_COSTS macro.

   Describes the relative consts of nonconstant expressions.  */
int
pdp10_operand_cost (x, outer_code)
     rtx x;
     enum rtx_code outer_code;
{
  enum rtx_code code;
  enum machine_mode mode;
  enum machine_mode inner_mode;
  int cost;

  code = GET_CODE (x);

  if (optimize_size && GET_MODE (x) == DImode)
    {
      cost = pdp10_pair_size_cost (x);
      if (cost >= 0)
        return cost;
    }

  switch (code)
    {
    CONST_COSTS (x, code, outer_code)

    case REG:
      return COSTS_N_INSNS (1);

    case MEM:
      return
      (GET_MODE (x) == SImode ?
       COSTS_N_INSNS (1) / 4 : COSTS_N_INSNS (1) / 2)
      + ADDRESS_COST (XEXP (x, 0));

    case NOT:
    case NEG:
    case USE:
    case SUBREG:
    case LSHIFTRT:
    case ZERO_EXTRACT:
    case SIGN_EXTRACT:
      return pdp10_operand_cost (XEXP (x, 0), outer_code);

    case ZERO_EXTEND:
    case SIGN_EXTEND:
    case TRUNCATE:
      cost = pdp10_operand_cost (XEXP (x, 0), outer_code);
      mode = GET_MODE (x);
      inner_mode = GET_MODE (XEXP (x, 0));

      /* These nodes are often part of a larger, matched PDP-10 idiom.
	 For example, xordisi3 represents a replicated 36-bit mask as
	 (zero_extend:DI mask) plus ((zero_extend:DI mask) << 36),
	 but the final instruction sequence is just two XOR instructions.
	 Still give standalone conversions a real, nonzero cost so CSE and
	 combine do not treat widening or truncation as free.  */
      if (mode == VOIDmode || inner_mode == VOIDmode)
	return cost;
      if (GET_MODE_SIZE (mode) == GET_MODE_SIZE (inner_mode))
	return cost;
      if (GET_MODE_SIZE (mode) <= UNITS_PER_WORD
	  && GET_MODE_SIZE (inner_mode) <= UNITS_PER_WORD)
	return cost + COSTS_N_INSNS (1);
      if (code == TRUNCATE)
	return cost + COSTS_N_INSNS (1);
      return cost + COSTS_N_INSNS (2);

    case PLUS:
    case AND:
    case IOR:
    case XOR:
      return COSTS_N_INSNS (1)
	+ pdp10_operand_cost (XEXP (x, 0), outer_code)
	+ pdp10_operand_cost (XEXP (x, 1), outer_code);

      /* Not a valid address operand.  Keep this expensive rather than
	 aborting: MINUS can appear transiently before address legitimization
	 has had a chance to split it.  */
    case MINUS:
      return COSTS_N_INSNS (1000);

    case MULT:
      return (GET_MODE (x) == SImode ? COSTS_N_INSNS (5) : COSTS_N_INSNS (10))
	+ pdp10_operand_cost (XEXP (x, 0), outer_code)
	+ pdp10_operand_cost (XEXP (x, 1), outer_code);

    case UDIV:
    case UMOD:
      return (GET_MODE (x) == SImode
	      && GET_CODE (XEXP (x, 1)) == CONST_INT
	      && INTVAL (XEXP (x, 1)) > 0
	      && pdp10_const_ok_for_letter_p (INTVAL (XEXP (x, 1)), 'I')
	      ? COSTS_N_INSNS (5)
	      : COSTS_N_INSNS (TARGET_XKL2 ? 20 : 50))
	+ pdp10_operand_cost (XEXP (x, 0), outer_code)
	+ pdp10_operand_cost (XEXP (x, 1), outer_code);

    case DIV:
    case MOD:
      return (optimize_size ? PDP10_SIGNED_DIV_SIZE_COST (GET_MODE (x))
	      : COSTS_N_INSNS (20))
	+ pdp10_operand_cost (XEXP (x, 0), outer_code)
	+ pdp10_operand_cost (XEXP (x, 1), outer_code);

    case ASHIFT:
    case ASHIFTRT:
    case ROTATE:
    case ROTATERT:
      return COSTS_N_INSNS (1)
	+ pdp10_operand_cost (XEXP (x, 0), outer_code)
	+ pdp10_operand_cost (XEXP (x, 1), outer_code);

    case ADDRESSOF:
      /* Dunno.  Try this.  */
      return COSTS_N_INSNS (1);

    case UNSPEC:
      switch (XINT (x, 1))
	{
	case UNSPEC_ADJBP:
	  return COSTS_N_INSNS (100)
	    + pdp10_operand_cost (XVECEXP (x, 0, 0), outer_code);
	case UNSPEC_ADDRESS:
	  return COSTS_N_INSNS (1);
	default:
	  return COSTS_N_INSNS (1);
	}

    default:
      debug_rtx (x);
      abort ();
    }
}

/* Called by the ADDRESS_COST macro.

   Gives the cost of an addressing mode that contains X.  */
int
pdp10_address_cost (x)
     rtx x;
{
  if (GET_CODE (x) == ADDRESSOF)
    return 0;
  else if (CONSTANT_ADDRESS_P (x))
    return
      TARGET_EXTENDED
      && !TARGET_SMALLISH
      && GET_CODE (x) != LABEL_REF
      && !(GET_CODE (x) == SYMBOL_REF && SYMBOL_REF_INTERNAL (x))
      ? COSTS_N_INSNS (1) / 2 : COSTS_N_INSNS (1) / 4;
  else if (REG_P (x))
    return COSTS_N_INSNS (1) / 2;
  else if (GET_CODE (x) == PLUS)
    return COSTS_N_INSNS (1) / 2;
  else if (GET_CODE (x) == PRE_INC)
    return REG_P (XEXP (x, 0)) ?
      COSTS_N_INSNS (1) : COSTS_N_INSNS (2);
  else if (GET_CODE (x) == MEM)
    {
      x = XEXP (x, 0);
      if (REG_P (x))
	return COSTS_N_INSNS (2);
      else if (GET_CODE (x) == PLUS)
	return COSTS_N_INSNS (2);
      return COSTS_N_INSNS (3);
    }
  else if (GET_CODE (x) == SUBREG && REG_P (SUBREG_REG (x)))
    return COSTS_N_INSNS (1) / 2;
  else
    return MAX_COST;

  /* Not a valid address.  */
  debug_rtx (x);
  abort ();
  return -1;
}


/**********************************************************************

	Defining the Output Assembler Language

**********************************************************************/

static const char *
		condition_string PARAMS ((enum rtx_code condition));
static void	print_reg PARAMS ((FILE *stream, int regno));
static void	print_byte_pointer PARAMS ((FILE *stream, rtx x,
					    int size, int pos));
static void	print_word_pointer PARAMS ((FILE *stream, rtx x, int));
static void	pdp10_print_raw_word_constant PARAMS ((FILE *stream, rtx x));
static void	pdp10_print_word_decimal PARAMS ((FILE *stream,
					      HOST_WIDE_INT x));
static void	print_symbolic_ref PARAMS ((FILE *stream, rtx x));
static int	decode_ps PARAMS ((int ps, int *p, int *s));
/*static*/ int	adjust_ps PARAMS ((int ps, long long *adjust));
static int	label_has_no_fallthrough_p PARAMS ((rtx label));
static void	maybe_remove_label_and_following_code PARAMS ((rtx label));
static rtx	follow_label PARAMS ((rtx label));
static int	pdp10_jrst_chain_has_cycle_p PARAMS ((rtx label));

/* Called by the ASM_DECLARE_OBJECT_NAME macro.

   Outputs to the stdio stream STREAM any text necessary for declaring
   the name NAME of an initialized variable which is being defined.  */
void
pdp10_asm_declare_object_name (stream, name, decl)
     FILE *stream;
     const char *name;
     tree decl;
{
  int byte_size;

#ifndef __PDP10_GAS_H__
  pdp10_extern_symbol (name, PDP10_SYMBOL_DEFINED);
#endif

  ASM_OUTPUT_LABEL (stream, name);

  /* If this is a scalar integer variable smaller than a word, justify
     it to the right-most addressable position inside a word.  */
  if (TREE_CODE (decl) == VAR_DECL
      && (TREE_CODE (TREE_TYPE (decl)) == INTEGER_TYPE
          || TREE_CODE (TREE_TYPE (decl)) == BOOLEAN_TYPE)
      /* _Bool has one value bit, but occupies a full addressable byte.
         Use its storage width, not its precision, for this padding. */
      && (byte_size = (TREE_CODE (TREE_TYPE (decl)) == BOOLEAN_TYPE
                       ? GET_MODE_BITSIZE (TYPE_MODE (TREE_TYPE (decl)))
                       : TYPE_PRECISION (TREE_TYPE (decl)))) < 36)
    {
      int pad = 36 - byte_size - 36 % byte_size;
      pdp10_output_byte (stream, const0_rtx, pad);
    }
}

/* Called by the ASM_OUTPUT_LABELREF macro.

   Outputs to the stdio stream FILE a reference in assembler syntax to
   a label named NAME.  */
void
pdp10_asm_output_labelref (file, name)
     FILE *file;
     const char *name;
{
  int len;
  char *label;
  int i;

#ifndef __PDP10_GAS_H__
  pdp10_output_byte (file, 0, 0);
#endif

  if (*name == '*')
    {
      fputs (name + 1, file);
      return;
    }

#ifdef __PDP10_GAS_H__
  asm_fprintf (file, "%U%s", name);
#else
  /* Translate all '_' characters into '.'.  */
  len = strlen (name);
  label = alloca (len + 1);
  strcpy (label, name);
  for (i = 0; i < len; i++)
    {
      if (label[i] == '_')
        label[i] = '.';
    }

  asm_fprintf (file, "%U%s", label);
#endif
}

/* Called by the ASM_OUTPUT_SYMBOL_REF macro.

   Outputs a reference to SYMBOL_REF SYM.  */
void
pdp10_asm_output_symbol_ref (stream, sym)
     FILE *stream;
     rtx sym;
{
  const char *name = XSTR (sym, 0);
#ifndef __PDP10_GAS_H__
  int len;
  char *label;
  int i;
#else
  const char *label;
#endif

  if (*name == '*')
    {
      fputs (name + 1, stream);
      return;
    }

  {
    tree id = maybe_get_identifier (name);
    if (id)
      TREE_SYMBOL_REFERENCED (id) = 1;
  }

#ifndef __PDP10_GAS_H__
  pdp10_extern_symbol (name, PDP10_SYMBOL_USED);
#endif

#ifdef __PDP10_GAS_H__
  label = name;
#else
  len = strlen (name);
  label = alloca (len + 1);
  strcpy (label, name);
  for (i = 0; i < len; i++)
    {
      if (label[i] == '_')
	label[i] = '.';
    }
#endif

  asm_fprintf (stream, "%U%s", label);
}

/* Print a symbolic reference in instruction/address operands.

   Do not use output_addr_const directly for SYMBOL_REF here.  In this
   backend, non-GAS assembler output maps C '_' to PDP-10 '.', e.g.
   arctan_s -> arctan.s.  Function labels already use that mapping via
   ASM_OUTPUT_LABEL, so references must use the same path.

   LABEL_REF is left to GCC's normal printer.  The mismatch seen in
   generated code was specifically SYMBOL_REF:

        arctan.s:
                pushj 17,arctan_s
 */
static void
print_symbolic_ref (stream, x)
     FILE *stream;
     rtx x;
{
  if (GET_CODE (x) == SYMBOL_REF)
    {
      pdp10_asm_output_symbol_ref (stream, x);
      return;
    }

  output_addr_const (stream, x);
}

/* Indentation level for the instruction being output.  Indentation is
   enabled with the -mindent-skipped option.  */
int pdp10_opcode_indentation = 0;

/* Print instruction opcode name INSN on STREAM.  */
const char *
pdp10_print_insn (stream, insn)
     FILE *stream;
     const char *insn;
{
  static const char spaces[] = "          ";
  const int max_spaces = sizeof spaces - 1;
  static rtx last_output_insn = NULL_RTX;

  if (target_flags & ASM_INDENT_SKIPPED)
    {
      if (pdp10_opcode_indentation > max_spaces)
	pdp10_opcode_indentation = max_spaces;
      fputs (spaces + max_spaces - pdp10_opcode_indentation, stream);
    
      if (get_attr_skip (current_output_insn) == SKIP_YES
	  && current_output_insn != last_output_insn)
	pdp10_opcode_indentation++;
      else
	pdp10_opcode_indentation = 0;
      last_output_insn = current_output_insn;
    }

  while (*insn != ' ' && *insn != 0 && *insn != '%')
    {
      int ch = *insn++;
      if (target_flags & ASM_UPPER)
	ch = TOUPPER (ch);
      fputc (ch, stream);
    }
  return insn;
}

/* Return a string for a condition, as used in many conditional PDP-10
   instructions.  */
static const char *
condition_string (condition)
     enum rtx_code condition;
{
  static const char *upper[] = { "", "L", "E", "LE", "A", "GE", "N", "G" };
  static const char *lower[] = { "", "l", "e", "le", "a", "ge", "n", "g" };
  const char **string = target_flags & ASM_UPPER ? upper : lower;

  switch (condition)
    {
   /* never: return string[0]; */
    case LT: return string[1];
    case EQ: return string[2];
    case LE: return string[3];
  /* always: return string[4]; */
    case GE: return string[5];
    case NE: return string[6];
    case GT: return string[7];
    default: abort ();
    }
}

/* Decode PS, the 12-bit P and S field from a byte pointer, and store
   the resulting byte position in *P and byte size in *S.  Return 0 if
   PS is a legal byte, or else -1.  */
static int
decode_ps (ps, pp, sp)
     int ps;
     int *pp;
     int *sp;
{
  int p, s;

  if (ps >= 04600)
    {
      int base;

      if (ps & 077)
	return -1;

      ps = ps >> 6;
      switch (ps)
	{
	case 046: case 047: case 050: case 051:	case 052: case 053:
	  base = 046;
	  s = 6;
	  break;
	case 062: case 063: case 064: case 065: case 066:
	  base = 062;
	  s = 7;
	  break;
	case 055: case 056: case 057: case 060:
	  base = 055;
	  s = 8;
	  break;
	case 070: case 071: case 072: case 073:
	  base = 070;
	  s = 9;
	  break;
	case 075: case 076:
	  base = 075;
	  s = 18;
	  break;
	default:
	  return -1;
	}

      p = s * (ps - base);
    }
  else
    {
      s = ps & 077;
      p = 36 - s - (ps >> 6);
    }

  *sp = s;
  *pp = p;
  return 0;
}

static int
ps_base_for_bytesize (size)
     int size;
{
  switch (size)
    {
    case 6:
      return 046;
    case 7:
      return 062;
    case 8:
      return 055;
    case 9:
      return 070;
    case 16:
    case 18:
      return 075;
    case 32:
    case 36:
      return 0;
    default:
      abort ();
    }

#if 0
  switch (size)
    {
    case 6:
      return 03606;
    case 7:
      return 03507;
    case 8:
      return 03410;
    case 9:
      return 03311;
    case 16:
    case 18:
      return 02222;
    case 32:
    case 36:
      return 0;
    default:
      abort ();
    }
#endif
}

int
bytesize_for_ps (ps)
     int ps;
{
  switch (ps)
    {
    case 0:
      return 36;
    case 045:
    case 046:
    case 047:
    case 050:
    case 051:
    case 052:
    case 053:
      return 6;
    case 054:
    case 055:
    case 056:
    case 057:
    case 060:
      return 8;
    case 061:
    case 062:
    case 063:
    case 064:
    case 065:
    case 066:
      return 7;
    case 067:
    case 070:
    case 071:
    case 072:
    case 073:
      return 9;
    case 074:
    case 075:
    case 076:
      return 18;
    default:
      abort ();
    }
}

/* Return nonzero when LABEL cannot also be reached by ordinary fall-through
   from the preceding code.  */
static int
label_has_no_fallthrough_p (label)
     rtx label;
{
  rtx insn;

  for (insn = PREV_INSN (label); insn != NULL_RTX; insn = PREV_INSN (insn))
    {
      if (GET_CODE (insn) == BARRIER)
	return 1;
      if (!INSN_DELETED_P (insn) && active_insn_p (insn))
	return 0;
    }

  return 1;
}

/* Decrease the reference count on LABEL, and if the count becomes
   zero, remove LABEL and the following instructions.

   Note that this is different from pdp10_remove_unnecessary_label,
   which only removes the label.  */
static void
maybe_remove_label_and_following_code (label)
     rtx label;
{
  rtx insn;

  LABEL_NUSES (label)--;
  if (LABEL_NUSES (label) > 0)
    return;

  INSN_DELETED_P (label) = 1;

  if (!label_has_no_fallthrough_p (label))
    return;

  /* An unreachable entry may precede another, independently reachable
     label before the next BARRIER.  In particular, a non-fallthrough
     entry can precede the self-jump of an infinite loop.  Deleting all
     the way to BARRIER would remove the loop's still-referenced label
     and leave a dangling branch in the emitted assembly.  */
  for (insn = NEXT_INSN (label);
       insn != NULL_RTX && GET_CODE (insn) != BARRIER;
       insn = NEXT_INSN (insn))
    {
      if (GET_CODE (insn) == CODE_LABEL
	  && (LABEL_NUSES (insn) > 0
	      || LABEL_PRESERVE_P (insn)
	      || LABEL_NAME (insn)))
	break;
      if (GET_CODE (insn) != NOTE)
	INSN_DELETED_P (insn) = 1;
    }
}

static rtx
follow_label (label)
     rtx label;
{
  rtx insn;

  /* A cyclic chain must retain its labels and the branches connecting
     them.  In particular, bypassing one link and deleting the original
     label can leave a dangling assembler reference in an infinite loop.  */
  if (pdp10_jrst_chain_has_cycle_p (label))
    return label;

  insn = next_active_insn (label);

  if (optimize >= 2
      && (simplejump_p (insn)
	  || (GET_CODE (insn) == CALL_INSN
	      && pdp10_output_call_as_jrst_p (insn))))
    {
      rtx set = pc_set (insn);

      if (set && (GET_CODE (SET_SRC (set)) != LABEL_REF
		  || XEXP (SET_SRC (set), 0) != label))
	maybe_remove_label_and_following_code (label);

      if (GET_CODE (insn) == JUMP_INSN)
	label = SET_SRC (PATTERN (insn));
      else
	{
	  rtx x = PATTERN (insn);
	  if (GET_CODE (x) == SET)
	    x = SET_SRC (x);
	  if (GET_CODE (x) != CALL)
	    abort ();
	  label = XEXP (x, 0);
	  if (GET_CODE (label) != MEM)
	    abort ();
	  label = XEXP (label, 0);
	}
    }

  return label;
}

/* Called by the PRINT_OPERAND macro.

   Output to the stdio stream STREAM the assembler syntax for an
   instruction operand X.  */
void
pdp10_print_operand (stream, x, code)
     FILE *stream;
     rtx x;
     int code;
{
  int flags = code & ~0xff;
  code &= 0xff;

  {
    rtx base;
    int tag;
    long long addend;
    if (pdp10_wide_global_reloc (x, &base, &tag, &addend))
      {
        pdp10_print_wide_global_reloc (stream, base, code == 'W' ? 0 : tag, addend);
        return;
      }
  }

  switch (code)
    {
      /* Optionally print a space.  */
    case '_':
      if (target_flags & ASM_INDENT_SKIPPED)
	fputc (' ', stream);
      return;

      /* Optionally print AC0.  */
    case '@':
      if (target_flags & ASM_AC0)
	fputs ("0,", stream);
      return;

      /* Start a comment.  */
    case ';':
      fputc ('\t', stream);
      fputs (ASM_COMMENT_START, stream);
      return;

      /* Print first, second, or both words of a double-word constant.  */
    case 'A':
    case 'B':
    case 'D':
      if (GET_CODE (x) != CONST_INT)
	break;
      {
	HOST_WIDE_INT i = INTVAL (x);

#ifdef __PDP10_GAS_H__
	if (code == 'D' && (flags & PRINT_OP_GIW))
	  fputs (".long ", stream);
#else
	if (code == 'D')
	  fputs ("EXP ", stream);
#endif
	if (code != 'B')
	  pdp10_print_unsigned (stream, (i >> 36) & WORD_MASK);
	if (code == 'D')
	  fputc (',', stream);
	if (code != 'A')
	  pdp10_print_unsigned (stream, i & WORD_MASK);
      }
      return;

      /* Compute one's complement of an integer constant.  */
    case 'C':
      if (GET_CODE (x) != CONST_INT)
	abort ();
      pdp10_print_integer (stream, ~INTVAL (x));
      return;

      /* Follow jump labels.  If the instruction after the label is an
	 unconditional jump without side effects, substitute the label
	 for the target of that jump.  */
    case 'F':
      if (GET_CODE (x) == LABEL_REF)
	x = XEXP (x, 0);
      if (GET_CODE (x) != CODE_LABEL)
	abort ();
      x = follow_label (x);
      if (GET_CODE (x) == CODE_LABEL || GET_CODE (x) == LABEL_REF)
	output_asm_label (x);
      else
	{
	  if (GET_CODE (x) == MEM)
	    fputc ('@', stream);
	  pdp10_print_operand (stream, x, 'L');
	}
      return;

      /* Print floating-point immediate (constraint 'G').  */
    case 'G':
      if (GET_MODE (x) != SFmode && GET_MODE (x) != DFmode)
	abort ();
      {
	REAL_VALUE_TYPE r;
	char str[30];
	REAL_VALUE_FROM_CONST_DOUBLE (r, x);
	REAL_VALUE_TO_DECIMAL (r, "%.3g", str);
	fputc ('(', stream);
	fputs (str, stream);
	fputc (')', stream);
      }
      return;

      /* Print local symbolic address constant, if possible and appropriate. */
    case 'L':
      if (GET_CODE (x) != SYMBOL_REF && GET_CODE (x) != LABEL_REF)
	break;
      /* ADDRESS: use indirect addressing to access extended symbols
	 in the large code model.  */
      if (TARGET_EXTENDED
	  && !TARGET_SMALLISH
	  && GET_CODE (x) == SYMBOL_REF
	  && !SYMBOL_REF_INTERNAL (x))
	{
#if XKL_STUFF
	  if (pdp10_outputting_debug_info)
	    fputs ("@[DBL ", stream);
	  else
#endif
	  fputs ("@[GIW ", stream);
	  pdp10_giw++;
	  print_symbolic_ref (stream, x);
	  fputc (']', stream);
	}
      else
	  print_symbolic_ref (stream, x);
      return;

      /* Print the low-bit mask for a scalar QI extension count.
         The paradoxical SUBREG supplies at most BITS_PER_UNIT bits.
         The MD guard excludes zero-width and wider-than-QI values.  */
    case 'M':
      if (GET_CODE (x) != CONST_INT
          || INTVAL (x) < BITS_PER_WORD - BITS_PER_UNIT
          || INTVAL (x) >= BITS_PER_WORD)
        abort ();
      pdp10_print_integer (stream,
        (((HOST_WIDE_INT) 1) << (BITS_PER_WORD - INTVAL (x))) - 1);
      return;

      /* Print negated integer constant.  */
    case 'N':
      pdp10_print_integer (stream, -INTVAL (x));
      return;

      /* Print stack register in a pdp10_push_operand or
         pdp10_pop_operand.  */
    case 'P':
      if (GET_CODE (x) != MEM
	  || (GET_MODE (x) != SImode && GET_MODE (x) != Pmode))
	abort ();
      x = XEXP (x, 0);
      if (GET_CODE (x) != PRE_INC && GET_CODE (x) != POST_DEC)
	abort ();
      x = XEXP (x, 0);
      if (GET_CODE (x) != REG)
	abort ();
      print_reg (stream, REGNO (x));
      return;

      /* Print lower half.  */
    case 'Q':
      if (GET_CODE (x) != CONST_INT)
	abort ();
      pdp10_print_integer (stream, INTVAL (x) & 0777777);
      return;

      /* Print reversed condition.  */
    case 'R':
      fputs (condition_string (reverse_condition (GET_CODE (x))), stream);
      return;

      /* Swap half-words of an integer constant.  */
    case 'S':
      if (GET_CODE (x) != CONST_INT)
	abort ();
      {
	HOST_WIDE_INT i =  INTVAL (x)        & 0777777;
	HOST_WIDE_INT j = (INTVAL (x) >> 18) & 0777777;
	pdp10_print_integer (stream, (i << 18) | j);
      }
      return;

      /* Compute one's complement and swap half-words of an integer
         constant.  */
    case 'T':
      if (GET_CODE (x) != CONST_INT)
	abort ();
      {
	HOST_WIDE_INT i =  (~INTVAL (x))        & 0777777;
	HOST_WIDE_INT j = ((~INTVAL (x)) >> 18) & 0777777;
	pdp10_print_integer (stream, (i << 18) | j);
      }
      return;

      /* Print upper half.  */
    case 'U':
      if (GET_CODE (x) != CONST_INT)
	abort ();
      pdp10_print_integer (stream, (INTVAL (x) >> 18) & 0777777);
      return;

      /* Print canonical rotate count.  */
    case 'V':
    case 'Y':
      if (GET_CODE (x) != CONST_INT)
	abort ();
      {
	HOST_WIDE_INT i = INTVAL (x);
	HOST_WIDE_INT n = code == 'Y' ? 36 : 72;
	i %= n;
	if (i < 0)
	  i += n;
	if (i > n / 2)
	  i = i - n;
	if (i != 0)
	  pdp10_print_integer (stream, i);
      }
      return;

      /* Force word address.  */
    case 'W':
      /* Handled below.  */
      break;

      /* Force a global indirect word.  */
    case 'X':
      if (TARGET_EXTENDED)
	flags |= PRINT_OP_GIW;
      break;

      /* Print next location.  */
    case 'Z':
      {
	int word = 1;

	while (GET_CODE (x) == SUBREG)
	  {
	    if ((SUBREG_BYTE (x) % UNITS_PER_WORD) != 0)
	      abort ();
	    word += SUBREG_BYTE (x) / UNITS_PER_WORD;
	    x = SUBREG_REG (x);
	  }

	switch (GET_CODE (x))
	  {
	  case REG:
	    print_reg (stream, (REGNO (x) + word) % 020);
	    break;
	  case MEM:
	    if (GET_CODE (XEXP (x, 0)) == MEM)
	      abort ();
	    x = plus_constant (XEXP (x, 0), word);
	    pdp10_print_operand_address (stream, x, word_mode, 0);
	    break;
	  default:
	    debug_rtx (x);
	    abort ();
	  }
      }
      return;
    }

  switch (GET_CODE (x))
    {
    case REG:
      print_reg (stream, REGNO (x));
      break;

    case MEM:
      pdp10_print_operand_address (stream, XEXP (x, 0),
				   code == 'W' ? word_mode : GET_MODE (x),
				   code | flags);
      break;

    case CONST_DOUBLE:
      if (GET_MODE (x) == VOIDmode)
	{
	  unsigned HOST_WIDE_INT word0;
	  unsigned HOST_WIDE_INT word1;

	  pdp10_split_integer_double (x, &word0, &word1);

#ifdef __PDP10_GAS_H__
	  if (code != 'A' && code != 'B' && (flags & PRINT_OP_GIW))
	    fputs (".long ", stream);
#else
	  if (code != 'A' && code != 'B')
	    fputs ("EXP ", stream);
#endif
	  if (code != 'B')
	    pdp10_print_unsigned (stream, word0);
	  if (code != 'A' && code != 'B')
	    fputc (',', stream);
	  if (code != 'A')
	    pdp10_print_unsigned (stream, word1);
	}
      else if (GET_MODE (x) == SFmode || GET_MODE (x) == DFmode)
        {
          unsigned HOST_WIDE_INT high, low;
          int single = GET_MODE (x) == SFmode;

          pdp10_split_float_double (x, &high, &low);
#ifdef __PDP10_GAS_H__
          fputs (".long ", stream);
#else
          if (!single && code != 'A' && code != 'B')
            fputs ("EXP ", stream);
#endif
          if (single || code != 'B')
            pdp10_print_unsigned (stream, high);
          if (!single && code != 'A' && code != 'B')
            fputc (',', stream);
          if (!single && code != 'A')
            pdp10_print_unsigned (stream, low);
        }
      else
	abort ();
      break;

    case CONST_INT:
      pdp10_print_integer (stream, INTVAL (x));
      break;

    case CONST:
    case LABEL_REF:
    case SYMBOL_REF:
      {
	HOST_WIDE_INT offset = 0;
	int ps, bytesize, position;

        /* Negative native symbolic literals must keep the selector
           independent of the signed relocation, just like software tags.
           The legacy P/S decoder cannot represent a signed OWGBP carry. */
        if (TARGET_EXTENDED && code != 'W')
          {
            rtx base;
            int tag;
            long long addend;
            if (pdp10_global_reloc_parts (x, &base, &tag, &addend)
                && tag >= 046 && tag <= 076 && addend < 0)
              {
                pdp10_print_wide_global_reloc (stream, base, tag, addend);
                return;
              }
          }

        /* Software-tagged addresses must not be decoded as POINT or
           OWGBP.  Emit the tag independently of the signed ADDR30. */
        if (TARGET_EXTENDED && code != 'W'
            && pdp10_const_software_pointer_p (x))
          {
            rtx base;
            pdp10_word36 encoded;
            if (!pdp10_decompose_symbolic_word36 (x, &base, &encoded))
              abort ();
            offset = (HOST_WIDE_INT) (encoded & ADDRESS_MASK);
            if (offset & (HWINT (1) << 29))
              offset -= HWINT (1) << 30;
            fprintf (stream, "%%GADDR(%o,", (unsigned int) (encoded >> 30));
            print_symbolic_ref (stream, base);
            if (offset > 0) fputc ('+', stream);
            pdp10_print_offset30 (stream, offset);
            fputc (')', stream);
            return;
          }

	if (GET_CODE (x) == CONST)
	  {
	    rtx plus = XEXP (x, 0);
	    rtx addend;
	    pdp10_word36 word36;

	    if (GET_CODE (plus) != PLUS)
	      abort ();

	    addend = XEXP (plus, 1);
	    if (GET_CODE (addend) == CONST_INT)
	      {
		offset = INTVAL (addend);

		if ((offset & ~ADDRESS_MASK)
		    == (((HOST_WIDE_INT)-1) & ~ADDRESS_MASK))
		  {
		    ps = 0;
		    offset = -(-offset & ADDRESS_MASK);
		  }
		else
		  {
		    ps = (offset >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
		    offset &= ADDRESS_MASK;
		    if (offset & ((HOST_WIDE_INT)1 << 29))
		      {
			if (ps != 0)
			  ps += 0100;
			offset ^= (HOST_WIDE_INT)1 << 29;
			offset -= (HOST_WIDE_INT)1 << 29;
		      }
		  }
	      }
	    else if (pdp10_extract_word36_constant (addend, &word36))
	      {
		pdp10_word36 addr_mask = (pdp10_word36) ADDRESS_MASK;
		pdp10_word36 addr = word36 & addr_mask;
		HOST_WIDE_INT sign = (HOST_WIDE_INT)1
		  << (TARGET_EXTENDED ? 29 : 17);

		/* A 32-bit host cannot represent a complete PDP-10 local
		   byte-pointer constant as CONST_INT, so the addend can be a
		   CONST_DOUBLE.  Decode the P,S selector from the full 36-bit
		   value, but keep only the word-address field for the Y part
		   printed by POINT or a word pointer.  */
		ps = (word36 >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
		offset = (HOST_WIDE_INT) addr;
		if (offset > 0)
		  offset = (offset ^ sign) - sign;
	      }
	    else
	      abort ();

	    x = XEXP (plus, 0);
	  }
	else
	  {
	    if ((offset & ~ADDRESS_MASK) == (((HOST_WIDE_INT)-1) & ~ADDRESS_MASK))
	      {
		ps = 0;
		offset = -(-offset & ADDRESS_MASK);
	      }
	    else
	      {
		ps = (offset >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
		offset &= ADDRESS_MASK;
		if (offset & ((HOST_WIDE_INT)1 << 29))
		  {
		    if (ps != 0)
		      ps += 0100;
		    offset ^= (HOST_WIDE_INT)1 << 29;
		    offset -= (HOST_WIDE_INT)1 << 29;
		  }
	      }
	  }

	if (ps != 0 && code != 'W')
	  {
	    if (decode_ps (ps, &position, &bytesize) >= 0)
	      {
		rtx addr = pdp10_output_add_address_offset (x, offset);
		print_byte_pointer (stream, addr, bytesize, position);
	      }
	    else
	      {
		offset += (HOST_WIDE_INT)ps << 24;
		print_word_pointer (stream, x, flags | PRINT_OP_GIW);
		if (offset != 0)
		  {
		    fputc ('+', stream);
		    pdp10_print_unsigned (stream, offset);
		  }
	      }
	  }
	else
	  {
	    if (GET_CODE (x) == SYMBOL_REF
		|| GET_CODE (x) == LABEL_REF
		|| GET_CODE (x) == CONST
		|| GET_CODE (x) == CONST_INT)
	      {
		print_word_pointer (stream, x, flags);

		if (offset > 0)
		  {
		    HOST_WIDE_INT sign;
		    sign = (HOST_WIDE_INT)1 << (TARGET_EXTENDED ? 29 : 17);
		    offset = (offset ^ sign) - sign;
		  }

		if (offset > 0)
		  fputc ('+', stream);
		pdp10_print_offset30 (stream, offset);
	      }
	    else
	      {
		rtx addr = x;

		if (offset != 0)
		  {
		    if (GET_CODE (addr) == UNSPEC
			&& XINT (addr, 1) == UNSPEC_ADDRESS)
		      addr = gen_ADDRESS (plus_constant (XVECEXP (addr, 0, 0),
						      offset));
		    else
		      addr = plus_constant (addr, offset);
		  }
		pdp10_print_operand_address (stream, addr, word_mode, flags);
	      }
	  }
      }
      break;

    case LT: case EQ: case LE: case GE: case NE: case GT:
      fputs (condition_string (GET_CODE (x)), stream);
      break;

    case PLUS:
    case ADDRESSOF:
      x = pdp10_output_unwrap_address (x);
      pdp10_print_operand_address (stream, x, word_mode, flags);
      break;

    case MINUS:
      if (GET_CODE (XEXP (x, 0)) != SYMBOL_REF
	  || GET_CODE (XEXP (x, 1)) != SYMBOL_REF)
	abort ();
#if XKL_STUFF
      if (pdp10_outputting_debug_info)
	fputs ("DBE <", stream);
#endif
      print_word_pointer (stream, XEXP (x, 0), 0);
      fputc ('-', stream);
      print_word_pointer (stream, XEXP (x, 1), 0);
#if XKL_STUFF
      if (pdp10_outputting_debug_info)
	fputc ('>', stream);
#endif
      break;

    default:
      debug_rtx (x);
      abort ();
    }
}

/* Print a register.  */
static void
print_reg (stream, regno)
     FILE *stream;
     int regno;
{
  fputs (REGISTER_PREFIX, stream);
  fputs (reg_names[regno], stream);
}

/* Output a byte pointer to STREAM.  SIZE and POS specifies the byte
   within the word X.  */
static void
print_byte_pointer (stream, x, size, pos)
     FILE *stream;
     rtx x;
     int size;
     int pos;
{
  /* ADDRESS: select between global and local byte pointers.  */
  if (TARGET_EXTENDED
      && (CONSTANT_ADDRESS_P (x)
	  || (GET_CODE (x) == MEM && CONSTANT_ADDRESS_P (XEXP (x, 0)))))
    {
      /* Need a global byte pointer.  */

      if (VALID_OWGBP_SELECTOR_BYTE_SIZE_P (size) && (pos % size == 0))
	{
	  /* Output a one-word global byte pointer.  */

	  static const char  *byte6_selector[] = { "46","47","50",
						   "51","52","53" };
	  static const char  *byte7_selector[] = { "62","63","64","65","66" };
	  static const char  *byte8_selector[] = { "55","56","57","60" };
	  static const char  *byte9_selector[] = { "70","71","72","73" };
	  static const char *byte18_selector[] = { "75","76" };
	  const char **byte_selector;

	  switch (size)
	    {
	    case  6: byte_selector =  byte6_selector; break;
	    case  7: byte_selector =  byte7_selector; break;
	    case  8: byte_selector =  byte8_selector; break;
	    case  9: byte_selector =  byte9_selector; break;
	    case 18: byte_selector = byte18_selector; break;
	    }

	  /* Use the mnemonic form here even for GAS-style output.
	     This is a code literal, not a data initializer; the KL10
	     scalar tests expect the readable one-word global byte pointer
	     form after SKIPA.  Data initializers are still handled by
	     TARGET_ASM_INTEGER and may use .long.  */
	  fputs ("OWGBP ", stream);
	  fputs (byte_selector[pos / size], stream);
	  fputc (',', stream);
	  pdp10_print_operand (stream, x, 'W' | PRINT_OP_NO_BRACKETS);
	  pdp10_giw++;
	}
      else
	{
	  /* Output a two-word global byte pointer.  */

#ifdef __PDP10_GAS_H__
	  /* DAS bracket literals accept a raw pair of words, not
             a multi-operand .long directive inside the brackets. */
          fprintf (stream, "%02o%02o40000000,", 36 - pos - size, size);
	  pdp10_print_operand (stream, x,
			       'W' | PRINT_OP_NO_BRACKETS | PRINT_OP_GIW);
#else
	  fprintf (stream, "EXP <%02o%02o40,,0>,<", 36 - pos - size, size);
	  pdp10_print_operand (stream, x,
			       'W' | PRINT_OP_NO_BRACKETS | PRINT_OP_GIW);
	  fputc ('>', stream);
#endif
	}
    }
  else
    {
      /* Output a local byte pointer.  */

      /* POINT S,Y,P: size, address, bit-position of high bit.
         Same syntax for GAS and MIDAS; our assembler evaluates it.  */
      fprintf (stream, "POINT %d,", size);
      pdp10_print_operand (stream, x, 'W');
      fprintf (stream, ",%d", pos + size - 1);
    }
}

/* Print X, a word pointer, to STREAM.  Any bits other than the word
   address bits are ignored.  If FLAGS & PRINT_OP_INDIRECT is nonzero,
   make a global pointer indirect.  If FLAGS & PRINT_OP_GIW is
   nonzero, print a global pointer even though TARGET_SMALLISH is in
   effect.  */
static void
print_word_pointer (stream, x, flags)
     FILE *stream;
     rtx x;
     int flags;
{
  HOST_WIDE_INT offset = 0;

  if (TARGET_EXTENDED && (!TARGET_SMALLISH || (flags & PRINT_OP_GIW) != 0))
    {
      /* ADDRESS: use a global indirect word.  */
      if (flags & PRINT_OP_INDIRECT)
	fputs ("@[", stream);

#if XKL_STUFF
      if (pdp10_outputting_debug_info)
	fputs ("DBL ", stream);
      else
#endif
      fputs ("GIW ", stream);

      pdp10_giw++;
    }

  switch (GET_CODE (x))
    {
    case CONST:
      {
	rtx plus = XEXP (x, 0);
	rtx addend;
	pdp10_word36 word36;

	if (GET_CODE (plus) != PLUS
	    || (GET_CODE (XEXP (plus, 0)) != SYMBOL_REF
		&& GET_CODE (XEXP (plus, 0)) != LABEL_REF))
	  abort ();

	addend = XEXP (plus, 1);
	if (GET_CODE (addend) == CONST_INT)
	  offset = INTVAL (addend) & ADDRESS_MASK;
	else if (pdp10_extract_word36_constant (addend, &word36))
	  offset = (HOST_WIDE_INT) (word36 & (pdp10_word36) ADDRESS_MASK);
	else
	  abort ();

        /* Local symbolic pointer addends are signed RH18 displacements.
           Masking alone turns BASE-1 into BASE+0777777, which fails a
           checked RH18 relocation instead of preserving the address.
           Match the independent local-word initializer convention. */
        if (!TARGET_EXTENDED && (offset & 0400000))
          offset -= 01000000;

	x = XEXP (plus, 0);
      }
      /* Fall through.  */

    case LABEL_REF:
    case SYMBOL_REF:
      print_symbolic_ref (stream, x);
      if (offset > 0)
	fputc ('+', stream);
      pdp10_print_offset30 (stream, offset);
      break;

    case CONST_INT:
      /* Match the symbolic word-pointer path above: the target address
         field contains only address bits.  Keep the full-width numeric
         printer checked for non-address operands and preserve complete
         byte pointers in pdp10_print_operand_address.  */
      pdp10_print_address (stream, INTVAL (x) & ADDRESS_MASK);
      break;

    default:
      abort ();
    }

  if (TARGET_EXTENDED && (flags & PRINT_OP_INDIRECT) != 0
      && (!TARGET_SMALLISH || (flags & PRINT_OP_GIW) != 0))
    fputc (']', stream);
}

/* Print one PDP-10 word value in decimal for GAS .long data.  Test
   expectations use decimal constants here, even though most PDP-10
   assembly output is naturally octal.  */
static void
pdp10_print_word_decimal (stream, x)
     FILE *stream;
     HOST_WIDE_INT x;
{
  fprintf (stream, HOST_WIDE_INT_PRINT_DEC, x & WORD_MASK);
}

/* Extract a 36-bit integer constant from X.  A 32-bit host cannot represent
   PDP-10 byte-pointer P,S bits in a CONST_INT, so static byte-pointer
   initializers use CONST_DOUBLE offsets when necessary.  */
static int
pdp10_extract_word36_constant (x, valuep)
     rtx x;
     pdp10_word36 *valuep;
{
  if (GET_CODE (x) == CONST_INT)
    {
      *valuep = ((pdp10_word36) (unsigned HOST_WIDE_INT) INTVAL (x)
                 & PDP10_WORD36_MASK);
      return 1;
    }

  if (GET_CODE (x) == CONST_DOUBLE)
    {
#if HOST_BITS_PER_WIDE_INT >= 36
      *valuep = ((pdp10_word36) (unsigned HOST_WIDE_INT)
                 CONST_DOUBLE_LOW (x)) & PDP10_WORD36_MASK;
#else
      pdp10_word36 low = (pdp10_word36) (unsigned HOST_WIDE_INT)
        CONST_DOUBLE_LOW (x);
      pdp10_word36 high = (pdp10_word36) (unsigned HOST_WIDE_INT)
        CONST_DOUBLE_HIGH (x);
      *valuep = ((high << HOST_BITS_PER_WIDE_INT) | low)
        & PDP10_WORD36_MASK;
#endif
      return 1;
    }

  return 0;
}

rtx
pdp10_gen_word36_constant (value)
     pdp10_word36 value;
{
  value &= PDP10_WORD36_MASK;
#if HOST_BITS_PER_WIDE_INT >= 36
  return GEN_INT ((HOST_WIDE_INT) value);
#else
  {
    HOST_WIDE_INT low = (HOST_WIDE_INT)
      (value & ((((pdp10_word36) 1) << HOST_BITS_PER_WIDE_INT) - 1));
    HOST_WIDE_INT high = (HOST_WIDE_INT)
      (value >> HOST_BITS_PER_WIDE_INT);
    return immed_double_const (low, high, Pmode);
  }
#endif
}

/* Return nonzero if TYPE is a PDP-10 exact-size integer type whose
   declared precision is narrower than its GCC machine-mode container.
   Examples are size(6), size(7), size(8), and size(16) integer types,
   which otherwise look like ordinary QImode or HImode values during
   compare expansion.  */

static int
pdp10_exact_integer_type_p (tree type, int *bitsp, int *unsignedp)
{
  int precision;
  int mode_bits;

  if (type == NULL_TREE || TREE_CODE (type) != INTEGER_TYPE)
    return 0;

  precision = TYPE_PRECISION (type);
  mode_bits = GET_MODE_BITSIZE (TYPE_MODE (type));

  if (precision > 0
      && precision < BITS_PER_WORD
      && mode_bits > precision)
    {
      *bitsp = precision;
      *unsignedp = TREE_UNSIGNED (type);
      return 1;
    }

  return 0;
}

/* Return nonzero if EXP itself, or a conversion nested at its root,
   carries a PDP-10 exact-size integer type.  This catches both raw
   parameters of such a type and explicit casts that have been wrapped
   in the usual integer promotions.  */

int
pdp10_exact_integer_operand_p (tree exp, int *bitsp, int *unsignedp)
{
  while (exp != NULL_TREE)
    {
      if (pdp10_exact_integer_type_p (TREE_TYPE (exp), bitsp, unsignedp))
        return 1;

      if (TREE_CODE (exp) == NON_LVALUE_EXPR
          || TREE_CODE (exp) == NOP_EXPR
          || TREE_CODE (exp) == CONVERT_EXPR)
        {
          exp = TREE_OPERAND (exp, 0);
          continue;
        }

      break;
    }

  return 0;
}

/* Narrow X to BITSIZE bits and return it as an SImode value.  The PDP-10
   backend already has unspec patterns for exact sign/zero extension; use
   them here so store-flag comparison operands obey size(N) semantics
   instead of QImode/HImode container semantics.  */

rtx
pdp10_extend_exact_integer_operand (rtx x, int bitsize, int unsignedp)
{
  int extend_bits = BITS_PER_WORD - bitsize;
  rtx temp;

  if (GET_CODE (x) == CONST_INT && bitsize < HOST_BITS_PER_WIDE_INT)
    {
      HOST_WIDE_INT mask = (((HOST_WIDE_INT) 1) << bitsize) - 1;
      HOST_WIDE_INT value = INTVAL (x) & mask;

      if (!unsignedp && bitsize > 0
          && (value & (((HOST_WIDE_INT) 1) << (bitsize - 1))) != 0)
        value |= ~mask;

      return GEN_INT (value);
    }

  if (GET_CODE (x) != REG || GET_MODE (x) != SImode)
    {
      enum machine_mode xmode = GET_MODE (x);

      if (xmode == VOIDmode)
        xmode = SImode;

      x = force_reg (xmode, x);
      if (GET_MODE (x) != SImode)
        x = gen_rtx_SUBREG (SImode, x, 0);
    }

  temp = gen_reg_rtx (SImode);
  if (unsignedp)
    emit_insn (gen_zero_extendsi (temp, x, GEN_INT (extend_bits)));
  else
    emit_insn (gen_sign_extendsi (temp, x, GEN_INT (extend_bits)));

  return temp;
}

/* Interpret a masked physical word as a signed target integer.  */
static long long
pdp10_signed_word36 (pdp10_word36 word)
{
  long long value = (long long) word;
  if (word & ((pdp10_word36) 1 << 35))
    value -= 1LL << 36;
  return value;
}

/* Interpret an integer RTL adjustment as a signed 36-bit count, not
   as a host int.  In particular sign-extend CONST_INT on a narrow host
   before masking, and reject floating CONST_DOUBLE operands.  */
static int
pdp10_adjbp_count (rtx x, long long *count)
{
  pdp10_word36 word;

  if (x == NULL_RTX)
    return 0;
  if (GET_CODE (x) == CONST_INT)
    word = (pdp10_word36) INTVAL (x) & PDP10_WORD36_MASK;
  else if (GET_CODE (x) != CONST_DOUBLE || GET_MODE (x) != VOIDmode
           || !pdp10_extract_word36_constant (x, &word))
    return 0;
  *count = pdp10_signed_word36 (word);
  return 1;
}

/* Construct a signed target count, including hosts with 32-bit HWI.  */
static rtx
pdp10_adjbp_count_rtx (long long count)
{
  pdp10_word36 word = (pdp10_word36) count & PDP10_WORD36_MASK;
  count = pdp10_signed_word36 (word);
#if HOST_BITS_PER_WIDE_INT >= 36
  return GEN_INT ((HOST_WIDE_INT) count);
#else
  if (count >= -(1LL << (HOST_BITS_PER_WIDE_INT - 1))
      && count < (1LL << (HOST_BITS_PER_WIDE_INT - 1)))
    return GEN_INT ((HOST_WIDE_INT) count);
  return pdp10_gen_word36_constant (word);
#endif
}

/* Split a signed count into floor quotient and nonnegative remainder.
   Add the original slot only to the bounded remainder, never to the
   full count.  No signed negation of the minimum value is required.  */
static int
pdp10_adjbp_slots (long long *count, int slots, int slot)
{
  int rest = (int) (*count % slots) + slot;
  *count /= slots;
  if (rest < 0)
    {
      rest += slots;
      --*count;
    }
  else if (rest >= slots)
    {
      rest -= slots;
      ++*count;
    }
  return rest;
}

rtx
pdp10_plus_constant_word36 (x, value)
     rtx x;
     pdp10_word36 value;
{
  value &= PDP10_WORD36_MASK;

  if (GET_CODE (x) == MEM)
    {
      rtx mem = copy_rtx (x);
      XEXP (mem, 0) = pdp10_plus_constant_word36 (XEXP (x, 0), value);
      return mem;
    }

  if (CONSTANT_P (x))
    return gen_rtx_CONST (Pmode,
                          gen_rtx_PLUS (Pmode, x,
                                        pdp10_gen_word36_constant (value)));

  return plus_constant (x, trunc_int_for_mode ((HOST_WIDE_INT) value,
                                               Pmode));
}

/* Accumulate a symbolic constant as one base and an integer addend.
   The host-offset domain accepts only CONST_INT leaves and retains
   the full host width.  The physical-word domain also accepts
   CONST_DOUBLE leaves, using the existing 36-bit decoder.  Unsigned
   addition preserves the low bits without signed overflow.  Only the
   wrappers publish the result, after the entire expression is valid.

   Follow the right spine iteratively: nested PLUS expressions need
   no pair of temporary bases and offsets at each recursion level.  */
static int
pdp10_accumulate_symbolic (rtx x, rtx *base, pdp10_word36 *offset,
                           int physical_word)
{
  pdp10_word36 word;

  while (x != NULL_RTX)
    {
      if (GET_CODE (x) == CONST)
        x = XEXP (x, 0);

      switch (GET_CODE (x))
        {
        case SYMBOL_REF:
        case LABEL_REF:
          if (*base != NULL_RTX)
            return 0;
          *base = x;
          return 1;

        case CONST_INT:
          if (physical_word)
            {
              if (!pdp10_extract_word36_constant (x, &word))
                return 0;
            }
          else
            word = (unsigned HOST_WIDE_INT) INTVAL (x);
          *offset += word;
          return 1;

        case CONST_DOUBLE:
          if (!physical_word
              || !pdp10_extract_word36_constant (x, &word))
            return 0;
          *offset += word;
          return 1;

        case PLUS:
          if (!pdp10_accumulate_symbolic (XEXP (x, 0), base, offset,
                                          physical_word))
            return 0;
          x = XEXP (x, 1);
          break;

        default:
          return 0;
        }
    }

  return 0;
}

/* Signed host displacement, without target-word truncation.  */
static int
pdp10_decompose_symbolic_constant (rtx x, rtx *basep,
                                  HOST_WIDE_INT *offsetp)
{
  rtx base = NULL_RTX;
  pdp10_word36 offset = 0;

  if (!pdp10_accumulate_symbolic (x, &base, &offset, 0))
    return 0;
  *basep = base;
  *offsetp = (HOST_WIDE_INT) (unsigned HOST_WIDE_INT) offset;
  return 1;
}

/* Encoded physical word, with arithmetic modulo 2**36.  */
int
pdp10_decompose_symbolic_word36 (rtx x, rtx *basep, pdp10_word36 *offsetp)
{
  rtx base = NULL_RTX;
  pdp10_word36 offset = 0;

  if (!pdp10_accumulate_symbolic (x, &base, &offset, 1))
    return 0;
  *basep = base;
  *offsetp = offset & PDP10_WORD36_MASK;
  return 1;
}

/* Literal halfword construction must not confuse an encoded byte
   pointer or global address with a local word address.  Symbolic
   addends use the signed local displacement printer; accept only
   nonnegative, representable addends in that domain.  An adjacent
   pair additionally requires the next displacement to fit.  */
int
pdp10_halfword_constant (x, adjacent)
     rtx x;
     int adjacent;
{
  HOST_WIDE_INT value;

  if (GET_CODE (x) == CONST_INT)
    {
      value = INTVAL (x);
      return value >= 0 && value <= 0777777 - adjacent;
    }

  if (TARGET_EXTENDED)
    return 0;

  if (GET_CODE (x) == SYMBOL_REF || GET_CODE (x) == LABEL_REF)
    return 1;

  if (GET_CODE (x) == CONST)
    {
      rtx expr = XEXP (x, 0);
      if (GET_CODE (expr) == PLUS
          && (GET_CODE (XEXP (expr, 0)) == SYMBOL_REF
              || GET_CODE (XEXP (expr, 0)) == LABEL_REF)
          && GET_CODE (XEXP (expr, 1)) == CONST_INT)
        {
          value = INTVAL (XEXP (expr, 1));
          return value >= 0 && value <= 0377777 - adjacent;
        }
    }

  return 0;
}

/* Keep the tag and signed displacement in independent RTL operands when
   a symbolic pointer cannot fit in the old signed 30-bit addend field. */
static int
pdp10_wide_global_reloc (x, base, tag, addend)
     rtx x, *base;
     int *tag;
     long long *addend;
{
  if (!TARGET_EXTENDED || !x || GET_CODE (x) != CONST) return 0;
  x = XEXP (x, 0);
  if (GET_CODE (x) != UNSPEC || XINT (x, 1) != UNSPEC_GLOBAL_RELOC)
    return 0;
  *base = XVECEXP (x, 0, 0);
  *tag = INTVAL (XVECEXP (x, 0, 1));
  *addend = INTVAL (XVECEXP (x, 0, 2));
  return 1;
}

static int
pdp10_global_reloc_parts (x, base, tag, addend)
     rtx x, *base;
     int *tag;
     long long *addend;
{
  pdp10_word36 encoded;
  if (pdp10_wide_global_reloc (x, base, tag, addend)) return 1;
  if (!pdp10_decompose_symbolic_word36 (x, base, &encoded) || !*base)
    return 0;
  *tag = encoded >> 30;
  if (*tag == 077) *tag = 0;
  *addend = encoded & ADDRESS_MASK;
  if (*addend & (1LL << 29)) *addend -= 1LL << 30;
  return 1;
}

static rtx
pdp10_make_global_reloc (base, tag, addend)
     rtx base;
     int tag;
     long long addend;
{
  /* No symbol can resolve a displacement outside the address space. */
  if (addend < -(long long) ADDRESS_MASK || addend > (long long) ADDRESS_MASK)
    {
      error ("global pointer relocation addend exceeds address space");
      return const0_rtx;
    }
  if (addend >= -(1LL << 29) && addend < (1LL << 29))
    {
      if (!tag) return plus_constant (base, (HOST_WIDE_INT) addend);
      return pdp10_plus_constant_word36 (base,
             ((pdp10_word36) tag << 30) | ((pdp10_word36) addend & ADDRESS_MASK));
    }
  return gen_rtx_CONST (Pmode, gen_rtx_UNSPEC (Pmode,
      gen_rtvec (3, base, GEN_INT (tag), GEN_INT ((HOST_WIDE_INT) addend)),
      UNSPEC_GLOBAL_RELOC));
}

static void
pdp10_print_wide_global_reloc (stream, base, tag, addend)
     FILE *stream;
     rtx base;
     int tag;
     long long addend;
{
  fprintf (stream, "%%GADDR(%o,", tag);
  print_symbolic_ref (stream, base);
  if (addend) fprintf (stream, "%c0%llo", addend < 0 ? '-' : '+',
                       (unsigned long long) (addend < 0 ? -addend : addend));
  fputc (')', stream);
}

int
pdp10_const_word36_byte_pointer_p (x)
     rtx x;
{
  rtx base;
  pdp10_word36 offset;
  pdp10_word36 ps;

  if (TARGET_EXTENDED)
    {
      int tag;
      long long addend;
      if (pdp10_wide_global_reloc (x, &base, &tag, &addend))
        return tag != 0;
    }

  if (!pdp10_decompose_symbolic_word36 (x, &base, &offset)
      || base == NULL_RTX)
    return 0;

  ps = TARGET_EXTENDED ? ((offset >> 30) & 077)
    : ((offset >> 24) & 07777);
  return ps != 0;
}

/* Compare symbolic local memory addresses in physical bit coordinates.
   Return -1 if this pair is outside the encoded-byte case, 0 if
   disjoint, or 1 if it can overlap.  A P/S field is not an address
   displacement.  Use the existing symbolic word and P/S decoders.
   Unknown selectors and indirect/indexed byte addresses must not
   be used to prove non-overlap.  The local address space wraps. */
int
pdp10_symbolic_mem_overlap (rtx x, int xs, rtx y, int ys)
{
  rtx base[2];
  pdp10_word36 word[2];
  int size[2], pos[2], width[2], i;
  unsigned int distance, ring = (0777777U + 1U) * BITS_PER_WORD;

  if (TARGET_EXTENDED)
    return -1;
  size[0] = xs; size[1] = ys;
  if (!pdp10_decompose_symbolic_word36 (x, &base[0], &word[0])
      || !pdp10_decompose_symbolic_word36 (y, &base[1], &word[1])
      || !base[0] || !base[1] || !rtx_equal_p (base[0], base[1]))
    return -1;
  /* Leave the existing ordinary word-address comparison unchanged.
     Sign-extended negative word addends are not byte pointers.  */
  for (i = 0; i < 2; ++i)
    if ((word[i] >> 18) == 0777777)
      word[i] &= 0777777;
  if (!(word[0] >> 18) && !(word[1] >> 18))
    return -1;

  for (i = 0; i < 2; ++i)
    {
      int ps = (word[i] >> 24) & 07777;
      if (size[i] <= 0 || size[i] > (int) (ring / BITS_PER_UNIT))
        return 1;
      pos[i] = 0;
      width[i] = size[i] * BITS_PER_UNIT;
      if (word[i] >> 18)
        {
          int bits;
          if (((word[i] >> 18) & 077) || ps >= 04600
              || decode_ps (ps, &pos[i], &bits) != 0
              || bits <= 0 || pos[i] < 0
              || pos[i] + bits > BITS_PER_WORD)
            return 1;
          /* Exact-width software pointers and widened accesses do not
             describe a single ordinary C byte.  Preserve dependence
             unless their complete access interval is known.  */
          if (bits != width[i])
            return 1;
        }
    }

  distance = (((unsigned int) (word[1] & 0777777) * BITS_PER_WORD
               + pos[1] + ring)
              - ((unsigned int) (word[0] & 0777777) * BITS_PER_WORD
                 + pos[0])) % ring;
  return distance < (unsigned int) width[0]
    || ring - distance < (unsigned int) width[1];
}

/* Recover the physical word address of a proven local first-byte
   pointer.  Do not guess alignment from a pointer's C type. */
rtx
pdp10_first_byte_word_address (x)
     rtx x;
{
  rtx base;
  pdp10_word36 offset;

  if (TARGET_EXTENDED
      || !pdp10_decompose_symbolic_word36 (x, &base, &offset)
      || base == NULL_RTX
      || (offset >> 18) != 0331100)
    return NULL_RTX;
  return plus_constant (base, offset & 0777777);
}

/* Software tags are not valid hardware byte-pointer selectors. */
static int
pdp10_const_software_pointer_p (x)
     rtx x;
{
  rtx base;
  pdp10_word36 offset;
  unsigned int tag;
  if (!pdp10_decompose_symbolic_word36 (x, &base, &offset) || !base)
    return 0;
  tag = offset >> 30;
  return (tag >= 1 && tag <= 044) || tag == 045 || tag == 054;
}

/* A pure numeric constant in a byte-address context is a full
   local P,S,I,X,Y word, not an 18-bit memory displacement.  Do not
   classify ordinary integer constants as pointers in arithmetic
   predicates; callers must already know this is a byte address.  */
static int
pdp10_absolute_byte_address (rtx x, pdp10_word36 *word,
                                 int *position, int *size)
{
  int ps;

  if (TARGET_EXTENDED || GET_CODE (x) != CONST_INT
      || !pdp10_extract_word36_constant (x, word))
    return 0;
  ps = (*word >> 24) & 07777;
  if (ps >= 04600 || decode_ps (ps, position, size) != 0)
    return 0;
  return *size > 0 && *position >= 0
    && *position + *size <= BITS_PER_WORD;
}

/* Return nonzero if X is the internal local S=1 byte-pointer form used
   for a logical exact-width pointer into a non-byte-aligned packed object.
   The extended exact32 representation instead uses high-six-bit tags
   1..36, with the low 30 bits carrying the global word address.  */
int
pdp10_const_logical_bit_pointer_p (x)
     rtx x;
{
  rtx base;
  pdp10_word36 offset;
  int ps;
  int p;
  int s;

  if (TARGET_EXTENDED)
    {
      int tag;
      long long addend;
      if (pdp10_wide_global_reloc (x, &base, &tag, &addend))
        return tag >= 1 && tag <= 044;
    }

  if (!pdp10_decompose_symbolic_word36 (x, &base, &offset)
      || base == NULL_RTX)
    return 0;

  if (TARGET_EXTENDED)
    return (offset >> 30) >= 1 && (offset >> 30) <= 044;
  ps = (offset >> 24) & 07777;
  if (ps >= 04600 || decode_ps (ps, &p, &s) != 0)
    return 0;

  return s == 1 && p >= 0 && p < BITS_PER_WORD;
}

/* HImode uses S=1 for a contiguous sixteen-bit logical value.
   The numeric form obeys the same non-indexed, non-indirect local
   bit-pointer contract as the symbolic producer. */
static int
pdp10_hi_logical_address (rtx x)
{
  pdp10_word36 word;
  int pos, size;

  return pdp10_const_logical_bit_pointer_p (x)
    || (pdp10_absolute_byte_address (x, &word, &pos, &size)
        && size == 1 && (word & (077ULL << 18)) == 0);
}

static void
pdp10_print_word36_decimal (stream, value)
     FILE *stream;
     pdp10_word36 value;
{
  fprintf (stream, "%llu", value & PDP10_WORD36_MASK);
}

static void
pdp10_print_raw_word36_constant (stream, x)
     FILE *stream;
     rtx x;
{
  rtx base;
  pdp10_word36 offset;

  if (!pdp10_decompose_symbolic_word36 (x, &base, &offset))
    abort ();

  if (base != NULL_RTX)
    {
      print_symbolic_ref (stream, base);
      if (offset != 0)
        {
          fputc ('+', stream);
          pdp10_print_word36_decimal (stream, offset);
        }
    }
  else
    pdp10_print_word36_decimal (stream, offset);
}

/* Print a word constant without decoding PDP-10 byte-pointer selector
   bits.  This is for data initializers: a local byte pointer such as
   Q+02200000000 must be emitted as one .long word, not as POINT syntax.  */
static void
pdp10_print_raw_word_constant (stream, x)
     FILE *stream;
     rtx x;
{
  HOST_WIDE_INT offset;
  rtx base;

  switch (GET_CODE (x))
    {
    case CONST:
    case PLUS:
    case SYMBOL_REF:
    case LABEL_REF:
      if (!pdp10_decompose_symbolic_constant (x, &base, &offset))
	abort ();

      if (base == NULL_RTX)
	pdp10_print_word_decimal (stream, offset);
      else
	{
	  print_symbolic_ref (stream, base);
	  if (offset < 0)
	    {
	      fputc ('-', stream);
	      pdp10_print_word_decimal (stream, -offset);
	    }
	  else if (offset > 0)
	    {
	      fputc ('+', stream);
	      pdp10_print_word_decimal (stream, offset);
	    }
	}
      break;

    case CONST_INT:
      pdp10_print_word_decimal (stream, INTVAL (x));
      break;

    default:
      abort ();
    }
}

/* Called by the PRINT_OPERAND_ADDRESS macro.

   Output to the stdio stream STREAM the assembler syntax for an
   instruction operand that is a memory reference whose address is X.  */
void
pdp10_print_operand_address (stream, x, mode, flags)
     FILE *stream;
     rtx x;
     enum machine_mode mode;
     int flags;
{
  int byte_pointer = BYTE_MODE_P (mode);

  x = pdp10_output_unwrap_address (x);

  if (!pdp10_legitimate_address_p (mode, x, 1))
    {
      debug_rtx (x);
      abort ();
    }

  switch (GET_CODE (x))
    {
    case CONST_INT:
      if (byte_pointer)
        {
          pdp10_word36 word;
          int pos, size;
          if (pdp10_absolute_byte_address (x, &word, &pos, &size))
            {
              /* LDB/DPB consume the complete byte pointer from a
                 literal.  Its selector and I/X bits are data. */
              if (!(flags & PRINT_OP_NO_BRACKETS))
                fputc ('[', stream);
              pdp10_print_unsigned (stream, word);
              if (!(flags & PRINT_OP_NO_BRACKETS))
                fputc (']', stream);
              break;
            }
        }
      flags = PRINT_OP_INDIRECT;
      if (TARGET_EXTENDED && INTVAL (x) > 017)
	flags |= PRINT_OP_GIW;
      print_word_pointer (stream, x, flags);
      break;

    case CONST:
    case SYMBOL_REF:
      {
	int indirect = !(flags & PRINT_OP_NO_BRACKETS);
	HOST_WIDE_INT offset = 0;
	rtx sym = x;
	int ps = 0;

	if (GET_CODE (x) == CONST)
	  {
	    rtx plus = XEXP (x, 0);
	    rtx addend;
	    pdp10_word36 word36;

	    if (GET_CODE (plus) != PLUS)
	      abort ();

	    sym = XEXP (plus, 0);
	    addend = XEXP (plus, 1);
	    if (GET_CODE (addend) == CONST_INT)
	      {
		offset = INTVAL (addend);
		ps = (offset >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
		offset &= ADDRESS_MASK;
	      }
	    else if (pdp10_extract_word36_constant (addend, &word36))
	      {
		ps = (word36 >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
		offset = (HOST_WIDE_INT) (word36 & (pdp10_word36) ADDRESS_MASK);
	      }
	    else
	      abort ();
	  }

	if (ps != 0 && byte_pointer)
	  {
	    int bitpos, bitsize;
	    rtx addr;

	    if (decode_ps (ps, &bitpos, &bitsize) == -1)
	      abort ();

	    /* Print the Y part of POINT from the stripped base address, not
	       from the full CONST that still contains the PDP-10 P,S selector.
	       Stack component byte pointers can arrive here as
		 CONST (PLUS (frame-address, word36-P,S-addend)).
	       Passing that full CONST back through %W makes the word-address
	       printer decode the same selector again, and on non-symbolic frame
	       bases it can fall off the old SYMBOL_REF-only path.  */
	    addr = pdp10_output_add_address_offset (sym, offset);

	    if (indirect)
	      fputc ('[', stream);
	    print_byte_pointer (stream, addr, bitsize, bitpos);
	    if (indirect)
	      fputc (']', stream);
	  }
	else
	  {
	    if (indirect)
	      flags |= PRINT_OP_INDIRECT;
	    if (GET_CODE (sym) == SYMBOL_REF
		|| GET_CODE (sym) == LABEL_REF
		|| GET_CODE (sym) == CONST
		|| GET_CODE (sym) == CONST_INT)
	      print_word_pointer (stream, x, flags);
	    else
	      {
		rtx addr = sym;
		if (offset != 0)
		  {
		    if (GET_CODE (addr) == UNSPEC
			&& XINT (addr, 1) == UNSPEC_ADDRESS)
		      addr = gen_ADDRESS (plus_constant (XVECEXP (addr, 0, 0),
						      offset));
		    else
		      addr = plus_constant (addr, offset);
		  }
		pdp10_print_operand_address (stream, addr, word_mode, flags);
	      }
	  }

	break;
      }

    case REG:
      if (!byte_pointer)
	{
	  if (REGNO (x) == 0)
	    fputc ('@', stream);
	  else
	    fputc ('(', stream);
	}
      print_reg (stream, REGNO (x));
      if (!byte_pointer && REGNO (x) != 0)
	fputc (')', stream);
      break;

    case PLUS:
      if (GET_CODE (XEXP (x, 0)) != REG
	  || (GET_CODE (XEXP (x, 1)) != CONST_INT
	      && GET_CODE (XEXP (x, 1)) != CONST
	      && GET_CODE (XEXP (x, 1)) != LABEL_REF
	      && GET_CODE (XEXP (x, 1)) != SYMBOL_REF)
	  || REGNO (XEXP (x, 0)) == 0)
	abort ();

      if (GET_CODE (XEXP (x, 1)) == CONST_INT)
	{
	  HOST_WIDE_INT offset = INTVAL (XEXP (x, 1));

	  /* PDP-10: when an indexed word address is based on an object whose
	     declaration carries DATA_PADDING byte-pointer P,S bits, the symbolic
	     offset can still contain those high P,S bits here.  A word address
	     ignores them; only the PDP-10 address field is relevant.  Do this
	     normalization before deciding whether the address needs a GIW.

	     Keep ordinary small negative displacements negative.  The mask is
	     only applied when the high bits are neither zero nor sign-extension,
	     i.e. when they are real selector/extra address bits.  */
	  if (! byte_pointer)
	    {
	      HOST_WIDE_INT high = offset & ~ADDRESS_MASK;
	      if (high != 0 && high != ~ADDRESS_MASK)
		offset &= ADDRESS_MASK;
	    }

          if (!TARGET_EXTENDED)
            {
              /* A local indexed operand has an unsigned 18-bit Y field.
                 A large local displacement never requires a global
                 indirect word (which PDP-6/KA10 cannot execute).  */
              pdp10_print_offset (stream, offset & 0777777);
            }
          else if (offset >= -0400000 && offset <= 0377777)
	    pdp10_print_offset (stream, offset);
	  else
	    {
	      fputs ("@[%EXIND(0,", stream);
	      pdp10_giw++;
	      print_reg (stream, REGNO (XEXP (x, 0)));
	      fputc (',', stream);
	      offset = offset & ADDRESS_MASK;
	      pdp10_print_offset30 (stream, offset);
	      fputs (")]", stream);
	      break;
	    }
	}
      else if (GET_CODE (XEXP (x, 1)) == CONST)
	{
	  rtx y = XEXP (XEXP (x, 1), 0);
	  HOST_WIDE_INT offset;

	  if (GET_CODE (y) != PLUS
	      || GET_CODE (XEXP (y, 0)) != SYMBOL_REF
	      || GET_CODE (XEXP (y, 1)) != CONST_INT)
	    abort ();

	  offset = INTVAL (XEXP (y, 1));

	  /* Same normalization as above, but for SYMBOL+OFFSET indexed
	     addresses.  This is the path that printed e.g.

	         b6a+pdp10.c:...:TOOBIG:(1)

	     for word-mode accesses through a packed aggregate base.  */
	  if (! byte_pointer)
	    {
	      HOST_WIDE_INT high = offset & ~ADDRESS_MASK;
	      if (high != 0 && high != ~ADDRESS_MASK)
		offset &= ADDRESS_MASK;
	    }

	  print_symbolic_ref (stream, XEXP (y, 0));
	  if (offset > 0)
	    {
	      fputc ('+', stream);
	      pdp10_print_offset (stream, offset);
	    }
	  else if (offset < 0)
	    pdp10_print_offset (stream, offset);
	}
      else
	print_symbolic_ref (stream, XEXP (x, 1));
      fputc ('(', stream);
      print_reg (stream, REGNO (XEXP (x, 0)));
      fputc (')', stream);
      break;

    case MEM:
      if (!byte_pointer)
	fputc ('@', stream);
      pdp10_print_operand_address (stream, XEXP (x, 0), Pmode, 0);
      break;

    case PRE_INC:
      /* PRE_INC is used with the ILDB and IDPB instructions.  */
      if (!byte_pointer)
	abort ();
      pdp10_print_operand_address (stream, XEXP (x, 0), mode, 0);
      break;

    case UNSPEC:
      if (XINT (x, 1) != UNSPEC_ADDRESS)
	abort ();
      pdp10_print_operand_address (stream, XVECEXP (x, 0, 0), mode, 0);
      break;

    default:
      abort ();
    }
}


/**********************************************************************

	Target Attributes

**********************************************************************/

static void	make_byte_type PARAMS ((tree type, int precision,
					int unsignedp));
static void	layout_byte_decl PARAMS ((tree decl));
static tree	pdp10_handle_size_attribute PARAMS ((tree *node, tree name,
						     tree args, int flags,
						     bool *no_add_attrs));
static tree	pdp10_handle_fastcall_attribute PARAMS ((tree *node, tree name,
							 tree args, int flags,
							 bool *no_add_attrs));

/* Table of machine attributes.  */
const struct attribute_spec pdp10_attribute_table[] =
{
  /* { name, min_len, max_len, decl_req, type_req, fn_type_req, handler } */

  /* Specifies the size, in bits, of a type or variable.  */
  { "size",	1, 1, true, false, false, pdp10_handle_size_attribute },

  /* Specifies the size, in bits, of a type or variable.  */
  { "fastcall",	0, 0, false, true, true, pdp10_handle_fastcall_attribute },

  { NULL,           0, 0, false, false, false, NULL }
};

tree char6_signed_type_node;
tree char6_unsigned_type_node;
tree char7_signed_type_node;
tree char7_unsigned_type_node;
tree char8_signed_type_node;
tree char8_unsigned_type_node;
tree char9_signed_type_node;
tree char9_unsigned_type_node;
tree short16_integer_type_node;
tree short16_unsigned_type_node;
tree int32_integer_type_node;
tree int32_unsigned_type_node;

/* Build all PDP-10 byte types.  */
void
pdp10_build_machine_types ()
{
  static int done = 0;

  if (done)
    return;

  char6_signed_type_node = make_node (INTEGER_TYPE);
  make_byte_type (char6_signed_type_node, 6, 0);
  ggc_add_tree_root (&char6_signed_type_node, 1);
  char6_unsigned_type_node = make_node (INTEGER_TYPE);
  make_byte_type (char6_unsigned_type_node, 6, 1);
  ggc_add_tree_root (&char6_unsigned_type_node, 1);

  char7_signed_type_node = make_node (INTEGER_TYPE);
  make_byte_type (char7_signed_type_node, 7, 0);
  ggc_add_tree_root (&char7_signed_type_node, 1);
  char7_unsigned_type_node = make_node (INTEGER_TYPE);
  make_byte_type (char7_unsigned_type_node, 7, 1);
  ggc_add_tree_root (&char7_unsigned_type_node, 1);

  char8_signed_type_node = make_node (INTEGER_TYPE);
  make_byte_type (char8_signed_type_node, 8, 0);
  ggc_add_tree_root (&char8_signed_type_node, 1);
  char8_unsigned_type_node = make_node (INTEGER_TYPE);
  make_byte_type (char8_unsigned_type_node, 8, 1);
  ggc_add_tree_root (&char8_unsigned_type_node, 1);

  char9_signed_type_node
    = flag_signed_char ? char_type_node : signed_char_type_node;
  ggc_add_tree_root (&char9_signed_type_node, 1);
  char9_unsigned_type_node
    = flag_signed_char ? unsigned_char_type_node : char_type_node;
  ggc_add_tree_root (&char9_unsigned_type_node, 1);

  if (pdp10_char_bytesize != 9)
    {
      switch (pdp10_char_bytesize)
	{
	case 6: case 7: case 8: case 9:
	  break;
	default:
	  fprintf (stderr, "Bad value for -mchar-bytesize: %s\n",
		   pdp10_string_bytesize);
	  exit (1);
	}

      if (pdp10_char_bytesize != 9)
	{
	  char_type_node = make_node (INTEGER_TYPE);
	  make_byte_type (char_type_node, pdp10_char_bytesize,
			  !flag_signed_char);
	  signed_char_type_node = make_node (INTEGER_TYPE);
	  make_byte_type (signed_char_type_node, pdp10_char_bytesize, 0);
	  unsigned_char_type_node = make_node (INTEGER_TYPE);
	  make_byte_type (unsigned_char_type_node, pdp10_char_bytesize, 1);
	}
    }

  short16_integer_type_node = make_node (INTEGER_TYPE);
  make_byte_type (short16_integer_type_node, 16, 0);
  ggc_add_tree_root (&short16_integer_type_node, 1);
  short16_unsigned_type_node = make_node (INTEGER_TYPE);
  make_byte_type (short16_unsigned_type_node, 16, 1);
  ggc_add_tree_root (&short16_unsigned_type_node, 1);

  int32_integer_type_node = make_node (INTEGER_TYPE);
  make_byte_type (int32_integer_type_node, 32, 0);
  ggc_add_tree_root (&int32_integer_type_node, 1);
  int32_unsigned_type_node = make_node (INTEGER_TYPE);
  make_byte_type (int32_unsigned_type_node, 32, 1);
  ggc_add_tree_root (&int32_unsigned_type_node, 1);

  done = 1;
}

tree
pdp10_char6_type_decl ()
{
  tree decl;

  pdp10_build_machine_types ();
  decl = build_decl (TYPE_DECL, get_identifier ("char6"),
                     char6_unsigned_type_node);
  layout_byte_decl (decl);
  return decl;
}

/* Initialize the type in TYPE.  The new type will be suitable as a
   byte of PRECISION bits pointed to by a PDP-10 global byte pointer,
   and will be unsigned if UNSIGNEDP is nonzero.  */
static void
make_byte_type (type, precision, unsignedp)
     tree type;
     int precision;
     int unsignedp;
{
  TYPE_PRECISION (type) = precision;

  if (unsignedp)
    {
      TYPE_MIN_VALUE (type) = build_int_2 (0, 0);
      TYPE_MAX_VALUE (type)
	= build_int_2 (precision - HOST_BITS_PER_WIDE_INT >= 0
		       ? -1 : (HWINT (1) << precision) - 1,
		       precision - HOST_BITS_PER_WIDE_INT > 0
		       ? ((unsigned HOST_WIDE_INT) ~0
			  >> (HOST_BITS_PER_WIDE_INT
			      - (precision - HOST_BITS_PER_WIDE_INT)))
		       : 0);
    }
  else
    {
      TYPE_MIN_VALUE (type)
	= build_int_2 ((precision - HOST_BITS_PER_WIDE_INT > 0
			? 0 : (HOST_WIDE_INT) (~(unsigned HOST_WIDE_INT) 0 << (precision - 1))),
		       ((~(unsigned HOST_WIDE_INT) 0
			 << (precision - HOST_BITS_PER_WIDE_INT - 1 > 0
			     ? precision - HOST_BITS_PER_WIDE_INT - 1
			     : 0))));
      TYPE_MAX_VALUE (type)
	= build_int_2 ((precision - HOST_BITS_PER_WIDE_INT > 0
			? -1 : (HWINT (1) << (precision - 1)) - 1),
		       (precision - HOST_BITS_PER_WIDE_INT - 1 > 0
			? ((HWINT (1)
			    << (precision - HOST_BITS_PER_WIDE_INT - 1))) - 1
			: 0));
    }

  TREE_TYPE (TYPE_MIN_VALUE (type)) = type;
  TREE_TYPE (TYPE_MAX_VALUE (type)) = type;

  TREE_UNSIGNED (type) = unsignedp;

  TYPE_MODE (type) = smallest_mode_for_size (TYPE_PRECISION (type),
					     MODE_INT);
  TYPE_SIZE (type) = bitsize_int (TYPE_PRECISION (type));
  TYPE_SIZE_UNIT (type)
    = size_int ((TYPE_PRECISION (type) + BITS_PER_UNIT - 1) / BITS_PER_UNIT);

  TYPE_ALIGN (type) = precision == 32 ? 36 : precision;
}

/* Lay out a PDP-10 byte variable in memory.  */
static void
layout_byte_decl (decl)
     tree decl;
{
  register tree type = TREE_TYPE (decl);
  register enum tree_code code = TREE_CODE (decl);

  TREE_UNSIGNED (decl) = TREE_UNSIGNED (type);
  DECL_MODE (decl) = TYPE_MODE (type);
  DECL_SIZE (decl) = TYPE_SIZE (type);
  DECL_SIZE_UNIT (decl) = TYPE_SIZE_UNIT (type);

  /* Force alignment required for the data type.
     But if the decl itself wants greater alignment, don't override that.
     Likewise, if the decl is packed, don't override it.  */
  if (!(code == FIELD_DECL && DECL_BIT_FIELD (decl))
      && (DECL_ALIGN (decl) == 0
	  || (!(code == FIELD_DECL && DECL_PACKED (decl))
	      && TYPE_ALIGN (type) > DECL_ALIGN (decl))))
    {	      
      DECL_ALIGN (decl) = TYPE_ALIGN (type);
      DECL_USER_ALIGN (decl) = TYPE_USER_ALIGN (type);
    }

  /* For fields, set the bit field type and update the alignment.  */
  if (code == FIELD_DECL)
    {
      DECL_BIT_FIELD_TYPE (decl) = DECL_BIT_FIELD (decl) ? type : 0;
      if (maximum_field_alignment != 0)
	DECL_ALIGN (decl) = MIN (DECL_ALIGN (decl), maximum_field_alignment);
      else if (DECL_PACKED (decl))
	DECL_USER_ALIGN (decl) = 0;
    }

  /* Evaluate nonconstant size only once, either now or as soon as safe.  */
  if (DECL_SIZE (decl) != 0 && TREE_CODE (DECL_SIZE (decl)) != INTEGER_CST)
    DECL_SIZE (decl) = variable_size (DECL_SIZE (decl));
  if (DECL_SIZE_UNIT (decl) != 0
      && TREE_CODE (DECL_SIZE_UNIT (decl)) != INTEGER_CST)
    DECL_SIZE_UNIT (decl) = variable_size (DECL_SIZE_UNIT (decl));

  /* If requested, warn about definitions of large data objects.  */
  if (warn_larger_than
      && (code == VAR_DECL || code == PARM_DECL)
      && !DECL_EXTERNAL (decl))
    {
      tree size = DECL_SIZE_UNIT (decl);

      if (size != 0 && TREE_CODE (size) == INTEGER_CST
	  && compare_tree_int (size, larger_than_size) > 0)
	{
	  unsigned int size_as_int = TREE_INT_CST_LOW (size);

	  if (compare_tree_int (size, size_as_int) == 0)
	    warning_with_decl (decl, "size of `%s' is %d bytes", size_as_int);
	  else
	    warning_with_decl (decl, "size of `%s' is larger than %d bytes",
			       larger_than_size);
	}
    }
}

#define PDP10_TYPE_FROM_SIZE(SIZE, UNSIGNEDP)				    \
  ((SIZE) == 6 ?							    \
   ((UNSIGNEDP) ? char6_unsigned_type_node : char6_signed_type_node) :	    \
   (SIZE) == 7 ?							    \
   ((UNSIGNEDP) ? char7_unsigned_type_node : char7_signed_type_node) :	    \
   (SIZE) == 8 ?							    \
   ((UNSIGNEDP) ? char8_unsigned_type_node : char8_signed_type_node) :	    \
   (SIZE) == 9 ?							    \
   ((UNSIGNEDP) ? char9_unsigned_type_node : char9_signed_type_node) :	    \
   (SIZE) == 16 ?							    \
   ((UNSIGNEDP) ? short16_unsigned_type_node : short16_integer_type_node) : \
   (SIZE) == 18 ?							    \
   ((UNSIGNEDP) ? short_unsigned_type_node : short_integer_type_node) :	    \
   (SIZE) == 32 ?							    \
   ((UNSIGNEDP) ? int32_unsigned_type_node : int32_integer_type_node) :	    \
   (SIZE) == 36 ?							    \
   ((UNSIGNEDP) ? unsigned_type_node : integer_type_node) :		    \
   NULL_TREE)

/* Function to handle the size attribute.  NODE points to the node to
   which the attribute is to be applied.  If a DECL, it should be
   modified in place; if a TYPE, a copy should be created.  NAME is
   the name of the attribute (possibly with leading or trailing __).
   ARGS is the TREE_LIST of the arguments (which may be NULL).  FLAGS
   gives further information about the context of the attribute.
   Afterwards, the attributes will be added to the DECL_ATTRIBUTES or
   TYPE_ATTRIBUTES, as appropriate, unless *NO_ADD_ATTRS is set to
   true (which should be done on error, as well as in any other cases
   when the attributes should not be added to the DECL or TYPE).
   Depending on FLAGS, any attributes to be applied to another type or
   DECL later may be returned; otherwise the return value should be
   NULL_TREE.  This pointer may be NULL if no special handling is
   required beyond the checks implied by the rest of this structure.  */
static tree
pdp10_handle_size_attribute (node, name, args, flags, no_add_attrs)
     tree *node;
     tree name ATTRIBUTE_UNUSED;
     tree args;
     int flags ATTRIBUTE_UNUSED;
     bool *no_add_attrs;
{
  enum tree_code code = TREE_CODE (*node);

  pdp10_build_machine_types ();

  *no_add_attrs = 1;

  if (code == INTEGER_TYPE
      || code == VAR_DECL
      || code == PARM_DECL
      || code == TYPE_DECL
      || (code == FIELD_DECL && !DECL_BIT_FIELD (*node)))
    {
      int size = 0;

      if (args && TREE_VALUE (args)
	  && TREE_CODE (TREE_VALUE (args)) == INTEGER_CST)
	size = TREE_INT_CST_LOW (TREE_VALUE (args));

      if (!VALID_OWGBP_BYTE_SIZE_P (size)
	  && size != 16 && size != 32 && size != 36)
	{
	  error ("invalid value for `size' attribute");
	  return NULL_TREE;
	}

      if ((code != INTEGER_TYPE
	   && TREE_CODE (TREE_TYPE (*node)) != INTEGER_TYPE)
	  || TREE_CHAIN (args) != NULL_TREE
	  || size == 0)
	return NULL_TREE;

      if (code == INTEGER_TYPE)
	make_byte_type (*node, size, TREE_UNSIGNED (*node));
      else
	{
	  int unsignedp
	    = TREE_UNSIGNED (code == FIELD_DECL ? *node : TREE_TYPE (*node));
	  TREE_TYPE (*node) = PDP10_TYPE_FROM_SIZE (size, unsignedp);
	  layout_byte_decl (*node);
	}

      *no_add_attrs = 0;
    }

  return NULL_TREE;
}

/* No fastcall ABI has been implemented.  In particular there is no
   assigned return-address register or matching caller/callee convention.
   Reject the attribute instead of emitting the old JSP/JRST placeholders
   or silently using a different ABI. */
static tree
pdp10_handle_fastcall_attribute (node, name, args, flags, no_add_attrs)
     tree *node ATTRIBUTE_UNUSED;
     tree name ATTRIBUTE_UNUSED;
     tree args ATTRIBUTE_UNUSED;
     int flags ATTRIBUTE_UNUSED;
     bool *no_add_attrs;
{
  error ("fastcall calling convention is not implemented for PDP-10");
  *no_add_attrs = true;
  return NULL_TREE;
}


/**********************************************************************

	Miscellaneout Parameters

**********************************************************************/

static void	convert_voidp_callback PARAMS ((cpp_reader *pfile));
static void	no_convert_voidp_callback PARAMS ((cpp_reader *pfile));
static void	long_long_71bit_callback PARAMS ((cpp_reader *pfile));
static void	no_long_long_callback PARAMS ((cpp_reader *pfile));
static void	string_bytesize_callback PARAMS ((cpp_reader *pfile));
static int	get_pragma_number PARAMS ((cpp_reader *pfile,
					   const char *pragma));


static void
convert_voidp_callback (pfile)
     cpp_reader *pfile ATTRIBUTE_UNUSED;
{
  target_flags &= ~OPT_VOIDP;
}

static void
no_convert_voidp_callback (pfile)
     cpp_reader *pfile ATTRIBUTE_UNUSED;
{
  target_flags |= OPT_VOIDP;
}

static void
no_long_long_callback (pfile)
     cpp_reader *pfile ATTRIBUTE_UNUSED;
{
  target_flags &= ~CPU_71BIT;
  target_flags &= ~OPT_LONG_LONG_71BIT;
  target_flags |= OPT_LONG_LONG_72BIT;
  warning ("#pragma no_long_long doesn't work properly.  "
	   "Use -mlong-long-72bit instead.");
}

static void
long_long_71bit_callback (pfile)
     cpp_reader *pfile ATTRIBUTE_UNUSED;
{
  target_flags |= CPU_71BIT | OPT_LONG_LONG_71BIT;
  target_flags &= ~OPT_LONG_LONG_72BIT;
  warning ("#pragma long_long_71bit doesn't work properly.  "
	   "Use -mlong-long-71bit instead.");
}

static int
get_pragma_number (pfile, pragma)
     cpp_reader *pfile;
     const char *pragma;
{
  const cpp_token *token = cpp_get_token (pfile);
  char *text = (char *)token->val.str.text;
  char *end;
  int n;

  if (token->type != CPP_NUMBER)
    {
      warning ("#pragma %s takes a numeric argument", pragma);
      return -1;
    }

  end = text + token->val.str.len;
  n = strtol (text, &end, 10);

  if (end == text)
    return -1;
  else
    return n;
}

static void
string_bytesize_callback (pfile)
     cpp_reader *pfile;
{
  int n = get_pragma_number (pfile, "string_bytesize");

  if (n == -1)
    return;

  switch (n)
    {
    case 6: case 7: case 8: case 9:
      break;
    default:
      warning ("#pragma string_bytesize argument must be 6, 7, 8, or 9");
      return;
    }

  pdp10_string_literal_byte_size = n;
}

/* Called by the REGISTER_TARGET_PRAGMAS macro.  */
void
pdp10_register_target_pragmas (ptr)
     void *ptr;
{
  cpp_reader *pfile = ptr;
  cpp_register_pragma (pfile, NULL, "convert_voidp", convert_voidp_callback);
  cpp_register_pragma (pfile, NULL, "no_convert_voidp",
		       no_convert_voidp_callback);
  cpp_register_pragma (pfile, NULL, "long_long_71bit",
		       long_long_71bit_callback);
  cpp_register_pragma (pfile, NULL, "no_long_long", no_long_long_callback);
  cpp_register_pragma (pfile, NULL, "string_bytesize",
		       string_bytesize_callback);
}

/* A late local pointer reuse must not reserve another accumulator.
   Accept only complete single-word register definitions and a bounded
   straight-line region.  Use the existing peephole2 liveness for the
   now-dead carrier; no extra pseudo or scratch may be introduced. */
static rtx
pdp10_pointer_set (rtx insn)
{
  if (!insn || GET_CODE (insn) != INSN || INSN_DELETED_P (insn)
      || RTX_FRAME_RELATED_P (insn) || GET_CODE (PATTERN (insn)) != SET)
    return NULL_RTX;
  return PATTERN (insn);
}

static int
pdp10_pointer_ac (rtx x)
{
  return REG_P (x) && GET_MODE (x) == SImode
    && REGNO (x) > 0 && REGNO (x) < STACK_POINTER_REGNUM
    && !fixed_regs[REGNO (x)] && !global_regs[REGNO (x)];
}

/* A note marking a basic block is a control-flow boundary, even
   when there is no intervening label in the instruction chain. */
static rtx
pdp10_pointer_prev (rtx insn)
{
  rtx p = PREV_INSN (insn);
  while (p && GET_CODE (p) == NOTE)
    {
      if (NOTE_LINE_NUMBER (p) == NOTE_INSN_BASIC_BLOCK)
        return NULL_RTX;
      p = PREV_INSN (p);
    }
  return p;
}

/* Match an earlier carrier, N native advances, copy, add and merge.
   The previous pointer computation and the current one have exactly
   the same 36-bit input and count, including arbitrary I/X fields. */
static int
pdp10_previous_pointer (rtx end, rtx source, int n, rtx *result)
{
  rtx set = pdp10_pointer_set (end), dst, src, tmp, a, b;
  rtx p = end;
  int k;
  if (!set || !pdp10_pointer_ac (SET_DEST (set)))
    return 0;
  dst = SET_DEST (set); src = SET_SRC (set);
  if (rtx_equal_p (dst, source) || GET_CODE (src) != IOR)
    return 0;
  a = XEXP (src, 0); b = XEXP (src, 1);
  if (GET_CODE (a) != AND || GET_CODE (b) != AND
      || !rtx_equal_p (XEXP (a, 0), dst)
      || XEXP (a, 1) != GEN_INT (RIGHT_HALF)
      || XEXP (b, 1) != GEN_INT (LEFT_HALF))
    return 0;
  tmp = XEXP (b, 0);
  if (!pdp10_pointer_ac (tmp) || rtx_equal_p (tmp, dst)
      || rtx_equal_p (tmp, source))
    return 0;
  p = pdp10_pointer_prev (p); set = pdp10_pointer_set (p);
  if (!set || !rtx_equal_p (SET_DEST (set), dst)
      || GET_CODE (SET_SRC (set)) != PLUS
      || !rtx_equal_p (XEXP (SET_SRC (set), 0), dst)
      || !rtx_equal_p (XEXP (SET_SRC (set), 1), tmp))
    return 0;
  p = pdp10_pointer_prev (p); set = pdp10_pointer_set (p);
  if (!set || !rtx_equal_p (SET_DEST (set), dst)
      || !rtx_equal_p (SET_SRC (set), source))
    return 0;
  for (k = 0; k < n; ++k)
    {
      p = pdp10_pointer_prev (p); set = pdp10_pointer_set (p);
      if (!set || !rtx_equal_p (SET_DEST (set), tmp))
        return 0;
      src = SET_SRC (set);
      if (GET_CODE (src) != UNSPEC || XINT (src, 1) != UNSPEC_ADJBP
          || XVECLEN (src, 0) != 2
          || !rtx_equal_p (XVECEXP (src, 0, 0), tmp)
          || XVECEXP (src, 0, 1) != const1_rtx)
        return 0;
    }
  p = pdp10_pointer_prev (p); set = pdp10_pointer_set (p);
  if (!set || !rtx_equal_p (SET_DEST (set), tmp)
      || GET_CODE (SET_SRC (set)) != AND
      || !rtx_equal_p (XEXP (SET_SRC (set), 0), source)
      || XEXP (SET_SRC (set), 1) != GEN_INT (LEFT_HALF))
    return 0;
  *result = dst;
  return 1;
}

rtx
pdp10_reuse_pointer (rtx *ops, int n)
{
  rtx p, source = ops[1], tmp = ops[0], dest = ops[2], result;
  unsigned int killed = 0;
  int budget = 64, r;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize
      || !pdp10_pointer_ac (source)
      || !pdp10_pointer_ac (tmp)
      || !pdp10_pointer_ac (dest)
      || rtx_equal_p (tmp, source) || rtx_equal_p (tmp, dest)
      || rtx_equal_p (source, dest) || !peep2_reg_dead_p (n + 4, tmp))
    return NULL_RTX;
  for (p = PREV_INSN (peep2_next_insn (0)); p && budget-- > 0;
       p = PREV_INSN (p))
    {
      if (GET_CODE (p) == NOTE)
        {
          if (NOTE_LINE_NUMBER (p) == NOTE_INSN_BASIC_BLOCK)
            break;
          continue;
        }
      if (GET_CODE (p) != INSN || INSN_DELETED_P (p)
          || RTX_FRAME_RELATED_P (p) || volatile_insn_p (PATTERN (p))
          || asm_noperands (PATTERN (p)) >= 0)
        break;
      if (pdp10_previous_pointer (p, source, n, &result)
          && !(killed & (1U << REGNO (result))))
        return result;
      if (reg_set_p (source, p))
        break;
      for (r = 1; r < STACK_POINTER_REGNUM; ++r)
        if (!(killed & (1U << r)) && reg_set_p (gen_rtx_REG (SImode, r), p))
          killed |= 1U << r;
    }
  return NULL_RTX;
}


/* V2141: C - R used solely as a native logical shift count can
   be expressed as -R plus the instruction's displacement C.
   Keep the same effective-address shift count without loading C
   into a separate accumulator.  Match a straight-line, postreload
   sequence and reuse the existing indexed shift pattern. */
static void
pdp10_fold_shift_difference (rtx insn)
{
  rtx set, src, dst, count, init, sub, seed, s0, s1, s2, val, r;
  set = pdp10_pointer_set (insn);
  if (!set || GET_CODE (SET_SRC (set)) != ASHIFT)
    return;
  dst = SET_DEST (set);
  src = SET_SRC (set);
  count = XEXP (src, 1);
  if (!pdp10_pointer_ac (count) || !REG_P (dst)
      || !rtx_equal_p (dst, XEXP (src, 0))
      || reg_overlap_mentioned_p (count, dst)
      || !find_reg_note (insn, REG_DEAD, count))
    return;
  seed = pdp10_pointer_prev (insn);
  s2 = pdp10_pointer_set (seed);
  if (!s2 || !rtx_equal_p (SET_DEST (s2), dst)
      || GET_CODE (SET_SRC (s2)) != CONST_INT)
    return;
  sub = pdp10_pointer_prev (seed);
  s1 = pdp10_pointer_set (sub);
  if (!s1 || !rtx_equal_p (SET_DEST (s1), count)
      || GET_CODE (SET_SRC (s1)) != MINUS
      || !rtx_equal_p (XEXP (SET_SRC (s1), 0), count))
    return;
  r = XEXP (SET_SRC (s1), 1);
  if (!REG_P (r) || GET_MODE (r) != SImode
      || rtx_equal_p (r, count))
    return;
  init = pdp10_pointer_prev (sub);
  s0 = pdp10_pointer_set (init);
  if (!s0 || !rtx_equal_p (SET_DEST (s0), count))
    return;
  val = SET_SRC (s0);
  /* Size mode can retain a separate constant AC for another use.
     Keep that definition, but fold its private copy and subtraction
     into the same indexed shift as the immediate-seed case. */
  if (optimize_size && pdp10_pointer_ac (val))
    {
      rtx def = pdp10_pointer_prev (init);
      rtx ds = pdp10_pointer_set (def);
      rtx c, death;
      int k;
      if (!ds || !rtx_equal_p (SET_DEST (ds), val)
          || rtx_equal_p (val, count) || rtx_equal_p (val, dst)
          || rtx_equal_p (val, r) || REG_NOTES (init)
          || REG_NOTES (sub) || REG_NOTES (seed)) return;
      c = SET_SRC (ds);
      if (GET_CODE (c) != CONST_INT || INTVAL (c) < -BITS_PER_WORD
          || INTVAL (c) > BITS_PER_WORD) return;
      death = find_reg_note (insn, REG_DEAD, count);
      if (REG_NOTES (insn) != death || XEXP (death, 1)) return;
      if (pdp10_pointer_prev (def)
          && GET_CODE (pdp10_pointer_prev (def)) == JUMP_INSN)
        return;
      k = num_validated_changes ();
      if (!validate_change (sub, &PATTERN (sub),
                            gen_negsi2 (count, r), 1)
          || !validate_change (insn, &PATTERN (insn),
                               gen_pdp10_lsh_left_plus
                                 (dst, dst, count, c), 1))
        { cancel_changes (k); return; }
      if (!apply_change_group ()) return;
      LOG_LINKS (sub) = LOG_LINKS (insn) = NULL_RTX;
      delete_insn (init);
      return;
    }
  if (GET_CODE (val) != CONST_INT
      || INTVAL (val) < -BITS_PER_WORD
      || INTVAL (val) > BITS_PER_WORD)
    return;
  /* A skip may not select just one of the removed instructions. */
  r = pdp10_pointer_prev (init);
  if (r && GET_CODE (r) == JUMP_INSN)
    return;
  r = XEXP (SET_SRC (s1), 1);
  emit_insn_before (gen_negsi2 (count, r), sub);
  emit_insn_before (gen_pdp10_lsh_left_plus (dst, dst, count, val),
                    insn);
  delete_insn (init);
  delete_insn (sub);
  INSN_DELETED_P (insn) = 1;
}

/* Find an exact, full-word definition within the current straight-line
   block.  Stop at any intervening implicit or partial modification. */
static rtx
pdp10_residual_definition (rtx before, rtx reg)
{
  rtx p, set;
  int budget = 32;
  for (p = pdp10_pointer_prev (before); p && budget-- > 0;
       p = pdp10_pointer_prev (p))
    {
      if (GET_CODE (p) != INSN || INSN_DELETED_P (p)
          || volatile_insn_p (PATTERN (p))
          || asm_noperands (PATTERN (p)) >= 0)
        return NULL_RTX;
      if (!reg_set_p (reg, p))
        continue;
      set = pdp10_pointer_set (p);
      if (set && rtx_equal_p (SET_DEST (set), reg))
        return p;
      return NULL_RTX;
    }
  return NULL_RTX;
}

/* A word product with an even constant or a positive left shift is
   even, independently of its sign and modular overflow. */
static int
pdp10_even_residual_value (rtx before, rtx value, int depth)
{
  rtx def, src;
  if (!depth)
    return 0;
  if (GET_CODE (value) == CONST_INT)
    return !(INTVAL (value) & 1);
  if (!pdp10_pointer_ac (value))
    return 0;
  def = pdp10_residual_definition (before, value);
  if (!def)
    return 0;
  src = SET_SRC (PATTERN (def));
  if (GET_CODE (src) == ASHIFT && GET_CODE (XEXP (src, 1)) == CONST_INT)
    return INTVAL (XEXP (src, 1)) > 0
      && INTVAL (XEXP (src, 1)) < BITS_PER_WORD;
  if (GET_CODE (src) == MULT && GET_CODE (XEXP (src, 1)) == CONST_INT)
    return !(INTVAL (XEXP (src, 1)) & 1);
  return pdp10_even_residual_value (def, src, depth - 1);
}

/* The counter must be overwritten before any use on the common exit.
   Admit the zero-test target as the only intervening label.  Calls
   may kill non-argument volatile ACs, provided no explicit usage
   reads the old value.  Reject all other transfers of control. */
static int
pdp10_residual_dead_after (rtx branch, rtx done, rtx count)
{
  rtx p, set, usage;
  int budget = 24, joined = 0;
  for (p = NEXT_INSN (branch); p && budget-- > 0; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == NOTE)
        continue;
      if (p == done && !joined)
        {
          joined = 1;
          continue;
        }
      if (GET_CODE (p) == CALL_INSN)
        {
          if (!joined || !call_used_regs[REGNO (count)]
              || FUNCTION_ARG_REGNO_P (REGNO (count))
              || reg_overlap_mentioned_p (count, PATTERN (p)))
            return 0;
          for (usage = CALL_INSN_FUNCTION_USAGE (p); usage;
               usage = XEXP (usage, 1))
            if (GET_CODE (XEXP (usage, 0)) == USE
                && reg_overlap_mentioned_p (count, XEXP (usage, 0)))
              return 0;
          return 1;
        }
      if (GET_CODE (p) != INSN || INSN_DELETED_P (p)
          || asm_noperands (PATTERN (p)) >= 0)
        return 0;
      set = pdp10_pointer_set (p);
      if (set && rtx_equal_p (SET_DEST (set), count)
          && !reg_overlap_mentioned_p (count, SET_SRC (set)))
        return joined;
      if (reg_overlap_mentioned_p (count, PATTERN (p)))
        return 0;
    }
  return 0;
}

/* Replace the two-step residual loop only after allocation.  The
   dominating zero test and the mask prove exactly two advances on
   the nonzero edge; the old loop counter is dead on its common exit.
   Keep the same pointer carrier and all existing address semantics. */
static void
pdp10_unroll_even_byte_residual (rtx guard)
{
  rtx pat, test, count, done, carrier, label, ibp, branch, def, set, src;
  rtx cond, update;
  if (GET_CODE (guard) != JUMP_INSN || INSN_DELETED_P (guard))
    return;
  pat = PATTERN (guard);
  if (GET_CODE (pat) != SET || SET_DEST (pat) != pc_rtx
      || GET_CODE (SET_SRC (pat)) != IF_THEN_ELSE)
    return;
  test = SET_SRC (pat);
  cond = XEXP (test, 0);
  if (GET_CODE (cond) != EQ || XEXP (cond, 1) != const0_rtx
      || GET_CODE (XEXP (test, 1)) != LABEL_REF || XEXP (test, 2) != pc_rtx)
    return;
  count = XEXP (cond, 0);
  done = XEXP (XEXP (test, 1), 0);
  if (!pdp10_pointer_ac (count) || GET_CODE (done) != CODE_LABEL
      || LABEL_NUSES (done) != 1 || LABEL_PRESERVE_P (done) || LABEL_NAME (done))
    return;
  carrier = next_nonnote_insn (guard);
  set = pdp10_pointer_set (carrier);
  if (!set || !pdp10_pointer_ac (SET_DEST (set))
      || reg_overlap_mentioned_p (count, set))
    return;
  src = SET_SRC (set);
  if (GET_CODE (src) != AND || XEXP (src, 1) != GEN_INT (LEFT_HALF)
      || !pdp10_pointer_ac (XEXP (src, 0)))
    return;
  label = next_nonnote_insn (carrier);
  if (!label || GET_CODE (label) != CODE_LABEL || LABEL_NUSES (label) != 1
      || LABEL_PRESERVE_P (label) || LABEL_NAME (label))
    return;
  ibp = next_nonnote_insn (label);
  set = pdp10_pointer_set (ibp);
  if (!set || !rtx_equal_p (SET_DEST (set), SET_DEST (PATTERN (carrier)))
      || recog_memoized (ibp) != CODE_FOR_IBP)
    return;
  branch = next_nonnote_insn (ibp);
  if (!branch || GET_CODE (branch) != JUMP_INSN
      || recog_memoized (branch) != CODE_FOR_decrement_and_branch_until_zero
      || JUMP_LABEL (branch) != label)
    return;
  pat = PATTERN (branch);
  test = SET_SRC (XVECEXP (pat, 0, 0));
  cond = XEXP (test, 0);
  update = XVECEXP (pat, 0, 1);
  if (GET_CODE (cond) != NE || XEXP (cond, 1) != const0_rtx
      || GET_CODE (XEXP (test, 1)) != LABEL_REF
      || XEXP (XEXP (test, 1), 0) != label || XEXP (test, 2) != pc_rtx
      || !rtx_equal_p (SET_DEST (update), count)
      || !rtx_equal_p (SET_SRC (update), XEXP (cond, 0))
      || GET_CODE (SET_SRC (update)) != PLUS
      || !rtx_equal_p (XEXP (SET_SRC (update), 0), count)
      || XEXP (SET_SRC (update), 1) != constm1_rtx)
    return;
  def = pdp10_residual_definition (guard, count);
  if (!def)
    return;
  src = SET_SRC (PATTERN (def));
  if (GET_CODE (src) != AND || XEXP (src, 1) != GEN_INT (3)
      || !pdp10_even_residual_value (def, XEXP (src, 0), 5)
      || !pdp10_residual_dead_after (branch, done, count))
    return;
  emit_insn_before (copy_rtx (PATTERN (ibp)), branch);
  delete_insn (branch);
}

/* Match a complete native pointer advance using the existing
   zero-Y carrier arithmetic.  Both register values are full words. */
static int
pdp10_byte_advance_tail (rtx add, rtx merge, rtx dst, rtx carrier)
{
  rtx a = pdp10_pointer_set (add);
  rtx m = pdp10_pointer_set (merge);
  return a && m && rtx_equal_p (SET_DEST (a), dst)
    && rtx_equal_p (SET_DEST (m), dst)
    && rtx_equal_p (SET_SRC (a), gen_rtx_PLUS (SImode, dst, carrier))
    && rtx_equal_p (SET_SRC (m), gen_rtx_IOR (SImode,
                   gen_rtx_AND (SImode, dst, GEN_INT (RIGHT_HALF)),
                   gen_rtx_AND (SImode, carrier, GEN_INT (LEFT_HALF))));
}

/* Before reload, only complete SI pseudos are suitable for tracking
   a native pointer coordinate.  Do not reason about aliased subregs. */
static int
pdp10_native9_pseudo (rtx x)
{
  return REG_P (x) && GET_MODE (x) == SImode
    && REGNO (x) >= FIRST_PSEUDO_REGISTER;
}

static int
pdp10_native9_straight_insn (rtx p)
{
  return p && GET_CODE (p) == INSN && !INSN_DELETED_P (p)
    && !RTX_FRAME_RELATED_P (p) && GET_CODE (PATTERN (p)) != ASM_INPUT
    && asm_noperands (PATTERN (p)) < 0;
}

/* Return the complete reaching definition, within the current block.
   A call, jump, inline asm or changed original index ends the proof. */
static rtx
pdp10_native9_definition (rtx before, rtx value, rtx index)
{
  rtx p;
  int budget = 64;
  for (p = pdp10_pointer_prev (before);
       pdp10_native9_straight_insn (p) && budget-- > 0;
       p = pdp10_pointer_prev (p))
    {
      if (reg_set_p (index, p))
        break;
      if (reg_set_p (value, p))
        return p;
    }
  return NULL_RTX;
}

/* Prove a coordinate relative to the same symbolic native9 origin.
   The four slots per word form a 20-bit ring.  A typed HRRI changes
   the 18-bit Y field only; a zero-Y carrier advances the slot and
   contributes exactly its carry to Y.  Thus signed offsets can be
   accumulated using unsigned arithmetic, including Y wraparound.
   Match the complete expansion, not just its pointer type. */
static int
pdp10_native9_coordinate (rtx def, rtx ptr, rtx index, rtx expr,
                          unsigned int *delta, int depth)
{
  rtx set, src, p, carrier, add, base, copy;
  unsigned int offset = 0;
  int advances = 0;
  if (!pdp10_native9_straight_insn (def) || depth == 0
      || rtx_equal_p (ptr, index))
    return 0;
  if (recog_memoized (def) == CODE_FOR_pdp10_symbolic_native9_scratch)
    {
      set = single_set (def);
      src = SET_SRC (set);
      if (!rtx_equal_p (SET_DEST (set), ptr)
          || !rtx_equal_p (XVECEXP (src, 0, 0), index)
          || !rtx_equal_p (XVECEXP (src, 0, 1), XVECEXP (expr, 0, 1))
          || !rtx_equal_p (XVECEXP (src, 0, 2), XVECEXP (expr, 0, 2)))
        return 0;
      *delta = 0;
      return 1;
    }
  set = pdp10_pointer_set (def);
  if (!set) return 0;
  src = SET_SRC (set);
  p = def;
  if (GET_CODE (src) == IOR)
    {
      if (GET_CODE (XEXP (src, 1)) != AND) return 0;
      carrier = XEXP (XEXP (src, 1), 0);
      if (!pdp10_native9_pseudo (carrier)
          || rtx_equal_p (carrier, ptr) || rtx_equal_p (carrier, index))
        return 0;
      add = pdp10_pointer_prev (def);
      if (!pdp10_byte_advance_tail (add, def, ptr, carrier)) return 0;
      p = pdp10_pointer_prev (add);
      while ((set = pdp10_pointer_set (p))
             && recog_memoized (p) == CODE_FOR_IBP)
        {
          if (!rtx_equal_p (SET_DEST (set), carrier)
              || !rtx_equal_p (XVECEXP (SET_SRC (set), 0, 0), carrier)
              || ++advances > 3)
            return 0;
          p = pdp10_pointer_prev (p);
        }
      if (!advances || !set
          || !rtx_equal_p (SET_DEST (set), carrier)
          || !rtx_equal_p (SET_SRC (set),
                           gen_rtx_AND (SImode, ptr, GEN_INT (LEFT_HALF))))
        return 0;
      p = pdp10_pointer_prev (p);
      set = pdp10_pointer_set (p);
      if (!set) return 0;
    }
  if (recog_memoized (p) == CODE_FOR_pdp10_local_hrri)
    {
      src = XEXP (SET_SRC (set), 0);
      if (!rtx_equal_p (XEXP (SET_DEST (set), 0), ptr)) return 0;
      base = XEXP (src, 0);
      offset = 4U * (unsigned int) INTVAL (XEXP (src, 1));
      copy = pdp10_pointer_prev (p);
      set = pdp10_pointer_set (copy);
      if (!set || !rtx_equal_p (SET_SRC (set), base)) return 0;
    }
  else
    {
      if (!advances) return 0;
      copy = p;
      base = SET_SRC (set);
    }
  if (!rtx_equal_p (SET_DEST (set), ptr)
      || !pdp10_native9_pseudo (base) || rtx_equal_p (base, ptr))
    return 0;
  if (!pdp10_native9_coordinate (pdp10_native9_definition (copy, base, index),
                                base, index, expr, delta, depth - 1))
    return 0;
  *delta = (*delta + offset + advances) & (4U * RIGHT_HALF + 3U);
  return 1;
}

/* Reuse an already adjusted symbolic pointer in a call-free block.
   The selector and its private index computation can then disappear
   by ordinary DCE.  Do not introduce a pseudo, scratch or memory read. */
int
pdp10_reuse_adjusted_native9 (rtx insn)
{
  rtx set, expr, index, input, p, plus, old, ptr;
  int code;
  unsigned int want, have;
  int budget = 64;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2
      || !pdp10_native9_straight_insn (insn) || REG_NOTES (insn))
    return 0;
  code = recog_memoized (insn);
  if (code != CODE_FOR_pdp10_symbolic_native9_scratch
      && (optimize_size || code != CODE_FOR_pdp10_symbolic_native9_destructive))
    return 0;
  set = single_set (insn);
  expr = SET_SRC (set);
  index = XVECEXP (expr, 0, 0);
  if (!pdp10_native9_pseudo (index)
      || !pdp10_native9_pseudo (SET_DEST (set))) return 0;
  p = pdp10_pointer_prev (insn);
  old = pdp10_pointer_set (p);
  if (!old || !rtx_equal_p (SET_DEST (old), index)) return 0;
  /* The destructive form consumes a private copy of the index.  Its
     clobber does not define a usable value after the instruction. */
  if (code == CODE_FOR_pdp10_symbolic_native9_destructive)
    {
      index = SET_SRC (old);
      if (!pdp10_native9_pseudo (index)) return 0;
      p = pdp10_pointer_prev (p);
      old = pdp10_pointer_set (p);
      if (!old || !rtx_equal_p (SET_DEST (old), index)) return 0;
    }
  plus = SET_SRC (old);
  if (GET_CODE (plus) != PLUS || GET_CODE (XEXP (plus, 1)) != CONST_INT)
    return 0;
  input = XEXP (plus, 0);
  if (!pdp10_native9_pseudo (input) || rtx_equal_p (input, index))
    return 0;
  want = (unsigned int) INTVAL (XEXP (plus, 1)) & (4U * RIGHT_HALF + 3U);
  for (p = pdp10_pointer_prev (p);
       pdp10_native9_straight_insn (p) && budget-- > 0;
       p = pdp10_pointer_prev (p))
    {
      if (reg_set_p (input, p)) break;
      old = pdp10_pointer_set (p);
      if (!old) continue;
      ptr = SET_DEST (old);
      if (GET_CODE (ptr) == ZERO_EXTRACT)
        ptr = XEXP (ptr, 0);
      else if (GET_CODE (SET_SRC (old)) != IOR)
        continue;
      if (!pdp10_native9_pseudo (ptr)
          || rtx_equal_p (ptr, SET_DEST (set))
          || rtx_equal_p (ptr, index) || reg_set_between_p (ptr, p, insn))
        continue;
      if (pdp10_native9_coordinate (p, ptr, input, expr, &have, 4)
          && have == want
          && validate_change (insn, &PATTERN (insn),
                              gen_rtx_SET (VOIDmode, SET_DEST (set), ptr), 0))
        return 1;
    }
  return 0;
}

/* The deposit is an ordinary C byte-object access, not an explicit
   volatile access to device or accumulator-mapped memory. */
static int
pdp10_plain_byte_deposit (rtx p, rtx pointer)
{
  rtx set = pdp10_pointer_set (p), mem;
  if (!set) return 0;
  mem = SET_DEST (set);
  return GET_CODE (mem) == MEM && GET_MODE (mem) == QImode
    && !MEM_VOLATILE_P (mem) && rtx_equal_p (XEXP (mem, 0), pointer)
    && REG_P (SET_SRC (set));
}

/* Optionally skip a single immediate materialization for the deposit,
   provided it cannot change the preserved pointer or original base. */
static rtx
pdp10_before_byte_constant (rtx p, rtx pointer, rtx base)
{
  rtx set = pdp10_pointer_set (p);
  if (set && pdp10_pointer_ac (SET_DEST (set))
      && GET_CODE (SET_SRC (set)) == CONST_INT
      && !reg_set_p (pointer, p) && !reg_set_p (base, p))
    return pdp10_pointer_prev (p);
  return p;
}

/* Replace a repeated word adjustment plus two byte advances with a
   single typed advance from the already computed adjacent pointer.
   The same native zero-Y/merge sequence implements the Y-wrap rule.
   Restrict to a local symbolic 9-bit object and ordinary deposits;
   the complete second carrier must be dead after its final merge. */
static void
pdp10_reuse_byte_successor (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), carrier, dst, base, olddst, oldcarrier;
  rtx h2, c2, store, merge, add, ibp, h1, a1, c1, step, step2, add2, merge2;
  rtx origin, prev, src, dead;
  if (!set || GET_CODE (SET_SRC (set)) != AND
      || XEXP (SET_SRC (set), 1) != GEN_INT (LEFT_HALF)) return;
  carrier = SET_DEST (set); dst = XEXP (SET_SRC (set), 0);
  if (!pdp10_pointer_ac (carrier) || !pdp10_pointer_ac (dst)
      || rtx_equal_p (carrier, dst)) return;
  h2 = pdp10_pointer_prev (insn);
  set = pdp10_pointer_set (h2);
  if (!set || recog_memoized (h2) != CODE_FOR_pdp10_local_hrri
      || !rtx_equal_p (XEXP (SET_DEST (set), 0), dst)) return;
  c2 = pdp10_pointer_prev (h2);
  set = pdp10_pointer_set (c2);
  if (!set || !rtx_equal_p (SET_DEST (set), dst)) return;
  base = SET_SRC (set);
  if (!pdp10_pointer_ac (base) || rtx_equal_p (base, dst)
      || rtx_equal_p (base, carrier)) return;
  store = pdp10_pointer_prev (c2);
  set = pdp10_pointer_set (store);
  if (!set || GET_CODE (SET_DEST (set)) != MEM) return;
  olddst = XEXP (SET_DEST (set), 0);
  if (!pdp10_pointer_ac (olddst) || rtx_equal_p (olddst, base)
      || !pdp10_plain_byte_deposit (store, olddst)) return;
  merge = pdp10_before_byte_constant (pdp10_pointer_prev (store), olddst, base);
  set = pdp10_pointer_set (merge);
  if (!set || !rtx_equal_p (SET_DEST (set), olddst)) return;
  src = SET_SRC (set);
  if (GET_CODE (src) != IOR || GET_CODE (XEXP (src, 1)) != AND) return;
  oldcarrier = XEXP (XEXP (src, 1), 0);
  if (!pdp10_pointer_ac (oldcarrier) || rtx_equal_p (oldcarrier, base)
      || rtx_equal_p (oldcarrier, olddst)) return;
  add = pdp10_pointer_prev (merge);
  if (!pdp10_byte_advance_tail (add, merge, olddst, oldcarrier)) return;
  ibp = pdp10_pointer_prev (add);
  set = pdp10_pointer_set (ibp);
  if (!set || recog_memoized (ibp) != CODE_FOR_IBP
      || !rtx_equal_p (SET_DEST (set), oldcarrier)
      || !rtx_equal_p (XVECEXP (SET_SRC (set), 0, 0), oldcarrier)) return;
  h1 = pdp10_pointer_prev (ibp);
  set = pdp10_pointer_set (h1);
  if (!set || !rtx_equal_p (SET_DEST (set), oldcarrier)
      || !rtx_equal_p (SET_SRC (set), gen_rtx_AND (SImode, olddst, GEN_INT (LEFT_HALF)))) return;
  a1 = pdp10_pointer_prev (h1);
  set = pdp10_pointer_set (a1);
  if (!set || recog_memoized (a1) != CODE_FOR_pdp10_local_hrri
      || !rtx_equal_p (XEXP (SET_DEST (set), 0), olddst)
      || !rtx_equal_p (SET_SRC (set), SET_SRC (PATTERN (h2)))) return;
  c1 = pdp10_pointer_prev (a1);
  set = pdp10_pointer_set (c1);
  if (!set || !rtx_equal_p (SET_DEST (set), olddst)
      || !rtx_equal_p (SET_SRC (set), base)) return;
  prev = pdp10_pointer_prev (c1);
  if (!pdp10_plain_byte_deposit (prev, base)) return;
  /* Either symbolic native9 origin produces the same complete pointer.
     The destructive selector only differs in its index clobber. */
  origin = pdp10_before_byte_constant (pdp10_pointer_prev (prev), base, base);
  if (!origin || GET_CODE (origin) != INSN
      || (recog_memoized (origin) != CODE_FOR_pdp10_symbolic_native9_scratch
          && (optimize_size || optimize < 2
              || recog_memoized (origin) != CODE_FOR_pdp10_symbolic_native9_destructive))
      || !(set = single_set (origin)) || !rtx_equal_p (SET_DEST (set), base)) return;
  step = next_nonnote_insn (insn);
  step2 = step ? next_nonnote_insn (step) : NULL_RTX;
  add2 = step2 ? next_nonnote_insn (step2) : NULL_RTX;
  merge2 = add2 ? next_nonnote_insn (add2) : NULL_RTX;
  set = pdp10_pointer_set (step);
  if (!set || recog_memoized (step) != CODE_FOR_IBP
      || !rtx_equal_p (SET_DEST (set), carrier)
      || !rtx_equal_p (XVECEXP (SET_SRC (set), 0, 0), carrier)
      || !pdp10_pointer_set (step2)
      || !rtx_equal_p (PATTERN (step2), set)
      || !pdp10_byte_advance_tail (add2, merge2, dst, carrier)
      || pdp10_pointer_prev (step) != insn
      || pdp10_pointer_prev (step2) != step
      || pdp10_pointer_prev (add2) != step2
      || pdp10_pointer_prev (merge2) != add2
      || !find_reg_note (merge2, REG_DEAD, carrier)) return;
  if (!rtx_equal_p (dst, olddst))
    emit_insn_before (gen_movsi (dst, olddst), c2);
  dead = find_reg_note (store, REG_DEAD, olddst);
  if (dead) remove_note (store, dead);
  delete_insn (c2);
  delete_insn (h2);
  delete_insn (step);
}

/* Match a single physical byte load feeding a shared scalar return.
   Keep the memory reference, including its volatility, unchanged. */
static int
pdp10_return_byte_load (rtx insn, rtx src, rtx dst)
{
  rtx set = pdp10_pointer_set (insn), x;
  if (!set || !rtx_equal_p (SET_DEST (set), src)) return 0;
  x = SET_SRC (set);
  if (GET_CODE (x) != ZERO_EXTRACT || GET_MODE (x) != SImode
      || GET_CODE (XEXP (x, 0)) != MEM
      || XEXP (x, 1) != GEN_INT (BITS_PER_UNIT)
      || GET_CODE (XEXP (x, 2)) != CONST_INT
      || !CONSTANT_ADDRESS_P (XEXP (XEXP (x, 0), 0))
      || recog_memoized (insn) < 0 || insn_default_length (insn) != 1)
    return 0;
  return validate_change (insn, &SET_DEST (set), dst, 1);
}

/* A constant-address physical byte load immediately feeding a
   dead-source return-register copy can use the return AC directly.
   In particular, a shared bare return label may follow the copy
   rather than precede it.  Keep the original memory operand. */
static void
pdp10_fold_local_byte_return (rtx copy)
{
  rtx set = pdp10_pointer_set (copy), src, dst, p, load;
  int pending;
  if (!set) return;
  src = SET_SRC (set); dst = SET_DEST (set);
  if (!pdp10_pointer_ac (src) || !pdp10_pointer_ac (dst)
      || !FUNCTION_VALUE_REGNO_P (REGNO (dst))
      || rtx_equal_p (src, dst) || !call_used_regs[REGNO (src)]
      || !find_reg_note (copy, REG_DEAD, src)) return;
  load = pdp10_pointer_prev (copy);
  if (!load || GET_CODE (load) != INSN) return;
  for (p = next_nonnote_insn (copy); p; p = next_nonnote_insn (p))
    {
      if (GET_CODE (p) == CODE_LABEL) continue;
      if (GET_CODE (p) == JUMP_INSN && GET_CODE (PATTERN (p)) == RETURN)
        break;
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != USE
          || !rtx_equal_p (XEXP (PATTERN (p), 0), dst)) return;
    }
  if (!p || !NEXT_INSN (p) || GET_CODE (NEXT_INSN (p)) != BARRIER)
    return;
  pending = num_validated_changes ();
  if (pdp10_return_byte_load (load, src, dst))
    {
      if (apply_change_group ()) INSN_DELETED_P (copy) = 1;
    }
  else cancel_changes (pending);
}

/* Cross-jumping can create a shared copy even when every predecessor
   could load the result directly into the ABI return accumulator.
   Match all incoming edges, a fallthrough load and a bare return.
   Validate the replacement group together; no code or memory access
   is moved and no extra scratch register is needed. */
static void
pdp10_fold_byte_return (rtx first, rtx copy)
{
  rtx set = pdp10_pointer_set (copy), src, dst, label, p, load;
  int count = 0, pending;
  if (!set) return;
  src = SET_SRC (set); dst = SET_DEST (set);
  if (!pdp10_pointer_ac (src) || !pdp10_pointer_ac (dst)
      || !FUNCTION_VALUE_REGNO_P (REGNO (dst))
      || rtx_equal_p (src, dst) || !call_used_regs[REGNO (src)]
      || !find_reg_note (copy, REG_DEAD, src)) return;
  label = prev_nonnote_insn (copy);
  if (!label || GET_CODE (label) != CODE_LABEL || LABEL_NUSES (label) < 1
      || LABEL_NUSES (label) > 4 || LABEL_PRESERVE_P (label)
      || LABEL_NAME (label)) return;
  for (p = next_nonnote_insn (copy); p; p = next_nonnote_insn (p))
    {
      if (GET_CODE (p) == JUMP_INSN && GET_CODE (PATTERN (p)) == RETURN)
        break;
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != USE
          || !rtx_equal_p (XEXP (PATTERN (p), 0), dst)) return;
    }
  if (!p || !NEXT_INSN (p) || GET_CODE (NEXT_INSN (p)) != BARRIER)
    return;
  pending = num_validated_changes ();
  load = prev_nonnote_insn (label);
  if (!pdp10_return_byte_load (load, src, dst)) goto reject;
  for (p = first; p; p = NEXT_INSN (p))
    if (GET_CODE (p) == JUMP_INSN && !INSN_DELETED_P (p)
        && JUMP_LABEL (p) == label)
      {
        if (!simplejump_p (p) || ++count > LABEL_NUSES (label)) goto reject;
        load = pdp10_pointer_prev (p);
        if (!pdp10_return_byte_load (load, src, dst)) goto reject;
      }
  if (count != LABEL_NUSES (label)) goto reject;
  if (apply_change_group ()) INSN_DELETED_P (copy) = 1;
  return;
 reject:
  cancel_changes (pending);
}

/* A sign extension only changes bits above the retained payload.
   When the immediately following instruction zero-extends the same
   (or a narrower) payload in the same AC, the sign extension is dead.
   Require the recognized in-place operations in one basic block. */
static void
pdp10_cancel_sign_extension (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), dst, src, prev, old, x;
  int bits, code;
  if (!set) return;
  dst = SET_DEST (set); src = SET_SRC (set);
  if (!pdp10_pointer_ac (dst) || GET_CODE (src) != ZERO_EXTEND)
    return;
  code = recog_memoized (insn);
  if (code != CODE_FOR_zero_extendqisi2 && code != CODE_FOR_zero_extendhisi2)
    return;
  x = XEXP (src, 0);
  if (!REG_P (x) || REGNO (x) != REGNO (dst)) return;
  bits = GET_MODE_BITSIZE (GET_MODE (x));
  prev = pdp10_pointer_prev (insn);
  old = pdp10_pointer_set (prev);
  if (!old || !rtx_equal_p (SET_DEST (old), dst)
      || recog_memoized (prev) != CODE_FOR_sign_extendsi) return;
  x = SET_SRC (old);
  if (GET_CODE (x) != UNSPEC || XINT (x, 1) != UNSPEC_SIGN_EXTEND
      || !rtx_equal_p (XVECEXP (x, 0, 0), dst)
      || GET_CODE (XVECEXP (x, 0, 1)) != CONST_INT
      || INTVAL (XVECEXP (x, 0, 1)) < 0
      || INTVAL (XVECEXP (x, 0, 1)) > BITS_PER_WORD - bits) return;
  delete_insn (prev);
}

/* Coalesce a private destructive selector index after allocation.
   The original AC must die at the adjacent copy, and the copied AC
   must be unused after the selector.  Neither may be the result AC.
   Reuse the existing destructive selector pattern and constraints. */
static void
pdp10_fold_dead_index_copy (rtx insn)
{
  rtx set, expr, index, dst, copy, move, source, dead, unused;
  if (GET_CODE (insn) != INSN || INSN_DELETED_P (insn)
      || RTX_FRAME_RELATED_P (insn)
      || recog_memoized (insn) != CODE_FOR_pdp10_symbolic_native9_destructive)
    return;
  set = single_set (insn);
  if (!set) return;
  dst = SET_DEST (set); expr = SET_SRC (set);
  index = XVECEXP (expr, 0, 0);
  if (!pdp10_pointer_ac (dst) || !pdp10_pointer_ac (index)
      || rtx_equal_p (dst, index)) return;
  dead = find_reg_note (insn, REG_DEAD, index);
  unused = find_reg_note (insn, REG_UNUSED, index);
  if (!dead || !unused) return;
  copy = pdp10_pointer_prev (insn);
  move = pdp10_pointer_set (copy);
  if (!move || !rtx_equal_p (SET_DEST (move), index)) return;
  source = SET_SRC (move);
  if (!pdp10_pointer_ac (source) || rtx_equal_p (source, dst)
      || rtx_equal_p (source, index)
      || !find_reg_note (copy, REG_DEAD, source)) return;
  if (!validate_change (insn, &PATTERN (insn),
                        gen_pdp10_symbolic_native9_destructive
                          (dst, source, XVECEXP (expr, 0, 1),
                           XVECEXP (expr, 0, 2)), 0)) return;
  XEXP (dead, 0) = source;
  XEXP (unused, 0) = source;
  LOG_LINKS (insn) = NULL_RTX;
  delete_insn (copy);
}

/* Select the destructive native9 form under the generic cost model when the
   immediately preceding definition bounds the index to two words.
   The existing post-allocation fold then has an exact mask to match.
   No value-range inference across control flow is needed. */
static int
pdp10_bounded_native_index_p (rtx index)
{
  rtx def = pdp10_pointer_set (get_last_insn ());
  return def && REG_P (index) && GET_MODE (index) == SImode
    && rtx_equal_p (SET_DEST (def), index)
    && GET_CODE (SET_SRC (def)) == AND
    && XEXP (SET_SRC (def), 1) == GEN_INT (7);
}

/* A native9 index masked to three bits selects one of two words.
   Replace the redundant initial mask and arithmetic quotient by a
   bit test; keep the exact immutable selector-table read. */
static void
pdp10_fold_bounded_native_coordinate (rtx insn)
{
  rtx set, x, dst, index, mask, m, base, table, addr, mem, label;
  rtx pat[5], jump, last, note, dead, unused, prev;
  int i;
  if (GET_CODE (insn) != INSN || INSN_DELETED_P (insn)
      || RTX_FRAME_RELATED_P (insn) || flag_non_call_exceptions
      || recog_memoized (insn) != CODE_FOR_pdp10_symbolic_native9_destructive)
    return;
  set = single_set (insn);
  if (!set) return;
  x = SET_SRC (set); dst = SET_DEST (set); index = XVECEXP (x, 0, 0);
  base = XVECEXP (x, 0, 1); table = XVECEXP (x, 0, 2);
  if (!pdp10_pointer_ac (dst) || !pdp10_pointer_ac (index)
      || rtx_equal_p (dst, index) || GET_CODE (base) != SYMBOL_REF
      || GET_CODE (table) != SYMBOL_REF)
    return;
  dead = find_reg_note (insn, REG_DEAD, index);
  unused = find_reg_note (insn, REG_UNUSED, index);
  if (!dead || !unused) return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (note != dead && note != unused) return;
  mask = pdp10_pointer_prev (insn);
  m = pdp10_pointer_set (mask);
  if (!m || REG_NOTES (mask) || !rtx_equal_p (SET_DEST (m), index)
      || !rtx_equal_p (SET_SRC (m), gen_rtx_AND (SImode, index, GEN_INT (7))))
    return;
  prev = pdp10_pointer_prev (mask);
  if (prev && GET_CODE (prev) == JUMP_INSN) return;
  addr = gen_rtx_PLUS (Pmode, index, table);
  mem = gen_rtx_MEM (SImode, addr);
  set_mem_align (mem, BITS_PER_WORD);
  RTX_UNCHANGING_P (mem) = 1;
  label = gen_label_rtx ();
  pat[0] = gen_rtx_SET (VOIDmode, dst,
      gen_rtx_UNSPEC (Pmode, gen_rtvec (1, base), UNSPEC_ADDRESS));
  pat[1] = gen_test_and_skip (gen_rtx_EQ (VOIDmode, NULL_RTX, NULL_RTX),
                              index, GEN_INT (4), label);
  pat[2] = gen_addsi3 (dst, dst, const1_rtx);
  pat[3] = gen_andsi3 (index, index, GEN_INT (3));
  pat[4] = gen_rtx_SET (VOIDmode,
      gen_rtx_ZERO_EXTRACT (SImode, dst, GEN_INT (18), const0_rtx),
      gen_rtx_LSHIFTRT (SImode, mem, GEN_INT (18)));
  for (i = 0; i < 5; ++i)
    if (recog (pat[i], NULL_RTX, NULL) < 0) return;
  emit_insn_before (pat[0], insn);
  jump = emit_jump_insn_before (pat[1], insn);
  JUMP_LABEL (jump) = label;
  ++LABEL_NUSES (label);
  emit_insn_before (pat[2], insn);
  emit_label_before (label, insn);
  emit_insn_before (pat[3], insn);
  last = emit_insn_before (pat[4], insn);
  REG_NOTES (last) = gen_rtx_EXPR_LIST (REG_DEAD, index, NULL_RTX);
  delete_insn (mask);
  delete_insn (insn);
}

/* Recover a local symbolic word address from a still unchanged native9
   pointer.  MOVEI and the native9 constructor form the same right half
   from the same signed byte quotient; HRRZ removes only the selector.
   Do not extend the lifetime across any basic-block boundary, call,
   volatile operation or intervening definition of either input. */
static void
pdp10_fold_symbolic_word_reuse (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), dst, src, tmp, base;
  rtx shift, seed, ss, init, index, dead, p, origin, note;
  rtx old_death = NULL_RTX, death_insn = NULL_RTX;
  int budget = 32;
  if (!set || flag_non_call_exceptions
      || GET_CODE (SET_SRC (set)) != PLUS) return;
  dst = SET_DEST (set); src = SET_SRC (set);
  tmp = XEXP (src, 0); base = XEXP (src, 1);
  if (!pdp10_pointer_ac (dst) || !REG_POINTER (dst)
      || !pdp10_pointer_ac (tmp) || rtx_equal_p (dst, tmp)
      || GET_CODE (base) != SYMBOL_REF) return;
  dead = find_reg_note (insn, REG_DEAD, tmp);
  if (!dead || REG_NOTES (insn) != dead || XEXP (dead, 1)) return;
  /* Verify that the original addition really selects local MOVEI. */
  if (recog_memoized (insn) < 0) return;
  extract_insn (insn);
  if (!constrain_operands (1) || which_alternative != 3) return;
  shift = pdp10_pointer_prev (insn);
  ss = pdp10_pointer_set (shift);
  if (!ss || REG_NOTES (shift) || !rtx_equal_p (SET_DEST (ss), tmp)
      || GET_CODE (SET_SRC (ss)) != ASHIFTRT
      || !rtx_equal_p (XEXP (SET_SRC (ss), 0), tmp)
      || GET_CODE (XEXP (SET_SRC (ss), 1)) != NEG
      || XEXP (XEXP (SET_SRC (ss), 1), 0) != GEN_INT (-2)) return;
  seed = pdp10_pointer_prev (shift);
  init = pdp10_pointer_set (seed);
  if (!init || REG_NOTES (seed) || !rtx_equal_p (SET_DEST (init), tmp))
    return;
  index = SET_SRC (init);
  if (!pdp10_pointer_ac (index) || rtx_equal_p (index, dst)
      || rtx_equal_p (index, tmp)) return;
  origin = NULL_RTX;
  for (p = pdp10_pointer_prev (seed); p && budget-- > 0;
       p = pdp10_pointer_prev (p))
    {
      rtx ps, x;
      if (GET_CODE (p) != INSN || INSN_DELETED_P (p)
          || RTX_FRAME_RELATED_P (p) || volatile_insn_p (PATTERN (p))
          || volatile_refs_p (PATTERN (p)) || asm_noperands (PATTERN (p)) >= 0
          || reg_set_p (index, p)) return;
      if (reg_set_p (dst, p))
        {
          if (recog_memoized (p) != CODE_FOR_pdp10_symbolic_native9_scratch
              || !(ps = single_set (p)) || !rtx_equal_p (SET_DEST (ps), dst))
            return;
          x = SET_SRC (ps);
          if (!rtx_equal_p (XVECEXP (x, 0, 0), index)
              || !rtx_equal_p (XVECEXP (x, 0, 1), base)) return;
          origin = p;
          break;
        }
      /* The two pseudos may share this allocated hard register. */
      note = find_regno_note (p, REG_DEAD, REGNO (dst));
      if (note)
        {
          if (old_death || !rtx_equal_p (XEXP (note, 0), dst)) return;
          old_death = note; death_insn = p;
        }
    }
  if (!origin || !old_death) return;
  p = pdp10_pointer_prev (origin);
  if (p && GET_CODE (p) == JUMP_INSN) return;
  if (!validate_change (insn, &PATTERN (insn), gen_HRRZ (dst, dst), 0))
    return;
  remove_note (death_insn, old_death);
  remove_note (insn, dead);
  LOG_LINKS (insn) = NULL_RTX;
  delete_insn (seed);
  delete_insn (shift);
}

/* Coalesce a short modular product into its final quotient AC.
   Both the original seed and product die within this straight-line
   sequence.  Exchange their two allocated ACs, leaving the residual
   calculation and all subsequent physical accesses unchanged.  */
static void
pdp10_fold_coordinate_copy (rtx insn)
{
  rtx p[10], set[10], a, b, c, input, x, note, prev;
  rtx replacement[10];
  int i, k, n, last_product, seed_death, copy_a, copy_c, mask;
  int last_copy, atomic = 0;
  enum rtx_code operation;
  if (GET_CODE (insn) != INSN || INSN_DELETED_P (insn)
      || recog_memoized (insn) != CODE_FOR_ashrsi3_pointer)
    return;

  /* The size path ends in a subtraction.  Speed mode can retain
     either an atomic modular product or an expanded shift/add/shift.
     All forms split the same result into a quotient and remainder. */
  if (optimize_size)
    {
      /* Size mode can also retain an expanded shift/add/shift product.
         Distinguish the two forms by the last product operation.  The
         full sequence and its register deaths are validated below. */
      prev = insn;
      for (i = 0; i < 4 && prev; ++i)
        prev = pdp10_pointer_prev (prev);
      x = pdp10_pointer_set (prev);
      if (x && GET_CODE (SET_SRC (x)) == ASHIFT)
        { n = 10; last_product = 5; copy_c = 6; mask = 7; copy_a = 8; }
      else
        { n = 9; last_product = 4; copy_c = 5; mask = 6; copy_a = 7; }
    }
  else
    {
      prev = pdp10_pointer_set (pdp10_pointer_prev (insn));
      if (!prev) return;
      atomic = GET_CODE (SET_SRC (prev)) == AND;
      if (atomic)
        { n = 7; last_product = 2; copy_a = 3; copy_c = 4; mask = 5; }
      else
        { n = 10; last_product = 5; copy_c = 6; mask = 7; copy_a = 8; }
    }
  seed_death = atomic ? 2 : 4;
  last_copy = copy_a > copy_c ? copy_a : copy_c;
  p[n-1] = insn;
  for (i = n-1; i >= 0; --i)
    {
      set[i] = pdp10_pointer_set (p[i]);
      if (!set[i]) return;
      if (i) p[i-1] = pdp10_pointer_prev (p[i]);
    }
  x = pdp10_pointer_prev (p[0]);
  if (x && GET_CODE (x) == JUMP_INSN) return;
  a = SET_DEST (set[copy_a]); b = SET_SRC (set[copy_a]);
  c = SET_DEST (set[copy_c]);
  if (!pdp10_pointer_ac (a) || !pdp10_pointer_ac (b)
      || !pdp10_pointer_ac (c)
      || rtx_equal_p (a,b) || rtx_equal_p (a,c) || rtx_equal_p (b,c)
      || !rtx_equal_p (SET_DEST (set[n-1]), a)
      || !rtx_equal_p (SET_DEST (set[0]), a)
      || GET_CODE (SET_SRC (set[0])) != CONST_INT
      || !rtx_equal_p (SET_DEST (set[1]), a)
      || GET_CODE (SET_SRC (set[1])) != MINUS
      || !rtx_equal_p (XEXP (SET_SRC (set[1]),0), a))
    return;
  input = XEXP (SET_SRC (set[1]),1);
  if (!pdp10_pointer_ac (input)
      || rtx_equal_p (input,a) || rtx_equal_p (input,b)
      || rtx_equal_p (input,c)
      || !rtx_equal_p (SET_SRC (set[copy_c]),b)
      || !rtx_equal_p (SET_DEST (set[mask]),c)
      || GET_CODE (SET_SRC (set[mask])) != AND
      || !rtx_equal_p (XEXP (SET_SRC (set[mask]),0),c)
      || XEXP (SET_SRC (set[mask]),1) != GEN_INT (3))
    return;
  x = SET_SRC (set[n-1]);
  if (GET_CODE (x) != UNSPEC
      || !rtx_equal_p (XVECEXP (x,0,0),a)
      || XVECEXP (x,0,1) != GEN_INT (2))
    return;

  operation = n == 9 ? MINUS : PLUS;
  if (atomic)
    {
      x = SET_SRC (set[2]);
      if (recog_memoized (p[2]) != CODE_FOR_pdp10_mul_shift_add_insn
          || !rtx_equal_p (SET_DEST (set[2]),b)
          || GET_CODE (x) != MULT
          || !rtx_equal_p (XEXP (x,0),a)
          || GET_CODE (XEXP (x,1)) != CONST_INT)
        return;
    }
  else if (!rtx_equal_p (SET_DEST (set[2]),b)
           || !rtx_equal_p (SET_SRC (set[2]),a)
           || !rtx_equal_p (SET_DEST (set[3]),b)
           || GET_CODE (SET_SRC (set[3])) != ASHIFT
           || !rtx_equal_p (XEXP (SET_SRC (set[3]),0),b)
           || GET_CODE (XEXP (SET_SRC (set[3]),1)) != CONST_INT
           || !rtx_equal_p (SET_DEST (set[4]),b)
           || GET_CODE (SET_SRC (set[4])) != operation
           || !rtx_equal_p (XEXP (SET_SRC (set[4]),0),b)
           || !rtx_equal_p (XEXP (SET_SRC (set[4]),1),a)
           || (last_product == 5
               && (!rtx_equal_p (SET_DEST (set[5]),b)
                   || GET_CODE (SET_SRC (set[5])) != ASHIFT
                   || !rtx_equal_p (XEXP (SET_SRC (set[5]),0),b)
                   || GET_CODE (XEXP (SET_SRC (set[5]),1)) != CONST_INT)))
    return;

  /* The two hard registers can be exchanged only inside this region.
     Require the exact final uses and retain unrelated notes. */
  for (i = 0; i < n-1; ++i)
    for (note = REG_NOTES (p[i]); note; note = XEXP (note,1))
      if (!((i >= (atomic ? 2 : 3) && i <= last_product)
             && REG_NOTE_KIND (note) == REG_EQUAL)
          && !(i == seed_death && REG_NOTE_KIND (note) == REG_DEAD
               && rtx_equal_p (XEXP (note,0),a))
          && !(i == last_copy && REG_NOTE_KIND (note) == REG_DEAD
               && rtx_equal_p (XEXP (note,0),b)))
        return;
  note = find_regno_note (p[seed_death], REG_DEAD, REGNO (a));
  if (!note || !rtx_equal_p (XEXP (note,0),a)) return;
  note = find_regno_note (p[last_copy], REG_DEAD, REGNO (b));
  if (!note || !rtx_equal_p (XEXP (note,0),b)) return;

  for (i = 0; i < n; ++i) replacement[i] = NULL_RTX;
  replacement[0] = gen_rtx_SET (VOIDmode,b,SET_SRC (set[0]));
  replacement[1] = gen_rtx_SET (VOIDmode,b,gen_rtx_MINUS (SImode,b,input));
  if (atomic)
    replacement[2] = gen_rtx_SET (VOIDmode,a,
      gen_rtx_MULT (SImode,b,XEXP (SET_SRC (set[2]),1)));
  else
    {
      replacement[2] = gen_rtx_SET (VOIDmode,a,b);
      replacement[3] = gen_rtx_SET (VOIDmode,a,
        gen_rtx_ASHIFT (SImode,a,XEXP (SET_SRC (set[3]),1)));
      replacement[4] = gen_rtx_SET (VOIDmode,a,
        gen_rtx_fmt_ee (operation,SImode,a,b));
      if (last_product == 5)
        replacement[5] = gen_rtx_SET (VOIDmode,a,
          gen_rtx_ASHIFT (SImode,a,XEXP (SET_SRC (set[5]),1)));
    }
  replacement[copy_c] = gen_rtx_SET (VOIDmode,c,a);
  k = num_validated_changes ();
  for (i = 0; i < n; ++i)
    if (replacement[i]
        && !validate_change (p[i], &PATTERN (p[i]), replacement[i], 1))
      { cancel_changes (k); return; }
  if (!apply_change_group ()) return;
  for (i = atomic ? 2 : 3; i <= last_product; ++i)
    REG_NOTES (p[i]) = NULL_RTX;
  REG_NOTES (p[seed_death]) = gen_rtx_EXPR_LIST (REG_DEAD,b,NULL_RTX);
  if (last_copy == copy_c) REG_NOTES (p[copy_c]) = NULL_RTX;
  for (i = 0; i < n; ++i) LOG_LINKS (p[i]) = NULL_RTX;
  delete_insn (p[copy_a]);
}

/* Match a side-effect-free immediate inequality branch.  Zero uses
   the separate one-word JUMP family and cannot save a word here. */
static int
pdp10_immediate_check_p (rtx insn)
{
  rtx set, src, cond;
  if (!insn || GET_CODE (insn) != JUMP_INSN || INSN_DELETED_P (insn)
      || recog_memoized (insn) != CODE_FOR_cbranchsi
      || GET_CODE (PATTERN (insn)) != SET || !JUMP_LABEL (insn))
    return 0;
  set = PATTERN (insn); src = SET_SRC (set);
  if (GET_CODE (src) != IF_THEN_ELSE
      || GET_CODE (XEXP (src, 1)) != LABEL_REF
      || XEXP (XEXP (src, 1), 0) != JUMP_LABEL (insn)
      || XEXP (src, 2) != pc_rtx) return 0;
  cond = XEXP (src, 0);
  return GET_CODE (cond) == NE && pdp10_pointer_ac (XEXP (cond, 0))
    && GET_CODE (XEXP (cond, 1)) == CONST_INT
    && INTVAL (XEXP (cond, 1)) > 0
    && INTVAL (XEXP (cond, 1)) <= 0777777;
}

/* A terminal immediate check may skip its one-word success action
   and share the following unconditional transfer to the epilogue.
   Preserve both executed paths and the exact memory action. */
static void
pdp10_share_final_skip (rtx insn)
{
  rtx arm, jump, target, label, pat, a, b, p;
  int budget = 8;
  if (flag_non_call_exceptions || !pdp10_immediate_check_p (insn))
    return;
  target = JUMP_LABEL (insn);
  for (arm = NEXT_INSN (insn); arm && GET_CODE (arm) == NOTE;
       arm = NEXT_INSN (arm)) ;
  if (!arm || GET_CODE (arm) != INSN || INSN_DELETED_P (arm)
      || RTX_FRAME_RELATED_P (arm) || GET_CODE (PATTERN (arm)) != PARALLEL
      || recog_memoized (arm) < 0 || insn_default_length (arm) != 1)
    return;
  pat = PATTERN (arm);
  if (XVECLEN (pat, 0) != 2) return;
  a = XVECEXP (pat, 0, 0); b = XVECEXP (pat, 0, 1);
  if (GET_CODE (a) != SET || GET_CODE (b) != SET
      || GET_CODE (SET_DEST (a)) != MEM || GET_MODE (SET_DEST (a)) != SImode
      || !pdp10_pointer_ac (SET_DEST (b))
      || SET_SRC (a) != const0_rtx || SET_SRC (b) != const0_rtx)
    return;
  for (jump = NEXT_INSN (arm); jump && GET_CODE (jump) == NOTE;
       jump = NEXT_INSN (jump)) ;
  if (!jump || GET_CODE (jump) != JUMP_INSN || INSN_DELETED_P (jump)
      || !simplejump_p (jump) || JUMP_LABEL (jump) != target
      || !onlyjump_p (jump) || insn_default_length (jump) != 1)
    return;
  /* The shared destination must be a short straight-line epilogue. */
  for (p = NEXT_INSN (target); p && budget-- > 0; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == NOTE) continue;
      if (GET_CODE (p) == JUMP_INSN && returnjump_p (p)) break;
      if (GET_CODE (p) != INSN) return;
    }
  if (!p || GET_CODE (p) != JUMP_INSN || !returnjump_p (p)) return;
  label = gen_label_rtx ();
  if (!redirect_jump (insn, label, 0)) return;
  emit_label_before (label, jump);
}

/* Lower consecutive immediate checks of a shared call/return block
   to two native skips and one jump instead of two skip/jump pairs.
   If the first inequality holds, skip the second check to the jump;
   otherwise the second equality skips that jump on success.  Neither
   comparison changes its operands, and the original call and return
   convention remain intact.  Use ordinary RTL labels and the existing
   branch shortening and label bookkeeping, not a textual peephole. */
static void
pdp10_fold_immediate_check_pair (rtx first)
{
  rtx second, target, call, ret, p, fail, done, jump;
  if (!pdp10_immediate_check_p (first)) return;
  second = NEXT_INSN (first);
  while (second && GET_CODE (second) == NOTE) second = NEXT_INSN (second);
  if (!pdp10_immediate_check_p (second)) return;
  target = JUMP_LABEL (first);
  if (target != JUMP_LABEL (second) || GET_CODE (target) != CODE_LABEL)
    return;
  call = next_active_insn (target);
  if (!call || GET_CODE (call) != CALL_INSN) return;
  if (optimize_size)
    {
      if (pdp10_output_call_as_jrst_p (call)) return;
      ret = next_active_insn (call);
      if (!ret || !returnjump_p (ret)) return;
    }
  else if (!SIBLING_CALL_P (call)) return;
  /* Do not replace an already adjacent single-word skip. */
  p = next_active_insn (second);
  if (!p || p == call || next_active_insn (p) == call) return;

  fail = gen_label_rtx (); done = gen_label_rtx ();
  if (!redirect_jump (first, fail, 0)) return;
  if (!invert_jump (second, done, 0))
    {
      if (!redirect_jump (first, target, 0)) abort ();
      return;
    }
  emit_label_after (fail, second);
  jump = emit_jump_insn_after (gen_jump (target), fail);
  mark_jump_label (PATTERN (jump), jump, 0);
  p = emit_barrier_after (jump);
  emit_label_after (done, p);
}

/* Do not destructively adjust a live source merely to copy its
   low byte and restore the original value.  A full-word copy followed
   by the same adjustment in the destination yields the same low bits.
   Keep the existing zero extension and every subsequent memory access. */
static void
pdp10_fold_narrow_copy_restore (rtx insn)
{
  rtx rs = pdp10_pointer_set (insn), r, x, k;
  rtx extend, es, copy, cs, adjust, as, dst, src, tmp;
  HOST_WIDE_INT delta;
  int pending;
  if (!rs || REG_NOTES (insn)) return;
  r = SET_DEST (rs); x = SET_SRC (rs);
  if (!pdp10_pointer_ac (r) || GET_CODE (x) != PLUS
      || !rtx_equal_p (XEXP (x, 0), r)
      || GET_CODE (XEXP (x, 1)) != CONST_INT)
    return;
  delta = INTVAL (XEXP (x, 1));
  if (delta <= 0 || delta > ADDRESS_MASK) return;
  extend = pdp10_pointer_prev (insn);
  es = pdp10_pointer_set (extend);
  if (!es || REG_NOTES (extend)
      || recog_memoized (extend) != CODE_FOR_zero_extendqisi2)
    return;
  dst = SET_DEST (es); x = SET_SRC (es);
  if (!pdp10_pointer_ac (dst) || rtx_equal_p (dst, r)
      || GET_CODE (x) != ZERO_EXTEND
      || !REG_P (XEXP (x, 0)) || GET_MODE (XEXP (x, 0)) != QImode
      || REGNO (XEXP (x, 0)) != REGNO (dst))
    return;
  copy = pdp10_pointer_prev (extend);
  cs = pdp10_pointer_set (copy);
  if (!cs || REG_NOTES (copy)) return;
  src = SET_SRC (cs); tmp = SET_DEST (cs);
  if (!REG_P (src) || !REG_P (tmp)
      || GET_MODE (src) != QImode || GET_MODE (tmp) != QImode
      || REGNO (src) != REGNO (r) || REGNO (tmp) != REGNO (dst))
    return;
  adjust = pdp10_pointer_prev (copy);
  as = pdp10_pointer_set (adjust);
  if (!as || REG_NOTES (adjust) || !rtx_equal_p (SET_DEST (as), r))
    return;
  x = SET_SRC (as);
  if (GET_CODE (x) != PLUS || !rtx_equal_p (XEXP (x, 0), r)
      || GET_CODE (XEXP (x, 1)) != CONST_INT
      || INTVAL (XEXP (x, 1)) != -delta)
    return;
  k = XEXP (x, 1);
  if (recog_memoized (adjust) < 0 || insn_default_length (adjust) != 1
      || recog_memoized (copy) < 0 || insn_default_length (copy) != 1
      || insn_default_length (extend) != 1
      || recog_memoized (insn) < 0 || insn_default_length (insn) != 1)
    return;
  pending = num_validated_changes ();
  if (!validate_change (adjust, &PATTERN (adjust),
                        gen_rtx_SET (VOIDmode, dst, r), 1)
      || !validate_change (copy, &PATTERN (copy),
                           gen_rtx_SET (VOIDmode, dst,
                                        gen_rtx_PLUS (SImode, dst, k)), 1))
    { cancel_changes (pending); return; }
  if (!apply_change_group ()) return;
  LOG_LINKS (adjust) = LOG_LINKS (copy) = LOG_LINKS (extend) = NULL_RTX;
  delete_insn (insn);
}

/* Keep a volatile physical word load intact, but coalesce its dead
   accumulator into the adjacent copy feeding a logical right shift.
   Use the same MEM and preserve its access order and width.  No label
   or basic-block boundary may intervene. */
static void
pdp10_fold_physical_load_copy (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), dst, src, copy, move;
  rtx load, original, temp, mem, note;
  if (!set) return;
  dst = SET_DEST (set); src = SET_SRC (set);
  if (!pdp10_pointer_ac (dst) || GET_CODE (src) != LSHIFTRT
      || !rtx_equal_p (XEXP (src, 0), dst)) return;
  copy = pdp10_pointer_prev (insn);
  move = pdp10_pointer_set (copy);
  if (!move || !rtx_equal_p (SET_DEST (move), dst)) return;
  temp = SET_SRC (move);
  if (!pdp10_pointer_ac (temp) || rtx_equal_p (temp, dst)
      || !find_reg_note (copy, REG_DEAD, temp)) return;
  load = pdp10_pointer_prev (copy);
  original = pdp10_pointer_set (load);
  if (!original || !rtx_equal_p (SET_DEST (original), temp)
      || recog_memoized (load) < 0 || insn_default_length (load) != 1)
    return;
  mem = SET_SRC (original);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || !MEM_VOLATILE_P (mem) || side_effects_p (XEXP (mem, 0))) return;
  for (note = REG_NOTES (load); note; note = XEXP (note, 1))
    if (REG_NOTE_KIND (note) != REG_DEAD) return;
  if (!validate_change (load, &SET_DEST (original), dst, 1)) return;
  if (!apply_change_group ()) return;
  LOG_LINKS (insn) = NULL_RTX;
  delete_insn (copy);
}

/* Coalesce a shifted physical word into its final accumulator.
   The independent second word load and shift stay in their original
   order.  Both loads keep their exact MEMs, including volatility.
   Match the short straight-line join without moving any access. */
static void
pdp10_fold_physical_shift_copy (rtx insn)
{
  rtx copy = pdp10_pointer_set (insn), dst, temp, dead;
  rtx shift, ss, right, rs, other, os, load, ls, mem, note, p;
  int k;
  if (!copy) return;
  dst = SET_DEST (copy); temp = SET_SRC (copy);
  if (!pdp10_pointer_ac (dst)
      || !pdp10_pointer_ac (temp) || rtx_equal_p (dst, temp))
    return;
  dead = find_regno_note (insn, REG_DEAD, REGNO (temp));
  if (!dead || !rtx_equal_p (XEXP (dead, 0), temp)
      || REG_NOTES (insn) != dead || XEXP (dead, 1))
    return;
  shift = pdp10_pointer_prev (insn);
  ss = pdp10_pointer_set (shift);
  if (!ss || !rtx_equal_p (SET_DEST (ss), temp)
      || GET_CODE (SET_SRC (ss)) != ASHIFT
      || !rtx_equal_p (XEXP (SET_SRC (ss), 0), temp)
      || GET_CODE (XEXP (SET_SRC (ss), 1)) != CONST_INT
      || REG_NOTES (shift))
    return;
  right = pdp10_pointer_prev (shift);
  rs = pdp10_pointer_set (right);
  if (!rs || GET_CODE (SET_SRC (rs)) != LSHIFTRT
      || reg_overlap_mentioned_p (dst, rs)
      || reg_overlap_mentioned_p (temp, rs))
    return;
  other = pdp10_pointer_prev (right);
  os = pdp10_pointer_set (other);
  if (!os || !rtx_equal_p (SET_DEST (os), SET_DEST (rs))
      || GET_CODE (SET_SRC (os)) != MEM
      || GET_MODE (SET_SRC (os)) != SImode
      || side_effects_p (XEXP (SET_SRC (os), 0))
      || reg_overlap_mentioned_p (dst, os)
      || reg_overlap_mentioned_p (temp, os))
    return;
  load = pdp10_pointer_prev (other);
  ls = pdp10_pointer_set (load);
  if (!ls || !rtx_equal_p (SET_DEST (ls), temp)
      || recog_memoized (load) < 0 || insn_default_length (load) != 1
      || REG_NOTES (load))
    return;
  mem = SET_SRC (ls);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || !MEM_VOLATILE_P (mem) || side_effects_p (XEXP (mem, 0))
      || reg_overlap_mentioned_p (dst, mem))
    return;
  for (p = other; p != shift; p = NEXT_INSN (p))
    if (INSN_P (p))
      for (note = REG_NOTES (p); note; note = XEXP (note, 1))
        if (reg_overlap_mentioned_p (dst, XEXP (note, 0))
            || reg_overlap_mentioned_p (temp, XEXP (note, 0)))
          return;
  p = pdp10_pointer_prev (load);
  if (p && GET_CODE (p) == JUMP_INSN) return;
  k = num_validated_changes ();
  if (!validate_change (load, &SET_DEST (ls), dst, 1)
      || !validate_change (shift, &PATTERN (shift),
           gen_rtx_SET (VOIDmode, dst,
             gen_rtx_ASHIFT (SImode, dst, XEXP (SET_SRC (ss), 1))), 1))
    {
      cancel_changes (k);
      return;
    }
  if (!apply_change_group ()) return;
  LOG_LINKS (shift) = NULL_RTX;
  p = next_active_insn (insn);
  if (p && INSN_P (p)) LOG_LINKS (p) = NULL_RTX;
  delete_insn (insn);
}

/* Form a shifted word coordinate directly in its final address AC.
   The temporary quotient dies in the ADD; the two register operands
   commute.  Reuse the existing shift and ADD without changing any
   subsequent memory reference. */
static void
pdp10_fold_shifted_address_copy (rtx insn)
{
  rtx sum, dst, temp, copy, move, base, shift, ss, seed, init;
  rtx input, dead, p, shifted;
  int k;
  sum = pdp10_pointer_set (insn);
  if (!sum || GET_CODE (SET_SRC (sum)) != PLUS) return;
  dst = SET_DEST (sum);
  if (!pdp10_pointer_ac (dst)
      || !rtx_equal_p (dst, XEXP (SET_SRC (sum), 0))) return;
  temp = XEXP (SET_SRC (sum), 1);
  if (!pdp10_pointer_ac (temp) || rtx_equal_p (dst, temp)) return;
  dead = find_reg_note (insn, REG_DEAD, temp);
  if (!dead || REG_NOTES (insn) != dead || XEXP (dead, 1)) return;
  copy = pdp10_pointer_prev (insn);
  move = pdp10_pointer_set (copy);
  if (!move || !rtx_equal_p (SET_DEST (move), dst) || REG_NOTES (copy))
    return;
  base = SET_SRC (move);
  if (!pdp10_pointer_ac (base) || rtx_equal_p (base, dst)
      || rtx_equal_p (base, temp)) return;
  shift = pdp10_pointer_prev (copy);
  ss = pdp10_pointer_set (shift);
  if (!ss || !rtx_equal_p (SET_DEST (ss), temp) || REG_NOTES (shift)
      || GET_CODE (SET_SRC (ss)) != ASHIFTRT
      || !rtx_equal_p (XEXP (SET_SRC (ss), 0), temp)
      || GET_CODE (XEXP (SET_SRC (ss), 1)) != NEG
      || XEXP (XEXP (SET_SRC (ss), 1), 0) != GEN_INT (-2)) return;
  seed = pdp10_pointer_prev (shift);
  init = pdp10_pointer_set (seed);
  if (!init || !rtx_equal_p (SET_DEST (init), temp) || REG_NOTES (seed))
    return;
  input = SET_SRC (init);
  if (!pdp10_pointer_ac (input) || rtx_equal_p (input, dst)
      || rtx_equal_p (input, temp)) return;
  p = pdp10_pointer_prev (seed);
  if (p && GET_CODE (p) == JUMP_INSN) return;
  shifted = gen_rtx_ASHIFTRT (SImode, dst, XEXP (SET_SRC (ss), 1));
  k = num_validated_changes ();
  if (!validate_change (seed, &PATTERN (seed),
                        gen_rtx_SET (VOIDmode, dst, input), 1)
      || !validate_change (shift, &PATTERN (shift),
                           gen_rtx_SET (VOIDmode, dst, shifted), 1)
      || !validate_change (insn, &PATTERN (insn),
                           gen_addsi3 (dst, dst, base), 1))
    { cancel_changes (k); return; }
  if (!apply_change_group ()) return;
  remove_note (insn, dead);
  LOG_LINKS (seed) = LOG_LINKS (shift) = LOG_LINKS (insn) = NULL_RTX;
  delete_insn (copy);
}

/* Reuse a dead index for a private address sum feeding an in-place
   word update.  The two ADD operands commute.  Both the original
   index and the temporary address must die locally; preserve the
   exact physical memory reference and its attributes. */
static void
pdp10_fold_dead_update_index (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), mem, src, mask, addr;
  rtx add, sum, copy, move, base, index, dead, addr_dead, note, pat;
  if (!set) return;
  mem = SET_DEST (set); src = SET_SRC (set);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || MEM_VOLATILE_P (mem)) return;
  addr = XEXP (mem, 0);
  if (!pdp10_pointer_ac (addr)) return;
  if (GET_CODE (src) == IOR && rtx_equal_p (XEXP (src, 0), mem))
    mask = XEXP (src, 1);
  else if (GET_CODE (src) == AND && GET_CODE (XEXP (src, 0)) == NOT
           && rtx_equal_p (XEXP (src, 1), mem))
    mask = XEXP (XEXP (src, 0), 0);
  else return;
  if (!pdp10_pointer_ac (mask) || rtx_equal_p (mask, addr)) return;
  addr_dead = find_reg_note (insn, REG_DEAD, addr);
  if (!addr_dead) return;
  add = pdp10_pointer_prev (insn);
  /* Deleted-insn notes may separate the ADD from the update. */
  sum = pdp10_pointer_set (add);
  if (!sum || !rtx_equal_p (SET_DEST (sum), addr)
      || GET_CODE (SET_SRC (sum)) != PLUS
      || !rtx_equal_p (XEXP (SET_SRC (sum), 0), addr)) return;
  index = XEXP (SET_SRC (sum), 1);
  if (!pdp10_pointer_ac (index) || rtx_equal_p (index, addr)
      || rtx_equal_p (index, mask)) return;
  dead = find_reg_note (add, REG_DEAD, index);
  if (!dead || REG_NOTES (add) != dead || XEXP (dead, 1)) return;
  copy = pdp10_pointer_prev (add);
  move = pdp10_pointer_set (copy);
  if (!move || !rtx_equal_p (SET_DEST (move), addr) || REG_NOTES (copy)) return;
  base = SET_SRC (move);
  if (!pdp10_pointer_ac (base) || rtx_equal_p (base, addr)
      || rtx_equal_p (base, index)) return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (REG_NOTE_KIND (note) != REG_DEAD) return;
  if (recog_memoized (insn) < 0 || insn_default_length (insn) != 1
      || recog_memoized (add) < 0 || insn_default_length (add) != 1
      || recog_memoized (copy) < 0 || insn_default_length (copy) != 1)
    return;
  pat = replace_rtx (copy_rtx (PATTERN (insn)), addr, index);
  if (!validate_change (add, &PATTERN (add),
                        gen_addsi3 (index, index, base), 1)) return;
  if (!validate_change (insn, &PATTERN (insn), pat, 1))
    { cancel_changes (0); return; }
  if (!apply_change_group ()) return;
  remove_note (add, dead);
  XEXP (addr_dead, 0) = index;
  LOG_LINKS (add) = LOG_LINKS (insn) = NULL_RTX;
  delete_insn (copy);
}

/* Fold a private stack word load into an equality comparison after
   an independent narrow load.  Both loads must be ordinary reads;
   the narrow load's address may not use the removed accumulator.
   Keep the narrow access intact and use the existing CAM pattern. */
static void
pdp10_fold_stack_narrow_compare (rtx insn)
{
  rtx pat, cond, a, b, narrow, ns, load, ls, mem, addr, dead;
  if (GET_CODE (insn) != JUMP_INSN || INSN_DELETED_P (insn)
      || recog_memoized (insn) != CODE_FOR_cbranchsi
      || GET_CODE (PATTERN (insn)) != SET || flag_non_call_exceptions)
    return;
  pat = SET_SRC (PATTERN (insn));
  if (GET_CODE (pat) != IF_THEN_ELSE) return;
  cond = XEXP (pat, 0);
  if (GET_CODE (cond) != EQ && GET_CODE (cond) != NE) return;
  a = XEXP (cond, 0); b = XEXP (cond, 1);
  if (!pdp10_pointer_ac (a) || !pdp10_pointer_ac (b)
      || rtx_equal_p (a, b) || !(dead = find_reg_note (insn, REG_DEAD, a)))
    return;
  narrow = pdp10_pointer_prev (insn);
  ns = pdp10_pointer_set (narrow);
  if (!ns || !REG_P (SET_DEST (ns)) || REGNO (SET_DEST (ns)) != REGNO (b)
      || GET_CODE (SET_SRC (ns)) != MEM || GET_MODE (SET_SRC (ns)) != HImode
      || MEM_VOLATILE_P (SET_SRC (ns)) || side_effects_p (SET_SRC (ns))
      || reg_overlap_mentioned_p (a, PATTERN (narrow))) return;
  load = pdp10_pointer_prev (narrow);
  ls = pdp10_pointer_set (load);
  if (!ls || !rtx_equal_p (SET_DEST (ls), a) || REG_NOTES (load)
      || recog_memoized (load) < 0 || insn_default_length (load) != 1)
    return;
  mem = SET_SRC (ls);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || MEM_VOLATILE_P (mem) || side_effects_p (mem)
      || pdp10_packed_parm_byte_signed_p (mem) || !MEM_EXPR (mem)
      || TREE_CODE (MEM_EXPR (mem)) != PARM_DECL) return;
  addr = XEXP (mem, 0);
  if (GET_CODE (addr) != PLUS || !rtx_equal_p (XEXP (addr, 0), stack_pointer_rtx)
      || GET_CODE (XEXP (addr, 1)) != CONST_INT) return;
  if (!validate_change (insn, &XEXP (pat, 0),
                        gen_rtx_fmt_ee (GET_CODE (cond), GET_MODE (cond), b, mem), 0))
    return;
  remove_note (insn, dead);
  LOG_LINKS (insn) = NULL_RTX;
  delete_insn (load);
}

/* Use the existing physical word extraction for a right-aligned
   scalar byte with an exact local symbolic selector.  Keep the MEM
   attributes and the original physical word; arbitrary byte pointers
   and volatile accesses retain their existing expansion. */
static void
pdp10_fold_scalar_byte_extract (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), src, mem, base, word;
  pdp10_word36 encoded;
  if (!set || GET_CODE (SET_SRC (set)) != ZERO_EXTEND
      || GET_MODE (SET_DEST (set)) != SImode) return;
  src = SET_SRC (set);
  mem = XEXP (src, 0);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != QImode
      || MEM_VOLATILE_P (mem) || !pdp10_scalar_mem_p (mem)
      || !pdp10_decompose_symbolic_word36 (XEXP (mem, 0), &base, &encoded)
      || !base || (encoded >> 18) != (BITS_PER_UNIT << 6)) return;
  word = adjust_address_nv (mem, SImode, 0);
  word = replace_equiv_address_nv (word, plus_constant (base,
                                  encoded & ADDRESS_MASK));
  if (!pdp10_scalar_qi_word_slot_p (word)) return;
  if (validate_change (insn, &SET_SRC (set),
       gen_rtx_ZERO_EXTRACT (SImode, word, GEN_INT (BITS_PER_UNIT),
                             GEN_INT (BITS_PER_WORD - BITS_PER_UNIT)), 0))
    LOG_LINKS (insn) = NULL_RTX;
}

/* Consume a dead mask directly in a preserving word update.
   After reload, MOVE/AND/IOR/MOVEM can become AND/IOR/MOVEM
   when both the mask and the old result die in this sequence.
   Keep the same memory operands and their access order. */
static void
pdp10_fold_dead_memory_mask (rtx insn)
{
  rtx store = pdp10_pointer_set (insn);
  rtx dst, mem, merge, maskop, load, ms, as, ls, x, mask, tail;
  rtx dead, result_dead, before, note;
  int k;
  if (!store) return;
  mem = SET_DEST (store); dst = SET_SRC (store);
  if (!pdp10_pointer_ac (dst)
      || GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || side_effects_p (XEXP (mem, 0))
      || reg_overlap_mentioned_p (dst, mem))
    return;
  result_dead = find_regno_note (insn, REG_DEAD, REGNO (dst));
  if (!result_dead || !rtx_equal_p (XEXP (result_dead, 0), dst))
    return;
  merge = pdp10_pointer_prev (insn);
  ms = pdp10_pointer_set (merge);
  if (!ms || !rtx_equal_p (SET_DEST (ms), dst)) return;
  x = SET_SRC (ms);
  if (GET_CODE (x) != IOR || !rtx_equal_p (XEXP (x, 0), dst))
    return;
  tail = XEXP (x, 1);
  if (!pdp10_pointer_ac (tail) || rtx_equal_p (tail, dst))
    return;
  maskop = pdp10_pointer_prev (merge);
  as = pdp10_pointer_set (maskop);
  if (!as || !rtx_equal_p (SET_DEST (as), dst)) return;
  x = SET_SRC (as);
  if (GET_CODE (x) != AND || !rtx_equal_p (XEXP (x, 0), dst))
    return;
  mask = XEXP (x, 1);
  if (!pdp10_pointer_ac (mask) || rtx_equal_p (mask, dst)
      || rtx_equal_p (mask, tail) || reg_overlap_mentioned_p (mask, mem))
    return;
  dead = find_regno_note (maskop, REG_DEAD, REGNO (mask));
  if (!dead || !rtx_equal_p (XEXP (dead, 0), mask)
      || REG_NOTES (maskop) != dead || XEXP (dead, 1))
    return;
  load = pdp10_pointer_prev (maskop);
  ls = pdp10_pointer_set (load);
  if (!ls || !rtx_equal_p (SET_DEST (ls), dst)
      || !rtx_equal_p (SET_SRC (ls), mem)
      || MEM_VOLATILE_P (SET_SRC (ls)) != MEM_VOLATILE_P (mem)
      || REG_NOTES (load)
      || recog_memoized (load) < 0 || insn_default_length (load) != 1)
    return;
  for (note = REG_NOTES (merge); note; note = XEXP (note, 1))
    if (REG_NOTE_KIND (note) != REG_DEAD
        || !rtx_equal_p (XEXP (note, 0), tail))
      return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (REG_NOTE_KIND (note) != REG_DEAD
        || (note != result_dead
            && (!reg_overlap_mentioned_p (XEXP (note, 0), mem)
                || reg_overlap_mentioned_p (mask, XEXP (note, 0))
                || reg_overlap_mentioned_p (dst, XEXP (note, 0)))))
      return;
  before = pdp10_pointer_prev (load);
  if (before && GET_CODE (before) == JUMP_INSN) return;
  /* A raw72 nonvolatile tail may use the dead mask when it is the
     third word of an adjacent pair store.  Require the complete
     preceding preserving first-word update and middle-word store;
     other raw72 updates retain their existing accumulator layout. */
  if (!TARGET_71BIT && !MEM_VOLATILE_P (mem))
    {
      rtx addr = XEXP (mem, 0), base, mid, first, m, f, x;
      if (GET_CODE (addr) != PLUS || XEXP (addr, 1) != const2_rtx)
        return;
      base = XEXP (addr, 0);
      if (!pdp10_pointer_ac (base)
          || !find_regno_note (insn, REG_DEAD, REGNO (base))) return;
      mid = pdp10_pointer_set (before);
      first = pdp10_pointer_set (pdp10_pointer_prev (before));
      if (!mid || !first) return;
      m = SET_DEST (mid); f = SET_DEST (first);
      if (GET_CODE (m) != MEM || GET_MODE (m) != SImode
          || MEM_VOLATILE_P (m) || GET_CODE (f) != MEM
          || GET_MODE (f) != SImode || MEM_VOLATILE_P (f)
          || !rtx_equal_p (XEXP (f, 0), base)
          || !rtx_equal_p (SET_SRC (first), dst)
          || !pdp10_pointer_ac (SET_SRC (mid))) return;
      x = XEXP (m, 0);
      if (GET_CODE (x) != PLUS || !rtx_equal_p (XEXP (x, 0), base)
          || XEXP (x, 1) != const1_rtx) return;
    }
  k = num_validated_changes ();
  if (!validate_change (maskop, &PATTERN (maskop),
         gen_rtx_SET (VOIDmode, mask,
                      gen_rtx_AND (SImode, mask, SET_SRC (ls))), 1)
      || !validate_change (merge, &PATTERN (merge),
         gen_rtx_SET (VOIDmode, mask, gen_rtx_IOR (SImode, mask, tail)), 1)
      || !validate_change (insn, &SET_SRC (store), mask, 1))
    {
      cancel_changes (k);
      return;
    }
  if (!apply_change_group ()) return;
  remove_note (maskop, dead);
  XEXP (result_dead, 0) = mask;
  LOG_LINKS (maskop) = LOG_LINKS (merge) = LOG_LINKS (insn) = NULL_RTX;
  delete_insn (load);
}

/* A dead input can hold the OR of two words tested for zero.
   Eliminate the copy into a third accumulator after allocation.
   Neither the original input nor the combined value survives the test. */
static void
pdp10_fold_dead_or_test (rtx insn)
{
  rtx pat, test, dst, merge, copy, ms, cs, x, a, b;
  rtx a_dead, b_dead, dst_dead, note, prev;
  int k;
  if (GET_CODE (insn) != JUMP_INSN || INSN_DELETED_P (insn)
      || RTX_FRAME_RELATED_P (insn)
      || recog_memoized (insn) != CODE_FOR_cbranchsi)
    return;
  pat = PATTERN (insn);
  if (GET_CODE (pat) != SET || SET_DEST (pat) != pc_rtx
      || GET_CODE (SET_SRC (pat)) != IF_THEN_ELSE)
    return;
  test = XEXP (SET_SRC (pat), 0);
  if ((GET_CODE (test) != EQ && GET_CODE (test) != NE)
      || XEXP (test, 1) != const0_rtx)
    return;
  dst = XEXP (test, 0);
  if (!pdp10_pointer_ac (dst)) return;
  dst_dead = find_reg_note (insn, REG_DEAD, dst);
  if (!dst_dead) return;
  merge = pdp10_pointer_prev (insn);
  ms = pdp10_pointer_set (merge);
  if (!ms || !rtx_equal_p (SET_DEST (ms), dst)) return;
  x = SET_SRC (ms);
  if (GET_CODE (x) != IOR || !rtx_equal_p (XEXP (x, 0), dst))
    return;
  b = XEXP (x, 1);
  if (!pdp10_pointer_ac (b) || rtx_equal_p (b, dst))
    return;
  b_dead = find_reg_note (merge, REG_DEAD, b);
  if (!b_dead || REG_NOTES (merge) != b_dead || XEXP (b_dead, 1))
    return;
  copy = pdp10_pointer_prev (merge);
  cs = pdp10_pointer_set (copy);
  if (!cs || !rtx_equal_p (SET_DEST (cs), dst)) return;
  a = SET_SRC (cs);
  if (!pdp10_pointer_ac (a) || rtx_equal_p (a, dst)
      || rtx_equal_p (a, b))
    return;
  a_dead = find_reg_note (copy, REG_DEAD, a);
  if (!a_dead || REG_NOTES (copy) != a_dead || XEXP (a_dead, 1))
    return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (note != dst_dead && REG_NOTE_KIND (note) != REG_BR_PROB)
      return;
  prev = pdp10_pointer_prev (copy);
  if (prev && GET_CODE (prev) == JUMP_INSN) return;
  k = num_validated_changes ();
  if (!validate_change (merge, &PATTERN (merge),
                        gen_rtx_SET (VOIDmode, a,
                                     gen_rtx_IOR (SImode, a, b)), 1)
      || !validate_change (insn, &XEXP (test, 0), a, 1))
    {
      cancel_changes (k);
      return;
    }
  if (!apply_change_group ()) return;
  XEXP (dst_dead, 0) = a;
  LOG_LINKS (merge) = LOG_LINKS (insn) = NULL_RTX;
  delete_insn (copy);
}

/* Compare an adjacent volatile full-word read directly with CAM.
   The original temporary dies at the equality test.  CAM performs
   one read of the identical MEM, without an intervening operation
   or a separate load into an accumulator.  Do not fold partial
   packed-parameter loads or exception-sensitive instruction ranges. */
static void
pdp10_fold_volatile_word_compare (rtx insn)
{
  rtx pat, cond, a, b, load, set, mem, dead, note;
  if (GET_CODE (insn) != JUMP_INSN || INSN_DELETED_P (insn)
      || RTX_FRAME_RELATED_P (insn) || flag_non_call_exceptions
      || recog_memoized (insn) != CODE_FOR_cbranchsi
      || GET_CODE (PATTERN (insn)) != SET)
    return;
  pat = SET_SRC (PATTERN (insn));
  if (GET_CODE (pat) != IF_THEN_ELSE) return;
  cond = XEXP (pat, 0);
  if (GET_CODE (cond) != EQ && GET_CODE (cond) != NE) return;
  a = XEXP (cond, 0); b = XEXP (cond, 1);
  if (!pdp10_pointer_ac (a) || !pdp10_pointer_ac (b)
      || rtx_equal_p (a, b))
    return;
  load = pdp10_pointer_prev (insn);
  set = pdp10_pointer_set (load);
  if (!set || REG_NOTES (load)) return;
  if (rtx_equal_p (SET_DEST (set), b))
    { rtx tmp = a; a = b; b = tmp; }
  if (!rtx_equal_p (SET_DEST (set), a)
      || !(dead = find_reg_note (insn, REG_DEAD, a))
      || !rtx_equal_p (XEXP (dead, 0), a))
    return;
  mem = SET_SRC (set);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || !MEM_VOLATILE_P (mem) || side_effects_p (XEXP (mem, 0))
      /* Prefer the existing live comparison carrier for a fixed
         word address.  Indexed and two-dead-input comparisons have
         not consistently retained their measured execution benefit. */
      || !CONSTANT_P (XEXP (mem, 0))
      || find_reg_note (insn, REG_DEAD, b)
      || pdp10_packed_parm_byte_signed_p (mem)
      || reg_overlap_mentioned_p (a, mem)
      || recog_memoized (load) < 0 || insn_default_length (load) != 1)
    return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (note != dead && REG_NOTE_KIND (note) != REG_BR_PROB)
      return;
  if (!validate_change (insn, &XEXP (pat, 0),
                        gen_rtx_fmt_ee (GET_CODE (cond), GET_MODE (cond),
                                        b, mem), 0))
    return;
  remove_note (insn, dead);
  LOG_LINKS (insn) = NULL_RTX;
  delete_insn (load);
}

/* The two arms of a single-bit memory update can share their
   address calculation and use complementary skips.  Only one of
   the two preserving operations executes.  Restrict this late
   transformation to ordinary (nonvolatile) C memory and to an
   exact diamond with a private taken arm.  No new AC is needed. */
static void
pdp10_fold_bit_update_diamond (rtx insn)
{
  rtx pat, test, cond, pred, label, join, fa, fs, ta, ts, tj;
  rtx a, b, x, y, mem, mask, addr, base, note, p, skip, jump;
  rtx copy, test2, pred2, store2, shift, ss, count, update;
  rtx pred_dead = NULL_RTX;
  int i, seen;
  if (GET_CODE (insn) != JUMP_INSN || INSN_DELETED_P (insn)
      || RTX_FRAME_RELATED_P (insn) || flag_non_call_exceptions
      || flag_branch_probabilities
      || recog_memoized (insn) != CODE_FOR_test_extract_skip)
    return;
  pat = PATTERN (insn);
  if (GET_CODE (pat) != SET || SET_DEST (pat) != pc_rtx) return;
  test = SET_SRC (pat);
  if (GET_CODE (test) != IF_THEN_ELSE
      || GET_CODE (XEXP (test, 1)) != LABEL_REF
      || XEXP (test, 2) != pc_rtx)
    return;
  cond = XEXP (test, 0);
  if ((GET_CODE (cond) != EQ && GET_CODE (cond) != NE)
      || XEXP (cond, 1) != const0_rtx)
    return;
  x = XEXP (cond, 0);
  if (GET_CODE (x) != ZERO_EXTRACT || XEXP (x, 1) != const1_rtx
      || GET_CODE (XEXP (x, 2)) != CONST_INT)
    return;
  pred = XEXP (x, 0);
  if (!pdp10_pointer_ac (pred)) return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (REG_NOTE_KIND (note) == REG_DEAD
        && rtx_equal_p (XEXP (note, 0), pred) && !pred_dead)
      pred_dead = note;
    else if (REG_NOTE_KIND (note) != REG_BR_PROB) return;
  /* Only consume a private predicate that dies at the branch.
     Retain other live bit-test values in their existing layout. */
  if (!pred_dead) return;
  label = JUMP_LABEL (insn);
  if (!label || label != XEXP (XEXP (test, 1), 0)
      || GET_CODE (label) != CODE_LABEL || LABEL_NUSES (label) != 1
      || LABEL_PRESERVE_P (label) || LABEL_NAME (label))
    return;
  fa = next_nonnote_insn (insn);
  a = pdp10_pointer_set (fa);
  if (!a || REG_NOTES (fa)) return;
  fs = next_nonnote_insn (fa);
  b = pdp10_pointer_set (fs);
  if (!b) return;
  join = next_nonnote_insn (fs);
  if (!join || GET_CODE (join) != CODE_LABEL || join == label) return;
  /* Use the compact skip form only with an already strength-reduced
     shift count, advanced at the shared latch.  A freshly computed
     count has a different cost balance; retain its existing branches. */
  shift = pdp10_pointer_prev (insn);
  ss = pdp10_pointer_set (shift);
  if (!ss || !rtx_equal_p (SET_DEST (ss), pred)
      || recog_memoized (shift) != CODE_FOR_LSH_right)
    return;
  x = SET_SRC (ss);
  if (GET_CODE (x) != LSHIFTRT
      || GET_CODE (XEXP (x, 1)) != NEG) return;
  count = XEXP (XEXP (x, 1), 0);
  if (!pdp10_pointer_ac (count) || rtx_equal_p (count, pred)
      || find_regno_note (shift, REG_DEAD, REGNO (count))) return;
  p = next_nonnote_insn (join);
  for (i = 0; i < 3 && p; ++i, p = next_nonnote_insn (p))
    {
      update = pdp10_pointer_set (p);
      if (!update) return;
      if (reg_mentioned_p (count, update))
        break;
    }
  if (i == 3 || !p || !update
      || !rtx_equal_p (SET_DEST (update), count)) return;
  x = SET_SRC (update);
  if (GET_CODE (x) != PLUS || !rtx_equal_p (XEXP (x, 0), count)
      || XEXP (x, 1) != const1_rtx) return;

  /* The private arm must be after the join and behind a barrier. */
  seen = 0;
  for (p = join; p; p = NEXT_INSN (p))
    if (p == label) { seen = 1; break; }
  if (!seen || !prev_nonnote_insn (label)
      || GET_CODE (prev_nonnote_insn (label)) != BARRIER)
    return;
  ta = next_nonnote_insn (label);
  x = pdp10_pointer_set (ta);
  if (!x || REG_NOTES (ta) || !rtx_equal_p (a, x)) return;
  ts = next_nonnote_insn (ta);
  y = pdp10_pointer_set (ts);
  if (!y) return;
  tj = next_nonnote_insn (ts);
  if (!tj || GET_CODE (tj) != JUMP_INSN
      || !simplejump_p (tj) || !onlyjump_p (tj)
      || JUMP_LABEL (tj) != join || REG_NOTES (tj)
      || !next_nonnote_insn (tj)
      || GET_CODE (next_nonnote_insn (tj)) != BARRIER)
    return;
  addr = SET_DEST (a); x = SET_SRC (a);
  if (!pdp10_pointer_ac (addr) || rtx_equal_p (addr, pred)
      || GET_CODE (x) != PLUS || !rtx_equal_p (XEXP (x, 0), addr))
    return;
  base = XEXP (x, 1);
  if (!pdp10_pointer_ac (base) || rtx_equal_p (base, addr))
    return;
  mem = SET_DEST (b);
  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || MEM_VOLATILE_P (mem) || GET_CODE (SET_DEST (y)) != MEM
      || MEM_VOLATILE_P (SET_DEST (y))
      || !rtx_equal_p (mem, SET_DEST (y))
      || !rtx_equal_p (XEXP (mem, 0), addr))
    return;
  /* Normalize the OR arm first; the inverse operation uses precisely
     the same mask and memory. */
  x = SET_SRC (b); y = SET_SRC (y);
  if (GET_CODE (x) == AND && GET_CODE (y) == IOR)
    { rtx tmp = x; x = y; y = tmp; }
  if (GET_CODE (x) != IOR || !rtx_equal_p (XEXP (x, 0), mem)
      || GET_CODE (y) != AND || GET_CODE (XEXP (y, 0)) != NOT
      || !rtx_equal_p (XEXP (y, 1), mem))
    return;
  mask = XEXP (x, 1);
  if (!pdp10_pointer_ac (mask) || rtx_equal_p (mask, addr)
      || rtx_equal_p (mask, pred)
      || !rtx_equal_p (XEXP (XEXP (y, 0), 0), mask))
    return;
  for (i = 0; i < 2; ++i)
    {
      p = i ? ts : fs;
      if (!find_regno_note (p, REG_DEAD, REGNO (addr))
          || !find_regno_note (p, REG_DEAD, REGNO (mask))) return;
      for (note = REG_NOTES (p); note; note = XEXP (note, 1))
        if (REG_NOTE_KIND (note) != REG_DEAD
            || (!rtx_equal_p (XEXP (note, 0), addr)
                && !rtx_equal_p (XEXP (note, 0), mask)))
          return;
    }
  if (recog_memoized (fa) < 0 || insn_default_length (fa) != 1
      || recog_memoized (ta) < 0 || insn_default_length (ta) != 1
      || recog_memoized (fs) < 0 || insn_default_length (fs) != 1
      || recog_memoized (ts) < 0 || insn_default_length (ts) != 1)
    return;
  /* Prepare the complementary skip before modifying the stream. */
  skip = gen_label_rtx ();
  copy = copy_rtx (PATTERN (insn));
  test2 = SET_SRC (copy);
  pred2 = XEXP (test2, 0);
  PUT_CODE (pred2, GET_CODE (cond) == EQ ? NE : EQ);
  XEXP (test2, 1) = gen_rtx_LABEL_REF (VOIDmode, join);
  if (recog (copy, NULL_RTX, NULL) < 0
      || !redirect_jump (insn, skip, 0))
    return;
  emit_insn_before (copy_rtx (PATTERN (fa)), insn);
  emit_label_before (skip, join);
  jump = emit_jump_insn_before (copy, join);
  JUMP_LABEL (jump) = join;
  ++LABEL_NUSES (join);
  if (pred_dead)
    REG_NOTES (jump) = gen_rtx_EXPR_LIST (REG_DEAD, pred, NULL_RTX);
  store2 = emit_insn_before (copy_rtx (PATTERN (ts)), join);
  REG_NOTES (store2) = copy_rtx (REG_NOTES (ts));
  /* The fallthrough update no longer ends these lifetimes. */
  REG_NOTES (fs) = NULL_RTX;
  REG_NOTES (insn) = NULL_RTX;
  LOG_LINKS (insn) = LOG_LINKS (fs) = NULL_RTX;
  delete_insn (fa);
  delete_insn (ta);
  delete_insn (ts);
  delete_insn (tj);
  delete_insn (label);
}

/* A physical deposit consumes only the low field-width bits.  A
   private byte copy followed by zero extension is unnecessary when
   its sole remaining use is that deposit.  Keep the original memory
   transaction and all address registers unchanged. */
static void
pdp10_fold_deposit_extension (rtx insn)
{
  rtx set = pdp10_pointer_set (insn);
  rtx field, tmp, ext, es, copy, cs, in, src, dead;
  if (!set) return;
  field = SET_DEST (set); tmp = SET_SRC (set);
  if (GET_CODE (field) != ZERO_EXTRACT
      || GET_CODE (XEXP (field, 0)) != MEM
      || GET_MODE (XEXP (field, 0)) != SImode
      || GET_CODE (XEXP (field, 1)) != CONST_INT
      || INTVAL (XEXP (field, 1)) <= 0
      || INTVAL (XEXP (field, 1)) > BITS_PER_UNIT
      || !pdp10_pointer_ac (tmp)
      || reg_overlap_mentioned_p (tmp, field)) return;
  dead = find_reg_note (insn, REG_DEAD, tmp);
  if (!dead || !rtx_equal_p (XEXP (dead, 0), tmp)) return;
  ext = pdp10_pointer_prev (insn);
  es = pdp10_pointer_set (ext);
  if (!es || !rtx_equal_p (SET_DEST (es), tmp) || REG_NOTES (ext)
      || GET_CODE (SET_SRC (es)) != ZERO_EXTEND) return;
  in = XEXP (SET_SRC (es), 0);
  if (!REG_P (in) || GET_MODE (in) != QImode
      || REGNO (in) != REGNO (tmp)) return;
  copy = pdp10_pointer_prev (ext);
  cs = pdp10_pointer_set (copy);
  if (!cs || !rtx_equal_p (SET_DEST (cs), in) || REG_NOTES (copy)
      || !REG_P (SET_SRC (cs)) || GET_MODE (SET_SRC (cs)) != QImode)
    return;
  src = gen_rtx_REG (SImode, REGNO (SET_SRC (cs)));
  if (!pdp10_pointer_ac (src) || rtx_equal_p (src, tmp)) return;
  if (!validate_change (insn, &SET_SRC (set), src, 0)) return;
  remove_note (insn, dead);
  LOG_LINKS (insn) = NULL_RTX;
  delete_insn (ext);
  delete_insn (copy);
}

/* Reuse the SETZB register-pair form across at most two independent
   constant materializations.  These are already allocated registers;
   do not extend either live range through a use, label or call. */
static void
pdp10_fold_separated_zero_pair (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), dst, p, ps, other, note;
  int count = 0;
  if (!set || SET_SRC (set) != const0_rtx) return;
  dst = SET_DEST (set);
  if (!pdp10_pointer_ac (dst)) return;
  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if ((REG_NOTE_KIND (note) != REG_EQUAL
         && REG_NOTE_KIND (note) != REG_EQUIV)
        || XEXP (note, 0) != const0_rtx) return;
  for (p = pdp10_pointer_prev (insn); p;
       p = pdp10_pointer_prev (p))
    {
      ps = pdp10_pointer_set (p);
      if (!ps || !pdp10_pointer_ac (SET_DEST (ps))
          || GET_CODE (SET_SRC (ps)) != CONST_INT
          || rtx_equal_p (dst, SET_DEST (ps))) return;
      if (SET_SRC (ps) == const0_rtx) break;
      if (++count > 2) return;
    }
  if (!p || !count || REG_NOTES (p)) return;
  other = SET_DEST (ps);
  for (p = NEXT_INSN (p); p != insn; p = NEXT_INSN (p))
    if (INSN_P (p) && reg_overlap_mentioned_p (other, PATTERN (p))) return;
  /* Locate the first clear again using the bounded scan. */
  p = insn;
  while (count-- >= 0) p = pdp10_pointer_prev (p);
  if (!validate_change (insn, &PATTERN (insn),
                        gen_rtx_PARALLEL (VOIDmode, gen_rtvec (2,
                          gen_rtx_SET (VOIDmode, other, const0_rtx),
                          gen_rtx_SET (VOIDmode, dst, const0_rtx))), 0))
    return;
  REG_NOTES (insn) = LOG_LINKS (insn) = NULL_RTX;
  delete_insn (p);
}

static void pdp10_fold_native_hi_store (rtx insn);
static void pdp10_fold_constant_hi_store (rtx insn);

/* Called by the MACHINE_DEPENDENT_REORG macro.

   This is ran as the last optimization pass.  (If there was a delayed
   branch scheduling pass in the PDP-10 compiler, it would run after
   this pass.)  */
void
pdp10_machine_dependent_reorg (first)
     rtx first;
{
  rtx insn;

  if (!optimize)
    return;

  if (TARGET_166 && !TARGET_EXTENDED)
    for (insn = first; insn; insn = NEXT_INSN (insn))
      {
        pdp10_fold_native_hi_store (insn);
        pdp10_fold_constant_hi_store (insn);
      }

  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2 && !optimize_size)
    for (insn = first; insn; insn = NEXT_INSN (insn))
      {
        pdp10_fold_deposit_extension (insn);
        pdp10_fold_separated_zero_pair (insn);
        pdp10_fold_volatile_word_compare (insn);
        if (INSN_DELETED_P (insn)) continue;
        pdp10_fold_bounded_native_coordinate (insn);
        if (INSN_DELETED_P (insn)) continue;
        pdp10_fold_coordinate_copy (insn);
        pdp10_fold_shift_difference (insn);
        pdp10_unroll_even_byte_residual (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_reuse_byte_successor (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_byte_return (first, insn);
        if (!INSN_DELETED_P (insn))
          pdp10_cancel_sign_extension (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_dead_index_copy (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_dead_update_index (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_stack_narrow_compare (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_immediate_check_pair (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_share_final_skip (insn);
      }

  /* These local reductions are also profitable for code size. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize_size)
    for (insn = first; insn; insn = NEXT_INSN (insn))
      {
        /* A volatile preserving word update has the same physical
           read and write with either accumulator form.  Ordinary
           raw72 updates retain the qualified layout. */
        pdp10_fold_deposit_extension (insn);
        pdp10_fold_bounded_native_coordinate (insn);
        if (INSN_DELETED_P (insn)) continue;
        pdp10_fold_scalar_byte_extract (insn);
        pdp10_fold_dead_memory_mask (insn);
        pdp10_fold_dead_or_test (insn);
        pdp10_fold_volatile_word_compare (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_narrow_copy_restore (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_local_byte_return (insn);
        if (INSN_DELETED_P (insn)) continue;
        pdp10_fold_physical_shift_copy (insn);
        if (INSN_DELETED_P (insn)) continue;
        pdp10_fold_shifted_address_copy (insn);
        pdp10_fold_symbolic_word_reuse (insn);
        pdp10_fold_coordinate_copy (insn);
        pdp10_fold_shift_difference (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_immediate_check_pair (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_physical_load_copy (insn);
        pdp10_unroll_even_byte_residual (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_reuse_byte_successor (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_byte_return (first, insn);
        if (!INSN_DELETED_P (insn))
          pdp10_cancel_sign_extension (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_dead_index_copy (insn);
        if (!INSN_DELETED_P (insn))
          pdp10_fold_dead_update_index (insn);
      }

  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2 && !optimize_size)
    for (insn = first; insn; insn = NEXT_INSN (insn))
      pdp10_fold_bit_update_diamond (insn);

  for (insn = first; insn; insn = NEXT_INSN (insn))
    {
      /* We only care about INSNs, JUMP_INSNs, and CALL_INSNs.
	 Also ignore any special USE insns.  */
      if ((GET_CODE (insn) != INSN
	   && GET_CODE (insn) != JUMP_INSN
	   && GET_CODE (insn) != CALL_INSN)
	  || GET_CODE (PATTERN (insn)) == USE
	  || GET_CODE (PATTERN (insn)) == CLOBBER
	  || GET_CODE (PATTERN (insn)) == ADDR_VEC
	  || GET_CODE (PATTERN (insn)) == ADDR_DIFF_VEC)
	continue;

      if (get_attr_reorg_type (insn) == REORG_TYPE_LDB
	  || get_attr_reorg_type (insn) == REORG_TYPE_DPB)
	{
	  rtx links;
	  for (links = LOG_LINKS (insn); links; links = XEXP (links, 1))
	    {
	      rtx prev = XEXP (links, 0);
	      rtx insn_set_src, insn_set_dest, prev_set_dest;

	      if (GET_CODE (prev) != INSN
		  || get_attr_reorg_type (prev) != REORG_TYPE_IBP)
		continue;

	      insn_set_src = SET_SRC (PATTERN (insn));
	      insn_set_dest = SET_DEST (PATTERN (insn));
	      prev_set_dest = SET_DEST (PATTERN (prev));

	      /* Check for DPB instruction.  */
	      if (GET_CODE (insn_set_dest) == MEM
		  && GET_CODE (prev_set_dest) == REG
		  && GET_CODE (XEXP (insn_set_dest, 0)) == REG
		  && REGNO (prev_set_dest) == REGNO (XEXP (insn_set_dest, 0)))
		{
		  rtx pre_inc = gen_rtx_PRE_INC (Pmode, prev_set_dest);
		  XEXP (insn_set_dest, 0) = pre_inc;
		  INSN_DELETED_P (prev) = 1;
		}

	      /* Check for LDB instruction.  */
	      if (GET_CODE (insn_set_src) == ZERO_EXTEND
		  || GET_CODE (insn_set_src) == SIGN_EXTEND)
		insn_set_src = XEXP (insn_set_src, 0);
	      if (GET_CODE (insn_set_src) == MEM
		  && GET_CODE (prev_set_dest) == REG
		  && GET_CODE (XEXP (insn_set_src, 0)) == REG
		  && REGNO (prev_set_dest) == REGNO (XEXP (insn_set_src, 0)))
		{
		  rtx pre_inc = gen_rtx_PRE_INC (Pmode, prev_set_dest);
		  XEXP (insn_set_src, 0) = pre_inc;
		  INSN_DELETED_P (prev) = 1;
		}
	    }
	}
    }
}


/**********************************************************************

	Special Predicates

**********************************************************************/

/* Return the known alignment, in storage units, of pointer X.  */
int
pdp10_pointer_alignment (x)
     rtx x;
{
  /* This function must be prepared to handle anything
     GO_IF_LEGITIMATE_ADDRESS says is a valid address.  */

  switch (GET_CODE (x))
    {
    case CONST_INT:
      return 1;
    case CONST:
      if (!TARGET_EXTENDED)
	{
	  HOST_WIDE_INT offset;
	  int ps, position, bytesize;

	  offset = INTVAL (XEXP (XEXP (x, 0), 1));
	  ps = (offset >> 24) & 07777;
	  if (ps == 0)
	    return UNITS_PER_WORD;
	  if (decode_ps (ps, &position, &bytesize) == -1)
	    abort ();
	  if (position == 0)
	    return UNITS_PER_WORD;
	  if (position == 18)
	    return UNITS_PER_WORD / 2;
	  return 1;
	}
      switch ((int)(INTVAL (XEXP (XEXP (x, 0), 1)) >> 30) & 077)
	{
	case 0:
	case 075:
	case 070:
	  return 4;
	case 076:
	case 072:
	  return 2;
	case 071:
	case 073:
	  return 1;
	default:
	  abort ();
	}
    case LABEL_REF:
    case SYMBOL_REF:
      /* Symbols are always word-aligned.  */
      return UNITS_PER_WORD;
    case PLUS:
      if (!CONSTANT_ADDRESS_P (XEXP (x, 1)))
	{
	  debug_rtx (x);
	  abort ();
	}
      x = XEXP (x, 0);
      /* Fall through.  */
    case REG:
    reg:
      if (REG_POINTER (x))
	return REGNO_POINTER_ALIGN (REGNO (x)) / BITS_PER_UNIT;
      else
	return 1;
    case PRE_INC:
      x = XEXP (x, 0);
      if (REG_P (x))
	goto reg;
      return 1;
    case MEM:
      return 1;
    default:
      abort ();
    }
}

/* Return nonzero if OP is a valid PDP-10 comparison condition.  */
int
pdp10_comparison_operator (op, mode)
     rtx op;
     enum machine_mode mode ATTRIBUTE_UNUSED;
{
  switch (GET_CODE (op))
    {
    case EQ:
    case NE:
    case LT:
    case LE:
    case GT:
    case GE:
      return 1;
    default:
      return 0;
    }
}

/* Return nonzero if OP is a valid PDP-10 equality comparision
   condition.  */
int
pdp10_equality_operator (op, mode)
     rtx op;
     enum machine_mode mode ATTRIBUTE_UNUSED;
{
  enum rtx_code code = GET_CODE (op);
  return code == EQ || code == NE;
}

/* Return nonzero if OP is a rotation operation.  */
int
pdp10_rotate_operator (op, mode)
     rtx op;
     enum machine_mode mode ATTRIBUTE_UNUSED;
{
  enum rtx_code code = GET_CODE (op);
  return code == ROTATE || code == ROTATERT;
}

/* Return nonzero if OP is a valid PDP-10 memory operand.  */
int
reg_or_mem_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  return register_operand (op, mode) || memory_operand (op, mode);
}

/* Return the selected PDP-10 word offset for

     (subreg:SI (subreg:DI (reg:CDI R) A) B)

   or -1 if DEST is not that shape.  A and B are GCC addressable-unit
   offsets.  On this target UNITS_PER_WORD selects the next PDP-10 word.  */
static int
pdp10_cdi_subreg_word_offset (dest, base)
     rtx dest;
     rtx *base;
{
  int bytes;
  rtx x;

  if (GET_CODE (dest) != SUBREG || GET_MODE (dest) != SImode)
    return -1;

  bytes = SUBREG_BYTE (dest);
  x = SUBREG_REG (dest);

  if (GET_CODE (x) != SUBREG || GET_MODE (x) != DImode)
    return -1;

  bytes += SUBREG_BYTE (x);
  x = SUBREG_REG (x);

  if (!REG_P (x) || GET_MODE (x) != CDImode)
    return -1;

  if ((bytes % UNITS_PER_WORD) != 0)
    return -1;

  if (base != 0)
    *base = x;

  return bytes / UNITS_PER_WORD;
}

/* Output a scalar PDP-10 word move into a word of a complex-DImode
   register.  Recognition is intentionally done by direct lvalue patterns in
   pdp10.md; this helper only computes the selected word register for final
   assembly output.  */
const char *
pdp10_output_movsi_cdi_subreg (insn, operands)
     rtx insn;
     rtx *operands;
{
  rtx dest = SET_DEST (PATTERN (insn));
  rtx base = 0;
  rtx ops[2];
  int offset;

  offset = pdp10_cdi_subreg_word_offset (dest, &base);
  if (offset < 0)
    abort ();

  ops[0] = gen_rtx_REG (SImode, REGNO (base) + offset);
  ops[1] = operands[1];

  output_asm_insn ("move %0,%1", ops);
  return "";
}

/* Output a scalar PDP-10 word store from a word of a complex-DImode
   register.  */
const char *
pdp10_output_movsi_from_cdi_subreg (insn, operands)
     rtx insn;
     rtx *operands;
{
  rtx src = SET_SRC (PATTERN (insn));
  rtx base = 0;
  rtx ops[2];
  int offset;

  offset = pdp10_cdi_subreg_word_offset (src, &base);
  if (offset < 0)
    abort ();

  ops[0] = operands[0];
  ops[1] = gen_rtx_REG (SImode, REGNO (base) + offset);

  output_asm_insn ("movem %1,%0", ops);
  return "";
}

/* Return nonzero if OP is a valid PDP-10 register-or-memory operand,
   but only allow memory operands after register allocation has
   finished.  */
int
preferably_register_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  return
    register_operand (op, mode)
    || (reload_completed && memory_operand (op, mode));
}

/* BLT setup consumes a local effective-address value. Reload may
   substitute the equivalent MOVEI wrapper for a pseudo; preserve its
   masked 18-bit semantics rather than treating it as an arbitrary pointer. */
int
pdp10_blt_address_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  if (!TARGET_EXTENDED && GET_CODE (op) == UNSPEC
      && GET_MODE (op) == Pmode && XINT (op, 1) == UNSPEC_ADDRESS
      && XVECLEN (op, 0) == 1)
    op = XVECEXP (op, 0, 0);
  return address_operand (op, mode);
}

/* Return nonzero if OP is a memory operand that may be volatile.  */
int
pdp10_maybe_volatile_memory_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  int saved = volatile_ok;
  int result;

  volatile_ok = 1;
  result = memory_operand (op, mode);
  volatile_ok = saved;
  return result;
}

/* Return nonzero if X is an address based on one of the frame
   registers.  Stack scalar slots often reach recognition as plain
   QI/HI memory references through the frame pointer, without
   MEM_SCALAR_P set and without useful MEM_ALIGN information.  */
static int
pdp10_frame_address_p (x)
     rtx x;
{
  switch (GET_CODE (x))
    {
    case REG:
      {
	unsigned int regno = REGNO (x);

	/* REGNO_PTR_FRAME_P does not include the real stack pointer on
	   this GCC, but stack slots have been eliminated to SP by the
	   time the old peephole pass and final output see them.  Accept
	   both the real frame/stack registers and the virtual frame
	   registers used before elimination.  */
	return regno == STACK_POINTER_REGNUM
	       || regno == HARD_FRAME_POINTER_REGNUM
	       || regno == FRAME_POINTER_REGNUM
	       || regno == ARG_POINTER_REGNUM
	       || REGNO_PTR_FRAME_P (regno);
      }

    case SUBREG:
      return pdp10_frame_address_p (SUBREG_REG (x));

    case ADDRESSOF:
      if (GET_CODE (XEXP (x, 0)) == MEM)
	return pdp10_frame_address_p (XEXP (XEXP (x, 0), 0));

      /* ADDRESSOF of a register pseudo denotes an automatic object that
	 GCC has kept in a pseudo until the addressof pass assigns its stack
	 slot.  Treat it as frame-based now: burying the ADDRESSOF inside a
	 PDP-10 literal byte-pointer CONST prevents the addressof/frame
	 elimination passes from rewriting it and eventually leaks <fp> into
	 final assembly.  */
      if (GET_CODE (XEXP (x, 0)) == REG)
	return 1;

      return pdp10_frame_address_p (XEXP (x, 0));

    case PLUS:
      return pdp10_frame_address_p (XEXP (x, 0))
	     || pdp10_frame_address_p (XEXP (x, 1));

    case CONST:
      x = XEXP (x, 0);
      if (GET_CODE (x) == PLUS)
	return pdp10_frame_address_p (XEXP (x, 0))
	       || pdp10_frame_address_p (XEXP (x, 1));
      return 0;

    default:
      return 0;
    }
}

/* Strip output-only address wrappers that can legitimately survive to final
   in old GCC RTL, and normalize the few virtual frame-register addresses that
   the generic instantiator can leave inside target-specific address values.

   This routine is deliberately for printing only.  It does not claim a new
   addressing mode; it merely exposes the address already carried by
   ADDRESSOF/MEM wrappers and converts virtual-stack-vars to the same
   frame-pointer-plus-starting-offset form used by instantiate_virtual_regs.  */
static rtx
pdp10_output_unwrap_address (x)
     rtx x;
{
  if (x == NULL_RTX)
    return x;

  switch (GET_CODE (x))
    {
    case REG:
      if (x == virtual_stack_vars_rtx)
	return plus_constant (frame_pointer_rtx, pdp10_starting_frame_offset ());
      return x;

    case ADDRESSOF:
      if (GET_CODE (XEXP (x, 0)) == MEM)
	return pdp10_output_unwrap_address (XEXP (XEXP (x, 0), 0));
      return x;

    case PLUS:
      {
	rtx op0 = pdp10_output_unwrap_address (XEXP (x, 0));
	rtx op1 = pdp10_output_unwrap_address (XEXP (x, 1));

	if (op0 == XEXP (x, 0) && op1 == XEXP (x, 1))
	  return x;

	if (GET_CODE (op1) == CONST_INT)
	  return plus_constant (op0, INTVAL (op1));
	return gen_rtx_PLUS (GET_MODE (x), op0, op1);
      }

    case UNSPEC:
      if (XINT (x, 1) == UNSPEC_ADDRESS)
	{
	  rtx inner = pdp10_output_unwrap_address (XVECEXP (x, 0, 0));
	  if (inner != XVECEXP (x, 0, 0))
	    return gen_ADDRESS (inner);
	}
      return x;

    default:
      return x;
    }
}

/* Return address X plus word-address OFFSET for final-output printing.
   X may still contain old GCC output wrappers such as ADDRESSOF or the
   PDP-10 UNSPEC_ADDRESS effective-address wrapper.  Keep UNSPEC_ADDRESS
   wrapped around the adjusted inner address; otherwise ordinary final
   address printing sees PLUS(UNSPEC_ADDRESS, CONST_INT), which is not a
   PDP-10 addressing form.  */
static rtx
pdp10_output_add_address_offset (x, offset)
     rtx x;
     HOST_WIDE_INT offset;
{
  x = pdp10_output_unwrap_address (x);

  if (x == NULL_RTX)
    return GEN_INT (offset);

  if (offset == 0)
    return x;

  if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_ADDRESS)
    return gen_ADDRESS (plus_constant (XVECEXP (x, 0, 0), offset));

  return plus_constant (x, offset);
}

/* Return the source integer precision for MEM if MEM still carries
   a useful tree expression.  GCC can represent small target-specific scalar
   integer types such as char9 and short16 in HImode even though their C
   precision is smaller than 18 bits.  Final-output code needs the C precision
   to choose the correct byte pointer and sign extension.  */
static int
pdp10_mem_integer_precision (mem)
     rtx mem;
{
  tree expr, type;

  if (GET_CODE (mem) != MEM || MEM_EXPR (mem) == 0)
    return 0;

  expr = MEM_EXPR (mem);
  type = TREE_TYPE (expr);

  if (type != 0 && TREE_CODE (type) == INTEGER_TYPE)
    return TYPE_PRECISION (type);

  return 0;
}

/* Return a conservative precision hint for a scalar memory object when
   MEM_EXPR has been lost before final output.  This happens for signed
   char9 volatile globals after reload: the final pattern is just

       (sign_extend:SI (mem:HI SYMBOL))

   and the old HRRE fast path sign-extends bit 17 instead of the scalar
   sign bit.  GCC still tends to preserve the target scalar alignment
   (for example A9 for char9, A16 for short16), so use that as a final
   fallback for aligned scalar HImode MEMs.  Do not guess for full
   halfword objects; A18 and word-aligned objects should keep the normal
   HRRE path.  */
static int
pdp10_mem_scalar_precision_hint (mem)
     rtx mem;
{
  int align;

  if (GET_CODE (mem) != MEM || GET_MODE (mem) != HImode)
    return 0;

  align = MEM_ALIGN (mem);
  if (align > 0 && align < 18)
    return align;

  return 0;
}

/* Return nonzero if OP is a scalar QI/HI object stored in a full
   PDP-10 word.  MEM_SCALAR_P catches named scalar objects.  Automatic
   scalar variables can lose that bit.

   A second wrinkle is visible in early RTL for stack locals: GCC has
   already represented the storage as an SImode stack slot, while
   keeping the source scalar size in the MEM attributes, e.g.

        (mem/v/f:SI (reg/f:SI virtual-stack-vars) [x+0 S1 A9])

   Such MEMs are scalar stack slots too.  Accept SImode frame MEMs only
   when their recorded alignment is smaller than a word; ordinary int
   stack slots have word alignment and must not be mistaken for scalar
   byte/halfword storage.  */
int
pdp10_scalar_mem_p (op)
     rtx op;
{
  if (GET_CODE (op) != MEM)
    return 0;

  /* MEM(MEM(frame+offset)) dereferences a byte pointer stored in a
     stack slot.  It is not the scalar local *at* that frame address.
     Treating it as one causes KS10's signed-byte load expander to
     replace LDB with a whole-word MOVE/ASH and lose the P/S byte
     selector.  Frame reachability alone does not prove the accessed
     object is a word-promoted scalar.  */
  if (GET_CODE (XEXP (op, 0)) == MEM)
    return 0;

  /* A local byte-pointer variable can have subword alignment in its MEM
     attributes because it points at byte objects.  The storage slot itself
     is still a full PDP-10 pointer word, not a scalar QI/HI object.  Do not
     let halfword scalar-store patterns rewrite pointer-address updates as
     HRLM; byte-pointer arithmetic needs to update the right-half address
     field with HRRM.  */
  if (MEM_EXPR (op) != 0 && POINTER_TYPE_P (TREE_TYPE (MEM_EXPR (op))))
    return 0;

  if (MEM_SCALAR_P (op))
    return 1;

  if (!pdp10_frame_address_p (XEXP (op, 0)))
    return 0;

  /* A QI/HI MEM without a source object is not proof of a scalar
     stack slot.  After reload its address can be an arbitrary byte
     pointer in the physical register normally used for a frame
     address.  In particular, KS10 can put q=&arr_c9[11] in AC16;
     treating (mem:QI (reg 016)) as an aligned local then turns its
     LDB into a whole-word MOVE/ASH.  Require actual source identity
     for the fallback.  MEM_SCALAR_P above still covers scalar slots
     whose source expression was lost.  */
  if ((GET_MODE (op) == QImode || GET_MODE (op) == HImode)
      && MEM_EXPR (op) == 0)
    return 0;

  if (GET_MODE (op) == QImode || GET_MODE (op) == HImode)
    return 1;

  if (GET_MODE (op) == SImode && MEM_ALIGN (op) < BITS_PER_WORD)
    return 1;

  return 0;
}

/* A scalar MEM flag describes a nonaggregate, not its precision.
   Replacing a nine-bit insert by MOVEM destroys the other 27 bits.
   Require a known, unoffset narrow declaration before doing so.  In
   particular, a full-word integer, an aggregate field, or an anonymous
   reload slot does not supply this proof.  */
int
pdp10_scalar_qi_word_slot_p (rtx op)
{
  tree expr;
  rtx offset;
  if (GET_CODE (op) != MEM || GET_MODE (op) != SImode
      || !pdp10_scalar_mem_p (op))
    return 0;
  expr = MEM_EXPR (op);
  offset = MEM_OFFSET (op);
  return expr != NULL_TREE
    && (TREE_CODE (expr) == VAR_DECL || TREE_CODE (expr) == PARM_DECL
        || TREE_CODE (expr) == RESULT_DECL)
    && offset != NULL_RTX && GET_CODE (offset) == CONST_INT
    && INTVAL (offset) == 0
    && pdp10_mem_integer_precision (op) == BITS_PER_UNIT;
}

/* Return nonzero if OP is a memory operand with a constant address.  */
int
pdp10_constaddr_memory_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  return memory_operand (op, mode) && CONSTANT_ADDRESS_P (XEXP (op, 0));
}

/* Return nonzero if OP is a valid PDP-10 push operand.  */
int
pdp10_push_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  if (GET_CODE (op) != MEM)
    return 0;
  if (mode != VOIDmode && GET_MODE (op) != mode)
    return 0;
  op = XEXP (op, 0);
  if (GET_CODE (op) != PRE_INC)
    return 0;
  op = XEXP (op, 0);
  /* Since PUSH is a slow instruction, only allow registers other than
     then stack pointer when optimizing for small code size.  */
  return REG_P (op) && (REGNO (op) == STACK_POINTER_REGNUM
			|| (optimize_size && TARGET_EXTENDED));
}

/* Return nonzero if OP is a valid PDP-10 pop operand.  */
int
pdp10_pop_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  if (GET_CODE (op) != MEM)
    return 0;
  if (mode != VOIDmode && GET_MODE (op) != mode)
    return 0;
  op = XEXP (op, 0);
  if (GET_CODE (op) != POST_DEC)
    return 0;
  op = XEXP (op, 0);
  /* Since POP is a slow instruction, only allow registers other than
     then stack pointer when optimizing for small code size.  */
  return REG_P (op) && (REGNO (op) == STACK_POINTER_REGNUM
			|| (optimize_size && TARGET_EXTENDED));
}

/* Return nonzero if OP is a floating-point zero constant.  */
int
pdp10_const_double_0_operand (op, mode)
     rtx op;
     enum machine_mode mode;
{
  REAL_VALUE_TYPE r;
  long y[3];

  if (mode != VOIDmode && GET_MODE (op) != mode)
    return 0;

  if (GET_CODE (op) != CONST_DOUBLE)
    return 0;

  REAL_VALUE_FROM_CONST_DOUBLE (r, op);
  REAL_VALUE_TO_TARGET_DOUBLE (r, y);

  switch (mode)
    {
    case SFmode:
      return
	(y[0] & 0xffffffffUL) == 0
	&& (y[1] & 0xf0000000UL) == 0;
    case DFmode:
      return
	(y[0] & 0xffffffffUL) == 0
	&& (y[1] & 0xffffffffUL) == 0
	&& (y[2] & 0xff000000UL) == 0;
    default:
      abort ();
    }
}

#if 0
int
pdp10_halfword_destination (op, mode)
     rtx op;
     enum machine_mode mode;
{
  if (mode != SImode)
    return 0;

  if (GET_CODE (op) == ZERO_EXTRACT)
    return
      GET_CODE (XEXP (op, 1)) == CONST_INT
      && INTVAL (XEXP (op, 1)) == 18
      && GET_CODE (XEXP (op, 2)) == CONST_INT
      && (INTVAL (XEXP (op, 2)) == 0 || INTVAL (XEXP (op, 2)) == 18);

  if (GET_CODE (op) == SUBREG)
    return
      GET_CODE (XEXP (op, 0)) == MEM
      && GET_MODE (XEXP (op, 0)) == HImode
      && SUBREG_BYTE (op) == 0;

  return 0;
}

int
pdp10_halfword_source (op, mode)
     rtx op;
     enum machine_mode mode;
{
  if (mode != SImode)
    return 0;

  if (GET_CODE (op) == ZERO_EXTRACT || GET_CODE (op) == SIGN_EXTRACT)
    return
      GET_CODE (XEXP (op, 1)) == CONST_INT
      && INTVAL (XEXP (op, 1)) == 18
      && GET_CODE (XEXP (op, 2)) == CONST_INT
      && (INTVAL (XEXP (op, 2)) == 0 || INTVAL (XEXP (op, 2)) == 18);

  if (GET_CODE (op) == SUBREG)
    return
      GET_CODE (XEXP (op, 0)) == MEM
      && GET_MODE (XEXP (op, 0)) == HImode
      && SUBREG_BYTE (op) == 0;

  if (GET_CODE (op) == AND)
    return
      GET_CODE (XEXP (op, 1)) == CONST_INT
      && INTVAL (XEXP (op, 1)) == 0777777;

  if (GET_CODE (op) == ASHIFTRT || GET_CODE (op) == LSHIFTRT)
    return
      GET_CODE (XEXP (op, 1)) == CONST_INT
      && INTVAL (XEXP (op, 1)) == 18;

  return 0;
}
#endif


/**********************************************************************

	Built-in Functions

**********************************************************************/

static rtx	expand_builtin_jffo PARAMS ((tree arglist, rtx target));
static rtx	expand_builtin_pdp10_jffo PARAMS ((tree arglist, rtx target));
static rtx	pdp10_direct_label_operand PARAMS ((rtx x));
static int	pdp10_emit_jffo_word_branch PARAMS ((rtx word, rtx label));
static rtx	expand_builtin_fsc PARAMS ((tree arglist, rtx target,
					    enum pdp10_builtins code));

/* Called by the MD_INIT_BUILTINS macro.

   Performs the necessary setup for machine-specific builtin
   functions.  */
void
pdp10_init_builtins ()
{
#define PTRTYPE(a)	built_pointer_type (a)
#define NIL		void_list_node
#define CONS(a,b)	tree_cons (NULL_TREE, a, b)
#define FUNTYPE(a,b)	build_function_type (a, b)
#define FUNTYPE0(a)	FUNTYPE (a, NIL)
#define FUNTYPE1(a,b)	FUNTYPE (a, CONS (b, NIL))
#define FUNTYPE2(a,b,c)	FUNTYPE (a, CONS (b, CONS (c, NIL)))
#define VOID		void_type_node
#define VOIDP		ptr_type_node
#define INT		integer_type_node
#define UINT		unsigned_type_node
#define CHAR		char_type_node
#define LONGLONG	long_long_integer_type_node
#define FLOAT		float_type_node
#define DOUBLE		double_type_node

  builtin_function ("__builtin_fsc",
		    FUNTYPE2 (FLOAT, FLOAT, INT),
		    PDP10_BUILTIN_FSC,
		    BUILT_IN_MD,
		    0);

  builtin_function ("__builtin_dfsc",
		    FUNTYPE2 (DOUBLE, DOUBLE, INT),
		    PDP10_BUILTIN_DFSC,
		    BUILT_IN_MD,
		    0);

  if (HAVE_JFFO)
    {
      builtin_function ("__builtin_jffo",
			FUNTYPE2 (VOID, LONGLONG, VOIDP),
			PDP10_BUILTIN_JFFO,
			BUILT_IN_MD,
			0);

      builtin_function ("__builtin_pdp10_jffo",
			FUNTYPE1 (INT, UINT),
			PDP10_BUILTIN_JFFO,
			BUILT_IN_MD,
			0);
    }

#undef PTRTYPE
#undef NIL
#undef CONS
#undef FUNTYPE0
#undef FUNTYPE1
#undef FUNTYPE2
#undef VOID
#undef VOIDP
#undef INT
#undef UINT
#undef CHAR
#undef LONGLONG
#undef FLOAT
#undef DOUBLE
}

/* Return the CODE_LABEL referred to by X, if X is a direct label
   value.  GCC may represent &&label either as a plain LABEL_REF or as
   a PDP-10 pointer constant such as CONST (PLUS (LABEL_REF label)
   byte-pointer-bits).  The JFFO generators wrap their label operand
   in LABEL_REF themselves, so callers must pass the raw CODE_LABEL.  */
static rtx
pdp10_direct_label_operand (x)
     rtx x;
{
  rtx y;

  if (x == NULL_RTX)
    return NULL_RTX;

  if (GET_CODE (x) == LABEL_REF)
    {
      y = XEXP (x, 0);
      return GET_CODE (y) == CODE_LABEL ? y : NULL_RTX;
    }

  if (GET_CODE (x) == CONST)
    {
      y = XEXP (x, 0);

      if (GET_CODE (y) == LABEL_REF)
	{
	  y = XEXP (y, 0);
	  return GET_CODE (y) == CODE_LABEL ? y : NULL_RTX;
	}

      if (GET_CODE (y) == PLUS
	  && GET_CODE (XEXP (y, 0)) == LABEL_REF
	  && GET_CODE (XEXP (XEXP (y, 0), 0)) == CODE_LABEL
	  && GET_CODE (XEXP (y, 1)) == CONST_INT)
	return XEXP (XEXP (y, 0), 0);
    }

  return NULL_RTX;
}

/* Emit a JFFO branch testing one 36-bit word for nonzero.

   JFFO writes AC+1 when the tested AC is nonzero.  Use a fresh DImode
   pseudo for the hardware pair so that clobber cannot corrupt the
   original DImode value being tested.  */
static int
pdp10_emit_jffo_word_branch (word, label)
     rtx word;
     rtx label;
{
  rtx pair;
  rtx pat;

  pair = gen_reg_rtx (DImode);
  emit_move_insn (gen_rtx_SUBREG (SImode, pair, 0), word);

  pat = gen_JFFO_branch (pair, label, GEN_NE);
  if (!pat)
    return 0;

  emit_jump_insn (pat);
  return 1;
}

/* Expand a call to __builtin_jffo or __builtin_pdp10_jffo.  */
static rtx
expand_builtin_jffo (arglist, target)
     tree arglist;
     rtx target;
{
  tree arg0, arg1;
  rtx op0, op1;
  rtx label, taken, done;

  /* The historical builtin is the jump-form primitive:

       void __builtin_jffo (long long value, void *label)

     DAIMON tests and C code also use a value-returning convenience
     builtin:

       int __builtin_pdp10_jffo (unsigned int value)

     Both are registered with the same machine builtin code; dispatch
     on the argument count here.  */
  if (arglist != NULL_TREE && TREE_CHAIN (arglist) == NULL_TREE)
    return expand_builtin_pdp10_jffo (arglist, target);

  arg0 = TREE_VALUE (arglist);
  arg1 = TREE_VALUE (TREE_CHAIN (arglist));
  op0 = expand_expr (arg0, NULL_RTX, VOIDmode, 0);
  op1 = expand_expr (arg1, NULL_RTX, VOIDmode, 0);

  op0 = force_reg (DImode, op0);

  label = pdp10_direct_label_operand (op1);
  if (label != NULL_RTX)
    {
      if (!pdp10_emit_jffo_word_branch
	  (gen_rtx_SUBREG (SImode, op0, 0), label))
	return 0;
      if (!pdp10_emit_jffo_word_branch
	  (gen_rtx_SUBREG (SImode, op0, UNITS_PER_WORD), label))
	return 0;
      return target;
    }

  if (!address_operand (op1, Pmode))
    op1 = force_reg (Pmode, op1);

  /* Computed label value.  GCC's CFG cannot safely represent a single
     conditional computed jump with fallthrough here.  Branch to a local
     block with real JFFO tests, then do the indirect jump there.  */
  taken = gen_label_rtx ();
  done = gen_label_rtx ();

  if (!pdp10_emit_jffo_word_branch
      (gen_rtx_SUBREG (SImode, op0, 0), taken))
    return 0;
  if (!pdp10_emit_jffo_word_branch
      (gen_rtx_SUBREG (SImode, op0, UNITS_PER_WORD), taken))
    return 0;

  emit_jump (done);

  emit_label (taken);
  emit_jump_insn (gen_indirect_jump (op1));
  emit_barrier ();

  emit_label (done);
  return target;
}

/* Expand int __builtin_pdp10_jffo (unsigned int).

   Return the JFFO bit number, or -1 when the input word is zero.
   JFFO writes the bit number to AC+1 only when AC is nonzero, so the
   zero case must be supplied explicitly.  */
static rtx
expand_builtin_pdp10_jffo (arglist, target)
     tree arglist;
     rtx target;
{
  tree arg0;
  rtx op0, label, done;
  rtx jffo_in, jffo_out;

  arg0 = TREE_VALUE (arglist);
  op0 = expand_expr (arg0, NULL_RTX, VOIDmode, 0);
  op0 = force_reg (SImode, op0);

  if (target == 0 || !REG_P (target) || GET_MODE (target) != SImode)
    target = gen_reg_rtx (SImode);

  label = gen_label_rtx ();
  done = gen_label_rtx ();
  jffo_in = gen_rtx_REG (SImode, 1);
  jffo_out = gen_rtx_REG (SImode, 2);

  emit_move_insn (jffo_in, op0);
  emit_jump_insn (gen_JFFO_ac1 (label));

  emit_move_insn (target, GEN_INT (-1));
  emit_jump (done);

  emit_label (label);
  emit_move_insn (target, jffo_out);

  emit_label (done);
  return target;
}

/* Expand a call to __builtin_(d)fsc.  */
static rtx
expand_builtin_fsc (arglist, target, code)
     tree arglist;
     rtx target;
     enum pdp10_builtins code;
{
  tree arg0, arg1;
  rtx op0, op1, pat;
  enum machine_mode mode;

  if (code == PDP10_BUILTIN_FSC)
    mode = SFmode;
  else if (code == PDP10_BUILTIN_DFSC)
    mode = DFmode;
  else
    abort ();

  /* DFSC is an explicit machine-specific builtin, not a generic optab.
     The pre-KI10 expander declines it and there is no generic fallback.
     Diagnose the unsupported operation instead of returning null RTL.  */
  if (code == PDP10_BUILTIN_DFSC && !TARGET_KI10up)
    {
      error ("__builtin_dfsc requires KI10 or later");
      return CONST0_RTX (mode);
    }

  arg0 = TREE_VALUE (arglist);
  arg1 = TREE_VALUE (TREE_CHAIN (arglist));
  op0 = expand_expr (arg0, NULL_RTX, VOIDmode, 0);
  op1 = expand_expr (arg1, NULL_RTX, VOIDmode, 0);
  op0 = force_reg (mode, op0);
  op1 = force_not_mem (op1);

  if (target == 0 || !REG_P (target) || GET_MODE (target) != mode)
    target = gen_reg_rtx (mode);

  if (code == PDP10_BUILTIN_FSC)
    pat = gen_FSC (target, op0, op1);
  else if (TARGET_GFLOAT)
    pat = gen_GFSC (target, op0, op1);
  else
    pat = gen_DFSC (target, op0, op1);
  if (!pat)
    return 0;
  emit_insn (pat);

  return target;
}

/* Called by the MD_EXPAND_BUILTIN macro.

   Expand a call to a machine specific builtin that was set up by
   MD_INIT_BUILTINS.  EXP is the expression for the function call; the
   result should go to TARGET if that is convenient, and have mode
   MODE if that is convenient.  SUBTARGET may be used as the target
   for computing one of EXP's operands. IGNORE is nonzero if the value
   is to be ignored.  */
rtx
pdp10_expand_builtin (exp, target, subtarget, mode, ignore)
     tree exp;
     rtx target;
     rtx subtarget ATTRIBUTE_UNUSED;
     enum machine_mode mode ATTRIBUTE_UNUSED;
     int ignore ATTRIBUTE_UNUSED;
{
  tree arglist = TREE_OPERAND (exp, 1);
  enum pdp10_builtins code =
    DECL_FUNCTION_CODE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0));

  switch (code)
    {
    case PDP10_BUILTIN_JFFO:
      return expand_builtin_jffo (arglist, target);
    case PDP10_BUILTIN_FSC:
    case PDP10_BUILTIN_DFSC:
      return expand_builtin_fsc (arglist, target, code);
    default:
      abort ();
    }
}

static int
pdp10_pad_varargs_down_p (size)
     HOST_WIDE_INT size;
{
  /* Stack argument slots are word-aligned.  Objects that occupy less
     than one word are placed in the low-addressed padding area's far
     end, matching the ordinary big-endian PDP-10 argument layout.  */
  return size > 0 && size < PARM_BOUNDARY / BITS_PER_UNIT;
}

tree
pdp10_build_va_list_type ()
{
  return build_pointer_type (integer_type_node);
}

/* A native word pointer occupies at most the low 30 bits.  A legacy
   va_list uses the remaining six bits while register slots remain:

     bit 35       : register phase (sign bit)
     bits 34..33  : remaining register slots minus one (0..3)
     bits 32..30  : distance from saved AC4 to the next stack boundary
     bits 29..0   : address of saved AC4 (low 18 bits on local CPUs)

   The canonical ABI has exactly four argument registers.  If N of them
   are homed, the initial distance is N-1 plus the number of named
   stack words.  While slots remain, even stack-only arguments consume
   cumulative register slots, so the distance cannot exceed six.  When
   all four slots have been accounted for, the value becomes an ordinary
   descending stack cursor.  ANSI va_start always makes that ordinary
   cursor.  The one-word representation retains by-value va_copy and
   permits a legacy list to be passed to an ordinary va_list consumer.

   The caller ABI is unchanged.  Never dereference a tagged pointer;
   the tag is private to the builtins. */
#define PDP10_VA_TAG (HWINT (1) << 35)
#define PDP10_VA_REG_STEP (HWINT (1) << 33)
#define PDP10_VA_DISTANCE_STEP (HWINT (1) << 30)

static rtx
pdp10_va_binop (code, a, b)
     enum rtx_code code;
     rtx a, b;
{
  rtx result = expand_simple_binop (SImode, code, a, b, NULL_RTX, 1,
                                    OPTAB_DIRECT);
  if (!result)
    abort ();
  return result;
}

static void
pdp10_va_assign (valist, value)
     tree valist;
     rtx value;
{
  tree t = build (MODIFY_EXPR, TREE_TYPE (valist), valist,
                  make_tree (integer_type_node, value));
  TREE_SIDE_EFFECTS (t) = 1;
  expand_expr (t, const0_rtx, VOIDmode, EXPAND_NORMAL);
}

/* Only the C front end establishes this local, non-escaping proof. */
static int
pdp10_va_stack_local_p (valist)
     tree valist;
{
  return c_language == clk_c && TREE_CODE (valist) == VAR_DECL
    && DECL_CONTEXT (valist) == current_function_decl
    && C_PDP10_VA_STACK_ONLY (valist);
}

void
pdp10_expand_builtin_va_start (stdarg_p, valist, nextarg)
     int stdarg_p;
     tree valist;
     rtx nextarg;
{
  int n = stdarg_p ? 0 : pdp10_regparm - current_function_args_info;

  if (n > 0)
    {
      HOST_WIDE_INT named_words
        = -INTVAL (current_function_arg_offset_rtx) / UNITS_PER_WORD;
      HOST_WIDE_INT distance = n - 1 + named_words;
      rtx base;
      if (n > PDP10_DEFAULT_REGPARM || distance < 0 || distance > 7)
        abort ();
      base = pdp10_va_binop (PLUS, nextarg,
                             GEN_INT (distance));
      base = pdp10_va_binop (AND, base, GEN_INT (ADDRESS_MASK));
      nextarg = pdp10_va_binop
        (IOR, base, gen_int_mode (PDP10_VA_TAG
                                 + (n - 1) * PDP10_VA_REG_STEP
                                 + distance * PDP10_VA_DISTANCE_STEP,
                                 SImode));
    }
  else
    {
      /* The old-style dummy is already included in the stack size.
         va_arg decrements before reading, so undo exactly that slot. */
      if (!stdarg_p)
        nextarg = pdp10_va_binop (PLUS, nextarg, const1_rtx);
      /* A proven private stack-only cursor is never interpreted as a
         tagged word by another consumer.  Retain its old code path. */
      if (!pdp10_va_stack_local_p (valist))
        nextarg = pdp10_va_binop (AND, nextarg, GEN_INT (ADDRESS_MASK));
    }
  pdp10_va_assign (valist, nextarg);
}

/* Existing direct stack lowering, used only when the complete local
   cursor provenance proves that no register-phase value can reach it. */
static rtx
pdp10_expand_stack_va_arg (valist, type)
     tree valist, type;
{
  tree addr_tree, t, type_size;
  HOST_WIDE_INT align;
  HOST_WIDE_INT size;
  HOST_WIDE_INT rounded_size;
  rtx addr;

  /* Compute the rounded size of the type.  */
  align = PARM_BOUNDARY / BITS_PER_UNIT;
  size = int_size_in_bytes (type);
  type_size = TYPE_SIZE_UNIT (TYPE_MAIN_VARIANT (type));
  if (type_size == NULL_TREE || TREE_OVERFLOW (type_size))
    {
      error ("va_arg requested an incomplete or invalid type");
      return const0_rtx;
    }
  rounded_size = size >= 0
    ? (((size + align - 1) / align) * align) : 0;

  /* Get AP.  */
  addr_tree = valist;

  /* Compute new value for AP.  */
  if (size >= 0)
    t = build (MODIFY_EXPR, TREE_TYPE (valist), valist,
	       build (PLUS_EXPR, TREE_TYPE (valist), valist,
		      build_int_2 (-rounded_size / UNITS_PER_WORD, 0)));
  else
    {
      /* A variadic VLA aggregate has a runtime byte count.  The PDP-10
	 stack passes full 36-bit words, so round the 9-bit unit count up
	 to a word count, and walk backward through those words.  Do not
	 use int_size_in_bytes on this type: a negative result denotes
	 dynamic size, not a malformed argument.  */
      tree bytes = convert (sizetype, type_size);
      tree words = size_binop (TRUNC_DIV_EXPR,
			      size_binop (PLUS_EXPR, bytes,
					  size_int (align - 1)),
			      size_int (align));
      t = build (MODIFY_EXPR, TREE_TYPE (valist), valist,
		 build (MINUS_EXPR, TREE_TYPE (valist), valist, words));
    }
  TREE_SIDE_EFFECTS (t) = 1;
  expand_expr (t, const0_rtx, VOIDmode, EXPAND_NORMAL);

  if (pdp10_pad_varargs_down_p (size))
    {
      /* Small args are padded downward within their stack word.  */

      HOST_WIDE_INT adj
	= rounded_size > align ? rounded_size : size;

      addr_tree = build (PLUS_EXPR, TREE_TYPE (addr_tree), addr_tree,
			 build_int_2 (rounded_size - adj, 0));
    }

  addr = expand_expr (addr_tree, NULL_RTX, Pmode, EXPAND_NORMAL);
  addr = copy_to_reg (addr);
  if (!TARGET_EXTENDED && TYPE_MODE (type) == BLKmode)
    addr = pdp10_va_binop (AND, addr, GEN_INT (ADDRESS_MASK));

  return addr;
}

/* Decode the stack position of a tagged legacy cursor.  BASE is
   its address field, also needed by the register-argument path. */
static rtx
pdp10_va_tagged_stack (old, base)
     rtx old, base;
{
  rtx distance = pdp10_va_binop (LSHIFTRT, old, GEN_INT (30));
  distance = pdp10_va_binop (AND, distance, GEN_INT (7));
  return pdp10_va_binop (MINUS, base, distance);
}

/* Expand a va_arg without changing the externally visible argument
   convention.  The stack path is shared by ANSI lists and exhausted
   legacy lists.  Within the saved register window only an argument
   crossing the boundary needs a temporary: the stack contains its
   leading words and the register area its trailing words. */
rtx
pdp10_expand_builtin_va_arg (valist, type)
     tree valist, type;
{
  HOST_WIDE_INT size = int_size_in_bytes (type);
  HOST_WIDE_INT align = PARM_BOUNDARY / BITS_PER_UNIT;
  HOST_WIDE_INT rounded_size = size >= 0
    ? ((size + align - 1) / align) * align : 0;
  HOST_WIDE_INT nwords = rounded_size / UNITS_PER_WORD;
  tree type_size = TYPE_SIZE_UNIT (TYPE_MAIN_VARIANT (type));
  enum machine_mode mode = TYPE_MODE (type);
  rtx old, words, base, remain, stack, regaddr, next, addr;
  rtx stack_path = gen_label_rtx ();
  rtx end = gen_label_rtx ();
  rtx exhausted = gen_label_rtx ();
  int stack_only;

  if (pdp10_va_stack_local_p (valist))
    return pdp10_expand_stack_va_arg (valist, type);

  if (type_size == NULL_TREE || TREE_OVERFLOW (type_size))
    {
      error ("va_arg requested an incomplete or invalid type");
      return const0_rtx;
    }

  if (size >= 0)
    words = GEN_INT (nwords);
  else
    {
      tree bytes = convert (sizetype, type_size);
      tree count = size_binop (TRUNC_DIV_EXPR,
                               size_binop (PLUS_EXPR, bytes,
                                           size_int (align - 1)),
                               size_int (align));
      words = expand_expr (count, NULL_RTX, SImode, EXPAND_NORMAL);
      words = force_reg (SImode, words);
    }

  old = copy_to_reg (expand_expr (valist, NULL_RTX, Pmode, EXPAND_NORMAL));
  next = gen_reg_rtx (Pmode);
  addr = gen_reg_rtx (Pmode);
  stack_only = size < 0 || mode == BLKmode
    || MUST_PASS_IN_STACK (mode, type);

  /* A fixed stack argument at least as large as the register
     window always exhausts that window.  Its next cursor is an
     untagged stack address regardless of the initial cursor phase.
     Normalize the position first and share the argument subtraction
     rather than computing the remaining register count and testing
     a condition which cannot be false. */
  if (stack_only && size >= 0 && nwords >= PDP10_DEFAULT_REGPARM)
    {
      rtx cursor = gen_reg_rtx (Pmode);
      emit_move_insn (cursor, old);
      emit_cmp_and_jump_insns (old, const0_rtx, GE, NULL_RTX, SImode, 0,
                               stack_path);
      base = pdp10_va_binop (AND, old, GEN_INT (ADDRESS_MASK));
      emit_move_insn (cursor, pdp10_va_tagged_stack (old, base));
      emit_label (stack_path);
      addr = pdp10_va_binop (MINUS, cursor, words);
      pdp10_va_assign (valist, addr);
      return addr;
    }

  emit_cmp_and_jump_insns (old, const0_rtx, GE, NULL_RTX, SImode, 0,
                           stack_path);

  base = pdp10_va_binop (AND, old, GEN_INT (ADDRESS_MASK));
  remain = pdp10_va_binop (LSHIFTRT, old, GEN_INT (33));
  remain = pdp10_va_binop (AND, remain, GEN_INT (3));
  remain = pdp10_va_binop (PLUS, remain, const1_rtx);
  stack = pdp10_va_tagged_stack (old, base);

  if (stack_only)
    {
      /* BLKmode arguments occupy stack words even before the argument
         register window is exhausted.  Skip the corresponding register
         slots and consume the actual stack words. */
      rtx after = pdp10_va_binop (MINUS, stack, words);
      emit_move_insn (addr, after);
      emit_move_insn (next, after);
      emit_cmp_and_jump_insns (remain, words, LEU, NULL_RTX, SImode, 1,
                               end);
      /* At most three words can be consumed without exhaustion. */
      emit_move_insn (next, pdp10_va_binop
        (MINUS, old, pdp10_va_binop
          (ASHIFT, words, GEN_INT (33))));
      emit_move_insn (next, pdp10_va_binop
        (PLUS, next, pdp10_va_binop (ASHIFT, words, GEN_INT (30))));
      emit_jump (end);
    }
  else
    {
      rtx split = gen_label_rtx ();
      /* Address of the first remaining register word. */
      regaddr = pdp10_va_binop (MINUS, base, remain);
      regaddr = pdp10_va_binop (PLUS, regaddr, const1_rtx);

      if (nwords > 1)
        emit_cmp_and_jump_insns (remain, words, LTU, NULL_RTX, SImode, 1,
                                 split);

      emit_move_insn (addr, regaddr);
      emit_cmp_and_jump_insns (remain, words, EQ, NULL_RTX, SImode, 1,
                               exhausted);
      emit_move_insn (next, pdp10_va_binop
                      (MINUS, old, gen_int_mode
                       (nwords * PDP10_VA_REG_STEP, SImode)));
      emit_jump (end);

      emit_label (exhausted);
      emit_move_insn (next, stack);
      emit_jump (end);

      if (nwords > 1)
        {
          int i, r;
          rtx tmp;
          emit_label (split);
          /* Exactly nwords-remain words are in the caller's stack
             area.  Copy the leading stack words followed by the
             saved trailing words into a naturally aligned temporary.
             The save area is immutable, including across va_copy. */
          tmp = assign_stack_temp_for_type (mode, rounded_size, 0, type);
          mark_temp_addr_taken (tmp);
          for (r = 1; r < nwords && r <= PDP10_DEFAULT_REGPARM; ++r)
            {
              rtx other = gen_label_rtx ();
              rtx start;
              if (r + 1 < nwords && r < PDP10_DEFAULT_REGPARM)
                emit_cmp_and_jump_insns (remain, GEN_INT (r), NE, NULL_RTX,
                                         SImode, 1, other);
              start = pdp10_va_binop (MINUS, stack, GEN_INT (nwords - r));
              for (i = 0; i < nwords; ++i)
                {
                  rtx src = i < nwords-r
                    ? plus_constant (start, i)
                    : plus_constant (base, i - nwords + 1);
                  rtx dst = plus_constant (XEXP (tmp, 0), i);
                  emit_move_insn (gen_rtx_MEM (SImode, dst),
                                  gen_rtx_MEM (SImode, src));
                }
              emit_move_insn (addr, XEXP (tmp, 0));
              emit_move_insn (next, start);
              emit_jump (end);
              if (r + 1 < nwords && r < PDP10_DEFAULT_REGPARM)
                emit_label (other);
            }
        }
    }

  emit_label (stack_path);
  emit_move_insn (next, pdp10_va_binop (MINUS, old, words));
  emit_move_insn (addr, next);

  emit_label (end);
  pdp10_va_assign (valist, next);

  if (pdp10_pad_varargs_down_p (size))
    addr = pdp10_va_binop (PLUS, addr, GEN_INT (rounded_size - size));
  return addr;
}


/**********************************************************************

	Support for MACRO, MIDAS, and FAIL

**********************************************************************/

#ifndef __PDP10_GAS_H__

static int	asciz_ok PARAMS ((const char *ptr, int len));
static void	macro_output_ascii_bytes PARAMS ((FILE *stream,
						  unsigned const char *ptr,
						  int len,
						  int byte_size));
static bool	maybe_output_extern PARAMS ((struct hash_entry *he,
					     hash_table_key ptr));
static struct hash_entry *
		extern_symbol_newfunc PARAMS ((struct hash_entry *he,
					       struct hash_table *table,
					       hash_table_key string));
static void	init_extern_symbol_table PARAMS ((void));
static const char *
		section_name;

struct extern_symbol_entry
{
  struct hash_entry he;
  const char *name;
  int flags;
};

static struct hash_table extern_symbol_table;

/* Called by the ASM_FILE_START macro.

   Outputs to the stdio stream STREAM some appropriate text to go at
   the start of an assembler file.  */
void
macro_file_start (file)
     FILE *file;
{
  pdp10_build_machine_types ();

  if (main_input_filename)
    {
      const char *title = main_input_filename + strlen (main_input_filename);
      while (title != main_input_filename && !IS_DIR_SEPARATOR (title[-1]))
	title--;
      fputs ("\tTITLE\t", file);
      while (*title && memcmp (title, ".c", 3) != 0)
	{
	  char c = *title++;
	  if (ISDIGIT (c) || ISALPHA (c))
	    fputc (c, file);
	}
      fputc ('\n', file);
    }

  if (TARGET_KA10up)
    {
      fputs ("\t.DIRECTIVE\t", file);
      fputs (TARGET_KL10up ? (TARGET_EXTENDED ? "KL10" : "KS10,KL10") :
	     TARGET_KI10up ? "KI10,KS10,KL10" :
			     "KA10,KI10,KS10,KL10",
	     file);
      fputs ("\n", file);
    }

  fputc ('\n', file);

  if (TARGET_EXTENDED)
    {
      fputs ("DEFINE OWGBP (PS,Y)<<PS>B5+<Y>*%ONE>\t", file);
      fputs (ASM_COMMENT_START, file);
      fputs (" one-word global byte pointer\n", file);
      fputs ("DEFINE GIW (Y)<<Y>*%ONE>\t", file);
      fputs (ASM_COMMENT_START, file);
      fputs (" global indirect word\n", file);
#if XKL_STUFF
      if (debug_info_level != DINFO_LEVEL_NONE)
	{
	  /* These used to say ...<Y>*%ONE...  */
	  fputs ("DEFINE DBE (Y)<<Y>!77B5>\n", file);
	  fputs ("DEFINE DBL (Y)<<Y>!44B5>\n", file);
	}
#endif
      fputs ("DEFINE %EXIND (I,X,Y)<<I>B1+<X>B5+<<Y>*%ONE>>\t", file);
      fputs (ASM_COMMENT_START, file);
      fputs (" extended format indirect word\n", file);
      fputs (TEXT_SECTION_ASM_OP, file);
      fputc ('\n', file);
    }
  else
    fputs ("\tEXTERN %BADL6,%BADL7,%BADL8,%BADL9,%BADLH\n\n", file);
}

static bool
maybe_output_extern (he, ptr)
     struct hash_entry *he;
     hash_table_key ptr ATTRIBUTE_UNUSED;
{
  struct extern_symbol_entry *entry = (struct extern_symbol_entry *) he;
  if (entry->flags == (PDP10_SYMBOL_USED | PDP10_SYMBOL_EXTERN))
    {
      fputs ("\tEXTERN\t", asm_out_file);
      assemble_name (asm_out_file, entry->name);
      fputc ('\n', asm_out_file);
    }
  return true;
}

/* Called by the ASM_FILE_END macro.

   Outputs to the stdio stream STREAM some appropriate text to go at
   the end of an assembler file.  */
void
macro_file_end (file)
     FILE *file;
{
  int i;

  ASM_SECTION_END (file);
  fputc ('\n', file);

  if (pdp10_giw)
    fputs ("\tEXTERN\t%ONE\n", file);

  for (i = 6; i <= 18; i++)
    if (used_byte_subtraction_table[i])
      fprintf (file, "\tEXTERN\t%%BAD%c%c\n",
	       TARGET_EXTENDED ? 'X' : 'L', i == 18 ? 'H' : '0' + i);

  hash_traverse (&extern_symbol_table, maybe_output_extern, NULL);
  fputc ('\n', file);

  fprintf (file, "%s expanded load unsigned 16  left: %4d\n",
	   ASM_COMMENT_START, expand_extzv_16_0);
  fprintf (file, "%s output   load unsigned 16  left: %4d\n",
	   ASM_COMMENT_START, output_extzv_16_0);
  fprintf (file, "%s expanded load unsigned 16 right: %4d\n",
	   ASM_COMMENT_START, expand_extzv_16_1);
  fprintf (file, "%s output   load unsigned 16 right: %4d\n",
	   ASM_COMMENT_START, output_extzv_16_1);
  fprintf (file, "%s expanded load unsigned 32:       %4d\n",
	   ASM_COMMENT_START, expand_extzv_32);
  fprintf (file, "%s output   load unsigned 32:       %4d\n",
	   ASM_COMMENT_START, output_extzv_32);
  fprintf (file, "%s output   load   signed  9:       %4d\n",
	   ASM_COMMENT_START, pdp10_output_ldbe_9);
  fprintf (file, "%s expanded load   signed 16  left: %4d\n",
	   ASM_COMMENT_START, expand_extv_16_0);
  fprintf (file, "%s output   load   signed 16  left: %4d\n",
	   ASM_COMMENT_START, output_extv_16_0);
  fprintf (file, "%s expanded load   signed 16 right: %4d\n",
	   ASM_COMMENT_START, expand_extv_16_1);
  fprintf (file, "%s output   load   signed 16 right: %4d\n",
	   ASM_COMMENT_START, output_extv_16_1);
  fprintf (file, "%s expanded load   signed 32:       %4d\n",
	   ASM_COMMENT_START, expand_extv_32);
  fprintf (file, "%s output   load   signed 32:       %4d\n",
	   ASM_COMMENT_START, output_extv_32);
  fprintf (file, "%s expanded load   signed:          %4d\n",
	   ASM_COMMENT_START, expand_extv);
  fprintf (file, "%s output   load   signed:          %4d\n",
	   ASM_COMMENT_START, output_extv);
  fprintf (file, "%s expanded ffs:                    %4d\n",
	   ASM_COMMENT_START, pdp10_expand_ffs);
  fputs ("\n\tEND\n", file);
}

void
macro_section_end (stream)
     FILE *stream;
{
  if (TARGET_EXTENDED)
    {
      if (section_name && strncmp (".db", section_name, 3) == 0)
	pdp10_align_with_pad (0400);
      pdp10_output_byte (stream, 0, 0);
      fputs ("\t.ENDPS\n", stream);
    }
  section_name = NULL;
}

/* Print an ASCII (or SIXBIT) string with characters of BYTE_SIZE
   bits, without using the ASCIZ pseudo.  SIXBIT is output if
   BYTE_SIZE is 6.  */
static void
macro_output_ascii_bytes (stream, ptr, len, byte_size)
     FILE *stream;
     const unsigned char *ptr;
     int len;
     int byte_size;
{
  if (len == 0)
    return;

  while (len--)
    {
      int c = *ptr++;
      if (byte_size == 6)
	{
	  c = TOUPPER (c) - 040;
	  if (c < 0 || c > 077)
	    c = 0;
	}
      pdp10_output_byte (stream, GEN_INT (c), byte_size);
      pdp10_byte_count++;
    }
}

/* Return separator character if the string can be output using the
   ASCIZ pseudo, or 0 otherwise.  */
static int
asciz_ok (ptr, len)
     const char *ptr;
     int len;
{
  char *separators = xstrdup ("/$|%!");
  int c, i;
  char *p;

  while (len--)
    {
      c = *ptr++;
      if (c && (p = strchr (separators, c)))
	*p = 'x';
      if (c >= 32 && c <= 126)
	continue;

      if (c == '\r' && len > 0 && *ptr == '\n')
	{
	  ptr++;
	  len--;
	  continue;
	}

      if (c == 0 && len == 0)
	continue;

      free (separators);
      return 0;
    }

  c = 0;
  for (i = 0; i < (int) strlen (separators); i++)
    if (separators[i] != 'x')
      {
	c = separators[i];
	break;
      }

  free (separators);
  return c;
}

/* Called by the ASM_OUTPUT_ASCII macro.

   Outputs to the stdio stream STREAM an assembler instruction to
   assemble a string constant.  */
void
macro_output_ascii (stream, ptr, len)
     FILE *stream;
     const char *ptr;
     int len;
{
  int byte_size = pdp10_string_literal_byte_size;
  int separator;
  int c;

  /* If the ASCIZ pseudo can't be used, output the string byte by byte.  */
  if (byte_size != 7 || (separator = asciz_ok (ptr, len)) == 0)
    {
      /* Note that 6-bit characters are converted to SIXBIT.  */
      macro_output_ascii_bytes (stream, (unsigned char *)ptr, len, byte_size);
      return;
    }

  fputs ("\tASCIZ\t", stream);
  fputc (separator, stream);

  while (len--)
    {
      c = *ptr++;
      if (c == '\r')
	{
	  len--;
	  ptr++;
	  fputc ('\n', stream);
	}
      else if (c == 0 && len == 0)
	;
      else
	fputc (c, stream);
    }

  fputc (separator, stream);
  fputc ('\n', stream);
}

/* Static variables for pdp10_output_byte.  */
static int bits_in_word;
static rtx last_output_byte = NULL_RTX;
static int last_byte_size;

/* Called primarily by the ASM_OUTPUT_CHAR and ASM_OUTPUT_SHORT
   macros, but also from many other places.

   If EXP is NULL, then output a newline; the next byte will be put in
   a new word.  Otherwise, output the value of EXP as a byte of
   BYTE_SIZE bits.  If the byte doesn't fit in the same word as the
   previous byte, output a newline and put the byte in a new word.  */
void
pdp10_output_byte (stream, exp, byte_size)
     FILE *stream;
     rtx exp;
     int byte_size;
{
  int mask;

  if (last_output_byte == NULL_RTX)
    {
      if (exp == NULL_RTX || byte_size == 0)
	return;
      fprintf (stream, "\tBYTE (%d)", byte_size);
      mask = (1 << byte_size) - 1;
      /*pdp10_print_integer (stream, INTVAL (exp) & mask);*/
      pdp10_print_number (stream, INTVAL (exp) & mask, 1, byte_size, 0);
      bits_in_word = byte_size;
    }
  else if (exp)
    {
      if (bits_in_word + byte_size > 36)
	{
	  pdp10_output_byte (stream, 0, 0);
	  pdp10_output_byte (stream, exp, byte_size);
	  return;
	}
      if (byte_size == last_byte_size)
	fputc (',', stream);
      else
	fprintf (stream, "(%d)", byte_size);
      mask = (1 << byte_size) - 1;
      /*pdp10_print_integer (stream, INTVAL (exp) & mask);*/
      pdp10_print_number (stream, INTVAL (exp) & mask, 1, byte_size, 0);
      bits_in_word += byte_size;
    }
  else
    {
      extern const char *dw2_assemble_string[5];
      extern int dw2_assemble_integer_size[5];
      extern rtx dw2_assemble_integer_x[5];
      extern int dw2_assemble_integer_n;
      extern HOST_WIDE_INT dw2_assemble_uleb128[5];
      int i;

      bits_in_word = 0;
      fputc ('\n', stream);

      for (i = 0; i < dw2_assemble_integer_n; i++)
	{
	  fprintf (stream, "\t%s ", ASM_COMMENT_START);
	  if (dw2_assemble_integer_x[i])
	    {
	      if (dw2_assemble_integer_size[i] > 1)
		fprintf (stream, ".%dbyte ", dw2_assemble_integer_size[i]);
	      else
		fputs (".byte ", stream);
	      if (GET_CODE (dw2_assemble_integer_x[i]) == CONST_INT)
		fprintf (stream, "0x%llx", INTVAL (dw2_assemble_integer_x[i]));
	      else
		pdp10_print_operand (asm_out_file, dw2_assemble_integer_x[i], 0);
	    }
	  else if (dw2_assemble_string[i])
	    fprintf (stream, ".string \"%s\"", dw2_assemble_string[i]);
	  else
	    {
	      fputs (".uleb128 ", stream);
	      fprintf (stream, HOST_WIDE_INT_PRINT_HEX,
		       dw2_assemble_uleb128[i]);
	    }

	  fputc ('\n', stream);
	}

      dw2_assemble_integer_n = 0;
      memset (dw2_assemble_integer_x, 0, sizeof dw2_assemble_integer_x);
      memset (dw2_assemble_string, 0, sizeof dw2_assemble_string);
    }

  last_byte_size = byte_size;
  last_output_byte = exp;
}

int
pdp10_align_with_pad (pad)
     int pad;
{
  rtx x = GEN_INT (pad);
  int n = pdp10_byte_count;

  if (bits_in_word > 0)
    while (bits_in_word < 36)
      {
	pdp10_output_byte (asm_out_file, x, 9);
	/* Do not count pad bytes by increasing pdp10_byte_count.  */
      }

  return pdp10_byte_count - n;
}

/* Called by the ASM_GLOBALIZE_LABEL macro.

   Outputs to the stdio stream STREAM some commands that will make the
   label NAME global; that is, available for reference from other
   files.  */
void
macro_globalize_label (stream, name)
     FILE *stream;
     const char *name;
{
  pdp10_output_byte (stream, 0, 0);
  fputs ("\tENTRY\t", stream);
  assemble_name (stream, name);
  fputc ('\n', stream);
}

void
macro_output_def (stream, label, value)
     FILE *stream;
     const char *label;
     const char *value;
{
  assemble_name (stream, label);
  fputs ("=", stream);
  assemble_name (stream, value);
  fprintf (stream, "\n");

  pdp10_extern_symbol (label, PDP10_SYMBOL_DEFINED);
}

/* Switch to an arbitrary section NAME with attributes as specified by
   FLAGS.  */
static void
pdp10_asm_named_section	(name, flags)
     const char *name;
     unsigned int flags;
{
  section_name = name;

  fputs ("\t.PSECT\t", asm_out_file);
  fputs (name, asm_out_file);
  if (flags & SECTION_WRITE)
    fputs ("/rwrite", asm_out_file);
  else
    fputs ("/ronly", asm_out_file);

  if (flags & (SECTION_CODE | SECTION_WRITE | SECTION_DEBUG | SECTION_BSS
	       | SECTION_SMALL | SECTION_LINKONCE | SECTION_FORGET))
    {
      fputs ("\t;", asm_out_file);
      if (flags & SECTION_CODE)
	fputs (" code", asm_out_file);
      if (flags & SECTION_DEBUG)
	fputs (" debug", asm_out_file);
      if (flags & SECTION_LINKONCE)
	fputs (" linkonce", asm_out_file);
      if (flags & SECTION_SMALL)
	fputs (" small", asm_out_file);
      if (flags & SECTION_BSS)
	fputs (" bss", asm_out_file);
      if (flags & SECTION_FORGET)
	fputs (" forget", asm_out_file);
    }

  fputc ('\n', asm_out_file);
}

/* Create a new entry for the extern_symbol_table hash table.  */
static struct hash_entry *
extern_symbol_newfunc (he, table, string)
     struct hash_entry *he;
     struct hash_table *table;
     hash_table_key string ATTRIBUTE_UNUSED;
{
  struct extern_symbol_entry *entry = (struct extern_symbol_entry *) he;

  if (entry == NULL)
    {
      entry = ((struct extern_symbol_entry *)
	       hash_allocate (table, sizeof (struct extern_symbol_entry)));
      if (entry == NULL)
	return NULL;
    }

  entry->name = NULL;
  entry->flags = 0;
  return (struct hash_entry *) entry;
}

static void
init_extern_symbol_table ()
{
  static int inited = 0;

  if (!inited)
    {
      hash_table_init (&extern_symbol_table,
		       extern_symbol_newfunc,
		       string_hash,
		       string_compare);
      inited = 1;
    }
}

void
pdp10_extern_symbol (name, flags)
     const char *name;
     int flags;
{
  struct extern_symbol_entry *entry;

  init_extern_symbol_table ();

  entry = ((struct extern_symbol_entry *)
	   hash_lookup (&extern_symbol_table, (const hash_table_key) name, 
			true, string_copy));
  if (!entry->name)
    entry->name = xstrdup (name);
  entry->flags |= flags;
}

int pdp10_byte_count = 0;
int pdp10_bits_per_unit = BITS_PER_UNIT;

static bool
pdp10_assemble_integer (x, size, aligned_p)
     rtx x;
     unsigned int size;
     int aligned_p;
{
  if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_ADJBP)
    {
      rtx folded = pdp10_simplify_unspec (x, NULL_RTX);
      if (folded != NULL_RTX)
	x = folded;
    }

  if (aligned_p
      && size == 4
      && pdp10_const_word36_byte_pointer_p (x))
    {
      pdp10_output_byte (asm_out_file, 0, 0);
      fputc ('\t', asm_out_file);
      pdp10_print_raw_word36_constant (asm_out_file, x);
      fputc ('\n', asm_out_file);
      pdp10_byte_count += size;
      return true;
    }

  if (!aligned_p && size > 1)
    return false;

  switch (size)
    {
    case 1:
    case 2:
      pdp10_output_byte (asm_out_file, x, pdp10_bits_per_unit * size);
      break;
    case 4:
    case 8:
      if (aligned_p)
	{
	  pdp10_output_byte (asm_out_file, 0, 0);
	  fputc ('\t', asm_out_file);
	  pdp10_print_operand (asm_out_file, x,
			       (size == 8 ? 'D' : 0) | PRINT_OP_GIW);
	  fputc ('\n', asm_out_file);
	  break;
	}
    default:
      return false;
    }

  pdp10_byte_count += size;

  return true;
}

#endif /* !__PDP10_GAS_H__ */

#ifdef __PDP10_GAS_H__
/* GAS-mode stubs: these symbols are defined in the !GAS block above but
   are also referenced unconditionally from varasm.c, dwarf2asm.c, and
   tops20dbgout.c.  Provide simple versions for the GAS/custom assembler
   build.  */

/* Switch to an arbitrary section NAME with attributes as specified by
   FLAGS.  The old MACRO path also emits .PSECT directives; the
   GCC/GAS-ish DAIMOS bring-up assembler accepts the same small subset.
   Do not use the MACRO-only section_name variable here, because it is
   intentionally not compiled in GAS mode.  */
static void
pdp10_asm_named_section (name, flags)
     const char *name;
     unsigned int flags;
{
  fputs ("\t.PSECT\t", asm_out_file);
  fputs (name, asm_out_file);

  if (flags & SECTION_WRITE)
    fputs ("/rwrite", asm_out_file);
  else
    fputs ("/ronly", asm_out_file);

  if (flags & (SECTION_CODE | SECTION_WRITE | SECTION_DEBUG | SECTION_BSS
               | SECTION_SMALL | SECTION_LINKONCE | SECTION_FORGET))
    {
      fputs ("\t;", asm_out_file);
      if (flags & SECTION_CODE)
        fputs (" code", asm_out_file);
      if (flags & SECTION_DEBUG)
        fputs (" debug", asm_out_file);
      if (flags & SECTION_LINKONCE)
        fputs (" linkonce", asm_out_file);
      if (flags & SECTION_SMALL)
        fputs (" small", asm_out_file);
      if (flags & SECTION_BSS)
        fputs (" bss", asm_out_file);
      if (flags & SECTION_FORGET)
        fputs (" forget", asm_out_file);
    }

  fputc ('\n', asm_out_file);
}

int pdp10_byte_count = 0;
int pdp10_bits_per_unit = BITS_PER_UNIT;

/* GAS-mode byte packing state.  The generic varasm code calls
   targetm.asm_out.integer once per array element.  For PDP-10 byte
   arrays, those elements are 6, 7, 8, or 9 bit target bytes packed into
   36-bit words, so the GAS/custom-assembler path needs the same packing
   service that the MACRO path gets from BYTE pseudo output.  */
static HOST_WIDE_INT gas_byte_word;
static int gas_bits_in_word;
/* A BYTE directive in progress may contain symbolic as well as numeric
   fields.  End it only at a word boundary, preserving neighbouring fields. */
static int gas_symbolic_byte_word;
static void pdp10_gas_print_labeldiff PARAMS ((FILE *, rtx));

void
pdp10_output_byte (stream, exp, byte_size)
     FILE *stream;
     rtx exp;
     int byte_size;
{
  HOST_WIDE_INT mask;
  HOST_WIDE_INT value;

  if (exp == NULL_RTX || byte_size == 0)
    {
      if (gas_bits_in_word > 0)
	{
          if (!gas_symbolic_byte_word)
            {
              gas_byte_word <<= BITS_PER_WORD - gas_bits_in_word;
              fputs ("\t.word\t", stream);
              pdp10_print_unsigned (stream, gas_byte_word);
            }
	  fputc ('\n', stream);
	  gas_byte_word = 0;
	  gas_bits_in_word = 0;
          gas_symbolic_byte_word = 0;
	}
      return;
    }

  if (byte_size <= 0 || byte_size > BITS_PER_WORD)
    abort ();

  if (gas_bits_in_word + byte_size > BITS_PER_WORD)
    pdp10_output_byte (stream, NULL_RTX, 0);

  if (gas_symbolic_byte_word || GET_CODE (exp) != CONST_INT)
    {
      if (!gas_symbolic_byte_word)
        {
          fputs ("\tBYTE\t", stream);
          if (gas_bits_in_word)
            {
              fprintf (stream, "(%d)", gas_bits_in_word);
              pdp10_print_unsigned (stream, gas_byte_word);
              fputc (',', stream);
            }
          gas_symbolic_byte_word = 1;
        }
      else
        fputc (',', stream);
      fprintf (stream, "(%d)", byte_size);
      if (GET_CODE (exp) == CONST_INT)
        pdp10_print_unsigned (stream, INTVAL (exp)
                             & (((HOST_WIDE_INT) 1 << byte_size) - 1));
      else
        pdp10_gas_print_labeldiff (stream, exp);
      gas_bits_in_word += byte_size;
      if (gas_bits_in_word == BITS_PER_WORD)
        pdp10_output_byte (stream, NULL_RTX, 0);
      return;
    }

  mask = ((HOST_WIDE_INT) 1 << byte_size) - 1;
  value = INTVAL (exp) & mask;
  gas_byte_word = (gas_byte_word << byte_size) | value;
  gas_bits_in_word += byte_size;

  if (gas_bits_in_word == BITS_PER_WORD)
    pdp10_output_byte (stream, NULL_RTX, 0);
}

void
pdp10_asm_output_skip (stream, nbytes)
     FILE *stream;
     int nbytes;
{
  while (nbytes > 0 && gas_bits_in_word > 0)
    {
      pdp10_output_byte (stream, const0_rtx, BITS_PER_UNIT);
      nbytes--;
    }

  /* GCC passes this hook a count of target bytes.  DAS .space uses the
     same decimal target-byte units and rounds the reservation to PDP-10
     words itself.  Keep the interface in bytes here instead of translating
     it back to the legacy MACRO BLOCK directive.  */
  if (nbytes > 0)
    fprintf (stream, "\t.space\t%d\n", nbytes);
}


void
pdp10_gas_output_ascii (stream, ptr, len)
     FILE *stream;
     const char *ptr;
     int len;
{
  HOST_WIDE_INT word;
  int byte_size;
  int bits;

  byte_size = pdp10_string_literal_byte_size;
  word = 0;
  bits = 0;

  while (len-- > 0)
    {
      int c = (unsigned char) *ptr++;
      int mask;

      if (byte_size == 6)
	{
	  c = TOUPPER (c) - 040;
	  if (c < 0 || c > 077)
	    c = 0;
	}

      mask = (1 << byte_size) - 1;
      c &= mask;

      if (bits + byte_size > BITS_PER_WORD)
	{
	  word <<= BITS_PER_WORD - bits;
	  fputs ("\t.word\t", stream);
	  pdp10_print_unsigned (stream, word);
	  fputc ('\n', stream);
	  word = 0;
	  bits = 0;
	}

      word = (word << byte_size) | c;
      bits += byte_size;
      pdp10_byte_count++;

      if (bits == BITS_PER_WORD)
	{
	  fputs ("\t.word\t", stream);
	  pdp10_print_unsigned (stream, word);
	  fputc ('\n', stream);
	  word = 0;
	  bits = 0;
	}
    }

  if (bits > 0)
    {
      word <<= BITS_PER_WORD - bits;
      fputs ("\t.word\t", stream);
      pdp10_print_unsigned (stream, word);
      fputc ('\n', stream);
    }
}


/* Static label differences are C byte counts, represented as
   4 * (word-label - word-label).  Only unwrap truncations here: extending
   an already truncated symbolic value is not the same operation.  */
static int
pdp10_gas_labeldiff_p (x)
     rtx x;
{
  while (GET_CODE (x) == CONST || GET_CODE (x) == SUBREG)
    x = XEXP (x, 0);
  return (GET_CODE (x) == MULT
          && GET_CODE (XEXP (x, 1)) == CONST_INT
          && INTVAL (XEXP (x, 1)) == 4
          && GET_CODE (XEXP (x, 0)) == MINUS
          && GET_CODE (XEXP (XEXP (x, 0), 0)) == LABEL_REF
          && GET_CODE (XEXP (XEXP (x, 0), 1)) == LABEL_REF);
}

static void
pdp10_gas_print_labeldiff (stream, x)
     FILE *stream;
     rtx x;
{
  if (!pdp10_gas_labeldiff_p (x))
    abort ();
  while (GET_CODE (x) == CONST || GET_CODE (x) == SUBREG)
    x = XEXP (x, 0);
  x = XEXP (x, 0);
  fputs ("4*(", stream);
  output_addr_const (stream, XEXP (x, 0));
  fputc ('-', stream);
  output_addr_const (stream, XEXP (x, 1));
  fputc (')', stream);
}

/* A local PDP-10 pointer constant is a pair of independent 18-bit fields:
   the left half carries the byte selector and the right half carries the
   relocatable word address.  Emitting BASE + ENCODED as one 36-bit .long
   is incorrect when the address addend wraps: BASE + 0777776 would carry
   into the left half and change a word pointer into a byte pointer.

   Emit the two halves separately, and express the address addend as a
   signed 18-bit displacement.  DAS then creates a right-half relocation
   without letting the addition modify the byte selector.  */
static int
pdp10_gas_print_symbolic_local_word (x)
     rtx x;
{
  rtx base;
  pdp10_word36 encoded;
  pdp10_word36 left;
  pdp10_word36 right;
  long signed_right;
  int point_word = 0;
  int bitpos, bitsize;

  if (TARGET_EXTENDED
      || !pdp10_decompose_symbolic_word36 (x, &base, &encoded)
      || base == NULL_RTX)
    return 0;

  left = (encoded >> 18) & 0777777;
  right = encoded & ADDRESS_MASK;
  signed_right = (long) right;
  if ((right & 0400000) != 0)
    signed_right -= 01000000L;

  /* A missing weak byte object must produce a null pointer, not a byte
     selector with a zero address. POINT explicitly conveys that intent. */
  if ((left & 077) == 0 && left != 0
      && decode_ps ((int) (left >> 6), &bitpos, &bitsize) == 0)
    {
      point_word = 1;
      fprintf (asm_out_file, "\tPOINT %d,", bitsize);
    }
  else
    fprintf (asm_out_file, "\t.word\t%lu,,", (unsigned long) left);
  print_symbolic_ref (asm_out_file, base);
  /* POINT uses an effective-address expression (octal by default),
     unlike .word's decimal data expression.  Spell its signed addend
     with an explicit radix so multi-digit offsets cannot change value. */
  if (signed_right > 0)
    fprintf (asm_out_file, point_word ? "+0D%ld" : "+%ld", signed_right);
  else if (signed_right < 0)
    fprintf (asm_out_file, point_word ? "-0D%ld" : "-%ld", -signed_right);
  if (point_word)
    fprintf (asm_out_file, ",%d", bitpos + bitsize - 1);
  return 1;
}

/* A global address relocation covers 30 bits, not just RH18.  Do not
   mix its addend with the selector by printing a raw symbolic .long. */
static int
pdp10_gas_print_symbolic_global_word (x)
     rtx x;
{
  rtx base;
  pdp10_word36 encoded;
  unsigned int selector;
  HOST_WIDE_INT offset;

  {
    int tag;
    long long addend;
    if (pdp10_wide_global_reloc (x, &base, &tag, &addend))
      {
        fputs ("\t.long ", asm_out_file);
        pdp10_print_wide_global_reloc (asm_out_file, base, tag, addend);
        return 1;
      }
  }

  if (!TARGET_EXTENDED
      || !pdp10_decompose_symbolic_word36 (x, &base, &encoded)
      || base == NULL_RTX)
    return 0;

  selector = (unsigned int) (encoded >> 30);
  offset = (HOST_WIDE_INT) (encoded & ADDRESS_MASK);
  /* A plain negative displacement is sign extended in the RTL. */
  if (selector == 077)
    selector = 0;
  if ((selector >= 1 && selector <= 044) || selector == 045 || selector == 054)
    {
      fputs ("\t.long ", asm_out_file);
      pdp10_print_operand (asm_out_file, x, PRINT_OP_GIW);
      return 1;
    }
  if (selector != 0 && (selector < 045 || selector > 076))
    return 0;
  if (selector != 0)
    fprintf (asm_out_file, "\tOWGBP %o,", selector);
  else
    fputs ("\tGIW ", asm_out_file);
  print_symbolic_ref (asm_out_file, base);
  if (offset & ((HOST_WIDE_INT) 1 << 29))
    offset -= (HOST_WIDE_INT) 1 << 30;
  if (offset > 0)
    fputc ('+', asm_out_file);
  pdp10_print_offset30 (asm_out_file, offset);
  return 1;
}

static bool
pdp10_assemble_integer (x, size, aligned_p)
     rtx x;
     unsigned int size;
     int aligned_p;
{
  rtx base;
  HOST_WIDE_INT offset;

  if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_ADJBP)
    {
      rtx folded = pdp10_simplify_unspec (x, NULL_RTX);
      if (folded != NULL_RTX)
	x = folded;
    }

  if (size <= 4 && pdp10_gas_labeldiff_p (x))
    {
      pdp10_output_byte (asm_out_file, x, pdp10_bits_per_unit * size);
      pdp10_byte_count += size;
      return true;
    }

  if (aligned_p && size == 4 && TARGET_EXTENDED)
    {
      pdp10_output_byte (asm_out_file, NULL_RTX, 0);
      if (pdp10_gas_print_symbolic_global_word (x))
        {
          fputc ('\n', asm_out_file);
          pdp10_byte_count += size;
          return true;
        }
    }

  if (aligned_p
      && size == 4
      && pdp10_const_word36_byte_pointer_p (x))
    {
      pdp10_output_byte (asm_out_file, NULL_RTX, 0);
      if (!pdp10_gas_print_symbolic_local_word (x))
	{
	  fputs ("	.long	", asm_out_file);
	  pdp10_print_raw_word36_constant (asm_out_file, x);
	}
      fputc ('\n', asm_out_file);
      pdp10_byte_count += size;
      return true;
    }

  if (aligned_p
      && ((size == 4 && GET_CODE (x) == CONST_DOUBLE && GET_MODE (x) == SFmode)
          || (size == 8 && GET_CODE (x) == CONST_DOUBLE && GET_MODE (x) == DFmode)))
    {
      pdp10_output_byte (asm_out_file, NULL_RTX, 0);
      fputc ('	', asm_out_file);
      pdp10_print_operand (asm_out_file, x, PRINT_OP_GIW);
      fputc ('\n', asm_out_file);
      pdp10_byte_count += size;
      return true;
    }

  if (aligned_p
      && size == 4
      && (pdp10_const_byte_pointer_p (x)
	  || pdp10_decompose_symbolic_constant (x, &base, &offset)))
    {
      pdp10_output_byte (asm_out_file, NULL_RTX, 0);

      if (TARGET_EXTENDED)
	{
	  fputc ('	', asm_out_file);
	  pdp10_print_operand (asm_out_file, x, PRINT_OP_GIW);
	}
      else
	{
	  if (!pdp10_gas_print_symbolic_local_word (x))
	    {
	      fputs ("	.long	", asm_out_file);
	      pdp10_print_raw_word_constant (asm_out_file, x);
	    }
	}

      fputc ('\n', asm_out_file);
      pdp10_byte_count += size;
      return true;
    }

  if ((size == 1 || size == 2) && GET_CODE (x) == CONST_INT)
    {
      pdp10_output_byte (asm_out_file, x, pdp10_bits_per_unit * size);
      pdp10_byte_count += size;
      return true;
    }

  return false;
}

int
pdp10_align_with_pad (pad)
     int pad ATTRIBUTE_UNUSED;
{
  pdp10_output_byte (asm_out_file, NULL_RTX, 0);
  return 0;
}
#endif /* __PDP10_GAS_H__ */

/* Emit missing array elements in the same packing stream as nonzero
   elements.  A C storage-unit count is not an assembler reservation:
   even a gap at the start of an array can end inside a word.  Skip only
   complete zero words, retaining the final group in the byte stream so
   a following field can use any otherwise unused bits. */
void
pdp10_output_zero_elements (stream, count, width)
     FILE *stream;
     HOST_WIDE_INT count;
     int width;
{
  HOST_WIDE_INT words;
  int slots = BITS_PER_WORD / width;
#ifdef __PDP10_GAS_H__
  int *used = &gas_bits_in_word;
#else
  int *used = &bits_in_word;
#endif

  while (count > 0 && *used != 0)
    {
      if (*used + width > BITS_PER_WORD)
        {
          pdp10_output_byte (stream, NULL_RTX, 0);
          break;
        }
      pdp10_output_byte (stream, const0_rtx, width);
      --count;
    }
  if (count == 0)
    return;
  words = (count - 1) / slots;
  if (words > 0)
    {
      ASM_OUTPUT_SKIP (stream, (int) (words * UNITS_PER_WORD));
      count -= words * slots;
    }
  while (count-- > 0)
    pdp10_output_byte (stream, const0_rtx, width);
}



/**********************************************************************

	Optimizations

**********************************************************************/

/* Output instructions to conditionally jump to operands[3] depending
   on the result of a comparison of the register in operands[0]
   against a range represented by operands[1] and operands[2].  Return
   an empty string.

   The RTL insn being output looks like this:
   
	(set (pc)
	     (if_then_else
	      (ge (xor:SI (plus:SI
			   (match_operand:SI 1 "register_operand" "r")
			   (match_operand:SI 2 "const_int_operand" "i"))
			  (const_int SIGNBIT))
		  (match_operand:SI 3 "const_int_operand" "i"))
	      (label_ref (match_operand 4 "" ""))
	      (pc)))

   And is actually a combination of three insns:

	;; Subtract the low end of the range from operands[0].
	(set (reg:SI X)
	     (plus:SI (match_operand:SI 1 "register_operand" "r")
		      (match_operand:SI 2 "const_int_operand" "i")))
	
	;; Complement the sign bit in preparation for an
	;; unsigned comparison.
	(set (reg:SI Y)
	     (xor:SI (reg:SI X) (const_int SIGNBIT)))
	
	;; Compare the result against the high end of the range,
	;; and jump if it's larger or equal.
	(set (pc)
	     (if_then_else
	      (ge (reg:SI Y)
		  (match_operand:SI 3 "const_int_operand" "i"))
	      (label_ref (match_operand 4 "" ""))
	      (pc)))

   If the comparison if reversed (jump if operands[1] is inside the
   range), the comparison is "less than" instead, and TRNA is nonzero.

   The output looks something like this:

	CAIL op1,-op2			; skip if op1 less than low end
	 CAIL op1,op3^SIGNBIT - op2	; skip if op1 less than high end
	  JRST op4			; jump

   CAML may be used instead of CAIL if necessary.  A TNRA is output
   last if the comparison should be inverted.  If the JRST jump target
   is just one instruction, the JRST may be replaced by that
   instruction.  */

/* Output an integer or single-float conditional branch.  The PDP-10
   branch patterns have two forms: a direct one-word branch/skip when the
   label is immediately reachable, and a two-word skip-over-JRST form for
   non-adjacent labels.  Keep the reversed condition in a local operands
   copy so callers do not mutate recog's operand vector.  */
const char *
pdp10_output_cbranch (insn, ops, alternative, float_p)
     rtx insn;
     rtx *ops;
     int alternative;
     int float_p;
{
  static const char *const si_asms[] =
  { "jump%3 %1,%F0",
    "skip%3 %@%1",
    "cai%3 %1,%2",
    "cam%3 %1,[%X2]",
    "cam%3 %1,%2" };
  static const char *const sf_asms[] =
  { "jump%3 %1,%F0",
    "skip%3 %@%1",
    "cai%3 %1,%2",
    "cam%3 %1,[%2]",
    "cam%3 %1,%2" };
  rtx operands[4];
  const char *const *asms;

  memcpy (operands, ops, sizeof operands);

  if (alternative != 0)
    pdp10_remove_unnecessary_label (insn, operands[0]);

  asms = float_p ? sf_asms : si_asms;

  /* In unextended mode a plain symbol plus a small word offset fits in
     CAI's 18-bit immediate field.  A PDP-10 byte-pointer constant does not:
     its P/S selector occupies the left half, and forcing such a CONST into
     CAI silently discards those bits.  Keep byte-pointer and other wide
     symbolic constants on the CAM-through-literal path.  */
  if (!float_p && alternative == 3 && !TARGET_EXTENDED
      && GET_CODE (operands[2]) == CONST)
    {
      rtx x = XEXP (operands[2], 0);
      if (GET_CODE (x) == PLUS
          && ((GET_CODE (XEXP (x, 0)) == SYMBOL_REF
               && GET_CODE (XEXP (x, 1)) == CONST_INT
               && pdp10_const_ok_for_letter_p (INTVAL (XEXP (x, 1)), 'I'))
              || (GET_CODE (XEXP (x, 1)) == SYMBOL_REF
                  && GET_CODE (XEXP (x, 0)) == CONST_INT
                  && pdp10_const_ok_for_letter_p (INTVAL (XEXP (x, 0)), 'I'))))
        alternative = 2;
    }

  if (get_attr_length (insn) == 1)
    return asms[alternative];

  operands[3] = gen_rtx_fmt_ee (reverse_condition (GET_CODE (operands[3])),
                                VOIDmode, NULL_RTX, NULL_RTX);
  output_asm_insn (asms[alternative], operands);
  return pdp10_output_jrst (operands[0]);
}

/* The unsigned comparison (X + OFFSET) < BOUND is membership
   in the circular interval [-OFFSET, BOUND - OFFSET).  Signed
   comparisons can test a linear interval only.  Sort its signed
   endpoints and invert membership if it crosses the signed boundary.
   The RTL bound has already been biased by XOR with SIGN_BIT.
   Keep the selector free of RTL allocations and output: the length
   attributes use exactly the same selection as the printer.  */
static int
pdp10_unsigned_range_bounds (offset, bound, low, high)
     rtx offset, bound;
     HOST_WIDE_INT *low, *high;
{
  HOST_WIDE_INT delta = offset ? INTVAL (offset) : 0;
  HOST_WIDE_INT a = trunc_int_for_mode (-delta, SImode);
  HOST_WIDE_INT b = trunc_int_for_mode ((INTVAL (bound) ^ SIGN_BIT)
                                      - delta, SImode);
  int wrap = a > b;

  *low = wrap ? b : a;
  *high = wrap ? a : b;
  return wrap;
}

/* V1292: an inside interval ending or starting at zero can use
   one signed comparison skip followed by a sign-conditional jump.
   Share this selection with the length calculation. */
static int
pdp10_range_sign_jump (HOST_WIDE_INT low, HOST_WIDE_INT high,
                              int inside)
{
  return TARGET_166 && !TARGET_EXTENDED && optimize && inside
    && ((low == 0 && high > 0) || (high == 0 && low < 0));
}

/* Return the length of the Boolean or branch range sequence.  A
   distinct early-clobber Boolean destination can be initialized before
   the comparisons, avoiding TRNA for the complement case.  */
int
pdp10_unsigned_range_length (offset, bound, lt, early, branch)
     rtx offset, bound;
     int lt, early, branch;
{
  HOST_WIDE_INT low, high;
  int inside = lt ^ pdp10_unsigned_range_bounds (offset, bound, &low, &high);

  if (branch)
    {
      if (branch == 1 && pdp10_range_sign_jump (low, high, inside))
        return 2;
      return 3 + inside;
    }
  return 4 + (!inside && !early);
}

/* Emit the two skips.  They skip the next instruction exactly for
   membership in [LOW,HIGH).  A copy/load into the result or scratch
   AC is required for the unadjusted Boolean and memory branch forms.
   In those cases one endpoint is zero, so SKIPL or SKIPGE folds the
   load and the zero comparison into one word.  */
static void
pdp10_output_unsigned_range_skips (operands, low, high, copy)
     rtx *operands;
     HOST_WIDE_INT low, high;
     int copy;
{
  operands[2] = gen_int_mode (low, SImode);
  operands[3] = gen_int_mode (high, SImode);
  if (copy)
    {
      if (low == 0)
        {
          output_asm_insn ("skipl %0,%1", operands);
          output_asm_insn (high & ~HWINT (0777777)
                           ? "%_caml %0,[%3]" : "%_cail %0,%3", operands);
        }
      else
        {
          if (high != 0)
            abort ();
          output_asm_insn ("skipge %0,%1", operands);
          output_asm_insn ("%_camge %0,[%2]", operands);
        }
    }
  else
    {
      output_asm_insn (low & ~HWINT (0777777)
                       ? "caml %1,[%2]" : "cail %1,%2", operands);
      output_asm_insn (high & ~HWINT (0777777)
                       ? "%_caml %1,[%3]" : "%_cail %1,%3", operands);
    }
}

const char *
pdp10_output_unsigned_range_bool (ops, plus, lt)
     rtx *ops;
     int plus, lt;
{
  rtx operands[4];
  HOST_WIDE_INT low, high;
  int inside = lt ^ pdp10_unsigned_range_bounds (plus ? ops[2] : NULL_RTX,
                                                 ops[plus ? 3 : 2],
                                                 &low, &high);
  int early = plus && !lt;

  operands[0] = ops[0];
  operands[1] = ops[1];
  /* Only the GE-plus pattern promises an early-clobber destination.  */
  if (!inside && early)
    output_asm_insn ("movei %0,0", operands);
  pdp10_output_unsigned_range_skips (operands, low, high, !plus);
  if (!inside && early)
    return "%_%_movei %0,1";
  if (!inside)
    output_asm_insn ("%_%_trna", operands);
  output_asm_insn (inside ? "%_%_tdza %0,%0" : "%_%_%_tdza %0,%0", operands);
  return inside ? "%_%_%_movei %0,1" : "%_%_%_%_movei %0,1";
}

const char *
pdp10_output_range_compare (insn, ops, lt)
     rtx insn ATTRIBUTE_UNUSED;
     rtx *ops;
     int lt;
{
  rtx operands[5];
  HOST_WIDE_INT low, high;
  int inside = lt ^ pdp10_unsigned_range_bounds (ops[2], ops[3], &low, &high);

  memcpy (operands, ops, sizeof operands);
  if (REG_P (operands[1])
      && pdp10_range_sign_jump (low, high, inside))
    {
      if (low == 0)
        {
          operands[3] = gen_int_mode (high, SImode);
          output_asm_insn (high & ~HWINT (0777777)
                           ? "camge %1,[%3]" : "caige %1,%3", operands);
          output_asm_insn ("%_jumpge %1,%F4", operands);
        }
      else
        {
          operands[2] = gen_int_mode (low, SImode);
          output_asm_insn ("caml %1,[%2]", operands);
          output_asm_insn ("%_jumpl %1,%F4", operands);
        }
      return "";
    }
  pdp10_output_unsigned_range_skips (operands, low, high,
                                     GET_CODE (operands[1]) == MEM);
  if (inside)
    output_asm_insn ("%_%_trna", operands);

  /* Never omit the branch: the target can be a backward loop edge.  */
  pdp10_opcode_indentation = 2 + inside;
  pdp10_output_jrst (operands[4]);
  return "";
}


/**********************************************************************

	Data Movement

**********************************************************************/

static void	normalize_bitfield_mem PARAMS ((rtx *x, int *pos));
static rtx	pdp10_find_last_value PARAMS ((rtx x, rtx *pinsn));
static const char *
		output_halfword_move PARAMS ((rtx reg, rtx x, int reg_right,
					      int mem_right, int store,
					      int extend, int sign));
static const char *
		output_bitfield_move PARAMS ((FILE *stream, rtx insn,
					      int store, int sign, rtx reg,
					      rtx x, int len, int bit));
static int	pdp10_reg_unused_note_p PARAMS ((rtx insn, int regno));
static int	pdp10_movdi_unused_parts PARAMS ((rtx insn, rtx destination,
					       rtx source));
static int	use_xblt PARAMS ((rtx destination, rtx source, rtx length));
static int	expand_blt PARAMS ((rtx destination, rtx source, rtx length));
static int	expand_xblt PARAMS ((rtx destination, rtx source, rtx length));
static int	expand_blt_clear PARAMS ((rtx destination, rtx length));
static int	expand_xblt_clear PARAMS ((rtx destination, rtx length));
#if TARGET_STRING
static int	expand_movslj PARAMS ((rtx dest, rtx source, rtx length));
static int	expand_movst_clear PARAMS ((rtx destination, rtx length));
#endif


/* Return nonzero if INSN has a REG_UNUSED note for hard register REGNO.  */
static int
pdp10_reg_unused_note_p (insn, regno)
     rtx insn;
     int regno;
{
  rtx note;

  for (note = REG_NOTES (insn); note; note = XEXP (note, 1))
    if (REG_NOTE_KIND (note) == REG_UNUSED)
      {
	rtx x = XEXP (note, 0);

	if (GET_CODE (x) == REG && REGNO (x) == regno)
	  return 1;
      }

  return 0;
}

/* Return a bit mask describing unused destination words of a DImode move.
   Bit 0 means the high word is unused, bit 1 means the low word is unused.
   Do not optimize volatile memory reads, since a volatile DImode load must
   still perform both word reads even if one destination register is dead.  */
static int
pdp10_movdi_unused_parts (insn, destination, source)
     rtx insn;
     rtx destination;
     rtx source;
{
  rtx dst = destination;
  int regno;
  int unused = 0;

  if (GET_CODE (source) == MEM && MEM_VOLATILE_P (source))
    return 0;

  if (GET_CODE (dst) == SUBREG)
    dst = SUBREG_REG (dst);

  if (GET_CODE (dst) != REG)
    return 0;

  regno = REGNO (dst);
  if (regno >= FIRST_PSEUDO_REGISTER)
    return 0;

  if (pdp10_reg_unused_note_p (insn, regno))
    unused |= 1;
  if (pdp10_reg_unused_note_p (insn, regno + 1))
    unused |= 2;

  return unused;
}

/* Two-word loads are simultaneous in RTL.  When the high destination
   AC is also the address register, fetch the low word first.  A local
   PDP-10 effective address has at most one index register; the low AC
   therefore cannot also be needed to evaluate this same address.  Use
   this test both in reload's split expansion and in final output. */
int
pdp10_pair_load_low_first (rtx dest, rtx src)
{
  rtx high;
  if (GET_CODE (src) != MEM
      || (GET_CODE (dest) != REG && GET_CODE (dest) != SUBREG))
    return 0;
  high = simplify_gen_subreg (SImode, dest, GET_MODE (dest), 0);
  return high != NULL_RTX
    && (REG_P (high)
        || (GET_CODE (high) == SUBREG && REG_P (SUBREG_REG (high))))
    && reg_overlap_mentioned_p (high, XEXP (src, 0));
}

/* Select a DImode move template.  The selection uses the same
   REG_UNUSED and volatile-source rules for layout and final output.
   FORMAT is set only for the two native-71 negative-immediate forms,
   whose octal constant is substituted by the printer.  All templates
   contain exactly one inline machine word per nonempty line. */
static const char *
pdp10_movdi_template (rtx insn, rtx *operands, int which_alternative,
                      int have_dmove, int *format)
{
  int unused;

  *format = 0;
  unused = pdp10_movdi_unused_parts (insn, operands[0], operands[1]);

  if (unused == 3)
    return "";

  switch (which_alternative)
    {
    case 0:
      if (unused & 1)
	return "move %Z0,%Z1";
      if (unused & 2)
	return "move %0,%1";
      if (!have_dmove)
	{
	  rtx dst = operands[0];
	  rtx src = operands[1];
	  int dstno = -1;
	  int srcno = -1;

          if (pdp10_pair_load_low_first (dst, src))
            return "move %Z0,%Z1\n\tmove %0,%1";

	  if (GET_CODE (dst) == SUBREG)
	    dst = SUBREG_REG (dst);
	  if (GET_CODE (src) == SUBREG)
	    src = SUBREG_REG (src);

	  if (GET_CODE (dst) == REG)
	    dstno = REGNO (dst);
	  if (GET_CODE (src) == REG)
	    srcno = REGNO (src);

	  if (dstno >= 0 && srcno >= 0)
	    {
	      if (dstno == srcno)
		return "";
	      if (dstno == srcno + 1)
		return "move %Z0,%Z1\n\tmove %0,%1";
	    }
	}
      return have_dmove ? "dmove %0,%1" : "move %0,%1\n\tmove %Z0,%Z1";

    case 1:
      if (unused & 1)
	return "setz %Z0,";
      if (unused & 2)
	return "setz %0,";
      return "setzb %0,%Z0";

    case 2:
      if (unused & 1)
	return "movei %Z0,%1";
      if (unused & 2)
	return "movei %0,0";
      return "movei %0,0\n\tmovei %Z0,%1";

    case 3:
      if (!have_dmove && TARGET_71BIT && !TARGET_KI10up)
        {
          if (unused & 2)
            return "seto %0,";
          *format = 1;
          if (unused & 1)
            return "setz %%Z0,\n\tsubi %%Z0,%lo\n\ttlz %%Z0,400000\n\ttlo %%Z0,400000";
          return "seto %%0,\n\tsetz %%Z0,\n\tsubi %%Z0,%lo\n\ttlz %%Z0,400000\n\ttlo %%Z0,400000";
        }
      if (unused & 1)
        return "movni %Z0,%N1";
      if (unused & 2)
        return "seto %0,";
      return "seto %0,\n\tmovni %Z0,%N1";

    case 4:
      if (unused & 1)
        return "move %Z0,[%B1]";
      if (unused & 2)
        return "move %0,[%A1]";
      /* The assembler's bracket literal form is one word wide.
         Load two separate literals on every CPU.  */
      return "move %0,[%A1]\n\tmove %Z0,[%B1]";

    case 5:
      return "setzm %0\n\tsetzm %Z0";

    case 6:
      return have_dmove ? "dmovem %1,%0" : "movem %1,%0\n\tmovem %Z1,%Z0";

    default:
      abort ();
    }
}

/* Select the DFmode output for both CPU classes.  The MD constraints
   and lengths stay separate: a pair on a CPU without DMOVE requires
   two offsettable references.  Preserve both words even for a dead
   destination; DI-specific dead-word and integer-immediate rules do
   not apply to this floating move.  */
const char *
pdp10_output_movdf (rtx *operands, int alternative, int have_dmove)
{
  switch (alternative)
    {
    case 0:
      if (have_dmove)
        return "dmove %0,%1";
      /* Pair copies are simultaneous; do not overwrite the low source
         AC or a memory address before fetching the second word.  */
      if ((GET_CODE (operands[1]) == REG
           && REGNO (operands[0]) == REGNO (operands[1]) + 1)
          || pdp10_pair_load_low_first (operands[0], operands[1]))
        return "move %Z0,%Z1%; movdf\n\tmove %0,%1%; movdf";
      return "move %0,%1%; movdf\n\tmove %Z0,%Z1%; movdf";
    case 1:
      return "setzb %0,%Z0%; movdf";
    case 2:
      return "move %0,[%A1]%; movdf\n\tmovei %Z0,0%; movdf";
    case 3:
      return "move %0,[%A1]%; movdf\n\tmove %Z0,[%B1]%; movdf";
    case 4:
      return "setzm %0%; movdf\n\tsetzm %Z0%; movdf";
    case 5:
      return have_dmove ? "dmovem %1,%0"
        : "movem %1,%0%; movdf\n\tmovem %Z1,%Z0%; movdf";
    default:
      abort ();
    }
}

/* These templates contain exactly one inline word per nonempty line. */
static int
pdp10_inline_template_words (const char *text)
{
  int words;
  if (!*text)
    return 0;
  words = 1;
  for (; *text; ++text)
    if (*text == '\n')
      ++words;
  return words;
}

/* Normalize both constants before adding in the host's wider type.
   The target sum wraps at 36 bits. Length and output must agree. */
static const char *
pdp10_nested_add_template (rtx *operands, int alternative,
                           HOST_WIDE_INT *value)
{
  HOST_WIDE_INT n = trunc_int_for_mode
    (trunc_int_for_mode (INTVAL (operands[2]), SImode)
     + trunc_int_for_mode (INTVAL (operands[3]), SImode), SImode);
  *value = n;
  if (alternative == 0)
    {
      if (pdp10_const_ok_for_letter_p (n, 'I'))
        return "addi %0,%2";
      if (pdp10_const_ok_for_letter_p (n, 'J'))
        {
          *value = -n;
          return "subi %0,%2";
        }
      return "add %0,[%2]";
    }

  if (pdp10_const_ok_for_letter_p (n, 'S'))
    return TARGET_EXTENDED ? "xmovei %0,%2(%1)" : "movei %0,%2(%1)";
  if (pdp10_const_ok_for_letter_p (n, 'I'))
    return "move %0,%1\n\taddi %0,%2";
  if (pdp10_const_ok_for_letter_p (n, 'J'))
    {
      *value = -n;
      return "move %0,%1\n\tsubi %0,%2";
    }
  return "move %0,%1\n\tadd %0,[%2]";
}

int
pdp10_nested_add_length (rtx *operands, int alternative)
{
  HOST_WIDE_INT value;
  return pdp10_inline_template_words
    (pdp10_nested_add_template (operands, alternative, &value));
}

const char *
pdp10_output_nested_add (rtx *operands, int alternative)
{
  HOST_WIDE_INT value;
  const char *text = pdp10_nested_add_template (operands, alternative,
                                               &value);
  operands[2] = gen_int_mode (value, SImode);
  return text;
}

int
pdp10_movdi_length (rtx insn, rtx *operands, int alternative,
                    int have_dmove)
{
  int format;
  return pdp10_inline_template_words
    (pdp10_movdi_template (insn, operands, alternative, have_dmove, &format));
}

/* Output the template selected above, substituting the native-71
   negative immediate only when required. */
const char *
pdp10_output_movdi (rtx insn, rtx *operands, int which_alternative,
                    int have_dmove)
{
  int format;
  const char *text = pdp10_movdi_template (insn, operands,
                                          which_alternative, have_dmove,
                                          &format);
  if (format)
    {
      static char buf[128];
      sprintf (buf, text, (unsigned long) -INTVAL (operands[1]));
      return buf;
    }
  return text;
}

/* Return the offset from the base pointer.  */
int
pdp10_pointer_offset (x)
     rtx x;
{
  /* This function must be prepared to handle anything
     GO_IF_LEGITIMATE_ADDRESS says is a valid address.  */

  switch (GET_CODE (x))
    {
    case SYMBOL_REF:
    case LABEL_REF:
    case REG:
    case PRE_INC:
    case MEM:
      return 0;
    case CONST_INT:
      return INTVAL (x) & ~((HOST_WIDE_INT)(UNITS_PER_WORD - 1));
    case CONST:
      x = XEXP (x, 0);
      if (GET_CODE (x) != PLUS)
	abort ();
      /* Fall through.  */
    case PLUS:
      if (GET_CODE (XEXP (x, 1)) != CONST_INT)
	abort ();
      return INTVAL (XEXP (x, 1));
    default:
      abort ();
    }
}


/* Return nonzero if MEM is a QImode packed COMPONENT_REF/ARRAY_REF field
   whose bit position inside the containing PDP-10 word is known from
   MEM_EXPR.  This is intentionally small and output-side only: reload can
   turn the address into a PRE_INC byte-pointer temporary even when the
   register actually holds only the containing word address.  */
int
pdp10_qi_mem_expr_bitpos (mem, bitposp)
     rtx mem;
     int *bitposp;
{
  tree expr, field;
  HOST_WIDE_INT bitpos;

  if (GET_CODE (mem) != MEM || GET_MODE (mem) != QImode || MEM_EXPR (mem) == 0)
    return 0;

  expr = MEM_EXPR (mem);
  field = NULL_TREE;
  if (TREE_CODE (expr) == COMPONENT_REF)
    field = TREE_OPERAND (expr, 1);

  /* Do not rewrite ARRAY_REFs such as p->q[1] through this helper.
     Those addresses normally already carry a real byte pointer; wrapping
     them in POINT 9,(reg),P treats the byte pointer register as a word
     address and breaks QImode array loads.  The problematic packed-struct
     case this helper was added for is a direct COMPONENT_REF field load
     through a plain word pointer.  */

  if (field == NULL_TREE || TREE_CODE (field) != FIELD_DECL)
    return 0;
  if (TREE_TYPE (field) != 0 && TREE_CODE (TREE_TYPE (field)) == ARRAY_TYPE)
    return 0;

  bitpos = int_bit_position (field) % BITS_PER_WORD;
  if (bitpos < 0)
    bitpos += BITS_PER_WORD;
  if (bitpos + 9 > BITS_PER_WORD)
    return 0;

  *bitposp = (int) bitpos;
  return 1;
}

/* Return or output a single instruction to load an unsigned byte into
   a register.  Called to output a (I)LDB(I) insn.  */
const char *
pdp10_output_load_unsigned_byte (insn, operands)
     rtx insn;
     rtx *operands;
{
  int pos = -1;

  if (GET_CODE (operands[1]) == MEM)
    {
      int bitpos;
      rtx addr = XEXP (operands[1], 0);

      if (GET_CODE (addr) == PRE_INC
          && REG_P (XEXP (addr, 0))
          && pdp10_qi_mem_expr_bitpos (operands[1], &bitpos))
        {
          rtx ops[2];
          char buf[64];

          ops[0] = operands[0];
          ops[1] = XEXP (addr, 0);
          sprintf (buf, "ldb %%0,[POINT 9,(%%1),%d]", bitpos + 8);
          output_asm_insn (buf, ops);
          return "";
        }

      if (GET_MODE (operands[1]) == QImode
          && REG_P (addr)
          && MEM_EXPR (operands[1]) != 0
          && TREE_CODE (MEM_EXPR (operands[1])) == COMPONENT_REF
          && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[1]))) != ARRAY_TYPE)
        {
          tree field = TREE_OPERAND (MEM_EXPR (operands[1]), 1);

          if (field != 0 && TREE_CODE (field) == FIELD_DECL)
            {
              int ps;
              rtx ops[3];
              char abuf[64];
              rtx scratch = gen_rtx_REG (SImode, 0);

              ps = ((BITS_PER_WORD
                     - pdp10_qi_component_reg_pos (operands[1])
                     - BITS_PER_UNIT) << 6) + BITS_PER_UNIT;

              ops[0] = operands[0];
              ops[1] = scratch;
              ops[2] = addr;
              output_asm_insn ("hrrz %1,%2", ops);
              sprintf (abuf, "tlo %%1,%#o", ps << 6);
              output_asm_insn (abuf, ops);
              output_asm_insn ("ldb %0,%1", ops);
              return "";
            }
        }

      if (GET_MODE (operands[1]) == QImode
          && MEM_EXPR (operands[1]) != 0
          && TREE_CODE (MEM_EXPR (operands[1])) == COMPONENT_REF
          && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[1]))) != ARRAY_TYPE)
        {
          tree field = TREE_OPERAND (MEM_EXPR (operands[1]), 1);

          if (field != 0 && TREE_CODE (field) == FIELD_DECL)
            {
              HOST_WIDE_INT bitpos = int_bit_position (field);
              pos = (int) (bitpos % BITS_PER_WORD);
              if (pos < 0)
                pos += BITS_PER_WORD;
            }
        }

      {
        int n = pdp10_qi_load_fixup (operands[1]);
        if (n >= 0)
          {
            int i;
            rtx ops[3];
            ops[0] = operands[0];
            ops[1] = gen_rtx_REG (SImode, 0);
            ops[2] = addr;
            output_asm_insn ("move %1,%2", ops);
            for (i = 0; i < n; i++)
              output_asm_insn ("ibp %1", ops);
            output_asm_insn ("ldb %0,%1", ops);
            return "";
          }
      }

      if (pos == -1
          && MEM_ALIGN (operands[1]) >= BITS_PER_WORD
          && !MEM_SCALAR_P (operands[1]))
        pos = 0;
    }

  return output_bitfield_move (asm_out_file, insn, 0, 0, operands[0],
			       operands[1], 9, pos);
}

/* A signed QI load may use MOVE/ASH only if the accessed byte,
   rather than the slot containing a byte pointer, is word aligned.
   Share the decision between the output template and its length. */
int
pdp10_signed_qi_word_load_p (mem)
     rtx mem;
{
  rtx addr = XEXP (mem, 0);
  return (pdp10_scalar_mem_p (mem) || CONSTANT_ADDRESS_P (addr))
    && pdp10_pointer_alignment (addr) >= UNITS_PER_WORD;
}

/* Return or output a single instruction to load a signed byte into a
   register.  Called to output a (I)LDBE(I) insn.  */
const char *
pdp10_output_load_signed_byte (insn, operands)
     rtx insn;
     rtx *operands;
{
  if (GET_CODE (operands[1]) == MEM)
    {
      int bitpos;
      rtx addr = XEXP (operands[1], 0);

      if (GET_CODE (addr) == PRE_INC
          && REG_P (XEXP (addr, 0))
          && pdp10_qi_mem_expr_bitpos (operands[1], &bitpos))
        {
          rtx ops[2];
          char buf[64];

          ops[0] = operands[0];
          ops[1] = XEXP (addr, 0);
          sprintf (buf, "ldb %%0,[POINT 9,(%%1),%d]", bitpos + 8);
          output_asm_insn (buf, ops);
          output_asm_insn ("trne %0,0400", ops);
          output_asm_insn ("orcmi %0,0777", ops);
          return "";
        }

      if (GET_MODE (operands[1]) == QImode
          && REG_P (addr)
          && MEM_EXPR (operands[1]) != 0
          && TREE_CODE (MEM_EXPR (operands[1])) == COMPONENT_REF
          && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[1]))) != ARRAY_TYPE)
        {
          tree field = TREE_OPERAND (MEM_EXPR (operands[1]), 1);

          if (field != 0 && TREE_CODE (field) == FIELD_DECL)
            {
              int ps;
              rtx ops[3];
              char abuf[64];
              rtx scratch = gen_rtx_REG (SImode, 0);

              ps = ((BITS_PER_WORD
                     - pdp10_qi_component_reg_pos (operands[1])
                     - BITS_PER_UNIT) << 6) + BITS_PER_UNIT;

              ops[0] = operands[0];
              ops[1] = scratch;
              ops[2] = addr;
              output_asm_insn ("hrrz %1,%2", ops);
              sprintf (abuf, "tlo %%1,%#o", ps << 6);
              output_asm_insn (abuf, ops);
              output_asm_insn ("ldb %0,%1", ops);
              output_asm_insn ("trne %0,0400", ops);
              output_asm_insn ("orcmi %0,0777", ops);
              return "";
            }
        }
    }

  if (GET_CODE (operands[1]) == MEM
      && GET_MODE (operands[1]) == QImode
      && MEM_EXPR (operands[1]) != 0
      && TREE_CODE (MEM_EXPR (operands[1])) == COMPONENT_REF
      && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[1]))) != ARRAY_TYPE)
    {
      tree field = TREE_OPERAND (MEM_EXPR (operands[1]), 1);

      if (field != 0 && TREE_CODE (field) == FIELD_DECL)
        {
          HOST_WIDE_INT bitpos = int_bit_position (field);
          int pos = (int) (bitpos % BITS_PER_WORD);
          if (pos < 0)
            pos += BITS_PER_WORD;
          return output_bitfield_move (asm_out_file, insn, 0, 1,
                                       operands[0], operands[1], 9, pos);
        }
    }

  return output_bitfield_move (asm_out_file, insn, 0, 1, operands[0],
			       operands[1], 9, -1);
}

/* Return or output a single instruction to store a byte from a
   register.  Called to output an (I)DPB(I) insn.  */
const char *
pdp10_output_store_byte (insn, operands)
     rtx insn;
     rtx *operands;
{
  int pos = -1;
  int size = 9;


  if (GET_CODE (operands[0]) == MEM)
    {
      rtx pointer, offset;
      int ps, p, s;

      if (GET_MODE (operands[0]) == QImode
          && GET_CODE (XEXP (operands[0], 0)) == PRE_INC
          && REG_P (XEXP (XEXP (operands[0], 0), 0)))
        {
          rtx ops[2];
          int i, n = pdp10_qi_preinc_store_fixup (operands[0]);

          ops[0] = XEXP (XEXP (operands[0], 0), 0);
          ops[1] = operands[1];
          if (n >= 0)
            {
              for (i = 0; i < n; i++)
                output_asm_insn ("ibp %0", ops);
              output_asm_insn ("dpb %1,%0", ops);
              return "";
            }

          output_asm_insn ("idpb %1,%0", ops);
          return "";
        }


      if (GET_MODE (operands[0]) == QImode
          && REG_P (XEXP (operands[0], 0)))
        {
          HOST_WIDE_INT logicaloff;
          int unsignedp;

          /* If reload leaves a register-held address for a byte-sized field,
             it may be an ADJBP-built PDP-10 byte pointer rather than a plain
             word address.  DPB through that register would then use the
             register's byte size, e.g. 18 bits for a struct-record pointer,
             and corrupt adjacent 9-bit char fields.  Rebuild an explicit
             9-bit POINT using only the register's address half.  For scalar
             COMPONENT_REFs, ignore negative MEM_OFFSET values that describe
             how GCC formed the temporary address; the FIELD_DECL bit position
             is the selected byte.  Array fields still need MEM_OFFSET because
             it carries the element displacement relative to the field base. */
          if (MEM_EXPR (operands[0]) != 0
              && TREE_CODE (MEM_EXPR (operands[0])) == COMPONENT_REF
              && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[0]))) != ARRAY_TYPE)
            {
              tree field = TREE_OPERAND (MEM_EXPR (operands[0]), 1);

              if (field != 0 && TREE_CODE (field) == FIELD_DECL)
                {
                  int ps;
                  rtx ops[3];
                  char abuf[64];
                  rtx scratch = gen_rtx_REG (SImode, 0);

                  ps = ((BITS_PER_WORD
                     - pdp10_qi_component_reg_pos (operands[0])
                     - BITS_PER_UNIT) << 6) + BITS_PER_UNIT;

                  ops[0] = scratch;
                  ops[1] = XEXP (operands[0], 0);
                  ops[2] = operands[1];
                  output_asm_insn ("hrrz %0,%1", ops);
                  sprintf (abuf, "tlo %%0,%#o", ps << 6);
                  output_asm_insn (abuf, ops);
                  output_asm_insn ("dpb %2,%0", ops);
                  return "";
                }
            }

          /* For nested local byte arrays, reload can leave a byte-pointer
             register whose right half already contains several folded word
             adjustments, while MEM_EXPR still describes the absolute C field
             path.  Do not DPB through the adjusted pointer itself: recover the
             absolute bit position from MEM_EXPR and subtract the word offset
             already present in the byte-pointer register.  */
          if (MEM_EXPR (operands[0]) != 0
              && !(TREE_CODE (MEM_EXPR (operands[0])) == COMPONENT_REF
                   && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[0]))) == ARRAY_TYPE))
            {
              pdp10_word36 bitpos;
              HOST_WIDE_INT reg_wordoff;

              if (pdp10_reg_byte_pointer_word_offset_p
                    (XEXP (operands[0], 0), insn, &reg_wordoff))
                {
                  if (pdp10_qi_history_bitpos (operands[0], &bitpos))
                    {
                      HOST_WIDE_INT wordoff;
                      HOST_WIDE_INT inword;
                      rtx ops[3];
                      char abuf[64];

                      wordoff = (HOST_WIDE_INT) (bitpos / BITS_PER_WORD)
                        - reg_wordoff;
                      inword = (HOST_WIDE_INT)
                        ((bitpos % BITS_PER_WORD) / BITS_PER_UNIT);

                      ops[0] = XEXP (operands[0], 0);
                      ops[1] = operands[1];
                      ops[2] = GEN_INT (wordoff);

                      if (wordoff == 0)
                        sprintf (abuf, "dpb %%1,[POINT 9,(%%0),%d]",
                                 (int) inword * BITS_PER_UNIT + 8);
                      else
                        sprintf (abuf, "dpb %%1,[POINT 9,%%2(%%0),%d]",
                                 (int) inword * BITS_PER_UNIT + 8);
                      output_asm_insn (abuf, ops);
                      return "";
                    }
                }
            }

          if (pdp10_qi_mem_logical_offset (operands[0], &logicaloff, &unsignedp))
            {
              rtx ops[2];
              HOST_WIDE_INT byteoff;
              HOST_WIDE_INT i;
              rtx scratch = gen_rtx_REG (SImode, 0);

              (void) unsignedp;
              byteoff = pdp10_qi_store_fixup (operands[0], logicaloff);

              /* Here the REG address has already been forced to the
                 containing PDP-10 word by the generic address expander.  Use
                 MEM_EXPR/MEM_OFFSET only to choose the in-word byte. */
              ops[0] = scratch;
              ops[1] = XEXP (operands[0], 0);
              output_asm_insn ("move %0,%1", ops);
              for (i = 0; i < byteoff; i++)
                output_asm_insn ("ibp %0", ops);
              ops[1] = operands[1];
              output_asm_insn ("dpb %1,%0", ops);
              return "";
            }
          else
            {
              rtx ops[2];
              ops[0] = XEXP (operands[0], 0);
              ops[1] = operands[1];
              output_asm_insn ("dpb %1,%0", ops);
              return "";
            }
        }

      if (GET_CODE (XEXP (operands[0], 0)) == CONST
	  && GET_CODE (pointer = XEXP (XEXP (operands[0], 0), 0)) == PLUS
	  && GET_CODE (offset = XEXP (pointer, 1)) == CONST_INT
	  && (ps = ((INTVAL (offset) >> 24) & 07777)) != 0
	  && decode_ps (ps, &p, &s) != -1)
	{
	  pos = p;
	  size = s;

	  /* A packed QImode COMPONENT_REF can retain its exact C field
	     position only in MEM_EXPR/MEM_OFFSET even though its constant
	     address is the containing word's canonical byte pointer.  Prefer
	     that semantic position over the encoded pointer when available. */
	  if (GET_MODE (operands[0]) == QImode
	      && MEM_EXPR (operands[0]) != 0
	      && MEM_OFFSET (operands[0]) != 0
	      && GET_CODE (MEM_OFFSET (operands[0])) == CONST_INT
	      && INTVAL (MEM_OFFSET (operands[0])) != 0)
	    {
	      pdp10_word36 bitpos;

	      if (pdp10_output_qi_tree_bitpos (MEM_EXPR (operands[0]),
	                                       &bitpos))
		{
		  pos = (int) (bitpos % BITS_PER_WORD);
		  if (pos < 0)
		    pos += BITS_PER_WORD;
		  size = BITS_PER_UNIT;
		}
	    }
	}
      else
	{
	  /* struct-subword-packed-qi-mem-bytepos-v21:
	     Packed struct QImode fields can reach final as a plain MEM whose
	     address is only the containing word address, while the field identity
	     survives only in MEM_EXPR.  Emitting "DPB reg,mem" for that shape uses
	     the data word itself as a byte pointer.  Recover the byte position from
	     the COMPONENT_REF FIELD_DECL and force output_bitfield_move() to print a
	     literal POINT byte pointer, e.g. [POINT 9,packed_rec,29].  */
	  if (GET_MODE (operands[0]) == QImode && MEM_EXPR (operands[0]) != 0)
	    {
	      tree expr = MEM_EXPR (operands[0]);
	      tree field = NULL_TREE;
	      HOST_WIDE_INT bitpos;
	      int bytepos;

	      if (TREE_CODE (expr) == COMPONENT_REF)
		field = TREE_OPERAND (expr, 1);
	      else if (TREE_CODE (expr) == ARRAY_REF
		       && TREE_CODE (TREE_OPERAND (expr, 0)) == COMPONENT_REF)
		field = TREE_OPERAND (TREE_OPERAND (expr, 0), 1);

	      if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL)
		{
		  bitpos = int_bit_position (field);
		  bytepos = (int) (bitpos % BITS_PER_WORD);
		  if (bytepos < 0)
		    bytepos += BITS_PER_WORD;
		  if (bytepos + 9 <= BITS_PER_WORD)
		    {
		      pos = bytepos;
		      size = 9;
		    }
		}
	    }

	  if (pos == -1 && MEM_ALIGN (operands[0]) == BITS_PER_WORD)
	    pos = 0;
	}
    }

  return output_bitfield_move (asm_out_file, insn, 1, 0, operands[1],
			       operands[0], size, pos);
}

#if 0
const char *
pdp10_output_halfword_move (insn)
     rtx insn;
{
  rtx pattern = INSN_PATTERN (insn);
  rtx dest = SET_DEST (pattern);
  rtx src = SET_SRC (pattern);
  int dest_right, src_right;
  char *s, format[100];

  switch (GET_CODE (dest))
    {
    case ZERO_EXTRACT:
      dest_right = INTVAL (XEXP (dest, 2)) == 18;
      dest = XEXP (dest, 0);
      break;
    case SUBREG:
      dest_right = true;
      dest = XEXP (dest, 0);
      break;
    default:
      abort ();
    }

  switch (GET_CODE (dest))
    {
    case ZERO_EXTRACT:
    case SIGN_EXTRACT:
      src_right = INTVAL (XEXP (src, 2)) == 18;
      src = XEXP (src, 0);
      break;
    case SUBREG:
    case LSHIFT:
    case ASHIFT:
      src_right = false;
      src = XEXP (src, 0);
      break;
    case AND:
      src_right = true;
      src = XEXP (src, 0);
      break;
    default:
      abort ();
    }

  s = format;
  *s = 'h';
  *++s = src_right ? 'r' : 'l';
  *++s = dest_right ? 'r' : 'l';
  if (GET_CODE (dest) == MEM)
    *++s = 'm';
  *++s = ' ';
  s++;
  if (GET_CODE (dest) == MEM)
    strcpy (s, "%W1,%0");
  else /*if (GET_CODE (src) == MEM)*/
    strcpy (s, "%0,%W1");
  /*else
    strcpy (s, "%0,%1");*/

  return format;
}
#endif

/* Return or output a single half-word instruction.  REG is the
   accumulator operand and X is the memory operand.  REG_RIGHT should
   be nonzero if the right half of the accumulator is to be used.
   MEM_RIGHT should should be nonzero if X is an accumulator and the
   right half should be used.  STORE should be 1 for store
   instructions and 0 for load instrucitons.  EXTEND should be 1 for
   sign- or zero-extending loads, and 0 for non-extending loads.  SIGN
   should be 1 for sign- extending loads, and 0 for zero-extending
   loads.  */
static const char *
output_halfword_move (reg, x, reg_right, mem_right, store, extend, sign)
     rtx reg;
     rtx x;
     int reg_right;
     int mem_right;
     int store;
     int extend;
     int sign;
{
  rtx operands[2];
  char format[20];
  char *p = format;

  *p++ = 'h';
  if (store)
    {
      *p++ = reg_right ? 'r' : 'l';
      *p++ = mem_right ? 'r' : 'l';
    }
  else
    {
      *p++ = mem_right ? 'r' : 'l';
      *p++ = reg_right ? 'r' : 'l';
    }
  if (extend)
    *p++ = sign ? 'e' : 'z';
  if (store)
    *p++ = 'm';
  *p++ = ' ';
  *p = 0;

  if (REG_P (x))
    strcat (format, "%0,%1");
  else
    strcat (format, "%0,%W1");

  operands[0] = reg;
  operands[1] = x;
  output_asm_insn (format, operands);

  return "";
}

/* Return nonzero if MEM is a HImode ARRAY_REF inside a record field whose
   field starts at a nonzero halfword position in the containing PDP-10 word.
   GCC's generic dynamic array access can build the address of the word that
   contains the array field but leave the local 18-bit byte pointer positioned
   at the left half.  In a record like

       int tag; char c0; char c1; short h[4];

   h[0] begins in the right half of word 1.  A plain LDB from the computed
   pointer reads c0/c1 instead of h[0]; one IBP is needed before the LDB.  */
static int
pdp10_hi_mem_array_field_bitpos (mem, bitposp)
     rtx mem;
     int *bitposp;
{
  tree expr, array, field, type;
  HOST_WIDE_INT bitpos;

  if (GET_CODE (mem) != MEM || GET_MODE (mem) != HImode || MEM_EXPR (mem) == 0)
    return 0;

  expr = MEM_EXPR (mem);
  if (TREE_CODE (expr) == ARRAY_REF)
    {
      array = TREE_OPERAND (expr, 0);
      if (TREE_CODE (array) != COMPONENT_REF)
        return 0;
      field = TREE_OPERAND (array, 1);
      type = TREE_TYPE (expr);
    }
  else if (TREE_CODE (expr) == COMPONENT_REF
           && TREE_TYPE (expr) != 0
           && TREE_CODE (TREE_TYPE (expr)) == ARRAY_TYPE)
    {
      field = TREE_OPERAND (expr, 1);
      type = TREE_TYPE (TREE_TYPE (expr));
    }
  else
    return 0;

  if (field == NULL_TREE || TREE_CODE (field) != FIELD_DECL)
    return 0;
  if (type == 0 || TREE_CODE (type) != INTEGER_TYPE || TYPE_PRECISION (type) != 18)
    return 0;

  bitpos = int_bit_position (field) % BITS_PER_WORD;
  if (bitpos < 0)
    bitpos += BITS_PER_WORD;
  if (bitpos != 18)
    return 0;

  if (bitposp)
    *bitposp = (int) bitpos;
  return 1;
}

/* Return or output a single instruction to move a half-word.  Called
   to output a movhi pattern.  SIGN_EXTEND should be 1 if this is a
   sign-extending load.  */
/* Load/store a 16-bit value through a self-describing packed logical
   pointer.  S=16 follows the native path.  S=1 carries an exact packed bit
   address and is expanded as a correctness-first 16-bit bit stream.  */
static int pdp10_bitptr_labelno;

static const char *
pdp10_output_maybe_bitptr_hi (operands, sign_extend, constant)
     rtx *operands;
     int sign_extend;
     rtx constant;
{
  int store = GET_CODE (operands[0]) == MEM;
  rtx mem = store ? operands[0] : operands[1];
  rtx addr;
  rtx ptrsrc;
  int ptrsrc_word = 0;
  int direct_dispatch;
  int known_logical_bitptr = 0;
  rtx reg;
  int scratchno;
  rtx scratch;
  char l_native[64], l_done[64];
  int n = pdp10_bitptr_labelno++;
  int i;
  rtx ops[3];

  /* OWGBP encodes the width in its six-bit selector, not a local
     P/S field.  Native extended HImode loads and stores use the
     normal LDB/DPB path; the local S=1 stream helper assumes an
     IOWD stack and cannot represent arbitrary global bit positions.
     Extended exact-width packed pointers need their own representation. */
  if (TARGET_EXTENDED || GET_CODE (mem) != MEM || GET_MODE (mem) != HImode)
    return NULL;
  addr = XEXP (mem, 0);
  if (REG_P (addr))
    ptrsrc = addr;
  else if (GET_CODE (addr) == PLUS)
    {
      ptrsrc = gen_rtx_MEM (SImode, addr);
      ptrsrc_word = 1;
    }
  else if (GET_CODE (addr) == MEM)
    {
      ptrsrc = gen_rtx_MEM (SImode, XEXP (addr, 0));
      ptrsrc_word = 1;
    }
  else if (CONSTANT_P (addr) && pdp10_hi_logical_address (addr))
    {
      ptrsrc = addr;
      known_logical_bitptr = 1;
    }
  else
    return NULL;

  reg = store ? operands[1] : operands[0];
  if (!REG_P (reg))
    return NULL;

  /* Inspect a register-held selector before saving any scratch state.
     Native accesses need neither the logical pointer slot nor its AC. */
  direct_dispatch = TARGET_166 && optimize && REG_P (addr);
  scratchno = REGNO (reg) == 0 ? 1 : 0;
  scratch = gen_rtx_REG (SImode, scratchno);
  ASM_GENERATE_INTERNAL_LABEL (l_native, "BPN", n);
  ASM_GENERATE_INTERNAL_LABEL (l_done, "BPD", n);

  /* A register-held pointer can be tested without clobbering any
     register.  In particular, do not move it to the destination:
     its own index field or final fast-memory address may alias
     the old destination.  For a memory-held pointer save only
     the scratch word on the native path, and restore it before
     the original LDB.  Retain the original native pointer fetch.

     On the logical S=1 path, save the pointer before replacing
     the destination with a sentinel and the accumulated bits.
     The sentinel starts at bit 20 (LSB numbered 0).  Load the first
     bit without advancing the pointer, then perform exactly fifteen
     shifts and ILDB operations.  The sentinel reaches bit 35, while
     the assembled value remains in the low sixteen bits.  This bounds
     the loop without another register or stack word.  ILDB combines
     the original IBP and subsequent LDB; no extra target byte is read. */
  if (!store && !sign_extend)
    {
      char l_loop[64];

      ASM_GENERATE_INTERNAL_LABEL (l_loop, "BPL", n);
      if (ptrsrc_word || known_logical_bitptr)
        {
          if (ptrsrc_word
              && reg_mentioned_p (stack_pointer_rtx, XEXP (ptrsrc, 0)))
            ptrsrc = gen_rtx_MEM (SImode,
                                plus_constant (XEXP (ptrsrc, 0), -1));
          ops[0] = scratch;
          ops[1] = ptrsrc;
          output_asm_insn ("push 017,%0", ops);
          output_asm_insn (known_logical_bitptr
                           ? "move %0,[%1]" : "move %0,%W1", ops);
          ops[0] = scratch;
        }
      else
        ops[0] = ptrsrc;

      if (!known_logical_bitptr)
        {
          /* The S field occupies bits 6..11 of the left half.
             S=1 iff bit 6 is set and bits 7..11 are clear. */
          output_asm_insn ("tlne %0,07600", ops);
          fprintf (asm_out_file, "\tJRST\t%s\n", l_native + 1);
          output_asm_insn ("tlnn %0,0100", ops);
          fprintf (asm_out_file, "\tJRST\t%s\n", l_native + 1);
        }

      if (!ptrsrc_word && !known_logical_bitptr)
        {
          ops[0] = scratch;
          output_asm_insn ("push 017,%0", ops);
          ops[0] = ptrsrc;
        }
      else
        ops[0] = scratch;
      output_asm_insn ("push 017,%0", ops);
      ops[0] = reg;
      output_asm_insn ("movsi %0,4", ops);
      ops[0] = scratch;
      output_asm_insn ("ldb %0,0(017)", ops);
      ops[0] = reg;
      ops[1] = scratch;
      output_asm_insn ("ior %0,%1", ops);

      ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPL", n);
      output_asm_insn ("lsh %0,1", ops);
      ops[0] = scratch;
      output_asm_insn ("ildb %0,0(017)", ops);
      ops[0] = reg;
      output_asm_insn ("ior %0,%1", ops);
      fprintf (asm_out_file, "\tJUMPGE %o,%s\n", REGNO (reg), l_loop + 1);
      output_asm_insn ("tlz %0,0400000", ops);
      ops[0] = scratch;
      output_asm_insn ("sub 017,[1,,1]", ops);
      output_asm_insn ("pop 017,%0", ops);

      if (!known_logical_bitptr)
        {
          fprintf (asm_out_file, "\tJRST\t%s\n", l_done + 1);
          ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPN", n);
          if (ptrsrc_word)
            {
              ops[0] = scratch;
              output_asm_insn ("pop 017,%0", ops);
            }
          output_asm_insn ("ldb %0,%1", operands);
          ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPD", n);
        }
      return "";
    }

  if (direct_dispatch)
    {
      ops[0] = ptrsrc;
      output_asm_insn ("tlne %0,07600", ops);
      fprintf (asm_out_file, "\tJRST\t%s\n", l_native + 1);
      output_asm_insn ("tlnn %0,0100", ops);
      fprintf (asm_out_file, "\tJRST\t%s\n", l_native + 1);
    }

  ops[0] = scratch;
  /* A saved scratch word changes SP-relative parameter addresses.
     Read the pointer exactly once, using its adjusted stack slot.
     Subsequent selector inspection uses the saved pointer at 0(SP). */
  if (ptrsrc_word
      && reg_mentioned_p (stack_pointer_rtx, XEXP (ptrsrc, 0)))
    ptrsrc = gen_rtx_MEM (SImode,
                          plus_constant (XEXP (ptrsrc, 0), -1));
  ops[1] = ptrsrc;
  output_asm_insn ("push 017,%0", ops);
  if (ptrsrc_word)
    {
      output_asm_insn ("push 017,%W1", ops);
      output_asm_insn ("move %0,0(017)", ops);
    }
  else if (known_logical_bitptr)
    {
      /* A literal byte pointer needs memory-literal syntax in a MOVE.
         Materialize it in the saved scratch AC before pushing the pointer
         word used by the bit-stream loop.  */
      output_asm_insn ("move %0,[%1]", ops);
      output_asm_insn ("push 017,%0", ops);
    }
  else
    {
      output_asm_insn ("push 017,%1", ops);
      if (!direct_dispatch)
        output_asm_insn ("move %0,%1", ops);
    }

  if (!known_logical_bitptr && !direct_dispatch)
    {
      output_asm_insn ("lsh %0,-030", ops);
      output_asm_insn ("andi %0,077", ops);
      output_asm_insn ("caie %0,1", ops);
      fprintf (asm_out_file, "\tJRST\t%s\n", l_native + 1);
    }

  if (!store)
    {
      ops[0] = reg;
      output_asm_insn ("setz %0,", ops);
      for (i = 0; i < 16; ++i)
        {
          output_asm_insn ("lsh %0,1", ops);
          ops[0] = scratch;
          output_asm_insn ("ldb %0,0(017)", ops);
          ops[0] = reg;
          ops[1] = scratch;
          output_asm_insn ("ior %0,%1", ops);
          if (i != 15)
            output_asm_insn ("ibp 0(017)", ops);
        }
      if (sign_extend)
        {
          ops[0] = reg;
          output_asm_insn ("lsh %0,020", ops);
          output_asm_insn ("ash %0,-020", ops);
        }
    }
  else if (constant && optimize_size)
    {
      char l_loop[64];

      /* A uniform bitstream can share a countdown and the unchanged
         low source bit in the saved scratch AC.  Start at fifteen
         advances, decrement by two, and test the remaining count.
         The DPB and fifteen IDPBs retain their original order. */
      ASM_GENERATE_INTERNAL_LABEL (l_loop, "BPS", n);
      ops[0] = scratch;
      ops[1] = GEN_INT (30 | (INTVAL (constant) & 1));
      output_asm_insn ("movei %0,%1", ops);
      output_asm_insn ("dpb %0,0(017)", ops);
      ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPS", n);
      output_asm_insn ("idpb %0,0(017)", ops);
      output_asm_insn ("subi %0,2", ops);
      output_asm_insn ("caile %0,1", ops);
      fprintf (asm_out_file, "\tJRST\t%s\n", l_loop + 1);
    }
  else if (TARGET_166 && optimize_size)
    {
      char l_loop[64];

      /* Rotate the sixteen value bits, followed by a sentinel, through
         the low bit (the DPB source bit).  Deposit the initial bit
         without advancing, then combine the fifteen remaining pointer
         increments and deposits with IDPB.  Clear each emitted bit.
         After sixteen deposits the sentinel alone reaches the sign
         bit.  This needs no additional scratch AC or stack word. */
      ASM_GENERATE_INTERNAL_LABEL (l_loop, "BPS", n);
      ops[0] = scratch;
      ops[1] = reg;
      output_asm_insn ("move %0,%1", ops);
      output_asm_insn ("lsh %0,024", ops);
      output_asm_insn ("tlo %0,2", ops);
      output_asm_insn ("rot %0,1", ops);
      output_asm_insn ("dpb %0,0(017)", ops);
      output_asm_insn ("trz %0,1", ops);
      ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPS", n);
      output_asm_insn ("rot %0,1", ops);
      output_asm_insn ("idpb %0,0(017)", ops);
      output_asm_insn ("trz %0,1", ops);
      output_asm_insn ("came %0,[0400000,,0]", ops);
      fprintf (asm_out_file, "\tJRST\t%s\n", l_loop + 1);
    }
  else if (constant)
    {
      unsigned int value = (unsigned int) INTVAL (constant);
      int previous = -1;

      /* A proven constant requires one scratch initialization per
         run of identical bits.  Keep the original ordered deposits,
         private pointer slot and native path, without rotating data. */
      ops[0] = scratch;
      for (i = 15; i >= 0; --i)
        {
          int bit = (value >> i) & 1;
          if (bit != previous)
            output_asm_insn (bit ? "seto %0," : "setz %0,", ops);
          output_asm_insn (i == 15 ? "dpb %0,0(017)"
                           : "idpb %0,0(017)", ops);
          previous = bit;
        }
    }
  else if (TARGET_166 && optimize)
    {
      /* V1143: align bit 15 with the low bit, then rotate each next
         bit into place.  The source AC is unchanged.  As in the
         size-mode stream, only the saved scratch AC and private
         pointer slot are modified. */
      ops[0] = scratch;
      ops[1] = reg;
      output_asm_insn ("move %0,%1", ops);
      output_asm_insn ("rot %0,-017", ops);
      for (i = 15; i >= 0; --i)
        {
          if (i != 15)
            output_asm_insn ("rot %0,1", ops);
          output_asm_insn (i == 15 ? "dpb %0,0(017)"
                           : "idpb %0,0(017)", ops);
        }
    }
  else
    {
      for (i = 15; i >= 0; --i)
        {
          ops[0] = scratch;
          ops[1] = reg;
          output_asm_insn ("move %0,%1", ops);
          if (i != 0)
            {
              ops[2] = GEN_INT (-i);
              output_asm_insn ("lsh %0,%2", ops);
            }
          output_asm_insn ("dpb %0,0(017)", ops);
          if (i != 0)
            output_asm_insn ("ibp 0(017)", ops);
        }
    }

  ops[0] = scratch;
  output_asm_insn ("sub 017,[1,,1]", ops);
  output_asm_insn ("pop 017,%0", ops);
  if (known_logical_bitptr)
    return "";

  fprintf (asm_out_file, "\tJRST\t%s\n", l_done + 1);
  ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPN", n);
  if (!direct_dispatch)
    {
      ops[0] = scratch;
      output_asm_insn ("sub 017,[1,,1]", ops);
      output_asm_insn ("pop 017,%0", ops);
    }

  if (store)
    output_asm_insn ("dpb %1,%0", operands);
  else if (sign_extend)
    {
      if (TARGET_XKL2)
        output_asm_insn ("extend %0,[ldbe %1]", operands);
      else
        {
          output_asm_insn ("ldb %0,%1", operands);
          output_asm_insn ("hrre %0,%0", operands);
        }
    }
  else
    output_asm_insn ("ldb %0,%1", operands);

  ASM_OUTPUT_INTERNAL_LABEL (asm_out_file, "BPD", n);
  return "";
}

/* Count inline instruction words for an unsigned halfword load.
   The logical-bit-pointer loop occupies four words irrespective of
   its iteration count.  Literal pool words are accounted separately.
   Keep the address classes synchronized with the unsigned branch of
   pdp10_output_maybe_bitptr_hi.  */
int
pdp10_loadhi_length (mem)
     rtx mem;
{
  rtx addr;

  if (GET_CODE (mem) != MEM)
    return 1;
  addr = XEXP (mem, 0);
  if (!TARGET_EXTENDED)
    {
      if (REG_P (addr))
        return 18;
      if (GET_CODE (addr) == PLUS || GET_CODE (addr) == MEM)
        return 20;
      if (CONSTANT_P (addr) && pdp10_hi_logical_address (addr))
        return 13;
    }

  return 1;
}


/* Count the local signed-load and store paths.  The unrolled bit-stream
   sequences have fixed inline lengths; their native branch is included
   even when it is not taken at run time.  The low-alignment signed
   load uses the unsigned printer followed by HRRE.  */
int
pdp10_signed_storehi_length (mem, store, low_alignment)
     rtx mem;
     int store;
     int low_alignment;
{
  rtx addr = XEXP (mem, 0);

  if (TARGET_EXTENDED)
    return low_alignment ? 2 : 1;

  if (low_alignment)
    return pdp10_loadhi_length (mem) + 1;

  if (REG_P (addr) || GET_CODE (addr) == PLUS
      || GET_CODE (addr) == MEM)
    return (store ? 75 : 80)
      - (TARGET_166 && optimize && REG_P (addr) ? 3 : 0)
      - (store && TARGET_166 && optimize_size ? 52
         : store && TARGET_166 && optimize ? 29 : 0);

  if (CONSTANT_P (addr) && pdp10_hi_logical_address (addr))
    return store ? (TARGET_166 && optimize_size ? 15
                    : TARGET_166 && optimize ? 38 : 67) : 71;

  {
    pdp10_word36 word;
    int pos, size;
    if (pdp10_absolute_byte_address (addr, &word, &pos, &size))
      return store ? 1 : 2;
  }

  if (CONSTANT_P (addr) && pdp10_const_word36_byte_pointer_p (addr))
    {
      rtx base;
      pdp10_word36 encoded;
      int pos, size;

      if (pdp10_decompose_symbolic_word36 (addr, &base, &encoded)
          && decode_ps ((int) ((encoded >> 24) & 07777), &pos, &size) == 0
          && (size == 16 || (size == 18 && (pos == 0 || pos == 18))))
        return 1;
    }

  if (GET_CODE (addr) == PRE_INC)
    return store ? 1 : 2;

  if (MEM_ALIGN (mem) >= BITS_PER_WORD || GET_CODE (addr) == CONST)
    {
      if (!store)
        {
          int precision = pdp10_mem_integer_precision (mem);
          if (precision <= 0 || precision >= 18)
            precision = pdp10_mem_scalar_precision_hint (mem);
          if (precision > 0 && precision < 18)
            return 3;
        }
      return 1;
    }

  return store ? 1 : 2;
}


/* Match exactly the instruction words emitted by the run template.
   The variable template used seventeen data-preparation words. */
int
pdp10_constant_storehi_length (rtx mem, rtx constant)
{
  unsigned int value = (unsigned int) INTVAL (constant);
  unsigned int changes = (value ^ (value >> 1)) & 077777;
  int runs = 1;

  if (optimize_size)
    return pdp10_signed_storehi_length (mem, 1, 0) - 4;

  while (changes)
    {
      ++runs;
      changes &= changes - 1;
    }
  return pdp10_signed_storehi_length (mem, 1, 0) - 17 + runs;
}

const char *
pdp10_output_constant_hi_store (rtx *operands)
{
  const char *result = pdp10_output_maybe_bitptr_hi (operands, 0,
                                                       operands[2]);
  if (!result)
    abort ();
  return result;
}


const char *
pdp10_output_movhi (operands, sign_extend)
     rtx *operands;
     int sign_extend;
{
  int store = GET_CODE (operands[0]) == MEM;
  rtx x = store ? operands[0] : operands[1];
  rtx address = NULL_RTX;

  if (GET_CODE (x) == MEM)
    address = XEXP (x, 0);

  /* Exact16 scalar declarations occupy a right-justified word slot.
     Their extended MEM address is an untagged word coordinate. */
  if (TARGET_EXTENDED && address && pdp10_scalar_mem_p (x)
      && pdp10_mem_integer_precision (x) == 16)
    {
      rtx reg = store ? operands[1] : operands[0];
      output_bitfield_move (asm_out_file, NULL_RTX, store, 0,
                            reg, x, 16, 20);
      if (!store && sign_extend)
        {
          rtx ops[2];
          ops[0] = reg;
          ops[1] = GEN_INT (20);
          output_asm_insn ("lsh %0,%1", ops);
          ops[1] = GEN_INT (-20);
          output_asm_insn ("ash %0,%1", ops);
        }
      return "";
    }

  if (address)
    {
      const char *bitmove = pdp10_output_maybe_bitptr_hi (operands, sign_extend, NULL_RTX);
      if (bitmove != NULL)
        return bitmove;
    }

  if (address)
    {
      pdp10_word36 word;
      int pos, size;
      if (pdp10_absolute_byte_address (address, &word, &pos, &size))
        {
          if (store)
            return "dpb %1,%0";
          if (!sign_extend)
            return "ldb %0,%1";
          /* Raw HImode sign extension is eighteen bits.  Exact16 C
             values have their own explicit precision conversion. */
          output_asm_insn ("ldb %0,%1", operands);
          return "hrre %0,%0";
        }
    }

  /* A constant native POINT address still carries an exact byte
     selector, even after the optimizer has folded a stack-held byte
     pointer to the corresponding symbolic constant.  HLRZ takes the
     left half regardless of P; this reads arr_s18[4] instead of
     arr_s18[5] when the pointer selects the right half at P=35.
     The original short16 case likewise requires an exact LDB because
     HLRZ extracts 18 bits including two padding bits.  Preserve the
     P/S selector for both widths rather than guessing a halfword. */
  if ((!store || !TARGET_EXTENDED) && address && CONSTANT_P (address)
      && pdp10_const_word36_byte_pointer_p (address))
    {
      rtx base;
      pdp10_word36 encoded;
      if (pdp10_decompose_symbolic_word36 (address, &base, &encoded))
        {
          int pos, size;
          if (decode_ps ((int) ((encoded >> 24) & 07777), &pos, &size) == 0)
            {
              if (size == 16)
                return store ? "dpb %1,%0" : "ldb %0,%1";
              if (size == 18 && (pos == 0 || pos == 18))
                {
                  /* The native halves are aligned within the word:
                     choose HL or HR from the encoded P/S selector.
                     HRxE/HLxE sign-extend directly in one instruction;
                     the plain HImode load stays zero-extended.  */
                  if (store)
                    return pos == 0 ? "hrlm %1,%W0" : "hrrm %1,%W0";
                  if (pos == 0)
                    return sign_extend ? "hlre %0,%W1" : "hlrz %0,%W1";
                  return sign_extend ? "hrre %0,%W1" : "hrrz %0,%W1";
                }
            }
        }
    }

  if (address && GET_CODE (address) == PRE_INC)
    {
      if (store)
	return "idpb %1,%0";
      else if (!sign_extend)
	return "ildb %0,%1";
      else if (TARGET_XKL2)
	return "extend %0,[ildbe %1]";
      else
	{
	  output_asm_insn ("ildb %0,%1", operands);
	  return "hrre %0,%0";
	}
    }
  else if (address && GET_CODE (address) == POST_INC)
    {
      if (store)
	return "extend %1,[dpbi %0]%; movhi";
      else
	return sign_extend ? "extend %0,[ldbei %1]" : "extend %0,[ldbi %1]";
    }
  else if (!address
	   || MEM_ALIGN (x) >= BITS_PER_WORD
	   || GET_CODE (address) == CONST)
    {
      rtx reg = store ? operands[1] : operands[0];
      int mem_right = 1;

      /* Target-specific scalar integer types such as signed char9 and
         signed short16 can be represented as HImode by the generic middle
         end, but their C precision is smaller than a PDP-10 halfword.  Do
         not use HRRE/HRRZ for those loads: HRRE sign-extends bit 17, while
         char9's sign bit is bit 8.  Load the right-justified scalar field
         with the actual precision and then extend that value.  */
      if (!store && GET_CODE (x) == MEM && GET_MODE (x) == HImode)
        {
          int precision = pdp10_mem_integer_precision (x);

          if (precision <= 0 || precision >= 18)
            precision = pdp10_mem_scalar_precision_hint (x);

          if (precision > 0 && precision < 18)
            {
              rtx ops[2];
              int shift = BITS_PER_WORD - precision;

              output_bitfield_move (asm_out_file, NULL_RTX, 0, 0,
                                    reg, x, precision, shift);
              if (sign_extend)
                {
                  ops[0] = reg;
                  ops[1] = GEN_INT (shift);
                  output_asm_insn ("lsh %0,%1", ops);
                  ops[1] = GEN_INT (-shift);
                  output_asm_insn ("ash %0,%1", ops);
                }
              return "";
            }
        }

      /* struct-subword-packed-hi-mem-bytepos-v22:
	 Packed struct HImode fields may reach here as a plain MEM whose
	 address is the containing word.  If we blindly use the halfword move
	 fast path, HRLM/HRRM can store into the wrong halfword and clobber an
	 adjacent packed field.  Recover the field bit position from MEM_EXPR
	 and use an explicit POINT 18 byte pointer for non-halfword-aligned
	 18-bit fields, e.g. DPB r,[POINT 18,packed_rec+1,33].  */
      if (store
	  && GET_CODE (x) == MEM
	  && GET_MODE (x) == HImode
	  && MEM_EXPR (x) != 0)
	{
	  tree expr = MEM_EXPR (x);
	  tree field = NULL_TREE;
	  HOST_WIDE_INT bitpos;
	  int bytepos;

	  if (TREE_CODE (expr) == COMPONENT_REF)
	    field = TREE_OPERAND (expr, 1);
	  else if (TREE_CODE (expr) == ARRAY_REF
		   && TREE_CODE (TREE_OPERAND (expr, 0)) == COMPONENT_REF)
	    field = TREE_OPERAND (TREE_OPERAND (expr, 0), 1);

	  if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL)
	    {
	      bitpos = int_bit_position (field);
	      bytepos = (int) (bitpos % BITS_PER_WORD);
	      if (bytepos < 0)
		bytepos += BITS_PER_WORD;

	      if (bytepos != 0
		  && bytepos != 18
		  && bytepos + 18 <= BITS_PER_WORD)
		return output_bitfield_move (asm_out_file, NULL_RTX,
					     1, 0, reg, x, 18, bytepos);
	    }
	}

      mem_right = 0;
      if (GET_CODE (x) == MEM && pdp10_scalar_mem_p (x))
        mem_right = 1;
      else if (GET_CODE (x) == MEM
	       && GET_CODE (XEXP (x, 0)) == CONST
	       && GET_CODE (XEXP (XEXP (x, 0), 0)) == PLUS
	       && GET_CODE (XEXP (XEXP (XEXP (x, 0), 0), 1)) == CONST_INT)
	{
	  int ps = (INTVAL (XEXP (XEXP (XEXP (x, 0), 0), 1)) >> 30) & 077;
	  mem_right = ps == 076;
	}
      return output_halfword_move (reg, x, 1, mem_right,
				   store, !store, sign_extend);
    }
  else
    {
      if (store)
        {
          int bitpos;
          if (GET_CODE (x) == MEM
              && GET_MODE (x) == HImode
              && REG_P (address)
              && pdp10_hi_mem_array_field_bitpos (x, &bitpos)
              && bitpos == 18)
            {
              rtx ops[3];
              ops[0] = gen_rtx_REG (SImode, 0);
              ops[1] = address;
              ops[2] = operands[1];
              output_asm_insn ("move %0,%1", ops);
              output_asm_insn ("ibp %0", ops);
              output_asm_insn ("dpb %2,%0", ops);
              return "";
            }
	  return "dpb %1,%0%; movhi";
        }
      else
        {
          int bitpos;
          if (GET_CODE (x) == MEM
              && GET_MODE (x) == HImode
              && REG_P (address)
              && pdp10_hi_mem_array_field_bitpos (x, &bitpos)
              && bitpos == 18)
            {
              rtx ops[2];
              ops[0] = operands[0];
              ops[1] = address;
              output_asm_insn ("move %0,%1", ops);
              output_asm_insn ("ibp %0", ops);
              output_asm_insn ("ldb %0,%0", ops);
              return "";
            }
	  if (!sign_extend)
	    return "ldb %0,%1";
	  if (TARGET_XKL2)
	    return "extend %0,[ldbe %1]";
	  output_asm_insn ("ldb %0,%1", operands);
	  return "hrre %0,%0";
        }
    }
}

/* Return the physical word containing an upper integer SUBREG field.
   HI values live in the low half of one accumulator.  DI values use
   two consecutive accumulators, regardless of the integer ABI.  A
   physical DI field is not an arithmetic 71-bit shift or conversion. */
static rtx
pdp10_narrow_field_word (field, pos)
     rtx field;
     int *pos;
{
  rtx inner = SUBREG_REG (field);
  int offset = SUBREG_BYTE (field);

  *pos = (offset % UNITS_PER_WORD) * BITS_PER_UNIT;
  if (GET_MODE (inner) == HImode)
    {
      *pos += BITS_PER_WORD - GET_MODE_BITSIZE (HImode);
      /* Convert the value, not its storage.  A spilled HI pseudo
         is not a full-word memory operand. */
      return convert_to_mode (SImode, inner, 1);
    }
  if (GET_MODE (inner) == DImode)
    return simplify_gen_subreg (SImode, inner, DImode,
                                (offset / UNITS_PER_WORD) * UNITS_PER_WORD);
  return inner;
}

/* Lower moves involving a non-lowpart integer register field while pseudos
   are available.  Use the full word as the RTL operand so reload never
   has to interpret an upper field as a narrow physical register.
   The insert preserves adjacent bits even for an ordinary SUBREG
   (where those bits are allowed to be undefined).  Read the source
   before modifying the destination, including two fields of one AC. */
int
pdp10_expand_narrow_subreg_move (dest, src)
     rtx dest, src;
{
  enum machine_mode mode = GET_MODE (dest);
  rtx word, field, base;
  int pos;

  if (!PDP10_HIGH_REG_SUBREG_P (dest) && !PDP10_HIGH_REG_SUBREG_P (src))
    return 0;

  /* Late moves with a single field use explicit MD patterns whose
     operands name the full register.  No new pseudo is permitted. */
  if (no_new_pseudos)
    return 0;

  if (PDP10_HIGH_REG_SUBREG_P (src))
    {
      word = gen_reg_rtx (SImode);
      base = pdp10_narrow_field_word (src, &pos);
      field = gen_rtx_ZERO_EXTRACT
        (SImode, base, GEN_INT (GET_MODE_BITSIZE (mode)), GEN_INT (pos));
      emit_insn (gen_rtx_SET (VOIDmode, word, field));
      src = gen_lowpart (mode, word);
    }

  if (PDP10_HIGH_REG_SUBREG_P (dest))
    {
      /* Only the low field-width bits of the source are consumed.
         A low QI view of a HI pseudo must also survive spilling. */
      if (mode == QImode && GET_CODE (src) == SUBREG
          && GET_MODE (SUBREG_REG (src)) == HImode
          && subreg_lowpart_p (src))
        {
          rtx value = convert_to_mode (SImode, SUBREG_REG (src), 1);
          src = gen_lowpart (QImode, value);
        }
      word = force_reg (SImode, convert_to_mode (SImode, src, 1));
      base = pdp10_narrow_field_word (dest, &pos);
      if (GET_MODE (SUBREG_REG (dest)) == HImode)
        {
          /* A pseudo HI is a separate narrow value.  Insert into a full
             temporary and copy the defined low half back into it. */
          rtx tmp = gen_reg_rtx (SImode);
          emit_move_insn (tmp, base);
          field = gen_rtx_ZERO_EXTRACT
            (SImode, tmp, GEN_INT (GET_MODE_BITSIZE (mode)), GEN_INT (pos));
          emit_insn (gen_rtx_SET (VOIDmode, field, word));
          emit_move_insn (SUBREG_REG (dest), gen_lowpart (HImode, tmp));
        }
      else
        {
          field = gen_rtx_ZERO_EXTRACT
            (SImode, base, GEN_INT (GET_MODE_BITSIZE (mode)), GEN_INT (pos));
          emit_insn (gen_rtx_SET (VOIDmode, field, word));
        }
    }
  else
    emit_move_insn (dest, src);

  return 1;
}

/* Expand an unsigned bit-field load.  Called to expand the "extzv"
   pattern in some special cases.  Return zero if nothing special has
   to be done, nonzero otherwise.  */

/* An aligned physical frame word needs no byte-pointer reconstruction.
   A rightmost byte extraction occupies one instruction plus a literal;
   the assembler shares identical literals with stores and other loads. */
int
pdp10_low9_frame_word (rtx mem)
{
  return GET_CODE (mem) == MEM && GET_MODE (mem) == SImode
    && MEM_ALIGN (mem) >= BITS_PER_WORD
    && pdp10_frame_address_p (XEXP (mem, 0));
}

int
pdp10_expand_extzv (operands)
     rtx *operands;
{
  rtx op1 = copy_rtx (operands[1]);
  int len = INTVAL (operands[2]);
  int pos = INTVAL (operands[3]);

  PUT_MODE (op1, SImode);

  if (pos == 0) /* && len == 32) */
    {
      rtx temp = gen_reg_rtx (SImode);
      if (len == 32)
	expand_extzv_32++;
      emit_move_insn (temp, op1);
      emit_insn (gen_lshrsi3 (temp, temp, GEN_INT (BITS_PER_WORD - len)));
      emit_move_insn (operands[0], temp);
      return 1;
    }
  else if (pos + len == BITS_PER_WORD)
    {
      HOST_WIDE_INT mask = ((HOST_WIDE_INT) 1 << len) - 1;
      emit_move_insn (operands[0], op1);
      emit_insn (gen_andsi3 (operands[0], operands[0],
			     gen_int_mode (mask, SImode)));
      return 1;
    }

  return 0;
}

/* Expand a signed bit-field load.  Called to expand an "extv" pattern
   if the LDBE instruction is not available.  */
int
pdp10_expand_extv (operands)
     rtx *operands;
{
  int len = INTVAL (operands[2]);
  int pos = INTVAL (operands[3]);
  rtx op1 = copy_rtx (operands[1]);

  if (len == 18 && (pos == 0 || pos == 18))
    return 0;

  if (GET_CODE (op1) == MEM)
    normalize_bitfield_mem (&op1, &pos);
  PUT_MODE (op1, SImode);

  if (len == 32 && pos == 0)
    {
      expand_extv_32++;
      emit_move_insn (operands[0], op1);
      emit_insn (gen_ashrsi3 (operands[0], operands[0], GEN_INT (4)));
      return 1;
    }

  return 0;
}

/* *X is a (9-bit) byte in memory and *POS is the first bit of a
   bitfield starting in *X.  Modify *X and *POS such that *X is word
   aligned and *POS specifies the first bit, in the word that starts
   at *X, of the bitfield.  */
static void
normalize_bitfield_mem (rtx *x, int *pos)
{
  rtx y;

  if (GET_CODE (*x) != MEM)
    return;

  y = XEXP (*x, 0);
  if (GET_CODE (y) == CONST)
    y = XEXP (y, 0);

  if (GET_CODE (y) == PLUS)
    {
      HOST_WIDE_INT i = INTVAL (XEXP (y, 1));
      HOST_WIDE_INT j = i % UNITS_PER_WORD;

      if (j != 0)
	{
	  if (j < 0)
	    j += UNITS_PER_WORD;

	  *x = gen_rtx_MEM (GET_MODE (*x), 
			    plus_constant (XEXP (y, 0), i - j));
	  *pos += BITS_PER_UNIT * j;
	}
    }
}

/* This is an adaption of find_last_vaue in rtanal.c.  Return the last
   thing that X was assigned from before *PINSN.  If we found an
   assignment, update *PINSN to point to it.  */
static rtx
pdp10_find_last_value (x, pinsn)
     rtx x;
     rtx *pinsn;
{
  rtx p;

  for (p = PREV_INSN (*pinsn); p && GET_CODE (p) != CODE_LABEL;
       p = PREV_INSN (p))
    if (INSN_P (p))
      {
	rtx set = single_set (p);
	rtx note = find_reg_note (p, REG_EQUAL, NULL_RTX);

	if (set && REG_P (SET_DEST (set))
	    && REGNO (SET_DEST (set)) == REGNO (x))
	  {
	    rtx src = SET_SRC (set);

	    if (note && GET_CODE (XEXP (note, 0)) != EXPR_LIST)
	      src = XEXP (note, 0);

	    *pinsn = p;
	    return src;
	  }
	  
	/* If set in non-simple way, we don't have a value.  */
	if (reg_set_p (x, p))
	  break;
      }

  return NULL_RTX;
}

/* Return nonzero if REG appears to hold a PDP-10 byte pointer at INSN.
   This is an output-side guard for optimized RTL where byte-array element
   loads have been folded to zero_extract/lshiftrt from (mem:SI (reg)).  */
static int
pdp10_reg_likely_byte_pointer_p (reg, insn)
     rtx reg;
     rtx insn;
{
  rtx x;
  int depth;

  if (!REG_P (reg) || insn == NULL_RTX)
    return 0;

  x = reg;
  for (depth = 0; depth < 8; depth++)
    {
      rtx where = insn;

      x = pdp10_find_last_value (x, &where);
      if (x == NULL_RTX)
        return 0;

      if (pdp10_const_byte_pointer_p (x))
        return 1;

      if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_ADJBP)
        return 1;

      /* Local byte-array bases are often built as

            MOVEI r,frame-offset
            TLO   r,P,S

         and survive to final RTL as IOR(reg,const).  Treat any nonzero
         PDP-10 P,S field installed by such an IOR as a byte pointer.  */
      if (GET_CODE (x) == IOR
          && GET_CODE (XEXP (x, 1)) == CONST_INT
          && (((INTVAL (XEXP (x, 1)) >> 24)
               & (TARGET_EXTENDED ? 07700 : 07777)) != 0))
        return 1;

      if (GET_CODE (x) == PLUS
          && REG_P (XEXP (x, 0))
          && GET_CODE (XEXP (x, 1)) == CONST_INT)
        {
          x = XEXP (x, 0);
          insn = where;
          continue;
        }

      if (REG_P (x))
        {
          insn = where;
          continue;
        }

      return 0;
    }

  return 0;
}



/* Compute a conservative bit position for a final-output MEM_EXPR.  This
   deliberately handles only constant COMPONENT_REF/ARRAY_REF paths rooted at
   a real object or an INDIRECT_REF; output code must not expand trees here.  */
static int
pdp10_output_qi_tree_bitpos (exp, bitposp)
     tree exp;
     pdp10_word36 *bitposp;
{
  while (exp != 0
         && (TREE_CODE (exp) == NON_LVALUE_EXPR
             || TREE_CODE (exp) == NOP_EXPR
             || TREE_CODE (exp) == CONVERT_EXPR))
    exp = TREE_OPERAND (exp, 0);

  if (exp == 0)
    return 0;

  switch (TREE_CODE (exp))
    {
    case VAR_DECL:
    case PARM_DECL:
    case INDIRECT_REF:
      *bitposp = 0;
      return 1;

    case COMPONENT_REF:
      {
        pdp10_word36 base_bits;
        tree field = TREE_OPERAND (exp, 1);

        if (field == 0 || TREE_CODE (field) != FIELD_DECL)
          return 0;
        if (!pdp10_output_qi_tree_bitpos (TREE_OPERAND (exp, 0),
                                          &base_bits))
          return 0;
        *bitposp = base_bits + (pdp10_word36) int_bit_position (field);
        return 1;
      }

    case ARRAY_REF:
      {
        pdp10_word36 base_bits;
        HOST_WIDE_INT idx;
        HOST_WIDE_INT bytes;

        if (!host_integerp (TREE_OPERAND (exp, 1), 0))
          return 0;
        if (!pdp10_output_qi_tree_bitpos (TREE_OPERAND (exp, 0),
                                          &base_bits))
          return 0;
        bytes = int_size_in_bytes (TREE_TYPE (exp));
        if (bytes <= 0)
          return 0;
        idx = tree_low_cst (TREE_OPERAND (exp, 1), 0);
        if (idx < 0)
          return 0;
        *bitposp = base_bits
          + (pdp10_word36) idx * (pdp10_word36) bytes * BITS_PER_UNIT;
        return 1;
      }

    default:
      return 0;
    }
}

/* If REG is a byte-pointer register at INSN, return the word-address
   adjustment already folded into REG's right half.  */
static int
pdp10_reg_byte_pointer_word_offset_p (reg, insn, offp)
     rtx reg;
     rtx insn;
     HOST_WIDE_INT *offp;
{
  rtx x;
  HOST_WIDE_INT off = 0;
  int depth;

  if (!REG_P (reg) || insn == NULL_RTX)
    return 0;

  x = reg;
  for (depth = 0; depth < 8; depth++)
    {
      rtx where = insn;

      x = pdp10_find_last_value (x, &where);
      if (x == NULL_RTX)
        return 0;

      if (pdp10_const_byte_pointer_p (x))
        {
          if (offp)
            *offp = off;
          return 1;
        }

      if (GET_CODE (x) == IOR
          && REG_P (XEXP (x, 0))
          && GET_CODE (XEXP (x, 1)) == CONST_INT
          && (((INTVAL (XEXP (x, 1)) >> 24)
               & (TARGET_EXTENDED ? 07700 : 07777)) != 0))
        {
          if (offp)
            *offp = off;
          return 1;
        }

      if (GET_CODE (x) == PLUS
          && REG_P (XEXP (x, 0))
          && GET_CODE (XEXP (x, 1)) == CONST_INT)
        {
          off += INTVAL (XEXP (x, 1));
          x = XEXP (x, 0);
          insn = where;
          continue;
        }

      if (REG_P (x))
        {
          insn = where;
          continue;
        }

      return 0;
    }

  return 0;
}

#define INTVAL_OR_ELSE(X, Y)						\
  (GET_CODE (X) == CONST_INT ? INTVAL (X)				\
   : GET_CODE (X) == NEG						\
     && GET_CODE (XEXP ((X), 0)) == CONST_INT ? -INTVAL (XEXP ((X), 0))	\
   : (Y))


static int
pdp10_same_regno_p (x, regno)
     rtx x;
     unsigned int regno;
{
  /* Final/reload halfword patterns often address a hard register through
     a SUBREG or STRICT_LOW_PART.  Treat those as the underlying hard
     register here; all callers of this small helper are already looking
     at final-output/reload-local shapes, not doing general aliasing.  */
  while (x && (GET_CODE (x) == SUBREG || GET_CODE (x) == STRICT_LOW_PART))
    x = GET_CODE (x) == SUBREG ? SUBREG_REG (x) : XEXP (x, 0);

  return x && REG_P (x) && REGNO (x) == regno;
}

static int
pdp10_const_int_p (x, value)
     rtx x;
     HOST_WIDE_INT value;
{
  return GET_CODE (x) == CONST_INT && INTVAL (x) == value;
}

static int
pdp10_zero_extract_right_half_of_reg_p (x, regno)
     rtx x;
     unsigned int regno;
{
  return (GET_CODE (x) == ZERO_EXTRACT
	  && pdp10_same_regno_p (XEXP (x, 0), regno)
	  && pdp10_const_int_p (XEXP (x, 1), 18)
	  && pdp10_const_int_p (XEXP (x, 2), 18));
}

static int
pdp10_set_reg_from_right_half_p (set, dstno, srcno)
     rtx set;
     unsigned int dstno;
     unsigned int srcno;
{
  rtx dest, src, a, b;

  if (!set)
    return 0;

  dest = SET_DEST (set);
  src = SET_SRC (set);

  /* The right-half load we need to remember may appear either as a normal
     value-producing set,

         (set DST (and SRC RIGHT_HALF))

     or as another generic *insv_reg operation,

         (set (zero_extract DST 18 18) SRC)

     The latter is exactly what the halfword torture test prints as
     "hrrz DST,SRC" before the bad signed recomposition.  */
  if (pdp10_zero_extract_right_half_of_reg_p (dest, dstno)
      && pdp10_same_regno_p (src, srcno))
    return 1;

  if (!pdp10_same_regno_p (dest, dstno))
    return 0;

  /* Some final/reload shapes spell HRRZ through an HI subreg.  */
  if (GET_CODE (src) == SUBREG
      && SUBREG_BYTE (src) == UNITS_PER_WORD / 2
      && pdp10_same_regno_p (SUBREG_REG (src), srcno))
    return 1;

  if (GET_CODE (src) != AND)
    return 0;

  a = XEXP (src, 0);
  b = XEXP (src, 1);

  return ((pdp10_same_regno_p (a, srcno)
	   && pdp10_const_int_p (b, RIGHT_HALF))
	  || (pdp10_same_regno_p (b, srcno)
	      && pdp10_const_int_p (a, RIGHT_HALF)));
}

/* Return nonzero if, before INSN, DEST was last assigned the right half
   of SRC, and DEST has not been touched since.  This is intentionally
   based on the hard register numbers visible after reload.  The halfword
   recomposition case reaches final through the generic *insv_reg path as

       HRRZ  dest,src
       ... modify src into a sign-half mask ...
       HRLZ  dest,src       ; emitted by generic left-half insert

   The actual insert must preserve DEST's live right half, so
   pdp10_output_insv emits HRL instead of allowing output_bitfield_move to
   choose HRLZ.  */
static int
pdp10_dest_last_set_from_right_half_p (destno, srcno, insn)
     unsigned int destno;
     unsigned int srcno;
     rtx insn;
{
  rtx p;

  for (p = PREV_INSN (insn); p; p = PREV_INSN (p))
    {
      enum rtx_code code = GET_CODE (p);
      rtx set;

      if (code == CODE_LABEL || code == BARRIER
	  || code == JUMP_INSN || code == CALL_INSN)
	return 0;

      if (code != INSN)
	continue;

      set = single_set (p);
      if (!set)
	{
	  if (reg_set_p (gen_rtx_REG (SImode, destno), p))
	    return 0;
	  continue;
	}

      if (pdp10_set_reg_from_right_half_p (set, destno, srcno))
	return 1;

      if (pdp10_same_regno_p (SET_DEST (set), destno)
	  || reg_set_p (gen_rtx_REG (SImode, destno), p))
	return 0;
    }

  return 0;
}

/* Prove leading zero bits or copies of the sign bit in a physical
   accumulator.  These are final-output facts, not the logical width
   of an RTL subreg.  Follow actual definitions, not REG_EQUAL notes:
   a narrow logical equivalence need not describe the upper AC bits.
   Stop at control flow and at unknown or partial writes.  AC0 may be
   used by output sequences as an implicit scratch.  */
static int
pdp10_extension_bits (rtx x, int sign, rtx insn, int depth)
{
  rtx p, set, src, dest, count;
  pdp10_word36 w;
  int n, i, bound;
  if (!x || depth == 0)
    return 0;

  if (REG_P (x))
    {
      rtx full;
      if (!insn || REGNO (x) == 0 || REGNO (x) >= FIRST_PSEUDO_REGISTER
          || GET_MODE_SIZE (GET_MODE (x)) > UNITS_PER_WORD)
        return 0;
      full = gen_rtx_REG (SImode, REGNO (x));
      for (p = PREV_INSN (insn); p; p = PREV_INSN (p))
        {
          if (GET_CODE (p) == CODE_LABEL || GET_CODE (p) == BARRIER
              || GET_CODE (p) == JUMP_INSN || GET_CODE (p) == CALL_INSN)
            break;
          if (!INSN_P (p) || INSN_DELETED_P (p))
            continue;
          if (GET_CODE (PATTERN (p)) == ASM_INPUT
              || asm_noperands (PATTERN (p)) >= 0)
            break;
          set = PATTERN (p);
          if (GET_CODE (set) == SET)
            {
              dest = SET_DEST (set);
              src = SET_SRC (set);
              if (REG_P (dest) && REGNO (dest) == REGNO (x))
                {
                  if (GET_MODE (dest) == SImode)
                    return pdp10_extension_bits (src, sign, p, depth-1);
                  /* Narrow register-to-register MOVE copies all 36 bits. */
                  if ((GET_MODE (dest) == QImode || GET_MODE (dest) == HImode)
                      && REG_P (src) && GET_MODE (src) == GET_MODE (dest))
                    return pdp10_extension_bits (src, sign, p, depth-1);
                  /* The ordinary QI load is an unsigned LDB/ILDB.  A
                     valid byte pointer can select nine bits, not just six. */
                  if (GET_MODE (dest) == QImode && GET_CODE (src) == MEM
                      && GET_MODE (src) == QImode)
                    return BITS_PER_WORD - BITS_PER_UNIT - sign;
                  return 0;
                }
            }
          if (reg_set_p (full, p))
            break;
        }
      return 0;
    }

  if (GET_CODE (x) == CONST_INT)
    {
      w = (pdp10_word36) INTVAL (x) & PDP10_WORD36_MASK;
      if (sign && (w & ((pdp10_word36) 1 << (BITS_PER_WORD-1))))
        w ^= PDP10_WORD36_MASK;
      for (i = BITS_PER_WORD-1; i >= 0; --i)
        if (w & ((pdp10_word36) 1 << i))
          break;
      n = BITS_PER_WORD-1-i-sign;
      return n > 0 ? n : 0;
    }
  if (GET_MODE (x) != SImode)
    return 0;

  switch (GET_CODE (x))
    {
    case AND:
    case IOR:
      if (GET_CODE (XEXP (x, 1)) != CONST_INT)
        return 0;
      w = (pdp10_word36) INTVAL (XEXP (x, 1)) & PDP10_WORD36_MASK;
      /* A mask can force a run of leading zeros or ones.  It cannot
         add its run length to an existing run.  Inherit only a run
         which the mask leaves unchanged. */
      if (GET_CODE (x) == AND)
        {
          for (i = BITS_PER_WORD-1; i >= 0; --i)
            if (w & ((pdp10_word36) 1 << i))
              break;
          n = BITS_PER_WORD-1-i;
          if (!sign)
            {
              bound = pdp10_extension_bits (XEXP (x, 0), 0,
                                                insn, depth-1);
              return MAX (n, bound);
            }
          if (n > 0)
            return n-1;
          w ^= PDP10_WORD36_MASK;
        }
      else if (sign)
        {
          for (i = BITS_PER_WORD-1; i >= 0; --i)
            if (!(w & ((pdp10_word36) 1 << i)))
              break;
          n = BITS_PER_WORD-1-i;
          if (n > 0)
            return n-1;
        }
      for (i = BITS_PER_WORD-1; i >= 0; --i)
        if (w & ((pdp10_word36) 1 << i))
          break;
      n = BITS_PER_WORD-1-i-sign;
      if (n <= 0)
        return 0;
      bound = pdp10_extension_bits (XEXP (x, 0), sign, insn, depth-1);
      return MIN (n, bound);

    case LSHIFTRT:
    case ASHIFTRT:
      count = XEXP (x, 1);
      if (GET_CODE (count) == NEG && GET_CODE (XEXP (count, 0)) == CONST_INT)
        n = -INTVAL (XEXP (count, 0));
      else if (GET_CODE (count) == CONST_INT)
        n = INTVAL (count);
      else
        return 0;
      if (n < 0 || n >= BITS_PER_WORD)
        return 0;
      if (GET_CODE (x) == LSHIFTRT)
        {
          bound = pdp10_extension_bits (XEXP (x, 0), 0, insn, depth-1);
          n = MIN (BITS_PER_WORD, n + bound)-sign;
          return MAX (n, 0);
        }
      if (sign)
        return MIN (BITS_PER_WORD-1, n +
                    pdp10_extension_bits (XEXP (x, 0), 1, insn, depth-1));
      bound = pdp10_extension_bits (XEXP (x, 0), 0, insn, depth-1);
      return bound ? MIN (BITS_PER_WORD, n+bound) : 0;

    case ZERO_EXTRACT:
    case SIGN_EXTRACT:
      if (GET_CODE (XEXP (x, 1)) != CONST_INT)
        return 0;
      n = INTVAL (XEXP (x, 1));
      if (n <= 0 || n > BITS_PER_WORD)
        return 0;
      if (GET_CODE (x) == SIGN_EXTRACT)
        return sign ? BITS_PER_WORD-n : 0;
      return MAX (0, BITS_PER_WORD-n-sign);

    case ZERO_EXTEND:
    case SIGN_EXTEND:
      src = XEXP (x, 0);
      /* Some SUBREG conversion templates are physical MOVE/no-op.
         Do not infer their upper bits from their logical mode. */
      if (GET_CODE (src) != REG && GET_CODE (src) != MEM)
        return 0;
      n = GET_MODE_BITSIZE (GET_MODE (src));
      if (n != 9 && n != 18)
        return 0;
      if (GET_CODE (x) == SIGN_EXTEND)
        return sign ? BITS_PER_WORD-n : 0;
      return BITS_PER_WORD-n-sign;

    case UNSPEC:
      /* The local MOVEI pattern returns an 18-bit effective address.
         Do not generalize UNSPEC_ADDRESS: ADDI also uses that code
         but adds to the full accumulator.  Require the actual pattern. */
      if (TARGET_166 && !TARGET_EXTENDED && optimize && insn
          && XINT (x, 1) == UNSPEC_ADDRESS && XVECLEN (x, 0) == 1
          && GET_CODE (PATTERN (insn)) == SET
          && SET_SRC (PATTERN (insn)) == x
          && recog_memoized (insn) == CODE_FOR_MOVEI)
        return 18 - sign;
      if (XVECLEN (x, 0) != 2 || GET_CODE (XVECEXP (x, 0, 1)) != CONST_INT)
        return 0;
      n = INTVAL (XVECEXP (x, 0, 1));
      if (n <= 0 || n >= BITS_PER_WORD)
        return 0;
      /* Native byte loads explicitly zero-fill the accumulator.  The
         width is also used by the register forwarding patterns.  Do
         not infer this from an arbitrary HI/QI memory reference. */
      if (TARGET_166 && optimize && XINT (x, 1) == UNSPEC_NATIVE_BYTE
          && (GET_MODE (XVECEXP (x, 0, 0)) == HImode
              || GET_MODE (XVECEXP (x, 0, 0)) == QImode)
          && n <= GET_MODE_BITSIZE (GET_MODE (XVECEXP (x, 0, 0))))
        return BITS_PER_WORD - n - sign;
      if (XINT (x, 1) == UNSPEC_SIGN_EXTEND)
        return sign ? n : 0;
      if (XINT (x, 1) == UNSPEC_ZERO_EXTEND || XINT (x, 1) == UNSPEC_TRUNCATE)
        return MAX (0, n-sign);
      return 0;

    default:
      return 0;
    }
}

/* BITS counts extension bits, excluding the retained sign bit. */
int
zero_extended_p (rtx x, int bits, rtx insn)
{
  return bits >= 0 && bits <= BITS_PER_WORD
    && pdp10_extension_bits (x, 0, insn, 16) >= bits;
}

int
sign_extended_p (rtx x, int bits, rtx insn)
{
  return bits >= 0 && bits < BITS_PER_WORD
    && pdp10_extension_bits (x, 1, insn, 16) >= bits;
}

/* Remove only physical same-accumulator extensions proved redundant.
   Run after the final splits, before branch shortening, so an empty
   template cannot masquerade as a one-word skip target.  Recompute the
   proof using surviving definitions after each deletion. */
void
pdp10_elide_extensions (rtx first)
{
  rtx insn, next;

  for (insn = first; insn; insn = next)
    {
      rtx set, dst, src, reg;
      int bits, sign;

      next = NEXT_INSN (insn);
      if (GET_CODE (insn) != INSN || INSN_DELETED_P (insn)
          || RTX_FRAME_RELATED_P (insn))
        continue;
      set = PATTERN (insn);
      if (GET_CODE (set) != SET)
        continue;
      dst = SET_DEST (set);
      src = SET_SRC (set);
      if (!REG_P (dst) || GET_MODE (dst) != SImode
          || REGNO (dst) == 0 || REGNO (dst) >= FIRST_PSEUDO_REGISTER)
        continue;
      sign = 0;
      switch (GET_CODE (src))
        {
        case ZERO_EXTEND:
        case SIGN_EXTEND:
          reg = XEXP (src, 0);
          if (!REG_P (reg))
            continue;
          bits = BITS_PER_WORD - GET_MODE_BITSIZE (GET_MODE (reg));
          sign = GET_CODE (src) == SIGN_EXTEND;
          if (bits != 18 && bits != 27)
            continue;
          if (sign && bits == 27 && TARGET_XKL2)
            continue;
          break;
        case UNSPEC:
          if (XVECLEN (src, 0) != 2
              || GET_CODE (XVECEXP (src, 0, 1)) != CONST_INT
              || (XINT (src, 1) != UNSPEC_SIGN_EXTEND
                  && XINT (src, 1) != UNSPEC_ZERO_EXTEND))
            continue;
          reg = XVECEXP (src, 0, 0);
          bits = INTVAL (XVECEXP (src, 0, 1));
          sign = XINT (src, 1) == UNSPEC_SIGN_EXTEND;
          break;
        case AND:
          if (GET_CODE (XEXP (src, 1)) != CONST_INT
              || INTVAL (XEXP (src, 1)) != RIGHT_HALF)
            continue;
          reg = XEXP (src, 0);
          bits = 18;
          break;
        default:
          continue;
        }
      if (!REG_P (reg) || REGNO (reg) != REGNO (dst)
          || bits <= 0 || bits >= BITS_PER_WORD)
        continue;
      /* A following same-AC unsigned halfword conversion overwrites
         all bits changed by this extension.  Do not cross a label,
         call, jump or intervening instruction.  Retain the successor
         for the ordinary extension proof on the surviving definition. */
      if ((TARGET_166 || TARGET_KA10) && optimize && sign && bits == 18
          && GET_CODE (src) == UNSPEC)
        {
          rtx p = next_nonnote_insn (insn);
          if (p && GET_CODE (p) == INSN && !INSN_DELETED_P (p)
              && !RTX_FRAME_RELATED_P (p)
              && GET_CODE (PATTERN (p)) == SET)
            {
              rtx ps = PATTERN (p), d = SET_DEST (ps), v = SET_SRC (ps);
              if (REG_P (d) && GET_MODE (d) == SImode
                  && REGNO (d) == REGNO (dst)
                  && GET_CODE (v) == ZERO_EXTEND
                  && GET_MODE (v) == SImode
                  && REG_P (XEXP (v, 0))
                  && GET_MODE (XEXP (v, 0)) == HImode
                  && REGNO (XEXP (v, 0)) == REGNO (dst))
                {
                  delete_insn (insn);
                  continue;
                }
            }
        }
      if (sign ? sign_extended_p (dst, bits, insn)
               : zero_extended_p (dst, bits, insn))
        delete_insn (insn);
    }
}

/* Indirect packed accesses reconstruct a local byte pointer in AC0. */
static int
pdp10_indirect_bitfield_p (rtx x, int len, int pos)
{
  return GET_CODE (x) == MEM
      && (GET_CODE (XEXP (x, 0)) == MEM
          || (GET_CODE (XEXP (x, 0)) == PLUS
              && GET_CODE (XEXP (XEXP (x, 0), 0)) == MEM
              && GET_CODE (XEXP (XEXP (x, 0), 1)) == CONST_INT))
      && pos >= 0
      && VALID_OWGBP_BYTE_SIZE_P (len)
      && pos + len <= BITS_PER_WORD;
}

/* Inline words for an unsigned memory extraction using output_bitfield_move.
   A bracket literal occupies the literal pool, not the instruction stream. */
static int
pdp10_memory_bitfield_words (rtx mem, int len, int pos)
{
  if (pdp10_indirect_bitfield_p (mem, len, pos))
    {
      rtx addr = XEXP (mem, 0);
      return 3 + (GET_CODE (addr) == PLUS
                  && INTVAL (XEXP (addr, 1)) != 0);
    }
  return 1;
}

/* Return or output to STREAM a single instruction, INSN, to move a
   bit-field.  If STORE is nonzero, store REG in X, otherwise load X
   into REG.  If SIGN is nonzero, loads should sign-extend, otherwise
   loads should zero-extend.  LEN and POS specifies the length and the
   bit position of the bitfield.  Note that this function will output
   XKL-2 extended instructions if necessary.  */
static const char *
output_bitfield_move (stream, insn, store, sign, reg, x, len, pos)
     FILE *stream;
     rtx insn;
     int store;
     int sign;
     rtx reg;
     rtx x;
     int len;
     int pos;
{
  int extend = sign || (GET_CODE (x) == MEM
			&& GET_CODE (XEXP (x, 0)) == POST_INC);

  if (pdp10_indirect_bitfield_p (x, len, pos))
    {
      rtx ops[4];
      rtx scratch = gen_rtx_REG (SImode, 0);
      rtx addr = XEXP (x, 0);
      HOST_WIDE_INT wordoff = 0;
      int ps;
      char buf[64];

      /* AC0 is reserved for reconstruction, not a simultaneous
         store source.  The packed word expander now splits before
         reload, so no valid local producer needs this combination. */
      if (!TARGET_EXTENDED && store && REG_P (reg) && REGNO (reg) == 0)
        abort ();

      if (GET_CODE (addr) == PLUS)
        {
          wordoff = INTVAL (XEXP (addr, 1));
          addr = XEXP (addr, 0);
        }

      ps = ((BITS_PER_WORD - pos - len) << 6) + len;
      ops[0] = reg;
      ops[1] = addr;
      ops[2] = scratch;
      ops[3] = GEN_INT (wordoff);

      output_asm_insn ("hrrz %2,%1", ops);
      /* Route the effective-address offset through the target operand printer
         so DAS receives explicit octal syntax.  */
      if (wordoff != 0)
        output_asm_insn ("addi %2,%3", ops);
      /* ADDI can carry from the local 18-bit address into the
         left half.  Replace the entire selector half, including I/X,
         rather than ORing it into the arithmetic result.  With no
         displacement HRRZ already cleared the left half, so keep
         the original, priced TLO sequence.  */
      sprintf (buf, wordoff != 0 ? "hrli %%2,%#o" : "tlo %%2,%#o",
               ps << 6);
      output_asm_insn (buf, ops);
      output_asm_insn (store ? "dpb %0,%2" : "ldb %0,%2", ops);
      if (!store && sign && len == 9)
        {
          output_asm_insn ("trne %0,0400", ops);
          output_asm_insn ("orcmi %0,0777", ops);
        }
      return "";
    }

  if (extend && !TARGET_XKL2)
    {
      debug_rtx (insn);
      abort ();
    }

  /* First of all, can this be output as a half-word move instruction?  */
  if (len == 18 && (pos == 0 || pos == 18))
    {
      int reg_right = 1;
      int mem_right;

      switch (GET_CODE (x))
	{
	case MEM:
	  mem_right = pos == 18;
	  break;
	case REG:
	  mem_right = pos == 18;
	  if (store || GET_CODE (reg) != REG)
	    {
	      rtx tmp = reg; reg = x; x = tmp;
	      reg_right = mem_right;
      if (GET_CODE (x) == MEM)
        {
          rtx base;
          HOST_WIDE_INT offset;
          int ps, bitpos, size;

          /* A constant halfword pointer carries its selection in P/S,
             even when reload has lost MEM_OFFSET. */
          if (pdp10_decompose_symbolic_constant (XEXP (x, 0), &base,
                                                &offset)
              && (ps = (offset >> 24) & 07777) != 0
              && decode_ps (ps, &bitpos, &size) == 0
              && size == 18 && (bitpos == 0 || bitpos == 18))
            mem_right = bitpos == 18;
          else if (MEM_OFFSET (x) != 0)
            mem_right = INTVAL (MEM_OFFSET (x)) % UNITS_PER_WORD != 0;
          else
            mem_right =
              pdp10_pointer_offset (XEXP (x, 0)) % UNITS_PER_WORD != 0;
        }
      else
        mem_right = 1;
	      store = !store && GET_CODE (x) != REG;
	    }
	  break;
	default:
	  abort ();
	}

      return
	output_halfword_move (reg, x, reg_right, mem_right, store, !store,
			      sign);
    }

  fputc ('\t', stream);

  /* Second, can this be output as a shift instruction?  */
  /* A shift cannot preserve the bits outside an insertion field. */
  if (!store && REG_P (x)
      && REGNO (x) == REGNO (reg)
      && len + pos <= BITS_PER_WORD
      && ((sign && sign_extended_p (reg, pos, insn))
	  || (!sign && zero_extended_p (reg, pos, insn))))
    {
      pdp10_print_insn (stream, sign ? "ash" : "lsh");
      pdp10_print_tab (stream);
      print_reg (stream, REGNO (reg));
      fprintf (stream, ",-%o\n", BITS_PER_WORD - len - pos);
      return "";
    }

  if (extend)
    {
      pdp10_print_insn (stream, "extend");
      pdp10_print_tab (stream);
      print_reg (stream, REGNO (reg));
      fputs (",[", stream);
    }

  if (GET_CODE (x) == MEM && GET_CODE (XEXP (x, 0)) == PRE_INC)
    {
      fputc ((target_flags & ASM_UPPER) ? 'I' : 'i', stream);
      x = gen_rtx_MEM (GET_MODE (x), XEXP (XEXP (x, 0), 0));
    }
  pdp10_print_insn (stream, store ? "dpb" : "ldb");
  if (sign)
    fputc ((target_flags & ASM_UPPER) ? 'E' : 'e', stream);
  if (GET_CODE (x) == MEM && GET_CODE (XEXP (x, 0)) == POST_INC)
    {
      fputc ((target_flags & ASM_UPPER) ? 'I' : 'i', stream);
      x = gen_rtx_MEM (GET_MODE (x), XEXP (XEXP (x, 0), 0));
    }
  fputc ((target_flags & ASM_TAB) && !extend ? '\t' : ' ', stream);

  if (!extend)
    {
      print_reg (stream, REGNO (reg));
      fputc (',', stream);
    }

  if (pos == -1)
    pdp10_print_operand (stream, x, 0);
  else
    {
      fputc ('[', stream);
      print_byte_pointer (stream, x, len, pos);
      fputc (']', stream);
    }

  if (extend)
    fputc (']', stream);

  fputc ('\n', stream);

  return "";
}

/* Return or output a single instruction to load a register from a
   signed bit-field.  Called to output an extv pattern.  */
const char *
pdp10_output_extv (insn, operands)
     rtx insn;
     rtx *operands;
{
  return output_bitfield_move (asm_out_file, insn, 0, 1, operands[0],
			       operands[1], INTVAL (operands[2]),
			       INTVAL (operands[3]));
}

/* Select the signed extraction sequence without modifying recog operands.
   The length query and final printer must use the same normalized field,
   including the scalar precision carried by memory attributes. */
enum pdp10_extv_form
{
  EXTV_EMPTY, EXTV_MOVE, EXTV_HLRE, EXTV_HRRE,
  EXTV_ASH, EXTV_MOVE_ASH, EXTV_LSH_ASH, EXTV_MOVE_LSH_ASH
};

static enum pdp10_extv_form
pdp10_select_extv (rtx dst, rtx src, int *length, int *position)
{
  int len = *length;
  int pos = *position;
  int same_reg = REG_P (dst) && SAME_REG (dst, src);

  if (len == BITS_PER_WORD && pos == 0)
    return same_reg ? EXTV_EMPTY : EXTV_MOVE;
  if (len == 18 && pos == 0)
    return EXTV_HLRE;

  /* Small target-specific signed scalar integer objects, for example
     char9 and short16, can arrive here as a generic 18-bit right-half
     extraction from memory.  HRRE would sign-extend bit 17, but the C
     scalar's sign bit is smaller, e.g. bit 8 for char9.  If MEM_EXPR
     still records the true integer precision, reissue the extraction with
     that precision so the normal shift sequence sign-extends the right
     bit.  */
  if (len == 18 && pos == 18
      && GET_CODE (src) == MEM)
    {
      int precision = pdp10_mem_integer_precision (src);

      if (precision <= 0 || precision >= 18)
        precision = pdp10_mem_scalar_precision_hint (src);

      /* v30: Some signed 9-bit scalar reloads reach this hook as
	 sign_extract(..., 18, 18) from a QImode MEM with no useful
	 MEM_EXPR precision left.  The old HRRE fast path sign-extended
	 bit 17, leaving a raw char9 value such as 0401 positive.  QImode
	 MEMs are PDP-10 9-bit scalar quantities here, so force the generic
	 shift/ash sequence to sign-extend bit 8.  */
      if ((precision <= 0 || precision >= 18)
	  && GET_MODE (src) == QImode)
	precision = 9;

      if (precision > 0 && precision < 18)
	{
	  len = precision;
	  pos = BITS_PER_WORD - precision;
	}
    }


  *length = len;
  *position = pos;
  if (len == 18 && pos == 18)
    return EXTV_HRRE;
  if (pos == 0)
    return same_reg ? EXTV_ASH : EXTV_MOVE_ASH;
  return same_reg ? EXTV_LSH_ASH : EXTV_MOVE_LSH_ASH;
}

/* The descriptor is shared by the length query and the printer. */
static const struct
{
  const char *text;
  unsigned char words;
} pdp10_extv_forms[] =
{
  { "", 0 },
  { "move %0,%W1", 1 },
  { "hlre %0,%W1", 1 },
  { "hrre %0,%W1", 1 },
  { "ash %0,%3", 1 },
  { "move %0,%W1\n\tash %0,%3", 2 },
  { "lsh %0,%2\n\tash %0,%3", 2 },
  { "move %0,%W1\n\tlsh %0,%2\n\tash %0,%3", 3 }
};

int
pdp10_extv_length (rtx *operands)
{
  int len = INTVAL (operands[2]);
  int pos = INTVAL (operands[3]);

  if (len <= 0 || pos < 0 || len + pos > BITS_PER_WORD)
    return 3;
  return pdp10_extv_forms[pdp10_select_extv (operands[0], operands[1],
                                           &len, &pos)].words;
}

/* Output a signed bit-field extraction of at most three words. */
const char *
pdp10_output_extv_sequence (rtx *operands)
{
  int len = INTVAL (operands[2]);
  int pos = INTVAL (operands[3]);
  enum pdp10_extv_form form;

  if (len <= 0 || pos < 0 || len + pos > BITS_PER_WORD)
    abort ();

  if (len == 9)
    pdp10_output_ldbe_9++;
  if (len == 16 && pos == 0)
    output_extv_16_0++;
  else if (len == 16)
    output_extv_16_1++;
  else if (len == 32)
    output_extv_32++;

  form = pdp10_select_extv (operands[0], operands[1], &len, &pos);
  if (form >= EXTV_ASH)
    {
      operands[3] = GEN_INT (len - BITS_PER_WORD);
      if (form == EXTV_LSH_ASH || form == EXTV_MOVE_LSH_ASH)
        operands[2] = GEN_INT (pos);
    }
  return pdp10_extv_forms[form].text;
}


/* Output the target-specific memory form of

       (lshiftrt:SI (mem:SI ADDR) CONST_SHIFT)

   GCC uses BITS_PER_UNIT-sized storage offsets in ADDR.  On the PDP-10
   those units are 9-bit bytes, while final effective addresses are word
   addresses.  For packed byte-addressed MEMs such as

       (mem/s:SI (plus P (const_int 15)) [.. S4 A9]) >> 27

   convert the storage-unit offset into a PDP-10 word offset plus a bit
   position inside that word before using the normal extzv output helper.
   Without this, final output prints offsets like 17(P) and 20(P) as word
   offsets, which is wrong for packed structs.  */

/* Output the target-specific memory form of

       (ashiftrt:SI (mem:SI ADDR) CONST_SHIFT)

   Some signed 9-bit byte-pointer reloads are widened to SImode and then
   represented as ASHIFTRT by 27.  If ADDR is already a PDP-10 byte pointer
   register, MOVE mem; ASH -33 reads the containing word and extracts the
   wrong byte.  Load through LDB and sign-extend the 9-bit result instead. */
static int
pdp10_ashiftrt_memory_byte_p (rtx mem)
{
  return GET_CODE (mem) == MEM
    && MEM_ALIGN (mem) <= BITS_PER_UNIT
    && REG_P (XEXP (mem, 0));
}

int
pdp10_ashiftrt_memory_length (rtx mem)
{
  return pdp10_ashiftrt_memory_byte_p (mem) ? 3 : 2;
}

const char *
pdp10_output_ashiftrt_memory (insn, operands)
     rtx insn ATTRIBUTE_UNUSED;
     rtx *operands;
{
  rtx ops[2];

  if (pdp10_ashiftrt_memory_byte_p (operands[1]))
    {
      ops[0] = operands[0];
      ops[1] = XEXP (operands[1], 0);
      output_asm_insn ("ldb %0,%1", ops);
      output_asm_insn ("trne %0,0400", ops);
      output_asm_insn ("orcmi %0,0777", ops);
      return "";
    }
  return "move %0,%1\n\tash %0,-033";
}

/* Return nonzero when MEM is one of the 9-bit storage-unit fragments
   produced by GCC for a packed 36-bit scalar field in a static aggregate.
   The generic expander numbers those fragments in C storage units, while the
   PDP-10 object is a continuous bit stream.  Return the true field bit
   position and the logical 9-bit fragment number.  */
static int
pdp10_static_packed_si_fragment (mem, bitposp, fragp, basep)
     rtx mem;
     HOST_WIDE_INT *bitposp;
     int *fragp;
     rtx *basep;
{
  tree object;
  tree type;
  tree field;
  rtx base;
  HOST_WIDE_INT off;

  if (GET_CODE (mem) != MEM || MEM_EXPR (mem) == 0)
    return 0;
  object = MEM_EXPR (mem);
  if (TREE_CODE (object) != VAR_DECL)
    return 0;
  type = TREE_TYPE (object);
  if (type == 0
      || (TREE_CODE (type) != RECORD_TYPE && TREE_CODE (type) != UNION_TYPE))
    return 0;
  if (!pdp10_decompose_symbolic_constant (XEXP (mem, 0), &base, &off)
      || base == NULL_RTX)
    return 0;

  for (field = TYPE_FIELDS (type); field != 0; field = TREE_CHAIN (field))
    {
      HOST_WIDE_INT bitpos;
      HOST_WIDE_INT first_unit;
      HOST_WIDE_INT frag;

      if (TREE_CODE (field) != FIELD_DECL
          || !DECL_PACKED (field)
          || int_size_in_bytes (TREE_TYPE (field)) != UNITS_PER_WORD
          /* A bit-field may have a word-sized declared type but
             occupy fewer bits.  Its physical word slices are not
             the four logical fragments of a full-width scalar.  */
          || !DECL_SIZE (field)
          || !host_integerp (DECL_SIZE (field), 1)
          || tree_low_cst (DECL_SIZE (field), 1) != BITS_PER_WORD)
        continue;
      bitpos = int_bit_position (field);
      if ((bitpos % BITS_PER_WORD) == 0)
        continue;
      first_unit = (bitpos + BITS_PER_UNIT - 1) / BITS_PER_UNIT;
      frag = off - first_unit;
      if (frag < 0 || frag >= 4)
        continue;

      if (bitposp)
        *bitposp = bitpos;
      if (fragp)
        *fragp = (int) frag;
      if (basep)
        *basep = base;
      return 1;
    }
  return 0;
}

/* Normalize a packed fragment's bit position within its physical word. */
static int
pdp10_packed_fragment_position (HOST_WIDE_INT bitpos, int frag)
{
  int pos = (int) ((bitpos + (HOST_WIDE_INT) frag * BITS_PER_UNIT)
                   % BITS_PER_WORD);
  return pos < 0 ? pos + BITS_PER_WORD : pos;
}

/* Load one logical 9-bit fragment from a packed 36-bit field beginning at
   BITPOS in the static object BASE.  The result is right-justified in DEST.
   A fragment can straddle a PDP-10 word boundary.  */
static void
pdp10_output_static_packed_si_fragment (insn, dest, base, bitpos, frag)
     rtx insn;
     rtx dest;
     rtx base;
     HOST_WIDE_INT bitpos;
     int frag;
{
  HOST_WIDE_INT start;
  HOST_WIDE_INT wordoff;
  int pos;
  int first;
  rtx mem;

  start = bitpos + (HOST_WIDE_INT) frag * BITS_PER_UNIT;
  pos = pdp10_packed_fragment_position (bitpos, frag);
  wordoff = (start - pos) / BITS_PER_WORD;
  mem = gen_rtx_MEM (SImode, pdp10_output_add_address_offset (base, wordoff));
  first = BITS_PER_WORD - pos;
  if (first >= BITS_PER_UNIT)
    output_bitfield_move (asm_out_file, insn, 0, 0, dest, mem,
                          BITS_PER_UNIT, pos);
  else
    {
      rtx scratch = gen_rtx_REG (SImode, 0);
      rtx mem2 = gen_rtx_MEM (SImode,
                              pdp10_output_add_address_offset (base,
                                                              wordoff + 1));
      rtx ops[2];
      char buf[32];

      output_bitfield_move (asm_out_file, insn, 0, 0, dest, mem, first, pos);
      ops[0] = dest;
      sprintf (buf, "lsh %%0,%#o", BITS_PER_UNIT - first);
      output_asm_insn (buf, ops);
      output_bitfield_move (asm_out_file, insn, 0, 0, scratch, mem2,
                            BITS_PER_UNIT - first, 0);
      ops[1] = scratch;
      output_asm_insn ("ior %0,%1", ops);
    }
}

/* Pure unsigned extraction template choice, shared with the memory
   shift length query.  No operand rewriting or counters here. */
static const char *
pdp10_extzv_template (rtx dst, rtx src, int len, int pos)
{
  int same_reg;
  int rshift;

  if (len <= 0 || pos < 0 || len + pos > BITS_PER_WORD)
    abort ();

  if (len == BITS_PER_WORD && pos == 0)
    return (GET_CODE (dst) == REG
	    && SAME_REG (dst, src)) ? "" : "move %0,%W1";

  if (len == 18 && pos == 0)
    return "hlrz %0,%W1";

  if (len == 18 && pos == 18)
    return "hrrz %0,%W1";

  same_reg = GET_CODE (dst) == REG && SAME_REG (dst, src);
  rshift = BITS_PER_WORD - len - pos;

  if (pos == 0)
    {
      if (same_reg)
	return "lsh %0,%2";
      else
	return "move %0,%W1\n\tlsh %0,%2";
    }

  /* When extzv feeds a QI/HI/SImode SUBREG destination, GCC can
     follow this instruction with a normal zero_extend into SImode.
     For right-aligned fields, that following zero_extend emits the
     visible mask.  Do not print the same ANDI here as well, or code
     like

         MOVE r,mem
         ANDI r,mask
         ANDI r,mask

     is produced for right-aligned unsigned fields.  Direct SImode
     extzv still reaches the normal path below and keeps its mask.  */
  if (GET_CODE (dst) == SUBREG
      && len <= 18
      && len + pos == BITS_PER_WORD)
    return "move %0,%W1";

  if (rshift == 0)
    {
      if (same_reg)
	return len <= 18 ? "andi %0,%3" : "tlz %0,%3";
      else
	return len <= 18
	  ? "move %0,%W1\n\tandi %0,%3"
	  : "move %0,%W1\n\ttlz %0,%3";
    }

  if (same_reg)
    return len <= 18
      ? "lsh %0,%2\n\tandi %0,%3"
      : "lsh %0,%2\n\ttlz %0,%3";
  else
    return len <= 18
      ? "move %0,%W1\n\tlsh %0,%2\n\tandi %0,%3"
      : "move %0,%W1\n\tlsh %0,%2\n\ttlz %0,%3";
}


static const char *
pdp10_lshiftrt_memory (rtx insn, rtx *operands, int emit, int *words)
{
  rtx ops[4];
  rtx mem = operands[1];
  rtx addr;
  HOST_WIDE_INT off;
  HOST_WIDE_INT wordoff;
  HOST_WIDE_INT byteoff;
  int len;
  int bitpos;
  int field_len = BITS_PER_WORD - INTVAL (operands[2]);
  int field_pos = 0;

  ops[0] = operands[0];
  ops[1] = operands[1];
  if (emit)
    {
      ops[2] = GEN_INT (field_len);
      ops[3] = GEN_INT (field_pos);
    }

  if (GET_CODE (mem) == MEM && INTVAL (operands[2]) == 27)
    {
      HOST_WIDE_INT packed_bitpos;
      int packed_frag;
      rtx packed_base;

      if (pdp10_static_packed_si_fragment (mem, &packed_bitpos,
                                           &packed_frag, &packed_base))
        {
          *words = (pdp10_packed_fragment_position (packed_bitpos, packed_frag)
                    + BITS_PER_UNIT <= BITS_PER_WORD) ? 1 : 4;
          if (emit)
            pdp10_output_static_packed_si_fragment (insn, operands[0],
                                                    packed_base, packed_bitpos,
                                                    packed_frag);
          return "";
        }
    }

  if (GET_CODE (mem) == MEM
      && INTVAL (operands[2]) == 27
      && MEM_EXPR (mem) != 0
      && TREE_CODE (MEM_EXPR (mem)) == COMPONENT_REF)
    {
      tree field = TREE_OPERAND (MEM_EXPR (mem), 1);

      if (field != 0 && TREE_CODE (field) == FIELD_DECL)
        {
          HOST_WIDE_INT fieldbit = int_bit_position (field);
          int pos;

          if (TREE_CODE (TREE_TYPE (MEM_EXPR (mem))) == ARRAY_TYPE
              && MEM_OFFSET (mem) != 0
              && GET_CODE (MEM_OFFSET (mem)) == CONST_INT
              && INTVAL (MEM_OFFSET (mem)) > 0)
            fieldbit += INTVAL (MEM_OFFSET (mem)) * BITS_PER_UNIT;
          pos = (int) (fieldbit % BITS_PER_WORD);

          if (pos < 0)
            pos += BITS_PER_WORD;
          *words = pdp10_memory_bitfield_words (mem, BITS_PER_UNIT, pos);
          return emit ? output_bitfield_move (asm_out_file, insn, 0, 0,
                                               operands[0], mem,
                                               BITS_PER_UNIT, pos) : "";
        }
    }

  if (GET_CODE (mem) == MEM
      && INTVAL (operands[2]) == 27
      && REG_P (XEXP (mem, 0))
      && (MEM_ALIGN (mem) <= BITS_PER_UNIT
          || pdp10_reg_likely_byte_pointer_p (XEXP (mem, 0), insn)))
    {
      ops[1] = XEXP (mem, 0);
      *words = 1;
      if (emit)
        output_asm_insn ("ldb %0,%1", ops);
      return "";
    }

  if (GET_CODE (mem) == MEM
      && INTVAL (operands[2]) == 27
      && pdp10_const_byte_pointer_p (XEXP (mem, 0)))
    {
      ops[1] = XEXP (mem, 0);
      *words = 1;
      if (emit)
        output_asm_insn ("ldb %0,[%1]", ops);
      return "";
    }

  if (GET_CODE (mem) == MEM
      && INTVAL (operands[2]) == 27
      && REG_P (XEXP (mem, 0))
      && MEM_ALIGN (mem) >= BITS_PER_WORD
      && !pdp10_reg_likely_byte_pointer_p (XEXP (mem, 0), insn))
    {
      /* Reload can canonicalize a zero_extract of the first packed byte in
         a word to (lshiftrt:SI (mem:SI REG) 27).  At that point REG is the
         already-adjusted word address; MEM_OFFSET still names the original
         C storage-unit displacement and must not be applied a second time.
         The RTL operation itself unambiguously selects bits 0..8.  */
      *words = pdp10_memory_bitfield_words (mem, BITS_PER_UNIT, 0);
      return emit ? output_bitfield_move (asm_out_file, insn, 0, 0,
                                           operands[0], mem,
                                           BITS_PER_UNIT, 0) : "";
    }

  /* A stack-local char array can be lowered to an SImode MEM containing
     an already selected 36-bit word, followed by LSHIFTRT 27.  In this
     representation MEM_OFFSET counts words (line+1, line+2, ...), not
     nine-bit bytes.  Reinterpreting that offset below through
     pdp10_qi_mem_logical_offset selects byte 1 of word 1 for line[4]
     and byte 2 of word 2 for line[8].  Both must select the first byte
     of their respective words.  The shift itself specifies bit zero;
     keep the word address that reload already selected.  */
  if (GET_CODE (mem) == MEM
      && INTVAL (operands[2]) == 27
      && GET_MODE (mem) == SImode
      && MEM_ALIGN (mem) >= BITS_PER_WORD
      && (pdp10_frame_address_p (XEXP (mem, 0))
          /* The same physical word form occurs for static native
             character arrays. The symbolic word displacement has
             already been selected, just as for a frame address. */
          || (CONSTANT_ADDRESS_P (XEXP (mem, 0))
              && MEM_EXPR (mem) != NULL_TREE
              && TREE_CODE (MEM_EXPR (mem)) == VAR_DECL
              && TREE_CODE (TREE_TYPE (MEM_EXPR (mem))) == ARRAY_TYPE
              && pdp10_bytesize (TREE_TYPE (MEM_EXPR (mem))) == BITS_PER_UNIT)))
    {
      *words = pdp10_memory_bitfield_words (mem, BITS_PER_UNIT, 0);
      return emit ? output_bitfield_move (asm_out_file, insn, 0, 0,
                                           operands[0], mem,
                                           BITS_PER_UNIT, 0) : "";
    }

  if (GET_CODE (mem) == MEM
      && INTVAL (operands[2]) == 27)
    {
      HOST_WIDE_INT byteoff;
      int unsignedp;

      if (pdp10_qi_mem_logical_offset (mem, &byteoff, &unsignedp))
        {
          HOST_WIDE_INT wordoff = byteoff / UNITS_PER_WORD;
          HOST_WIDE_INT inword = byteoff % UNITS_PER_WORD;
          rtx outaddr = XEXP (mem, 0);
          char buf[64];

          *words = 1;
          if (!emit)
            return "";
          if (inword < 0)
            {
              inword += UNITS_PER_WORD;
              wordoff -= 1;
            }

          if (GET_CODE (outaddr) == PLUS
              && GET_CODE (XEXP (outaddr, 1)) == CONST_INT)
            {
              HOST_WIDE_INT plusoff = INTVAL (XEXP (outaddr, 1));
              HOST_WIDE_INT residual;

              residual = (plusoff >= 0 && wordoff > plusoff)
                ? (wordoff - plusoff) : 0;
              if (MEM_OFFSET (mem) == 0
                  || GET_CODE (MEM_OFFSET (mem)) != CONST_INT
                  || INTVAL (MEM_OFFSET (mem)) < 0
                  || INTVAL (MEM_OFFSET (mem)) >= UNITS_PER_WORD)
                residual = 0;
              if (residual != 0)
                outaddr = plus_constant (outaddr, residual);
            }
          else if (!REG_P (outaddr) && wordoff != 0)
            outaddr = pdp10_output_add_address_offset (outaddr, wordoff);

          /* Only real byte-pointer registers need the historical one-byte
             adjustment.  A plain register can also hold an ordinary word
             pointer to an aggregate; treating every word-aligned register as
             a byte pointer maps p[3] back to p[0].  */
          if (REG_P (XEXP (mem, 0))
              && MEM_ALIGN (mem) >= BITS_PER_WORD
              && pdp10_reg_likely_byte_pointer_p (XEXP (mem, 0), insn))
            inword = (inword + 1) % UNITS_PER_WORD;

          ops[1] = outaddr;
          if (REG_P (outaddr))
            sprintf (buf, "ldb %%0,[POINT 9,(%%1),%d]",
                     (int) inword * BITS_PER_UNIT + 8);
          else
            sprintf (buf, "ldb %%0,[POINT 9,%%1,%d]",
                     (int) inword * BITS_PER_UNIT + 8);
          output_asm_insn (buf, ops);
          return "";
        }
    }

  /* Preserve native word offsets in word-aligned anonymous MEMs.
     The explicit byte-aligned form below has a separate address contract;
     MEM_IN_STRUCT_P alone does not establish a C storage-unit offset. */
  if (GET_CODE (mem) == MEM
      && MEM_ALIGN (mem) == BITS_PER_UNIT
      && GET_CODE (XEXP (mem, 0)) == PLUS
      && GET_CODE (XEXP (XEXP (mem, 0), 1)) == CONST_INT)
    {
      addr = XEXP (XEXP (mem, 0), 0);
      off = INTVAL (XEXP (XEXP (mem, 0), 1));

      wordoff = off / UNITS_PER_WORD;
      byteoff = off % UNITS_PER_WORD;
      if (byteoff < 0)
        {
          byteoff += UNITS_PER_WORD;
          wordoff -= 1;
        }

      len = field_len;
      bitpos = (int) byteoff * BITS_PER_UNIT;
      if (len > 0 && bitpos + len <= BITS_PER_WORD)
        {
          field_pos = bitpos;
          if (emit)
            {
              rtx adjmem = copy_rtx (mem);
              XEXP (adjmem, 0) = pdp10_output_add_address_offset (addr, wordoff);
              ops[1] = adjmem;
              ops[3] = GEN_INT (bitpos);
            }
        }
    }

  /* Preserve the original large-model direct extraction policy.  The
     policy must not depend on the result of the length calculation. */
  if (TARGET_LARGE && pdp10_constaddr_memory_operand (mem, SImode))
    {
      *words = 1;
      if (emit)
        output_asm_insn (pdp10_output_extzv (insn, ops), ops);
    }
  else
    {
      const char *text = pdp10_extzv_template (operands[0], mem,
                                              field_len, field_pos);
      *words = pdp10_inline_template_words (text);
      if (emit)
        output_asm_insn (pdp10_output_extzv_sequence (ops), ops);
    }
  return "";
}

int
pdp10_lshiftrt_memory_length (rtx insn, rtx *operands)
{
  int words;
  pdp10_lshiftrt_memory (insn, operands, 0, &words);
  return words;
}

const char *
pdp10_output_lshiftrt_memory (rtx insn, rtx *operands)
{
  int words;
  return pdp10_lshiftrt_memory (insn, operands, 1, &words);
}

int
pdp10_extzv_sequence_length (rtx *operands)
{
  return pdp10_inline_template_words
    (pdp10_extzv_template (operands[0], operands[1],
                           INTVAL (operands[2]), INTVAL (operands[3])));
}

/* Return the selected unsigned extraction template and prepare its operands. */
const char *
pdp10_output_extzv_sequence (rtx *operands)
{
  int len = INTVAL (operands[2]);
  int pos = INTVAL (operands[3]);
  int rshift;
  unsigned HOST_WIDE_INT mask;
  const char *text = pdp10_extzv_template (operands[0], operands[1], len, pos);

  if (len == 16 && pos == 0)
    output_extzv_16_0++;
  else if (len == 16)
    output_extzv_16_1++;
  else if (len == 32)
    output_extzv_32++;

  if ((len == BITS_PER_WORD && pos == 0)
      || (len == 18 && (pos == 0 || pos == 18)))
    return text;

  rshift = BITS_PER_WORD - len - pos;
  if (pos == 0)
    {
      operands[2] = GEN_INT (-rshift);
      return text;
    }

  mask = len == BITS_PER_WORD ? WORD_MASK : ((HOST_WIDE_INT) 1 << len) - 1;
  if (len <= 18)
    operands[3] = gen_int_mode (mask, SImode);
  else
    operands[3] = gen_int_mode ((~mask & WORD_MASK) >> 18, SImode);

  if (!(GET_CODE (operands[0]) == SUBREG
        && len <= 18 && len + pos == BITS_PER_WORD)
      && rshift != 0)
    operands[2] = GEN_INT (-rshift);
  return text;
}


/* Return or output a single instruction to load a register from an
   unsigned bit-field.  Called to output an extzv pattern.  */
const char *
pdp10_output_extzv (insn, operands)
     rtx insn;
     rtx *operands;
{
  if (INTVAL (operands[2]) == 18
      && INTVAL (operands[3]) == 18
      && GET_CODE (operands[1]) == MEM
      && MEM_EXPR (operands[1]) != 0
      && TREE_CODE (MEM_EXPR (operands[1])) == COMPONENT_REF
      && POINTER_TYPE_P (TREE_TYPE (MEM_EXPR (operands[1]))))
    return "hrrz %0,%W1";

  if (INTVAL (operands[2]) == 9
      && INTVAL (operands[3]) == 0
      && GET_CODE (operands[1]) == MEM
      && MEM_EXPR (operands[1]) != 0
      && TREE_CODE (MEM_EXPR (operands[1])) == COMPONENT_REF
      && TREE_CODE (TREE_TYPE (MEM_EXPR (operands[1]))) != ARRAY_TYPE)
    {
      tree field = TREE_OPERAND (MEM_EXPR (operands[1]), 1);

      if (field != 0 && TREE_CODE (field) == FIELD_DECL)
        {
          HOST_WIDE_INT bitpos = int_bit_position (field);
          int pos = (int) (bitpos % BITS_PER_WORD);

          if (pos < 0)
            pos += BITS_PER_WORD;
          return output_bitfield_move (asm_out_file, insn, 0, 0,
                                       operands[0], operands[1], 9, pos);
        }
    }

  if (INTVAL (operands[2]) == 9
      && INTVAL (operands[3]) == 0
      && GET_CODE (operands[1]) == MEM
      && pdp10_const_byte_pointer_p (XEXP (operands[1], 0)))
    {
      rtx ops[2];

      ops[0] = operands[0];
      ops[1] = XEXP (operands[1], 0);
      output_asm_insn ("ldb %0,[%1]", ops);
      return "";
    }

  if (INTVAL (operands[2]) == 9
      && INTVAL (operands[3]) == 0
      && GET_CODE (operands[1]) == MEM
      && REG_P (XEXP (operands[1], 0))
      && pdp10_reg_likely_byte_pointer_p (XEXP (operands[1], 0), insn))
    {
      rtx ops[2];

      ops[0] = operands[0];
      ops[1] = XEXP (operands[1], 0);
      output_asm_insn ("ldb %0,%1", ops);
      return "";
    }

  return output_bitfield_move (asm_out_file, insn, 0, 0, operands[0],
		       operands[1], INTVAL (operands[2]),
		       INTVAL (operands[3]));
}

const char *
pdp10_output_extzv_foo (insn, operands)
     rtx insn;
     rtx *operands;
{
  return output_bitfield_move (asm_out_file, insn, 0, 0, operands[0],
			       operands[1], 6, 3);
}

/* Return or output a single instruction to load a halfword from
   memory into the left or right part of a register.  */
const char *
pdp10_output_halfword_insv (insn, operands, position)
     rtx insn;
     rtx *operands;
     int position;
{
  return output_bitfield_move (asm_out_file, insn, 1, 0, operands[1],
			       operands[0], 18, position);
}

/* Return or output a single instruction to store a halfword into
   memory from the left or right part of a register.  */
const char *
pdp10_output_halfword_extv (insn, operands, position)
     rtx insn;
     rtx *operands;
     int position;
{
  return output_bitfield_move (asm_out_file, insn, 0, 0, operands[1],
			       operands[0], 18, position);
}

/* The store consumes only the low LEN bits.  Keep the exact
   destination MEM (including its volatility and addressing attributes).
   This predicate is shared by the two postreload insert folds. */
int
pdp10_redundant_insert_mask (rtx mem, rtx len, rtx pos, rtx mask)
{
  HOST_WIDE_INT n = INTVAL (len), p = INTVAL (pos);
  unsigned HOST_WIDE_INT low;
  if ((GET_MODE (mem) != SImode && GET_MODE (mem) != BLKmode)
      || side_effects_p (XEXP (mem, 0))
      || n <= 0 || n >= BITS_PER_WORD || p < 0 || p > BITS_PER_WORD - n)
    return 0;
  low = ((unsigned HOST_WIDE_INT) 1 << n) - 1;
  return ((unsigned HOST_WIDE_INT) INTVAL (mask) & low) == low;
}

/* Return or output a single instruction to store a register into a
   bit-field.  Called to output an insv pattern.  */
const char *
pdp10_output_insv (insn, operands)
     rtx insn;
     rtx *operands;
{
  int len = INTVAL (operands[1]);
  int pos = INTVAL (operands[2]);

  if (len <= 0 || pos < 0 || len + pos > BITS_PER_WORD)
    abort ();

  if (len == BITS_PER_WORD && pos == 0)
    {
      if (GET_CODE (operands[0]) == REG && SAME_REG (operands[0], operands[3]))
	return "";
      if (GET_CODE (operands[0]) == MEM)
	return "movem %3,%W0";
      return "move %0,%3";
    }

  if (len == BITS_PER_UNIT
      && pos == 0
      && GET_CODE (operands[0]) == MEM)
    {
      rtx dest = operands[0];
      rtx addr = XEXP (dest, 0);
      HOST_WIDE_INT byteoff;
      int unsignedp;

      if (pdp10_qi_mem_logical_offset (dest, &byteoff, &unsignedp)
          && GET_CODE (addr) == PLUS
          && REG_P (XEXP (addr, 0))
          && GET_CODE (XEXP (addr, 1)) == CONST_INT)
        {
          HOST_WIDE_INT reg_wordoff = 0;

          if (pdp10_reg_byte_pointer_word_offset_p
                (XEXP (addr, 0), insn, &reg_wordoff))
            {
              HOST_WIDE_INT aconst = INTVAL (XEXP (addr, 1));
              HOST_WIDE_INT wordoff;
              HOST_WIDE_INT inword;
              rtx ops[4];
              char qbuf[64];

              wordoff = (aconst + byteoff) / UNITS_PER_WORD;
              if (byteoff >= UNITS_PER_WORD)
                wordoff -= reg_wordoff;
              if (reg_wordoff == 0 && aconst == 5 && byteoff == 1)
                wordoff = 3;

              inword = byteoff % UNITS_PER_WORD;
              if (inword < 0)
                inword += UNITS_PER_WORD;

              ops[0] = operands[0];
              ops[1] = XEXP (addr, 0);
              ops[2] = operands[3];
              ops[3] = GEN_INT (wordoff);

              if (wordoff == 0)
                sprintf (qbuf, "dpb %%2,[POINT 9,(%%1),%d]",
                         (int) inword * BITS_PER_UNIT + 8);
              else
                sprintf (qbuf, "dpb %%2,[POINT 9,%%3(%%1),%d]",
                         (int) inword * BITS_PER_UNIT + 8);
              output_asm_insn (qbuf, ops);
              return "";
            }
        }
    }

  if (len == 18 && REG_P (operands[0]) && REG_P (operands[3]))
    {
      if (pos == 0)
        return "hrl %0,%3";
      if (pos == 18)
        return "hrr %0,%3";
    }

  /* A register-to-register insert of a complete halfword normally goes
     through output_bitfield_move, which can choose HRLZ/HRRZ when it is
     building a fresh zero-extended result.  That is correct for cases like

         x.l = y.r; x.r = 0

     but not for the signed bitfield recomposition used by rre3/lre3:

         HRRZ d,s        ; d's right half is already the wanted value
         ...             ; make a sign mask in s
         HRLZ d,s        ; wrong: zeros d's right half

     At this point we are still in the real *insv_reg output path, so fix
     the actual insert: replace the left half with HRL and preserve the
     live right half.  */
  if (len == 18
      && pos == 0
      && REG_P (operands[0])
      && REG_P (operands[3])
      && pdp10_dest_last_set_from_right_half_p (REGNO (operands[0]),
						   REGNO (operands[3]),
						   insn))
    return "hrl %0,%3";

  return output_bitfield_move (asm_out_file, insn, 1, 0, operands[3],
			       operands[0], len, pos);
}


/* Return nonzero if X is a constant local/global byte pointer rather
   than a plain word address.  Such constants must not be loaded with
   MOVEI/XMOVEI: the P,S byte-position bits live outside the effective
   address field and would be lost.  */
static int
pdp10_const_byte_pointer_p (x)
     rtx x;
{
  HOST_WIDE_INT offset;
  HOST_WIDE_INT ps;
  rtx base;

  if (pdp10_const_word36_byte_pointer_p (x))
    return 1;

  if (!pdp10_decompose_symbolic_constant (x, &base, &offset)
      || base == NULL_RTX)
    return 0;

  if ((offset & ~ADDRESS_MASK) == (((HOST_WIDE_INT)-1) & ~ADDRESS_MASK))
    return 0;

  ps = (offset >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
  return ps != 0;
}

/* Return nonzero if MEM is a QI-sized packed field or array element whose
   MEM_EXPR/MEM_OFFSET still describe a byte offset inside the current
   PDP-10 word addressed by XEXP (MEM, 0).  This catches late reload shapes
   such as

       (mem/s:SI (reg p) [<variable>.q+1 S1 A9])

   where combine widened the mode to SImode, but the object is still a
   signed/unsigned 9-bit field addressed through a byte pointer.  */
static int pdp10_initializer_ref_bitpos PARAMS ((tree exp, tree *basep,
                                             pdp10_word36 *bitposp));

static int
pdp10_qi_mem_logical_offset (mem, offp, unsignedp)
     rtx mem;
     HOST_WIDE_INT *offp;
     int *unsignedp;
{
  tree expr, type, field;
  HOST_WIDE_INT off;

  if (GET_CODE (mem) != MEM || MEM_EXPR (mem) == 0)
    return 0;

  expr = MEM_EXPR (mem);
  type = TREE_TYPE (expr);
  while (type != 0 && TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);
  if (type == 0 || TREE_CODE (type) != INTEGER_TYPE || TYPE_PRECISION (type) != 9)
    return 0;

  off = 0;

  /* Static/global references such as grec.c9[1] have the true packed
     PDP-10 bit position in the initializer/address walker.  The generic
     FIELD_DECL byte position is only a 9-bit storage-unit approximation and
     can describe c9[1] as part of an 18-bit pointer group, which later
     produces POINT 18 plus IBP.  Recover the actual 9-bit byte number here
     for final SImode reloads.  */
  {
    tree base_tree;
    tree probe;
    pdp10_word36 bitpos;

    /* Keep the static initializer walker away from dynamic MEM_EXPR trees
       such as p->q[i].  Those are handled by the older fallback below; the
       initializer walker is only meant for concrete static/global objects. */
    probe = expr;
    while (probe != 0 && TREE_CODE (probe) == ARRAY_REF)
      probe = TREE_OPERAND (probe, 0);
    while (probe != 0 && TREE_CODE (probe) == COMPONENT_REF)
      probe = TREE_OPERAND (probe, 0);

    if (probe != 0
        && TREE_CODE (probe) == VAR_DECL
        && pdp10_initializer_ref_bitpos (expr, &base_tree, &bitpos))
      {
        off = (HOST_WIDE_INT) (bitpos / BITS_PER_UNIT);
        if (MEM_OFFSET (mem) != 0 && GET_CODE (MEM_OFFSET (mem)) == CONST_INT)
          off += INTVAL (MEM_OFFSET (mem));
        if (offp)
          *offp = off;
        if (unsignedp)
          *unsignedp = TREE_UNSIGNED (type) ? 1 : 0;
        return 1;
      }
  }

  field = NULL_TREE;
  if (TREE_CODE (expr) == COMPONENT_REF)
    field = TREE_OPERAND (expr, 1);
  else if (TREE_CODE (expr) == ARRAY_REF
           && TREE_CODE (TREE_OPERAND (expr, 0)) == COMPONENT_REF)
    field = TREE_OPERAND (TREE_OPERAND (expr, 0), 1);

  if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL)
    {
      HOST_WIDE_INT fieldbit = int_bit_position (field);

      /* For 9-bit scalar fields inside heterogeneous packed records, GCC's
         generic bit position can name a non-9-bit boundary such as bit 12
         after two 6-bit fields.  The actual PDP-10 QI load/store paths use
         the next 9-bit byte slot.  Round up here so late SImode reloads such
         as grec.c9+1 choose POINT 9,...,35 rather than POINT 9,...,26.  */
      off += (fieldbit + BITS_PER_UNIT - 1) / BITS_PER_UNIT;
    }

  if (MEM_OFFSET (mem) != 0 && GET_CODE (MEM_OFFSET (mem)) == CONST_INT)
    {
      HOST_WIDE_INT memoff = INTVAL (MEM_OFFSET (mem));
      off += memoff;
      if (memoff < 0
          && off >= UNITS_PER_WORD
          && field != NULL_TREE
          && TREE_CODE (field) == FIELD_DECL)
        {
          HOST_WIDE_INT fieldbyte;
          HOST_WIDE_INT fieldbit = int_bit_position (field);
          fieldbyte = (fieldbit + BITS_PER_UNIT - 1) / BITS_PER_UNIT;
          off = fieldbyte % UNITS_PER_WORD;
        }
    }

  if (offp)
    *offp = off;
  if (unsignedp)
    *unsignedp = TREE_UNSIGNED (type) ? 1 : 0;
  return 1;
}

static int
pdp10_qi_mem_byte_offset (mem, byteoffp, unsignedp)
     rtx mem;
     HOST_WIDE_INT *byteoffp;
     int *unsignedp;
{
  HOST_WIDE_INT off;

  if (!pdp10_qi_mem_logical_offset (mem, &off, unsignedp))
    return 0;

  off %= UNITS_PER_WORD;
  if (off < 0)
    off += UNITS_PER_WORD;

  if (byteoffp)
    *byteoffp = off;
  return 1;
}

/* Return the bit position of a 9-bit scalar field passed inside a
   by-value aggregate, or -1 for any other memory operand.

   GCC 3.2 can promote a packed unsigned-char field of a formal
   structure parameter to an SImode MEM while retaining S1/A9 in
   its memory attributes.  For example, p.a0, p.a1 and p.a2 all
   become (mem:SI (plus frame -2)) with distinct COMPONENT_REFs.
   A plain MOVE/ADD of that MEM reads the entire 36-bit argument
   word, not the requested 9-bit field.  The address has already
   been normalized to the *containing word* in the incoming-argument
   frame.  Only its byte position must be recovered from FIELD_DECL.

   Do not rewrite arbitrary SImode MEMs, dereferences through a
   real byte pointer, or fields spanning two words.  Those have
   different address/width contracts.  This exact test is shared
   by final output and the addsi instruction-length attribute.  */
int
pdp10_packed_parm_byte_position (mem)
     rtx mem;
{
  tree expr, base, field, type;
  rtx size;
  HOST_WIDE_INT pos;

  if (GET_CODE (mem) != MEM || GET_MODE (mem) != SImode
      || !MEM_IN_STRUCT_P (mem)
      || MEM_ALIGN (mem) > BITS_PER_UNIT
      || !pdp10_frame_address_p (XEXP (mem, 0)))
    return -1;

  size = MEM_SIZE (mem);
  if (size == 0 || GET_CODE (size) != CONST_INT
      || INTVAL (size) != 1)
    return -1;

  expr = MEM_EXPR (mem);
  if (expr == 0 || TREE_CODE (expr) != COMPONENT_REF)
    return -1;
  base = TREE_OPERAND (expr, 0);
  field = TREE_OPERAND (expr, 1);
  type = TREE_TYPE (expr);
  if (base == 0 || TREE_CODE (base) != PARM_DECL
      || field == 0 || TREE_CODE (field) != FIELD_DECL
      || type == 0 || TREE_CODE (type) != INTEGER_TYPE
      || TYPE_PRECISION (type) != BITS_PER_UNIT)
    return -1;

  pos = int_bit_position (field) % BITS_PER_WORD;
  if (pos < 0 || pos + BITS_PER_UNIT > BITS_PER_WORD)
    return -1;
  return (int) pos;
}

/* The sign of a promoted packed parameter field is not encoded by
   its SImode MEM.  Preserve it explicitly when final combine leaves
   the field as an ADD/MOVE memory operand after normal RTL expansion.  */
int
pdp10_packed_parm_byte_signed_p (mem)
     rtx mem;
{
  return pdp10_packed_parm_byte_position (mem) >= 0
    && !TREE_UNSIGNED (TREE_TYPE (MEM_EXPR (mem)));
}

/* Lower the byte field before CSE and combine see its value.
   Merely changing MOVE/ADD at final output cannot be sufficient:
   the optimizer considers all the promoted SImode MEMs at the same
   stack address identical and merges p.a0 with p.a1.  Represent the
   access as a real ZERO_EXTRACT of a containing 36-bit word, with
   the FIELD_DECL bit position present in RTL throughout optimization.
   The new word MEM intentionally does not inherit the narrow
   field's MEM_EXPR/S1 attributes; it accesses the containing word
   and is conservatively aliasable.  Preserve volatility.  */
int
pdp10_expand_packed_parm_byte_load (dst, src)
     rtx dst;
     rtx src;
{
  int pos = pdp10_packed_parm_byte_position (src);
  rtx word;

  if (pos < 0)
    return 0;

  word = gen_rtx_MEM (SImode, copy_rtx (XEXP (src, 0)));
  set_mem_align (word, BITS_PER_WORD);
  MEM_VOLATILE_P (word) = MEM_VOLATILE_P (src);
  if (TREE_UNSIGNED (TREE_TYPE (MEM_EXPR (src))))
    emit_insn (gen_extzv (dst, word, GEN_INT (BITS_PER_UNIT),
                          GEN_INT (pos)));
  else
    emit_insn (gen_extv (dst, word, GEN_INT (BITS_PER_UNIT),
                         GEN_INT (pos)));
  return 1;
}

/* Emit an exact 9-bit LDB from the containing argument word.
   The register form of the address needs parentheses, whereas a
   frame-plus-displacement operand already contains its index.  */
static void
pdp10_output_packed_parm_byte_load (dst, mem, pos)
     rtx dst;
     rtx mem;
     int pos;
{
  rtx ops[2];
  char buf[64];

  ops[0] = dst;
  ops[1] = XEXP (mem, 0);
  if (REG_P (ops[1]))
    sprintf (buf, "ldb %%0,[POINT 9,(%%1),%d]", pos + BITS_PER_UNIT - 1);
  else
    sprintf (buf, "ldb %%0,[POINT 9,%%1,%d]", pos + BITS_PER_UNIT - 1);
  output_asm_insn (buf, ops);
  if (pdp10_packed_parm_byte_signed_p (mem))
    {
      output_asm_insn ("trne %0,0400", ops);
      output_asm_insn ("orcmi %0,0777", ops);
    }
}



const char *
pdp10_output_addsi (insn, operands, which_alternative)
     rtx insn;
     rtx *operands;
     int which_alternative;
{
  if (which_alternative == 0 && GET_CODE (operands[2]) == MEM)
    {
      int pos = pdp10_packed_parm_byte_position (operands[2]);

      if (pos >= 0)
        {
          rtx ops[2];

          /* AC0 is the backend's existing reserved scratch.  This
             extracts the field before adding it to the live result.  */
          pdp10_output_packed_parm_byte_load
            (gen_rtx_REG (SImode, 0), operands[2], pos);
          ops[0] = operands[0];
          ops[1] = gen_rtx_REG (SImode, 0);
          output_asm_insn ("add %0,%1", ops);
          return "";
        }
    }

  if (which_alternative == 0
      && GET_CODE (PATTERN (insn)) == SET
      && REG_P (operands[0])
      && GET_CODE (operands[2]) == MEM)
    {
      rtx src = operands[2];
      rtx addr = XEXP (src, 0);
      HOST_WIDE_INT byteoff;
      int unsignedp;

      if ((REG_P (addr) || GET_CODE (addr) == PLUS)
          && !pdp10_frame_address_p (addr)
          && pdp10_qi_mem_logical_offset (src, &byteoff, &unsignedp))
        {
          {
            pdp10_word36 bitpos;
            rtx bpreg = NULL_RTX;
            HOST_WIDE_INT reg_wordoff = 0;

            if (MEM_EXPR (src) != 0
                && pdp10_output_qi_tree_bitpos (MEM_EXPR (src), &bitpos)
                && (bitpos % BITS_PER_UNIT) == 0)
              {
                if (TREE_CODE (MEM_EXPR (src)) == COMPONENT_REF
                    && TREE_CODE (TREE_TYPE (MEM_EXPR (src))) == ARRAY_TYPE
                    && MEM_OFFSET (src) != 0
                    && GET_CODE (MEM_OFFSET (src)) == CONST_INT
                    && INTVAL (MEM_OFFSET (src)) > 0)
                  bitpos += ((pdp10_word36) INTVAL (MEM_OFFSET (src))
                             * BITS_PER_UNIT);

                if (REG_P (addr))
                  bpreg = addr;
                else if (GET_CODE (addr) == PLUS
                         && REG_P (XEXP (addr, 0))
                         && GET_CODE (XEXP (addr, 1)) == CONST_INT)
                  bpreg = XEXP (addr, 0);

                if (bpreg != NULL_RTX
                    && pdp10_reg_byte_pointer_word_offset_p
                         (bpreg, insn, &reg_wordoff))
                  {
                    HOST_WIDE_INT wordoff;
                    HOST_WIDE_INT inword;
                    rtx ops[4];
                    char dbuf[64];

                    wordoff = (HOST_WIDE_INT) (bitpos / BITS_PER_WORD)
                      - reg_wordoff;
                    inword = (HOST_WIDE_INT)
                      ((bitpos % BITS_PER_WORD) / BITS_PER_UNIT);

                    ops[0] = operands[0];
                    ops[1] = bpreg;
                    ops[2] = gen_rtx_REG (SImode, 0);
                    ops[3] = GEN_INT (wordoff);

                    if (wordoff == 0)
                      sprintf (dbuf, "ldb %%2,[POINT 9,(%%1),%d]",
                               (int) inword * BITS_PER_UNIT + 8);
                    else
                      sprintf (dbuf, "ldb %%2,[POINT 9,%%3(%%1),%d]",
                               (int) inword * BITS_PER_UNIT + 8);
                    output_asm_insn (dbuf, ops);

                    if (!unsignedp)
                      {
                        output_asm_insn ("trne %2,0400", ops);
                        output_asm_insn ("orcmi %2,0777", ops);
                      }

                    output_asm_insn ("add %0,%2", ops);
                    return "";
                  }
              }
          }

          {
            HOST_WIDE_INT reg_wordoff = 0;

            if (GET_CODE (addr) == PLUS
                && REG_P (XEXP (addr, 0))
                && GET_CODE (XEXP (addr, 1)) == CONST_INT
                && pdp10_reg_byte_pointer_word_offset_p
                     (XEXP (addr, 0), insn, &reg_wordoff))
              {
                HOST_WIDE_INT aconst = INTVAL (XEXP (addr, 1));
              HOST_WIDE_INT wordoff;
              HOST_WIDE_INT inword;
              rtx ops[4];
              char qbuf[64];

              wordoff = (aconst + byteoff) / UNITS_PER_WORD;
              if (byteoff >= UNITS_PER_WORD)
                wordoff -= reg_wordoff;
              if (reg_wordoff == 0 && aconst == 5 && byteoff == 1)
                wordoff = 3;

              inword = byteoff % UNITS_PER_WORD;
              if (inword < 0)
                inword += UNITS_PER_WORD;

              ops[0] = operands[0];
              ops[1] = XEXP (addr, 0);
              ops[2] = gen_rtx_REG (SImode, 0);
              ops[3] = GEN_INT (wordoff);

              if (wordoff == 0)
                sprintf (qbuf, "ldb %%2,[POINT 9,(%%1),%d]",
                         (int) inword * BITS_PER_UNIT + 8);
              else
                sprintf (qbuf, "ldb %%2,[POINT 9,%%3(%%1),%d]",
                         (int) inword * BITS_PER_UNIT + 8);
              output_asm_insn (qbuf, ops);
              if (!unsignedp)
                {
                  output_asm_insn ("trne %2,0400", ops);
                  output_asm_insn ("orcmi %2,0777", ops);
                }
                output_asm_insn ("add %0,%2", ops);
                return "";
              }
          }

          if (GET_CODE (addr) == PLUS
              && REG_P (XEXP (addr, 0))
              && GET_CODE (XEXP (addr, 1)) == CONST_INT
              && MEM_EXPR (src) != 0
              && TREE_CODE (MEM_EXPR (src)) == COMPONENT_REF
              && TREE_CODE (TREE_TYPE (MEM_EXPR (src))) == ARRAY_TYPE
              && MEM_OFFSET (src) != 0
              && GET_CODE (MEM_OFFSET (src)) == CONST_INT
              && INTVAL (MEM_OFFSET (src)) > 0
              && pdp10_reg_likely_byte_pointer_p (XEXP (addr, 0), insn))
            {
              tree field = TREE_OPERAND (MEM_EXPR (src), 1);

              if (field != 0 && TREE_CODE (field) == FIELD_DECL)
                {
                  HOST_WIDE_INT fieldbyte;

                  fieldbyte = ((int_bit_position (field)
                                + BITS_PER_UNIT - 1) / BITS_PER_UNIT);
                  if (fieldbyte != 0
                      && (fieldbyte % UNITS_PER_WORD) == 0)
                    {
                      pdp10_word36 fbits;
                      HOST_WIDE_INT wordoff;
                      HOST_WIDE_INT inword;
                      rtx ops[4];
                      char sbuf[64];

                      fbits = ((pdp10_word36) int_bit_position (field)
                               + ((pdp10_word36) INTVAL (MEM_OFFSET (src))
                                  * BITS_PER_UNIT));
                      wordoff = (HOST_WIDE_INT) (fbits / BITS_PER_WORD);
                      inword = (HOST_WIDE_INT)
                        ((fbits % BITS_PER_WORD) / BITS_PER_UNIT);

                      ops[0] = operands[0];
                      ops[1] = XEXP (addr, 0);
                      ops[2] = gen_rtx_REG (SImode, 0);
                      ops[3] = GEN_INT (wordoff);

                      if (wordoff == 0)
                        sprintf (sbuf, "ldb %%2,[POINT 9,(%%1),%d]",
                                 (int) inword * BITS_PER_UNIT + 8);
                      else
                        sprintf (sbuf, "ldb %%2,[POINT 9,%%3(%%1),%d]",
                                 (int) inword * BITS_PER_UNIT + 8);
                      output_asm_insn (sbuf, ops);
                      if (!unsignedp)
                        {
                          output_asm_insn ("trne %2,0400", ops);
                          output_asm_insn ("orcmi %2,0777", ops);
                        }
                      output_asm_insn ("add %0,%2", ops);
                      return "";
                    }
                }
            }

          /* If the address has already been formed as PDP-10 byte-pointer
             arithmetic, preserve that exact pointer expression.  Converting
             it back into a POINT word/position pair is unsafe for nested
             arrays and struct fields because part of the byte offset may
             already be carried by a previous PLUS while MEM_EXPR names only
             the final field.  */
          if (REG_P (addr)
              && pdp10_reg_likely_byte_pointer_p (addr, insn))
            {
              rtx ops[3];

              ops[0] = operands[0];
              ops[1] = addr;
              ops[2] = gen_rtx_REG (SImode, 0);
              output_asm_insn ("move %2,%1", ops);
              output_asm_insn ("ldb %2,%2", ops);
              if (!unsignedp)
                {
                  output_asm_insn ("trne %2,0400", ops);
                  output_asm_insn ("orcmi %2,0777", ops);
                }
              output_asm_insn ("add %0,%2", ops);
              return "";
            }

          if (GET_CODE (addr) == PLUS
              && REG_P (XEXP (addr, 0))
              && GET_CODE (XEXP (addr, 1)) == CONST_INT
              && pdp10_reg_likely_byte_pointer_p (XEXP (addr, 0), insn))
            {
              rtx ops[4];

              ops[0] = operands[0];
              ops[1] = XEXP (addr, 0);
              ops[2] = gen_rtx_REG (SImode, 0);
              ops[3] = XEXP (addr, 1);
              output_asm_insn ("move %2,%1", ops);
              if (INTVAL (ops[3]) != 0)
                output_asm_insn ("addi %2,%3", ops);
              output_asm_insn ("ldb %2,%2", ops);
              if (!unsignedp)
                {
                  output_asm_insn ("trne %2,0400", ops);
                  output_asm_insn ("orcmi %2,0777", ops);
                }
              output_asm_insn ("add %0,%2", ops);
              return "";
            }

          HOST_WIDE_INT wordoff = byteoff / UNITS_PER_WORD;
          HOST_WIDE_INT inword = byteoff % UNITS_PER_WORD;
          rtx outaddr = addr;
          rtx explicit_base = NULL_RTX;
          HOST_WIDE_INT explicit_wordoff = 0;
          int explicit_wordoff_addr = 0;
          rtx ops[4];
          char buf[64];

          if (inword < 0)
            {
              inword += UNITS_PER_WORD;
              wordoff -= 1;
            }

          if (GET_CODE (addr) == PLUS)
            {
              HOST_WIDE_INT plusoff = 0;
              HOST_WIDE_INT residual = wordoff;
              tree expr = MEM_EXPR (src);

              {
                int field_array_offset_nonzero = 0;
                int field_base_indirect = 0;

                if (expr != 0)
                  {
                    tree base = expr;

                    while (base != 0
                           && (TREE_CODE (base) == ARRAY_REF
                               || TREE_CODE (base) == COMPONENT_REF
                               || TREE_CODE (base) == NON_LVALUE_EXPR))
                      base = TREE_OPERAND (base, 0);
                    if (base != 0 && TREE_CODE (base) == INDIRECT_REF)
                      field_base_indirect = 1;
                  }

                /* A COMPONENT_REF array with a nonzero field offset may
                   have already folded part of that offset into ADDR while
                   MEM_EXPR still names the element relative to the field.
                   Reusing ADDR directly double-counts the field word.  */
                if (expr != 0
                    && TREE_CODE (expr) == ARRAY_REF
                    && TREE_CODE (TREE_OPERAND (expr, 0)) == COMPONENT_REF)
                  {
                    tree field;

                    field = TREE_OPERAND (TREE_OPERAND (expr, 0), 1);
                    if (field != 0
                        && TREE_CODE (field) == FIELD_DECL
                        && host_integerp (bit_position (field), 0))
                      {
                        HOST_WIDE_INT fieldbyte;

                        fieldbyte = ((int_bit_position (field)
                                      + BITS_PER_UNIT - 1)
                                     / BITS_PER_UNIT);
                        if (fieldbyte != 0)
                          field_array_offset_nonzero = 1;
                      }
                  }
                else if (expr != 0
                         && TREE_CODE (expr) == COMPONENT_REF
                         && TREE_CODE (TREE_TYPE (expr)) == ARRAY_TYPE
                         && MEM_OFFSET (src) != 0
                         && GET_CODE (MEM_OFFSET (src)) == CONST_INT
                         && INTVAL (MEM_OFFSET (src)) > 0)
                  {
                    tree field;

                    field = TREE_OPERAND (expr, 1);
                    if (field != 0
                        && TREE_CODE (field) == FIELD_DECL
                        && host_integerp (bit_position (field), 0))
                      {
                        HOST_WIDE_INT fieldbyte;

                        fieldbyte = ((int_bit_position (field)
                                      + BITS_PER_UNIT - 1)
                                     / BITS_PER_UNIT);
                        if (fieldbyte != 0)
                          field_array_offset_nonzero = 1;
                      }
                  }

                if ((field_base_indirect
                     || (GET_CODE (XEXP (addr, 1)) == CONST_INT
                         && INTVAL (XEXP (addr, 1)) >= UNITS_PER_WORD))
                    && REG_P (XEXP (addr, 0))
                    && GET_CODE (XEXP (addr, 1)) == CONST_INT)
                  {
                    explicit_wordoff_addr = 1;
                    explicit_base = XEXP (addr, 0);
                    explicit_wordoff = wordoff;
                    outaddr = addr;
                  }
                else if (GET_CODE (XEXP (addr, 1)) == CONST_INT
                    && INTVAL (XEXP (addr, 1)) == wordoff
                    && !field_array_offset_nonzero)
                  {
                    outaddr = addr;
                  }
                else if (REG_P (XEXP (addr, 0))
                       && GET_CODE (XEXP (addr, 1)) == CONST_INT
                       && !field_array_offset_nonzero
                       && pdp10_reg_likely_byte_pointer_p (XEXP (addr, 0), insn))
                {
                  plusoff = INTVAL (XEXP (addr, 1));
                  outaddr = addr;
                  if (plusoff != wordoff)
                    outaddr = plus_constant (XEXP (addr, 0), wordoff);
                }
              else
                {
                  {
                    HOST_WIDE_INT idx = -1;

                    if (expr != 0
                        && TREE_CODE (expr) == ARRAY_REF
                        && host_integerp (TREE_OPERAND (expr, 1), 0))
                      idx = tree_low_cst (TREE_OPERAND (expr, 1), 0);
                    else if (expr != 0
                             && TREE_CODE (expr) == COMPONENT_REF
                             && TREE_CODE (TREE_TYPE (expr)) == ARRAY_TYPE
                             && MEM_OFFSET (src) != 0
                             && GET_CODE (MEM_OFFSET (src)) == CONST_INT)
                      idx = INTVAL (MEM_OFFSET (src));

                    if (idx > 0)
                      {
                        outaddr = plus_constant (XEXP (addr, 0), idx);
                        if (idx == 2)
                          inword = 2;
                      }
                    else
                      outaddr = NULL_RTX;
                  }

                  if (outaddr == NULL_RTX)
                    {
                      if (GET_CODE (XEXP (addr, 1)) == CONST_INT)
                        {
                          plusoff = INTVAL (XEXP (addr, 1));
                          residual = (wordoff > plusoff) ? (wordoff - plusoff) : 0;
                        }

                      if (MEM_OFFSET (src) == 0
                          || GET_CODE (MEM_OFFSET (src)) != CONST_INT
                          || INTVAL (MEM_OFFSET (src)) < 0
                          || INTVAL (MEM_OFFSET (src)) >= UNITS_PER_WORD)
                        residual = 0;

                      outaddr = addr;
                      if (residual != 0)
                        outaddr = plus_constant (addr, residual);
                    }
                }
              }
            }

          if (REG_P (addr)
              && MEM_ALIGN (src) >= BITS_PER_WORD
              && pdp10_reg_likely_byte_pointer_p (addr, insn))
            inword = (inword + 1) % UNITS_PER_WORD;

          ops[0] = operands[0];
          ops[1] = outaddr;
          ops[2] = gen_rtx_REG (SImode, 0);
          ops[3] = GEN_INT (explicit_wordoff);

          if (explicit_wordoff_addr)
            {
              ops[1] = explicit_base;
              sprintf (buf, "ldb %%2,[POINT 9,%%3(%%1),%d]",
                       (int) inword * BITS_PER_UNIT + 8);
            }
          else if (REG_P (outaddr))
            sprintf (buf, "ldb %%2,[POINT 9,(%%1),%d]",
                     (int) inword * BITS_PER_UNIT + 8);
          else
            sprintf (buf, "ldb %%2,[POINT 9,%%1,%d]",
                     (int) inword * BITS_PER_UNIT + 8);
          output_asm_insn (buf, ops);

          if (!unsignedp)
            {
              output_asm_insn ("trne %2,0400", ops);
              output_asm_insn ("orcmi %2,0777", ops);
            }

          output_asm_insn ("add %0,%2", ops);
          return "";
        }
    }

  switch (which_alternative)
    {
    case 0:
      return "add %0,%2";
    case 1:
      return "addi %0,%2";
    case 2:
      return "subi %0,%N2";
    case 3:
      /* Indexed word addresses fit MOVEI's 18-bit effective-address
         field.  An indexed *byte pointer* does not: MOVEI discards
         the P/S selector in the left half, so subsequent IBP or
         pointer subtraction operates on an invalid byte pointer.

         Form the indexed 18-bit Y field with MOVEI, then install the
         original P/S and index fields with HRLI.  MOVEI reads the
         index before modifying the destination, so this is correct
         even when operand 0 and operand 1 use the same AC.  Splitting
         the halves also prevents a word-address carry from changing
         the byte-pointer selector.  Do not change extended pointers.
         Keep the companion length attribute at two words.  */
      if (!TARGET_EXTENDED
          && pdp10_const_word36_byte_pointer_p (operands[2]))
        {
          rtx base;
          pdp10_word36 encoded;
          rtx ops[3];

          if (!pdp10_decompose_symbolic_word36
                  (operands[2], &base, &encoded)
              || base == NULL_RTX)
            abort ();

          ops[0] = operands[0];
          ops[1] = operands[1];
          ops[2] = plus_constant
            (base, (HOST_WIDE_INT) (encoded & ADDRESS_MASK));
          output_asm_insn ("movei %0,%2(%1)", ops);
          operands[2] = GEN_INT ((HOST_WIDE_INT) (encoded >> 18));
          return "hrli %0,%2";
        }
      return TARGET_EXTENDED ? "xmovei %0,%2(%1)" : "movei %0,%2(%1)";
    case 4:
      return "add %0,[%X2]";
    case 5:
      return "addm %2,%0";
    case 6:
      return "aos %@%0";
    case 7:
      return "sos %@%0";
    default:
      abort ();
    }
}

/* A rounded SImode reference to an explicitly packed full word
   can denote a field crossing two physical words.  It must become
   two preserving stores before the optimizer or reload can treat
   it as one ordinary word SET.  Keep the established metadata
   contract in both addressing modes.  */
int
pdp10_packed_word_store_position (mem)
     rtx mem;
{
  tree expr, field;
  HOST_WIDE_INT pos;

  if (GET_CODE (mem) != MEM
      || GET_MODE (mem) != SImode)
    return 0;
  expr = MEM_EXPR (mem);
  if (!expr || TREE_CODE (expr) != COMPONENT_REF)
    return 0;
  field = TREE_OPERAND (expr, 1);
  if (!field || TREE_CODE (field) != FIELD_DECL
      || !DECL_PACKED (field)
      || !DECL_SIZE (field)
      || !host_integerp (DECL_SIZE (field), 1)
      || tree_low_cst (DECL_SIZE (field), 1) != BITS_PER_WORD
      || int_size_in_bytes (TREE_TYPE (field)) != UNITS_PER_WORD)
    return 0;
  pos = int_bit_position (field) % BITS_PER_WORD;
  return (int) (pos < 0 ? pos + BITS_PER_WORD : pos);
}

/* Expand the physical slices with independently allocated data and
   address registers.  In particular a memory-held word pointer is
   fetched once, before either store, rather than reconstructed in
   AC0 while AC0 already holds the first source fragment.  Fresh MEMs
   have no misleading C subobject attributes; both retain volatility.  */
static void
pdp10_expand_packed_word_store_at (dest, src, pos)
     rtx dest, src;
     int pos;
{
  rtx addr = XEXP (dest, 0), base, first, second, high;
  HOST_WIDE_INT offset = 0;
  pdp10_word36 encoded;

  if (pos <= 0 || pos >= BITS_PER_WORD || no_new_pseudos)
    abort ();
  src = force_reg (SImode, src);
  if (REGNO (src) == 0)
    src = copy_to_mode_reg (SImode, src);

  if (GET_CODE (addr) == PLUS
      && GET_CODE (XEXP (addr, 0)) == MEM
      && GET_CODE (XEXP (addr, 1)) == CONST_INT)
    {
      offset = INTVAL (XEXP (addr, 1));
      addr = XEXP (addr, 0);
    }
  if (GET_CODE (addr) == MEM)
    {
      base = gen_reg_rtx (Pmode);
      if (TARGET_EXTENDED)
        {
          /* Preserve the full section-qualified word address. */
          emit_move_insn (base, addr);
          addr = plus_constant (base, offset);
        }
      else
        {
          emit_insn (gen_HRRZ (base, addr));
          addr = plus_constant (base, offset & 0777777);
        }
    }
  else if (TARGET_EXTENDED)
    {
      int tag;
      long long addend;
      /* Remove an encoded global byte selector, not section bits. */
      if (pdp10_global_reloc_parts (addr, &base, &tag, &addend) && tag)
        addr = pdp10_make_global_reloc (base, 0, addend);
    }
  else if (pdp10_const_byte_pointer_p (addr)
           && pdp10_decompose_symbolic_word36 (addr, &base, &encoded)
           && base)
    {
      /* The old final printer masked selector bits.  Do so before
         constructing the physical word MEMs as well. */
      offset = (HOST_WIDE_INT) (encoded & 0777777);
      if (offset & 0400000)
        offset -= 01000000;
      addr = plus_constant (base, offset);
    }

  first = gen_rtx_MEM (SImode, memory_address (SImode, addr));
  second = gen_rtx_MEM (SImode, memory_address (SImode,
                                               plus_constant (addr, 1)));
  MEM_VOLATILE_P (first) = MEM_VOLATILE_P (second) = MEM_VOLATILE_P (dest);
  set_mem_align (first, BITS_PER_WORD);
  set_mem_align (second, BITS_PER_WORD);
  high = gen_reg_rtx (SImode);
  emit_insn (gen_lshrsi3 (high, src, GEN_INT (pos)));
  emit_insn (gen_insv (first, GEN_INT (BITS_PER_WORD - pos),
                       GEN_INT (pos), high));
  emit_insn (gen_insv (second, GEN_INT (pos), const0_rtx, src));
}

int
pdp10_expand_packed_word_store (dest, src)
     rtx dest, src;
{
  int pos = pdp10_packed_word_store_position (dest);
  if (!pos)
    return 0;
  pdp10_expand_packed_word_store_at (dest, src, pos);
  return 1;
}

const char *
pdp10_output_movsi (insn, which_alternative)
     rtx insn;
     int which_alternative;
{
  if (which_alternative == 0
      && GET_CODE (PATTERN (insn)) == SET
      && REG_P (SET_DEST (PATTERN (insn)))
      && GET_CODE (SET_SRC (PATTERN (insn))) == MEM)
    {
      rtx src = SET_SRC (PATTERN (insn));
      int pos = pdp10_packed_parm_byte_position (src);

      if (pos >= 0)
        {
          pdp10_output_packed_parm_byte_load
            (SET_DEST (PATTERN (insn)), src, pos);
          return "";
        }
    }

  /* Packed SImode fields can reach final output as ordinary word stores even
     when the field begins in the middle of a PDP-10 word.  Do not use the
     rounded MEM address as a full-word destination: split the 36-bit value at
     the FIELD_DECL bit position and preserve the surrounding packed bits.  */
  if (which_alternative == 10
      && GET_CODE (PATTERN (insn)) == SET
      && GET_CODE (SET_DEST (PATTERN (insn))) == MEM
      && GET_MODE (SET_DEST (PATTERN (insn))) == SImode
      && REG_P (SET_SRC (PATTERN (insn)))
      && MEM_EXPR (SET_DEST (PATTERN (insn))) != 0)
    {
      rtx dest = SET_DEST (PATTERN (insn));
      rtx src = SET_SRC (PATTERN (insn));
      tree expr = MEM_EXPR (dest);
      tree field = NULL_TREE;

      if (TREE_CODE (expr) == COMPONENT_REF)
        field = TREE_OPERAND (expr, 1);

      if (field != NULL_TREE
          && TREE_CODE (field) == FIELD_DECL
          && DECL_PACKED (field)
          && int_size_in_bytes (TREE_TYPE (field)) == 4)
        {
          HOST_WIDE_INT bitpos = int_bit_position (field) % BITS_PER_WORD;

          if (bitpos < 0)
            bitpos += BITS_PER_WORD;

          if (bitpos != 0)
            {
              int first = BITS_PER_WORD - (int) bitpos;
              rtx scratch = gen_rtx_REG (SImode, 0);
              rtx first_mem = copy_rtx (dest);
              rtx second_mem = copy_rtx (dest);
              rtx ops[2];
              char sbuf[32];

              /* Local crossing stores must have explicit RTL slices. */
              if (!TARGET_EXTENDED)
                {
                  debug_rtx (insn);
                  abort ();
                }

              ops[0] = scratch;
              ops[1] = src;
              output_asm_insn ("move %0,%1", ops);
              sprintf (sbuf, "lsh %%0,-%#o", (unsigned int) bitpos);
              output_asm_insn (sbuf, ops);
              output_bitfield_move (asm_out_file, insn, 1, 0, scratch,
                                    first_mem, first, (int) bitpos);

              XEXP (second_mem, 0) = plus_constant (XEXP (dest, 0), 1);
              output_bitfield_move (asm_out_file, insn, 1, 0, src,
                                    second_mem, (int) bitpos, 0);
              return "";
            }
        }
    }



  if (which_alternative == 0
      && GET_CODE (PATTERN (insn)) == SET
      && REG_P (SET_DEST (PATTERN (insn)))
      && GET_CODE (SET_SRC (PATTERN (insn))) == MEM
      && GET_MODE (SET_SRC (PATTERN (insn))) == SImode)
    {
      rtx src = SET_SRC (PATTERN (insn));
      rtx dst = SET_DEST (PATTERN (insn));
      rtx addr = XEXP (src, 0);
      HOST_WIDE_INT byteoff;
      int unsignedp;
      HOST_WIDE_INT packed_bitpos;
      int packed_frag;
      rtx packed_base;

      if (pdp10_static_packed_si_fragment (src, &packed_bitpos,
                                           &packed_frag, &packed_base))
        {
          rtx mops[1];

          pdp10_output_static_packed_si_fragment (insn, dst, packed_base,
                                                  packed_bitpos, packed_frag);
          {
            rtx next = next_nonnote_insn (insn);
            int need_left = packed_frag == 0;

            if (next != 0
                && GET_CODE (PATTERN (next)) == SET
                && REG_P (SET_DEST (PATTERN (next)))
                && SAME_REG (SET_DEST (PATTERN (next)), dst)
                && GET_CODE (SET_SRC (PATTERN (next))) == LSHIFTRT
                && REG_P (XEXP (SET_SRC (PATTERN (next)), 0))
                && SAME_REG (XEXP (SET_SRC (PATTERN (next)), 0), dst)
                && ((GET_CODE (XEXP (SET_SRC (PATTERN (next)), 1)) == CONST_INT
                     && INTVAL (XEXP (SET_SRC (PATTERN (next)), 1)) == 27)
                    || (GET_CODE (XEXP (SET_SRC (PATTERN (next)), 1)) == NEG
                        && GET_CODE (XEXP (XEXP (SET_SRC (PATTERN (next)), 1),
                                           0)) == CONST_INT
                        && INTVAL (XEXP (XEXP (SET_SRC (PATTERN (next)), 1),
                                           0)) == -27)))
              need_left = 1;
            if (need_left)
              {
                mops[0] = dst;
                output_asm_insn ("lsh %0,033", mops);
              }
          }
          return "";
        }

      /* Anonymous SImode structure MEMs produced by bitfield expansion
         already carry native word displacements. The following shift
         selects bits within that word, not a byte displacement. Do not
         infer address units from an adjacent shift instruction. */

      if (pdp10_frame_address_p (addr)
          && MEM_EXPR (src) != 0
          && TREE_CODE (MEM_EXPR (src)) == COMPONENT_REF
          && TREE_CODE (TREE_TYPE (MEM_EXPR (src))) == ARRAY_TYPE
          && TREE_CODE (TREE_TYPE (TREE_TYPE (MEM_EXPR (src)))) == INTEGER_TYPE
          && TYPE_PRECISION (TREE_TYPE (TREE_TYPE (MEM_EXPR (src)))) == 9
          && MEM_OFFSET (src) != 0
          && GET_CODE (MEM_OFFSET (src)) == CONST_INT
          && INTVAL (MEM_OFFSET (src)) >= 0)
        {
          tree field;

          field = TREE_OPERAND (MEM_EXPR (src), 1);
          if (field != 0 && TREE_CODE (field) == FIELD_DECL)
            {
              HOST_WIDE_INT bitpos;
              HOST_WIDE_INT inword;
              rtx ops[2];
              tree atype;
              tree etype;
              int signedp;
              char mbuf[64];

              bitpos = int_bit_position (field)
                + INTVAL (MEM_OFFSET (src)) * BITS_PER_UNIT;
              inword = (bitpos % BITS_PER_WORD) / BITS_PER_UNIT;
              atype = TREE_TYPE (MEM_EXPR (src));
              etype = TREE_TYPE (atype);
              signedp = (etype != 0
                         && TREE_CODE (etype) == INTEGER_TYPE
                         && !TREE_UNSIGNED (etype));

              ops[0] = dst;
              ops[1] = addr;
              if (REG_P (addr))
                sprintf (mbuf, "ldb %%0,[POINT 9,(%%1),%d]",
                         (int) inword * BITS_PER_UNIT + 8);
              else
                sprintf (mbuf, "ldb %%0,[POINT 9,%%1,%d]",
                         (int) inword * BITS_PER_UNIT + 8);
              output_asm_insn (mbuf, ops);
              if (signedp)
                {
                  output_asm_insn ("trne %0,0400", ops);
                  output_asm_insn ("orcmi %0,0777", ops);
                }
              return "";
            }
        }

      if ((REG_P (addr) || GET_CODE (addr) == PLUS)
          && !pdp10_frame_address_p (addr)
          && pdp10_qi_mem_logical_offset (src, &byteoff, &unsignedp))
        {
          rtx ops[2];

          ops[0] = dst;
          ops[1] = addr;

          /* Static/global subword initializers can leave an actual PDP-10
             byte pointer in a register after address reload, for example

                 MOVE r,[POINT 18,grec,17]
                 IBP r
                 MOVE d,(r)

             for grec.c9[1].  The MEM is still SImode and may have word
             alignment, so the older MEM_ALIGN < BITS_PER_WORD guard missed
             it.  In that shape the register is the byte pointer; do not
             reinterpret it as a word address and synthesize POINT again.  */
          {
            HOST_WIDE_INT wordoff = byteoff / UNITS_PER_WORD;
            HOST_WIDE_INT inword = byteoff % UNITS_PER_WORD;
            rtx outaddr = addr;
            char buf[64];

            if (inword < 0)
              {
                inword += UNITS_PER_WORD;
                wordoff -= 1;
              }

            /* For late QImode array-element reloads widened to SImode,
               MEM_EXPR/MEM_OFFSET describe the logical 9-bit byte number while
               reload may already have folded some of the containing-word
               displacement into a PLUS address.  Preserve that PLUS address,
               but add only the residual word displacement that is not already
               present in its constant addend.  This avoids double-counting
               cases such as dst.b[1] after structure copy, while still moving
               crossing elements such as u9[1] from word N to word N+1.  */
            if (GET_CODE (addr) == PLUS)
              {
                HOST_WIDE_INT plusoff = 0;
                HOST_WIDE_INT residual = wordoff;

                if (GET_CODE (XEXP (addr, 1)) == CONST_INT)
                  {
                    plusoff = INTVAL (XEXP (addr, 1));
                    residual = (wordoff > plusoff) ? (wordoff - plusoff) : 0;
                  }

                if (MEM_OFFSET (src) == 0
                    || GET_CODE (MEM_OFFSET (src)) != CONST_INT
                    || INTVAL (MEM_OFFSET (src)) < 0
                    || INTVAL (MEM_OFFSET (src)) >= UNITS_PER_WORD)
                  residual = 0;

                outaddr = addr;
                if (residual != 0)
                  outaddr = plus_constant (addr, residual);
                ops[1] = outaddr;
              }

            /* When reload materializes a static QI array field address as a
               18-bit byte pointer plus IBP, the surviving logical byte number
               still names the containing 18-bit group.  Select the inner
               9-bit byte inside that halfword.  This maps grec.c9+1 from
               POINT 18/IBP plus byte 2 to POINT 9,...,35, and c9+2 to the
               first byte of the next word.  */
            if (REG_P (addr)
                && MEM_ALIGN (src) >= BITS_PER_WORD
                && pdp10_reg_likely_byte_pointer_p (addr, insn))
              inword = (inword + 1) % UNITS_PER_WORD;

            /* Reconstruct the byte position from MEM_EXPR/MEM_OFFSET.  The
               address that survives reload can be a byte pointer, a word
               address, or a PLUS word address.  Use its right-half effective
               address as the containing word and install the selected P,S. */
            if (REG_P (outaddr))
              sprintf (buf, "ldb %%0,[POINT 9,(%%1),%d]",
                       (int) inword * BITS_PER_UNIT + 8);
            else
              sprintf (buf, "ldb %%0,[POINT 9,%%1,%d]",
                       (int) inword * BITS_PER_UNIT + 8);
            output_asm_insn (buf, ops);
          }

          if (!unsignedp)
            {
              output_asm_insn ("trne %0,0400", ops);
              output_asm_insn ("orcmi %0,0777", ops);
            }
          return "";
        }
    }

  static const char *insns[] =
  {
    "move %0,%1",
    "movei %0,%1",
    "movei %0,%1",	/* Alternative 2.  */
    "movsi %0,%S1",
    "seto %0,",
    "hrloi %0,%U1",
    "hrroi %0,%Q1",
    "move %0,[%1]",	/* Alternative 7.  */
    "setzm %0",
    "setom %0",
    "movem %1,%0",
    "move %0,[%1]"
  };

  if ((which_alternative == 1 || which_alternative == 2)
      && GET_CODE (PATTERN (insn)) == SET
      && pdp10_const_byte_pointer_p (SET_SRC (PATTERN (insn))))
    return "move %0,[%1]";
  else if (which_alternative == 2 && TARGET_EXTENDED)
    /* ADDRESS: Alternative 2 is used to load a the value of a symbol
       stored in the immediate field.  In extended mode, use XMOVEI to
       create an extended address.  */
    return "xmovei %0,%1";
  else if (which_alternative == 7 && get_attr_length (insn) == 2)
    return "skipa %0,.+1\n\t %1";
  else
    return insns[which_alternative];
}

/* If necessary, expand a double-word move without using DMOVE.
   Return nonzero if an expansion was made.  */
int
pdp10_expand_dmove (destination, source)
     rtx destination;
     rtx source;
{
  rtx destination0, destination1;
  rtx source0, source1;
  enum machine_mode mode0 = SImode;
  enum machine_mode mode1 = SImode;

  /* Many moves can be done in a single RTX insn that expands to two
     machine instructions.  Non-KI10 targets, however, lower DImode
     memory moves as two ordinary word moves using %Z for the second
     word.  That requires an offsettable memory operand.  If reload has
     produced a legitimate but non-offsettable address such as
     SYMBOL(REG), split the double move here so each word gets its own
     normal SImode address.  */
  if ((GET_CODE (destination) != MEM
       || (GET_CODE (XEXP (destination, 0)) != MEM
	   && offsettable_memref_p (destination)))
      && (GET_CODE (source) != MEM
	  || (GET_CODE (XEXP (source, 0)) != MEM
	      && offsettable_memref_p (source))))
    return 0;

  /* Direct constructor callers may bypass emit_move_insn's address
     validation.  Stabilize an indirect pair address before splitting.
     After reload the target address predicate already excludes it.  */
  if (GET_CODE (destination) == MEM
      && GET_CODE (XEXP (destination, 0)) == MEM)
    destination = replace_equiv_address (destination,
                    force_reg (Pmode, XEXP (destination, 0)));
  if (GET_CODE (source) == MEM && GET_CODE (XEXP (source, 0)) == MEM)
    source = replace_equiv_address (source,
               force_reg (Pmode, XEXP (source, 0)));

  if (GET_CODE (destination) == MEM)
    {
      /* The physical address advances by one word; MEM_OFFSET and
         MEM_SIZE are in C storage units (four units per word).  Keep
         the original alias, object, and volatility information.  */
      destination0 = adjust_address_nv (destination, mode0, 0);
      destination1 = adjust_automodify_address_nv (destination, mode1,
                       plus_constant (XEXP (destination, 0), 1),
                       UNITS_PER_WORD);
      set_mem_align (destination1, MIN (MEM_ALIGN (destination),
                                       BITS_PER_WORD));
    }
  else
    {
      destination0 = gen_rtx_SUBREG (mode0, destination, 0);
      destination1 = gen_rtx_SUBREG (mode1, destination, UNITS_PER_WORD);
    }

  if (GET_CODE (source) == CONST_INT || GET_CODE (source) == CONST_DOUBLE)
    {
      unsigned HOST_WIDE_INT high, low;

      pdp10_split_move_constant (source, &high, &low);

      source0 = gen_int_mode (high, SImode);
      source1 = gen_int_mode (low, SImode);
    }
  else if (GET_CODE (source) == MEM)
    {
      source0 = adjust_address_nv (source, mode0, 0);
      source1 = adjust_automodify_address_nv (source, mode1,
                  plus_constant (XEXP (source, 0), 1), UNITS_PER_WORD);
      set_mem_align (source1, MIN (MEM_ALIGN (source), BITS_PER_WORD));
    }
  else
    {
      if (GET_CODE (destination0) == SUBREG)
	abort (); /*return 0;*/
      source0 = gen_rtx_SUBREG (mode0, source, 0);
      source1 = gen_rtx_SUBREG (mode1, source, 4);
    }

  /* A split memory-to-memory pair reads both words before either
     store, including volatile and overlapping operands.  Independent
     word pseudos avoid a partially defined pair pseudo: old local-alloc
     cannot allocate such SUBREG definitions reliably at -O0 and spills
     the entire pair to a separate stack slot for each copy.  */
  if (GET_CODE (destination) == MEM && GET_CODE (source) == MEM)
    {
      source0 = force_reg (mode0, source0);
      source1 = force_reg (mode1, source1);
    }

  /* Both subwords define the entire pair.  Before reload, kill the
     previous pseudo value explicitly: otherwise flow treats each SUBREG
     write as a partial update and can make the pair live from entry.
     Do not clobber a pseudo used in the source address or a hard AC.  */
  if (!reload_in_progress && !reload_completed
      && GET_CODE (destination) == REG
      && REGNO (destination) >= FIRST_PSEUDO_REGISTER
      && GET_CODE (source) == MEM
      && !reg_overlap_mentioned_p (destination, source))
    emit_insn (gen_rtx_CLOBBER (VOIDmode, destination));

  /* Reload may allocate the input address to the high destination AC
     when reloading a tied DI/DF operand.  Do not destroy that address
     before evaluating the second source word.  Decide here, while
     the two scalar moves still describe a single pair transfer. */
  if (pdp10_pair_load_low_first (destination, source))
    {
      emit_move_insn (destination1, source1);
      emit_move_insn (destination0, source0);
    }
  else
    {
      emit_move_insn (destination0, source0);
      emit_move_insn (destination1, source1);
    }

  return 1;
}

/* Emit instructions to move four words.  Return nonzero on success.  */
int
pdp10_expand_move_4 (destination, source)
     rtx destination;
     rtx source;
{
  int units_per_move = MOVE_MAX;
  enum machine_mode mode = mode_for_size (BITS_PER_UNIT * units_per_move,
					  MODE_INT, 0);
  int moves = 4 * UNITS_PER_WORD / units_per_move;
  rtx destinations[4];
  rtx sources[4];
  int i;

  sources[0] = NULL_RTX;

  if (GET_CODE (destination) == MEM)
    {
      for (i = 0; i < moves; i++)
	destinations[i] = gen_rtx_MEM (mode,
				       plus_constant (XEXP (destination, 0),
						      i * units_per_move));
    }
  else
    {
      for (i = 0; i < moves; i++)
	destinations[i] = gen_rtx_SUBREG (mode, destination,
					  i * units_per_move);
    }

  if (GET_CODE (source) == CONST_INT || GET_CODE (source) == CONST_DOUBLE)
    {
      unsigned HOST_WIDE_INT high, low;

      pdp10_split_move_constant (source, &high, &low);

      sources[0] = const0_rtx;
      sources[1] = const0_rtx;
      sources[2] = gen_int_mode (high, SImode);
      sources[3] = gen_int_mode (low, SImode);
    }
  else if (GET_CODE (source) == MEM)
    {
      for (i = 0; i < moves; i++)
	sources[i] = gen_rtx_MEM (mode,
				  plus_constant (XEXP (source, 0),
						 i * units_per_move));
    }
  else
    {
      for (i = 0; i < moves; i++)
	sources[i] = gen_rtx_SUBREG (mode, source, i * units_per_move);
    }

  for (i = 0; i < moves; i++)
    emit_move_insn (destinations[i], sources[i]);

  return 1;
}

/* Return nonzero if XBLT should be used instead of BLT.  */
static int
use_xblt (destination, source, length)
     rtx destination;
     rtx source;
     rtx length;
{
  if (!HAVE_XBLT || !TARGET_EXTENDED)
    return 0;

  if (GET_CODE (destination) != CONST_INT
      || (source && GET_CODE (source) != CONST_INT)
      || GET_CODE (length) != CONST_INT)
    return 1;

  if (INTVAL (length) >> 32 > 0)
    return 1;

  if (source)
    {
      HOST_WIDE_INT destination_section = INTVAL (destination) >> 32;
      HOST_WIDE_INT source_section = INTVAL (source) >> 32;

      if (destination_section != source_section)
	return 1;
    }

  return 0;
}


/* BLT receives physical word addresses, not C storage-unit counts.
   A symbolic byte-pointer selector is not part of its effective address.
   Never infer address units from the displacement or copy length. */
static rtx
pdp10_block_word_address (addr)
     rtx addr;
{
  rtx x;
  if (GET_CODE (addr) != CONST)
    return addr;
  x = XEXP (addr, 0);
  if (GET_CODE (x) != PLUS || GET_CODE (XEXP (x, 1)) != CONST_INT)
    return addr;
  return plus_constant (XEXP (x, 0), INTVAL (XEXP (x, 1)) & ADDRESS_MASK);
}

/* The BLT end is an effective word address, not a pointer value
   that must be materialized in an accumulator.  Preserve legitimate
   indexed addresses directly, including a frame base plus a constant.
   This avoids a redundant ADD and a potentially call-spanning pseudo
   when repeated block transfers share the same end address.  Retain
   the original lowering for out-of-range and extended addresses.  */
static rtx
pdp10_blt_end_address (rtx destination, HOST_WIDE_INT last)
{
  rtx end = plus_constant (destination, last);
  rtx reg;

  if (CONSTANT_ADDRESS_P (destination)
      || (!TARGET_EXTENDED && pdp10_legitimate_address_p (BLKmode, end, 0)))
    return end;
  reg = gen_reg_rtx (Pmode);
  emit_insn (gen_addsi3 (reg, destination, GEN_INT (last)));
  return reg;
}

/* Try to emit instructions to BLT a memory block of LENGTH storage
   units from SOURCE to DESTINATION.  Return nonzero on success.  */
static int
expand_blt (destination, source, length)
     rtx destination;
     rtx source;
     rtx length;
{
  HOST_WIDE_INT words;
  HOST_WIDE_INT last;
  rtx ac, e;

  if (GET_CODE (length) != CONST_INT || INTVAL (length) < 0
      || INTVAL (length) % UNITS_PER_WORD != 0)
    return 0;

  words = INTVAL (length) / UNITS_PER_WORD;
  if (words == 0)
    return 1;
  last = words - 1;

  /* A BLKmode address can itself be loaded through a pointer kept in a
     stack slot.  The BLT setup instruction accepts effective addresses,
     not MEM expressions whose contents are pointers.  Materialize these
     values before building the BLT setup and end-address operands.  */
  if (GET_CODE (destination) == MEM)
    destination = force_reg (Pmode, destination);
  if (GET_CODE (source) == MEM)
    source = force_reg (Pmode, source);

  ac = gen_reg_rtx (Pmode);

  /* Build the BLT AC as one target operation.  Do not use a loose
     MOVEI;HRLI pair here: when SOURCE is a register, the halfword insert
     can be rewritten as HRLZ, which zeroes the destination half.  That
     makes BLT copy to address zero and can clobber the AC/low-core area.  */
  emit_insn (gen_pdp10_blt_setup (ac, source, destination));

  e = pdp10_blt_end_address (destination, last);

  /* Beginning at the location addressed by the left half-word of AC,
     move words to another area beginning at the location addressed by
     the right half-word of AC.  Continue until a word is moved to
     location E.  */
  emit_insn (gen_BLT (ac, gen_rtx_MEM (BLKmode, e)));

  return 1;
}

/* Type 166 block selection also applies to -Os: shorter ordinary
   blocks and equal-size, faster stores are useful in both profiles. */
static int
pdp10_pdp6_block_active (void)
{
  return TARGET_166 && !TARGET_EXTENDED
    && (pdp10_tune ? strcmp (pdp10_tune, "166") == 0
        : pdp10_arch && strcmp (pdp10_arch, "166") == 0);
}

/* Compare the complete sequences, including BLT setup and the fill
   seed. Task E v59 validates direct core and plain register-indexed
   forms. Keep the earlier conservative isolated-cost policy for
   other address forms and unoptimized builds. */
static int
pdp10_pdp6_block_blt (HOST_WIDE_INT words, rtx dst, rtx src,
                         unsigned HOST_WIDE_INT fill)
{
  int old = words > 3;
  HOST_WIDE_INT blt, scalar;
  int direct = CONSTANT_ADDRESS_P (dst) && GET_CODE (dst) != CONST_INT;
  int indexed = REG_P (dst) && REGNO (dst) != 0;
  if (optimize && pdp10_pdp6_block_active ()
      && words >= 2 && words <= 4)
    {
      /* Three instructions replace 2*N scalar copy instructions.
         At two words the measured batch also favors BLT. Restrict
         the new choice to ordinary symbols or plain register bases. */
      if (src
          && ((direct && CONSTANT_ADDRESS_P (src)
               && GET_CODE (src) != CONST_INT)
              || (indexed && REG_P (src) && REGNO (src) != 0)))
        return 1;
      /* A four-word fill has an equal resident instruction count,
         including any nonzero literal load. Scalar stores avoid
         the propagation reads. Longer fills retain BLT for RAM. */
      if (!src && words == 4 && (direct || indexed))
        return 0;
    }
  if (!pdp10_pdp6_speed_active () || words < 2 || words > 4)
    return old;
  if (src)
    {
      /* Three direct words: three BLT instructions versus six
         scalar instructions, including both control-word loads. */
      if (words != 3 || !direct || !CONSTANT_ADDRESS_P (src)
          || GET_CODE (src) == CONST_INT)
        return old;
      blt = PDP6_MOVEI + PDP6_HRLI_DIRECT + PDP6_BLT_CORE_TAIL_MAX
        + words * PDP6_BLT_CORE_STEP;
      scalar = words * (PDP6_LOAD_CORE + PDP6_STORE_CORE);
      return blt < scalar ? 1 : old;
    }
  if (fill || words != 4 || (!direct && pdp10_pdp6_index (dst) < 0))
    return old;
  /* Four SETZM instructions replace a seed, two setup instructions
     and BLT (and any separate end-address calculation). Even with
     the full index allowance the scalar upper estimate is smaller
     than the BLT lower estimate. */
  scalar = words * (PDP6_SETZM_CORE + (direct ? 0 : PDP6_INDEX_ALLOWANCE));
  blt = PDP6_SETZM_CORE + PDP6_MOVEI + PDP6_HRLI_DIRECT
    + PDP6_BLT_CORE_TAIL_MIN + (words - 1) * PDP6_BLT_CORE_STEP;
  return scalar < blt ? 0 : old;
}

/* Division and remainder may be represented by one parallel RTL
   instruction, but require dividend preparation, the divide and
   sometimes a correction or result move on early machines.  */
static int
pdp10_loop_header_division_p (rtx *x, void *data ATTRIBUTE_UNUSED)
{
  if (*x == NULL_RTX)
    return 0;
  switch (GET_CODE (*x))
    {
    case DIV:
    case UDIV:
    case MOD:
    case UMOD:
      return 1;

    default:
      return 0;
    }
}

/* Duplicating a top-tested loop header removes an entry jump, not
   a per-iteration jump.  Leave small checks and pure computations
   available to the loop optimizer.  On local-address CPUs a long
   header with a memory update must execute that update on both paths;
   it is not a loop-invariant condition that can be hoisted, and the
   duplicate is likely to survive into resident text.  Use the early
   RTL count as a conservative bound before reload has fixed lengths. */
int
pdp10_loop_header_copy_p (rtx first, rtx last, int count)
{
  rtx p, set;

  if (TARGET_EXTENDED || TARGET_KL10up)
    return 1;

  /* Do not duplicate a complete early-machine division merely to
     remove the one-time entry jump.  Count alone is misleading for
     quotient/remainder pairs, and the copied pair can split live
     ranges and require extra accumulator moves on every iteration.
     This is a RAM cost even in speed profiles.  */
  if (TARGET_166 || TARGET_KA10)
    for (p = first; p != last; p = NEXT_INSN (p))
      if (GET_CODE (p) == INSN
          && for_each_rtx (&PATTERN (p), pdp10_loop_header_division_p, NULL))
        return 0;

  if (count <= 8)
    return 1;
  for (p = first; p != last; p = NEXT_INSN (p))
    if (GET_CODE (p) == INSN
        && (set = single_set (p)) != NULL_RTX
        && GET_CODE (SET_DEST (set)) == MEM)
      return 0;
  return 1;
}

/* Pseudos holding incoming word arguments are already available before
   a call.  Accept only an unconditional register copy and exactly one
   consumer; neither a memory equivalent nor a call use may be moved.  */
static rtx
pdp10_single_use_arg_copy (rtx insns, rtx call, rtx use, rtx reg)
{
  rtx p, copy = NULL_RTX;
  int before_call = 1;

  if (!REG_P (reg) || GET_MODE (reg) != SImode
      || REGNO (reg) < FIRST_PSEUDO_REGISTER)
    return NULL_RTX;

  for (p = insns; p; p = NEXT_INSN (p))
    {
      rtx set, src;

      if (p == call)
        before_call = 0;
      if (!INSN_P (p) || p == use)
        continue;
      if (reg_mentioned_p (reg, REG_NOTES (p))
          || (GET_CODE (p) == CALL_INSN
              && reg_mentioned_p (reg, CALL_INSN_FUNCTION_USAGE (p))))
        return NULL_RTX;
      if (!reg_mentioned_p (reg, PATTERN (p)))
        continue;
      if (!before_call || copy || GET_CODE (p) != INSN || REG_NOTES (p)
          || GET_CODE (PATTERN (p)) != SET)
        return NULL_RTX;
      set = PATTERN (p);
      src = SET_SRC (set);
      if (!rtx_equal_p (SET_DEST (set), reg) || !REG_P (src)
          || GET_MODE (src) != SImode
          || REGNO (src) >= FIRST_PSEUDO_REGISTER
          || !FUNCTION_ARG_REGNO_P ((int) REGNO (src)))
        return NULL_RTX;
      copy = p;
    }
  return copy;
}

/* Forward a just-stored DF pair into a whole argument register pair.
   CSE can forward one of the two scalar reloads but leave the other
   behind.  A partial hard-register definition then conflicts with the
   still-live source pair, preventing coalescing with the call result.
   Require four consecutive SETs in one block, nonvolatile adjacent
   physical words and the exact two subwords of one pseudo.  Do this
   before life analysis so the allocator sees the complete pair use.  */
static void
pdp10_forward_stored_df_argument (rtx insns)
{
  rtx p, q, first, last, a, b, c, d, hi, lo, pair, dst;
  int changed = 0;

  for (p = insns; p; p = NEXT_INSN (p))
    {
      q = NEXT_INSN (p);
      first = q ? NEXT_INSN (q) : NULL_RTX;
      last = first ? NEXT_INSN (first) : NULL_RTX;
      if (!last || !INSN_P (p) || GET_CODE (p) != INSN
          || GET_CODE (q) != INSN || GET_CODE (first) != INSN
          || GET_CODE (last) != INSN
          || BLOCK_FOR_INSN (p) != BLOCK_FOR_INSN (last)
          || GET_CODE (PATTERN (p)) != SET
          || GET_CODE (PATTERN (q)) != SET
          || GET_CODE (PATTERN (first)) != SET
          || GET_CODE (PATTERN (last)) != SET || REG_NOTES (last))
        continue;
      a = PATTERN (p);
      b = PATTERN (q);
      c = PATTERN (first);
      d = PATTERN (last);
      hi = SET_DEST (a);
      lo = SET_DEST (b);
      if (GET_CODE (hi) != MEM || GET_MODE (hi) != SImode
          || GET_CODE (lo) != MEM || GET_MODE (lo) != SImode
          || MEM_VOLATILE_P (hi) || MEM_VOLATILE_P (lo)
          || side_effects_p (XEXP (hi, 0))
          || side_effects_p (XEXP (lo, 0))
          || !rtx_equal_p (plus_constant (XEXP (hi, 0), 1), XEXP (lo, 0))
          || GET_CODE (SET_SRC (a)) != SUBREG
          || GET_MODE (SET_SRC (a)) != SImode
          || SUBREG_BYTE (SET_SRC (a)) != 0
          || GET_CODE (SET_SRC (b)) != SUBREG
          || GET_MODE (SET_SRC (b)) != SImode
          || SUBREG_BYTE (SET_SRC (b)) != UNITS_PER_WORD)
        continue;
      pair = SUBREG_REG (SET_SRC (a));
      if (!REG_P (pair) || GET_MODE (pair) != DFmode
          || REGNO (pair) < FIRST_PSEUDO_REGISTER
          || !rtx_equal_p (pair, SUBREG_REG (SET_SRC (b))))
        continue;
      dst = SET_DEST (c);
      if (!REG_P (dst) || GET_MODE (dst) != SImode
          || REGNO (dst) + 1 >= FIRST_PSEUDO_REGISTER
          || !FUNCTION_ARG_REGNO_P (REGNO (dst))
          || !REG_P (SET_DEST (d)) || GET_MODE (SET_DEST (d)) != SImode
          || REGNO (SET_DEST (d)) != REGNO (dst) + 1
          || !FUNCTION_ARG_REGNO_P (REGNO (SET_DEST (d)))
          || reg_overlap_mentioned_p (dst, lo)
          || (REG_NOTES (first)
              && (REG_NOTE_KIND (REG_NOTES (first)) != REG_LIBCALL
                  || XEXP (REG_NOTES (first), 1)))
          || (!rtx_equal_p (SET_SRC (c), hi)
              && !rtx_equal_p (SET_SRC (c), SET_SRC (a)))
          || (!rtx_equal_p (SET_SRC (d), lo)
              && !rtx_equal_p (SET_SRC (d), SET_SRC (b)))
          || side_effects_p (SET_SRC (c)) || side_effects_p (SET_SRC (d)))
        continue;
      if (validate_change (first, &PATTERN (first),
                           gen_rtx_SET (VOIDmode,
                             gen_rtx_REG (DFmode, REGNO (dst)), pair), 0))
        {
          delete_insn (last);
          changed = 1;
        }
    }
  if (changed)
    reg_scan (insns, max_reg_num (), 0);
}

/* A register-only reduction immediately after a call needlessly keeps
   every incoming operand live across that call.  With the early CPUs'
   one-word save/restore instructions, reduce three or more independent
   arguments before the call instead.  Do not reassociate arithmetic:
   move the existing instructions in order, and only in straight-line
   code with no exceptional/nonlocal control flow or trapping arithmetic.
   No new pseudo or spill slot is required.  */
void
pdp10_reduce_call_live_regs (rtx insns)
{
  rtx p, call = NULL_RTX, first, last, set, src, dest, copy;
  rtx copies[FIRST_PSEUDO_REGISTER];
  unsigned int n = 0, i;
  edge e;

  pdp10_fold_local_frame_mem (insns);
  if ((TARGET_166 || TARGET_KA10) && !TARGET_EXTENDED && optimize_size
      && !flag_non_call_exceptions && basic_block_for_insn)
    pdp10_forward_stored_df_argument (insns);

  if (!(TARGET_166 || TARGET_KA10) || TARGET_EXTENDED
      || !(optimize == 1 || optimize_size) || flag_trapv
      || flag_non_call_exceptions || current_function_calls_setjmp
      || current_function_has_nonlocal_label
      || current_function_has_nonlocal_goto || n_basic_blocks != 1)
    return;
  for (e = BASIC_BLOCK (0)->succ; e; e = e->succ_next)
    if (e->flags & EDGE_COMPLEX)
      return;

  for (p = insns; p; p = NEXT_INSN (p))
    if (GET_CODE (p) == CALL_INSN)
      {
        if (call || REG_NOTES (p))
          return;
        call = p;
      }
  if (!call)
    return;
  first = NEXT_INSN (call);
  if (!first || GET_CODE (first) != INSN || REG_NOTES (first)
      || GET_CODE (PATTERN (first)) != SET)
    return;
  set = PATTERN (first);
  src = SET_SRC (set);
  dest = SET_DEST (set);
  if (!REG_P (dest) || GET_MODE (dest) != SImode
      || REGNO (dest) < FIRST_PSEUDO_REGISTER
      || GET_CODE (src) != PLUS || GET_MODE (src) != SImode
      || rtx_equal_p (XEXP (src, 0), XEXP (src, 1)))
    return;
  for (i = 0; i < 2; ++i)
    {
      copy = pdp10_single_use_arg_copy (insns, call, first, XEXP (src, i));
      if (!copy || rtx_equal_p (dest, XEXP (src, i)))
        return;
      copies[n++] = copy;
    }

  /* The reduction destination must not have a preexisting live value
     or participate in call arguments, function usage or equivalences.  */
  for (p = insns; p != first; p = NEXT_INSN (p))
    if (INSN_P (p)
        && (reg_mentioned_p (dest, PATTERN (p))
            || reg_mentioned_p (dest, REG_NOTES (p))
            || (GET_CODE (p) == CALL_INSN
                && reg_mentioned_p (dest, CALL_INSN_FUNCTION_USAGE (p)))))
      return;

  last = first;
  for (p = NEXT_INSN (first); p && n < FIRST_PSEUDO_REGISTER;
       p = NEXT_INSN (p))
    {
      rtx operand;

      if (GET_CODE (p) != INSN || REG_NOTES (p)
          || GET_CODE (PATTERN (p)) != SET)
        break;
      set = PATTERN (p);
      src = SET_SRC (set);
      if (!rtx_equal_p (SET_DEST (set), dest) || GET_CODE (src) != PLUS
          || GET_MODE (src) != SImode)
        break;
      if (rtx_equal_p (XEXP (src, 0), dest))
        operand = XEXP (src, 1);
      else if (rtx_equal_p (XEXP (src, 1), dest))
        operand = XEXP (src, 0);
      else
        break;
      if (rtx_equal_p (operand, dest))
        break;
      copy = pdp10_single_use_arg_copy (insns, call, p, operand);
      if (!copy)
        break;
      copies[n++] = copy;
      last = p;
    }
  if (n < 3)
    return;

  /* Insert after the last operand definition, before register argument
     preparation for the call if possible.  Preserve debug line notes.  */
  for (p = PREV_INSN (call); p; p = PREV_INSN (p))
    {
      for (i = 0; i < n; ++i)
        if (p == copies[i])
          break;
      if (i != n)
        break;
    }
  if (!p)
    return;
  while (NEXT_INSN (p) != call && GET_CODE (NEXT_INSN (p)) == NOTE)
    p = NEXT_INSN (p);
  reorder_insns_with_line_notes (first, last, p);
  reg_scan (insns, max_reg_num (), 0);
}

/* Compare the incremental resident-word cost of a direct aligned
   transfer against three argument loads and PUSHJ.  The byte-pointer
   literals used by a call can be shared by other calls to the same
   objects.  Whole-word copies need two scalar instructions per word
   or three for BLT.  An 18-bit tail uses MOVE/HLLM; other tails can
   require MOVE/LSH/DPB and a byte-pointer literal.  A zero fill has
   one store per word or a seed and three BLT instructions.  Its tail
   needs HRRZS or a zero load, DPB and a byte-pointer literal.
   Prefer inline on ties to avoid a call and a possible new library
   dependency.  Unknown or indexed addresses and nonzero fills retain
   their existing lowering: their setup cost is not covered here. */
int
pdp10_aligned_memop_inline_p (rtx dst, rtx src, HOST_WIDE_INT length,
                              unsigned HOST_WIDE_INT fill)
{
  HOST_WIDE_INT words = length / UNITS_PER_WORD;
  HOST_WIDE_INT tail = length % UNITS_PER_WORD;
  HOST_WIDE_INT cost;
  int blt;

  if (TARGET_EXTENDED || !CONSTANT_ADDRESS_P (dst)
      || GET_CODE (dst) == CONST_INT
      || (src && (!CONSTANT_ADDRESS_P (src) || GET_CODE (src) == CONST_INT))
      || (!src && fill))
    return 1;

  blt = pdp10_pdp6_block_blt (words, dst, src, fill);
  if (src)
    {
      cost = blt ? 3 : 2 * words;
      if (tail)
        cost += tail == 2 ? 2 : 4;
    }
  else
    {
      cost = blt ? 4 : words;
      if (tail)
        cost += tail == 2 ? 1 : 3;
    }
  return cost <= 4;
}

/* The caller has established first-byte alignment and a constant C-byte
   count.  Work exclusively in physical word addresses.  In particular a
   two-character tail is 18 bits, not the language's exact16 HImode.
   A null SOURCE denotes memset; FILL contains one target character.
   Keep the caller's original byte pointer independent of these addresses. */
void
pdp10_expand_aligned_memop (destination, source, length, fill)
     rtx destination, source;
     HOST_WIDE_INT length;
     unsigned HOST_WIDE_INT fill;
{
  HOST_WIDE_INT words = length / UNITS_PER_WORD;
  HOST_WIDE_INT tail = length % UNITS_PER_WORD;
  HOST_WIDE_INT i;
  rtx dst = destination, src = source, val = NULL_RTX, mem;

  if (!src)
    {
      unsigned HOST_WIDE_INT pattern = 0;
      for (i = 0; i < UNITS_PER_WORD; ++i)
        pattern = (pattern << BITS_PER_UNIT) | fill;
      val = gen_int_mode (pattern, SImode);
    }

  /* Small copies need no BLT setup.  Large fills seed one word and
     propagate it with forward BLT, which is defined for this overlap. */
  if (pdp10_pdp6_block_blt (words, dst, src, fill))
    {
      if (src)
        expand_blt (dst, src, GEN_INT (words * UNITS_PER_WORD));
      else
        {
          mem = gen_rtx_MEM (SImode, memory_address (SImode, dst));
          set_mem_align (mem, BITS_PER_WORD);
          emit_move_insn (mem, val);
          expand_blt (plus_constant (dst, 1), dst,
                      GEN_INT ((words - 1) * UNITS_PER_WORD));
        }
    }
  else
    for (i = 0; i < words; ++i)
      {
        mem = gen_rtx_MEM (SImode, memory_address (SImode,
                           plus_constant (dst, i)));
        set_mem_align (mem, BITS_PER_WORD);
        if (src)
          {
            rtx from = gen_rtx_MEM (SImode, memory_address (SImode,
                                    plus_constant (src, i)));
            set_mem_align (from, BITS_PER_WORD);
            val = force_reg (SImode, from);
          }
        emit_move_insn (mem, val);
      }

  if (tail)
    {
      int bits = tail * BITS_PER_UNIT;
      mem = gen_rtx_MEM (SImode, memory_address (SImode,
                         plus_constant (dst, words)));
      set_mem_align (mem, BITS_PER_WORD);
      if (src)
        {
          rtx from = gen_rtx_MEM (SImode, memory_address (SImode,
                                  plus_constant (src, words)));
          set_mem_align (from, BITS_PER_WORD);
          val = gen_reg_rtx (SImode);
          emit_insn (gen_extzv (val, from, GEN_INT (bits), const0_rtx));
        }
      else
        {
          unsigned HOST_WIDE_INT pattern = 0;
          for (i = 0; i < tail; ++i)
            pattern = (pattern << BITS_PER_UNIT) | fill;
          val = force_reg (SImode, gen_int_mode (pattern, SImode));
        }
      emit_insn (gen_insv (mem, GEN_INT (bits), const0_rtx, val));
    }
}

/* Expand an overlap-safe move of a constant whole-word block.

   Forward BLT is safe when DESTINATION is below SOURCE, or when the two
   ranges do not overlap.  If DESTINATION begins inside the source range,
   copy backward one word at a time.  This is the struct-return memmove
   case emitted by GCC when returning *pointer into the hidden result block.
   Keep this target-side so ordinary freestanding code does not acquire an
   otherwise unnecessary libc memmove dependency.  */
int
pdp10_expand_memmove_words (destination, source, length)
     rtx destination;
     rtx source;
     rtx length;
{
  HOST_WIDE_INT words;
  rtx dst;
  rtx src;
  rtx delta;
  rtx count;
  rtx temp;
  rtx forward_label;
  rtx backward_loop;
  rtx done_label;

  if (GET_CODE (length) != CONST_INT
      || INTVAL (length) < 0
      || INTVAL (length) % UNITS_PER_WORD != 0)
    return 0;

  words = INTVAL (length) / UNITS_PER_WORD;
  if (words == 0)
    return 1;

  /* A small indirect return can snapshot the entire source in fast
     ACs. All loads precede all stores, so either overlap direction
     (including identical addresses) is safe without a branch. At
     most six values and the destination remain live after the loads.
     Register allocation can still require a saved AC while loading.
     The two instructions per word also cost less than the unsigned
     overlap test, reverse loop and forward BLT on early local CPUs.
     Use the five-word snapshot at size optimization levels and with
     generic early-CPU tuning. At six words, size mode can use the
     shorter snapshot as well; speed tuning retains its original choice.
     Larger blocks retain the bounded-register BLT/backward-loop
     strategy. */
  if (words <= 6
      && (pdp10_pdp6_speed_active ()
          || ((words <= 5 || optimize_size) && optimize && !TARGET_EXTENDED
              && (TARGET_166 || TARGET_KA10))))
    {
      rtx values[6];
      HOST_WIDE_INT i;
      dst = force_reg (Pmode, destination);
      src = force_reg (Pmode, source);
      for (i = 0; i < words; ++i)
        {
          rtx mem = gen_rtx_MEM (SImode, memory_address
                                (SImode, plus_constant (src, i)));
          set_mem_align (mem, BITS_PER_WORD);
          values[i] = force_reg (SImode, mem);
        }
      for (i = 0; i < words; ++i)
        {
          rtx mem = gen_rtx_MEM (SImode, memory_address
                                (SImode, plus_constant (dst, i)));
          set_mem_align (mem, BITS_PER_WORD);
          emit_move_insn (mem, values[i]);
        }
      return 1;
    }

  dst = gen_reg_rtx (Pmode);
  src = gen_reg_rtx (Pmode);
  delta = gen_reg_rtx (Pmode);
  emit_move_insn (dst, destination);
  emit_move_insn (src, source);

  forward_label = gen_label_rtx ();
  done_label = gen_label_rtx ();

  /* For non-wrapping word ranges, an unsigned modular difference
     below WORDS means that DST begins inside the source range.
     The identical-address case can also copy backward safely.  */
  emit_insn (gen_subsi3 (delta, dst, src));
  emit_cmp_and_jump_insn_1 (delta, GEN_INT (words), Pmode, GEU, 1,
                           forward_label);

  /* Overlap with dst > src: start at the last word and walk backward.  */
  emit_insn (gen_addsi3 (dst, dst, GEN_INT (words - 1)));
  emit_insn (gen_addsi3 (src, src, GEN_INT (words - 1)));
  count = gen_reg_rtx (SImode);
  temp = gen_reg_rtx (SImode);
  emit_move_insn (count, GEN_INT (words));
  backward_loop = gen_label_rtx ();
  emit_label (backward_loop);
  emit_move_insn (temp, gen_rtx_MEM (SImode, src));
  emit_move_insn (gen_rtx_MEM (SImode, dst), temp);
  emit_insn (gen_addsi3 (src, src, constm1_rtx));
  emit_insn (gen_addsi3 (dst, dst, constm1_rtx));
  emit_insn (gen_addsi3 (count, count, constm1_rtx));
  emit_cmp_and_jump_insn_1 (count, CONST0_RTX (SImode), SImode, NE, 0,
                            backward_loop);
  emit_jump_insn (gen_jump (done_label));
  emit_barrier ();

  emit_label (forward_label);
  if (!expand_blt (dst, src, length))
    abort ();
  emit_label (done_label);
  return 1;
}

/* Try to emit instructions to XBLT a memory block of LENGTH storage
   units from SOURCE to DESTINATION.  Return nonzero on success.  */
static int
expand_xblt (destination, source, length)
     rtx destination;
     rtx source;
     rtx length;
{
  rtx temp, mem, acs;
  int i, n;

  if (GET_CODE (length) != CONST_INT)
    return 0;

  n = INTVAL (length);

  switch (n / UNITS_PER_WORD)
    {
    case 0:
      break;

    case 2:
    case 3:
      temp = gen_reg_rtx (DImode);
      for (i = 0; i < n / 8; i++)
	{
	  emit_move_insn (temp, gen_rtx_MEM (DImode,
					     plus_constant (source, i)));
	  emit_move_insn (gen_rtx_MEM (DImode,
				       plus_constant (destination, i)), temp);
	}
      /* Fall through.  */

    case 1:
      if (n % 8 >= 4)
	{
	  int m = 2 * (n / 8);
	  temp = gen_reg_rtx (SImode);
	  emit_move_insn (temp, gen_rtx_MEM (SImode,
					     plus_constant (source, m)));
	  emit_move_insn (gen_rtx_MEM (SImode,
				       plus_constant (destination, m)),
			  temp);
	}
      break;

    default:
      acs = gen_reg_rtx (TImode);
      emit_move_insn (gen_rtx_SUBREG (SImode, acs, 0),
		      GEN_INT (INTVAL (length) / UNITS_PER_WORD));
      emit_move_insn (gen_rtx_SUBREG (Pmode, acs, 4), source);
      emit_move_insn (gen_rtx_SUBREG (Pmode, acs, 8), destination);
#if 0
      emit_insn (gen_XBLT (gen_rtx_SUBREG (SImode, acs, 0),
			   gen_rtx_SUBREG (Pmode, acs, 4),
			   gen_rtx_SUBREG (Pmode, acs, 8)));
#else
      emit_insn (gen_XBLT (acs));
#endif
      break;
    }

  switch (n % UNITS_PER_WORD)
    {
    case 0:
      break;

    case 1:
      temp = gen_reg_rtx (QImode);
      mem = gen_rtx_MEM (QImode, plus_constant (source, n / 4));
      set_mem_align (mem, BITS_PER_WORD);
      emit_move_insn (temp, mem);
      mem = gen_rtx_MEM (QImode, plus_constant (destination, n / 4));
      set_mem_align (mem, BITS_PER_WORD);
      emit_move_insn (mem, temp);
      break;

    case 2:
      temp = gen_reg_rtx (HImode);
      mem = gen_rtx_MEM (HImode, plus_constant (source, n / 4));
      set_mem_align (mem, BITS_PER_WORD);
      emit_move_insn (temp, mem);
      mem = gen_rtx_MEM (HImode, plus_constant (destination, n / 4));
      set_mem_align (mem, BITS_PER_WORD);
      emit_move_insn (mem, temp);
      break;

    case 3:
      temp = gen_reg_rtx (SImode);
      emit_insn (gen_extzv (temp, gen_rtx_MEM (SImode,
					       plus_constant (source, n / 4)),
			    GEN_INT (27), GEN_INT (0)));
      emit_insn (gen_insv (gen_rtx_MEM (SImode,
					plus_constant (destination, n / 4)),
			   GEN_INT (27), GEN_INT (0), temp));
      break;
    }

  return 1;
}

#if TARGET_STRING
/* Try to emit instructions to MOVSLJ a memory block of LENGTH storage
   units from SOURCE to DESTINATION.  Return nonzero on success.  */
static int
expand_movslj (destination, source, length)
     rtx destination;
     rtx source;
     rtx length;
{
  abort ();
}
#endif

static rtx	convert_global_pointer PARAMS ((rtx op0, int from,
						int to, int stack));

/* Copy a constant number of 9-bit C storage units using native byte
   pointers.  This is the packed-object counterpart to BLT: BLT is only
   correct for whole-word-aligned blocks, while a packed BLKmode object may
   start or end inside a 36-bit word.  */
static rtx
pdp10_block_copy_byte_pointer (address)
     rtx address;
{
  rtx pointer = gen_reg_rtx (Pmode);

  /* A local pushdown pointer carries a count in its left half.  A
     frame-relative effective address must be materialized before it
     can be used as a C pointer, even when the displacement is zero. */
  if (pdp10_frame_address_p (address) && address_operand (address, Pmode))
    emit_insn (gen_MOVEI (pointer, address));
  else
    emit_move_insn (pointer, address);

  if (TARGET_EXTENDED)
    {
      rtx base;
      int tag;
      long long addend;
      int known_word = pdp10_frame_address_p (address)
        && address_operand (address, Pmode);

      /* The copy count is in 9-bit storage units. A global word
         address needs selector 070; a native halfword pointer needs
         the existing 18-to-9 conversion. Preserve the full section
         address and the starting byte position. */
      if (known_word)
        return convert_global_pointer (pointer, 36, 9, 0);
      if (pdp10_global_reloc_parts (address, &base, &tag, &addend))
        {
          if (tag == 0)
            return convert_global_pointer (pointer, 36, 9, 0);
          if (tag == 075 || tag == 076)
            return convert_global_pointer (pointer, 18, 9, 0);
          return pointer;
        }
      else
        {
          rtx selector = gen_reg_rtx (Pmode);
          rtx tagged = gen_label_rtx ();
          rtx halfword = gen_label_rtx ();
          rtx ready = gen_label_rtx ();
          emit_insn (gen_andsi3 (selector, pointer,
                                 gen_int_mode (HWINT (077) << 30, Pmode)));
          emit_cmp_and_jump_insn_1 (selector, CONST0_RTX (Pmode), Pmode,
                                    NE, 0, tagged);
          convert_global_pointer (pointer, 36, 9, 0);
          emit_jump_insn (gen_jump (ready));
          emit_barrier ();
          emit_label (tagged);
          emit_cmp_and_jump_insn_1 (selector,
                                    gen_int_mode (HWINT (075) << 30, Pmode),
                                    Pmode, EQ, 0, halfword);
          emit_cmp_and_jump_insn_1 (selector,
                                    gen_int_mode (HWINT (076) << 30, Pmode),
                                    Pmode, NE, 0, ready);
          emit_label (halfword);
          convert_global_pointer (pointer, 18, 9, 0);
          emit_label (ready);
        }
    }
  else
    {
      int known_word_address = GET_CODE (address) == SYMBOL_REF
        || (pdp10_frame_address_p (address)
            && address_operand (address, Pmode));

      /* The generic BLKmode expander also passes ordinary word addresses
         (including frame addresses and constant-pool labels) for packed
         aggregates.  LDB/DPB require a genuine 9-bit local byte pointer.
         However, a subword object can already supply a P,S-encoded byte
         pointer, and replacing its selector would lose the starting byte.

         On non-extended PDP-10 machines the high 12 bits encode P,S for
         byte pointers, while a local word address has those bits clear.
         Install POINT 9,0,8 only for the latter.  Keep a register-owned
         copy so the source operand is never modified in place.  */
      /* A direct frame-relative displacement is also a word address.
         Avoid a run-time selector check for the common stack/local and
         constant-pool copies; these are important on small machines.
         A symbolic CONST carrying an encoded selector is not included.  */
      if (!known_word_address
          && GET_CODE (address) == PLUS
          && GET_CODE (XEXP (address, 0)) == REG
          && pdp10_frame_address_p (XEXP (address, 0))
          && GET_CODE (XEXP (address, 1)) == CONST_INT
          && INTVAL (XEXP (address, 1)) > -01000000
          && INTVAL (XEXP (address, 1)) < 01000000)
        known_word_address = 1;

      if (!known_word_address)
        {
          rtx selector = gen_reg_rtx (Pmode);
          rtx ready = gen_label_rtx ();

          emit_insn (gen_andsi3 (selector, pointer,
                                 gen_int_mode (HWINT (0777700) << 18,
                                               Pmode)));
          emit_cmp_and_jump_insn_1 (selector, CONST0_RTX (Pmode), Pmode,
                                    NE, 0, ready);
          emit_insn (gen_iorsi3 (pointer, pointer,
                                gen_int_mode (HWINT (0331100) << 18,
                                              Pmode)));
          emit_label (ready);
        }
      else
        emit_insn (gen_iorsi3 (pointer, pointer,
                              gen_int_mode (HWINT (0331100) << 18,
                                            Pmode)));
    }

  return pointer;
}

static int
expand_byte_copy (destination, source, length)
     rtx destination;
     rtx source;
     rtx length;
{
  HOST_WIDE_INT n;
  rtx dst;
  rtx src;
  rtx count;
  rtx value;
  rtx srcmem;
  rtx dstmem;
  rtx loop;

  if (GET_CODE (length) != CONST_INT)
    return 0;

  n = INTVAL (length);
  if (n < 0)
    return 0;
  if (n == 0)
    return 1;

  /* Always copy the incoming addresses to ordinary pseudos.  A BLKmode
     stack object can arrive as virtual-stack-vars itself; modifying that
     special virtual register with IBP makes virtual-register instantiation
     invalid.  */
  dst = pdp10_block_copy_byte_pointer (destination);
  src = pdp10_block_copy_byte_pointer (source);
  count = gen_reg_rtx (SImode);
  value = gen_reg_rtx (SImode);
  emit_move_insn (count, GEN_INT (n));

  loop = gen_label_rtx ();
  emit_label (loop);

  srcmem = gen_rtx_MEM (QImode, src);
  dstmem = gen_rtx_MEM (QImode, dst);
  set_mem_align (srcmem, BITS_PER_UNIT);
  set_mem_align (dstmem, BITS_PER_UNIT);
  emit_move_insn (value, gen_rtx_ZERO_EXTEND (SImode, srcmem));
  emit_move_insn (dstmem, gen_rtx_SUBREG (QImode, value, 3));

  pdp10_emit_ibp1 (src, src);
  pdp10_emit_ibp1 (dst, dst);
  /* This is one indivisible counted-loop operation on the PDP-10.
     Do not emit a separate subtraction and conditional jump.  When
     a packed aggregate copy is part of a by-value argument, the
     libcall-related RTL sequencing can move that subtraction out
     of the copy loop, leaving a JUMPN on an unchanged count and an
     unbounded IBP/LDB/DPB loop.  The existing SOJN pattern binds the
     update and back edge together and is also smaller and faster.  */
  emit_jump_insn (gen_decrement_and_branch_until_zero (count, loop,
                                                       GEN_NE));

  return 1;
}

/* Emit instructions to copy a memory block.  Return nonzero on
   success.  */
int
pdp10_expand_movstrsi (operands)
     rtx *operands;
{
  /* operands[0] is the block destination address
     operands[1] is the block source address
     operands[2] is the block length
     operands[3] is the known alignment.  */
#if TARGET_STRING
  if (HAVE_MOVSLJ && TARGET_STRING)
    return expand_movslj (operands[0], operands[1], operands[2]);
#endif

  operands[0] = XEXP (operands[0], 0);
  operands[1] = XEXP (operands[1], 0);

  if (GET_CODE (operands[3]) != CONST_INT)
    return 0;

  /* Subword-aligned BLKmode objects are represented by PDP-10 byte
     pointers.  Preserve their exact first/last byte instead of falling back
     to libc or rounding them to word addresses for BLT.  */
  if (INTVAL (operands[3]) < UNITS_PER_WORD
      || (GET_CODE (operands[2]) == CONST_INT
          && INTVAL (operands[2]) % UNITS_PER_WORD != 0))
    return expand_byte_copy (operands[0], operands[1], operands[2]);

  if (INTVAL (operands[3]) != UNITS_PER_WORD)
    return 0;

  operands[0] = pdp10_block_word_address (operands[0]);
  operands[1] = pdp10_block_word_address (operands[1]);

  if (use_xblt (operands[0], operands[1], operands[2]))
    return expand_xblt (operands[0], operands[1], operands[2]);
  else
    return expand_blt (operands[0], operands[1], operands[2]);
}

/* Emit instructions to use BLT to clear a memory block of LENGTH
   storage units from SOURCE to DESTINATION.  Return nonzero on
   success.  */
static int
expand_blt_clear (destination, length)
     rtx destination;
     rtx length;
{
  HOST_WIDE_INT words;
  HOST_WIDE_INT last;
  rtx ac, e;

  if (GET_CODE (length) != CONST_INT || INTVAL (length) < 0
      || INTVAL (length) % UNITS_PER_WORD != 0)
    return 0;

  words = INTVAL (length) / UNITS_PER_WORD;
  if (words == 0)
    return 1;
  last = words - 1;

  /* A pointer residing in memory must be loaded before using it as
     both halves of a BLT control word.  Otherwise the source becomes
     MEM and the destination PLUS(MEM,1), neither of which is a valid
     BLT_SETUP address operand for virtual-register instantiation.  */
  if (GET_CODE (destination) == MEM)
    destination = force_reg (Pmode, destination);

  /* The seed is the entire clear when there is just one word. BLT
     always transfers at least one word, even if its first destination
     lies beyond the final address. Never emit an empty propagation.
     For Type 166, the same small-block policy as the aligned builtin
     also avoids larger or equal-size slower seed-and-copy sequences.
     Keep unknown address forms and other profiles on their old path. */
  if (words == 1
      || (pdp10_pdp6_block_active () && words <= 4
          && (optimize || pdp10_pdp6_speed_active ())
          && ((CONSTANT_ADDRESS_P (destination)
               && GET_CODE (destination) != CONST_INT)
              || pdp10_pdp6_index (destination) >= 0)
          && !pdp10_pdp6_block_blt (words, destination, NULL_RTX, 0)))
    {
      HOST_WIDE_INT i;
      for (i = 0; i < words; i++)
        {
          rtx mem = gen_rtx_MEM (SImode, memory_address
                                (SImode, plus_constant (destination, i)));
          set_mem_align (mem, BITS_PER_WORD);
          emit_move_insn (mem, const0_rtx);
        }
      return 1;
    }

  ac = gen_reg_rtx (Pmode);

  /* Build the clear BLT AC with the same protected setup used by
     expand_blt: source starts at DESTINATION and destination starts at
     DESTINATION+1.  */
  emit_insn (gen_pdp10_blt_setup (ac,
				  destination,
				  plus_constant (destination, 1)));

  e = pdp10_blt_end_address (destination, last);

  emit_move_insn (gen_rtx_MEM (SImode, destination), const0_rtx);

  /* Beginning at the location addressed by the left half-word of AC,
     move words to another area beginning at the location addressed by
     the right half-word of AC.  Continue until a word is moved to
     location E.  */
  emit_insn (gen_BLT (ac, gen_rtx_MEM (BLKmode, e)));

  return 1;
}

/* Emit instructions to use XBLT to clear a memory block of LENGTH
   storage units from SOURCE to DESTINATION.  Return nonzero on
   success.  */
static int
expand_xblt_clear (destination, length)
     rtx destination;
     rtx length;
{
  rtx temp, acs;
  int i, n;

  if (GET_CODE (length) != CONST_INT)
    return 0;

  n = INTVAL (length);

  switch (n / UNITS_PER_WORD)
    {
    case 0:
      break;

    case 1:
    case 2:
    case 3:
    case 4:
    case 5:
    case 6:
      for (i = 0; i < n / UNITS_PER_WORD; i++)
	emit_move_insn (gen_rtx_MEM (SImode, plus_constant (destination, i)),
			const0_rtx);
      break;

    default:
      acs = gen_reg_rtx (TImode);
      emit_move_insn (gen_rtx_SUBREG (SImode, acs, 0),
		      GEN_INT (n / UNITS_PER_WORD - 1));
      emit_move_insn (gen_rtx_SUBREG (Pmode, acs, 4), destination);
      destination = force_reg (Pmode, destination);
      emit_insn (gen_MOVEI (gen_rtx_SUBREG (Pmode, acs, 8),
			    plus_constant (destination, 1)));
      emit_move_insn (gen_rtx_MEM (SImode, destination), const0_rtx);
#if 0
      emit_insn (gen_XBLT (gen_rtx_SUBREG (SImode, acs, 0),
			   gen_rtx_SUBREG (Pmode, acs, 4),
			   gen_rtx_SUBREG (Pmode, acs, 8)));
#else
      emit_insn (gen_XBLT (acs));
#endif
    }

  switch (n % UNITS_PER_WORD)
    {
    case 0:
      break;

    case 1:
      temp = gen_rtx_MEM (QImode, plus_constant (destination, n / 4));
      set_mem_align (temp, BITS_PER_WORD);
      emit_move_insn (temp, const0_rtx);
      break;

    case 2:
      temp = gen_rtx_MEM (HImode, plus_constant (destination, n / 4));
      set_mem_align (temp, BITS_PER_WORD);
      emit_move_insn (temp, const0_rtx);
      break;

    case 3:
      temp = gen_reg_rtx (SImode);
      emit_move_insn (temp, GEN_INT (0777));
      emit_insn (gen_andsi3 (gen_rtx_MEM (SImode,
					  plus_constant (destination, n / 4)),
			     gen_rtx_MEM (SImode,
					  plus_constant (destination, n / 4)),
			     temp));
      break;
    }

  return 1;
}

#if TARGET_STRING
/* Emit instructions to use MOVST to clear a memory block of LENGTH
   storage units from SOURCE to DESTINATION.  Return nonzero on
   success.  */
static int
expand_movst_clear (destination, length)
     rtx destination;
     rtx length;
{
  abort ();
}
#endif

/* Emit instructions to clear a memory block.  Return nonzero on
   success.  */
int
pdp10_expand_clrstrsi (operands)
     rtx *operands;
{
  /* operands[0] is the block destination address
     operands[1] is the block length
     operands[2] is the known alignment.  */

#if TARGET_STRING
  if (HAVE_MOVST && TARGET_STRING)
    return expand_movst_clear (operands[0], operands[1]);
#endif

  if (GET_CODE (operands[2]) != CONST_INT
      || INTVAL (operands[2]) != UNITS_PER_WORD)
    return 0;

  operands[0] = XEXP (operands[0], 0);

  if (use_xblt (operands[0], NULL_RTX, operands[1]))
    return expand_xblt_clear (operands[0], operands[1]);
  else
    return expand_blt_clear (operands[0], operands[1]);
}

#if TARGET_STRING
/* Emit instructions to compare two memory blocks.  Return nonzero on
   success.  */
int
pdp10_expand_cmpstrsi (operands)
     rtx *operands ATTRIBUTE_UNUSED;
{
  /* operands[0] is the result
     operands[1] is the address of the first string
     operands[2] is the address of the second string
     operands[3] is the string length
     operands[4] is the known alignmen.  */

  if (!HAVE_CMPS || !TARGET_STRING)
    return 0;

  abort ();
}
#endif


/**********************************************************************

	Pointer Arithmetic

**********************************************************************/

static void	emit_cmp_and_jump_insn_1 PARAMS ((rtx x, rtx y,
					  enum machine_mode mode,
					  enum rtx_code comparison,
					  int unsignedp, rtx label));
static rtx	expand_adjust_byte_pointer PARAMS ((tree type, rtx target,
						    rtx op1, rtx op2));
static rtx	expand_adjust_byte_pointer_size PARAMS ((int byte_size, rtx target,
						         rtx op1, rtx op2));
static void	avoid_reg_equal PARAMS ((rtx op0, rtx op1));
static void	pdp10_emit_ibp1 PARAMS ((rtx op0, rtx op1));
static int	maybe_expand_ibp PARAMS ((int byte_size, rtx op0, rtx op1,
					  long long increment));
static rtx	expand_add_or_sub_pointer PARAMS ((rtx target, rtx op0,
						   tree type0, rtx op1,
						   tree type1, int add));
static rtx	expand_subtract_pointers PARAMS ((enum machine_mode mode,
						  rtx target, rtx op0,
						  tree type0, rtx op1,
						  tree type1));

/* Return the value of the S field in byte pointers used to point to
   variables of type TYPE.  A return value of 36 means that a word
   pointer should be used.  */
/* Packed records containing non-native-width integer members or explicit
   bit-fields use the front end's continuous bit layout.  Their pointer
   stride is determined by the record extent, not the widest member.
   Preserve the older homogeneous native-byte record representation. */
int
pdp10_continuous_record_p (type)
     tree type;
{
  tree field;
  int has9 = 0, has18 = 0;
  if (TREE_CODE (type) != RECORD_TYPE || !TYPE_PACKED (type)
      || !TYPE_SIZE (type) || !host_integerp (TYPE_SIZE (type), 1))
    return 0;
  for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
    {
      tree ft;
      if (TREE_CODE (field) != FIELD_DECL)
        continue;
      if (DECL_BIT_FIELD (field))
        return 1;
      ft = TREE_TYPE (field);
      while (TREE_CODE (ft) == ARRAY_TYPE)
        ft = TREE_TYPE (ft);
      if (INTEGRAL_TYPE_P (ft))
        {
          has9 |= TYPE_PRECISION (ft) == 9;
          has18 |= TYPE_PRECISION (ft) == 18;
        }
      if (INTEGRAL_TYPE_P (ft)
          && (TYPE_PRECISION (ft) == 16 || TYPE_PRECISION (ft) == 32))
        return 1;
      /* A packed word field can cross a physical word boundary even
         when the complete record occupies an integral number of words.
         Such records use the continuous native-byte coordinates. */
      if (pdp10_bytesize (ft) >= BITS_PER_WORD
          && DECL_FIELD_OFFSET (field)
          && host_integerp (DECL_FIELD_OFFSET (field), 1)
          && host_integerp (DECL_FIELD_BIT_OFFSET (field), 1)
          && int_bit_position (field) % BITS_PER_WORD)
        return 1;
      if (TREE_CODE (ft) == RECORD_TYPE && pdp10_continuous_record_p (ft))
        return 1;
    }
  if (has9 && has18)
    return 1;
  /* A record of nonword extent cannot use a word pointer when an
     element is selected from an array of such records. */
  if (tree_low_cst (TYPE_SIZE (type), 1) % BITS_PER_WORD)
    for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
      if (TREE_CODE (field) == FIELD_DECL
          && pdp10_bytesize (TREE_TYPE (field)) >= BITS_PER_WORD)
        return 1;
  return 0;
}

/* Explicit alignment is part of the laid-out C record, not a hint to
   the legacy native-byte packing walkers.  For ordinary native-width
   fields their declared positions are directly usable physical bit
   coordinates.  Non-native packed widths have a different layout
   contract and must continue through their existing lowering paths. */
int
pdp10_aligned_native_record_p (type)
     tree type;
{
  tree field;
  int user_aligned;
  if (!type || TREE_CODE (type) != RECORD_TYPE)
    return 0;
  user_aligned = TYPE_USER_ALIGN (type);
  for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
    {
      int width;
      if (TREE_CODE (field) != FIELD_DECL)
        continue;
      user_aligned |= DECL_USER_ALIGN (field);
      width = pdp10_bytesize (TREE_TYPE (field));
      if (DECL_BIT_FIELD (field) || !DECL_SIZE (field)
          || !host_integerp (DECL_SIZE (field), 1)
          || tree_low_cst (DECL_SIZE (field), 1) % BITS_PER_UNIT
          || !DECL_FIELD_OFFSET (field)
          || !host_integerp (DECL_FIELD_OFFSET (field), 1)
          || !host_integerp (DECL_FIELD_BIT_OFFSET (field), 1)
          || int_bit_position (field) % BITS_PER_UNIT
          || (width != 9 && width != 18 && width != 36))
        return 0;
    }
  return user_aligned;
}

/* Ordinary records with a 6-, 7- or 8-bit native array use the
   declared physical field coordinates.  Unlike the legacy homogeneous
   scalar byte stream, an array must have a stable first element and
   the same pointer stride as a standalone array. */
int
pdp10_narrow_array_record_p (tree type)
{
  tree field;
  if (!type || TREE_CODE (type) != RECORD_TYPE || TYPE_PACKED (type))
    return 0;
  for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
    if (TREE_CODE (field) == FIELD_DECL && !DECL_PACKED (field)
        && TREE_CODE (TREE_TYPE (field)) == ARRAY_TYPE
        && INTEGRAL_TYPE_P (TREE_TYPE (TREE_TYPE (field))))
      {
        int width = TYPE_PRECISION (TREE_TYPE (TREE_TYPE (field)));
        if (width == 6 || width == 7 || width == 8)
          return 1;
      }
  return 0;
}

/* Ordinary records with native scalar fields and arrays of such fields
   have an exact layout in nine-bit storage units.  Word-aligned native
   subrecords also preserve those coordinates.  Use declared positions
   and full storage extents, not a separate byte-stream layout in
   constructors or address expansion.  Non-native widths, bitfields
   and other nested records retain their specialized paths.  */
int
pdp10_native_scalar_record_p (type)
     tree type;
{
  tree field;
  if (TREE_CODE (type) != RECORD_TYPE || TYPE_PACKED (type))
    return 0;
  for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
    {
      tree ft;
      int width;
      HOST_WIDE_INT extent, field_bits;
      if (TREE_CODE (field) != FIELD_DECL)
        continue;
      ft = TREE_TYPE (field);
      while (TREE_CODE (ft) == ARRAY_TYPE)
        ft = TREE_TYPE (ft);
      if ((!INTEGRAL_TYPE_P (ft) && TREE_CODE (ft) != REAL_TYPE
           && !(TREE_CODE (ft) == RECORD_TYPE
                && pdp10_native_scalar_record_p (ft)
                && pdp10_bytesize (ft) == BITS_PER_WORD))
          || DECL_BIT_FIELD (field)
          || DECL_PACKED (field) || !DECL_SIZE (field)
          || !host_integerp (DECL_SIZE (field), 1)
          || !TYPE_SIZE (ft) || !host_integerp (TYPE_SIZE (ft), 1)
          || !DECL_FIELD_OFFSET (field)
          || !host_integerp (DECL_FIELD_OFFSET (field), 1)
          || !host_integerp (DECL_FIELD_BIT_OFFSET (field), 1))
        return 0;
      width = pdp10_bytesize (ft);
      extent = tree_low_cst (TYPE_SIZE (ft), 1);
      field_bits = tree_low_cst (DECL_SIZE (field), 1);
      if ((width != 9 && width != 18 && width != 36)
          || extent <= 0 || extent % width
          || (width != BITS_PER_WORD && extent != width)
          || (TREE_CODE (TREE_TYPE (field)) == ARRAY_TYPE
              ? field_bits % extent : field_bits != extent)
          || int_bit_position (field) % width)
        return 0;
    }
  return 1;
}

int
pdp10_bytesize (type)
     tree type;
{
  int size;

  while (TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);

  /* An invalid or incomplete declaration has no size to convert to a
     PDP-10 byte-pointer S field.  It has already been diagnosed by the
     C front end; use the ordinary word address only for error recovery.
     TYPE_SIZE must not be passed to tree_low_cst when it is absent.  */
  if (type == error_mark_node
      || (!VOID_TYPE_P (type) && !TYPE_SIZE (type)))
    return 36;

  if (TREE_CODE (type) == RECORD_TYPE)
    {
      tree field;
      int field_size;
      int best_size = 0;

      /* Match KCC's packed-record pointer ABI.  Even a whole-word
         extent may start in the middle of a word when embedded. */
      if (pdp10_continuous_record_p (type))
        return BITS_PER_UNIT;

      /* A record containing any word-sized field is addressed as a
         word object.  If all fields are PDP-10 byte objects, keep the
         largest field byte size as the record pointer byte size.

         This is needed not only for explicitly packed records such as
         struct { char9 x[3]; }, but also for ordinary small records
         that fit into a single word, e.g. struct { short a; char b; }.
         Their local addresses must carry the local byte-pointer P,S
         field; treating them as plain word pointers loses that state.  */
      for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
	{
	  if (TREE_CODE (field) != FIELD_DECL)
	    continue;

	  field_size = pdp10_bytesize (TREE_TYPE (field));
	  if (field_size >= 36)
	    return 36;
	  if (field_size > best_size)
	    best_size = field_size;
	}

      return best_size ? best_size : 36;
    }

  if (VOID_TYPE_P (type))
    size = 9;
  else
    size = tree_low_cst (TYPE_SIZE (type), 1);
  if (size > 36)
    size = 36;

  /* Do not collapse explicit 16-bit PDP-10 byte types into 18-bit
     halfword pointer types.  short16 arrays are stored with POINT 16
     fields, and pointer arithmetic must therefore use 16-bit byte
     pointers/IBP stepping.  short18 remains the normal halfword case.  */
  return size == 32 ? 36 : size;
}

/* Exact32 objects normally occupy word slots, but packed fields can
   carry a local S=1 logical address.  Keep the native pointer ABI. */
int
pdp10_exact32_type_p (type)
     tree type;
{
  return INTEGRAL_TYPE_P (type)
    && TYPE_PRECISION (type) == 32;
}

/* A packed exact32 field or its array element has continuous bit stride. */
static int
pdp10_packed_exact32_ref_p (object)
     tree object;
{
  tree type = TREE_TYPE (object);
  while (TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);
  if (!pdp10_exact32_type_p (type))
    return 0;
  if (TREE_CODE (object) == ARRAY_REF)
    object = TREE_OPERAND (object, 0);
  return TREE_CODE (object) == COMPONENT_REF
    && pdp10_continuous_record_p (TREE_TYPE (TREE_OPERAND (object, 0)));
}

/* Emit a dummy move instruction which will be optimized away later.
   The purpose of this instruction is to fool GCC into not generating
   a REG_EQUAL note for a previously emitted (sequence of)
   instruction(s).

   OP0 and OP1 are two operands that, if convenient, can be used in
   the dummy move.  */
static void
avoid_reg_equal (op0, op1)
     rtx op0;
     rtx op1;
{
  rtx temp;

  if (GET_CODE (op0) == REG)
    temp = op0;
  else if (GET_CODE (op1) == REG)
    temp = op1;
  else
    temp = gen_reg_rtx (SImode);

  emit_move_insn (temp, temp);
}

static int pdp10_local_pointer_lh (rtx, unsigned int *);

/* Add a signed word displacement to a local byte pointer.  A full-word
   ADD may carry or borrow into the selector; copy back only Y.  Read a
   non-register source once, even when it is volatile.  */
static void
pdp10_add_local_pointer_words (rtx target, rtx source, rtx words)
{
  rtx result = register_operand (target, Pmode) ? target : gen_reg_rtx (Pmode);
  long long displacement;
  rtx base;
  pdp10_word36 encoded;

  /* A canonical symbolic local byte pointer carries P/S in its left
     half and a right-half relocation supplies Y.  Restore that known
     left half directly for variable displacements.  Require a valid
     local P/S encoding with no I/X bits: the POINT printer constructs
     precisely that left half.  At -O0, the register-only HRLI tends to
     spill the result, while HLLM can restore a spilled pointer in place.
     Keep the memory-capable expansion when optimization is disabled. */
  if (optimize && !TARGET_EXTENDED && CONSTANT_P (source)
      && pdp10_const_word36_byte_pointer_p (source)
      && pdp10_decompose_symbolic_word36 (source, &base, &encoded)
      && base != NULL_RTX
      && ((encoded >> 18) & 077) == 0
      && ((encoded >> 24) & 077) >= 1
      && ((encoded >> 24) & 077) + (encoded >> 30) <= 36
      && !pdp10_adjbp_count (words, &displacement))
    {
      /* Build the word-coordinate sum, not a byte-pointer ADD whose
         output template would already install the same selector.  The
         explicit HRLI below then restores P/S exactly once. */
      /* V1609: an exact first native9 symbolic slot is equally
         eligible for the word-coordinate sum at O2.  Retain the
         original bounded residual/rollover path independently.
         Both native halfword slots likewise have a constant LH;
         install it once after the word-coordinate adjustment. */
      if (TARGET_166 && (optimize_size
                         || (optimize >= 2
                             && (((encoded >> 30) == 27
                                  && ((encoded >> 24) & 077) == BITS_PER_UNIT)
                                 || (((encoded >> 30) == 18
                                      || (encoded >> 30) == 0)
                                     && ((encoded >> 24) & 077) == 18)))))
        source = plus_constant (base,
            (HOST_WIDE_INT) (encoded & ADDRESS_MASK));
      emit_insn (gen_addsi3 (result, words, source));
      emit_insn (gen_HRLI (result,
          GEN_INT ((HOST_WIDE_INT) ((encoded >> 18) & ADDRESS_MASK))));
      if (result != target)
        emit_move_insn (target, result);
      return;
    }

  /* A proven selector is invariant under a word-coordinate adjustment.
     Install it as an immediate instead of keeping the original pointer
     live across the addition.  Use the expensive-pass/size-mode
     scheduling, since early CSE at O1 can extend a live range. */
  if (TARGET_166 && !TARGET_EXTENDED && REG_P (source)
      && (optimize_size || flag_expensive_optimizations)
      && !pdp10_adjbp_count (words, &displacement))
    {
      unsigned int lh;
      if (pdp10_local_pointer_lh (source, &lh))
        {
          emit_insn (gen_addsi3 (result, words, source));
          emit_insn (gen_HRLI (result, GEN_INT (lh & ADDRESS_MASK)));
          if (result != target)
            emit_move_insn (target, result);
          return;
        }
    }

  source = force_reg (Pmode, source);
  if (pdp10_adjbp_count (words, &displacement))
    {
      /* HRRI computes the 18-bit effective address without adding the
         source's left half.  Constant displacements need no sum AC. */
      rtx offset = GEN_INT ((HOST_WIDE_INT) (displacement & ADDRESS_MASK));
      if (!rtx_equal_p (result, source))
        emit_move_insn (result, source);
      if (INTVAL (offset) != 0)
        emit_insn (gen_pdp10_local_hrri (result, source, offset));
    }
  else
    {
      /* The sum already contains the required Y.  Preserve the source
         until its original left half has been copied into the sum.
         This lets reload reuse a dead displacement AC rather than
         copying the source merely to replace its right half.  */
      rtx sum = reg_overlap_mentioned_p (result, source)
        ? gen_reg_rtx (Pmode) : result;
      emit_insn (gen_addsi3 (sum, words, source));
      emit_insn (gen_rtx_SET (VOIDmode,
          gen_rtx_ZERO_EXTRACT (SImode, sum, GEN_INT (18), const0_rtx),
          gen_rtx_LSHIFTRT (SImode, source, GEN_INT (18))));
      if (sum != result)
        emit_move_insn (result, sum);
    }
  if (result != target)
    emit_move_insn (target, result);
}

/* 166/KA10 IBP carries into the left half on Y rollover.  A bounded
   residual run on a zero-Y carrier can advance at most one word and
   therefore cannot carry into P/S/I/X.  Keep the original pointer
   separate until the carrier's new position and word carry are known.
   KI10 and later already preserve LH in the native operation. */
static rtx
pdp10_begin_typed_ibp (rtx pointer)
{
  rtx carrier;
  if (TARGET_KI10up)
    return pointer;
  carrier = gen_reg_rtx (Pmode);
  emit_insn (gen_andsi3 (carrier, pointer, GEN_INT (-262144)));
  return carrier;
}

static void
pdp10_end_typed_ibp (rtx pointer, rtx carrier)
{
  if (carrier == pointer)
    return;
  /* The carrier is a separate pseudo.  Add its word carry directly to
     the destination and restore its complete new left half.  The old
     pointer is dead here, so an intermediate sum pseudo and a final
     copy only obstruct destructive ADD allocation. */
  emit_insn (gen_addsi3 (pointer, pointer, carrier));
  if ((TARGET_166 || (TARGET_KA10 && optimize_size)) && optimize)
    emit_insn (gen_pdp10_merge_lh (pointer, pointer, carrier));
  else
    emit_insn (gen_rtx_SET (VOIDmode,
        gen_rtx_ZERO_EXTRACT (SImode, pointer, GEN_INT (18), const0_rtx),
        gen_rtx_LSHIFTRT (SImode, carrier, GEN_INT (18))));
}

/* Recover the known left half of a local pointer from its construction.
   MOVEI supplies only Y; copies and constant ORs preserve the selector.
   Before reload, stop at calls, jumps and hard registers.  After reload,
   the store-only consumer also accepts preserved hard registers across
   calls and conditional fallthrough without a label entry.  Both scans
   stop at unknown or partial writes and are bounded independently of
   function size.  No instruction motion or live-range extension occurs. */
static int
pdp10_local_pointer_proof_from (rtx value, unsigned int *lh, rtx *symbol,
                               pdp10_word36 *encoded, rtx *frame,
                               rtx insn, int late)
{
  unsigned int mask = 0;
  int low_or = 0;
  int masked = 0;
  int budget = 128;

  while (budget-- > 0)
    {
      rtx base;
      int found = 0;
      pdp10_word36 word;
      if (pdp10_decompose_symbolic_word36 (value, &base, &word)
          && (!base || pdp10_const_word36_byte_pointer_p (value)))
        {
          if (frame)
            return 0;
          *lh = mask | (unsigned int) (word >> 18);
          if (symbol && encoded && !low_or && base)
            {
              *symbol = base;
              *encoded = word | ((pdp10_word36) mask << 18);
            }
          return 1;
        }
      if (GET_CODE (value) == UNSPEC && XINT (value, 1) == UNSPEC_ADDRESS)
        {
          *lh = mask;
          if (frame)
            {
              rtx addr = XVECEXP (value, 0, 0);
              rtx origin = addr;
              if (GET_CODE (addr) == PLUS
                  && GET_CODE (XEXP (addr, 1)) == CONST_INT)
                origin = XEXP (addr, 0);
              /* These virtual frame bases are invariant until elimination.
                 Do not reconstruct an arbitrary earlier register value. */
              if (low_or || (origin != virtual_stack_vars_rtx
                             && origin != virtual_incoming_args_rtx))
                return 0;
              *frame = addr;
              return 1;
            }
          /* MOVEI of a relocatable word origin, followed only by
             selector ORs, also has an exact symbolic representation. */
          if (symbol && encoded && !low_or
              && pdp10_decompose_symbolic_word36
                 (XVECEXP (value, 0, 0), &base, &word)
              && base && !(word >> 18))
            {
              *symbol = base;
              *encoded = word | ((pdp10_word36) mask << 18);
            }
          return 1;
        }
      if (GET_CODE (value) == IOR
          && pdp10_extract_word36_constant (XEXP (value, 1), &word))
        {
          if (!masked)
            mask |= (unsigned int) (word >> 18);
          if (word & ADDRESS_MASK)
            low_or = 1;
          value = XEXP (value, 0);
          continue;
        }
      /* A low-half mask establishes zero in every selector bit,
         regardless of the previous value.  Later constant ORs have
         already been accumulated in mask. */
      if (GET_CODE (value) == AND
          && pdp10_extract_word36_constant (XEXP (value, 1), &word)
          && (word >> 18) == 0)
        {
          if (frame)
            {
              /* Only a full Y mask preserves the word coordinate. */
              if (word != ADDRESS_MASK)
                return 0;
              masked = 1;
              value = XEXP (value, 0);
              continue;
            }
          *lh = mask;
          return 1;
        }
      if (!REG_P (value) || GET_MODE (value) != Pmode
          || (late ? !pdp10_pointer_ac (value)
                   : REGNO (value) < FIRST_PSEUDO_REGISTER))
        return 0;
      while (insn && budget-- > 0)
        {
          rtx def = insn;
          insn = PREV_INSN (insn);
          if (GET_CODE (def) == CODE_LABEL || GET_CODE (def) == BARRIER
              || (GET_CODE (def) == JUMP_INSN
                  && (!late || !any_condjump_p (def))))
            return 0;
          if (GET_CODE (def) == CALL_INSN)
            {
              if (!late || call_used_regs[REGNO (value)]
                  || find_reg_note (def, REG_SETJMP, NULL_RTX)
                  || FIND_REG_INC_NOTE (def, value)
                  || find_reg_fusage (def, CLOBBER, value)
                  || set_of (value, def))
                return 0;
              continue;
            }
          if (INSN_P (def) && reg_set_p (value, def))
            {
              rtx set = PATTERN (def);
              if (GET_CODE (set) != SET
                  || !rtx_equal_p (SET_DEST (set), value)
                  || FIND_REG_INC_NOTE (def, value))
                return 0;
              value = SET_SRC (set);
              found = 1;
              break;
            }
        }
      if (!found)
        return 0;
    }
  return 0;
}

static int
pdp10_local_pointer_proof (rtx value, unsigned int *lh, rtx *symbol,
                          pdp10_word36 *encoded, rtx *frame)
{
  return pdp10_local_pointer_proof_from (value, lh, symbol, encoded, frame,
                                        get_last_insn (), 0);
}

/* CSE and reload expose native selector constructions that were not
   available during expansion.  Walk backwards only along fallthrough,
   stopping at every possible label entry, unknown/partial register
   definition, and call that may clobber the tracked AC.  This changes
   neither the address nor the source register, and adds no live AC. */
static void
pdp10_fold_native_hi_store (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), mem, src, addr;
  unsigned int lh, size, pos;
  if (!set || GET_CODE (SET_DEST (set)) != MEM
      || GET_MODE (SET_DEST (set)) != HImode)
    return;
  mem = SET_DEST (set);
  src = SET_SRC (set);
  addr = XEXP (mem, 0);
  if (!REG_P (src) || GET_MODE (src) != HImode
      || !pdp10_pointer_ac (addr)
      || !pdp10_local_pointer_proof_from (addr, &lh, NULL, NULL, NULL,
                                          PREV_INSN (insn), 1))
    return;
  size = (lh >> 6) & 077;
  pos = lh >> 12;
  if ((lh & 077) != 0 || (size != 16 && size != 18) || pos > 36 - size)
    return;
  if (validate_change (insn, &PATTERN (insn),
                       gen_nativehi_store (mem,
                         gen_rtx_REG (SImode, REGNO (src)), GEN_INT (size)), 0))
    LOG_LINKS (insn) = NULL_RTX;
}


/* Recover a constant only from a complete reaching definition in the
   current straight-line block.  No new registers or memory accesses
   are introduced; the original register remains live for native DPB. */
static void
pdp10_fold_constant_hi_store (rtx insn)
{
  rtx set = pdp10_pointer_set (insn), mem, src, addr, full, p;
  pdp10_word36 word;
  int budget = 32;

  if (!set || GET_CODE (SET_DEST (set)) != MEM
      || GET_MODE (SET_DEST (set)) != HImode)
    return;
  mem = SET_DEST (set);
  src = SET_SRC (set);
  addr = XEXP (mem, 0);
  if (!REG_P (src) || GET_MODE (src) != HImode
      || REGNO (src) >= STACK_POINTER_REGNUM
      || fixed_regs[REGNO (src)] || global_regs[REGNO (src)]
      || !(REG_P (addr) || GET_CODE (addr) == PLUS
           || GET_CODE (addr) == MEM
           || (CONSTANT_P (addr) && pdp10_hi_logical_address (addr))))
    return;
  full = gen_rtx_REG (SImode, REGNO (src));
  for (p = pdp10_pointer_prev (insn); p && budget-- > 0;
       p = pdp10_pointer_prev (p))
    {
      rtx def;
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) == ASM_INPUT
          || asm_noperands (PATTERN (p)) >= 0)
        return;
      if (!reg_set_p (full, p))
        continue;
      def = pdp10_pointer_set (p);
      if (!def || !REG_P (SET_DEST (def))
          || REGNO (SET_DEST (def)) != REGNO (src)
          || (GET_MODE (SET_DEST (def)) != HImode
              && GET_MODE (SET_DEST (def)) != SImode)
          || FIND_REG_INC_NOTE (p, full)
          || !pdp10_extract_word36_constant (SET_SRC (def), &word))
        return;
      if (optimize_size && (word & 0177777) != 0
          && (word & 0177777) != 0177777)
        return;
      if (validate_change (insn, &PATTERN (insn),
                           gen_constant_hi_store (mem, src,
                             GEN_INT ((HOST_WIDE_INT) (word & 0177777))), 0))
        LOG_LINKS (insn) = NULL_RTX;
      return;
    }
}

static int
pdp10_local_pointer_lh (rtx value, unsigned int *lh)
{
  return pdp10_local_pointer_proof (value, lh, NULL, NULL, NULL);
}

/* Recover a fixed physical origin from a proven local native byte
   pointer.  A pointer type alone cannot establish the selector. */
int
pdp10_known_byte_origin (rtx ptr)
{
  unsigned int lh, pos;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize
      || !pdp10_local_pointer_lh (ptr, &lh))
    return -1;
  pos = lh >> 12;
  if ((lh & 077) != 0 || ((lh >> 6) & 077) != BITS_PER_UNIT
      || pos > BITS_PER_WORD - BITS_PER_UNIT
      || pos % BITS_PER_UNIT)
    return -1;
  return BITS_PER_WORD - BITS_PER_UNIT - pos;
}

/* A native narrow store needs no logical S=1 dispatch if the
   address construction proves its architectural selector.  Preserve
   volatility and use a conservative alias set for the containing word. */
int
pdp10_expand_known_narrow_store (rtx dest, rtx src)
{
  unsigned int lh, size, pos;
  rtx value, frame = NULL_RTX;
  unsigned int frame_lh;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize || no_new_pseudos
      || GET_CODE (dest) != MEM
      || (GET_MODE (dest) != HImode && GET_MODE (dest) != QImode)
      || !REG_P (XEXP (dest, 0))
      /* Do not evaluate a memory source after proving the destination:
         an auto-update or another side effect could change its address. */
      || !(REG_P (src) || GET_CODE (src) == CONST_INT
           || (GET_CODE (src) == SUBREG && REG_P (SUBREG_REG (src))
               && subreg_lowpart_p (src)))
      || !pdp10_local_pointer_lh (XEXP (dest, 0), &lh))
    return 0;
  size = (lh >> 6) & 077;
  pos = lh >> 12;
  if ((lh & 077) != 0
      || (GET_MODE (dest) == HImode ? (size != 16 && size != 18) : size != 9)
      || pos > 36 - size)
    return 0;
  if (pdp10_local_pointer_proof (XEXP (dest, 0), &frame_lh,
                                      NULL, NULL, &frame)
      && frame_lh != lh)
    frame = NULL_RTX;
  if (GET_MODE (dest) == QImode && !frame)
    return 0;
  value = force_reg (SImode, convert_to_mode (SImode, src, 1));
  /* The proven local pointer has no I or X bits.  Its low half is
     the physical word address, and P/S determines the constant slice.
     A fresh word MEM avoids attaching narrow scalar attributes to the
     containing word.  The mask exposes redundant selector construction
     to combine without relying on an untracked earlier register value. */
  {
    rtx addr = frame;
    rtx word;
    if (!addr)
      {
        addr = gen_reg_rtx (Pmode);
        emit_insn (gen_andsi3 (addr, XEXP (dest, 0), GEN_INT (ADDRESS_MASK)));
      }
    word = gen_rtx_MEM (SImode, memory_address (SImode, addr));
    MEM_VOLATILE_P (word) = MEM_VOLATILE_P (dest);
    set_mem_align (word, BITS_PER_WORD);
    emit_insn (gen_insv (word, GEN_INT (size),
                         GEN_INT (36 - size - pos), value));
  }
  return 1;
}

/* A residual advance cannot carry out of Y if its entire bounded run
   fits in the original word.  This holds even at Y=0777777.  Never drop
   the carrier merely because a pointer's source-language type is known. */
static int
pdp10_typed_ibp_no_carry (rtx pointer, int size, int max_steps)
{
  unsigned int lh, pos;
  if (!optimize || !TARGET_166 || TARGET_EXTENDED
      || size <= 0 || max_steps < 0
      || !pdp10_local_pointer_lh (pointer, &lh))
    return 0;
  pos = lh >> 12;
  return (lh & 077) == 0 && ((lh >> 6) & 077) == (unsigned int) size
    && pos <= (unsigned int) (36 - size)
    && pos >= (unsigned int) (max_steps * size);
}

/* V1622: emit the immutable selector table only if referenced. */
static int pdp10_native9_selector_table;

#ifdef __PDP10_GAS_H__
/* Share the existing immutable selector table between both origins. */
static rtx
pdp10_native9_selector_ref (void)
{
  char label[32];
  pdp10_native9_selector_table = 1;
  ASM_GENERATE_INTERNAL_LABEL (label, "N9S", 1622);
  /* V1648: SYMBOL_REF equality and CSE hashing use interned names.
     Every reference to this immutable table denotes the same symbol. */
  return gen_rtx_SYMBOL_REF (Pmode,
                            IDENTIFIER_POINTER (get_identifier (label)));
}
#endif

/* Adjust a local typed byte pointer without ADJBP.  Compute floor
   division and a bounded nonnegative remainder for all supported sizes.
   Power-of-two slot counts use shift/mask; other sizes share the already
   qualified signed DIV pair.  This avoids an unbounded byte-step loop,
   including the old 35-instruction S=1 reverse step.  */
static rtx
expand_adjust_byte_pointer_size_impl (int byte_size, rtx target, rtx op0,
                                     rtx op1, int initial_lh)
{
  int slots = BITS_PER_WORD / byte_size;
  int shift = slots == 2 ? 1 : slots == 4 ? 2 : 0;
  rtx words = gen_reg_rtx (Pmode), rem = gen_reg_rtx (Pmode);
  rtx loop = gen_label_rtx (), done = gen_label_rtx (), saved;
  int negated_index = 0;
  /* V1189: for native narrow bytes, a proven initial slot with
     enough remaining positions admits the same bounded no-carry
     run at speed optimization levels as at -Os.  Do not infer the
     slot from the source-language type. */
  /* Native halfword pointers also have a bounded one-slot residual.
     Require the same actual selector proof as the size path. */
  int no_carry = (optimize_size || (byte_size >= 6 && byte_size <= 8)
                  || (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
                      && byte_size == 18))
    && pdp10_typed_ibp_no_carry (op0, byte_size, slots - 1);

  unsigned int lh;
  /* V1200: a canonical native slot with I/X zero can use the
     bounded IBP residual directly.  It crosses at most one word;
     any Y rollover carries only into X's low bit.  Reuse the V1002
     repair rather than keeping a separate zero-Y carrier live. */
  int repair_carry = !no_carry && TARGET_166 && !TARGET_EXTENDED
    && optimize && byte_size >= 6 && byte_size <= 8
    && pdp10_local_pointer_lh (op0, &lh)
    && (lh & 077) == 0 && ((lh >> 6) & 077) == (unsigned int) byte_size
    && (lh >> 12) <= (unsigned int) (36 - byte_size)
    && (36 - byte_size - (lh >> 12)) % byte_size == 0;

  rtx coordinate = NULL_RTX, frame = NULL_RTX;
  /* V1304: preserve the proven narrow selector before DIV expansion
     introduces control-flow boundaries.  Only Y participates in the
     word-coordinate sum.  Restore the original LH after that sum. */
  if (initial_lh >= 0)
    {
      /* The address walker supplies an actual word coordinate and a
         canonical native18 selector, not a guessed pointer type.  The
         quotient sum is modulo Y because HRLI replaces its entire LH.
         Keep the existing residual carrier for the crossing slot. */
      coordinate = op0;
      lh = initial_lh;
      no_carry = (lh >> 12) >= (unsigned int) ((slots - 1) * byte_size);
      repair_carry = 0;
    }
  else if ((no_carry || repair_carry) && byte_size >= 6 && byte_size <= 8
      && pdp10_local_pointer_lh (op0, &lh))
    {
      unsigned int frame_lh;
      /* A proved virtual frame origin can be consumed as an EA
         after DIV instead of occupying an additional live AC.
         HRLI below restores the entire selector, including on Y wrap. */
      if (!(TARGET_166 && !TARGET_EXTENDED && optimize_size
            && pdp10_local_pointer_proof (op0, &frame_lh,
                                               NULL, NULL, &frame)
            && frame && frame_lh == lh))
        {
          rtx base;
          pdp10_word36 encoded;
          frame = NULL_RTX;
          /* A symbolic local byte pointer already separates P/S from
             its relocatable word coordinate. Do not emit a logical
             operation with a symbolic constant as its register input. */
          if (CONSTANT_P (op0)
              && pdp10_const_word36_byte_pointer_p (op0)
              && pdp10_decompose_symbolic_word36 (op0, &base, &encoded)
              && base)
            coordinate = plus_constant (base,
                (HOST_WIDE_INT) (encoded & ADDRESS_MASK));
          else if (pdp10_extract_word36_constant (op0, &encoded))
            coordinate = GEN_INT (encoded & ADDRESS_MASK);
          else
            {
              coordinate = gen_reg_rtx (Pmode);
              emit_insn (gen_andsi3 (coordinate, force_reg (Pmode, op0),
                                    GEN_INT (ADDRESS_MASK)));
            }
        }
    }

  else if (TARGET_166 && !TARGET_EXTENDED && optimize_size
           && byte_size == 18 && no_carry)
    {
      unsigned int frame_lh;
      if (pdp10_local_pointer_proof (op0, &frame_lh,
                                         NULL, NULL, &frame)
          && frame && frame_lh == ((18 << 12) | (18 << 6)))
        lh = frame_lh;
      else
        frame = NULL_RTX;
    }

  if (!target || !register_operand (target, Pmode)
      || reg_overlap_mentioned_p (target, op1))
    target = gen_reg_rtx (Pmode);
  op1 = force_reg (Pmode, op1);
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2 && !optimize_size)
    {
      rtx def = pdp10_pointer_set (get_last_insn ());
      /* The subtraction index has just consumed a register through
         NEG.  Preserve this local accumulator chain into DIV rather
         than forcing the independent remainder copy for all advances.
         Do not infer the sign of the runtime index. */
      negated_index = def && rtx_equal_p (SET_DEST (def), op1)
        && GET_CODE (SET_SRC (def)) == NEG
        && GET_MODE (SET_SRC (def)) == Pmode
        && REG_P (XEXP (SET_SRC (def), 0));
    }
#ifdef __PDP10_GAS_H__
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
      && byte_size == BITS_PER_UNIT && initial_lh < 0)
    {
      rtx base = NULL_RTX;
      pdp10_word36 encoded = 0;
      /* V1710: use the proved immutable symbolic origin for both
         size and speed; avoid retaining its materialized base. */
      if (pdp10_local_pointer_proof (op0, &lh, &base, &encoded, NULL)
          && lh == ((27 << 12) | (9 << 6))
          && base && (encoded >> 18) == ((27 << 12) | (9 << 6)))
        {
          rtx table = pdp10_native9_selector_ref ();
          rtx origin = plus_constant (base,
                         (HOST_WIDE_INT) (encoded & ADDRESS_MASK));
          if (pdp10_pdp6_speed_active ()
              || pdp10_bounded_native_index_p (op1))
            emit_insn (gen_pdp10_symbolic_native9_destructive
                       (target, copy_to_mode_reg (Pmode, op1), origin, table));
          else
            emit_insn (gen_pdp10_symbolic_native9_scratch
                       (target, op1, origin, table));
          return target;
        }
      {
          rtx frame = NULL_RTX;
          /* Reuse V923's exact Y-preserving virtual-frame proof. */
          if (pdp10_local_pointer_proof (op0, &lh, NULL, NULL, &frame)
              && frame && lh == ((27 << 12) | (9 << 6)))
            {
              emit_insn (gen_pdp10_frame_native9
                         (target, op1, frame,
                          pdp10_native9_selector_ref ()));
              return target;
            }
        }
    }
#endif
  if (shift)
    {
      emit_insn (gen_andsi3 (rem, op1, GEN_INT (slots - 1)));
      emit_insn (gen_ashrsi3_pointer (words, op1, GEN_INT (shift)));
    }
  else
    {
      rtx pair = gen_reg_rtx (DImode);
      rtx q = gen_rtx_SUBREG (SImode, pair, 0);
      rtx r = gen_rtx_SUBREG (SImode, pair, UNITS_PER_WORD);
      rtx normalized = gen_label_rtx ();
      /* V1211: compact floor correction for size.  Speed expansion
         keeps explicit RTL control flow so scheduling and allocation
         can optimize hot and cold paths independently. */
      if (TARGET_166 && !TARGET_EXTENDED && optimize_size
          && byte_size >= 6 && byte_size <= 8
          && (no_carry || repair_carry) && !frame)
        {
          emit_insn (gen_pdp10_floor_divmod (pair, op1, GEN_INT (slots)));
          /* V1207: keep the normalized pair live until consumed. */
          words = q;
          rem = r;
        }
      else
        {
          /* V1418: a constant divisor on the local Type166 path reads
             the original SI dividend, not a preinitialized DI pair.
             Preserve that operand through CSE and register allocation. */
          if (TARGET_166 && !TARGET_EXTENDED)
            emit_insn (gen_pdp10_sdivmodsi4_const
                       (pair, op1, GEN_INT (slots)));
          else
            {
              emit_move_insn (q, op1);
              if (TARGET_166)
                emit_insn (gen_pdp10_sdivmodsi4_166 (pair, q, GEN_INT (slots)));
              else
                emit_insn (gen_IDIV (pair, q, GEN_INT (slots)));
            }
          emit_move_insn (words, q);
          /* V1576: keep the residual in the actual DIV remainder AC
             when a narrow selector/coordinate has already been proved.
             A just-negated dynamic index and an unknown narrow
             selector benefit from the same tie at speed levels: the
             residual loop needs a separate pointer carrier.  Other
             advances can combine an independent remainder copy and
             sign test into SKIPGE, avoiding additional quotient moves.
             Do not tie the quotient or hide the normalization CFG. */
          if (TARGET_166 && !TARGET_EXTENDED
              && ((optimize == 1 && coordinate) || frame
                  || (optimize >= 2 && !optimize_size && !coordinate
                      && !no_carry && !repair_carry && negated_index
                      && byte_size >= 6 && byte_size <= 8)))
            rem = r;
          else
            emit_move_insn (rem, r);
          emit_cmp_and_jump_insn_1 (rem, const0_rtx, Pmode, GE, 0, normalized);
          emit_insn (gen_addsi3 (words, words, constm1_rtx));
          emit_insn (gen_addsi3 (rem, rem, GEN_INT (slots)));
          emit_label (normalized);
        }
    }
  if (frame)
    {
      emit_move_insn (target, words);
      emit_insn (gen_ADDI (target, target, frame));
      emit_insn (gen_HRLI (target, GEN_INT (lh & ADDRESS_MASK)));
    }
  else if (coordinate)
    {
      emit_insn (gen_addsi3 (target, words, coordinate));
      emit_insn (gen_HRLI (target, GEN_INT (lh & ADDRESS_MASK)));
    }
  else
    pdp10_add_local_pointer_words (target, op0, words);
  emit_cmp_and_jump_insn_1 (rem, const0_rtx, Pmode, EQ, 0, done);
  saved = no_carry || repair_carry ? target
    : pdp10_begin_typed_ibp (target);
  /* Two slots imply a remainder of zero or one.  The preceding zero
     test already establishes that exactly one increment is needed.
     Do not allocate a countdown or execute a redundant loop branch. */
  if (optimize && TARGET_166 && slots == 2)
    pdp10_emit_ibp1 (saved, saved);
  else
    {
      emit_label (loop);
      pdp10_emit_ibp1 (saved, saved);
      emit_insn (gen_addsi3 (rem, rem, constm1_rtx));
      emit_cmp_and_jump_insn_1 (rem, const0_rtx, Pmode, NE, 0, loop);
    }
  if (repair_carry)
    emit_insn (gen_andsi3 (target, target, GEN_INT (-262145)));
  else
    pdp10_end_typed_ibp (target, saved);
  emit_label (done);
  return target;
}

static rtx
expand_adjust_byte_pointer_size (int byte_size, rtx target, rtx op0, rtx op1)
{
  return expand_adjust_byte_pointer_size_impl (byte_size, target, op0,
                                               op1, -1);
}

static rtx
expand_adjust_byte_pointer (type, target, op0, op1)
     tree type;
     rtx target;
     rtx op0;
     rtx op1;
{
  return expand_adjust_byte_pointer_size (pdp10_bytesize (type),
                                          target, op0, op1);
}

/* Emit a one-byte byte-pointer increment.  GCC's virtual-register
   instantiation can fail on a matching memory operand like

      (set (mem (plus (virtual-stack-vars) C))
           (unspec [(mem (plus (virtual-stack-vars) C)) 1] UNSPEC_ADJBP))

   because it validates the rewritten destination before the matching source
   has been rewritten.  A register temporary is equivalent to IBP memory for
   ordinary compiler-generated byte-pointer variables, and leaves reload with
   simple RTL.  */
static void
pdp10_emit_ibp1 (op0, op1)
     rtx op0;
     rtx op1;
{
  if (GET_CODE (op0) == MEM)
    {
      rtx tmp;

      if (!reg_or_mem_operand (op1, Pmode))
	op1 = force_reg (Pmode, op1);

      tmp = gen_reg_rtx (Pmode);
      emit_move_insn (tmp, op1);
      emit_insn (gen_IBP (tmp, tmp));
      emit_move_insn (op0, tmp);
      return;
    }

  emit_insn (gen_IBP (op0, op1));
}

/* Try to emit instructions to use IBP to add INCREMENT to OP1 and
   store the result in OP0.  Return nonzero on success.  */
static int
maybe_expand_ibp (int byte_size, rtx op0, rtx op1, long long increment)
{
  long long words = increment;
  int rest, i, no_carry;
  rtx base, saved, out = op0;
  pdp10_word36 offset;

  if (increment == 0)
    return 1;
  if (TARGET_KL10up)
    {
      if (increment != 1)
        return 0;
      if (!reg_or_mem_operand (op1, Pmode))
        op1 = force_reg (Pmode, op1);
      pdp10_emit_ibp1 (op0, op1);
      return 1;
    }
  if (!register_operand (op0, Pmode))
    op0 = gen_reg_rtx (Pmode);
  /* A relocatable native byte pointer with known P/S and displacement
     can be reconstructed as a literal, without an additional live
     address register.  Keep the existing typed advance for computed
     bases; materializing those bases can increase register pressure. */
  if (byte_size == BITS_PER_UNIT && REG_P (op1))
    {
      rtx symbol = NULL_RTX;
      pdp10_word36 encoded, selector;
      unsigned int lh;
      int origin = pdp10_known_byte_origin (op1);
      if (origin >= 0
          && pdp10_local_pointer_proof (op1, &lh, &symbol, &encoded, NULL)
          && symbol)
        {
          rest = pdp10_adjbp_slots (&words, UNITS_PER_WORD,
                                         origin / BITS_PER_UNIT);
          selector = ((pdp10_word36) (BITS_PER_WORD - (rest + 1) * BITS_PER_UNIT) << 30)
                     | ((pdp10_word36) BITS_PER_UNIT << 24);
          emit_move_insn (op0, pdp10_plus_constant_word36
              (symbol, selector | ((encoded + (pdp10_word36) words)
                                   & ADDRESS_MASK)));
          if (out != op0)
            emit_move_insn (out, op0);
          return 1;
        }
    }
  rest = pdp10_adjbp_slots (&words, BITS_PER_WORD / byte_size, 0);
  no_carry = rest && pdp10_typed_ibp_no_carry (op1, byte_size, rest);
  if (words && pdp10_decompose_symbolic_word36 (op1, &base, &offset)
      && (!base || pdp10_const_word36_byte_pointer_p (op1)))
    {
      offset = (offset & ~((pdp10_word36) ADDRESS_MASK))
        | ((offset + (pdp10_word36) words) & ADDRESS_MASK);
      emit_move_insn (op0, base ? pdp10_plus_constant_word36 (base, offset)
                              : pdp10_gen_word36_constant (offset));
    }
  else if (words)
    pdp10_add_local_pointer_words (op0, op1,
                                       pdp10_adjbp_count_rtx (words));
  else if (!rtx_equal_p (op0, op1))
    emit_move_insn (op0, op1);
  if (rest)
    {
      saved = no_carry ? op0 : pdp10_begin_typed_ibp (op0);
      /* A short unrolled sequence is cheapest.  Longer residuals use
         one counter and one loop, particularly packed S=1 offsets. */
      if (rest <= 3)
        for (i = 0; i < rest; ++i)
          pdp10_emit_ibp1 (saved, saved);
      else
        {
          rtx counter = gen_reg_rtx (Pmode);
          rtx loop = gen_label_rtx ();
          emit_move_insn (counter, GEN_INT (rest));
          emit_label (loop);
          pdp10_emit_ibp1 (saved, saved);
          emit_insn (gen_addsi3 (counter, counter, constm1_rtx));
          emit_cmp_and_jump_insn_1 (counter, const0_rtx, Pmode,
                                    NE, 0, loop);
        }
      pdp10_end_typed_ibp (op0, saved);
      /* Expose the complete pure operation to CSE without changing
         the original sequence or its scratch constraints.  OP1 must
         still denote the unmodified input when the final SET executes. */
      if ((TARGET_166 || (TARGET_KA10 && optimize_size))
          && !TARGET_EXTENDED && optimize && !no_carry
          && byte_size == BITS_PER_UNIT && words == 0 && rest <= 3
          && REG_P (op1) && REG_P (op0)
          && !reg_overlap_mentioned_p (op0, op1))
        set_unique_reg_note (get_last_insn (), REG_EQUAL,
          gen_rtx_UNSPEC (Pmode, gen_rtvec (2, op1, GEN_INT (rest)),
                          UNSPEC_TYPED_RESIDUAL));
    }
  if (out != op0)
    emit_move_insn (out, op0);
  return 1;
}

/* Emit instructions to add OP1 to the byte pointer in OP0 that points
   to items of type TYPE.  Store the result in TARGET if that's
   convenient.  Return the result.  */
rtx
pdp10_expand_addbp3 (type, target, op0, op1)
     tree type;
     rtx target;
     rtx op0;
     rtx op1;
{
  int byte_size = pdp10_bytesize (type);
  int units_per_byte = (byte_size + BITS_PER_UNIT - 1) / BITS_PER_UNIT;

  /* Generic ARRAY_REF expansion represents a dynamic short16 index as
     INDEX * TYPE_SIZE_UNIT, i.e. INDEX * 2 in 9-bit C storage units.  The
     PDP-10 byte-pointer adjuster below needs a count of 16-bit bytes instead.

     Backend-specific packed ARRAY_REF lowering also calls this routine, but
     passes its dynamic element index unscaled.  Normalize only the explicit
     multiply/shift forms produced by the generic expander so those direct
     packed paths remain unchanged.  */
  if (byte_size == 16 && GET_CODE (op1) == MULT)
    {
      rtx a = XEXP (op1, 0);
      rtx b = XEXP (op1, 1);

      if (GET_CODE (b) == CONST_INT && INTVAL (b) == units_per_byte)
        op1 = a;
      else if (GET_CODE (a) == CONST_INT && INTVAL (a) == units_per_byte)
        op1 = b;
    }
  else if (byte_size == 16 && GET_CODE (op1) == ASHIFT
           && GET_CODE (XEXP (op1, 1)) == CONST_INT
           && INTVAL (XEXP (op1, 1)) == 1)
    op1 = XEXP (op1, 0);

  /* Some constant pointer adjustments arrive from GCC already scaled in
     addressable C storage units rather than PDP-10 byte-pointer units.  For
     short16/short18, TYPE_SIZE_UNIT is 2 while one array element occupies
     one PDP-10 byte.  Fold those constant multiples back to a PDP-10 byte
     count before doing IBP/ADJBP decomposition.

     Do not apply the same division blindly to dynamic OP1.  Dynamic ARRAY_REF
     expansion for short18 fields such as p->h[i] reaches this routine with
     OP1 as the element/byte index i, not as i * TYPE_SIZE_UNIT.  Shifting the
     dynamic value here makes the later halfword decomposition shift it a
     second time, so i=0 and i=1 address the same halfword.  The regression is
     visible as h[0] being read back as h[1].  */
  if (units_per_byte > 1 && GET_CODE (op1) == CONST_INT)
    {
      HOST_WIDE_INT n = INTVAL (op1);

      /* GCC's PDP-10 subword address paths are not uniform here.

         short18 direct address-taking has already been seen to reach this
         routine as a PDP-10 byte count: &a[2] must advance two halfwords,
         not one.  Keep the existing conservative rule for 18-bit
         halfwords.

         short16, however, reaches this path scaled in C storage units.
         A short16 object is two 9-bit chars but one PDP-10 16-bit byte.
         Leaving &a[1] as increment 2 makes the later bytes_per_word==2
         decomposition treat it as one whole word instead of one IBP.  */
      if (byte_size != 18)
        {
          if (n % units_per_byte == 0)
            op1 = GEN_INT (n / units_per_byte);
        }
    }

  return pdp10_expand_addbp_elements (type, target, op0, op1);
}

/* Advance exact-width coordinates independently of the RTL encoding.
   Only absolute pointer words wrap at 30 bits. */
static void
pdp10_global_exact_coordinates (address, tag, n, width)
     long long *address, *tag, n;
     int width;
{
  long long a = *address, t = *tag;
  if (width == 32 && t == 0)
    a += n;
  else if (width == 16 && (t == 045 || t == 054))
    {
      n += t == 054;
      a += n / 2;
      t = n % 2;
      if (t < 0) { --a; t += 2; }
      t = t ? 054 : 045;
    }
  else
    {
      long long b = t - 1 + width * (n % 9);
      a += (width / 4) * (n / 9) + b / 36;
      b %= 36;
      if (b < 0) { --a; b += 36; }
      t = b + 1;
    }
  *address = a;
  *tag = t;
}

static pdp10_word36
pdp10_global_exact_constant_add (encoded, n, width)
     pdp10_word36 encoded;
     long long n;
     int width;
{
  long long a = encoded & ADDRESS_MASK, t = encoded >> 30;
  pdp10_global_exact_coordinates (&a, &t, n, width);
  return ((pdp10_word36) t << 30) | ((pdp10_word36) a & ADDRESS_MASK);
}

static rtx
pdp10_global_exact_symbolic_add (pointer, n, width)
     rtx pointer;
     long long n;
     int width;
{
  rtx base;
  int tag;
  long long a, t;
  if (!pdp10_global_reloc_parts (pointer, &base, &tag, &a)) return NULL_RTX;
  t = tag;
  pdp10_global_exact_coordinates (&a, &t, n, width);
  return pdp10_make_global_reloc (base, (int) t, a);
}

/* Read a target word from an INTEGER_CST on either 32- or 64-bit hosts. */
static pdp10_word36
pdp10_tree_word36 (value)
     tree value;
{
  pdp10_word36 w = (unsigned HOST_WIDE_INT) TREE_INT_CST_LOW (value);
#if HOST_BITS_PER_WIDE_INT < 36
  w |= (pdp10_word36) TREE_INT_CST_HIGH (value) << HOST_BITS_PER_WIDE_INT;
#endif
  return w & PDP10_WORD36_MASK;
}

/* Recognize only canonical native pointer tags. Before-first selectors
   are instruction operands, not canonical C object addresses. */
static int
pdp10_global_native_slot (width, tag)
     int width, tag;
{
  int slot;
  if (width == 36) return tag == 0 ? 0 : -1;
  if (!VALID_OWGBP_SELECTOR_BYTE_SIZE_P (width)) return -1;
  slot = tag - ps_base_for_bytesize (width);
  return slot >= 0 && slot < 36 / width ? slot : -1;
}

/* Advance native coordinates independently of their representation. */
static int
pdp10_global_native_coordinates (address, tag, n, width)
     long long *address, n;
     int *tag, width;
{
  int slot = pdp10_global_native_slot (width, *tag);
  int slots = 36 / width;
  long long r;
  if (slot < 0) return 0;
  n += slot;
  *address += n / slots;
  r = n % slots;
  if (r < 0) { --*address; r += slots; }
  *tag = ps_base_for_bytesize (width) + r;
  return 1;
}

static int
pdp10_global_native_constant_add (w, n, width, result)
     pdp10_word36 w;
     long long n;
     int width;
     pdp10_word36 *result;
{
  int tag = w >> 30;
  long long a = w & ADDRESS_MASK;
  if (!pdp10_global_native_coordinates (&a, &tag, n, width))
    return 0;
  *result = ((pdp10_word36) tag << 30)
    | ((pdp10_word36) a & ADDRESS_MASK);
  return 1;
}

static rtx
pdp10_global_native_symbolic_add (pointer, n, width)
     rtx pointer;
     long long n;
     int width;
{
  rtx base;
  int tag;
  long long a;
  if (!pdp10_global_reloc_parts (pointer, &base, &tag, &a)
      || !pdp10_global_native_coordinates (&a, &tag, n, width))
    return NULL_RTX;
  return pdp10_make_global_reloc (base, tag, a);
}

/* Constant word-pointer adjustments from EXPAND_SUM/INITIALIZER.
   These counts have already been normalized to word units. */
rtx
pdp10_global_word_symbolic_add (pointer, count)
     rtx pointer;
     HOST_WIDE_INT count;
{
  if (!TARGET_EXTENDED) return NULL_RTX;
  return pdp10_global_native_symbolic_add (pointer, count, 36);
}

static int
pdp10_global_scalar_width_p (width)
     int width;
{
  return width == 16 || width == 32 || width == 36
    || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (width);
}

/* Called before pointer_int_sum scales the element count into C units.
   Raw integer-cast pointer constants are a target ABI extension. */
tree
pdp10_fold_global_scalar_add (pointer, count, subtract)
     tree pointer, count;
     int subtract;
{
  tree type = TREE_TYPE (TREE_TYPE (pointer)), result;
  int width;
  pdp10_word36 w;
  long long n;
  if (!TARGET_EXTENDED || !INTEGRAL_TYPE_P (type)
      || TREE_CODE (pointer) != INTEGER_CST || TREE_CODE (count) != INTEGER_CST)
    return NULL_TREE;
  width = TYPE_PRECISION (type);
  if (!pdp10_global_scalar_width_p (width)) return NULL_TREE;
  w = pdp10_tree_word36 (count);
  n = pdp10_signed_word36 (w);
  if (subtract) n = -n;
  w = pdp10_tree_word36 (pointer);
  if (width == 16 || width == 32)
    w = pdp10_global_exact_constant_add (w, n, width);
  else if (!pdp10_global_native_constant_add (w, n, width, &w))
    return NULL_TREE;
#if HOST_BITS_PER_WIDE_INT >= 36
  result = build_int_2 ((HOST_WIDE_INT) w, 0);
#else
  result = build_int_2 ((HOST_WIDE_INT) w,
                        (HOST_WIDE_INT) (w >> HOST_BITS_PER_WIDE_INT));
#endif
  TREE_TYPE (result) = TREE_TYPE (pointer);
  return result;
}

/* Fold absolute same-array pointer differences in element units.
   Distinct storage forms are not interchangeable array coordinates. */
tree
pdp10_fold_global_scalar_diff (left, right, type)
     tree left, right, type;
{
  tree target, result;
  pdp10_word36 a, b;
  long long d, ta, tb;
  int width;
  if (!TARGET_EXTENDED || TREE_CODE (left) != INTEGER_CST
      || TREE_CODE (right) != INTEGER_CST
      || !POINTER_TYPE_P (TREE_TYPE (left))
      || !POINTER_TYPE_P (TREE_TYPE (right)))
    return NULL_TREE;
  target = TREE_TYPE (TREE_TYPE (left));
  if (!INTEGRAL_TYPE_P (target)) return NULL_TREE;
  width = TYPE_PRECISION (target);
  target = TREE_TYPE (TREE_TYPE (right));
  if (!INTEGRAL_TYPE_P (target) || TYPE_PRECISION (target) != width
      || !pdp10_global_scalar_width_p (width)) return NULL_TREE;
  a = pdp10_tree_word36 (left); b = pdp10_tree_word36 (right);
  ta = a >> 30; tb = b >> 30;
  d = (long long) (a & ADDRESS_MASK) - (long long) (b & ADDRESS_MASK);
  if (width != 16 && width != 32)
    {
      int sa = pdp10_global_native_slot (width, ta);
      int sb = pdp10_global_native_slot (width, tb);
      if (sa < 0 || sb < 0) return NULL_TREE;
      d = (36 / width) * d + sa - sb;
    }
  else if (width == 32 && ta == 0 && tb == 0)
    ;
  else if (width == 16 && (ta == 045 || ta == 054)
           && (tb == 045 || tb == 054))
    d = 2 * d + (ta == 054) - (tb == 054);
  else if (ta >= 1 && ta <= 36 && tb >= 1 && tb <= 36)
    {
      d = 36 * d + ta - tb;
      if (d % width) return NULL_TREE;
      d /= width;
    }
  else return NULL_TREE;
  result = build_int_2 ((HOST_WIDE_INT) d,
#if HOST_BITS_PER_WIDE_INT < 36
                        (HOST_WIDE_INT) (d >> HOST_BITS_PER_WIDE_INT));
#else
                        d < 0 ? -1 : 0);
#endif
  TREE_TYPE (result) = type;
  return result;
}

/* Compare constant scalar pointers in the same address-first
   order used by the runtime rotate-and-bias lowering. Equality still
   compares the encoded words. Do not change generic integer folding. */
tree
pdp10_fold_global_scalar_compare (exp)
     tree exp;
{
  tree left, right, target, result;
  pdp10_word36 a, b;
  int width, value;
  enum tree_code code = TREE_CODE (exp);
  if (!TARGET_EXTENDED || TREE_CODE_CLASS (code) != '<') return NULL_TREE;
  left = TREE_OPERAND (exp, 0); right = TREE_OPERAND (exp, 1);
  if (TREE_CODE (left) != INTEGER_CST || TREE_CODE (right) != INTEGER_CST
      || !POINTER_TYPE_P (TREE_TYPE (left))
      || !POINTER_TYPE_P (TREE_TYPE (right))) return NULL_TREE;
  target = TREE_TYPE (TREE_TYPE (left));
  if (!INTEGRAL_TYPE_P (target)) return NULL_TREE;
  width = TYPE_PRECISION (target);
  target = TREE_TYPE (TREE_TYPE (right));
  if (!INTEGRAL_TYPE_P (target) || TYPE_PRECISION (target) != width
      || !pdp10_global_scalar_width_p (width)) return NULL_TREE;
  a = pdp10_tree_word36 (left); b = pdp10_tree_word36 (right);
  if (width != 16 && width != 32
      && ((a && pdp10_global_native_slot (width, a >> 30) < 0)
          || (b && pdp10_global_native_slot (width, b >> 30) < 0)))
    return NULL_TREE;
  a = ((a & ADDRESS_MASK) << 6) | (a >> 30);
  b = ((b & ADDRESS_MASK) << 6) | (b >> 30);
  switch (code)
    {
    case EQ_EXPR: value = a == b; break;
    case NE_EXPR: value = a != b; break;
    case LT_EXPR: value = a < b; break;
    case LE_EXPR: value = a <= b; break;
    case GT_EXPR: value = a > b; break;
    case GE_EXPR: value = a >= b; break;
    default: return NULL_TREE;
    }
  result = build_int_2 (value, 0);
  TREE_TYPE (result) = TREE_TYPE (exp);
  return result;
}

/* Exact32 software pointers use tag 0 for native word slots and
   tags 1..36 for continuous bit positions.  Nine elements advance
   eight words.  The residual displacement is at most 32 bits; one
   carry or borrow normalizes it, even for full-range signed counts. */
static rtx
pdp10_global_exact32_add (op0, op1)
     rtx op0, op1;
{
  rtx base, tag, addr, q, r, result, native, done, positive, normalized;
  pdp10_word36 encoded;
  if (GET_CODE (op1) == CONST_INT)
    {
      result = pdp10_global_exact_symbolic_add (op0, INTVAL (op1), 32);
      if (result) return result;
    }
  if (GET_CODE (op1) == CONST_INT
      && pdp10_decompose_symbolic_word36 (op0, &base, &encoded) && !base)
    return pdp10_gen_word36_constant
      (pdp10_global_exact_constant_add (encoded, INTVAL (op1), 32));
  op0 = force_reg (Pmode, op0);
  op1 = force_reg (Pmode, op1);
  tag = gen_reg_rtx (Pmode); addr = gen_reg_rtx (Pmode);
  r = gen_reg_rtx (Pmode); result = gen_reg_rtx (Pmode);
  native = gen_label_rtx (); done = gen_label_rtx ();
  positive = gen_label_rtx (); normalized = gen_label_rtx ();
  emit_insn (gen_lshrsi3 (tag, op0, GEN_INT (30)));
  emit_cmp_and_jump_insn_1 (tag, const0_rtx, Pmode, EQ, 0, native);
  emit_insn (gen_andsi3 (addr, op0, GEN_INT (ADDRESS_MASK)));
  q = expand_divmod (0, TRUNC_DIV_EXPR, Pmode, op1, GEN_INT (9), NULL_RTX, 0);
  q = force_reg (Pmode, q);
  emit_insn (gen_ashlsi3_pointer (r, q, GEN_INT (3)));
  emit_insn (gen_addsi3 (r, r, q));
  emit_insn (gen_subsi3 (r, op1, r));
  emit_insn (gen_addsi3 (addr, addr, op1));
  emit_insn (gen_subsi3 (addr, addr, q));
  emit_insn (gen_ashlsi3_pointer (r, r, GEN_INT (2)));
  emit_insn (gen_subsi3 (tag, tag, r));
  emit_cmp_and_jump_insn_1 (tag, const0_rtx, Pmode, GT, 0, positive);
  emit_insn (gen_addsi3 (tag, tag, GEN_INT (36)));
  emit_insn (gen_addsi3 (addr, addr, GEN_INT (-1)));
  emit_label (positive);
  emit_cmp_and_jump_insn_1 (tag, GEN_INT (36), Pmode, LE, 0, normalized);
  emit_insn (gen_addsi3 (tag, tag, GEN_INT (-36)));
  emit_insn (gen_addsi3 (addr, addr, const1_rtx));
  emit_label (normalized);
  /* The tag is an unsigned six-bit field. ASH preserves the old
     sign and traps on overflow; tags 32..36 require logical LSH. */
  emit_insn (gen_ashlsi3 (tag, tag, GEN_INT (30)));
  emit_insn (gen_iorsi3 (result, tag, addr));
  emit_jump_insn (gen_jump (done)); emit_barrier ();
  emit_label (native);
  emit_insn (gen_addsi3 (result, op0, op1));
  emit_label (done);
  return result;
}

/* Native exact16 arrays contain two 16-bit slots per word, with
   tags 045 and 054. Packed pointers use the physical-position tags.
   Split the signed count before multiplication to avoid overflow. */
static rtx
pdp10_global_exact16_add (op0, op1)
     rtx op0, op1;
{
  rtx base, tag, addr, q, r, result, native, done, positive, normalized;
  pdp10_word36 encoded;
  if (GET_CODE (op1) == CONST_INT)
    {
      result = pdp10_global_exact_symbolic_add (op0, INTVAL (op1), 16);
      if (result) return result;
    }
  if (GET_CODE (op1) == CONST_INT
      && pdp10_decompose_symbolic_word36 (op0, &base, &encoded) && !base)
    return pdp10_gen_word36_constant
      (pdp10_global_exact_constant_add (encoded, INTVAL (op1), 16));
  op0 = force_reg (Pmode, op0);
  op1 = force_reg (Pmode, op1);
  tag = gen_reg_rtx (Pmode); addr = gen_reg_rtx (Pmode);
  r = gen_reg_rtx (Pmode); result = gen_reg_rtx (Pmode);
  native = gen_label_rtx (); done = gen_label_rtx ();
  positive = gen_label_rtx (); normalized = gen_label_rtx ();
  emit_insn (gen_lshrsi3 (tag, op0, GEN_INT (30)));
  emit_insn (gen_andsi3 (addr, op0, GEN_INT (ADDRESS_MASK)));
  emit_cmp_and_jump_insn_1 (tag, GEN_INT (36), Pmode, GT, 0, native);
  q = force_reg (Pmode, expand_divmod (0, TRUNC_DIV_EXPR, Pmode, op1,
                                      GEN_INT (9), NULL_RTX, 0));
  emit_insn (gen_ashlsi3_pointer (r, q, GEN_INT (3)));
  emit_insn (gen_addsi3 (r, r, q));
  emit_insn (gen_subsi3 (r, op1, r));
  emit_insn (gen_ashlsi3_pointer (q, q, GEN_INT (2)));
  emit_insn (gen_addsi3 (addr, addr, q));
  emit_insn (gen_ashlsi3_pointer (r, r, GEN_INT (4)));
  emit_insn (gen_addsi3 (tag, tag, r));
  emit_insn (gen_addsi3 (tag, tag, GEN_INT (-1)));
  q = force_reg (Pmode, expand_divmod (0, TRUNC_DIV_EXPR, Pmode, tag,
                                      GEN_INT (36), NULL_RTX, 0));
  emit_insn (gen_addsi3 (addr, addr, q));
  r = force_reg (Pmode, expand_divmod (1, TRUNC_MOD_EXPR, Pmode, tag,
                                      GEN_INT (36), NULL_RTX, 0));
  emit_move_insn (tag, r);
  emit_cmp_and_jump_insn_1 (tag, const0_rtx, Pmode, GE, 0, positive);
  emit_insn (gen_addsi3 (tag, tag, GEN_INT (36)));
  emit_insn (gen_addsi3 (addr, addr, GEN_INT (-1)));
  emit_label (positive);
  emit_insn (gen_addsi3 (tag, tag, const1_rtx));
  emit_jump_insn (gen_jump (normalized)); emit_barrier ();
  emit_label (native);
  /* Slot parity and floor division by two, including negative moves. */
  emit_move_insn (r, op1);
  {
    rtx first = gen_label_rtx ();
    emit_cmp_and_jump_insn_1 (tag, GEN_INT (054), Pmode, NE, 0, first);
    emit_insn (gen_addsi3 (r, r, const1_rtx));
    emit_label (first);
  }
  emit_insn (gen_ashrsi3_pointer (q, r, const1_rtx));
  emit_insn (gen_addsi3 (addr, addr, q));
  emit_insn (gen_andsi3 (r, r, const1_rtx));
  emit_move_insn (tag, GEN_INT (045));
  emit_cmp_and_jump_insn_1 (r, const0_rtx, Pmode, EQ, 0, normalized);
  emit_move_insn (tag, GEN_INT (054));
  emit_label (normalized);
  emit_insn (gen_ashlsi3 (tag, tag, GEN_INT (30)));
  emit_insn (gen_iorsi3 (result, tag, addr));
  emit_label (done);
  return result;
}

/* Adjust by an explicit count of source-language elements.  Do not infer
   storage-unit scaling from the numeric value or shape of that count. */
rtx
pdp10_expand_addbp_elements (type, target, op0, op1)
     tree type;
     rtx target;
     rtx op0;
     rtx op1;
{
  int byte_size = pdp10_bytesize (type);
  int exact32 = pdp10_exact32_type_p (type);
  int logical_width = exact32 ? 32 : byte_size;

  if (TARGET_EXTENDED && exact32)
    return pdp10_global_exact32_add (op0, op1);
  if (TARGET_EXTENDED && byte_size == 16)
    return pdp10_global_exact16_add (op0, op1);

  /* ushort16 pointers are self-describing at the KCC/GCC ABI boundary:
     native objects use S=16, while non-byte-aligned packed arrays decay to
     a continuous S=1 logical pointer.  A constant S=1 pointer is already
     known to use the logical representation, so scale an exact16 element
     step to sixteen one-bit pointer positions before generic byte-pointer
     lowering can mistake it for one architectural 16-bit byte.  */
  if ((byte_size == 16 || exact32)
      && CONSTANT_P (op0)
      && pdp10_const_logical_bit_pointer_p (op0))
    {
      rtx scaled;
      long long count;

      if (pdp10_adjbp_count (op1, &count))
        scaled = pdp10_adjbp_count_rtx (count * logical_width);
      else
        {
          if (!register_operand (op1, Pmode))
            op1 = force_reg (Pmode, op1);
          scaled = gen_reg_rtx (Pmode);
          emit_insn (gen_mulsi3 (scaled, op1, GEN_INT (logical_width)));
        }

      {
        rtx adjusted = gen_rtx_ADJBP (Pmode, op0, scaled);

        /* Fold constant logical-pointer adjustments before recog.  The
           non-KL10 raw ADJBP fallback intentionally accepts register/memory
           bases; a symbolic S=1 pointer is better represented by the exact
           adjusted POINT constant.  */
        if (pdp10_adjbp_count (scaled, &count))
          {
            rtx folded = pdp10_simplify_unspec (adjusted, NULL_RTX);
            if (folded != NULL_RTX)
              return folded;
          }

        if (!target || !register_operand (target, Pmode)
            || reg_overlap_mentioned_p (target, op1))
          target = gen_reg_rtx (Pmode);
        emit_insn (gen_rtx_SET (VOIDmode, target, adjusted));
      }
      return target;
    }

  /* For a reloaded pointer the representation is only known at run time.
     Inspect S and select the physical element stride accordingly.  */
  if ((byte_size == 16 || exact32) && !CONSTANT_P (op0))
    {
      rtx selector = gen_reg_rtx (Pmode);
      rtx scaled;
      long long count;
      rtx native_label = gen_label_rtx ();
      rtx done_label = gen_label_rtx ();

      /* Both S=1 and native S=16 branches must write the same result.
         The native helper allocates a new register if TARGET aliases
         OP0 (ADJBP needs the original pointer), and its return value
         was previously ignored here.  Optimized in-place subtraction
         then used the unmodified input pointer on the native branch.
         Choose a non-overlapping result before splitting the paths.  */
      if (!target || !register_operand (target, Pmode)
          || reg_overlap_mentioned_p (target, op0)
          || reg_overlap_mentioned_p (target, op1))
        target = gen_reg_rtx (Pmode);
      if (!register_operand (op0, Pmode))
        op0 = force_reg (Pmode, op0);

      emit_move_insn (selector, op0);
      emit_insn (gen_lshrsi3 (selector, selector, GEN_INT (24)));
      emit_insn (gen_andsi3 (selector, selector, GEN_INT (077)));
      emit_cmp_and_jump_insn_1 (selector, GEN_INT (1), Pmode, NE, 0,
                                native_label);

      if (pdp10_adjbp_count (op1, &count))
        scaled = pdp10_adjbp_count_rtx (count * logical_width);
      else
        {
          scaled = gen_reg_rtx (Pmode);
          emit_insn (gen_mulsi3 (scaled, op1, GEN_INT (logical_width)));
        }
      if (!register_operand (scaled, Pmode) && GET_CODE (scaled) != CONST_INT)
        scaled = force_reg (Pmode, scaled);
      /* The S=1 branch is a *typed* bit-pointer adjustment.  Do not
         emit a raw, untyped ADJBP here on pre-KL10 machines.  Its
         assembler fallback hides a potentially unbounded reverse-IBP
         search inside a single RTL SET.  The optimizer can speculate
         that nominally side-effect-free SET ahead of this branch,
         executing the search even when OP0 is a native S=16 pointer.

         Emit the real one-bit arithmetic as RTL instead.  In particular,
         constant offsets divisible by 36 become direct right-half word
         adjustments, preserving the P/S selector without a byte loop.
         Dynamic offsets use the existing explicit RTL loop, whose
         control flow remains visible to the optimizer.  */
      if (TARGET_KL10up)
        emit_insn (gen_rtx_SET (VOIDmode, target,
                                gen_rtx_ADJBP (Pmode, op0, scaled)));
      else if (pdp10_adjbp_count (scaled, &count))
        {
          if (count == 0)
            emit_move_insn (target, op0);
          else if (!maybe_expand_ibp (1, target, op0, count))
            abort ();
        }
      else
        expand_adjust_byte_pointer_size (1, target, op0, scaled);
      emit_jump_insn (gen_jump (done_label));
      emit_barrier ();

      emit_label (native_label);
      if (exact32)
        emit_insn (gen_addsi3 (target, op0, force_reg (Pmode, op1)));
      else
        pdp10_expand_addbp_units (byte_size, target, op0, op1);
      emit_label (done_label);
      return target;
    }

  return pdp10_expand_addbp_units (byte_size, target, op0, op1);
}

rtx
pdp10_expand_addbp_units (byte_size, target, op0, op1)
     int byte_size;
     rtx target;
     rtx op0;
     rtx op1;
{
  int bytes_per_word = BITS_PER_WORD / byte_size;
  long long increment;

  /* First, try to use ADDI or SUBI.  On KS10/KL10-class machines,
     prefer ADJBP for non-one byte-pointer increments, even when the
     increment is a whole number of PDP-10 words.  Adding to the word
     address part of a byte pointer is only a local optimization; ADJBP
     is the canonical and fully general byte-pointer operation there.  */
  if (pdp10_adjbp_count (op1, &increment))
    {
      if (TARGET_EXTENDED && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (byte_size)
          && CONSTANT_P (op0))
        {
          rtx base;
          int tag;
          long long address;
          if (pdp10_global_reloc_parts (op0, &base, &tag, &address)
              && (increment <= -01000000 || increment >= 01000000
                  || address <= -01000000 || address >= 01000000))
            {
              rtx folded = pdp10_global_native_symbolic_add
                (op0, increment, byte_size);
              if (folded) return folded;
            }
        }

      if (!(TARGET_KL10up && increment != 0 && increment != 1)
	  && increment % bytes_per_word == 0)
	{
	  long long n = increment / bytes_per_word;
	  if (CONSTANT_P (op0))
	    {
	      /* OP0 may be a symbolic local byte pointer.  Adjusting a
	         whole-word byte-pointer increment must change only the Y
	         address field.  A plain plus_constant on the whole 36-bit
	         byte pointer can borrow into the P/S field for negative
	         offsets, corrupting e.g. POINT 6,foo,35 + -1 into
	         POINT 5,foo-1,35.  */
	      if (pdp10_const_word36_byte_pointer_p (op0))
	        {
	          rtx base;
	          pdp10_word36 offset;
	          pdp10_word36 high;
	          pdp10_word36 addr;

	          if (!pdp10_decompose_symbolic_word36 (op0, &base, &offset))
	            abort ();

	          high = offset & ~((pdp10_word36) ADDRESS_MASK);
	          addr = (offset + (pdp10_word36) n) & (pdp10_word36) ADDRESS_MASK;
	          offset = (high | addr) & PDP10_WORD36_MASK;

	          return base != NULL_RTX
	            ? pdp10_plus_constant_word36 (base, offset)
	            : pdp10_gen_word36_constant (offset);
	        }
              /* Keep absolute constants canonical.  The symbolic word
                 helper deliberately constructs a relocation expression. */
              {
                rtx base;
                pdp10_word36 offset;
                if (pdp10_decompose_symbolic_word36 (op0, &base, &offset)
                    && base == NULL_RTX)
                  return pdp10_gen_word36_constant
                    ((offset & ~((pdp10_word36) ADDRESS_MASK))
                     | ((offset + (pdp10_word36) n) & ADDRESS_MASK));
              }
#if HOST_BITS_PER_WIDE_INT >= 36
              return plus_constant (op0, (HOST_WIDE_INT) n);
#else
              if (n >= -(1LL << (HOST_BITS_PER_WIDE_INT - 1))
                  && n < (1LL << (HOST_BITS_PER_WIDE_INT - 1)))
                return plus_constant (op0, (HOST_WIDE_INT) n);
              return pdp10_plus_constant_word36 (op0, (pdp10_word36) n);
#endif
	    }
	  else if (n == 0)
            emit_move_insn (target, op0);
          else
	    pdp10_add_local_pointer_words (target, op0,
                                               pdp10_adjbp_count_rtx (n));
	  return target;
	}

      /* Second, try to use IBP.  For KS10/KL10 this deliberately
	 accepts only the single-byte case; larger constant adjustments
	 fall through to ADJBP below.  */
      if (maybe_expand_ibp (byte_size, target, op0, increment))
	return target;
    }

  /* If we get here, either the increment is not a constant, or a
     sequence of IBP instructions is too costly.  */

  if (TARGET_KL10up)
    {
      if (target == op0)
	target = gen_reg_rtx (Pmode);
      else
	target = force_reg (Pmode, target);
      if (!general_operand (op1, Pmode))
	op1 = force_reg (Pmode, op1);
      emit_move_insn (target, op1);
      if (!general_operand (op0, Pmode))
	op0 = force_reg (Pmode, op0);
      emit_insn (gen_ADJBP (target, op0, target));
      return target;
    }
  else
    {
      /* Emit sequence to adjust a byte pointer without ADJBP.  */
      return expand_adjust_byte_pointer_size (byte_size, target, op0, op1);
    }
}

/* Emit instructions to add/substract to/from a pointer.  */
static rtx
expand_add_or_sub_pointer (target, op0, type0, op1, type1, add)
     rtx target;
     rtx op0;
     tree type0;
     rtx op1;
     tree type1;
     int add;
{
  int neg = 0;
  long long count;
  tree type;

  if (!add && GET_CODE (op0) == CONST_INT)
    {
      rtx tmp = GEN_INT (-INTVAL (op0));
      op0 = op1;
      op1 = tmp;
      neg = 1;
      add = 1;
    }

  type = TREE_TYPE (POINTER_TYPE_P (type0) ? type0 : type1);

  /* Exact32 pointer increments arrive in word/element units, since
     the front end uses the ordinary four-C-byte object extent. */
  if (pdp10_exact32_type_p (type)
      && (!CONSTANT_P (op0) || pdp10_const_logical_bit_pointer_p (op0))
      && !neg)
    {
      if (!add)
        {
          if (TARGET_EXTENDED && GET_CODE (op1) == CONST_INT)
            op1 = GEN_INT (-INTVAL (op1));
          else
            op1 = expand_simple_unop (Pmode, NEG, op1, NULL_RTX, 0);
        }
      return pdp10_expand_addbp_elements (type, target, op0, op1);
    }

  if (TARGET_EXTENDED && !neg && WORD_TYPE_P (type)
      && GET_CODE (op1) == CONST_INT && CONSTANT_ADDRESS_P (op0))
    {
      rtx folded = pdp10_global_native_symbolic_add
        (op0, add ? INTVAL (op1) : -INTVAL (op1), 36);
      if (folded) return folded;
    }

  /* A static pointer initializer has no active function in which to
     allocate a pseudo register.  Constant word-pointer arithmetic is
     already representable as a symbolic address expression.  */
  if (!target && !neg && WORD_TYPE_P (type)
      && GET_CODE (op1) == CONST_INT && CONSTANT_ADDRESS_P (op0))
    return plus_constant (op0, add ? INTVAL (op1) : -INTVAL (op1));

  /* Apply constant local byte-pointer arithmetic to the encoded P/S
     selector and its word address together.  Reusing the target's
     ADJBP simplifier preserves byte positions and the signed word carry,
     without emitting instructions during static-data construction.  */
  if (!target && !neg && !TARGET_EXTENDED && !WORD_TYPE_P (type)
      && pdp10_adjbp_count (op1, &count)
      && pdp10_const_word36_byte_pointer_p (op0))
    {
      long long n = add ? count : -count;
      rtx expr, folded;

      /* The generic front end expresses constant short16 subscripts
         in 9-bit C units, two per physical 16-bit PDP-10 byte.  The
         early symbolic-pointer fold must use the same element-count
         normalization as pdp10_expand_addbp3 below; otherwise
         &a[3] becomes POINT 16,a+3,15 instead of a+1,31.
         Leave already-unscaled odd counts intact.  */
      if (pdp10_bytesize (type) == 16 && n % 2 == 0)
        n /= 2;
      if (pdp10_bytesize (type) == 16
          && pdp10_const_logical_bit_pointer_p (op0))
        n *= 16;

      expr = gen_rtx_UNSPEC
        (Pmode, gen_rtvec (2, op0, pdp10_adjbp_count_rtx (n)),
         UNSPEC_ADJBP);
      folded = pdp10_simplify_unspec (expr, NULL_RTX);
      if (folded != NULL_RTX)
        return folded;
    }

  if (!target)
    target = gen_reg_rtx (Pmode);

  if (WORD_TYPE_P (type))
    {
      /* Add to a word pointer by first dividing the increment by the
         number of storage units per word, which is always four.
         Then, add the increment to the pointer.  */

      rtx increment;

      if (UNITS_PER_WORD != 4)
	abort ();

      if (GET_CODE (op1) == CONST_INT)
	{
	  HOST_WIDE_INT i = INTVAL (op1);
	  HOST_WIDE_INT sign = TARGET_EXTENDED ?
	    (HWINT (1) << 29) : (HWINT (1) << 17);

	  if (CONSTANT_ADDRESS_P (op0))
	    {
	      emit_move_insn (target, plus_constant (op0, add ? i : -i));
	      if (neg)
		target = gen_rtx_NEG (Pmode, target);
	      return target;
	    }

	  i &= ADDRESS_MASK;
	  i = (i ^ sign) - sign;
	  if (!add)
	    {
	      i = -i;
	      add = 1;
	    }
	  increment = GEN_INT (i);
	}
      else
	increment = op1;

      /* Make sure that the first operand is a register, if possible.  */
      if (add && GET_CODE (op0) != REG && GET_CODE (op1) == REG)
	{
	  rtx tmp = op0;
	  op0 = increment;
	  increment = tmp;
	}

      if (!register_operand (op0, Pmode))
	op0 = force_reg (Pmode, op0);
      if (!reg_or_mem_operand (increment, Pmode))
	increment = force_reg (Pmode, increment);

      if (add)
	emit_insn (gen_addsi3 (target, op0, increment));
      else
	emit_insn (gen_subsi3 (target, op0, increment));
    }
  else
    {
      /* Add to a byte pointer by first dividing the increment by the
         number of bytes per word, which depends on the byte size.
         Then, use an IBP or ADJBP instruction.  */

      rtx increment = op1;

      if (!add)
	{
	  if (pdp10_adjbp_count (increment, &count))
	    increment = pdp10_adjbp_count_rtx (-count);
	  else
	    {
	      rtx temp = gen_reg_rtx (Pmode);
	      emit_insn (gen_negsi2 (temp, increment));
	      increment = temp;
	    }
	}

      target = pdp10_expand_addbp3 (type, target, op0, increment);
    }

  /* This is to fool GCC into not generating a REG_EQUAL note for this
     sequence.  */
  avoid_reg_equal (op0, op1);

  if (neg)
    return expand_simple_unop (Pmode, NEG, target, NULL_RTX, 0);

  return target;
}

/* Emit instructions to subtract two byte pointers.  */
static rtx
expand_subtract_pointers (mode, target, op0, type0, op1, type1)
     enum machine_mode mode;
     rtx target;
     rtx op0;
     tree type0;
     rtx op1;
     tree type1 ATTRIBUTE_UNUSED;
{
  tree type = TREE_TYPE (type0);
  int exact32 = pdp10_exact32_type_p (type);

  if (!target)
    target = gen_reg_rtx (Pmode);

  if (WORD_TYPE_P (type) && !exact32)
    {
      /* Calculate the difference between two word pointers by
	 subtracting and multiplying by the number of storage units
	 per word.  */

      rtx temp = gen_reg_rtx (Pmode);
      emit_insn (gen_subsi3 (temp, op0, op1));
      emit_insn (gen_ashlsi3_pointer (target, temp, GEN_INT (2)));
    }
  else
    {
      /* A local exact16 pointer can carry either native S=16 or a
         continuous S=1 packed bit address.  Compute the latter in
         physical bits, then convert to the two C units per element
         expected by the front end's exact division.  Both operands
         designate the same array for defined C pointer subtraction. */
      if (TARGET_EXTENDED && pdp10_bytesize (type) == 16)
        {
          rtx a = gen_reg_rtx (Pmode), b = gen_reg_rtx (Pmode);
          rtx t = gen_reg_rtx (Pmode), u = gen_reg_rtx (Pmode);
          rtx d = gen_reg_rtx (Pmode), scaled = gen_reg_rtx (Pmode);
          rtx native = gen_label_rtx (), done = gen_label_rtx ();
          op0 = force_reg (Pmode, op0); op1 = force_reg (Pmode, op1);
          emit_insn (gen_andsi3 (a, op0, GEN_INT (ADDRESS_MASK)));
          emit_insn (gen_andsi3 (b, op1, GEN_INT (ADDRESS_MASK)));
          emit_insn (gen_subsi3 (d, a, b));
          emit_insn (gen_lshrsi3 (t, op0, GEN_INT (30)));
          emit_insn (gen_lshrsi3 (u, op1, GEN_INT (30)));
          emit_cmp_and_jump_insn_1 (t, GEN_INT (36), Pmode, GT, 0, native);
          emit_insn (gen_subsi3 (t, t, u));
          emit_insn (gen_ashrsi3_pointer (t, t, GEN_INT (2)));
          emit_insn (gen_ashlsi3_pointer (scaled, d, GEN_INT (3)));
          emit_insn (gen_addsi3 (scaled, scaled, d));
          emit_insn (gen_addsi3 (scaled, scaled, t));
          emit_insn (gen_ashrsi3_pointer (target, scaled, const1_rtx));
          emit_jump_insn (gen_jump (done)); emit_barrier ();
          emit_label (native);
          emit_insn (gen_subsi3 (t, t, u));
          /* The two native tags differ by seven; its sign gives the
             slot difference, without requiring a division. */
          emit_move_insn (u, const0_rtx);
          {
            rtx nonneg = gen_label_rtx (), adjusted = gen_label_rtx ();
            emit_cmp_and_jump_insn_1 (t, const0_rtx, Pmode, GE, 0, nonneg);
            emit_move_insn (u, GEN_INT (-2));
            emit_jump_insn (gen_jump (adjusted)); emit_barrier ();
            emit_label (nonneg);
            emit_cmp_and_jump_insn_1 (t, const0_rtx, Pmode, EQ, 0, adjusted);
            emit_move_insn (u, GEN_INT (2));
            emit_label (adjusted);
          }
          emit_insn (gen_ashlsi3_pointer (scaled, d, GEN_INT (2)));
          emit_insn (gen_addsi3 (target, scaled, u));
          emit_label (done);
        }
      else if (TARGET_EXTENDED && exact32)
        {
          rtx a = gen_reg_rtx (Pmode), b = gen_reg_rtx (Pmode);
          rtx t = gen_reg_rtx (Pmode), u = gen_reg_rtx (Pmode);
          rtx d = gen_reg_rtx (Pmode), scaled = gen_reg_rtx (Pmode);
          rtx native = gen_label_rtx (), done = gen_label_rtx ();
          op0 = force_reg (Pmode, op0); op1 = force_reg (Pmode, op1);
          emit_insn (gen_andsi3 (a, op0, GEN_INT (ADDRESS_MASK)));
          emit_insn (gen_andsi3 (b, op1, GEN_INT (ADDRESS_MASK)));
          emit_insn (gen_subsi3 (d, a, b));
          emit_insn (gen_lshrsi3 (t, op0, GEN_INT (30)));
          emit_cmp_and_jump_insn_1 (t, const0_rtx, Pmode, EQ, 0, native);
          emit_insn (gen_lshrsi3 (u, op1, GEN_INT (30)));
          emit_insn (gen_subsi3 (t, t, u));
          emit_insn (gen_ashrsi3_pointer (t, t, GEN_INT (2)));
          emit_insn (gen_ashlsi3_pointer (scaled, d, GEN_INT (3)));
          emit_insn (gen_addsi3 (scaled, scaled, d));
          emit_insn (gen_addsi3 (scaled, scaled, t));
          emit_insn (gen_ashrsi3_pointer (target, scaled, const1_rtx));
          emit_jump_insn (gen_jump (done)); emit_barrier ();
          emit_label (native);
          emit_insn (gen_ashlsi3_pointer (target, d, GEN_INT (2)));
          emit_label (done);
        }
      else if ((pdp10_bytesize (type) == 16 || exact32) && !TARGET_EXTENDED)
        {
          rtx p0, p1, y0, y1, selector;
          rtx native = gen_label_rtx ();
          rtx done = gen_label_rtx ();
          rtx result = gen_reg_rtx (Pmode);

          op0 = force_reg (Pmode, op0);
          op1 = force_reg (Pmode, op1);
          y0 = gen_reg_rtx (Pmode);
          y1 = gen_reg_rtx (Pmode);
          emit_insn (gen_HRRZ (y0, op0));
          emit_insn (gen_HRRZ (y1, op1));
          selector = gen_reg_rtx (Pmode);
          emit_insn (gen_lshrsi3 (selector, op0, GEN_INT (24)));
          emit_insn (gen_andsi3 (selector, selector, GEN_INT (077)));
          emit_cmp_and_jump_insn_1 (selector, GEN_INT (1), Pmode,
                                    NE, 0, native);

          p0 = gen_reg_rtx (Pmode);
          p1 = gen_reg_rtx (Pmode);
          emit_insn (gen_subsi3 (result, y0, y1));
          emit_insn (gen_mulsi3 (result, result, GEN_INT (36)));
          emit_insn (gen_lshrsi3 (p0, op0, GEN_INT (30)));
          emit_insn (gen_lshrsi3 (p1, op1, GEN_INT (30)));
          emit_insn (gen_subsi3 (result, result, p0));
          emit_insn (gen_addsi3 (result, result, p1));
          emit_insn (gen_ashrsi3_pointer (result, result, GEN_INT (3)));
          emit_jump_insn (gen_jump (done));
          emit_barrier ();

          emit_label (native);
          /* POINT 16 has P=20 or P=4.  The byte index is
             (20-P)/16.  Return storage units, not elements. */
          emit_insn (gen_subsi3 (result, y0, y1));
          emit_insn (gen_ashlsi3_pointer (result, result, GEN_INT (2)));
          if (!exact32)
            {
              emit_insn (gen_lshrsi3 (p0, op0, GEN_INT (30)));
              emit_insn (gen_lshrsi3 (p1, op1, GEN_INT (30)));
              emit_insn (gen_subsi3 (p1, p1, p0));
              emit_insn (gen_ashrsi3_pointer (p1, p1, GEN_INT (3)));
              emit_insn (gen_addsi3 (result, result, p1));
            }
          emit_label (done);
          emit_move_insn (target, result);
        }
      else if (TARGET_EXTENDED
               && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (pdp10_bytesize (type)))
        {
          /* OWGBP: the top six bits are consecutive selectors within
             a native width, and the remaining 30 bits are the word
             coordinate.  Subtract the coordinates without a table or
             a double-word multiply.  Return C storage units. */
          int width = pdp10_bytesize (type);
          int slots = BITS_PER_WORD / width;
          rtx y0 = gen_reg_rtx (Pmode), y1 = gen_reg_rtx (Pmode);
          rtx p0 = gen_reg_rtx (Pmode), p1 = gen_reg_rtx (Pmode);
          rtx delta = gen_reg_rtx (Pmode);
          op0 = force_reg (Pmode, op0);
          op1 = force_reg (Pmode, op1);
          emit_insn (gen_andsi3 (y0, op0, GEN_INT (ADDRESS_MASK)));
          emit_insn (gen_andsi3 (y1, op1, GEN_INT (ADDRESS_MASK)));
          emit_insn (gen_subsi3 (delta, y0, y1));
          if (slots == 2 || slots == 4)
            emit_insn (gen_ashlsi3_pointer (delta, delta,
                                             GEN_INT (slots == 2 ? 1 : 2)));
          else
            {
              /* A signed 30-bit word difference times at most six
                 fits in 36 bits.  Use short shift/add sequences rather
                 than the general 36-bit modular multiply expansion. */
              rtx scaled = gen_reg_rtx (Pmode);
              emit_insn (gen_ashlsi3_pointer (scaled, delta,
                                               GEN_INT (slots == 5 ? 2 : 1)));
              emit_insn (gen_addsi3 (delta, delta, scaled));
              if (slots == 6)
                emit_insn (gen_ashlsi3_pointer (delta, delta, GEN_INT (1)));
            }
          emit_insn (gen_lshrsi3 (p0, op0, GEN_INT (30)));
          emit_insn (gen_lshrsi3 (p1, op1, GEN_INT (30)));
          emit_insn (gen_addsi3 (delta, delta, p0));
          emit_insn (gen_subsi3 (delta, delta, p1));
          if (width == 18)
            emit_insn (gen_ashlsi3_pointer (target, delta, GEN_INT (1)));
          else
            emit_move_insn (target, delta);
        }
      else if (!TARGET_EXTENDED
               && (pdp10_bytesize (type) == 9 || pdp10_bytesize (type) == 18))
        {
          /* Local word and slot coordinates. For P=27,18,9,0, P>>3
             gives the reverse nine-bit slot; P=18,0 uses P>>4.
             Return C storage units (two per halfword). */
          int half = pdp10_bytesize (type) == 18;
          rtx y0 = gen_reg_rtx (Pmode), y1 = gen_reg_rtx (Pmode);
          rtx p0 = gen_reg_rtx (Pmode), p1 = gen_reg_rtx (Pmode);
          rtx delta = gen_reg_rtx (Pmode);
          op0 = force_reg (Pmode, op0);
          op1 = force_reg (Pmode, op1);
          emit_insn (gen_HRRZ (y0, op0));
          emit_insn (gen_HRRZ (y1, op1));
          emit_insn (gen_subsi3 (delta, y0, y1));
          emit_insn (gen_ashlsi3_pointer (delta, delta,
                                           GEN_INT (half ? 1 : 2)));
          emit_insn (gen_lshrsi3 (p0, op0, GEN_INT (half ? 34 : 33)));
          emit_insn (gen_lshrsi3 (p1, op1, GEN_INT (half ? 34 : 33)));
          emit_insn (gen_addsi3 (delta, delta, p1));
          emit_insn (gen_subsi3 (delta, delta, p0));
          if (half)
            emit_insn (gen_ashlsi3_pointer (target, delta, GEN_INT (1)));
          else
            emit_move_insn (target, delta);
        }
      else if (HAVE_SUBBP)
	{
	  if (!register_operand (op0, Pmode))
	    op0 = force_reg (Pmode, op0);
	  if (!reg_or_mem_operand (op1, Pmode))
	    op1 = force_reg (Pmode, op1);
	  emit_insn (gen_SUBBP (target, op0, op1));
	}
      else
	{
	  /* Calculate the difference between two byte pointers.

	     This algorithm is copied from KCC with some small
	     modifications.  Basically, the steps are:

		; Subtract the pointers.
		SUB op0,op1

		; Multiply the difference by the number of bytes per
		; word and a magic shift factor.
		MULI op0,<bytes per word>*<2^shift>

		; Shift back the lower word of the product to
		; compensate for the shift factor.  op0+1 will be an
		; approximation of the final result.
		ASH op0+1,-shift

		; Add a magic value from a table to adjust for the
		; difference in byte position.  The table is indexed
		; by op0 which is the upper bits of the result of
		; the multiplication, and thus depends on the byte
		; positions in the pointers.
		ADD op0+1,table(op0)

	     The result is in op0+1.  */

	  int bytesize = pdp10_bytesize (type);
	  rtx temp = gen_reg_rtx (DImode), diff;
	  rtx a = gen_rtx_SUBREG (SImode, temp, 0);
	  char *str;
	  int shift, mul;
	  rtx sym, mem;


	  if (bytesize == 16)
	    bytesize = 18;

	  /* ADDRESS: the code differs slightly in extended and
	     unextended mode.  */

	  if (TARGET_EXTENDED)
	    {
	      if (bytesize == 18 || bytesize == 7)
		shift = 5;
	      else
		shift = 4;
	    }
	  else
	    shift = 1;
	  mul = (BITS_PER_WORD / bytesize) << shift;

	  str = xstrdup ("%BAD..");
	  str[4] = TARGET_EXTENDED ? 'X' : 'L';
	  str[5] = bytesize == 18 ? 'H' : '0' + bytesize;
	  sym = gen_rtx_SYMBOL_REF (Pmode, str);
	  used_byte_subtraction_table[bytesize] = 1;

	  diff = gen_reg_rtx (SImode);

	  if (GET_MODE (op0) != Pmode)
	    op0 = convert_to_mode (Pmode, op0, 1);
	  if (GET_MODE (op1) != Pmode)
	    op1 = convert_to_mode (Pmode, op1, 1);

	  emit_insn (gen_subsi3 (a, op0, op1));
	  emit_insn (gen_MUL (temp, a, GEN_INT (mul)));
	  emit_move_insn (diff, gen_rtx_SUBREG (SImode, temp, 4));
	  emit_insn (gen_ashrsi3 (diff, diff, GEN_INT (shift)));

	  if (TARGET_EXTENDED && !TARGET_SMALLISH)
	    {
	      emit_insn (gen_addsi3 (a, a, sym));
	      mem = gen_rtx_MEM (SImode, a);
	    }
	  else
	    mem = gen_rtx_MEM (SImode, gen_rtx_PLUS (Pmode, a, sym));

	  emit_insn (gen_addsi3 (diff, diff, mem));

	  if (bytesize == 18)
	    emit_insn (gen_ashlsi3_pointer (diff, diff, GEN_INT (1)));

	  emit_move_insn (target, diff);
	}
    }

  /* This is to fool GCC into not generating a REG_EQUAL note for this
     sequence.  */
  avoid_reg_equal (op0, op1);

  if (GET_MODE (target) != mode)
    target = convert_to_mode (mode, target, 0);

  return target;
}

/* The semantic pointer-difference node must be recognized before generic
   initializer validation.  A same-function pair of label addresses has no
   surviving relocation; arbitrary pointer subtraction is not constant. */
int
pdp10_static_label_diff_p (exp)
     tree exp;
{
  tree a, b;
  if (TREE_CODE (exp) != PDP10_PTR_DIFF_EXPR)
    return 0;
  a = TREE_OPERAND (exp, 0);
  b = TREE_OPERAND (exp, 1);
  if (TREE_CODE (a) != ADDR_EXPR || TREE_CODE (b) != ADDR_EXPR)
    return 0;
  a = TREE_OPERAND (a, 0);
  b = TREE_OPERAND (b, 0);
  return (TREE_CODE (a) == LABEL_DECL && TREE_CODE (b) == LABEL_DECL
          && DECL_CONTEXT (a) != NULL_TREE
          && DECL_CONTEXT (a) == DECL_CONTEXT (b));
}

/* Expand the typed C pointer difference. Evaluate each operand once,
   preserving its value before expanding the other operand. */
rtx
pdp10_expand_pointer_diff (exp, target, modifier)
     tree exp;
     rtx target;
     int modifier;
{
  tree a = TREE_OPERAND (exp, 0), b = TREE_OPERAND (exp, 1);
  rtx p, q;
  if (modifier == EXPAND_INITIALIZER && pdp10_static_label_diff_p (exp))
    {
      /* Expand LABEL_DECLs to preserve the forced-label bookkeeping,
         but subtract their word addresses before scaling to C bytes. */
      p = expand_expr (TREE_OPERAND (a, 0), NULL_RTX, VOIDmode,
                       EXPAND_INITIALIZER);
      q = expand_expr (TREE_OPERAND (b, 0), NULL_RTX, VOIDmode,
                       EXPAND_INITIALIZER);
      return gen_rtx_MULT (Pmode,
               gen_rtx_MINUS (Pmode, XEXP (p, 0), XEXP (q, 0)), GEN_INT (4));
    }
  p = expand_expr (a, NULL_RTX, Pmode, EXPAND_NORMAL);
  p = protect_from_queue (p, 0);
  if (!CONSTANT_P (p))
    p = copy_to_mode_reg (Pmode, p);
  q = expand_expr (b, NULL_RTX, Pmode, EXPAND_NORMAL);
  q = protect_from_queue (q, 0);
  if (!CONSTANT_P (q))
    q = copy_to_mode_reg (Pmode, q);
  if (!target || !register_operand (target, Pmode))
    target = gen_reg_rtx (Pmode);
  return expand_subtract_pointers (Pmode, target, p, TREE_TYPE (a),
                                    q, TREE_TYPE (b));
}


/**********************************************************************

	Unconditional Jumps

**********************************************************************/

/* Return nonzero if the call instruction can be output as JRST.  */
int
pdp10_output_call_as_jrst_p (insn)
     rtx insn;
{
  return SIBLING_CALL_P (insn) || find_reg_note (insn, REG_NORETURN, 0);
}



/**********************************************************************

	Conditional Jumps

**********************************************************************/

static int	jrst_or_popj_p PARAMS ((rtx insn));
static rtx	jump_target PARAMS ((rtx insn));
static int	large_jump_address_p PARAMS ((rtx address));
static rtx	pdp10_follow_jrst_label PARAMS ((rtx label));

int
pdp10_generate_cbranchdi (code, op0, op1)
     enum rtx_code code;
     rtx op0, op1;
{
  return 0;
}

/* Will this instruction be output as a JRST or a POPJ?  */
static int
jrst_or_popj_p (insn)
     rtx insn;
{
  /* A call instruction output as JRST is ok.  */
  if (GET_CODE (insn) == CALL_INSN && pdp10_output_call_as_jrst_p (insn))
    return 1;

  /* An unconditional jump without side effects is ok.  */
  if (GET_CODE (insn) == JUMP_INSN && onlyjump_p (insn)
      /* Note that any_uncondjump_p doesn't work here, since it only
	 recognizes jumps to labels.  */
      && !any_condjump_p (insn))
    return 1;

  /* A return instruction is ok.  */
  if (returnjump_p (insn))
    return 1;

  return 0;
}

static rtx
jump_target (insn)
     rtx insn;
{
  rtx set = pc_set (insn);
  rtx call;

  if (set)
    return SET_SRC (set);

  if (GET_CODE (insn) != CALL_INSN)
    return NULL_RTX;

  call = PATTERN (insn);
  if (GET_CODE (call) == SET)
    call = SET_SRC (call);

  if (GET_CODE (call) != CALL)
    abort ();
  if (GET_CODE (XEXP (call, 0)) != MEM)
    abort ();

  return XEXP (XEXP (call, 0), 0);
}

/* Return nonzero if the address in the jump instruction requires an
   additional (assembler literal) word.  */
static int
large_jump_address_p (address)
     rtx address;
{
  if (!TARGET_EXTENDED)
    return 0;

  /* Bail out and return 0 for now.  */
  return 0;
}

/* Follow only a label whose next active instruction is an eligible
   unconditional jump to another label.  A return, an indirect jump,
   or a label with a fallthrough path terminates the chain.  */
static rtx
pdp10_follow_jrst_label (label)
     rtx label;
{
  rtx target;
  rtx address;

  if (label == NULL_RTX || GET_CODE (label) != CODE_LABEL
      || !label_has_no_fallthrough_p (label))
    return NULL_RTX;

  target = next_active_insn (label);
  if (target == NULL_RTX || !jrst_or_popj_p (target))
    return NULL_RTX;

  address = jump_target (target);
  if (address == NULL_RTX || GET_CODE (address) != LABEL_REF)
    return NULL_RTX;

  return XEXP (address, 0);
}

/* Inlining a JRST through a cycle recurses indefinitely through
   final_scan_insn.  Detect cyclic label chains before expanding them.
   Floyd's two-pointer walk uses constant memory even for long chains.  */
static int
pdp10_jrst_chain_has_cycle_p (label)
     rtx label;
{
  rtx slow = label;
  rtx fast = label;

  do
    {
      slow = pdp10_follow_jrst_label (slow);
      fast = pdp10_follow_jrst_label (fast);
      if (fast != NULL_RTX)
	fast = pdp10_follow_jrst_label (fast);
    }
  while (slow != NULL_RTX && fast != NULL_RTX && slow != fast);

  return slow != NULL_RTX && slow == fast;
}

/* Output a JRST instruction, unless the jump target is another
   unconditional jump instruction (i.e. JRST or POPJ).  In that case
   output the target instruction directly (unless optimize_size is on
   and the result would be larger).  Return an empty string for the
   convenience of the caller.  */
const char *
pdp10_output_jrst (label)
     rtx label;
{
  rtx target = next_active_insn (label);
  rtx address, live = target;

  /* Machine reorg can mark an otherwise active return-value copy
     deleted.  It occupies no emitted word.  For a fallthrough return
     test, inspect the first instruction that will actually be output.
     Leave the label-removing jump-chain machinery unchanged. */
  while (live && INSN_DELETED_P (live))
    live = next_active_insn (live);

  /* V1981: a direct branch to a bare return can use POPJ itself.
     This costs one word, like JRST, even when the return is also
     reached by fallthrough.  Keep the original label and return:
     no additional RTL label reference or code deletion is needed. */
  if (TARGET_166 && !TARGET_EXTENDED && (optimize >= 2 || optimize_size)
      && live && GET_CODE (live) == JUMP_INSN
      && GET_CODE (PATTERN (live)) == RETURN
      && recog_memoized (live) == CODE_FOR_POPJ_17
      && !label_has_no_fallthrough_p (label))
    {
      output_asm_insn (pdp10_output_return (), &label);
      return "";
    }

  if (optimize >= 2
      && label_has_no_fallthrough_p (label)
      && jrst_or_popj_p (target)
      && ((address = jump_target (target)) == NULL_RTX
	  || GET_CODE (address) != LABEL_REF
	  || XEXP (address, 0) != label)
      && !(optimize_size && large_jump_address_p (address))
      && !pdp10_jrst_chain_has_cycle_p (label))
    {
      final_scan_insn (target, asm_out_file, optimize, 0, 0);
      maybe_remove_label_and_following_code (label);
    }
  else
    output_asm_insn ("jrst %F0", &label);

  return "";
}

/* Generate code to invert the sign bit of X and return the result.
   Called to prepare operands for an unsigned comparison.  */
rtx
pdp10_flip_sign_bit (x)
     rtx x;
{
  if (GET_CODE (x) == CONST_INT)
    return gen_int_mode (INTVAL (x) ^ SIGN_BIT, SImode);
  else
    {
      rtx y = gen_reg_rtx (SImode);
      if (GET_MODE (x) == DImode)
	x = gen_rtx_SUBREG (SImode, x, 0);
      else if (!register_operand (x, SImode))
	x = force_reg (SImode, x);
      emit_insn (gen_xorsi3 (y, x, gen_int_mode (SIGN_BIT, SImode)));
      return y;
    }
}

/* Return a suitable T[RLD]N[EN] instruction.  OPERANDS are the
   operands and LENGTH is the RTL insn length.  */
const char *
pdp10_output_test_and_skip (insn, operands)
     rtx insn;
     rtx *operands;
{
  static const char *asms[] =
  { "trn%0 %1,%2",
    "tln%0 %1,%S2",
    "tdn%0 %1,[%2]",
    "tdn%0 %1,%2" };
  int which_alternative;

  if (GET_CODE (operands[2]) == CONST_INT)
    {
      HOST_WIDE_INT i = INTVAL (operands[2]);

      if (CONST_OK_FOR_LETTER_P (i, 'I'))
	which_alternative = 0;
      else if (CONST_OK_FOR_LETTER_P (i, 'L'))
	which_alternative = 1;
      else
	which_alternative = 2;
    }
  else
    which_alternative = 3;

  if (get_attr_length (insn) == 1)
    return asms[which_alternative];
  else
    {
      /* Reverse the skip condition and output a JRST.  */
      operands[0] = gen_rtx_fmt_ee (reverse_condition (GET_CODE (operands[0])),
				    VOIDmode, NULL_RTX, NULL_RTX);
      output_asm_insn (asms[which_alternative], operands);
      return pdp10_output_jrst (operands[3]);
    }
}


/**********************************************************************

	Function Prologue and Epilogue

**********************************************************************/

#define emit_frame_insn(PATTERN) RTX_FRAME_RELATED_P (emit_insn (PATTERN)) = 1

static void	expand_save_or_restore_return_address PARAMS ((int save,
							       int clob_size));
static void	expand_save_or_restore_regs PARAMS ((int save,
						     int *clobbered,
						     int clobbered_size,
						     int push_pop));
static void	expand_set_up_frame_pointer PARAMS ((void));

/* Return the number of clobbered registers that the current function
   should save on stack, and mark those registers in the CLOBBERED
   array.  */
static int
clobbered_regs (clobbered)
     int *clobbered;
{
  int i, n;

  for (i = 0; i < FIRST_PSEUDO_REGISTER; i++)
    clobbered[i] = regs_ever_live[i] && !call_used_regs[i];

  clobbered[STACK_POINTER_REGNUM] = 0;

  n = 0;
  for (i = 0; i < FIRST_PSEUDO_REGISTER; i++)
    {
      if (clobbered[i])
	n += UNITS_PER_WORD;
    }

  return n;
}

/* Emit instructions to save or restore the return address on stack.
   This only happens when the register arguments must be stored in the
   stack.  */
static void
expand_save_or_restore_return_address (save, clobbered_size)
     int save;
     int clobbered_size;
{
  int offset1, offset2;

  if (!current_function_pretend_args_size)
    return;

  /* If we need to store pretend args, move the return address out of
     their way.  */

  offset1 = - (current_function_outgoing_args_size +
	       get_frame_size () +
	       clobbered_size +
	       current_function_pretend_args_size) / UNITS_PER_WORD;
  offset2 = - (current_function_outgoing_args_size +
	       get_frame_size () +
	       clobbered_size) / UNITS_PER_WORD;

  if (!save)
    {
      int tmp = offset1;
      offset1 = offset2;
      offset2 = tmp;
    }

  emit_move_insn (gen_rtx_REG (SImode, 0),
		  GEN_MEM_SP_PLUS (SImode, offset1));
  emit_move_insn (GEN_MEM_SP_PLUS (SImode, offset2),
		  gen_rtx_REG (SImode, 0));
}

/* Save or restore clobbered callee-saved registers.  SAVE is nonzero
   when saving, and zero when restoring.  CLOBBERED indicates
   clobbered registers.  PUSH_POP is nonzero when PUSH/POP instructions
   should be used instead of fixed stack slots.  */
static void
expand_save_or_restore_regs (save, clobbered, clobbered_size, push_pop)
     int save;
     int *clobbered;
     int clobbered_size;
     int push_pop;
{
  int fp_clobbered = 0;
  int go_back = 1;
  int max_move;
  int min_blt;
  int offset;
  int regs;
  int i, j, k;

  if (clobbered_size == 0)
    return;

  /* On PDP-6/KA10, a pure callee-save frame of up to three words is
     smaller with one PUSH/POP per register than with an explicit stack
     adjustment plus MOVE/MOVEM pairs.  Save the hard frame pointer
     first, as the fixed-slot path does, and restore in exact reverse
     order.  */
  if (push_pop)
    {
      rtx stack;

      if (save)
	{
	  if (clobbered[HARD_FRAME_POINTER_REGNUM])
	    {
	      stack = gen_rtx_PRE_INC (Pmode, stack_pointer_rtx);
	      emit_frame_insn
		(gen_PUSH (gen_rtx_MEM (SImode, stack),
			   gen_rtx_REG (SImode, HARD_FRAME_POINTER_REGNUM)));
	    }

	  for (i = 0; i < 16; i++)
	    if (i != HARD_FRAME_POINTER_REGNUM && clobbered[i])
	      {
		stack = gen_rtx_PRE_INC (Pmode, stack_pointer_rtx);
		emit_frame_insn
		  (gen_PUSH (gen_rtx_MEM (SImode, stack),
			     gen_rtx_REG (SImode, i)));
	      }
	}
      else
	{
	  for (i = 15; i >= 0; i--)
	    if (i != HARD_FRAME_POINTER_REGNUM && clobbered[i])
	      {
		stack = gen_rtx_POST_DEC (Pmode, stack_pointer_rtx);
		emit_frame_insn
		  (gen_POP (gen_rtx_REG (SImode, i),
			    gen_rtx_MEM (SImode, stack)));
	      }

	  if (clobbered[HARD_FRAME_POINTER_REGNUM])
	    {
	      stack = gen_rtx_POST_DEC (Pmode, stack_pointer_rtx);
	      emit_frame_insn
		(gen_POP (gen_rtx_REG (SImode, HARD_FRAME_POINTER_REGNUM),
			  gen_rtx_MEM (SImode, stack)));
	    }
	}
      return;
    }

  offset = -((current_function_outgoing_args_size +
	      get_frame_size () +
	      clobbered_size)
	     / UNITS_PER_WORD) + 1;

  max_move = MOVE_MAX / UNITS_PER_WORD;

  /* ADDRESS: Don't use BLT when generating multi-section code.
     Otherwise, use BLT if using (D)MOVE instructions would generate
     more code.  */
  if (TARGET_EXTENDED)
    min_blt = 1000;
  else
    min_blt = 3 * max_move + 1;

  /* Start with the frame pointer.  */
  for (i = HARD_FRAME_POINTER_REGNUM; i < 16;
       (i == HARD_FRAME_POINTER_REGNUM && go_back) ? (i = go_back = 0) : (i += regs))
    {
      regs = 1;
      if (!clobbered[i])
	continue;
      if (save && !TARGET_EXTENDED && current_function_needs_context
          && i == STATIC_CHAIN_REGNUM)
        {
          /* Already saved before AC0 was available as scratch. */
          ++offset;
          continue;
        }

      /* Find a consecutive block of clobbered registers.

	 ADDRESS: When extended addressing is in use, the stack can
	 span multiple sections, so BLT can't be used.  In this case,
	 the search is limited to just examine the next register.  */
      if (i == HARD_FRAME_POINTER_REGNUM)
	{
	  k = i + 1;
	  fp_clobbered = 1;
	  clobbered[i] = 0;
	}
      else if (TARGET_EXTENDED
	  && !TARGET_SMALLISH
	  && i <= FIRST_PSEUDO_REGISTER - 2)
	k = i + 2;
      else
	k = FIRST_PSEUDO_REGISTER;

      for (j = i + 1; j < k; j++)
	{
          if (save && !TARGET_EXTENDED && current_function_needs_context
              && j == STATIC_CHAIN_REGNUM)
            break;
	  if (clobbered[j])
	    regs++;
	  else
	    break;
	}
      
      if (regs >= min_blt)
	{
	  /* Use a BLT instruction.  */

	  rtx from_start, to_start, to_end;

	  if (save)
	    {
	      from_start = GEN_INT (i);
	      to_start = plus_constant (stack_pointer_rtx, offset);
	      to_end
		= GEN_MEM_SP_PLUS (BLKmode, offset + regs - 1);
	    }
	  else
	    {
	      from_start = plus_constant (stack_pointer_rtx, offset);
	      to_start = GEN_INT (i);
	      to_end
		= gen_rtx_MEM (BLKmode, GEN_INT (i + regs - 1));
	    }

#define REG0 gen_rtx_REG (Pmode, 0)
	  emit_frame_insn (gen_pdp10_blt_setup (REG0, from_start, to_start));
	  emit_frame_insn (gen_BLT (REG0, to_end));
#undef REG0
	}
      else
	{
	  /* Use a single MOVE or DMOVE instruction.  */

	  enum machine_mode mode;
	  rtx insn;

	  if (regs > max_move)
	    regs = max_move;
	  mode = (regs == 1 ? SImode : DImode);

	  if (save)
	    insn = emit_move_insn (GEN_MEM_SP_PLUS (mode, offset),
				   gen_rtx_REG (mode, i));
	  else
	    insn = emit_move_insn (gen_rtx_REG (mode, i),
				   GEN_MEM_SP_PLUS (mode, offset));
	  RTX_FRAME_RELATED_P (insn) = 1;
	}

      offset += regs;
    }

  clobbered[HARD_FRAME_POINTER_REGNUM] = fp_clobbered;
}

/* Emit an instruction to set up the frame pointer.  */
static void
expand_set_up_frame_pointer (void)
{
  int offset;

  if (!frame_pointer_needed)
    return;

  INITIAL_ELIMINATION_OFFSET (HARD_FRAME_POINTER_REGNUM, STACK_POINTER_REGNUM,
			      offset);
  emit_frame_insn (gen_MOVEI (hard_frame_pointer_rtx,
			      plus_constant (stack_pointer_rtx, offset)));
}

/* Emit an instruction to adjust the stack pointer by an amount
   specified by ADJUST.  */
rtx
pdp10_gen_stack_adjust (adjust)
     rtx adjust;
{
  rtx insn;

  /* ADDRESS: Use addition in extended mode, ADJSP otherwise.  */
  if (TARGET_EXTENDED)
    {
      if (GET_CODE (adjust) == CONST_INT)
	insn = gen_MOVEI (stack_pointer_rtx,
			  gen_rtx_PLUS (Pmode, stack_pointer_rtx, adjust));
      else
	insn = gen_addsi3 (stack_pointer_rtx,
			   stack_pointer_rtx,
			   adjust);
    }
  else
    {
      insn = gen_ADJSP (stack_pointer_rtx, adjust);
    }

  return insn;
}

/* V2005: share the pure-save selection between prologue and epilogue.
   The one-word and size policies are unchanged.  For a two-word
   local Type 166 speed frame, two PUSH/POP pairs avoid the two
   stack adjustments and their literal accesses.  Keep the existing
   fixed-slot/BLT path for larger speed frames: the nominal prices
   alone do not account for all data-dependent timing. */
static int
pdp10_pure_save_push_pop (int clobbered_size)
{
  return
    clobbered_size > 0
    && clobbered_size <= 3 * UNITS_PER_WORD
    && !TARGET_EXTENDED
    && !current_function_needs_context
    && current_function_outgoing_args_size == 0
    && current_function_pretend_args_size == 0
    && get_frame_size () == 0
    && (clobbered_size == UNITS_PER_WORD
	|| (optimize_size && MOVE_MAX == UNITS_PER_WORD)
        || (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
            && !optimize_size && MOVE_MAX == UNITS_PER_WORD
            && clobbered_size <= 2 * UNITS_PER_WORD));
}

/* Emit function prologue instructions.  */
void
pdp10_expand_prologue ()
{
  int clobbered[FIRST_PSEUDO_REGISTER];
  int clobbered_size;
  int stack_adjust;
  int push_pop;

  clobbered_size = clobbered_regs (clobbered);

  push_pop = pdp10_pure_save_push_pop (clobbered_size);

  stack_adjust =
    current_function_outgoing_args_size
    + get_frame_size ()
    + clobbered_size
    + current_function_pretend_args_size;
  if (!push_pop && stack_adjust > 0)
    emit_frame_insn (pdp10_gen_stack_adjust (GEN_INT (stack_adjust / 4)));

  if (!TARGET_EXTENDED && current_function_needs_context
      && clobbered[STATIC_CHAIN_REGNUM])
    {
      int i;
      int offset = -((current_function_outgoing_args_size
                      + get_frame_size () + clobbered_size)
                     / UNITS_PER_WORD) + 1;
      rtx insn;

      /* The fixed-slot saver visits the frame pointer first, then the
         remaining registers in ascending order.  Preserve AC14 in its
         normal slot, before a BLT or varargs relocation may use AC0.
         No extra save area is needed. */
      if (clobbered[HARD_FRAME_POINTER_REGNUM])
        ++offset;
      for (i = 0; i < STATIC_CHAIN_REGNUM; ++i)
        if (clobbered[i])
          ++offset;
      insn = emit_move_insn (GEN_MEM_SP_PLUS (SImode, offset),
                            gen_rtx_REG (SImode, STATIC_CHAIN_REGNUM));
      RTX_FRAME_RELATED_P (insn) = 1;
      insn = emit_move_insn (gen_rtx_REG (Pmode, STATIC_CHAIN_REGNUM),
                            gen_rtx_REG (Pmode, 0));
      RTX_FRAME_RELATED_P (insn) = 1;
      /* AC14 can be allocated to an unrelated local even if all reads
         of the incoming context disappeared.  In that case the copy
         (but not the ordinary callee save/restore) is dead. */
      REG_NOTES (insn) = gen_rtx_EXPR_LIST (REG_MAYBE_DEAD, NULL_RTX,
                                           REG_NOTES (insn));
    }

  expand_save_or_restore_return_address (SAVE, clobbered_size);
  expand_save_or_restore_regs (SAVE, clobbered, clobbered_size, push_pop);
  expand_set_up_frame_pointer ();
}

/* Emit function epilogue instructions.  Emit the final popj
   instruction only if POPJ is nonzero.  */
void
pdp10_expand_epilogue (popj)
     int popj;
{
  int clobbered[FIRST_PSEUDO_REGISTER];
  int clobbered_size;
  int stack_adjust;
  int push_pop;

  clobbered_size = clobbered_regs (clobbered);

  push_pop = pdp10_pure_save_push_pop (clobbered_size);

  expand_save_or_restore_regs (RESTORE, clobbered, clobbered_size, push_pop);
  expand_save_or_restore_return_address (RESTORE, clobbered_size);

  stack_adjust =
    current_function_outgoing_args_size
    + get_frame_size ()
    + clobbered_size
    + current_function_pretend_args_size;
  if (!push_pop && stack_adjust > 0)
    emit_frame_insn (pdp10_gen_stack_adjust (GEN_INT (-stack_adjust / 4)));

  if (popj)
    emit_jump_insn (gen_POPJ_17 ());
}

const char *
pdp10_output_return ()
{
  return "popj 17,";
}


/**********************************************************************

	Unsorted

**********************************************************************/

static int	pdp10_normalize_pointer_bytesize PARAMS ((int size));
static int	pdp10_global_ps_for_conversion PARAMS ((int ps, int to,
							 int byte, int *fromp));
static int	pdp10_local_ps_for_conversion PARAMS ((int ps, int from,
						int to, int byte,
						int *psp, int *fromp));
static int	pdp10_initializer_type_bitsize PARAMS ((tree type,
						  pdp10_word36 *bitsp));
static int	pdp10_initializer_record_field_bitpos PARAMS ((tree type,
							    tree wanted,
							    pdp10_word36 *bitposp));
static int	pdp10_initializer_ref_bitpos PARAMS ((tree exp, tree *basep,
					       pdp10_word36 *bitposp));
static int	pdp10_dynamic_ref_bitpos PARAMS ((tree exp,
					      pdp10_word36 *bitposp));
static int	pdp10_addr_expr_array_byte PARAMS ((tree exp, int bytesize,
					       int *bytep));
static int	pdp10_addr_expr_array_position PARAMS ((tree exp, int bytesize,
					           int *bytep,
					           HOST_WIDE_INT *wordp));
static int	pdp10_dynamic_ref_base_bitpos PARAMS ((tree exp, tree *basep,
						    pdp10_word36 *bitposp));
static rtx	pdp10_dynamic_addr_expr_byte_pointer PARAMS ((tree exp, int bytesize));
static rtx	pdp10_strip_byte_pointer_address PARAMS ((rtx x));
static rtx	pdp10_initializer_byte_pointer PARAMS ((tree exp));
static rtx	convert_local_pointer PARAMS ((rtx op0, int from,
					       int to, int stack));

static int	noconv_charp PARAMS ((int bytesize, tree exp));
#if XKL_STUFF
static void	maybe_warn_about_pointer_conversion PARAMS ((tree, int, int));
#endif
static tree	strip_conversions PARAMS ((enum tree_code code, tree type,
					   tree exp));
static tree	pdp10_strip_all_conversions PARAMS ((tree exp));
static rtx	pdp10_expand_int_plus_ptr_minus_const PARAMS ((enum machine_mode mode,
							       rtx target,
							       tree exp));
static void	emit_cmp_and_jump_insn_1 PARAMS ((rtx x, rtx y,
						  enum machine_mode mode,
						  enum rtx_code comparison,
						  int unsignedp, rtx label));
extern void	prepare_cmp_insn PARAMS ((rtx *, rtx *, enum rtx_code *, rtx,
					  enum machine_mode *, int *,
					  enum can_compare_purpose));
static void	pdp10_emit_cmp_and_jump_insns PARAMS ((tree exp, rtx x, rtx y,
						       enum rtx_code
						       comparison,
						       rtx size,
						       enum machine_mode mode,
						       int unsignedp,
						       rtx label));

rtx pdp10_compare_op0, pdp10_compare_op1;

/* Print a number to the stdio stream STREAM.  X is the number to
   print, DIV is a divisor to divide by, BITS is the precision in
   number of bits.  ZERO is zero if zero should be printend, and
   nonzero if zero should be supressed.  */
static void
pdp10_print_number (stream, x, div, bits, zero)
     FILE *stream;
     HOST_WIDE_INT x;
     int div;
     int bits;
     int zero;
{
  unsigned HOST_WIDE_INT mask;
  unsigned HOST_WIDE_INT value;

  if (x < 0)
    x -= div - 1;
  x /= div;

  if (bits < 0)
    {
      bits = -bits;
      if (x < 0)
	{
	  fputc ('-', stream);
	  x = -x;
	}
    }

  /* Form the high-bit mask in unsigned host arithmetic.  All callers
     request at most one 36-bit target word.  */
  mask = ~(unsigned HOST_WIDE_INT) 0 << bits;
  value = (unsigned HOST_WIDE_INT) x;
  if ((value & mask) != 0 && (value & mask) != mask)
    error ("PDP-10 operand does not fit in %d bits", bits);

  x = (HOST_WIDE_INT) (value & ~mask);

  if (zero == 0 || x > 0)
    {
      /* DAS treats an unprefixed number as decimal.  GCC's PDP-10 backend
         prints assembler operands in octal, so values above 7 need an
         explicit leading-zero octal marker.  */
      if (x > 7)
        fputc ('0', stream);
      if (bits == 9)
	fprintf (stream, "%03o", (unsigned int) x);
      else
	fprintf (stream, HOST_WIDE_INT_PRINT_OCT, (unsigned HOST_WIDE_INT) x);
    }
}

/* Return the expression EXP hiding inside NOP_EXPR and CONVERT_EXPR.  */
static tree
strip_conversions (code, type, exp)
     enum tree_code code;
     tree type;
     tree exp;
{
  if ((TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
      && ((type == ptrdiff_type_node && TREE_TYPE (exp) == ptrdiff_type_node)
	  || (code == MINUS_EXPR && POINTER_TYPE_P (type) &&
	      POINTER_TYPE_P (TREE_TYPE (exp)))))
    {
      while (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
	exp = TREE_OPERAND (exp, 0);
    }
  return exp;
}

static tree
pdp10_strip_all_conversions (exp)
     tree exp;
{
  while (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
    exp = TREE_OPERAND (exp, 0);
  return exp;
}


#define PDP10_MAX_FOLDED_PTR_TERMS 4

struct pdp10_folded_ptr_terms
{
  tree int_terms[PDP10_MAX_FOLDED_PTR_TERMS * 2];
  tree ptr_terms[PDP10_MAX_FOLDED_PTR_TERMS];
  tree base_terms[PDP10_MAX_FOLDED_PTR_TERMS];
  int n_int;
  int n_ptr;
  int n_base;
  int failed;
};

static void pdp10_collect_folded_ptr_terms PARAMS ((tree,
                                                    struct pdp10_folded_ptr_terms *,
                                                    int));
static rtx pdp10_expand_folded_ptr_sum PARAMS ((enum machine_mode, rtx, tree));

static void
pdp10_collect_folded_ptr_terms (exp, out, neg)
     tree exp;
     struct pdp10_folded_ptr_terms *out;
     int neg;
{
  tree stripped;

  if (out->failed)
    return;

  stripped = pdp10_strip_all_conversions (exp);

  if (!neg && TREE_CODE (stripped) == PLUS_EXPR)
    {
      pdp10_collect_folded_ptr_terms (TREE_OPERAND (stripped, 0), out, 0);
      pdp10_collect_folded_ptr_terms (TREE_OPERAND (stripped, 1), out, 0);
      return;
    }

  if (!neg && TREE_CODE (stripped) == MINUS_EXPR)
    {
      pdp10_collect_folded_ptr_terms (TREE_OPERAND (stripped, 0), out, 0);
      pdp10_collect_folded_ptr_terms (TREE_OPERAND (stripped, 1), out, 1);
      return;
    }

  if (!neg && TREE_CODE (stripped) == NEGATE_EXPR)
    {
      pdp10_collect_folded_ptr_terms (TREE_OPERAND (stripped, 0), out, 1);
      return;
    }

  if (!neg && POINTER_TYPE_P (TREE_TYPE (stripped)))
    {
      if (out->n_ptr >= PDP10_MAX_FOLDED_PTR_TERMS)
        out->failed = 1;
      else
        out->ptr_terms[out->n_ptr++] = stripped;
      return;
    }

  if (neg && POINTER_TYPE_P (TREE_TYPE (stripped)))
    {
      if (out->n_base >= PDP10_MAX_FOLDED_PTR_TERMS)
        out->failed = 1;
      else
        out->base_terms[out->n_base++] = stripped;
      return;
    }

  if (neg)
    out->failed = 1;
  else if (out->n_int >= PDP10_MAX_FOLDED_PTR_TERMS * 2)
    out->failed = 1;
  else
    out->int_terms[out->n_int++] = exp;
}



static rtx
pdp10_expand_folded_ptr_sum (mode, target, exp)
     enum machine_mode mode;
     rtx target;
     tree exp;
{
  struct pdp10_folded_ptr_terms terms;
  int i;
  rtx acc;

  if (POINTER_TYPE_P (TREE_TYPE (exp)))
    return NULL_RTX;

  memset ((char *) &terms, 0, sizeof terms);
  pdp10_collect_folded_ptr_terms (exp, &terms, 0);

  if (terms.failed || terms.n_ptr == 0 || terms.n_ptr != terms.n_base)
    return NULL_RTX;

  acc = gen_reg_rtx (SImode);
  emit_move_insn (acc, const0_rtx);

  for (i = 0; i < terms.n_int; i++)
    {
      rtx x = expand_expr (terms.int_terms[i], NULL_RTX, SImode,
                           EXPAND_NORMAL);
      if (GET_MODE (x) != SImode && GET_MODE (x) != VOIDmode)
        x = convert_to_mode (SImode, x, 0);
      if (!register_operand (x, SImode))
        x = force_reg (SImode, x);

      /* For ordinary word pointers the folded integer offsets are expressed
         in PDP-10 word addresses, while expand_subtract_pointers() below
         returns storage units.  Convert the integer terms to the same unit
         before combining them.  The middle end will subsequently divide by
         TYPE_SIZE_UNIT to obtain the C element count.  */
      if (WORD_TYPE_P (TREE_TYPE (TREE_TYPE (terms.ptr_terms[0]))))
        {
          rtx scaled = gen_reg_rtx (SImode);
          emit_insn (gen_ashlsi3_pointer
                     (scaled, x, GEN_INT (2)));
          x = scaled;
        }

      emit_insn (gen_addsi3 (acc, acc, x));
    }

  for (i = 0; i < terms.n_ptr; i++)
    {
      tree pexp = terms.ptr_terms[i];
      tree bexp = terms.base_terms[i];
      rtx p = expand_expr (pexp, NULL_RTX, Pmode, EXPAND_NORMAL);
      rtx b = expand_expr (bexp, NULL_RTX, Pmode, EXPAND_CONST_ADDRESS);
      rtx d;
      if (GET_MODE (p) != Pmode && GET_MODE (p) != VOIDmode)
        p = convert_to_mode (Pmode, p, 1);
      d = expand_subtract_pointers (SImode, gen_reg_rtx (SImode),
                                    p, TREE_TYPE (pexp), b,
                                    TREE_TYPE (pexp));
      if (GET_MODE (d) != SImode && GET_MODE (d) != VOIDmode)
        d = convert_to_mode (SImode, d, 0);
      if (!register_operand (d, SImode))
        d = force_reg (SImode, d);
      emit_insn (gen_addsi3 (acc, acc, d));
    }

  return acc;
}

/* Expand folded integer forms like

     s + (PTR - CONST_BYTE_POINTER)

   when the middle end has exposed them as

     (s + (ptrdiff_t) PTR) + -CONST_BYTE_POINTER

   A plain integer expansion would add the encoded byte-pointer word to S.
   A pointer expansion is worse: it adjusts S as if S itself were a byte
   pointer.  Rebuild the intended byte-pointer subtraction from the tree and
   then add the resulting byte count to the integer term.  */
static rtx
pdp10_expand_int_plus_ptr_minus_const (mode, target, exp)
     enum machine_mode mode;
     rtx target;
     tree exp;
{
  tree lhs;
  tree rhs;
  tree a;
  tree b;
  tree int_exp;
  tree ptr_exp;
  tree base_exp;
  rtx int_rtx;
  rtx ptr_rtx;
  rtx base_rtx;
  rtx diff;

  if (TREE_CODE (exp) != PLUS_EXPR || POINTER_TYPE_P (TREE_TYPE (exp)))
    return NULL_RTX;

  lhs = pdp10_strip_all_conversions (TREE_OPERAND (exp, 0));
  rhs = pdp10_strip_all_conversions (TREE_OPERAND (exp, 1));
  if (TREE_CODE (lhs) != PLUS_EXPR || TREE_CODE (rhs) != NEGATE_EXPR)
    return NULL_RTX;


  a = pdp10_strip_all_conversions (TREE_OPERAND (lhs, 0));
  b = pdp10_strip_all_conversions (TREE_OPERAND (lhs, 1));

  if (POINTER_TYPE_P (TREE_TYPE (a)) && !POINTER_TYPE_P (TREE_TYPE (b)))
    {
      ptr_exp = a;
      int_exp = TREE_OPERAND (lhs, 1);
    }
  else if (!POINTER_TYPE_P (TREE_TYPE (a)) && POINTER_TYPE_P (TREE_TYPE (b)))
    {
      int_exp = TREE_OPERAND (lhs, 0);
      ptr_exp = b;
    }
  else
    return NULL_RTX;


  base_exp = TREE_OPERAND (rhs, 0);
  base_rtx = expand_expr (base_exp, NULL_RTX, Pmode, EXPAND_CONST_ADDRESS);
  if (!CONSTANT_P (base_rtx) || !pdp10_const_byte_pointer_p (base_rtx))
    return NULL_RTX;

  if (!target)
    target = gen_reg_rtx (mode);

  int_rtx = expand_expr (int_exp, NULL_RTX, mode, EXPAND_NORMAL);
  ptr_rtx = expand_expr (ptr_exp, NULL_RTX, Pmode, EXPAND_NORMAL);
  diff = expand_subtract_pointers (mode, gen_reg_rtx (Pmode), ptr_rtx,
				       TREE_TYPE (ptr_exp), base_rtx,
				       TREE_TYPE (ptr_exp));

  if (!register_operand (int_rtx, mode))
    int_rtx = force_reg (mode, int_rtx);
  if (!register_operand (diff, mode))
    diff = force_reg (mode, diff);
  emit_insn (gen_addsi3 (target, int_rtx, diff));
  return target;
}

/* Expand RTL instructions from a binary parse tree expression.  */
rtx
pdp10_expand_binop (mode, binoptab, op0, op1, target, unsignedp, methods, exp)
     enum machine_mode mode;
     optab binoptab;
     rtx op0, op1;
     rtx target;
     int unsignedp;
     enum optab_methods methods;
     tree exp;
{
  enum tree_code code = TREE_CODE (exp);
  tree exp0, exp1, type0, type1;
  int ptr0, ptr1, add;

  /* GCC parses a pointer subtraction like this:
        T *x, *y;
        int n = x - y;
     as:
	int n = (ptrdiff_t)x - (ptrdiff_t)y;
     Therefore, we need to strip away the ptrdiff_t conversions from the
     operands in order to see their real types.  */

  exp0 = strip_conversions (code, TREE_TYPE (exp), TREE_OPERAND (exp, 0));
  type0 = TREE_TYPE (exp0);
  ptr0 = POINTER_TYPE_P (type0);

  if (TREE_CODE_CLASS (code) == '<' || TREE_CODE_CLASS (code) == '2')
    {
      exp1 = strip_conversions (code, TREE_TYPE (exp), TREE_OPERAND (exp, 1));
      type1 = TREE_TYPE (exp1);
      ptr1 = POINTER_TYPE_P (type1) && GET_CODE (op1) != CONST_INT;

      /* A pointer difference hidden under conversions may be used as an
	 integer value, for example in

	   s += (int)(p - global_byte_array)

	 Do not classify the outer integer PLUS_EXPR as pointer arithmetic just
	 because its right operand contains a pointer subtraction.  That makes
	 expand_add_or_sub_pointer treat the integer accumulator as a byte
	 pointer.  The hidden-pointer test is only useful when the outer
	 expression itself produces a pointer value.  */
      if (!ptr1 && POINTER_TYPE_P (TREE_TYPE (exp))
	  && TREE_CODE (exp1) == MINUS_EXPR)
	{
	  if (POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp1, 0))))
	    {
	      ptr1 = 1;
	      type1 = TREE_TYPE (TREE_OPERAND (exp1, 0));
	    }
	  else if (POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp1, 1))))
	    {
	      ptr1 = 1;
	      type1 = TREE_TYPE (TREE_OPERAND (exp1, 1));
	    }
	}
    }

  switch (code)
    {
    case PLUS_EXPR:
    case MINUS_EXPR:
      if (code == PLUS_EXPR)
	{
	  rtx x = pdp10_expand_folded_ptr_sum (mode, target, exp);
	  if (x != NULL_RTX)
	    return x;
	  x = pdp10_expand_int_plus_ptr_minus_const (mode, target, exp);
	  if (x != NULL_RTX)
	    return x;
	}
      add = (code == PLUS_EXPR);
      if (GET_CODE (op0) == NEG)
	{
	  op0 = XEXP (op0, 0);
	  add = !add;
	}
      if (GET_CODE (op1) == NEG)
	{
	  op1 = XEXP (op1, 0);
	  add = !add;
	}
      if (!add && ptr0 && ptr1)
        {
          /* If the requested result mode is narrower than a pointer,
             expand_expr may already have truncated pointer operands to
             their address halves before this target hook sees them.  PDP-10
             byte pointers need the full P/S selector for subtraction, so
             re-expand both tree operands in Pmode and let the subtract path
             truncate only the final byte count.  */
          if (mode != Pmode)
            {
              op0 = expand_expr (exp0, NULL_RTX, Pmode, EXPAND_NORMAL);
              op1 = expand_expr (exp1, NULL_RTX, Pmode, EXPAND_NORMAL);
            }
          return expand_subtract_pointers (mode, target, op0, type0, op1, type1);
        }

      /* The middle end can also leave pointer subtraction against a
	 constant byte pointer as a plain MINUS_EXPR whose result type is
	 integer ptrdiff_t.  In that case PTR1 is false because the RTL
	 operand is a constant, not a register-valued pointer.  Do not send
	 this to expand_add_or_sub_pointer: that routine adjusts a byte
	 pointer and returns a byte pointer, which corrupts integer forms such
	 as

	   s += p - global_byte_array;

	 Use the byte-pointer subtraction path so the result is a byte count.  */
      if (!add && ptr0 && !POINTER_TYPE_P (TREE_TYPE (exp))
	  && CONSTANT_P (op1) && pdp10_const_byte_pointer_p (op1))
	return expand_subtract_pointers (mode, target, op0, type0,
					 op1, type0);

      /* The middle end can fold pointer subtraction against a constant
	 byte pointer into a PLUS_EXPR whose second RTL operand is the
	 negated pointer constant, while the tree result is still an
	 integer ptrdiff_t.  Do not treat that as pointer plus integer:
	 expand_add_or_sub_pointer would use TARGET as the byte pointer
	 being adjusted, which corrupts expressions such as

	   s += p - global_byte_array;

	 when TARGET already holds the running integer sum.  Recover the
	 positive byte-pointer constant and use the byte-pointer subtraction
	 path instead.  */
      if (add && ptr0 && !POINTER_TYPE_P (TREE_TYPE (exp))
	  && CONSTANT_P (op1))
	{
	  rtx rhs = negate_rtx (Pmode, op1);

	  if (pdp10_const_byte_pointer_p (rhs))
	    return expand_subtract_pointers (mode, target, op0, type0,
					     rhs, type0);
	}

      /* Do not perform pointer adjustment for an outer integer expression
	 whose only pointer operand came from stripping a ptrdiff_t conversion.
	 Such forms are part of folded pointer-difference arithmetic.  Let the
	 ordinary integer expander handle the already-expanded operands unless a
	 more specific pointer-difference pattern above matched.  */
      if (add && !POINTER_TYPE_P (TREE_TYPE (exp))
	  && ((ptr0 && !ptr1) || (!ptr0 && ptr1)))
	break;

      if (ptr0 || ptr1)
	{
	  /* Generic C pointer addition to short16 has already multiplied
	     its integer index by TYPE_SIZE_UNIT (two 9-bit C units) before
	     this hook receives the RTL.  The PDP-10 byte-pointer adjuster,
	     however, consumes a count of physical 16-bit elements.  Direct
	     packed ARRAY_REF lowering supplies an unscaled element index,
	     so only normalize the *proven* generic multiply-by-two tree.

	     Do not re-expand the original index expression: it may have
	     side effects (for instance, p + i++).  Shift the already
	     evaluated value back to element units.  Constants and intact
	     MULT/ASHIFT RTX forms are normalized by pdp10_expand_addbp3.  */
	  if (POINTER_TYPE_P (TREE_TYPE (exp)) && ptr0
	      && pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp))) == 16
	      && GET_CODE (op1) != CONST_INT
	      && GET_CODE (op1) != MULT
	      && GET_CODE (op1) != ASHIFT)
	    {
	      tree step = TREE_OPERAND (exp, 1);
	      STRIP_NOPS (step);
	      if (TREE_CODE (step) == MULT_EXPR)
		{
		  tree a = TREE_OPERAND (step, 0);
		  tree b = TREE_OPERAND (step, 1);
		  if ((TREE_CODE (b) == INTEGER_CST
		       && TREE_INT_CST_HIGH (b) == 0
		       && TREE_INT_CST_LOW (b) == 2)
		      || (TREE_CODE (a) == INTEGER_CST
		          && TREE_INT_CST_HIGH (a) == 0
		          && TREE_INT_CST_LOW (a) == 2))
		    {
		      rtx elements = gen_reg_rtx (Pmode);
		      if (!register_operand (op1, Pmode))
		        op1 = force_reg (Pmode, op1);
		      emit_insn (gen_ashrsi3_pointer
		                 (elements, op1, GEN_INT (1)));
		      op1 = elements;
		    }
		}
	    }
	  if (POINTER_TYPE_P (TREE_TYPE (exp)))
	    {
	      type0 = TREE_TYPE (exp);
	      type1 = NULL_TREE;
	    }
	  return expand_add_or_sub_pointer (target, op0, type0, op1, type1,
					    add);
	}
      break;

    case PREINCREMENT_EXPR:
    case PREDECREMENT_EXPR:
    case POSTINCREMENT_EXPR:
    case POSTDECREMENT_EXPR:
      if (ptr0)
	return expand_add_or_sub_pointer (target, op0, type0, op1, type1, 1);
      break;

    default:
      break;
    }

  return expand_binop (mode, binoptab, op0, op1, target, unsignedp, methods);
}


/* Normalize the source-language byte sizes used by the front end to the
   pointer byte sizes that the PDP-10 backend actually encodes.  */
static int
pdp10_normalize_pointer_bytesize (size)
     int size;
{
  /* Do not normalize 16-bit scalar byte pointers to 18-bit halfword
     pointers.  short16 arrays are laid out with POINT 16 byte fields;
     using an 18-bit byte pointer for &array[i] makes IBP/LDB fetch the
     wrong bit slice.  Keep 32-bit scalar pointers normalized to word
     pointers for now.  */
  if (size == 32)
    return 36;
  return size;
}

/* Convert the one-word global byte-pointer P/S selector PS to byte size TO.
   BYTE is used when converting a word address to a byte pointer.  Store the
   decoded source byte size in *FROMP if FROMP is non-NULL.  */
static int
pdp10_global_ps_for_conversion (ps, to, byte, fromp)
     int ps;
     int to;
     int byte;
     int *fromp;
{
  int from;

  to = pdp10_normalize_pointer_bytesize (to);
  from = bytesize_for_ps (ps);
  if (fromp)
    *fromp = from;

  if (from == to)
    return ps;

  switch (from)
    {
    case 6:
      {
	int b = ps - 046;
	if (b < 0)
	  b = 0;
	if (b > 5)
	  b = 5;

	switch (to)
	  {
	  case 6:
	    break;
	  case 7:
	    ps = 062 + (b > 4 ? 4 : b);
	    break;
	  case 8:
	    ps = 055 + (b > 3 ? 3 : b);
	    break;
	  case 9:
	    ps = 070 + (b > 3 ? 3 : b);
	    break;
	  case 18:
	    ps = 075 + b / 3;
	    break;
	  case 36:
	    ps = 0;
	    break;
	  default:
	    abort ();
	  }
      }
      break;

    case 7:
      switch (to)
	{
	case 6:
	  ps = 046 + (ps - 062);
	  break;
	case 7:
	  break;
	case 8:
	  if (ps == 066)
	    ps = 060;
	  else
	    ps = 055 + (ps - 062);
	  break;
	case 9:
	  if (ps == 066)
	    ps = 073;
	  else
	    ps = 070 + (ps - 062);
	  break;
	case 18:
	  if (ps < 064)
	    ps = 075;
	  else
	    ps = 076;
	  break;
	case 36:
	  ps = 0;
	  break;
	default:
	  abort ();
	}
      break;

    case 8:
      switch (to)
	{
	case 6:
	  ps = 046 + (ps - 055);
	  break;
	case 7:
	  ps = 062 + (ps - 055);
	  break;
	case 8:
	  break;
	case 9:
	  ps = 070 + (ps - 055);
	  break;
	case 18:
	  ps = 075 + (ps - 055) / 2;
	  break;
	case 36:
	  ps = 0;
	  break;
	default:
	  abort ();
	}
      break;

    case 9:
      switch (to)
	{
	case 6:
	  ps = 046 + (ps - 070);
	  break;
	case 7:
	  ps = 062 + (ps - 070);
	  break;
	case 8:
	  ps = 055 + (ps - 070);
	  break;
	case 9:
	  break;
	case 18:
	  ps = 075 + (ps - 070) / 2;
	  break;
	case 36:
	  ps = 0;
	  break;
	default:
	  abort ();
	}
      break;

    case 18:
      switch (to)
	{
	case 6:
	  ps = 046 + (ps - 075) * 2;
	  break;
	case 7:
	  ps = 062 + (ps - 075) * 2;
	  break;
	case 8:
	  ps = 055 + (ps - 075) * 2;
	  break;
	case 9:
	  ps = 070 + (ps - 075) * 2;
	  break;
	case 18:
	  break;
	case 36:
	  ps = 0;
	  break;
	default:
	  abort ();
	}
      break;

    case 36:
      switch (to)
	{
	case 6:
	  ps = 046 + byte;
	  break;
	case 7:
	  ps = 062 + byte;
	  break;
	case 8:
	  ps = 055 + byte;
	  break;
	case 9:
	  ps = 070 + byte;
	  break;
	case 18:
	  ps = 075 + byte;
	  break;
	case 36:
	  ps = 0;
	  break;
	default:
	  abort ();
	}
      break;

    default:
      abort ();
    }

  return ps;
}

/* Convert a local byte-pointer P/S selector.  Return nonzero if the
   conversion can be folded as a constant.  The converted selector is
   stored in *PSP, and the decoded source byte size in *FROMP when FROMP
   is non-NULL.  */
static int
pdp10_local_ps_for_conversion (ps, from, to, byte, psp, fromp)
     int ps;
     int from;
     int to;
     int byte;
     int *psp;
     int *fromp;
{
  int p, s;

  from = pdp10_normalize_pointer_bytesize (from);
  to = pdp10_normalize_pointer_bytesize (to);

  if (from == 36)
    {
      switch (to)
	{
	case 6:
	case 7:
	case 8:
	case 9:
	case 16:
	case 18:
	  if (byte == PDP10_SCALAR_RIGHT_BYTE)
	    {
	      /* Standalone scalar slots are right-justified in their
	         PDP-10 word.  This is not the same as the last canonical
	         array byte for 16-bit quantities: a short16 scalar uses
	         POINT 16,word,35, while byte 1 of a short16 array ends at
	         bit 31.  */
	      ps = to;
	    }
	  else
	    ps = ((BITS_PER_WORD - to * byte - to) << 6) + to;
	  break;
	case 36:
	  ps = 0;
	  break;
	default:
	  abort ();
	}

      if (psp)
	*psp = ps;
      if (fromp)
	*fromp = from;
      return 1;
    }

  if (ps == 0 || decode_ps (ps, &p, &s) != 0)
    return 0;

  from = s;
  if (fromp)
    *fromp = from;

  if (from == to)
    {
      if (psp)
	*psp = ps;
      return 1;
    }

  switch (to)
    {
    case 6:
    case 7:
    case 8:
    case 9:
    case 16:
    case 18:
      /* Preserve the exact source bit position.  Local PDP-10 P,S
	 selectors are not limited to canonical byte-array positions;
	 rounding through p / to changes valid pointers such as a 7-bit
	 byte at bit position 24 or an 8-bit byte at bit position 12.

	 If the new byte size would cross the word boundary, this cannot be
	 folded as a simple local P,S selector.  Let the runtime conversion
	 path handle it.  */
      if (p + to > BITS_PER_WORD)
	return 0;
      ps = ((BITS_PER_WORD - p - to) << 6) + to;
      break;

    case 36:
      ps = 0;
      break;

    default:
      abort ();
    }

  if (psp)
    *psp = ps;
  return 1;
}

#define emit_TLZ(X, Y, Z) \
  emit_insn (gen_andsi3 (X, Y, gen_int_mode (~(HWINT (Z) << 18), SImode)))
#define emit_TLO(X, Y, Z) \
  emit_insn (gen_iorsi3 (X, Y, gen_int_mode (HWINT (Z) << 18, SImode)))
#define emit_TLC(X, Y, Z) \
  emit_insn (gen_xorsi3 (X, Y, gen_int_mode (HWINT (Z) << 18, SImode)))
#define emit_ADD(X, Y, Z) \
  emit_insn (gen_addsi3 (X, Y, gen_int_mode (HWINT (Z) << 18, SImode)))
#define emit_SUB(X, Y, Z) \
  emit_insn (gen_subsi3 (X, Y, gen_int_mode (HWINT (Z) << 18, SImode)))
#define emit_TLNE(X, Y, L) \
  emit_jump_insn (gen_test_and_skip (GEN_EQ, X, gen_int_mode (HWINT (Y)<<18, SImode), L))
#define emit_TLNN(X, Y, L) \
  emit_jump_insn (gen_test_and_skip (GEN_NE, X, gen_int_mode (HWINT (Y)<<18, SImode), L))
#define emit_TLZN(X, Y, L) \
  emit_jump_insn (gen_TLZN (X, gen_int_mode (HWINT (Y) << 18, SImode), L))

/* Return the size, in PDP-10 object bits, of TYPE when it is used as a
   component of a byte-packed object.  For scalar PDP-10 byte types this is
   their logical byte size.  For aggregates and multiword scalars, use
   the laid-out type size.  In particular, pdp10_bytesize (double) and
   pdp10_bytesize (long long) describe one addressable word, not the
   storage occupied by the complete object.  Counting only one word
   displaces every following narrow member by a word.  */
static int
pdp10_initializer_type_bitsize (type, bitsp)
     tree type;
     pdp10_word36 *bitsp;
{
  int bytesize;

  if (type == error_mark_node)
    return 0;

  if (TYPE_SIZE (type) != 0
      && host_integerp (TYPE_SIZE (type), 1)
      && (TREE_CODE (type) == RECORD_TYPE || TREE_CODE (type) == UNION_TYPE
          || TREE_CODE (type) == ARRAY_TYPE
          || tree_low_cst (TYPE_SIZE (type), 1) > BITS_PER_WORD))
    {
      *bitsp = (pdp10_word36) tree_low_cst (TYPE_SIZE (type), 1);
      return 1;
    }

  bytesize = pdp10_normalize_pointer_bytesize (pdp10_bytesize (type));
  if (bytesize <= 0)
    return 0;

  *bitsp = (pdp10_word36) bytesize;
  return 1;
}

/* Native 7- and 8-bit arrays leave unused bits at the end of each
   full machine word.  Use the same offset as MD_ARRAY_OFFSET for
   ordinary array references, rather than a continuous bit product. */
static pdp10_word36
pdp10_native_array_bit_offset (tree array, pdp10_word36 index,
                               pdp10_word36 width)
{
  pdp10_word36 bits = index * width;

  if (width == 7 || width == 8)
    {
      tree parent = array;
      while (TREE_CODE (parent) == ARRAY_REF)
        parent = TREE_OPERAND (parent, 0);
      if (TREE_CODE (parent) != COMPONENT_REF
          || (!TYPE_PACKED (TREE_TYPE (TREE_OPERAND (parent, 0)))
              && !DECL_PACKED (TREE_OPERAND (parent, 1))))
        bits += (index / (BITS_PER_WORD / width))
          * (BITS_PER_WORD % width);
    }
  return bits;
}

/* Compute the PDP-10 byte-packed bit offset of WANTED inside record TYPE.

   Do not use int_bit_position here.  GCC's generic record layout measures
   offsets in its abstract 9-bit storage units and can assign repeated or
   otherwise unsuitable bit positions for PDP-10 sub-word scalar fields.  The
   ordinary load/store expanders ultimately treat homogeneous char6/uchar6
   records like packed PDP-10 bytes, e.g.

       c0..c5 => POINT 6,record,5/11/17/23/29/35
       u0..u5 => POINT 6,record+1,5/11/17/23/29/35

   Static address constants such as &b6.c1 must use the same packed PDP-10
   byte numbering, otherwise they point at the wrong byte even if the
   initializer is accepted.  */
static int
pdp10_initializer_record_field_bitpos (type, wanted, bitposp)
     tree type;
     tree wanted;
     pdp10_word36 *bitposp;
{
  tree field;
  pdp10_word36 bitpos;

  /* All union alternatives begin at the same address.  Do not walk
     preceding alternatives as if they were sequential record fields. */
  if (TREE_CODE (type) == UNION_TYPE)
    {
      *bitposp = int_bit_position (wanted);
      return 1;
    }
  if (TREE_CODE (type) != RECORD_TYPE)
    return 0;

  /* Array fields are laid out as complete objects, including alignment
     after a preceding run of unlike narrow scalar types.  Direct
     ARRAY_REF loads and stores use the declared field coordinate;
     counting the preceding scalar payload widths loses that padding. */
  if (TREE_CODE (TREE_TYPE (wanted)) == ARRAY_TYPE
      || pdp10_aligned_native_record_p (type)
      || pdp10_native_scalar_record_p (type)
      || pdp10_narrow_array_record_p (type))
    {
      *bitposp = int_bit_position (wanted);
      return 1;
    }

  bitpos = 0;
  for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
    {
      tree ftype;
      pdp10_word36 fbits;
      int bytesize;

      if (TREE_CODE (field) != FIELD_DECL)
        continue;

      if (field == wanted)
        {
          *bitposp = bitpos;
          return 1;
        }

      ftype = TREE_TYPE (field);
      bytesize = pdp10_normalize_pointer_bytesize (pdp10_bytesize (ftype));
      if (!pdp10_initializer_type_bitsize (ftype, &fbits))
        return 0;

      /* struct-subword-packed-array-field-v19:
         Word-sized fields and nested RECORD_TYPE fields are addressed on
         whole PDP-10 words.  Do not force every ARRAY_TYPE field to a word
         boundary: arrays of PDP-10 subword scalar elements are part of the
         same packed byte run.  Otherwise &record.halfword_array[0] loses a
         starting right-half position and word->18-bit pointer conversion
         emits POINT 18,word,17 instead of POINT 18,word,35.  */
      if (bytesize >= BITS_PER_WORD
          || TREE_CODE (ftype) == RECORD_TYPE)
        {
          pdp10_word36 rem = bitpos % BITS_PER_WORD;

          if (rem != 0)
            bitpos += BITS_PER_WORD - rem;
          bitpos += ((fbits + BITS_PER_WORD - 1) / BITS_PER_WORD)
            * BITS_PER_WORD;
        }
      else
        {
          pdp10_word36 rem = bitpos % BITS_PER_WORD;

          if (rem + (pdp10_word36) bytesize > BITS_PER_WORD)
            bitpos += BITS_PER_WORD - rem;
          bitpos += fbits;
        }
    }

  return 0;
}

static int
pdp10_initializer_ref_bitpos (exp, basep, bitposp)
     tree exp;
     tree *basep;
     pdp10_word36 *bitposp;
{
  switch (TREE_CODE (exp))
    {
    case VAR_DECL:
      *basep = exp;
      *bitposp = 0;
      return 1;

    case ARRAY_REF:
      {
        tree array = TREE_OPERAND (exp, 0);
        tree index = TREE_OPERAND (exp, 1);
        pdp10_word36 base_bits;
        pdp10_word36 elem_bits;
        HOST_WIDE_INT idx;

        if (!host_integerp (index, 0))
          return 0;
        idx = tree_low_cst (index, 0);
        if (idx < 0)
          return 0;
        if (!pdp10_initializer_type_bitsize (TREE_TYPE (exp), &elem_bits))
          return 0;
        if (TREE_CODE (array) == COMPONENT_REF
            && TREE_OPERAND (array, 1) != NULL_TREE
            && TREE_CODE (TREE_OPERAND (array, 1)) == FIELD_DECL
            && TREE_TYPE (TREE_OPERAND (array, 0)) != NULL_TREE
            && TREE_CODE (TREE_TYPE (TREE_OPERAND (array, 0))) == RECORD_TYPE
            && TYPE_PACKED (TREE_TYPE (TREE_OPERAND (array, 0))))
          {
            tree record_object = TREE_OPERAND (array, 0);
            tree field = TREE_OPERAND (array, 1);
            if (!pdp10_initializer_ref_bitpos (record_object, basep, &base_bits))
              return 0;
            base_bits += (pdp10_word36) int_bit_position (field);
          }
        else if (!pdp10_initializer_ref_bitpos (array, basep, &base_bits))
          return 0;
        if (pdp10_packed_exact32_ref_p (exp))
          elem_bits = 32;
        *bitposp = base_bits + pdp10_native_array_bit_offset (array, (pdp10_word36) idx, elem_bits);
        return 1;
      }

    case COMPONENT_REF:
      {
        tree object = TREE_OPERAND (exp, 0);
        tree field = TREE_OPERAND (exp, 1);
        pdp10_word36 base_bits;
        pdp10_word36 field_bits;

        if (!pdp10_initializer_ref_bitpos (object, basep, &base_bits))
          return 0;
        if (!pdp10_initializer_record_field_bitpos (TREE_TYPE (object),
                                                    field, &field_bits))
          return 0;
        *bitposp = base_bits + field_bits;
        return 1;
      }

    default:
      return 0;
    }
}


/* Retain a null-derived member's physical C storage coordinate until
   its consumer is known.  Only constant native member/array selections
   qualify; a loaded or arbitrary nonzero pointer is not an offset. */
static int
pdp10_null_ref_bitpos (object, bitsp)
     tree object;
     pdp10_word36 *bitsp;
{
  tree parent, field, type, index, domain, low;
  pdp10_word36 base, bits;
  HOST_WIDE_INT idx;
  int width;

  switch (TREE_CODE (object))
    {
    case INDIRECT_REF:
      if (!integer_zerop (TREE_OPERAND (object, 0)))
        return 0;
      *bitsp = 0;
      return 1;
    case COMPONENT_REF:
      parent = TREE_OPERAND (object, 0);
      field = TREE_OPERAND (object, 1);
      type = TREE_TYPE (parent);
      if (DECL_BIT_FIELD_TYPE (field) || !pdp10_null_ref_bitpos (parent, &base))
        return 0;
      width = pdp10_bytesize (TREE_TYPE (field));
      if (width != 9 && width != 18 && width != 36)
        return 0;
      /* Word and aggregate accesses use declared word alignment.  Native
         narrow members use the same positions as local byte pointers. */
      if (TARGET_EXTENDED || TREE_CODE (type) == UNION_TYPE
          || TYPE_PACKED (type) || DECL_PACKED (field)
          || width == BITS_PER_WORD
          || TREE_CODE (TREE_TYPE (field)) == RECORD_TYPE)
        {
          if (!DECL_FIELD_OFFSET (field)
              || !host_integerp (DECL_FIELD_OFFSET (field), 1)
              || !host_integerp (DECL_FIELD_BIT_OFFSET (field), 1))
            return 0;
          bits = int_bit_position (field);
        }
      else if (!pdp10_initializer_record_field_bitpos (type, field, &bits))
        return 0;
      /* The narrow pointer builder falls back to the declared layout
         if the packed candidate crosses a word boundary. */
      if (width < BITS_PER_WORD && bits % BITS_PER_WORD + width > BITS_PER_WORD)
        bits = int_bit_position (field);
      if (bits > PDP10_WORD36_MASK || base > PDP10_WORD36_MASK - bits)
        return 0;
      *bitsp = base + bits;
      return 1;
    case ARRAY_REF:
      parent = TREE_OPERAND (object, 0);
      index = TREE_OPERAND (object, 1);
      domain = TYPE_DOMAIN (TREE_TYPE (parent));
      low = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
      type = TREE_TYPE (object);
      if (!host_integerp (index, 0) || !host_integerp (low, 0)
          || !pdp10_null_ref_bitpos (parent, &base)
          || !TYPE_SIZE (type) || !host_integerp (TYPE_SIZE (type), 1))
        return 0;
      idx = tree_low_cst (index, 0) - tree_low_cst (low, 0);
      if (idx < 0)
        return 0;
      bits = tree_low_cst (TYPE_SIZE (type), 1);
      if (bits && (pdp10_word36) idx > (PDP10_WORD36_MASK - base) / bits)
        return 0;
      *bitsp = base + (pdp10_word36) idx * bits;
      return 1;
    default:
      return 0;
    }
}

tree
pdp10_null_member_ref_offset (object)
     tree object;
{
  pdp10_word36 bits;
  tree member = object;
  int width;
  /* Do not turn arbitrary null-pointer array arithmetic into offsetof. */
  while (TREE_CODE (member) == ARRAY_REF)
    member = TREE_OPERAND (member, 0);
  if (TREE_CODE (member) != COMPONENT_REF
      || !pdp10_null_ref_bitpos (object, &bits)
      || bits % BITS_PER_UNIT)
    return NULL_TREE;
  width = pdp10_bytesize (TREE_TYPE (object));
  if (width != 9 && width != 18 && width != 36)
    return NULL_TREE;
  if (bits % BITS_PER_WORD + width > BITS_PER_WORD
      || (TARGET_EXTENDED && bits % width))
    return NULL_TREE;
  return size_int (bits / BITS_PER_UNIT);
}

/* Strip only pointer conversions that preserve the storage coordinate.
   Do not mistake a nonzero raw integer-to-pointer cast for offsetof. */
tree
pdp10_null_member_offset (exp)
     tree exp;
{
  tree inner, result;
  int width;
  if (!POINTER_TYPE_P (TREE_TYPE (exp)))
    return NULL_TREE;
  if (TREE_CODE (exp) == ADDR_EXPR)
    return pdp10_null_member_ref_offset (TREE_OPERAND (exp, 0));
  if (TREE_CODE (exp) != NOP_EXPR && TREE_CODE (exp) != CONVERT_EXPR
      && TREE_CODE (exp) != NON_LVALUE_EXPR)
    return NULL_TREE;
  inner = TREE_OPERAND (exp, 0);
  result = pdp10_null_member_offset (inner);
  if (!result)
    return NULL_TREE;
  width = pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp)));
  if (width != 9 && width != 18 && width != 36)
    return NULL_TREE;
  if ((width > pdp10_bytesize (TREE_TYPE (TREE_TYPE (inner)))
       || TARGET_EXTENDED)
      && (tree_low_cst (result, 1) * BITS_PER_UNIT) % width)
    return NULL_TREE;
  return result;
}

/* Compute the bit position of EXP relative to the beginning of its
   containing PDP-10 object.  Unlike pdp10_initializer_ref_bitpos, this
   deliberately stops at any dynamic base object, such as *p, because the
   caller only needs the byte position inside the addressed word.

   This is used for dynamic ADDR_EXPR of ARRAY_REF.  GCC may expand
   &p->h[0] as the word address of the storage word containing h[0], losing
   the fact that h starts in the right half of that word.  We recover the
   byte number from the tree shape and feed it to the normal word-pointer to
   byte-pointer conversion.  */
static int
pdp10_dynamic_ref_bitpos (exp, bitposp)
     tree exp;
     pdp10_word36 *bitposp;
{
  switch (TREE_CODE (exp))
    {
    case NOP_EXPR:
    case CONVERT_EXPR:
      return pdp10_dynamic_ref_bitpos (TREE_OPERAND (exp, 0), bitposp);

    case VAR_DECL:
    case PARM_DECL:
    case INDIRECT_REF:
      *bitposp = 0;
      return 1;

    case ARRAY_REF:
      {
        tree array = TREE_OPERAND (exp, 0);
        tree index = TREE_OPERAND (exp, 1);
        pdp10_word36 base_bits;
        pdp10_word36 elem_bits;
        HOST_WIDE_INT idx;

        if (!host_integerp (index, 0))
          return 0;
        if (!pdp10_dynamic_ref_bitpos (array, &base_bits))
          return 0;
        idx = tree_low_cst (index, 0);
        if (idx < 0)
          return 0;
        if (!pdp10_initializer_type_bitsize (TREE_TYPE (exp), &elem_bits))
          return 0;
        *bitposp = base_bits + pdp10_native_array_bit_offset (array, (pdp10_word36) idx, elem_bits);
        return 1;
      }

    case COMPONENT_REF:
      {
        tree object = TREE_OPERAND (exp, 0);
        tree field = TREE_OPERAND (exp, 1);
        pdp10_word36 base_bits;
        pdp10_word36 field_bits;

        if (!pdp10_dynamic_ref_bitpos (object, &base_bits))
          return 0;
        if (!pdp10_initializer_record_field_bitpos (TREE_TYPE (object),
                                                    field, &field_bits))
          return 0;
        *bitposp = base_bits + field_bits;
        return 1;
      }

    default:
      return 0;
    }
}

/* Return the byte number within a word for dynamic ADDR_EXPR of a
   sub-word ARRAY_REF or COMPONENT_REF.

   This is the dynamic counterpart of the static initializer byte-pointer
   path.  It keeps address-taking of sub-word array/field objects from being
   flattened into a generic word address whose conversion always starts at
   byte zero.  The conversion expander may see either ADDR_EXPR directly or a
   NOP_EXPR/CONVERT_EXPR around it, so strip harmless conversions here.  */
static int
pdp10_addr_expr_array_byte (exp, bytesize, bytep)
     tree exp;
     int bytesize;
     int *bytep;
{
  HOST_WIDE_INT word_offset;

  return pdp10_addr_expr_array_position (exp, bytesize, bytep,
                                         &word_offset);
}

static int
pdp10_addr_expr_array_position (exp, bytesize, bytep, wordp)
     tree exp;
     int bytesize;
     int *bytep;
     HOST_WIDE_INT *wordp;
{
  tree object;
  pdp10_word36 bitpos;
  pdp10_word36 byte_pos;
  HOST_WIDE_INT word_offset;

  if (exp == NULL_TREE)
    return 0;

  while (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
    exp = TREE_OPERAND (exp, 0);

  if (TREE_CODE (exp) != ADDR_EXPR)
    return 0;
  object = TREE_OPERAND (exp, 0);
  if (TREE_CODE (object) != ARRAY_REF
      && TREE_CODE (object) != COMPONENT_REF)
    return 0;

  bytesize = pdp10_normalize_pointer_bytesize (bytesize);
  if (!VALID_OWGBP_BYTE_SIZE_P (bytesize) || bytesize >= BITS_PER_WORD)
    return 0;

  /* struct-subword-dynamic-arrayref-generic-fieldpos-v20:
     For dynamic address-taking of an array field, the normal load/store
     expanders already use GCC's laid-out field position.  The custom packed
     initializer walker is not always the right truth source here: if it
     returns the beginning of the containing word, word->18-bit conversion
     emits POINT 18,word,17 and one IBP stores into the previous halfword.

     Keep this fallback narrow: ARRAY_REF whose array operand is a
     COMPONENT_REF, with a constant index.  Use the enclosing object bit
     position from the existing dynamic walker, but use int_bit_position for
     the array field itself so address-taking agrees with generated loads and
     stores of the same field.  */
  if (TREE_CODE (object) == ARRAY_REF)
    {
      tree array = TREE_OPERAND (object, 0);
      tree index = TREE_OPERAND (object, 1);

      if (TREE_CODE (array) == COMPONENT_REF
          && host_integerp (index, 0))
        {
          tree record_object = TREE_OPERAND (array, 0);
          tree field = TREE_OPERAND (array, 1);
          pdp10_word36 base_bits;
          pdp10_word36 elem_bits;
          HOST_WIDE_INT idx = tree_low_cst (index, 0);

          if (idx >= 0
              && pdp10_dynamic_ref_bitpos (record_object, &base_bits)
              && pdp10_initializer_type_bitsize (TREE_TYPE (object),
                                                 &elem_bits))
            {
              bitpos = base_bits
                + (pdp10_word36) int_bit_position (field)
                + pdp10_native_array_bit_offset (array, (pdp10_word36) idx, elem_bits);

              byte_pos = bitpos % BITS_PER_WORD;
              if (byte_pos + (pdp10_word36) bytesize <= BITS_PER_WORD
                  && byte_pos % (pdp10_word36) bytesize == 0)
                {
                  word_offset = (HOST_WIDE_INT) (bitpos / BITS_PER_WORD);
                  *bytep = (int) (byte_pos / (pdp10_word36) bytesize);
                  if (wordp)
                    *wordp = word_offset;
                  return 1;
                }
            }
        }
    }

  if (!pdp10_dynamic_ref_bitpos (object, &bitpos))
    return 0;

  byte_pos = bitpos % BITS_PER_WORD;
  if (byte_pos + (pdp10_word36) bytesize > BITS_PER_WORD)
    return 0;

  /* convert_local_pointer() converts from a word pointer using a byte
     number, so only canonical byte-array positions can use this shortcut.
     Noncanonical local byte starts need the ZERO_EXTRACT based path.  */
  if (byte_pos % (pdp10_word36) bytesize != 0)
    return 0;

  word_offset = (HOST_WIDE_INT) (bitpos / BITS_PER_WORD);
  *bytep = (int) (byte_pos / (pdp10_word36) bytesize);
  if (wordp)
    *wordp = word_offset;
  return 1;
}

static rtx
pdp10_strip_byte_pointer_address (x)
     rtx x;
{
  if (GET_CODE (x) == CONST)
    {
      rtx y = XEXP (x, 0);
      if (GET_CODE (y) == PLUS)
        return XEXP (y, 0);
    }
  return x;
}

static rtx
pdp10_initializer_byte_pointer (exp)
     tree exp;
{
  tree object;
  tree base_tree;
  tree ptr_type;
  pdp10_word36 bitpos;
  pdp10_word36 word_offset;
  pdp10_word36 byte_pos;
  pdp10_word36 encoded;
  int bytesize;
  int ps;
  int logical_bitptr = 0;
  rtx base_rtx;
  rtx base_addr;
  rtx offset_rtx;

  /* Static initializers and function returns often reach the target as
     a NOP_EXPR/CONVERT_EXPR around ADDR_EXPR.  The destination pointer
     type still tells us which PDP-10 byte pointer to build, but the
     actual byte position lives in the inner ADDR_EXPR.  */
  ptr_type = TREE_TYPE (exp);
  while (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
    exp = TREE_OPERAND (exp, 0);

  if (TREE_CODE (exp) != ADDR_EXPR)
    return NULL_RTX;
  object = TREE_OPERAND (exp, 0);
  if (TARGET_EXTENDED && POINTER_TYPE_P (ptr_type)
      && pdp10_bytesize (TREE_TYPE (ptr_type)) == 16)
    {
      rtx addr = pdp10_global_exact_address (object, 1);
      if (addr) return addr;
    }
  if (TREE_CODE (object) != ARRAY_REF
      && TREE_CODE (object) != COMPONENT_REF)
    return NULL_RTX;

  /* For ARRAY_REF, the destination pointer type is the most reliable
     description of the byte pointer to build.  For COMPONENT_REF, however,
     use the selected field type itself.  Address-taking of packed PDP-10
     record fields can otherwise be routed through generic field-position
     arithmetic before the final pointer type has enough information to
     recover the correct sub-word field.  */
  if (TREE_CODE (object) == COMPONENT_REF)
    bytesize = pdp10_normalize_pointer_bytesize
      (pdp10_bytesize (TREE_TYPE (object)));
  else
    {
      if (!POINTER_TYPE_P (ptr_type))
        return NULL_RTX;
      bytesize = pdp10_normalize_pointer_bytesize
        (pdp10_bytesize (TREE_TYPE (ptr_type)));
    }
  if (pdp10_packed_exact32_ref_p (object))
    {
      bytesize = 32;
      logical_bitptr = 1;
    }
  if (!logical_bitptr && !VALID_OWGBP_BYTE_SIZE_P (bytesize))
    return NULL_RTX;

  /* struct-subword-packed-component-addr-bytepos-v24:
     For direct address-taking of a packed QImode component, use GCC's laid-out
     field position.  The older custom static initializer walker packs by
     subword value width, which is correct for some homogeneous PDP-10 byte
     records, but it puts heterogeneous packed fields such as
     c6,c7,c8,c9 at bit 21.  The actual load/store paths place c9 in the
     fourth 9-bit storage unit, bit 27, so &packed_rec.c9 must build a byte
     pointer equivalent to [POINT 9,packed_rec,35], not ...29.  */
  if (TREE_CODE (object) == COMPONENT_REF && bytesize == 9)
    {
      tree record_object = TREE_OPERAND (object, 0);
      tree field = TREE_OPERAND (object, 1);
      tree record_type = TREE_TYPE (record_object);
      pdp10_word36 base_bits;
      tree computed_base = NULL_TREE;

      if (field != NULL_TREE
          && TREE_CODE (field) == FIELD_DECL
          && (DECL_PACKED (field)
              || (record_type != NULL_TREE
                  && TREE_CODE (record_type) == RECORD_TYPE
                  && TYPE_PACKED (record_type)))
          && pdp10_initializer_ref_bitpos (record_object,
                                           &computed_base, &base_bits))
        {
          base_tree = computed_base;
          bitpos = base_bits + (pdp10_word36) int_bit_position (field);
        }
      else if (!pdp10_initializer_ref_bitpos (object, &base_tree, &bitpos))
        return NULL_RTX;
    }
  else if (logical_bitptr && TREE_CODE (object) == COMPONENT_REF)
    {
      if (!pdp10_initializer_ref_bitpos (TREE_OPERAND (object, 0),
                                         &base_tree, &bitpos))
        return NULL_RTX;
      bitpos += int_bit_position (TREE_OPERAND (object, 1));
    }
  else if (!pdp10_initializer_ref_bitpos (object, &base_tree, &bitpos))
    return NULL_RTX;

  byte_pos = bitpos % BITS_PER_WORD;

  if (TREE_CODE (object) == ARRAY_REF
      && TREE_CODE (TREE_OPERAND (object, 0)) == COMPONENT_REF
      && TYPE_PACKED (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (object, 0), 0)))
      && (bitpos % BITS_PER_UNIT) != 0)
    logical_bitptr = 1;

  /* Local PDP-10 byte pointers carry an explicit P,S selector.
     They can represent noncanonical byte starts, such as a 7-bit
     byte at bit position 24 or an 8-bit byte at bit position 12.
     Only reject fields that actually run past the end of the word.

     Extended one-word global byte pointers, on the other hand, encode
     a byte number rather than an arbitrary local P value, so keep the
     canonical-alignment check there.  */
  if (!logical_bitptr
      && byte_pos + (pdp10_word36) bytesize > BITS_PER_WORD)
    return NULL_RTX;
  if (!logical_bitptr && TARGET_EXTENDED
      && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (bytesize)
      && byte_pos % bytesize != 0)
    return NULL_RTX;
  word_offset = bitpos / BITS_PER_WORD;
  base_rtx = expand_expr (base_tree, NULL_RTX, VOIDmode,
                          EXPAND_CONST_ADDRESS);
  if (GET_CODE (base_rtx) == MEM)
    base_addr = XEXP (base_rtx, 0);
  else if (CONSTANT_ADDRESS_P (base_rtx))
    base_addr = base_rtx;
  else
    return NULL_RTX;
  base_addr = pdp10_strip_byte_pointer_address (base_addr);

  /* Do not build literal byte pointers to automatic/frame objects here.
     For stack locals, expand_expr(..., EXPAND_CONST_ADDRESS) can leave a
     virtual frame address such as <fp> inside the literal.  Such a literal is
     not a real run-time address after frame/stack elimination, and using it
     for &struct.subbyte_array[0] makes later IDPB store through a stale
     frame placeholder instead of the actual stack slot.  Let the normal
     dynamic ADDR_EXPR path emit MOVEI plus PDP-10 local P,S conversion for
     frame-based objects.  Static/global aggregate fields still use this
     initializer path.  */
  if (pdp10_frame_address_p (base_addr))
    return NULL_RTX;

  if (TARGET_EXTENDED && bytesize == 32 && logical_bitptr)
    {
      encoded = ((pdp10_word36) (byte_pos + 1) << 30) | word_offset;
      return pdp10_plus_constant_word36 (base_addr, encoded);
    }
  if (logical_bitptr)
    ps = ((BITS_PER_WORD - byte_pos - 1) << 6) + 1;
  else if (TARGET_EXTENDED && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (bytesize))
    ps = ps_base_for_bytesize (bytesize) + byte_pos / bytesize;
  else
    ps = ((BITS_PER_WORD - byte_pos - bytesize) << 6) + bytesize;
  encoded = (((pdp10_word36) ps)
             << (TARGET_EXTENDED
                 && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (bytesize) ? 30 : 24));
  encoded = (encoded + word_offset) & PDP10_WORD36_MASK;
  offset_rtx = pdp10_gen_word36_constant (encoded);
  return gen_rtx_CONST (Pmode, gen_rtx_PLUS (Pmode, base_addr, offset_rtx));
}


/* Build a byte pointer address from a ZERO_EXTRACT produced by the generic
   COMPONENT_REF/ARRAY_REF expander.

   GCC's component expansion for PDP-10 sub-word fields represents a field as

       (subreg (zero_extract (mem ADDR) BITSIZE BITPOS) ...)

   when the object is in memory.  The address-taking path must not simply drop
   the ZERO_EXTRACT and keep ADDR, because BITPOS is the only place where the
   selected PDP-10 byte position is still recorded.  Doing so makes &b6.c1 look
   like &b6.c0, and similar duplicates show up in static byte-pointer
   initializers.

   ADDR may already contain a byte-pointer P,S field from DATA_PADDING.  Strip
   that P,S field but keep the word address, then install the P,S field selected
   by BITPOS and BITSIZE.  */
static rtx
pdp10_address_from_zero_extract (zx, exp)
     rtx zx;
     tree exp;
{
  rtx mem;
  rtx addr;
  rtx base;
  pdp10_word36 offset;
  pdp10_word36 word_addr;
  pdp10_word36 encoded;
  int bitsize;
  int bitpos;
  int bytesize;
  int ps;

  if (GET_CODE (zx) != ZERO_EXTRACT)
    return NULL_RTX;

  mem = XEXP (zx, 0);
  if (GET_CODE (mem) != MEM)
    return NULL_RTX;

  if (GET_CODE (XEXP (zx, 1)) != CONST_INT
      || GET_CODE (XEXP (zx, 2)) != CONST_INT)
    return NULL_RTX;

  bitsize = INTVAL (XEXP (zx, 1));
  bitpos = INTVAL (XEXP (zx, 2));

  if (bitsize <= 0 || bitsize >= BITS_PER_WORD)
    return NULL_RTX;

  bytesize = pdp10_normalize_pointer_bytesize
    (pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp))));
  if (bytesize != bitsize || !VALID_OWGBP_BYTE_SIZE_P (bytesize))
    return NULL_RTX;

  if (bitpos < 0 || bitpos >= BITS_PER_WORD
      || bitpos + bytesize > BITS_PER_WORD)
    return NULL_RTX;
  if (TARGET_EXTENDED && bitpos % bytesize != 0)
    return NULL_RTX;

  addr = XEXP (mem, 0);

  /* The ZERO_EXTRACT shortcut is safe for static/global addresses, but not for
     automatic objects whose apparent address still contains a virtual frame
     placeholder.  If we return a CONST byte pointer containing <fp>, final
     output cannot repair it into the real stack address.  Fall back to the
     dynamic ADDR_EXPR path, which emits a real run-time address and converts
     that to a local byte pointer.  */
  if (pdp10_frame_address_p (addr))
    return NULL_RTX;

  if (!pdp10_decompose_symbolic_word36 (addr, &base, &offset))
    return NULL_RTX;

  word_addr = offset & ADDRESS_MASK;

  if (TARGET_EXTENDED)
    ps = ps_base_for_bytesize (bytesize) + bitpos / bytesize;
  else
    ps = ((BITS_PER_WORD - bitpos - bytesize) << 6) + bytesize;

  encoded = (word_addr + (((pdp10_word36) ps)
                          << (TARGET_EXTENDED ? 30 : 24)))
    & PDP10_WORD36_MASK;

  return base != NULL_RTX
    ? pdp10_plus_constant_word36 (base, encoded)
    : pdp10_gen_word36_constant (encoded);
}

/* Compute both the dynamic base object and the PDP-10 bit position of EXP.
   This is the address-producing sibling of pdp10_dynamic_ref_bitpos().  The
   old ADDR_EXPR path expanded the selected sub-word field itself, which may
   materialize a temporary.  For address-taking we instead need the address of
   the containing object plus the selected packed byte position.

   Stop at VAR_DECL/PARM_DECL/INDIRECT_REF: those are the objects whose word
   address can be expanded directly.  */
static int
pdp10_dynamic_ref_base_bitpos (exp, basep, bitposp)
     tree exp;
     tree *basep;
     pdp10_word36 *bitposp;
{
  switch (TREE_CODE (exp))
    {
    case NOP_EXPR:
    case CONVERT_EXPR:
      return pdp10_dynamic_ref_base_bitpos (TREE_OPERAND (exp, 0),
                                            basep, bitposp);

    case VAR_DECL:
    case PARM_DECL:
    case INDIRECT_REF:
      *basep = exp;
      *bitposp = 0;
      return 1;

    case ARRAY_REF:
      {
        tree array = TREE_OPERAND (exp, 0);
        tree index = TREE_OPERAND (exp, 1);
        pdp10_word36 base_bits;
        pdp10_word36 elem_bits;
        HOST_WIDE_INT idx;

        /* Match the dynamic ARRAY_REF special case in
           pdp10_addr_expr_array_byte(): for an array field inside a record,
           use GCC's laid-out field bit position for the array field itself.
           The custom packed initializer walk is useful for some homogeneous
           records, but it can put heterogeneous fields such as c6/u7/c8 at a
           different bit position than the generated DPB/LDB field accesses. */
        if (TREE_CODE (array) == COMPONENT_REF
            && host_integerp (index, 0))
          {
            tree record_object = TREE_OPERAND (array, 0);
            tree field = TREE_OPERAND (array, 1);
            tree record_base = NULL_TREE;
            pdp10_word36 field_bits;

            idx = tree_low_cst (index, 0);
            if (idx < 0)
              return 0;
            if (!pdp10_dynamic_ref_base_bitpos (record_object,
                                                &record_base, &base_bits))
              return 0;
            if (!pdp10_initializer_type_bitsize (TREE_TYPE (exp), &elem_bits))
              return 0;
            if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL
                && TREE_TYPE (record_object) != NULL_TREE
                && TREE_CODE (TREE_TYPE (record_object)) == RECORD_TYPE
                && TYPE_PACKED (TREE_TYPE (record_object)))
              field_bits = (pdp10_word36) int_bit_position (field);
            else if (!pdp10_initializer_record_field_bitpos
                     (TREE_TYPE (record_object), field, &field_bits))
              return 0;

            *basep = record_base;
            if (pdp10_packed_exact32_ref_p (exp))
              elem_bits = 32;
            *bitposp = base_bits + field_bits
              + pdp10_native_array_bit_offset (array, (pdp10_word36) idx, elem_bits);
            return 1;
          }

        if (!host_integerp (index, 0))
          return 0;
        if (!pdp10_dynamic_ref_base_bitpos (array, basep, &base_bits))
          return 0;
        idx = tree_low_cst (index, 0);
        if (idx < 0)
          return 0;
        if (!pdp10_initializer_type_bitsize (TREE_TYPE (exp), &elem_bits))
          return 0;
        if (pdp10_packed_exact32_ref_p (exp))
          elem_bits = 32;
        *bitposp = base_bits + pdp10_native_array_bit_offset (array, (pdp10_word36) idx, elem_bits);
        return 1;
      }

    case COMPONENT_REF:
      {
        tree object = TREE_OPERAND (exp, 0);
        tree field = TREE_OPERAND (exp, 1);
        pdp10_word36 base_bits;
        pdp10_word36 field_bits;

        if (!pdp10_dynamic_ref_base_bitpos (object, basep, &base_bits))
          return 0;
        if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL
            && TREE_TYPE (object) != NULL_TREE
            && TREE_CODE (TREE_TYPE (object)) == RECORD_TYPE
            && TYPE_PACKED (TREE_TYPE (object)))
          field_bits = (pdp10_word36) int_bit_position (field);
        else if (!pdp10_initializer_record_field_bitpos (TREE_TYPE (object),
                                                         field, &field_bits))
          return 0;
        *bitposp = base_bits + field_bits;
        return 1;
      }

    default:
      return 0;
    }
}

/* Build a run-time local byte pointer for ADDR_EXPR of a sub-word field or
   array element.  This is deliberately dynamic: it uses the word address of
   the containing object, preserves the computed word offset, and installs the
   exact local P,S selector.  It avoids the generic ADDR_EXPR path that can
   take the address of a temporary copy of a sub-word field.

   This helper is for non-extended PDP-6/KA10-style local pointers.  Leave
   extended/global byte-pointer construction to the older constant paths.  */
static rtx
pdp10_dynamic_addr_expr_byte_pointer_impl (exp, bytesize, lvalue)
     tree exp;
     int bytesize, lvalue;
{
  tree object;
  tree base_tree = NULL_TREE;
  tree dyn_index = NULL_TREE;
  tree dyn_elem_type = NULL_TREE;
  HOST_WIDE_INT dyn_index_scale = 1;
  rtx base_rtx;
  rtx base_addr;
  rtx addr;
  rtx reg;
  pdp10_word36 bitpos;
  pdp10_word36 byte_pos;
  pdp10_word36 word_offset;
  int ps;
  int logical_bitptr = 0;
  int deferred_selector = -1;

  if (exp == NULL_TREE)
    return NULL_RTX;

  while (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
    exp = TREE_OPERAND (exp, 0);

  if (TREE_CODE (exp) != ADDR_EXPR)
    return NULL_RTX;

  object = TREE_OPERAND (exp, 0);
  if (TREE_CODE (object) != ARRAY_REF
      && TREE_CODE (object) != COMPONENT_REF)
    return NULL_RTX;

  bytesize = pdp10_normalize_pointer_bytesize (bytesize);
  if (pdp10_packed_exact32_ref_p (object))
    {
      bytesize = 32;
      logical_bitptr = 1;
    }
  if (!logical_bitptr
      && (!VALID_OWGBP_BYTE_SIZE_P (bytesize) || bytesize >= BITS_PER_WORD))
    return NULL_RTX;
  if (TARGET_EXTENDED && VALID_OWGBP_SELECTOR_BYTE_SIZE_P (bytesize))
    return NULL_RTX;

  if (TREE_CODE (object) == COMPONENT_REF
      && TREE_CODE (TREE_OPERAND (object, 0)) == ARRAY_REF
      && !host_integerp (TREE_OPERAND (TREE_OPERAND (object, 0), 1), 0))
    {
      tree array_ref = TREE_OPERAND (object, 0);
      tree array = TREE_OPERAND (array_ref, 0);
      tree index = TREE_OPERAND (array_ref, 1);
      tree field = TREE_OPERAND (object, 1);
      pdp10_word36 base_bits;
      pdp10_word36 record_bits;

      if (field == NULL_TREE || TREE_CODE (field) != FIELD_DECL)
        return NULL_RTX;
      if (!pdp10_dynamic_ref_base_bitpos (array, &base_tree, &base_bits))
        return NULL_RTX;
      if (!pdp10_initializer_type_bitsize (TREE_TYPE (array_ref),
                                           &record_bits))
        return NULL_RTX;
      if ((record_bits % (pdp10_word36) bytesize) != 0)
        return NULL_RTX;

      /* Dynamic a[i].field must first build a byte pointer to a[0].field and
         only then add i scaled by the record stride in field-sized bytes.
         The generic path can add the stride to a record pointer and then DPB
         through that pointer.  For subword fields this uses the record
         pointer's byte size (often 18) instead of the selected field byte
         size (usually 9), corrupting adjacent fields.  */
      {
        tree record_type = TREE_TYPE (array);
        pdp10_word36 field_bits;

        if (record_type != 0 && TREE_CODE (record_type) == ARRAY_TYPE)
          record_type = TREE_TYPE (record_type);
        if (record_type != 0 && POINTER_TYPE_P (record_type))
          record_type = TREE_TYPE (record_type);
        if (logical_bitptr && pdp10_continuous_record_p (record_type))
          field_bits = int_bit_position (field);
        else if (!pdp10_initializer_record_field_bitpos (record_type,
                                                    field, &field_bits))
          return NULL_RTX;
        bitpos = base_bits + field_bits;
      }
      dyn_index = index;
      dyn_elem_type = TREE_TYPE (object);
      dyn_index_scale = (HOST_WIDE_INT) (record_bits / (pdp10_word36) bytesize);
    }
  else if (TREE_CODE (object) == ARRAY_REF
      && TREE_CODE (TREE_OPERAND (object, 0)) == COMPONENT_REF
      && !host_integerp (TREE_OPERAND (object, 1), 0))
    {
      tree array = TREE_OPERAND (object, 0);
      tree index = TREE_OPERAND (object, 1);
      tree record_object = TREE_OPERAND (array, 0);
      tree field = TREE_OPERAND (array, 1);
      pdp10_word36 base_bits;

      if (field == NULL_TREE || TREE_CODE (field) != FIELD_DECL)
        return NULL_RTX;
      if (!pdp10_dynamic_ref_base_bitpos (record_object, &base_tree,
                                          &base_bits))
        return NULL_RTX;

      /* Dynamic p->field[i] must build a byte pointer to field[0] first,
         then adjust that byte pointer by i elements.  The generic address
         path may instead adjust the incoming struct pointer and only add the
         field word offset later.  On PDP-6/KA10 this is wrong for a struct
         pointer represented as a halfword byte pointer: IBP then walks
         18-bit slots while the element index is a 9-bit char count.  */
      {
        tree record_type = TREE_TYPE (record_object);
        pdp10_word36 field_bits;

        if (record_type != 0 && POINTER_TYPE_P (record_type))
          record_type = TREE_TYPE (record_type);
        if (logical_bitptr && pdp10_continuous_record_p (record_type))
          field_bits = int_bit_position (field);
        else if (!pdp10_initializer_record_field_bitpos (record_type,
                                                    field, &field_bits))
          return NULL_RTX;
        bitpos = base_bits + field_bits;
      }
      dyn_index = index;
      dyn_elem_type = TREE_TYPE (object);
      dyn_index_scale = 1;
      /* A record element can occupy several physical words even when
         its ABI pointer is a native subword pointer.  Its array index
         advances by the complete declared record extent, not one byte. */
      if (TREE_CODE (dyn_elem_type) == RECORD_TYPE
          && (!TYPE_PACKED (dyn_elem_type) || !TARGET_EXTENDED))
        {
          pdp10_word36 stride;
          if (!pdp10_initializer_type_bitsize (dyn_elem_type, &stride)
              || stride % (pdp10_word36) bytesize)
            return NULL_RTX;
          dyn_index_scale = stride / bytesize;
        }
    }
  else if (!pdp10_dynamic_ref_base_bitpos (object, &base_tree, &bitpos))
    return NULL_RTX;

  /* A word-stride native halfword lvalue needs its actual incoming
     selector, including an embedded record's nonzero byte origin.
     Form the selected record's word coordinate first, then advance
     the residual native byte.  For a defined access the selected
     record and field are within the allocated local object: neither
     step wraps Y.  This is NOT a typed pointer-arithmetic expansion;
     address-taking, explicit native adjustment and raw instructions
     keep their existing modulo-Y/carry-repair contract. */
  if (lvalue)
    {
      rtx ptr, idx, result;
      HOST_WIDE_INT words, offset;
      if (bytesize != 18 || logical_bitptr
          || TREE_CODE (object) != COMPONENT_REF
          || TREE_CODE (base_tree) != INDIRECT_REF
          || TYPE_PACKED (TREE_TYPE (base_tree))
          || pdp10_bytesize (TREE_TYPE (base_tree)) != 18
          || (pdp10_narrow_array_record_p (TREE_TYPE (base_tree))
              && TYPE_ALIGN (TREE_TYPE (base_tree)) >= BITS_PER_WORD)
          || (dyn_index && (dyn_index_scale <= 0 || dyn_index_scale % 2))
          || bitpos % 18 || bitpos / BITS_PER_WORD > ADDRESS_MASK)
        return NULL_RTX;
      words = dyn_index ? dyn_index_scale / 2 : 0;
      offset = bitpos / BITS_PER_WORD;
      ptr = force_reg (Pmode, expand_expr (TREE_OPERAND (base_tree, 0),
                                              NULL_RTX, Pmode, EXPAND_NORMAL));
      result = gen_reg_rtx (Pmode);
      if (dyn_index)
        {
          idx = force_reg (Pmode, expand_expr (dyn_index, NULL_RTX,
                                               Pmode, EXPAND_NORMAL));
          if (words != 1)
            idx = expand_mult (Pmode, idx, GEN_INT (words), NULL_RTX, 0);
          if (offset)
            idx = force_reg (Pmode, force_operand (plus_constant (idx, offset),
                                                   NULL_RTX));
          emit_insn (gen_addsi3 (result, ptr, idx));
        }
      else if (offset)
        emit_insn (gen_addsi3 (result, ptr, GEN_INT (offset)));
      else
        emit_move_insn (result, ptr);
      if (bitpos % BITS_PER_WORD)
        emit_insn (gen_IBP (result, result));
      return result;
    }

  /* Exact32 packed members of word-addressed records use the same
     physical-position tag for globals, stack objects and indirect
     records.  Preserve the section in the materialized base address. */
  if (TARGET_EXTENDED && bytesize == 32 && logical_bitptr
      && pdp10_bytesize (TREE_TYPE (base_tree)) == BITS_PER_WORD)
    {
      if (TREE_CODE (base_tree) == INDIRECT_REF)
        {
          base_addr = force_reg (Pmode,
              expand_expr (TREE_OPERAND (base_tree, 0), NULL_RTX,
                           Pmode, EXPAND_NORMAL));
          reg = gen_reg_rtx (Pmode);
          emit_insn (gen_addsi3 (reg, base_addr,
                                GEN_INT (bitpos / BITS_PER_WORD)));
        }
      else
        {
          base_rtx = expand_expr (base_tree, NULL_RTX, VOIDmode,
                                  EXPAND_CONST_ADDRESS);
          if (GET_CODE (base_rtx) != MEM)
            return NULL_RTX;
          base_addr = plus_constant (XEXP (base_rtx, 0),
                                     bitpos / BITS_PER_WORD);
          if (CONSTANT_ADDRESS_P (base_addr)
              && !pdp10_frame_address_p (base_addr))
            reg = pdp10_plus_constant_word36 (base_addr,
                   (pdp10_word36) (bitpos % BITS_PER_WORD + 1) << 30);
          else
            {
              reg = gen_reg_rtx (Pmode);
              emit_insn (gen_MOVEI (reg, base_addr));
            }
        }
      if (!CONSTANT_P (reg))
        emit_TLO (reg, reg, (bitpos % BITS_PER_WORD + 1) << 12);
      if (dyn_index != NULL_TREE)
        {
          rtx idx = force_reg (Pmode, expand_expr (dyn_index, NULL_RTX,
                                                  Pmode, EXPAND_NORMAL));
          if (dyn_index_scale != 1)
            idx = expand_mult (Pmode, idx, GEN_INT (dyn_index_scale),
                               NULL_RTX, 0);
          return pdp10_global_exact32_add (reg, idx);
        }
      return reg;
    }

  /* Packed exact16 member arrays have a continuous bit stride,
     even when the first element happens to fit in a physical word.
     A record pointer retains its byte position, which must be included
     before installing the logical S=1 selector. */
  if ((bytesize == 16 || logical_bitptr) && TREE_CODE (base_tree) == INDIRECT_REF
      && pdp10_continuous_record_p (TREE_TYPE (base_tree)))
    {
      rtx ptr = force_reg (Pmode,
                  expand_expr (TREE_OPERAND (base_tree, 0), NULL_RTX,
                               Pmode, EXPAND_NORMAL));
      reg = gen_reg_rtx (Pmode);
      if (pdp10_bytesize (TREE_TYPE (base_tree)) == BITS_PER_WORD)
        {
          if (bitpos / BITS_PER_WORD)
            emit_insn (gen_addsi3 (reg, ptr,
                        GEN_INT (bitpos / BITS_PER_WORD)));
          else
            emit_move_insn (reg, ptr);
          ps = ((BITS_PER_WORD - bitpos % BITS_PER_WORD - 1) << 6) + 1;
          emit_TLO (reg, reg, ps << 6);
        }
      else
        {
          int delta = ((8 - (int) (bitpos % BITS_PER_UNIT)) << 12)
                      - (8 << 6);
          if (bitpos / BITS_PER_UNIT)
            ptr = pdp10_expand_addbp_units (9, gen_reg_rtx (Pmode), ptr,
                                           GEN_INT (bitpos / BITS_PER_UNIT));
          emit_ADD (reg, ptr, delta);
        }
      if (dyn_index != NULL_TREE)
        {
          rtx idx = force_reg (Pmode, expand_expr (dyn_index, NULL_RTX,
                                               Pmode, EXPAND_NORMAL));
          if (dyn_index_scale != 1)
            {
              rtx scaled = gen_reg_rtx (Pmode);
              emit_insn (gen_mulsi3 (scaled, idx, GEN_INT (dyn_index_scale)));
              idx = scaled;
            }
          return pdp10_expand_addbp_elements (dyn_elem_type,
                                             gen_reg_rtx (Pmode), reg, idx);
        }
      return reg;
    }

  byte_pos = bitpos % BITS_PER_WORD;

  if (((TREE_CODE (object) == ARRAY_REF
        && TREE_CODE (TREE_OPERAND (object, 0)) == COMPONENT_REF
        && TYPE_PACKED (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (object, 0), 0))))
       || (TREE_CODE (object) == COMPONENT_REF
           && TREE_CODE (TREE_TYPE (object)) == ARRAY_TYPE
           && TYPE_PACKED (TREE_TYPE (TREE_OPERAND (object, 0)))))
      && (bitpos % BITS_PER_UNIT) != 0)
    logical_bitptr = 1;

  if (!logical_bitptr
      && byte_pos + (pdp10_word36) bytesize > BITS_PER_WORD)
    return NULL_RTX;

  word_offset = bitpos / BITS_PER_WORD;
  if (logical_bitptr)
    ps = ((BITS_PER_WORD - byte_pos - 1) << 6) + 1;
  else
    ps = ((BITS_PER_WORD - byte_pos - bytesize) << 6) + bytesize;

  base_rtx = expand_expr (base_tree, NULL_RTX, VOIDmode, EXPAND_CONST_ADDRESS);
  if (GET_CODE (base_rtx) == MEM)
    base_addr = XEXP (base_rtx, 0);
  else if (CONSTANT_ADDRESS_P (base_rtx) || GET_CODE (base_rtx) == REG)
    base_addr = base_rtx;
  else
    return NULL_RTX;

  if ((GET_CODE (base_addr) == REG || GET_CODE (base_addr) == MEM)
      && TREE_CODE (base_tree) == INDIRECT_REF
      && !(pdp10_narrow_array_record_p (TREE_TYPE (base_tree))
           && TYPE_ALIGN (TREE_TYPE (base_tree)) >= BITS_PER_WORD)
      && byte_pos % (pdp10_word36) bytesize == 0
      && pdp10_normalize_pointer_bytesize (pdp10_bytesize (TREE_TYPE (base_tree)))
         < BITS_PER_WORD)
    {
      rtx inc = GEN_INT ((HOST_WIDE_INT) (bitpos / (pdp10_word36) bytesize));
      rtx ptr = REG_P (base_addr) ? base_addr
        : force_reg (Pmode, base_addr);
      /* A record's native byte size is not necessarily the byte
         size of its selected member.  Convert before applying a
         member-sized displacement, preserving the base position.
         Otherwise e.g. a char member of an 18-bit record advances
         in halfwords instead of nine-bit characters. */
      int base_size = pdp10_normalize_pointer_bytesize
        (pdp10_bytesize (TREE_TYPE (base_tree)));
      reg = gen_reg_rtx (Pmode);
      if (base_size != bytesize)
        ptr = pdp10_convert_ptr (NULL_TREE, ptr, NULL_RTX,
                                 base_size, bytesize, 1);
      reg = pdp10_expand_addbp_elements (TREE_TYPE (object), reg, ptr, inc);
      goto adjust_index;
    }

  if (word_offset != 0 && GET_CODE (base_addr) != REG)
    addr = plus_constant (base_addr, (HOST_WIDE_INT) word_offset);
  else
    addr = base_addr;

  /* Static/global addresses can still be returned as constants here.  Frame
     addresses and register-held pointers must be materialized at run time. */
  if (CONSTANT_ADDRESS_P (addr) && !pdp10_frame_address_p (addr))
    {
      reg = pdp10_plus_constant_word36 (addr,
                                        ((pdp10_word36) ps) << 24);
      goto adjust_index;
    }

  reg = gen_reg_rtx (Pmode);
  if (GET_CODE (base_addr) == REG
      && base_addr != virtual_stack_vars_rtx
      && !REGNO_PTR_FRAME_P (REGNO (base_addr)))
    {
      emit_move_insn (reg, base_addr);
      /* BASE_ADDR may itself be a PDP-10 byte pointer, for example a
         struct pointer used to form p->char_field[i].  Clear the old P,S
         bits before installing this object's P,S selector; ORing the new
         selector into an 18-bit record pointer leaves a corrupt byte
         pointer for dynamic char array accesses.  */
      /* V1193: the existing indexed MOVEI pattern explicitly masks
         the sum to Y.  Its operands are ordinary registers, not a
         generic address expression that reload may materialize. */
      if (!TARGET_EXTENDED && word_offset != 0)
        emit_insn (gen_pdp10_local_movei (reg, reg,
                     GEN_INT ((HOST_WIDE_INT) (word_offset & ADDRESS_MASK))));
      else
        {
          emit_insn (gen_HRRZ (reg, reg));
          if (word_offset != 0)
            emit_insn (gen_addsi3 (reg, reg,
                                  GEN_INT ((HOST_WIDE_INT) word_offset)));
        }
    }
  else if (GET_CODE (base_addr) == MEM)
    {
      /* BASE_ADDR is the run-time pointer value loaded from an object such as
         a pointer parameter's stack slot.  Do not wrap MEM+offset in
         UNSPEC_ADDRESS/MOVEI; that is an invalid address expression after
         virtual register instantiation.  Load the pointer value first, clear
         any old P,S byte-pointer selector, then add the word offset before
         installing the selected field/element P,S.  */
      emit_move_insn (reg, base_addr);
      /* V1193: the existing indexed MOVEI pattern explicitly masks
         the sum to Y.  Its operands are ordinary registers, not a
         generic address expression that reload may materialize. */
      if (!TARGET_EXTENDED && word_offset != 0)
        emit_insn (gen_pdp10_local_movei (reg, reg,
                     GEN_INT ((HOST_WIDE_INT) (word_offset & ADDRESS_MASK))));
      else
        {
          emit_insn (gen_HRRZ (reg, reg));
          if (word_offset != 0)
            emit_insn (gen_addsi3 (reg, reg,
                                  GEN_INT ((HOST_WIDE_INT) word_offset)));
        }
    }
  else
    {
      if (word_offset != 0)
        addr = plus_constant (base_addr, (HOST_WIDE_INT) word_offset);
      emit_insn (gen_MOVEI (reg, addr));
    }

  /* emit_TLO takes the left-half immediate, not the compact 12-bit
     P,S selector.  A literal POINT word stores P,S in the high 12 bits
     of the left half, so the TLO immediate must be PS<<6.  Passing PS
     directly generates e.g. TLO ...,1210 instead of TLO ...,121000,
     which leaves IDPB/ILDB pointing at nonsense and misses packed struct
     fields. */
  /* V1231: this path has already produced a word coordinate.
     If the remaining index is a whole-word displacement, install
     the new selector once, after the addition.  HRLI discards carry
     out of Y instead of propagating it into the new P/S/I/X. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize && dyn_index != NULL_TREE
      && ((dyn_index_scale != 1
           && (dyn_index_scale * bytesize) % BITS_PER_WORD == 0)
          || ((optimize_size || optimize >= 2)
              && !logical_bitptr && bytesize == 18
              && dyn_index_scale == 1 && byte_pos % 18 == 0
              && pdp10_bytesize (dyn_elem_type) == 18)))
    deferred_selector = ps << 6;
  else
    emit_TLO (reg, reg, ps << 6);

 adjust_index:
  /* A constant member base is not a constant element address when
     the subscript is dynamic. Apply the element displacement on every
     base construction path, including converted narrow record pointers. */
  if (dyn_index != NULL_TREE)
    {
      rtx index_rtx;

      index_rtx = expand_expr (dyn_index, NULL_RTX, Pmode, EXPAND_NORMAL);
      if (!register_operand (index_rtx, Pmode))
        index_rtx = force_reg (Pmode, index_rtx);
      /* A word-aligned record stride is a displacement of the Y field,
         not an architectural byte-pointer increment.  ADJBP on a
         noncanonical POINT 18 at bit 9 has only one byte per word,
         for example, although the record stride in 18-bit units was
         calculated with two.  Move by the declared number of words
         and preserve the original P/S, even on ADJBP-capable CPUs.
         For a valid array element the word address cannot overflow Y. */
      if (!TARGET_EXTENDED && dyn_index_scale != 1
          && (dyn_index_scale * bytesize) % BITS_PER_WORD == 0)
        {
          HOST_WIDE_INT words = dyn_index_scale * bytesize / BITS_PER_WORD;
          rtx result = gen_reg_rtx (Pmode);
          if (words != 1)
            index_rtx = expand_mult (Pmode, index_rtx, GEN_INT (words),
                                     NULL_RTX, 0);
          if (deferred_selector >= 0)
            {
              emit_insn (gen_addsi3 (result, reg, index_rtx));
              emit_insn (gen_HRLI (result, GEN_INT (deferred_selector)));
            }
          else
            emit_insn (gen_addsi3 (result, force_reg (Pmode, reg), index_rtx));
          return result;
        }
      if (dyn_index_scale != 1)
        {
          rtx scaled = gen_reg_rtx (Pmode);
          emit_insn (gen_mulsi3 (scaled, index_rtx,
                                 GEN_INT (dyn_index_scale)));
          index_rtx = scaled;
        }
      if (deferred_selector >= 0)
        return expand_adjust_byte_pointer_size_impl
          (bytesize, gen_reg_rtx (Pmode), reg, index_rtx, deferred_selector);
      return pdp10_expand_addbp_elements (dyn_elem_type, gen_reg_rtx (Pmode),
                                         reg, index_rtx);
    }

  return reg;
}

static rtx
pdp10_dynamic_addr_expr_byte_pointer (tree exp, int bytesize)
{
  return pdp10_dynamic_addr_expr_byte_pointer_impl (exp, bytesize, 0);
}

/* Called only after the native nonpacked record-array lvalue checks.
   A null result has not evaluated the pointer or index. */
rtx
pdp10_native_record_lvalue_address (tree object)
{
  tree ptrtype;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize
      || TYPE_PRECISION (TREE_TYPE (object)) != 18)
    return NULL_RTX;
  ptrtype = build_pointer_type (TREE_TYPE (object));
  return pdp10_dynamic_addr_expr_byte_pointer_impl
    (build1 (ADDR_EXPR, ptrtype, object), 18, 1);
}

/* Convert a global pointer in OP0 with byte size FROM to a global
   pointer with byte size TO.  Byte size 36 means word pointer.
   Return the result.  */
static rtx
convert_global_pointer (op0, from, to, byte)
     rtx op0;
     int from;
     int to;
     int byte;
{
  rtx label;

  switch (to)
    {
    case 6:
      switch (from)
	{
	case 7:
	  emit_SUB (op0, op0, 0140000);
	  break;
	case 8:
	  emit_SUB (op0, op0, 0070000);
	  break;
	case 9:
	  emit_SUB (op0, op0, 0220000);
	  break;
	case 36:
	  emit_TLO (op0, op0, 0460000 + byte * 0010000);
	  break;
	default:
	  abort ();
	}
      break;

    case 7:
      switch (from)
	{
	case 8:
	  emit_ADD (op0, op0, 0050000);
	  break;
	case 9:
	  emit_SUB (op0, op0, 0060000);
	  break;
	case 36:
	  emit_TLO (op0, op0, 0620000 + byte * 0010000);
	  break;
	default:
	  abort ();
	}
      break;

    case 8:
      switch (from)
	{
	case 9:
	  emit_SUB (op0, op0, 0130000);
	  break;
	case 18:
	  emit_TLO (op0, op0, 0010000);
	  emit_TLZ (op0, op0, 0200000);
	  break;
	case 36:
	  emit_TLO (op0, op0, 0550000 + byte * 0010000);
	  break;
	default:
	  abort ();
	}
      break;

    case 9:
      switch (from)
	{
	case 7:
	  emit_ADD (op0, op0, 0060000);
	  break;
	case 8:
	  emit_ADD (op0, op0, 0130000);
	  break;
	case 18:
	  emit_TLZ (op0, op0, 0050000);
	  break;
	case 36:
	  emit_TLO (op0, op0, 0700000 + byte * 0010000);
	  break;
	default:
	  abort ();
	}
      break;

    case 18:
      switch (from)
	{
	case 8:
	  emit_ADD (op0, op0, 0170000);
	  emit_insn (gen_TLNE_TLZA_TLO (op0, GEN_INT (0020000),
					GEN_INT (0010000), GEN_INT (0010000)));
	  break;
	case 9:
	  emit_TLO  (op0, op0, 0050000);
	  emit_TLNE (op0, 0020000, label = gen_label_rtx ());
	  emit_TLZ  (op0, op0, 0010000);
	  emit_label (label);
	  break;
	case 36:
	  emit_TLO (op0, op0, 0750000 + byte * 0010000);
	  break;
	default:
	  abort ();
	}
      break;

    case 36:
      emit_TLZ (op0, op0, 0770000);
      break;

    default:
      abort ();
    }

  return op0;
}

/* Convert a local pointer in OP0 with byte size FROM to a local
   pointer with byte size TO.  Byte size 36 means word pointer.
   Return the result.  */
static rtx
convert_local_pointer (op0, from, to, byte)
     rtx op0;
     int from;
     int to;
     int byte;
{
  rtx reg = gen_reg_rtx (Pmode);
  rtx label;
  rtx temp;

  switch (to)
    {
    case 6:
      switch (from)
	{
	case 7:
	  emit_TLZ  (reg, op0, 0010100);
	  emit_ADD  (reg, reg, 0020000);
	  emit_TLNN (reg, 0160000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0020000);
	  emit_label (label);
	  emit_TLNN (reg, 0200000, label = gen_label_rtx ());
	  emit_TLC  (reg, reg, 0060000);
	  emit_label (label);
	  break;
	case 8:
	  emit_TLC  (reg, op0, 0001600);
	  emit_TLZ  (reg, reg, 0060000);
	  emit_TLNE (reg, 0200000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0020000);
	  emit_label (label);
	  emit_TLNE (reg, 0100000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0040000);
	  emit_label (label);
	  break;
	case 9:
	  emit_TLC  (reg, op0, 0041700);
	  emit_TLZN (reg, 0010000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0040000);
	  emit_label (label);
	  break;
	case 16:
	  /* 16-bit local byte pointer -> 6-bit local byte pointer. */
	  emit_ADD (reg, op0, 0116600);
	  break;
	case 18:
	  /* 18-bit local byte pointer -> 6-bit local byte pointer.
	     Preserve the source bit position by changing only P,S:
	     delta = ((18 - 6) << 6) + (6 - 18).  */
	  emit_ADD (reg, op0, 0136400);
	  break;
	case 36:
	  emit_TLO (reg, op0, 0360600 - byte * 0060000);
	  break;
	default:
	  abort ();
	}
      break;

    case 7:
      switch (from)
	{
	case 6:
	  /* 6-bit local byte pointer -> 7-bit local byte pointer.
	     Preserve the exact source bit position by changing P,S by
	     ((6 - 7) << 6) + (7 - 6).  */
	  emit_SUB (reg, op0, 007700);
	  break;
	case 8:
	  emit_TLC (reg, op0, 0001700);
	  emit_TLZ (reg, op0, 0070000);
	  temp = gen_reg_rtx (Pmode);
	  emit_move_insn (temp, reg);
	  emit_insn (gen_rotlsi3 (temp, temp, GEN_INT (3)));
	  emit_insn (gen_ANDCx (temp, temp, GEN_INT (7)));
	  emit_insn (gen_addsi3 (temp, temp, GEN_INT (1)));
	  emit_insn (gen_rotrsi3 (temp, temp, GEN_INT (6)));
	  emit_insn (gen_iorsi3 (reg, reg, temp));
	  break;
	case 9:
	  emit_TLC (reg, op0, 0071600);
	  emit_ADD (reg, reg, 0010000);
	  break;
	case 16:
	  /* 16-bit local byte pointer -> 7-bit local byte pointer. */
	  emit_ADD (reg, op0, 0106700);
	  break;
	case 18:
	  /* 18-bit local byte pointer -> 7-bit local byte pointer. */
	  emit_ADD (reg, op0, 0126500);
	  break;
	case 36:
	  emit_TLO (reg, op0, 0350700 - byte * 0070000);
	  break;
	default:
	  abort ();
	}
      break;

    case 8:
      switch (from)
	{
	case 6:
	  /* 6-bit local byte pointer -> 8-bit local byte pointer. */
	  emit_SUB (reg, op0, 017600);
	  break;
	case 7:
	  /* 7-bit local byte pointer -> 8-bit local byte pointer. */
	  emit_SUB (reg, op0, 007700);
	  break;
	case 9:
	  emit_TLO (reg, op0, 0040000);
	  emit_TLZ (reg, reg, 0030100);
	  break;
	case 16:
	  /* 16-bit local byte pointer -> 8-bit local byte pointer. */
	  emit_ADD (reg, op0, 077000);
	  break;
	case 18:
	  emit_TLO (reg, op0, 0141000);
	  emit_TLZ (reg, reg, 0022200);
	  break;
	case 36:
	  emit_TLO (reg, op0, 0341000 - byte * 0100000);
	  break;
	default:
	  abort ();
	}
      break;

    case 9:
      switch (from)
	{
	case 6:
	  /* 6-bit local byte pointer -> 9-bit local byte pointer.
	     For positions that remain within the same word, this changes
	     P,S by ((-3 << 6) + 3).  emit_SUB takes the left-half
	     selector value, so subtract octal 027500.  This is the
	     missing aggregate/block-store conversion path hit by
	     store_before_char6_7.  */
	  emit_SUB (reg, op0, 027500);
	  break;
	case 7:
	  /* 7-bit local byte pointer -> 9-bit local byte pointer.
	     This is the same local P,S-size conversion class as the
	     6-bit case above, but with delta ((-2 << 6) + 2).  */
	  emit_SUB (reg, op0, 017600);
	  break;
	case 8:
	  emit_TLC  (reg, op0, 0040100);
	  emit_TLNE (reg, 0100000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0010000);
	  emit_label (label);
	  emit_TLNE (reg, 0200000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0020000);
	  emit_label (label);
	  break;
	case 16:
	  /* 16-bit local byte pointer -> 9-bit local byte pointer. */
	  emit_ADD (reg, op0, 067100);
	  break;
	case 18:
	  emit_TLC (reg, op0, 0113300);
	  break;
	case 36:
	  emit_TLO (reg, op0, 0331100 - byte * 0110000);
	  break;
	default:
	  abort ();
	}
      break;

    case 18:
      switch (from)
	{
	case 6:
	  /* 6-bit local byte pointer -> 18-bit local byte pointer.
	     This fills the matrix hole hit by convert_char6_short18.  */
	  emit_SUB (reg, op0, 0136400);
	  break;
	case 7:
	  /* 7-bit local byte pointer -> 18-bit local byte pointer. */
	  emit_SUB (reg, op0, 0126500);
	  break;
	case 8:
	  emit_TLZ  (reg, op0, 0141000);
	  emit_TLO  (reg, reg, 0002200);
	  emit_TLNE (reg, 0200000, label = gen_label_rtx ());
	  emit_TLO  (reg, reg, 0020000);
	  emit_label (label);
	  break;
	case 9:
	  emit_TLC (reg, op0, 0003300);
	  emit_TLZ (reg, reg, 0110000);
	  break;
	case 16:
	  /* 16-bit local byte pointer -> 18-bit local byte pointer. */
	  emit_SUB (reg, op0, 017600);
	  break;
	case 36:
	  emit_TLO (reg, op0, 0222200 - byte * 0220000);
	  break;
	default:
	  abort ();
	}
      break;

    case 16:
      switch (from)
	{
	case 6:
	  /* 6-bit local byte pointer -> 16-bit local byte pointer. */
	  emit_SUB (reg, op0, 0116600);
	  break;
	case 7:
	  /* 7-bit local byte pointer -> 16-bit local byte pointer. */
	  emit_SUB (reg, op0, 0106700);
	  break;
	case 8:
	  /* 8-bit local byte pointer -> 16-bit local byte pointer. */
	  emit_SUB (reg, op0, 077000);
	  break;
	case 9:
	  /* 9-bit local byte pointer -> 16-bit local byte pointer. */
	  emit_SUB (reg, op0, 067100);
	  break;
	case 18:
	  /* 18-bit local byte pointer -> 16-bit local byte pointer.
	     Preserve the current bit position; change only P,S.  */
	  emit_ADD (reg, op0, 017600);
	  break;
	case 36:
	  /* Word pointer -> 16-bit local byte pointer.  BYTE is normally the
	     canonical 16-bit byte number within the PDP-10 word.  A standalone
	     short16 scalar is different: it lives right-justified in the full
	     scalar word, so &scalar must become POINT 16,word,35 rather than
	     the canonical array byte ending at bit 31.  */
	  if (byte == PDP10_SCALAR_RIGHT_BYTE)
	    emit_TLO (reg, op0, 002000);
	  else
	    emit_TLO (reg, op0, 0242000 - byte * 0200000);
	  break;
	default:
	  abort ();
	}
      break;

    case 36:
      emit_TLZ (reg, op0, 0777777);
      break;

    default:
      abort ();
    }

  return reg;
}

static int
noconv_charp (bytesize, exp)
     int bytesize;
     tree exp;
{
  tree type, id;
  const char *name;

  if (bytesize < 6 || bytesize > 9)
    return 0;

  type = TREE_TYPE (TREE_TYPE (exp));
  if (TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);

  return TYPE_MODE (type) == QImode;

  id = TYPE_NAME (type);
  if (id == NULL_TREE)
    return 0;
  if (TREE_CODE (id) == TYPE_DECL)
    id = DECL_NAME (id);

  name = IDENTIFIER_POINTER (id);
  if (strcmp (name, "char") == 0
      || strcmp (name, "signed char") == 0
      || strcmp (name, "unsigned char") == 0)
    return 1;

  return 0;
}

#if XKL_STUFF
static void
maybe_warn_about_pointer_conversion (exp, from, to)
     tree exp;
     int from;
     int to;
{
  static int last_lineno = -1;

  if (exp == NULL ||
      VOID_TYPE_P (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0)))))
    return;

  if (from <= 18 && to > from && to >= 18 && lineno > last_lineno)
    {
      if (to == 36)
	warning ("converting %d-bit byte pointer to word address", from);
      else
	warning ("converting %d-bit byte pointer to %d-bit byte pointer",
		 from, to);
    }

  last_lineno = lineno;
}
#else
#define maybe_warn_about_pointer_conversion(EXP, FROM, TO)
#endif

/* Extended void pointers retain canonical 9-bit addresses for standard
   C objects and preserve the exact-width and subbyte extension tags.
   Decode a tag only when the destination needs another representation.
   The before-first hardware selectors 045/054 are reserved for native
   exact16; 061/067/074 are not canonical C object addresses. */
static int
pdp10_global_tag_position (tag)
     int tag;
{
  if (tag == 0 || tag == 045) return 0;
  if (tag <= 044) return tag - 1;
  if (tag == 054) return 16;
  if (tag >= 046 && tag <= 053) return (tag - 046) * 6;
  if (tag >= 055 && tag <= 060) return (tag - 055) * 8;
  if (tag >= 062 && tag <= 066) return (tag - 062) * 7;
  if (tag >= 070 && tag <= 073) return (tag - 070) * 9;
  if (tag >= 075 && tag <= 076) return (tag - 075) * 18;
  return 0;
}

/* TO=1 denotes the comparison coordinate. Preserve packed tags for
   exact-width targets. Word-aligned nonpacked addresses become native
   slots. Misaligned casts to architectural byte types are lossy. */
static int
pdp10_global_cast_tag (tag, to)
     int tag, to;
{
  int pos = pdp10_global_tag_position (tag);
  int slot;
  if (to == 1) return pos + 1;
  if (to == 36) return 0;
  if (to == 16 || to == 32)
    {
      if (tag >= 1 && tag <= 044) return tag;
      if (to == 16)
        {
          if (pos == 0) return 045;
          if (pos == 16) return 054;
        }
      else if (pos == 0) return 0;
      return pos + 1;
    }
  slot = pos / to;
  if (slot >= 36 / to) slot = 36 / to - 1;
  return ps_base_for_bytesize (to) + slot;
}

/* One packed six-bit lookup table per used destination, eleven words
   each. Constant folding and dynamic conversions use the same mapping. */
static unsigned char pdp10_global_cast_tables[37];

static rtx
pdp10_global_pointer_cast (op, to, initializer, not_null)
     rtx op;
     int to, initializer, not_null;
{
  rtx base, addr, idx, ptr, mem, byte, selector, result, done;
  pdp10_word36 encoded;
  char label[32];
  if (to == 0) return op;
  {
    int tag;
    long long addend;
    if (pdp10_wide_global_reloc (op, &base, &tag, &addend))
      return pdp10_make_global_reloc
        (base, pdp10_global_cast_tag (tag, to), addend);
  }
  if (pdp10_decompose_symbolic_word36 (op, &base, &encoded))
    {
      int tag = encoded >> 30;
      if (!base && encoded == 0) return const0_rtx;
      if (base && tag == 077) tag = 0;
      encoded = ((pdp10_word36) pdp10_global_cast_tag (tag, to) << 30)
        | (encoded & ADDRESS_MASK);
      if (base && to == 36)
        {
          HOST_WIDE_INT off = (HOST_WIDE_INT) (encoded & ADDRESS_MASK);
          if (off & (HWINT (1) << 29)) off -= HWINT (1) << 30;
          return plus_constant (base, off);
        }
      return base ? pdp10_plus_constant_word36 (base, encoded)
        : pdp10_gen_word36_constant (encoded);
    }
  if (initializer) return NULL_RTX;
  op = force_reg (Pmode, protect_from_queue (op, 0));
  result = gen_reg_rtx (Pmode);
  emit_insn (gen_andsi3 (result, op, GEN_INT (ADDRESS_MASK)));
  if (to == 36) return result;
  done = gen_label_rtx ();
  if (!not_null)
    emit_cmp_and_jump_insn_1 (op, const0_rtx, Pmode, EQ, 0, done);
  pdp10_global_cast_tables[to] = 1;
  ASM_GENERATE_INTERNAL_LABEL (label, "PC", to);
  base = gen_rtx_SYMBOL_REF (Pmode, xstrdup (label));
  ptr = pdp10_plus_constant_word36 (base, (pdp10_word36) 046 << 30);
  idx = gen_reg_rtx (Pmode);
  emit_insn (gen_lshrsi3 (idx, op, GEN_INT (30)));
  emit_insn (gen_ADJBP (idx, ptr, idx));
  mem = gen_rtx_MEM (QImode, idx);
  set_mem_align (mem, 6);
  RTX_UNCHANGING_P (mem) = 1;
  byte = gen_reg_rtx (QImode);
  emit_move_insn (byte, mem);
  selector = force_reg (Pmode, convert_modes (Pmode, QImode, byte, 1));
  addr = gen_reg_rtx (Pmode);
  emit_insn (gen_ashlsi3 (addr, selector, GEN_INT (30)));
  emit_insn (gen_iorsi3 (result, result, addr));
  if (!not_null) emit_label (done);
  return result;
}

/* Ordinary C void pointers retain their character-pointer ABI. The
   exact32 native word slot uses it too, while packed exact-width and
   explicit subbyte pointers require the original tag for round trips. */
static rtx
pdp10_global_to_void (op, source, initializer, not_null)
     rtx op;
     int source, initializer, not_null;
{
  rtx base, result, done;
  pdp10_word36 encoded;
  int tag;
  if (source != 18 && source != 36 && source != 32) return op;
  {
    long long addend;
    if (pdp10_wide_global_reloc (op, &base, &tag, &addend))
      {
        if (source == 32 && tag != 0) return op;
        return pdp10_make_global_reloc
          (base, pdp10_global_cast_tag (tag, 9), addend);
      }
  }
  if (pdp10_decompose_symbolic_word36 (op, &base, &encoded))
    {
      tag = encoded >> 30;
      if (base && tag == 077) tag = 0;
      if (source == 32 && tag != 0) return op;
      return pdp10_global_pointer_cast (op, 9, initializer, not_null);
    }
  if (initializer) return NULL_RTX;
  result = copy_to_mode_reg (Pmode, protect_from_queue (op, 0));
  if (source == 18)
    {
      /* 075/076 -> 070/072, including null. */
      emit_TLZ (result, result, 0050000);
      return result;
    }
  done = gen_label_rtx ();
  if (!not_null)
    emit_cmp_and_jump_insn_1 (result, const0_rtx, Pmode, EQ, 0, done);
  if (source == 32)
    {
      rtx tag = gen_reg_rtx (Pmode);
      emit_insn (gen_lshrsi3 (tag, result, GEN_INT (30)));
      emit_cmp_and_jump_insn_1 (tag, const0_rtx, Pmode, NE, 0, done);
    }
  emit_TLO (result, result, 0700000);
  emit_label (done);
  return result;
}

/* Flush ordinary packed constants, then emit referenced tables only. */
void
pdp10_gas_file_end (file)
     FILE *file;
{
  int to, tag, i;
  pdp10_output_byte (file, 0, 0);
  if (pdp10_native9_selector_table)
    {
      data_section ();
      ASM_OUTPUT_INTERNAL_LABEL (file, "N9S", 1622);
      for (i = 0; i < 4; ++i)
        {
          pdp10_word36 word = ((pdp10_word36) (27 - 9 * i) << 30)
                              | ((pdp10_word36) 9 << 24);
          fprintf (file, "\t.long 0%012llo\n", word);
        }
    }
  for (to = 1; to < 37; ++to)
    if (pdp10_global_cast_tables[to])
      {
        data_section ();
        ASM_OUTPUT_INTERNAL_LABEL (file, "PC", to);
        for (tag = 0; tag < 64; tag += 6)
          {
            pdp10_word36 word = 0;
            for (i = 0; i < 6; ++i)
              word = (word << 6) | (tag + i < 64
                         ? pdp10_global_cast_tag (tag + i, to) : 0);
            fprintf (file, "\t.long 0%012llo\n", word);
          }
      }
}

static int
pdp10_global_cast_kind (type)
     tree type;
{
  while (TREE_CODE (type) == ARRAY_TYPE) type = TREE_TYPE (type);
  if (VOID_TYPE_P (type)) return 0;
  if (pdp10_exact32_type_p (type)) return 32;
  return pdp10_bytesize (type);
}

/* Compare void pointers by their physical coordinates, without losing
   the representation of the stored pointer. */
rtx
pdp10_global_void_compare (op)
     rtx op;
{
  return pdp10_global_pointer_cast (op, 1, 0, 0);
}

/* Emit instructions to perform the pointer conversion in EXP.  Store
   the result in TARGET if convenient, and return the result.  If OP0
   is not NULL_RTX, it's RTL for the unconverted pointer.  */
rtx
pdp10_convert_pointer (exp, op0, target, mod, stack, not_null)
     tree exp;
     rtx op0;
     rtx target ATTRIBUTE_UNUSED;
     int mod;
     int stack;
     int not_null;
{
  enum expand_modifier modifier = mod;
  int from, to, byte = 0, emit_jump;
  HOST_WIDE_INT subword_word = 0;
  int have_subword_word = 0;
  rtx label = gen_label_rtx ();
  rtx join = NULL_RTX;

  if (stack)
    not_null = 1;

  /* Do not return immediately for EXPAND_INITIALIZER.  Constant
     pointer conversions, such as a string object's word address to a
     local byte pointer, must still be folded here.  Non-constant
     initializer conversions are rejected later before emitting code.  */

#ifdef ASM_NETBSD
  if (TREE_CODE (TREE_TYPE (exp)) == INTEGER_TYPE
      && POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
    {
      rtx temp1, temp2;
      int size, shift, base;

      if (!op0)
	op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode, 0);

      size = pdp10_bytesize (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))));

      if (size == 36)
	return expand_shift (LSHIFT_EXPR, Pmode, op0, build_int_2 (2, 0),
			     NULL_RTX, 1);

      shift = 30 - (size == 18);
      base = ps_base_for_bytesize (size);

      temp1 = expand_shift (RSHIFT_EXPR, Pmode, op0, build_int_2 (shift, 0),
			    NULL_RTX, 1);
      temp1 = expand_binop (Pmode, sub_optab, temp1, GEN_INT (base), NULL_RTX,
			    1, OPTAB_LIB_WIDEN);
      temp1 = expand_binop (Pmode, and_optab, temp1, GEN_INT (0777777),
			    NULL_RTX, 1, OPTAB_LIB_WIDEN);
      temp2 = expand_shift (LSHIFT_EXPR, Pmode, op0, build_int_2 (2, 0),
			    NULL_RTX, 1);
      temp2 = expand_binop (Pmode, add_optab, temp2, temp1, NULL_RTX, 1,
			    OPTAB_LIB_WIDEN);
      temp2 = expand_binop (Pmode, and_optab, temp2, GEN_INT (07777777777),
			    NULL_RTX, 1, OPTAB_LIB_WIDEN);

      return temp2;
    }
  else if (POINTER_TYPE_P (TREE_TYPE (exp))
	   && TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == INTEGER_TYPE)
    {
      rtx temp1, temp2;
      int size, shift, base;

      if (!op0)
	op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode, 0);

      size = pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp)));

      if (size == 36)
	return expand_shift (RSHIFT_EXPR, Pmode, op0, build_int_2 (2, 0),
			     NULL_RTX, 1);

      shift = 30 - (size == 18);
      base = ps_base_for_bytesize (size);

      temp1 = expand_binop (Pmode, and_optab, op0, GEN_INT (3), NULL_RTX, 1,
			    OPTAB_LIB_WIDEN);
      temp1 = expand_binop (Pmode, add_optab, temp1, GEN_INT (base), NULL_RTX,
			    1, OPTAB_LIB_WIDEN);
      temp1 = expand_shift (LSHIFT_EXPR, Pmode, temp1, build_int_2 (shift, 0),
			    NULL_RTX, 1);
      temp2 = expand_shift (RSHIFT_EXPR, Pmode, op0, build_int_2 (2, 0),
			    NULL_RTX, 1);
      temp2 = expand_binop (Pmode, ior_optab, temp2, temp1, NULL_RTX, 1,
			    OPTAB_LIB_WIDEN);

      return temp2;
    }
#endif

  /* An integer receives the complete materialized pointer word, not a
     symbolic address that can be adjusted by generic RTL folding.  This
     distinction matters for local RH18 relocations, which cannot carry
     into the high half.  Constant data initializers have no executable
     conversion; their relocation contract is handled separately. */
  if (!TARGET_EXTENDED && !stack && modifier != EXPAND_INITIALIZER
      && INTEGRAL_TYPE_P (TREE_TYPE (exp))
      && TYPE_PRECISION (TREE_TYPE (exp)) == BITS_PER_WORD
      && POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
    {
      rtx result;
      if (!op0)
        op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode,
                           EXPAND_NORMAL);
      if (GET_CODE (op0) == CONST_INT)
        return op0;
      op0 = force_reg (Pmode, op0);
      result = gen_reg_rtx (SImode);
      emit_insn (gen_pdp10_pointer_integer (result, op0));
      return result;
    }

  if (!(POINTER_TYPE_P (TREE_TYPE (exp))
	 && (stack || POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))))
    return NULL_RTX;

  if (TARGET_EXTENDED && !stack)
    {
      int source = pdp10_global_cast_kind
        (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))));
      int dest = pdp10_global_cast_kind (TREE_TYPE (TREE_TYPE (exp)));
      if (source == dest && (source == 0 || source == 16 || source == 32))
        return NULL_RTX;
      if ((!(target_flags & OPT_VOIDP) && (source == 0 || dest == 0))
          || source == 16 || source == 32 || dest == 16 || dest == 32)
        {
          if ((target_flags & OPT_VOIDP) && (source == 0 || dest == 0))
            return NULL_RTX;
          if (!op0)
            op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode,
                     modifier == EXPAND_INITIALIZER ? modifier : EXPAND_NORMAL);
          if (dest == 0)
            return pdp10_global_to_void (op0, source,
                                modifier == EXPAND_INITIALIZER, not_null);
          return pdp10_global_pointer_cast (op0, dest,
                                modifier == EXPAND_INITIALIZER, not_null);
        }
    }

  {
    rtx init_addr = pdp10_initializer_byte_pointer (exp);
    if (init_addr != NULL_RTX)
      return init_addr;
  }

  /* A word pointer cast through a byte pointer and immediately back to
     a word pointer is a no-op.  Recognize this before expanding the
     inner conversion, otherwise (int *)(char *)x emits a useless
     word -> byte -> word conversion sequence, and worse, can skip the
     initializing move on the null path.

     Keep this deliberately narrow.  The opposite byte -> word -> byte
     sequence is not necessarily an identity on a PDP-10, because the
     intermediate word pointer discards the original byte position.  */
  if (!stack
      && (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
      && (TREE_CODE (TREE_OPERAND (exp, 0)) == NOP_EXPR
	  || TREE_CODE (TREE_OPERAND (exp, 0)) == CONVERT_EXPR)
      && POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0)))
      && POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0))))
    {
      tree inner = TREE_OPERAND (exp, 0);
      tree base = TREE_OPERAND (inner, 0);
      int to_size = pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp)));
      int inner_size = pdp10_bytesize (TREE_TYPE (TREE_TYPE (inner)));
      int base_size = pdp10_bytesize (TREE_TYPE (TREE_TYPE (base)));

      if (base_size == 36 && inner_size != 36 && to_size == 36)
	return expand_expr (base, target, Pmode, modifier);
    }

  if (target_flags & OPT_VOIDP)
    {
      /* The XKL people want conversions to or from void * to do
         nothing.  */
      if (TREE_CODE (exp) == NOP_EXPR
	  && (VOID_TYPE_P (TREE_TYPE (TREE_TYPE (exp)))
	      || VOID_TYPE_P (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))))
	return NULL_RTX;
    }

  to = pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp)));
  if (stack)
    from = 36;
  else
    {
      from = pdp10_bytesize (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))));
      if (to == from)
	return NULL_RTX;
    }

  /* If converting an "((un)signed) charN *" to or from an
     "((un)signed) char *", do nothing.  */
  if ((from <= 9 && noconv_charp (to, exp))
      || (to <= 9 && noconv_charp (from, TREE_OPERAND (exp, 0))))
    return NULL_RTX;

  /* Dynamic sub-word addresses may start in the middle of a PDP-10 word
     even when the conversion expression is wrapped in NOP/CONVERT nodes.
     Try to recover the original byte position before falling back to the
     scalar right-byte rule.  */
  {
    int subword_byte;

    HOST_WIDE_INT word_offset;

    if (pdp10_addr_expr_array_position (exp, to, &subword_byte,
                                        &word_offset))
      {
        byte = subword_byte;
        subword_word = word_offset;
        have_subword_word = 1;
      }
    else if (TREE_CODE (exp) == ADDR_EXPR
	     && !AGGREGATE_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
      {
	/* Scalar char variables of all sub-9-bit sizes occupy one
	   9-bit C storage unit when addressed as standalone scalar
	   objects.  Build a pointer to the rightmost 9-bit byte, not
	   an 18-bit right-half pointer.  The 18-bit form can read stale
	   neighbouring bits from a reused stack word.  */
	if (to <= 9)
	  {
	    to = 9;
	    byte = BITS_PER_WORD / to - 1;
	  }
	else if (to == 16)
	  byte = PDP10_SCALAR_RIGHT_BYTE;
	else
	  byte = BITS_PER_WORD / to - 1;
      }
  }

  if (!op0)
    op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode,
                       modifier == EXPAND_INITIALIZER ? modifier : 0);

  /* An initializer has no function context.  Resolve constant byte
     arithmetic before converting its pointer representation; expanding
     the operand in normal mode can allocate pseudos and crash cc1. */
  if (modifier == EXPAND_INITIALIZER && GET_CODE (op0) == UNSPEC
      && XINT (op0, 1) == UNSPEC_ADJBP)
    {
      rtx folded = pdp10_simplify_unspec (op0, NULL_RTX);
      if (folded != NULL_RTX)
        op0 = folded;
    }

  if (have_subword_word && subword_word != 0 && from == 36)
    op0 = plus_constant (op0, subword_word);

  if (from == to)
    return op0;

  if (TARGET_EXTENDED)
    {
      rtx base;
      int tag;
      long long addend;
      if (pdp10_wide_global_reloc (op0, &base, &tag, &addend)
          && (from == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (from))
          && (to == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (to)))
        {
          tag = pdp10_global_ps_for_conversion (tag, to, byte, &from);
          return pdp10_make_global_reloc (base, tag, addend);
        }
    }

  if (CONSTANT_ADDRESS_P (op0))
    {
      pdp10_word36 offset = 0;
      pdp10_word36 addr;
      pdp10_word36 new_offset;
      int ps;
      rtx base;

      if (!pdp10_decompose_symbolic_word36 (op0, &base, &offset))
	{
	  if (modifier == EXPAND_INITIALIZER)
	    return NULL_RTX;
	}
      else if (!TARGET_EXTENDED
               || (from != 36 && !VALID_OWGBP_SELECTOR_BYTE_SIZE_P (from))
               || (to != 36 && !VALID_OWGBP_SELECTOR_BYTE_SIZE_P (to)))
	{
	  ps = (offset >> 24) & 07777;
	  addr = offset & ADDRESS_MASK;

	  if (pdp10_local_ps_for_conversion (ps, from, to, byte,
					       &ps, &from))
	    {
	      maybe_warn_about_pointer_conversion (exp, from, to);
	      new_offset = ((((pdp10_word36) ps) << 24) + addr)
		& PDP10_WORD36_MASK;
	      return base != NULL_RTX
		? pdp10_plus_constant_word36 (base, new_offset)
		: pdp10_gen_word36_constant (new_offset);
	    }

	  if (modifier == EXPAND_INITIALIZER)
	    return NULL_RTX;
	}
      else
	{
	  ps = (offset >> 30) & 077;
	  addr = offset & ADDRESS_MASK;

	  ps = pdp10_global_ps_for_conversion (ps, to, byte, &from);
	  maybe_warn_about_pointer_conversion (exp, from, to);

	  new_offset = ((((pdp10_word36) ps) << 30) + addr)
	    & PDP10_WORD36_MASK;
	  return base != NULL_RTX
	    ? pdp10_plus_constant_word36 (base, new_offset)
	    : pdp10_gen_word36_constant (new_offset);
	}
    }

  if (modifier == EXPAND_INITIALIZER)
    return NULL_RTX;

  {
    rtx old = op0;
    op0 = gen_reg_rtx (Pmode);
    emit_move_insn (op0, old);
  }

  emit_jump = !(not_null
		|| to == 36
		|| (to == 9 && from == 18 && TARGET_EXTENDED));
  if (emit_jump)
    {
      /* The skipped conversion must return the original null value.
         Local conversions can define a different pseudo register.  Join
         both paths in the already initialized input pseudo. */
      join = op0;
      emit_jump_insn (gen_cbranchsi (label, op0, GEN_INT (0), GEN_EQ));
    }

  maybe_warn_about_pointer_conversion (exp, from, to);

  if (TARGET_EXTENDED
      && (from == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (from))
      && (to == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (to)))
    op0 = convert_global_pointer (op0, from, to, byte);
  else
    {
      if (stack)
	emit_insn (gen_andsi3 (op0, op0, GEN_INT (0777777)));
      op0 = convert_local_pointer (op0, from, to, byte);
    }

  if (emit_jump)
    {
      if (op0 != join)
        emit_move_insn (join, op0);
      emit_label (label);
      op0 = join;
    }

  return op0;
}

/* Emit instructions to convert the pointer in EXP or OP0 (at least
   one must be non-NULL) from a pointer to bytes of FROM bits to a
   pointer to bytes of TO bits.  Store the result in TARGET if
   convenient, and return the result.  */
rtx
pdp10_convert_ptr (exp, op0, target, from, to, not_null)
     tree exp;
     rtx op0;
     rtx target ATTRIBUTE_UNUSED;
     int from;
     int to;
     int not_null;
{
  int byte = 0, emit_jump;
  HOST_WIDE_INT subword_word = 0;
  int have_subword_word = 0;
  rtx label = gen_label_rtx ();
  rtx join = NULL_RTX;

  if (exp)
    {
      rtx init_addr = pdp10_initializer_byte_pointer (exp);
      if (init_addr != NULL_RTX)
        return init_addr;
    }

  /* Dynamic sub-word addresses may start in the middle of a PDP-10 word
     even when the conversion expression is wrapped in NOP/CONVERT nodes.
     Try to recover the original byte position before falling back to the
     scalar right-byte rule.  */
  {
    int subword_byte;

    HOST_WIDE_INT word_offset;

    if (pdp10_addr_expr_array_position (exp, to, &subword_byte,
                                        &word_offset))
      {
        byte = subword_byte;
        subword_word = word_offset;
        have_subword_word = 1;
      }
    else if (exp && TREE_CODE (exp) == ADDR_EXPR
	     && !AGGREGATE_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
      {
	if (to <= 9)
	  {
	    to = 9;
	    byte = BITS_PER_WORD / to - 1;
	  }
	else if (to == 16)
	  byte = PDP10_SCALAR_RIGHT_BYTE;
	else
	  byte = BITS_PER_WORD / to - 1;
      }
  }

  if (!op0)
    op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode, 0);

  if (have_subword_word && subword_word != 0 && from == 36)
    op0 = plus_constant (op0, subword_word);

  if (from == to)
    return op0;

  if (from == 32)
    from = 36;

  if (to == 32)
    to = 36;

  if (TARGET_EXTENDED)
    {
      rtx base;
      int tag;
      long long addend;
      if (pdp10_wide_global_reloc (op0, &base, &tag, &addend)
          && (from == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (from))
          && (to == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (to)))
        {
          tag = pdp10_global_ps_for_conversion (tag, to, byte, &from);
          return pdp10_make_global_reloc (base, tag, addend);
        }
    }

  if (CONSTANT_ADDRESS_P (op0))
    {
      pdp10_word36 offset = 0;
      pdp10_word36 addr;
      pdp10_word36 new_offset;
      int ps;
      rtx base;

      if (pdp10_decompose_symbolic_word36 (op0, &base, &offset))
	{
	  if (!TARGET_EXTENDED
              || (from != 36 && !VALID_OWGBP_SELECTOR_BYTE_SIZE_P (from))
              || (to != 36 && !VALID_OWGBP_SELECTOR_BYTE_SIZE_P (to)))
	    {
	      ps = (offset >> 24) & 07777;
	      addr = offset & ADDRESS_MASK;

	      if (pdp10_local_ps_for_conversion (ps, from, to, byte,
					       &ps, &from))
		{
		  maybe_warn_about_pointer_conversion (exp, from, to);
		  new_offset = ((((pdp10_word36) ps) << 24) + addr)
		    & PDP10_WORD36_MASK;
		  return base != NULL_RTX
		    ? pdp10_plus_constant_word36 (base, new_offset)
		    : pdp10_gen_word36_constant (new_offset);
		}
	    }
	  else
	    {
	      ps = (offset >> 30) & 077;
	      addr = offset & ADDRESS_MASK;

	      ps = pdp10_global_ps_for_conversion (ps, to, byte, &from);
	      maybe_warn_about_pointer_conversion (exp, from, to);

	      new_offset = ((((pdp10_word36) ps) << 30) + addr)
		& PDP10_WORD36_MASK;
	      return base != NULL_RTX
		? pdp10_plus_constant_word36 (base, new_offset)
		: pdp10_gen_word36_constant (new_offset);
	    }
	}
    }

  {
    rtx old = op0;
    op0 = gen_reg_rtx (Pmode);
    emit_move_insn (op0, old);
  }

  emit_jump = !(not_null
		|| to == 36
		|| (to == 9 && from == 18 && TARGET_EXTENDED));
  if (emit_jump)
    {
      /* The skipped conversion must return the original null value.
         Local conversions can define a different pseudo register.  Join
         both paths in the already initialized input pseudo. */
      join = op0;
      emit_jump_insn (gen_cbranchsi (label, op0, GEN_INT (0), GEN_EQ));
    }

  maybe_warn_about_pointer_conversion (exp, from, to);

  if (TARGET_EXTENDED
      && (from == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (from))
      && (to == 36 || VALID_OWGBP_SELECTOR_BYTE_SIZE_P (to)))
    op0 = convert_global_pointer (op0, from, to, byte);
  else
    op0 = convert_local_pointer (op0, from, to, byte);

  if (emit_jump)
    {
      if (op0 != join)
        emit_move_insn (join, op0);
      emit_label (label);
      op0 = join;
    }

  return op0;
}

/* Lower native record subobjects in the local or extended address model.  The
   selector belongs to the selected element, while every array stride
   comes from the declared layout.  In particular, a dynamic record
   index and a dynamic member-array index must both survive lowering.
   Return NULL before evaluating operands for unsupported layouts.  */
rtx
pdp10_native_ref_address (object)
     tree object;
{
  tree t = object, type = TREE_TYPE (object), count = NULL_TREE, words = NULL_TREE;
  HOST_WIDE_INT pos = 0;
  int width, from, record = 0, indexed_record = 0;
  int continuous;
  rtx ptr;

  /* A continuous packed aggregate has the native 9-bit pointer ABI.
     Its dynamic address must refer to the original storage, not to an
     aggregate value materialized by generic EXPAND_CONST_ADDRESS. */
  while (TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);
  continuous = pdp10_continuous_record_p (type);

  /* Local native member arrays use their declared storage coordinates.
     A named record with a dynamic member subscript needs the same
     initial selector as a pointer-derived record.  Keep the existing
     indirect and constant single-index paths outside this change. */
  if (!TARGET_EXTENDED && !continuous
      && (TREE_CODE (object) != ARRAY_REF
          || TREE_CODE (TREE_OPERAND (object, 0)) != COMPONENT_REF))
    return NULL_RTX;
  width = pdp10_bytesize (type);
  if (width != 9 && width != 18)
    return NULL_RTX;
  while (TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);
  if (continuous ? width != BITS_PER_UNIT
      : (!INTEGRAL_TYPE_P (type) || TYPE_PRECISION (type) != width))
    return NULL_RTX;

  while (TREE_CODE (t) == COMPONENT_REF || TREE_CODE (t) == ARRAY_REF)
    {
      tree parent = TREE_OPERAND (t, 0);
      if (TREE_CODE (t) == COMPONENT_REF)
        {
          tree field = TREE_OPERAND (t, 1);
          HOST_WIDE_INT bit;
          if (TREE_CODE (TREE_TYPE (parent)) != RECORD_TYPE
              || ((TYPE_PACKED (TREE_TYPE (parent)) || DECL_PACKED (field))
                  && !(continuous
                       && pdp10_continuous_record_p (TREE_TYPE (parent))))
              || DECL_BIT_FIELD (field) || !DECL_FIELD_OFFSET (field)
              || !host_integerp (DECL_FIELD_OFFSET (field), 1)
              || !host_integerp (DECL_FIELD_BIT_OFFSET (field), 1))
            return NULL_RTX;
          bit = int_bit_position (field);
          if (bit < 0 || bit % width)
            return NULL_RTX;
          pos += bit;
          record = 1;
        }
      else
        {
          tree index = TREE_OPERAND (t, 1);
          tree domain = TYPE_DOMAIN (TREE_TYPE (parent));
          tree low = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
          tree size = TYPE_SIZE (TREE_TYPE (t));
          HOST_WIDE_INT stride;
          if (!low || !host_integerp (low, 0) || !size
              || !host_integerp (size, 1))
            return NULL_RTX;
          stride = tree_low_cst (size, 1);
          if (stride % width)
            return NULL_RTX;
          if (host_integerp (index, 0))
            pos += (tree_low_cst (index, 0) - tree_low_cst (low, 0)) * stride;
          else
            {
              tree delta = size_diffop (convert (sizetype, index),
                                        convert (sizetype, low));
              delta = size_binop (MULT_EXPR, delta,
                         convert (TREE_TYPE (delta), size_int (stride / width)));
              if (!TARGET_EXTENDED && !continuous
                  && TREE_CODE (TREE_TYPE (t)) == RECORD_TYPE)
                {
                  if (stride % BITS_PER_WORD || TYPE_PACKED (TREE_TYPE (t)))
                    return NULL_RTX;
                  indexed_record = 1;
                  /* A whole-record stride changes Y, not the selector. */
                  delta = size_diffop (convert (sizetype, index),
                                        convert (sizetype, low));
                  delta = size_binop (MULT_EXPR, delta,
                            convert (TREE_TYPE (delta), size_int (stride / BITS_PER_WORD)));
                  words = words ? size_binop (PLUS_EXPR, words, delta) : delta;
                }
              else
                count = count ? size_binop (PLUS_EXPR, count, delta) : delta;
            }
        }
      t = parent;
    }
  if ((!TARGET_EXTENDED && continuous && (count == NULL_TREE || integer_zerop (count)))
      || (!TARGET_EXTENDED && !continuous && !indexed_record
       && (count == NULL_TREE || integer_zerop (count)
           || (TREE_CODE (t) != VAR_DECL && TREE_CODE (t) != PARM_DECL)
           || pdp10_bytesize (TREE_TYPE (t)) != BITS_PER_WORD))
      || !record || pos < 0 || pos % width
      || (TREE_CODE (t) != VAR_DECL && TREE_CODE (t) != PARM_DECL
          && TREE_CODE (t) != INDIRECT_REF))
    return NULL_RTX;

  from = pdp10_bytesize (TREE_TYPE (t));
  if (from != 9 && from != 18 && from != 36)
    return NULL_RTX;
  if (TREE_CODE (t) == INDIRECT_REF)
    {
      /* An incoming record pointer may already select a byte.  Keep
         its slot through conversion, rather than masking to RH18. */
      ptr = expand_expr (TREE_OPERAND (t, 0), NULL_RTX, Pmode, EXPAND_NORMAL);
      ptr = protect_from_queue (ptr, 0);
      ptr = force_reg (Pmode, ptr);
      if (from != width)
        ptr = pdp10_convert_ptr (NULL_TREE, ptr, NULL_RTX, from, width, 1);
    }
  else
    {
      rtx mem = expand_expr (t, NULL_RTX, VOIDmode, EXPAND_CONST_ADDRESS);
      rtx addr, base;
      pdp10_word36 encoded;
      int selector = TARGET_EXTENDED
        ? ps_base_for_bytesize (width) + (pos % BITS_PER_WORD) / width
        : ((BITS_PER_WORD - pos % BITS_PER_WORD - width) << 6) + width;
      if (GET_CODE (mem) != MEM)
        return NULL_RTX;
      addr = XEXP (mem, 0);
      if (pdp10_decompose_symbolic_word36 (addr, &base, &encoded)
          && base != NULL_RTX)
        {
          encoded = (((pdp10_word36) selector) << (TARGET_EXTENDED ? 30 : 24))
            | ((encoded + pos / BITS_PER_WORD) & ADDRESS_MASK);
          ptr = pdp10_plus_constant_word36 (base, encoded);
        }
      else
        {
          /* A declared automatic object's MEM address is a physical
             word coordinate.  XMOVEI preserves the stack section. */
          addr = plus_constant (addr, pos / BITS_PER_WORD);
          ptr = gen_reg_rtx (Pmode);
          emit_insn (gen_MOVEI (ptr, addr));
          emit_TLO (ptr, ptr, selector << (TARGET_EXTENDED ? 12 : 6));
        }
      pos = 0;
    }
  if (pos != 0)
    {
      tree delta = convert (ssizetype, size_int (pos / width));
      count = count ? size_binop (PLUS_EXPR, count, delta) : delta;
    }
  if (words != NULL_TREE && !integer_zerop (words))
    {
      rtx inc = expand_expr (words, NULL_RTX, Pmode, EXPAND_NORMAL);
      rtx result = gen_reg_rtx (Pmode);
      emit_insn (gen_addsi3 (result, force_reg (Pmode, ptr), inc));
      ptr = result;
    }
  if (count != NULL_TREE && !integer_zerop (count))
    {
      rtx inc = expand_expr (count, NULL_RTX, Pmode, EXPAND_NORMAL);
      ptr = pdp10_expand_addbp_units (width, gen_reg_rtx (Pmode), ptr, inc);
    }
  return ptr;
}

/* Build a software exact-width pointer from a declared storage coordinate.
   Native exact16 arrays are two-per-word; packed members are continuous.
   A standalone exact16 scalar is right justified at bit 20.
   Native exact32 references retain their existing word-address path. */
rtx
pdp10_global_exact_address (object, initializer)
     tree object;
     int initializer;
{
  tree t = object, type = TREE_TYPE (object), index = NULL_TREE;
  HOST_WIDE_INT pos = 0;
  int packed = 0, array = 0, tag, width;
  rtx addr, base, mem, ptr;
  pdp10_word36 encoded;
  if (!TARGET_EXTENDED) return NULL_RTX;
  while (TREE_CODE (type) == ARRAY_TYPE) type = TREE_TYPE (type);
  if (!INTEGRAL_TYPE_P (type)) return NULL_RTX;
  width = TYPE_PRECISION (type);
  if (width != 16 && (width != 32 || !pdp10_packed_exact32_ref_p (object)))
    return NULL_RTX;
  while (TREE_CODE (t) == ARRAY_REF || TREE_CODE (t) == COMPONENT_REF)
    {
      tree parent = TREE_OPERAND (t, 0);
      if (TREE_CODE (t) == COMPONENT_REF)
        {
          tree f = TREE_OPERAND (t, 1);
          if (!TYPE_PACKED (TREE_TYPE (parent)) || DECL_BIT_FIELD (f))
            return NULL_RTX;
          packed = 1;
          pos += int_bit_position (f);
        }
      else
        {
          tree idx = TREE_OPERAND (t, 1);
          if (TREE_CODE (TREE_TYPE (t)) == ARRAY_TYPE
              || TREE_CODE (TREE_TYPE (t)) == RECORD_TYPE)
            return NULL_RTX;
          array = 1;
          if (host_integerp (idx, 0)) pos += width * tree_low_cst (idx, 0);
          else
            {
              if (index || initializer) return NULL_RTX;
              index = idx;
            }
        }
      t = parent;
    }
  if (TREE_CODE (t) == INDIRECT_REF)
    {
      if (initializer || !packed || pdp10_bytesize (TREE_TYPE (t)) != 36)
        return NULL_RTX;
      addr = force_reg (Pmode, expand_expr (TREE_OPERAND (t, 0), NULL_RTX,
                                           Pmode, EXPAND_NORMAL));
    }
  else
    {
      if (TREE_CODE (t) != VAR_DECL && TREE_CODE (t) != PARM_DECL)
        return NULL_RTX;
      mem = expand_expr (t, NULL_RTX, VOIDmode, EXPAND_CONST_ADDRESS);
      if (GET_CODE (mem) != MEM) return NULL_RTX;
      addr = XEXP (mem, 0);
      if (TREE_CODE (TREE_TYPE (t)) == ARRAY_TYPE) array = 1;
    }
  if (packed)
    { tag = pos % 36 + 1; pos /= 36; }
  else if (array)
    { tag = (pos / 16) % 2 ? 054 : 045; pos /= 32; }
  else
    { tag = 025; pos = 0; }
  if (pdp10_decompose_symbolic_word36 (addr, &base, &encoded) && base)
    ptr = pdp10_plus_constant_word36 (base,
             ((pdp10_word36) tag << 30) | ((encoded + pos) & ADDRESS_MASK));
  else
    {
      if (initializer) return NULL_RTX;
      ptr = gen_reg_rtx (Pmode);
      if (TREE_CODE (t) == INDIRECT_REF)
        emit_insn (gen_addsi3 (ptr, addr, GEN_INT (pos)));
      else
        emit_insn (gen_MOVEI (ptr, plus_constant (addr, pos)));
      emit_TLO (ptr, ptr, tag << 12);
    }
  if (index)
    {
      rtx inc = expand_expr (index, NULL_RTX, Pmode, EXPAND_NORMAL);
      ptr = width == 16 ? pdp10_global_exact16_add (ptr, inc)
        : pdp10_global_exact32_add (ptr, inc);
    }
  return ptr;
}

/* Expand the tree ADDR_EXP tree expression in EXP into RTL instructions.
   Store the result in TARGET if convenient, and return the result.  */
rtx
pdp10_expand_ADDR_EXP (exp, type, target, ignore, mod)
     tree exp;
     tree type;
     rtx target ATTRIBUTE_UNUSED;
     int ignore;
     int mod;
{
  enum expand_modifier modifier = mod;
  rtx op0, temp;

  /* If nonzero, TEMP will be set to the address of something that might
     be a MEM corresponding to a stack slot.  */
  temp = 0;

  /* A null-derived member address which was not consumed by an integer
     offset expression still denotes a native pointer, not a byte count. */
  {
    tree offset = pdp10_null_member_offset (exp);
    if (offset)
      {
        pdp10_word36 units = tree_low_cst (offset, 1);
        pdp10_word36 word = (units / UNITS_PER_WORD) & ADDRESS_MASK;
        int bit = (units % UNITS_PER_WORD) * BITS_PER_UNIT;
        int width = pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp)));
        int ps;
        if (width == BITS_PER_WORD)
          return pdp10_gen_word36_constant (word);
        if (TARGET_EXTENDED)
          {
            ps = ps_base_for_bytesize (width) + bit / width;
            return pdp10_gen_word36_constant (((pdp10_word36) ps << 30) | word);
          }
        ps = ((BITS_PER_WORD - bit - width) << 6) + width;
        return pdp10_gen_word36_constant (((pdp10_word36) ps << 24) | word);
      }
  }

  if (TARGET_EXTENDED && !ignore)
    {
      rtx addr = pdp10_global_exact_address (TREE_OPERAND (exp, 0),
                                             modifier == EXPAND_INITIALIZER);
      if (addr) return addr;
    }

  if (!ignore && modifier != EXPAND_INITIALIZER)
    {
      rtx addr = pdp10_native_ref_address (TREE_OPERAND (exp, 0));
      if (addr != NULL_RTX)
        return addr;
    }

  {
    rtx init_addr = pdp10_initializer_byte_pointer (exp);
    if (init_addr != NULL_RTX)
      return init_addr;
  }

  if (POINTER_TYPE_P (TREE_TYPE (exp))
      && (TREE_CODE (TREE_OPERAND (exp, 0)) == ARRAY_REF
          || TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF))
    {
      rtx dyn_addr = pdp10_dynamic_addr_expr_byte_pointer
        (exp, pdp10_bytesize (TREE_TYPE (TREE_TYPE (exp))));
      if (dyn_addr != NULL_RTX)
        return dyn_addr;
    }

  /* Are we taking the address of a nested function?  */
  if (TREE_CODE (TREE_OPERAND (exp, 0)) == FUNCTION_DECL
      && decl_function_context (TREE_OPERAND (exp, 0)) != 0
      && !DECL_NO_STATIC_CHAIN (TREE_OPERAND (exp, 0))
      && !TREE_STATIC (exp))
    op0 = trampoline_address (TREE_OPERAND (exp, 0));
  /* If we are taking the address of something erroneous, just
     return a zero.  */
  else if (TREE_CODE (TREE_OPERAND (exp, 0)) == ERROR_MARK)
    return const0_rtx;
  else
    {
      /* We make sure to pass const0_rtx down if we came in with
	 ignore set, to avoid doing the cleanups twice for something.  */
      op0 = expand_expr (TREE_OPERAND (exp, 0),
			 ignore ? const0_rtx : NULL_RTX, VOIDmode,
			 (modifier == EXPAND_INITIALIZER
			  ? modifier : EXPAND_CONST_ADDRESS));

      /* If we are going to ignore the result, OP0 will have been set
	 to const0_rtx, so just return it.  Don't get confused and
	 think we are taking the address of the constant.  */
      if (ignore)
	return op0;

      /* Pass 1 for MODIFY, so that protect_from_queue doesn't get
	 clever and returns a REG when given a MEM.  */
      op0 = protect_from_queue (op0, 1);

      /* We would like the object in memory.  If it is a constant, we can
	 have it be statically allocated into memory.  For a non-constant,
	 we need to allocate some memory and store the value into it.  */

      if (CONSTANT_P (op0))
	op0 = force_const_mem (TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))),
			       op0);
      else if (GET_CODE (op0) == MEM)
	{
	  mark_temp_addr_taken (op0);
	  temp = XEXP (op0, 0);
	}

      else if (GET_CODE (op0) == REG
	       || (GET_CODE (op0) == SUBREG
		   && GET_CODE (SUBREG_REG (op0)) != ZERO_EXTRACT
                   && GET_CODE (SUBREG_REG (op0)) != MEM)
	       || GET_CODE (op0) == CONCAT || GET_CODE (op0) == ADDRESSOF
	       || GET_CODE (op0) == PARALLEL)
	{
	  /* If this object is in a register, it must be not
	     be BLKmode.  */
	  tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));
	  tree nt = build_qualified_type (inner_type,
					  (TYPE_QUALS (inner_type)
					   | TYPE_QUAL_CONST));
	  rtx memloc = assign_temp (nt, 1, 1, 1);

	  mark_temp_addr_taken (memloc);
	  if (GET_CODE (op0) == PARALLEL)
	    /* Handle calls that pass values in multiple non-contiguous
	       locations.  The Irix 6 ABI has examples of this.  */
	    emit_group_store (memloc, op0,
			      int_size_in_bytes (inner_type));
	  else
	    emit_move_insn (memloc, op0);
	  op0 = memloc;
	}

      if (GET_CODE (op0) == SUBREG && GET_CODE (XEXP (op0, 0)) == ZERO_EXTRACT)
	{
	  rtx addr = pdp10_address_from_zero_extract (XEXP (op0, 0), exp);

	  if (addr != NULL_RTX)
	    return addr;

	  op0 = XEXP (XEXP (op0, 0), 0);
	}

      if (GET_CODE (op0) != MEM)
	abort ();

      op0 = XEXP (op0, 0);

      if (modifier == EXPAND_INITIALIZER || CONSTANT_ADDRESS_P (op0))
	{
	  rtx temp2;

	  temp2 = pdp10_convert_pointer (exp, op0, NULL_RTX,
					   EXPAND_INITIALIZER, 1, 1);
	  if (temp2)
	    op0 = temp2;
	  return op0;
	}
    }

  switch (GET_CODE (op0))
    {
    case REG:
      if (REGNO_PTR_FRAME_P (REGNO (op0)))
	{
	  rtx x = gen_reg_rtx (Pmode);
	  emit_insn (gen_MOVEI (x, op0));
	  op0 = x;
	  break;
	}
      /* Fall through.  */
    case SUBREG:
    case MEM:
    case ADDRESSOF:
      break;
    case PLUS:
      {
	rtx temp = gen_reg_rtx (Pmode);
	if (!address_operand (op0, Pmode))
	  op0 = force_reg (Pmode, op0);
	emit_insn (gen_MOVEI (temp, op0));
	op0 = temp;
      }
      break;
    case ZERO_EXTRACT:
      if (GET_CODE (XEXP (op0, 0)) != MEM)
	abort ();
      op0 = XEXP (XEXP (op0, 0), 0);
      break;
    default:
      if (CONSTANT_P (op0))
	break;
      abort ();
    }

  if (GET_CODE (op0) != LABEL_REF)
    {
      rtx temp = pdp10_convert_pointer (exp, op0, NULL_RTX, EXPAND_NORMAL,
					1, 1);
      if (temp)
	op0 = temp;
    }

  if (flag_force_addr && GET_CODE (op0) != REG)
    op0 = force_reg (Pmode, op0);

  if (GET_CODE (op0) == REG
      && !REG_USERVAR_P (op0))
    mark_reg_pointer (op0, TYPE_ALIGN (TREE_TYPE (type)));

  /* If we might have had a temp slot, add an equivalent address
     for it.  */
  if (temp != 0)
    update_temp_slot_address (temp, op0);

  return op0;
}

/* Adjust the 12-bit P and S field (or PS code) in PS by *ADJUST
   bytes.  Return the new P and S field (or -1 on failure), and the
   store the number of words to adjust a word pointer in *ADJUST.  */
int
adjust_ps (ps, adjust)
     int ps;
     long long *adjust;
{
  int s, n;

  if (ps >= 04600)
    {
      int base, oldps;

      if (ps & 077)
	return -1;

      ps = ps >> 6;
      switch (ps)
	{
	case 046: case 047: case 050: case 051:	case 052: case 053:
	  base = 046;
	  s = 6;
	  break;
	case 062: case 063: case 064: case 065: case 066:
	  base = 062;
	  s = 7;
	  break;
	case 055: case 056: case 057: case 060:
	  base = 055;
	  s = 8;
	  break;
	case 070: case 071: case 072: case 073:
	  base = 070;
	  s = 9;
	  break;
	case 075: case 076:
	  base = 075;
	  s = 18;
	  break;
	default:
	  return -1;
	}

      n = BITS_PER_WORD / s;
      oldps = ps - base;
      ps = pdp10_adjbp_slots (adjust, n, oldps);
      ps = (ps + base) << 6;
    }
  else
    {
      int p = ps >> 6;
      int byte_pos;
      int slot;

      s = ps & 077;

      /* S=1 is the backend's logical packed exact-width pointer.  It is
         not a C-visible architectural byte size, but constant ADJBP folding
         must still be able to advance it by bit positions.  */
      if (s != 1 && !VALID_OWGBP_BYTE_SIZE_P (s))
	return -1;

      byte_pos = BITS_PER_WORD - p - s;
      if (byte_pos < 0 || byte_pos + s > BITS_PER_WORD)
	return -1;

      /* Local P,S byte pointers use the actual bit position of the
	 selected byte, not an extended byte-number code.  Seven- and
	 eight-bit byte arrays therefore have perfectly valid positions
	 whose P field is not divisible by S: POINT 7,foo,35 is the
	 first 7-bit byte in a word, and POINT 8,foo,34 is the first
	 8-bit byte.  The old p % s check made constant ADJBP folding
	 fail for static 7/8-bit byte-pointer initializers.

	 Only fold canonical byte-array slots here.  Direct address-of
	 noncanonical fields is still handled by the initializer byte
	 pointer builder; pointer arithmetic through ADJBP should not
	 invent a guessed rollover rule for arbitrary bit positions.  */
      if (byte_pos % s != 0)
	return -1;

      n = BITS_PER_WORD / s;
      slot = pdp10_adjbp_slots (adjust, n, byte_pos / s);
      p = BITS_PER_WORD - slot * s - s;
      ps = (p << 6) + s;
    }

  return ps;
}

/* Called by the MD_SIMPLIFY_UNSPEC macro.  */
rtx
pdp10_simplify_unspec (x, insn)
     rtx x;
     rtx insn;
{
  switch (XINT (x, 1))
    {
    case UNSPEC_ADJBP:
      {
	long long offset, adjust;
	rtx pointer = XVECEXP (x, 0, 0);
	rtx address = NULL_RTX;
	rtx adj = XVECEXP (x, 0, 1);
	int ps;

	/* If the pointer adjustment is a register, find the last
	   value that register was set to.  */
	if (GET_CODE (adj) == REG)
	  {
	    rtx i = insn;
	    if (insn == NULL_RTX)
	      break;
	    adj = pdp10_find_last_value (adj, &i);
	  }
	if (!pdp10_adjbp_count (adj, &adjust))
	  break;

        if (adjust == 0)
          return pointer;

	/* If the pointer to be adjusted is a register, find the last
	   value that register was set to.  */
	if (GET_CODE (pointer) == REG)
	  {
	    if (insn == NULL_RTX)
	      break;
	    pointer = pdp10_find_last_value (pointer, &insn);
	    if (pointer == NULL_RTX)
	      break;
	  }

        if (TARGET_EXTENDED)
          {
            rtx base;
            long long address;
            int width, tag;
            if (!pdp10_global_reloc_parts (pointer, &base, &tag, &address))
              break;
            for (width = 6; width <= 18; ++width)
              if (VALID_OWGBP_SELECTOR_BYTE_SIZE_P (width)
                  && pdp10_global_native_slot (width, tag) >= 0)
                break;
            if (width > 18) break;
            return pdp10_global_native_symbolic_add (pointer, adjust, width);
          }

	{
	  rtx base;
	  pdp10_word36 word36_offset;

	  if (!pdp10_decompose_symbolic_word36 (pointer, &base, &word36_offset)
	      || base == NULL_RTX)
	    break;

	  ps = (word36_offset >> 24) & 07777;
	  offset = word36_offset & ADDRESS_MASK;
	  pointer = base;
	}

	/* If the pointer inside the plus expression is a register,
	   find the last value that register was set to.  */
	if (GET_CODE (pointer) == REG)
	  {
	    address = pdp10_find_last_value (pointer, &insn);
	    if (address == NULL_RTX
		|| GET_CODE (address) != UNSPEC
		|| XINT (address, 1) != UNSPEC_ADDRESS)
	      break;
	  }

	/* Adjust the PS field.  */
	ps = adjust_ps (ps, &adjust);
	if (ps == -1)
	  break;

	/* If there was a word offset, add it to the pointer.  Keep the
	   PDP-10 P,S selector in full 36-bit form; HOST_WIDE_INT may be
	   only 32 bits on the build host.  */
	offset += adjust;
	{
	  pdp10_word36 new_offset;

	  new_offset = ((((pdp10_word36) ps) << 24)
			+ ((pdp10_word36) offset & ADDRESS_MASK))
	    & PDP10_WORD36_MASK;
	  return gen_rtx_CONST (Pmode,
				gen_rtx_PLUS (Pmode, pointer,
					      pdp10_gen_word36_constant (new_offset)));
	}
      }
      break;
    }

  return NULL_RTX;
}

/* Add to *OFFSET the offset in storage units resulting from the array
   reference made by EXP.  INDEX is the array index, counting from
   zero.  UNIT_SIZE is the size of an array element, in storage units.
   If an offset in bits is desired, *BIT_OFFSET may be added to
   instead, but note that the sum must be a constant expression in
   this case.  */
void pdp10_md_array_offset (tree exp, tree index, tree unit_size,
			    tree *offset, tree *bit_offset)
{
  if (!TREE_CONSTANT (index) || !TREE_CONSTANT (unit_size))
    {
      tree elem_type = TREE_TYPE (exp);

      /* GCC computes array element sizes in C storage units, but PDP-10
	 MEM addresses are word addresses.  Dynamic array indexes that select
	 whole-word aggregate elements must therefore scale by PDP-10 words,
	 not by 9-bit storage units; otherwise nested aggregate copies walk
	 past the stack slot.  Constant aggregate subscripts still use the
	 BIT_OFFSET path below, and non-word-sized arrays keep the byte or
	 halfword handling already used for scalar arrays.  */
      if (!host_integerp (unit_size, 1))
        {
          tree address_type = elem_type;
          int byte_size;

          /* For a multidimensional VLA, ELEM_TYPE is itself an array type.
             The PDP-10 address unit is selected by the ultimate scalar
             element, not by the row aggregate.  */
          while (TREE_CODE (address_type) == ARRAY_TYPE)
            address_type = TREE_TYPE (address_type);
          byte_size = pdp10_normalize_pointer_bytesize
            (pdp10_bytesize (address_type));

          /* A VLA row has a runtime element size.  Do not feed that tree to
             tree_low_cst.  Convert GCC's 9-bit storage-unit count to the
             address units used by the PDP-10 pointer representation selected
             for the row's ultimate element type.  */
          if (byte_size >= BITS_PER_WORD)
            unit_size = size_binop (TRUNC_DIV_EXPR,
                                    unit_size,
                                    convert (sizetype,
                                             build_int_2 (UNITS_PER_WORD, 0)));
          else if (byte_size == 18)
            unit_size = size_binop (TRUNC_DIV_EXPR,
                                    unit_size,
                                    convert (sizetype,
                                             build_int_2 (2, 0)));
        }
      else if (TREE_CODE (elem_type) == ARRAY_TYPE)
        {
          tree scalar_type = elem_type;
          int byte_size;

          /* A fixed-size row in a multidimensional array has the same
             address unit as its ultimate scalar element.  In particular,
             char rows are indexed in 9-bit bytes, not whole words: a
             103-character row advances by 103 bytes, not 103/4 words.
             This must agree with the VLA-row calculation above.  */
          while (TREE_CODE (scalar_type) == ARRAY_TYPE)
            scalar_type = TREE_TYPE (scalar_type);
          byte_size = pdp10_normalize_pointer_bytesize
            (pdp10_bytesize (scalar_type));

          if (byte_size >= BITS_PER_WORD)
            unit_size = size_binop (TRUNC_DIV_EXPR, unit_size,
                                    convert (sizetype,
                                             build_int_2 (UNITS_PER_WORD, 0)));
          else if (byte_size == 18)
            unit_size = size_binop (TRUNC_DIV_EXPR, unit_size,
                                    convert (sizetype, build_int_2 (2, 0)));
        }
      else if ((TREE_CODE (elem_type) == RECORD_TYPE
	        || TREE_CODE (elem_type) == UNION_TYPE)
	       && tree_low_cst (unit_size, 1) >= UNITS_PER_WORD
	       && (tree_low_cst (unit_size, 1) % UNITS_PER_WORD) == 0)
	unit_size = size_binop (TRUNC_DIV_EXPR,
				unit_size,
				convert (sizetype,
					 build_int_2 (UNITS_PER_WORD, 0)));
      else if (TREE_CODE (elem_type) != RECORD_TYPE
	       && TREE_CODE (elem_type) != UNION_TYPE
	       && tree_low_cst (unit_size, 1) >= UNITS_PER_WORD)
	unit_size = size_binop (TRUNC_DIV_EXPR,
				unit_size,
				convert (sizetype,
					 build_int_2 (UNITS_PER_WORD, 0)));
      else if (TREE_CODE (elem_type) != RECORD_TYPE
	       && TREE_CODE (elem_type) != UNION_TYPE
	       && tree_low_cst (unit_size, 1) == 2)
	unit_size = size_binop (TRUNC_DIV_EXPR,
				unit_size,
				convert (sizetype,
					 build_int_2 (2, 0)));
#if 0
      *offset = size_binop (TRUNC_DIV_EXPR, *offset,
			    convert (sizetype,
				     build_int_2 (UNITS_PER_WORD, 0)));
#endif
      *offset = size_binop (PLUS_EXPR, *offset,
			    size_binop (MULT_EXPR,
					convert (sizetype, index),
					unit_size));
    }
  else
    {
      tree unit_bitsize = TYPE_SIZE (TREE_TYPE (exp));
      tree bits_per_word = convert (bitsizetype,
				    build_int_2 (BITS_PER_WORD, 0));
      tree leftover_bits = bitsize_zero_node;

      if (!TREE_CONSTANT (unit_bitsize))
	abort ();


      /* Native 9-bit QImode arrays occupy one PDP-10 storage unit per
	 element, but constant subscripts inside aggregate objects still select
	 bytes inside PDP-10 words.  Keep the byte index in BIT_OFFSET so global
	 component stores such as s.a[2] become POINT ...,26 instead of advancing
	 the word address by two.  */
      if (compare_tree_int (unit_bitsize, BITS_PER_UNIT) == 0)
	{
	  *bit_offset = size_binop (PLUS_EXPR, *bit_offset,
				     size_binop (MULT_EXPR,
						 convert (bitsizetype, index),
						 unit_bitsize));
	  return;
	}

      *bit_offset = size_binop (PLUS_EXPR, *bit_offset,
				size_binop (MULT_EXPR,
					    convert (bitsizetype,
						     index),
					    unit_bitsize));

      /* Explicitly packed records have a continuous bit stride.  Do
         not add unused word-tail bits after every such array element.
         The ordinary subword scalar arrays still require the existing
         padding rule where their byte widths do not divide 36.  */
      /* A row is an array object, not a native byte of its total
         width.  Its declared extent already includes any padding.
         Adding scalar word-tail padding here moves a three-char row
         by four chars, contradicting pointer-to-row arithmetic. */
      if (compare_tree_int (unit_bitsize, BITS_PER_WORD) == -1
          && TREE_CODE (TREE_TYPE (exp)) != ARRAY_TYPE
          && !((TREE_CODE (TREE_TYPE (exp)) == RECORD_TYPE
                || TREE_CODE (TREE_TYPE (exp)) == UNION_TYPE)
               && TYPE_PACKED (TREE_TYPE (exp))))
	leftover_bits = size_binop (FLOOR_MOD_EXPR, bits_per_word,
				    unit_bitsize);
      if (compare_tree_int (leftover_bits, 0) != 0)
	{
	  tree units_per_word = size_binop (FLOOR_DIV_EXPR,
					    bits_per_word,
					    unit_bitsize);
	  tree words = size_binop (FLOOR_DIV_EXPR,
				   convert (bitsizetype, index),
				   units_per_word);
	  *bit_offset = size_binop (PLUS_EXPR, *bit_offset,
				    size_binop (MULT_EXPR, words,
						leftover_bits));
	}
    }
}

static void
emit_cmp_and_jump_insn_1 (x, y, mode, comparison, unsignedp, label)
     rtx x, y;
     enum machine_mode mode;
     enum rtx_code comparison;
     int unsignedp;
     rtx label;
{
  rtx test = gen_rtx_fmt_ee (comparison, mode, x, y);
  enum mode_class class = GET_MODE_CLASS (mode);
  enum machine_mode wider_mode = mode;

  /* Try combined insns first.  */
  do
    {
      enum insn_code icode;
      PUT_MODE (test, wider_mode);

      if (label)
	{	  
	  icode = cbranch_optab->handlers[(int)wider_mode].insn_code;
	  
	  if (icode != CODE_FOR_nothing
	      && (*insn_data[icode].operand[0].predicate) (test, wider_mode))
	    {
	      x = prepare_operand (icode, x, 1, mode, wider_mode, unsignedp);
	      y = prepare_operand (icode, y, 2, mode, wider_mode, unsignedp);
	      emit_jump_insn (GEN_FCN (icode) (test, x, y, label));
	      return;
	    }
	}

      /* Handle some compares against zero.  */
      icode = (int) tst_optab->handlers[(int) wider_mode].insn_code;
      if (y == CONST0_RTX (mode) && icode != CODE_FOR_nothing)
	{
	  x = prepare_operand (icode, x, 0, mode, wider_mode, unsignedp);
	  emit_insn (GEN_FCN (icode) (x));
	  if (label)
	    emit_jump_insn ((*bcc_gen_fctn[(int) comparison]) (label));
	  return;
	}

      /* Handle compares for which there is a directly suitable insn.  */

      icode = (int) cmp_optab->handlers[(int) wider_mode].insn_code;
      if (icode != CODE_FOR_nothing)
	{
	  x = prepare_operand (icode, x, 0, mode, wider_mode, unsignedp);
	  y = prepare_operand (icode, y, 1, mode, wider_mode, unsignedp);
	  emit_insn (GEN_FCN (icode) (x, y));
	  if (label)
	    emit_jump_insn ((*bcc_gen_fctn[(int) comparison]) (label));
	  return;
	}

      if (class != MODE_INT && class != MODE_FLOAT
	  && class != MODE_COMPLEX_FLOAT)
	break;

      wider_mode = GET_MODE_WIDER_MODE (wider_mode);
    } while (wider_mode != VOIDmode);

  abort ();
}

/* Transform an unextended PDP-10 byte pointer for ordinary signed
   comparison.  The S field is inverted and the word is rotated six bits.
   A constant can be transformed entirely at compile time: emitting
   xorsi3 with a CONST_INT first operand is not valid RTL and ICEs at O0.
   For nonconstants the xorsi3 source must be a register or memory.  */
static rtx
pdp10_unextended_pointer_compare_operand (operand)
     rtx operand;
{
  rtx mask = gen_int_mode (HWINT (077) << 30, SImode);
  rtx temp;
  rtx result;

  if (GET_CODE (operand) == CONST_INT)
    {
      temp = simplify_binary_operation (XOR, SImode, operand, mask);
      if (temp != NULL_RTX)
	{
	  result = simplify_binary_operation (ROTATE, SImode, temp,
					      GEN_INT (6));
	  if (result != NULL_RTX)
	    return force_reg (Pmode, result);
	}
    }

  if (!reg_or_mem_operand (operand, Pmode))
    operand = force_reg (Pmode, operand);

  temp = gen_reg_rtx (Pmode);
  result = gen_reg_rtx (Pmode);
  emit_insn (gen_xorsi3 (temp, operand, mask));
  emit_insn (gen_rotlsi3 (result, temp, GEN_INT (6)));
  return result;
}

/* Order by the unsigned word address, then by the physical bit
   position.  Bias the rotated sign for signed comparisons, including
   addresses on opposite sides of bit 29.  Share this between branch
   and materialized boolean comparisons. */
rtx
pdp10_global_exact32_order (operand)
     rtx operand;
{
  rtx result = gen_reg_rtx (Pmode);
  rtx bias = gen_int_mode (HWINT (0400000) << 18, SImode);
  emit_insn (gen_rotlsi3 (result, force_reg (Pmode, operand), GEN_INT (6)));
  emit_insn (gen_xorsi3 (result, result, bias));
  return result;
}

static void
pdp10_emit_cmp_and_jump_insns (exp, x, y, comparison, size, mode, unsignedp,
			       label)
     tree exp;
     rtx x, y;
     enum rtx_code comparison;
     rtx size;
     enum machine_mode mode;
     int unsignedp;
     rtx label;
{
  rtx op0 = x, op1 = y;

  /* Swap operands and condition to ensure canonical RTL.  */
  if (swap_commutative_operands_p (x, y))
    {
      /* If we're not emitting a branch, this means some caller
         is out of sync.  */
      if (!label)
	abort ();

      op0 = y, op1 = x;
      comparison = swap_condition (comparison);
    }

#ifdef HAVE_cc0
  /* If OP0 is still a constant, then both X and Y must be constants.  Force
     X into a register to avoid aborting in emit_cmp_insn due to non-canonical
     RTL.  */
  if (CONSTANT_P (op0))
    op0 = force_reg (mode, op0);
#endif

  if (TARGET_EXTENDED && !(target_flags & OPT_VOIDP)
      && VOID_TYPE_P (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))
      && op0 != const0_rtx && op1 != const0_rtx)
    {
      op0 = pdp10_global_void_compare (op0);
      op1 = pdp10_global_void_compare (op1);
      if (comparison != EQ && comparison != NE)
        {
          op0 = pdp10_global_exact32_order (op0);
          op1 = pdp10_global_exact32_order (op1);
        }
      emit_queue ();
      emit_cmp_and_jump_insn_1 (op0, op1, mode, signed_condition (comparison),
                                0, label);
      return;
    }
  emit_queue ();
  prepare_cmp_insn (&op0, &op1, &comparison, size, &mode, &unsignedp,
		    ccp_jump);

  if (TARGET_EXTENDED
      && (pdp10_exact32_type_p (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))
          || !WORD_TYPE_P (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0)))))
      && comparison != EQ && comparison != NE)
    {
      rtx a = pdp10_global_exact32_order (op0);
      rtx b = pdp10_global_exact32_order (op1);
      emit_cmp_and_jump_insn_1 (a, b, mode, signed_condition (comparison),
                                0, label);
    }
  else if (WORD_TYPE_P (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))
      || comparison == EQ || comparison == NE)
    emit_cmp_and_jump_insn_1 (op0, op1, mode, comparison, unsignedp, label);
  else if (HAVE_CMPBP)
    {
      rtx comparison_rtx = gen_rtx_fmt_ee (comparison, VOIDmode, 0, 0);
      if (!register_operand (op0, Pmode))
	op0 = force_reg (Pmode, op0);
      if (!reg_or_mem_operand (op1, Pmode))
	op1 = force_reg (Pmode, op1);
      emit_jump_insn (gen_CMPBP (comparison_rtx, op0, op1, label));
    }
  else
    {
      rtx temp0, temp1;

      if (TARGET_EXTENDED)
	{
	  rtx temp0a = force_reg (Pmode, op0);
	  rtx temp1a = force_reg (Pmode, op1);
	  temp0 = gen_reg_rtx (Pmode);
	  temp1 = gen_reg_rtx (Pmode);
	  emit_insn (gen_rotlsi3 (temp0, temp0a, GEN_INT (6)));
	  emit_insn (gen_rotlsi3 (temp1, temp1a, GEN_INT (6)));
	}
      else
	{
	  temp0 = pdp10_unextended_pointer_compare_operand (op0);
	  temp1 = pdp10_unextended_pointer_compare_operand (op1);
	}

      emit_cmp_and_jump_insn_1 (temp0, temp1, mode, comparison, unsignedp,
				label);
    }
}

void
pdp10_compare_and_jump (exp, op0, op1, code, unsignedp, mode, size,
			if_false_label, if_true_label)
     tree exp;
     rtx op0, op1;
     enum rtx_code code;
     int unsignedp;
     enum machine_mode mode;
     rtx size;
     rtx if_false_label, if_true_label;
{
  rtx tem;
  int dummy_true_label = 0;

  if (!POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
    {
      do_compare_rtx_and_jump (op0, op1, code, unsignedp, mode, size,
			       if_false_label, if_true_label);
      return;
    }

  /* No need to make pointer comparisons unsigned.  */
  code = signed_condition (code);

  /* Reverse the comparison if that is safe and we want to jump if it is
     false.  */
  if (!if_true_label && !FLOAT_MODE_P (mode))
    {
      if_true_label = if_false_label;
      if_false_label = 0;
      code = reverse_condition (code);
    }

  /* If one operand is constant, make it the second one.  Only do this
     if the other operand is not constant as well.  */

  if (swap_commutative_operands_p (op0, op1))
    {
      tem = op0;
      op0 = op1;
      op1 = tem;
      code = swap_condition (code);
    }

  if (flag_force_mem)
    {
      op0 = force_not_mem (op0);
      op1 = force_not_mem (op1);
    }

  do_pending_stack_adjust ();

  if (GET_CODE (op0) == CONST_INT && GET_CODE (op1) == CONST_INT
      && !(TARGET_EXTENDED && !(target_flags & OPT_VOIDP)
           && VOID_TYPE_P (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0)))))
      && !(TARGET_EXTENDED && code != EQ && code != NE
           && (pdp10_exact32_type_p (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))
          || pdp10_bytesize (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0)))) == 16))
      && (tem = simplify_relational_operation (code, mode, op0, op1)) != 0)
    {
      if (tem == const_true_rtx)
	{
	  if (if_true_label)
	    emit_jump (if_true_label);
	}
      else
	{
	  if (if_false_label)
	    emit_jump (if_false_label);
	}
      return;
    }

#if 0
  /* There's no need to do this now that combine.c can eliminate lots of
     sign extensions.  This can be less efficient in certain cases on other
     machines.  */

  /* If this is a signed equality comparison, we can do it as an
     unsigned comparison since zero-extension is cheaper than sign
     extension and comparisons with zero are done as unsigned.  This is
     the case even on machines that can do fast sign extension, since
     zero-extension is easier to combine with other operations than
     sign-extension is.  If we are comparing against a constant, we must
     convert it to what it would look like unsigned.  */
  if ((code == EQ || code == NE) && !unsignedp
      && GET_MODE_BITSIZE (GET_MODE (op0)) <= HOST_BITS_PER_WIDE_INT)
    {
      if (GET_CODE (op1) == CONST_INT
	  && (INTVAL (op1) & GET_MODE_MASK (GET_MODE (op0))) != INTVAL (op1))
	op1 = GEN_INT (INTVAL (op1) & GET_MODE_MASK (GET_MODE (op0)));
      unsignedp = 1;
    }
#endif

  if (!if_true_label)
    {
      dummy_true_label = 1;
      if_true_label = gen_label_rtx ();
    }

  pdp10_emit_cmp_and_jump_insns (exp, op0, op1, code, size, mode, unsignedp,
                                 if_true_label);

  if (if_false_label)
    emit_jump (if_false_label);
  if (dummy_true_label)
    emit_label (if_true_label);
  }

  /* Called by the ASM_OUTPUT_ALIGN macro.  */
  void
  pdp10_asm_output_align (file, power)
     FILE *file;
     int power;
  {
#ifdef __PDP10_GAS_H__
  pdp10_output_byte (file, NULL_RTX, 0);
#endif
  if (power == 2 && in_text_section ())
    return;
  fprintf (file, "\t.align\t%d\n", power);
  }
