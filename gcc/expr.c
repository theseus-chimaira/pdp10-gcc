/* Convert tree expression to rtl instructions, for GNU compiler.
   Copyright (C) 1988, 1992, 1993, 1994, 1995, 1996, 1997, 1998, 1999,
   2000, 2001, 2002 Free Software Foundation, Inc.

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

#include "config.h"
#include "system.h"
#include "machmode.h"
#include "rtl.h"
#include "tree.h"
#include "obstack.h"
#include "flags.h"
#include "regs.h"
#include "hard-reg-set.h"
#include "except.h"
#include "function.h"
#include "insn-config.h"
#include "insn-attr.h"
/* Include expr.h after insn-config.h so we get HAVE_conditional_move.  */
#include "expr.h"
#include "optabs.h"
#include "libfuncs.h"
#include "recog.h"
#include "reload.h"
#include "output.h"
#include "typeclass.h"
#include "toplev.h"
#include "ggc.h"
#include "langhooks.h"
#include "intl.h"
#include "tm_p.h"



#if REAL_BITS_PER_UNIT == 36
/* Compute PDP-10 packed record field bit positions for dynamic byte-array
   field expansion in this file.  GCC's normal int_bit_position can report
   zero for array fields whose C-level DECL position has already been folded
   into the addressed word; the PDP-10 backend still needs the packed byte
   offset inside the record.  Keep this helper local to expr.c so the generic
   expansion fixes below do not depend on backend-private static functions.  */
static int pdp10_expr_type_bitsize PARAMS ((tree, HOST_WIDE_INT *));
static int pdp10_expr_record_field_bitpos PARAMS ((tree, tree,
                                                   HOST_WIDE_INT *));

static int
pdp10_expr_type_bitsize (type, bitsp)
     tree type;
     HOST_WIDE_INT *bitsp;
{
  int bytesize;

  if (type == 0 || bitsp == 0)
    return 0;

  switch (TREE_CODE (type))
    {
    case ARRAY_TYPE:
      {
        tree domain = TYPE_DOMAIN (type);
        tree minv;
        tree maxv;
        HOST_WIDE_INT minidx;
        HOST_WIDE_INT maxidx;
        HOST_WIDE_INT elem_bits;

        if (domain == 0)
          return 0;
        minv = TYPE_MIN_VALUE (domain);
        maxv = TYPE_MAX_VALUE (domain);
        if (minv == 0 || maxv == 0)
          return 0;
        if (!host_integerp (minv, 0) || !host_integerp (maxv, 0))
          return 0;
        minidx = tree_low_cst (minv, 0);
        maxidx = tree_low_cst (maxv, 0);
        if (maxidx < minidx)
          return 0;
        if (!pdp10_expr_type_bitsize (TREE_TYPE (type), &elem_bits))
          return 0;
        *bitsp = (maxidx - minidx + 1) * elem_bits;
        return 1;
      }

    case RECORD_TYPE:
      {
        tree field;
        HOST_WIDE_INT bitpos = 0;

        if ((pdp10_aligned_native_record_p (type)
             || pdp10_native_scalar_record_p (type))
            && TYPE_SIZE (type) && host_integerp (TYPE_SIZE (type), 1))
          {
            *bitsp = tree_low_cst (TYPE_SIZE (type), 1);
            return 1;
          }
        for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
          {
            tree ftype;
            HOST_WIDE_INT fbits;
            HOST_WIDE_INT rem;
            int fbytes;

            if (TREE_CODE (field) != FIELD_DECL)
              continue;
            ftype = TREE_TYPE (field);
            fbytes = pdp10_bytesize (ftype);
            if (fbytes == 32)
              fbytes = BITS_PER_WORD;
            if (!pdp10_expr_type_bitsize (ftype, &fbits))
              return 0;
            if (fbytes >= BITS_PER_WORD || TREE_CODE (ftype) == RECORD_TYPE)
              {
                rem = bitpos % BITS_PER_WORD;
                if (rem != 0)
                  bitpos += BITS_PER_WORD - rem;
                bitpos += ((fbits + BITS_PER_WORD - 1) / BITS_PER_WORD)
                  * BITS_PER_WORD;
              }
            else
              {
                rem = bitpos % BITS_PER_WORD;
                if (rem + (HOST_WIDE_INT) fbytes > BITS_PER_WORD)
                  bitpos += BITS_PER_WORD - rem;
                bitpos += fbits;
              }
          }
        *bitsp = bitpos;
        return 1;
      }

    default:
      /* Addressable word width is not the extent of a double or a
         doubleword integer.  Include the complete scalar storage. */
      if (TYPE_SIZE (type) && host_integerp (TYPE_SIZE (type), 1)
          && tree_low_cst (TYPE_SIZE (type), 1) > BITS_PER_WORD)
        {
          *bitsp = tree_low_cst (TYPE_SIZE (type), 1);
          return 1;
        }
      bytesize = pdp10_bytesize (type);
      if (bytesize == 32)
        bytesize = BITS_PER_WORD;
      if (bytesize <= 0)
        return 0;
      *bitsp = bytesize;
      return 1;
    }
}

static int
pdp10_expr_record_field_bitpos (record_type, wanted, bitposp)
     tree record_type;
     tree wanted;
     HOST_WIDE_INT *bitposp;
{
  tree field;
  HOST_WIDE_INT bitpos = 0;

  if (record_type == 0 || TREE_CODE (record_type) != RECORD_TYPE)
    return 0;
  if (pdp10_aligned_native_record_p (record_type)
      || pdp10_native_scalar_record_p (record_type)
      || pdp10_narrow_array_record_p (record_type))
    {
      *bitposp = int_bit_position (wanted);
      return 1;
    }

  for (field = TYPE_FIELDS (record_type); field; field = TREE_CHAIN (field))
    {
      tree ftype;
      HOST_WIDE_INT fbits;
      HOST_WIDE_INT rem;
      int fbytes;

      if (TREE_CODE (field) != FIELD_DECL)
        continue;
      if (field == wanted)
        {
          *bitposp = bitpos;
          return 1;
        }
      ftype = TREE_TYPE (field);
      fbytes = pdp10_bytesize (ftype);
      if (fbytes == 32)
        fbytes = BITS_PER_WORD;
      if (!pdp10_expr_type_bitsize (ftype, &fbits))
        return 0;
      if (fbytes >= BITS_PER_WORD || TREE_CODE (ftype) == RECORD_TYPE)
        {
          rem = bitpos % BITS_PER_WORD;
          if (rem != 0)
            bitpos += BITS_PER_WORD - rem;
          bitpos += ((fbits + BITS_PER_WORD - 1) / BITS_PER_WORD)
            * BITS_PER_WORD;
        }
      else
        {
          rem = bitpos % BITS_PER_WORD;
          if (rem + (HOST_WIDE_INT) fbytes > BITS_PER_WORD)
            bitpos += BITS_PER_WORD - rem;
          bitpos += fbits;
        }
    }

  return 0;
}
#endif

/* Decide whether a function's arguments should be processed
   from first to last or from last to first.

   They should if the stack and args grow in opposite directions, but
   only if we have push insns.  */

#ifdef PUSH_ROUNDING

#if defined (STACK_GROWS_DOWNWARD) != defined (ARGS_GROW_DOWNWARD)
#define PUSH_ARGS_REVERSED	/* If it's last to first.  */
#endif

#endif

#ifndef STACK_PUSH_CODE
#ifdef STACK_GROWS_DOWNWARD
#define STACK_PUSH_CODE PRE_DEC
#else
#define STACK_PUSH_CODE PRE_INC
#endif
#endif

/* Assume that case vectors are not pc-relative.  */
#ifndef CASE_VECTOR_PC_RELATIVE
#define CASE_VECTOR_PC_RELATIVE 0
#endif

/* If this is nonzero, we do not bother generating VOLATILE
   around volatile memory references, and we are willing to
   output indirect addresses.  If cse is to follow, we reject
   indirect addresses so a useful potential cse is generated;
   if it is used only once, instruction combination will produce
   the same indirect address eventually.  */
int cse_not_expected;

/* Chain of pending expressions for PLACEHOLDER_EXPR to replace.  */
static tree placeholder_list = 0;

/* This structure is used by move_by_pieces to describe the move to
   be performed.  */
struct move_by_pieces
{
  rtx to;
  rtx to_addr;
  int autinc_to;
  int explicit_inc_to;
  rtx from;
  rtx from_addr;
  int autinc_from;
  int explicit_inc_from;
  unsigned HOST_WIDE_INT len;
  HOST_WIDE_INT offset;
  int reverse;
};

/* This structure is used by store_by_pieces to describe the clear to
   be performed.  */

struct store_by_pieces
{
  rtx to;
  rtx to_addr;
  int autinc_to;
  int explicit_inc_to;
  unsigned HOST_WIDE_INT len;
  HOST_WIDE_INT offset;
  rtx (*constfun) PARAMS ((PTR, HOST_WIDE_INT, enum machine_mode));
  PTR constfundata;
  int reverse;
};

extern struct obstack permanent_obstack;

static rtx enqueue_insn		PARAMS ((rtx, rtx));
static unsigned HOST_WIDE_INT move_by_pieces_ninsns
				PARAMS ((unsigned HOST_WIDE_INT,
					 unsigned int));
static void move_by_pieces_1	PARAMS ((rtx (*) (rtx, ...), enum machine_mode,
					 struct move_by_pieces *));
static rtx clear_by_pieces_1	PARAMS ((PTR, HOST_WIDE_INT,
					 enum machine_mode));
static void clear_by_pieces	PARAMS ((rtx, unsigned HOST_WIDE_INT,
					 unsigned int));
static void store_by_pieces_1	PARAMS ((struct store_by_pieces *,
					 unsigned int));
static void store_by_pieces_2	PARAMS ((rtx (*) (rtx, ...),
					 enum machine_mode,
					 struct store_by_pieces *));
static rtx get_subtarget	PARAMS ((rtx));
static int is_zeros_p		PARAMS ((tree));
static int mostly_zeros_p	PARAMS ((tree));
static void store_constructor_field PARAMS ((rtx, unsigned HOST_WIDE_INT,
					     HOST_WIDE_INT, enum machine_mode,
					     tree, tree, int, int, int));
static void store_constructor	PARAMS ((tree, rtx, int, HOST_WIDE_INT));
static void store_constructor_at PARAMS ((tree, rtx, int, HOST_WIDE_INT,
                                          HOST_WIDE_INT, HOST_WIDE_INT));
static rtx store_field		PARAMS ((rtx, HOST_WIDE_INT,
					 HOST_WIDE_INT, enum machine_mode,
					 tree, enum machine_mode, int, tree,
					 int));
static rtx var_rtx		PARAMS ((tree));
static HOST_WIDE_INT highest_pow2_factor PARAMS ((tree));
static int is_aligning_offset	PARAMS ((tree, tree));
static rtx expand_increment	PARAMS ((tree, int, int));
static void do_jump_by_parts_greater PARAMS ((tree, int, rtx, rtx));
static void do_jump_by_parts_equality PARAMS ((tree, rtx, rtx));
static void do_compare_and_jump	PARAMS ((tree, enum rtx_code, enum rtx_code,
					 rtx, rtx));
static rtx do_store_flag	PARAMS ((tree, rtx, enum machine_mode, int));
#ifdef PUSH_ROUNDING
static void emit_single_push_insn PARAMS ((enum machine_mode, rtx, tree));
#endif
static void do_tablejump PARAMS ((rtx, enum machine_mode, rtx, rtx, rtx));



/* Record for each mode whether we can move a register directly to or
   from an object of that mode in memory.  If we can't, we won't try
   to use that mode directly when accessing a field of that mode.  */

static char direct_load[NUM_MACHINE_MODES];
static char direct_store[NUM_MACHINE_MODES];

/* If a memory-to-memory move would take MOVE_RATIO or more simple
   move-instruction sequences, we will do a movstr or libcall instead.  */

#ifndef MOVE_RATIO
#if defined (HAVE_movstrqi) || defined (HAVE_movstrhi) || defined (HAVE_movstrsi) || defined (HAVE_movstrdi) || defined (HAVE_movstrti)
#define MOVE_RATIO 2
#else
/* If we are optimizing for space (-Os), cut down the default move ratio.  */
#define MOVE_RATIO (optimize_size ? 3 : 15)
#endif
#endif

/* This macro is used to determine whether move_by_pieces should be called
   to perform a structure copy.  */
#ifndef MOVE_BY_PIECES_P
#define MOVE_BY_PIECES_P(SIZE, ALIGN) \
  (move_by_pieces_ninsns (SIZE, ALIGN) < (unsigned int) MOVE_RATIO)
#endif

/* Some word-addressed targets need a byte-sized field fetched through
   extract_bit_field even when the generic MEM alignment metadata would
   normally allow an ordinary narrow MEM reference.  */
#ifndef EXTRACT_FIELD_AS_BITFIELD_P
#define EXTRACT_FIELD_AS_BITFIELD_P(OP0, MODE1, BITSIZE) 0
#endif

/* This array records the insn_code of insns to perform block moves.  */
enum insn_code movstr_optab[NUM_MACHINE_MODES];

/* This array records the insn_code of insns to perform block clears.  */
enum insn_code clrstr_optab[NUM_MACHINE_MODES];

/* SLOW_UNALIGNED_ACCESS is non-zero if unaligned accesses are very slow.  */

#ifndef SLOW_UNALIGNED_ACCESS
#define SLOW_UNALIGNED_ACCESS(MODE, ALIGN) STRICT_ALIGNMENT
#endif

/* This is run once per compilation to set up which modes can be used
   directly in memory and to initialize the block move optab.  */

void
init_expr_once ()
{
  rtx insn, pat;
  enum machine_mode mode;
  int num_clobbers;
  rtx mem, mem1;

  start_sequence ();

  /* Try indexing by frame ptr and try by stack ptr.
     It is known that on the Convex the stack ptr isn't a valid index.
     With luck, one or the other is valid on any machine.  */
  mem = gen_rtx_MEM (VOIDmode, stack_pointer_rtx);
  mem1 = gen_rtx_MEM (VOIDmode, frame_pointer_rtx);

  insn = emit_insn (gen_rtx_SET (0, NULL_RTX, NULL_RTX));
  pat = PATTERN (insn);

  for (mode = VOIDmode; (int) mode < NUM_MACHINE_MODES;
       mode = (enum machine_mode) ((int) mode + 1))
    {
      int regno;
      rtx reg;

      direct_load[(int) mode] = direct_store[(int) mode] = 0;
      PUT_MODE (mem, mode);
      PUT_MODE (mem1, mode);

      /* See if there is some register that can be used in this mode and
	 directly loaded or stored from memory.  */

      if (mode != VOIDmode && mode != BLKmode)
	for (regno = 0; regno < FIRST_PSEUDO_REGISTER
	     && (direct_load[(int) mode] == 0 || direct_store[(int) mode] == 0);
	     regno++)
	  {
	    if (! HARD_REGNO_MODE_OK (regno, mode))
	      continue;

	    reg = gen_rtx_REG (mode, regno);

	    SET_SRC (pat) = mem;
	    SET_DEST (pat) = reg;
	    if (recog (pat, insn, &num_clobbers) >= 0)
	      direct_load[(int) mode] = 1;

	    SET_SRC (pat) = mem1;
	    SET_DEST (pat) = reg;
	    if (recog (pat, insn, &num_clobbers) >= 0)
	      direct_load[(int) mode] = 1;

	    SET_SRC (pat) = reg;
	    SET_DEST (pat) = mem;
	    if (recog (pat, insn, &num_clobbers) >= 0)
	      direct_store[(int) mode] = 1;

	    SET_SRC (pat) = reg;
	    SET_DEST (pat) = mem1;
	    if (recog (pat, insn, &num_clobbers) >= 0)
	      direct_store[(int) mode] = 1;
	  }
    }

  end_sequence ();
}

/* This is run at the start of compiling a function.  */

void
init_expr ()
{
  cfun->expr = (struct expr_status *) xmalloc (sizeof (struct expr_status));

  pending_chain = 0;
  pending_stack_adjust = 0;
  stack_pointer_delta = 0;
  inhibit_defer_pop = 0;
  saveregs_value = 0;
  apply_args_value = 0;
  forced_labels = 0;
}

void
mark_expr_status (p)
     struct expr_status *p;
{
  if (p == NULL)
    return;

  ggc_mark_rtx (p->x_saveregs_value);
  ggc_mark_rtx (p->x_apply_args_value);
  ggc_mark_rtx (p->x_forced_labels);
}

void
free_expr_status (f)
     struct function *f;
{
  free (f->expr);
  f->expr = NULL;
}

/* Small sanity check that the queue is empty at the end of a function.  */

void
finish_expr_for_function ()
{
  if (pending_chain)
    abort ();
}

/* Manage the queue of increment instructions to be output
   for POSTINCREMENT_EXPR expressions, etc.  */

/* Queue up to increment (or change) VAR later.  BODY says how:
   BODY should be the same thing you would pass to emit_insn
   to increment right away.  It will go to emit_insn later on.

   The value is a QUEUED expression to be used in place of VAR
   where you want to guarantee the pre-incrementation value of VAR.  */

static rtx
enqueue_insn (var, body)
     rtx var, body;
{
  pending_chain = gen_rtx_QUEUED (GET_MODE (var), var, NULL_RTX, NULL_RTX,
				  body, pending_chain);
  return pending_chain;
}

/* Use protect_from_queue to convert a QUEUED expression
   into something that you can put immediately into an instruction.
   If the queued incrementation has not happened yet,
   protect_from_queue returns the variable itself.
   If the incrementation has happened, protect_from_queue returns a temp
   that contains a copy of the old value of the variable.

   Any time an rtx which might possibly be a QUEUED is to be put
   into an instruction, it must be passed through protect_from_queue first.
   QUEUED expressions are not meaningful in instructions.

   Do not pass a value through protect_from_queue and then hold
   on to it for a while before putting it in an instruction!
   If the queue is flushed in between, incorrect code will result.  */

rtx
protect_from_queue (x, modify)
     rtx x;
     int modify;
{
  RTX_CODE code = GET_CODE (x);

#if 0  /* A QUEUED can hang around after the queue is forced out.  */
  /* Shortcut for most common case.  */
  if (pending_chain == 0)
    return x;
#endif

  if (code != QUEUED)
    {
      /* A special hack for read access to (MEM (QUEUED ...)) to facilitate
	 use of autoincrement.  Make a copy of the contents of the memory
	 location rather than a copy of the address, but not if the value is
	 of mode BLKmode.  Don't modify X in place since it might be
	 shared.  */
      if (code == MEM && GET_MODE (x) != BLKmode
	  && GET_CODE (XEXP (x, 0)) == QUEUED && !modify)
	{
	  rtx y = XEXP (x, 0);
	  rtx new = replace_equiv_address_nv (x, QUEUED_VAR (y));

	  if (QUEUED_INSN (y))
	    {
	      rtx temp = gen_reg_rtx (GET_MODE (x));

	      emit_insn_before (gen_move_insn (temp, new),
				QUEUED_INSN (y));
	      return temp;
	    }

	  /* Copy the address into a pseudo, so that the returned value
	     remains correct across calls to emit_queue.  */
	  return replace_equiv_address (new, copy_to_reg (XEXP (new, 0)));
	}

      /* Otherwise, recursively protect the subexpressions of all
	 the kinds of rtx's that can contain a QUEUED.  */
      if (code == MEM)
	{
	  rtx tem = protect_from_queue (XEXP (x, 0), 0);
	  if (tem != XEXP (x, 0))
	    {
	      x = copy_rtx (x);
	      XEXP (x, 0) = tem;
	    }
	}
      else if (code == PLUS || code == MULT)
	{
	  rtx new0 = protect_from_queue (XEXP (x, 0), 0);
	  rtx new1 = protect_from_queue (XEXP (x, 1), 0);
	  if (new0 != XEXP (x, 0) || new1 != XEXP (x, 1))
	    {
	      x = copy_rtx (x);
	      XEXP (x, 0) = new0;
	      XEXP (x, 1) = new1;
	    }
	}
      return x;
    }
  /* If the increment has not happened, use the variable itself.  Copy it
     into a new pseudo so that the value remains correct across calls to
     emit_queue.  */
  if (QUEUED_INSN (x) == 0)
    return copy_to_reg (QUEUED_VAR (x));
  /* If the increment has happened and a pre-increment copy exists,
     use that copy.  */
  if (QUEUED_COPY (x) != 0)
    return QUEUED_COPY (x);
  /* The increment has happened but we haven't set up a pre-increment copy.
     Set one up now, and use it.  */
  QUEUED_COPY (x) = gen_reg_rtx (GET_MODE (QUEUED_VAR (x)));
  emit_insn_before (gen_move_insn (QUEUED_COPY (x), QUEUED_VAR (x)),
		    QUEUED_INSN (x));
  return QUEUED_COPY (x);
}

/* Return nonzero if X contains a QUEUED expression:
   if it contains anything that will be altered by a queued increment.
   We handle only combinations of MEM, PLUS, MINUS and MULT operators
   since memory addresses generally contain only those.  */

int
queued_subexp_p (x)
     rtx x;
{
  enum rtx_code code = GET_CODE (x);
  switch (code)
    {
    case QUEUED:
      return 1;
    case MEM:
      return queued_subexp_p (XEXP (x, 0));
    case MULT:
    case PLUS:
    case MINUS:
      return (queued_subexp_p (XEXP (x, 0))
	      || queued_subexp_p (XEXP (x, 1)));
    default:
      return 0;
    }
}

/* Perform all the pending incrementations.  */

void
emit_queue ()
{
  rtx p;
  while ((p = pending_chain))
    {
      rtx body = QUEUED_BODY (p);

      if (GET_CODE (body) == SEQUENCE)
	{
	  QUEUED_INSN (p) = XVECEXP (QUEUED_BODY (p), 0, 0);
	  emit_insn (QUEUED_BODY (p));
	}
      else
	QUEUED_INSN (p) = emit_insn (QUEUED_BODY (p));
      pending_chain = QUEUED_NEXT (p);
    }
}

/* Copy data from FROM to TO, where the machine modes are not the same.
   Both modes may be integer, or both may be floating.
   UNSIGNEDP should be nonzero if FROM is an unsigned type.
   This causes zero-extension instead of sign-extension.  */

void
convert_move (to, from, unsignedp)
     rtx to, from;
     int unsignedp;
{
  enum machine_mode to_mode = GET_MODE (to);
  enum machine_mode from_mode = GET_MODE (from);
  int to_real = GET_MODE_CLASS (to_mode) == MODE_FLOAT;
  int from_real = GET_MODE_CLASS (from_mode) == MODE_FLOAT;
  enum insn_code code;
  rtx libcall;

  /* rtx code for making an equivalent value.  */
  enum rtx_code equiv_code = (unsignedp ? ZERO_EXTEND : SIGN_EXTEND);

  to = protect_from_queue (to, 1);
  from = protect_from_queue (from, 0);

  if (to_real != from_real)
    abort ();

  /* If FROM is a SUBREG that indicates that we have already done at least
     the required extension, strip it.  We don't handle such SUBREGs as
     TO here.  */

  if (GET_CODE (from) == SUBREG && SUBREG_PROMOTED_VAR_P (from)
      && (GET_MODE_SIZE (GET_MODE (SUBREG_REG (from)))
	  >= GET_MODE_SIZE (to_mode))
      && SUBREG_PROMOTED_UNSIGNED_P (from) == unsignedp)
    from = gen_lowpart (to_mode, from), from_mode = to_mode;

  if (GET_CODE (to) == SUBREG && SUBREG_PROMOTED_VAR_P (to))
    abort ();

  if (to_mode == from_mode
      || (from_mode == VOIDmode && CONSTANT_P (from)))
    {
      emit_move_insn (to, from);
      return;
    }

  if (VECTOR_MODE_P (to_mode) || VECTOR_MODE_P (from_mode))
    {
      if (GET_MODE_BITSIZE (from_mode) != GET_MODE_BITSIZE (to_mode))
	abort ();

      if (VECTOR_MODE_P (to_mode))
	from = simplify_gen_subreg (to_mode, from, GET_MODE (from), 0);
      else
	to = simplify_gen_subreg (from_mode, to, GET_MODE (to), 0);

      emit_move_insn (to, from);
      return;
    }

  if (to_real != from_real) /* redundant? */
    abort ();

  if (to_real)
    {
      rtx value, insns;

      if (GET_MODE_BITSIZE (from_mode) < GET_MODE_BITSIZE (to_mode))
	{
	  /* Try converting directly if the insn is supported.  */
	  if ((code = can_extend_p (to_mode, from_mode, 0))
	      != CODE_FOR_nothing)
	    {
	      emit_unop_insn (code, to, from, UNKNOWN);
	      return;
	    }
	}

#ifdef HAVE_trunchfqf2
      if (HAVE_trunchfqf2 && from_mode == HFmode && to_mode == QFmode)
	{
	  emit_unop_insn (CODE_FOR_trunchfqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_trunctqfqf2
      if (HAVE_trunctqfqf2 && from_mode == TQFmode && to_mode == QFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctqfqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncsfqf2
      if (HAVE_truncsfqf2 && from_mode == SFmode && to_mode == QFmode)
	{
	  emit_unop_insn (CODE_FOR_truncsfqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncdfqf2
      if (HAVE_truncdfqf2 && from_mode == DFmode && to_mode == QFmode)
	{
	  emit_unop_insn (CODE_FOR_truncdfqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncxfqf2
      if (HAVE_truncxfqf2 && from_mode == XFmode && to_mode == QFmode)
	{
	  emit_unop_insn (CODE_FOR_truncxfqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_trunctfqf2
      if (HAVE_trunctfqf2 && from_mode == TFmode && to_mode == QFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctfqf2, to, from, UNKNOWN);
	  return;
	}
#endif

#ifdef HAVE_trunctqfhf2
      if (HAVE_trunctqfhf2 && from_mode == TQFmode && to_mode == HFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctqfhf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncsfhf2
      if (HAVE_truncsfhf2 && from_mode == SFmode && to_mode == HFmode)
	{
	  emit_unop_insn (CODE_FOR_truncsfhf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncdfhf2
      if (HAVE_truncdfhf2 && from_mode == DFmode && to_mode == HFmode)
	{
	  emit_unop_insn (CODE_FOR_truncdfhf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncxfhf2
      if (HAVE_truncxfhf2 && from_mode == XFmode && to_mode == HFmode)
	{
	  emit_unop_insn (CODE_FOR_truncxfhf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_trunctfhf2
      if (HAVE_trunctfhf2 && from_mode == TFmode && to_mode == HFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctfhf2, to, from, UNKNOWN);
	  return;
	}
#endif

#ifdef HAVE_truncsftqf2
      if (HAVE_truncsftqf2 && from_mode == SFmode && to_mode == TQFmode)
	{
	  emit_unop_insn (CODE_FOR_truncsftqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncdftqf2
      if (HAVE_truncdftqf2 && from_mode == DFmode && to_mode == TQFmode)
	{
	  emit_unop_insn (CODE_FOR_truncdftqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncxftqf2
      if (HAVE_truncxftqf2 && from_mode == XFmode && to_mode == TQFmode)
	{
	  emit_unop_insn (CODE_FOR_truncxftqf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_trunctftqf2
      if (HAVE_trunctftqf2 && from_mode == TFmode && to_mode == TQFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctftqf2, to, from, UNKNOWN);
	  return;
	}
#endif

#ifdef HAVE_truncdfsf2
      if (HAVE_truncdfsf2 && from_mode == DFmode && to_mode == SFmode)
	{
	  emit_unop_insn (CODE_FOR_truncdfsf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncxfsf2
      if (HAVE_truncxfsf2 && from_mode == XFmode && to_mode == SFmode)
	{
	  emit_unop_insn (CODE_FOR_truncxfsf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_trunctfsf2
      if (HAVE_trunctfsf2 && from_mode == TFmode && to_mode == SFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctfsf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_truncxfdf2
      if (HAVE_truncxfdf2 && from_mode == XFmode && to_mode == DFmode)
	{
	  emit_unop_insn (CODE_FOR_truncxfdf2, to, from, UNKNOWN);
	  return;
	}
#endif
#ifdef HAVE_trunctfdf2
      if (HAVE_trunctfdf2 && from_mode == TFmode && to_mode == DFmode)
	{
	  emit_unop_insn (CODE_FOR_trunctfdf2, to, from, UNKNOWN);
	  return;
	}
#endif

      libcall = (rtx) 0;
      switch (from_mode)
	{
	case SFmode:
	  switch (to_mode)
	    {
	    case DFmode:
	      libcall = extendsfdf2_libfunc;
	      break;

	    case XFmode:
	      libcall = extendsfxf2_libfunc;
	      break;

	    case TFmode:
	      libcall = extendsftf2_libfunc;
	      break;

	    default:
	      break;
	    }
	  break;

	case DFmode:
	  switch (to_mode)
	    {
	    case SFmode:
	      libcall = truncdfsf2_libfunc;
	      break;

	    case XFmode:
	      libcall = extenddfxf2_libfunc;
	      break;

	    case TFmode:
	      libcall = extenddftf2_libfunc;
	      break;

	    default:
	      break;
	    }
	  break;

	case XFmode:
	  switch (to_mode)
	    {
	    case SFmode:
	      libcall = truncxfsf2_libfunc;
	      break;

	    case DFmode:
	      libcall = truncxfdf2_libfunc;
	      break;

	    default:
	      break;
	    }
	  break;

	case TFmode:
	  switch (to_mode)
	    {
	    case SFmode:
	      libcall = trunctfsf2_libfunc;
	      break;

	    case DFmode:
	      libcall = trunctfdf2_libfunc;
	      break;

	    default:
	      break;
	    }
	  break;

	default:
	  break;
	}

      if (libcall == (rtx) 0)
	/* This conversion is not implemented yet.  */
	abort ();

      start_sequence ();
      value = emit_library_call_value (libcall, NULL_RTX, LCT_CONST, to_mode,
				       1, from, from_mode);
      insns = get_insns ();
      end_sequence ();
      emit_libcall_block (insns, to, value, gen_rtx_FLOAT_TRUNCATE (to_mode,
								    from));
      return;
    }

  /* Now both modes are integers.  */

  /* Handle expanding beyond a word.  */
  if (GET_MODE_BITSIZE (from_mode) < GET_MODE_BITSIZE (to_mode)
      && GET_MODE_BITSIZE (to_mode) > BITS_PER_WORD)
    {
      rtx insns;
      rtx lowpart;
      rtx fill_value;
      rtx lowfrom;
      int i;
      enum machine_mode lowpart_mode;
      int nwords = CEIL (GET_MODE_SIZE (to_mode), UNITS_PER_WORD);

      /* Try converting directly if the insn is supported.  */
      if ((code = can_extend_p (to_mode, from_mode, unsignedp))
	  != CODE_FOR_nothing)
	{
	  /* If FROM is a SUBREG, put it into a register.  Do this
	     so that we always generate the same set of insns for
	     better cse'ing; if an intermediate assignment occurred,
	     we won't be doing the operation directly on the SUBREG.  */
	  if (optimize > 0 && GET_CODE (from) == SUBREG)
	    from = force_reg (from_mode, from);
	  emit_unop_insn (code, to, from, equiv_code);
	  return;
	}
      /* Next, try converting via full word.  */
      else if (GET_MODE_BITSIZE (from_mode) < BITS_PER_WORD
	       && ((code = can_extend_p (to_mode, word_mode, unsignedp))
		   != CODE_FOR_nothing))
	{
	  if (GET_CODE (to) == REG)
	    emit_insn (gen_rtx_CLOBBER (VOIDmode, to));
	  convert_move (gen_lowpart (word_mode, to), from, unsignedp);
	  emit_unop_insn (code, to,
			  gen_lowpart (word_mode, to), equiv_code);
	  return;
	}

      /* No special multiword conversion insn; do it by hand.  */
      start_sequence ();

      /* Since we will turn this into a no conflict block, we must ensure
	 that the source does not overlap the target.  */

      if (reg_overlap_mentioned_p (to, from))
	from = force_reg (from_mode, from);

      /* Get a copy of FROM widened to a word, if necessary.  */
      if (GET_MODE_BITSIZE (from_mode) < BITS_PER_WORD)
	lowpart_mode = word_mode;
      else
	lowpart_mode = from_mode;

      lowfrom = convert_to_mode (lowpart_mode, from, unsignedp);

      lowpart = gen_lowpart (lowpart_mode, to);
      emit_move_insn (lowpart, lowfrom);

      /* Compute the value to put in each remaining word.  */
      if (unsignedp)
	fill_value = const0_rtx;
      else
	{
#ifdef HAVE_slt
	  if (HAVE_slt
	      && insn_data[(int) CODE_FOR_slt].operand[0].mode == word_mode
	      && STORE_FLAG_VALUE == -1)
	    {
	      emit_cmp_insn (lowfrom, const0_rtx, NE, NULL_RTX,
			     lowpart_mode, 0);
	      fill_value = gen_reg_rtx (word_mode);
	      emit_insn (gen_slt (fill_value));
	    }
	  else
#endif
	    {
	      fill_value
		= expand_shift (RSHIFT_EXPR, lowpart_mode, lowfrom,
				size_int (GET_MODE_BITSIZE (lowpart_mode) - 1),
				NULL_RTX, 0);
	      fill_value = convert_to_mode (word_mode, fill_value, 1);
	    }
	}

      /* Fill the remaining words.  */
      for (i = GET_MODE_SIZE (lowpart_mode) / UNITS_PER_WORD; i < nwords; i++)
	{
	  int index = (WORDS_BIG_ENDIAN ? nwords - i - 1 : i);
	  rtx subword = operand_subword (to, index, 1, to_mode);

	  if (subword == 0)
	    abort ();

	  if (fill_value != subword)
	    emit_move_insn (subword, fill_value);
	}

      insns = get_insns ();
      end_sequence ();

      emit_no_conflict_block (insns, to, from, NULL_RTX,
			      gen_rtx_fmt_e (equiv_code, to_mode, copy_rtx (from)));
      return;
    }

  /* A target-specific full-word truncation must precede the generic
     lowpart shortcut for multi-word integers.  On the PDP-10 the
     normalized 71-bit representation needs to reconstruct bit 35. */
#ifdef HAVE_truncdisi2
  if (from_mode == DImode && to_mode == SImode
      && !TRULY_NOOP_TRUNCATION (GET_MODE_BITSIZE (to_mode),
                                GET_MODE_BITSIZE (from_mode))
      && HAVE_truncdisi2)
    {
      emit_unop_insn (CODE_FOR_truncdisi2, to, from, UNKNOWN);
      return;
    }
#endif

  /* Truncating multi-word to a word or less.  */
  if (GET_MODE_BITSIZE (from_mode) > BITS_PER_WORD
      && GET_MODE_BITSIZE (to_mode) <= BITS_PER_WORD)
    {
      if (!((GET_CODE (from) == MEM
	     && ! MEM_VOLATILE_P (from)
	     && direct_load[(int) to_mode]
	     && ! mode_dependent_address_p (XEXP (from, 0)))
	    || GET_CODE (from) == REG
	    || GET_CODE (from) == SUBREG))
	from = force_reg (from_mode, from);
      convert_move (to, gen_lowpart (word_mode, from), 0);
      return;
    }

  /* Handle pointer conversion.  */			/* SPEE 900220.  */
  if (to_mode == PQImode)
    {
      if (from_mode != QImode)
	from = convert_to_mode (QImode, from, unsignedp);

#ifdef HAVE_truncqipqi2
      if (HAVE_truncqipqi2)
	{
	  emit_unop_insn (CODE_FOR_truncqipqi2, to, from, UNKNOWN);
	  return;
	}
#endif /* HAVE_truncqipqi2 */
      abort ();
    }

  if (from_mode == PQImode)
    {
      if (to_mode != QImode)
	{
	  from = convert_to_mode (QImode, from, unsignedp);
	  from_mode = QImode;
	}
      else
	{
#ifdef HAVE_extendpqiqi2
	  if (HAVE_extendpqiqi2)
	    {
	      emit_unop_insn (CODE_FOR_extendpqiqi2, to, from, UNKNOWN);
	      return;
	    }
#endif /* HAVE_extendpqiqi2 */
	  abort ();
	}
    }

  if (to_mode == PSImode)
    {
      if (from_mode != SImode)
	from = convert_to_mode (SImode, from, unsignedp);

#ifdef HAVE_truncsipsi2
      if (HAVE_truncsipsi2)
	{
	  emit_unop_insn (CODE_FOR_truncsipsi2, to, from, UNKNOWN);
	  return;
	}
#endif /* HAVE_truncsipsi2 */
      abort ();
    }

  if (from_mode == PSImode)
    {
      if (to_mode != SImode)
	{
	  from = convert_to_mode (SImode, from, unsignedp);
	  from_mode = SImode;
	}
      else
	{
#ifdef HAVE_extendpsisi2
	  if (! unsignedp && HAVE_extendpsisi2)
	    {
	      emit_unop_insn (CODE_FOR_extendpsisi2, to, from, UNKNOWN);
	      return;
	    }
#endif /* HAVE_extendpsisi2 */
#ifdef HAVE_zero_extendpsisi2
	  if (unsignedp && HAVE_zero_extendpsisi2)
	    {
	      emit_unop_insn (CODE_FOR_zero_extendpsisi2, to, from, UNKNOWN);
	      return;
	    }
#endif /* HAVE_zero_extendpsisi2 */
	  abort ();
	}
    }

  if (to_mode == PDImode)
    {
      if (from_mode != DImode)
	from = convert_to_mode (DImode, from, unsignedp);

#ifdef HAVE_truncdipdi2
      if (HAVE_truncdipdi2)
	{
	  emit_unop_insn (CODE_FOR_truncdipdi2, to, from, UNKNOWN);
	  return;
	}
#endif /* HAVE_truncdipdi2 */
      abort ();
    }

  if (from_mode == PDImode)
    {
      if (to_mode != DImode)
	{
	  from = convert_to_mode (DImode, from, unsignedp);
	  from_mode = DImode;
	}
      else
	{
#ifdef HAVE_extendpdidi2
	  if (HAVE_extendpdidi2)
	    {
	      emit_unop_insn (CODE_FOR_extendpdidi2, to, from, UNKNOWN);
	      return;
	    }
#endif /* HAVE_extendpdidi2 */
	  abort ();
	}
    }

  /* Now follow all the conversions between integers
     no more than a word long.  */

  /* For truncation, usually we can just refer to FROM in a narrower mode.  */
  if (GET_MODE_BITSIZE (to_mode) < GET_MODE_BITSIZE (from_mode)
      && TRULY_NOOP_TRUNCATION (GET_MODE_BITSIZE (to_mode),
				GET_MODE_BITSIZE (from_mode)))
    {
      if (!((GET_CODE (from) == MEM
	     && ! MEM_VOLATILE_P (from)
	     && direct_load[(int) to_mode]
	     && ! mode_dependent_address_p (XEXP (from, 0)))
	    || GET_CODE (from) == REG
	    || GET_CODE (from) == SUBREG))
	from = force_reg (from_mode, from);
      if (GET_CODE (from) == REG && REGNO (from) < FIRST_PSEUDO_REGISTER
	  && ! HARD_REGNO_MODE_OK (REGNO (from), to_mode))
	from = copy_to_reg (from);
      emit_move_insn (to, gen_lowpart (to_mode, from));
      return;
    }

  /* Handle extension.  */
  if (GET_MODE_BITSIZE (to_mode) > GET_MODE_BITSIZE (from_mode))
    {
      /* Convert directly if that works.  */
      if ((code = can_extend_p (to_mode, from_mode, unsignedp))
	  != CODE_FOR_nothing)
	{
	  if (flag_force_mem)
	    from = force_not_mem (from);

	  emit_unop_insn (code, to, from, equiv_code);
	  return;
	}
      else
	{
	  enum machine_mode intermediate;
	  rtx tmp;
	  tree shift_amount;

	  /* Search for a mode to convert via.  */
	  for (intermediate = from_mode; intermediate != VOIDmode;
	       intermediate = GET_MODE_WIDER_MODE (intermediate))
	    if (((can_extend_p (to_mode, intermediate, unsignedp)
		  != CODE_FOR_nothing)
		 || (GET_MODE_SIZE (to_mode) < GET_MODE_SIZE (intermediate)
		     && TRULY_NOOP_TRUNCATION (GET_MODE_BITSIZE (to_mode),
					       GET_MODE_BITSIZE (intermediate))))
		&& (can_extend_p (intermediate, from_mode, unsignedp)
		    != CODE_FOR_nothing))
	      {
		convert_move (to, convert_to_mode (intermediate, from,
						   unsignedp), unsignedp);
		return;
	      }

	  /* No suitable intermediate mode.
	     Generate what we need with	shifts.  */
	  shift_amount = build_int_2 (GET_MODE_BITSIZE (to_mode)
				      - GET_MODE_BITSIZE (from_mode), 0);
	  from = gen_lowpart (to_mode, force_reg (from_mode, from));
	  tmp = expand_shift (LSHIFT_EXPR, to_mode, from, shift_amount,
			      to, unsignedp);
	  tmp = expand_shift (RSHIFT_EXPR, to_mode, tmp, shift_amount,
			      to, unsignedp);
	  if (tmp != to)
	    emit_move_insn (to, tmp);
	  return;
	}
    }

  /* Support special truncate insns for certain modes.  */

  if (from_mode == DImode && to_mode == SImode)
    {
#ifdef HAVE_truncdisi2
      if (HAVE_truncdisi2)
	{
	  emit_unop_insn (CODE_FOR_truncdisi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == DImode && to_mode == HImode)
    {
#ifdef HAVE_truncdihi2
      if (HAVE_truncdihi2)
	{
	  emit_unop_insn (CODE_FOR_truncdihi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == DImode && to_mode == QImode)
    {
#ifdef HAVE_truncdiqi2
      if (HAVE_truncdiqi2)
	{
	  emit_unop_insn (CODE_FOR_truncdiqi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == SImode && to_mode == HImode)
    {
#ifdef HAVE_truncsihi2
      if (HAVE_truncsihi2)
	{
	  emit_unop_insn (CODE_FOR_truncsihi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == SImode && to_mode == QImode)
    {
#ifdef HAVE_truncsiqi2
      if (HAVE_truncsiqi2)
	{
	  emit_unop_insn (CODE_FOR_truncsiqi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == HImode && to_mode == QImode)
    {
#ifdef HAVE_trunchiqi2
      if (HAVE_trunchiqi2)
	{
	  emit_unop_insn (CODE_FOR_trunchiqi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == TImode && to_mode == DImode)
    {
#ifdef HAVE_trunctidi2
      if (HAVE_trunctidi2)
	{
	  emit_unop_insn (CODE_FOR_trunctidi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == TImode && to_mode == SImode)
    {
#ifdef HAVE_trunctisi2
      if (HAVE_trunctisi2)
	{
	  emit_unop_insn (CODE_FOR_trunctisi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == TImode && to_mode == HImode)
    {
#ifdef HAVE_trunctihi2
      if (HAVE_trunctihi2)
	{
	  emit_unop_insn (CODE_FOR_trunctihi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  if (from_mode == TImode && to_mode == QImode)
    {
#ifdef HAVE_trunctiqi2
      if (HAVE_trunctiqi2)
	{
	  emit_unop_insn (CODE_FOR_trunctiqi2, to, from, UNKNOWN);
	  return;
	}
#endif
      convert_move (to, force_reg (from_mode, from), unsignedp);
      return;
    }

  /* Handle truncation of volatile memrefs, and so on;
     the things that couldn't be truncated directly,
     and for which there was no special instruction.  */
  if (GET_MODE_BITSIZE (to_mode) < GET_MODE_BITSIZE (from_mode))
    {
      rtx temp = force_reg (to_mode, gen_lowpart (to_mode, from));
      emit_move_insn (to, temp);
      return;
    }

  /* Mode combination is not recognized.  */
  abort ();
}

/* Return an rtx for a value that would result
   from converting X to mode MODE.
   Both X and MODE may be floating, or both integer.
   UNSIGNEDP is nonzero if X is an unsigned value.
   This can be done by referring to a part of X in place
   or by copying to a new temporary with conversion.

   This function *must not* call protect_from_queue
   except when putting X into an insn (in which case convert_move does it).  */

rtx
convert_to_mode (mode, x, unsignedp)
     enum machine_mode mode;
     rtx x;
     int unsignedp;
{
  return convert_modes (mode, VOIDmode, x, unsignedp);
}

/* Return an rtx for a value that would result
   from converting X from mode OLDMODE to mode MODE.
   Both modes may be floating, or both integer.
   UNSIGNEDP is nonzero if X is an unsigned value.

   This can be done by referring to a part of X in place
   or by copying to a new temporary with conversion.

   You can give VOIDmode for OLDMODE, if you are sure X has a nonvoid mode.

   This function *must not* call protect_from_queue
   except when putting X into an insn (in which case convert_move does it).  */

rtx
convert_modes (mode, oldmode, x, unsignedp)
     enum machine_mode mode, oldmode;
     rtx x;
     int unsignedp;
{
  rtx temp;

  /* If FROM is a SUBREG that indicates that we have already done at least
     the required extension, strip it.  */

  if (GET_CODE (x) == SUBREG && SUBREG_PROMOTED_VAR_P (x)
      && GET_MODE_SIZE (GET_MODE (SUBREG_REG (x))) >= GET_MODE_SIZE (mode)
      && SUBREG_PROMOTED_UNSIGNED_P (x) == unsignedp)
    x = gen_lowpart (mode, x);

  if (GET_MODE (x) != VOIDmode)
    oldmode = GET_MODE (x);

  if (mode == oldmode)
    return x;

  /* There is one case that we must handle specially: If we are converting
     a CONST_INT into a mode whose size is twice HOST_BITS_PER_WIDE_INT and
     we are to interpret the constant as unsigned, gen_lowpart will do
     the wrong if the constant appears negative.  What we want to do is
     make the high-order word of the constant zero, not all ones.  */

  if (unsignedp && GET_MODE_CLASS (mode) == MODE_INT
      && GET_MODE_BITSIZE (mode) == 2 * HOST_BITS_PER_WIDE_INT
      && GET_CODE (x) == CONST_INT && INTVAL (x) < 0)
    {
      HOST_WIDE_INT val = INTVAL (x);

      if (oldmode != VOIDmode
	  && HOST_BITS_PER_WIDE_INT > GET_MODE_BITSIZE (oldmode))
	{
	  int width = GET_MODE_BITSIZE (oldmode);

	  /* We need to zero extend VAL.  */
	  val &= ((HOST_WIDE_INT) 1 << width) - 1;
	}

      return immed_double_const (val, (HOST_WIDE_INT) 0, mode);
    }

  /* We can do this with a gen_lowpart if both desired and current modes
     are integer, and this is either a constant integer, a register, or a
     non-volatile MEM.  Except for the constant case where MODE is no
     wider than HOST_BITS_PER_WIDE_INT, we must be narrowing the operand.  */

  if ((GET_CODE (x) == CONST_INT
       && GET_MODE_BITSIZE (mode) <= HOST_BITS_PER_WIDE_INT)
      || (GET_MODE_CLASS (mode) == MODE_INT
	  && GET_MODE_CLASS (oldmode) == MODE_INT
	  && (GET_CODE (x) == CONST_DOUBLE
	      || (GET_MODE_SIZE (mode) <= GET_MODE_SIZE (oldmode)
		  && ((GET_CODE (x) == MEM && ! MEM_VOLATILE_P (x)
		       && direct_load[(int) mode]
                       && TRULY_NOOP_TRUNCATION (GET_MODE_BITSIZE (mode),
                                                 GET_MODE_BITSIZE (oldmode)))
		      || (GET_CODE (x) == REG
			  && TRULY_NOOP_TRUNCATION (GET_MODE_BITSIZE (mode),
						    GET_MODE_BITSIZE (GET_MODE (x)))))))))
    {
      /* ?? If we don't know OLDMODE, we have to assume here that
	 X does not need sign- or zero-extension.   This may not be
	 the case, but it's the best we can do.  */
      if (GET_CODE (x) == CONST_INT && oldmode != VOIDmode
	  && GET_MODE_SIZE (mode) > GET_MODE_SIZE (oldmode))
	{
	  HOST_WIDE_INT val = INTVAL (x);
	  int width = GET_MODE_BITSIZE (oldmode);

	  /* We must sign or zero-extend in this case.  Start by
	     zero-extending, then sign extend if we need to.  */
	  val &= ((HOST_WIDE_INT) 1 << width) - 1;
	  if (! unsignedp
	      && (val & ((HOST_WIDE_INT) 1 << (width - 1))))
	    val |= (HOST_WIDE_INT) (-1) << width;

	  return gen_int_mode (val, mode);
	}

      return gen_lowpart (mode, x);
    }

  /* PDP-10: If converting from an unsigned mode smaller than the
     target mode, make sure to use zero extension.  */
  if (unsignedp && GET_CODE (x) == CONST_INT
      && GET_MODE_SIZE (mode) > GET_MODE_SIZE (oldmode)
      && INTVAL (x) < 0)
    {
      HOST_WIDE_INT val = INTVAL (x);
      val &= ((HOST_WIDE_INT)1 << GET_MODE_BITSIZE (oldmode)) - 1;
      return gen_int_mode (val, mode);
    }

  temp = gen_reg_rtx (mode);
  convert_move (temp, x, unsignedp);
  return temp;
}

/* This macro is used to determine what the largest unit size that
   move_by_pieces can use is.  */

/* MOVE_MAX_PIECES is the number of bytes at a time which we can
   move efficiently, as opposed to  MOVE_MAX which is the maximum
   number of bytes we can move with a single instruction.  */

#ifndef MOVE_MAX_PIECES
#define MOVE_MAX_PIECES   MOVE_MAX
#endif

/* Generate several move instructions to copy LEN bytes from block FROM to
   block TO.  (These are MEM rtx's with BLKmode).  The caller must pass FROM
   and TO through protect_from_queue before calling.

   If PUSH_ROUNDING is defined and TO is NULL, emit_single_push_insn is
   used to push FROM to the stack.

   ALIGN is maximum alignment we can assume.  */

void
move_by_pieces (to, from, len, align)
     rtx to, from;
     unsigned HOST_WIDE_INT len;
     unsigned int align;
{
  struct move_by_pieces data;
  rtx to_addr, from_addr = XEXP (from, 0);
  unsigned int max_size = MOVE_MAX_PIECES + 1;
  enum machine_mode mode = VOIDmode, tmode;
  enum insn_code icode;

  data.offset = 0;
  data.from_addr = from_addr;
  if (to)
    {
      to_addr = XEXP (to, 0);
      data.to = to;
      data.autinc_to
	= (GET_CODE (to_addr) == PRE_INC || GET_CODE (to_addr) == PRE_DEC
	   || GET_CODE (to_addr) == POST_INC || GET_CODE (to_addr) == POST_DEC);
      data.reverse
	= (GET_CODE (to_addr) == PRE_DEC || GET_CODE (to_addr) == POST_DEC);
    }
  else
    {
      to_addr = NULL_RTX;
      data.to = NULL_RTX;
      data.autinc_to = 1;
#ifdef STACK_GROWS_DOWNWARD
      data.reverse = 1;
#else
      data.reverse = 0;
#endif
    }
  data.to_addr = to_addr;
  data.from = from;
  data.autinc_from
    = (GET_CODE (from_addr) == PRE_INC || GET_CODE (from_addr) == PRE_DEC
       || GET_CODE (from_addr) == POST_INC
       || GET_CODE (from_addr) == POST_DEC);

  data.explicit_inc_from = 0;
  data.explicit_inc_to = 0;
  if (data.reverse) data.offset = len;
  data.len = len;

  /* If copying requires more than two move insns,
     copy addresses to registers (to make displacements shorter)
     and use post-increment if available.  */
  if (!(data.autinc_from && data.autinc_to)
      && move_by_pieces_ninsns (len, align) > 2)
    {
      /* Find the mode of the largest move...  */
      for (tmode = GET_CLASS_NARROWEST_MODE (MODE_INT);
	   tmode != VOIDmode; tmode = GET_MODE_WIDER_MODE (tmode))
	if (GET_MODE_SIZE (tmode) < max_size)
	  mode = tmode;

      if (USE_LOAD_PRE_DECREMENT (mode) && data.reverse && ! data.autinc_from)
	{
	  data.from_addr = copy_addr_to_reg (plus_constant (from_addr, len));
	  data.autinc_from = 1;
	  data.explicit_inc_from = -1;
	}
      if (USE_LOAD_POST_INCREMENT (mode) && ! data.autinc_from)
	{
	  data.from_addr = copy_addr_to_reg (from_addr);
	  data.autinc_from = 1;
	  data.explicit_inc_from = 1;
	}
      if (!data.autinc_from && CONSTANT_P (from_addr))
	data.from_addr = copy_addr_to_reg (from_addr);
      if (USE_STORE_PRE_DECREMENT (mode) && data.reverse && ! data.autinc_to)
	{
	  data.to_addr = copy_addr_to_reg (plus_constant (to_addr, len));
	  data.autinc_to = 1;
	  data.explicit_inc_to = -1;
	}
      if (USE_STORE_POST_INCREMENT (mode) && ! data.reverse && ! data.autinc_to)
	{
	  data.to_addr = copy_addr_to_reg (to_addr);
	  data.autinc_to = 1;
	  data.explicit_inc_to = 1;
	}
      if (!data.autinc_to && CONSTANT_P (to_addr))
	data.to_addr = copy_addr_to_reg (to_addr);
    }

  if (! SLOW_UNALIGNED_ACCESS (word_mode, align)
      || align > (unsigned int) (MOVE_MAX * BITS_PER_UNIT)
      || align >= BIGGEST_ALIGNMENT)
    align = MOVE_MAX * BITS_PER_UNIT;

  /* First move what we can in the largest integer mode, then go to
     successively smaller modes.  */

  while (max_size > 1)
    {
      for (tmode = GET_CLASS_NARROWEST_MODE (MODE_INT);
	   tmode != VOIDmode; tmode = GET_MODE_WIDER_MODE (tmode))
	if (GET_MODE_SIZE (tmode) < max_size)
	  mode = tmode;

      if (mode == VOIDmode)
	break;

      icode = mov_optab->handlers[(int) mode].insn_code;
      if (icode != CODE_FOR_nothing && align >= GET_MODE_ALIGNMENT (mode))
	move_by_pieces_1 (GEN_FCN (icode), mode, &data);

      max_size = GET_MODE_SIZE (mode);
    }

  /* The code above should have handled everything.  */
  if (data.len > 0)
    abort ();
}

/* Return number of insns required to move L bytes by pieces.
   ALIGN (in bits) is maximum alignment we can assume.  */

static unsigned HOST_WIDE_INT
move_by_pieces_ninsns (l, align)
     unsigned HOST_WIDE_INT l;
     unsigned int align;
{
  unsigned HOST_WIDE_INT n_insns = 0;
  unsigned HOST_WIDE_INT max_size = MOVE_MAX + 1;

  if (! SLOW_UNALIGNED_ACCESS (word_mode, align)
      || align > (unsigned int) (MOVE_MAX * BITS_PER_UNIT)
      || align >= BIGGEST_ALIGNMENT)
    align = MOVE_MAX * BITS_PER_UNIT;

  while (max_size > 1)
    {
      enum machine_mode mode = VOIDmode, tmode;
      enum insn_code icode;

      for (tmode = GET_CLASS_NARROWEST_MODE (MODE_INT);
	   tmode != VOIDmode; tmode = GET_MODE_WIDER_MODE (tmode))
	if (GET_MODE_SIZE (tmode) < max_size)
	  mode = tmode;

      if (mode == VOIDmode)
	break;

      icode = mov_optab->handlers[(int) mode].insn_code;
      if (icode != CODE_FOR_nothing && align >= GET_MODE_ALIGNMENT (mode))
	n_insns += l / GET_MODE_SIZE (mode), l %= GET_MODE_SIZE (mode);

      max_size = GET_MODE_SIZE (mode);
    }

  if (l)
    abort ();
  return n_insns;
}

/* Subroutine of move_by_pieces.  Move as many bytes as appropriate
   with move instructions for mode MODE.  GENFUN is the gen_... function
   to make a move insn for that mode.  DATA has all the other info.  */

static void
move_by_pieces_1 (genfun, mode, data)
     rtx (*genfun) PARAMS ((rtx, ...));
     enum machine_mode mode;
     struct move_by_pieces *data;
{
  unsigned int size = GET_MODE_SIZE (mode);
  rtx to1 = NULL_RTX, from1;

  while (data->len >= size)
    {
      if (data->reverse)
	data->offset -= size;

      if (data->to)
	{
	  if (data->autinc_to)
	    to1 = adjust_automodify_address (data->to, mode, data->to_addr,
					     data->offset);
	  else
	    to1 = adjust_address (data->to, mode, data->offset);
	}

      if (data->autinc_from)
	from1 = adjust_automodify_address (data->from, mode, data->from_addr,
					   data->offset);
      else
	from1 = adjust_address (data->from, mode, data->offset);

      if (HAVE_PRE_DECREMENT && data->explicit_inc_to < 0)
	emit_insn (gen_add2_insn (data->to_addr,
				  GEN_INT (-(HOST_WIDE_INT)size)));
      if (HAVE_PRE_DECREMENT && data->explicit_inc_from < 0)
	emit_insn (gen_add2_insn (data->from_addr,
				  GEN_INT (-(HOST_WIDE_INT)size)));

      if (data->to)
	emit_insn ((*genfun) (to1, from1));
      else
	{
#ifdef PUSH_ROUNDING
	  emit_single_push_insn (mode, from1, NULL);
#else
	  abort ();
#endif
	}

      if (HAVE_POST_INCREMENT && data->explicit_inc_to > 0)
	emit_insn (gen_add2_insn (data->to_addr, GEN_INT (size)));
      if (HAVE_POST_INCREMENT && data->explicit_inc_from > 0)
	emit_insn (gen_add2_insn (data->from_addr, GEN_INT (size)));

      if (! data->reverse)
	data->offset += size;

      data->len -= size;
    }
}

/* Emit code to move a block Y to a block X.
   This may be done with string-move instructions,
   with multiple scalar move instructions, or with a library call.

   Both X and Y must be MEM rtx's (perhaps inside VOLATILE)
   with mode BLKmode.
   SIZE is an rtx that says how long they are.
   ALIGN is the maximum alignment we can assume they have.

   Return the address of the new block, if memcpy is called and returns it,
   0 otherwise.  */

rtx
emit_block_move (x, y, size)
     rtx x, y;
     rtx size;
{
  rtx retval = 0;
#ifdef TARGET_MEM_FUNCTIONS
  static tree fn;
  tree call_expr, arg_list;
#endif
  unsigned int align = MIN (MEM_ALIGN (x), MEM_ALIGN (y));

  if (GET_MODE (x) != BLKmode)
    abort ();

  if (GET_MODE (y) != BLKmode)
    abort ();

  x = protect_from_queue (x, 1);
  y = protect_from_queue (y, 0);
  size = protect_from_queue (size, 0);

  if (GET_CODE (x) != MEM)
    abort ();
  if (GET_CODE (y) != MEM)
    abort ();
  if (size == 0)
    abort ();

  if (GET_CODE (size) == CONST_INT && MOVE_BY_PIECES_P (INTVAL (size), align))
    move_by_pieces (x, y, INTVAL (size), align);
  else
    {
      /* Try the most limited insn first, because there's no point
	 including more than one in the machine description unless
	 the more limited one has some advantage.  */

      rtx opalign = GEN_INT (align / BITS_PER_UNIT);
      enum machine_mode mode;

      /* Since this is a move insn, we don't care about volatility.  */
      volatile_ok = 1;

      for (mode = GET_CLASS_NARROWEST_MODE (MODE_INT); mode != VOIDmode;
	   mode = GET_MODE_WIDER_MODE (mode))
	{
	  enum insn_code code = movstr_optab[(int) mode];
	  insn_operand_predicate_fn pred;

	  if (code != CODE_FOR_nothing
	      /* We don't need MODE to be narrower than BITS_PER_HOST_WIDE_INT
		 here because if SIZE is less than the mode mask, as it is
		 returned by the macro, it will definitely be less than the
		 actual mode mask.  */
	      && ((GET_CODE (size) == CONST_INT
		   && ((unsigned HOST_WIDE_INT) INTVAL (size)
		       <= (GET_MODE_MASK (mode) >> 1)))
		  || GET_MODE_BITSIZE (mode) >= BITS_PER_WORD)
	      && ((pred = insn_data[(int) code].operand[0].predicate) == 0
		  || (*pred) (x, BLKmode))
	      && ((pred = insn_data[(int) code].operand[1].predicate) == 0
		  || (*pred) (y, BLKmode))
	      && ((pred = insn_data[(int) code].operand[3].predicate) == 0
		  || (*pred) (opalign, VOIDmode)))
	    {
	      rtx op2;
	      rtx last = get_last_insn ();
	      rtx pat;

	      op2 = convert_to_mode (mode, size, 1);
	      pred = insn_data[(int) code].operand[2].predicate;
	      if (pred != 0 && ! (*pred) (op2, mode))
		op2 = copy_to_mode_reg (mode, op2);

	      pat = GEN_FCN ((int) code) (x, y, op2, opalign);
	      if (pat)
		{
		  emit_insn (pat);
		  volatile_ok = 0;
		  return 0;
		}
	      else
		delete_insns_since (last);
	    }
	}

      volatile_ok = 0;

      /* X, Y, or SIZE may have been passed through protect_from_queue.

	 It is unsafe to save the value generated by protect_from_queue
	 and reuse it later.  Consider what happens if emit_queue is
	 called before the return value from protect_from_queue is used.

	 Expansion of the CALL_EXPR below will call emit_queue before
	 we are finished emitting RTL for argument setup.  So if we are
	 not careful we could get the wrong value for an argument.

	 To avoid this problem we go ahead and emit code to copy X, Y &
	 SIZE into new pseudos.  We can then place those new pseudos
	 into an RTL_EXPR and use them later, even after a call to
	 emit_queue.

	 Note this is not strictly needed for library calls since they
	 do not call emit_queue before loading their arguments.  However,
	 we may need to have library calls call emit_queue in the future
	 since failing to do so could cause problems for targets which
	 define SMALL_REGISTER_CLASSES and pass arguments in registers.  */
#ifdef __PDP10_H__
      /* On the PDP-10, make sure to convert the pointers to 9-bit
	 byte pointers, as used to represent the "void *" type.  */
      {
	int x_bitsize, y_bitsize;

	if (XEXP (x, 0) == virtual_stack_vars_rtx
	    || (GET_CODE (XEXP (x, 0)) == PLUS
		&& XEXP (XEXP (x, 0), 0) == virtual_stack_vars_rtx))
	  x_bitsize = 36;
	else if (XEXP (x, 0) == virtual_outgoing_args_rtx
		 || (GET_CODE (XEXP (x, 0)) == PLUS
		     && XEXP (XEXP (x, 0), 0) == virtual_outgoing_args_rtx))
	  x_bitsize = 36;
	else if (MEM_EXPR (x))
	  x_bitsize = pdp10_bytesize (TREE_TYPE (MEM_EXPR (x)));
	else
	  x_bitsize = MEM_ALIGN (x);

	if (XEXP (y, 0) == virtual_stack_vars_rtx
	    || (GET_CODE (XEXP (y, 0)) == PLUS
		&& XEXP (XEXP (y, 0), 0) == virtual_stack_vars_rtx))
	  y_bitsize = 36;
	else if (XEXP (y, 0) == virtual_outgoing_args_rtx
		 || (GET_CODE (XEXP (y, 0)) == PLUS
		     && XEXP (XEXP (y, 0), 0) == virtual_outgoing_args_rtx))
	  y_bitsize = 36;
	else if (MEM_EXPR (y))
	  y_bitsize = pdp10_bytesize (TREE_TYPE (MEM_EXPR (y)));
	else
	  y_bitsize = MEM_ALIGN (y);

        x = pdp10_convert_ptr (NULL_TREE, XEXP (x, 0), NULL_RTX,
			       x_bitsize, 9, 1);
	y = pdp10_convert_ptr (NULL_TREE, XEXP (y, 0), NULL_RTX,
			       y_bitsize, 9, 1);
      }
#else
      x = copy_to_mode_reg (Pmode, XEXP (x, 0));
      y = copy_to_mode_reg (Pmode, XEXP (y, 0));
#endif

#ifdef TARGET_MEM_FUNCTIONS
      size = copy_to_mode_reg (TYPE_MODE (sizetype), size);
#else
      size = convert_to_mode (TYPE_MODE (integer_type_node), size,
			      TREE_UNSIGNED (integer_type_node));
      size = copy_to_mode_reg (TYPE_MODE (integer_type_node), size);
#endif

#ifdef TARGET_MEM_FUNCTIONS
      /* It is incorrect to use the libcall calling conventions to call
	 memcpy in this context.

	 This could be a user call to memcpy and the user may wish to
	 examine the return value from memcpy.

	 For targets where libcalls and normal calls have different conventions
	 for returning pointers, we could end up generating incorrect code.

	 So instead of using a libcall sequence we build up a suitable
	 CALL_EXPR and expand the call in the normal fashion.  */
      if (fn == NULL_TREE)
	{
	  tree fntype;

	  /* This was copied from except.c, I don't know if all this is
	     necessary in this context or not.  */
	  fn = get_identifier ("memcpy");
	  fntype = build_pointer_type (void_type_node);
	  fntype = build_function_type (fntype, NULL_TREE);
	  fn = build_decl (FUNCTION_DECL, fn, fntype);
	  ggc_add_tree_root (&fn, 1);
	  DECL_EXTERNAL (fn) = 1;
	  TREE_PUBLIC (fn) = 1;
	  DECL_ARTIFICIAL (fn) = 1;
	  TREE_NOTHROW (fn) = 1;
	  make_decl_rtl (fn, NULL);
	  assemble_external (fn);
	}

      /* We need to make an argument list for the function call.

	 memcpy has three arguments, the first two are void * addresses and
	 the last is a size_t byte count for the copy.  */
      arg_list
	= build_tree_list (NULL_TREE,
			   make_tree (build_pointer_type (void_type_node), x));
      TREE_CHAIN (arg_list)
	= build_tree_list (NULL_TREE,
			   make_tree (build_pointer_type (void_type_node), y));
      TREE_CHAIN (TREE_CHAIN (arg_list))
	 = build_tree_list (NULL_TREE, make_tree (sizetype, size));
      TREE_CHAIN (TREE_CHAIN (TREE_CHAIN (arg_list))) = NULL_TREE;

      /* Now we have to build up the CALL_EXPR itself.  */
      call_expr = build1 (ADDR_EXPR, build_pointer_type (TREE_TYPE (fn)), fn);
      call_expr = build (CALL_EXPR, TREE_TYPE (TREE_TYPE (fn)),
			 call_expr, arg_list, NULL_TREE);
      TREE_SIDE_EFFECTS (call_expr) = 1;

      retval = expand_expr (call_expr, NULL_RTX, VOIDmode, 0);
#else
      emit_library_call (bcopy_libfunc, LCT_NORMAL,
			 VOIDmode, 3, y, Pmode, x, Pmode,
			 convert_to_mode (TYPE_MODE (integer_type_node), size,
					  TREE_UNSIGNED (integer_type_node)),
			 TYPE_MODE (integer_type_node));
#endif

      /* If we are initializing a readonly value, show the above call
	 clobbered it.  Otherwise, a load from it may erroneously be hoisted
	 from a loop.  */
      if (RTX_UNCHANGING_P (x))
	emit_insn (gen_rtx_CLOBBER (VOIDmode, x));
    }

  return retval;
}

/* Copy all or part of a value X into registers starting at REGNO.
   The number of registers to be filled is NREGS.  */

void
move_block_to_reg (regno, x, nregs, mode)
     int regno;
     rtx x;
     int nregs;
     enum machine_mode mode;
{
  int i;
#ifdef HAVE_load_multiple
  rtx pat;
  rtx last;
#endif

  if (nregs == 0)
    return;

  if (CONSTANT_P (x) && ! LEGITIMATE_CONSTANT_P (x))
    x = validize_mem (force_const_mem (mode, x));

  /* See if the machine can do this with a load multiple insn.  */
#ifdef HAVE_load_multiple
  if (HAVE_load_multiple)
    {
      last = get_last_insn ();
      pat = gen_load_multiple (gen_rtx_REG (word_mode, regno), x,
			       GEN_INT (nregs));
      if (pat)
	{
	  emit_insn (pat);
	  return;
	}
      else
	delete_insns_since (last);
    }
#endif

  for (i = 0; i < nregs; i++)
    emit_move_insn (gen_rtx_REG (word_mode, regno + i),
		    operand_subword_force (x, i, mode));
}

/* Copy all or part of a BLKmode value X out of registers starting at REGNO.
   The number of registers to be filled is NREGS.  SIZE indicates the number
   of bytes in the object X.  */

void
move_block_from_reg (regno, x, nregs, size)
     int regno;
     rtx x;
     int nregs;
     int size;
{
  int i;
#ifdef HAVE_store_multiple
  rtx pat;
  rtx last;
#endif
  enum machine_mode mode;

  if (nregs == 0)
    return;

  /* If SIZE is that of a mode no bigger than a word, just use that
     mode's store operation.  */
  if (size <= UNITS_PER_WORD
      && (mode = mode_for_size (size * BITS_PER_UNIT, MODE_INT, 0)) != BLKmode
      && !FUNCTION_ARG_REG_LITTLE_ENDIAN)
    {
      emit_move_insn (adjust_address (x, mode, 0), gen_rtx_REG (mode, regno));
      return;
    }

  /* Blocks smaller than a word on a BYTES_BIG_ENDIAN machine must be aligned
     to the left before storing to memory.  Note that the previous test
     doesn't handle all cases (e.g. SIZE == 3).  */
  if (size < UNITS_PER_WORD
      && BYTES_BIG_ENDIAN
      && !FUNCTION_ARG_REG_LITTLE_ENDIAN)
    {
      rtx tem = operand_subword (x, 0, 1, BLKmode);
      rtx shift;

      if (tem == 0)
	abort ();

      shift = expand_shift (LSHIFT_EXPR, word_mode,
			    gen_rtx_REG (word_mode, regno),
			    build_int_2 ((UNITS_PER_WORD - size)
					 * BITS_PER_UNIT, 0), NULL_RTX, 0);
      emit_move_insn (tem, shift);
      return;
    }

  /* See if the machine can do this with a store multiple insn.  */
#ifdef HAVE_store_multiple
  if (HAVE_store_multiple)
    {
      last = get_last_insn ();
      pat = gen_store_multiple (x, gen_rtx_REG (word_mode, regno),
				GEN_INT (nregs));
      if (pat)
	{
	  emit_insn (pat);
	  return;
	}
      else
	delete_insns_since (last);
    }
#endif

  for (i = 0; i < nregs; i++)
    {
      rtx tem = operand_subword (x, i, 1, BLKmode);

      if (tem == 0)
	abort ();

      emit_move_insn (tem, gen_rtx_REG (word_mode, regno + i));
    }
}

/* Emit code to move a block SRC to a block DST, where DST is non-consecutive
   registers represented by a PARALLEL.  SSIZE represents the total size of
   block SRC in bytes, or -1 if not known.  */
/* ??? If SSIZE % UNITS_PER_WORD != 0, we make the blatant assumption that
   the balance will be in what would be the low-order memory addresses, i.e.
   left justified for big endian, right justified for little endian.  This
   happens to be true for the targets currently using this support.  If this
   ever changes, a new target macro along the lines of FUNCTION_ARG_PADDING
   would be needed.  */

void
emit_group_load (dst, orig_src, ssize)
     rtx dst, orig_src;
     int ssize;
{
  rtx *tmps, src;
  int start, i;

  if (GET_CODE (dst) != PARALLEL)
    abort ();

  /* Check for a NULL entry, used to indicate that the parameter goes
     both on the stack and in registers.  */
  if (XEXP (XVECEXP (dst, 0, 0), 0))
    start = 0;
  else
    start = 1;

  tmps = (rtx *) alloca (sizeof (rtx) * XVECLEN (dst, 0));

  /* Process the pieces.  */
  for (i = start; i < XVECLEN (dst, 0); i++)
    {
      enum machine_mode mode = GET_MODE (XEXP (XVECEXP (dst, 0, i), 0));
      HOST_WIDE_INT bytepos = INTVAL (XEXP (XVECEXP (dst, 0, i), 1));
      unsigned int bytelen = GET_MODE_SIZE (mode);
      int shift = 0;

      /* Handle trailing fragments that run over the size of the struct.  */
      if (ssize >= 0 && bytepos + (HOST_WIDE_INT) bytelen > ssize)
	{
	  shift = (bytelen - (ssize - bytepos)) * BITS_PER_UNIT;
	  bytelen = ssize - bytepos;
	  if (bytelen <= 0)
	    abort ();
	}

      /* If we won't be loading directly from memory, protect the real source
	 from strange tricks we might play; but make sure that the source can
	 be loaded directly into the destination.  */
      src = orig_src;
      if (GET_CODE (orig_src) != MEM
	  && (!CONSTANT_P (orig_src)
	      || (GET_MODE (orig_src) != mode
		  && GET_MODE (orig_src) != VOIDmode)))
	{
	  if (GET_MODE (orig_src) == VOIDmode)
	    src = gen_reg_rtx (mode);
	  else
	    src = gen_reg_rtx (GET_MODE (orig_src));

	  emit_move_insn (src, orig_src);
	}

      /* Optimize the access just a bit.  */
      if (GET_CODE (src) == MEM
	  && MEM_ALIGN (src) >= GET_MODE_ALIGNMENT (mode)
	  && bytepos * BITS_PER_UNIT % GET_MODE_ALIGNMENT (mode) == 0
	  && bytelen == GET_MODE_SIZE (mode))
	{
	  tmps[i] = gen_reg_rtx (mode);
	  emit_move_insn (tmps[i], adjust_address (src, mode, bytepos));
	}
      else if (GET_CODE (src) == CONCAT)
	{
	  if ((bytepos == 0
	       && bytelen == GET_MODE_SIZE (GET_MODE (XEXP (src, 0))))
	      || (bytepos == (HOST_WIDE_INT) GET_MODE_SIZE (GET_MODE (XEXP (src, 0)))
		  && bytelen == GET_MODE_SIZE (GET_MODE (XEXP (src, 1)))))
	    {
	      tmps[i] = XEXP (src, bytepos != 0);
	      if (! CONSTANT_P (tmps[i])
		  && (GET_CODE (tmps[i]) != REG || GET_MODE (tmps[i]) != mode))
		tmps[i] = extract_bit_field (tmps[i], bytelen * BITS_PER_UNIT,
					     0, 1, NULL_RTX, mode, mode, ssize);
	    }
	  else if (bytepos == 0)
	    {
	      rtx mem = assign_stack_temp (GET_MODE (src),
					   GET_MODE_SIZE (GET_MODE (src)), 0);
	      emit_move_insn (mem, src);
	      tmps[i] = adjust_address (mem, mode, 0);
	    }
	  else
	    abort ();
	}
      else if (CONSTANT_P (src)
	       || (GET_CODE (src) == REG && GET_MODE (src) == mode))
	tmps[i] = src;
      else
	tmps[i] = extract_bit_field (src, bytelen * BITS_PER_UNIT,
				     bytepos * BITS_PER_UNIT, 1, NULL_RTX,
				     mode, mode, ssize);

      if (BYTES_BIG_ENDIAN && shift)
	expand_binop (mode, ashl_optab, tmps[i], GEN_INT (shift),
		      tmps[i], 0, OPTAB_WIDEN);
    }

  emit_queue ();

  /* Copy the extracted pieces into the proper (probable) hard regs.  */
  for (i = start; i < XVECLEN (dst, 0); i++)
    emit_move_insn (XEXP (XVECEXP (dst, 0, i), 0), tmps[i]);
}

/* Emit code to move a block SRC to a block DST, where SRC is non-consecutive
   registers represented by a PARALLEL.  SSIZE represents the total size of
   block DST, or -1 if not known.  */

void
emit_group_store (orig_dst, src, ssize)
     rtx orig_dst, src;
     int ssize;
{
  rtx *tmps, dst;
  int start, i;

  if (GET_CODE (src) != PARALLEL)
    abort ();

  /* Check for a NULL entry, used to indicate that the parameter goes
     both on the stack and in registers.  */
  if (XEXP (XVECEXP (src, 0, 0), 0))
    start = 0;
  else
    start = 1;

  tmps = (rtx *) alloca (sizeof (rtx) * XVECLEN (src, 0));

  /* Copy the (probable) hard regs into pseudos.  */
  for (i = start; i < XVECLEN (src, 0); i++)
    {
      rtx reg = XEXP (XVECEXP (src, 0, i), 0);
      tmps[i] = gen_reg_rtx (GET_MODE (reg));
      emit_move_insn (tmps[i], reg);
    }
  emit_queue ();

  /* If we won't be storing directly into memory, protect the real destination
     from strange tricks we might play.  */
  dst = orig_dst;
  if (GET_CODE (dst) == PARALLEL)
    {
      rtx temp;

      /* We can get a PARALLEL dst if there is a conditional expression in
	 a return statement.  In that case, the dst and src are the same,
	 so no action is necessary.  */
      if (rtx_equal_p (dst, src))
	return;

      /* It is unclear if we can ever reach here, but we may as well handle
	 it.  Allocate a temporary, and split this into a store/load to/from
	 the temporary.  */

      temp = assign_stack_temp (GET_MODE (dst), ssize, 0);
      emit_group_store (temp, src, ssize);
      emit_group_load (dst, temp, ssize);
      return;
    }
  else if (GET_CODE (dst) != MEM && GET_CODE (dst) != CONCAT)
    {
      dst = gen_reg_rtx (GET_MODE (orig_dst));
      /* Make life a bit easier for combine.  */
      emit_move_insn (dst, const0_rtx);
    }

  /* Process the pieces.  */
  for (i = start; i < XVECLEN (src, 0); i++)
    {
      HOST_WIDE_INT bytepos = INTVAL (XEXP (XVECEXP (src, 0, i), 1));
      enum machine_mode mode = GET_MODE (tmps[i]);
      unsigned int bytelen = GET_MODE_SIZE (mode);
      rtx dest = dst;

      /* Handle trailing fragments that run over the size of the struct.  */
      if (ssize >= 0 && bytepos + (HOST_WIDE_INT) bytelen > ssize)
	{
	  if (BYTES_BIG_ENDIAN)
	    {
	      int shift = (bytelen - (ssize - bytepos)) * BITS_PER_UNIT;
	      expand_binop (mode, ashr_optab, tmps[i], GEN_INT (shift),
			    tmps[i], 0, OPTAB_WIDEN);
	    }
	  bytelen = ssize - bytepos;
	}

      if (GET_CODE (dst) == CONCAT)
	{
	  if (bytepos + bytelen <= GET_MODE_SIZE (GET_MODE (XEXP (dst, 0))))
	    dest = XEXP (dst, 0);
	  else if (bytepos >= GET_MODE_SIZE (GET_MODE (XEXP (dst, 0))))
	    {
	      bytepos -= GET_MODE_SIZE (GET_MODE (XEXP (dst, 0)));
	      dest = XEXP (dst, 1);
	    }
	  else
	    abort ();
	}

      /* Optimize the access just a bit.  */
      if (GET_CODE (dest) == MEM
	  && MEM_ALIGN (dest) >= GET_MODE_ALIGNMENT (mode)
	  && bytepos * BITS_PER_UNIT % GET_MODE_ALIGNMENT (mode) == 0
	  && bytelen == GET_MODE_SIZE (mode))
	emit_move_insn (adjust_address (dest, mode, bytepos), tmps[i]);
      else
	store_bit_field (dest, bytelen * BITS_PER_UNIT, bytepos * BITS_PER_UNIT,
			 mode, tmps[i], ssize);
    }

  emit_queue ();

  /* Copy from the pseudo into the (probable) hard reg.  */
  if (GET_CODE (dst) == REG)
    emit_move_insn (orig_dst, dst);
}

/* Generate code to copy a BLKmode object of TYPE out of a
   set of registers starting with SRCREG into TGTBLK.  If TGTBLK
   is null, a stack temporary is created.  TGTBLK is returned.

   The primary purpose of this routine is to handle functions
   that return BLKmode structures in registers.  Some machines
   (the PA for example) want to return all small structures
   in registers regardless of the structure's alignment.  */

rtx
copy_blkmode_from_reg (tgtblk, srcreg, type)
     rtx tgtblk;
     rtx srcreg;
     tree type;
{
  unsigned HOST_WIDE_INT bytes = int_size_in_bytes (type);
  rtx src = NULL, dst = NULL;
  unsigned HOST_WIDE_INT bitsize = MIN (TYPE_ALIGN (type), BITS_PER_WORD);
  unsigned HOST_WIDE_INT bitpos, xbitpos, big_endian_correction = 0;

  if (tgtblk == 0)
    {
      tgtblk = assign_temp (build_qualified_type (type,
						  (TYPE_QUALS (type)
						   | TYPE_QUAL_CONST)),
			    0, 1, 1);
      preserve_temp_slots (tgtblk);
    }

  /* This code assumes srcreg is at least a full word.  If it isn't, copy it
     into a new pseudo which is a full word.

     If FUNCTION_ARG_REG_LITTLE_ENDIAN is set and convert_to_mode does a copy,
     the wrong part of the register gets copied so we fake a type conversion
     in place.  */
  if (GET_MODE (srcreg) != BLKmode
      && GET_MODE_SIZE (GET_MODE (srcreg)) < UNITS_PER_WORD)
    {
      if (FUNCTION_ARG_REG_LITTLE_ENDIAN)
	srcreg = simplify_gen_subreg (word_mode, srcreg, GET_MODE (srcreg), 0);
      else
	srcreg = convert_to_mode (word_mode, srcreg, TREE_UNSIGNED (type));
    }

  /* Structures whose size is not a multiple of a word are aligned
     to the least significant byte (to the right).  On a BYTES_BIG_ENDIAN
     machine, this means we must skip the empty high order bytes when
     calculating the bit offset.  */
  if (BYTES_BIG_ENDIAN
      && !FUNCTION_ARG_REG_LITTLE_ENDIAN
      && bytes % UNITS_PER_WORD)
    big_endian_correction
      = (BITS_PER_WORD - ((bytes % UNITS_PER_WORD) * BITS_PER_UNIT));

  /* Copy the structure BITSIZE bites at a time.

     We could probably emit more efficient code for machines which do not use
     strict alignment, but it doesn't seem worth the effort at the current
     time.  */
  for (bitpos = 0, xbitpos = big_endian_correction;
       bitpos < bytes * BITS_PER_UNIT;
       bitpos += bitsize, xbitpos += bitsize)
    {
      /* We need a new source operand each time xbitpos is on a
	 word boundary and when xbitpos == big_endian_correction
	 (the first time through).  */
      if (xbitpos % BITS_PER_WORD == 0
	  || xbitpos == big_endian_correction)
	src = operand_subword_force (srcreg, xbitpos / BITS_PER_WORD,
				     GET_MODE (srcreg));

      /* We need a new destination operand each time bitpos is on
	 a word boundary.  */
      if (bitpos % BITS_PER_WORD == 0)
	dst = operand_subword (tgtblk, bitpos / BITS_PER_WORD, 1, BLKmode);

      /* Use xbitpos for the source extraction (right justified) and
	 xbitpos for the destination store (left justified).  */
      store_bit_field (dst, bitsize, bitpos % BITS_PER_WORD, word_mode,
		       extract_bit_field (src, bitsize,
					  xbitpos % BITS_PER_WORD, 1,
					  NULL_RTX, word_mode, word_mode,
					  BITS_PER_WORD),
		       BITS_PER_WORD);
    }

  return tgtblk;
}

/* Add a USE expression for REG to the (possibly empty) list pointed
   to by CALL_FUSAGE.  REG must denote a hard register.  */

void
use_reg (call_fusage, reg)
     rtx *call_fusage, reg;
{
  if (GET_CODE (reg) != REG
      || REGNO (reg) >= FIRST_PSEUDO_REGISTER)
    abort ();

  *call_fusage
    = gen_rtx_EXPR_LIST (VOIDmode,
			 gen_rtx_USE (VOIDmode, reg), *call_fusage);
}

/* Add USE expressions to *CALL_FUSAGE for each of NREGS consecutive regs,
   starting at REGNO.  All of these registers must be hard registers.  */

void
use_regs (call_fusage, regno, nregs)
     rtx *call_fusage;
     int regno;
     int nregs;
{
  int i;

  if (regno + nregs > FIRST_PSEUDO_REGISTER)
    abort ();

  for (i = 0; i < nregs; i++)
    use_reg (call_fusage, gen_rtx_REG (reg_raw_mode[regno + i], regno + i));
}

/* Add USE expressions to *CALL_FUSAGE for each REG contained in the
   PARALLEL REGS.  This is for calls that pass values in multiple
   non-contiguous locations.  The Irix 6 ABI has examples of this.  */

void
use_group_regs (call_fusage, regs)
     rtx *call_fusage;
     rtx regs;
{
  int i;

  for (i = 0; i < XVECLEN (regs, 0); i++)
    {
      rtx reg = XEXP (XVECEXP (regs, 0, i), 0);

      /* A NULL entry means the parameter goes both on the stack and in
	 registers.  This can also be a MEM for targets that pass values
	 partially on the stack and partially in registers.  */
      if (reg != 0 && GET_CODE (reg) == REG)
	use_reg (call_fusage, reg);
    }
}


int
can_store_by_pieces (len, constfun, constfundata, align)
     unsigned HOST_WIDE_INT len;
     rtx (*constfun) PARAMS ((PTR, HOST_WIDE_INT, enum machine_mode));
     PTR constfundata;
     unsigned int align;
{
  unsigned HOST_WIDE_INT max_size, l;
  HOST_WIDE_INT offset = 0;
  enum machine_mode mode, tmode;
  enum insn_code icode;
  int reverse;
  rtx cst;

  if (! MOVE_BY_PIECES_P (len, align))
    return 0;

  if (! SLOW_UNALIGNED_ACCESS (word_mode, align)
      || align > (unsigned int) (MOVE_MAX * BITS_PER_UNIT)
      || align >= BIGGEST_ALIGNMENT)
    align = MOVE_MAX * BITS_PER_UNIT;

  /* We would first store what we can in the largest integer mode, then go to
     successively smaller modes.  */

  for (reverse = 0;
       reverse <= (HAVE_PRE_DECREMENT || HAVE_POST_DECREMENT);
       reverse++)
    {
      l = len;
      mode = VOIDmode;
      max_size = MOVE_MAX_PIECES + 1;
      while (max_size > 1)
	{
	  for (tmode = GET_CLASS_NARROWEST_MODE (MODE_INT);
	       tmode != VOIDmode; tmode = GET_MODE_WIDER_MODE (tmode))
	    if (GET_MODE_SIZE (tmode) < max_size)
	      mode = tmode;

	  if (mode == VOIDmode)
	    break;

	  icode = mov_optab->handlers[(int) mode].insn_code;
	  if (icode != CODE_FOR_nothing
	      && align >= GET_MODE_ALIGNMENT (mode))
	    {
	      unsigned int size = GET_MODE_SIZE (mode);

	      while (l >= size)
		{
		  if (reverse)
		    offset -= size;

		  cst = (*constfun) (constfundata, offset, mode);
		  if (!LEGITIMATE_CONSTANT_P (cst))
		    return 0;

		  if (!reverse)
		    offset += size;

		  l -= size;
		}
	    }

	  max_size = GET_MODE_SIZE (mode);
	}

      /* The code above should have handled everything.  */
      if (l != 0)
	abort ();
    }

  return 1;
}

/* Generate several move instructions to store LEN bytes generated by
   CONSTFUN to block TO.  (A MEM rtx with BLKmode).  CONSTFUNDATA is a
   pointer which will be passed as argument in every CONSTFUN call.
   ALIGN is maximum alignment we can assume.  */

void
store_by_pieces (to, len, constfun, constfundata, align)
     rtx to;
     unsigned HOST_WIDE_INT len;
     rtx (*constfun) PARAMS ((PTR, HOST_WIDE_INT, enum machine_mode));
     PTR constfundata;
     unsigned int align;
{
  struct store_by_pieces data;

  if (! MOVE_BY_PIECES_P (len, align))
    abort ();
  to = protect_from_queue (to, 1);
  data.constfun = constfun;
  data.constfundata = constfundata;
  data.len = len;
  data.to = to;
  store_by_pieces_1 (&data, align);
}

/* Generate several move instructions to clear LEN bytes of block TO.  (A MEM
   rtx with BLKmode).  The caller must pass TO through protect_from_queue
   before calling. ALIGN is maximum alignment we can assume.  */

static void
clear_by_pieces (to, len, align)
     rtx to;
     unsigned HOST_WIDE_INT len;
     unsigned int align;
{
  struct store_by_pieces data;

  data.constfun = clear_by_pieces_1;
  data.constfundata = NULL;
  data.len = len;
  data.to = to;
  store_by_pieces_1 (&data, align);
}

/* Callback routine for clear_by_pieces.
   Return const0_rtx unconditionally.  */

static rtx
clear_by_pieces_1 (data, offset, mode)
     PTR data ATTRIBUTE_UNUSED;
     HOST_WIDE_INT offset ATTRIBUTE_UNUSED;
     enum machine_mode mode ATTRIBUTE_UNUSED;
{
  return const0_rtx;
}

/* Subroutine of clear_by_pieces and store_by_pieces.
   Generate several move instructions to store LEN bytes of block TO.  (A MEM
   rtx with BLKmode).  The caller must pass TO through protect_from_queue
   before calling.  ALIGN is maximum alignment we can assume.  */

static void
store_by_pieces_1 (data, align)
     struct store_by_pieces *data;
     unsigned int align;
{
  rtx to_addr = XEXP (data->to, 0);
  unsigned HOST_WIDE_INT max_size = MOVE_MAX_PIECES + 1;
  enum machine_mode mode = VOIDmode, tmode;
  enum insn_code icode;

  data->offset = 0;
  data->to_addr = to_addr;
  data->autinc_to
    = (GET_CODE (to_addr) == PRE_INC || GET_CODE (to_addr) == PRE_DEC
       || GET_CODE (to_addr) == POST_INC || GET_CODE (to_addr) == POST_DEC);

  data->explicit_inc_to = 0;
  data->reverse
    = (GET_CODE (to_addr) == PRE_DEC || GET_CODE (to_addr) == POST_DEC);
  if (data->reverse)
    data->offset = data->len;

  /* If storing requires more than two move insns,
     copy addresses to registers (to make displacements shorter)
     and use post-increment if available.  */
  if (!data->autinc_to
      && move_by_pieces_ninsns (data->len, align) > 2)
    {
      /* Determine the main mode we'll be using.  */
      for (tmode = GET_CLASS_NARROWEST_MODE (MODE_INT);
	   tmode != VOIDmode; tmode = GET_MODE_WIDER_MODE (tmode))
	if (GET_MODE_SIZE (tmode) < max_size)
	  mode = tmode;

      if (USE_STORE_PRE_DECREMENT (mode) && data->reverse && ! data->autinc_to)
	{
	  data->to_addr = copy_addr_to_reg (plus_constant (to_addr, data->len));
	  data->autinc_to = 1;
	  data->explicit_inc_to = -1;
	}

      if (USE_STORE_POST_INCREMENT (mode) && ! data->reverse
	  && ! data->autinc_to)
	{
	  data->to_addr = copy_addr_to_reg (to_addr);
	  data->autinc_to = 1;
	  data->explicit_inc_to = 1;
	}

      if ( !data->autinc_to && CONSTANT_P (to_addr))
	data->to_addr = copy_addr_to_reg (to_addr);
    }

  if (! SLOW_UNALIGNED_ACCESS (word_mode, align)
      || align > (unsigned int) (MOVE_MAX * BITS_PER_UNIT)
      || align >= BIGGEST_ALIGNMENT)
    align = MOVE_MAX * BITS_PER_UNIT;

  /* First store what we can in the largest integer mode, then go to
     successively smaller modes.  */

  while (max_size > 1)
    {
      for (tmode = GET_CLASS_NARROWEST_MODE (MODE_INT);
	   tmode != VOIDmode; tmode = GET_MODE_WIDER_MODE (tmode))
	if (GET_MODE_SIZE (tmode) < max_size)
	  mode = tmode;

      if (mode == VOIDmode)
	break;

      icode = mov_optab->handlers[(int) mode].insn_code;
      if (icode != CODE_FOR_nothing && align >= GET_MODE_ALIGNMENT (mode))
	store_by_pieces_2 (GEN_FCN (icode), mode, data);

      max_size = GET_MODE_SIZE (mode);
    }

  /* The code above should have handled everything.  */
  if (data->len != 0)
    abort ();
}

/* Subroutine of store_by_pieces_1.  Store as many bytes as appropriate
   with move instructions for mode MODE.  GENFUN is the gen_... function
   to make a move insn for that mode.  DATA has all the other info.  */

static void
store_by_pieces_2 (genfun, mode, data)
     rtx (*genfun) PARAMS ((rtx, ...));
     enum machine_mode mode;
     struct store_by_pieces *data;
{
  unsigned int size = GET_MODE_SIZE (mode);
  rtx to1, cst;
  tree exp;

  /* PDP-10: If words from byte object, convert object address from a
     byte pointer to a word pointer.

     FIXME: If the original byte pointer was converted from a word
     pointer, this will come out as two mutually redundant
     conversions.  */
  if (GET_MODE_SIZE (mode) >= UNITS_PER_WORD
      && GET_CODE (data->to) == MEM
      && (exp = MEM_EXPR (data->to)) != NULL
      && TREE_TYPE (exp) != void_type_node
      && pdp10_bytesize (TREE_TYPE (exp)) < 32)
    {
      rtx addr = force_reg (Pmode, XEXP (data->to, 0));
      addr = pdp10_convert_ptr (NULL_TREE, addr, NULL_RTX,
				pdp10_bytesize (TREE_TYPE (exp)), 36, 1);
      data->to = change_address (data->to, VOIDmode, addr);
      data->to_addr = XEXP (data->to, 0);
    }

  while (data->len >= size)
    {
      if (data->reverse)
	data->offset -= size;

      if (data->autinc_to)
	to1 = adjust_automodify_address (data->to, mode, data->to_addr,
					 data->offset);
      else
	to1 = adjust_address (data->to, mode, data->offset);

      if (HAVE_PRE_DECREMENT && data->explicit_inc_to < 0)
	emit_insn (gen_add2_insn (data->to_addr,
				  GEN_INT (-(HOST_WIDE_INT) size)));

      cst = (*data->constfun) (data->constfundata, data->offset, mode);
      emit_insn ((*genfun) (to1, cst));

      if (HAVE_POST_INCREMENT && data->explicit_inc_to > 0)
	emit_insn (gen_add2_insn (data->to_addr, GEN_INT (size)));

      if (! data->reverse)
	data->offset += size;

      data->len -= size;
    }
}

/* Write zeros through the storage of OBJECT.  If OBJECT has BLKmode, SIZE is
   its length in bytes.  */

rtx
clear_storage (object, size)
     rtx object;
     rtx size;
{
#ifdef TARGET_MEM_FUNCTIONS
  static tree fn;
  tree call_expr, arg_list;
#endif
  rtx retval = 0;
  unsigned int align = (GET_CODE (object) == MEM ? MEM_ALIGN (object)
			: GET_MODE_ALIGNMENT (GET_MODE (object)));

  /* If OBJECT is not BLKmode and SIZE is the same size as its mode,
     just move a zero.  Otherwise, do this a piece at a time.  */
  if (GET_MODE (object) != BLKmode
      && GET_CODE (size) == CONST_INT
      && GET_MODE_SIZE (GET_MODE (object)) == (unsigned int) INTVAL (size))
    emit_move_insn (object, CONST0_RTX (GET_MODE (object)));
  else
    {
      object = protect_from_queue (object, 1);
      size = protect_from_queue (size, 0);

      if (GET_CODE (size) == CONST_INT
	  && MOVE_BY_PIECES_P (INTVAL (size), align))
	clear_by_pieces (object, INTVAL (size), align);
      else
	{
	  /* Try the most limited insn first, because there's no point
	     including more than one in the machine description unless
	     the more limited one has some advantage.  */

	  rtx opalign = GEN_INT (align / BITS_PER_UNIT);
	  enum machine_mode mode;

	  for (mode = GET_CLASS_NARROWEST_MODE (MODE_INT); mode != VOIDmode;
	       mode = GET_MODE_WIDER_MODE (mode))
	    {
	      enum insn_code code = clrstr_optab[(int) mode];
	      insn_operand_predicate_fn pred;

	      if (code != CODE_FOR_nothing
		  /* We don't need MODE to be narrower than
		     BITS_PER_HOST_WIDE_INT here because if SIZE is less than
		     the mode mask, as it is returned by the macro, it will
		     definitely be less than the actual mode mask.  */
		  && ((GET_CODE (size) == CONST_INT
		       && ((unsigned HOST_WIDE_INT) INTVAL (size)
			   <= (GET_MODE_MASK (mode) >> 1)))
		      || GET_MODE_BITSIZE (mode) >= BITS_PER_WORD)
		  && ((pred = insn_data[(int) code].operand[0].predicate) == 0
		      || (*pred) (object, BLKmode))
		  && ((pred = insn_data[(int) code].operand[2].predicate) == 0
		      || (*pred) (opalign, VOIDmode)))
		{
		  rtx op1;
		  rtx last = get_last_insn ();
		  rtx pat;

		  op1 = convert_to_mode (mode, size, 1);
		  pred = insn_data[(int) code].operand[1].predicate;
		  if (pred != 0 && ! (*pred) (op1, mode))
		    op1 = copy_to_mode_reg (mode, op1);

		  pat = GEN_FCN ((int) code) (object, op1, opalign);
		  if (pat)
		    {
		      emit_insn (pat);
		      return 0;
		    }
		  else
		    delete_insns_since (last);
		}
	    }

	  /* OBJECT or SIZE may have been passed through protect_from_queue.

	     It is unsafe to save the value generated by protect_from_queue
	     and reuse it later.  Consider what happens if emit_queue is
	     called before the return value from protect_from_queue is used.

	     Expansion of the CALL_EXPR below will call emit_queue before
	     we are finished emitting RTL for argument setup.  So if we are
	     not careful we could get the wrong value for an argument.

	     To avoid this problem we go ahead and emit code to copy OBJECT
	     and SIZE into new pseudos.  We can then place those new pseudos
	     into an RTL_EXPR and use them later, even after a call to
	     emit_queue.

	     Note this is not strictly needed for library calls since they
	     do not call emit_queue before loading their arguments.  However,
	     we may need to have library calls call emit_queue in the future
	     since failing to do so could cause problems for targets which
	     define SMALL_REGISTER_CLASSES and pass arguments in registers.  */
	  object = copy_to_mode_reg (Pmode, XEXP (object, 0));

#ifdef TARGET_MEM_FUNCTIONS
	  size = copy_to_mode_reg (TYPE_MODE (sizetype), size);
#else
	  size = convert_to_mode (TYPE_MODE (integer_type_node), size,
				  TREE_UNSIGNED (integer_type_node));
	  size = copy_to_mode_reg (TYPE_MODE (integer_type_node), size);
#endif

#ifdef TARGET_MEM_FUNCTIONS
	  /* It is incorrect to use the libcall calling conventions to call
	     memset in this context.

	     This could be a user call to memset and the user may wish to
	     examine the return value from memset.

	     For targets where libcalls and normal calls have different
	     conventions for returning pointers, we could end up generating
	     incorrect code.

	     So instead of using a libcall sequence we build up a suitable
	     CALL_EXPR and expand the call in the normal fashion.  */
	  if (fn == NULL_TREE)
	    {
	      tree fntype;

	      /* This was copied from except.c, I don't know if all this is
		 necessary in this context or not.  */
	      fn = get_identifier ("memset");
	      fntype = build_pointer_type (void_type_node);
	      fntype = build_function_type (fntype, NULL_TREE);
	      fn = build_decl (FUNCTION_DECL, fn, fntype);
	      ggc_add_tree_root (&fn, 1);
	      DECL_EXTERNAL (fn) = 1;
	      TREE_PUBLIC (fn) = 1;
	      DECL_ARTIFICIAL (fn) = 1;
	      TREE_NOTHROW (fn) = 1;
	      make_decl_rtl (fn, NULL);
	      assemble_external (fn);
	    }

	  /* We need to make an argument list for the function call.

	     memset has three arguments, the first is a void * addresses, the
	     second an integer with the initialization value, the last is a
	     size_t byte count for the copy.  */
	  arg_list
	    = build_tree_list (NULL_TREE,
			       make_tree (build_pointer_type (void_type_node),
					  object));
	  TREE_CHAIN (arg_list)
	    = build_tree_list (NULL_TREE,
			       make_tree (integer_type_node, const0_rtx));
	  TREE_CHAIN (TREE_CHAIN (arg_list))
	    = build_tree_list (NULL_TREE, make_tree (sizetype, size));
	  TREE_CHAIN (TREE_CHAIN (TREE_CHAIN (arg_list))) = NULL_TREE;

	  /* Now we have to build up the CALL_EXPR itself.  */
	  call_expr = build1 (ADDR_EXPR,
			      build_pointer_type (TREE_TYPE (fn)), fn);
	  call_expr = build (CALL_EXPR, TREE_TYPE (TREE_TYPE (fn)),
			     call_expr, arg_list, NULL_TREE);
	  TREE_SIDE_EFFECTS (call_expr) = 1;

	  retval = expand_expr (call_expr, NULL_RTX, VOIDmode, 0);
#else
	  emit_library_call (bzero_libfunc, LCT_NORMAL,
			     VOIDmode, 2, object, Pmode, size,
			     TYPE_MODE (integer_type_node));
#endif

	  /* If we are initializing a readonly value, show the above call
	     clobbered it.  Otherwise, a load from it may erroneously be
	     hoisted from a loop.  */
	  if (RTX_UNCHANGING_P (object))
	    emit_insn (gen_rtx_CLOBBER (VOIDmode, object));
	}
    }

  return retval;
}

/* Generate code to copy Y into X.
   Both Y and X must have the same mode, except that
   Y can be a constant with VOIDmode.
   This mode cannot be BLKmode; use emit_block_move for that.

   Return the last instruction emitted.  */

rtx
emit_move_insn (x, y)
     rtx x, y;
{
  enum machine_mode mode = GET_MODE (x);
  rtx y_cst = NULL_RTX;
  rtx last_insn;

  x = protect_from_queue (x, 1);
  y = protect_from_queue (y, 0);

  if (mode == BLKmode || (GET_MODE (y) != mode && GET_MODE (y) != VOIDmode))
    abort ();

  /* Never force constant_p_rtx to memory.  */
  if (GET_CODE (y) == CONSTANT_P_RTX)
    ;
  else if (CONSTANT_P (y) && ! LEGITIMATE_CONSTANT_P (y))
    {
      y_cst = y;
      y = force_const_mem (mode, y);
    }

  /* If X or Y are memory references, verify that their addresses are valid
     for the machine.  */
  if (GET_CODE (x) == MEM
      && ((! memory_address_p (GET_MODE (x), XEXP (x, 0))
	   && ! push_operand (x, GET_MODE (x)))
	  || (flag_force_addr
	      && CONSTANT_ADDRESS_P (XEXP (x, 0)))))
    x = validize_mem (x);

  if (GET_CODE (y) == MEM
      && (! memory_address_p (GET_MODE (y), XEXP (y, 0))
	  || (flag_force_addr
	      && CONSTANT_ADDRESS_P (XEXP (y, 0)))))
    y = validize_mem (y);

  if (mode == BLKmode)
    abort ();

#if REAL_BITS_PER_UNIT == 36
  /* Prove the selector before the generated move expander starts its
     private instruction sequence. */
  if ((mode == HImode || mode == QImode)
      && pdp10_expand_known_narrow_store (x, y))
    return get_last_insn ();
#endif
  last_insn = emit_move_insn_1 (x, y);

  if (y_cst && GET_CODE (x) == REG)
    set_unique_reg_note (last_insn, REG_EQUAL, y_cst);

  return last_insn;
}

/* Low level part of emit_move_insn.
   Called just like emit_move_insn, but assumes X and Y
   are basically valid.  */

rtx
emit_move_insn_1 (x, y)
     rtx x, y;
{
  enum machine_mode mode = GET_MODE (x);
  enum machine_mode submode;
  enum mode_class class = GET_MODE_CLASS (mode);

  if ((unsigned int) mode >= (unsigned int) MAX_MACHINE_MODE)
    abort ();

  if (mov_optab->handlers[(int) mode].insn_code != CODE_FOR_nothing)
    return
      emit_insn (GEN_FCN (mov_optab->handlers[(int) mode].insn_code) (x, y));

  /* Expand complex moves by moving real part and imag part, if possible.  */
  else if ((class == MODE_COMPLEX_FLOAT || class == MODE_COMPLEX_INT)
	   && BLKmode != (submode = mode_for_size ((GET_MODE_UNIT_SIZE (mode)
						    * BITS_PER_UNIT),
						   (class == MODE_COMPLEX_INT
						    ? MODE_INT : MODE_FLOAT),
						   0))
	   && (mov_optab->handlers[(int) submode].insn_code
	       != CODE_FOR_nothing))
    {
      /* Don't split destination if it is a stack push.  */
      int stack = push_operand (x, GET_MODE (x));

#ifdef PUSH_ROUNDING
      /* In case we output to the stack, but the size is smaller machine can
	 push exactly, we need to use move instructions.  */
      if (stack
	  && (PUSH_ROUNDING (GET_MODE_SIZE (submode))
	      != GET_MODE_SIZE (submode)))
	{
	  rtx temp;
	  HOST_WIDE_INT offset1, offset2;

	  /* Do not use anti_adjust_stack, since we don't want to update
	     stack_pointer_delta.  */
	  temp = expand_binop (Pmode,
#ifdef STACK_GROWS_DOWNWARD
			       sub_optab,
#else
			       add_optab,
#endif
			       stack_pointer_rtx,
			       GEN_INT
				 (PUSH_ROUNDING
				  (GET_MODE_SIZE (GET_MODE (x)))),
			       stack_pointer_rtx, 0, OPTAB_LIB_WIDEN);

	  if (temp != stack_pointer_rtx)
	    emit_move_insn (stack_pointer_rtx, temp);

#ifdef STACK_GROWS_DOWNWARD
	  offset1 = 0;
	  offset2 = GET_MODE_SIZE (submode);
#else
	  offset1 = -PUSH_ROUNDING (GET_MODE_SIZE (GET_MODE (x)));
	  offset2 = (-PUSH_ROUNDING (GET_MODE_SIZE (GET_MODE (x)))
		     + GET_MODE_SIZE (submode));
#endif

	  emit_move_insn (change_address (x, submode,
					  gen_rtx_PLUS (Pmode,
						        stack_pointer_rtx,
							GEN_INT (offset1))),
			  gen_realpart (submode, y));
	  emit_move_insn (change_address (x, submode,
					  gen_rtx_PLUS (Pmode,
						        stack_pointer_rtx,
							GEN_INT (offset2))),
			  gen_imagpart (submode, y));
	}
      else
#endif
      /* If this is a stack, push the highpart first, so it
	 will be in the argument order.

	 In that case, change_address is used only to convert
	 the mode, not to change the address.  */
      if (stack)
	{
	  /* Note that the real part always precedes the imag part in memory
	     regardless of machine's endianness.  */
#ifdef STACK_GROWS_DOWNWARD
	  emit_insn (GEN_FCN (mov_optab->handlers[(int) submode].insn_code)
		     (gen_rtx_MEM (submode, XEXP (x, 0)),
		      gen_imagpart (submode, y)));
	  emit_insn (GEN_FCN (mov_optab->handlers[(int) submode].insn_code)
		     (gen_rtx_MEM (submode, XEXP (x, 0)),
		      gen_realpart (submode, y)));
#else
	  emit_insn (GEN_FCN (mov_optab->handlers[(int) submode].insn_code)
		     (gen_rtx_MEM (submode, XEXP (x, 0)),
		      gen_realpart (submode, y)));
	  emit_insn (GEN_FCN (mov_optab->handlers[(int) submode].insn_code)
		     (gen_rtx_MEM (submode, XEXP (x, 0)),
		      gen_imagpart (submode, y)));
#endif
	}
      else
	{
	  rtx realpart_x, realpart_y;
	  rtx imagpart_x, imagpart_y;

	  /* If this is a complex value with each part being smaller than a
	     word, the usual calling sequence will likely pack the pieces into
	     a single register.  Unfortunately, SUBREG of hard registers only
	     deals in terms of words, so we have a problem converting input
	     arguments to the CONCAT of two registers that is used elsewhere
	     for complex values.  If this is before reload, we can copy it into
	     memory and reload.  FIXME, we should see about using extract and
	     insert on integer registers, but complex short and complex char
	     variables should be rarely used.  */
	  if (GET_MODE_BITSIZE (mode) < 2 * BITS_PER_WORD
	      && (reload_in_progress | reload_completed) == 0)
	    {
	      int packed_dest_p
		= (REG_P (x) && REGNO (x) < FIRST_PSEUDO_REGISTER);
	      int packed_src_p
		= (REG_P (y) && REGNO (y) < FIRST_PSEUDO_REGISTER);

	      if (packed_dest_p || packed_src_p)
		{
		  enum mode_class reg_class = ((class == MODE_COMPLEX_FLOAT)
					       ? MODE_FLOAT : MODE_INT);

		  enum machine_mode reg_mode
		    = mode_for_size (GET_MODE_BITSIZE (mode), reg_class, 1);

		  if (reg_mode != BLKmode)
		    {
		      rtx mem = assign_stack_temp (reg_mode,
						   GET_MODE_SIZE (mode), 0);
		      rtx cmem = adjust_address (mem, mode, 0);

		      cfun->cannot_inline
			= N_("function using short complex types cannot be inline");

		      if (packed_dest_p)
			{
			  rtx sreg = gen_rtx_SUBREG (reg_mode, x, 0);

			  emit_move_insn_1 (cmem, y);
			  return emit_move_insn_1 (sreg, mem);
			}
		      else
			{
			  rtx sreg = gen_rtx_SUBREG (reg_mode, y, 0);

			  emit_move_insn_1 (mem, sreg);
			  return emit_move_insn_1 (x, cmem);
			}
		    }
		}
	    }

	  realpart_x = gen_realpart (submode, x);
	  realpart_y = gen_realpart (submode, y);
	  imagpart_x = gen_imagpart (submode, x);
	  imagpart_y = gen_imagpart (submode, y);

	  /* Show the output dies here.  This is necessary for SUBREGs
	     of pseudos since we cannot track their lifetimes correctly;
	     hard regs shouldn't appear here except as return values.
	     We never want to emit such a clobber after reload.  */
	  if (x != y
	      && ! (reload_in_progress || reload_completed)
	      && (GET_CODE (realpart_x) == SUBREG
		  || GET_CODE (imagpart_x) == SUBREG))
	    emit_insn (gen_rtx_CLOBBER (VOIDmode, x));

	  emit_insn (GEN_FCN (mov_optab->handlers[(int) submode].insn_code)
		     (realpart_x, realpart_y));
	  emit_insn (GEN_FCN (mov_optab->handlers[(int) submode].insn_code)
		     (imagpart_x, imagpart_y));
	}

      return get_last_insn ();
    }

  /* This will handle any multi-word mode that lacks a move_insn pattern.
     However, you will get better code if you define such patterns,
     even if they must turn into multiple assembler instructions.  */
  else if (GET_MODE_SIZE (mode) > UNITS_PER_WORD)
    {
      rtx last_insn = 0;
      rtx seq, inner;
      int need_clobber;
      int i;

#ifdef PUSH_ROUNDING

      /* If X is a push on the stack, do the push now and replace
	 X with a reference to the stack pointer.  */
      if (push_operand (x, GET_MODE (x)))
	{
	  rtx temp;
	  enum rtx_code code;
	  
	  /* Do not use anti_adjust_stack, since we don't want to update
	     stack_pointer_delta.  */
	  temp = expand_binop (Pmode,
#ifdef STACK_GROWS_DOWNWARD
			       sub_optab,
#else
			       add_optab,
#endif
			       stack_pointer_rtx,
			       GEN_INT
				 (PUSH_ROUNDING
				  (GET_MODE_SIZE (GET_MODE (x)))),
			       stack_pointer_rtx, 0, OPTAB_LIB_WIDEN);

          if (temp != stack_pointer_rtx)
            emit_move_insn (stack_pointer_rtx, temp);

	  code = GET_CODE (XEXP (x, 0));

	  /* Just hope that small offsets off SP are OK.  */
	  if (code == POST_INC)
	    temp = gen_rtx_PLUS (Pmode, stack_pointer_rtx, 
				GEN_INT (-((HOST_WIDE_INT)
					   GET_MODE_SIZE (GET_MODE (x)))));
	  else if (code == POST_DEC)
	    temp = gen_rtx_PLUS (Pmode, stack_pointer_rtx, 
				GEN_INT (GET_MODE_SIZE (GET_MODE (x))));
	  else
	    temp = stack_pointer_rtx;

	  x = change_address (x, VOIDmode, temp);
	}
#endif

      /* If we are in reload, see if either operand is a MEM whose address
	 is scheduled for replacement.  */
      if (reload_in_progress && GET_CODE (x) == MEM
	  && (inner = find_replacement (&XEXP (x, 0))) != XEXP (x, 0))
	x = replace_equiv_address_nv (x, inner);
      if (reload_in_progress && GET_CODE (y) == MEM
	  && (inner = find_replacement (&XEXP (y, 0))) != XEXP (y, 0))
	y = replace_equiv_address_nv (y, inner);

      start_sequence ();

      need_clobber = 0;
      for (i = 0;
	   i < (GET_MODE_SIZE (mode) + (UNITS_PER_WORD - 1)) / UNITS_PER_WORD;
	   i++)
	{
	  rtx xpart = operand_subword (x, i, 1, mode);
	  rtx ypart = operand_subword (y, i, 1, mode);

	  /* If we can't get a part of Y, put Y into memory if it is a
	     constant.  Otherwise, force it into a register.  If we still
	     can't get a part of Y, abort.  */
	  if (ypart == 0 && CONSTANT_P (y))
	    {
	      y = force_const_mem (mode, y);
	      ypart = operand_subword (y, i, 1, mode);
	    }
	  else if (ypart == 0)
	    ypart = operand_subword_force (y, i, mode);

	  if (xpart == 0 || ypart == 0)
	    abort ();

	  need_clobber |= (GET_CODE (xpart) == SUBREG);

	  last_insn = emit_move_insn (xpart, ypart);
	}

      seq = gen_sequence ();
      end_sequence ();

      /* Show the output dies here.  This is necessary for SUBREGs
	 of pseudos since we cannot track their lifetimes correctly;
	 hard regs shouldn't appear here except as return values.
	 We never want to emit such a clobber after reload.  */
      if (x != y
	  && ! (reload_in_progress || reload_completed)
	  && need_clobber != 0)
	emit_insn (gen_rtx_CLOBBER (VOIDmode, x));

      emit_insn (seq);

      return last_insn;
    }
  else
    abort ();
}

/* Pushing data onto the stack.  */

/* Push a block of length SIZE (perhaps variable)
   and return an rtx to address the beginning of the block.
   Note that it is not possible for the value returned to be a QUEUED.
   The value may be virtual_outgoing_args_rtx.

   EXTRA is the number of bytes of padding to push in addition to SIZE.
   BELOW nonzero means this padding comes at low addresses;
   otherwise, the padding comes at high addresses.  */

rtx
push_block (size, extra, below)
     rtx size;
     int extra, below;
{
  rtx temp;

  size = convert_modes (Pmode, ptr_mode, size, 1);
  if (CONSTANT_P (size))
    anti_adjust_stack (plus_constant (size, extra));
  else if (GET_CODE (size) == REG && extra == 0)
    anti_adjust_stack (size);
  else
    {
      temp = copy_to_mode_reg (Pmode, size);
      if (extra != 0)
	temp = expand_binop (Pmode, add_optab, temp, GEN_INT (extra),
			     temp, 0, OPTAB_LIB_WIDEN);
      anti_adjust_stack (temp);
    }

#ifndef STACK_GROWS_DOWNWARD
  if (0)
#else
  if (1)
#endif
    {
      temp = virtual_outgoing_args_rtx;
      if (extra != 0 && below)
	temp = plus_constant (temp, extra);
    }
  else
    {
      if (GET_CODE (size) == CONST_INT)
	temp = plus_constant (virtual_outgoing_args_rtx,
			      -INTVAL (size) - (below ? 0 : extra));
      else if (extra != 0 && !below)
	temp = gen_rtx_PLUS (Pmode, virtual_outgoing_args_rtx,
			     negate_rtx (Pmode, plus_constant (size, extra)));
      else
	temp = gen_rtx_PLUS (Pmode, virtual_outgoing_args_rtx,
			     negate_rtx (Pmode, size));
    }

  return memory_address (GET_CLASS_NARROWEST_MODE (MODE_INT), temp);
}

#ifdef PUSH_ROUNDING

/* Emit single push insn.  */

static void
emit_single_push_insn (mode, x, type)
     rtx x ATTRIBUTE_UNUSED;
     enum machine_mode mode ATTRIBUTE_UNUSED;
     tree type ATTRIBUTE_UNUSED;
{
  rtx dest_addr;
  unsigned rounded_size = PUSH_ROUNDING (GET_MODE_SIZE (mode));
  rtx dest;
  enum insn_code icode;
  insn_operand_predicate_fn pred;

  stack_pointer_delta += PUSH_ROUNDING (GET_MODE_SIZE (mode));
  /* If there is push pattern, use it.  Otherwise try old way of throwing
     MEM representing push operation to move expander.  */
  icode = push_optab->handlers[(int) mode].insn_code;
  if (icode != CODE_FOR_nothing)
    {
      if (((pred = insn_data[(int) icode].operand[0].predicate)
	   && !((*pred) (x, mode))))
	x = force_reg (mode, x);
      emit_insn (GEN_FCN (icode) (x));
      return;
    }
  if (GET_MODE_SIZE (mode) == rounded_size)
    dest_addr = gen_rtx_fmt_e (STACK_PUSH_CODE, Pmode, stack_pointer_rtx);
  else
    {
#ifdef STACK_GROWS_DOWNWARD
      dest_addr = gen_rtx_PLUS (Pmode, stack_pointer_rtx,
				GEN_INT (-(HOST_WIDE_INT) rounded_size));
#else
      dest_addr = gen_rtx_PLUS (Pmode, stack_pointer_rtx,
				GEN_INT (rounded_size));
#endif
      dest_addr = gen_rtx_PRE_MODIFY (Pmode, stack_pointer_rtx, dest_addr);
    }

  dest = gen_rtx_MEM (mode, dest_addr);

  if (type != 0)
    {
      set_mem_attributes (dest, type, 1);

      if (flag_optimize_sibling_calls)
	/* Function incoming arguments may overlap with sibling call
	   outgoing arguments and we cannot allow reordering of reads
	   from function arguments with stores to outgoing arguments
	   of sibling calls.  */
	set_mem_alias_set (dest, 0);
    }
  emit_move_insn (dest, x);
}
#endif

/* Generate code to push X onto the stack, assuming it has mode MODE and
   type TYPE.
   MODE is redundant except when X is a CONST_INT (since they don't
   carry mode info).
   SIZE is an rtx for the size of data to be copied (in bytes),
   needed only if X is BLKmode.

   ALIGN (in bits) is maximum alignment we can assume.

   If PARTIAL and REG are both nonzero, then copy that many of the first<-nope
   words of X into registers starting with REG, and push the rest of X.
   The amount of space pushed is decreased by PARTIAL words,
   rounded *down* to a multiple of PARM_BOUNDARY.
   REG must be a hard register in this case.
   If REG is zero but PARTIAL is not, take any all others actions for an
   argument partially in registers, but do not actually load any
   registers.

   EXTRA is the amount in bytes of extra space to leave next to this arg.
   This is ignored if an argument block has already been allocated.

   On a machine that lacks real push insns, ARGS_ADDR is the address of
   the bottom of the argument block for this call.  We use indexing off there
   to store the arg.  On machines with push insns, ARGS_ADDR is 0 when a
   argument block has not been preallocated.

   ARGS_SO_FAR is the size of args previously pushed for this call.

   REG_PARM_STACK_SPACE is nonzero if functions require stack space
   for arguments passed in registers.  If nonzero, it will be the number
   of bytes required.  */

void
emit_push_insn (x, mode, type, size, align, partial, reg, extra,
		args_addr, args_so_far, reg_parm_stack_space,
                alignment_pad)
     rtx x;
     enum machine_mode mode;
     tree type;
     rtx size;
     unsigned int align;
     int partial;
     rtx reg;
     int extra;
     rtx args_addr;
     rtx args_so_far;
     int reg_parm_stack_space;
     rtx alignment_pad;
{
  rtx xinner;
  enum direction stack_direction
#ifdef STACK_GROWS_DOWNWARD
    = downward;
#else
    = upward;
#endif

  /* Decide where to pad the argument: `downward' for below,
     `upward' for above, or `none' for don't pad it.
     Default is below for small data on big-endian machines; else above.  */
  enum direction where_pad = FUNCTION_ARG_PADDING (mode, type);

  /* Invert direction if stack is post-decrement. 
     FIXME: why?  */
  if (STACK_PUSH_CODE == POST_DEC)
    if (where_pad != none)
      where_pad = (where_pad == downward ? upward : downward);

  xinner = x = protect_from_queue (x, 0);

  if (mode == BLKmode)
    {
      /* Copy a block into the stack, entirely or partially.  */

      rtx temp;
      int used = partial * UNITS_PER_WORD;
      int offset = used % (PARM_BOUNDARY / BITS_PER_UNIT);
      int skip;

      if (size == 0)
	abort ();

      used -= offset;

      /* USED is now the # of bytes we need not copy to the stack
	 because registers will take care of them.  */

      if (partial != 0 && stack_direction == downward)
	xinner = adjust_address (xinner, BLKmode,
				 used / (UNITS_PER_WORD / REAL_UNITS_PER_WORD));

      /* If the partial register-part of the arg counts in its stack size,
	 skip the part of stack space corresponding to the registers.
	 Otherwise, start copying to the beginning of the stack space,
	 by setting SKIP to 0.  */
      skip = (reg_parm_stack_space == 0) ? 0 : used;

#ifdef PUSH_ROUNDING
      /* Do it with several push insns if that doesn't take lots of insns
	 and if there is no difficulty with push insns that skip bytes
	 on the stack for alignment purposes.  */
      if (args_addr == 0
	  && PUSH_ARGS
	  && GET_CODE (size) == CONST_INT
	  && skip == 0
	  && (MOVE_BY_PIECES_P ((unsigned) INTVAL (size) - used, align))
	  /* Here we avoid the case of a structure whose weak alignment
	     forces many pushes of a small amount of data,
	     and such small pushes do rounding that causes trouble.  */
	  && ((! SLOW_UNALIGNED_ACCESS (word_mode, align))
	      || align >= BIGGEST_ALIGNMENT
	      || (PUSH_ROUNDING (align / BITS_PER_UNIT)
		  == (align / BITS_PER_UNIT)))
	  && PUSH_ROUNDING (INTVAL (size)) == INTVAL (size))
	{
	  /* Push padding now if padding above and stack grows down,
	     or if padding below and stack grows up.
	     But if space already allocated, this has already been done.  */
	  if (extra && args_addr == 0
	      && where_pad != none && where_pad != stack_direction)
	    anti_adjust_stack (GEN_INT (extra));

	  move_by_pieces (NULL, xinner, INTVAL (size) - used, align);
	}
      else
#endif /* PUSH_ROUNDING  */
	{
	  rtx target;

	  /* Otherwise make space on the stack and copy the data
	     to the address of that space.  */

	  /* Deduct words put into registers from the size we must copy.  */
	  if (partial != 0)
	    {
	      if (GET_CODE (size) == CONST_INT)
		size = GEN_INT (INTVAL (size) - used);
	      else
		size = expand_binop (GET_MODE (size), sub_optab, size,
				     GEN_INT (used), NULL_RTX, 0,
				     OPTAB_LIB_WIDEN);
	    }

	  /* Get the address of the stack space.
	     In this case, we do not deal with EXTRA separately.
	     A single stack adjust will do.  */
	  if (! args_addr)
	    {
	      temp = push_block (size, extra, where_pad == downward);
	      extra = 0;
	    }
	  else if (GET_CODE (args_so_far) == CONST_INT)
	    temp = memory_address (BLKmode,
				   plus_constant (args_addr,
						  (skip + INTVAL (args_so_far)) / (UNITS_PER_WORD / REAL_UNITS_PER_WORD)));
	  else
	    {
#ifdef __PDP10_H__
      rtx words = expand_simple_binop (Pmode, ASHIFTRT, args_so_far,
                                       GEN_INT (2), NULL_RTX, 0,
                                       OPTAB_DIRECT);
      temp = memory_address (BLKmode,
                             plus_constant (gen_rtx_PLUS (Pmode, args_addr,
                                                          words),
                                            skip / UNITS_PER_WORD));
#else
      temp = memory_address (BLKmode,
                             plus_constant (gen_rtx_PLUS (Pmode, args_addr,
                                                          args_so_far),
                                            skip));
#endif
    }
	  target = gen_rtx_MEM (BLKmode, temp);

	  if (type != 0)
	    {
	      set_mem_attributes (target, type, 1);
	      /* Function incoming arguments may overlap with sibling call
		 outgoing arguments and we cannot allow reordering of reads
		 from function arguments with stores to outgoing arguments
		 of sibling calls.  */
	      set_mem_alias_set (target, 0);
	    }
	  else
	    set_mem_align (target, align);

	  /* TEMP is the address of the block.  Copy the data there.  */
	  if (GET_CODE (size) == CONST_INT
	      && MOVE_BY_PIECES_P ((unsigned) INTVAL (size), align))
	    {
	      move_by_pieces (target, xinner, INTVAL (size), align);
	      goto ret;
	    }
	  else
	    {
	      rtx opalign = GEN_INT (align / BITS_PER_UNIT);
	      enum machine_mode mode;

	      for (mode = GET_CLASS_NARROWEST_MODE (MODE_INT);
		   mode != VOIDmode;
		   mode = GET_MODE_WIDER_MODE (mode))
		{
		  enum insn_code code = movstr_optab[(int) mode];
		  insn_operand_predicate_fn pred;

		  if (code != CODE_FOR_nothing
		      && ((GET_CODE (size) == CONST_INT
			   && ((unsigned HOST_WIDE_INT) INTVAL (size)
			       <= (GET_MODE_MASK (mode) >> 1)))
			  || GET_MODE_BITSIZE (mode) >= BITS_PER_WORD)
		      && (!(pred = insn_data[(int) code].operand[0].predicate)
			  || ((*pred) (target, BLKmode)))
		      && (!(pred = insn_data[(int) code].operand[1].predicate)
			  || ((*pred) (xinner, BLKmode)))
		      && (!(pred = insn_data[(int) code].operand[3].predicate)
			  || ((*pred) (opalign, VOIDmode))))
		    {
		      rtx op2 = convert_to_mode (mode, size, 1);
		      rtx last = get_last_insn ();
		      rtx pat;

		      pred = insn_data[(int) code].operand[2].predicate;
		      if (pred != 0 && ! (*pred) (op2, mode))
			op2 = copy_to_mode_reg (mode, op2);

		      pat = GEN_FCN ((int) code) (target, xinner,
						  op2, opalign);
		      if (pat)
			{
			  emit_insn (pat);
			  goto ret;
			}
		      else
			delete_insns_since (last);
		    }
		}
	    }

	  if (!ACCUMULATE_OUTGOING_ARGS)
	    {
	      /* If the source is referenced relative to the stack pointer,
		 copy it to another register to stabilize it.  We do not need
		 to do this if we know that we won't be changing sp.  */

	      if (reg_mentioned_p (virtual_stack_dynamic_rtx, temp)
		  || reg_mentioned_p (virtual_outgoing_args_rtx, temp))
		temp = copy_to_reg (temp);
	    }

	  /* Make inhibit_defer_pop nonzero around the library call
	     to force it to pop the bcopy-arguments right away.  */
	  NO_DEFER_POP;
#ifdef TARGET_MEM_FUNCTIONS
#ifdef __PDP10_H__
          {
            int from = MEM_ALIGN (xinner) >= BITS_PER_WORD ? 36
              : MEM_EXPR (xinner)
                ? pdp10_bytesize (TREE_TYPE (MEM_EXPR (xinner))) : 9;
            rtx src = pdp10_convert_ptr (NULL_TREE, XEXP (xinner, 0),
                                         NULL_RTX, from, 9, 1);
            temp = pdp10_convert_ptr (NULL_TREE, temp, NULL_RTX, 36, 9, 1);
            emit_library_call (memcpy_libfunc, LCT_NORMAL, VOIDmode,
                               3, temp, Pmode, src, Pmode,
                               convert_to_mode (TYPE_MODE (sizetype), size,
                                                TREE_UNSIGNED (sizetype)),
                               TYPE_MODE (sizetype));
          }
#else
	  emit_library_call (memcpy_libfunc, LCT_NORMAL,
			     VOIDmode, 3, temp, Pmode, XEXP (xinner, 0), Pmode,
			     convert_to_mode (TYPE_MODE (sizetype),
					      size, TREE_UNSIGNED (sizetype)),
			     TYPE_MODE (sizetype));
#endif
#else
	  emit_library_call (bcopy_libfunc, LCT_NORMAL,
			     VOIDmode, 3, XEXP (xinner, 0), Pmode, temp, Pmode,
			     convert_to_mode (TYPE_MODE (integer_type_node),
					      size,
					      TREE_UNSIGNED (integer_type_node)),
			     TYPE_MODE (integer_type_node));
#endif
	  OK_DEFER_POP;
	}
    }
  else if (partial > 0)
    {
      /* Scalar partly in registers.  */

      int size = GET_MODE_SIZE (mode) / UNITS_PER_WORD;
      int i;
      int not_stack;
      /* # words of start of argument
	 that we must make space for but need not store.  */
      int offset = partial % (PARM_BOUNDARY / BITS_PER_WORD);
      int args_offset = INTVAL (args_so_far);
      int skip;

      /* Push padding now if padding above and stack grows down,
	 or if padding below and stack grows up.
	 But if space already allocated, this has already been done.  */
      if (extra && args_addr == 0
	  && where_pad != none && where_pad != stack_direction)
	anti_adjust_stack (GEN_INT (extra));

      /* If we make space by pushing it, we might as well push
	 the real data.  Otherwise, we can leave OFFSET nonzero
	 and leave the space uninitialized.  */
      if (args_addr == 0)
	offset = 0;

      /* Now NOT_STACK gets the number of words that we don't need to
	 allocate on the stack.  */
      not_stack = partial - offset;

      /* If the partial register-part of the arg counts in its stack size,
	 skip the part of stack space corresponding to the registers.
	 Otherwise, start copying to the beginning of the stack space,
	 by setting SKIP to 0.  */
      skip = (reg_parm_stack_space == 0) ? 0 : not_stack;

      if (CONSTANT_P (x) && ! LEGITIMATE_CONSTANT_P (x))
	x = validize_mem (force_const_mem (mode, x));

      /* If X is a hard register in a non-integer mode, copy it into a pseudo;
	 SUBREGs of such registers are not allowed.  */
      if ((GET_CODE (x) == REG && REGNO (x) < FIRST_PSEUDO_REGISTER
	   && GET_MODE_CLASS (GET_MODE (x)) != MODE_INT))
	x = copy_to_reg (x);

      /* Loop over all the words allocated on the stack for this arg.  */
      /* We can do it by words, because any scalar bigger than a word
	 has a size a multiple of a word.  */
#ifdef PUSH_PARTIAL_REG_STACK_ARG
      PUSH_PARTIAL_REG_STACK_ARG (x, mode, size, not_stack, offset, skip,
				  align, args_addr, args_offset,
				  reg_parm_stack_space, alignment_pad);
#else
#ifndef PUSH_ARGS_REVERSED
      for (i = not_stack; i < size; i++)
#else
      for (i = size - 1; i >= not_stack; i--)
#endif
	if (i >= not_stack + offset)
	  emit_push_insn (operand_subword_force (x, i, mode),
			  word_mode, NULL_TREE, NULL_RTX, align, 0, NULL_RTX,
			  0, args_addr,
			  GEN_INT (args_offset + ((i - not_stack + skip)
						  * UNITS_PER_WORD)),
			  reg_parm_stack_space, alignment_pad);
#endif
    }
  else
    {
      rtx addr;
      rtx target = NULL_RTX;
      rtx dest;

      /* Push padding now if padding above and stack grows down,
	 or if padding below and stack grows up.
	 But if space already allocated, this has already been done.  */
      if (extra && args_addr == 0
	  && where_pad != none && where_pad != stack_direction)
	anti_adjust_stack (GEN_INT (extra));

#ifdef PUSH_ROUNDING
      if (args_addr == 0 && PUSH_ARGS)
	emit_single_push_insn (mode, x, type);
      else
#endif
	{
	  if (GET_CODE (args_so_far) == CONST_INT)
	    addr
	      = memory_address (mode,
				plus_constant (args_addr,
					       INTVAL (args_so_far)
					       /* PDP-10.  */
					       / (UNITS_PER_WORD
						  / REAL_UNITS_PER_WORD)));
	  else
            {
#ifdef __PDP10_H__
              rtx words = expand_simple_binop (Pmode, ASHIFTRT, args_so_far,
                                               GEN_INT (2), NULL_RTX, 0,
                                               OPTAB_DIRECT);
              addr = memory_address (mode, gen_rtx_PLUS (Pmode, args_addr,
                                                         words));
#else
              addr = memory_address (mode, gen_rtx_PLUS (Pmode, args_addr,
                                                         args_so_far));
#endif
            }
	  target = addr;
	  dest = gen_rtx_MEM (mode, addr);
	  if (type != 0)
	    {
	      set_mem_attributes (dest, type, 1);
	      /* Function incoming arguments may overlap with sibling call
		 outgoing arguments and we cannot allow reordering of reads
		 from function arguments with stores to outgoing arguments
		 of sibling calls.  */
	      set_mem_alias_set (dest, 0);
	    }

	  emit_move_insn (dest, x);
	}

    }

 ret:
  /* If part should go in registers, copy that part
     into the appropriate registers.  Do this now, at the end,
     since mem-to-mem copies above may do function calls.  */
  if (partial > 0 && reg != 0)
    {
#ifndef STACK_GROWS_DOWNWARD
      /* With the upward-growing PDP-10 stack, the register portion
         contains the trailing words of a split scalar.  */
      if (size == NULL_RTX || GET_CODE (size) == CONST_INT)
	{
	  if (GET_CODE (x) == MEM)
	    {
	      /* SIZE, when supplied, has already had the register portion
	         deducted.  Otherwise derive the stack portion from MODE.
	         MEM addresses here are in native words, not C bytes.  */
	      HOST_WIDE_INT words = size
		? INTVAL (size) / UNITS_PER_WORD
		: GET_MODE_SIZE (mode) / UNITS_PER_WORD - partial;
	      x = adjust_address (x, GET_MODE (x),
				  words * REAL_UNITS_PER_WORD);
	    }
	  else
	    {
	      if (GET_MODE_SIZE (mode) == 8)
		{
		  x = gen_lowpart (SImode, x);
		  mode = SImode;
		}
	      else if (GET_MODE_SIZE (mode) == 16 && GET_CODE (x) == CONCAT)
		{
		  if (partial == 3)
		    x = gen_rtx_PARALLEL (VOIDmode,
					  gen_rtvec (2,
						     gen_lowpart (SImode,
								  XEXP (x, 0)),
						     XEXP (x, 1)));
		  else
		    abort ();
		}
	      else
		abort ();
	    }
	}
      else
	{
	  rtx tmp = expand_binop (Pmode, udiv_optab, tmp,
				  GEN_INT (UNITS_PER_WORD),
				  NULL_RTX, 0, OPTAB_LIB_WIDEN);
	  x = change_address (x, VOIDmode,
			      expand_binop (Pmode, add_optab, XEXP (x, 0), tmp,
					    NULL_RTX, 0, OPTAB_LIB_WIDEN));
	}
#endif

      /* Handle calls that pass values in multiple non-contiguous locations.
	 The Irix 6 ABI has examples of this.  */
      if (GET_CODE (reg) == PARALLEL)
	emit_group_load (reg, x, -1);  /* ??? size? */
      else
	move_block_to_reg (REGNO (reg), x, partial, mode);
    }

  if (extra && args_addr == 0 && where_pad == stack_direction)
    anti_adjust_stack (GEN_INT (extra));

  if (alignment_pad && args_addr == 0)
    anti_adjust_stack (alignment_pad);
}

/* Return X if X can be used as a subtarget in a sequence of arithmetic
   operations.  */

static rtx
get_subtarget (x)
     rtx x;
{
  return ((x == 0
	   /* Only registers can be subtargets.  */
	   || GET_CODE (x) != REG
	   /* If the register is readonly, it can't be set more than once.  */
	   || RTX_UNCHANGING_P (x)
	   /* Don't use hard regs to avoid extending their life.  */
	   || REGNO (x) < FIRST_PSEUDO_REGISTER
	   /* Avoid subtargets inside loops,
	      since they hide some invariant expressions.  */
	   || preserve_subexpressions_p ())
	  ? 0 : x);
}

static rtx single_component_in_word_p PARAMS ((tree to, rtx to_rtx,
					       HOST_WIDE_INT *pbitsize));

static rtx
single_component_in_word_p (to, to_rtx, pbitpos)
     tree to;
     rtx to_rtx;
     HOST_WIDE_INT *pbitpos;
{
  tree f, field;
  HOST_WIDE_INT offset;

  if (TREE_CODE (to) != COMPONENT_REF)
    return NULL_RTX;

  field = TREE_OPERAND (to, 1);

  offset = tree_low_cst (DECL_FIELD_OFFSET (field), 1);
#if REAL_UNITS_PER_WORD == UNITS_PER_WORD
  if (offset % UNITS_PER_WORD != 0
      || tree_low_cst (DECL_FIELD_BIT_OFFSET (field), 1) != 0
      || tree_low_cst (DECL_SIZE (field), 1) >= BITS_PER_WORD)
    return NULL_RTX;
#endif

  for (f = TYPE_FIELDS (DECL_FIELD_CONTEXT (field)); f != NULL_TREE;
       f = TREE_CHAIN (f))
    {
      /* A flexible array member has no DECL_SIZE_UNIT.  Its extent is
         determined by the enclosing object's allocation, not by the
         record type.  Without a known extent we cannot prove that this
         is the only component in the word, so use the ordinary store
         expansion rather than the whole-word shortcut.  */
      if (DECL_FIELD_OFFSET (f) == NULL_TREE
	  || DECL_SIZE_UNIT (f) == NULL_TREE)
	return NULL_RTX;

      if (offset > (tree_low_cst (DECL_FIELD_OFFSET (f), 1)
		    + tree_low_cst (DECL_SIZE_UNIT (f), 1))
	  || ! DECL_NAME (f)
	  || f == field)
	continue;
      if (tree_low_cst (DECL_FIELD_OFFSET (f), 1)
	  >= offset + REAL_UNITS_PER_WORD)
	break;
      return NULL_RTX;
    }

  offset = UNITS_PER_WORD * (*pbitpos / BITS_PER_WORD);
  *pbitpos %= REAL_BITS_PER_UNIT;

  {
#if REAL_BITS_PER_UNIT == BITS_PER_WORD
    HOST_WIDE_INT mask = ~(HOST_WIDE_INT)0;
#else
    HOST_WIDE_INT mask = ~(HOST_WIDE_INT)(UNITS_PER_WORD - 1);
#endif

    if (GET_CODE (to_rtx) == REG)
      return gen_rtx_SUBREG (SImode, to_rtx, offset & mask);
    else
      {
	offset /= UNITS_PER_WORD / REAL_UNITS_PER_WORD;
	return adjust_address (to_rtx, SImode, offset & mask);
      }
  }
}

#if REAL_BITS_PER_UNIT == 36
/* Constant references into an array or record have a bit offset from
   the containing object.  A static DECL_RTL may carry a byte selector
   describing its first element; do not apply that selector a second
   time when addressing the containing physical word. */
static rtx
pdp10_aggregate_word_mem (mem)
     rtx mem;
{
  rtx base;
  pdp10_word36 offset;
  if (GET_CODE (mem) != MEM
      || !pdp10_const_word36_byte_pointer_p (XEXP (mem, 0))
      || !pdp10_decompose_symbolic_word36 (XEXP (mem, 0),
                                                &base, &offset)
      || base == NULL_RTX)
    return mem;
  offset &= TARGET_EXTENDED ? 07777777777ULL : 0777777ULL;
  mem = replace_equiv_address (mem, plus_constant (base, offset));
  set_mem_align (mem, BITS_PER_WORD);
  return mem;
}

/* Keep a legal local symbol+index coordinate when expensive CSE
   and register optimization are available, or for size.  The
   generic memory_address path can materialize the symbol for CSE;
   a PDP-10 indexed effective address needs no extra word or AC.
   Never bypass validation for a dynamic or byte-pointer address. */
static rtx
pdp10_slice_address (rtx addr)
{
  if (TARGET_166 && !TARGET_EXTENDED && (optimize_size || flag_expensive_optimizations)
      && GET_CODE (addr) == PLUS && REG_P (XEXP (addr, 0))
      && CONSTANT_P (XEXP (addr, 1))
      && !pdp10_const_word36_byte_pointer_p (XEXP (addr, 1))
      && memory_address_p (SImode, addr))
    return addr;
  return memory_address (SImode, addr);
}

/* Construct a physical word reference.  The original MEM's object and
   offset attributes describe a C subobject, not this containing word.
   Do not allow reload or the target output hooks to narrow it again. */
static rtx
pdp10_slice_word_impl (mem, word, direct)
     rtx mem;
     HOST_WIDE_INT word;
     int direct;
{
  rtx addr = plus_constant (XEXP (mem, 0), word);
  rtx ref;
  if (!direct || !CONSTANT_ADDRESS_P (addr)
      || !memory_address_p (SImode, addr))
    addr = pdp10_slice_address (addr);
  ref = gen_rtx_MEM (SImode, addr);
  MEM_VOLATILE_P (ref) = MEM_VOLATILE_P (mem);
  set_mem_align (ref, BITS_PER_WORD);
  return ref;
}

static rtx
pdp10_slice_word (rtx mem, HOST_WIDE_INT word)
{
  return pdp10_slice_word_impl (mem, word, 0);
}

/* A packed subobject path has a single physical layout: the front
   end's field positions and array strides.  Keep variable byte strides
   separate from constant bit positions.  Ordinary scalar byte arrays
   retain their native machine-byte layout. */
/* Keep the compact two-position scalar coordinate path homogeneous.
   Arrays and records of native single-word integers share it across
   all neighboring fields.  Do not mix it with floating, pair, union
   or pointer-specific representations in one aggregate. */
static int
pdp10_integer_record (tree type)
{
  tree field;
  if (TREE_CODE (type) == ARRAY_TYPE)
    return pdp10_integer_record (TREE_TYPE (type));
  if (TREE_CODE (type) == RECORD_TYPE)
    {
      for (field = TYPE_FIELDS (type); field; field = TREE_CHAIN (field))
        if (TREE_CODE (field) == FIELD_DECL
            && !pdp10_integer_record (TREE_TYPE (field)))
          return 0;
      return 1;
    }
  return INTEGRAL_TYPE_P (type) && TYPE_PRECISION (type) <= BITS_PER_WORD;
}

static tree
pdp10_packed_decl_ref (exp, pos, width, dynamic, byte_stride)
     tree exp;
     HOST_WIDE_INT *pos, *width;
     tree *dynamic;
     int *byte_stride;
{
  tree type = TREE_TYPE (exp);
  tree t = exp;
  int packed = 0;
  int pair = TYPE_MODE (type) == DFmode || TYPE_MODE (type) == DImode
    || (!TARGET_EXTENDED && TYPE_MODE (type) == SCmode);
  int scalar_float = !TARGET_EXTENDED && TYPE_MODE (type) == SFmode;
  int word_stride = 1;
  tree word_delta = NULL_TREE;
  *pos = 0;
  *dynamic = NULL_TREE;
  *byte_stride = 0;
  if ((!INTEGRAL_TYPE_P (type) && !POINTER_TYPE_P (type) && !pair
       && !scalar_float)
      || !TYPE_SIZE (type)
      || !host_integerp (TYPE_SIZE (type), 1))
    return NULL_TREE;
  *width = tree_low_cst (TYPE_SIZE (type), 1);
  if (TREE_CODE (t) == COMPONENT_REF)
    {
      tree field = TREE_OPERAND (t, 1);
      if (!DECL_SIZE (field) || !host_integerp (DECL_SIZE (field), 1))
        return NULL_TREE;
      *width = tree_low_cst (DECL_SIZE (field), 1);
    }
  else if (TREE_CODE (t) == BIT_FIELD_REF)
    {
      tree size = TREE_OPERAND (t, 1);
      if (!INTEGRAL_TYPE_P (type) || !host_integerp (size, 1))
        return NULL_TREE;
      *width = tree_low_cst (size, 1);
    }
  if ((TARGET_EXTENDED && TYPE_MODE (type) == DImode
       && *width == 2 * BITS_PER_WORD)
      || (pair && *width != 2 * BITS_PER_WORD
       && !(TYPE_MODE (type) == DImode && *width > BITS_PER_WORD
            && *width < 2 * BITS_PER_WORD))
      || (scalar_float && *width != BITS_PER_WORD)
      || (!pair && !scalar_float
          && (*width <= 0 || *width > BITS_PER_WORD)))
    return NULL_TREE;
  for (;;)
    {
      if (TREE_CODE (t) == COMPONENT_REF)
        {
          tree field = TREE_OPERAND (t, 1);
          tree parent = TREE_OPERAND (t, 0);
          if (!DECL_FIELD_OFFSET (field)
              || !host_integerp (DECL_FIELD_OFFSET (field), 1)
              || !host_integerp (DECL_FIELD_BIT_OFFSET (field), 1))
            return NULL_TREE;
          packed |= TYPE_PACKED (TREE_TYPE (parent)) || DECL_PACKED (field);
          /* A partial wide integer bit-field has physical bit
             coordinates even in an unpacked record.  Generic local
             byte deposits cannot preserve an extended word address. */
          if (t == exp && TARGET_EXTENDED && TYPE_MODE (type) == DImode
              && *width > BITS_PER_WORD && *width < 2 * BITS_PER_WORD
              && DECL_BIT_FIELD (field))
            packed = 1;
          *pos += int_bit_position (field);
          t = parent;
        }
      else if (TREE_CODE (t) == BIT_FIELD_REF)
        {
          tree parent = TREE_OPERAND (t, 0);
          tree position = TREE_OPERAND (t, 2);
          if (!host_integerp (position, 1))
            return NULL_TREE;
          packed |= TYPE_PACKED (TREE_TYPE (parent));
          *pos += tree_low_cst (position, 1);
          t = parent;
        }
      else if (TREE_CODE (t) == ARRAY_REF)
        {
          tree index = TREE_OPERAND (t, 1);
          tree parent = TREE_OPERAND (t, 0);
          tree domain = TYPE_DOMAIN (TREE_TYPE (parent));
          tree low = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
          tree size = TYPE_SIZE (TREE_TYPE (t));
          if (!low || !host_integerp (low, 0) || !size
              || !host_integerp (size, 1))
            return NULL_TREE;
          if (host_integerp (index, 0))
            *pos += (tree_low_cst (index, 0) - tree_low_cst (low, 0))
                    * tree_low_cst (size, 1);
          else
            {
              HOST_WIDE_INT stride = tree_low_cst (size, 1);
              tree units;
              if (stride % BITS_PER_UNIT)
                return NULL_TREE;
              units = size_diffop (convert (sizetype, index),
                                    convert (sizetype, low));
              /* Word-addressed roots can retain a constant intra-word
                 field position when every variable stride is a word
                 multiple.  Accumulate that coordinate separately. */
              if (stride % BITS_PER_WORD)
                word_stride = 0;
              if (word_stride)
                {
                  tree delta = size_binop (MULT_EXPR, units,
                      convert (TREE_TYPE (units),
                               size_int (stride / BITS_PER_WORD)));
                  word_delta = word_delta
                    ? size_binop (PLUS_EXPR, word_delta, delta) : delta;
                }
              units = size_binop (MULT_EXPR, units,
                                  convert (TREE_TYPE (units),
                                           size_int (stride / BITS_PER_UNIT)));
              *dynamic = *dynamic
                ? size_binop (PLUS_EXPR, *dynamic, units) : units;
            }
          t = parent;
        }
      else
        break;
    }
  /* The folder combines comparisons of adjacent bitfields into a
     BIT_FIELD_REF.  For an indirect continuous record, that reference
     must retain the incoming byte coordinate just like a COMPONENT_REF.
     Direct word-origin references already use physical bit positions. */
  if (TREE_CODE (exp) == BIT_FIELD_REF
      && (TREE_CODE (t) != INDIRECT_REF
          || !pdp10_continuous_record_p (TREE_TYPE (t))))
    return NULL_TREE;
  if (!packed || *pos < 0
      || (TREE_CODE (t) != VAR_DECL
          /* A by-value continuous record already in its incoming
             memory home has the same physical word coordinates as
             a named local.  The byte-stride checks below also cover
             dynamic subobjects.  Do not reinterpret register aggregates
             as memory. */
          && !(TREE_CODE (t) == PARM_DECL
               && (!TARGET_EXTENDED
                   || ((*width <= BITS_PER_WORD || pair)
                       && (pdp10_bytesize (TREE_TYPE (t)) == BITS_PER_WORD
                           || pdp10_continuous_record_p (TREE_TYPE (t)))))
               && (*width <= BITS_PER_WORD || pair)
               && DECL_RTL_SET_P (t)
               && GET_CODE (DECL_RTL (t)) == MEM
               && (pdp10_continuous_record_p (TREE_TYPE (t))
                   || ((TREE_CODE (TREE_TYPE (t)) == RECORD_TYPE
                        || TREE_CODE (TREE_TYPE (t)) == UNION_TYPE)
                       && pdp10_bytesize (TREE_TYPE (t)) == BITS_PER_WORD)))
          && !(TREE_CODE (t) == INDIRECT_REF
               && (!TARGET_EXTENDED
                   || ((*width <= BITS_PER_WORD || pair)
                       && (pdp10_bytesize (TREE_TYPE (t)) == BITS_PER_WORD
                           || pdp10_continuous_record_p (TREE_TYPE (t)))))
               && (pdp10_continuous_record_p (TREE_TYPE (t))
                   || ((pair || TREE_CODE (TREE_TYPE (t)) == RECORD_TYPE
                             || TREE_CODE (TREE_TYPE (t)) == UNION_TYPE)
                       && pdp10_bytesize (TREE_TYPE (t))
                          == BITS_PER_WORD)))))
    return NULL_TREE;
  /* Sectioned D-format pairs use a physical word origin or a native
     nine-bit continuous record pointer. Even a field at a whole-word
     offset can cross words when the incoming pointer has a byte slot.
     Keep ordinary aligned pairs on the existing word-transfer path. */
  if (TARGET_EXTENDED && pair)
    {
      tree base_type = TREE_TYPE (t);
      while (TREE_CODE (base_type) == ARRAY_TYPE)
        base_type = TREE_TYPE (base_type);
      if ((*width == 2 * BITS_PER_WORD
           && word_stride && *pos % BITS_PER_WORD == 0
           && !(TREE_CODE (t) == INDIRECT_REF
                && pdp10_continuous_record_p (base_type)))
          || (pdp10_bytesize (base_type) != BITS_PER_WORD
              && !pdp10_continuous_record_p (base_type))
          || (TREE_CODE (t) == VAR_DECL && DECL_RTL_SET_P (t)
              && GET_CODE (DECL_RTL (t)) != MEM))
        return NULL_TREE;
    }
  if (*dynamic)
    {
      tree base_type = TREE_TYPE (t);
      while (TREE_CODE (base_type) == ARRAY_TYPE)
        base_type = TREE_TYPE (base_type);
      /* Named allocations and parameter memory homes have a word
         origin. Indirect continuous records retain their incoming
         byte coordinate, even when the variable stride is word sized. */
      if (TARGET_EXTENDED)
        {
          if ((*width > BITS_PER_WORD && !pair)
              || (pdp10_bytesize (base_type) != BITS_PER_WORD
                  && !pdp10_continuous_record_p (base_type))
              || (TREE_CODE (t) == VAR_DECL && DECL_RTL_SET_P (t)
                  && GET_CODE (DECL_RTL (t)) != MEM))
            return NULL_TREE;
          if (TREE_CODE (t) == INDIRECT_REF
              && pdp10_continuous_record_p (base_type))
            return t;
          if (word_stride)
            {
              *dynamic = word_delta;
              *byte_stride = 2;
            }
          else
            *byte_stride = 1;
          return t;
        }
      /* A single record allocation or incoming aggregate memory home
         starts at a physical word.  For an integer-only record with an
         even byte stride, retain the shared two-position coordinates. */
      if (TARGET_166 && optimize && !word_stride
          && TREE_CODE (TREE_TYPE (t)) == RECORD_TYPE
          && pdp10_integer_record (TREE_TYPE (t))
          && ((TREE_CODE (t) == PARM_DECL && DECL_RTL_SET_P (t)
               && GET_CODE (DECL_RTL (t)) == MEM)
              || (TREE_CODE (t) == VAR_DECL
                  && (!DECL_RTL_SET_P (t) || GET_CODE (DECL_RTL (t)) == MEM)))
          && INTEGRAL_TYPE_P (type) && *width <= BITS_PER_WORD
          && highest_pow2_factor (*dynamic) >= 2)
        {
          *byte_stride = 3;
          return t;
        }
      /* A named static array of continuous records has
         the same word origin as a single record.  Even byte strides
         require only the two physical positions, never an ADJBP loop.
         For a full SF word, the existing scalar bit-transfer helper
         preserves representation. Do not extend to indirect roots. */
      if (TARGET_166 && !TARGET_EXTENDED && optimize && !word_stride
          && TREE_CODE (t) == VAR_DECL
          && (TREE_STATIC (t) || DECL_EXTERNAL (t))
          && TREE_CODE (TREE_TYPE (t)) == ARRAY_TYPE
          && pdp10_continuous_record_p (base_type)
          && (!DECL_RTL_SET_P (t) || GET_CODE (DECL_RTL (t)) == MEM)
          && ((pdp10_integer_record (base_type)
               && INTEGRAL_TYPE_P (type) && *width <= BITS_PER_WORD)
              || ((optimize_size || optimize >= 2) && scalar_float
                  && *width == BITS_PER_WORD
                  && *pos % BITS_PER_UNIT == 0
                  && !TREE_THIS_VOLATILE (exp) && !TREE_THIS_VOLATILE (t)))
          && highest_pow2_factor (*dynamic) >= 2)
        {
          *byte_stride = 3;
          return t;
        }
      /* A named array's allocation starts at a physical word (the
         target DATA_ALIGNMENT and LOCAL_ALIGNMENT guarantee this).
         Whole-word strides then preserve that origin even when the
         record type itself has a continuous byte-pointer ABI.  Do not
         infer the same origin for indirect or register-held objects. */
      if (TARGET_166 && optimize && word_stride
          && TREE_CODE (t) == VAR_DECL
          && TREE_CODE (TREE_TYPE (t)) == ARRAY_TYPE
          && (!DECL_RTL_SET_P (t) || GET_CODE (DECL_RTL (t)) == MEM)
          && pdp10_continuous_record_p (base_type))
        {
          *dynamic = word_delta;
          *byte_stride = 2;
        }
      else if (!pdp10_continuous_record_p (base_type))
        {
          /* All admitted pairs use physical word coordinates.
             The byte stride is independent of the value's mode. */
          if (pdp10_bytesize (base_type) != BITS_PER_WORD
              || (TREE_CODE (t) == VAR_DECL && DECL_RTL_SET_P (t)
                  && GET_CODE (DECL_RTL (t)) != MEM))
            return NULL_TREE;
          /* This root uses a word coordinate, not a byte pointer.
             pdp10_indirect_packed_scalar consumes words in this case. */
          if (word_stride)
            *dynamic = word_delta;
          else
            *byte_stride = 1;
        }
    }
  return t;
}

/* Volatile continuous records require the same physical coordinate
   walk as nonvolatile records.  A named array uses the layout of its
   record element type, including the byte stride of dynamic indices.
   Constant positions and memory-resident parameters use physical
   slices directly.  Keep other volatile layouts on their specialized
   lowering paths. */
static tree
pdp10_packed_access_ref (exp, pos, width, dynamic, byte_stride)
     tree exp;
     HOST_WIDE_INT *pos, *width;
     tree *dynamic;
     int *byte_stride;
{
  tree root = pdp10_packed_decl_ref (exp, pos, width, dynamic, byte_stride);
  if (root && (TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root)))
    {
      tree type = TREE_TYPE (root);
      if (TREE_CODE (root) == VAR_DECL)
        while (TREE_CODE (type) == ARRAY_TYPE)
          type = TREE_TYPE (type);
      /* The coordinate walker has already checked dynamic byte strides
         and the parameter's memory home.  Scalar pairs use the same
         physical coordinates as single-word fields. */
      if (TARGET_EXTENDED && (*width <= BITS_PER_WORD
                              || TYPE_MODE (TREE_TYPE (exp)) == DFmode
                              || TYPE_MODE (TREE_TYPE (exp)) == DImode)
          && pdp10_bytesize (type) == BITS_PER_WORD
          && (TREE_CODE (root) == INDIRECT_REF
              || TREE_CODE (root) == PARM_DECL
              || TREE_CODE (root) == VAR_DECL))
        return root;
      if (pdp10_continuous_record_p (type)
          && (TREE_CODE (root) == INDIRECT_REF
              || ((*width <= BITS_PER_WORD
                   || TYPE_MODE (TREE_TYPE (exp)) == DFmode
              || TYPE_MODE (TREE_TYPE (exp)) == DImode
              || TYPE_MODE (TREE_TYPE (exp)) == SCmode)
                  && (TREE_CODE (root) == VAR_DECL
                      || TREE_CODE (root) == PARM_DECL))))
        return root;
      /* A word-addressed enclosing object can contain a continuous
         packed subrecord.  The walker has already established the
         physical field origin, memory-home parameter proof and
         any variable word stride.  Do not admit register aggregates. */
      if (!TARGET_EXTENDED
          && (*width <= BITS_PER_WORD
              || TYPE_MODE (TREE_TYPE (exp)) == DFmode
              || TYPE_MODE (TREE_TYPE (exp)) == DImode
              || TYPE_MODE (TREE_TYPE (exp)) == SCmode)
          && (TREE_CODE (type) == RECORD_TYPE
              || TREE_CODE (type) == UNION_TYPE)
          && pdp10_bytesize (type) == BITS_PER_WORD
          && (TREE_CODE (root) == INDIRECT_REF
              || TREE_CODE (root) == PARM_DECL
              || (TREE_CODE (root) == VAR_DECL
                  && (!DECL_RTL_SET_P (root)
                      || GET_CODE (DECL_RTL (root)) == MEM))))
        return root;
      if (TYPE_MODE (TREE_TYPE (exp)) == SCmode && !TARGET_EXTENDED
          && TREE_CODE (root) == VAR_DECL)
        return root;
      return NULL_TREE;
    }
  return root;
}

/* A native, word-stride record array has two independent coordinates:
   the physical word displacement of each variable subscript and the
   constant bit position of the selected member.  Do not send the word
   displacement through ADJBP using the member's narrower byte size.
   Use the front end's actual layout, including padding.  Packed and
   non-word-stride arrays have their own byte-addressed lowering. */
static tree
pdp10_native_record_decl_ref (exp, pos, width, words, volatilep)
     tree exp;
     HOST_WIDE_INT *pos, *width;
     tree *words;
     int *volatilep;
{
  tree t = exp, type = TREE_TYPE (exp);
  int record = 0, bitfield = 0;

  if (TARGET_EXTENDED || !INTEGRAL_TYPE_P (type)
      || !TYPE_SIZE (type) || !host_integerp (TYPE_SIZE (type), 1))
    return NULL_TREE;
  *width = tree_low_cst (TYPE_SIZE (type), 1);
  /* A bitfield has the width of its FIELD_DECL, not its promoted
     expression type.  Its constant bit position need not be a
     multiple of that width.  Only the containing array strides
     must be whole words. */
  if (TREE_CODE (exp) == COMPONENT_REF
      && DECL_BIT_FIELD (TREE_OPERAND (exp, 1)))
    {
      tree field = TREE_OPERAND (exp, 1);
      if (!DECL_SIZE (field) || !host_integerp (DECL_SIZE (field), 1))
        return NULL_TREE;
      *width = tree_low_cst (DECL_SIZE (field), 1);
      bitfield = 1;
    }
  if (bitfield ? (*width <= 0 || *width > BITS_PER_WORD)
      : (*width != BITS_PER_UNIT && *width != BITS_PER_WORD / 2
         && *width != BITS_PER_WORD))
    return NULL_TREE;
  *pos = 0;
  *words = NULL_TREE;
  *volatilep = 0;

  while (TREE_CODE (t) == COMPONENT_REF || TREE_CODE (t) == ARRAY_REF)
    {
      tree parent = TREE_OPERAND (t, 0);
      *volatilep |= TREE_THIS_VOLATILE (t);
      if (*volatilep && !bitfield)
        return NULL_TREE;
      if (TREE_CODE (t) == COMPONENT_REF)
        {
          tree field = TREE_OPERAND (t, 1);
          if (TREE_CODE (TREE_TYPE (parent)) != RECORD_TYPE
              || TYPE_PACKED (TREE_TYPE (parent)) || DECL_PACKED (field)
              || (DECL_BIT_FIELD (field) && t != exp)
              || !DECL_FIELD_OFFSET (field)
              || !host_integerp (DECL_FIELD_OFFSET (field), 1)
              || !host_integerp (DECL_FIELD_BIT_OFFSET (field), 1))
            return NULL_TREE;
          record = 1;
          *pos += int_bit_position (field);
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
            return NULL_TREE;
          stride = tree_low_cst (size, 1);
          if (host_integerp (index, 0))
            *pos += (tree_low_cst (index, 0) - tree_low_cst (low, 0)) * stride;
          else
            {
              tree delta;
              if (stride % BITS_PER_WORD)
                return NULL_TREE;
              delta = size_diffop (convert (sizetype, index),
                                    convert (sizetype, low));
              delta = size_binop (MULT_EXPR, delta,
                         convert (TREE_TYPE (delta), size_int (stride / BITS_PER_WORD)));
              *words = *words ? size_binop (PLUS_EXPR, *words, delta) : delta;
            }
        }
      t = parent;
    }

  if (!record || *pos < 0 || (!bitfield && *pos % *width)
      || TREE_CODE (t) != VAR_DECL
      || (!bitfield && TREE_THIS_VOLATILE (t))
      || (TREE_CODE (TREE_TYPE (t)) != ARRAY_TYPE
          && !(bitfield && *words
               && TREE_CODE (TREE_TYPE (t)) == RECORD_TYPE)))
    return NULL_TREE;
  /* Small automatic aggregates can live in registers.  The physical
     word-address path requires memory; leave register field extraction
     and insertion to the generic aggregate expander.  */
  if (DECL_RTL_SET_P (t) && GET_CODE (DECL_RTL (t)) != MEM)
    return NULL_TREE;
  type = TREE_TYPE (t);
  while (TREE_CODE (type) == ARRAY_TYPE)
    type = TREE_TYPE (type);
  if (TREE_CODE (type) != RECORD_TYPE || TYPE_PACKED (type)
      || !TYPE_SIZE (type) || !host_integerp (TYPE_SIZE (type), 1)
      || tree_low_cst (TYPE_SIZE (type), 1) % BITS_PER_WORD)
    return NULL_TREE;
  *volatilep |= TREE_THIS_VOLATILE (t);
  return t;
}

/* Materialize only the word coordinate.  The scalar slice helpers below
   then extract or insert the field without changing adjacent storage. */
static rtx
pdp10_native_record_mem (root, words, volatilep, direct)
     tree root, words;
     int volatilep, direct;
{
  rtx mem, addr;
  /* A named static object has a relocatable address.  Keep it as
     part of the indexed EA rather than creating a CSE pseudo for it.
     EXPAND_CONST_ADDRESS is safe for this declaration, not for an
     arbitrary aggregate expression or a dynamic lvalue. */
  int indexed = TARGET_166 && !TARGET_EXTENDED && (optimize_size || flag_expensive_optimizations)
    && (words || direct) && TREE_CODE (root) == VAR_DECL
    && (TREE_STATIC (root) || DECL_EXTERNAL (root));
  mem = expand_expr (root, NULL_RTX, VOIDmode,
                     indexed ? EXPAND_CONST_ADDRESS : EXPAND_NORMAL);
  if (GET_CODE (mem) != MEM)
    abort ();
  if (indexed && pdp10_const_word36_byte_pointer_p (XEXP (mem, 0)))
    {
      rtx base;
      pdp10_word36 offset;
      if (pdp10_decompose_symbolic_word36 (XEXP (mem, 0), &base, &offset)
          && base != NULL_RTX)
        {
          addr = plus_constant (base, offset & 0777777ULL);
          if (memory_address_p (SImode, addr))
            {
              mem = replace_equiv_address_nv (mem, addr);
              set_mem_align (mem, BITS_PER_WORD);
            }
        }
    }
  mem = pdp10_aggregate_word_mem (mem);
  if (!words && !volatilep)
    return mem;
  if (!words)
    addr = XEXP (mem, 0);
  else
    {
      rtx base = XEXP (mem, 0);
      if (TARGET_166 && !TARGET_EXTENDED && (optimize_size || flag_expensive_optimizations)
          && CONSTANT_P (base) && !pdp10_const_word36_byte_pointer_p (base))
        {
          rtx index = force_reg (Pmode, expand_expr (words, NULL_RTX,
                                                   Pmode, EXPAND_NORMAL));
          addr = gen_rtx_PLUS (Pmode, index, base);
        }
      else
        {
          addr = force_reg (Pmode, base);
          addr = force_operand (gen_rtx_PLUS (Pmode, addr,
                    expand_expr (words, NULL_RTX, Pmode, EXPAND_NORMAL)), NULL_RTX);
        }
    }
  /* A fresh physical MEM avoids mutating DECL_RTL.  Volatility must
     survive the computed word address and the final field slice. */
  if (indexed && !words)
    mem = pdp10_slice_word_impl (mem, 0, 1);
  else
    mem = gen_rtx_MEM (SImode, pdp10_slice_address (addr));
  MEM_VOLATILE_P (mem) = volatilep;
  set_mem_align (mem, BITS_PER_WORD);
  return mem;
}

/* Keep a word-addressed by-value parameter's legal frame coordinate
   explicit for a single multiword byte stride.  Ordinary CSE can share
   the origin without splitting the frame address from its displacement.
   Preserve the old expansion for smaller or combined coordinates. */
static rtx
pdp10_wide_parameter_home (tree root, tree dynamic, int byte_stride, rtx addr)
{
  if (!TARGET_EXTENDED && TREE_CODE (root) == PARM_DECL
      && byte_stride == 1 && TREE_CODE (dynamic) == MULT_EXPR
      && host_integerp (TREE_OPERAND (dynamic, 1), 1)
      && tree_low_cst (TREE_OPERAND (dynamic, 1), 1) >= 2 * UNITS_PER_WORD
      && GET_CODE (addr) == PLUS && REG_P (XEXP (addr, 0))
      && GET_CODE (XEXP (addr, 1)) == CONST_INT
      && memory_address_p (SImode, addr))
    {
      rtx base = gen_reg_rtx (Pmode);
      emit_insn (gen_MOVEI (base, addr));
      return base;
    }
  return addr;
}

/* Single-word floating fields use the same physical slices as integer
   fields, but the slices carry representation bits, not integer values.
   Convert the assignment operand to SFmode before reinterpreting it. */
static rtx
pdp10_packed_scalar_bits (type, from, value)
     tree type, from;
     rtx value;
{
  if (TYPE_MODE (type) == SFmode)
    return gen_lowpart (SImode, force_reg (SFmode,
               convert_modes (SFmode, TYPE_MODE (from), value,
                              TREE_UNSIGNED (from))));
  return convert_modes (SImode, TYPE_MODE (from), value,
                        TREE_UNSIGNED (from));
}

static rtx
pdp10_packed_scalar_value (mode, value, unsignedp)
     enum machine_mode mode;
     rtx value;
     int unsignedp;
{
  if (mode == SFmode)
    return gen_lowpart (SFmode, value);
  return convert_modes (mode, SImode, value, unsignedp);
}

/* Extract a scalar from a physical bit interval, possibly spanning two
   words.  Keep partial values right aligned until the final extension. */
static rtx
pdp10_packed_scalar_load (mem, pos, width, unsignedp)
     rtx mem;
     HOST_WIDE_INT pos, width;
     int unsignedp;
{
  HOST_WIDE_INT first = MIN (width, BITS_PER_WORD - pos % BITS_PER_WORD);
  rtx word, value = gen_reg_rtx (SImode);
  /* Keep the direct physical word references when the local address
     is already legal.  Avoid forcing symbolic addresses into pseudos
     before the two-memory expression reaches CSE. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
      && width == BITS_PER_WORD && first == BITS_PER_WORD / 2
      && !MEM_VOLATILE_P (mem) && CONSTANT_ADDRESS_P (XEXP (mem, 0)))
    {
      rtx a = plus_constant (XEXP (mem, 0), pos / BITS_PER_WORD);
      rtx b = plus_constant (a, 1);
      if (CONSTANT_ADDRESS_P (a) && CONSTANT_ADDRESS_P (b)
          && memory_address_p (SImode, a) && memory_address_p (SImode, b))
        {
          word = pdp10_slice_word_impl (mem, pos / BITS_PER_WORD, 1);
          emit_insn (gen_pdp10_join_halfwords
                     (value, word, pdp10_slice_word_impl
                      (mem, pos / BITS_PER_WORD + 1, 1)));
          return value;
        }
    }
  word = pdp10_slice_word (mem, pos / BITS_PER_WORD);
  /* V2107: the subsequent left shift discards the unwanted
     high bits of the first physical word. */
  if (first == BITS_PER_WORD
      || (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
          && width == BITS_PER_WORD))
    emit_move_insn (value, word);
  else
    emit_insn (gen_extzv (value, word, GEN_INT (first),
                         GEN_INT (pos % BITS_PER_WORD)));
  if (first < width)
    {
      HOST_WIDE_INT rest = width - first;
      rtx tail = gen_reg_rtx (SImode);
      emit_insn (gen_extzv (tail,
                 pdp10_slice_word (mem, pos / BITS_PER_WORD + 1),
                 GEN_INT (rest), const0_rtx));
      emit_insn (gen_ashlsi3 (value, value, GEN_INT (rest)));
      emit_insn (gen_iorsi3 (value, value, tail));
    }
  if (!unsignedp && width < BITS_PER_WORD)
    {
      rtx extended = gen_reg_rtx (SImode);
      /* Native halfword sign extension has an exact RTL conversion.
         Expose it to combine instead of an opaque UNSPEC; keep the
         original physical extraction and its memory access intact. */
      if (TARGET_166 && optimize && width == 18)
        emit_insn (gen_extendhisi2 (extended, gen_lowpart (HImode, value)));
      else
        emit_insn (gen_sign_extendsi (extended, value,
                                     GEN_INT (BITS_PER_WORD - width)));
      value = extended;
    }
  return value;
}

static void
pdp10_packed_scalar_store (mem, pos, width, value)
     rtx mem, value;
     HOST_WIDE_INT pos, width;
{
  HOST_WIDE_INT first = MIN (width, BITS_PER_WORD - pos % BITS_PER_WORD);
  rtx word = pdp10_slice_word (mem, pos / BITS_PER_WORD);
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2 && value == const0_rtx
      && first == 18 && pos % 18 == 0 && (width == 18 || width == 36))
    {
      emit_insn (gen_pdp10_clear_physical_halfword
                 (word, GEN_INT (pos % BITS_PER_WORD)));
      if (width == 36)
        emit_insn (gen_pdp10_clear_physical_halfword
                   (pdp10_slice_word (mem, pos / BITS_PER_WORD + 1), const0_rtx));
      return;
    }
  value = force_reg (SImode, value);
  if (first == BITS_PER_WORD)
    emit_move_insn (word, value);
  else if (first == width)
    emit_insn (gen_insv (word, GEN_INT (width),
                         GEN_INT (pos % BITS_PER_WORD), value));
  else
    {
      HOST_WIDE_INT rest = width - first;
      rtx top = gen_reg_rtx (SImode);
      emit_insn (gen_lshrsi3 (top, value, GEN_INT (rest)));
      emit_insn (gen_insv (word, GEN_INT (first),
                           GEN_INT (pos % BITS_PER_WORD), top));
      emit_insn (gen_insv (pdp10_slice_word (mem, pos / BITS_PER_WORD + 1),
                           GEN_INT (rest), const0_rtx, value));
    }
}

/* Access a scalar at an explicit physical bit position.  A crossing
   field uses the second word only when its bits are needed. */
static rtx
pdp10_physical_scalar_impl (mem, bit, width, unsignedp, value,
                            selector, bias, negative)
     rtx mem, bit, value, selector;
     HOST_WIDE_INT bias;
     HOST_WIDE_INT width;
     int unsignedp, negative;
{
  rtx word = pdp10_slice_word (mem, 0);
  rtx next = pdp10_slice_word (mem, 1);
  rtx done, right;
  done = gen_label_rtx ();
  right = gen_reg_rtx (SImode);
  if (!value)
    {
      rtx result = gen_reg_rtx (SImode);
      rtx tail = gen_reg_rtx (SImode);
      emit_move_insn (result, word);
      if (selector)
        {
          /* V1495: a native byte P field gives residual BIAS - P.
             Both hardware shift counts can use -P plus an immediate.
             Do not keep BIAS in a callee-saved accumulator. */
          rtx negp = gen_reg_rtx (SImode);
          emit_insn (gen_negsi2 (negp, selector));
          emit_insn (gen_pdp10_lsh_left_plus
                     (result, result, negp, GEN_INT (bias)));
          emit_cmp_and_jump_insns (selector,
                                   GEN_INT (bias - BITS_PER_WORD + width),
                                   GE, NULL_RTX, SImode, 0, done);
          emit_move_insn (tail, next);
          emit_insn (gen_pdp10_lsh_right_plus
                     (tail, tail, negp, GEN_INT (bias - BITS_PER_WORD)));
        }
      else
        {
          emit_insn (gen_ashlsi3 (result, result, bit));
          emit_cmp_and_jump_insns (bit, GEN_INT (BITS_PER_WORD - width),
                                   LE, NULL_RTX, SImode, 0, done);
          emit_move_insn (right, GEN_INT (BITS_PER_WORD));
          emit_insn (gen_subsi3 (right, right, bit));
          emit_move_insn (tail, next);
          emit_insn (gen_lshrsi3 (tail, tail, right));
        }
      emit_insn (gen_iorsi3 (result, result, tail));
      emit_label (done);
      if (width < BITS_PER_WORD)
        {
          if (unsignedp)
            emit_insn (gen_lshrsi3 (result, result,
                                   GEN_INT (BITS_PER_WORD - width)));
          else
            emit_insn (gen_ashrsi3 (result, result,
                                   GEN_INT (BITS_PER_WORD - width)));
        }
      return result;
    }
  else
    {
      rtx data = gen_reg_rtx (SImode);
      rtx mask = gen_reg_rtx (SImode);
      rtx part = gen_reg_rtx (SImode);
      rtx clear = gen_reg_rtx (SImode);
      rtx old = gen_reg_rtx (SImode);
      rtx aligned = NULL_RTX;
      rtx lowmask = NULL_RTX;
      rtx negbit = NULL_RTX;
      rtx final_addr = NULL_RTX;
      value = force_reg (SImode, value);
      if (negative)
        {
          /* Both paths finish with one complete physical-word store.
             Give that store one address and one value.  The crossing
             path updates both only after the first preserving store;
             the aligned path bypasses all preserving accesses. */
          final_addr = copy_to_mode_reg (Pmode, XEXP (word, 0));
          emit_move_insn (data, value);
        }

      /* V1175: SELECTOR is the unmodified native P field, with
         bit = BIAS - SELECTOR.  Both signed shifts and the crossing
         test consume P directly.  No adjusted coordinate is live. */
      /* A full-word store at residual zero owns the whole word.
         Never fetch its old value, especially for a volatile object.
         Test the coordinate before issuing any preserving access. */
      if (width == BITS_PER_WORD)
        {
          aligned = gen_label_rtx ();
          /* V1163: zero is invariant under negation.  Test the shared
             shift index directly, so BIT need not survive the branch. */
          if (negative)
            negbit = bit;
          else if (TARGET_166 && optimize)
            {
              negbit = gen_reg_rtx (SImode);
              emit_insn (gen_negsi2 (negbit, bit));
            }
          emit_cmp_and_jump_insns (negbit ? negbit : bit, const0_rtx,
                                   EQ, NULL_RTX, SImode, 0, aligned);
        }

      emit_move_insn (mask, constm1_rtx);
      if (width < BITS_PER_WORD)
        {
          emit_insn (gen_ashlsi3 (data, value,
                                  GEN_INT (BITS_PER_WORD - width)));
          emit_insn (gen_ashlsi3 (mask, mask,
                                  GEN_INT (BITS_PER_WORD - width)));
        }
      else if (!negative)
        emit_move_insn (data, value);
      /* V1159: the PDP-10 LSH count is signed.  Both directions
         use the same negative residual; the second adds 36.  Keep
         the existing recognized shift forms and let combine fold
         the constant into the indexed effective address. */
      if (selector)
        emit_insn (gen_pdp10_lsh_right_plus
                   (part, data, selector, GEN_INT (-bias)));
      else if (negbit)
        emit_insn (gen_LSH_right (part, data, negbit));
      else
        emit_insn (gen_lshrsi3 (part, data, bit));
      /* V1154: for a crossing full word, the two keep masks are
         complements.  Preserve the low mask rather than shifting a
         second all-ones value.  The aligned path bypasses both reads.
         Do not change the order or number of physical accesses. */
      if (width == BITS_PER_WORD && optimize)
        {
          lowmask = gen_reg_rtx (SImode);
          if (negbit)
            emit_insn (gen_LSH_right (lowmask, mask, negbit));
          else
            emit_insn (gen_lshrsi3 (lowmask, mask, bit));
          emit_insn (gen_one_cmplsi2 (clear, lowmask));
        }
      else
        {
          if (selector)
            emit_insn (gen_pdp10_lsh_right_plus
                       (clear, mask, selector, GEN_INT (-bias)));
          else if (negbit)
            emit_insn (gen_LSH_right (clear, mask, negbit));
          else
            emit_insn (gen_lshrsi3 (clear, mask, bit));
          emit_insn (gen_one_cmplsi2 (clear, clear));
        }
      emit_move_insn (old, word);
      emit_insn (gen_andsi3 (old, old, clear));
      emit_insn (gen_iorsi3 (old, old, part));
      emit_move_insn (word, old);
      /* A nonzero residual necessarily crosses for a full word. */
      if (!aligned)
        {
          if (selector)
            emit_cmp_and_jump_insns (selector,
                                     GEN_INT (bias - BITS_PER_WORD + width),
                                     GE, NULL_RTX, SImode, 0, done);
          else
            emit_cmp_and_jump_insns (bit, GEN_INT (BITS_PER_WORD - width),
                                     LE, NULL_RTX, SImode, 0, done);
        }
      if (!selector)
        {
          if (negbit)
            emit_insn (gen_addsi3 (right, negbit, GEN_INT (BITS_PER_WORD)));
          else
            {
              emit_move_insn (right, GEN_INT (BITS_PER_WORD));
              emit_insn (gen_subsi3 (right, right, bit));
            }
        }
      if (selector)
        emit_insn (gen_pdp10_lsh_left_plus
                   (part, data, selector, GEN_INT (BITS_PER_WORD - bias)));
      else if (negative)
        {
          /* The crossing path has consumed the first fragment; the
             second may now reuse DATA.  VALUE is still independent
             and remains live for the aligned path/assignment result. */
          emit_insn (gen_ashlsi3 (data, data, right));
          part = data;
        }
      else
        emit_insn (gen_ashlsi3 (part, data, right));
      if (lowmask)
        clear = lowmask;
      else
        {
          if (selector)
            emit_insn (gen_pdp10_lsh_left_plus
                       (clear, mask, selector, GEN_INT (BITS_PER_WORD - bias)));
          else
            emit_insn (gen_ashlsi3 (clear, mask, right));
          emit_insn (gen_one_cmplsi2 (clear, clear));
        }
      emit_move_insn (old, next);
      emit_insn (gen_andsi3 (old, old, clear));
      if (negative)
        {
          rtx final_mem;
          emit_insn (gen_iorsi3 (data, data, old));
          emit_insn (gen_addsi3 (final_addr, final_addr, const1_rtx));
          emit_label (aligned);
          final_mem = gen_rtx_MEM (SImode, memory_address (SImode, final_addr));
          MEM_VOLATILE_P (final_mem) = MEM_VOLATILE_P (word);
          set_mem_align (final_mem, BITS_PER_WORD);
          emit_move_insn (final_mem, data);
          return value;
        }
      emit_insn (gen_iorsi3 (old, old, part));
      emit_move_insn (next, old);
      if (aligned)
        {
          emit_jump_insn (gen_jump (done));
          emit_barrier ();
          emit_label (aligned);
          emit_move_insn (word, value);
        }
      emit_label (done);
      return value;
    }
}

/* Ordinary physical coordinates retain the established lowering. */
static rtx
pdp10_physical_scalar (mem, bit, width, unsignedp, value)
     rtx mem, bit, value;
     HOST_WIDE_INT width;
     int unsignedp;
{
  return pdp10_physical_scalar_impl (mem, bit, width, unsignedp,
                                      value, NULL_RTX, 0, 0);
}

/* Decode a native nine-bit global pointer into a physical word and
   a residual bit coordinate.  Keep the section in the address. */
static rtx
pdp10_global_native9_mem (ptr, volatilep, bit)
     rtx ptr, *bit;
     int volatilep;
{
  rtx addr = gen_reg_rtx (Pmode);
  rtx first, mem;
  ptr = force_reg (Pmode, ptr);
  emit_insn (gen_andsi3 (addr, ptr, GEN_INT (07777777777ULL)));
  mem = gen_rtx_MEM (SImode, addr);
  MEM_VOLATILE_P (mem) = volatilep;
  *bit = gen_reg_rtx (SImode);
  first = gen_reg_rtx (SImode);
  emit_insn (gen_lshrsi3 (*bit, ptr, GEN_INT (30)));
  emit_insn (gen_subsi3 (*bit, *bit, GEN_INT (070)));
  emit_insn (gen_ashlsi3 (first, *bit, GEN_INT (3)));
  emit_insn (gen_addsi3 (*bit, first, *bit));
  return mem;
}

/* Pack the bytes of a continuous record into the existing register
   return layout.  Only the initial fragment changes the byte slot;
   subsequent full words share one physical origin and residual. */
void
pdp10_load_global_record_words (origin, byte_pointer, bytes, correction, volatilep, words)
     rtx origin, *words;
     unsigned HOST_WIDE_INT bytes, correction;
     int byte_pointer, volatilep;
{
  rtx mem, bit, ptr;
  unsigned HOST_WIDE_INT remaining = bytes * BITS_PER_UNIT;
  unsigned HOST_WIDE_INT width, offset = 0;
  int i = 0;
  if (!byte_pointer)
    {
      mem = pdp10_aggregate_word_mem (origin);
      while (remaining)
        {
          rtx part;
          width = MIN (remaining, BITS_PER_WORD - correction);
          part = pdp10_packed_scalar_load (mem, offset, width, 1);
          if (width < BITS_PER_WORD - correction)
            emit_insn (gen_ashlsi3 (part, part,
                         GEN_INT (BITS_PER_WORD - correction - width)));
          words[i++] = part;
          remaining -= width;
          offset += width;
          correction = 0;
        }
      return;
    }
  ptr = force_reg (Pmode, origin);
  if (correction)
    {
      width = BITS_PER_WORD - correction;
      mem = pdp10_global_native9_mem (ptr, volatilep, &bit);
      words[i++] = pdp10_physical_scalar (mem, bit, width, 1, NULL_RTX);
      remaining -= width;
      if (!remaining)
        return;
      ptr = pdp10_expand_addbp_units (BITS_PER_UNIT, gen_reg_rtx (Pmode),
                                    ptr, GEN_INT (width / BITS_PER_UNIT));
    }
  mem = pdp10_global_native9_mem (ptr, volatilep, &bit);
  while (remaining)
    {
      rtx part;
      width = MIN (remaining, BITS_PER_WORD);
      part = pdp10_physical_scalar (pdp10_slice_word (mem, offset), bit,
                                    width, 1, NULL_RTX);
      if (width < BITS_PER_WORD)
        emit_insn (gen_ashlsi3 (part, part, GEN_INT (BITS_PER_WORD - width)));
      words[i++] = part;
      remaining -= width;
      ++offset;
    }
}

/* Shift both physical words, without native71 sign normalization. */
static void
pdp10_raw_pair_left_shift (rtx pair, rtx count)
{
  if (TARGET_71BIT)
    emit_insn (gen_LSHC_left (pair, pair, count));
  else
    emit_insn (gen_ashldi3 (pair, pair, count));
}

/* Transfer two raw words at a physical bit coordinate.  For a
   crossing field the middle word is completely owned by the pair:
   read it once, or construct it without reading its old contents.
   Only the two boundary words need preserving writes.  In particular,
   volatile accesses must not split the middle word into two operations.
   A zero residual accesses exactly two words.  */
static void
pdp10_packed_pair_words (mem, pos, bit, limbs, store, negative, early_tail, crossing)
     rtx mem, bit, limbs[2];
     HOST_WIDE_INT pos;
     int store, negative, early_tail, crossing;
{
  rtx first, middle, last, right, a, b, c;
  rtx negbit_triple = NULL_RTX;
  rtx aligned = NULL_RTX, done = NULL_RTX;
  /* V1938: LSH counts are signed effective addresses.  With the
     existing nonzero residual guard, use bit-36 for the load and
     -bit / 36-bit for the store.  Do not materialize both counts.
     The aligned path and physical load/store order are unchanged. */
  int indexed_triple = TARGET_166 && !TARGET_EXTENDED
    && optimize >= 2 && bit != NULL_RTX;
  /* The physical raw shift does not access memory.  Reuse it for
     volatile D-format stores, retaining the original late tail and
     each ordered volatile word read and write. */
  int volatile_df = store && MEM_VOLATILE_P (mem)
    && GET_CODE (limbs[0]) == SUBREG
    && (GET_MODE (SUBREG_REG (limbs[0])) == DFmode
        || (TARGET_71BIT && GET_MODE (SUBREG_REG (limbs[0])) == DImode))
    && GET_CODE (limbs[1]) == SUBREG
    && rtx_equal_p (SUBREG_REG (limbs[0]), SUBREG_REG (limbs[1]));
  HOST_WIDE_INT offset = pos % BITS_PER_WORD;
  int zero_store = store && indexed_triple
    && !MEM_VOLATILE_P (mem) && limbs[0] == const0_rtx
    && limbs[1] == const0_rtx;

  first = pdp10_slice_word (mem, pos / BITS_PER_WORD);
  middle = pdp10_slice_word (mem, pos / BITS_PER_WORD + 1);
  last = pdp10_slice_word (mem, pos / BITS_PER_WORD + 2);

  if (!store)
    {
      rtx tail;
      /* A physical pair shift uses all 72 bits, including the low
         word's sign bit.  Use the existing raw LSHC pattern in the
         native 71-bit ABI rather than an arithmetic DI shift.
         Read the third word only on the crossing path. */
      if (indexed_triple)
        {
          rtx raw = gen_reg_rtx (DImode);
          emit_insn (gen_rtx_CLOBBER (VOIDmode, raw));
          limbs[0] = gen_rtx_SUBREG (SImode, raw, 0);
          limbs[1] = gen_rtx_SUBREG (SImode, raw, UNITS_PER_WORD);
          emit_move_insn (limbs[0], first);
          emit_move_insn (limbs[1], middle);
          done = gen_label_rtx ();
          emit_cmp_and_jump_insns (bit, const0_rtx, EQ, NULL_RTX,
                                   SImode, 0, done);
          c = gen_reg_rtx (SImode);
          emit_move_insn (c, last);
          pdp10_raw_pair_left_shift (raw, bit);
          emit_insn (gen_pdp10_lsh_right_plus
                     (c, c, bit, GEN_INT (-BITS_PER_WORD)));
          emit_insn (gen_iorsi3 (limbs[1], limbs[1], c));
          emit_label (done);
          return;
        }
      /* Read the first two words on both paths.  Only a crossing
         field needs the third word.  Keep the original middle word
         until both result limbs have been assembled. */
      limbs[0] = gen_reg_rtx (SImode);
      limbs[1] = gen_reg_rtx (SImode);
      emit_move_insn (limbs[0], first);
      emit_move_insn (limbs[1], middle);
      if (!bit && !offset)
        return;

      if (bit)
        {
          done = gen_label_rtx ();
          emit_cmp_and_jump_insns (bit, const0_rtx, EQ, NULL_RTX,
                                   SImode, 0, done);
          if (indexed_triple)
            right = NULL_RTX;
          else
            {
              right = gen_reg_rtx (SImode);
              emit_move_insn (right, GEN_INT (BITS_PER_WORD));
              emit_insn (gen_subsi3 (right, right, bit));
            }
        }
      else
        {
          bit = GEN_INT (offset);
          right = GEN_INT (BITS_PER_WORD - offset);
        }
      c = gen_reg_rtx (SImode);
      tail = gen_reg_rtx (SImode);
      emit_move_insn (c, last);
      if (indexed_triple)
        emit_insn (gen_pdp10_lsh_right_plus
                   (tail, limbs[1], bit, GEN_INT (-BITS_PER_WORD)));
      else
        emit_insn (gen_lshrsi3 (tail, limbs[1], right));
      emit_insn (gen_ashlsi3 (limbs[0], limbs[0], bit));
      emit_insn (gen_iorsi3 (limbs[0], limbs[0], tail));
      emit_insn (gen_ashlsi3 (limbs[1], limbs[1], bit));
      if (indexed_triple)
        emit_insn (gen_pdp10_lsh_right_plus
                   (c, c, bit, GEN_INT (-BITS_PER_WORD)));
      else
        emit_insn (gen_lshrsi3 (c, c, right));
      emit_insn (gen_iorsi3 (limbs[1], limbs[1], c));
      if (done)
        emit_label (done);
      return;
    }

  /* Both source words must be available before a preserving store. */
  limbs[0] = force_reg (SImode, limbs[0]);
  limbs[1] = force_reg (SImode, limbs[1]);
  if (!bit && !offset)
    {
      emit_move_insn (first, limbs[0]);
      emit_move_insn (middle, limbs[1]);
      return;
    }

  if (bit)
    {
      aligned = gen_label_rtx ();
      done = gen_label_rtx ();
      if (!crossing)
        emit_cmp_and_jump_insns (bit, const0_rtx, EQ, NULL_RTX,
                                 SImode, 0, aligned);
      if (indexed_triple)
        {
          if (negative)
            negbit_triple = bit;
          else
            {
              negbit_triple = gen_reg_rtx (SImode);
              emit_insn (gen_negsi2 (negbit_triple, bit));
            }
          right = NULL_RTX;
        }
      else
        {
          right = gen_reg_rtx (SImode);
          emit_move_insn (right, GEN_INT (BITS_PER_WORD));
          emit_insn (gen_subsi3 (right, right, bit));
        }
    }
  else
    {
      bit = GEN_INT (offset);
      right = GEN_INT (BITS_PER_WORD - offset);
    }

  /* A physical right shift of the raw pair produces both leading
     deposit words at once.  Keep the original limbs for the aligned
     path and trailing preserving store.  The native71 UNSPEC shift
     accepts a signed hardware count without normalizing either limb. */
  /* Shifting an all-zero physical pair cannot change either limb.
     Keep the same aligned and crossing memory accesses. */
  if (zero_store)
    a = b = c = const0_rtx;
  else if (indexed_triple && (!MEM_VOLATILE_P (mem) || volatile_df))
    {
      rtx raw = gen_reg_rtx (DImode);
      c = gen_reg_rtx (SImode);
      if (early_tail && !MEM_VOLATILE_P (mem))
        emit_insn (gen_pdp10_lsh_left_plus
                   (c, limbs[1], negbit_triple, GEN_INT (BITS_PER_WORD)));
      emit_insn (gen_rtx_CLOBBER (VOIDmode, raw));
      a = gen_rtx_SUBREG (SImode, raw, 0);
      b = gen_rtx_SUBREG (SImode, raw, UNITS_PER_WORD);
      emit_move_insn (a, limbs[0]);
      emit_move_insn (b, limbs[1]);
      if (TARGET_71BIT)
        pdp10_raw_pair_left_shift (raw, negbit_triple);
      else
        emit_insn (gen_LSHC_right (raw, raw, negbit_triple));
    }
  else
    {
      a = gen_reg_rtx (SImode);
      b = gen_reg_rtx (SImode);
      c = gen_reg_rtx (SImode);
      if (indexed_triple)
        emit_insn (gen_LSH_right (a, limbs[0], negbit_triple));
      else
        emit_insn (gen_lshrsi3 (a, limbs[0], bit));
      if (indexed_triple)
        emit_insn (gen_pdp10_lsh_left_plus
                   (b, limbs[0], negbit_triple, GEN_INT (BITS_PER_WORD)));
      else
        emit_insn (gen_ashlsi3 (b, limbs[0], right));
      if (indexed_triple)
        emit_insn (gen_LSH_right (c, limbs[1], negbit_triple));
      else
        emit_insn (gen_lshrsi3 (c, limbs[1], bit));
      emit_insn (gen_iorsi3 (b, b, c));
    }
  if (!aligned)
    {
      emit_insn (gen_insv (first, GEN_INT (BITS_PER_WORD - offset),
                           GEN_INT (offset), a));
      emit_move_insn (middle, b);
      emit_insn (gen_insv (last, GEN_INT (offset), const0_rtx,
                           limbs[1]));
    }
  else
    {
      rtx mask = gen_reg_rtx (SImode);
      rtx keep = gen_reg_rtx (SImode);
      rtx old = gen_reg_rtx (SImode);
      emit_move_insn (mask, constm1_rtx);
      if (indexed_triple)
        emit_insn (gen_LSH_right (mask, mask, negbit_triple));
      else
        emit_insn (gen_lshrsi3 (mask, mask, bit));
      emit_insn (gen_one_cmplsi2 (keep, mask));
      emit_move_insn (old, first);
      emit_insn (gen_andsi3 (old, old, keep));
      emit_insn (gen_iorsi3 (old, old, a));
      emit_move_insn (first, old);
      emit_move_insn (middle, b);
      if (!zero_store)
        {
          if (indexed_triple)
            {
              if (!early_tail || MEM_VOLATILE_P (mem))
                emit_insn (gen_pdp10_lsh_left_plus
                           (c, limbs[1], negbit_triple, GEN_INT (BITS_PER_WORD)));
            }
          else
            emit_insn (gen_ashlsi3 (c, limbs[1], right));
        }
      /* The trailing mask has no further use.  On the indexed integer
         pair path, consume it directly in the preserving word read. */
      if (indexed_triple
          && !early_tail && !MEM_VOLATILE_P (mem) && !zero_store)
        {
          emit_insn (gen_andsi3 (mask, mask, last));
          emit_insn (gen_iorsi3 (mask, mask, c));
          emit_move_insn (last, mask);
        }
      else
        {
          emit_move_insn (old, last);
          emit_insn (gen_andsi3 (old, old, mask));
          emit_insn (gen_iorsi3 (old, old, c));
          emit_move_insn (last, old);
        }

      if (!crossing)
        {
          emit_jump_insn (gen_jump (done));
          emit_barrier ();
          emit_label (aligned);
          emit_move_insn (first, limbs[0]);
          emit_move_insn (middle, limbs[1]);
          emit_label (done);
        }
    }
}

/* Transfer a two-word scalar or SCmode value without numeric conversion or
   71-bit arithmetic normalization.  SCmode has independent SFmode
   components in memory order, not a D-format register pair. */
static rtx
pdp10_packed_pair_access_impl (mem, pos, bit, value, mode, negative, crossing)
     rtx mem, bit, value;
     HOST_WIDE_INT pos;
     enum machine_mode mode;
     int negative, crossing;
{
  rtx pair, limbs[2];
  int i;
  /* Floating pairs benefit from releasing the original low limb
     before the preserving stores.  Retain the size schedule for
     integer pairs, whose limb allocation differs. */
  /* The native71 pair schedule keeps the tail shift out of the
     leading preserving stores.  The raw72 and volatile paths retain
     their distinct register-lifetime policy. */
  int early_tail = (!optimize_size
                    && !(TARGET_166 && !TARGET_EXTENDED && optimize >= 2
                         && TARGET_71BIT && mode == DImode
                         && !MEM_VOLATILE_P (mem)))
                   || mode == DFmode || mode == SCmode
                   || (optimize_size && !TARGET_71BIT && mode == DImode
                       && !MEM_VOLATILE_P (mem) && negative);
  if (mode == SCmode)
    {
      if (value)
        {
          limbs[0] = gen_lowpart (SImode, force_reg (SFmode,
                                  gen_realpart (SFmode, value)));
          limbs[1] = gen_lowpart (SImode, force_reg (SFmode,
                                  gen_imagpart (SFmode, value)));
        }
      pdp10_packed_pair_words (mem, pos, bit, limbs, value != NULL_RTX, negative, early_tail, crossing);
      return gen_rtx_CONCAT (SCmode, gen_lowpart (SFmode, limbs[0]),
                             gen_lowpart (SFmode, limbs[1]));
    }
  if (value)
    {
      pair = force_reg (mode, value);
      for (i = 0; i < 2; ++i)
        limbs[i] = (optimize >= 2 && TARGET_166
                    && !TARGET_EXTENDED && bit && !MEM_VOLATILE_P (mem)
                    && mode == DImode && value == CONST0_RTX (DImode)
                    ? const0_rtx
                    : gen_rtx_SUBREG (SImode, pair, i * UNITS_PER_WORD));
      pdp10_packed_pair_words (mem, pos, bit, limbs, 1, negative, early_tail, crossing);
    }
  else
    {
      pdp10_packed_pair_words (mem, pos, bit, limbs, 0, 0, early_tail, 0);
      /* Both ordered SI subregs are the complete physical integer
         representation.  Do not allocate a second pair merely to copy
         its two words; no arithmetic normalization is performed here. */
      if ((!TARGET_71BIT || (optimize >= 2 && !MEM_VOLATILE_P (mem)))
          && mode == DImode
          && GET_CODE (limbs[0]) == SUBREG
          && GET_CODE (limbs[1]) == SUBREG
          && GET_MODE (SUBREG_REG (limbs[0])) == mode
          && rtx_equal_p (SUBREG_REG (limbs[0]), SUBREG_REG (limbs[1]))
          && SUBREG_BYTE (limbs[0]) == 0
          && SUBREG_BYTE (limbs[1]) == UNITS_PER_WORD)
        return SUBREG_REG (limbs[0]);
      pair = gen_reg_rtx (mode);
      emit_insn (gen_rtx_CLOBBER (VOIDmode, pair));
      for (i = 0; i < 2; ++i)
        emit_move_insn (gen_rtx_SUBREG (SImode, pair, i * UNITS_PER_WORD),
                        limbs[i]);
    }
  return pair;
}

/* Ordinary callers use the nonnegative physical residual. */
static rtx
pdp10_packed_pair_access (rtx mem, HOST_WIDE_INT pos, rtx bit,
                         rtx value, enum machine_mode mode)
{
  return pdp10_packed_pair_access_impl (mem, pos, bit, value, mode, 0, 0);
}

/* Shift one raw physical word, with no native71 arithmetic semantics. */
static rtx
pdp10_packed_word_shift (x, count, code)
     rtx x, count;
     enum rtx_code code;
{
  rtx dest;
  if (count == const0_rtx)
    return x;
  x = force_reg (SImode, x);
  dest = gen_reg_rtx (SImode);
  if (code == ASHIFT)
    emit_insn (gen_ashlsi3 (dest, x, count));
  else if (code == LSHIFTRT)
    emit_insn (gen_lshrsi3 (dest, x, count));
  else
    emit_insn (gen_ashrsi3 (dest, x, count));
  return dest;
}

/* V2014: use the native signed effective-address shift count.
   A dynamic residual is 0..35; the complementary count is 36-bit.
   The caller supplies the proper signed index, including zero. */
static rtx
pdp10_packed_indexed_shift (rtx x, rtx index,
                                  int delta, enum rtx_code code)
{
  rtx dest = gen_reg_rtx (SImode);
  x = force_reg (SImode, x);
  if (code == ASHIFT)
    {
      if (delta)
        emit_insn (gen_pdp10_lsh_left_plus
                   (dest, x, index, GEN_INT (delta)));
      else
        emit_insn (gen_ashlsi3 (dest, x, index));
    }
  else if (delta)
    emit_insn (gen_pdp10_lsh_right_plus
               (dest, x, index, GEN_INT (delta)));
  else
    emit_insn (gen_LSH_right (dest, x, index));
  return dest;
}

static rtx
pdp10_packed_word_or (a, b)
     rtx a, b;
{
  rtx dest = gen_reg_rtx (SImode);
  emit_insn (gen_iorsi3 (dest, a, b));
  return dest;
}

/* Return the canonical arithmetic pair for a partial integer field.
   Native71 duplicates the high sign in the low word; the contiguous
   physical field has no such bit. */
static rtx
pdp10_packed_field_pair (hi, lo, width, unsignedp)
     rtx hi, lo;
     HOST_WIDE_INT width;
     int unsignedp;
{
  rtx pair = gen_reg_rtx (DImode);
  if (TARGET_71BIT)
    {
      rtx payload = gen_reg_rtx (SImode);
      emit_insn (gen_andsi3 (payload, lo, GEN_INT (0377777777777ULL)));
      lo = payload;
      if (!unsignedp || width == 2 * BITS_PER_WORD - 1)
        emit_insn (gen_pdp10_bitfield_sign (lo, lo, hi));
    }
  emit_insn (gen_rtx_CLOBBER (VOIDmode, pair));
  emit_move_insn (gen_rtx_SUBREG (SImode, pair, 0), hi);
  emit_move_insn (gen_rtx_SUBREG (SImode, pair, UNITS_PER_WORD), lo);
  return pair;
}

/* The assignment result is truncated to the field's declared width,
   without rereading a volatile object. The store itself already
   discards these extra high bits. */
static rtx
pdp10_packed_wide_result (value, width, unsignedp)
     rtx value;
     HOST_WIDE_INT width;
     int unsignedp;
{
  rtx hi, lo, count;
  value = force_reg (DImode, value);
  hi = gen_rtx_SUBREG (SImode, value, 0);
  lo = gen_rtx_SUBREG (SImode, value, UNITS_PER_WORD);
  count = GEN_INT (2 * BITS_PER_WORD - width - (TARGET_71BIT != 0));
  hi = pdp10_packed_word_shift (hi, count, ASHIFT);
  hi = pdp10_packed_word_shift (hi, count,
                               unsignedp ? LSHIFTRT : ASHIFTRT);
  return pdp10_packed_field_pair (hi, lo, width, unsignedp);
}

/* DATA contains only the bits owned by MASK. Read each partial word
   once, and do not read fully owned words at all. */
static void
pdp10_packed_masked_word_store (word, data, mask)
     rtx word, data, mask;
{
  rtx keep = gen_reg_rtx (SImode);
  rtx old = gen_reg_rtx (SImode);
  emit_insn (gen_one_cmplsi2 (keep, mask));
  emit_move_insn (old, word);
  emit_insn (gen_andsi3 (old, old, keep));
  emit_insn (gen_iorsi3 (old, old, data));
  emit_move_insn (word, old);
}

/* Partial DImode bitfields have 37..71 contiguous physical bits.
   Use a left-aligned two-word payload during the memory operation.
   This separates the arithmetic limb boundary from the physical
   word boundaries, so even a volatile field accesses each required
   word exactly once (or one preserving read/write at its edges).
   POS is constant; BIT, when present, is the residual of an already
   materialized physical word address. */
static rtx
pdp10_packed_wide_field_access_impl (mem, pos, bit, width, unsignedp, value, negative)
     rtx mem, bit, value;
     HOST_WIDE_INT pos, width;
     int unsignedp, negative;
{
  HOST_WIDE_INT offset = pos % BITS_PER_WORD;
  HOST_WIDE_INT unused = 2 * BITS_PER_WORD - width;
  rtx first, middle, last, right, a, b, hi, lo;
  int dynamic = bit != NULL_RTX;
  int indexed_wide = dynamic && TARGET_166 && !TARGET_EXTENDED
    && optimize >= 2;
  rtx negbit_wide = NULL_RTX;

  first = pdp10_slice_word (mem, pos / BITS_PER_WORD);
  middle = pdp10_slice_word (mem, pos / BITS_PER_WORD + 1);
  last = pdp10_slice_word (mem, pos / BITS_PER_WORD + 2);
  if (dynamic)
    {
      if (indexed_wide)
        {
          right = NULL_RTX;
          if (value)
            {
              if (negative)
                negbit_wide = bit;
              else
                {
                  negbit_wide = gen_reg_rtx (SImode);
                  emit_insn (gen_negsi2 (negbit_wide, bit));
                }
            }
        }
      else
        {
          right = gen_reg_rtx (SImode);
          emit_move_insn (right, GEN_INT (BITS_PER_WORD));
          emit_insn (gen_subsi3 (right, right, bit));
        }
    }
  else
    {
      bit = GEN_INT (offset);
      right = GEN_INT (BITS_PER_WORD - offset);
    }

  if (!value)
    {
      rtx tail, done = NULL_RTX;
      rtx raw = NULL_RTX;
      if (indexed_wide)
        {
          raw = gen_reg_rtx (DImode);
          emit_insn (gen_rtx_CLOBBER (VOIDmode, raw));
          a = gen_rtx_SUBREG (SImode, raw, 0);
          b = gen_rtx_SUBREG (SImode, raw, UNITS_PER_WORD);
        }
      else
        {
          a = gen_reg_rtx (SImode);
          b = gen_reg_rtx (SImode);
        }
      emit_move_insn (a, first);
      emit_move_insn (b, middle);
      if (dynamic || offset)
        {
          /* Both physical words are always read.  A raw pair shift
             aligns them before the existing third-word guard. */
          if (raw)
            pdp10_raw_pair_left_shift (raw, bit);
          else
            {
              a = pdp10_packed_word_or
                (pdp10_packed_word_shift (a, bit, ASHIFT),
                 (indexed_wide ? pdp10_packed_indexed_shift
                   (b, bit, -BITS_PER_WORD, LSHIFTRT)
                  : pdp10_packed_word_shift (b, right, LSHIFTRT)));
              b = pdp10_packed_word_shift (b, bit, ASHIFT);
            }
          if (dynamic)
            {
              done = gen_label_rtx ();
              emit_cmp_and_jump_insns (bit, GEN_INT (unused), LE,
                                       NULL_RTX, SImode, 0, done);
            }
          if (dynamic || offset > unused)
            {
              tail = gen_reg_rtx (SImode);
              emit_move_insn (tail, last);
              tail = (indexed_wide ? pdp10_packed_indexed_shift
               (tail, bit, -BITS_PER_WORD, LSHIFTRT) : pdp10_packed_word_shift (tail, right, LSHIFTRT));
              emit_insn (gen_iorsi3 (b, b, tail));
            }
          if (done)
            emit_label (done);
        }
      hi = pdp10_packed_word_shift
        (a, GEN_INT (unused - (TARGET_71BIT != 0)),
         unsignedp ? LSHIFTRT : ASHIFTRT);
      lo = pdp10_packed_word_or
        (pdp10_packed_word_shift (a, GEN_INT (BITS_PER_WORD - unused),
                                  ASHIFT),
         pdp10_packed_word_shift (b, GEN_INT (unused), LSHIFTRT));
      return pdp10_packed_field_pair (hi, lo, width, unsignedp);
    }

  /* Snapshot both arithmetic limbs before modifying any memory.
     Align the contiguous payload without the redundant native71 bit. */
  value = force_reg (DImode, value);
  hi = force_reg (SImode, gen_rtx_SUBREG (SImode, value, 0));
  lo = force_reg (SImode, gen_rtx_SUBREG (SImode, value, UNITS_PER_WORD));
  if (TARGET_71BIT)
    {
      rtx payload = gen_reg_rtx (SImode);
      emit_insn (gen_andsi3 (payload, lo, GEN_INT (0377777777777ULL)));
      lo = payload;
    }
  a = pdp10_packed_word_or
    (pdp10_packed_word_shift (hi,
                              GEN_INT (unused - (TARGET_71BIT != 0)),
                              ASHIFT),
     pdp10_packed_word_shift (lo, GEN_INT (BITS_PER_WORD - unused),
                              LSHIFTRT));
  b = pdp10_packed_word_shift (lo, GEN_INT (unused), ASHIFT);

  if (!dynamic)
    {
      HOST_WIDE_INT n = BITS_PER_WORD - unused + offset;
      rtx part;
      if (!offset)
        emit_move_insn (first, a);
      else
        emit_insn (gen_insv (first, GEN_INT (BITS_PER_WORD - offset),
                             bit, pdp10_packed_word_shift (a, bit, LSHIFTRT)));
      part = offset ? pdp10_packed_word_or
        (pdp10_packed_word_shift (a, right, ASHIFT),
         pdp10_packed_word_shift (b, bit, LSHIFTRT)) : b;
      if (n >= BITS_PER_WORD)
        emit_move_insn (middle, part);
      else
        emit_insn (gen_insv (middle, GEN_INT (n), const0_rtx,
                    pdp10_packed_word_shift
                      (part, GEN_INT (BITS_PER_WORD - n), LSHIFTRT)));
      if (n > BITS_PER_WORD)
        emit_insn (gen_insv (last, GEN_INT (n - BITS_PER_WORD), const0_rtx,
                             pdp10_packed_word_shift
                               (b, GEN_INT (unused), LSHIFTRT)));
    }
  else
    {
      rtx aligned = gen_label_rtx (), first_done = gen_label_rtx ();
      rtx full_middle = gen_label_rtx (), done = gen_label_rtx ();
      rtx all = force_reg (SImode, constm1_rtx);
      rtx lowmask = pdp10_packed_word_shift (all, GEN_INT (unused), ASHIFT);
      rtx part, mask;

      emit_cmp_and_jump_insns (bit, const0_rtx, EQ, NULL_RTX,
                               SImode, 0, aligned);
      part = (indexed_wide ? pdp10_packed_indexed_shift
              (a, negbit_wide, 0, LSHIFTRT) : pdp10_packed_word_shift (a, bit, LSHIFTRT));
      mask = (indexed_wide ? pdp10_packed_indexed_shift
              (all, negbit_wide, 0, LSHIFTRT) : pdp10_packed_word_shift (all, bit, LSHIFTRT));
      pdp10_packed_masked_word_store (first, part, mask);
      emit_jump_insn (gen_jump (first_done));
      emit_barrier ();
      emit_label (aligned);
      emit_move_insn (first, a);
      emit_label (first_done);

      part = pdp10_packed_word_or
        ((indexed_wide ? pdp10_packed_indexed_shift
              (a, negbit_wide, BITS_PER_WORD, ASHIFT) : pdp10_packed_word_shift (a, right, ASHIFT)),
         (indexed_wide ? pdp10_packed_indexed_shift
              (b, negbit_wide, 0, LSHIFTRT) : pdp10_packed_word_shift (b, bit, LSHIFTRT)));
      emit_cmp_and_jump_insns (bit, GEN_INT (negative ? -unused : unused),
                               negative ? LE : GE, NULL_RTX,
                               SImode, 0, full_middle);
      mask = pdp10_packed_word_or
        ((indexed_wide ? pdp10_packed_indexed_shift
              (all, negbit_wide, BITS_PER_WORD, ASHIFT) : pdp10_packed_word_shift (all, right, ASHIFT)),
         (indexed_wide ? pdp10_packed_indexed_shift
              (lowmask, negbit_wide, 0, LSHIFTRT) : pdp10_packed_word_shift (lowmask, bit, LSHIFTRT)));
      pdp10_packed_masked_word_store (middle, part, mask);
      emit_jump_insn (gen_jump (done));
      emit_barrier ();

      emit_label (full_middle);
      emit_move_insn (middle, part);
      emit_cmp_and_jump_insns (bit, GEN_INT (negative ? -unused : unused),
                               EQ, NULL_RTX,
                               SImode, 0, done);
      part = (indexed_wide ? pdp10_packed_indexed_shift
              (b, negbit_wide, BITS_PER_WORD, ASHIFT) : pdp10_packed_word_shift (b, right, ASHIFT));
      mask = (indexed_wide ? pdp10_packed_indexed_shift
              (lowmask, negbit_wide, BITS_PER_WORD, ASHIFT) : pdp10_packed_word_shift (lowmask, right, ASHIFT));
      pdp10_packed_masked_word_store (last, part, mask);
      emit_label (done);
    }
  return value;
}

/* Ordinary callers use the nonnegative physical residual. */
static rtx
pdp10_packed_wide_field_access (rtx mem, HOST_WIDE_INT pos, rtx bit,
                               HOST_WIDE_INT width, int unsignedp, rtx value)
{
  return pdp10_packed_wide_field_access_impl
    (mem, pos, bit, width, unsignedp, value, 0);
}

/* A volatile native byte-aligned halfword owns one physical word
   unless it starts in the last byte.  For the noncrossing case,
   construct the architectural 18-bit pointer and use one native
   access.  The crossing case retains the constant physical slices,
   one access to each word, including preserving stores.  PTR is the
   already adjusted native 9-bit pointer; its P field is zero only
   at the final byte of a physical word. */
static rtx
pdp10_volatile_halfword (ptr, unsignedp, value)
     rtx ptr, value;
     int unsignedp;
{
  rtx cross = gen_label_rtx (), done = gen_label_rtx ();
  rtx halfptr = gen_reg_rtx (Pmode);
  rtx half, result, mem, addr;
  rtx selector = gen_reg_rtx (SImode);
  result = value ? force_reg (SImode, value) : gen_reg_rtx (SImode);
  emit_insn (gen_andsi3 (selector, ptr,
                         GEN_INT (trunc_int_for_mode (0770000000000ULL,
                                                      SImode))));
  emit_cmp_and_jump_insns (selector, const0_rtx, EQ, NULL_RTX,
                           SImode, 0, cross);
  /* Keep only P and Y.  P decreases by 9; S becomes 18.
     The subtraction cannot borrow from Y, nor underflow P in
     the noncrossing branch.  Match the physical word path's
     local direct-address semantics rather than carrying I/X. */
  emit_insn (gen_andsi3 (halfptr, ptr, GEN_INT (trunc_int_for_mode (0770000777777ULL, SImode))));
  emit_insn (gen_addsi3 (halfptr, halfptr,
                         GEN_INT (-((HOST_WIDE_INT) 9 << 30)
                                  + ((HOST_WIDE_INT) 18 << 24))));
  half = gen_rtx_MEM (HImode, memory_address (HImode, halfptr));
  set_mem_align (half, BITS_PER_UNIT);
  MEM_VOLATILE_P (half) = 1;
  if (value)
    emit_insn (gen_nativehi_store (half, result, GEN_INT (18)));
  else
    emit_insn (gen_nativehi_load (result, half, GEN_INT (18)));
  emit_jump_insn (gen_jump (done));
  emit_barrier ();
  emit_label (cross);
  addr = gen_reg_rtx (Pmode);
  emit_insn (gen_HRRZ (addr, ptr));
  mem = gen_rtx_MEM (SImode, addr);
  MEM_VOLATILE_P (mem) = 1;
  if (value)
    pdp10_packed_scalar_store (mem, 27, 18, result);
  else
    {
      rtx tail = gen_reg_rtx (SImode);
      emit_insn (gen_pdp10_load_physical_byte
                 (result, mem, GEN_INT (27)));
      emit_insn (gen_pdp10_load_physical_byte
                 (tail, pdp10_slice_word (mem, 1), const0_rtx));
      emit_insn (gen_ashlsi3 (result, result, GEN_INT (9)));
      emit_insn (gen_iorsi3 (result, result, tail));
    }
  emit_label (done);
  if (!value && !unsignedp)
    {
      rtx extended = gen_reg_rtx (SImode);
      emit_insn (gen_extendhisi2 (extended, gen_lowpart (HImode, result)));
      result = extended;
    }
  return result;
}

/* Lower a packed indirect reference without losing the record's byte
   selector.  Advance to the containing C byte, then extract its physical
   word and residual bit position.  Word-aligned records use the existing
   constant-slice path; byte-aligned records need at most two word accesses.
   Do not read the following word unless the field actually crosses it. */
static rtx
pdp10_indirect_packed_scalar (root, dynamic, byte_stride, pos, width, unsignedp, value, volatilep, mode)
     tree root, dynamic;
     HOST_WIDE_INT pos, width;
     int byte_stride, unsignedp, volatilep;
     rtx value;
     enum machine_mode mode;
{
  rtx ptr, addr, mem, bit, first;
  int short_crossword = 0;
  /* A word-addressed enclosing root retains its constant field
     position.  The coordinate walker supplies any variable
     displacement in words, not bytes.  Evaluate an indirect root
     once and use physical word slices, rather than ADJBP. */
  if ((byte_stride == 2
       || (!byte_stride && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD))
      && (TREE_CODE (root) == INDIRECT_REF
          || (dynamic && (TREE_CODE (root) == VAR_DECL
                          || TREE_CODE (root) == PARM_DECL))))
    {
      if (TREE_CODE (root) == INDIRECT_REF)
        {
          addr = expand_expr (TREE_OPERAND (root, 0),
                              NULL_RTX, Pmode, EXPAND_NORMAL);
          addr = force_reg (Pmode, addr);
          if (dynamic)
            addr = force_operand (gen_rtx_PLUS (Pmode, addr,
                     expand_expr (dynamic, NULL_RTX, Pmode, EXPAND_NORMAL)),
                     NULL_RTX);
          mem = gen_rtx_MEM (SImode, memory_address (SImode, addr));
        }
      else
        mem = pdp10_native_record_mem (root, dynamic, volatilep, 0);
      MEM_VOLATILE_P (mem) = volatilep;
      if (width == 2 * BITS_PER_WORD)
        return pdp10_packed_pair_access (mem, pos, NULL_RTX, value, mode);
      if (width > BITS_PER_WORD)
        return pdp10_packed_wide_field_access (mem, pos, NULL_RTX,
                                               width, unsignedp, value);
      if (value)
        {
          pdp10_packed_scalar_store (mem, pos, width, value);
          return value;
        }
      return pdp10_packed_scalar_load (mem, pos, width, unsignedp);
    }
  /* A named array with a word-addressed allocation and dynamic byte
     strides needs no architectural byte pointer for physical slices.
     Divide the combined byte coordinate into word and residual, then
     retain the original one- or two-word volatile access contract. */
  if ((TARGET_EXTENDED && dynamic && byte_stride == 1
       && (width <= BITS_PER_WORD
           || (width == 2 * BITS_PER_WORD && mode == DFmode)
           || (width < 2 * BITS_PER_WORD && mode == DImode))
       && (TREE_CODE (root) == VAR_DECL || TREE_CODE (root) == PARM_DECL
           || TREE_CODE (root) == INDIRECT_REF))
      || (TARGET_166 && optimize && dynamic
      && ((byte_stride == 1 && TREE_CODE (root) == INDIRECT_REF
           && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
           && pdp10_integer_record (TREE_TYPE (root))
           && (width == BITS_PER_WORD
               /* V1183: byte-aligned partial fields can use native
                  byte/halfword transactions in the original path. */
               || (value && width >= BITS_PER_UNIT
                   && width < BITS_PER_WORD && pos % BITS_PER_UNIT))
           && highest_pow2_factor (dynamic) >= 2)
          /* V2032: a word-addressed by-value parameter has a known
             aligned memory home. Use the same physical coordinate
             for a full pair, rather than forming a byte pointer.
             V2264: restore the V2238 admission for integer pairs. */
          || ((optimize_size || optimize >= 2)
              && !TARGET_EXTENDED && byte_stride == 1
              && width == 2 * BITS_PER_WORD
              && TREE_CODE (root) == PARM_DECL && DECL_RTL_SET_P (root)
              && GET_CODE (DECL_RTL (root)) == MEM
              && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
              && pos % BITS_PER_UNIT == 0)
          || (byte_stride == 3
              && (TREE_CODE (root) == PARM_DECL || TREE_CODE (root) == VAR_DECL))
          /* V2077: a named word-addressed allocation supplies
             the physical origin for a full pair, just as a parameter
             memory home does.  No byte pointer need be constructed. */
          || (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
              && (!optimize_size
                  || volatilep
                  || highest_pow2_factor (dynamic) >= 2)
              && byte_stride == 1 && width == 2 * BITS_PER_WORD
              && TREE_CODE (root) == VAR_DECL
              && (!DECL_RTL_SET_P (root) || GET_CODE (DECL_RTL (root)) == MEM)
              && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
              && pos % BITS_PER_UNIT == 0 && !value)
          /* V2093: a named word origin and an even dynamic byte
             displacement allow the existing two-position scalar
             word transfer without constructing a byte pointer. */
          || (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
              && byte_stride == 1
              && width == BITS_PER_WORD
              && TREE_CODE (root) == VAR_DECL
              && (!DECL_RTL_SET_P (root) || GET_CODE (DECL_RTL (root)) == MEM)
              && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
              && highest_pow2_factor (dynamic) >= 2
              && pos % BITS_PER_UNIT == 0)
          /* V2207: a word-addressed parameter memory home has the
             same even-byte coordinate as a named word allocation. */
          || (!TARGET_EXTENDED && optimize >= 2
              && byte_stride == 1
              && (width == BITS_PER_WORD
                  || (!value && width == BITS_PER_UNIT
                      && pos % BITS_PER_WORD + width <= 18))
              && TREE_CODE (root) == PARM_DECL && DECL_RTL_SET_P (root)
              && GET_CODE (DECL_RTL (root)) == MEM
              && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
              && highest_pow2_factor (dynamic) >= 2
              && pos % BITS_PER_UNIT == 0)
          || (byte_stride == 1 && TREE_CODE (root) == VAR_DECL
              && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE
              && (!DECL_RTL_SET_P (root) || GET_CODE (DECL_RTL (root)) == MEM)
              && width <= BITS_PER_WORD
              && !(width == BITS_PER_UNIT && pos % BITS_PER_UNIT == 0)
              && (volatilep || pos % BITS_PER_UNIT != 0)))))
    {
      rtx delta, base_mem = NULL_RTX;
      rtx words = gen_reg_rtx (Pmode);
      rtx rem = gen_reg_rtx (SImode);
      /* Preserve the evaluation order of the original indirect path.
         A word-addressed root needs no architectural byte selector. */
      if (TREE_CODE (root) == INDIRECT_REF)
        {
          addr = expand_expr (TREE_OPERAND (root, 0), NULL_RTX,
                              Pmode, EXPAND_NORMAL);
          addr = force_reg (Pmode, addr);
          base_mem = gen_rtx_MEM (SImode, memory_address (SImode, addr));
          MEM_VOLATILE_P (base_mem) = volatilep;
          set_mem_align (base_mem, BITS_PER_WORD);
        }
      delta = expand_expr (dynamic, NULL_RTX, Pmode, EXPAND_NORMAL);
      /* Even byte strides leave at most two physical bit positions.
         The existing tree alignment proof excludes all other residues.
         Keep the array coordinate independent of the constant field
         offset, so CSE can share it across neighboring accesses. */
      /* V1182: an indirect partial store with proven word origin
         may use the physical coordinate directly. Keep its explicit
         preserving read/write operations rather than replacing them
         by the constant-slice DPB transaction. */
      if (!TARGET_EXTENDED && width <= BITS_PER_WORD
          && highest_pow2_factor (dynamic) >= 2
          && !(base_mem && width < BITS_PER_WORD)
          && !(!value && (!optimize_size || !volatilep)
               && width == BITS_PER_WORD
               && TREE_CODE (root) == VAR_DECL && byte_stride == 1))
        {
          HOST_WIDE_INT low = pos;
          /* The same symbolic EA avoids materializing a volatile array
             origin at O2. Keep the existing Os admission unchanged. */
          int direct = (optimize_size
                        || (TARGET_166 && optimize >= 2
                            && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE))
            && !TARGET_EXTENDED && volatilep
            && TREE_CODE (root) == VAR_DECL
            && ((width < BITS_PER_WORD
                 && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE)
                || (width == BITS_PER_WORD
                    && (TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE
                        || (!value
                            && TREE_CODE (TREE_TYPE (root)) == UNION_TYPE))
                    && low % BITS_PER_WORD > 0
                    && low % BITS_PER_WORD < BITS_PER_WORD / 2));
          rtx upper = gen_label_rtx (), done = gen_label_rtx ();
          rtx result = value ? force_reg (SImode, value)
                             : gen_reg_rtx (SImode);
          delta = force_reg (Pmode, delta);
          emit_insn (gen_ashrsi3 (words, delta, GEN_INT (2)));
          mem = base_mem ? base_mem
                         : pdp10_native_record_mem (root, NULL_TREE, volatilep,
                                                    direct);
          /* Do not materialize a sum already legal as an effective
             address.  Let memory_address choose its canonical form. */
          /* Keep a direct symbolic origin for the two-position array
             transfers.  Full-word union stores retain the shared base
             to avoid increasing the number of byte-pointer literals. */
          if ((optimize_size || direct) && !TARGET_EXTENDED
              && (width < BITS_PER_WORD || direct)
              && CONSTANT_P (XEXP (mem, 0))
              && !pdp10_const_word36_byte_pointer_p (XEXP (mem, 0)))
            {
              addr = gen_rtx_PLUS (Pmode, words, XEXP (mem, 0));
              mem = gen_rtx_MEM (SImode, pdp10_slice_address (addr));
            }
          else if (optimize_size && !TARGET_EXTENDED && value
                   && volatilep && width == BITS_PER_WORD
                   && TREE_CODE (root) == PARM_DECL)
            {
              /* As for a full parameter pair, the word quotient can
                 carry the effective address.  Preserve the parameter
                 base for the later read, rather than copying it. */
              addr = force_reg (Pmode, XEXP (mem, 0));
              emit_insn (gen_addsi3 (words, words, addr));
              mem = gen_rtx_MEM (SImode, memory_address (SImode, words));
            }
          else
            {
              rtx origin = XEXP (mem, 0);
              if (optimize_size && !value && width == BITS_PER_UNIT
                  && low % BITS_PER_WORD + width <= 18)
                origin = pdp10_wide_parameter_home (root, dynamic,
                                                    byte_stride, origin);
              addr = gen_rtx_PLUS (Pmode, origin, words);
              mem = gen_rtx_MEM (SImode, memory_address (SImode, addr));
            }
          MEM_VOLATILE_P (mem) = volatilep;
          set_mem_align (mem, BITS_PER_WORD);
          /* V2175: reuse the two-position load for named aligned
             bytes. Under the generic cost model also admit named
             volatile same-word fields and nonvolatile parameter
             bytes. The earlyclobber protects the predicate and EA.
             V2183: also admit aligned single-byte stores to named
             record allocations. Retain the original Os rule. */
          if ((optimize_size
               || (!TARGET_EXTENDED && optimize >= 2 && value
                   && TREE_CODE (root) == VAR_DECL
                   && (TREE_CODE (TREE_TYPE (root)) == RECORD_TYPE
                       || (TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE
                           && volatilep))
                   && width == BITS_PER_UNIT && pos % BITS_PER_UNIT == 0)
               || (!TARGET_EXTENDED && optimize >= 2 && !value
                   && ((TREE_CODE (root) == VAR_DECL
                        && ((width == BITS_PER_UNIT && pos % BITS_PER_UNIT == 0)
                            || volatilep))
                       || (TREE_CODE (root) == PARM_DECL
                           && (byte_stride == 1
                               || (!volatilep
                                   && !pdp10_pdp6_speed_active ()))
                           && width == BITS_PER_UNIT
                           && pos % BITS_PER_UNIT == 0))))
              && low % BITS_PER_WORD + width <= 18)
            {
              rtx word = pdp10_slice_word (mem, low / BITS_PER_WORD);
              if (value)
                emit_insn (gen_pdp10_even_field_store
                           (word, result, delta, GEN_INT (width),
                            GEN_INT (low % BITS_PER_WORD)));
              else
                {
                  emit_insn (gen_pdp10_even_field_load
                             (result, word, delta, GEN_INT (width),
                              GEN_INT (low % BITS_PER_WORD)));
                  if (!unsignedp)
                    {
                      rtx extended = gen_reg_rtx (SImode);
                      if (width == 18)
                        emit_insn (gen_extendhisi2
                                   (extended, gen_lowpart (HImode, result)));
                      else
                        emit_insn (gen_sign_extendsi
                                   (extended, result,
                                    GEN_INT (BITS_PER_WORD - width)));
                      result = extended;
                    }
                }
              return result;
            }
          /* V2247: both positions of this full-word crossing scalar
             read the same two physical words, in the same order.
             Share the reads before selecting the two shift counts.
             Never use this for a position that reads only one word
             or crosses into a different word pair. */
          if (!TARGET_EXTENDED && TARGET_166
              && !value && mode == SImode && width == BITS_PER_WORD
              && ((TREE_CODE (root) == PARM_DECL
                   && (optimize_size || optimize >= 2))
                  || (optimize >= 2
                      && TREE_CODE (root) == VAR_DECL
                      && (TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE
                || (optimize_size
                    && TREE_CODE (TREE_TYPE (root)) == UNION_TYPE))
                      && volatilep))
              && low % BITS_PER_WORD > 0
              && low % BITS_PER_WORD < BITS_PER_WORD / 2)
            {
              HOST_WIDE_INT shift = low % BITS_PER_WORD;
              rtx tail = gen_reg_rtx (SImode);
              /* Both words are already required on either path.  Select
                 one positive physical shift and extract its high word. */
              if (optimize_size
                  || TREE_CODE (root) == PARM_DECL
                  || (volatilep && TREE_CODE (root) == VAR_DECL
                      && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE))
                {
                  rtx raw = gen_reg_rtx (DImode);
                  rtx hi = gen_rtx_SUBREG (SImode, raw, 0);
                  rtx lo = gen_rtx_SUBREG (SImode, raw, UNITS_PER_WORD);
                  rtx count = gen_reg_rtx (SImode);
                  emit_insn (gen_rtx_CLOBBER (VOIDmode, raw));
                  emit_move_insn (hi, pdp10_slice_word (mem, low / BITS_PER_WORD));
                  emit_move_insn (lo, pdp10_slice_word (mem, low / BITS_PER_WORD + 1));
                  emit_move_insn (count, GEN_INT (shift));
                  emit_insn (gen_andsi3 (rem, delta, GEN_INT (2)));
                  emit_cmp_and_jump_insns (rem, const0_rtx, EQ, NULL_RTX,
                                           SImode, 0, done);
                  emit_move_insn (count, GEN_INT (shift + 18));
                  emit_label (done);
                  pdp10_raw_pair_left_shift (raw, count);
                  return hi;
                }
              emit_move_insn (result, pdp10_slice_word (mem, low / BITS_PER_WORD));
              emit_move_insn (tail, pdp10_slice_word (mem, low / BITS_PER_WORD + 1));
              emit_insn (gen_andsi3 (rem, delta, GEN_INT (2)));
              emit_cmp_and_jump_insns (rem, const0_rtx, NE, NULL_RTX,
                                       SImode, 0, upper);
              emit_insn (gen_ashlsi3 (result, result, GEN_INT (shift)));
              emit_insn (gen_lshrsi3 (tail, tail, GEN_INT (BITS_PER_WORD - shift)));
              emit_jump_insn (gen_jump (done));
              emit_barrier ();
              emit_label (upper);
              emit_insn (gen_ashlsi3 (result, result, GEN_INT (shift + 18)));
              emit_insn (gen_lshrsi3 (tail, tail, GEN_INT (18 - shift)));
              emit_label (done);
              emit_insn (gen_iorsi3 (result, result, tail));
              return result;
            }
          emit_insn (gen_andsi3 (rem, delta, GEN_INT (2)));
          emit_cmp_and_jump_insns (rem, const0_rtx, NE, NULL_RTX,
                                   SImode, 0, upper);
          if (value)
            pdp10_packed_scalar_store (mem, low, width, result);
          else
            emit_move_insn (result, pdp10_packed_scalar_load
                                     (mem, low, width, unsignedp));
          emit_jump_insn (gen_jump (done));
          emit_barrier ();
          emit_label (upper);
          if (value)
            pdp10_packed_scalar_store (mem, low + 18, width, result);
          else
            emit_move_insn (result, pdp10_packed_scalar_load
                                     (mem, low + 18, width, unsignedp));
          emit_label (done);
          return result;
        }
      delta = force_reg (Pmode, force_operand
                 (plus_constant (delta, (pos % BITS_PER_WORD) / BITS_PER_UNIT), NULL_RTX));
      emit_insn (gen_ashrsi3 (words, delta, GEN_INT (2)));
      {
        /* At Os retain the shared origin for raw72 unless the
           byte displacement is proved even.  The latter
           can use a direct indexed word address without materializing
           a native byte pointer. */
        int direct = !TARGET_EXTENDED
          && (optimize_size
              ? (TARGET_71BIT
                 || highest_pow2_factor (dynamic) >= 2)
              : optimize >= 2)
          && !value && width == 2 * BITS_PER_WORD
          && TREE_CODE (root) == VAR_DECL;
        /* A full-word scalar load can likewise keep its symbolic
           coordinate in both physical word references. */
        if (optimize >= 2 && !TARGET_EXTENDED && !value && !volatilep
            && width == BITS_PER_WORD && byte_stride == 1
            && TREE_CODE (root) == VAR_DECL)
          direct = 1;
        mem = base_mem ? base_mem
                       : pdp10_native_record_mem (root, NULL_TREE, volatilep,
                                                  direct);
        addr = plus_constant (XEXP (mem, 0), pos / BITS_PER_WORD);
        if (direct && CONSTANT_P (addr)
            && !pdp10_const_word36_byte_pointer_p (addr))
          mem = gen_rtx_MEM (SImode, pdp10_slice_address
                             (gen_rtx_PLUS (Pmode, words, addr)));
        else if (optimize_size && !TARGET_EXTENDED
                 && width == 2 * BITS_PER_WORD
                 && TREE_CODE (root) == PARM_DECL)
          {
            /* The quotient is dead after forming this effective
               address.  Prefer it as the accumulator, retaining the
               parameter base for subsequent accesses. */
            addr = force_reg (Pmode, pdp10_wide_parameter_home
                              (root, dynamic, byte_stride, addr));
            emit_insn (gen_addsi3 (words, words, addr));
            mem = gen_rtx_MEM (SImode, memory_address (SImode, words));
          }
        else
          {
            if (!optimize_size && optimize >= 2
                && width == 2 * BITS_PER_WORD)
              addr = pdp10_wide_parameter_home (root, dynamic,
                                                byte_stride, addr);
            mem = gen_rtx_MEM (SImode, memory_address
                               (SImode, gen_rtx_PLUS (Pmode, addr, words)));
          }
      }
      MEM_VOLATILE_P (mem) = volatilep;
      set_mem_align (mem, BITS_PER_WORD);
      emit_insn (gen_andsi3 (rem, delta, GEN_INT (3)));
      bit = gen_reg_rtx (SImode);
      /* Form -9 * residual directly for byte-aligned pair stores.
         This is the signed count used by the existing indexed shifts.
         Avoid a separate negation on the crossing path; the zero
         residual and physical transaction order remain unchanged. */
      if (!TARGET_EXTENDED && optimize >= 2 && value
          && width == 2 * BITS_PER_WORD && pos % BITS_PER_UNIT == 0)
        {
          emit_insn (gen_negsi2 (bit, rem));
          emit_insn (gen_ashlsi3 (bit, bit, GEN_INT (3)));
          emit_insn (gen_subsi3 (bit, bit, rem));
          return pdp10_packed_pair_access_impl (mem, 0, bit,
                                                 value, mode, 1, 0);
        }
      /* The residual is 0..3.  A full signed multiply and its
         two-word canonicalization are unnecessary for 9 * residual. */
      emit_insn (gen_ashlsi3 (bit, rem, GEN_INT (3)));
      emit_insn (gen_iorsi3 (bit, bit, rem));
      if (pos % BITS_PER_UNIT)
        emit_insn (gen_addsi3 (bit, bit, GEN_INT (pos % BITS_PER_UNIT)));
      if (width == 2 * BITS_PER_WORD)
        return pdp10_packed_pair_access (mem, 0, bit, value, mode);
      if (width > BITS_PER_WORD)
        return pdp10_packed_wide_field_access (mem, 0, bit, width, unsignedp, value);
      return pdp10_physical_scalar (mem, bit, width, unsignedp, value);
    }
  if (TREE_CODE (root) == INDIRECT_REF)
    ptr = expand_expr (TREE_OPERAND (root, 0),
                       NULL_RTX, Pmode, EXPAND_NORMAL);
  else
    {
      tree ptype = build_pointer_type (TREE_TYPE (root));
      tree address = build1 (ADDR_EXPR, ptype, root);
      ptr = pdp10_expand_ADDR_EXP (address, ptype, NULL_RTX,
                                   0, EXPAND_NORMAL);
    }
  /* A word-addressed root with a non-word array stride must start
     at byte zero of its containing word.  Convert before applying
     the byte displacement supplied by the coordinate walker. */
  if (byte_stride)
    ptr = pdp10_convert_ptr (NULL_TREE, ptr, NULL_RTX, BITS_PER_WORD,
                             BITS_PER_UNIT, 1);
  ptr = force_reg (Pmode, ptr);
  /* A constant field offset from a proven native byte origin has a
     fixed physical position.  Reuse the constant slice implementation
     instead of reconstructing and then decoding another byte pointer. */
  if (!TARGET_EXTENDED && !dynamic && width > BITS_PER_UNIT && width <= BITS_PER_WORD)
    {
      int origin = pdp10_known_byte_origin (ptr);
      if (origin >= 0)
        {
          addr = gen_reg_rtx (Pmode);
          emit_insn (gen_andsi3 (addr, ptr, GEN_INT (0777777)));
          mem = gen_rtx_MEM (SImode, memory_address (SImode, addr));
          MEM_VOLATILE_P (mem) = volatilep;
          set_mem_align (mem, BITS_PER_WORD);
          if (value)
            {
              pdp10_packed_scalar_store (mem, pos + origin, width, value);
              return value;
            }
          return pdp10_packed_scalar_load (mem, pos + origin, width, unsignedp);
        }
    }
  if (dynamic)
    {
      rtx delta = expand_expr (dynamic, NULL_RTX, Pmode, EXPAND_NORMAL);
      ptr = pdp10_expand_addbp_elements (unsigned_char_type_node,
                                         gen_reg_rtx (Pmode), ptr, delta);
      ptr = force_reg (Pmode, ptr);
    }
  /* V1529: a constant byte-aligned full-word store into a continuous
     indirect record selects a real field of a live local C object.
     Its positive residual cannot cross the end of local Y.  Preserve
     actual P/S with native IBP, without the raw typed-adjustment wrap
     repair.  Neither address-taking nor general pointer arithmetic
     uses this path.  The following physical word operations stay intact. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize
      && ((value && width == BITS_PER_WORD && mode == SImode)
          || ((optimize_size || optimize >= 2) && !volatilep
              && width == 2 * BITS_PER_WORD))
      && !dynamic && !byte_stride && TREE_CODE (root) == INDIRECT_REF
      && pdp10_continuous_record_p (TREE_TYPE (root))
      && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_UNIT
      && pos > 0 && pos < BITS_PER_WORD && pos % BITS_PER_UNIT == 0)
    {
      int i;
      rtx adjusted = copy_to_mode_reg (Pmode, ptr);
      for (i = 0; i < pos / BITS_PER_UNIT; ++i)
        emit_insn (gen_IBP (adjusted, adjusted));
      ptr = adjusted;
      short_crossword = width == BITS_PER_WORD;
    }
  else if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
           && dynamic
           && ((byte_stride == 1
                && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
                && ((!volatilep && TREE_CODE (root) == VAR_DECL
                     && TREE_STATIC (root) && !DECL_EXTERNAL (root))
                    || ((!optimize_size || width == BITS_PER_WORD / 2)
                        && !value && TREE_CODE (root) == PARM_DECL
                        && DECL_RTL_SET_P (root)
                        && GET_CODE (DECL_RTL (root)) == MEM)))
               || (!byte_stride && !volatilep
                   && TREE_CODE (root) == VAR_DECL && TREE_STATIC (root)
                   && !DECL_EXTERNAL (root)
                   && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE
                   && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_UNIT))
           && width >= BITS_PER_UNIT && width <= 2 * BITS_PER_WORD
           && pos > 0 && pos % BITS_PER_UNIT == 0
           && pos % BITS_PER_WORD != 0)
    {
      int i;
      rtx adjusted;
      /* A field in a defined static C object or a by-value parameter
         memory home has a native direct byte pointer, not a synthetic
         raw I/X pointer.  A positive residual stays within the live object.
         Keep the existing whole-word adjustment and use the native
         advance for the remaining one to three bytes, as for the
         continuous indirect-record access above. */
      if (pos / BITS_PER_WORD)
        ptr = pdp10_expand_addbp_elements
          (unsigned_char_type_node, gen_reg_rtx (Pmode), ptr,
           GEN_INT ((pos / BITS_PER_WORD)
                    * (BITS_PER_WORD / BITS_PER_UNIT)));
      adjusted = copy_to_mode_reg (Pmode, ptr);
      for (i = 0; i < (pos % BITS_PER_WORD) / BITS_PER_UNIT; ++i)
        emit_insn (gen_IBP (adjusted, adjusted));
      ptr = adjusted;
    }
  else if (pos / BITS_PER_UNIT)
    ptr = pdp10_expand_addbp_elements (unsigned_char_type_node, gen_reg_rtx (Pmode),
                                      ptr, GEN_INT (pos / BITS_PER_UNIT));
  ptr = force_reg (Pmode, ptr);
  /* A sixteen-bit field at a native byte boundary owns the first
     nine bits and the upper seven bits of the next byte.  Keep the
     two unowned bits, even for an adjacent packed bitfield.  Volatile
     accesses must retain the physical word access contract. */
  if (TARGET_166 && optimize && !volatilep && width == 16
      && pos % BITS_PER_UNIT == 0)
    {
      rtx next, a, b;
      rtx byte = gen_rtx_MEM (QImode, memory_address (QImode, ptr));
      set_mem_align (byte, BITS_PER_UNIT);
      ptr = force_reg (Pmode, pdp10_expand_addbp_elements
               (unsigned_char_type_node, gen_reg_rtx (Pmode),
                ptr, const1_rtx));
      next = gen_rtx_MEM (QImode, memory_address (QImode, ptr));
      set_mem_align (next, BITS_PER_UNIT);
      if (value)
        {
          value = force_reg (SImode, value);
          a = gen_reg_rtx (SImode);
          b = gen_reg_rtx (SImode);
          emit_insn (gen_lshrsi3 (a, value, GEN_INT (7)));
          emit_move_insn (byte, convert_modes (QImode, SImode, a, 1));
          emit_move_insn (b, convert_modes (SImode, QImode, next, 1));
          emit_insn (gen_andsi3 (b, b, GEN_INT (3)));
          emit_insn (gen_ashlsi3 (a, value, GEN_INT (2)));
          emit_insn (gen_iorsi3 (b, b, a));
          emit_move_insn (next, convert_modes (QImode, SImode, b, 1));
          return value;
        }
      a = force_reg (SImode, convert_modes (SImode, QImode, byte, 1));
      b = force_reg (SImode, convert_modes (SImode, QImode, next, 1));
      emit_insn (gen_ashlsi3 (a, a, GEN_INT (7)));
      emit_insn (gen_lshrsi3 (b, b, GEN_INT (2)));
      emit_insn (gen_iorsi3 (a, a, b));
      if (!unsignedp)
        {
          b = gen_reg_rtx (SImode);
          emit_insn (gen_sign_extendsi (b, a, GEN_INT (20)));
          a = b;
        }
      return a;
    }
  /* A byte-aligned nonvolatile full word can use four native deposits.
     Reuse typed pointer adjustment, which preserves the selector across
     local address wrap.  Volatile fields retain physical word accesses. */
  /* V2004: a proven native IBP field already has the short physical
     word-store path.  Avoid re-expanding three typed byte adjustments. */
  if (TARGET_166 && optimize_size && !volatilep && value
      && !short_crossword
      /* A dynamic named array origin can reuse the physical word
         transfer rather than construct four consecutive pointers. */
      && !(TARGET_166 && !TARGET_EXTENDED && dynamic
           && TREE_CODE (root) == VAR_DECL
           && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE)
      && mode == SImode && width == BITS_PER_WORD
      && pos % BITS_PER_UNIT == 0)
    {
      int i;
      rtx part;
      value = force_reg (SImode, value);
      part = copy_to_mode_reg (SImode, value);
      for (i = UNITS_PER_WORD - 1; i >= 0; --i)
        {
          rtx byte;
          /* Rotating left by one C byte exposes the next source byte
             in the low bits.  The last byte is already in VALUE. */
          if (i)
            emit_insn (gen_rotlsi3 (part, part, GEN_INT (BITS_PER_UNIT)));
          byte = gen_rtx_MEM (QImode, memory_address (QImode, ptr));
          set_mem_align (byte, BITS_PER_UNIT);
          emit_move_insn (byte, convert_modes (QImode, SImode, i ? part : value, 1));
          if (i)
            ptr = force_reg (Pmode, pdp10_expand_addbp_elements
                     (unsigned_char_type_node, gen_reg_rtx (Pmode),
                      ptr, const1_rtx));
        }
      return value;
    }
  /* Native nine-bit fields never straddle a physical word.  Use
     LDB/DPB directly rather than materializing a mask and shift. */
  if (width == BITS_PER_UNIT && pos % BITS_PER_UNIT == 0)
    {
      rtx byte = gen_rtx_MEM (QImode, memory_address (QImode, ptr));
      set_mem_align (byte, BITS_PER_UNIT);
      MEM_VOLATILE_P (byte) = volatilep;
      if (value)
        {
          emit_move_insn (byte, convert_modes (QImode, SImode, value, 1));
          return value;
        }
      return convert_modes (SImode, QImode, byte, unsignedp);
    }
  /* A native partial store avoids a separate read/mask/write sequence.
     For loads the alternate word/shift sequence can be smaller and
     does not need a byte-pointer literal on the crossing path. */
  if (TARGET_166 && optimize && (value || ((optimize_size || (!TARGET_EXTENDED && optimize >= 2))
          && TREE_CODE (root) != PARM_DECL && TREE_CODE (root) != VAR_DECL))
      && volatilep && width == 18 && pos % BITS_PER_UNIT == 0)
    return pdp10_volatile_halfword (ptr, unsignedp, value);
  if (TARGET_EXTENDED)
    {
      mem = pdp10_global_native9_mem (ptr, volatilep, &bit);
      if (pos % BITS_PER_UNIT)
        emit_insn (gen_addsi3 (bit, bit, GEN_INT (pos % BITS_PER_UNIT)));
      if (width == 2 * BITS_PER_WORD)
        return pdp10_packed_pair_access (mem, 0, bit, value, mode);
      if (width > BITS_PER_WORD)
        return pdp10_packed_wide_field_access (mem, 0, bit, width, unsignedp, value);
      return pdp10_physical_scalar (mem, bit, width, unsignedp, value);
    }
  addr = gen_reg_rtx (Pmode);
  emit_insn (gen_HRRZ (addr, ptr));
  mem = gen_rtx_MEM (SImode, addr);
  MEM_VOLATILE_P (mem) = volatilep;
  bit = gen_reg_rtx (SImode);
  first = gen_reg_rtx (SImode);
  emit_insn (gen_lshrsi3 (bit, ptr, GEN_INT (30)));
  if (TARGET_166 && !TARGET_EXTENDED && (optimize_size || optimize >= 2) && !value
      && ((!volatilep && width == BITS_PER_WORD)
          || ((volatilep || (!optimize_size && optimize >= 2
                             && pdp10_pdp6_speed_active ()))
              && width == 18 && (TREE_CODE (root) == PARM_DECL
                                 || TREE_CODE (root) == VAR_DECL)))
      && pos % BITS_PER_UNIT == 0)
    return pdp10_physical_scalar_impl (mem, NULL_RTX, width,
                                        unsignedp, NULL_RTX, bit, 27, 0);
  if (TARGET_166 && !TARGET_EXTENDED && optimize && value
      && width >= BITS_PER_UNIT && width < BITS_PER_WORD)
    return pdp10_physical_scalar_impl (mem, NULL_RTX, width,
                                        unsignedp, value, bit,
                                        27 + pos % BITS_PER_UNIT, 0);
  if (short_crossword)
    {
      /* P-27 is the signed count used by both shifts.  Keep it in
         the selector pseudo instead of materializing 27-P then -bit. */
      emit_insn (gen_subsi3 (bit, bit, GEN_INT (27)));
      return pdp10_physical_scalar_impl (mem, bit, width, unsignedp,
                                         value, NULL_RTX, 0, 1);
    }
  /* V2047: use the signed residual directly for dynamic wide stores.
     Reverse the middle-word threshold comparison, not the transaction. */
  if (TARGET_166 && !TARGET_EXTENDED
      && (optimize_size || optimize >= 2) && value
      && width > BITS_PER_WORD && width < 2 * BITS_PER_WORD)
    {
      emit_insn (gen_subsi3 (bit, bit,
                            GEN_INT (27 + pos % BITS_PER_UNIT)));
      return pdp10_packed_wide_field_access_impl
        (mem, 0, bit, width, unsignedp, value, 1);
    }
  /* V2265: re-evaluate the ordinary signed pair-store path V2067.
     Preserve the aligned path and physical transaction order. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
      && value && width == 2 * BITS_PER_WORD && !volatilep)
    {
      emit_insn (gen_subsi3 (bit, bit,
                            GEN_INT (27 + pos % BITS_PER_UNIT)));
      /* A word-origin object plus an even byte displacement and an
         odd byte field offset cannot have a zero physical residual.
         Keep the same three-word preserving store, omitting only
         the unreachable aligned path. */
      return pdp10_packed_pair_access_impl
        (mem, 0, bit, value, mode, 1,
         dynamic && byte_stride == 1
         && TREE_CODE (root) == VAR_DECL
         && TREE_STATIC (root) && !DECL_EXTERNAL (root)
         && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD
         && highest_pow2_factor (dynamic) >= 2
         && pos % BITS_PER_UNIT == 0
         && (pos / BITS_PER_UNIT) % 2 != 0);
    }
  if (TARGET_166 && !TARGET_EXTENDED
      && (optimize_size || (optimize >= 2 && mode == DImode
                            && !pdp10_pdp6_speed_active ()
                            && width == 2 * BITS_PER_WORD)
          || (optimize >= 2 && !pdp10_pdp6_speed_active ()
              && width < BITS_PER_WORD
              && TREE_CODE (root) == VAR_DECL
              && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD))
      && !value && !volatilep && pos % BITS_PER_UNIT == 0
      && (width == 2 * BITS_PER_WORD
          || (width < BITS_PER_WORD && TREE_CODE (root) == VAR_DECL
              && pdp10_bytesize (TREE_TYPE (root)) == BITS_PER_WORD)))
    {
      /* Avoid extending a separate selector bias carrier across
         calls.  Negation and an immediate add use the same AC. */
      emit_insn (gen_negsi2 (bit, bit));
      emit_insn (gen_addsi3 (bit, bit, GEN_INT (27)));
    }
  else
    {
      emit_move_insn (first, GEN_INT (27 + pos % BITS_PER_UNIT));
      emit_insn (gen_subsi3 (bit, first, bit));
    }
  if (width == 2 * BITS_PER_WORD)
    return pdp10_packed_pair_access (mem, 0, bit, value, mode);
  if (width > BITS_PER_WORD)
    return pdp10_packed_wide_field_access (mem, 0, bit,
                                           width, unsignedp, value);
  return pdp10_physical_scalar (mem, bit, width, unsignedp, value);
}

/* V1286: return the already normalized SI result of the established
   nonvolatile indirect packed16 load.  A null result has no effects.
   Never evaluate the field twice or infer a width from its HI mode. */
static rtx
pdp10_widen_packed_u16 (tree field)
{
  HOST_WIDE_INT p, w;
  tree ft, dynamic, root;
  int byte_stride;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize
      || TREE_CODE (field) != COMPONENT_REF || TREE_THIS_VOLATILE (field))
    return NULL_RTX;
  ft = TREE_TYPE (field);
  if (!INTEGRAL_TYPE_P (ft) || !TREE_UNSIGNED (ft)
      || TYPE_PRECISION (ft) != 16)
    return NULL_RTX;
  root = pdp10_packed_access_ref (field, &p, &w, &dynamic, &byte_stride);
  if (!root || TREE_CODE (root) != INDIRECT_REF || dynamic
      || TREE_THIS_VOLATILE (root) || w != 16 || p % BITS_PER_UNIT)
    return NULL_RTX;
  return pdp10_indirect_packed_scalar
    (root, dynamic, byte_stride, p, w, 1, NULL_RTX, 0, SImode);
}

/* The comparison expander can reuse a normalized operand directly.
   Look through only a single value-preserving integer widening. */
static rtx
pdp10_compare_operand (tree exp, rtx target, int exact, int bits,
                            int unsignedp, int *normalized)
{
  rtx value;
  tree field = exp;
  *normalized = 0;
  if (exact && bits == 16 && unsignedp)
    {
      if ((TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
          && INTEGRAL_TYPE_P (TREE_TYPE (exp))
          && TYPE_PRECISION (TREE_TYPE (exp)) > 16
          && TYPE_PRECISION (TREE_TYPE (exp)) <= BITS_PER_WORD)
        field = TREE_OPERAND (exp, 0);
      value = pdp10_widen_packed_u16 (field);
      if (value)
        {
          *normalized = 1;
          return value;
        }
    }
  return expand_expr (exp, target, VOIDmode, EXPAND_NORMAL);
}

/* Access a real or imaginary lvalue of a packed SCmode field.  The
   whole-field recognizer supplies its physical origin and stride.  A
   component occupies exactly one SF word; never read or write the other
   component just to implement a scalar assignment.  FROM is null for a
   read.  A null result means that the ordinary expander owns this case. */
static rtx
pdp10_packed_complex_part_access (exp, from)
     tree exp, from;
{
  tree object, root, dynamic;
  HOST_WIDE_INT pos, width;
  rtx mem = NULL_RTX, value = NULL_RTX, raw = NULL_RTX;
  int volatilep, byte_stride;

  if (TARGET_EXTENDED
      || (TREE_CODE (exp) != REALPART_EXPR && TREE_CODE (exp) != IMAGPART_EXPR))
    return NULL_RTX;
  object = TREE_OPERAND (exp, 0);
  if (TYPE_MODE (TREE_TYPE (object)) != SCmode)
    return NULL_RTX;
  root = pdp10_packed_access_ref (object, &pos, &width, &dynamic, &byte_stride);
  if (!root || width != 2 * BITS_PER_WORD)
    return NULL_RTX;
  if (TREE_CODE (exp) == IMAGPART_EXPR)
    pos += BITS_PER_WORD;
  volatilep = TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (object)
              || TREE_THIS_VOLATILE (root);
  push_temp_slots ();
  if (!dynamic && (TREE_CODE (root) == VAR_DECL
                   || TREE_CODE (root) == PARM_DECL))
    {
      mem = expand_expr (root, NULL_RTX, VOIDmode, EXPAND_NORMAL);
      if (GET_CODE (mem) != MEM)
        {
          free_temp_slots ();
          pop_temp_slots ();
          return NULL_RTX;
        }
      mem = pdp10_aggregate_word_mem (mem);
      if (volatilep)
        {
          mem = copy_rtx (mem);
          MEM_VOLATILE_P (mem) = 1;
        }
    }
  if (from)
    {
      value = force_reg (SFmode, expand_expr (from, NULL_RTX, SFmode,
                                             EXPAND_NORMAL));
      raw = gen_lowpart (SImode, value);
    }
  if (!mem)
    raw = pdp10_indirect_packed_scalar (root, dynamic, byte_stride, pos, BITS_PER_WORD,
                                        1, raw, volatilep, SFmode);
  else if (from)
    pdp10_packed_scalar_store (mem, pos, BITS_PER_WORD, raw);
  else
    raw = pdp10_packed_scalar_load (mem, pos, BITS_PER_WORD, 1);
  if (!from)
    value = gen_lowpart (SFmode, raw);
  preserve_temp_slots (value);
  free_temp_slots ();
  pop_temp_slots ();
  return value;
}

/* Typed extended exact16 access. Decode native slot tags before
   addressing memory. Packed positions can cross a word boundary. */
static rtx
pdp10_global_exact16_access (exp, ptr, value)
     tree exp;
     rtx ptr, value;
{
  rtx tag = gen_reg_rtx (Pmode), addr = gen_reg_rtx (Pmode);
  rtx bit = gen_reg_rtx (SImode), mem;
  rtx packed = gen_label_rtx (), ready = gen_label_rtx ();
  if (!ptr)
    ptr = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX,
                       Pmode, EXPAND_NORMAL);
  ptr = force_reg (Pmode, ptr);
  emit_insn (gen_lshrsi3 (tag, ptr, GEN_INT (30)));
  emit_insn (gen_andsi3 (addr, ptr, GEN_INT (07777777777UL)));
  emit_cmp_and_jump_insns (tag, GEN_INT (36), LE, NULL_RTX,
                           SImode, 0, packed);
  emit_move_insn (bit, const0_rtx);
  emit_cmp_and_jump_insns (tag, GEN_INT (054), NE, NULL_RTX,
                           SImode, 0, ready);
  emit_move_insn (bit, GEN_INT (16));
  emit_jump_insn (gen_jump (ready)); emit_barrier ();
  emit_label (packed);
  emit_insn (gen_addsi3 (bit, tag, GEN_INT (-1)));
  emit_label (ready);
  mem = gen_rtx_MEM (SImode, memory_address (SImode, addr));
  MEM_VOLATILE_P (mem) = TREE_THIS_VOLATILE (exp);
  set_mem_align (mem, BITS_PER_WORD);
  return pdp10_physical_scalar (mem, bit, 16,
                                TREE_UNSIGNED (TREE_TYPE (exp)), value);
}

/* Exact32 pointers can denote native right-justified word slots or
   S=1 logical packed bit positions.  Lower the typed dereference while
   the source type is still available; ordinary SImode MEMs must never
   carry logical byte selectors. */
static rtx
pdp10_exact32_access (exp, ptr, value)
     tree exp;
     rtx ptr, value;
{
  rtx selector, addr, bit, mem, native_mem;
  rtx native = gen_label_rtx ();
  rtx done = gen_label_rtx ();
  rtx result = value ? value : gen_reg_rtx (SImode);
  int unsignedp = TREE_UNSIGNED (TREE_TYPE (exp));

  if (!ptr)
    ptr = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, Pmode, EXPAND_NORMAL);
  ptr = force_reg (Pmode, ptr);
  selector = gen_reg_rtx (Pmode);
  if (TARGET_EXTENDED)
    {
      emit_insn (gen_lshrsi3 (selector, ptr, GEN_INT (30)));
      emit_cmp_and_jump_insns (selector, const0_rtx, EQ, NULL_RTX,
                               SImode, 0, native);
      addr = gen_reg_rtx (Pmode);
      emit_insn (gen_andsi3 (addr, ptr, GEN_INT (07777777777UL)));
      bit = gen_reg_rtx (SImode);
      emit_insn (gen_addsi3 (bit, selector, GEN_INT (-1)));
    }
  else
    {
      emit_insn (gen_lshrsi3 (selector, ptr, GEN_INT (24)));
      emit_insn (gen_andsi3 (selector, selector, GEN_INT (077)));
      emit_cmp_and_jump_insns (selector, const1_rtx, NE, NULL_RTX,
                               SImode, 0, native);
      addr = gen_reg_rtx (Pmode);
      emit_insn (gen_HRRZ (addr, ptr));
      bit = gen_reg_rtx (SImode);
      emit_insn (gen_lshrsi3 (bit, ptr, GEN_INT (30)));
      {
        rtx last = force_reg (SImode, GEN_INT (35));
        emit_insn (gen_subsi3 (bit, last, bit));
      }
    }
  mem = gen_rtx_MEM (SImode, memory_address (SImode, addr));
  MEM_VOLATILE_P (mem) = TREE_THIS_VOLATILE (exp);
  if (value)
    pdp10_physical_scalar (mem, bit, 32, unsignedp, value);
  else
    emit_move_insn (result,
                   pdp10_physical_scalar (mem, bit, 32, unsignedp, NULL_RTX));
  emit_jump_insn (gen_jump (done));
  emit_barrier ();
  emit_label (native);
  native_mem = gen_rtx_MEM (SImode, memory_address (SImode, ptr));
  MEM_VOLATILE_P (native_mem) = TREE_THIS_VOLATILE (exp);
  set_mem_align (native_mem, BITS_PER_WORD);
  if (value)
    emit_move_insn (native_mem, value);
  else
    emit_move_insn (result, native_mem);
  emit_label (done);
  return result;
}

/* Copy slices at both physical word boundaries.  The caller provides an
   independent snapshot for potentially overlapping objects.  The target
   extraction/insertion patterns consume physical bit positions; unlike
   generic expmed they do not select a narrower memory mode. */
static void
pdp10_copy_aggregate_bits (dst, dstpos, src, srcpos, bits)
     rtx dst, src;
     HOST_WIDE_INT dstpos, srcpos, bits;
{
  while (bits > 0)
    {
      HOST_WIDE_INT d = dstpos % BITS_PER_WORD;
      HOST_WIDE_INT s = srcpos % BITS_PER_WORD;
      HOST_WIDE_INT n = MIN (bits, MIN (BITS_PER_WORD - d,
                                      BITS_PER_WORD - s));
      rtx dw = pdp10_slice_word (dst, dstpos / BITS_PER_WORD);
      rtx sw = pdp10_slice_word (src, srcpos / BITS_PER_WORD);
      rtx part;

      if (n == BITS_PER_WORD)
        emit_move_insn (dw, sw);
      else
        {
          part = gen_reg_rtx (SImode);
          emit_insn (gen_extzv (part, sw, GEN_INT (n), GEN_INT (s)));
          emit_insn (gen_insv (dw, GEN_INT (n), GEN_INT (d), part));
        }
      dstpos += n;
      srcpos += n;
      bits -= n;
    }
}
#endif

#if REAL_BITS_PER_UNIT == 36
/* Plain native arrays have a single element-coordinate system, even
   when a row is not a whole number of machine words. Accumulate every
   subscript in scalar element units before installing the byte pointer.
   Exact16 named arrays have two native slots per word; packed record
   members and indirect exact16 arrays can have logical representations
   and are handled by their separate typed paths. */
static rtx
pdp10_native_subword_mem (exp)
     tree exp;
{
  tree root, t, type, count, ptrtype;
  int width, depth = 0, volatilep = 0;
  rtx base, displacement, addr, mem;
  enum machine_mode mode;

  if (TARGET_EXTENDED
      || (TREE_CODE (exp) != ARRAY_REF && TREE_CODE (exp) != COMPONENT_REF)
      || !INTEGRAL_TYPE_P (TREE_TYPE (exp)))
    return NULL_RTX;
  type = TREE_TYPE (exp);
  width = TYPE_PRECISION (type);
  /* A dynamic narrow member-array subscript uses the same native
     address as &record.member[i], including its initial selector.
     Constant subscripts keep their compact direct bit-field path. */
  if ((width == 6 || width == 7 || width == 8)
      && TREE_CODE (exp) == ARRAY_REF
      && TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
      && !host_integerp (TREE_OPERAND (exp, 1), 0)
      && pdp10_narrow_array_record_p
         (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))
      && !DECL_PACKED (TREE_OPERAND (TREE_OPERAND (exp, 0), 1)))
    {
      ptrtype = build_pointer_type (type);
      addr = pdp10_expand_ADDR_EXP (build1 (ADDR_EXPR, ptrtype, exp),
                                   ptrtype, NULL_RTX, 0, EXPAND_NORMAL);
      mode = TYPE_MODE (type);
      mem = gen_rtx_MEM (mode, memory_address (mode, force_reg (Pmode, addr)));
      set_mem_align (mem, width);
      for (t = exp; TREE_CODE (t) == ARRAY_REF || TREE_CODE (t) == COMPONENT_REF;
           t = TREE_OPERAND (t, 0))
        volatilep |= TREE_THIS_VOLATILE (t);
      MEM_VOLATILE_P (mem) = volatilep || TREE_THIS_VOLATILE (t);
      return mem;
    }
  if (width != 9 && width != 16 && width != 18)
    return NULL_RTX;
  /* A record-array index and a member-array index are independent
     coordinates.  The shared target walker rejects unsupported layouts
     before evaluating either subscript. */
  if (width != 16 && TREE_CODE (exp) == ARRAY_REF
      && !host_integerp (TREE_OPERAND (exp, 1), 0)
      && (addr = pdp10_native_ref_address (exp)) != NULL_RTX)
    {
      mode = TYPE_MODE (type);
      mem = gen_rtx_MEM (mode, memory_address (mode, force_reg (Pmode, addr)));
      set_mem_align (mem, width);
      for (t = exp; TREE_CODE (t) == ARRAY_REF || TREE_CODE (t) == COMPONENT_REF;
           t = TREE_OPERAND (t, 0))
        volatilep |= TREE_THIS_VOLATILE (t);
      MEM_VOLATILE_P (mem) = volatilep || TREE_THIS_VOLATILE (t);
      return mem;
    }
  /* A scalar member array has a native element address, not
     a word offset to be reinterpreted in the member's memory mode.
     Establish the field's initial selector before applying the index.
     Homogeneous packed native-nine-bit arrays also need this path for
     constant subscripts: their incoming record pointer already selects
     a byte. Keep other packed and exact16 layouts on their typed paths. */
  if (TREE_CODE (exp) == ARRAY_REF
      && TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
      && width != 16)
    {
      tree array = TREE_OPERAND (exp, 0);
      tree field = TREE_OPERAND (array, 1);
      tree record = TREE_OPERAND (array, 0);
      if (TREE_CODE (TREE_TYPE (record)) == RECORD_TYPE
          && ((!TYPE_PACKED (TREE_TYPE (record)) && !DECL_PACKED (field)
               && !host_integerp (TREE_OPERAND (exp, 1), 0))
              || (width == BITS_PER_UNIT
                  && TYPE_PACKED (TREE_TYPE (record))
                  && !pdp10_continuous_record_p (TREE_TYPE (record))
                  && pdp10_bytesize (TREE_TYPE (record)) == BITS_PER_UNIT))
          && DECL_FIELD_OFFSET (field)
          && host_integerp (DECL_FIELD_OFFSET (field), 1)
          && host_integerp (DECL_FIELD_BIT_OFFSET (field), 1)
          && int_bit_position (field) % width == 0
          && TREE_CODE (record) == INDIRECT_REF)
        {
          ptrtype = build_pointer_type (type);
          addr = pdp10_expand_ADDR_EXP (build1 (ADDR_EXPR, ptrtype, exp),
                                       ptrtype, NULL_RTX, 0, EXPAND_NORMAL);
          mode = TYPE_MODE (type);
          mem = gen_rtx_MEM (mode, memory_address (mode, force_reg (Pmode, addr)));
          set_mem_align (mem, width);
          MEM_VOLATILE_P (mem) = TREE_THIS_VOLATILE (exp)
            || TREE_THIS_VOLATILE (array) || TREE_THIS_VOLATILE (record);
          return mem;
        }
    }
  /* The member of an indirectly addressed record array needs the same
     byte address as &p->a[i].field.  Generic inner-reference expansion
     loses the record stride when converting it to the member's mode.
     Restrict this path to native, nonpacked members with a word stride;
     packed and exact16 references have different pointer representations. */
  if (TREE_CODE (exp) == COMPONENT_REF)
    {
      tree array = TREE_OPERAND (exp, 0);
      tree field = TREE_OPERAND (exp, 1);
      tree stride = TYPE_SIZE (TREE_TYPE (array));
      /* A native 18-bit record pointer may designate an embedded
         record at a nonzero byte origin.  A direct member (including
         p[i].field lowered to an INDIRECT_REF) must retain that P/S
         rather than select a fixed half of the addressed word. */
      if (width == 18 && TREE_CODE (array) == INDIRECT_REF
          && TREE_CODE (TREE_TYPE (array)) == RECORD_TYPE
          && !TYPE_PACKED (TREE_TYPE (array))
          && !DECL_BIT_FIELD (field) && !DECL_PACKED (field)
          && pdp10_bytesize (TREE_TYPE (array)) == 18
          && !pdp10_narrow_array_record_p (TREE_TYPE (array))
          && DECL_FIELD_OFFSET (field)
          && host_integerp (DECL_FIELD_OFFSET (field), 1)
          && host_integerp (DECL_FIELD_BIT_OFFSET (field), 1)
          && int_bit_position (field) % 18 == 0)
        {
          addr = NULL_RTX;
          if (!TREE_THIS_VOLATILE (array) && !TREE_THIS_VOLATILE (exp))
            addr = pdp10_native_record_lvalue_address (exp);
          if (!addr)
            {
              ptrtype = build_pointer_type (type);
              addr = pdp10_expand_ADDR_EXP (build1 (ADDR_EXPR, ptrtype, exp),
                                           ptrtype, NULL_RTX, 0, EXPAND_NORMAL);
            }
          mode = TYPE_MODE (type);
          mem = gen_rtx_MEM (mode, memory_address (mode, force_reg (Pmode, addr)));
          set_mem_align (mem, width);
          MEM_VOLATILE_P (mem) = TREE_THIS_VOLATILE (array) || TREE_THIS_VOLATILE (exp);
          return mem;
        }
      if (width == 16 || DECL_BIT_FIELD (field) || DECL_PACKED (field)
          || TREE_CODE (array) != ARRAY_REF
          || TREE_CODE (TREE_TYPE (array)) != RECORD_TYPE
          || TYPE_PACKED (TREE_TYPE (array))
          || host_integerp (TREE_OPERAND (array, 1), 0)
          || !stride || !host_integerp (stride, 1)
          || tree_low_cst (stride, 1) % BITS_PER_WORD)
        return NULL_RTX;
      for (root = TREE_OPERAND (array, 0);
           TREE_CODE (root) == COMPONENT_REF; root = TREE_OPERAND (root, 0))
        {
          if (TYPE_PACKED (TREE_TYPE (TREE_OPERAND (root, 0)))
              || DECL_PACKED (TREE_OPERAND (root, 1)))
            return NULL_RTX;
          volatilep |= TREE_THIS_VOLATILE (root);
        }
      if (TREE_CODE (root) != INDIRECT_REF || TYPE_PACKED (TREE_TYPE (root)))
        return NULL_RTX;
      addr = NULL_RTX;
      if (width == 18 && !volatilep && !TREE_THIS_VOLATILE (root)
          && !TREE_THIS_VOLATILE (array) && !TREE_THIS_VOLATILE (exp))
        addr = pdp10_native_record_lvalue_address (exp);
      if (!addr)
        {
          ptrtype = build_pointer_type (type);
          addr = pdp10_expand_ADDR_EXP (build1 (ADDR_EXPR, ptrtype, exp),
                                       ptrtype, NULL_RTX, 0, EXPAND_NORMAL);
        }
      mode = TYPE_MODE (type);
      mem = gen_rtx_MEM (mode, memory_address (mode, force_reg (Pmode, addr)));
      set_mem_align (mem, width);
      MEM_VOLATILE_P (mem) = volatilep || TREE_THIS_VOLATILE (root)
        || TREE_THIS_VOLATILE (array) || TREE_THIS_VOLATILE (exp);
      return mem;
    }
  for (root = exp; TREE_CODE (root) == ARRAY_REF;
       root = TREE_OPERAND (root, 0))
    {
      ++depth;
      volatilep |= TREE_THIS_VOLATILE (root);
    }
  /* A named native halfword array has an architectural 18-bit pointer
     even with only one dimension.  Use the typed native access path
     instead of rechecking for a logical S=1 pointer at every access.
     Leave constant indices, unknown pointers and exact-width packed
     representations on their existing paths. */
  if ((width != 16 && depth < 2
       && !(optimize && TARGET_166 && width == 18 && depth == 1
            && TREE_CODE (root) == VAR_DECL
            && TREE_CODE (TREE_TYPE (root)) == ARRAY_TYPE
            && pdp10_bytesize (TREE_TYPE (root)) == 18
            && !host_integerp (TREE_OPERAND (exp, 1), 0)))
      || (TREE_CODE (root) != VAR_DECL
          && !(width != 16 && TREE_CODE (root) == INDIRECT_REF)))
    return NULL_RTX;

  count = size_zero_node;
  for (t = exp; t != root; t = TREE_OPERAND (t, 0))
    {
      tree parent = TREE_OPERAND (t, 0);
      tree domain = TYPE_DOMAIN (TREE_TYPE (parent));
      tree low = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
      tree index = convert (sizetype, TREE_OPERAND (t, 1));
      tree stride = TYPE_SIZE_UNIT (TREE_TYPE (t));
      if (!integer_zerop (low))
        index = size_diffop (index, convert (sizetype, low));
      if (width != 9)
        stride = size_binop (TRUNC_DIV_EXPR, stride, size_int (2));
      count = size_binop (PLUS_EXPR, count,
                          size_binop (MULT_EXPR, index, stride));
    }
  if (TREE_CODE (root) == INDIRECT_REF)
    base = expand_expr (TREE_OPERAND (root, 0), NULL_RTX, Pmode,
                        EXPAND_NORMAL);
  else
    {
      ptrtype = build_pointer_type (TREE_TYPE (root));
      base = pdp10_expand_ADDR_EXP (build1 (ADDR_EXPR, ptrtype, root),
                                   ptrtype, NULL_RTX, 0, EXPAND_NORMAL);
    }
  displacement = expand_expr (count, NULL_RTX, Pmode, EXPAND_NORMAL);
  addr = pdp10_expand_addbp_units (width, gen_reg_rtx (Pmode),
                                  base, displacement);
  mode = TYPE_MODE (type);
  mem = gen_rtx_MEM (mode, memory_address (mode, force_reg (Pmode, addr)));
  set_mem_attributes (mem, exp, 0);
  set_mem_align (mem, width);
  MEM_VOLATILE_P (mem) |= volatilep || TREE_THIS_VOLATILE (root);
  return mem;
}

/* Both native scalar arrays and indexed record fields use the same
   explicit architectural byte load and signed result extension. */
static rtx
pdp10_native_subword_load (mem, type, mode)
     rtx mem;
     tree type;
     enum machine_mode mode;
{
  rtx value = gen_reg_rtx (SImode);
  if (GET_MODE (mem) == QImode)
    emit_insn (gen_native9_load (value, mem, GEN_INT (TYPE_PRECISION (type))));
  else
    emit_insn (gen_nativehi_load (value, mem, GEN_INT (TYPE_PRECISION (type))));
  if (!TREE_UNSIGNED (type))
    {
      rtx extended = gen_reg_rtx (SImode);
      emit_insn (gen_sign_extendsi (extended, value,
                 GEN_INT (BITS_PER_WORD - TYPE_PRECISION (type))));
      value = extended;
    }
  return convert_modes (mode, SImode, value, TREE_UNSIGNED (type));
}

/* Extended native subword references carry an architectural global
   byte pointer.  Do not attach the containing record's word-relative
   offset or alignment to the resulting MEM. */
static rtx
pdp10_global_native_ref_mem (exp)
     tree exp;
{
  rtx addr, mem;
  enum machine_mode mode = TYPE_MODE (TREE_TYPE (exp));
  if (!TARGET_EXTENDED || (mode != QImode && mode != HImode))
    return NULL_RTX;
  addr = pdp10_native_ref_address (exp);
  if (!addr)
    return NULL_RTX;
  mem = gen_rtx_MEM (mode, memory_address (mode, addr));
  set_mem_align (mem, GET_MODE_BITSIZE (mode));
  MEM_VOLATILE_P (mem) = TREE_THIS_VOLATILE (exp);
  return mem;
}
#endif

/* Expand an assignment that stores the value of FROM into TO.
   If WANT_VALUE is nonzero, return an rtx for the value of TO.
   (This may contain a QUEUED rtx;
   if the value is constant, this rtx is a constant.)
   Otherwise, the returned value is NULL_RTX.

   SUGGEST_REG is no longer actually used.
   It used to mean, copy the value through a register
   and return that register, if that is possible.
   We now use WANT_VALUE to decide whether to do this.  */

rtx
expand_assignment (to, from, want_value, suggest_reg)
     tree to, from;
     int want_value;
     int suggest_reg ATTRIBUTE_UNUSED;
{
  rtx to_rtx = 0;
  rtx result;

  /* Don't crash if the lhs of the assignment was erroneous.  */

  if (TREE_CODE (to) == ERROR_MARK)
    {
      result = expand_expr (from, NULL_RTX, VOIDmode, 0);
      return want_value ? result : NULL_RTX;
    }

#if REAL_BITS_PER_UNIT == 36
  if (TREE_CODE (to) == REALPART_EXPR || TREE_CODE (to) == IMAGPART_EXPR)
    {
      rtx value = pdp10_packed_complex_part_access (to, from);
      if (value)
        return want_value ? value : NULL_RTX;
    }
  {
    rtx mem = pdp10_native_subword_mem (to);
    if (mem)
      {
        tree type = TREE_TYPE (to);
        rtx value = expand_expr (from, NULL_RTX, SImode, EXPAND_NORMAL);
        value = force_reg (SImode, convert_modes (SImode,
                    TYPE_MODE (TREE_TYPE (from)), value, TREE_UNSIGNED (TREE_TYPE (from))));
        if (GET_MODE (mem) == QImode)
          emit_insn (gen_native9_store (mem, value, GEN_INT (TYPE_PRECISION (type))));
        else
          emit_insn (gen_nativehi_store (mem, value, GEN_INT (TYPE_PRECISION (type))));
        if (!want_value)
          return NULL_RTX;
        result = gen_reg_rtx (SImode);
        if (TREE_UNSIGNED (type))
          emit_insn (gen_zero_extendsi (result, value,
                       GEN_INT (BITS_PER_WORD - TYPE_PRECISION (type))));
        else
          emit_insn (gen_sign_extendsi (result, value,
                       GEN_INT (BITS_PER_WORD - TYPE_PRECISION (type))));
        return convert_modes (TYPE_MODE (type), SImode, result, TREE_UNSIGNED (type));
      }
  }
  if (TARGET_EXTENDED && INTEGRAL_TYPE_P (TREE_TYPE (to))
      && TYPE_PRECISION (TREE_TYPE (to)) == 16
      && (TREE_CODE (to) == INDIRECT_REF || TREE_CODE (to) == ARRAY_REF
          || TREE_CODE (to) == COMPONENT_REF))
    {
      rtx ptr = TREE_CODE (to) == INDIRECT_REF ? NULL_RTX
        : pdp10_global_exact_address (to, 0);
      if (ptr || TREE_CODE (to) == INDIRECT_REF)
        {
          rtx v = expand_expr (from, NULL_RTX, SImode, EXPAND_NORMAL);
          rtx narrowed = gen_reg_rtx (SImode);
          v = force_reg (SImode, convert_modes (SImode,
                  TYPE_MODE (TREE_TYPE (from)), v, TREE_UNSIGNED (TREE_TYPE (from))));
          if (TREE_UNSIGNED (TREE_TYPE (to)))
            emit_insn (gen_zero_extendsi (narrowed, v, GEN_INT (20)));
          else
            emit_insn (gen_sign_extendsi (narrowed, v, GEN_INT (20)));
          pdp10_global_exact16_access (to, ptr, narrowed);
          return want_value ? convert_modes (TYPE_MODE (TREE_TYPE (to)),
                     SImode, narrowed, TREE_UNSIGNED (TREE_TYPE (to))) : NULL_RTX;
        }
    }
  if (TARGET_EXTENDED && (TREE_CODE (to) == ARRAY_REF
                          || TREE_CODE (to) == COMPONENT_REF))
    {
      rtx mem = pdp10_global_native_ref_mem (to);
      if (mem != NULL_RTX)
        return store_expr (from, mem, want_value);
    }
  if (pdp10_exact32_type_p (TREE_TYPE (to))
      && (TREE_CODE (to) == INDIRECT_REF
          || (TARGET_EXTENDED && (TREE_CODE (to) == ARRAY_REF
                                  || TREE_CODE (to) == COMPONENT_REF))))
    {
      rtx ptr = TREE_CODE (to) == INDIRECT_REF ? NULL_RTX
        : pdp10_global_exact_address (to, 0);
      if (ptr || TREE_CODE (to) == INDIRECT_REF)
        {
          rtx v;
          push_temp_slots ();
          v = expand_expr (from, NULL_RTX, SImode, EXPAND_NORMAL);
          v = convert_modes (SImode, TYPE_MODE (TREE_TYPE (from)),
                             v, TREE_UNSIGNED (TREE_TYPE (from)));
          v = force_reg (SImode, v);
          /* A same-mode conversion does not narrow a 36-bit arithmetic
             result to its declared 32-bit precision.  Normalize the value
             before both native storage and returning the assignment value. */
          {
            rtx narrowed = gen_reg_rtx (SImode);
            if (TREE_UNSIGNED (TREE_TYPE (to)))
              emit_insn (gen_zero_extendsi (narrowed, v, GEN_INT (4)));
            else
              emit_insn (gen_sign_extendsi (narrowed, v, GEN_INT (4)));
            v = narrowed;
          }
          pdp10_exact32_access (to, ptr, v);
          result = want_value ? v : NULL_RTX;
          preserve_temp_slots (result);
          free_temp_slots ();
          pop_temp_slots ();
          return result;
        }
    }

      {
        HOST_WIDE_INT p, w;
        tree dynamic;
        int byte_stride;
        tree root = pdp10_packed_access_ref (to, &p, &w, &dynamic, &byte_stride);
        int native = 0, volatilep = 0;
        if (!root)
          {
            root = pdp10_native_record_decl_ref (to, &p, &w, &dynamic, &volatilep);
            native = root != NULL_TREE;
          }
        if (root)
          {
            rtx mem;
            push_temp_slots ();
            if (!native && (dynamic || TREE_CODE (root) == INDIRECT_REF))
              {
                rtx v = expand_expr (from, NULL_RTX, VOIDmode, EXPAND_NORMAL);
                if (w > BITS_PER_WORD)
                  {
                    enum machine_mode pair_mode = TYPE_MODE (TREE_TYPE (to));
                    if (pair_mode == DFmode)
                      v = convert_modes (DFmode, TYPE_MODE (TREE_TYPE (from)),
                                         v, 0);
                    else if (pair_mode == DImode)
                      v = convert_modes (DImode, TYPE_MODE (TREE_TYPE (from)),
                                         v, TREE_UNSIGNED (TREE_TYPE (from)));
                    v = pdp10_indirect_packed_scalar (root, dynamic, byte_stride, p, w, TREE_UNSIGNED (TREE_TYPE (to)), v,
                          TREE_THIS_VOLATILE (to) || TREE_THIS_VOLATILE (root),
                          pair_mode);
                    if (want_value && w < 2 * BITS_PER_WORD)
                      v = pdp10_packed_wide_result
                            (v, w, TREE_UNSIGNED (TREE_TYPE (to)));
                    result = want_value ? v : NULL_RTX;
                    preserve_temp_slots (result);
                    free_temp_slots ();
                    pop_temp_slots ();
                    return result;
                  }
                /* V1278: a discarded assignment to this byte-aligned
                   packed field consumes only the low 16 bits.  Keep
                   an existing full-word register instead of extending
                   its lowpart, without widening any memory access.
                   Both the byte deposits and the known-origin slice
                   store discard all bits outside the field. */
                if (TARGET_166 && !TARGET_EXTENDED && optimize
                    && !want_value && w == 16 && p % BITS_PER_UNIT == 0
                    && !dynamic && TREE_CODE (root) == INDIRECT_REF
                    && !TREE_THIS_VOLATILE (to)
                    && !TREE_THIS_VOLATILE (root)
                    && INTEGRAL_TYPE_P (TREE_TYPE (to))
                    && INTEGRAL_TYPE_P (TREE_TYPE (from))
                    && TYPE_PRECISION (TREE_TYPE (from)) >= w
                    && GET_CODE (v) == SUBREG && GET_MODE (v) == HImode
                    && subreg_lowpart_p (v)
                    && REG_P (SUBREG_REG (v))
                    && GET_MODE (SUBREG_REG (v)) == SImode)
                  v = SUBREG_REG (v);
                else
                  v = pdp10_packed_scalar_bits (TREE_TYPE (to),
                                                TREE_TYPE (from), v);
                pdp10_indirect_packed_scalar (root, dynamic, byte_stride, p, w,
                                              TREE_UNSIGNED (TREE_TYPE (to)), v,
                                              TREE_THIS_VOLATILE (to) || TREE_THIS_VOLATILE (root),
                                              SImode);
                if (want_value && w < BITS_PER_WORD)
                  {
                    rtx narrow = gen_reg_rtx (SImode);
                    emit_insn (gen_ashlsi3 (narrow, force_reg (SImode, v),
                                             GEN_INT (BITS_PER_WORD - w)));
                    if (TREE_UNSIGNED (TREE_TYPE (to)))
                      emit_insn (gen_lshrsi3 (narrow, narrow,
                                             GEN_INT (BITS_PER_WORD - w)));
                    else
                      emit_insn (gen_ashrsi3 (narrow, narrow,
                                             GEN_INT (BITS_PER_WORD - w)));
                    v = narrow;
                  }
                result = want_value ? pdp10_packed_scalar_value
                           (TYPE_MODE (TREE_TYPE (to)), v,
                            TREE_UNSIGNED (TREE_TYPE (to))) : NULL_RTX;
                preserve_temp_slots (result);
                free_temp_slots ();
                pop_temp_slots ();
                return result;
              }
            mem = native ? pdp10_native_record_mem (root, dynamic, volatilep, 0)
              : expand_expr (root, NULL_RTX, VOIDmode, EXPAND_NORMAL);
            if (GET_CODE (mem) == MEM)
              {
                rtx v = expand_expr (from, NULL_RTX, VOIDmode, EXPAND_NORMAL);
                if (w > BITS_PER_WORD)
                  {
                    enum machine_mode pair_mode = TYPE_MODE (TREE_TYPE (to));
                    if (pair_mode == DFmode)
                      v = convert_modes (DFmode, TYPE_MODE (TREE_TYPE (from)),
                                         v, 0);
                    else if (pair_mode == DImode)
                      v = convert_modes (DImode, TYPE_MODE (TREE_TYPE (from)),
                                         v, TREE_UNSIGNED (TREE_TYPE (from)));
                    if (TREE_THIS_VOLATILE (to) || TREE_THIS_VOLATILE (root))
                      {
                        mem = copy_rtx (mem);
                        MEM_VOLATILE_P (mem) = 1;
                      }
                    if (w == 2 * BITS_PER_WORD)
                      v = pdp10_packed_pair_access
                            (pdp10_aggregate_word_mem (mem), p, NULL_RTX, v,
                             pair_mode);
                    else
                      v = pdp10_packed_wide_field_access
                            (pdp10_aggregate_word_mem (mem), p, NULL_RTX, w,
                             TREE_UNSIGNED (TREE_TYPE (to)), v);
                    if (want_value && w < 2 * BITS_PER_WORD)
                      v = pdp10_packed_wide_result
                            (v, w, TREE_UNSIGNED (TREE_TYPE (to)));
                    result = want_value ? v : NULL_RTX;
                    preserve_temp_slots (result);
                    free_temp_slots ();
                    pop_temp_slots ();
                    return result;
                  }
                v = pdp10_packed_scalar_bits (TREE_TYPE (to),
                                              TREE_TYPE (from), v);
                mem = pdp10_aggregate_word_mem (mem);
                volatilep |= TREE_THIS_VOLATILE (to)
                             || TREE_THIS_VOLATILE (root);
                if (volatilep)
                  {
                    mem = copy_rtx (mem);
                    MEM_VOLATILE_P (mem) = 1;
                  }
                pdp10_packed_scalar_store (mem, p, w, v);
                if (want_value && (volatilep
                                   || TYPE_MODE (TREE_TYPE (to)) == SFmode))
                  {
                    /* A volatile assignment returns the value stored,
                       not a second read of a possibly changing device.
                       A full-width floating value needs no reload or
                       integer conversion either. */
                    if (w < BITS_PER_WORD)
                      {
                        rtx narrow = gen_reg_rtx (SImode);
                        if (TREE_UNSIGNED (TREE_TYPE (to)))
                          emit_insn (gen_andsi3 (narrow, force_reg (SImode, v),
                                     GEN_INT (((HOST_WIDE_INT) 1 << w) - 1)));
                        else
                          emit_insn (gen_sign_extendsi (narrow,
                                     force_reg (SImode, v),
                                     GEN_INT (BITS_PER_WORD - w)));
                        v = narrow;
                      }
                    result = pdp10_packed_scalar_value (TYPE_MODE (TREE_TYPE (to)),
                                 v, TREE_UNSIGNED (TREE_TYPE (to)));
                  }
                else
                  result = want_value
                    ? convert_modes (TYPE_MODE (TREE_TYPE (to)), SImode,
                                     pdp10_packed_scalar_load
                                       (mem, p, w, TREE_UNSIGNED (TREE_TYPE (to))),
                                     TREE_UNSIGNED (TREE_TYPE (to)))
                    : NULL_RTX;
                preserve_temp_slots (result);
                free_temp_slots ();
                pop_temp_slots ();
                return result;
              }
            free_temp_slots ();
            pop_temp_slots ();
          }
      }
#endif

#if REAL_BITS_PER_UNIT == 36
  /* Match the read-side byte-address construction below.  A field in a
     packed record reached through an indirect pointer must be stored at
     its true 9-bit byte address, which may not be word aligned.  The
     generic store-field expander clears the pointer's P/S selector and
     constructs an incorrect fixed-position byte pointer, and subsequent
     optimization can eliminate reads of the correctly addressed field.
     Build one exact QImode MEM before either store lowering or CSE.  */
  if (TREE_CODE (to) == COMPONENT_REF
      && !TREE_THIS_VOLATILE (to)
      && TREE_CODE (TREE_TYPE (to)) == INTEGER_TYPE
      && TYPE_PRECISION (TREE_TYPE (to)) == BITS_PER_UNIT
      && TREE_CODE (TREE_OPERAND (to, 0)) == INDIRECT_REF
      && TREE_CODE (TREE_TYPE (TREE_OPERAND (to, 0))) == RECORD_TYPE
      && TYPE_PACKED (TREE_TYPE (TREE_OPERAND (to, 0)))
      && pdp10_bytesize (TREE_TYPE (TREE_OPERAND (to, 0)))
         == BITS_PER_UNIT)
    {
      rtx direct = expand_expr (to, NULL_RTX, VOIDmode, EXPAND_WRITE);
      return store_expr (from, direct, want_value);
    }

  /* Packed exact16 ARRAY_REF stores use the same S=1 address path as direct
     loads and array decay.  Let expand_expr build that exact address first,
     then store through the resulting MEM instead of feeding storage-unit
     offsets to generic packed-field splitting.  */
  if (TREE_CODE (to) == ARRAY_REF
      && TREE_CODE (TREE_OPERAND (to, 0)) == COMPONENT_REF
      && TREE_CODE (TREE_TYPE (to)) == INTEGER_TYPE
      && TYPE_PRECISION (TREE_TYPE (to)) == 16)
    {
      tree array_ref = TREE_OPERAND (to, 0);
      tree field = TREE_OPERAND (array_ref, 1);
      tree record = TREE_OPERAND (array_ref, 0);
      tree record_type = TREE_TYPE (record);

      if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL
          && (DECL_PACKED (field)
              || (record_type != NULL_TREE
                  && (TREE_CODE (record_type) == RECORD_TYPE
                      || TREE_CODE (record_type) == UNION_TYPE)
                  && TYPE_PACKED (record_type))))
        {
          rtx direct = expand_expr (to, NULL_RTX, VOIDmode, EXPAND_WRITE);
          return store_expr (from, direct, want_value);
        }
    }
#endif

  /* Assignment of a structure component needs special treatment
     if the structure component's rtx is not simply a MEM.
     Assignment of an array element at a constant index, and assignment of
     an array element in an unaligned packed structure field, has the same
     problem.  */

  if (TREE_CODE (to) == COMPONENT_REF || TREE_CODE (to) == BIT_FIELD_REF
      || TREE_CODE (to) == ARRAY_REF || TREE_CODE (to) == ARRAY_RANGE_REF)
    {
      enum machine_mode mode1;
      HOST_WIDE_INT bitsize, bitpos;
      rtx orig_to_rtx;
      tree offset;
      int unsignedp;
      int volatilep = 0;
      tree tem;

      push_temp_slots ();
      tem = get_inner_reference (to, &bitsize, &bitpos, &offset, &mode1,
				 &unsignedp, &volatilep);

      /* If we are going to use store_bit_field and extract_bit_field,
	 make sure to_rtx will be safe for multiple use.  */

      if (mode1 == VOIDmode && want_value)
	tem = stabilize_reference (tem);

      orig_to_rtx = to_rtx = expand_expr (tem, NULL_RTX, VOIDmode, 0);
#if REAL_BITS_PER_UNIT == 36
      /* Physical bit positions need the containing word, but dynamic
         byte indexing must retain the original byte-pointer selector. */
      if (offset == 0 && TREE_CODE (tem) == VAR_DECL
          && AGGREGATE_TYPE_P (TREE_TYPE (tem)))
        orig_to_rtx = to_rtx = pdp10_aggregate_word_mem (to_rtx);
#endif


#if REAL_BITS_PER_UNIT == 36
      if (offset == 0 && bitsize > 0 && bitpos >= 0
          && AGGREGATE_TYPE_P (TREE_TYPE (to))
          && GET_CODE (to_rtx) == MEM
          && (bitpos % BITS_PER_WORD || bitsize % BITS_PER_WORD))
        {
          tree object_type = TREE_TYPE (to);
          rtx value = expand_expr (from, NULL_RTX, VOIDmode, EXPAND_NORMAL);
          rtx snapshot = assign_temp (object_type, 0, 1, 1);

          if (GET_CODE (value) != MEM)
            emit_move_insn (snapshot, value);
          else
            pdp10_copy_aggregate_bits (snapshot, 0, value, 0, bitsize);

          if (volatilep)
            {
              to_rtx = copy_rtx (to_rtx);
              MEM_VOLATILE_P (to_rtx) = 1;
            }
          pdp10_copy_aggregate_bits (to_rtx, bitpos, snapshot, 0, bitsize);
          result = want_value ? snapshot : NULL_RTX;
          preserve_temp_slots (result);
          free_temp_slots ();
          pop_temp_slots ();
          return result;
        }
#endif

      if (offset != 0)
	{
	  rtx offset_rtx;

#if REAL_BITS_PER_UNIT == 36
	  /* PDP-10: as on the load side, a dynamic final QImode ARRAY_REF
	     inside a nested record can come back from get_inner_reference with
	     OFFSET scaled by the containing record size.  For assignment to a
	     native 9-bit byte array element, rebuild the dynamic byte offset
	     from the final ARRAY_REF index so p->r[0].b[i] stores byte i rather
	     than word i * sizeof (r[0]).  */
	  if (TREE_CODE (to) == ARRAY_REF
	      /* This correction is for a byte array selected through a
	         record field.  An ordinary nested array (a[i][j]) already
	         has both indices in OFFSET: replacing it with the final
	         index silently aliases every row to row zero.  */
	      && TREE_CODE (TREE_OPERAND (to, 0)) == COMPONENT_REF
	      && bitsize == BITS_PER_UNIT
	      && pdp10_bytesize (TREE_TYPE (to)) == BITS_PER_UNIT
	      && TREE_CODE (TREE_TYPE (TREE_OPERAND (to, 0))) == ARRAY_TYPE
	      && ! TREE_CONSTANT (TREE_OPERAND (to, 1)))
	    {
	      tree domain = TYPE_DOMAIN (TREE_TYPE (TREE_OPERAND (to, 0)));
	      tree low_bound = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
	      tree index = convert (sizetype, TREE_OPERAND (to, 1));

	      if (! integer_zerop (low_bound))
		index = size_diffop (index, convert (sizetype, low_bound));

	      offset_rtx = expand_expr (index, NULL_RTX, VOIDmode, EXPAND_SUM);
	    }
	  else
#endif
	    offset_rtx = expand_expr (offset, NULL_RTX, VOIDmode, EXPAND_SUM);

	  if (GET_CODE (to_rtx) != MEM
	      /* PDP-10.  */
	      && (GET_CODE (to_rtx) != SUBREG
		  || GET_CODE (SUBREG_REG (to_rtx)) != ZERO_EXTRACT))
	    abort ();

#ifdef POINTERS_EXTEND_UNSIGNED
	  if (GET_MODE (offset_rtx) != Pmode)
	    offset_rtx = convert_memory_address (Pmode, offset_rtx);
#else
	  if (GET_MODE (offset_rtx) != ptr_mode)
	    offset_rtx = convert_to_mode (ptr_mode, offset_rtx, 0);
#endif

	  /* A constant address in TO_RTX can have VOIDmode, we must not try
	     to call force_reg for that case.  Avoid that case.  */
	  if (GET_CODE (to_rtx) == MEM
	      && GET_MODE (to_rtx) == BLKmode
	      && GET_MODE (XEXP (to_rtx, 0)) != VOIDmode
	      && bitsize > 0
	      && (bitpos % bitsize) == 0
	      && (bitsize % GET_MODE_ALIGNMENT (mode1)) == 0
	      && MEM_ALIGN (to_rtx) == GET_MODE_ALIGNMENT (mode1))
	    {
	      to_rtx = adjust_address (to_rtx, mode1,
				       /* PDP-10: adjust by number of
                                          words.  */
				       bitpos / REAL_BITS_PER_UNIT);
	      bitpos = 0;
	    }

	  if (bitsize < 32
	      && GET_CODE (offset_rtx) == MULT
	      && GET_CODE (XEXP (offset_rtx, 1)) == CONST_INT
	      && ((INTVAL (XEXP (offset_rtx, 1)) * bitsize)
		  % BITS_PER_WORD) == 0)
	    {
	      rtx var = XEXP (offset_rtx, 0);
	      HOST_WIDE_INT cst = INTVAL (XEXP (offset_rtx, 1));

	      cst /= BITS_PER_WORD / bitsize;
	      if (cst == 1)
		offset_rtx = var;
	      else
		offset_rtx = gen_rtx_MULT (Pmode, var, GEN_INT (cst));

	      to_rtx = offset_address (to_rtx, offset_rtx,
				       highest_pow2_factor (offset));
	    }
	  else if (GET_MODE_SIZE (mode1) < UNITS_PER_WORD)
	    {
	      rtx temp = gen_reg_rtx (Pmode);
	      rtx addr;

	      if (GET_CODE (offset_rtx) == QUEUED)
		offset_rtx = force_reg (Pmode, offset_rtx);

	      if (GET_CODE (to_rtx) == MEM)
		addr = XEXP (to_rtx, 0);
	      else if (GET_CODE (to_rtx) == SUBREG
		       && GET_CODE (SUBREG_REG (to_rtx)) == ZERO_EXTRACT
		       && GET_CODE (XEXP (SUBREG_REG (to_rtx), 0)) == MEM)
		addr = XEXP (XEXP (SUBREG_REG (to_rtx), 0), 0);
	      else
		abort ();

	      /* PDP-10: a dynamically-indexed stack byte object starts from
		 virtual_stack_vars_rtx, which is a word address.  Build the byte
		 pointer before applying OFFSET_RTX.  Older code only handled the
		 extended one-word global byte-pointer format here and aborted for
		 PDP-6/KA10 local byte pointers; native 9-bit stack QI arrays need
		 the local path too.  */
	      if (((REG_P (addr) && addr == virtual_stack_vars_rtx)
		   || (GET_CODE (addr) == PLUS
		       && REG_P (XEXP (addr, 0))
		       && XEXP (addr, 0) == virtual_stack_vars_rtx))
#if REAL_BITS_PER_UNIT == 36
		  && !(TREE_CODE (to) == ARRAY_REF
		       && bitsize == BITS_PER_UNIT
		       && pdp10_bytesize (TREE_TYPE (to)) == BITS_PER_UNIT
		       && TREE_CODE (TREE_OPERAND (to, 0)) == COMPONENT_REF
		       && (bitpos % BITS_PER_UNIT) == 0)
#endif
		 )
		{
		  /* FIXME: code duplication with the load-side path below.  */
		  HOST_WIDE_INT ps;
		  int bytesize;

		  if ((mode1 == VOIDmode && bitsize <= 9)
		      || GET_MODE_SIZE (mode1) == 1)
		    bytesize = bitsize;
		  else
		    bytesize = 18;

		  if (! TARGET_EXTENDED)
		    addr = pdp10_convert_ptr (NULL_TREE, force_reg (Pmode, addr),
					     NULL_RTX, 36, bytesize, 1);
		  else
		    {
		      if (bytesize <= 9)
			{
			  switch (bytesize)
			    {
			    case 6:
			      ps = 046;
			      break;
			    case 7:
			      ps = 062;
			      break;
			    case 8:
			      ps = 055;
			      break;
			    case 9:
			      ps = 070;
			      break;
			    default:
			      abort ();
			    }

			  if (MEM_SCALAR_P (to_rtx))
			    ps += 3;
			}
		      else
			{
			  if (MEM_SCALAR_P (to_rtx))
			    ps = 076;
			  else
			    ps = 075;
			}
		      addr = expand_binop (Pmode, ior_optab, addr,
					   pdp10_gen_word36_constant
					   ((pdp10_word36) ps << 30),
					   NULL_RTX, 1, 0);
		    }
		}

	      if (offset_rtx != const0_rtx)
		{

#if REAL_BITS_PER_UNIT == 36
		  /* PDP-10: store-side twin of the dynamic byte-array field fix
		     below.  Convert the record-field base to a real element-size
		     byte pointer before adding the dynamic subscript.  */
		  if (TREE_CODE (to) == ARRAY_REF
		      && bitsize == BITS_PER_UNIT
		      && pdp10_bytesize (TREE_TYPE (to)) == BITS_PER_UNIT
		      && TREE_CODE (TREE_OPERAND (to, 0)) == COMPONENT_REF
		      && (bitpos % BITS_PER_UNIT) == 0)
		    {
		      HOST_WIDE_INT bytepos = bitpos / BITS_PER_UNIT;
		      HOST_WIDE_INT wordoff;
		      HOST_WIDE_INT byte;
		      if (bytepos == 0)
			{
			  tree comp = TREE_OPERAND (to, 0);
			  tree field = TREE_OPERAND (comp, 1);
			  HOST_WIDE_INT fbitpos;

			  if (field != 0 && TREE_CODE (field) == FIELD_DECL)
			    {
			      tree record_type = TREE_TYPE (TREE_OPERAND (comp, 0));

			      if (record_type != 0 && POINTER_TYPE_P (record_type))
				record_type = TREE_TYPE (record_type);
			      if (pdp10_expr_record_field_bitpos (record_type, field, &fbitpos))
				bytepos = fbitpos / BITS_PER_UNIT;
			      else
				bytepos = int_bit_position (field) / BITS_PER_UNIT;
			    }
			  }
		      wordoff = bytepos / UNITS_PER_WORD;
		      byte = bytepos % UNITS_PER_WORD;
		      rtx areg = gen_reg_rtx (Pmode);

		      if (!general_operand (addr, Pmode))
			addr = force_reg (Pmode, addr);
		      emit_move_insn (areg, addr);
		      if (!((addr == virtual_stack_vars_rtx)
			    || (GET_CODE (addr) == PLUS
				&& XEXP (addr, 0) == virtual_stack_vars_rtx)))
			emit_insn (gen_HRRZ (areg, areg));
		      if (wordoff != 0)
			emit_insn (gen_addsi3 (areg, areg, GEN_INT (wordoff)));
		      addr = pdp10_convert_ptr (NULL_TREE, areg, NULL_RTX, 36,
					pdp10_bytesize (TREE_TYPE (to)), byte);
		      bitpos = 0;
		    }
		  else
#endif
		  if (pdp10_bytesize (TREE_TYPE (tem)) >= BITS_PER_WORD)
		    addr = pdp10_convert_ptr (NULL_TREE, addr, NULL_RTX, 36,
					      pdp10_bytesize (TREE_TYPE (to)),
					      1);

		  if (!general_operand (addr, Pmode))
		    addr = force_reg (Pmode, addr);
		  temp = pdp10_expand_addbp3 (TREE_TYPE (to), temp, addr,
					      offset_rtx);

		  if (mode1 == VOIDmode)
		    {
		      if (bitsize <= 9)
			mode1 = QImode;
		      else if (bitsize <= 18)
			mode1 = HImode;
		      else if (bitsize <= 36)
			mode1 = SImode;
		    }
		  to_rtx = change_address (to_rtx, mode1, temp);
		}
	    }
	  else
	    to_rtx = offset_address (to_rtx, offset_rtx,
				     highest_pow2_factor (offset));
	}

      if (GET_CODE (to_rtx) == MEM)
	{
	  tree old_expr = MEM_EXPR (to_rtx);

	  /* If the field is at offset zero, we could have been given the
	     DECL_RTX of the parent struct.  Don't munge it.  */
	  to_rtx = shallow_copy_rtx (to_rtx);

	  set_mem_attributes (to_rtx, to, 0);

	  /* If we changed MEM_EXPR, that means we're now referencing
	     the COMPONENT_REF, which means that MEM_OFFSET must be
	     relative to that field.  But we've not yet reflected BITPOS
	     in TO_RTX.  This will be done in store_field.  Adjust for
	     that by biasing MEM_OFFSET by -bitpos.  */
	  if (MEM_EXPR (to_rtx) != old_expr && MEM_OFFSET (to_rtx)
	      && (bitpos / BITS_PER_UNIT) != 0)
	    set_mem_offset (to_rtx, GEN_INT (INTVAL (MEM_OFFSET (to_rtx))
					     - (bitpos / BITS_PER_UNIT)));
	}

      /* Deal with volatile and readonly fields.  The former is only done
	 for MEM.  Also set MEM_KEEP_ALIAS_SET_P if needed.  */
      if (volatilep && GET_CODE (to_rtx) == MEM)
	{
	  if (to_rtx == orig_to_rtx)
	    to_rtx = copy_rtx (to_rtx);
	  MEM_VOLATILE_P (to_rtx) = 1;
	}

      if (TREE_CODE (to) == COMPONENT_REF
	  && TREE_READONLY (TREE_OPERAND (to, 1)))
	{
	  if (to_rtx == orig_to_rtx)
	    to_rtx = copy_rtx (to_rtx);
	  RTX_UNCHANGING_P (to_rtx) = 1;
	}

      if (GET_CODE (to_rtx) == MEM && ! can_address_p (to))
	{
	  if (to_rtx == orig_to_rtx)
	    to_rtx = copy_rtx (to_rtx);
	  MEM_KEEP_ALIAS_SET_P (to_rtx) = 1;
	}

      {
	HOST_WIDE_INT bitpos1 = bitpos;
	rtx word = single_component_in_word_p (to, to_rtx, &bitpos1);
	if (word && bitsize < BITS_PER_WORD
#if REAL_BITS_PER_UNIT == 36
	    /* PDP-10 bit-fields can share a 36-bit word even when the generic
	       byte-based overlap test above reports this component as isolated.
	       A whole-word store would then clobber the neighbouring field.  */
	    && ! DECL_BIT_FIELD (TREE_OPERAND (to, 1))
	    /* PDP-10: single_component_in_word_p returns the containing
	       36-bit word and leaves BITPOS1 as the field position within
	       that word.  The direct-store shortcut below shifts the value
	       into place and writes the whole word; it is only valid when
	       the component fits entirely in that word.  For a cross-word
	       subword field such as short16 starting at bit 32, the old
	       shortcut computed a negative shift count and later collapsed
	       to SETZM, clobbering adjacent fields.  Let store_field/expmed
	       use proper bit-field splitting instead.  */
	    && bitpos1 + bitsize <= BITS_PER_WORD
#endif
	    && TREE_CODE (TREE_TYPE (from)) == INTEGER_TYPE)
	  {
	    tree amount = build_int_2 (BITS_PER_WORD - bitsize - bitpos1, 0);
	    rtx from_rtx, temp;

	    from_rtx = expand_expr (from, NULL_RTX, SImode, 0);
	    temp = expand_shift (LSHIFT_EXPR, SImode, from_rtx, amount,
				 NULL_RTX, 1);
	    emit_move_insn (word, temp);
	    if (want_value)
	      {
		/* The caller wants an rtx for the value.  If
		   possible, avoid refetching from the bitfield
		   itself.  */
		if (GET_CODE (to_rtx) != MEM || ! MEM_VOLATILE_P (to_rtx))
		  {
		    tree count;

		    if (unsignedp)
		      {
			rtx mask
			  = GEN_INT (trunc_int_for_mode
				     (((HOST_WIDE_INT) 1 << bitsize) - 1,
				      SImode));
			result = expand_and (SImode, from_rtx, mask, NULL_RTX);
		      }
		    else
		      {
			count = build_int_2 (BITS_PER_WORD - bitsize, 0);
			temp = expand_shift (LSHIFT_EXPR, SImode, from_rtx,
					     count, 0, 0);
			result = expand_shift (RSHIFT_EXPR, SImode, temp,
					       count, 0, 0);
		      }
		    if (mode1 != VOIDmode)
		      result = convert_to_mode (mode1, result, unsignedp);
		  }
		else
		  result = extract_bit_field (orig_to_rtx, bitsize, bitpos1,
					      unsignedp, NULL_RTX,
					      mode1 != VOIDmode ? mode1 : SImode,
					      VOIDmode,
					      int_size_in_bytes
					      (TREE_TYPE (tem)));
	      }
	    else
	      result = NULL_RTX;
	  }
	else
	  result = store_field (to_rtx, bitsize, bitpos, mode1, from,
				(want_value
				 /* Spurious cast for HPUX compiler.  */
				 ? ((enum machine_mode)
				    TYPE_MODE (TREE_TYPE (to)))
				 : VOIDmode),
				unsignedp, TREE_TYPE (tem),
				get_alias_set (to));
      }

      preserve_temp_slots (result);
      free_temp_slots ();
      pop_temp_slots ();

      /* If the value is meaningful, convert RESULT to the proper mode.
	 Otherwise, return nothing.  */
      return (want_value ? convert_modes (TYPE_MODE (TREE_TYPE (to)),
					  TYPE_MODE (TREE_TYPE (from)),
					  result,
					  TREE_UNSIGNED (TREE_TYPE (to)))
	      : NULL_RTX);
    }

  /* If the rhs is a function call and its value is not an aggregate,
     call the function before we start to compute the lhs.
     This is needed for correct code for cases such as
     val = setjmp (buf) on machines where reference to val
     requires loading up part of an address in a separate insn.

     Don't do this if TO is a VAR_DECL or PARM_DECL whose DECL_RTL is REG
     since it might be a promoted variable where the zero- or sign- extension
     needs to be done.  Handling this in the normal way is safe because no
     computation is done before the call.  */
  if (TREE_CODE (from) == CALL_EXPR && ! aggregate_value_p (from)
      && TREE_CODE (TYPE_SIZE (TREE_TYPE (from))) == INTEGER_CST
      && ! ((TREE_CODE (to) == VAR_DECL || TREE_CODE (to) == PARM_DECL)
	    && GET_CODE (DECL_RTL (to)) == REG))
    {
      rtx value;

      push_temp_slots ();
      value = expand_expr (from, NULL_RTX, VOIDmode, 0);
      if (to_rtx == 0)
	to_rtx = expand_expr (to, NULL_RTX, VOIDmode, EXPAND_WRITE);

      /* Handle calls that return values in multiple non-contiguous locations.
	 The Irix 6 ABI has examples of this.  */
      if (GET_CODE (to_rtx) == PARALLEL)
	emit_group_load (to_rtx, value, int_size_in_bytes (TREE_TYPE (from)));
      else if (GET_MODE (to_rtx) == BLKmode)
	emit_block_move (to_rtx, value, expr_size (from));
      else
	{
#ifdef POINTERS_EXTEND_UNSIGNED
	  if (POINTER_TYPE_P (TREE_TYPE (to))
	      && GET_MODE (to_rtx) != GET_MODE (value))
	    value = convert_memory_address (GET_MODE (to_rtx), value);
#endif
	  emit_move_insn (to_rtx, value);
	}
      preserve_temp_slots (to_rtx);
      free_temp_slots ();
      pop_temp_slots ();
      return want_value ? to_rtx : NULL_RTX;
    }

  /* Ordinary treatment.  Expand TO to get a REG or MEM rtx.
     Don't re-expand if it was expanded already (in COMPONENT_REF case).  */

  if (to_rtx == 0)
    to_rtx = expand_expr (to, NULL_RTX, VOIDmode, EXPAND_WRITE);

  /* Don't move directly into a return register.  */
  if (TREE_CODE (to) == RESULT_DECL
      && (GET_CODE (to_rtx) == REG || GET_CODE (to_rtx) == PARALLEL))
    {
      rtx temp;

      push_temp_slots ();
      temp = expand_expr (from, 0, GET_MODE (to_rtx), 0);

      if (GET_CODE (to_rtx) == PARALLEL)
	emit_group_load (to_rtx, temp, int_size_in_bytes (TREE_TYPE (from)));
      else
	emit_move_insn (to_rtx, temp);

      preserve_temp_slots (to_rtx);
      free_temp_slots ();
      pop_temp_slots ();
      return want_value ? to_rtx : NULL_RTX;
    }

  /* In case we are returning the contents of an object which overlaps
     the place the value is being stored, use a safe function when copying
     a value through a pointer into a structure value return block.  */
  if (TREE_CODE (to) == RESULT_DECL && TREE_CODE (from) == INDIRECT_REF
      && current_function_returns_struct
      && !current_function_returns_pcc_struct)
    {
      rtx from_rtx, size;
      rtx from_addr, to_addr;

      push_temp_slots ();
      size = expr_size (from);
      from_rtx = expand_expr (from, NULL_RTX, VOIDmode, 0);

      to_addr = XEXP (to_rtx, 0);
      from_addr = XEXP (from_rtx, 0);

#if REAL_BITS_PER_UNIT == 36
      /* Whole-word PDP-10 structure returns can be moved safely without a
         hosted memmove.  The target expander selects forward BLT or a
         backward word loop according to the run-time overlap direction.  */
      if (pdp10_bytesize (TREE_TYPE (to)) == BITS_PER_WORD
          && pdp10_bytesize (TREE_TYPE (from)) == BITS_PER_WORD
          && pdp10_expand_memmove_words (to_addr, from_addr, size))
        {
          preserve_temp_slots (to_rtx);
          free_temp_slots ();
          pop_temp_slots ();
          return want_value ? to_rtx : NULL_RTX;
        }
#endif

      /* PDP-10: convert pointer if necessary.  */
      if (pdp10_bytesize (TREE_TYPE (to)) != BITS_PER_UNIT)
	to_addr = pdp10_convert_ptr (NULL_TREE, to_addr, NULL_RTX,
				     pdp10_bytesize (TREE_TYPE (to)),
				     BITS_PER_UNIT, 1);

      /* PDP-10: convert pointer if necessary.  */
      if (pdp10_bytesize (TREE_TYPE (from)) != BITS_PER_UNIT)
	from_addr = pdp10_convert_ptr (NULL_TREE, from_addr, NULL_RTX,
				       pdp10_bytesize (TREE_TYPE (from)),
				       BITS_PER_UNIT, 1);

#ifdef TARGET_MEM_FUNCTIONS
      emit_library_call (memmove_libfunc, LCT_NORMAL,
			 VOIDmode, 3, to_addr, Pmode, from_addr, Pmode,
			 convert_to_mode (TYPE_MODE (sizetype),
					  size, TREE_UNSIGNED (sizetype)),
			 TYPE_MODE (sizetype));
#else
      emit_library_call (bcopy_libfunc, LCT_NORMAL,
			 VOIDmode, 3, from_addr, Pmode, to_addr, Pmode,
			 convert_to_mode (TYPE_MODE (integer_type_node),
					  size, TREE_UNSIGNED (integer_type_node)),
			 TYPE_MODE (integer_type_node));
#endif

      preserve_temp_slots (to_rtx);
      free_temp_slots ();
      pop_temp_slots ();
      return want_value ? to_rtx : NULL_RTX;
    }

  /* Compute FROM and store the value in the rtx we got.  */

  push_temp_slots ();
  result = store_expr (from, to_rtx, want_value);
  preserve_temp_slots (result);
  free_temp_slots ();
  pop_temp_slots ();
  return want_value ? result : NULL_RTX;
}

/* Generate code for computing expression EXP,
   and storing the value into TARGET.
   TARGET may contain a QUEUED rtx.

   If WANT_VALUE is nonzero, return a copy of the value
   not in TARGET, so that we can be sure to use the proper
   value in a containing expression even if TARGET has something
   else stored in it.  If possible, we copy the value through a pseudo
   and return that pseudo.  Or, if the value is constant, we try to
   return the constant.  In some cases, we return a pseudo
   copied *from* TARGET.

   If the mode is BLKmode then we may return TARGET itself.
   It turns out that in BLKmode it doesn't cause a problem.
   because C has no operators that could combine two different
   assignments into the same BLKmode object with different values
   with no sequence point.  Will other languages need this to
   be more thorough?

   If WANT_VALUE is 0, we return NULL, to make sure
   to catch quickly any cases where the caller uses the value
   and fails to set WANT_VALUE.  */

rtx
store_expr (exp, target, want_value)
     tree exp;
     rtx target;
     int want_value;
{
  rtx temp;
  int dont_return_target = 0;
  int dont_store_target = 0;

  if (TREE_CODE (exp) == COMPOUND_EXPR)
    {
      /* Perform first part of compound expression, then assign from second
	 part.  */
      expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode, 0);
      emit_queue ();
      return store_expr (TREE_OPERAND (exp, 1), target, want_value);
    }
  else if (TREE_CODE (exp) == COND_EXPR && GET_MODE (target) == BLKmode)
    {
      /* For conditional expression, get safe form of the target.  Then
	 test the condition, doing the appropriate assignment on either
	 side.  This avoids the creation of unnecessary temporaries.
	 For non-BLKmode, it is more efficient not to do this.  */

      rtx lab1 = gen_label_rtx (), lab2 = gen_label_rtx ();

      emit_queue ();
      target = protect_from_queue (target, 1);

      do_pending_stack_adjust ();
      NO_DEFER_POP;
      jumpifnot (TREE_OPERAND (exp, 0), lab1);
      start_cleanup_deferral ();
      store_expr (TREE_OPERAND (exp, 1), target, 0);
      end_cleanup_deferral ();
      emit_queue ();
      emit_jump_insn (gen_jump (lab2));
      emit_barrier ();
      emit_label (lab1);
      start_cleanup_deferral ();
      store_expr (TREE_OPERAND (exp, 2), target, 0);
      end_cleanup_deferral ();
      emit_queue ();
      emit_label (lab2);
      OK_DEFER_POP;

      return want_value ? target : NULL_RTX;
    }
  else if (queued_subexp_p (target))
    /* If target contains a postincrement, let's not risk
       using it as the place to generate the rhs.  */
    {
      if (GET_MODE (target) != BLKmode && GET_MODE (target) != VOIDmode)
	{
	  /* Expand EXP into a new pseudo.  */
	  temp = gen_reg_rtx (GET_MODE (target));
	  temp = expand_expr (exp, temp, GET_MODE (target), 0);
	}
      else
	temp = expand_expr (exp, NULL_RTX, GET_MODE (target), 0);

      /* If target is volatile, ANSI requires accessing the value
	 *from* the target, if it is accessed.  So make that happen.
	 In no case return the target itself.  */
      if (! MEM_VOLATILE_P (target) && want_value)
	dont_return_target = 1;
    }
  else if (want_value && GET_CODE (target) == MEM && ! MEM_VOLATILE_P (target)
	   && GET_MODE (target) != BLKmode)
    /* If target is in memory and caller wants value in a register instead,
       arrange that.  Pass TARGET as target for expand_expr so that,
       if EXP is another assignment, WANT_VALUE will be nonzero for it.
       We know expand_expr will not use the target in that case.
       Don't do this if TARGET is volatile because we are supposed
       to write it and then read it.  */
    {
      temp = expand_expr (exp, target, GET_MODE (target), 0);
      if (GET_MODE (temp) != BLKmode && GET_MODE (temp) != VOIDmode)
	{
	  /* If TEMP is already in the desired TARGET, only copy it from
	     memory and don't store it there again.  */
	  if (temp == target
	      || (rtx_equal_p (temp, target)
		  && ! side_effects_p (temp) && ! side_effects_p (target)))
	    dont_store_target = 1;
	  temp = copy_to_reg (temp);
	}
      dont_return_target = 1;
    }
  else if (GET_CODE (target) == SUBREG && SUBREG_PROMOTED_VAR_P (target))
    /* If this is an scalar in a register that is stored in a wider mode
       than the declared mode, compute the result into its declared mode
       and then convert to the wider mode.  Our value is the computed
       expression.  */
    {
      rtx inner_target = 0;

      /* If we don't want a value, we can do the conversion inside EXP,
	 which will often result in some optimizations.  Do the conversion
	 in two steps: first change the signedness, if needed, then
	 the extend.  But don't do this if the type of EXP is a subtype
	 of something else since then the conversion might involve
	 more than just converting modes.  */
      if (! want_value && INTEGRAL_TYPE_P (TREE_TYPE (exp))
	  && TREE_TYPE (TREE_TYPE (exp)) == 0)
	{
	  if (TREE_UNSIGNED (TREE_TYPE (exp))
	      != SUBREG_PROMOTED_UNSIGNED_P (target))
	    exp = convert
	      ((*lang_hooks.types.signed_or_unsigned_type)
	       (SUBREG_PROMOTED_UNSIGNED_P (target), TREE_TYPE (exp)), exp);

	  exp = convert ((*lang_hooks.types.type_for_mode)
			 (GET_MODE (SUBREG_REG (target)),
			  SUBREG_PROMOTED_UNSIGNED_P (target)),
			 exp);

	  inner_target = SUBREG_REG (target);
	}

      temp = expand_expr (exp, inner_target, VOIDmode, 0);

      /* If TEMP is a volatile MEM and we want a result value, make
	 the access now so it gets done only once.  Likewise if
	 it contains TARGET.  */
      if (GET_CODE (temp) == MEM && want_value
	  && (MEM_VOLATILE_P (temp)
	      || reg_mentioned_p (SUBREG_REG (target), XEXP (temp, 0))))
	temp = copy_to_reg (temp);

      /* If TEMP is a VOIDmode constant, use convert_modes to make
	 sure that we properly convert it.  */
      if (CONSTANT_P (temp) && GET_MODE (temp) == VOIDmode)
	{
	  temp = convert_modes (GET_MODE (target), TYPE_MODE (TREE_TYPE (exp)),
				temp, SUBREG_PROMOTED_UNSIGNED_P (target));
	  temp = convert_modes (GET_MODE (SUBREG_REG (target)),
			        GET_MODE (target), temp,
			        SUBREG_PROMOTED_UNSIGNED_P (target));
	}

      convert_move (SUBREG_REG (target), temp,
		    SUBREG_PROMOTED_UNSIGNED_P (target));

      /* If we promoted a constant, change the mode back down to match
	 target.  Otherwise, the caller might get confused by a result whose
	 mode is larger than expected.  */

      if (want_value && GET_MODE (temp) != GET_MODE (target))
	{
	  if (GET_MODE (temp) != VOIDmode)
	    {
	      temp = gen_lowpart_SUBREG (GET_MODE (target), temp);
	      SUBREG_PROMOTED_VAR_P (temp) = 1;
	      SUBREG_PROMOTED_UNSIGNED_SET (temp, 
		SUBREG_PROMOTED_UNSIGNED_P (target));
	    }
	  else
	    temp = convert_modes (GET_MODE (target),
				  GET_MODE (SUBREG_REG (target)),
				  temp, SUBREG_PROMOTED_UNSIGNED_P (target));
	}

      return want_value ? temp : NULL_RTX;
    }
  else
    {
      temp = expand_expr (exp, target, GET_MODE (target), 0);
      /* Return TARGET if it's a specified hardware register.
	 If TARGET is a volatile mem ref, either return TARGET
	 or return a reg copied *from* TARGET; ANSI requires this.

	 Otherwise, if TEMP is not TARGET, return TEMP
	 if it is constant (for efficiency),
	 or if we really want the correct value.  */
      if (!(target && GET_CODE (target) == REG
	    && REGNO (target) < FIRST_PSEUDO_REGISTER)
	  && !(GET_CODE (target) == MEM && MEM_VOLATILE_P (target))
	  && ! rtx_equal_p (temp, target)
	  && (CONSTANT_P (temp) || want_value))
	dont_return_target = 1;
    }

  /* If TEMP is a VOIDmode constant and the mode of the type of EXP is not
     the same as that of TARGET, adjust the constant.  This is needed, for
     example, in case it is a CONST_DOUBLE and we want only a word-sized
     value.  */
  if (CONSTANT_P (temp) && GET_MODE (temp) == VOIDmode
      && TREE_CODE (exp) != ERROR_MARK
      && GET_MODE (target) != TYPE_MODE (TREE_TYPE (exp)))
    temp = convert_modes (GET_MODE (target), TYPE_MODE (TREE_TYPE (exp)),
			  temp, TREE_UNSIGNED (TREE_TYPE (exp)));

  /* If value was not generated in the target, store it there.
     Convert the value to TARGET's type first if necessary.
     If TEMP and TARGET compare equal according to rtx_equal_p, but
     one or both of them are volatile memory refs, we have to distinguish
     two cases:
     - expand_expr has used TARGET.  In this case, we must not generate
       another copy.  This can be detected by TARGET being equal according
       to == .
     - expand_expr has not used TARGET - that means that the source just
       happens to have the same RTX form.  Since temp will have been created
       by expand_expr, it will compare unequal according to == .
       We must generate a copy in this case, to reach the correct number
       of volatile memory references.  */

  if ((! rtx_equal_p (temp, target)
       || (temp != target && (side_effects_p (temp)
			      || side_effects_p (target))))
      && TREE_CODE (exp) != ERROR_MARK
      && ! dont_store_target
	 /* If store_expr stores a DECL whose DECL_RTL(exp) == TARGET,
	    but TARGET is not valid memory reference, TEMP will differ
	    from TARGET although it is really the same location.  */
      && (TREE_CODE_CLASS (TREE_CODE (exp)) != 'd'
	  || target != DECL_RTL_IF_SET (exp)))
    {
      target = protect_from_queue (target, 1);
      if (GET_MODE (temp) != GET_MODE (target)
	  && GET_MODE (temp) != VOIDmode)
	{
	  int unsignedp = TREE_UNSIGNED (TREE_TYPE (exp));
	  if (dont_return_target)
	    {
	      /* In this case, we will return TEMP,
		 so make sure it has the proper mode.
		 But don't forget to store the value into TARGET.  */
	      temp = convert_to_mode (GET_MODE (target), temp, unsignedp);
	      emit_move_insn (target, temp);
	    }
	  else
	    convert_move (target, temp, unsignedp);
	}

      else if (GET_MODE (temp) == BLKmode && TREE_CODE (exp) == STRING_CST)
	{
	  /* Handle copying a string constant into an array.  The string
	     constant may be shorter than the array.  So copy just the string's
	     actual length, and clear the rest.  First get the size of the data
	     type of the string, which is actually the size of the target.  */
          rtx size = expr_size (exp);

#ifdef __PDP10_H__
          /* The wide constant pool object has the destination array's
             exact extent, including omitted zero elements.  Copy it
             as whole words; TREE_STRING_LENGTH counts host octets. */
          if (PDP10_STRING_WIDE_P (exp))
            emit_block_move (target, temp, size);
          else
#endif
          if (GET_CODE (size) == CONST_INT
              && INTVAL (size) < TREE_STRING_LENGTH (exp))
	    emit_block_move (target, temp, size);
	  else
	    {
	      /* Compute the size of the data to copy from the string.  */
	      tree copy_size
		= size_binop (MIN_EXPR,
			      make_tree (sizetype, size),
			      size_int (TREE_STRING_LENGTH (exp)));
	      rtx copy_size_rtx = expand_expr (copy_size, NULL_RTX,
					       VOIDmode, 0);
	      rtx label = 0;

	      /* Copy that much.  */
	      copy_size_rtx = convert_to_mode (ptr_mode, copy_size_rtx, 0);
	      emit_block_move (target, temp, copy_size_rtx);

	      /* Figure out how much is left in TARGET that we have to clear.
		 Do all calculations in ptr_mode.  */
	      if (GET_CODE (copy_size_rtx) == CONST_INT)
		{
		  size = plus_constant (size, -INTVAL (copy_size_rtx));
		  target = adjust_address (target, BLKmode,
					   INTVAL (copy_size_rtx));
		}
	      else
		{
		  size = expand_binop (TYPE_MODE (sizetype), sub_optab, size,
				       copy_size_rtx, NULL_RTX, 0,
				       OPTAB_LIB_WIDEN);

#ifdef POINTERS_EXTEND_UNSIGNED
		  if (GET_MODE (copy_size_rtx) != Pmode)
		    copy_size_rtx = convert_memory_address (Pmode,
							    copy_size_rtx);
#endif

		  target = offset_address (target, copy_size_rtx,
					   highest_pow2_factor (copy_size));
		  label = gen_label_rtx ();
		  emit_cmp_and_jump_insns (size, const0_rtx, LT, NULL_RTX,
					   GET_MODE (size), 0, label);
		}

	      if (size != const0_rtx)
		clear_storage (target, size);

	      if (label)
		emit_label (label);
	    }
	}
      /* Handle calls that return values in multiple non-contiguous locations.
	 The Irix 6 ABI has examples of this.  */
      else if (GET_CODE (target) == PARALLEL)
	emit_group_load (target, temp, int_size_in_bytes (TREE_TYPE (exp)));
      else if (GET_MODE (temp) == BLKmode)
	emit_block_move (target, temp, expr_size (exp));
      else
	emit_move_insn (target, temp);
    }

  /* If we don't want a value, return NULL_RTX.  */
  if (! want_value)
    return NULL_RTX;

  /* If we are supposed to return TEMP, do so as long as it isn't a MEM.
     ??? The latter test doesn't seem to make sense.  */
  else if (dont_return_target && GET_CODE (temp) != MEM)
    return temp;

  /* Return TARGET itself if it is a hard register.  */
  else if (want_value && GET_MODE (target) != BLKmode
	   && ! (GET_CODE (target) == REG
		 && REGNO (target) < FIRST_PSEUDO_REGISTER))
    return copy_to_reg (target);

  else
    return target;
}

/* Return 1 if EXP just contains zeros.  */

static int
is_zeros_p (exp)
     tree exp;
{
  tree elt;

  switch (TREE_CODE (exp))
    {
    case CONVERT_EXPR:
    case NOP_EXPR:
    case NON_LVALUE_EXPR:
    case VIEW_CONVERT_EXPR:
      return is_zeros_p (TREE_OPERAND (exp, 0));

    case INTEGER_CST:
      return integer_zerop (exp);

    case COMPLEX_CST:
      return
	is_zeros_p (TREE_REALPART (exp)) && is_zeros_p (TREE_IMAGPART (exp));

    case REAL_CST:
      return REAL_VALUES_IDENTICAL (TREE_REAL_CST (exp), dconst0);

    case VECTOR_CST:
      for (elt = TREE_VECTOR_CST_ELTS (exp); elt;
	   elt = TREE_CHAIN (elt))
	if (!is_zeros_p (TREE_VALUE (elt)))
	  return 0;

      return 1;

    case CONSTRUCTOR:
      if (TREE_TYPE (exp) && TREE_CODE (TREE_TYPE (exp)) == SET_TYPE)
	return CONSTRUCTOR_ELTS (exp) == NULL_TREE;
      for (elt = CONSTRUCTOR_ELTS (exp); elt; elt = TREE_CHAIN (elt))
	if (! is_zeros_p (TREE_VALUE (elt)))
	  return 0;

      return 1;

    default:
      return 0;
    }
}

/* Return 1 if EXP contains mostly (3/4)  zeros.  */

static int
mostly_zeros_p (exp)
     tree exp;
{
  if (TREE_CODE (exp) == CONSTRUCTOR)
    {
      int elts = 0, zeros = 0;
      tree elt = CONSTRUCTOR_ELTS (exp);
      if (TREE_TYPE (exp) && TREE_CODE (TREE_TYPE (exp)) == SET_TYPE)
	{
	  /* If there are no ranges of true bits, it is all zero.  */
	  return elt == NULL_TREE;
	}
      for (; elt; elt = TREE_CHAIN (elt))
	{
	  /* We do not handle the case where the index is a RANGE_EXPR,
	     so the statistic will be somewhat inaccurate.
	     We do make a more accurate count in store_constructor itself,
	     so since this function is only used for nested array elements,
	     this should be close enough.  */
	  if (mostly_zeros_p (TREE_VALUE (elt)))
	    zeros++;
	  elts++;
	}

      return 4 * zeros >= 3 * elts;
    }

  return is_zeros_p (exp);
}

/* Clear only the physical bits owned by an embedded constructor.  A
   partial first or last word can contain a live neighboring field.  Use
   ordinary block clearing for the aligned interior, without a temporary. */
static void
pdp10_clear_constructor_bits (target, pos, bits)
     rtx target;
     HOST_WIDE_INT pos, bits;
{
  HOST_WIDE_INT n;
  target = pdp10_aggregate_word_mem (target);
  if (pos % BITS_PER_WORD)
    {
      n = MIN (bits, BITS_PER_WORD - pos % BITS_PER_WORD);
      if (n)
        pdp10_packed_scalar_store (target, pos, n, const0_rtx);
      pos += n;
      bits -= n;
    }
  n = bits / BITS_PER_WORD;
  if (n)
    {
      rtx block = adjust_address (target, BLKmode, pos / BITS_PER_WORD);
      clear_storage (block, GEN_INT (n * UNITS_PER_WORD));
      pos += n * BITS_PER_WORD;
      bits -= n * BITS_PER_WORD;
    }
  if (bits)
    pdp10_packed_scalar_store (target, pos, bits, const0_rtx);
}

/* Helper function for store_constructor.
   TARGET, BITSIZE, BITPOS, MODE, EXP are as for store_field.
   TYPE is the type of the CONSTRUCTOR, not the element type.
   CLEARED is as for store_constructor.
   ALIAS_SET is the alias set to use for any stores.

   This provides a recursive shortcut back to store_constructor when it isn't
   necessary to go through store_field.  This is so that we can pass through
   the cleared field to let store_constructor know that we may not have to
   clear a substructure if the outer structure has already been cleared.  */

static void
store_constructor_field (target, bitsize, bitpos, mode, exp, type, cleared,
			 alias_set, physical)
     rtx target;
     unsigned HOST_WIDE_INT bitsize;
     HOST_WIDE_INT bitpos;
     enum machine_mode mode;
     tree exp, type;
     int cleared;
     int alias_set, physical;
{
  if (TREE_CODE (exp) == CONSTRUCTOR && GET_CODE (target) == MEM
      && (bitpos % BITS_PER_WORD || bitsize % BITS_PER_WORD)
      && (HOST_WIDE_INT) bitsize > 0)
    {
      /* Do not discard the intra-word origin of a nested aggregate or
         round its clear to a whole word.  All descendant coordinates
         remain relative to this containing memory object. */
      store_constructor_at (exp, target, cleared, bitsize / BITS_PER_UNIT,
                            bitpos, bitsize);
      return;
    }
  if (physical && GET_CODE (target) == MEM && bitpos % BITS_PER_WORD
      && (HOST_WIDE_INT) bitsize > 0
      && TREE_CODE (exp) != CONSTRUCTOR)
    {
      tree ft = TREE_TYPE (exp);
      if (bitsize <= BITS_PER_WORD
          && (INTEGRAL_TYPE_P (ft) || POINTER_TYPE_P (ft)))
        {
          rtx value = expand_expr (exp, NULL_RTX, VOIDmode, EXPAND_NORMAL);
          value = convert_modes (SImode, TYPE_MODE (ft), value,
                                 TREE_UNSIGNED (ft));
          pdp10_packed_scalar_store (pdp10_aggregate_word_mem (target),
                                     bitpos, bitsize, value);
          return;
        }
      if (bitsize == 2 * BITS_PER_WORD
          && (TYPE_MODE (ft) == DFmode || TYPE_MODE (ft) == SCmode
              || (!TARGET_EXTENDED && TYPE_MODE (ft) == DImode)))
        {
          rtx value = expand_expr (exp, NULL_RTX, VOIDmode, EXPAND_NORMAL);
          pdp10_packed_pair_access (pdp10_aggregate_word_mem (target),
                                    bitpos, NULL_RTX, value, TYPE_MODE (ft));
          return;
        }
      if (TYPE_MODE (ft) == DImode
          && bitsize > BITS_PER_WORD && bitsize < 2 * BITS_PER_WORD)
        {
          rtx value = expand_expr (exp, NULL_RTX, VOIDmode, EXPAND_NORMAL);
          pdp10_packed_wide_field_access (pdp10_aggregate_word_mem (target),
                                          bitpos, NULL_RTX, bitsize,
                                          TREE_UNSIGNED (ft), value);
          return;
        }
      /* Preserve raw bits for other unaligned leaves.  In particular a
         BLKmode value is a physical aggregate, not a wide integer. */
      store_bit_field (target, bitsize, bitpos, mode,
                       expand_expr (exp, NULL_RTX, VOIDmode, EXPAND_NORMAL),
                       -1);
      return;
    }
  if (TREE_CODE (exp) == CONSTRUCTOR
      && bitpos % REAL_BITS_PER_UNIT == 0
      /* If we have a non-zero bitpos for a register target, then we just
	 let store_field do the bitfield handling.  This is unlikely to
	 generate unnecessary clear instructions anyways.  */
      && (bitpos == 0 || GET_CODE (target) == MEM))
    {
      if (GET_CODE (target) == MEM)
	target
	  = adjust_address (target,
			    GET_MODE (target) == BLKmode
			    || 0 != (bitpos
				     % GET_MODE_ALIGNMENT (GET_MODE (target)))
			    ? BLKmode : VOIDmode, bitpos / REAL_BITS_PER_UNIT);


      /* Update the alias set, if required.  */
      if (GET_CODE (target) == MEM && ! MEM_KEEP_ALIAS_SET_P (target)
	  && MEM_ALIAS_SET (target) != 0)
	{
	  target = copy_rtx (target);
	  set_mem_alias_set (target, alias_set);
	}

      store_constructor (exp, target, cleared, bitsize / BITS_PER_UNIT);
    }
  else
    store_field (target, bitsize, bitpos, mode, exp, VOIDmode, 0, type,
		 alias_set);
}

/* Only identical saved expressions or equal constants may be reused
   across consecutive array elements.  Front-end narrowing conversions
   can wrap the shared SAVE_EXPR in separate tree nodes. */
static int
pdp10_constructor_conversion_p (value)
     tree value;
{
  return TREE_CODE (value) == NOP_EXPR || TREE_CODE (value) == CONVERT_EXPR
    || TREE_CODE (value) == NON_LVALUE_EXPR;
}

static int
pdp10_constructor_same_value (a, b)
     tree a, b;
{
  while (TREE_CODE (a) == TREE_CODE (b) && TREE_TYPE (a) == TREE_TYPE (b)
         && pdp10_constructor_conversion_p (a))
    {
      a = TREE_OPERAND (a, 0);
      b = TREE_OPERAND (b, 0);
    }
  if (TREE_TYPE (a) != TREE_TYPE (b))
    return 0;
  if (a == b && (TREE_CODE (a) == SAVE_EXPR || TREE_CONSTANT (a)))
    return 1;
  return TREE_CODE (a) == INTEGER_CST && TREE_CODE (b) == INTEGER_CST
    && tree_int_cst_equal (a, b);
}

/* A constant range embedded at a nonword bit origin repeats its
   selector after at most one word's worth of element positions.
   Emit one bounded group of stores in a loop, rather than expanding
   the entire range or treating its displacement as a word count. */
static void
pdp10_store_constructor_range (target, pos, stride, count, bitsize, mode,
                               value, type, cleared, alias_set)
     rtx target;
     HOST_WIDE_INT pos, stride, count, bitsize;
     enum machine_mode mode;
     tree value, type;
     int cleared, alias_set;
{
  HOST_WIDE_INT a = BITS_PER_WORD, b = stride % BITS_PER_WORD;
  HOST_WIDE_INT period, groups, tail, i;
  rtx addr, mem, counter = NULL_RTX, loop = NULL_RTX;

  while (b)
    {
      HOST_WIDE_INT r = a % b;
      a = b;
      b = r;
    }
  period = BITS_PER_WORD / a;
  groups = count / period;
  tail = count % period;
  target = pdp10_aggregate_word_mem (target);
  addr = copy_to_mode_reg (Pmode, plus_constant (XEXP (target, 0),
                                                  pos / BITS_PER_WORD));
  pos %= BITS_PER_WORD;
  mem = gen_rtx_MEM (BLKmode, addr);
  MEM_VOLATILE_P (mem) = MEM_VOLATILE_P (target);
  set_mem_align (mem, BITS_PER_WORD);

  /* The C front end gives every element of a range the same saved
     value. Materialize it before entering the emitted loop. */
  if (!TREE_CONSTANT (value))
    {
      tree vt = TREE_TYPE (value);
      rtx v = expand_expr (value, NULL_RTX, VOIDmode, EXPAND_NORMAL);
      if (TYPE_MODE (vt) != BLKmode)
        v = force_reg (TYPE_MODE (vt), v);
      value = make_tree (vt, v);
      emit_queue ();
    }
  if (groups > 1)
    {
      counter = copy_to_mode_reg (SImode, GEN_INT (groups));
      loop = gen_label_rtx ();
      emit_label (loop);
    }
  if (groups)
    {
      for (i = 0; i < period; ++i)
        store_constructor_field (mem, bitsize, pos + i * stride, mode,
                                 value, type, cleared, alias_set, 1);
      if (groups > 1 || tail)
        emit_insn (gen_addsi3 (addr, addr,
                              GEN_INT (period * stride / BITS_PER_WORD)));
      if (groups > 1)
        {
          emit_insn (gen_subsi3 (counter, counter, const1_rtx));
          emit_cmp_and_jump_insns (counter, const0_rtx, NE, NULL_RTX,
                                   SImode, 0, loop);
        }
    }
  for (i = 0; i < tail; ++i)
    store_constructor_field (mem, bitsize, pos + i * stride, mode,
                             value, type, cleared, alias_set, 1);
}

/* Store the value of constructor EXP into the rtx TARGET.
   TARGET is either a REG or a MEM; we know it cannot conflict, since
   safe_from_p has been called.
   CLEARED is true if TARGET is known to have been zero'd.
   SIZE is the number of bytes of TARGET we are allowed to modify: this
   may not be the same as the size of EXP if we are assigning to a field
   which has been packed to exclude padding bits.  */

static void
store_constructor (exp, target, cleared, size)
     tree exp;
     rtx target;
     int cleared;
     HOST_WIDE_INT size;
{
  store_constructor_at (exp, target, cleared, size, 0, 0);
}

/* ORIGIN and EXTENT describe a partial physical subobject in TARGET.
   Zero EXTENT selects the usual independently addressable object path. */
static void
store_constructor_at (exp, target, cleared, size, origin, extent)
     tree exp;
     rtx target;
     int cleared;
     HOST_WIDE_INT size, origin, extent;
{
  tree type = TREE_TYPE (exp);
#ifdef WORD_REGISTER_OPERATIONS
  HOST_WIDE_INT exp_size = int_size_in_bytes (type);
#endif

  if (TREE_CODE (type) == RECORD_TYPE || TREE_CODE (type) == UNION_TYPE
      || TREE_CODE (type) == QUAL_UNION_TYPE)
    {
      tree elt;

      /* We either clear the aggregate or indicate the value is dead.  */
      if ((TREE_CODE (type) == UNION_TYPE
	   || TREE_CODE (type) == QUAL_UNION_TYPE)
	  && ! cleared
	  && ! CONSTRUCTOR_ELTS (exp))
	/* If the constructor is empty, clear the union.  */
	{
          if (extent)
            pdp10_clear_constructor_bits (target, origin, extent);
          else
	    clear_storage (target, expr_size (exp));
	  cleared = 1;
	}

      /* If we are building a static constructor into a register,
	 set the initial value as zero so we can fold the value into
	 a constant.  But if more than one register is involved,
	 this probably loses.  */
      else if (! cleared && GET_CODE (target) == REG && TREE_STATIC (exp)
	       && GET_MODE_SIZE (GET_MODE (target)) <= UNITS_PER_WORD)
	{
	  emit_move_insn (target, CONST0_RTX (GET_MODE (target)));
	  cleared = 1;
	}

      /* If the constructor has fewer fields than the structure
	 or if we are initializing the structure to mostly zeros,
	 clear the whole structure first.  Don't do this if TARGET is a
	 register whose mode size isn't equal to SIZE since clear_storage
	 can't handle this case.  */
      else if (! cleared && (size > 0 || extent > 0)
	       && ((list_length (CONSTRUCTOR_ELTS (exp))
		    != fields_length (type))
		   || mostly_zeros_p (exp))
	       && (GET_CODE (target) != REG
		   || ((HOST_WIDE_INT) GET_MODE_SIZE (GET_MODE (target))
		       == size)))
	{
          if (extent)
            pdp10_clear_constructor_bits (target, origin, extent);
          else
	    clear_storage (target, GEN_INT (size));
	  cleared = 1;
	}

      if (! cleared && !extent)
	emit_insn (gen_rtx_CLOBBER (VOIDmode, target));

      /* Store each element of the constructor into
	 the corresponding field of TARGET.  */

      for (elt = CONSTRUCTOR_ELTS (exp); elt; elt = TREE_CHAIN (elt))
	{
	  tree field = TREE_PURPOSE (elt);
	  tree value = TREE_VALUE (elt);
	  enum machine_mode mode;
	  HOST_WIDE_INT bitsize;
	  HOST_WIDE_INT bitpos = 0;
	  int unsignedp;
	  tree offset;
	  rtx to_rtx = target;

	  /* Just ignore missing fields.
	     We cleared the whole structure, above,
	     if any fields are missing.  */
	  if (field == 0)
	    continue;

	  if (cleared && is_zeros_p (value))
	    continue;

	  if (host_integerp (DECL_SIZE (field), 1))
	    bitsize = tree_low_cst (DECL_SIZE (field), 1);
	  else
	    bitsize = -1;

	  unsignedp = TREE_UNSIGNED (field);
	  mode = DECL_MODE (field);
	  if (DECL_BIT_FIELD (field))
	    mode = VOIDmode;

	  offset = DECL_FIELD_OFFSET (field);
	  if (host_integerp (offset, 0)
	      && host_integerp (bit_position (field), 0))
	    {
	      bitpos = int_bit_position (field);
	      offset = 0;
	    }
	  else
	    bitpos = tree_low_cst (DECL_FIELD_BIT_OFFSET (field), 0);

	  if (offset)
	    {
	      rtx offset_rtx;

	      if (contains_placeholder_p (offset))
		offset = build (WITH_RECORD_EXPR, sizetype,
				offset, make_tree (TREE_TYPE (exp), target));

	      offset_rtx = expand_expr (offset, NULL_RTX, VOIDmode, 0);
	      if (GET_CODE (to_rtx) != MEM)
		abort ();

#ifdef POINTERS_EXTEND_UNSIGNED
	      if (GET_MODE (offset_rtx) != Pmode)
		offset_rtx = convert_memory_address (Pmode, offset_rtx);
#else
	      if (GET_MODE (offset_rtx) != ptr_mode)
		offset_rtx = convert_to_mode (ptr_mode, offset_rtx, 0);
#endif

	      to_rtx = offset_address (to_rtx, offset_rtx,
				       highest_pow2_factor (offset));
	    }

	  if (TREE_READONLY (field))
	    {
	      if (GET_CODE (to_rtx) == MEM)
		to_rtx = copy_rtx (to_rtx);

	      RTX_UNCHANGING_P (to_rtx) = 1;
	    }

#ifdef WORD_REGISTER_OPERATIONS
	  /* If this initializes a field that is smaller than a word, at the
	     start of a word, try to widen it to a full word.
	     This special case allows us to output C++ member function
	     initializations in a form that the optimizers can understand.  */
	  if (GET_CODE (target) == REG
	      && bitsize < BITS_PER_WORD
	      && bitpos % BITS_PER_WORD == 0
	      && GET_MODE_CLASS (mode) == MODE_INT
	      && TREE_CODE (value) == INTEGER_CST
	      && exp_size >= 0
	      && bitpos + BITS_PER_WORD <= exp_size * BITS_PER_UNIT)
	    {
	      tree type = TREE_TYPE (value);

	      if (TYPE_PRECISION (type) < BITS_PER_WORD)
		{
		  type = (*lang_hooks.types.type_for_size)
		    (BITS_PER_WORD, TREE_UNSIGNED (type));
		  value = convert (type, value);
		}

	      if (BYTES_BIG_ENDIAN)
		value
		  = fold (build (LSHIFT_EXPR, type, value,
				 build_int_2 (BITS_PER_WORD - bitsize, 0)));
	      bitsize = BITS_PER_WORD;
	      mode = word_mode;
	    }
#endif

	  if (GET_CODE (to_rtx) == MEM && !MEM_KEEP_ALIAS_SET_P (to_rtx)
	      && DECL_NONADDRESSABLE_P (field))
	    {
	      to_rtx = copy_rtx (to_rtx);
	      MEM_KEEP_ALIAS_SET_P (to_rtx) = 1;
	    }

	  store_constructor_field (to_rtx, bitsize, bitpos + origin, mode,
				   value, type, cleared,
				   get_alias_set (TREE_TYPE (field)),
                                   extent != 0 || TYPE_PACKED (type));
	}
    }
  else if (TREE_CODE (type) == ARRAY_TYPE
	   || TREE_CODE (type) == VECTOR_TYPE)
    {
      tree elt;
      int i;
      int need_to_clear;
      tree domain = TYPE_DOMAIN (type);
      tree elttype = TREE_TYPE (type);
      int const_bounds_p;
      HOST_WIDE_INT minelt = 0;
      HOST_WIDE_INT maxelt = 0;

      /* Vectors are like arrays, but the domain is stored via an array
	 type indirectly.  */
      if (TREE_CODE (type) == VECTOR_TYPE)
	{
	  /* Note that although TYPE_DEBUG_REPRESENTATION_TYPE uses
	     the same field as TYPE_DOMAIN, we are not guaranteed that
	     it always will.  */
	  domain = TYPE_DEBUG_REPRESENTATION_TYPE (type);
	  domain = TYPE_DOMAIN (TREE_TYPE (TYPE_FIELDS (domain)));
	}

      const_bounds_p = (TYPE_MIN_VALUE (domain)
			&& TYPE_MAX_VALUE (domain)
			&& host_integerp (TYPE_MIN_VALUE (domain), 0)
			&& host_integerp (TYPE_MAX_VALUE (domain), 0));

      /* If we have constant bounds for the range of the type, get them.  */
      if (const_bounds_p)
	{
	  minelt = tree_low_cst (TYPE_MIN_VALUE (domain), 0);
	  maxelt = tree_low_cst (TYPE_MAX_VALUE (domain), 0);
	}

      /* If the constructor has fewer elements than the array,
         clear the whole array first.  Similarly if this is
         static constructor of a non-BLKmode object.  */
      if (cleared || (GET_CODE (target) == REG && TREE_STATIC (exp)))
	need_to_clear = 1;
      else
	{
	  HOST_WIDE_INT count = 0, zero_count = 0;
	  need_to_clear = ! const_bounds_p;

	  /* This loop is a more accurate version of the loop in
	     mostly_zeros_p (it handles RANGE_EXPR in an index).
	     It is also needed to check for missing elements.  */
	  for (elt = CONSTRUCTOR_ELTS (exp);
	       elt != NULL_TREE && ! need_to_clear;
	       elt = TREE_CHAIN (elt))
	    {
	      tree index = TREE_PURPOSE (elt);
	      HOST_WIDE_INT this_node_count;

	      if (index != NULL_TREE && TREE_CODE (index) == RANGE_EXPR)
		{
		  tree lo_index = TREE_OPERAND (index, 0);
		  tree hi_index = TREE_OPERAND (index, 1);

		  if (! host_integerp (lo_index, 1)
		      || ! host_integerp (hi_index, 1))
		    {
		      need_to_clear = 1;
		      break;
		    }

		  this_node_count = (tree_low_cst (hi_index, 1)
				     - tree_low_cst (lo_index, 1) + 1);
		}
	      else
		this_node_count = 1;

	      count += this_node_count;
	      if (mostly_zeros_p (TREE_VALUE (elt)))
		zero_count += this_node_count;
	    }

	  /* Clear the entire array first if there are any missing elements,
	     or if the incidence of zero elements is >= 75%.  */
	  if (! need_to_clear
	      && (count < maxelt - minelt + 1 || 4 * zero_count >= 3 * count))
	    need_to_clear = 1;
	}

      if (need_to_clear && (size > 0 || extent > 0))
	{
	  if (! cleared)
	    {
	      if (REG_P (target))
		emit_move_insn (target,  CONST0_RTX (GET_MODE (target)));
              else if (extent)
                pdp10_clear_constructor_bits (target, origin, extent);
	      else
		clear_storage (target, GEN_INT (size));
	    }
	  cleared = 1;
	}
      else if (REG_P (target))
	/* Inform later passes that the old value is dead.  */
	emit_insn (gen_rtx_CLOBBER (VOIDmode, target));

      /* Store each element of the constructor into
	 the corresponding element of TARGET, determined
	 by counting the elements.  */
      for (elt = CONSTRUCTOR_ELTS (exp), i = 0;
	   elt;
	   elt = TREE_CHAIN (elt), i++)
	{
	  enum machine_mode mode;
	  HOST_WIDE_INT bitsize;
	  HOST_WIDE_INT bitpos;
	  int unsignedp;
	  tree value = TREE_VALUE (elt);
	  tree index = TREE_PURPOSE (elt);
	  rtx xtarget = target;

	  if (cleared && is_zeros_p (value))
	    continue;

	  unsignedp = TREE_UNSIGNED (elttype);
	  mode = TYPE_MODE (elttype);
	  if (mode == BLKmode)
	    bitsize = (host_integerp (TYPE_SIZE (elttype), 1)
		       ? tree_low_cst (TYPE_SIZE (elttype), 1)
		       : -1);
	  else if (extent && host_integerp (TYPE_SIZE (elttype), 1))
            bitsize = tree_low_cst (TYPE_SIZE (elttype), 1);
	  else
	    bitsize = GET_MODE_BITSIZE (mode);

          /* C's initializer parser expands GNU ranges to consecutive
             entries sharing one saved expression.  Recover long runs
             here so physical subobject initialization stays bounded. */
          if (extent && const_bounds_p && index && host_integerp (index, 0)
              && host_integerp (TYPE_SIZE (elttype), 1)
              && pdp10_constructor_same_value (value, value))
            {
              tree last = elt, next;
              HOST_WIDE_INT first = tree_low_cst (index, 0);
              HOST_WIDE_INT stride = tree_low_cst (TYPE_SIZE (elttype), 1);
              HOST_WIDE_INT count = 1;
              for (next = TREE_CHAIN (last); next; next = TREE_CHAIN (last))
                {
                  tree ni = TREE_PURPOSE (next);
                  if (!ni || !host_integerp (ni, 0)
                      || tree_low_cst (ni, 0) != first + count
                      || !pdp10_constructor_same_value (value, TREE_VALUE (next)))
                    break;
                  last = next;
                  ++count;
                }
              if (stride > 0 && count > 2 && count * stride > 40 * 8)
                {
                  pdp10_store_constructor_range (target,
                       origin + (first - minelt) * stride, stride, count,
                       bitsize, mode, value, type, cleared,
                       get_alias_set (elttype));
                  elt = last;
                  i += count - 1;
                  continue;
                }
            }
	  if (index != NULL_TREE && TREE_CODE (index) == RANGE_EXPR)
	    {
	      tree lo_index = TREE_OPERAND (index, 0);
	      tree hi_index = TREE_OPERAND (index, 1);
	      rtx index_r, pos_rtx, hi_r, loop_top, loop_end;
	      struct nesting *loop;
	      HOST_WIDE_INT lo, hi, count;
	      tree position;

              /* A partial subobject cannot use the ordinary dynamic
                 word-addressed range expansion.  Keep its physical
                 bit origin and bound the emitted loop body. */
              if (extent && const_bounds_p
                  && host_integerp (lo_index, 0)
                  && host_integerp (hi_index, 0)
                  && host_integerp (TYPE_SIZE (elttype), 1)
                  && tree_low_cst (TYPE_SIZE (elttype), 1) > 0)
                {
                  lo = tree_low_cst (lo_index, 0);
                  hi = tree_low_cst (hi_index, 0);
                  count = hi - lo + 1;
                  if (count > 2 && count * tree_low_cst (TYPE_SIZE (elttype), 1)
                      > 40 * 8)
                    {
                      HOST_WIDE_INT stride = tree_low_cst (TYPE_SIZE (elttype), 1);
                      pdp10_store_constructor_range (target,
                           origin + (lo - minelt) * stride, stride, count,
                           bitsize, mode, value, type, cleared,
                           get_alias_set (elttype));
                      continue;
                    }
                }
	      /* If the range is constant and "small", unroll the loop.  */
	      if (const_bounds_p
		  && host_integerp (lo_index, 0)
		  && host_integerp (hi_index, 0)
		  && (lo = tree_low_cst (lo_index, 0),
		      hi = tree_low_cst (hi_index, 0),
		      count = hi - lo + 1,
		      (GET_CODE (target) != MEM
                       || extent
		       || count <= 2
		       || (host_integerp (TYPE_SIZE (elttype), 1)
			   && (tree_low_cst (TYPE_SIZE (elttype), 1) * count
			       <= 40 * 8)))))
		{
		  lo -= minelt;  hi -= minelt;
		  for (; lo <= hi; lo++)
		    {
		      bitpos = lo * tree_low_cst (TYPE_SIZE (elttype), 0);

		      if (GET_CODE (target) == MEM
			  && !MEM_KEEP_ALIAS_SET_P (target)
			  && TREE_CODE (type) == ARRAY_TYPE
			  && TYPE_NONALIASED_COMPONENT (type))
			{
			  target = copy_rtx (target);
			  MEM_KEEP_ALIAS_SET_P (target) = 1;
			}

		      store_constructor_field
			(target, bitsize, bitpos + origin, mode, value, type, cleared,
			 get_alias_set (elttype), extent != 0);
		    }
		}
	      else
		{
		  hi_r = expand_expr (hi_index, NULL_RTX, VOIDmode, 0);
		  loop_top = gen_label_rtx ();
		  loop_end = gen_label_rtx ();

		  unsignedp = TREE_UNSIGNED (domain);

		  index = build_decl (VAR_DECL, NULL_TREE, domain);

		  index_r
		    = gen_reg_rtx (promote_mode (domain, DECL_MODE (index),
						 &unsignedp, 0));
		  SET_DECL_RTL (index, index_r);
		  if (TREE_CODE (value) == SAVE_EXPR
		      && SAVE_EXPR_RTL (value) == 0)
		    {
		      /* Make sure value gets expanded once before the
                         loop.  */
		      expand_expr (value, const0_rtx, VOIDmode, 0);
		      emit_queue ();
		    }
		  store_expr (lo_index, index_r, 0);
		  loop = expand_start_loop (0);

		  /* Assign value to element index.  */
		  position
		    = convert (ssizetype,
			       fold (build (MINUS_EXPR, TREE_TYPE (index),
					    index, TYPE_MIN_VALUE (domain))));
		  position = size_binop (MULT_EXPR, position,
					 convert (ssizetype,
						  TYPE_SIZE_UNIT (elttype)));

		  pos_rtx = expand_expr (position, 0, VOIDmode, 0);
		  xtarget = offset_address (target, pos_rtx,
					    highest_pow2_factor (position));
		  xtarget = adjust_address (xtarget, mode, 0);
		  if (TREE_CODE (value) == CONSTRUCTOR)
		    store_constructor (value, xtarget, cleared,
				       bitsize / BITS_PER_UNIT);
		  else
		    store_expr (value, xtarget, 0);

		  expand_exit_loop_if_false (loop,
					     build (LT_EXPR, integer_type_node,
						    index, hi_index));

		  expand_increment (build (PREINCREMENT_EXPR,
					   TREE_TYPE (index),
					   index, integer_one_node), 0, 0);
		  expand_end_loop ();
		  emit_label (loop_end);
		}
	    }
	  else if ((index != 0 && ! host_integerp (index, 0))
		   || ! host_integerp (TYPE_SIZE (elttype), 1))
	    {
	      tree position;

	      if (index == 0)
		index = ssize_int (1);

	      if (minelt)
		index = convert (ssizetype,
				 fold (build (MINUS_EXPR, index,
					      TYPE_MIN_VALUE (domain))));

	      position = size_binop (MULT_EXPR, index,
				     convert (ssizetype,
					      TYPE_SIZE_UNIT (elttype)));
	      xtarget = offset_address (target,
					expand_expr (position, 0, VOIDmode, 0),
					highest_pow2_factor (position));
	      xtarget = adjust_address (xtarget, mode, 0);
	      store_expr (value, xtarget, 0);
	    }
	  else
	    {
	      if (index != 0)
		bitpos = ((tree_low_cst (index, 0) - minelt)
			  * tree_low_cst (TYPE_SIZE (elttype), 1));
	      else
		bitpos = (i * tree_low_cst (TYPE_SIZE (elttype), 1));

	      if (GET_CODE (target) == MEM && !MEM_KEEP_ALIAS_SET_P (target)
		  && TREE_CODE (type) == ARRAY_TYPE
		  && TYPE_NONALIASED_COMPONENT (type))
		{
		  target = copy_rtx (target);
		  MEM_KEEP_ALIAS_SET_P (target) = 1;
		}

	      store_constructor_field (target, bitsize, bitpos + origin, mode, value,
				       type, cleared, get_alias_set (elttype),
                                       extent != 0);

	    }
	}
    }

  /* Set constructor assignments.  */
  else if (TREE_CODE (type) == SET_TYPE)
    {
      tree elt = CONSTRUCTOR_ELTS (exp);
      unsigned HOST_WIDE_INT nbytes = int_size_in_bytes (type), nbits;
      tree domain = TYPE_DOMAIN (type);
      tree domain_min, domain_max, bitlength;

      /* The default implementation strategy is to extract the constant
	 parts of the constructor, use that to initialize the target,
	 and then "or" in whatever non-constant ranges we need in addition.

	 If a large set is all zero or all ones, it is
	 probably better to set it using memset (if available) or bzero.
	 Also, if a large set has just a single range, it may also be
	 better to first clear all the first clear the set (using
	 bzero/memset), and set the bits we want.  */

      /* Check for all zeros.  */
      if (elt == NULL_TREE && size > 0)
	{
	  if (!cleared)
	    clear_storage (target, GEN_INT (size));
	  return;
	}

      domain_min = convert (sizetype, TYPE_MIN_VALUE (domain));
      domain_max = convert (sizetype, TYPE_MAX_VALUE (domain));
      bitlength = size_binop (PLUS_EXPR,
			      size_diffop (domain_max, domain_min),
			      ssize_int (1));

      nbits = tree_low_cst (bitlength, 1);

      /* For "small" sets, or "medium-sized" (up to 32 bytes) sets that
	 are "complicated" (more than one range), initialize (the
	 constant parts) by copying from a constant.  */
      if (GET_MODE (target) != BLKmode || nbits <= 2 * BITS_PER_WORD
	  || (nbytes <= 32 && TREE_CHAIN (elt) != NULL_TREE))
	{
	  unsigned int set_word_size = TYPE_ALIGN (TREE_TYPE (exp));
	  enum machine_mode mode = mode_for_size (set_word_size, MODE_INT, 1);
	  char *bit_buffer = (char *) alloca (nbits);
	  HOST_WIDE_INT word = 0;
	  unsigned int bit_pos = 0;
	  unsigned int ibit = 0;
	  unsigned int offset = 0;  /* In bytes from beginning of set.  */

	  elt = get_set_constructor_bits (exp, bit_buffer, nbits);
	  for (;;)
	    {
	      if (bit_buffer[ibit])
		{
		  if (BYTES_BIG_ENDIAN)
		    word |= (1 << (set_word_size - 1 - bit_pos));
		  else
		    word |= 1 << bit_pos;
		}

	      bit_pos++;  ibit++;
	      if (bit_pos >= set_word_size || ibit == nbits)
		{
		  if (word != 0 || ! cleared)
		    {
		      rtx datum = GEN_INT (word);
		      rtx to_rtx;

		      /* The assumption here is that it is safe to use
			 XEXP if the set is multi-word, but not if
			 it's single-word.  */
		      if (GET_CODE (target) == MEM)
			to_rtx = adjust_address (target, mode, offset);
		      else if (offset == 0)
			to_rtx = target;
		      else
			abort ();
		      emit_move_insn (to_rtx, datum);
		    }

		  if (ibit == nbits)
		    break;
		  word = 0;
		  bit_pos = 0;
		  offset += set_word_size / BITS_PER_UNIT;
		}
	    }
	}
      else if (!cleared)
	/* Don't bother clearing storage if the set is all ones.  */
	if (TREE_CHAIN (elt) != NULL_TREE
	    || (TREE_PURPOSE (elt) == NULL_TREE
		? nbits != 1
		: ( ! host_integerp (TREE_VALUE (elt), 0)
		   || ! host_integerp (TREE_PURPOSE (elt), 0)
		   || (tree_low_cst (TREE_VALUE (elt), 0)
		       - tree_low_cst (TREE_PURPOSE (elt), 0) + 1
		       != (HOST_WIDE_INT) nbits))))
	  clear_storage (target, expr_size (exp));

      for (; elt != NULL_TREE; elt = TREE_CHAIN (elt))
	{
	  /* Start of range of element or NULL.  */
	  tree startbit = TREE_PURPOSE (elt);
	  /* End of range of element, or element value.  */
	  tree endbit   = TREE_VALUE (elt);
#ifdef TARGET_MEM_FUNCTIONS
	  HOST_WIDE_INT startb, endb;
#endif
	  rtx bitlength_rtx, startbit_rtx, endbit_rtx, targetx;

	  bitlength_rtx = expand_expr (bitlength,
				       NULL_RTX, MEM, EXPAND_CONST_ADDRESS);

	  /* Handle non-range tuple element like [ expr ].  */
	  if (startbit == NULL_TREE)
	    {
	      startbit = save_expr (endbit);
	      endbit = startbit;
	    }

	  startbit = convert (sizetype, startbit);
	  endbit = convert (sizetype, endbit);
	  if (! integer_zerop (domain_min))
	    {
	      startbit = size_binop (MINUS_EXPR, startbit, domain_min);
	      endbit = size_binop (MINUS_EXPR, endbit, domain_min);
	    }
	  startbit_rtx = expand_expr (startbit, NULL_RTX, MEM,
				      EXPAND_CONST_ADDRESS);
	  endbit_rtx = expand_expr (endbit, NULL_RTX, MEM,
				    EXPAND_CONST_ADDRESS);

	  if (REG_P (target))
	    {
	      targetx
		= assign_temp
		  ((build_qualified_type ((*lang_hooks.types.type_for_mode)
					  (GET_MODE (target), 0),
					  TYPE_QUAL_CONST)),
		   0, 1, 1);
	      emit_move_insn (targetx, target);
	    }

	  else if (GET_CODE (target) == MEM)
	    targetx = target;
	  else
	    abort ();

#ifdef TARGET_MEM_FUNCTIONS
	  /* Optimization:  If startbit and endbit are
	     constants divisible by BITS_PER_UNIT,
	     call memset instead.  */
	  if (TREE_CODE (startbit) == INTEGER_CST
	      && TREE_CODE (endbit) == INTEGER_CST
	      && (startb = TREE_INT_CST_LOW (startbit)) % BITS_PER_UNIT == 0
	      && (endb = TREE_INT_CST_LOW (endbit) + 1) % BITS_PER_UNIT == 0)
	    {
	      emit_library_call (memset_libfunc, LCT_NORMAL,
				 VOIDmode, 3,
				 plus_constant (XEXP (targetx, 0),
						startb / BITS_PER_UNIT),
				 Pmode,
				 constm1_rtx, TYPE_MODE (integer_type_node),
				 GEN_INT ((endb - startb) / BITS_PER_UNIT),
				 TYPE_MODE (sizetype));
	    }
	  else
#endif
	    emit_library_call (gen_rtx_SYMBOL_REF (Pmode, "__setbits"),
			       LCT_NORMAL, VOIDmode, 4, XEXP (targetx, 0),
			       Pmode, bitlength_rtx, TYPE_MODE (sizetype),
			       startbit_rtx, TYPE_MODE (sizetype),
			       endbit_rtx, TYPE_MODE (sizetype));

	  if (REG_P (target))
	    emit_move_insn (target, targetx);
	}
    }

  else
    abort ();
}

/* Store the value of EXP (an expression tree)
   into a subfield of TARGET which has mode MODE and occupies
   BITSIZE bits, starting BITPOS bits from the start of TARGET.
   If MODE is VOIDmode, it means that we are storing into a bit-field.

   If VALUE_MODE is VOIDmode, return nothing in particular.
   UNSIGNEDP is not used in this case.

   Otherwise, return an rtx for the value stored.  This rtx
   has mode VALUE_MODE if that is convenient to do.
   In this case, UNSIGNEDP must be nonzero if the value is an unsigned type.

   TYPE is the type of the underlying object,

   ALIAS_SET is the alias set for the destination.  This value will
   (in general) be different from that for TARGET, since TARGET is a
   reference to the containing structure.  */

static rtx
store_field (target, bitsize, bitpos, mode, exp, value_mode, unsignedp, type,
	     alias_set)
     rtx target;
     HOST_WIDE_INT bitsize;
     HOST_WIDE_INT bitpos;
     enum machine_mode mode;
     tree exp;
     enum machine_mode value_mode;
     int unsignedp;
     tree type;
     int alias_set;
{
  HOST_WIDE_INT width_mask = 0;

  if (TREE_CODE (exp) == ERROR_MARK)
    return const0_rtx;

  /* If we have nothing to store, do nothing unless the expression has
     side-effects.  */
  if (bitsize == 0)
    return expand_expr (exp, const0_rtx, VOIDmode, 0);
  else if (bitsize >=0 && bitsize < HOST_BITS_PER_WIDE_INT)
    width_mask = ((HOST_WIDE_INT) 1 << bitsize) - 1;

  /* If we are storing into an unaligned field of an aligned union that is
     in a register, we may have the mode of TARGET being an integer mode but
     MODE == BLKmode.  In that case, get an aligned object whose size and
     alignment are the same as TARGET and store TARGET into it (we can avoid
     the store if the field being stored is the entire width of TARGET).  Then
     call ourselves recursively to store the field into a BLKmode version of
     that object.  Finally, load from the object into TARGET.  This is not
     very efficient in general, but should only be slightly more expensive
     than the otherwise-required unaligned accesses.  Perhaps this can be
     cleaned up later.  */

  if (mode == BLKmode
      && (GET_CODE (target) == REG || GET_CODE (target) == SUBREG))
    {
      rtx object
	= assign_temp
	  (build_qualified_type (type, TYPE_QUALS (type) | TYPE_QUAL_CONST),
	   0, 1, 1);
      rtx blk_object = adjust_address (object, BLKmode, 0);

      if (bitsize != (HOST_WIDE_INT) GET_MODE_BITSIZE (GET_MODE (target)))
	emit_move_insn (object, target);

      store_field (blk_object, bitsize, bitpos, mode, exp, VOIDmode, 0, type,
		   alias_set);

      emit_move_insn (target, object);

      /* We want to return the BLKmode version of the data.  */
      return blk_object;
    }

  if (GET_CODE (target) == CONCAT)
    {
      /* We're storing into a struct containing a single __complex.  */

      if (bitpos != 0)
	abort ();
      return store_expr (exp, target, 0);
    }

  /* If the structure is in a register or if the component
     is a bit field, we cannot use addressing to access it.
     Use bit-field techniques or SUBREG to store in it.  */

  if (mode == VOIDmode
      || (mode != BLKmode && ! direct_store[(int) mode]
	  && GET_MODE_CLASS (mode) != MODE_COMPLEX_INT
	  && GET_MODE_CLASS (mode) != MODE_COMPLEX_FLOAT)
      || GET_CODE (target) == REG
      || GET_CODE (target) == SUBREG
#if 0 /* No good on a PDP-10.  */
      /* If the field isn't aligned enough to store as an ordinary memref,
	 store it as a bit field.  */
      || (mode != BLKmode && SLOW_UNALIGNED_ACCESS (mode, MEM_ALIGN (target))
	  && (MEM_ALIGN (target) < GET_MODE_ALIGNMENT (mode)
	      || bitpos % GET_MODE_ALIGNMENT (mode)))
#endif
      /* If the RHS and field are a constant size and the size of the
	 RHS isn't the same size as the bitfield, we must use bitfield
	 operations.  */
      || (bitsize >= 0
	  && TREE_CODE (TYPE_SIZE (TREE_TYPE (exp))) == INTEGER_CST
	  && compare_tree_int (TYPE_SIZE (TREE_TYPE (exp)), bitsize) != 0)
      /* PDP-10: treat fields inside aligned words as bit fields.  */
      || (bitsize < REAL_BITS_PER_UNIT
	  && (GET_CODE (target) != MEM
	      || MEM_ALIGN (target) >= BITS_PER_WORD)))
    {
      rtx temp = expand_expr (exp, NULL_RTX, VOIDmode, 0);

      /* If BITSIZE is narrower than the size of the type of EXP
	 we will be narrowing TEMP.  Normally, what's wanted are the
	 low-order bits.  However, if EXP's type is a record and this is
	 big-endian machine, we want the upper BITSIZE bits.  */
      if (BYTES_BIG_ENDIAN && GET_MODE_CLASS (GET_MODE (temp)) == MODE_INT
	  && bitsize < (HOST_WIDE_INT) GET_MODE_BITSIZE (GET_MODE (temp))
	  && TREE_CODE (TREE_TYPE (exp)) == RECORD_TYPE)
	temp = expand_shift (RSHIFT_EXPR, GET_MODE (temp), temp,
			     size_int (GET_MODE_BITSIZE (GET_MODE (temp))
				       - bitsize),
			     temp, 1);

      /* Unless MODE is VOIDmode or BLKmode, convert TEMP to
	 MODE.  */
      if (mode != VOIDmode && mode != BLKmode
	  && mode != TYPE_MODE (TREE_TYPE (exp)))
	temp = convert_modes (mode, TYPE_MODE (TREE_TYPE (exp)), temp, 1);

      /* If the modes of TARGET and TEMP are both BLKmode, both
	 must be in memory and BITPOS must be aligned on a byte
	 boundary.  If so, we simply do a block copy.  */
      if (GET_MODE (target) == BLKmode && GET_MODE (temp) == BLKmode)
	{
	  if (GET_CODE (target) != MEM || GET_CODE (temp) != MEM
	      || bitpos % BITS_PER_UNIT != 0)
	    abort ();

	  /* PDP-10: adjust by number of words.  */
	  target = adjust_address (target, VOIDmode,
				   bitpos / REAL_BITS_PER_UNIT);
	  emit_block_move (target, temp,
			   GEN_INT ((bitsize + BITS_PER_UNIT - 1)
				    / BITS_PER_UNIT));

	  return value_mode == VOIDmode ? const0_rtx : target;
	}

      /* Store the value in the bitfield.  */
      store_bit_field (target, bitsize, bitpos, mode, temp,
		       int_size_in_bytes (type));

      if (value_mode != VOIDmode)
	{
	  /* The caller wants an rtx for the value.
	     If possible, avoid refetching from the bitfield itself.  */
	  if (width_mask != 0
	      && ! (GET_CODE (target) == MEM && MEM_VOLATILE_P (target)))
	    {
	      tree count;
	      enum machine_mode tmode;

	      tmode = GET_MODE (temp);
	      if (tmode == VOIDmode)
		tmode = value_mode;

	      if (unsignedp)
		return expand_and (tmode, temp,
				   gen_int_mode (width_mask, tmode),
				   NULL_RTX);

	      count = build_int_2 (GET_MODE_BITSIZE (tmode) - bitsize, 0);
	      temp = expand_shift (LSHIFT_EXPR, tmode, temp, count, 0, 0);
	      return expand_shift (RSHIFT_EXPR, tmode, temp, count, 0, 0);
	    }

	  return extract_bit_field (target, bitsize, bitpos, unsignedp,
				    NULL_RTX, value_mode, VOIDmode,
				    int_size_in_bytes (type));
	}
      return const0_rtx;
    }
  else
    {
      rtx addr = XEXP (target, 0);
      rtx to_rtx = target;

      /* If a value is wanted, it must be the lhs;
	 so make the address stable for multiple use.  */

      if (value_mode != VOIDmode && GET_CODE (addr) != REG
	  && ! CONSTANT_ADDRESS_P (addr)
	  /* A frame-pointer reference is already stable.  */
	  && ! (GET_CODE (addr) == PLUS
		&& GET_CODE (XEXP (addr, 1)) == CONST_INT
		&& (XEXP (addr, 0) == virtual_incoming_args_rtx
		    || XEXP (addr, 0) == virtual_stack_vars_rtx)))
	to_rtx = replace_equiv_address (to_rtx, copy_to_reg (addr));

      /* Now build a reference to just the desired component.  */

#if REAL_BITS_PER_UNIT == 36
      {
        /* The address is in physical words, but the field-relative
           MEM offset (including the bias in expand_assignment) is in
           C storage units.  Advance each in its own units.  */
        HOST_WIDE_INT words = bitpos / BITS_PER_WORD;
        to_rtx = adjust_automodify_address_nv (target, mode,
                   plus_constant (XEXP (target, 0), words),
                   words * UNITS_PER_WORD);
        to_rtx = validize_mem (to_rtx);
      }
#else
      to_rtx = adjust_address (target, mode, bitpos / BITS_PER_UNIT
                               / (UNITS_PER_WORD / REAL_UNITS_PER_WORD));
#endif

      if (to_rtx == target)
	to_rtx = copy_rtx (to_rtx);

      MEM_SET_IN_STRUCT_P (to_rtx, 1);
      if (!MEM_KEEP_ALIAS_SET_P (to_rtx) && MEM_ALIAS_SET (to_rtx) != 0)
	set_mem_alias_set (to_rtx, alias_set);

      return store_expr (exp, to_rtx, value_mode != VOIDmode);
    }
}

/* Given an expression EXP that may be a COMPONENT_REF, a BIT_FIELD_REF,
   an ARRAY_REF, or an ARRAY_RANGE_REF, look for nested operations of these
   codes and find the ultimate containing object, which we return.

   We set *PBITSIZE to the size in bits that we want, *PBITPOS to the
   bit position, and *PUNSIGNEDP to the signedness of the field.
   If the position of the field is variable, we store a tree
   giving the variable offset (in units) in *POFFSET.
   This offset is in addition to the bit position.
   If the position is not variable, we store 0 in *POFFSET.

   If any of the extraction expressions is volatile,
   we store 1 in *PVOLATILEP.  Otherwise we don't change that.

   If the field is a bit-field, *PMODE is set to VOIDmode.  Otherwise, it
   is a mode that can be used to access the field.  In that case, *PBITSIZE
   is redundant.

   If the field describes a variable-sized object, *PMODE is set to
   VOIDmode and *PBITSIZE is set to -1.  An access cannot be made in
   this case, but the address of the object can be found.  */

tree
get_inner_reference (exp, pbitsize, pbitpos, poffset, pmode,
		     punsignedp, pvolatilep)
     tree exp;
     HOST_WIDE_INT *pbitsize;
     HOST_WIDE_INT *pbitpos;
     tree *poffset;
     enum machine_mode *pmode;
     int *punsignedp;
     int *pvolatilep;
{
  tree size_tree = 0;
  enum machine_mode mode = VOIDmode;
  tree offset = size_zero_node;
  tree bit_offset = bitsize_zero_node;
  tree placeholder_ptr = 0;
  tree tem;
  /* Native exact32 array elements occupy a whole right-justified word,
     unlike an exact32 array embedded in a packed record. */
  int native32_array = TREE_CODE (exp) == ARRAY_REF
    && pdp10_exact32_type_p (TREE_TYPE (exp));

  /* First get the mode, signedness, and size.  We do this from just the
     outermost expression.  */
  if (TREE_CODE (exp) == COMPONENT_REF)
    {
      size_tree = DECL_SIZE (TREE_OPERAND (exp, 1));
      if (! DECL_BIT_FIELD (TREE_OPERAND (exp, 1)))
	mode = DECL_MODE (TREE_OPERAND (exp, 1));

      *punsignedp = TREE_UNSIGNED (TREE_OPERAND (exp, 1));
    }
  else if (TREE_CODE (exp) == BIT_FIELD_REF)
    {
      size_tree = TREE_OPERAND (exp, 1);
      *punsignedp = TREE_UNSIGNED (exp);
    }
  else
    {
      mode = TYPE_MODE (TREE_TYPE (exp));
      *punsignedp = TREE_UNSIGNED (TREE_TYPE (exp));

      if (mode == BLKmode)
	size_tree = TYPE_SIZE (TREE_TYPE (exp));
      else
	*pbitsize = tree_low_cst (TYPE_SIZE (TREE_TYPE (exp)), 1); /*GET_MODE_BITSIZE (mode);*/
    }

  if (size_tree != 0)
    {
      if (! host_integerp (size_tree, 1))
	mode = BLKmode, *pbitsize = -1;
      else
	*pbitsize = tree_low_cst (size_tree, 1);
    }

  /* Compute cumulative bit-offset for nested component-refs and array-refs,
     and find the ultimate containing object.  */
  while (1)
    {
      if (TREE_CODE (exp) == BIT_FIELD_REF)
	bit_offset = size_binop (PLUS_EXPR, bit_offset, TREE_OPERAND (exp, 2));
      else if (TREE_CODE (exp) == COMPONENT_REF)
	{
	  tree field = TREE_OPERAND (exp, 1);
	  tree this_offset = DECL_FIELD_OFFSET (field);
          if (DECL_PACKED (field)
              || TYPE_PACKED (TREE_TYPE (TREE_OPERAND (exp, 0))))
            native32_array = 0;

	  /* If this field hasn't been filled in yet, don't go
	     past it.  This should only happen when folding expressions
	     made during type construction.  */
	  if (this_offset == 0)
	    break;
	  else if (! TREE_CONSTANT (this_offset)
		   && contains_placeholder_p (this_offset))
	    this_offset = build (WITH_RECORD_EXPR, sizetype, this_offset, exp);

	  /* PDP-10: if the offset is an integer constant, fold it
             into bit_offset.  */
	  if (host_integerp (this_offset, 0))
	    {
	      tree this_bit_offset = size_binop (MULT_EXPR,
						 bitsize_unit_node,
						 convert (bitsizetype,
							  this_offset));
	      bit_offset = size_binop (PLUS_EXPR, bit_offset, this_bit_offset);
	    }
	  else
	    offset = size_binop (PLUS_EXPR, offset, this_offset);

	  bit_offset = size_binop (PLUS_EXPR, bit_offset,
				   DECL_FIELD_BIT_OFFSET (field));

	  /* ??? Right now we don't do anything with DECL_OFFSET_ALIGN.  */
	}

      else if (TREE_CODE (exp) == ARRAY_REF
	       || TREE_CODE (exp) == ARRAY_RANGE_REF)
	{
	  tree index = TREE_OPERAND (exp, 1);
	  tree array = TREE_OPERAND (exp, 0);
	  tree domain = TYPE_DOMAIN (TREE_TYPE (array));
	  tree low_bound = (domain ? TYPE_MIN_VALUE (domain) : 0);
	  tree unit_size = TYPE_SIZE_UNIT (TREE_TYPE (TREE_TYPE (array)));

	  /* We assume all arrays have sizes that are a multiple of a byte.
	     First subtract the lower bound, if any, in the type of the
	     index, then convert to sizetype and multiply by the size of the
	     array element.  */
	  if (low_bound != 0 && ! integer_zerop (low_bound))
	    index = fold (build (MINUS_EXPR, TREE_TYPE (index),
				 index, low_bound));

	  /* If the index has a self-referential type, pass it to a
	     WITH_RECORD_EXPR; if the component size is, pass our
	     component to one.  */
	  if (! TREE_CONSTANT (index)
	      && contains_placeholder_p (index))
	    index = build (WITH_RECORD_EXPR, TREE_TYPE (index), index, exp);
	  if (! TREE_CONSTANT (unit_size)
	      && contains_placeholder_p (unit_size))
	    unit_size = build (WITH_RECORD_EXPR, sizetype, unit_size, array);

#ifdef MD_ARRAY_OFFSET
	  MD_ARRAY_OFFSET (exp, index, unit_size, offset, bit_offset);
#else
	  offset = size_binop (PLUS_EXPR, offset,
			       size_binop (MULT_EXPR,
					   convert (sizetype, index),
					   unit_size));
#endif

	  /* PDP-10: MD_ARRAY_OFFSET keeps aggregate element offsets in
	     addressable units so component references can still choose the
	     correct PDP-10 word and byte position.  HImode fields are selected
	     as halfword offsets by the generic expander, so convert the
	     aggregate byte offset to halfword units here.  QImode fields must
	     remain byte offsets.  */
	  if (TREE_CONSTANT (unit_size)
	      && *pbitsize == 18
	      && 9 * tree_low_cst (unit_size, 1) > *pbitsize)
	    offset = size_binop (TRUNC_DIV_EXPR, offset,
				 convert (sizetype, build_int_2 (2, 0)));
	}

      else if (TREE_CODE (exp) == PLACEHOLDER_EXPR)
	{
	  tree new = find_placeholder (exp, &placeholder_ptr);

	  /* If we couldn't find the replacement, return the PLACEHOLDER_EXPR.
	     We might have been called from tree optimization where we
	     haven't set up an object yet.  */
	  if (new == 0)
	    break;
	  else
	    exp = new;

	  continue;
	}
      else if (TREE_CODE (exp) != NON_LVALUE_EXPR
	       && TREE_CODE (exp) != VIEW_CONVERT_EXPR
	       && ! ((TREE_CODE (exp) == NOP_EXPR
		      || TREE_CODE (exp) == CONVERT_EXPR)
		     && (TYPE_MODE (TREE_TYPE (exp))
			 == TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))))))
	break;

      /* If any reference in the chain is volatile, the effect is volatile.  */
      if (TREE_THIS_VOLATILE (exp))
	*pvolatilep = 1;

      exp = TREE_OPERAND (exp, 0);
    }

  /* If OFFSET is constant, see if we can return the whole thing as a
     constant bit position.  Otherwise, split it up.

     PDP-10 QImode arrays are packed 9-bit storage-unit arrays.  Folding a
     constant q[i] offset entirely into PBITPOS makes q[0]..q[3] appear as
     the same MEM address early in RTL, and later DSE/combine can collapse
     distinct stores.  Keep the storage-unit OFFSET visible for one-byte
     objects so the target output hooks can reconstruct the final PDP-10 word
     and byte position from MEM_EXPR/MEM_OFFSET.  */
  if (*pbitsize == BITS_PER_UNIT
      && host_integerp (offset, 0)
      && ! integer_zerop (offset))
    *pbitpos = tree_low_cst (bit_offset, 0), *poffset = offset;
  else if (host_integerp (offset, 0)
      && 0 != (tem = size_binop (MULT_EXPR, convert (bitsizetype, offset),
				 bitsize_unit_node))
      && 0 != (tem = size_binop (PLUS_EXPR, tem, bit_offset))
      && host_integerp (tem, 0))
    *pbitpos = tree_low_cst (tem, 0), *poffset = 0;
  else
    *pbitpos = tree_low_cst (bit_offset, 0), *poffset = offset;

  if (native32_array && *pbitpos % BITS_PER_WORD == 0)
    *pbitsize = BITS_PER_WORD;

  /* A complete word-aligned aggregate is a memory object, not an
     integer bitfield.  In particular a 72-bit record cannot be
     extracted via the 71-bit arithmetic representation.  BLKmode
     has no scalar bit size; retain it for these references. */
#if REAL_BITS_PER_UNIT == 36
  if (mode == BLKmode && *pbitsize > 0
      && *pbitsize % BITS_PER_WORD == 0
      && *pbitpos % BITS_PER_WORD == 0 && *poffset == 0)
    ;
  else
#endif
  if (GET_MODE_BITSIZE (mode) != *pbitsize)
    mode = VOIDmode;

  *pmode = mode;
  return exp;
}

/* Return 1 if T is an expression that get_inner_reference handles.  */

int
handled_component_p (t)
     tree t;
{
  switch (TREE_CODE (t))
    {
    case BIT_FIELD_REF:
    case COMPONENT_REF:
    case ARRAY_REF:
    case ARRAY_RANGE_REF:
    case NON_LVALUE_EXPR:
    case VIEW_CONVERT_EXPR:
      return 1;

    case NOP_EXPR:
    case CONVERT_EXPR:
      return (TYPE_MODE (TREE_TYPE (t))
	      == TYPE_MODE (TREE_TYPE (TREE_OPERAND (t, 0))));

    default:
      return 0;
    }
}

/* Given an rtx VALUE that may contain additions and multiplications, return
   an equivalent value that just refers to a register, memory, or constant.
   This is done by generating instructions to perform the arithmetic and
   returning a pseudo-register containing the value.

   The returned value may be a REG, SUBREG, MEM or constant.  */

rtx
force_operand (value, target)
     rtx value, target;
{
  optab binoptab = 0;
  /* Use a temporary to force order of execution of calls to
     `force_operand'.  */
  rtx tmp;
  rtx op2;
  /* Use subtarget as the target for operand 0 of a binary operation.  */
  rtx subtarget = get_subtarget (target);

  /* Check for a PIC address load.  */
  if ((GET_CODE (value) == PLUS || GET_CODE (value) == MINUS)
      && XEXP (value, 0) == pic_offset_table_rtx
      && (GET_CODE (XEXP (value, 1)) == SYMBOL_REF
	  || GET_CODE (XEXP (value, 1)) == LABEL_REF
	  || GET_CODE (XEXP (value, 1)) == CONST))
    {
      if (!subtarget)
	subtarget = gen_reg_rtx (GET_MODE (value));
      emit_move_insn (subtarget, value);
      return subtarget;
    }

  if (GET_CODE (value) == PLUS)
    binoptab = add_optab;
  else if (GET_CODE (value) == MINUS)
    binoptab = sub_optab;
  else if (GET_CODE (value) == MULT)
    {
      op2 = XEXP (value, 1);
      if (!CONSTANT_P (op2)
	  && !(GET_CODE (op2) == REG && op2 != subtarget))
	subtarget = 0;
      tmp = force_operand (XEXP (value, 0), subtarget);
      return expand_mult (GET_MODE (value), tmp,
			  force_operand (op2, NULL_RTX),
			  target, 1);
    }

  if (binoptab)
    {
      op2 = XEXP (value, 1);
      if (!CONSTANT_P (op2)
	  && !(GET_CODE (op2) == REG && op2 != subtarget))
	subtarget = 0;
      if (binoptab == sub_optab && GET_CODE (op2) == CONST_INT)
	{
	  binoptab = add_optab;
	  op2 = negate_rtx (GET_MODE (value), op2);
	}

      /* Check for an addition with OP2 a constant integer and our first
	 operand a PLUS of a virtual register and something else.  In that
	 case, we want to emit the sum of the virtual register and the
	 constant first and then add the other value.  This allows virtual
	 register instantiation to simply modify the constant rather than
	 creating another one around this addition.  */
      if (binoptab == add_optab && GET_CODE (op2) == CONST_INT
	  && GET_CODE (XEXP (value, 0)) == PLUS
	  && GET_CODE (XEXP (XEXP (value, 0), 0)) == REG
	  && REGNO (XEXP (XEXP (value, 0), 0)) >= FIRST_VIRTUAL_REGISTER
	  && REGNO (XEXP (XEXP (value, 0), 0)) <= LAST_VIRTUAL_REGISTER)
	{
	  rtx temp = expand_binop (GET_MODE (value), binoptab,
				   XEXP (XEXP (value, 0), 0), op2,
				   subtarget, 0, OPTAB_LIB_WIDEN);
	  return expand_binop (GET_MODE (value), binoptab, temp,
			       force_operand (XEXP (XEXP (value, 0), 1), 0),
			       target, 0, OPTAB_LIB_WIDEN);
	}

      tmp = force_operand (XEXP (value, 0), subtarget);
      return expand_binop (GET_MODE (value), binoptab, tmp,
			   force_operand (op2, NULL_RTX),
			   target, 0, OPTAB_LIB_WIDEN);
      /* We give UNSIGNEDP = 0 to expand_binop
	 because the only operations we are expanding here are signed ones.  */
    }

#ifdef INSN_SCHEDULING
  /* On machines that have insn scheduling, we want all memory reference to be
     explicit, so we need to deal with such paradoxical SUBREGs.  */
  if (GET_CODE (value) == SUBREG && GET_CODE (SUBREG_REG (value)) == MEM
      && (GET_MODE_SIZE (GET_MODE (value))
	  > GET_MODE_SIZE (GET_MODE (SUBREG_REG (value)))))
    value
      = simplify_gen_subreg (GET_MODE (value),
			     force_reg (GET_MODE (SUBREG_REG (value)),
					force_operand (SUBREG_REG (value),
						       NULL_RTX)),
			     GET_MODE (SUBREG_REG (value)),
			     SUBREG_BYTE (value));
#endif

  return value;
}

/* Subroutine of expand_expr: return nonzero iff there is no way that
   EXP can reference X, which is being modified.  TOP_P is nonzero if this
   call is going to be used to determine whether we need a temporary
   for EXP, as opposed to a recursive call to this function.

   It is always safe for this routine to return zero since it merely
   searches for optimization opportunities.  */

int
safe_from_p (x, exp, top_p)
     rtx x;
     tree exp;
     int top_p;
{
  rtx exp_rtl = 0;
  int i, nops;
  static tree save_expr_list;

  if (x == 0
      /* If EXP has varying size, we MUST use a target since we currently
	 have no way of allocating temporaries of variable size
	 (except for arrays that have TYPE_ARRAY_MAX_SIZE set).
	 So we assume here that something at a higher level has prevented a
	 clash.  This is somewhat bogus, but the best we can do.  Only
	 do this when X is BLKmode and when we are at the top level.  */
      || (top_p && TREE_TYPE (exp) != 0 && COMPLETE_TYPE_P (TREE_TYPE (exp))
	  && TREE_CODE (TYPE_SIZE (TREE_TYPE (exp))) != INTEGER_CST
	  && (TREE_CODE (TREE_TYPE (exp)) != ARRAY_TYPE
	      || TYPE_ARRAY_MAX_SIZE (TREE_TYPE (exp)) == NULL_TREE
	      || TREE_CODE (TYPE_ARRAY_MAX_SIZE (TREE_TYPE (exp)))
	      != INTEGER_CST)
	  && GET_MODE (x) == BLKmode)
      /* If X is in the outgoing argument area, it is always safe.  */
      || (GET_CODE (x) == MEM
	  && (XEXP (x, 0) == virtual_outgoing_args_rtx
	      || (GET_CODE (XEXP (x, 0)) == PLUS
		  && XEXP (XEXP (x, 0), 0) == virtual_outgoing_args_rtx))))
    return 1;

  /* If this is a subreg of a hard register, declare it unsafe, otherwise,
     find the underlying pseudo.  */
  if (GET_CODE (x) == SUBREG)
    {
      x = SUBREG_REG (x);
      if (GET_CODE (x) == REG && REGNO (x) < FIRST_PSEUDO_REGISTER)
	return 0;
    }

  /* A SAVE_EXPR might appear many times in the expression passed to the
     top-level safe_from_p call, and if it has a complex subexpression,
     examining it multiple times could result in a combinatorial explosion.
     E.g. on an Alpha running at least 200MHz, a Fortran test case compiled
     with optimization took about 28 minutes to compile -- even though it was
     only a few lines long.  So we mark each SAVE_EXPR we see with TREE_PRIVATE
     and turn that off when we are done.  We keep a list of the SAVE_EXPRs
     we have processed.  Note that the only test of top_p was above.  */

  if (top_p)
    {
      int rtn;
      tree t;

      save_expr_list = 0;

      rtn = safe_from_p (x, exp, 0);

      for (t = save_expr_list; t != 0; t = TREE_CHAIN (t))
	TREE_PRIVATE (TREE_PURPOSE (t)) = 0;

      return rtn;
    }

  /* Now look at our tree code and possibly recurse.  */
  switch (TREE_CODE_CLASS (TREE_CODE (exp)))
    {
    case 'd':
      exp_rtl = DECL_RTL_IF_SET (exp);
      break;

    case 'c':
      return 1;

    case 'x':
      if (TREE_CODE (exp) == TREE_LIST)
	return ((TREE_VALUE (exp) == 0
		 || safe_from_p (x, TREE_VALUE (exp), 0))
		&& (TREE_CHAIN (exp) == 0
		    || safe_from_p (x, TREE_CHAIN (exp), 0)));
      else if (TREE_CODE (exp) == ERROR_MARK)
	return 1;	/* An already-visited SAVE_EXPR? */
      else
	return 0;

    case '1':
      return safe_from_p (x, TREE_OPERAND (exp, 0), 0);

    case '2':
    case '<':
      return (safe_from_p (x, TREE_OPERAND (exp, 0), 0)
	      && safe_from_p (x, TREE_OPERAND (exp, 1), 0));

    case 'e':
    case 'r':
      /* Now do code-specific tests.  EXP_RTL is set to any rtx we find in
	 the expression.  If it is set, we conflict iff we are that rtx or
	 both are in memory.  Otherwise, we check all operands of the
	 expression recursively.  */

      switch (TREE_CODE (exp))
	{
	case ADDR_EXPR:
	  /* If the operand is static or we are static, we can't conflict.
	     Likewise if we don't conflict with the operand at all.  */
	  if (staticp (TREE_OPERAND (exp, 0))
	      || TREE_STATIC (exp)
	      || safe_from_p (x, TREE_OPERAND (exp, 0), 0))
	    return 1;

	  /* Otherwise, the only way this can conflict is if we are taking
	     the address of a DECL a that address if part of X, which is
	     very rare.  */
	  exp = TREE_OPERAND (exp, 0);
	  if (DECL_P (exp))
	    {
	      if (!DECL_RTL_SET_P (exp)
		  || GET_CODE (DECL_RTL (exp)) != MEM)
		return 0;
	      else
		exp_rtl = XEXP (DECL_RTL (exp), 0);
	    }
	  break;

	case INDIRECT_REF:
	  if (GET_CODE (x) == MEM
	      && alias_sets_conflict_p (MEM_ALIAS_SET (x),
					get_alias_set (exp)))
	    return 0;
	  break;

	case CALL_EXPR:
	  /* Assume that the call will clobber all hard registers and
	     all of memory.  */
	  if ((GET_CODE (x) == REG && REGNO (x) < FIRST_PSEUDO_REGISTER)
	      || GET_CODE (x) == MEM)
	    return 0;
	  break;

	case RTL_EXPR:
	  /* If a sequence exists, we would have to scan every instruction
	     in the sequence to see if it was safe.  This is probably not
	     worthwhile.  */
	  if (RTL_EXPR_SEQUENCE (exp))
	    return 0;

	  exp_rtl = RTL_EXPR_RTL (exp);
	  break;

	case WITH_CLEANUP_EXPR:
	  exp_rtl = WITH_CLEANUP_EXPR_RTL (exp);
	  break;

	case CLEANUP_POINT_EXPR:
	  return safe_from_p (x, TREE_OPERAND (exp, 0), 0);

	case SAVE_EXPR:
	  exp_rtl = SAVE_EXPR_RTL (exp);
	  if (exp_rtl)
	    break;

	  /* If we've already scanned this, don't do it again.  Otherwise,
	     show we've scanned it and record for clearing the flag if we're
	     going on.  */
	  if (TREE_PRIVATE (exp))
	    return 1;

	  TREE_PRIVATE (exp) = 1;
	  if (! safe_from_p (x, TREE_OPERAND (exp, 0), 0))
	    {
	      TREE_PRIVATE (exp) = 0;
	      return 0;
	    }

	  save_expr_list = tree_cons (exp, NULL_TREE, save_expr_list);
	  return 1;

	case BIND_EXPR:
	  /* The only operand we look at is operand 1.  The rest aren't
	     part of the expression.  */
	  return safe_from_p (x, TREE_OPERAND (exp, 1), 0);

	case METHOD_CALL_EXPR:
	  /* This takes an rtx argument, but shouldn't appear here.  */
	  abort ();

	default:
	  break;
	}

      /* If we have an rtx, we do not need to scan our operands.  */
      if (exp_rtl)
	break;

      nops = first_rtl_op (TREE_CODE (exp));
      for (i = 0; i < nops; i++)
	if (TREE_OPERAND (exp, i) != 0
	    && ! safe_from_p (x, TREE_OPERAND (exp, i), 0))
	  return 0;

      /* If this is a language-specific tree code, it may require
	 special handling.  */
      if ((unsigned int) TREE_CODE (exp)
	  >= (unsigned int) LAST_AND_UNUSED_TREE_CODE
	  && !(*lang_hooks.safe_from_p) (x, exp))
	return 0;
    }

  /* If we have an rtl, find any enclosed object.  Then see if we conflict
     with it.  */
  if (exp_rtl)
    {
      if (GET_CODE (exp_rtl) == SUBREG)
	{
	  exp_rtl = SUBREG_REG (exp_rtl);
	  if (GET_CODE (exp_rtl) == REG
	      && REGNO (exp_rtl) < FIRST_PSEUDO_REGISTER)
	    return 0;
	}

      /* If the rtl is X, then it is not safe.  Otherwise, it is unless both
	 are memory and they conflict.  */
      return ! (rtx_equal_p (x, exp_rtl)
		|| (GET_CODE (x) == MEM && GET_CODE (exp_rtl) == MEM
		    && true_dependence (exp_rtl, VOIDmode, x,
					rtx_addr_varies_p)));
    }

  /* If we reach here, it is safe.  */
  return 1;
}

/* Subroutine of expand_expr: return rtx if EXP is a
   variable or parameter; else return 0.  */

static rtx
var_rtx (exp)
     tree exp;
{
  STRIP_NOPS (exp);
  switch (TREE_CODE (exp))
    {
    case PARM_DECL:
    case VAR_DECL:
      return DECL_RTL (exp);
    default:
      return 0;
    }
}

#ifdef MAX_INTEGER_COMPUTATION_MODE

void
check_max_integer_computation_mode (exp)
     tree exp;
{
  enum tree_code code;
  enum machine_mode mode;

  /* Strip any NOPs that don't change the mode.  */
  STRIP_NOPS (exp);
  code = TREE_CODE (exp);

  /* We must allow conversions of constants to MAX_INTEGER_COMPUTATION_MODE.  */
  if (code == NOP_EXPR
      && TREE_CODE (TREE_OPERAND (exp, 0)) == INTEGER_CST)
    return;

  /* First check the type of the overall operation.   We need only look at
     unary, binary and relational operations.  */
  if (TREE_CODE_CLASS (code) == '1'
      || TREE_CODE_CLASS (code) == '2'
      || TREE_CODE_CLASS (code) == '<')
    {
      mode = TYPE_MODE (TREE_TYPE (exp));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && mode > MAX_INTEGER_COMPUTATION_MODE)
	internal_error ("unsupported wide integer operation");
    }

  /* Check operand of a unary op.  */
  if (TREE_CODE_CLASS (code) == '1')
    {
      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && mode > MAX_INTEGER_COMPUTATION_MODE)
	internal_error ("unsupported wide integer operation");
    }

  /* Check operands of a binary/comparison op.  */
  if (TREE_CODE_CLASS (code) == '2' || TREE_CODE_CLASS (code) == '<')
    {
      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && mode > MAX_INTEGER_COMPUTATION_MODE)
	internal_error ("unsupported wide integer operation");

      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 1)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && mode > MAX_INTEGER_COMPUTATION_MODE)
	internal_error ("unsupported wide integer operation");
    }
}
#endif

/* Strip harmless tree conversions from a pointer expression before
   looking at its original pointed-to byte size.  */
static tree pdp10_strip_pointer_conversions PARAMS ((tree exp));
static tree
pdp10_strip_pointer_conversions (exp)
     tree exp;
{
  while (TREE_CODE (exp) == NOP_EXPR || TREE_CODE (exp) == CONVERT_EXPR)
    exp = TREE_OPERAND (exp, 0);
  return exp;
}

/* Convert a PDP-10 byte pointer P,S field from one target byte size
   to another, preserving the byte position within the 36-bit word.
   GCC's front end uses 16 and 32 for short/int widths; normalize those
   to the PDP-10 storage byte sizes used by the backend.  */
static int pdp10_convert_pointer_ps PARAMS ((int ps, int from, int to));
static int
pdp10_convert_pointer_ps (ps, from, to)
     int ps;
     int from;
     int to;
{
  int bitpos;
  int byte;
  int code;
  int size;
  int base;
  int nbytes;

  if (from == 16)
    from = 18;
  else if (from == 32)
    from = 36;

  if (to == 16)
    to = 18;
  else if (to == 32)
    to = 36;

  if (to == from)
    return ps;

  switch (to)
    {
    case 6:
    case 7:
    case 8:
    case 9:
    case 18:
    case 36:
      break;
    default:
      abort ();
    }

  if (to == 36)
    return 0;

  bitpos = 0;

  if (ps != 0)
    {
      if (TARGET_EXTENDED)
	{
	  code = ps >> 6;
	  switch (code)
	    {
	    case 046: case 047: case 050: case 051: case 052: case 053:
	      size = 6;
	      base = 046;
	      break;
	    case 062: case 063: case 064: case 065: case 066:
	      size = 7;
	      base = 062;
	      break;
	    case 055: case 056: case 057: case 060:
	      size = 8;
	      base = 055;
	      break;
	    case 070: case 071: case 072: case 073:
	      size = 9;
	      base = 070;
	      break;
	    case 075: case 076:
	      size = 18;
	      base = 075;
	      break;
	    default:
	      size = from;
	      base = 0;
	      break;
	    }

	  if (base != 0)
	    bitpos = (code - base) * size;
	  else if (from != 36)
	    bitpos = 0;
	}
      else
	{
	  size = ps & 077;
	  switch (size)
	    {
	    case 6:
	    case 7:
	    case 8:
	    case 9:
	    case 18:
	      bitpos = 36 - size - (ps >> 6);
	      if (bitpos < 0)
		bitpos = 0;
	      break;
	    default:
	      if (from != 36)
		bitpos = 0;
	      break;
	    }
	}
    }
  else if (from != 36)
    bitpos = 0;

  nbytes = 36 / to;
  byte = bitpos / to;
  if (byte < 0)
    byte = 0;
  if (byte >= nbytes)
    byte = nbytes - 1;

  if (TARGET_EXTENDED)
    {
      switch (to)
	{
	case 6:
	  base = 046;
	  break;
	case 7:
	  base = 062;
	  break;
	case 8:
	  base = 055;
	  break;
	case 9:
	  base = 070;
	  break;
	case 18:
	  base = 075;
	  break;
	default:
	  abort ();
	}
      return (base + byte) << 6;
    }

  return ((36 - to * byte - to) << 6) + to;
}



/* Return the highest power of two that EXP is known to be a multiple of.
   This is used in updating alignment of MEMs in array references.  */

static HOST_WIDE_INT
highest_pow2_factor (exp)
     tree exp;
{
  HOST_WIDE_INT c0, c1;

  switch (TREE_CODE (exp))
    {
    case INTEGER_CST:
      /* We can find the lowest bit that's a one.  If the low
	 HOST_BITS_PER_WIDE_INT bits are zero, return BIGGEST_ALIGNMENT.
	 We need to handle this case since we can find it in a COND_EXPR,
	 a MIN_EXPR, or a MAX_EXPR.  If the constant overlows, we have an
	 erroneous program, so return BIGGEST_ALIGNMENT to avoid any
	 later ICE.  */
      if (TREE_CONSTANT_OVERFLOW (exp))
	return BIGGEST_ALIGNMENT;
      else
	{
	  /* Note: tree_low_cst is intentionally not used here,
	     we don't care about the upper bits.  */
	  c0 = TREE_INT_CST_LOW (exp);
	  c0 &= -c0;
	  return c0 ? c0 : BIGGEST_ALIGNMENT;
	}
      break;

    case PLUS_EXPR:  case MINUS_EXPR:  case MIN_EXPR:  case MAX_EXPR:
      c0 = highest_pow2_factor (TREE_OPERAND (exp, 0));
      c1 = highest_pow2_factor (TREE_OPERAND (exp, 1));
      return MIN (c0, c1);

    case MULT_EXPR:
      c0 = highest_pow2_factor (TREE_OPERAND (exp, 0));
      c1 = highest_pow2_factor (TREE_OPERAND (exp, 1));
      return c0 * c1;

    case ROUND_DIV_EXPR:  case TRUNC_DIV_EXPR:  case FLOOR_DIV_EXPR:
    case CEIL_DIV_EXPR:
      if (integer_pow2p (TREE_OPERAND (exp, 1))
	  && host_integerp (TREE_OPERAND (exp, 1), 1))
	{
	  c0 = highest_pow2_factor (TREE_OPERAND (exp, 0));
	  c1 = tree_low_cst (TREE_OPERAND (exp, 1), 1);
	  return MAX (1, c0 / c1);
	}
      break;

    case NON_LVALUE_EXPR:  case NOP_EXPR:  case CONVERT_EXPR:
    case SAVE_EXPR: case WITH_RECORD_EXPR:
      return highest_pow2_factor (TREE_OPERAND (exp, 0));

    case COMPOUND_EXPR:
      return highest_pow2_factor (TREE_OPERAND (exp, 1));

    case COND_EXPR:
      c0 = highest_pow2_factor (TREE_OPERAND (exp, 1));
      c1 = highest_pow2_factor (TREE_OPERAND (exp, 2));
      return MIN (c0, c1);

    default:
      break;
    }

  return 1;
}

/* Return an object on the placeholder list that matches EXP, a
   PLACEHOLDER_EXPR.  An object "matches" if it is of the type of the
   PLACEHOLDER_EXPR or a pointer type to it.  For further information, see
   tree.def.  If no such object is found, return 0.  If PLIST is nonzero, it
   is a location which initially points to a starting location in the
   placeholder list (zero means start of the list) and where a pointer into
   the placeholder list at which the object is found is placed.  */

tree
find_placeholder (exp, plist)
     tree exp;
     tree *plist;
{
  tree type = TREE_TYPE (exp);
  tree placeholder_expr;

  for (placeholder_expr
       = plist && *plist ? TREE_CHAIN (*plist) : placeholder_list;
       placeholder_expr != 0;
       placeholder_expr = TREE_CHAIN (placeholder_expr))
    {
      tree need_type = TYPE_MAIN_VARIANT (type);
      tree elt;

      /* Find the outermost reference that is of the type we want.  If none,
	 see if any object has a type that is a pointer to the type we
	 want.  */
      for (elt = TREE_PURPOSE (placeholder_expr); elt != 0;
	   elt = ((TREE_CODE (elt) == COMPOUND_EXPR
		   || TREE_CODE (elt) == COND_EXPR)
		  ? TREE_OPERAND (elt, 1)
		  : (TREE_CODE_CLASS (TREE_CODE (elt)) == 'r'
		     || TREE_CODE_CLASS (TREE_CODE (elt)) == '1'
		     || TREE_CODE_CLASS (TREE_CODE (elt)) == '2'
		     || TREE_CODE_CLASS (TREE_CODE (elt)) == 'e')
		  ? TREE_OPERAND (elt, 0) : 0))
	if (TYPE_MAIN_VARIANT (TREE_TYPE (elt)) == need_type)
	  {
	    if (plist)
	      *plist = placeholder_expr;
	    return elt;
	  }

      for (elt = TREE_PURPOSE (placeholder_expr); elt != 0;
	   elt
	   = ((TREE_CODE (elt) == COMPOUND_EXPR
	       || TREE_CODE (elt) == COND_EXPR)
	      ? TREE_OPERAND (elt, 1)
	      : (TREE_CODE_CLASS (TREE_CODE (elt)) == 'r'
		 || TREE_CODE_CLASS (TREE_CODE (elt)) == '1'
		 || TREE_CODE_CLASS (TREE_CODE (elt)) == '2'
		 || TREE_CODE_CLASS (TREE_CODE (elt)) == 'e')
	      ? TREE_OPERAND (elt, 0) : 0))
	if (POINTER_TYPE_P (TREE_TYPE (elt))
	    && (TYPE_MAIN_VARIANT (TREE_TYPE (TREE_TYPE (elt)))
		== need_type))
	  {
	    if (plist)
	      *plist = placeholder_expr;
	    return build1 (INDIRECT_REF, need_type, elt);
	  }
    }

  return 0;
}

/* String indices denote target characters, not host storage bytes.
   The PDP-10 lexer stores nine-bit characters high byte first in
   two host bytes.  All constant narrow string reads must decode the
   same representation as the assembler output path.  */
static HOST_WIDE_INT
string_read_length (str)
     tree str;
{
#ifdef __PDP10_H__
  if (TREE_LANG_FLAG_1 (str))
    return TREE_STRING_LENGTH (str) / 2;
#endif
  return TREE_STRING_LENGTH (str);
}

static HOST_WIDE_INT
string_read_char (str, index)
     tree str;
     HOST_WIDE_INT index;
{
#ifdef __PDP10_H__
  if (TREE_LANG_FLAG_1 (str))
    {
      const unsigned char *p
        = (const unsigned char *) TREE_STRING_POINTER (str) + 2 * index;
      return (p[0] << 8) | p[1];
    }
#endif
  return TREE_STRING_POINTER (str)[index];
}

/* expand_expr: generate code for computing expression EXP.
   An rtx for the computed value is returned.  The value is never null.
   In the case of a void EXP, const0_rtx is returned.

   The value may be stored in TARGET if TARGET is nonzero.
   TARGET is just a suggestion; callers must assume that
   the rtx returned may not be the same as TARGET.

   If TARGET is CONST0_RTX, it means that the value will be ignored.

   If TMODE is not VOIDmode, it suggests generating the
   result in mode TMODE.  But this is done only when convenient.
   Otherwise, TMODE is ignored and the value generated in its natural mode.
   TMODE is just a suggestion; callers must assume that
   the rtx returned may not have mode TMODE.

   Note that TARGET may have neither TMODE nor MODE.  In that case, it
   probably will not be used.

   If MODIFIER is EXPAND_SUM then when EXP is an addition
   we can return an rtx of the form (MULT (REG ...) (CONST_INT ...))
   or a nest of (PLUS ...) and (MINUS ...) where the terms are
   products as above, or REG or MEM, or constant.
   Ordinarily in such cases we would output mul or add instructions
   and then return a pseudo reg containing the sum.

   EXPAND_INITIALIZER is much like EXPAND_SUM except that
   it also marks a label as absolutely required (it can't be dead).
   It also makes a ZERO_EXTEND or SIGN_EXTEND instead of emitting extend insns.
   This is used for outputting expressions used in initializers.

   EXPAND_CONST_ADDRESS says that it is okay to return a MEM
   with a constant address even if that address is not normally legitimate.
   EXPAND_INITIALIZER and EXPAND_SUM also have this effect.  */

rtx
expand_expr (exp, target, tmode, modifier)
     tree exp;
     rtx target;
     enum machine_mode tmode;
     enum expand_modifier modifier;
{
  rtx op0, op1, temp;
  tree type = TREE_TYPE (exp);
  int unsignedp = TREE_UNSIGNED (type);
  enum machine_mode mode;
  enum tree_code code = TREE_CODE (exp);
  optab this_optab;
  rtx subtarget, original_target;
  int ignore;
  tree context;

  /* Handle ERROR_MARK before anybody tries to access its type.  */
  if (TREE_CODE (exp) == ERROR_MARK || TREE_CODE (type) == ERROR_MARK)
    {
      op0 = CONST0_RTX (tmode);
      if (op0 != 0)
	return op0;
      return const0_rtx;
    }

  mode = TYPE_MODE (type);
  /* Use subtarget as the target for operand 0 of a binary operation.  */
  subtarget = get_subtarget (target);
  original_target = target;
  ignore = (target == const0_rtx
	    || ((code == NON_LVALUE_EXPR || code == NOP_EXPR
		 || code == CONVERT_EXPR || code == REFERENCE_EXPR
		 || code == COND_EXPR || code == VIEW_CONVERT_EXPR)
		&& TREE_CODE (type) == VOID_TYPE));

  /* If we are going to ignore this result, we need only do something
     if there is a side-effect somewhere in the expression.  If there
     is, short-circuit the most common cases here.  Note that we must
     not call expand_expr with anything but const0_rtx in case this
     is an initial expansion of a size that contains a PLACEHOLDER_EXPR.  */

  /* A discarded checked result still has an observable overflow path. */
  if (ignore && TRAP_SIGNED_ARITHMETIC_P (code, type))
    {
      ignore = 0;
      original_target = target = subtarget = NULL_RTX;
    }

  if (ignore)
    {
      if (! TREE_SIDE_EFFECTS (exp))
	return const0_rtx;

      /* Ensure we reference a volatile object even if value is ignored, but
	 don't do this if all we are doing is taking its address.  */
      if (TREE_THIS_VOLATILE (exp)
	  && TREE_CODE (exp) != FUNCTION_DECL
	  && mode != VOIDmode && mode != BLKmode
	  && modifier != EXPAND_CONST_ADDRESS)
	{
	  temp = expand_expr (exp, NULL_RTX, VOIDmode, modifier);
	  if (GET_CODE (temp) == MEM)
	    temp = copy_to_reg (temp);
	  return const0_rtx;
	}

      if (TREE_CODE_CLASS (code) == '1' || code == COMPONENT_REF
	  || code == INDIRECT_REF || code == BUFFER_REF)
	return expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode,
			    modifier);

      else if (TREE_CODE_CLASS (code) == '2' || TREE_CODE_CLASS (code) == '<'
	       || code == ARRAY_REF || code == ARRAY_RANGE_REF)
	{
	  expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode, modifier);
	  expand_expr (TREE_OPERAND (exp, 1), const0_rtx, VOIDmode, modifier);
	  return const0_rtx;
	}
      else if ((code == TRUTH_ANDIF_EXPR || code == TRUTH_ORIF_EXPR)
	       && ! TREE_SIDE_EFFECTS (TREE_OPERAND (exp, 1)))
	/* If the second operand has no side effects, just evaluate
	   the first.  */
	return expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode,
			    modifier);
      else if (code == BIT_FIELD_REF)
	{
	  expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode, modifier);
	  expand_expr (TREE_OPERAND (exp, 1), const0_rtx, VOIDmode, modifier);
	  expand_expr (TREE_OPERAND (exp, 2), const0_rtx, VOIDmode, modifier);
	  return const0_rtx;
	}

      target = 0;
    }

#ifdef MAX_INTEGER_COMPUTATION_MODE
  /* Only check stuff here if the mode we want is different from the mode
     of the expression; if it's the same, check_max_integer_computiation_mode
     will handle it.  Do we really need to check this stuff at all?  */

  if (target
      && GET_MODE (target) != mode
      && TREE_CODE (exp) != INTEGER_CST
      && TREE_CODE (exp) != PARM_DECL
      && TREE_CODE (exp) != ARRAY_REF
      && TREE_CODE (exp) != ARRAY_RANGE_REF
      && TREE_CODE (exp) != COMPONENT_REF
      && TREE_CODE (exp) != BIT_FIELD_REF
      && TREE_CODE (exp) != INDIRECT_REF
      && TREE_CODE (exp) != CALL_EXPR
      && TREE_CODE (exp) != VAR_DECL
      && TREE_CODE (exp) != RTL_EXPR)
    {
      enum machine_mode mode = GET_MODE (target);

      if (GET_MODE_CLASS (mode) == MODE_INT
	  && mode > MAX_INTEGER_COMPUTATION_MODE)
	internal_error ("unsupported wide integer operation");
    }

  if (tmode != mode
      && TREE_CODE (exp) != INTEGER_CST
      && TREE_CODE (exp) != PARM_DECL
      && TREE_CODE (exp) != ARRAY_REF
      && TREE_CODE (exp) != ARRAY_RANGE_REF
      && TREE_CODE (exp) != COMPONENT_REF
      && TREE_CODE (exp) != BIT_FIELD_REF
      && TREE_CODE (exp) != INDIRECT_REF
      && TREE_CODE (exp) != VAR_DECL
      && TREE_CODE (exp) != CALL_EXPR
      && TREE_CODE (exp) != RTL_EXPR
      && GET_MODE_CLASS (tmode) == MODE_INT
      && tmode > MAX_INTEGER_COMPUTATION_MODE)
    internal_error ("unsupported wide integer operation");

  check_max_integer_computation_mode (exp);
#endif

  /* If will do cse, generate all results into pseudo registers
     since 1) that allows cse to find more things
     and 2) otherwise cse could produce an insn the machine
     cannot support.  And exception is a CONSTRUCTOR into a multi-word
     MEM: that's much more likely to be most efficient into the MEM.  */

  if (! cse_not_expected && mode != BLKmode && target
      && (GET_CODE (target) != REG || REGNO (target) < FIRST_PSEUDO_REGISTER)
      && ! (code == CONSTRUCTOR && GET_MODE_SIZE (mode) > UNITS_PER_WORD))
    target = subtarget;

  switch (code)
    {
    case LABEL_DECL:
      {
	tree function = decl_function_context (exp);
	/* Handle using a label in a containing function.  */
	if (function != current_function_decl
	    && function != inline_function_decl && function != 0)
	  {
	    struct function *p = find_function_data (function);
	    p->expr->x_forced_labels
	      = gen_rtx_EXPR_LIST (VOIDmode, label_rtx (exp),
				   p->expr->x_forced_labels);
	  }
	else
	  {
	    if (modifier == EXPAND_INITIALIZER)
	      forced_labels = gen_rtx_EXPR_LIST (VOIDmode,
						 label_rtx (exp),
						 forced_labels);
	  }

	temp = gen_rtx_MEM (FUNCTION_MODE,
			    gen_rtx_LABEL_REF (Pmode, label_rtx (exp)));
	if (function != current_function_decl
	    && function != inline_function_decl && function != 0)
	  LABEL_REF_NONLOCAL_P (XEXP (temp, 0)) = 1;
	return temp;
      }

    case PARM_DECL:
      if (DECL_RTL (exp) == 0)
	{
	  error_with_decl (exp, "prior parameter's size depends on `%s'");
	  return CONST0_RTX (mode);
	}

      /* ... fall through ...  */

    case VAR_DECL:
      /* If a static var's type was incomplete when the decl was written,
	 but the type is complete now, lay out the decl now.  */
      if (DECL_SIZE (exp) == 0 && COMPLETE_TYPE_P (TREE_TYPE (exp))
	  && (TREE_STATIC (exp) || DECL_EXTERNAL (exp)))
	{
	  rtx value = DECL_RTL_IF_SET (exp);

	  layout_decl (exp, 0);

	  /* If the RTL was already set, update its mode and memory
	     attributes.  */
	  if (value != 0)
	    {
	      PUT_MODE (value, DECL_MODE (exp));
	      SET_DECL_RTL (exp, 0);
	      set_mem_attributes (value, exp, 1);
	      SET_DECL_RTL (exp, value);
	    }
	}

      /* ... fall through ...  */

    case FUNCTION_DECL:
    case RESULT_DECL:
      if (DECL_RTL (exp) == 0)
	abort ();

      /* Ensure variable marked as used even if it doesn't go through
	 a parser.  If it hasn't be used yet, write out an external
	 definition.  */
      if (! TREE_USED (exp))
	{
	  assemble_external (exp);
	  TREE_USED (exp) = 1;
	}

      /* Show we haven't gotten RTL for this yet.  */
      temp = 0;

      /* Handle variables inherited from containing functions.  */
      context = decl_function_context (exp);

      /* We treat inline_function_decl as an alias for the current function
	 because that is the inline function whose vars, types, etc.
	 are being merged into the current function.
	 See expand_inline_function.  */

      if (context != 0 && context != current_function_decl
	  && context != inline_function_decl
	  /* If var is static, we don't need a static chain to access it.  */
	  && ! (GET_CODE (DECL_RTL (exp)) == MEM
		&& CONSTANT_P (XEXP (DECL_RTL (exp), 0))))
	{
	  rtx addr;

	  /* Mark as non-local and addressable.  */
	  DECL_NONLOCAL (exp) = 1;
	  if (DECL_NO_STATIC_CHAIN (current_function_decl))
	    abort ();
	  (*lang_hooks.mark_addressable) (exp);
	  if (GET_CODE (DECL_RTL (exp)) != MEM)
	    abort ();
	  addr = XEXP (DECL_RTL (exp), 0);
	  if (GET_CODE (addr) == MEM)
	    addr
	      = replace_equiv_address (addr,
				       fix_lexical_addr (XEXP (addr, 0), exp));
	  else
	    addr = fix_lexical_addr (addr, exp);

	  temp = replace_equiv_address (DECL_RTL (exp), addr);
	}

      /* This is the case of an array whose size is to be determined
	 from its initializer, while the initializer is still being parsed.
	 See expand_decl.  */

      else if (GET_CODE (DECL_RTL (exp)) == MEM
	       && GET_CODE (XEXP (DECL_RTL (exp), 0)) == REG)
	temp = validize_mem (DECL_RTL (exp));

      /* If DECL_RTL is memory, we are in the normal case and either
	 the address is not valid or it is not a register and -fforce-addr
	 is specified, get the address into a register.  */

      else if (GET_CODE (DECL_RTL (exp)) == MEM
	       && modifier != EXPAND_CONST_ADDRESS
	       && modifier != EXPAND_SUM
	       && modifier != EXPAND_INITIALIZER
	       && (! memory_address_p (DECL_MODE (exp),
				       XEXP (DECL_RTL (exp), 0))
		   || (flag_force_addr
		       && GET_CODE (XEXP (DECL_RTL (exp), 0)) != REG)))
	temp = replace_equiv_address (DECL_RTL (exp),
				      copy_rtx (XEXP (DECL_RTL (exp), 0)));

      /* If we got something, return it.  But first, set the alignment
	 if the address is a register.  */
      if (temp != 0)
	{
	  if (GET_CODE (temp) == MEM && GET_CODE (XEXP (temp, 0)) == REG)
	    mark_reg_pointer (XEXP (temp, 0), DECL_ALIGN (exp));

	  return temp;
	}

      /* If the mode of DECL_RTL does not match that of the decl, it
	 must be a promoted value.  We return a SUBREG of the wanted mode,
	 but mark it so that we know that it was already extended.  */

      if (GET_CODE (DECL_RTL (exp)) == REG
	  && GET_MODE (DECL_RTL (exp)) != DECL_MODE (exp))
	{
	  /* Get the signedness used for this variable.  Ensure we get the
	     same mode we got when the variable was declared.  */
	  if (GET_MODE (DECL_RTL (exp))
	      != promote_mode (type, DECL_MODE (exp), &unsignedp, 
			       (TREE_CODE (exp) == RESULT_DECL ? 1 : 0)))
	    abort ();

	  temp = gen_lowpart_SUBREG (mode, DECL_RTL (exp));
	  SUBREG_PROMOTED_VAR_P (temp) = 1;
	  SUBREG_PROMOTED_UNSIGNED_SET (temp, unsignedp);
	  return temp;
	}

      return DECL_RTL (exp);

    case INTEGER_CST:
      /* PDP-10: take the 71-bit DImode format into account.  */
      if (TARGET_71BIT
	  && (TYPE_MAIN_VARIANT (type) == long_long_integer_type_node
	      || TYPE_MAIN_VARIANT (type) == long_long_unsigned_type_node))
	{
	  HOST_WIDE_INT i0 = TREE_INT_CST_LOW (exp);
	  HOST_WIDE_INT i1 = TREE_INT_CST_HIGH (exp);
	  HOST_WIDE_INT mask = ((HOST_WIDE_INT)1 << 35) - 1;
	  i1 = (i1 << 1) + (i0 < 0);
	  if (i1 >> (72 - HOST_BITS_PER_WIDE_INT) != 0
	      && i1 >> (72 - HOST_BITS_PER_WIDE_INT) != -1)
	    {
	      if (i1 >= 0)
		i1 &= ((HOST_WIDE_INT)1 << (72 - HOST_BITS_PER_WIDE_INT)) - 1;
	      else
		{
		  i1 <<= 72 - HOST_BITS_PER_WIDE_INT;
		  i1 >>= 72 - HOST_BITS_PER_WIDE_INT;
		}
	    }
	  i0 = (i0 & mask) + ((i0 & ~mask) << 1);
	  if (i1 & ((HOST_WIDE_INT)1 << (71 - HOST_BITS_PER_WIDE_INT)))
	    i0 |= (HOST_WIDE_INT)1 << 35;
	  temp = immed_double_const (i0, i1, mode);
	}
      else
	temp = immed_double_const (TREE_INT_CST_LOW (exp),
				   TREE_INT_CST_HIGH (exp), mode);

      /* ??? If overflow is set, fold will have done an incomplete job,
	 which can result in (plus xx (const_int 0)), which can get
	 simplified by validate_replace_rtx during virtual register
	 instantiation, which can result in unrecognizable insns.
	 Avoid this by forcing all overflows into registers.  */
      if (TREE_CONSTANT_OVERFLOW (exp)
	  && modifier != EXPAND_INITIALIZER)
	temp = force_reg (mode, temp);

      return temp;

    case CONST_DECL:
      return expand_expr (DECL_INITIAL (exp), target, VOIDmode, 0);

    case REAL_CST:
      /* If optimized, generate immediate CONST_DOUBLE
	 which will be turned into memory by reload if necessary.

	 We used to force a register so that loop.c could see it.  But
	 this does not allow gen_* patterns to perform optimizations with
	 the constants.  It also produces two insns in cases like "x = 1.0;".
	 On most machines, floating-point constants are not permitted in
	 many insns, so we'd end up copying it to a register in any case.

	 Now, we do the copying in expand_binop, if appropriate.  */
      return immed_real_const (exp);

    case COMPLEX_CST:
    case STRING_CST:
      if (! TREE_CST_RTL (exp))
	output_constant_def (exp, 1);

      /* TREE_CST_RTL probably contains a constant address.
	 On RISC machines where a constant address isn't valid,
	 make some insns to get that address into a register.  */
      if (GET_CODE (TREE_CST_RTL (exp)) == MEM
	  && modifier != EXPAND_CONST_ADDRESS
	  && modifier != EXPAND_INITIALIZER
	  && modifier != EXPAND_SUM
	  && (! memory_address_p (mode, XEXP (TREE_CST_RTL (exp), 0))
	      || (flag_force_addr
		  && GET_CODE (XEXP (TREE_CST_RTL (exp), 0)) != REG)))
	return replace_equiv_address (TREE_CST_RTL (exp),
				      copy_rtx (XEXP (TREE_CST_RTL (exp), 0)));
      return TREE_CST_RTL (exp);

    case EXPR_WITH_FILE_LOCATION:
      {
	rtx to_return;
	const char *saved_input_filename = input_filename;
	int saved_lineno = lineno;
	input_filename = EXPR_WFL_FILENAME (exp);
	lineno = EXPR_WFL_LINENO (exp);
	if (EXPR_WFL_EMIT_LINE_NOTE (exp))
	  emit_line_note (input_filename, lineno);
	/* Possibly avoid switching back and forth here.  */
	to_return = expand_expr (EXPR_WFL_NODE (exp), target, tmode, modifier);
	input_filename = saved_input_filename;
	lineno = saved_lineno;
	return to_return;
      }

    case SAVE_EXPR:
      context = decl_function_context (exp);

      /* If this SAVE_EXPR was at global context, assume we are an
	 initialization function and move it into our context.  */
      if (context == 0)
	SAVE_EXPR_CONTEXT (exp) = current_function_decl;

      /* We treat inline_function_decl as an alias for the current function
	 because that is the inline function whose vars, types, etc.
	 are being merged into the current function.
	 See expand_inline_function.  */
      if (context == current_function_decl || context == inline_function_decl)
	context = 0;

      /* If this is non-local, handle it.  */
      if (context)
	{
	  /* The following call just exists to abort if the context is
	     not of a containing function.  */
	  find_function_data (context);

	  temp = SAVE_EXPR_RTL (exp);
	  if (temp && GET_CODE (temp) == REG)
	    {
	      put_var_into_stack (exp);
	      temp = SAVE_EXPR_RTL (exp);
	    }
	  if (temp == 0 || GET_CODE (temp) != MEM)
	    abort ();
	  return
	    replace_equiv_address (temp,
				   fix_lexical_addr (XEXP (temp, 0), exp));
	}
      if (SAVE_EXPR_RTL (exp) == 0)
	{
	  if (mode == VOIDmode)
	    temp = const0_rtx;
	  else
	    temp = assign_temp (build_qualified_type (type,
						      (TYPE_QUALS (type)
						       | TYPE_QUAL_CONST)),
				3, 0, 0);

	  SAVE_EXPR_RTL (exp) = temp;
	  if (!optimize && GET_CODE (temp) == REG)
	    save_expr_regs = gen_rtx_EXPR_LIST (VOIDmode, temp,
						save_expr_regs);

	  /* If the mode of TEMP does not match that of the expression, it
	     must be a promoted value.  We pass store_expr a SUBREG of the
	     wanted mode but mark it so that we know that it was already
	     extended.  Note that `unsignedp' was modified above in
	     this case.  */

	  if (GET_CODE (temp) == REG && GET_MODE (temp) != mode)
	    {
	      temp = gen_lowpart_SUBREG (mode, SAVE_EXPR_RTL (exp));
	      SUBREG_PROMOTED_VAR_P (temp) = 1;
	      SUBREG_PROMOTED_UNSIGNED_SET (temp, unsignedp);
	    }

	  if (temp == const0_rtx)
	    expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode, 0);
	  else
	    store_expr (TREE_OPERAND (exp, 0), temp, 0);

	  TREE_USED (exp) = 1;
	}

      /* If the mode of SAVE_EXPR_RTL does not match that of the expression, it
	 must be a promoted value.  We return a SUBREG of the wanted mode,
	 but mark it so that we know that it was already extended.  */

      if (GET_CODE (SAVE_EXPR_RTL (exp)) == REG
	  && GET_MODE (SAVE_EXPR_RTL (exp)) != mode)
	{
	  /* Compute the signedness and make the proper SUBREG.  */
	  promote_mode (type, mode, &unsignedp, 0);
	  temp = gen_lowpart_SUBREG (mode, SAVE_EXPR_RTL (exp));
	  SUBREG_PROMOTED_VAR_P (temp) = 1;
	  SUBREG_PROMOTED_UNSIGNED_SET (temp, unsignedp);
	  return temp;
	}

      return SAVE_EXPR_RTL (exp);

    case UNSAVE_EXPR:
      {
	rtx temp;
	temp = expand_expr (TREE_OPERAND (exp, 0), target, tmode, modifier);
	TREE_OPERAND (exp, 0)
	  = (*lang_hooks.unsave_expr_now) (TREE_OPERAND (exp, 0));
	return temp;
      }

    case PLACEHOLDER_EXPR:
      {
	tree old_list = placeholder_list;
	tree placeholder_expr = 0;

	exp = find_placeholder (exp, &placeholder_expr);
	if (exp == 0)
	  abort ();

	placeholder_list = TREE_CHAIN (placeholder_expr);
	temp = expand_expr (exp, original_target, tmode, modifier);
	placeholder_list = old_list;
	return temp;
      }

      /* We can't find the object or there was a missing WITH_RECORD_EXPR.  */
      abort ();

    case WITH_RECORD_EXPR:
      /* Put the object on the placeholder list, expand our first operand,
	 and pop the list.  */
      placeholder_list = tree_cons (TREE_OPERAND (exp, 1), NULL_TREE,
				    placeholder_list);
      target = expand_expr (TREE_OPERAND (exp, 0), original_target, tmode,
			    modifier);
      placeholder_list = TREE_CHAIN (placeholder_list);
      return target;

    case GOTO_EXPR:
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == LABEL_DECL)
	expand_goto (TREE_OPERAND (exp, 0));
      else
	expand_computed_goto (TREE_OPERAND (exp, 0));
      return const0_rtx;

    case EXIT_EXPR:
      expand_exit_loop_if_false (NULL,
				 invert_truthvalue (TREE_OPERAND (exp, 0)));
      return const0_rtx;

    case LABELED_BLOCK_EXPR:
      if (LABELED_BLOCK_BODY (exp))
	expand_expr_stmt_value (LABELED_BLOCK_BODY (exp), 0, 1);
      /* Should perhaps use expand_label, but this is simpler and safer.  */
      do_pending_stack_adjust ();
      emit_label (label_rtx (LABELED_BLOCK_LABEL (exp)));
      return const0_rtx;

    case EXIT_BLOCK_EXPR:
      if (EXIT_BLOCK_RETURN (exp))
	sorry ("returned value in block_exit_expr");
      expand_goto (LABELED_BLOCK_LABEL (EXIT_BLOCK_LABELED_BLOCK (exp)));
      return const0_rtx;

    case LOOP_EXPR:
      push_temp_slots ();
      expand_start_loop (1);
      expand_expr_stmt_value (TREE_OPERAND (exp, 0), 0, 1);
      expand_end_loop ();
      pop_temp_slots ();

      return const0_rtx;

    case BIND_EXPR:
      {
	tree vars = TREE_OPERAND (exp, 0);
	int vars_need_expansion = 0;

	/* Need to open a binding contour here because
	   if there are any cleanups they must be contained here.  */
	expand_start_bindings (2);

	/* Mark the corresponding BLOCK for output in its proper place.  */
	if (TREE_OPERAND (exp, 2) != 0
	    && ! TREE_USED (TREE_OPERAND (exp, 2)))
	  (*lang_hooks.decls.insert_block) (TREE_OPERAND (exp, 2));

	/* If VARS have not yet been expanded, expand them now.  */
	while (vars)
	  {
	    if (!DECL_RTL_SET_P (vars))
	      {
		vars_need_expansion = 1;
		expand_decl (vars);
	      }
	    expand_decl_init (vars);
	    vars = TREE_CHAIN (vars);
	  }

	temp = expand_expr (TREE_OPERAND (exp, 1), target, tmode, modifier);

	expand_end_bindings (TREE_OPERAND (exp, 0), 0, 0);

	return temp;
      }

    case RTL_EXPR:
      if (RTL_EXPR_SEQUENCE (exp))
	{
	  if (RTL_EXPR_SEQUENCE (exp) == const0_rtx)
	    abort ();
	  emit_insns (RTL_EXPR_SEQUENCE (exp));
	  RTL_EXPR_SEQUENCE (exp) = const0_rtx;
	}
      preserve_rtl_expr_result (RTL_EXPR_RTL (exp));
      free_temps_for_rtl_expr (exp);
      return RTL_EXPR_RTL (exp);

    case CONSTRUCTOR:
      /* If we don't need the result, just ensure we evaluate any
	 subexpressions.  */
      if (ignore)
	{
	  tree elt;

	  for (elt = CONSTRUCTOR_ELTS (exp); elt; elt = TREE_CHAIN (elt))
	    expand_expr (TREE_VALUE (elt), const0_rtx, VOIDmode, 0);

	  return const0_rtx;
	}

      /* All elts simple constants => refer to a constant in memory.  But
	 if this is a non-BLKmode mode, let it store a field at a time
	 since that should make a CONST_INT or CONST_DOUBLE when we
	 fold.  Likewise, if we have a target we can use, it is best to
	 store directly into the target unless the type is large enough
	 that memcpy will be used.  If we are making an initializer and
	 all operands are constant, put it in memory as well.  */
      else if ((TREE_STATIC (exp)
		&& ((mode == BLKmode
		     && ! (target != 0 && safe_from_p (target, exp, 1)))
		    || TREE_ADDRESSABLE (exp)
		    || (host_integerp (TYPE_SIZE_UNIT (type), 1)
			&& (! MOVE_BY_PIECES_P
			    (tree_low_cst (TYPE_SIZE_UNIT (type), 1),
			     TYPE_ALIGN (type)))
			&& ! mostly_zeros_p (exp))))
	       || (modifier == EXPAND_INITIALIZER && TREE_CONSTANT (exp)))
	{
	  rtx constructor = output_constant_def (exp, 1);

	  if (modifier != EXPAND_CONST_ADDRESS
	      && modifier != EXPAND_INITIALIZER
	      && modifier != EXPAND_SUM)
	    constructor = validize_mem (constructor);

	  return constructor;
	}
      else
	{
	  /* Handle calls that pass values in multiple non-contiguous
	     locations.  The Irix 6 ABI has examples of this.  */
	  if (target == 0 || ! safe_from_p (target, exp, 1)
	      || GET_CODE (target) == PARALLEL)
	    target
	      = assign_temp (build_qualified_type (type,
						   (TYPE_QUALS (type)
						    | (TREE_READONLY (exp)
						       * TYPE_QUAL_CONST))),
			     0, TREE_ADDRESSABLE (exp), 1);

	  store_constructor (exp, target, 0,
			     int_size_in_bytes (TREE_TYPE (exp)));
	  return target;
	}

    case INDIRECT_REF:
      {
	tree exp1 = TREE_OPERAND (exp, 0);
	tree index;
	tree string = string_constant (exp1, &index);

	/* Try to optimize reads from const strings.  */
 	if (string
 	    && TREE_CODE (string) == STRING_CST
 	    && TREE_CODE (index) == INTEGER_CST
	    && compare_tree_int (index, 0) >= 0
	    && compare_tree_int (index, string_read_length (string)) < 0
 	    && GET_MODE_CLASS (mode) == MODE_INT
 	    && GET_MODE_SIZE (mode) == 1
	    && modifier != EXPAND_WRITE)
	  return gen_int_mode (string_read_char (string,
					 TREE_INT_CST_LOW (index)), mode);

#if REAL_BITS_PER_UNIT == 36
        if (TARGET_EXTENDED && INTEGRAL_TYPE_P (type)
            && TYPE_PRECISION (type) == 16
            && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
          return convert_modes (mode, SImode,
                     pdp10_global_exact16_access (exp, NULL_RTX, NULL_RTX),
                     TREE_UNSIGNED (type));
        if (pdp10_exact32_type_p (type)
            && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
          return pdp10_exact32_access (exp, NULL_RTX, NULL_RTX);
#endif

	op0 = expand_expr (exp1, NULL_RTX, VOIDmode, EXPAND_SUM);
	op0 = memory_address (mode, op0);
	temp = gen_rtx_MEM (mode, op0);
	set_mem_attributes (temp, exp, 0);

	/* If we are writing to this object and its type is a record with
	   readonly fields, we must mark it as readonly so it will
	   conflict with readonly references to those fields.  */
	if (modifier == EXPAND_WRITE && readonly_fields_p (type))
	  RTX_UNCHANGING_P (temp) = 1;

	return temp;
      }

    case ARRAY_REF:
      if (TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0))) != ARRAY_TYPE)
	abort ();
#if REAL_BITS_PER_UNIT == 36
      if (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM)
        {
          rtx mem = pdp10_native_subword_mem (exp);
          if (mem)
            return pdp10_native_subword_load (mem, type, mode);
        }
      if (TARGET_EXTENDED && code == ARRAY_REF
          && pdp10_exact32_type_p (type)
          && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
        {
          rtx ptr = pdp10_global_exact_address (exp, 0);
          if (ptr) return pdp10_exact32_access (exp, ptr, NULL_RTX);
        }
      if (TARGET_EXTENDED && code == ARRAY_REF
          && INTEGRAL_TYPE_P (type) && TYPE_PRECISION (type) == 16
          && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
        {
          rtx ptr = pdp10_global_exact_address (exp, 0);
          if (ptr)
            return convert_modes (mode, SImode,
                       pdp10_global_exact16_access (exp, ptr, NULL_RTX),
                       TREE_UNSIGNED (type));
        }
      if (TARGET_EXTENDED && modifier != EXPAND_CONST_ADDRESS
          && modifier != EXPAND_INITIALIZER)
        {
          rtx mem = pdp10_global_native_ref_mem (exp);
          if (mem != NULL_RTX)
            return mem;
        }
      if (modifier == EXPAND_NORMAL)
        {
          HOST_WIDE_INT p, w;
          tree dynamic;
          int volatilep = 0;
          int byte_stride;
          tree root = pdp10_packed_access_ref (exp, &p, &w, &dynamic, &byte_stride);
          if (!root)
            {
              root = pdp10_native_record_decl_ref (exp, &p, &w, &dynamic, &volatilep);
              if (root)
                return convert_modes (mode, SImode,
                         pdp10_packed_scalar_load (pdp10_native_record_mem (root, dynamic, volatilep, 0),
                                                  p, w, TREE_UNSIGNED (type)),
                         TREE_UNSIGNED (type));
            }
          if (root)
            {
              rtx mem;
              if (w > BITS_PER_WORD)
                {
                  if (dynamic || TREE_CODE (root) == INDIRECT_REF)
                    return pdp10_indirect_packed_scalar
                             (root, dynamic, byte_stride, p, w,
                              TREE_UNSIGNED (type), NULL_RTX,
                              TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root),
                              TYPE_MODE (type));
                  mem = expand_expr (root, NULL_RTX, VOIDmode, EXPAND_NORMAL);
                  if (GET_CODE (mem) == MEM)
                    {
                      if (TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root))
                        {
                          mem = copy_rtx (mem);
                          MEM_VOLATILE_P (mem) = 1;
                        }
                      if (w == 2 * BITS_PER_WORD)
                        return pdp10_packed_pair_access
                          (pdp10_aggregate_word_mem (mem), p, NULL_RTX, NULL_RTX,
                           TYPE_MODE (type));
                      return pdp10_packed_wide_field_access
                        (pdp10_aggregate_word_mem (mem), p, NULL_RTX, w,
                         TREE_UNSIGNED (type), NULL_RTX);
                    }
                }
              else if (dynamic || TREE_CODE (root) == INDIRECT_REF)
                return pdp10_packed_scalar_value (mode,
                         pdp10_indirect_packed_scalar (root, dynamic, byte_stride, p, w,
                                                    TREE_UNSIGNED (type), NULL_RTX,
                                                    TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root),
                                                    SImode),
                         TREE_UNSIGNED (type));
              mem = expand_expr (root, NULL_RTX, VOIDmode,
                    TARGET_166 && !TARGET_EXTENDED && optimize_size
                    && w == BITS_PER_WORD && p % BITS_PER_WORD == 18
                    && TREE_CODE (root) == VAR_DECL
                    && (TREE_STATIC (root) || DECL_EXTERNAL (root))
                    && !TREE_THIS_VOLATILE (exp) && !TREE_THIS_VOLATILE (root)
                    ? EXPAND_CONST_ADDRESS : EXPAND_NORMAL);
              if (w <= BITS_PER_WORD && GET_CODE (mem) == MEM)
                {
                  mem = pdp10_aggregate_word_mem (mem);
                  if (TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root))
                    {
                      mem = copy_rtx (mem);
                      MEM_VOLATILE_P (mem) = 1;
                    }
                  return pdp10_packed_scalar_value (mode,
                           pdp10_packed_scalar_load (mem, p, w,
                                                    TREE_UNSIGNED (type)),
                           TREE_UNSIGNED (type));
                }
            }
        }
#endif

#if REAL_BITS_PER_UNIT == 36
      /* Direct access to packed exact16 array fields must keep the exact bit
         address.  Build &field[0] as the established S=1 logical pointer,
         materialize it, then use target byte-pointer arithmetic for INDEX. */
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
          && TREE_CODE (TREE_TYPE (exp)) == INTEGER_TYPE
          && TYPE_PRECISION (TREE_TYPE (exp)) == 16)
        {
          tree array_ref = TREE_OPERAND (exp, 0);
          tree field = TREE_OPERAND (array_ref, 1);
          tree record = TREE_OPERAND (array_ref, 0);
          tree record_type = TREE_TYPE (record);

          if (field != NULL_TREE && TREE_CODE (field) == FIELD_DECL
              && (DECL_PACKED (field)
                  || (record_type != NULL_TREE
                      && (TREE_CODE (record_type) == RECORD_TYPE
                          || TREE_CODE (record_type) == UNION_TYPE)
                      && TYPE_PACKED (record_type))))
            {
              tree domain = TYPE_DOMAIN (TREE_TYPE (array_ref));
              tree low = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
              tree first = build (ARRAY_REF, TREE_TYPE (exp), array_ref, low);
              tree ptype = build_pointer_type (TREE_TYPE (exp));
              tree aexp = build1 (ADDR_EXPR, ptype, first);
              rtx base = pdp10_expand_ADDR_EXP
                (aexp, ptype, NULL_RTX, 0, modifier);

              if (base != NULL_RTX)
                {
                  rtx ptr = force_reg (Pmode, base);
                  rtx idx = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX,
                                         Pmode, EXPAND_NORMAL);
                  rtx addr;

                  if (!register_operand (idx, Pmode)
                      && GET_CODE (idx) != CONST_INT)
                    idx = force_reg (Pmode, idx);
                  addr = pdp10_expand_addbp_elements (TREE_TYPE (exp), NULL_RTX,
                                              ptr, idx);
                  temp = gen_rtx_MEM (mode, memory_address (mode, addr));
                  set_mem_attributes (temp, exp, 0);
                  return temp;
                }
            }
        }
#endif

      {
	tree array = TREE_OPERAND (exp, 0);
	tree domain = TYPE_DOMAIN (TREE_TYPE (array));
	tree low_bound = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
	tree index = convert (sizetype, TREE_OPERAND (exp, 1));
	HOST_WIDE_INT i;

	/* Optimize the special-case of a zero lower bound.

	   We convert the low_bound to sizetype to avoid some problems
	   with constant folding.  (E.g. suppose the lower bound is 1,
	   and its mode is QI.  Without the conversion,  (ARRAY
	   +(INDEX-(unsigned char)1)) becomes ((ARRAY+(-(unsigned char)1))
	   +INDEX), which becomes (ARRAY+255+INDEX).  Oops!)  */

	if (! integer_zerop (low_bound))
	  index = size_diffop (index, convert (sizetype, low_bound));

	/* Fold an expression like: "foo"[2].
	   This is not done in fold so it won't happen inside &.
	   Don't fold if this is for wide characters since it's too
	   difficult to do correctly and this is a very rare case.  */

	if (modifier != EXPAND_CONST_ADDRESS && modifier != EXPAND_INITIALIZER
	    && TREE_CODE (array) == STRING_CST
	    && TREE_CODE (index) == INTEGER_CST
	    && compare_tree_int (index, 0) >= 0
	    && compare_tree_int (index, string_read_length (array)) < 0
	    && GET_MODE_CLASS (mode) == MODE_INT
	    && GET_MODE_SIZE (mode) == 1)
	  return gen_int_mode (string_read_char (array, TREE_INT_CST_LOW (index)), mode);

	/* If this is a constant index into a constant array,
	   just get the value from the array.  Handle both the cases when
	   we have an explicit constructor and when our operand is a variable
	   that was declared const.  */

	if (modifier != EXPAND_CONST_ADDRESS && modifier != EXPAND_INITIALIZER
	    && TREE_CODE (array) == CONSTRUCTOR && ! TREE_SIDE_EFFECTS (array)
	    && TREE_CODE (index) == INTEGER_CST
	    && 0 > compare_tree_int (index,
				     list_length (CONSTRUCTOR_ELTS
						  (TREE_OPERAND (exp, 0)))))
	  {
	    tree elem;

	    for (elem = CONSTRUCTOR_ELTS (TREE_OPERAND (exp, 0)),
		 i = TREE_INT_CST_LOW (index);
		 elem != 0 && i != 0; i--, elem = TREE_CHAIN (elem))
	      ;

	    if (elem)
	      return expand_expr (fold (TREE_VALUE (elem)), target, tmode,
				  modifier);
	  }

	else if (optimize >= 1
		 && modifier != EXPAND_CONST_ADDRESS
		 && modifier != EXPAND_INITIALIZER
		 && TREE_READONLY (array) && ! TREE_SIDE_EFFECTS (array)
		 && TREE_CODE (array) == VAR_DECL && DECL_INITIAL (array)
		 && TREE_CODE (DECL_INITIAL (array)) != ERROR_MARK)
	  {
	    if (TREE_CODE (index) == INTEGER_CST)
	      {
		tree init = DECL_INITIAL (array);

		if (TREE_CODE (init) == CONSTRUCTOR)
		  {
		    tree elem;

		    for (elem = CONSTRUCTOR_ELTS (init);
			 (elem
			  && !tree_int_cst_equal (TREE_PURPOSE (elem), index));
			 elem = TREE_CHAIN (elem))
		      ;

		    if (elem && !TREE_SIDE_EFFECTS (TREE_VALUE (elem)))
		      return expand_expr (fold (TREE_VALUE (elem)), target,
					  tmode, modifier);
		  }
		else if (TREE_CODE (init) == STRING_CST
			 && compare_tree_int (index, 0) >= 0
			 && 0 > compare_tree_int (index,
						  string_read_length (init)))
		  {
		    tree type = TREE_TYPE (TREE_TYPE (init));
		    enum machine_mode mode = TYPE_MODE (type);

		    if (GET_MODE_CLASS (mode) == MODE_INT
			&& GET_MODE_SIZE (mode) == 1)
		      return gen_int_mode (string_read_char (init, TREE_INT_CST_LOW (index)), mode);
		  }
	      }
	  }
      }
      /* Fall through.  */

    case COMPONENT_REF:
    case BIT_FIELD_REF:
    case ARRAY_RANGE_REF:
#if REAL_BITS_PER_UNIT == 36
      if (code == COMPONENT_REF
          && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
        {
          rtx mem = pdp10_native_subword_mem (exp);
          if (mem)
            return pdp10_native_subword_load (mem, type, mode);
        }
      if (TARGET_EXTENDED && code == COMPONENT_REF
          && pdp10_exact32_type_p (type)
          && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
        {
          rtx ptr = pdp10_global_exact_address (exp, 0);
          if (ptr) return pdp10_exact32_access (exp, ptr, NULL_RTX);
        }
      if (TARGET_EXTENDED && code == COMPONENT_REF
          && INTEGRAL_TYPE_P (type) && TYPE_PRECISION (type) == 16
          && (modifier == EXPAND_NORMAL || modifier == EXPAND_SUM))
        {
          rtx ptr = pdp10_global_exact_address (exp, 0);
          if (ptr)
            return convert_modes (mode, SImode,
                       pdp10_global_exact16_access (exp, ptr, NULL_RTX),
                       TREE_UNSIGNED (type));
        }
      if (TARGET_EXTENDED && code == COMPONENT_REF
          && modifier != EXPAND_CONST_ADDRESS && modifier != EXPAND_INITIALIZER)
        {
          rtx mem = pdp10_global_native_ref_mem (exp);
          if (mem != NULL_RTX)
            return mem;
        }
      /* A packed pointer used as an address is still a scalar value.
         For a fixed nonvolatile halfword-crossing field, use the same
         physical join as for an ordinary value expression. */
      if (TARGET_166 && !TARGET_EXTENDED && (optimize_size || optimize >= 2)
          && modifier == EXPAND_SUM && TREE_CODE (type) == POINTER_TYPE
          && !TREE_THIS_VOLATILE (exp))
        {
          HOST_WIDE_INT p, w;
          tree dynamic, root;
          int byte_stride;
          root = pdp10_packed_access_ref (exp, &p, &w, &dynamic, &byte_stride);
          if (root && TREE_CODE (root) == VAR_DECL && !dynamic
              && (TREE_STATIC (root) || DECL_EXTERNAL (root))
              && !TREE_THIS_VOLATILE (root)
              && w == BITS_PER_WORD && p % BITS_PER_WORD == 18)
            {
              rtx mem = expand_expr (root, NULL_RTX, VOIDmode,
                                     EXPAND_CONST_ADDRESS);
              if (GET_CODE (mem) == MEM)
                return pdp10_packed_scalar_value (mode,
                         pdp10_packed_scalar_load
                           (pdp10_aggregate_word_mem (mem), p, w, 1), 1);
            }
        }
      if (modifier == EXPAND_NORMAL)
        {
          HOST_WIDE_INT p, w;
          tree dynamic;
          int volatilep = 0;
          int byte_stride;
          tree root = pdp10_packed_access_ref (exp, &p, &w, &dynamic, &byte_stride);
          if (!root)
            {
              root = pdp10_native_record_decl_ref (exp, &p, &w, &dynamic, &volatilep);
              if (root)
                return convert_modes (mode, SImode,
                         pdp10_packed_scalar_load (pdp10_native_record_mem (root, dynamic, volatilep, 0),
                                                  p, w, TREE_UNSIGNED (type)),
                         TREE_UNSIGNED (type));
            }
          if (root)
            {
              rtx mem;
              if (w > BITS_PER_WORD)
                {
                  if (dynamic || TREE_CODE (root) == INDIRECT_REF)
                    return pdp10_indirect_packed_scalar
                             (root, dynamic, byte_stride, p, w,
                              TREE_UNSIGNED (type), NULL_RTX,
                              TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root),
                              TYPE_MODE (type));
                  mem = expand_expr (root, NULL_RTX, VOIDmode, EXPAND_NORMAL);
                  if (GET_CODE (mem) == MEM)
                    {
                      if (TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root))
                        {
                          mem = copy_rtx (mem);
                          MEM_VOLATILE_P (mem) = 1;
                        }
                      if (w == 2 * BITS_PER_WORD)
                        return pdp10_packed_pair_access
                          (pdp10_aggregate_word_mem (mem), p, NULL_RTX, NULL_RTX,
                           TYPE_MODE (type));
                      return pdp10_packed_wide_field_access
                        (pdp10_aggregate_word_mem (mem), p, NULL_RTX, w,
                         TREE_UNSIGNED (type), NULL_RTX);
                    }
                }
              else if (dynamic || TREE_CODE (root) == INDIRECT_REF)
                {
                  int unsignedp = code == BIT_FIELD_REF
                    ? TREE_UNSIGNED (exp) : TREE_UNSIGNED (type);
                  return pdp10_packed_scalar_value (mode,
                           pdp10_indirect_packed_scalar
                             (root, dynamic, byte_stride, p, w, unsignedp,
                              NULL_RTX,
                              TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root),
                              SImode), unsignedp);
                }
              mem = expand_expr (root, NULL_RTX, VOIDmode,
                    TARGET_166 && !TARGET_EXTENDED && optimize_size
                    && w == BITS_PER_WORD && p % BITS_PER_WORD == 18
                    && TREE_CODE (root) == VAR_DECL
                    && (TREE_STATIC (root) || DECL_EXTERNAL (root))
                    && !TREE_THIS_VOLATILE (exp) && !TREE_THIS_VOLATILE (root)
                    ? EXPAND_CONST_ADDRESS : EXPAND_NORMAL);
              if (w <= BITS_PER_WORD && GET_CODE (mem) == MEM)
                {
                  mem = pdp10_aggregate_word_mem (mem);
                  if (TREE_THIS_VOLATILE (exp) || TREE_THIS_VOLATILE (root))
                    {
                      mem = copy_rtx (mem);
                      MEM_VOLATILE_P (mem) = 1;
                    }
                  return pdp10_packed_scalar_value (mode,
                           pdp10_packed_scalar_load (mem, p, w,
                                                    TREE_UNSIGNED (type)),
                           TREE_UNSIGNED (type));
                }
            }
        }
#endif
#if REAL_BITS_PER_UNIT == 36
      /* On the PDP-10 a pointer into a byte-packed record carries its
         current 9-bit byte position in the pointer's P/S field.  The
         generic component expander loses that position by exposing all
         fields as word-addressed MEMs with only MEM_OFFSET metadata.
         CSE can then merge p->a, p->b and p->c before final output.
         Form the true field address here, while the tree still retains
         the base pointer and field identity.  The write-side path above
         builds the corresponding MEM.  Other record accesses retain
         their established expansion.  */
      if (code == COMPONENT_REF
          && modifier != EXPAND_CONST_ADDRESS
          && modifier != EXPAND_INITIALIZER
          && !TREE_THIS_VOLATILE (exp)
          && TREE_CODE (TREE_TYPE (exp)) == INTEGER_TYPE
          && TYPE_PRECISION (TREE_TYPE (exp)) == BITS_PER_UNIT
          && (TREE_CODE (TREE_OPERAND (exp, 0)) == INDIRECT_REF
              || (TREE_CODE (TREE_OPERAND (exp, 0)) == ARRAY_REF
                  && TREE_CODE (TREE_OPERAND
                                (TREE_OPERAND (exp, 0), 0)) == VAR_DECL
                  && TREE_CONSTANT (TREE_OPERAND
                                    (TREE_OPERAND (exp, 0), 1))))
          && TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == RECORD_TYPE
          && TYPE_PACKED (TREE_TYPE (TREE_OPERAND (exp, 0)))
          && pdp10_bytesize (TREE_TYPE (TREE_OPERAND (exp, 0)))
             == BITS_PER_UNIT)
        {
          tree ptype = build_pointer_type (TREE_TYPE (exp));
          tree aexp = build1 (ADDR_EXPR, ptype, exp);
          rtx address = pdp10_expand_ADDR_EXP (aexp, ptype, NULL_RTX,
                                               0, modifier);

          if (address != NULL_RTX)
            {
              rtx byte = gen_rtx_MEM (QImode,
                                      memory_address (QImode, address));
              /* The address already denotes the exact byte.  In
                 particular, do not attach the old word-relative
                 MEM_EXPR and alignment to this MEM.  */
              set_mem_align (byte, BITS_PER_UNIT);
              return byte;
            }
        }
#endif
      /* If the operand is a CONSTRUCTOR, we can just extract the
	 appropriate field if it is present.  Don't do this if we have
	 already written the data since we want to refer to that copy
	 and varasm.c assumes that's what we'll do.  */
      if (code == COMPONENT_REF
	  && TREE_CODE (TREE_OPERAND (exp, 0)) == CONSTRUCTOR
	  && TREE_CST_RTL (TREE_OPERAND (exp, 0)) == 0)
	{
	  tree elt;

	  for (elt = CONSTRUCTOR_ELTS (TREE_OPERAND (exp, 0)); elt;
	       elt = TREE_CHAIN (elt))
	    if (TREE_PURPOSE (elt) == TREE_OPERAND (exp, 1)
		/* We can normally use the value of the field in the
		   CONSTRUCTOR.  However, if this is a bitfield in
		   an integral mode that we can fit in a HOST_WIDE_INT,
		   we must mask only the number of bits in the bitfield,
		   since this is done implicitly by the constructor.  If
		   the bitfield does not meet either of those conditions,
		   we can't do this optimization.  */
		&& (! DECL_BIT_FIELD (TREE_PURPOSE (elt))
		    || ((GET_MODE_CLASS (DECL_MODE (TREE_PURPOSE (elt)))
			 == MODE_INT)
			&& (GET_MODE_BITSIZE (DECL_MODE (TREE_PURPOSE (elt)))
			    <= HOST_BITS_PER_WIDE_INT))))
	      {
		op0 = expand_expr (TREE_VALUE (elt), target, tmode, modifier);
		if (DECL_BIT_FIELD (TREE_PURPOSE (elt)))
		  {
		    HOST_WIDE_INT bitsize
		      = TREE_INT_CST_LOW (DECL_SIZE (TREE_PURPOSE (elt)));
		    enum machine_mode imode
		      = TYPE_MODE (TREE_TYPE (TREE_PURPOSE (elt)));

		    if (TREE_UNSIGNED (TREE_TYPE (TREE_PURPOSE (elt))))
		      {
			op1 = GEN_INT (((HOST_WIDE_INT) 1 << bitsize) - 1);
			op0 = expand_and (imode, op0, op1, target);
		      }
		    else
		      {
			tree count
			  = build_int_2 (GET_MODE_BITSIZE (imode) - bitsize,
					 0);

			op0 = expand_shift (LSHIFT_EXPR, imode, op0, count,
					    target, 0);
			op0 = expand_shift (RSHIFT_EXPR, imode, op0, count,
					    target, 0);
		      }
		  }

		return op0;
	      }
	}

      {
	enum machine_mode mode1;
	HOST_WIDE_INT bitsize, bitpos;
	tree offset;
	int volatilep = 0;
	tree tem = get_inner_reference (exp, &bitsize, &bitpos, &offset,
					&mode1, &unsignedp, &volatilep);
	rtx orig_op0;

	/* If we got back the original object, something is wrong.  Perhaps
	   we are evaluating an expression too early.  In any event, don't
	   infinitely recurse.  */
	if (tem == exp)
	  abort ();

	/* If TEM's type is a union of variable size, pass TARGET to the inner
	   computation, since it will need a temporary and TARGET is known
	   to have to do.  This occurs in unchecked conversion in Ada.  */

	orig_op0 = op0
	  = expand_expr (tem,
			 (TREE_CODE (TREE_TYPE (tem)) == UNION_TYPE
			  && (TREE_CODE (TYPE_SIZE (TREE_TYPE (tem)))
			      != INTEGER_CST)
			  ? target : NULL_RTX),
			 VOIDmode,
			 (modifier == EXPAND_INITIALIZER
			  || modifier == EXPAND_CONST_ADDRESS)
			 ? modifier : EXPAND_NORMAL);

      /* PDP-10: in extended mode, the top bits of a struct pointer
	 which is a byte pointer must be cleared before using it as a
	 word pointer, or else local addressing will occur.  */
      if (TREE_CODE (exp) == COMPONENT_REF
	  && pdp10_bytesize (TREE_TYPE (TREE_OPERAND (exp, 0))) < BITS_PER_WORD
	  && GET_CODE (op0) == MEM
	  && (bitsize >= BITS_PER_WORD || MEM_ALIGN (op0) >= BITS_PER_WORD)
	  && TARGET_EXTENDED
	  && ! CONSTANT_ADDRESS_P (XEXP (op0, 0)))
	{
	  rtx tmp = gen_reg_rtx (Pmode);
	  if (GET_CODE (XEXP (op0, 0)) == REG)
	    emit_move_insn (tmp, XEXP (op0, 0));
	  else if (GET_CODE (XEXP (op0, 0)) == MEM)
	    emit_move_insn (tmp, XEXP (op0, 0));
	  else
	    emit_insn (gen_MOVEI (tmp, XEXP (op0, 0)));
	  emit_insn (gen_andsi3 (tmp, tmp,
				 GEN_INT (((HOST_WIDE_INT)1 << 30) - 1)));
	  op0 = change_address (op0, VOIDmode, tmp);
	  set_mem_align (op0, BITS_PER_WORD);
	}

#if REAL_BITS_PER_UNIT == 36
        if (offset == 0 && TREE_CODE (tem) == VAR_DECL
            && AGGREGATE_TYPE_P (TREE_TYPE (tem))
            && modifier != EXPAND_CONST_ADDRESS
            && modifier != EXPAND_INITIALIZER)
          orig_op0 = op0 = pdp10_aggregate_word_mem (op0);
#endif

	/* If this is a constant, put it into a register if it is a
	   legitimate constant and OFFSET is 0 and memory if it isn't.  */
	if (CONSTANT_P (op0))
	  {
	    enum machine_mode mode = TYPE_MODE (TREE_TYPE (tem));
	    if (mode != BLKmode && LEGITIMATE_CONSTANT_P (op0)
		&& offset == 0)
	      op0 = force_reg (mode, op0);
	    else
	      op0 = validize_mem (force_const_mem (mode, op0));
	  }

	if (offset != 0)
	  {
	    rtx offset_rtx;

#if REAL_BITS_PER_UNIT == 36
	    /* PDP-10: get_inner_reference can scale a dynamic final QImode
	       ARRAY_REF by the size of the containing record after nested
	       COMPONENT_REF/ARRAY_REF folding.  That makes a reference like

	           p->outer_array[0].byte_array[i]

	       arrive here as offset i * sizeof (outer_array[0]) even though
	       the selected object is one 9-bit byte.  Rebuild the dynamic
	       final array offset from the ARRAY_REF index itself so the byte
	       pointer path below advances by i PDP-10 bytes, not by record
	       words.  Constant QI subscripts are still handled by the existing
	       BITPOS path in MD_ARRAY_OFFSET.  */
	    if (code == ARRAY_REF
		/* Keep the accumulated row offset for ordinary arrays. */
		&& TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
		&& bitsize == BITS_PER_UNIT
		&& pdp10_bytesize (TREE_TYPE (exp)) == BITS_PER_UNIT
		&& TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == ARRAY_TYPE
		&& ! TREE_CONSTANT (TREE_OPERAND (exp, 1)))
	      {
		tree domain = TYPE_DOMAIN (TREE_TYPE (TREE_OPERAND (exp, 0)));
		tree low_bound = domain ? TYPE_MIN_VALUE (domain) : integer_zero_node;
		tree index = convert (sizetype, TREE_OPERAND (exp, 1));

		if (! integer_zerop (low_bound))
		  index = size_diffop (index, convert (sizetype, low_bound));

		offset_rtx = expand_expr (index, NULL_RTX, VOIDmode, EXPAND_SUM);
	      }
	    else
#endif
	      offset_rtx = expand_expr (offset, NULL_RTX, VOIDmode, EXPAND_SUM);

	    /* If this object is in a register, put it into memory.
	       This case can't occur in C, but can in Ada if we have
	       unchecked conversion of an expression from a scalar type to
	       an array or record type.  */
	    if (GET_CODE (op0) == REG || GET_CODE (op0) == SUBREG
		|| GET_CODE (op0) == CONCAT || GET_CODE (op0) == ADDRESSOF)
	      {
		/* If the operand is a SAVE_EXPR, we can deal with this by
		   forcing the SAVE_EXPR into memory.  */
		if (TREE_CODE (TREE_OPERAND (exp, 0)) == SAVE_EXPR)
		  {
		    put_var_into_stack (TREE_OPERAND (exp, 0));
		    op0 = SAVE_EXPR_RTL (TREE_OPERAND (exp, 0));
		  }
		else
		  {
		    tree nt
		      = build_qualified_type (TREE_TYPE (tem),
					      (TYPE_QUALS (TREE_TYPE (tem))
					       | TYPE_QUAL_CONST));
		    rtx memloc = assign_temp (nt, 1, 1, 1);

		    emit_move_insn (memloc, op0);
		    op0 = memloc;
		  }
	      }

	    if (GET_CODE (op0) != MEM
		&& (GET_CODE (op0) != SUBREG
		    || GET_CODE (SUBREG_REG (op0)) != ZERO_EXTRACT))
	      abort ();

#ifdef POINTERS_EXTEND_UNSIGNED
	    if (GET_MODE (offset_rtx) != Pmode)
	      offset_rtx = convert_memory_address (Pmode, offset_rtx);
#else
	    if (GET_MODE (offset_rtx) != ptr_mode)
	      offset_rtx = convert_to_mode (ptr_mode, offset_rtx, 0);
#endif

	    /* A constant address in OP0 can have VOIDmode, we must not try
	       to call force_reg for that case.  Avoid that case.  */
	    if (GET_CODE (op0) == MEM
		&& GET_MODE (op0) == BLKmode
		&& GET_MODE (XEXP (op0, 0)) != VOIDmode
		&& bitsize != 0
		&& (bitpos % bitsize) == 0
		&& (bitsize % GET_MODE_ALIGNMENT (mode1)) == 0
		&& MEM_ALIGN (op0) == GET_MODE_ALIGNMENT (mode1))
	      {
		/* PDP-10: adjust by number of words.  */
		op0 = adjust_address (op0, mode1,
				      bitpos / REAL_BITS_PER_UNIT);
		bitpos = 0;
	      }

	    if (pdp10_bytesize (TREE_TYPE (exp)) >= BITS_PER_WORD)
	      {
#if 0 /* 20020813-2.c doesn't do well with this.  */
		if (GET_CODE (orig_op0) == MEM
		    && GET_CODE (XEXP (orig_op0, 0)) == SYMBOL_REF)
		  op0 = orig_op0;
#endif
		op0 = offset_address (op0, offset_rtx,
				      highest_pow2_factor (offset));
	      }
	    /* If the offset is an integral multiple of words, don't
	       use ADJBP.  */
	    else if (GET_CODE (offset_rtx) == MULT
		     && GET_CODE (XEXP (offset_rtx, 1)) == CONST_INT
		     && (pdp10_bytesize (TREE_TYPE (exp))
			 * INTVAL (XEXP (offset_rtx, 1))) % 36 == 0)
	      {
		rtx var = XEXP (offset_rtx, 0);
		HOST_WIDE_INT cst = INTVAL (XEXP (offset_rtx, 1));

		cst /= BITS_PER_WORD / pdp10_bytesize (TREE_TYPE (exp));
		if (cst == 1)
		  offset_rtx = var;
		else
		  offset_rtx = gen_rtx_MULT (Pmode, var, GEN_INT (cst));

		op0 = offset_address (op0, offset_rtx,
				      highest_pow2_factor (offset));
	      }
	    else
	      {
		rtx mem = op0;
		rtx addr;

		if (GET_CODE (op0) == SUBREG
		    && GET_CODE (SUBREG_REG (op0)) == ZERO_EXTRACT)
		  mem = XEXP (SUBREG_REG (op0), 0);

		addr = XEXP (mem, 0);
		/* PDP-10: a dynamically-indexed stack byte object starts from
		   virtual_stack_vars_rtx, which is a word address.  Build the byte
		   pointer before applying OFFSET_RTX.  Older code only handled the
		   extended one-word global byte-pointer format here and aborted for
		   PDP-6/KA10 local byte pointers; native 9-bit stack QI arrays need
		   the local path too.  */
		if ((addr == virtual_stack_vars_rtx
		     || (GET_CODE (addr) == PLUS
			 && XEXP (addr, 0) == virtual_stack_vars_rtx))
#if REAL_BITS_PER_UNIT == 36
		    && !(code == ARRAY_REF
		         && bitsize == BITS_PER_UNIT
		         && pdp10_bytesize (TREE_TYPE (exp)) == BITS_PER_UNIT
		         && TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
		         && (bitpos % BITS_PER_UNIT) == 0)
#endif
		   )
		  {
		    int bytesize = pdp10_bytesize (TREE_TYPE (exp));
		    int ps;

		    if (! TARGET_EXTENDED)
		      addr = pdp10_convert_ptr (NULL_TREE, force_reg (Pmode, addr),
					       NULL_RTX, 36, bytesize, 1);
		    else
		      {
			switch (bytesize)
			  {
			  case 6:
			    ps = 046;
			    break;
			  case 7:
			    ps = 062;
			    break;
			  case 8:
			    ps = 055;
			    break;
			  case 9:
			    ps = 070;
			    break;
			  case 18:
			    ps = 075;
			    break;
			  default:
			    abort ();
			  }
			addr = expand_binop (Pmode, ior_optab, addr,
					   pdp10_gen_word36_constant
					   ((pdp10_word36) ps << 30),
					   NULL_RTX, 1, 0);
		      }
		  }


#if REAL_BITS_PER_UNIT == 36
		/* PDP-10: for a dynamic subscript into a byte array that is a
		   record field, build a real element-size byte pointer to field[0]
		   before applying the dynamic index.  Otherwise a struct pointer
		   represented as an 18-bit byte pointer is adjusted with 9-bit
		   element counts and final output can only guess at the lost byte
		   position.  */
		if (code == ARRAY_REF
		    && bitsize == BITS_PER_UNIT
		    && pdp10_bytesize (TREE_TYPE (exp)) == BITS_PER_UNIT
		    && TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
		    && (bitpos % BITS_PER_UNIT) == 0)
		  {
		    HOST_WIDE_INT bytepos = bitpos / BITS_PER_UNIT;
		    HOST_WIDE_INT wordoff;
		    HOST_WIDE_INT byte;
		    if (bytepos == 0)
		      {
			tree comp = TREE_OPERAND (exp, 0);
			tree field = TREE_OPERAND (comp, 1);
			HOST_WIDE_INT fbitpos;

			if (field != 0 && TREE_CODE (field) == FIELD_DECL)
			  {
			    tree record_type = TREE_TYPE (TREE_OPERAND (comp, 0));

			    if (record_type != 0 && POINTER_TYPE_P (record_type))
			      record_type = TREE_TYPE (record_type);
			    if (pdp10_expr_record_field_bitpos (record_type, field, &fbitpos))
			      bytepos = fbitpos / BITS_PER_UNIT;
			    else
			      bytepos = int_bit_position (field) / BITS_PER_UNIT;
			  }
			}
		    wordoff = bytepos / UNITS_PER_WORD;
		    byte = bytepos % UNITS_PER_WORD;
		    rtx areg = gen_reg_rtx (Pmode);

		    if (!general_operand (addr, Pmode))
		      addr = force_reg (Pmode, addr);
		    emit_move_insn (areg, addr);
		    if (!((addr == virtual_stack_vars_rtx)
			  || (GET_CODE (addr) == PLUS
			      && XEXP (addr, 0) == virtual_stack_vars_rtx)))
		      emit_insn (gen_HRRZ (areg, areg));
		    if (wordoff != 0)
		      emit_insn (gen_addsi3 (areg, areg, GEN_INT (wordoff)));
		    addr = pdp10_convert_ptr (NULL_TREE, areg, NULL_RTX, 36,
					pdp10_bytesize (TREE_TYPE (exp)), byte);
		    bitpos = 0;
		  }
		else
#endif
		if (pdp10_bytesize (TREE_TYPE (tem)) >= BITS_PER_WORD)
		  addr = pdp10_convert_ptr (NULL_TREE, addr, NULL_RTX, 36,
					    pdp10_bytesize (TREE_TYPE (exp)),
					    GET_CODE (offset_rtx) != CONST_INT
					    || INTVAL (offset_rtx) != 0);

		temp = gen_reg_rtx (Pmode);
		if (!general_operand (addr, Pmode))
		  addr = force_reg (Pmode, addr);
		temp = pdp10_expand_addbp3 (TREE_TYPE (exp), temp, addr,
					    offset_rtx);

		if (mode1 == VOIDmode)
		  {
		    if (bitsize <= 9)
		      mode1 = QImode;
		    else if (bitsize <= 18)
		      mode1 = HImode;
		    else if (bitsize <= 36)
		      mode1 = SImode;
		  }
		op0 = change_address (op0, mode1, temp);
	      }
	  }

	/* If OFFSET is making OP0 more aligned than BIGGEST_ALIGNMENT,
	   record its alignment as BIGGEST_ALIGNMENT.  */
	if (GET_CODE (op0) == MEM && bitpos == 0 && offset != 0
	    && is_aligning_offset (offset, tem))
	  set_mem_align (op0, BIGGEST_ALIGNMENT);

	/* Don't forget about volatility even if this is a bitfield.  */
	if (GET_CODE (op0) == MEM && volatilep && ! MEM_VOLATILE_P (op0))
	  {
	    if (op0 == orig_op0)
	      op0 = copy_rtx (op0);

	    MEM_VOLATILE_P (op0) = 1;
	  }

#if REAL_BITS_PER_UNIT == 36
        if (offset == 0 && bitsize > 0 && bitpos >= 0
            && AGGREGATE_TYPE_P (type)
            && GET_CODE (op0) == MEM
            && modifier != EXPAND_CONST_ADDRESS
            && modifier != EXPAND_INITIALIZER
            && modifier != EXPAND_WRITE
            && (bitpos % BITS_PER_WORD || bitsize % BITS_PER_WORD))
          {
            rtx object = assign_temp (type, 0, 1, 1);
            pdp10_copy_aggregate_bits (object, 0, op0, bitpos, bitsize);
            return object;
          }
#endif

	/* The following code doesn't handle CONCAT.
	   Assume only bitpos == 0 can be used for CONCAT, due to
	   one element arrays having the same mode as its element.  */
	if (GET_CODE (op0) == CONCAT)
	  {
	    if (bitpos != 0 || bitsize != GET_MODE_BITSIZE (GET_MODE (op0)))
	      abort ();
	    return op0;
	  }

	/* In cases where an aligned union has an unaligned object
	   as a field, we might be extracting a BLKmode value from
	   an integer-mode (e.g., SImode) object.  Handle this case
	   by doing the extract into an object as wide as the field
	   (which we know to be the width of a basic mode), then
	   storing into memory, and changing the mode to BLKmode.  */
	if (mode1 == VOIDmode
	    || GET_CODE (op0) == REG || GET_CODE (op0) == SUBREG
	    || (mode1 != BLKmode && ! direct_load[(int) mode1]
		&& GET_MODE_CLASS (mode) != MODE_COMPLEX_INT
		&& GET_MODE_CLASS (mode) != MODE_COMPLEX_FLOAT
		&& modifier != EXPAND_CONST_ADDRESS
		&& modifier != EXPAND_INITIALIZER)
	    /* If the field isn't aligned enough to fetch as a memref,
	       fetch it as a bit field.  */
	    || (mode1 != BLKmode
		&& SLOW_UNALIGNED_ACCESS (mode1, MEM_ALIGN (op0))
		&& ((TYPE_ALIGN (TREE_TYPE (tem))
		     < GET_MODE_ALIGNMENT (mode))
		    || (bitpos % GET_MODE_ALIGNMENT (mode) != 0)))
	    /* If the type and the field are a constant size and the
	       size of the type isn't the same size as the bitfield,
	       we must use bitfield operations.  */
	    || (bitsize >= 0
		&& (TREE_CODE (TYPE_SIZE (TREE_TYPE (exp)))
		    == INTEGER_CST)
		&& 0 != compare_tree_int (TYPE_SIZE (TREE_TYPE (exp)),
					  bitsize))
	    || EXTRACT_FIELD_AS_BITFIELD_P (op0, mode1, bitsize)
#if REAL_BITS_PER_UNIT == 36
	    /* An 18-bit field in a packed PDP-10 record is not
	       necessarily the left half of its containing word.  Treat
	       the original bit position as authoritative, instead of
	       narrowing the reference to HImode and losing the halfword
	       selector during reload.  */
	    || (code == COMPONENT_REF
		&& bitsize == 18
		&& TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0)))
		   == RECORD_TYPE
		&& TYPE_PACKED (TREE_TYPE (TREE_OPERAND (exp, 0))))
#endif
	    )
	  {
	    enum machine_mode ext_mode = mode;

	    if (ext_mode == BLKmode
		&& ! (target != 0 && GET_CODE (op0) == MEM
		      && GET_CODE (target) == MEM
		      && bitpos % BITS_PER_UNIT == 0))
	      ext_mode = mode_for_size (bitsize, MODE_INT, 1);

	    if (ext_mode == BLKmode)
	      {
		/* In this case, BITPOS must start at a byte boundary and
		   TARGET, if specified, must be a MEM.  */
		if (GET_CODE (op0) != MEM
		    || (target != 0 && GET_CODE (target) != MEM)
		    || bitpos % BITS_PER_UNIT != 0)
		  abort ();

#if REAL_BITS_PER_UNIT != 36
		op0 = adjust_address (op0, VOIDmode, bitpos / BITS_PER_UNIT);
#else
		/* PDP-10 memory addresses are 36-bit word addresses even though
		   generic C storage units are 9 bits.  A BLKmode COMPONENT_REF
		   therefore advances by whole words, not C storage units.  */
		if (bitpos % BITS_PER_WORD != 0)
		  abort ();
		op0 = adjust_address (op0, VOIDmode, bitpos / BITS_PER_WORD);
#endif
		if (target == 0)
		  target = assign_temp (type, 0, 1, 1);

		emit_block_move (target, op0,
				 GEN_INT ((bitsize + BITS_PER_UNIT - 1)
					  / BITS_PER_UNIT));

		return target;
	      }

#if REAL_BITS_PER_UNIT == 36
	    /* The PDP-10 memory address counts 36-bit words, not the
	       9-bit units used by GCC's generic bit-field machinery.
	       Normalize a packed halfword reference to its containing
	       word before extracting the half selected by BITPOS.  */
	    if (code == COMPONENT_REF
		&& bitsize == 18
		&& TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0)))
		   == RECORD_TYPE
		&& TYPE_PACKED (TREE_TYPE (TREE_OPERAND (exp, 0)))
		&& GET_CODE (op0) == MEM
		&& bitpos >= BITS_PER_WORD
		&& (bitpos % BITS_PER_WORD == 18
		    || (bitpos % BITS_PER_WORD == 0
			&& !CONSTANT_ADDRESS_P (XEXP (op0, 0)))))
	      {
		op0 = adjust_address (op0, SImode,
				      bitpos / BITS_PER_WORD);
		/* This MEM now addresses a complete physical PDP-10 word.
		   Keep its physical 36-bit alignment rather than inheriting
		   the packed field's conservative 9-bit alignment.  Otherwise
		   at -O2 GCC splits an aligned short into two 9-bit fragment
		   loads using inappropriate C-unit displacements.  */
		set_mem_align (op0, BITS_PER_WORD);
		bitpos %= BITS_PER_WORD;
	      }
#endif
	    op0 = validize_mem (op0);

	    if (GET_CODE (op0) == MEM && GET_CODE (XEXP (op0, 0)) == REG)
	      mark_reg_pointer (XEXP (op0, 0), MEM_ALIGN (op0));

	    op0 = extract_bit_field (op0, bitsize, bitpos,
				     unsignedp, target, ext_mode, ext_mode,
				     int_size_in_bytes (TREE_TYPE (tem)));

	    /* If the result is a record type and BITSIZE is narrower than
	       the mode of OP0, an integral mode, and this is a big endian
	       machine, we must put the field into the high-order bits.  */
	    if (TREE_CODE (type) == RECORD_TYPE && BYTES_BIG_ENDIAN
		&& GET_MODE_CLASS (GET_MODE (op0)) == MODE_INT
		&& bitsize < (HOST_WIDE_INT) GET_MODE_BITSIZE (GET_MODE (op0)))
	      op0 = expand_shift (LSHIFT_EXPR, GET_MODE (op0), op0,
				  size_int (GET_MODE_BITSIZE (GET_MODE (op0))
					    - bitsize),
				  op0, 1);

	    if (mode == BLKmode)
	      {
		rtx new = assign_temp (build_qualified_type
				       ((*lang_hooks.types.type_for_mode)
					(ext_mode, 0),
					TYPE_QUAL_CONST), 0, 1, 1);

		emit_move_insn (new, op0);
		op0 = copy_rtx (new);
		PUT_MODE (op0, BLKmode);
		set_mem_attributes (op0, exp, 1);
	      }

	    return op0;
	  }

	/* If the result is BLKmode, use that to access the object
	   now as well.  */
	if (mode == BLKmode)
	  mode1 = BLKmode;

#if REAL_BITS_PER_UNIT != 36
	/* Get a reference to just this component.  */
	if (modifier == EXPAND_CONST_ADDRESS
	    || modifier == EXPAND_SUM || modifier == EXPAND_INITIALIZER)
	  op0 = adjust_address_nv (op0, mode1, bitpos / REAL_BITS_PER_UNIT);
	else
	  op0 = adjust_address (op0, mode1, bitpos / REAL_BITS_PER_UNIT);
#else
	/* PDP-10.

	   BITPOS is measured in real bits within the containing object.
	   For PDP-10 byte-sized fields, do not convert it to a generic
	   9-bit storage-unit offset when constructing the address part of
	   the MEM.  PDP-10 addresses are word addresses; the address should
	   advance only when the bit position crosses a 36-bit word boundary.

	   The old bitpos / REAL_BITS_PER_UNIT calculation made &b6.c5 become
	   [POINT 6,b6,5] + 3 bytes, i.e. [POINT 6,b6,23], because 30/9 == 3.
	   Keep the word address at b6 and leave bitpos % BITS_PER_WORD to
	   select P=35 instead.  */
	{
	  rtx old_op0 = op0;
	  HOST_WIDE_INT word_offset = bitpos / BITS_PER_WORD;

	  if ((code != ARRAY_REF
	       || TREE_CONSTANT (TREE_OPERAND (exp, 1))) /* bitpos != 0 */
	      && GET_CODE (old_op0) == MEM
	      && bitsize < BITS_PER_WORD)
	    {
	      enum machine_mode mode2 = mode1;

	      if (GET_MODE_SIZE (mode2) < GET_MODE_SIZE (word_mode))
		mode2 = word_mode;

	      /* A narrow field used in an address sum is still a value load.
		 Legalize its word address before wrapping it in ZERO_EXTRACT;
		 an unoptimized pointer parameter may itself live in memory.
		 Constant-address/initializer expressions must remain inert. */
	      if (modifier == EXPAND_CONST_ADDRESS
		  || modifier == EXPAND_INITIALIZER)
		op0 = adjust_address_nv (op0, mode2, word_offset);
	      else
		op0 = adjust_address (op0, mode2, word_offset);

	      if (CONSTANT_ADDRESS_P (XEXP (old_op0, 0)))
		{
		  op0 =
		    gen_rtx_SUBREG
		    (mode1,
		     gen_rtx_ZERO_EXTRACT
		     (word_mode,
		      op0,
		      GEN_INT (bitsize),
		      GEN_INT (bitpos % BITS_PER_WORD)),
		     UNITS_PER_WORD - GET_MODE_SIZE (mode1));
		}
	      else if (MEM_ALIGN (old_op0) >= BITS_PER_WORD
		       || (TREE_CODE (exp) == ARRAY_REF
			   && TREE_CODE (TREE_OPERAND (exp, 0)) == VAR_DECL))
		{
		  rtx x, y;
		  x = copy_rtx (op0);
		  PUT_MODE (x, SImode);
		  y = gen_rtx_ZERO_EXTRACT (SImode,
					    x,
					    GEN_INT (bitsize),
					    GEN_INT (bitpos % BITS_PER_WORD));
		  op0 = gen_rtx_SUBREG (mode1, y,
					UNITS_PER_WORD
					- GET_MODE_SIZE (mode1));
		}
	    }
	  else
	    {
#if 0
	      /* When dereferencing a struct pointer using a byte size
		 different from the data we are accessing, first
		 convert the pointer to the right format.  */
	      if (TREE_CODE (exp) == COMPONENT_REF
		  && TREE_CODE (TREE_OPERAND (exp, 0)) == INDIRECT_REF
		  && pdp10_bytesize (TREE_TYPE (exp))
		  != pdp10_bytesize (TREE_TYPE (TREE_OPERAND (exp, 0))))
		{
		}
#endif
	      if (modifier == EXPAND_CONST_ADDRESS
		  || modifier == EXPAND_SUM || modifier == EXPAND_INITIALIZER)
		op0 = adjust_address_nv (op0, mode1, word_offset);
	      else
		op0 = adjust_address (op0, mode1, word_offset);
	    }
	}
#endif

	if (op0 == orig_op0)
	  op0 = copy_rtx (op0);

	set_mem_attributes (op0, exp, 0);
	if (GET_CODE (XEXP (op0, 0)) == REG)
	  mark_reg_pointer (XEXP (op0, 0), MEM_ALIGN (op0));

	MEM_VOLATILE_P (op0) |= volatilep;
	if (mode == mode1 || mode1 == BLKmode || mode1 == tmode
	    || modifier == EXPAND_CONST_ADDRESS
	    || modifier == EXPAND_INITIALIZER)
	  return op0;
	else if (target == 0)
	  target = gen_reg_rtx (tmode != VOIDmode ? tmode : mode);

	convert_move (target, op0, unsignedp);
	return target;
      }

    case VTABLE_REF:
      {
	rtx insn, before = get_last_insn (), vtbl_ref;

	/* Evaluate the interior expression.  */
	subtarget = expand_expr (TREE_OPERAND (exp, 0), target,
				 tmode, modifier);

	/* Get or create an instruction off which to hang a note.  */
	if (REG_P (subtarget))
	  {
	    target = subtarget;
	    insn = get_last_insn ();
	    if (insn == before)
	      abort ();
	    if (! INSN_P (insn))
	      insn = prev_nonnote_insn (insn);
	  }
	else
	  {
	    target = gen_reg_rtx (GET_MODE (subtarget));
	    insn = emit_move_insn (target, subtarget);
	  }

	/* Collect the data for the note.  */
	vtbl_ref = XEXP (DECL_RTL (TREE_OPERAND (exp, 1)), 0);
	vtbl_ref = plus_constant (vtbl_ref,
				  tree_low_cst (TREE_OPERAND (exp, 2), 0));
	/* Discard the initial CONST that was added.  */
	vtbl_ref = XEXP (vtbl_ref, 0);

	REG_NOTES (insn)
	  = gen_rtx_EXPR_LIST (REG_VTABLE_REF, vtbl_ref, REG_NOTES (insn));

	return target;
      }

      /* Intended for a reference to a buffer of a file-object in Pascal.
	 But it's not certain that a special tree code will really be
	 necessary for these.  INDIRECT_REF might work for them.  */
    case BUFFER_REF:
      abort ();

    case IN_EXPR:
      {
	/* Pascal set IN expression.

	   Algorithm:
	       rlo       = set_low - (set_low%bits_per_word);
	       the_word  = set [ (index - rlo)/bits_per_word ];
	       bit_index = index % bits_per_word;
	       bitmask   = 1 << bit_index;
	       return !!(the_word & bitmask);  */

	tree set = TREE_OPERAND (exp, 0);
	tree index = TREE_OPERAND (exp, 1);
	int iunsignedp = TREE_UNSIGNED (TREE_TYPE (index));
	tree set_type = TREE_TYPE (set);
	tree set_low_bound = TYPE_MIN_VALUE (TYPE_DOMAIN (set_type));
	tree set_high_bound = TYPE_MAX_VALUE (TYPE_DOMAIN (set_type));
	rtx index_val = expand_expr (index, 0, VOIDmode, 0);
	rtx lo_r = expand_expr (set_low_bound, 0, VOIDmode, 0);
	rtx hi_r = expand_expr (set_high_bound, 0, VOIDmode, 0);
	rtx setval = expand_expr (set, 0, VOIDmode, 0);
	rtx setaddr = XEXP (setval, 0);
	enum machine_mode index_mode = TYPE_MODE (TREE_TYPE (index));
	rtx rlow;
	rtx diff, quo, rem, addr, bit, result;

	/* If domain is empty, answer is no.  Likewise if index is constant
	   and out of bounds.  */
	if (((TREE_CODE (set_high_bound) == INTEGER_CST
	     && TREE_CODE (set_low_bound) == INTEGER_CST
	     && tree_int_cst_lt (set_high_bound, set_low_bound))
	     || (TREE_CODE (index) == INTEGER_CST
		 && TREE_CODE (set_low_bound) == INTEGER_CST
		 && tree_int_cst_lt (index, set_low_bound))
	     || (TREE_CODE (set_high_bound) == INTEGER_CST
		 && TREE_CODE (index) == INTEGER_CST
		 && tree_int_cst_lt (set_high_bound, index))))
	  return const0_rtx;

	if (target == 0)
	  target = gen_reg_rtx (tmode != VOIDmode ? tmode : mode);

	/* If we get here, we have to generate the code for both cases
	   (in range and out of range).  */

	op0 = gen_label_rtx ();
	op1 = gen_label_rtx ();

	if (! (GET_CODE (index_val) == CONST_INT
	       && GET_CODE (lo_r) == CONST_INT))
	  emit_cmp_and_jump_insns (index_val, lo_r, LT, NULL_RTX,
				   GET_MODE (index_val), iunsignedp, op1);

	if (! (GET_CODE (index_val) == CONST_INT
	       && GET_CODE (hi_r) == CONST_INT))
	  emit_cmp_and_jump_insns (index_val, hi_r, GT, NULL_RTX,
				   GET_MODE (index_val), iunsignedp, op1);

	/* Calculate the element number of bit zero in the first word
	   of the set.  */
	if (GET_CODE (lo_r) == CONST_INT)
	  rlow = GEN_INT (INTVAL (lo_r)
			  & ~((HOST_WIDE_INT) 1 << BITS_PER_UNIT));
	else
	  rlow = expand_binop (index_mode, and_optab, lo_r,
			       GEN_INT (~((HOST_WIDE_INT) 1 << BITS_PER_UNIT)),
			       NULL_RTX, iunsignedp, OPTAB_LIB_WIDEN);

	diff = expand_binop (index_mode, sub_optab, index_val, rlow,
			     NULL_RTX, iunsignedp, OPTAB_LIB_WIDEN);

	quo = expand_divmod (0, TRUNC_DIV_EXPR, index_mode, diff,
			     GEN_INT (BITS_PER_UNIT), NULL_RTX, iunsignedp);
	rem = expand_divmod (1, TRUNC_MOD_EXPR, index_mode, index_val,
			     GEN_INT (BITS_PER_UNIT), NULL_RTX, iunsignedp);

	addr = memory_address (byte_mode,
			       expand_binop (index_mode, add_optab, diff,
					     setaddr, NULL_RTX, iunsignedp,
					     OPTAB_LIB_WIDEN));

	/* Extract the bit we want to examine.  */
	bit = expand_shift (RSHIFT_EXPR, byte_mode,
			    gen_rtx_MEM (byte_mode, addr),
			    make_tree (TREE_TYPE (index), rem),
			    NULL_RTX, 1);
	result = expand_binop (byte_mode, and_optab, bit, const1_rtx,
			       GET_MODE (target) == byte_mode ? target : 0,
			       1, OPTAB_LIB_WIDEN);

	if (result != target)
	  convert_move (target, result, 1);

	/* Output the code to handle the out-of-range case.  */
	emit_jump (op0);
	emit_label (op1);
	emit_move_insn (target, const0_rtx);
	emit_label (op0);
	return target;
      }

    case WITH_CLEANUP_EXPR:
      if (WITH_CLEANUP_EXPR_RTL (exp) == 0)
	{
	  WITH_CLEANUP_EXPR_RTL (exp)
	    = expand_expr (TREE_OPERAND (exp, 0), target, tmode, modifier);
	  expand_decl_cleanup_eh (NULL_TREE, TREE_OPERAND (exp, 1),
				  CLEANUP_EH_ONLY (exp));

	  /* That's it for this cleanup.  */
	  TREE_OPERAND (exp, 1) = 0;
	}
      return WITH_CLEANUP_EXPR_RTL (exp);

    case CLEANUP_POINT_EXPR:
      {
	/* Start a new binding layer that will keep track of all cleanup
	   actions to be performed.  */
	expand_start_bindings (2);

	target_temp_slot_level = temp_slot_level;

	op0 = expand_expr (TREE_OPERAND (exp, 0), target, tmode, modifier);
	/* If we're going to use this value, load it up now.  */
	if (! ignore)
	  op0 = force_not_mem (op0);
	preserve_temp_slots (op0);
	expand_end_bindings (NULL_TREE, 0, 0);
      }
      return op0;

    case CALL_EXPR:
      /* Check for a built-in function.  */
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == ADDR_EXPR
	  && (TREE_CODE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0))
	      == FUNCTION_DECL)
	  && DECL_BUILT_IN (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))
        {
	  if (DECL_BUILT_IN_CLASS (TREE_OPERAND (TREE_OPERAND (exp, 0), 0))
	      == BUILT_IN_FRONTEND)
	    return (*lang_hooks.expand_expr)
	      (exp, original_target, tmode, modifier);
	  else
	    return expand_builtin (exp, target, subtarget, tmode, ignore);
	}

      return expand_call (exp, target, ignore);

    case NON_LVALUE_EXPR:
    case NOP_EXPR:
    case CONVERT_EXPR:
    case REFERENCE_EXPR:
      if (TREE_OPERAND (exp, 0) == error_mark_node)
	return const0_rtx;

      if (TREE_CODE (type) == UNION_TYPE)
	{
	  tree valtype = TREE_TYPE (TREE_OPERAND (exp, 0));

	  /* If both input and output are BLKmode, this conversion isn't doing
	     anything except possibly changing memory attribute.  */
	  if (mode == BLKmode && TYPE_MODE (valtype) == BLKmode)
	    {
	      rtx result = expand_expr (TREE_OPERAND (exp, 0), target, tmode,
					modifier);

	      result = copy_rtx (result);
	      set_mem_attributes (result, exp, 0);
	      return result;
	    }

	  if (target == 0)
	    target = assign_temp (type, 0, 1, 1);

	  if (GET_CODE (target) == MEM)
	    /* Store data into beginning of memory target.  */
	    store_expr (TREE_OPERAND (exp, 0),
			adjust_address (target, TYPE_MODE (valtype), 0), 0);

	  else if (GET_CODE (target) == REG)
	    /* Store this field into a union of the proper type.  */
	    store_field (target,
			 MIN ((int_size_in_bytes (TREE_TYPE
						  (TREE_OPERAND (exp, 0)))
			       * BITS_PER_UNIT),
			      (HOST_WIDE_INT) GET_MODE_BITSIZE (mode)),
			 0, TYPE_MODE (valtype), TREE_OPERAND (exp, 0),
			 VOIDmode, 0, type, 0);
	  else
	    abort ();

	  /* Return the entire union.  */
	  return target;
	}

#ifdef MD_CONVERT_POINTER
      if ((POINTER_TYPE_P (type)
	   || POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
	  && type != TREE_TYPE (TREE_OPERAND (exp, 0)))
	{
	  int not_null = TREE_CODE (TREE_OPERAND (exp, 0)) == PLUS_EXPR;
	  rtx x = MD_CONVERT_POINTER (exp, target, modifier, not_null);
	  if (x)
	    return x;
	}
#endif

#ifdef __PDP10_H__
      /* A packed u16 load already has the required unsigned value.
         Widen it directly, even within the HI container. */
      if (modifier == EXPAND_NORMAL && (mode == SImode || mode == HImode)
          && INTEGRAL_TYPE_P (type) && TYPE_PRECISION (type) > 16
          && TYPE_PRECISION (type) <= BITS_PER_WORD)
        {
          op0 = pdp10_widen_packed_u16 (TREE_OPERAND (exp, 0));
          if (op0)
            {
              if (target)
                {
                  convert_move (target, op0, 1);
                  return target;
                }
              return convert_to_mode (mode, op0, 1);
            }
        }

      /* QI and HI also contain exact-size integers.  A widening
         conversion within one container mode must extend from the
         source precision, not copy its undefined padding bits.
         The low bits of the resulting value implement either
         destination signedness; subsequent promotion uses its type.  */
      if (modifier != EXPAND_INITIALIZER
          && (mode == QImode || mode == HImode)
          && TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == mode
          && INTEGRAL_TYPE_P (type)
          && INTEGRAL_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0)))
          && TYPE_PRECISION (TREE_TYPE (TREE_OPERAND (exp, 0)))
             < TYPE_PRECISION (type))
        {
          tree inner = TREE_TYPE (TREE_OPERAND (exp, 0));

          op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX,
                             VOIDmode, EXPAND_NORMAL);
          op0 = pdp10_extend_exact_integer_operand
            (op0, TYPE_PRECISION (inner), TREE_UNSIGNED (inner));
          if (target)
            {
              convert_move (target, op0, TREE_UNSIGNED (type));
              return target;
            }
          return convert_to_mode (mode, op0, TREE_UNSIGNED (type));
        }

      /* Exact 32-bit integers share SImode with 36-bit integers.
         Equal container modes do not make a conversion a no-op:
         narrowing or changing the sign of a narrow value changes
         the physical accumulator representation.  Normalize before
         returning the result, including a subsequent wider cast.  */
      if (modifier != EXPAND_INITIALIZER && mode == SImode
          && TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == SImode
          && INTEGRAL_TYPE_P (type)
          && INTEGRAL_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0))))
        {
          tree inner = TREE_TYPE (TREE_OPERAND (exp, 0));
          int in_bits = TYPE_PRECISION (inner);
          int out_bits = TYPE_PRECISION (type);
          if (in_bits > 0 && out_bits > 0
              && in_bits <= BITS_PER_WORD && out_bits <= BITS_PER_WORD
              && (in_bits != out_bits
                  || (out_bits < BITS_PER_WORD
                      && TREE_UNSIGNED (inner) != TREE_UNSIGNED (type))))
            {
              op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX,
                                 SImode, EXPAND_NORMAL);
              if (in_bits < out_bits)
                op0 = pdp10_extend_exact_integer_operand
                  (op0, in_bits, TREE_UNSIGNED (inner));
              if (out_bits < BITS_PER_WORD)
                op0 = pdp10_extend_exact_integer_operand
                  (op0, out_bits, TREE_UNSIGNED (type));
              if (target)
                {
                  convert_move (target, op0, TREE_UNSIGNED (type));
                  return target;
                }
              return op0;
            }
        }
#endif

      if (mode == TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))))
	{
	  op0 = expand_expr (TREE_OPERAND (exp, 0), target, VOIDmode,
			     modifier);

	  /* If the signedness of the conversion differs and OP0 is
	     a promoted SUBREG, clear that indication since we now
	     have to do the proper extension.  */
	  if (TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 0))) != unsignedp
	      && GET_CODE (op0) == SUBREG)
	    SUBREG_PROMOTED_VAR_P (op0) = 0;

	  return op0;
	}

      op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, mode, modifier);
      if (GET_MODE (op0) == mode)
	return op0;

      /* If OP0 is a constant, just convert it into the proper mode.  */
      if (CONSTANT_P (op0))
	{
	  tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));
	  enum machine_mode inner_mode = TYPE_MODE (inner_type);

          if (modifier == EXPAND_INITIALIZER)
	    return simplify_gen_subreg (mode, op0, inner_mode,
					subreg_lowpart_offset (mode,
							       inner_mode));
	  else
	    return convert_modes (mode, inner_mode, op0,
				  TREE_UNSIGNED (inner_type));
	}

      if (modifier == EXPAND_INITIALIZER)
	return gen_rtx_fmt_e (unsignedp ? ZERO_EXTEND : SIGN_EXTEND, mode, op0);

      /* PDP-10: special-case the conversion of 6/7/8/16/32-bit data.  */
      if (tree_low_cst
	  (TYPE_SIZE (TREE_TYPE (TREE_OPERAND (exp, 0))), 1) % 9 != 0)
	{
	  int bitsize =
	    tree_low_cst (TYPE_SIZE (TREE_TYPE (TREE_OPERAND (exp, 0))), 1);
	  rtx temp = gen_reg_rtx (SImode);

	  op0 = force_reg (GET_MODE (op0), op0);
	  if (GET_MODE_SIZE (mode) < GET_MODE_SIZE (GET_MODE (op0)))
	    emit_insn (gen_truncsi (temp,
				    gen_rtx_SUBREG (SImode, op0, 0),
				    GEN_INT (BITS_PER_WORD - bitsize)));
	  else if (TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 0))))
	    emit_insn (gen_zero_extendsi (temp,
					  gen_rtx_SUBREG (SImode, op0, 0),
					  GEN_INT (BITS_PER_WORD - bitsize)));
	  else
	    emit_insn (gen_sign_extendsi (temp,
					  gen_rtx_SUBREG (SImode, op0, 0),
					  GEN_INT (BITS_PER_WORD - bitsize)));

	  op0 = temp;
	}

      if (target == 0)
	return
	  convert_to_mode (mode, op0,
			   TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 0))));
      else
	convert_move (target, op0,
		      TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 0))));
      return target;

    case VIEW_CONVERT_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, mode, modifier);

      /* If the input and output modes are both the same, we are done.
	 Otherwise, if neither mode is BLKmode and both are within a word, we
	 can use gen_lowpart.  If neither is true, make sure the operand is
	 in memory and convert the MEM to the new mode.  */
      if (TYPE_MODE (type) == GET_MODE (op0))
	;
      else if (TYPE_MODE (type) != BLKmode && GET_MODE (op0) != BLKmode
	       && GET_MODE_SIZE (TYPE_MODE (type)) <= UNITS_PER_WORD
	       && GET_MODE_SIZE (GET_MODE (op0)) <= UNITS_PER_WORD)
	op0 = gen_lowpart (TYPE_MODE (type), op0);
      else if (GET_CODE (op0) != MEM)
	{
	  /* If the operand is not a MEM, force it into memory.  Since we
	     are going to be be changing the mode of the MEM, don't call
	     force_const_mem for constants because we don't allow pool
	     constants to change mode.  */
	  tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));

	  if (TREE_ADDRESSABLE (exp))
	    abort ();

	  if (target == 0 || GET_MODE (target) != TYPE_MODE (inner_type))
	    target
	      = assign_stack_temp_for_type
		(TYPE_MODE (inner_type),
		 GET_MODE_SIZE (TYPE_MODE (inner_type)), 0, inner_type);

	  emit_move_insn (target, op0);
	  op0 = target;
	}

      /* At this point, OP0 is in the correct mode.  If the output type is such
	 that the operand is known to be aligned, indicate that it is.
	 Otherwise, we need only be concerned about alignment for non-BLKmode
	 results.  */
      if (GET_CODE (op0) == MEM)
	{
	  op0 = copy_rtx (op0);

	  if (TYPE_ALIGN_OK (type))
	    set_mem_align (op0, MAX (MEM_ALIGN (op0), TYPE_ALIGN (type)));
	  else if (TYPE_MODE (type) != BLKmode && STRICT_ALIGNMENT
		   && MEM_ALIGN (op0) < GET_MODE_ALIGNMENT (TYPE_MODE (type)))
	    {
	      tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));
	      HOST_WIDE_INT temp_size
		= MAX (int_size_in_bytes (inner_type),
		       (HOST_WIDE_INT) GET_MODE_SIZE (TYPE_MODE (type)));
	      rtx new = assign_stack_temp_for_type (TYPE_MODE (type),
						    temp_size, 0, type);
	      rtx new_with_op0_mode = adjust_address (new, GET_MODE (op0), 0);

	      if (TREE_ADDRESSABLE (exp))
		abort ();

	      if (GET_MODE (op0) == BLKmode)
		emit_block_move (new_with_op0_mode, op0,
				 GEN_INT (GET_MODE_SIZE (TYPE_MODE (type))));
	      else
		emit_move_insn (new_with_op0_mode, op0);

	      op0 = new;
	    }
      
	  op0 = adjust_address (op0, TYPE_MODE (type), 0);
	}

      return op0;

    case PLUS_EXPR:
      /* We come here from MINUS_EXPR when the second operand is a
         constant.  */
    plus_expr:
      this_optab = ! unsignedp && flag_trapv
                   && (GET_MODE_CLASS (mode) == MODE_INT)
                   ? addv_optab : add_optab;

      /* If we are adding a constant, an RTL_EXPR that is sp, fp, or ap, and
	 something else, make sure we add the register to the constant and
	 then to the other thing.  This case can occur during strength
	 reduction and doing it this way will produce better code if the
	 frame pointer or argument pointer is eliminated.

	 fold-const.c will ensure that the constant is always in the inner
	 PLUS_EXPR, so the only case we need to do anything about is if
	 sp, ap, or fp is our second argument, in which case we must swap
	 the innermost first argument and our second argument.  */

      if (TREE_CODE (TREE_OPERAND (exp, 0)) == PLUS_EXPR
	  && TREE_CODE (TREE_OPERAND (TREE_OPERAND (exp, 0), 1)) == INTEGER_CST
	  && TREE_CODE (TREE_OPERAND (exp, 1)) == RTL_EXPR
	  && (RTL_EXPR_RTL (TREE_OPERAND (exp, 1)) == frame_pointer_rtx
	      || RTL_EXPR_RTL (TREE_OPERAND (exp, 1)) == stack_pointer_rtx
	      || RTL_EXPR_RTL (TREE_OPERAND (exp, 1)) == arg_pointer_rtx))
	{
	  tree t = TREE_OPERAND (exp, 1);

	  TREE_OPERAND (exp, 1) = TREE_OPERAND (TREE_OPERAND (exp, 0), 0);
	  TREE_OPERAND (TREE_OPERAND (exp, 0), 0) = t;
	}

      /* If the result is to be ptr_mode and we are adding an integer to
	 something, we might be forming a constant.  So try to use
	 plus_constant.  If it produces a sum and we can't accept it,
	 use force_operand.  This allows P = &ARR[const] to generate
	 efficient code on machines where a SYMBOL_REF is not a valid
	 address.

	 If this is an EXPAND_SUM call, always return the sum.  */
      if (modifier == EXPAND_SUM || modifier == EXPAND_INITIALIZER
          || (mode == ptr_mode && (unsignedp || ! flag_trapv)))
	{
	  if (TREE_CODE (TREE_OPERAND (exp, 0)) == INTEGER_CST
	      && GET_MODE_BITSIZE (mode) <= HOST_BITS_PER_WIDE_INT
	      && TREE_CONSTANT (TREE_OPERAND (exp, 1)))
	    {
	      rtx constant_part;

	      op1 = expand_expr (TREE_OPERAND (exp, 1), subtarget, VOIDmode,
				 EXPAND_SUM);
	      /* Use immed_double_const to ensure that the constant is
		 truncated according to the mode of OP1, then sign extended
		 to a HOST_WIDE_INT.  Using the constant directly can result
		 in non-canonical RTL in a 64x32 cross compile.  */
	      constant_part
		= immed_double_const (TREE_INT_CST_LOW (TREE_OPERAND (exp, 0)),
				      (HOST_WIDE_INT) 0,
				      TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 1))));
	      if (POINTER_TYPE_P (type)
                  && pdp10_exact32_type_p (TREE_TYPE (type))
                  && pdp10_const_logical_bit_pointer_p (op1))
                op1 = pdp10_expand_addbp_elements (TREE_TYPE (type),
                         NULL_RTX, op1, constant_part);
              else
                {
                  rtx folded = NULL_RTX;
                  if (TARGET_EXTENDED && POINTER_TYPE_P (type)
                      && pdp10_bytesize (TREE_TYPE (type)) >= BITS_PER_WORD)
                    folded = pdp10_global_word_symbolic_add
                      (op1, INTVAL (constant_part));
                  op1 = folded ? folded : plus_constant (op1, INTVAL (constant_part));
                }
	      if (modifier != EXPAND_SUM && modifier != EXPAND_INITIALIZER)
		op1 = force_operand (op1, target);
	      return op1;
	    }

	  else if (TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST
		   && GET_MODE_BITSIZE (mode) <= HOST_BITS_PER_INT
		   && TREE_CONSTANT (TREE_OPERAND (exp, 0)))
	    {
	      rtx constant_part;

	      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode,
				 (modifier == EXPAND_INITIALIZER
				 ? EXPAND_INITIALIZER : EXPAND_SUM));
	      if (! CONSTANT_P (op0))
		{
		  op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX,
				     VOIDmode, modifier);
		  /* Don't go to both_summands if modifier
		     says it's not right to return a PLUS.  */
		  if (modifier != EXPAND_SUM && modifier != EXPAND_INITIALIZER)
		    goto binop2;
		  goto both_summands;
		}
	      /* Use immed_double_const to ensure that the constant is
		 truncated according to the mode of OP1, then sign extended
		 to a HOST_WIDE_INT.  Using the constant directly can result
		 in non-canonical RTL in a 64x32 cross compile.  */
	      constant_part
		= immed_double_const (TREE_INT_CST_LOW (TREE_OPERAND (exp, 1)),
				      (HOST_WIDE_INT) 0,
				      TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))));
	      if (POINTER_TYPE_P (type)
                  && pdp10_exact32_type_p (TREE_TYPE (type))
                  && pdp10_const_logical_bit_pointer_p (op0))
                op0 = pdp10_expand_addbp_elements (TREE_TYPE (type),
                         NULL_RTX, op0, constant_part);
              else
                {
                  rtx folded = NULL_RTX;
                  if (TARGET_EXTENDED && POINTER_TYPE_P (type)
                      && pdp10_bytesize (TREE_TYPE (type)) >= BITS_PER_WORD)
                    folded = pdp10_global_word_symbolic_add
                      (op0, INTVAL (constant_part));
                  op0 = folded ? folded : plus_constant (op0, INTVAL (constant_part));
                }
	      if (modifier != EXPAND_SUM && modifier != EXPAND_INITIALIZER)
		op0 = force_operand (op0, target);
	      return op0;
	    }
	}

      /* No sense saving up arithmetic to be done
	 if it's all in the wrong mode to form part of an address.
	 And force_operand won't know whether to sign-extend or
	 zero-extend.  */
      if ((modifier != EXPAND_SUM && modifier != EXPAND_INITIALIZER)
	  || mode != ptr_mode)
	goto binop;

      if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
	subtarget = 0;

      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, modifier);
      op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, modifier);

    both_summands:
      /* Make sure any term that's a sum with a constant comes last.  */
      if (GET_CODE (op0) == PLUS
	  && CONSTANT_P (XEXP (op0, 1)))
	{
	  temp = op0;
	  op0 = op1;
	  op1 = temp;
	}
      /* If adding to a sum including a constant,
	 associate it to put the constant outside.  */
      if (GET_CODE (op1) == PLUS
	  && CONSTANT_P (XEXP (op1, 1)))
	{
	  rtx constant_term = const0_rtx;

	  temp = simplify_binary_operation (PLUS, mode, XEXP (op1, 0), op0);
	  if (temp != 0)
	    op0 = temp;
	  /* Ensure that MULT comes first if there is one.  */
	  else if (GET_CODE (op0) == MULT)
	    op0 = gen_rtx_PLUS (mode, op0, XEXP (op1, 0));
	  else
	    op0 = gen_rtx_PLUS (mode, XEXP (op1, 0), op0);

	  /* Let's also eliminate constants from op0 if possible.  */
	  op0 = eliminate_constant_term (op0, &constant_term);

	  /* CONSTANT_TERM and XEXP (op1, 1) are known to be constant, so
	     their sum should be a constant.  Form it into OP1, since the
	     result we want will then be OP0 + OP1.  */

	  temp = simplify_binary_operation (PLUS, mode, constant_term,
					    XEXP (op1, 1));
	  if (temp != 0)
	    op1 = temp;
	  else
	    op1 = gen_rtx_PLUS (mode, constant_term, XEXP (op1, 1));
	}

      if (TARGET_EXTENDED && POINTER_TYPE_P (type)
          && pdp10_bytesize (TREE_TYPE (type)) >= BITS_PER_WORD
          && GET_CODE (op1) == CONST_INT)
        {
          rtx folded = pdp10_global_word_symbolic_add (op0, INTVAL (op1));
          if (folded) return folded;
        }

      /* The native exact32 ABI uses word offsets, but a packed
         constant has a logical S=1 bit stride.  EXPAND_INITIALIZER
         must fold that stride without emitting instructions. */
      if (TARGET_EXTENDED && POINTER_TYPE_P (type)
          && pdp10_bytesize (TREE_TYPE (type)) == 16)
        return pdp10_expand_addbp3 (TREE_TYPE (type), NULL_RTX, op0, op1);
      if (POINTER_TYPE_P (type) && pdp10_exact32_type_p (TREE_TYPE (type))
          && (pdp10_const_logical_bit_pointer_p (op0)
              || (!CONSTANT_P (op0) && modifier != EXPAND_INITIALIZER)))
        return pdp10_expand_addbp_elements (TREE_TYPE (type),
                                           NULL_RTX, op0, op1);

      if (POINTER_TYPE_P (type)
	  && pdp10_bytesize (TREE_TYPE (type)) < BITS_PER_WORD)
	{
	  rtx old, new, tmp;
	  tree from_type = TREE_TYPE (pdp10_strip_pointer_conversions
				      (TREE_OPERAND (exp, 0)));
	  int from, to = pdp10_bytesize (TREE_TYPE (type));

	  if (GET_CODE (op0) != REG
	      && POINTER_TYPE_P (from_type)
	      && (from = pdp10_bytesize (TREE_TYPE (from_type))) != to)
	    {
	      rtx base;
	      pdp10_word36 offset = 0;
	      pdp10_word36 addr;
	      pdp10_word36 new_offset;
	      int ps = 0;

	      if (pdp10_decompose_symbolic_word36 (op0, &base, &offset))
		{
		  ps = (offset >> 24) & (TARGET_EXTENDED ? 07700 : 07777);
		  if (TARGET_EXTENDED)
		    addr = offset & ((((pdp10_word36) 1) << 30) - 1);
		  else
		    addr = offset & 0777777;

		  ps = pdp10_convert_pointer_ps (ps, from, to);
		  new_offset = (addr + (((pdp10_word36) ps) << 24))
		    & PDP10_WORD36_MASK;
		  op0 = base != NULL_RTX
		    ? pdp10_plus_constant_word36 (base, new_offset)
		    : pdp10_gen_word36_constant (new_offset);
		}
	    }

	  old = op0;
	  tmp = old;
	  if (GET_CODE (tmp) == CONST)
	    tmp = XEXP (tmp, 0);
	  if (GET_CODE (tmp) != PLUS
	      && GET_CODE (tmp) != REG
	      && GET_CODE (tmp) != MEM
              && !(TARGET_EXTENDED && pdp10_const_word36_byte_pointer_p (old)))
	    {
	      HOST_WIDE_INT ps;
	      int bytesize = pdp10_bytesize (TREE_TYPE (type));
	      if (TARGET_EXTENDED)
		ps =
		  bytesize == 6 ? 04600
		  : bytesize == 7 ? 06200
		  : bytesize == 8 ? 05500
		  : bytesize == 9 ? 07000
		  : bytesize == 18 ? 07500
		  : ((void)abort (), 0);
	      else
		ps =
		  bytesize == 6 ? 03606
		  : bytesize == 7 ? 03507
		  : bytesize == 8 ? 03410
		  : bytesize == 9 ? 03311
		  : bytesize == 18 ? 02222
		  : ((void)abort (), 0);
	      old = pdp10_plus_constant_word36
		(op0, (((pdp10_word36) ps) << 24)
		 & PDP10_WORD36_MASK);
	    }

          /* A symbolic 9-bit pointer plus a constant C-byte count is
             still a constant address, even on CPUs with hardware ADJBP.
             Preserve that address for callers inspecting its alignment
             before they choose the memory representation.  */
          if (modifier == EXPAND_SUM && !TARGET_EXTENDED && to == 9
              && GET_CODE (op1) == CONST_INT
              && (HOST_WIDE_INT) (int) INTVAL (op1) == INTVAL (op1)
              && pdp10_const_word36_byte_pointer_p (old))
            {
              new = pdp10_simplify_unspec (gen_rtx_ADJBP (Pmode, old, op1),
                                          NULL_RTX);
              if (new)
                return new;
            }

	  if (modifier == EXPAND_INITIALIZER)
	    {
	      old = gen_rtx_ADJBP (Pmode, old, op1);
	      new = pdp10_simplify_unspec (old, NULL_RTX);
	      return new ? new : old;
	    }
	  else
	    {
	      temp = gen_reg_rtx (Pmode);
	      return pdp10_expand_addbp3 (TREE_TYPE (type), temp, old, op1);
	    }
	}
	
      /* Put a constant term last and put a multiplication first.  */
      if (CONSTANT_P (op0) || GET_CODE (op1) == MULT)
	temp = op1, op1 = op0, op0 = temp;

      temp = simplify_binary_operation (PLUS, mode, op0, op1);
      return temp ? temp : gen_rtx_PLUS (mode, op0, op1);

    case MINUS_EXPR:
      /* For initializers, we are allowed to return a MINUS of two
	 symbolic constants.  Here we handle all cases when both operands
	 are constant.  */
      /* Handle difference of two symbolic constants,
	 for the sake of an initializer.  */
      if ((modifier == EXPAND_SUM || modifier == EXPAND_INITIALIZER)
	  && really_constant_p (TREE_OPERAND (exp, 0))
	  && really_constant_p (TREE_OPERAND (exp, 1)))
	{
	  rtx op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, VOIDmode,
				 modifier);
	  rtx op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode,
				 modifier);

	  /* If the last operand is a CONST_INT, use plus_constant of
	     the negated constant.  Else make the MINUS.  */
	  if (GET_CODE (op1) == CONST_INT)
	    {
#ifdef __PDP10_H__
	      /* A PDP-10 byte pointer includes a P/S selector in its high
		 bits.  Adding a negative integer directly to its encoded
		 value can borrow into that selector.  For static pointer
		 initializers, advance in byte units with the same target ADJBP
		 simplifier used for constant pointer additions.  This path
		 must not allocate registers or emit instructions.  */
              if (TARGET_EXTENDED && POINTER_TYPE_P (type)
                  && pdp10_bytesize (TREE_TYPE (type)) == 16)
                return pdp10_expand_addbp3 (TREE_TYPE (type), NULL_RTX,
                                           op0, GEN_INT (-INTVAL (op1)));
	      if (POINTER_TYPE_P (type)
		  && pdp10_bytesize (TREE_TYPE (type)) < BITS_PER_WORD)
		{
		  rtx adjusted = gen_rtx_ADJBP (Pmode, op0,
						GEN_INT (- INTVAL (op1)));
		  rtx folded = pdp10_simplify_unspec (adjusted, NULL_RTX);
		  return folded ? folded : adjusted;
		}
#endif
	      if (POINTER_TYPE_P (type)
          && pdp10_exact32_type_p (TREE_TYPE (type))
          && pdp10_const_logical_bit_pointer_p (op0))
        return pdp10_expand_addbp_elements (TREE_TYPE (type), NULL_RTX,
                                           op0, GEN_INT (-INTVAL (op1)));
      if (TARGET_EXTENDED && POINTER_TYPE_P (type)
          && pdp10_bytesize (TREE_TYPE (type)) >= BITS_PER_WORD)
        {
          rtx folded = pdp10_global_word_symbolic_add (op0, -INTVAL (op1));
          if (folded) return folded;
        }
      return plus_constant (op0, - INTVAL (op1));
	    }
	  else
	    return gen_rtx_MINUS (mode, op0, op1);
	}
      /* Convert A - const to A + (-const).  */
      if (TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST)
	{
	  tree negated = fold (build1 (NEGATE_EXPR, type,
				       TREE_OPERAND (exp, 1)));

	  if (TREE_UNSIGNED (type) || TREE_OVERFLOW (negated))
	    /* If we can't negate the constant in TYPE, leave it alone and
	       expand_binop will negate it for us.  We used to try to do it
	       here in the signed version of TYPE, but that doesn't work
	       on POINTER_TYPEs.  */;
	  else
	    {
	      exp = build (PLUS_EXPR, type, TREE_OPERAND (exp, 0), negated);
	      goto plus_expr;
	    }
	}
      this_optab = ! unsignedp && flag_trapv
                   && (GET_MODE_CLASS(mode) == MODE_INT)
                   ? subv_optab : sub_optab;
      goto binop;

    case MULT_EXPR:
      /* If first operand is constant, swap them.
	 Thus the following special case checks need only
	 check the second operand.  */
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == INTEGER_CST)
	{
	  tree t1 = TREE_OPERAND (exp, 0);
	  TREE_OPERAND (exp, 0) = TREE_OPERAND (exp, 1);
	  TREE_OPERAND (exp, 1) = t1;
	}

      /* Attempt to return something suitable for generating an
	 indexed address, for machines that support that.  */

      if (modifier == EXPAND_SUM && mode == ptr_mode
	  && host_integerp (TREE_OPERAND (exp, 1), 0))
	{
	  op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode,
			     EXPAND_SUM);

	  /* If we knew for certain that this is arithmetic for an array
	     reference, and we knew the bounds of the array, then we could
	     apply the distributive law across (PLUS X C) for constant C.
	     Without such knowledge, we risk overflowing the computation
	     when both X and C are large, but X+C isn't.  */
	  /* ??? Could perhaps special-case EXP being unsigned and C being
	     positive.  In that case we are certain that X+C is no smaller
	     than X and so the transformed expression will overflow iff the
	     original would have.  */

	  if (GET_CODE (op0) != REG)
	    op0 = force_operand (op0, NULL_RTX);
	  if (GET_CODE (op0) != REG)
	    op0 = copy_to_mode_reg (mode, op0);

	  return
	    gen_rtx_MULT (mode, op0,
			  GEN_INT (tree_low_cst (TREE_OPERAND (exp, 1), 0)));
	}

      if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
	subtarget = 0;

      /* Check for multiplying things that have been extended
	 from a narrower type.  If this machine supports multiplying
	 in that narrower type with a result in the desired type,
	 do it that way, and avoid the explicit type-conversion.  */
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == NOP_EXPR
	  && TREE_CODE (type) == INTEGER_TYPE
	  && (TYPE_PRECISION (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))
	      < TYPE_PRECISION (TREE_TYPE (TREE_OPERAND (exp, 0))))
	  && ((TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST
	       && int_fits_type_p (TREE_OPERAND (exp, 1),
				   TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))
	       /* Don't use a widening multiply if a shift will do.  */
	       && ((GET_MODE_BITSIZE (TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 1))))
		    > HOST_BITS_PER_WIDE_INT)
		   || exact_log2 (TREE_INT_CST_LOW (TREE_OPERAND (exp, 1))) < 0))
	      ||
	      (TREE_CODE (TREE_OPERAND (exp, 1)) == NOP_EXPR
	       && (TYPE_PRECISION (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 1), 0)))
		   ==
		   TYPE_PRECISION (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0))))
	       /* If both operands are extended, they must either both
		  be zero-extended or both be sign-extended.  */
	       && (TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 1), 0)))
		   ==
		   TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))))))
	{
	  enum machine_mode innermode
	    = TYPE_MODE (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)));
	  optab other_optab = (TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))
			? smul_widen_optab : umul_widen_optab);
	  this_optab = (TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 0), 0)))
			? umul_widen_optab : smul_widen_optab);
	  if (mode == GET_MODE_WIDER_MODE (innermode))
	    {
	      if (this_optab->handlers[(int) mode].insn_code != CODE_FOR_nothing)
		{
		  op0 = expand_expr (TREE_OPERAND (TREE_OPERAND (exp, 0), 0),
				     NULL_RTX, VOIDmode, 0);
		  if (TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST)
		    op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX,
				       VOIDmode, 0);
		  else
		    op1 = expand_expr (TREE_OPERAND (TREE_OPERAND (exp, 1), 0),
				       NULL_RTX, VOIDmode, 0);
		  goto binop2;
		}
	      else if (other_optab->handlers[(int) mode].insn_code != CODE_FOR_nothing
		       && innermode == word_mode)
		{
		  rtx htem;
		  op0 = expand_expr (TREE_OPERAND (TREE_OPERAND (exp, 0), 0),
				     NULL_RTX, VOIDmode, 0);
		  if (TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST)
		    op1 = convert_modes (innermode, mode,
					 expand_expr (TREE_OPERAND (exp, 1),
						      NULL_RTX, VOIDmode, 0),
					 unsignedp);
		  else
		    op1 = expand_expr (TREE_OPERAND (TREE_OPERAND (exp, 1), 0),
				       NULL_RTX, VOIDmode, 0);
		  temp = expand_binop (mode, other_optab, op0, op1, target,
				       unsignedp, OPTAB_LIB_WIDEN);
		  htem = expand_mult_highpart_adjust (innermode,
						      gen_highpart (innermode, temp),
						      op0, op1,
						      gen_highpart (innermode, temp),
						      unsignedp);
		  emit_move_insn (gen_highpart (innermode, temp), htem);
		  return temp;
		}
	    }
	}
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
      return expand_mult (mode, op0, op1, target, unsignedp);

    case TRUNC_DIV_EXPR:
    case FLOOR_DIV_EXPR:
    case CEIL_DIV_EXPR:
    case ROUND_DIV_EXPR:
    case EXACT_DIV_EXPR:
      if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
	subtarget = 0;
      /* Possible optimization: compute the dividend with EXPAND_SUM
	 then if the divisor is constant can optimize the case
	 where some terms of the dividend have coeffs divisible by it.  */
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
      return expand_divmod (0, code, mode, op0, op1, target, unsignedp);

    case RDIV_EXPR:
      /* Emit a/b as a*(1/b).  Later we may manage CSE the reciprocal saving
         expensive divide.  If not, combine will rebuild the original
         computation.  */
      if (flag_unsafe_math_optimizations && optimize && !optimize_size
	  && TREE_CODE (type) == REAL_TYPE
	  && !real_onep (TREE_OPERAND (exp, 0)))
        return expand_expr (build (MULT_EXPR, type, TREE_OPERAND (exp, 0),
				   build (RDIV_EXPR, type,
					  build_real (type, dconst1),
					  TREE_OPERAND (exp, 1))),
			    target, tmode, unsignedp);
      this_optab = sdiv_optab;
      goto binop;

    case TRUNC_MOD_EXPR:
    case FLOOR_MOD_EXPR:
    case CEIL_MOD_EXPR:
    case ROUND_MOD_EXPR:
      if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
	subtarget = 0;
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
      return expand_divmod (1, code, mode, op0, op1, target, unsignedp);

    case FIX_ROUND_EXPR:
    case FIX_FLOOR_EXPR:
    case FIX_CEIL_EXPR:
      abort ();			/* Not used for C.  */

    case FIX_TRUNC_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, VOIDmode, 0);
      if (target == 0)
	target = gen_reg_rtx (mode);
      expand_fix (target, op0, unsignedp);
      return target;

    case FLOAT_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, VOIDmode, 0);
      if (target == 0)
	target = gen_reg_rtx (mode);
      /* expand_float can't figure out what to do if FROM has VOIDmode.
	 So give it the correct mode.  With -O, cse will optimize this.  */
      if (GET_MODE (op0) == VOIDmode)
	op0 = copy_to_mode_reg (TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0))),
				op0);
      expand_float (target, op0,
		    TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 0))));
      return target;

    case NEGATE_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      temp = expand_unop (mode,
                          ! unsignedp && flag_trapv
                          && (GET_MODE_CLASS(mode) == MODE_INT)
                          ? negv_optab : neg_optab, op0, target, 0);
      if (temp == 0)
	abort ();
      return temp;

    case ABS_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);

      /* Handle complex values specially.  */
      if (GET_MODE_CLASS (mode) == MODE_COMPLEX_INT
	  || GET_MODE_CLASS (mode) == MODE_COMPLEX_FLOAT)
	return expand_complex_abs (mode, op0, target, unsignedp);

      /* Unsigned abs is simply the operand.  Testing here means we don't
	 risk generating incorrect code below.  */
      if (TREE_UNSIGNED (type))
	return op0;

      return expand_abs (mode, op0, target, unsignedp,
			 safe_from_p (target, TREE_OPERAND (exp, 0), 1));

    case MAX_EXPR:
    case MIN_EXPR:
      target = original_target;
      if (target == 0 || ! safe_from_p (target, TREE_OPERAND (exp, 1), 1)
	  || (GET_CODE (target) == MEM && MEM_VOLATILE_P (target))
	  || GET_MODE (target) != mode
	  || (GET_CODE (target) == REG
	      && REGNO (target) < FIRST_PSEUDO_REGISTER))
	target = gen_reg_rtx (mode);
      op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
      op0 = expand_expr (TREE_OPERAND (exp, 0), target, VOIDmode, 0);

      /* First try to do it with a special MIN or MAX instruction.
	 If that does not win, use a conditional jump to select the proper
	 value.  */
      this_optab = (TREE_UNSIGNED (type)
		    ? (code == MIN_EXPR ? umin_optab : umax_optab)
		    : (code == MIN_EXPR ? smin_optab : smax_optab));

      temp = expand_binop (mode, this_optab, op0, op1, target, unsignedp,
			   OPTAB_WIDEN);
      if (temp != 0)
	return temp;

      /* At this point, a MEM target is no longer useful; we will get better
	 code without it.  */

      if (GET_CODE (target) == MEM)
	target = gen_reg_rtx (mode);

      if (target != op0)
	emit_move_insn (target, op0);

      op0 = gen_label_rtx ();

      /* If this mode is an integer too wide to compare properly,
	 compare word by word.  Rely on cse to optimize constant cases.  */
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && ! can_compare_p (GE, mode, ccp_jump))
	{
	  if (code == MAX_EXPR)
	    do_jump_by_parts_greater_rtx (mode, TREE_UNSIGNED (type),
					  target, op1, NULL_RTX, op0);
	  else
	    do_jump_by_parts_greater_rtx (mode, TREE_UNSIGNED (type),
					  op1, target, NULL_RTX, op0);
	}
      else
	{
	  int unsignedp = TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 1)));
	  do_compare_rtx_and_jump (target, op1, code == MAX_EXPR ? GE : LE,
				   unsignedp, mode, NULL_RTX, NULL_RTX,
				   op0);
	}
      emit_move_insn (target, op1);
      emit_label (op0);
      return target;

    case BIT_NOT_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      if (TARGET_166 && !TARGET_EXTENDED && optimize_size
          && mode == SImode && GET_CODE (op0) == MEM
          && RTX_UNCHANGING_P (op0) && !MEM_VOLATILE_P (op0))
        op0 = force_not_mem (op0);
      temp = expand_unop (mode, one_cmpl_optab, op0, target, 1);
      if (temp == 0)
	abort ();
      return temp;

    case FFS_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      temp = expand_unop (mode, ffs_optab, op0, target, 1);
      if (temp == 0)
	abort ();
      return temp;

      /* ??? Can optimize bitwise operations with one arg constant.
	 Can optimize (a bitwise1 n) bitwise2 (a bitwise3 b)
	 and (a bitwise1 b) bitwise2 b (etc)
	 but that is probably not worth while.  */

      /* BIT_AND_EXPR is for bitwise anding.  TRUTH_AND_EXPR is for anding two
	 boolean values when we want in all cases to compute both of them.  In
	 general it is fastest to do TRUTH_AND_EXPR by computing both operands
	 as actual zero-or-1 values and then bitwise anding.  In cases where
	 there cannot be any side effects, better code would be made by
	 treating TRUTH_AND_EXPR like TRUTH_ANDIF_EXPR; but the question is
	 how to recognize those cases.  */

    case TRUTH_AND_EXPR:
    case BIT_AND_EXPR:
      this_optab = and_optab;
      goto binop;

    case TRUTH_OR_EXPR:
    case BIT_IOR_EXPR:
      this_optab = ior_optab;
      goto binop;

    case TRUTH_XOR_EXPR:
    case BIT_XOR_EXPR:
      this_optab = xor_optab;
      goto binop;

    case LSHIFT_EXPR:
    case RSHIFT_EXPR:
      {
#ifdef __PDP10_H__
        int pdp10_shift_exact = 0;
        int pdp10_shift_bits = 0;
        int pdp10_shift_unsigned = 0;
#endif

#ifdef __PDP10_H__
        pdp10_shift_exact
          = pdp10_exact_integer_operand_p (TREE_OPERAND (exp, 0),
                                                &pdp10_shift_bits,
                                                &pdp10_shift_unsigned);
#endif

        if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
          subtarget = 0;
        op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);

#ifdef __PDP10_H__
        /* A one-bit physical word mask with an unsigned modulo-word
           coordinate has a bounded count.  Encode the complementary
           count in the native indexed shift instead of keeping a
           second constant carrier live through the loop. */
        if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
            && !optimize_size && code == LSHIFT_EXPR && mode == SImode
            && op0 == const1_rtx && !pdp10_shift_exact)
          {
            tree count = TREE_OPERAND (exp, 1);
            STRIP_NOPS (count);
            if (TREE_CODE (count) == MINUS_EXPR
                && TREE_CODE (TREE_OPERAND (count, 0)) == INTEGER_CST
                && host_integerp (TREE_OPERAND (count, 0), 1)
                && tree_low_cst (TREE_OPERAND (count, 0), 1)
                   == BITS_PER_WORD - 1)
              {
                tree rem = TREE_OPERAND (count, 1);
                STRIP_NOPS (rem);
                if (TREE_CODE (rem) == TRUNC_MOD_EXPR
                    && TREE_UNSIGNED (TREE_TYPE (rem))
                    && TYPE_MODE (TREE_TYPE (rem)) == SImode
                    && TREE_CODE (TREE_OPERAND (rem, 1)) == INTEGER_CST
                    && host_integerp (TREE_OPERAND (rem, 1), 1)
                    && tree_low_cst (TREE_OPERAND (rem, 1), 1)
                       == BITS_PER_WORD)
                  {
                    rtx index = force_reg (SImode,
                                  expand_expr (rem, NULL_RTX, SImode, 0));
                    rtx neg = gen_reg_rtx (SImode);
                    emit_insn (gen_negsi2 (neg, index));
                    return pdp10_packed_indexed_shift
                      (op0, neg, BITS_PER_WORD - 1, ASHIFT);
                  }
              }
          }

        if (pdp10_shift_exact
            && pdp10_shift_unsigned
            && code == RSHIFT_EXPR
            && TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST
            && host_integerp (TREE_OPERAND (exp, 1), 1))
          {
            HOST_WIDE_INT pdp10_shift_count;
            int pdp10_extract_bits;
            int pdp10_extract_pos;
            rtx pdp10_extract_src;
            rtx pdp10_extract_target;

            pdp10_shift_count = tree_low_cst (TREE_OPERAND (exp, 1), 1);
            if (pdp10_shift_count > 0
                && pdp10_shift_count < pdp10_shift_bits)
              {
                pdp10_extract_bits = pdp10_shift_bits - pdp10_shift_count;
                pdp10_extract_pos = BITS_PER_WORD - pdp10_shift_bits;
                pdp10_extract_src = op0;

                if (GET_CODE (pdp10_extract_src) != REG
                    || GET_MODE (pdp10_extract_src) != SImode)
                  {
                    enum machine_mode xmode;

                    xmode = GET_MODE (pdp10_extract_src);
                    if (xmode == VOIDmode)
                      xmode = SImode;

                    pdp10_extract_src = force_reg (xmode, pdp10_extract_src);
                    if (GET_MODE (pdp10_extract_src) != SImode)
                      pdp10_extract_src
                        = gen_rtx_SUBREG (SImode, pdp10_extract_src, 0);
                  }

                if (target != 0
                    && GET_CODE (target) == REG
                    && GET_MODE (target) == SImode)
                  pdp10_extract_target = target;
                else
                  pdp10_extract_target = gen_reg_rtx (SImode);

                emit_insn (gen_rtx_SET
                           (VOIDmode, pdp10_extract_target,
                            gen_rtx_ZERO_EXTRACT
                            (SImode, pdp10_extract_src,
                             GEN_INT (pdp10_extract_bits),
                             GEN_INT (pdp10_extract_pos))));
                return pdp10_extract_target;
              }
          }

        if (pdp10_shift_exact)
          {
            op0 = pdp10_extend_exact_integer_operand (op0,
                                                           pdp10_shift_bits,
                                                           pdp10_shift_unsigned);
            return expand_shift (code, SImode, op0, TREE_OPERAND (exp, 1),
                                 target, pdp10_shift_unsigned);
          }
#endif

        return expand_shift (code, mode, op0, TREE_OPERAND (exp, 1), target,
                             unsignedp);
      }

    case LROTATE_EXPR:
    case RROTATE_EXPR:
      if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
	subtarget = 0;
      op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
      return expand_shift (code, mode, op0, TREE_OPERAND (exp, 1), target,
			   unsignedp);

      /* Could determine the answer when only additive constants differ.  Also,
	 the addition of one can be handled by changing the condition.  */
    case LT_EXPR:
    case LE_EXPR:
    case GT_EXPR:
    case GE_EXPR:
    case EQ_EXPR:
    case NE_EXPR:
    case UNORDERED_EXPR:
    case ORDERED_EXPR:
    case UNLT_EXPR:
    case UNLE_EXPR:
    case UNGT_EXPR:
    case UNGE_EXPR:
    case UNEQ_EXPR:
      temp = do_store_flag (exp, target, tmode != VOIDmode ? tmode : mode, 0);
      if (temp != 0)
	return temp;

      /* For foo != 0, load foo, and if it is nonzero load 1 instead.  */
      if (code == NE_EXPR && integer_zerop (TREE_OPERAND (exp, 1))
	  && original_target
	  && GET_CODE (original_target) == REG
	  && (GET_MODE (original_target)
	      == TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)))))
	{
	  temp = expand_expr (TREE_OPERAND (exp, 0), original_target,
			      VOIDmode, 0);

	  /* If temp is constant, we can just compute the result.  */
	  if (GET_CODE (temp) == CONST_INT)
	    {
	      if (INTVAL (temp) != 0)
	        emit_move_insn (target, const1_rtx);
	      else
	        emit_move_insn (target, const0_rtx);

	      return target;
	    }

	  if (temp != original_target)
	    {
	      enum machine_mode mode1 = GET_MODE (temp);
	      if (mode1 == VOIDmode)
		mode1 = tmode != VOIDmode ? tmode : mode;
	      
	      temp = copy_to_mode_reg (mode1, temp);
	    }

	  op1 = gen_label_rtx ();
	  emit_cmp_and_jump_insns (temp, const0_rtx, EQ, NULL_RTX,
				   GET_MODE (temp), unsignedp, op1);
	  emit_move_insn (temp, const1_rtx);
	  emit_label (op1);
	  return temp;
	}

      /* If no set-flag instruction, must generate a conditional
	 store into a temporary variable.  Drop through
	 and handle this like && and ||.  */

    case TRUTH_ANDIF_EXPR:
    case TRUTH_ORIF_EXPR:
      if (! ignore
	  && (target == 0 || ! safe_from_p (target, exp, 1)
	      /* Make sure we don't have a hard reg (such as function's return
		 value) live across basic blocks, if not optimizing.  */
	      || (!optimize && GET_CODE (target) == REG
		  && REGNO (target) < FIRST_PSEUDO_REGISTER)))
	target = gen_reg_rtx (tmode != VOIDmode ? tmode : mode);

      if (target)
	emit_clr_insn (target);

      op1 = gen_label_rtx ();
      jumpifnot (exp, op1);

      if (target)
	emit_0_to_1_insn (target);

      emit_label (op1);
      return ignore ? const0_rtx : target;

    case TRUTH_NOT_EXPR:
      op0 = expand_expr (TREE_OPERAND (exp, 0), target, VOIDmode, 0);
      /* The parser is careful to generate TRUTH_NOT_EXPR
	 only with operands that are always zero or one.  */
      temp = expand_binop (mode, xor_optab, op0, const1_rtx,
			   target, 1, OPTAB_LIB_WIDEN);
      if (temp == 0)
	abort ();
      return temp;

    case COMPOUND_EXPR:
      expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode, 0);
      emit_queue ();
      return expand_expr (TREE_OPERAND (exp, 1),
			  (ignore ? const0_rtx : target),
			  VOIDmode, 0);

    case COND_EXPR:
      /* If we would have a "singleton" (see below) were it not for a
	 conversion in each arm, bring that conversion back out.  */
      if (TREE_CODE (TREE_OPERAND (exp, 1)) == NOP_EXPR
	  && TREE_CODE (TREE_OPERAND (exp, 2)) == NOP_EXPR
	  && (TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 1), 0))
	      == TREE_TYPE (TREE_OPERAND (TREE_OPERAND (exp, 2), 0))))
	{
	  tree iftrue = TREE_OPERAND (TREE_OPERAND (exp, 1), 0);
	  tree iffalse = TREE_OPERAND (TREE_OPERAND (exp, 2), 0);

	  if ((TREE_CODE_CLASS (TREE_CODE (iftrue)) == '2'
	       && operand_equal_p (iffalse, TREE_OPERAND (iftrue, 0), 0))
	      || (TREE_CODE_CLASS (TREE_CODE (iffalse)) == '2'
		  && operand_equal_p (iftrue, TREE_OPERAND (iffalse, 0), 0))
	      || (TREE_CODE_CLASS (TREE_CODE (iftrue)) == '1'
		  && operand_equal_p (iffalse, TREE_OPERAND (iftrue, 0), 0))
	      || (TREE_CODE_CLASS (TREE_CODE (iffalse)) == '1'
		  && operand_equal_p (iftrue, TREE_OPERAND (iffalse, 0), 0)))
	    return expand_expr (build1 (NOP_EXPR, type,
					build (COND_EXPR, TREE_TYPE (iftrue),
					       TREE_OPERAND (exp, 0),
					       iftrue, iffalse)),
				target, tmode, modifier);
	}

      {
	/* Note that COND_EXPRs whose type is a structure or union
	   are required to be constructed to contain assignments of
	   a temporary variable, so that we can evaluate them here
	   for side effect only.  If type is void, we must do likewise.  */

	/* If an arm of the branch requires a cleanup,
	   only that cleanup is performed.  */

	tree singleton = 0;
	tree binary_op = 0, unary_op = 0;

	/* If this is (A ? 1 : 0) and A is a condition, just evaluate it and
	   convert it to our mode, if necessary.  */
	if (integer_onep (TREE_OPERAND (exp, 1))
	    && integer_zerop (TREE_OPERAND (exp, 2))
	    && TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 0))) == '<')
	  {
	    if (ignore)
	      {
		expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode,
			     modifier);
		return const0_rtx;
	      }

	    op0 = expand_expr (TREE_OPERAND (exp, 0), target, mode, modifier);
	    if (GET_MODE (op0) == mode)
	      return op0;

	    if (target == 0)
	      target = gen_reg_rtx (mode);
	    convert_move (target, op0, unsignedp);
	    return target;
	  }

	/* Check for X ? A + B : A.  If we have this, we can copy A to the
	   output and conditionally add B.  Similarly for unary operations.
	   Don't do this if X has side-effects because those side effects
	   might affect A or B and the "?" operation is a sequence point in
	   ANSI.  (operand_equal_p tests for side effects.)  */

	if (TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 1))) == '2'
	    && operand_equal_p (TREE_OPERAND (exp, 2),
				TREE_OPERAND (TREE_OPERAND (exp, 1), 0), 0))
	  singleton = TREE_OPERAND (exp, 2), binary_op = TREE_OPERAND (exp, 1);
	else if (TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 2))) == '2'
		 && operand_equal_p (TREE_OPERAND (exp, 1),
				     TREE_OPERAND (TREE_OPERAND (exp, 2), 0), 0))
	  singleton = TREE_OPERAND (exp, 1), binary_op = TREE_OPERAND (exp, 2);
	else if (TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 1))) == '1'
		 && operand_equal_p (TREE_OPERAND (exp, 2),
				     TREE_OPERAND (TREE_OPERAND (exp, 1), 0), 0))
	  singleton = TREE_OPERAND (exp, 2), unary_op = TREE_OPERAND (exp, 1);
	else if (TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 2))) == '1'
		 && operand_equal_p (TREE_OPERAND (exp, 1),
				     TREE_OPERAND (TREE_OPERAND (exp, 2), 0), 0))
	  singleton = TREE_OPERAND (exp, 1), unary_op = TREE_OPERAND (exp, 2);

	/* If we are not to produce a result, we have no target.  Otherwise,
	   if a target was specified use it; it will not be used as an
	   intermediate target unless it is safe.  If no target, use a
	   temporary.  */

	if (ignore)
	  temp = 0;
	else if (original_target
		 && (safe_from_p (original_target, TREE_OPERAND (exp, 0), 1)
		     || (singleton && GET_CODE (original_target) == REG
			 && REGNO (original_target) >= FIRST_PSEUDO_REGISTER
			 && original_target == var_rtx (singleton)))
		 && GET_MODE (original_target) == mode
#ifdef HAVE_conditional_move
		 && (! can_conditionally_move_p (mode)
		     || GET_CODE (original_target) == REG
		     || TREE_ADDRESSABLE (type))
#endif
		 && (GET_CODE (original_target) != MEM
		     || TREE_ADDRESSABLE (type)))
	  temp = original_target;
	else if (TREE_ADDRESSABLE (type))
	  abort ();
	else
	  temp = assign_temp (type, 0, 0, 1);

	/* If we had X ? A + C : A, with C a constant power of 2, and we can
	   do the test of X as a store-flag operation, do this as
	   A + ((X != 0) << log C).  Similarly for other simple binary
	   operators.  Only do for C == 1 if BRANCH_COST is low.  */
	if (temp && singleton && binary_op
	    && (TREE_CODE (binary_op) == PLUS_EXPR
		|| TREE_CODE (binary_op) == MINUS_EXPR
		|| TREE_CODE (binary_op) == BIT_IOR_EXPR
		|| TREE_CODE (binary_op) == BIT_XOR_EXPR)
	    && (BRANCH_COST >= 3 ? integer_pow2p (TREE_OPERAND (binary_op, 1))
		: integer_onep (TREE_OPERAND (binary_op, 1)))
	    && TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 0))) == '<')
	  {
	    rtx result;
	    optab boptab = (TREE_CODE (binary_op) == PLUS_EXPR
                            ? (TYPE_TRAP_SIGNED (TREE_TYPE (binary_op))
                               ? addv_optab : add_optab)
                            : TREE_CODE (binary_op) == MINUS_EXPR
                              ? (TYPE_TRAP_SIGNED (TREE_TYPE (binary_op))
                                 ? subv_optab : sub_optab)
                            : TREE_CODE (binary_op) == BIT_IOR_EXPR ? ior_optab
                            : xor_optab);

	    /* If we had X ? A : A + 1, do this as A + (X == 0).

	       We have to invert the truth value here and then put it
	       back later if do_store_flag fails.  We cannot simply copy
	       TREE_OPERAND (exp, 0) to another variable and modify that
	       because invert_truthvalue can modify the tree pointed to
	       by its argument.  */
	    if (singleton == TREE_OPERAND (exp, 1))
	      TREE_OPERAND (exp, 0)
		= invert_truthvalue (TREE_OPERAND (exp, 0));

	    result = do_store_flag (TREE_OPERAND (exp, 0),
				    (safe_from_p (temp, singleton, 1)
				     ? temp : NULL_RTX),
				    mode, BRANCH_COST <= 1);

	    if (result != 0 && ! integer_onep (TREE_OPERAND (binary_op, 1)))
	      result = expand_shift (LSHIFT_EXPR, mode, result,
				     build_int_2 (tree_log2
						  (TREE_OPERAND
						   (binary_op, 1)),
						  0),
				     (safe_from_p (temp, singleton, 1)
				      ? temp : NULL_RTX), 0);

	    if (result)
	      {
		op1 = expand_expr (singleton, NULL_RTX, VOIDmode, 0);
		return expand_binop (mode, boptab, op1, result, temp,
				     unsignedp, OPTAB_LIB_WIDEN);
	      }
	    else if (singleton == TREE_OPERAND (exp, 1))
	      TREE_OPERAND (exp, 0)
		= invert_truthvalue (TREE_OPERAND (exp, 0));
	  }

	do_pending_stack_adjust ();
	NO_DEFER_POP;
	op0 = gen_label_rtx ();

	if (singleton && ! TREE_SIDE_EFFECTS (TREE_OPERAND (exp, 0)))
	  {
	    if (temp != 0)
	      {
		/* If the target conflicts with the other operand of the
		   binary op, we can't use it.  Also, we can't use the target
		   if it is a hard register, because evaluating the condition
		   might clobber it.  */
		if ((binary_op
		     && ! safe_from_p (temp, TREE_OPERAND (binary_op, 1), 1))
		    || (GET_CODE (temp) == REG
			&& REGNO (temp) < FIRST_PSEUDO_REGISTER))
		  temp = gen_reg_rtx (mode);
		store_expr (singleton, temp, 0);
	      }
	    else
	      expand_expr (singleton,
			   ignore ? const0_rtx : NULL_RTX, VOIDmode, 0);
	    if (singleton == TREE_OPERAND (exp, 1))
	      jumpif (TREE_OPERAND (exp, 0), op0);
	    else
	      jumpifnot (TREE_OPERAND (exp, 0), op0);

	    start_cleanup_deferral ();
	    if (binary_op && temp == 0)
	      /* Just touch the other operand.  */
	      expand_expr (TREE_OPERAND (binary_op, 1),
			   ignore ? const0_rtx : NULL_RTX, VOIDmode, 0);
	    else if (binary_op)
	      store_expr (build (TREE_CODE (binary_op), type,
				 make_tree (type, temp),
				 TREE_OPERAND (binary_op, 1)),
			  temp, 0);
	    else
	      store_expr (build1 (TREE_CODE (unary_op), type,
				  make_tree (type, temp)),
			  temp, 0);
	    op1 = op0;
	  }
	/* Check for A op 0 ? A : FOO and A op 0 ? FOO : A where OP is any
	   comparison operator.  If we have one of these cases, set the
	   output to A, branch on A (cse will merge these two references),
	   then set the output to FOO.  */
	else if (temp
		 && TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 0))) == '<'
		 && integer_zerop (TREE_OPERAND (TREE_OPERAND (exp, 0), 1))
		 && operand_equal_p (TREE_OPERAND (TREE_OPERAND (exp, 0), 0),
				     TREE_OPERAND (exp, 1), 0)
		 && (! TREE_SIDE_EFFECTS (TREE_OPERAND (exp, 0))
		     || TREE_CODE (TREE_OPERAND (exp, 1)) == SAVE_EXPR)
		 && safe_from_p (temp, TREE_OPERAND (exp, 2), 1))
	  {
	    if (GET_CODE (temp) == REG
		&& REGNO (temp) < FIRST_PSEUDO_REGISTER)
	      temp = gen_reg_rtx (mode);
	    store_expr (TREE_OPERAND (exp, 1), temp, 0);
	    jumpif (TREE_OPERAND (exp, 0), op0);

	    start_cleanup_deferral ();
	    store_expr (TREE_OPERAND (exp, 2), temp, 0);
	    op1 = op0;
	  }
	else if (temp
		 && TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 0))) == '<'
		 && integer_zerop (TREE_OPERAND (TREE_OPERAND (exp, 0), 1))
		 && operand_equal_p (TREE_OPERAND (TREE_OPERAND (exp, 0), 0),
				     TREE_OPERAND (exp, 2), 0)
		 && (! TREE_SIDE_EFFECTS (TREE_OPERAND (exp, 0))
		     || TREE_CODE (TREE_OPERAND (exp, 2)) == SAVE_EXPR)
		 && safe_from_p (temp, TREE_OPERAND (exp, 1), 1))
	  {
	    if (GET_CODE (temp) == REG
		&& REGNO (temp) < FIRST_PSEUDO_REGISTER)
	      temp = gen_reg_rtx (mode);
	    store_expr (TREE_OPERAND (exp, 2), temp, 0);
	    jumpifnot (TREE_OPERAND (exp, 0), op0);

	    start_cleanup_deferral ();
	    store_expr (TREE_OPERAND (exp, 1), temp, 0);
	    op1 = op0;
	  }
	else
	  {
	    op1 = gen_label_rtx ();
	    jumpifnot (TREE_OPERAND (exp, 0), op0);

	    start_cleanup_deferral ();

	    /* One branch of the cond can be void, if it never returns. For
	       example A ? throw : E  */
	    if (temp != 0
		&& TREE_TYPE (TREE_OPERAND (exp, 1)) != void_type_node)
	      store_expr (TREE_OPERAND (exp, 1), temp, 0);
	    else
	      expand_expr (TREE_OPERAND (exp, 1),
			   ignore ? const0_rtx : NULL_RTX, VOIDmode, 0);
	    end_cleanup_deferral ();
	    emit_queue ();
	    emit_jump_insn (gen_jump (op1));
	    emit_barrier ();
	    emit_label (op0);
	    start_cleanup_deferral ();
	    if (temp != 0
		&& TREE_TYPE (TREE_OPERAND (exp, 2)) != void_type_node)
	      store_expr (TREE_OPERAND (exp, 2), temp, 0);
	    else
	      expand_expr (TREE_OPERAND (exp, 2),
			   ignore ? const0_rtx : NULL_RTX, VOIDmode, 0);
	  }

	end_cleanup_deferral ();

	emit_queue ();
	emit_label (op1);
	OK_DEFER_POP;

	return temp;
      }

    case TARGET_EXPR:
      {
	/* Something needs to be initialized, but we didn't know
	   where that thing was when building the tree.  For example,
	   it could be the return value of a function, or a parameter
	   to a function which lays down in the stack, or a temporary
	   variable which must be passed by reference.

	   We guarantee that the expression will either be constructed
	   or copied into our original target.  */

	tree slot = TREE_OPERAND (exp, 0);
	tree cleanups = NULL_TREE;
	tree exp1;

	if (TREE_CODE (slot) != VAR_DECL)
	  abort ();

	if (! ignore)
	  target = original_target;

	/* Set this here so that if we get a target that refers to a
	   register variable that's already been used, put_reg_into_stack
	   knows that it should fix up those uses.  */
	TREE_USED (slot) = 1;

	if (target == 0)
	  {
	    if (DECL_RTL_SET_P (slot))
	      {
		target = DECL_RTL (slot);
		/* If we have already expanded the slot, so don't do
		   it again.  (mrs)  */
		if (TREE_OPERAND (exp, 1) == NULL_TREE)
		  return target;
	      }
	    else
	      {
		target = assign_temp (type, 2, 0, 1);
		/* All temp slots at this level must not conflict.  */
		preserve_temp_slots (target);
		SET_DECL_RTL (slot, target);
		if (TREE_ADDRESSABLE (slot))
		  put_var_into_stack (slot);

		/* Since SLOT is not known to the called function
		   to belong to its stack frame, we must build an explicit
		   cleanup.  This case occurs when we must build up a reference
		   to pass the reference as an argument.  In this case,
		   it is very likely that such a reference need not be
		   built here.  */

		if (TREE_OPERAND (exp, 2) == 0)
		  TREE_OPERAND (exp, 2)
		    = (*lang_hooks.maybe_build_cleanup) (slot);
		cleanups = TREE_OPERAND (exp, 2);
	      }
	  }
	else
	  {
	    /* This case does occur, when expanding a parameter which
	       needs to be constructed on the stack.  The target
	       is the actual stack address that we want to initialize.
	       The function we call will perform the cleanup in this case.  */

	    /* If we have already assigned it space, use that space,
	       not target that we were passed in, as our target
	       parameter is only a hint.  */
	    if (DECL_RTL_SET_P (slot))
	      {
		target = DECL_RTL (slot);
		/* If we have already expanded the slot, so don't do
                   it again.  (mrs)  */
		if (TREE_OPERAND (exp, 1) == NULL_TREE)
		  return target;
	      }
	    else
	      {
		SET_DECL_RTL (slot, target);
		/* If we must have an addressable slot, then make sure that
		   the RTL that we just stored in slot is OK.  */
		if (TREE_ADDRESSABLE (slot))
		  put_var_into_stack (slot);
	      }
	  }

	exp1 = TREE_OPERAND (exp, 3) = TREE_OPERAND (exp, 1);
	/* Mark it as expanded.  */
	TREE_OPERAND (exp, 1) = NULL_TREE;

	store_expr (exp1, target, 0);

	expand_decl_cleanup_eh (NULL_TREE, cleanups, CLEANUP_EH_ONLY (exp));

	return target;
      }

    case INIT_EXPR:
      {
	tree lhs = TREE_OPERAND (exp, 0);
	tree rhs = TREE_OPERAND (exp, 1);

	temp = expand_assignment (lhs, rhs, ! ignore, original_target != 0);
	return temp;
      }

    case MODIFY_EXPR:
      {
	/* If lhs is complex, expand calls in rhs before computing it.
	   That's so we don't compute a pointer and save it over a
	   call.  If lhs is simple, compute it first so we can give it
	   as a target if the rhs is just a call.  This avoids an
	   extra temp and copy and that prevents a partial-subsumption
	   which makes bad code.  Actually we could treat
	   component_ref's of vars like vars.  */

	tree lhs = TREE_OPERAND (exp, 0);
	tree rhs = TREE_OPERAND (exp, 1);

	temp = 0;

	/* Check for |= or &= of a bitfield of size one into another bitfield
	   of size 1.  In this case, (unless we need the result of the
	   assignment) we can do this more efficiently with a
	   test followed by an assignment, if necessary.

	   ??? At this point, we can't get a BIT_FIELD_REF here.  But if
	   things change so we do, this code should be enhanced to
	   support it.  */
	if (ignore
	    && TREE_CODE (lhs) == COMPONENT_REF
	    && (TREE_CODE (rhs) == BIT_IOR_EXPR
		|| TREE_CODE (rhs) == BIT_AND_EXPR)
	    && TREE_OPERAND (rhs, 0) == lhs
	    && TREE_CODE (TREE_OPERAND (rhs, 1)) == COMPONENT_REF
	    && integer_onep (DECL_SIZE (TREE_OPERAND (lhs, 1)))
	    && integer_onep (DECL_SIZE (TREE_OPERAND (TREE_OPERAND (rhs, 1), 1))))
	  {
	    rtx label = gen_label_rtx ();

	    do_jump (TREE_OPERAND (rhs, 1),
		     TREE_CODE (rhs) == BIT_IOR_EXPR ? label : 0,
		     TREE_CODE (rhs) == BIT_AND_EXPR ? label : 0);
	    expand_assignment (lhs, convert (TREE_TYPE (rhs),
					     (TREE_CODE (rhs) == BIT_IOR_EXPR
					      ? integer_one_node
					      : integer_zero_node)),
			       0, 0);
	    do_pending_stack_adjust ();
	    emit_label (label);
	    return const0_rtx;
	  }

	temp = expand_assignment (lhs, rhs, ! ignore, original_target != 0);
	
	return temp;
      }

    case RETURN_EXPR:
      if (!TREE_OPERAND (exp, 0))
	expand_null_return ();
      else
	expand_return (TREE_OPERAND (exp, 0));
      return const0_rtx;

    case PREINCREMENT_EXPR:
    case PREDECREMENT_EXPR:
      return expand_increment (exp, 0, ignore);

    case POSTINCREMENT_EXPR:
    case POSTDECREMENT_EXPR:
      /* Faster to treat as pre-increment if result is not used.  */
      return expand_increment (exp, ! ignore, ignore);

    case ADDR_EXPR:
#ifdef MD_EXPAND_ADDR_EXP
      return MD_EXPAND_ADDR_EXP (exp, type, target, ignore, modifier);
#else
      /* If nonzero, TEMP will be set to the address of something that might
	 be a MEM corresponding to a stack slot.  */
      temp = 0;

      /* Are we taking the address of a nested function?  */
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == FUNCTION_DECL
	  && decl_function_context (TREE_OPERAND (exp, 0)) != 0
	  && ! DECL_NO_STATIC_CHAIN (TREE_OPERAND (exp, 0))
	  && ! TREE_STATIC (exp))
	{
	  op0 = trampoline_address (TREE_OPERAND (exp, 0));
	  op0 = force_operand (op0, target);
	}
      /* If we are taking the address of something erroneous, just
	 return a zero.  */
      else if (TREE_CODE (TREE_OPERAND (exp, 0)) == ERROR_MARK)
	return const0_rtx;
      /* If we are taking the address of a constant and are at the
	 top level, we have to use output_constant_def since we can't
	 call force_const_mem at top level.  */
      else if (cfun == 0
	       && (TREE_CODE (TREE_OPERAND (exp, 0)) == CONSTRUCTOR
		   || (TREE_CODE_CLASS (TREE_CODE (TREE_OPERAND (exp, 0)))
		       == 'c')))
	op0 = XEXP (output_constant_def (TREE_OPERAND (exp, 0), 0), 0);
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
	  else if (GET_CODE (op0) == REG || GET_CODE (op0) == SUBREG
		   || GET_CODE (op0) == CONCAT || GET_CODE (op0) == ADDRESSOF
		   || GET_CODE (op0) == PARALLEL)
	    {
	      /* If the operand is a SAVE_EXPR, we can deal with this by
		 forcing the SAVE_EXPR into memory.  */
	      if (TREE_CODE (TREE_OPERAND (exp, 0)) == SAVE_EXPR)
		{
		  put_var_into_stack (TREE_OPERAND (exp, 0));
		  op0 = SAVE_EXPR_RTL (TREE_OPERAND (exp, 0));
		}
	      else
		{
		  /* If this object is in a register, it can't be BLKmode.  */
		  tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));
		  rtx memloc = assign_temp (inner_type, 1, 1, 1);

		  if (GET_CODE (op0) == PARALLEL)
		    /* Handle calls that pass values in multiple
		       non-contiguous locations.  The Irix 6 ABI has examples
		       of this.  */
		    emit_group_store (memloc, op0, 
				      int_size_in_bytes (inner_type));
		  else
		    emit_move_insn (memloc, op0);
		  
		  op0 = memloc;
		}
	    }

	  if (GET_CODE (op0) != MEM)
	    abort ();

	  mark_temp_addr_taken (op0);
	  if (modifier == EXPAND_SUM || modifier == EXPAND_INITIALIZER)
	    {
	      op0 = XEXP (op0, 0);
#ifdef POINTERS_EXTEND_UNSIGNED
	      if (GET_MODE (op0) == Pmode && GET_MODE (op0) != mode
		  && mode == ptr_mode)
		op0 = convert_memory_address (ptr_mode, op0);
#endif
	      return op0;
	    }

	  /* If OP0 is not aligned as least as much as the type requires, we
	     need to make a temporary, copy OP0 to it, and take the address of
	     the temporary.  We want to use the alignment of the type, not of
	     the operand.  Note that this is incorrect for FUNCTION_TYPE, but
	     the test for BLKmode means that can't happen.  The test for
	     BLKmode is because we never make mis-aligned MEMs with
	     non-BLKmode.

	     We don't need to do this at all if the machine doesn't have
	     strict alignment.  */
	  if (STRICT_ALIGNMENT && GET_MODE (op0) == BLKmode
	      && (TYPE_ALIGN (TREE_TYPE (TREE_OPERAND (exp, 0)))
		  > MEM_ALIGN (op0))
	      && MEM_ALIGN (op0) < BIGGEST_ALIGNMENT)
	    {
	      tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));
	      rtx new
		= assign_stack_temp_for_type
		  (TYPE_MODE (inner_type),
		   MEM_SIZE (op0) ? INTVAL (MEM_SIZE (op0))
		   : int_size_in_bytes (inner_type),
		   1, build_qualified_type (inner_type,
					    (TYPE_QUALS (inner_type)
					     | TYPE_QUAL_CONST)));

	      if (TYPE_ALIGN_OK (inner_type))
		abort ();

	      emit_block_move (new, op0, expr_size (TREE_OPERAND (exp, 0)));
	      op0 = new;
	    }

	  op0 = force_operand (XEXP (op0, 0), target);
	}

      if (flag_force_addr
	  && GET_CODE (op0) != REG
	  && modifier != EXPAND_CONST_ADDRESS
	  && modifier != EXPAND_INITIALIZER
	  && modifier != EXPAND_SUM)
	op0 = force_reg (Pmode, op0);

      if (GET_CODE (op0) == REG
	  && ! REG_USERVAR_P (op0))
	mark_reg_pointer (op0, TYPE_ALIGN (TREE_TYPE (type)));

#ifdef POINTERS_EXTEND_UNSIGNED
      if (GET_MODE (op0) == Pmode && GET_MODE (op0) != mode
	  && mode == ptr_mode)
	op0 = convert_memory_address (ptr_mode, op0);
#endif

      return op0;
#endif /* MD_EXPAND_ADDR_EXP */

    case ENTRY_VALUE_EXPR:
      abort ();

    /* COMPLEX type for Extended Pascal & Fortran  */
    case COMPLEX_EXPR:
      {
	enum machine_mode mode = TYPE_MODE (TREE_TYPE (TREE_TYPE (exp)));
	rtx insns;

	/* Get the rtx code of the operands.  */
	op0 = expand_expr (TREE_OPERAND (exp, 0), 0, VOIDmode, 0);
	op1 = expand_expr (TREE_OPERAND (exp, 1), 0, VOIDmode, 0);

	if (! target)
	  target = gen_reg_rtx (TYPE_MODE (TREE_TYPE (exp)));

	start_sequence ();

	/* Move the real (op0) and imaginary (op1) parts to their location.  */
	emit_move_insn (gen_realpart (mode, target), op0);
	emit_move_insn (gen_imagpart (mode, target), op1);

	insns = get_insns ();
	end_sequence ();

	/* Complex construction should appear as a single unit.  */
	/* If TARGET is a CONCAT, we got insns like RD = RS, ID = IS,
	   each with a separate pseudo as destination.
	   It's not correct for flow to treat them as a unit.  */
	if (GET_CODE (target) != CONCAT)
	  emit_no_conflict_block (insns, target, op0, op1, NULL_RTX);
	else
	  emit_insns (insns);

	return target;
      }

    case REALPART_EXPR:
    case IMAGPART_EXPR:
#if REAL_BITS_PER_UNIT == 36
      if (modifier == EXPAND_NORMAL)
        {
          rtx value = pdp10_packed_complex_part_access (exp, NULL_TREE);
          if (value)
            return value;
        }
#endif
      op0 = expand_expr (TREE_OPERAND (exp, 0), 0, VOIDmode, 0);
      return code == REALPART_EXPR ? gen_realpart (mode, op0)
                                  : gen_imagpart (mode, op0);

    case CONJ_EXPR:
      {
	enum machine_mode partmode = TYPE_MODE (TREE_TYPE (TREE_TYPE (exp)));
	rtx imag_t;
	rtx insns;

	op0 = expand_expr (TREE_OPERAND (exp, 0), 0, VOIDmode, 0);

	if (! target)
	  target = gen_reg_rtx (mode);

	start_sequence ();

	/* Store the realpart and the negated imagpart to target.  */
	emit_move_insn (gen_realpart (partmode, target),
			gen_realpart (partmode, op0));

	imag_t = gen_imagpart (partmode, target);
	temp = expand_unop (partmode,
                            ! unsignedp && flag_trapv
                            && (GET_MODE_CLASS(partmode) == MODE_INT)
                            ? negv_optab : neg_optab,
			    gen_imagpart (partmode, op0), imag_t, 0);
	if (temp != imag_t)
	  emit_move_insn (imag_t, temp);

	insns = get_insns ();
	end_sequence ();

	/* Conjugate should appear as a single unit
	   If TARGET is a CONCAT, we got insns like RD = RS, ID = - IS,
	   each with a separate pseudo as destination.
	   It's not correct for flow to treat them as a unit.  */
	if (GET_CODE (target) != CONCAT)
	  emit_no_conflict_block (insns, target, op0, NULL_RTX, NULL_RTX);
	else
	  emit_insns (insns);

	return target;
      }

    case TRY_CATCH_EXPR:
      {
	tree handler = TREE_OPERAND (exp, 1);

	expand_eh_region_start ();

	op0 = expand_expr (TREE_OPERAND (exp, 0), 0, VOIDmode, 0);

	expand_eh_region_end_cleanup (handler);

	return op0;
      }

    case TRY_FINALLY_EXPR:
      {
	tree try_block = TREE_OPERAND (exp, 0);
	tree finally_block = TREE_OPERAND (exp, 1);
	rtx finally_label = gen_label_rtx ();
	rtx done_label = gen_label_rtx ();
	rtx return_link = gen_reg_rtx (Pmode);
	tree cleanup = build (GOTO_SUBROUTINE_EXPR, void_type_node,
			      (tree) finally_label, (tree) return_link);
	TREE_SIDE_EFFECTS (cleanup) = 1;

	/* Start a new binding layer that will keep track of all cleanup
	   actions to be performed.  */
	expand_start_bindings (2);

	target_temp_slot_level = temp_slot_level;

	expand_decl_cleanup (NULL_TREE, cleanup);
	op0 = expand_expr (try_block, target, tmode, modifier);

	preserve_temp_slots (op0);
	expand_end_bindings (NULL_TREE, 0, 0);
	emit_jump (done_label);
	emit_label (finally_label);
	expand_expr (finally_block, const0_rtx, VOIDmode, 0);
	emit_indirect_jump (return_link);
	emit_label (done_label);
	return op0;
      }

    case GOTO_SUBROUTINE_EXPR:
      {
	rtx subr = (rtx) TREE_OPERAND (exp, 0);
	rtx return_link = *(rtx *) &TREE_OPERAND (exp, 1);
	rtx return_address = gen_label_rtx ();
	emit_move_insn (return_link,
			gen_rtx_LABEL_REF (Pmode, return_address));
	emit_jump (subr);
	emit_label (return_address);
	return const0_rtx;
      }

    case VA_ARG_EXPR:
      return expand_builtin_va_arg (TREE_OPERAND (exp, 0), type);

    case EXC_PTR_EXPR:
      return get_exception_pointer (cfun);

    case FDESC_EXPR:
      /* Function descriptors are not valid except for as
	 initialization constants, and should not be expanded.  */
      abort ();

    default:
      return (*lang_hooks.expand_expr) (exp, original_target, tmode, modifier);
    }

  /* Here to do an ordinary binary operator, generating an instruction
     from the optab already placed in `this_optab'.  */
 binop:
  if (! safe_from_p (subtarget, TREE_OPERAND (exp, 1), 1))
    subtarget = 0;
  op0 = expand_expr (TREE_OPERAND (exp, 0), subtarget, VOIDmode, 0);
  op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
 binop2:
  if (TARGET_166 && !TARGET_EXTENDED && optimize_size
      && mode == SImode && this_optab == and_optab)
    {
      if (GET_CODE (op0) == MEM && RTX_UNCHANGING_P (op0)
          && !MEM_VOLATILE_P (op0)) op0 = force_not_mem (op0);
      if (GET_CODE (op1) == MEM && RTX_UNCHANGING_P (op1)
          && !MEM_VOLATILE_P (op1)) op1 = force_not_mem (op1);
    }
#ifdef MD_EXPAND_BINOP
  temp = MD_EXPAND_BINOP (mode, this_optab, op0, op1, target, unsignedp,
			  OPTAB_LIB_WIDEN, exp);
#else
  temp = expand_binop (mode, this_optab, op0, op1, target,
		       unsignedp, OPTAB_LIB_WIDEN);
#endif
  if (temp == 0)
    abort ();
  return temp;
}

/* Subroutine of above: returns 1 if OFFSET corresponds to an offset that
   when applied to the address of EXP produces an address known to be
   aligned more than BIGGEST_ALIGNMENT.  */

static int
is_aligning_offset (offset, exp)
     tree offset;
     tree exp;
{
  /* Strip off any conversions and WITH_RECORD_EXPR nodes.  */
  while (TREE_CODE (offset) == NON_LVALUE_EXPR
	 || TREE_CODE (offset) == NOP_EXPR
	 || TREE_CODE (offset) == CONVERT_EXPR
	 || TREE_CODE (offset) == WITH_RECORD_EXPR)
    offset = TREE_OPERAND (offset, 0);

  /* We must now have a BIT_AND_EXPR with a constant that is one less than
     power of 2 and which is larger than BIGGEST_ALIGNMENT.  */
  if (TREE_CODE (offset) != BIT_AND_EXPR
      || !host_integerp (TREE_OPERAND (offset, 1), 1)
      || compare_tree_int (TREE_OPERAND (offset, 1), BIGGEST_ALIGNMENT) <= 0
      || !exact_log2 (tree_low_cst (TREE_OPERAND (offset, 1), 1) + 1) < 0)
    return 0;

  /* Look at the first operand of BIT_AND_EXPR and strip any conversion.
     It must be NEGATE_EXPR.  Then strip any more conversions.  */
  offset = TREE_OPERAND (offset, 0);
  while (TREE_CODE (offset) == NON_LVALUE_EXPR
	 || TREE_CODE (offset) == NOP_EXPR
	 || TREE_CODE (offset) == CONVERT_EXPR)
    offset = TREE_OPERAND (offset, 0);

  if (TREE_CODE (offset) != NEGATE_EXPR)
    return 0;

  offset = TREE_OPERAND (offset, 0);
  while (TREE_CODE (offset) == NON_LVALUE_EXPR
	 || TREE_CODE (offset) == NOP_EXPR
	 || TREE_CODE (offset) == CONVERT_EXPR)
    offset = TREE_OPERAND (offset, 0);

  /* This must now be the address either of EXP or of a PLACEHOLDER_EXPR
     whose type is the same as EXP.  */
  return (TREE_CODE (offset) == ADDR_EXPR
	  && (TREE_OPERAND (offset, 0) == exp
	      || (TREE_CODE (TREE_OPERAND (offset, 0)) == PLACEHOLDER_EXPR
		  && (TREE_TYPE (TREE_OPERAND (offset, 0))
		      == TREE_TYPE (exp)))));
}

/* Return the tree node if a ARG corresponds to a string constant or zero
   if it doesn't.  If we return non-zero, set *PTR_OFFSET to the offset
   in bytes within the string that ARG is accessing.  The type of the
   offset will be `sizetype'.  */

tree
string_constant (arg, ptr_offset)
     tree arg;
     tree *ptr_offset;
{
  STRIP_NOPS (arg);

  if (TREE_CODE (arg) == ADDR_EXPR
      && TREE_CODE (TREE_OPERAND (arg, 0)) == STRING_CST)
    {
      *ptr_offset = size_zero_node;
      return TREE_OPERAND (arg, 0);
    }
  else if (TREE_CODE (arg) == PLUS_EXPR)
    {
      tree arg0 = TREE_OPERAND (arg, 0);
      tree arg1 = TREE_OPERAND (arg, 1);

      STRIP_NOPS (arg0);
      STRIP_NOPS (arg1);

      if (TREE_CODE (arg0) == ADDR_EXPR
	  && TREE_CODE (TREE_OPERAND (arg0, 0)) == STRING_CST)
	{
	  *ptr_offset = convert (sizetype, arg1);
	  return TREE_OPERAND (arg0, 0);
	}
      else if (TREE_CODE (arg1) == ADDR_EXPR
	       && TREE_CODE (TREE_OPERAND (arg1, 0)) == STRING_CST)
	{
	  *ptr_offset = convert (sizetype, arg0);
	  return TREE_OPERAND (arg1, 0);
	}
    }

  return 0;
}

/* Expand code for a post- or pre- increment or decrement
   and return the RTX for the result.
   POST is 1 for postinc/decrements and 0 for preinc/decrements.  */

static rtx
expand_increment (exp, post, ignore)
     tree exp;
     int post, ignore;
{
  rtx op0, op1;
  rtx temp, value;
  tree incremented = TREE_OPERAND (exp, 0);
  optab this_optab = add_optab;
  int icode;
  enum machine_mode mode = TYPE_MODE (TREE_TYPE (exp));
  int op0_is_copy = 0;
  int single_insn = 0;
  /* 1 means we can't store into OP0 directly,
     because it is a subreg narrower than a word,
     and we don't dare clobber the rest of the word.  */
  int bad_subreg = 0;

  /* Stabilize any component ref that might need to be
     evaluated more than once below.  */
  if (!post
      || (TREE_CODE (incremented) == INDIRECT_REF
          && (pdp10_exact32_type_p (TREE_TYPE (incremented))
              || (TARGET_EXTENDED && INTEGRAL_TYPE_P (TREE_TYPE (incremented))
                  && TYPE_PRECISION (TREE_TYPE (incremented)) == 16)))
      || TREE_CODE (incremented) == BIT_FIELD_REF
      || (TREE_CODE (incremented) == COMPONENT_REF
	  && (TREE_CODE (TREE_OPERAND (incremented, 0)) != INDIRECT_REF
	      || DECL_BIT_FIELD (TREE_OPERAND (incremented, 1)))))
    incremented = stabilize_reference (incremented);
  /* Nested *INCREMENT_EXPRs can happen in C++.  We must force innermost
     ones into save exprs so that they don't accidentally get evaluated
     more than once by the code below.  */
  if (TREE_CODE (incremented) == PREINCREMENT_EXPR
      || TREE_CODE (incremented) == PREDECREMENT_EXPR)
    incremented = save_expr (incremented);

  /* Compute the operands as RTX.
     Note whether OP0 is the actual lvalue or a copy of it:
     I believe it is a copy iff it is a register or subreg
     and insns were generated in computing it.  */

  temp = get_last_insn ();
  op0 = expand_expr (incremented, NULL_RTX, VOIDmode, 0);

  /* If OP0 is a SUBREG made for a promoted variable, we cannot increment
     in place but instead must do sign- or zero-extension during assignment,
     so we copy it into a new register and let the code below use it as
     a copy.

     Note that we can safely modify this SUBREG since it is know not to be
     shared (it was made by the expand_expr call above).  */

  if (GET_CODE (op0) == SUBREG && SUBREG_PROMOTED_VAR_P (op0))
    {
      if (post)
	SUBREG_REG (op0) = copy_to_reg (SUBREG_REG (op0));
      else
	bad_subreg = 1;
    }
  else if (GET_CODE (op0) == SUBREG
	   && GET_MODE_BITSIZE (GET_MODE (op0)) < BITS_PER_WORD)
    {
      /* We cannot increment this SUBREG in place.  If we are
	 post-incrementing, get a copy of the old value.  Otherwise,
	 just mark that we cannot increment in place.  */
      if (post)
	op0 = copy_to_reg (op0);
      else
	bad_subreg = 1;
    }

  op0_is_copy = ((GET_CODE (op0) == SUBREG || GET_CODE (op0) == REG)
		 && temp != get_last_insn ());
  op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);

  /* Decide whether incrementing or decrementing.  */
  if (TREE_CODE (exp) == POSTDECREMENT_EXPR
      || TREE_CODE (exp) == PREDECREMENT_EXPR)
    this_optab = sub_optab;

  /* Convert decrement by a constant into a negative increment.  */
  if (this_optab == sub_optab
      && GET_CODE (op1) == CONST_INT)
    {
      op1 = GEN_INT (-INTVAL (op1));
      this_optab = add_optab;
    }

  if (TYPE_TRAP_SIGNED (TREE_TYPE (exp)))
    this_optab = this_optab == add_optab ? addv_optab : subv_optab;

  /* PDP-6 can update an ordinary word and return the new value in
     one instruction.  Keep the actual value, not an lvalue that
     the caller would reload.  Do not bypass narrow integer,
     pointer, trapping, postincrement or writeback expansion.  */
  if (!post && !ignore && !op0_is_copy && !bad_subreg
      && this_optab == add_optab && mode == SImode
      && INTEGRAL_TYPE_P (TREE_TYPE (exp))
      && TYPE_PRECISION (TREE_TYPE (exp)) == BITS_PER_WORD)
    {
      rtx result = pdp10_expand_word_preinc (op0, op1);
      if (result)
        return result;
    }

  /* For a preincrement, see if we can do this with a single instruction.  */
  if (!post)
    {
      icode = (int) this_optab->handlers[(int) mode].insn_code;
      if (icode != (int) CODE_FOR_nothing
	  /* Make sure that OP0 is valid for operands 0 and 1
	     of the insn we want to queue.  */
	  && (*insn_data[icode].operand[0].predicate) (op0, mode)
	  && (*insn_data[icode].operand[1].predicate) (op0, mode)
	  && (*insn_data[icode].operand[2].predicate) (op1, mode))
	single_insn = 1;
    }

  /* If OP0 is not the actual lvalue, but rather a copy in a register,
     then we cannot just increment OP0.  We must therefore contrive to
     increment the original value.  Then, for postincrement, we can return
     OP0 since it is a copy of the old value.  For preincrement, expand here
     unless we can do it with a single insn.

     Likewise if storing directly into OP0 would clobber high bits
     we need to preserve (bad_subreg).  */
  if (op0_is_copy || (!post && !single_insn) || bad_subreg)
    {
      /* This is the easiest way to increment the value wherever it is.
	 Problems with multiple evaluation of INCREMENTED are prevented
	 because either (1) it is a component_ref or preincrement,
	 in which case it was stabilized above, or (2) it is an array_ref
	 with constant index in an array in a register, which is
	 safe to reevaluate.  */
      tree newexp = build (((TREE_CODE (exp) == POSTDECREMENT_EXPR
			     || TREE_CODE (exp) == PREDECREMENT_EXPR)
			    ? MINUS_EXPR : PLUS_EXPR),
			   TREE_TYPE (exp),
			   incremented,
			   TREE_OPERAND (exp, 1));

      while (TREE_CODE (incremented) == NOP_EXPR
	     || TREE_CODE (incremented) == CONVERT_EXPR)
	{
	  newexp = convert (TREE_TYPE (incremented), newexp);
	  incremented = TREE_OPERAND (incremented, 0);
	}

      temp = expand_assignment (incremented, newexp, ! post && ! ignore , 0);
      return post ? op0 : temp;
    }

  /* Exact16 pointer increments require a representation test and
     potentially multiple instructions.  A queued raw ADJBP would
     interpret C storage units as physical bit or byte positions.
     Use the normal typed multi-instruction increment path instead. */
  if (post
      && !(POINTER_TYPE_P (TREE_TYPE (incremented))
           && (pdp10_bytesize (TREE_TYPE (TREE_TYPE (incremented))) == 16
               || pdp10_exact32_type_p (TREE_TYPE (TREE_TYPE (incremented))))))
    {
      /* We have a true reference to the value in OP0.
	 If there is an insn to add or subtract in this mode, queue it.
	 Queueing the increment insn avoids the register shuffling
	 that often results if we must increment now and first save
	 the old value for subsequent use.  */

#if 0  /* Turned off to avoid making extra insn for indexed memref.  */
      op0 = stabilize (op0);
#endif

      /* PDP-10: use ADJBP to increment or decrement a byte pointer.  */
      if (POINTER_TYPE_P (TREE_TYPE (TREE_OPERAND (exp, 0)))
	  && pdp10_bytesize (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0)))) < 32)
	icode = CODE_FOR_ADJBP;
      else
	icode = (int) this_optab->handlers[(int) mode].insn_code;

      if (icode != (int) CODE_FOR_nothing
	  /* Make sure that OP0 is valid for operands 0 and 1
	     of the insn we want to queue.  */
	  && (*insn_data[icode].operand[0].predicate) (op0, mode)
	  && (*insn_data[icode].operand[1].predicate) (op0, mode))
	{
	  if (! (*insn_data[icode].operand[2].predicate) (op1, mode))
	    op1 = force_reg (mode, op1);

	  return enqueue_insn (op0, GEN_FCN (icode) (op0, op0, op1));
	}
      if (icode != (int) CODE_FOR_nothing && GET_CODE (op0) == MEM)
	{
	  rtx addr = (general_operand (XEXP (op0, 0), mode)
		      ? force_reg (Pmode, XEXP (op0, 0))
		      : copy_to_reg (XEXP (op0, 0)));
	  rtx temp, result;

	  op0 = replace_equiv_address (op0, addr);
	  temp = force_reg (GET_MODE (op0), op0);
	  if (! (*insn_data[icode].operand[2].predicate) (op1, mode))
	    op1 = force_reg (mode, op1);

	  /* The increment queue is LIFO, thus we have to `queue'
	     the instructions in reverse order.  */
	  enqueue_insn (op0, gen_move_insn (op0, temp));
	  result = enqueue_insn (temp, GEN_FCN (icode) (temp, temp, op1));
	  return result;
	}
    }

  /* Preincrement, or we can't increment with one simple insn.  */
  if (post)
    /* Save a copy of the value before inc or dec, to return it later.  */
    temp = value = copy_to_reg (op0);
  else
    /* Arrange to return the incremented value.  */
    /* Copy the rtx because expand_binop will protect from the queue,
       and the results of that would be invalid for us to return
       if our caller does emit_queue before using our result.  */
    temp = copy_rtx (value = op0);

  /* Increment however we can.  */
#ifdef MD_EXPAND_BINOP
  op1 = MD_EXPAND_BINOP (mode, this_optab, value, op1, op0,
			 TREE_UNSIGNED (TREE_TYPE (exp)), OPTAB_LIB_WIDEN,
			 exp);
#else
  op1 = expand_binop (mode, this_optab, value, op1, op0,
		      TREE_UNSIGNED (TREE_TYPE (exp)), OPTAB_LIB_WIDEN);
#endif

  /* Make sure the value is stored into OP0.  */
  if (op1 != op0)
    emit_move_insn (op0, op1);

  return temp;
}

/* At the start of a function, record that we have no previously-pushed
   arguments waiting to be popped.  */

void
init_pending_stack_adjust ()
{
  pending_stack_adjust = 0;
}

/* When exiting from function, if safe, clear out any pending stack adjust
   so the adjustment won't get done.

   Note, if the current function calls alloca, then it must have a
   frame pointer regardless of the value of flag_omit_frame_pointer.  */

void
clear_pending_stack_adjust ()
{
#ifdef EXIT_IGNORE_STACK
  if (optimize > 0
      && (! flag_omit_frame_pointer || current_function_calls_alloca)
      && EXIT_IGNORE_STACK
      && ! (DECL_INLINE (current_function_decl) && ! flag_no_inline)
      && ! flag_inline_functions)
    {
      stack_pointer_delta -= pending_stack_adjust,
      pending_stack_adjust = 0;
    }
#endif
}

/* Pop any previously-pushed arguments that have not been popped yet.  */

void
do_pending_stack_adjust ()
{
  if (inhibit_defer_pop == 0)
    {
      if (pending_stack_adjust != 0)
	adjust_stack (GEN_INT (pending_stack_adjust));
      pending_stack_adjust = 0;
    }
}

/* Expand conditional expressions.  */

/* Generate code to evaluate EXP and jump to LABEL if the value is zero.
   LABEL is an rtx of code CODE_LABEL, in this function and all the
   functions here.  */

void
jumpifnot (exp, label)
     tree exp;
     rtx label;
{
  do_jump (exp, label, NULL_RTX);
}

/* Generate code to evaluate EXP and jump to LABEL if the value is nonzero.  */

void
jumpif (exp, label)
     tree exp;
     rtx label;
{
  do_jump (exp, NULL_RTX, label);
}

/* Generate code to evaluate EXP and jump to IF_FALSE_LABEL if
   the result is zero, or IF_TRUE_LABEL if the result is one.
   Either of IF_FALSE_LABEL and IF_TRUE_LABEL may be zero,
   meaning fall through in that case.

   do_jump always does any pending stack adjust except when it does not
   actually perform a jump.  An example where there is no jump
   is when EXP is `(foo (), 0)' and IF_FALSE_LABEL is null.

   This function is responsible for optimizing cases such as
   &&, || and comparison operators in EXP.  */

void
do_jump (exp, if_false_label, if_true_label)
     tree exp;
     rtx if_false_label, if_true_label;
{
  enum tree_code code = TREE_CODE (exp);
  /* Some cases need to create a label to jump to
     in order to properly fall through.
     These cases set DROP_THROUGH_LABEL nonzero.  */
  rtx drop_through_label = 0;
  rtx temp;
  int i;
  tree type;
  enum machine_mode mode;

#ifdef MAX_INTEGER_COMPUTATION_MODE
  check_max_integer_computation_mode (exp);
#endif

  emit_queue ();

  switch (code)
    {
    case ERROR_MARK:
      break;

    case INTEGER_CST:
      temp = integer_zerop (exp) ? if_false_label : if_true_label;
      if (temp)
	emit_jump (temp);
      break;

#if 0
      /* This is not true with #pragma weak  */
    case ADDR_EXPR:
      /* The address of something can never be zero.  */
      if (if_true_label)
	emit_jump (if_true_label);
      break;
#endif

    case NOP_EXPR:
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == COMPONENT_REF
	  || TREE_CODE (TREE_OPERAND (exp, 0)) == BIT_FIELD_REF
	  || TREE_CODE (TREE_OPERAND (exp, 0)) == ARRAY_REF
	  || TREE_CODE (TREE_OPERAND (exp, 0)) == ARRAY_RANGE_REF)
	goto normal;
    case CONVERT_EXPR:
      /* If we are narrowing the operand, we have to do the compare in the
	 narrower mode.  */
      if ((TYPE_PRECISION (TREE_TYPE (exp))
	   < TYPE_PRECISION (TREE_TYPE (TREE_OPERAND (exp, 0)))))
	goto normal;
    case NON_LVALUE_EXPR:
    case REFERENCE_EXPR:
    case ABS_EXPR:
    case NEGATE_EXPR:
    case LROTATE_EXPR:
    case RROTATE_EXPR:
      /* These cannot change zero->non-zero or vice versa.  */
      do_jump (TREE_OPERAND (exp, 0), if_false_label, if_true_label);
      break;

    case WITH_RECORD_EXPR:
      /* Put the object on the placeholder list, recurse through our first
	 operand, and pop the list.  */
      placeholder_list = tree_cons (TREE_OPERAND (exp, 1), NULL_TREE,
				    placeholder_list);
      do_jump (TREE_OPERAND (exp, 0), if_false_label, if_true_label);
      placeholder_list = TREE_CHAIN (placeholder_list);
      break;

#if 0
      /* This is never less insns than evaluating the PLUS_EXPR followed by
	 a test and can be longer if the test is eliminated.  */
    case PLUS_EXPR:
      /* Reduce to minus.  */
      exp = build (MINUS_EXPR, TREE_TYPE (exp),
		   TREE_OPERAND (exp, 0),
		   fold (build1 (NEGATE_EXPR, TREE_TYPE (TREE_OPERAND (exp, 1)),
				 TREE_OPERAND (exp, 1))));
      /* Process as MINUS.  */
#endif

    case MINUS_EXPR:
      /* Non-zero iff operands of minus differ.  */
      do_compare_and_jump (build (NE_EXPR, TREE_TYPE (exp),
				  TREE_OPERAND (exp, 0),
				  TREE_OPERAND (exp, 1)),
			   NE, NE, if_false_label, if_true_label);
      break;

    case BIT_AND_EXPR:
      /* If we are AND'ing with a small constant, do this comparison in the
	 smallest type that fits.  If the machine doesn't have comparisons
	 that small, it will be converted back to the wider comparison.
	 This helps if we are testing the sign bit of a narrower object.
	 combine can't do this for us because it can't know whether a
	 ZERO_EXTRACT or a compare in a smaller mode exists, but we do.  */

      if (! SLOW_BYTE_ACCESS
	  && TREE_CODE (TREE_OPERAND (exp, 1)) == INTEGER_CST
	  && TYPE_PRECISION (TREE_TYPE (exp)) <= HOST_BITS_PER_WIDE_INT
	  && (i = tree_floor_log2 (TREE_OPERAND (exp, 1))) >= 0
	  && (mode = mode_for_size (i + 1, MODE_INT, 0)) != BLKmode
	  && (type = (*lang_hooks.types.type_for_mode) (mode, 1)) != 0
	  && TYPE_PRECISION (type) < TYPE_PRECISION (TREE_TYPE (exp))
	  && (cmp_optab->handlers[(int) TYPE_MODE (type)].insn_code
	      != CODE_FOR_nothing))
	{
	  do_jump (convert (type, exp), if_false_label, if_true_label);
	  break;
	}
      goto normal;

    case TRUTH_NOT_EXPR:
      do_jump (TREE_OPERAND (exp, 0), if_true_label, if_false_label);
      break;

    case TRUTH_ANDIF_EXPR:
      if (if_false_label == 0)
	if_false_label = drop_through_label = gen_label_rtx ();
      do_jump (TREE_OPERAND (exp, 0), if_false_label, NULL_RTX);
      start_cleanup_deferral ();
      do_jump (TREE_OPERAND (exp, 1), if_false_label, if_true_label);
      end_cleanup_deferral ();
      break;

    case TRUTH_ORIF_EXPR:
      if (if_true_label == 0)
	if_true_label = drop_through_label = gen_label_rtx ();
      do_jump (TREE_OPERAND (exp, 0), NULL_RTX, if_true_label);
      start_cleanup_deferral ();
      do_jump (TREE_OPERAND (exp, 1), if_false_label, if_true_label);
      end_cleanup_deferral ();
      break;

    case COMPOUND_EXPR:
      push_temp_slots ();
      expand_expr (TREE_OPERAND (exp, 0), const0_rtx, VOIDmode, 0);
      preserve_temp_slots (NULL_RTX);
      free_temp_slots ();
      pop_temp_slots ();
      emit_queue ();
      do_pending_stack_adjust ();
      do_jump (TREE_OPERAND (exp, 1), if_false_label, if_true_label);
      break;

    case COMPONENT_REF:
    case BIT_FIELD_REF:
    case ARRAY_REF:
    case ARRAY_RANGE_REF:
      {
	HOST_WIDE_INT bitsize, bitpos;
	int unsignedp;
	enum machine_mode mode;
	tree type;
	tree offset;
	int volatilep = 0;

	/* Get description of this reference.  We don't actually care
	   about the underlying object here.  */
	get_inner_reference (exp, &bitsize, &bitpos, &offset, &mode,
			     &unsignedp, &volatilep);

	type = (*lang_hooks.types.type_for_size) (bitsize, unsignedp);
	if (! SLOW_BYTE_ACCESS
	    && type != 0 && bitsize >= 0
	    && TYPE_PRECISION (type) < TYPE_PRECISION (TREE_TYPE (exp))
	    && (cmp_optab->handlers[(int) TYPE_MODE (type)].insn_code
		!= CODE_FOR_nothing))
	  {
	    do_jump (convert (type, exp), if_false_label, if_true_label);
	    break;
	  }
	goto normal;
      }

    case COND_EXPR:
      /* Do (a ? 1 : 0) and (a ? 0 : 1) as special cases.  */
      if (integer_onep (TREE_OPERAND (exp, 1))
	  && integer_zerop (TREE_OPERAND (exp, 2)))
	do_jump (TREE_OPERAND (exp, 0), if_false_label, if_true_label);

      else if (integer_zerop (TREE_OPERAND (exp, 1))
	       && integer_onep (TREE_OPERAND (exp, 2)))
	do_jump (TREE_OPERAND (exp, 0), if_true_label, if_false_label);

      else
	{
	  rtx label1 = gen_label_rtx ();
	  drop_through_label = gen_label_rtx ();

	  do_jump (TREE_OPERAND (exp, 0), label1, NULL_RTX);

	  start_cleanup_deferral ();
	  /* Now the THEN-expression.  */
	  do_jump (TREE_OPERAND (exp, 1),
		   if_false_label ? if_false_label : drop_through_label,
		   if_true_label ? if_true_label : drop_through_label);
	  /* In case the do_jump just above never jumps.  */
	  do_pending_stack_adjust ();
	  emit_label (label1);

	  /* Now the ELSE-expression.  */
	  do_jump (TREE_OPERAND (exp, 2),
		   if_false_label ? if_false_label : drop_through_label,
		   if_true_label ? if_true_label : drop_through_label);
	  end_cleanup_deferral ();
	}
      break;

    case EQ_EXPR:
      {
	tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));

	if (GET_MODE_CLASS (TYPE_MODE (inner_type)) == MODE_COMPLEX_FLOAT
	    || GET_MODE_CLASS (TYPE_MODE (inner_type)) == MODE_COMPLEX_INT)
	  {
	    tree exp0 = save_expr (TREE_OPERAND (exp, 0));
	    tree exp1 = save_expr (TREE_OPERAND (exp, 1));
	    do_jump
	      (fold
	       (build (TRUTH_ANDIF_EXPR, TREE_TYPE (exp),
		       fold (build (EQ_EXPR, TREE_TYPE (exp),
				    fold (build1 (REALPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp0)),
				    fold (build1 (REALPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp1)))),
		       fold (build (EQ_EXPR, TREE_TYPE (exp),
				    fold (build1 (IMAGPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp0)),
				    fold (build1 (IMAGPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp1)))))),
	       if_false_label, if_true_label);
	  }

	else if (integer_zerop (TREE_OPERAND (exp, 1)))
	  do_jump (TREE_OPERAND (exp, 0), if_true_label, if_false_label);

	else if (GET_MODE_CLASS (TYPE_MODE (inner_type)) == MODE_INT
		 && !can_compare_p (EQ, TYPE_MODE (inner_type), ccp_jump))
	  do_jump_by_parts_equality (exp, if_false_label, if_true_label);
	else
	  do_compare_and_jump (exp, EQ, EQ, if_false_label, if_true_label);
	break;
      }

    case NE_EXPR:
      {
	tree inner_type = TREE_TYPE (TREE_OPERAND (exp, 0));

	if (GET_MODE_CLASS (TYPE_MODE (inner_type)) == MODE_COMPLEX_FLOAT
	    || GET_MODE_CLASS (TYPE_MODE (inner_type)) == MODE_COMPLEX_INT)
	  {
	    tree exp0 = save_expr (TREE_OPERAND (exp, 0));
	    tree exp1 = save_expr (TREE_OPERAND (exp, 1));
	    do_jump
	      (fold
	       (build (TRUTH_ORIF_EXPR, TREE_TYPE (exp),
		       fold (build (NE_EXPR, TREE_TYPE (exp),
				    fold (build1 (REALPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp0)),
				    fold (build1 (REALPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp1)))),
		       fold (build (NE_EXPR, TREE_TYPE (exp),
				    fold (build1 (IMAGPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp0)),
				    fold (build1 (IMAGPART_EXPR,
						  TREE_TYPE (inner_type),
						  exp1)))))),
	       if_false_label, if_true_label);
	  }

	else if (integer_zerop (TREE_OPERAND (exp, 1)))
	  do_jump (TREE_OPERAND (exp, 0), if_false_label, if_true_label);

	else if (GET_MODE_CLASS (TYPE_MODE (inner_type)) == MODE_INT
		 && !can_compare_p (NE, TYPE_MODE (inner_type), ccp_jump))
	  do_jump_by_parts_equality (exp, if_true_label, if_false_label);
	else
	  do_compare_and_jump (exp, NE, NE, if_false_label, if_true_label);
	break;
      }

    case LT_EXPR:
      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && ! can_compare_p (LT, mode, ccp_jump))
	do_jump_by_parts_greater (exp, 1, if_false_label, if_true_label);
      else
	do_compare_and_jump (exp, LT, LTU, if_false_label, if_true_label);
      break;

    case LE_EXPR:
      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && ! can_compare_p (LE, mode, ccp_jump))
	do_jump_by_parts_greater (exp, 0, if_true_label, if_false_label);
      else
	do_compare_and_jump (exp, LE, LEU, if_false_label, if_true_label);
      break;

    case GT_EXPR:
      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && ! can_compare_p (GT, mode, ccp_jump))
	do_jump_by_parts_greater (exp, 0, if_false_label, if_true_label);
      else
	do_compare_and_jump (exp, GT, GTU, if_false_label, if_true_label);
      break;

    case GE_EXPR:
      mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
      if (GET_MODE_CLASS (mode) == MODE_INT
	  && ! can_compare_p (GE, mode, ccp_jump))
	do_jump_by_parts_greater (exp, 1, if_true_label, if_false_label);
      else
	do_compare_and_jump (exp, GE, GEU, if_false_label, if_true_label);
      break;

    case UNORDERED_EXPR:
    case ORDERED_EXPR:
      {
	enum rtx_code cmp, rcmp;
	int do_rev;

	if (code == UNORDERED_EXPR)
	  cmp = UNORDERED, rcmp = ORDERED;
	else
	  cmp = ORDERED, rcmp = UNORDERED;
	mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));

	do_rev = 0;
	if (! can_compare_p (cmp, mode, ccp_jump)
	    && (can_compare_p (rcmp, mode, ccp_jump)
		/* If the target doesn't provide either UNORDERED or ORDERED
		   comparisons, canonicalize on UNORDERED for the library.  */
		|| rcmp == UNORDERED))
	  do_rev = 1;

        if (! do_rev)
	  do_compare_and_jump (exp, cmp, cmp, if_false_label, if_true_label);
	else
	  do_compare_and_jump (exp, rcmp, rcmp, if_true_label, if_false_label);
      }
      break;

    {
      enum rtx_code rcode1;
      enum tree_code tcode2;

      case UNLT_EXPR:
	rcode1 = UNLT;
	tcode2 = LT_EXPR;
	goto unordered_bcc;
      case UNLE_EXPR:
	rcode1 = UNLE;
	tcode2 = LE_EXPR;
	goto unordered_bcc;
      case UNGT_EXPR:
	rcode1 = UNGT;
	tcode2 = GT_EXPR;
	goto unordered_bcc;
      case UNGE_EXPR:
	rcode1 = UNGE;
	tcode2 = GE_EXPR;
	goto unordered_bcc;
      case UNEQ_EXPR:
	rcode1 = UNEQ;
	tcode2 = EQ_EXPR;
	goto unordered_bcc;

      unordered_bcc:
        mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
	if (can_compare_p (rcode1, mode, ccp_jump))
	  do_compare_and_jump (exp, rcode1, rcode1, if_false_label,
			       if_true_label);
	else
	  {
	    tree op0 = save_expr (TREE_OPERAND (exp, 0));
	    tree op1 = save_expr (TREE_OPERAND (exp, 1));
	    tree cmp0, cmp1;

	    /* If the target doesn't support combined unordered
	       compares, decompose into UNORDERED + comparison.  */
	    cmp0 = fold (build (UNORDERED_EXPR, TREE_TYPE (exp), op0, op1));
	    cmp1 = fold (build (tcode2, TREE_TYPE (exp), op0, op1));
	    exp = build (TRUTH_ORIF_EXPR, TREE_TYPE (exp), cmp0, cmp1);
	    do_jump (exp, if_false_label, if_true_label);
	  }
      }
      break;

      /* Special case:
		__builtin_expect (<test>, 0)	and
		__builtin_expect (<test>, 1)

	 We need to do this here, so that <test> is not converted to a SCC
	 operation on machines that use condition code registers and COMPARE
	 like the PowerPC, and then the jump is done based on whether the SCC
	 operation produced a 1 or 0.  */
    case CALL_EXPR:
      /* Check for a built-in function.  */
      if (TREE_CODE (TREE_OPERAND (exp, 0)) == ADDR_EXPR)
	{
	  tree fndecl = TREE_OPERAND (TREE_OPERAND (exp, 0), 0);
	  tree arglist = TREE_OPERAND (exp, 1);

	  if (TREE_CODE (fndecl) == FUNCTION_DECL
	      && DECL_BUILT_IN (fndecl)
	      && DECL_FUNCTION_CODE (fndecl) == BUILT_IN_EXPECT
	      && arglist != NULL_TREE
	      && TREE_CHAIN (arglist) != NULL_TREE)
	    {
	      rtx seq = expand_builtin_expect_jump (exp, if_false_label,
						    if_true_label);

	      if (seq != NULL_RTX)
		{
		  emit_insn (seq);
		  return;
		}
	    }
	}
      /* fall through and generate the normal code.  */

    default:
    normal:
      temp = expand_expr (exp, NULL_RTX, VOIDmode, 0);
#if 0
      /* This is not needed any more and causes poor code since it causes
	 comparisons and tests from non-SI objects to have different code
	 sequences.  */
      /* Copy to register to avoid generating bad insns by cse
	 from (set (mem ...) (arithop))  (set (cc0) (mem ...)).  */
      if (!cse_not_expected && GET_CODE (temp) == MEM)
	temp = copy_to_reg (temp);
#endif
      do_pending_stack_adjust ();
      /* Do any postincrements in the expression that was tested.  */
      emit_queue ();

      if (GET_CODE (temp) == CONST_INT 
	  || (GET_CODE (temp) == CONST_DOUBLE && GET_MODE (temp) == VOIDmode)
	  || GET_CODE (temp) == LABEL_REF)
	{
	  rtx target = temp == const0_rtx ? if_false_label : if_true_label;
	  if (target)
	    emit_jump (target);
	}
      else if (GET_MODE_CLASS (GET_MODE (temp)) == MODE_INT
	       && ! can_compare_p (NE, GET_MODE (temp), ccp_jump))
	/* Note swapping the labels gives us not-equal.  */
	do_jump_by_parts_equality_rtx (temp, if_true_label, if_false_label);
      else if (GET_MODE (temp) != VOIDmode)
	do_compare_rtx_and_jump (temp, CONST0_RTX (GET_MODE (temp)),
				 NE, TREE_UNSIGNED (TREE_TYPE (exp)),
				 GET_MODE (temp), NULL_RTX,
				 if_false_label, if_true_label);
      else
	abort ();
    }

  if (drop_through_label)
    {
      /* If do_jump produces code that might be jumped around,
	 do any stack adjusts from that code, before the place
	 where control merges in.  */
      do_pending_stack_adjust ();
      emit_label (drop_through_label);
    }
}

/* Given a comparison expression EXP for values too wide to be compared
   with one insn, test the comparison and jump to the appropriate label.
   The code of EXP is ignored; we always test GT if SWAP is 0,
   and LT if SWAP is 1.  */

static void
do_jump_by_parts_greater (exp, swap, if_false_label, if_true_label)
     tree exp;
     int swap;
     rtx if_false_label, if_true_label;
{
  rtx op0 = expand_expr (TREE_OPERAND (exp, swap), NULL_RTX, VOIDmode, 0);
  rtx op1 = expand_expr (TREE_OPERAND (exp, !swap), NULL_RTX, VOIDmode, 0);
  enum machine_mode mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
  int unsignedp = TREE_UNSIGNED (TREE_TYPE (TREE_OPERAND (exp, 0)));

  do_jump_by_parts_greater_rtx (mode, unsignedp, op0, op1, if_false_label, if_true_label);
}

/* Compare OP0 with OP1, word at a time, in mode MODE.
   UNSIGNEDP says to do unsigned comparison.
   Jump to IF_TRUE_LABEL if OP0 is greater, IF_FALSE_LABEL otherwise.  */

void
do_jump_by_parts_greater_rtx (mode, unsignedp, op0, op1, if_false_label, if_true_label)
     enum machine_mode mode;
     int unsignedp;
     rtx op0, op1;
     rtx if_false_label, if_true_label;
{
  int nwords = (GET_MODE_SIZE (mode) / UNITS_PER_WORD);
  rtx drop_through_label = 0;
  int i;

  if (! if_true_label || ! if_false_label)
    drop_through_label = gen_label_rtx ();
  if (! if_true_label)
    if_true_label = drop_through_label;
  if (! if_false_label)
    if_false_label = drop_through_label;

  /* Compare a word at a time, high order first.  */
  for (i = 0; i < nwords; i++)
    {
      rtx op0_word, op1_word;

      if (WORDS_BIG_ENDIAN)
	{
	  op0_word = operand_subword_force (op0, i, mode);
	  op1_word = operand_subword_force (op1, i, mode);
	}
      else
	{
	  op0_word = operand_subword_force (op0, nwords - 1 - i, mode);
	  op1_word = operand_subword_force (op1, nwords - 1 - i, mode);
	}

      /* All but high-order word must be compared as unsigned.  */
      do_compare_rtx_and_jump (op0_word, op1_word, GT,
			       (unsignedp || i > 0), word_mode, NULL_RTX,
			       NULL_RTX, if_true_label);

      /* Consider lower words only if these are equal.  */
      do_compare_rtx_and_jump (op0_word, op1_word, NE, unsignedp, word_mode,
			       NULL_RTX, NULL_RTX, if_false_label);
    }

  if (if_false_label)
    emit_jump (if_false_label);
  if (drop_through_label)
    emit_label (drop_through_label);
}

/* Given an EQ_EXPR expression EXP for values too wide to be compared
   with one insn, test the comparison and jump to the appropriate label.  */

static void
do_jump_by_parts_equality (exp, if_false_label, if_true_label)
     tree exp;
     rtx if_false_label, if_true_label;
{
  rtx op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, VOIDmode, 0);
  rtx op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
  enum machine_mode mode = TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp, 0)));
  int nwords = (GET_MODE_SIZE (mode) / UNITS_PER_WORD);
  int i;
  rtx drop_through_label = 0;

  if (! if_false_label)
    drop_through_label = if_false_label = gen_label_rtx ();

  for (i = 0; i < nwords; i++)
    do_compare_rtx_and_jump (operand_subword_force (op0, i, mode),
			     operand_subword_force (op1, i, mode),
			     EQ, TREE_UNSIGNED (TREE_TYPE (exp)),
			     word_mode, NULL_RTX, if_false_label, NULL_RTX);

  if (if_true_label)
    emit_jump (if_true_label);
  if (drop_through_label)
    emit_label (drop_through_label);
}

/* Jump according to whether OP0 is 0.
   We assume that OP0 has an integer mode that is too wide
   for the available compare insns.  */

void
do_jump_by_parts_equality_rtx (op0, if_false_label, if_true_label)
     rtx op0;
     rtx if_false_label, if_true_label;
{
  int nwords = GET_MODE_SIZE (GET_MODE (op0)) / UNITS_PER_WORD;
  rtx part;
  int i;
  rtx drop_through_label = 0;

  /* The fastest way of doing this comparison on almost any machine is to
     "or" all the words and compare the result.  If all have to be loaded
     from memory and this is a very wide item, it's possible this may
     be slower, but that's highly unlikely.  */

  part = gen_reg_rtx (word_mode);
  emit_move_insn (part, operand_subword_force (op0, 0, GET_MODE (op0)));
  for (i = 1; i < nwords && part != 0; i++)
    part = expand_binop (word_mode, ior_optab, part,
			 operand_subword_force (op0, i, GET_MODE (op0)),
			 part, 1, OPTAB_WIDEN);

  if (part != 0)
    {
      do_compare_rtx_and_jump (part, const0_rtx, EQ, 1, word_mode,
			       NULL_RTX, if_false_label, if_true_label);

      return;
    }

  /* If we couldn't do the "or" simply, do this with a series of compares.  */
  if (! if_false_label)
    drop_through_label = if_false_label = gen_label_rtx ();

  for (i = 0; i < nwords; i++)
    do_compare_rtx_and_jump (operand_subword_force (op0, i, GET_MODE (op0)),
			     const0_rtx, EQ, 1, word_mode, NULL_RTX,
			     if_false_label, NULL_RTX);

  if (if_true_label)
    emit_jump (if_true_label);

  if (drop_through_label)
    emit_label (drop_through_label);
}

/* Generate code for a comparison of OP0 and OP1 with rtx code CODE.
   (including code to compute the values to be compared)
   and set (CC0) according to the result.
   The decision as to signed or unsigned comparison must be made by the caller.

   We force a stack adjustment unless there are currently
   things pushed on the stack that aren't yet used.

   If MODE is BLKmode, SIZE is an RTX giving the size of the objects being
   compared.  */

rtx
compare_from_rtx (op0, op1, code, unsignedp, mode, size)
     rtx op0, op1;
     enum rtx_code code;
     int unsignedp;
     enum machine_mode mode;
     rtx size;
{
  rtx tem;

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
      && (tem = simplify_relational_operation (code, mode, op0, op1)) != 0)
    return tem;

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
  if ((code == EQ || code == NE) && ! unsignedp
      && GET_MODE_BITSIZE (GET_MODE (op0)) <= HOST_BITS_PER_WIDE_INT)
    {
      if (GET_CODE (op1) == CONST_INT
	  && (INTVAL (op1) & GET_MODE_MASK (GET_MODE (op0))) != INTVAL (op1))
	op1 = GEN_INT (INTVAL (op1) & GET_MODE_MASK (GET_MODE (op0)));
      unsignedp = 1;
    }
#endif

  emit_cmp_insn (op0, op1, code, size, mode, unsignedp);

  return gen_rtx_fmt_ee (code, VOIDmode, cc0_rtx, const0_rtx);
}

/* Like do_compare_and_jump but expects the values to compare as two rtx's.
   The decision as to signed or unsigned comparison must be made by the caller.

   If MODE is BLKmode, SIZE is an RTX giving the size of the objects being
   compared.  */

void
do_compare_rtx_and_jump (op0, op1, code, unsignedp, mode, size,
			 if_false_label, if_true_label)
     rtx op0, op1;
     enum rtx_code code;
     int unsignedp;
     enum machine_mode mode;
     rtx size;
     rtx if_false_label, if_true_label;
{
  rtx tem;
  int dummy_true_label = 0;

  /* Reverse the comparison if that is safe and we want to jump if it is
     false.  */
  if (! if_true_label && ! FLOAT_MODE_P (mode))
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

  /* Preserve a comparison's immutable expected word in CSE when
     the other operand is a volatile observation.  The successful
     equality edge can reuse that observation without another read.
     The ordinary compare and combine machinery may still fold an
     unused load into the compare instruction. */
  if (flag_force_mem
      || (TARGET_166 && !TARGET_EXTENDED && optimize_size
          && mode == SImode && (code == EQ || code == NE)
          && GET_CODE (op0) == MEM && GET_CODE (op1) == MEM
          && ((MEM_VOLATILE_P (op0) && RTX_UNCHANGING_P (op1)
               && !MEM_VOLATILE_P (op1))
              || (MEM_VOLATILE_P (op1) && RTX_UNCHANGING_P (op0)
                  && !MEM_VOLATILE_P (op0)))))
    {
      op0 = force_not_mem (op0);
      op1 = force_not_mem (op1);
    }

  do_pending_stack_adjust ();

  if (GET_CODE (op0) == CONST_INT && GET_CODE (op1) == CONST_INT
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
  if ((code == EQ || code == NE) && ! unsignedp
      && GET_MODE_BITSIZE (GET_MODE (op0)) <= HOST_BITS_PER_WIDE_INT)
    {
      if (GET_CODE (op1) == CONST_INT
	  && (INTVAL (op1) & GET_MODE_MASK (GET_MODE (op0))) != INTVAL (op1))
	op1 = GEN_INT (INTVAL (op1) & GET_MODE_MASK (GET_MODE (op0)));
      unsignedp = 1;
    }
#endif

  if (! if_true_label)
    {
      dummy_true_label = 1;
      if_true_label = gen_label_rtx ();
    }

  emit_cmp_and_jump_insns (op0, op1, code, size, mode, unsignedp,
			   if_true_label);

  if (if_false_label)
    emit_jump (if_false_label);
  if (dummy_true_label)
    emit_label (if_true_label);
}

/* Generate code for a comparison expression EXP (including code to compute
   the values to be compared) and a conditional jump to IF_FALSE_LABEL and/or
   IF_TRUE_LABEL.  One of the labels can be NULL_RTX, in which case the
   generated code will drop through.
   SIGNED_CODE should be the rtx operation for this comparison for
   signed data; UNSIGNED_CODE, likewise for use if data is unsigned.

   We force a stack adjustment unless there are currently
   things pushed on the stack that aren't yet used.  */

static void
do_compare_and_jump (exp, signed_code, unsigned_code, if_false_label,
		     if_true_label)
     tree exp;
     enum rtx_code signed_code, unsigned_code;
     rtx if_false_label, if_true_label;
{
  rtx op0, op1;
  tree type;
  enum machine_mode mode;
  int unsignedp;
  enum rtx_code code;
#ifdef __PDP10_H__
  int pdp10_exact0 = 0;
  int pdp10_exact1 = 0;
  int pdp10_bits0 = 0;
  int pdp10_bits1 = 0;
  int pdp10_uns0 = 0;
  int pdp10_uns1 = 0;
  int pdp10_normalized0, pdp10_normalized1;
#endif

#ifdef __PDP10_H__
  /* V1560: modulo-word equality may compare a disposable call result
     against a small constant instead of constructing a second word.
     x == c-y iff x+y == c; x == y+c iff x-y == c.  Require unsigned
     full-word operands and an unaddressed local Y, so evaluating Y
     after the call does not introduce another observable access.
     Do not apply to ordering, signed overflow, or narrow arithmetic. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize
      && (signed_code == EQ || signed_code == NE))
    {
      tree lhs = TREE_OPERAND (exp, 0), rhs = TREE_OPERAND (exp, 1);
      tree ty = TREE_TYPE (lhs), y = NULL_TREE, c = NULL_TREE;
      enum tree_code arith = ERROR_MARK;
      int narrow_field = 0;
      if (optimize >= 2)
        {
          tree field = lhs, root, dynamic;
          HOST_WIDE_INT pos, width;
          int stride;
          if (TREE_CODE (field) == NOP_EXPR)
            field = TREE_OPERAND (field, 0);
          if (TREE_CODE (field) == COMPONENT_REF
              && TREE_UNSIGNED (TREE_TYPE (field)))
            {
              root = pdp10_packed_access_ref (field, &pos, &width,
                                               &dynamic, &stride);
              narrow_field = root && TREE_CODE (root) == PARM_DECL
                && dynamic && width == BITS_PER_UNIT
                && pos % BITS_PER_UNIT == 0
                && (!optimize_size || pos % BITS_PER_WORD + width <= 18)
                && highest_pow2_factor (dynamic) >= 2;
            }
        }
      if ((TREE_CODE (lhs) == CALL_EXPR || narrow_field)
          && TREE_CODE (ty) == INTEGER_TYPE
          && TREE_UNSIGNED (ty) && TYPE_PRECISION (ty) == BITS_PER_WORD
          && TYPE_MODE (ty) == SImode && TREE_TYPE (rhs) == ty)
        {
          if (TREE_CODE (rhs) == MINUS_EXPR)
            {
              c = TREE_OPERAND (rhs, 0);
              y = TREE_OPERAND (rhs, 1);
              arith = PLUS_EXPR;
            }
          else if (TREE_CODE (rhs) == PLUS_EXPR)
            {
              y = TREE_OPERAND (rhs, 0);
              c = TREE_OPERAND (rhs, 1);
              if (TREE_CODE (y) == INTEGER_CST)
                { tree tmp = y; y = c; c = tmp; }
              arith = MINUS_EXPR;
            }
          if (c && TREE_CODE (c) == INTEGER_CST && host_integerp (c, 1)
              && tree_low_cst (c, 1) > 0 && tree_low_cst (c, 1) <= 0777777
              && (TREE_CODE (y) == VAR_DECL || TREE_CODE (y) == PARM_DECL)
              && TREE_TYPE (y) == ty && !TREE_THIS_VOLATILE (y)
              && !TREE_ADDRESSABLE (y) && !TREE_STATIC (y)
              && !DECL_EXTERNAL (y) && DECL_CONTEXT (y) == current_function_decl)
            exp = build (TREE_CODE (exp), TREE_TYPE (exp),
                         build (arith, ty, lhs, y), c);
        }
    }

  pdp10_exact0
    = pdp10_exact_integer_operand_p (TREE_OPERAND (exp, 0),
                                          &pdp10_bits0, &pdp10_uns0);
  pdp10_exact1
    = pdp10_exact_integer_operand_p (TREE_OPERAND (exp, 1),
                                          &pdp10_bits1, &pdp10_uns1);
#endif

  /* Don't crash if the comparison was erroneous.  */
#ifdef __PDP10_H__
  op0 = pdp10_compare_operand (TREE_OPERAND (exp, 0), NULL_RTX,
          pdp10_exact0, pdp10_bits0, pdp10_uns0, &pdp10_normalized0);
#else
  op0 = expand_expr (TREE_OPERAND (exp, 0), NULL_RTX, VOIDmode, 0);
#endif
  if (TREE_CODE (TREE_OPERAND (exp, 0)) == ERROR_MARK)
    return;

#ifdef __PDP10_H__
  op1 = pdp10_compare_operand (TREE_OPERAND (exp, 1), NULL_RTX,
          pdp10_exact1, pdp10_bits1, pdp10_uns1, &pdp10_normalized1);
#else
  op1 = expand_expr (TREE_OPERAND (exp, 1), NULL_RTX, VOIDmode, 0);
#endif
  if (TREE_CODE (TREE_OPERAND (exp, 1)) == ERROR_MARK)
    return;

  type = TREE_TYPE (TREE_OPERAND (exp, 0));
  mode = TYPE_MODE (type);
  if (TREE_CODE (TREE_OPERAND (exp, 0)) == INTEGER_CST
      && (TREE_CODE (TREE_OPERAND (exp, 1)) != INTEGER_CST
	  || (GET_MODE_BITSIZE (mode)
	      > GET_MODE_BITSIZE (TYPE_MODE (TREE_TYPE (TREE_OPERAND (exp,
								      1)))))))
    {
      /* op0 might have been replaced by promoted constant, in which
	 case the type of second argument should be used.  */
      type = TREE_TYPE (TREE_OPERAND (exp, 1));
      mode = TYPE_MODE (type);
    }
  unsignedp = TREE_UNSIGNED (type);
  code = unsignedp ? unsigned_code : signed_code;

#ifdef __PDP10_H__
  if (pdp10_exact0 || pdp10_exact1)
    {
      if (pdp10_exact0 && !pdp10_normalized0)
        op0 = pdp10_extend_exact_integer_operand (op0, pdp10_bits0,
                                                       pdp10_uns0);
      if (pdp10_exact1 && !pdp10_normalized1)
        op1 = pdp10_extend_exact_integer_operand (op1, pdp10_bits1,
                                                       pdp10_uns1);

      mode = SImode;
      if (pdp10_exact0)
        unsignedp = pdp10_uns0;
      else
        unsignedp = pdp10_uns1;
      code = unsignedp ? unsigned_code : signed_code;
    }
#endif

#ifdef HAVE_canonicalize_funcptr_for_compare
  /* If function pointers need to be "canonicalized" before they can
     be reliably compared, then canonicalize them.  */
  if (HAVE_canonicalize_funcptr_for_compare
      && TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == POINTER_TYPE
      && (TREE_CODE (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))
	  == FUNCTION_TYPE))
    {
      rtx new_op0 = gen_reg_rtx (mode);

      emit_insn (gen_canonicalize_funcptr_for_compare (new_op0, op0));
      op0 = new_op0;
    }

  if (HAVE_canonicalize_funcptr_for_compare
      && TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 1))) == POINTER_TYPE
      && (TREE_CODE (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 1))))
	  == FUNCTION_TYPE))
    {
      rtx new_op1 = gen_reg_rtx (mode);

      emit_insn (gen_canonicalize_funcptr_for_compare (new_op1, op1));
      op1 = new_op1;
    }
#endif

  /* Do any postincrements in the expression that was tested.  */
  emit_queue ();

#ifdef MD_COMPARE_AND_JUMP
  MD_COMPARE_AND_JUMP (exp, op0, op1, code, unsignedp, mode,
		       ((mode == BLKmode)
			? expr_size (TREE_OPERAND (exp, 0)) : NULL_RTX),
		       if_false_label, if_true_label);
#else
  do_compare_rtx_and_jump (op0, op1, code, unsignedp, mode,
			   ((mode == BLKmode)
			    ? expr_size (TREE_OPERAND (exp, 0)) : NULL_RTX),
			   if_false_label, if_true_label);
#endif
}

/* Generate code to calculate EXP using a store-flag instruction
   and return an rtx for the result.  EXP is either a comparison
   or a TRUTH_NOT_EXPR whose operand is a comparison.

   If TARGET is nonzero, store the result there if convenient.

   If ONLY_CHEAP is non-zero, only do this if it is likely to be very
   cheap.

   Return zero if there is no suitable set-flag instruction
   available on this machine.

   Once expand_expr has been called on the arguments of the comparison,
   we are committed to doing the store flag, since it is not safe to
   re-evaluate the expression.  We emit the store-flag insn by calling
   emit_store_flag, but only expand the arguments if we have a reason
   to believe that emit_store_flag will be successful.  If we think that
   it will, but it isn't, we have to simulate the store-flag with a
   set/jump/set sequence.  */

static rtx
do_store_flag (exp, target, mode, only_cheap)
     tree exp;
     rtx target;
     enum machine_mode mode;
     int only_cheap;
{
  enum rtx_code code;
  tree arg0, arg1, type;
  tree tem;
  enum machine_mode operand_mode;
  int invert = 0;
  int unsignedp;
  rtx op0, op1;
  enum insn_code icode;
  rtx subtarget = target;
  rtx result, label;
#ifdef __PDP10_H__
  int pdp10_exact0 = 0;
  int pdp10_exact1 = 0;
  int pdp10_bits0 = 0;
  int pdp10_bits1 = 0;
  int pdp10_uns0 = 0;
  int pdp10_uns1 = 0;
  int pdp10_normalized0, pdp10_normalized1;
#endif

  /* If this is a TRUTH_NOT_EXPR, set a flag indicating we must invert the
     result at the end.  We can't simply invert the test since it would
     have already been inverted if it were valid.  This case occurs for
     some floating-point comparisons.  */

  if (TREE_CODE (exp) == TRUTH_NOT_EXPR)
    invert = 1, exp = TREE_OPERAND (exp, 0);

  arg0 = TREE_OPERAND (exp, 0);
  arg1 = TREE_OPERAND (exp, 1);

  /* Don't crash if the comparison was erroneous.  */
  if (arg0 == error_mark_node || arg1 == error_mark_node)
    return const0_rtx;

  type = TREE_TYPE (arg0);
  operand_mode = TYPE_MODE (type);
  unsignedp = TREE_UNSIGNED (type);

#ifdef __PDP10_H__
  pdp10_exact0 = pdp10_exact_integer_operand_p (arg0, &pdp10_bits0,
                                                     &pdp10_uns0);
  pdp10_exact1 = pdp10_exact_integer_operand_p (arg1, &pdp10_bits1,
                                                     &pdp10_uns1);
#endif

  /* We won't bother with BLKmode store-flag operations because it would mean
     passing a lot of information to emit_store_flag.  */
  if (operand_mode == BLKmode)
    return 0;

  /* We won't bother with store-flag operations involving function pointers
     when function pointers must be canonicalized before comparisons.  */
#ifdef HAVE_canonicalize_funcptr_for_compare
  if (HAVE_canonicalize_funcptr_for_compare
      && ((TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 0))) == POINTER_TYPE
	   && (TREE_CODE (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 0))))
	       == FUNCTION_TYPE))
	  || (TREE_CODE (TREE_TYPE (TREE_OPERAND (exp, 1))) == POINTER_TYPE
	      && (TREE_CODE (TREE_TYPE (TREE_TYPE (TREE_OPERAND (exp, 1))))
		  == FUNCTION_TYPE))))
    return 0;
#endif

  STRIP_NOPS (arg0);
  STRIP_NOPS (arg1);

  /* Get the rtx comparison code to use.  We know that EXP is a comparison
     operation of some type.  Some comparisons against 1 and -1 can be
     converted to comparisons with zero.  Do so here so that the tests
     below will be aware that we have a comparison with zero.   These
     tests will not catch constants in the first operand, but constants
     are rarely passed as the first operand.  */

  switch (TREE_CODE (exp))
    {
    case EQ_EXPR:
      code = EQ;
      break;
    case NE_EXPR:
      code = NE;
      break;
    case LT_EXPR:
      if (integer_onep (arg1))
	arg1 = integer_zero_node, code = unsignedp ? LEU : LE;
      else
	code = unsignedp ? LTU : LT;
      break;
    case LE_EXPR:
      if (! unsignedp && integer_all_onesp (arg1))
	arg1 = integer_zero_node, code = LT;
      else
	code = unsignedp ? LEU : LE;
      break;
    case GT_EXPR:
      if (! unsignedp && integer_all_onesp (arg1))
	arg1 = integer_zero_node, code = GE;
      else
	code = unsignedp ? GTU : GT;
      break;
    case GE_EXPR:
      if (integer_onep (arg1))
	arg1 = integer_zero_node, code = unsignedp ? GTU : GT;
      else
	code = unsignedp ? GEU : GE;
      break;

    case UNORDERED_EXPR:
      code = UNORDERED;
      break;
    case ORDERED_EXPR:
      code = ORDERED;
      break;
    case UNLT_EXPR:
      code = UNLT;
      break;
    case UNLE_EXPR:
      code = UNLE;
      break;
    case UNGT_EXPR:
      code = UNGT;
      break;
    case UNGE_EXPR:
      code = UNGE;
      break;
    case UNEQ_EXPR:
      code = UNEQ;
      break;

    default:
      abort ();
    }

  /* Put a constant second.  */
  if (TREE_CODE (arg0) == REAL_CST || TREE_CODE (arg0) == INTEGER_CST)
    {
      tem = arg0; arg0 = arg1; arg1 = tem;
#ifdef __PDP10_H__
      {
        int t;

        t = pdp10_exact0; pdp10_exact0 = pdp10_exact1; pdp10_exact1 = t;
        t = pdp10_bits0; pdp10_bits0 = pdp10_bits1; pdp10_bits1 = t;
        t = pdp10_uns0; pdp10_uns0 = pdp10_uns1; pdp10_uns1 = t;
      }
#endif
      code = swap_condition (code);
    }

  /* If this is an equality or inequality test of a single bit, we can
     do this by shifting the bit being tested to the low-order bit and
     masking the result with the constant 1.  If the condition was EQ,
     we xor it with 1.  This does not require an scc insn and is faster
     than an scc insn even if we have it.  */

  if ((code == NE || code == EQ)
      && TREE_CODE (arg0) == BIT_AND_EXPR && integer_zerop (arg1)
      && integer_pow2p (TREE_OPERAND (arg0, 1)))
    {
      tree inner = TREE_OPERAND (arg0, 0);
      int bitnum = tree_log2 (TREE_OPERAND (arg0, 1));
      int ops_unsignedp;

      /* If INNER is a right shift of a constant and it plus BITNUM does
	 not overflow, adjust BITNUM and INNER.  */

      if (TREE_CODE (inner) == RSHIFT_EXPR
	  && TREE_CODE (TREE_OPERAND (inner, 1)) == INTEGER_CST
	  && TREE_INT_CST_HIGH (TREE_OPERAND (inner, 1)) == 0
	  && bitnum < TYPE_PRECISION (type)
	  && 0 > compare_tree_int (TREE_OPERAND (inner, 1),
				   bitnum - TYPE_PRECISION (type)))
	{
	  bitnum += TREE_INT_CST_LOW (TREE_OPERAND (inner, 1));
	  inner = TREE_OPERAND (inner, 0);
	}

      /* If we are going to be able to omit the AND below, we must do our
	 operations as unsigned.  If we must use the AND, we have a choice.
	 Normally unsigned is faster, but for some machines signed is.  */
      ops_unsignedp = (bitnum == TYPE_PRECISION (type) - 1 ? 1
#ifdef LOAD_EXTEND_OP
		       : (LOAD_EXTEND_OP (operand_mode) == SIGN_EXTEND ? 0 : 1)
#else
		       : 1
#endif
		       );

      if (! get_subtarget (subtarget)
	  || GET_MODE (subtarget) != operand_mode
	  || ! safe_from_p (subtarget, inner, 1))
	subtarget = 0;

      op0 = expand_expr (inner, subtarget, VOIDmode, 0);

      /* PDP-10: do conversion from small sizes here.  */
      if (GET_MODE (op0) != mode && GET_MODE_SIZE (GET_MODE (op0)) < 4)
	op0 = convert_to_mode (mode, op0, ops_unsignedp);

      if (bitnum != 0)
	op0 = expand_shift (RSHIFT_EXPR,
			    /* PDP-10: use op0 mode instead of
			       operand_mode.  */
			    GET_MODE (op0),
			    op0, size_int (bitnum), subtarget, ops_unsignedp);

      if (GET_MODE (op0) != mode)
	op0 = convert_to_mode (mode, op0, ops_unsignedp);

      if ((code == EQ && ! invert) || (code == NE && invert))
	op0 = expand_binop (mode, xor_optab, op0, const1_rtx, subtarget,
			    ops_unsignedp, OPTAB_LIB_WIDEN);

      /* Put the AND last so it can combine with more things.  */
      if (bitnum != TYPE_PRECISION (type) - 1)
	op0 = expand_and (mode, op0, const1_rtx, subtarget);

      return op0;
    }

  /* Now see if we are likely to be able to do this.  Return if not.  */
  if (! can_compare_p (code, operand_mode, ccp_store_flag))
    return 0;

  icode = setcc_gen_code[(int) code];
  if (icode == CODE_FOR_nothing
      || (only_cheap && insn_data[(int) icode].operand[0].mode != mode))
    {
      /* We can only do this if it is one of the special cases that
	 can be handled without an scc insn.  */
      if ((code == LT && integer_zerop (arg1))
	  || (! only_cheap && code == GE && integer_zerop (arg1)))
	;
      else if (BRANCH_COST >= 0
	       && ! only_cheap && (code == NE || code == EQ)
	       && TREE_CODE (type) != REAL_TYPE
	       && ((abs_optab->handlers[(int) operand_mode].insn_code
		    != CODE_FOR_nothing)
		   || (ffs_optab->handlers[(int) operand_mode].insn_code
		       != CODE_FOR_nothing)))
	;
      else
	return 0;
    }

  if (! get_subtarget (target)
      || GET_MODE (subtarget) != operand_mode
      || ! safe_from_p (subtarget, arg1, 1))
    subtarget = 0;

#ifdef __PDP10_H__
  op0 = pdp10_compare_operand (arg0, subtarget,
          pdp10_exact0, pdp10_bits0, pdp10_uns0, &pdp10_normalized0);
  op1 = pdp10_compare_operand (arg1, NULL_RTX,
          pdp10_exact1, pdp10_bits1, pdp10_uns1, &pdp10_normalized1);
#else
  op0 = expand_expr (arg0, subtarget, VOIDmode, 0);
  op1 = expand_expr (arg1, NULL_RTX, VOIDmode, 0);
#endif

#ifdef __PDP10_H__
  if (pdp10_exact0 || pdp10_exact1)
    {
      if (pdp10_exact0 && !pdp10_normalized0)
        op0 = pdp10_extend_exact_integer_operand (op0, pdp10_bits0,
                                                       pdp10_uns0);
      if (pdp10_exact1 && !pdp10_normalized1)
        op1 = pdp10_extend_exact_integer_operand (op1, pdp10_bits1,
                                                       pdp10_uns1);

      operand_mode = SImode;
      if (pdp10_exact0)
        unsignedp = pdp10_uns0;
      else
        unsignedp = pdp10_uns1;
    }
#endif

#ifdef __PDP10_H__
  if (TARGET_EXTENDED && !(target_flags & OPT_VOIDP)
      && POINTER_TYPE_P (type) && VOID_TYPE_P (TREE_TYPE (type))
      && op0 != const0_rtx && op1 != const0_rtx)
    {
      op0 = pdp10_global_void_compare (op0);
      op1 = pdp10_global_void_compare (op1);
      if (code != EQ && code != NE)
        {
          op0 = pdp10_global_exact32_order (op0);
          op1 = pdp10_global_exact32_order (op1);
        }
      code = signed_condition (code);
      unsignedp = 0;
    }
  else if (TARGET_EXTENDED && POINTER_TYPE_P (type)
      && (pdp10_exact32_type_p (TREE_TYPE (type))
          || pdp10_bytesize (TREE_TYPE (type)) < BITS_PER_WORD)
      && code != EQ && code != NE)
    {
      op0 = pdp10_global_exact32_order (op0);
      op1 = pdp10_global_exact32_order (op1);
      code = signed_condition (code);
      unsignedp = 0;
    }
#endif

  if (target == 0)
    target = gen_reg_rtx (mode);

  /* Pass copies of OP0 and OP1 in case they contain a QUEUED.  This is safe
     because, if the emit_store_flag does anything it will succeed and
     OP0 and OP1 will not be used subsequently.  */

  result = emit_store_flag (target, code,
			    queued_subexp_p (op0) ? copy_rtx (op0) : op0,
			    queued_subexp_p (op1) ? copy_rtx (op1) : op1,
			    operand_mode, unsignedp, 1);

  if (result)
    {
      if (invert)
	result = expand_binop (mode, xor_optab, result, const1_rtx,
			       result, 0, OPTAB_LIB_WIDEN);
      return result;
    }

  /* If this failed, we have to do this with set/compare/jump/set code.  */
  if (GET_CODE (target) != REG
      || reg_mentioned_p (target, op0) || reg_mentioned_p (target, op1))
    target = gen_reg_rtx (GET_MODE (target));

  emit_move_insn (target, invert ? const0_rtx : const1_rtx);
  result = compare_from_rtx (op0, op1, code, unsignedp,
			     operand_mode, NULL_RTX);
  if (GET_CODE (result) == CONST_INT)
    return (((result == const0_rtx && ! invert)
	     || (result != const0_rtx && invert))
	    ? const0_rtx : const1_rtx);

  /* The code of RESULT may not match CODE if compare_from_rtx
     decided to swap its operands and reverse the original code.

     We know that compare_from_rtx returns either a CONST_INT or
     a new comparison code, so it is safe to just extract the
     code from RESULT.  */
  code = GET_CODE (result);

  label = gen_label_rtx ();
  if (bcc_gen_fctn[(int) code] == 0)
    abort ();

  emit_jump_insn ((*bcc_gen_fctn[(int) code]) (label));
  emit_move_insn (target, invert ? const1_rtx : const0_rtx);
  emit_label (label);

  return target;
}


/* Stubs in case we haven't got a casesi insn.  */
#ifndef HAVE_casesi
# define HAVE_casesi 0
# define gen_casesi(a, b, c, d, e) (0)
# define CODE_FOR_casesi CODE_FOR_nothing
#endif

/* If the machine does not have a case insn that compares the bounds,
   this means extra overhead for dispatch tables, which raises the
   threshold for using them.  */
#ifndef CASE_VALUES_THRESHOLD
#define CASE_VALUES_THRESHOLD (HAVE_casesi ? 4 : 5)
#endif /* CASE_VALUES_THRESHOLD */

unsigned int
case_values_threshold ()
{
  return CASE_VALUES_THRESHOLD;
}

/* Attempt to generate a casesi instruction.  Returns 1 if successful,
   0 otherwise (i.e. if there is no casesi instruction).  */
int
try_casesi (index_type, index_expr, minval, range,
	    table_label, default_label)
     tree index_type, index_expr, minval, range;
     rtx table_label ATTRIBUTE_UNUSED;
     rtx default_label;
{
  enum machine_mode index_mode = SImode;
  int index_bits = GET_MODE_BITSIZE (index_mode);
  rtx op1, op2, index;
  enum machine_mode op_mode;

  if (! HAVE_casesi)
    return 0;

  /* Convert the index to SImode.  */
  if (GET_MODE_BITSIZE (TYPE_MODE (index_type)) > GET_MODE_BITSIZE (index_mode))
    {
      enum machine_mode omode = TYPE_MODE (index_type);
      rtx rangertx = expand_expr (range, NULL_RTX, VOIDmode, 0);

      /* We must handle the endpoints in the original mode.  */
      index_expr = build (MINUS_EXPR, index_type,
			  index_expr, minval);
      minval = integer_zero_node;
      index = expand_expr (index_expr, NULL_RTX, VOIDmode, 0);
      emit_cmp_and_jump_insns (rangertx, index, LTU, NULL_RTX,
			       omode, 1, default_label);
      /* Now we can safely truncate.  */
      index = convert_to_mode (index_mode, index, 0);
    }
  else
    {
      if (TYPE_MODE (index_type) != index_mode)
	{
	  index_expr = convert ((*lang_hooks.types.type_for_size)
				(index_bits, 0), index_expr);
	  index_type = TREE_TYPE (index_expr);
	}

      index = expand_expr (index_expr, NULL_RTX, VOIDmode, 0);
    }
  emit_queue ();
  index = protect_from_queue (index, 0);
  do_pending_stack_adjust ();

  op_mode = insn_data[(int) CODE_FOR_casesi].operand[0].mode;
  if (! (*insn_data[(int) CODE_FOR_casesi].operand[0].predicate)
      (index, op_mode))
    index = copy_to_mode_reg (op_mode, index);

  op1 = expand_expr (minval, NULL_RTX, VOIDmode, 0);

  op_mode = insn_data[(int) CODE_FOR_casesi].operand[1].mode;
  op1 = convert_modes (op_mode, TYPE_MODE (TREE_TYPE (minval)),
		       op1, TREE_UNSIGNED (TREE_TYPE (minval)));
  if (! (*insn_data[(int) CODE_FOR_casesi].operand[1].predicate)
      (op1, op_mode))
    op1 = copy_to_mode_reg (op_mode, op1);

  op2 = expand_expr (range, NULL_RTX, VOIDmode, 0);

  op_mode = insn_data[(int) CODE_FOR_casesi].operand[2].mode;
  op2 = convert_modes (op_mode, TYPE_MODE (TREE_TYPE (range)),
		       op2, TREE_UNSIGNED (TREE_TYPE (range)));
  if (! (*insn_data[(int) CODE_FOR_casesi].operand[2].predicate)
      (op2, op_mode))
    op2 = copy_to_mode_reg (op_mode, op2);

  emit_jump_insn (gen_casesi (index, op1, op2,
			      table_label, default_label));
  return 1;
}

/* Attempt to generate a tablejump instruction; same concept.  */
#ifndef HAVE_tablejump
#define HAVE_tablejump 0
#define gen_tablejump(x, y) (0)
#endif

/* Subroutine of the next function.

   INDEX is the value being switched on, with the lowest value
   in the table already subtracted.
   MODE is its expected mode (needed if INDEX is constant).
   RANGE is the length of the jump table.
   TABLE_LABEL is a CODE_LABEL rtx for the table itself.

   DEFAULT_LABEL is a CODE_LABEL rtx to jump to if the
   index value is out of range.  */

static void
do_tablejump (index, mode, range, table_label, default_label)
     rtx index, range, table_label, default_label;
     enum machine_mode mode;
{
  rtx temp, vector;

  /* Do an unsigned comparison (in the proper mode) between the index
     expression and the value which represents the length of the range.
     Since we just finished subtracting the lower bound of the range
     from the index expression, this comparison allows us to simultaneously
     check that the original index expression value is both greater than
     or equal to the minimum value of the range and less than or equal to
     the maximum value of the range.  */

  emit_cmp_and_jump_insns (index, range, GTU, NULL_RTX, mode, 1,
			   default_label);

  /* If index is in range, it must fit in Pmode.
     Convert to Pmode so we can index with it.  */
  if (mode != Pmode)
    index = convert_to_mode (Pmode, index, 1);

  /* Don't let a MEM slip thru, because then INDEX that comes
     out of PIC_CASE_VECTOR_ADDRESS won't be a valid address,
     and break_out_memory_refs will go to work on it and mess it up.  */
#ifdef PIC_CASE_VECTOR_ADDRESS
  if (flag_pic && GET_CODE (index) != REG)
    index = copy_to_mode_reg (Pmode, index);
#endif

  /* If flag_force_addr were to affect this address
     it could interfere with the tricky assumptions made
     about addresses that contain label-refs,
     which may be valid only very near the tablejump itself.  */
  /* ??? The only correct use of CASE_VECTOR_MODE is the one inside the
     GET_MODE_SIZE, because this indicates how large insns are.  The other
     uses should all be Pmode, because they are addresses.  This code
     could fail if addresses and insns are not the same size.  */
  index = gen_rtx_PLUS (Pmode,
			gen_rtx_MULT (Pmode, index,
				      GEN_INT (GET_MODE_SIZE (CASE_VECTOR_MODE))),
			gen_rtx_LABEL_REF (Pmode, table_label));
#ifdef PIC_CASE_VECTOR_ADDRESS
  if (flag_pic)
    index = PIC_CASE_VECTOR_ADDRESS (index);
  else
#endif
    index = memory_address_noforce (CASE_VECTOR_MODE, index);
  temp = gen_reg_rtx (CASE_VECTOR_MODE);
  vector = gen_rtx_MEM (CASE_VECTOR_MODE, index);
  RTX_UNCHANGING_P (vector) = 1;
  convert_move (temp, vector, 0);

  emit_jump_insn (gen_tablejump (temp, table_label));

  /* If we are generating PIC code or if the table is PC-relative, the
     table and JUMP_INSN must be adjacent, so don't output a BARRIER.  */
  if (! CASE_VECTOR_PC_RELATIVE && ! flag_pic)
    emit_barrier ();
}

int
try_tablejump (index_type, index_expr, minval, range,
	       table_label, default_label)
     tree index_type, index_expr, minval, range;
     rtx table_label, default_label;
{
  rtx index;

  if (! HAVE_tablejump)
    return 0;

  index_expr = fold (build (MINUS_EXPR, index_type,
			    convert (index_type, index_expr),
			    convert (index_type, minval)));
  index = expand_expr (index_expr, NULL_RTX, VOIDmode, 0);
  emit_queue ();
  index = protect_from_queue (index, 0);
  do_pending_stack_adjust ();

  do_tablejump (index, TYPE_MODE (index_type),
		convert_modes (TYPE_MODE (index_type),
			       TYPE_MODE (TREE_TYPE (range)),
			       expand_expr (range, NULL_RTX,
					    VOIDmode, 0),
			       TREE_UNSIGNED (TREE_TYPE (range))),
		table_label, default_label);
  return 1;
}
