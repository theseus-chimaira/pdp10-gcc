/* Basic block reordering routines for the GNU compiler.
   Copyright (C) 2000, 2002 Free Software Foundation, Inc.

   This file is part of GCC.

   GCC is free software; you can redistribute it and/or modify it
   under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2, or (at your option)
   any later version.

   GCC is distributed in the hope that it will be useful, but WITHOUT
   ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
   or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public
   License for more details.

   You should have received a copy of the GNU General Public License
   along with GCC; see the file COPYING.  If not, write to the Free
   Software Foundation, 59 Temple Place - Suite 330, Boston, MA
   02111-1307, USA.  */

/* References:

   "Profile Guided Code Positioning"
   Pettis and Hanson; PLDI '90.

   TODO:

   (1) Consider:

		if (p) goto A;		// predict taken
		foo ();
	      A:
		if (q) goto B;		// predict taken
		bar ();
	      B:
		baz ();
		return;

       We'll currently reorder this as

		if (!p) goto C;
	      A:
		if (!q) goto D;
	      B:
		baz ();
		return;
	      D:
		bar ();
		goto B;
	      C:
		foo ();
		goto A;

       A better ordering is

		if (!p) goto C;
		if (!q) goto D;
	      B:
		baz ();
		return;
	      C:
		foo ();
		if (q) goto B;
	      D:
		bar ();
		goto B;

       This requires that we be able to duplicate the jump at A, and
       adjust the graph traversal such that greedy placement doesn't
       fix D before C is considered.

   (2) Coordinate with shorten_branches to minimize the number of
       long branches.

   (3) Invent a method by which sufficiently non-predicted code can
       be moved to either the end of the section or another section
       entirely.  Some sort of NOTE_INSN note would work fine.

       This completely scroggs all debugging formats, so the user
       would have to explicitly ask for it.
*/

#include "config.h"
#include "system.h"
#include "tree.h"
#include "rtl.h"
#include "hard-reg-set.h"
#include "basic-block.h"
#include "flags.h"
#include "output.h"
#include "cfglayout.h"
#include "target.h"
#ifdef TARGET_SIZE_TERMINAL_CHAIN_V1486
#include "insn-config.h"
#include "recog.h"
#include "insn-attr.h"
#endif

/* Local function prototypes.  */
static void make_reorder_chain		PARAMS ((void));
static basic_block make_reorder_chain_1	PARAMS ((basic_block, basic_block));

/* Compute an ordering for a subgraph beginning with block BB.  Record the
   ordering in RBI()->index and chained through RBI()->next.  */

static void
make_reorder_chain ()
{
  basic_block prev = NULL;
  int nbb_m1 = n_basic_blocks - 1;
  basic_block next;

  /* Loop until we've placed every block.  */
  do
    {
      int i;

      next = NULL;

      /* Find the next unplaced block.  */
      /* ??? Get rid of this loop, and track which blocks are not yet
	 placed more directly, so as to avoid the O(N^2) worst case.
	 Perhaps keep a doubly-linked list of all to-be-placed blocks;
	 remove from the list as we place.  The head of that list is
	 what we're looking for here.  */

      for (i = 0; i <= nbb_m1 && !next; ++i)
	{
	  basic_block bb = BASIC_BLOCK (i);
	  if (! RBI (bb)->visited)
	    next = bb;
	}
      if (next)
        prev = make_reorder_chain_1 (next, prev);
    }
  while (next);
  RBI (prev)->next = NULL;
}

#ifdef TARGET_SIZE_TERMINAL_CHAIN_V1486
/* V1971: keep a forward short-circuit chain contiguous when its last
   conditional can become a one-word skip over a single instruction.
   Placing the common join before the chain can destroy the skip and
   require a compensation jump.  Without measured probabilities,
   prefer this structural saving to guessed hot-edge placement.
   Restrict to a pure comparison chain and a single Boolean register
   assignment, rather than a chain with calls or a memory update. */
static int
pdp10_short_skip_chain_v1971 (basic_block bb, basic_block join)
{
  basic_block cur = bb;
  edge e, fall, taken;
  rtx p, set, real = NULL_RTX;

  if (join == EXIT_BLOCK_PTR || join->index <= bb->index + 1
      || RBI (join)->visited)
    return 0;

  while (any_condjump_p (cur->end))
    {
      /* Interior tests must be pure comparisons, not blocks that
         evaluate further values or call functions. */
      if (cur != bb)
        for (p = cur->head; p != cur->end; p = NEXT_INSN (p))
          if (INSN_P (p))
            return 0;

      fall = taken = NULL;
      for (e = cur->succ; e; e = e->succ_next)
        {
          if (e->flags & EDGE_COMPLEX)
            return 0;
          if (e->flags & EDGE_FALLTHRU)
            {
              if (fall)
                return 0;
              fall = e;
            }
          else
            {
              if (taken)
                return 0;
              taken = e;
            }
        }
      if (!fall || !taken || taken->dest != join
          || fall->dest == EXIT_BLOCK_PTR
          || fall->dest->index != cur->index + 1
          || fall->dest->index >= join->index
          || RBI (fall->dest)->visited)
        return 0;
      cur = fall->dest;
    }

  if (cur->index + 1 != join->index || !cur->succ
      || cur->succ->succ_next || cur->succ->dest != join
      || !(cur->succ->flags & EDGE_FALLTHRU)
      || (cur->succ->flags & EDGE_COMPLEX))
    return 0;

  for (p = cur->head; ; p = NEXT_INSN (p))
    {
      if (INSN_P (p))
        {
          if (GET_CODE (p) != INSN || real
              || recog_memoized (p) < 0
              || insn_default_length (p) != 1)
            return 0;
          set = single_set (p);
          if (!set || GET_CODE (PATTERN (p)) != SET
              || !REG_P (SET_DEST (set))
              || (SET_SRC (set) != const0_rtx && SET_SRC (set) != const1_rtx))
            return 0;
          real = p;
        }
      else if (GET_CODE (p) != NOTE && GET_CODE (p) != CODE_LABEL)
        return 0;
      if (p == cur->end)
        break;
    }
  return real != NULL_RTX;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN_V1486
/* V2058: do not move a shared epilogue ahead of a forward chain of
   independent checks.  Doing so introduces a compensation jump on
   the final successful path, without removing an epilogue instruction.
   Only use the original layout for a contiguous chain which reaches
   the same terminal block through all of its taken edges. */
static int
pdp10_shared_terminal_checks_v2058 (basic_block bb, basic_block join)
{
  basic_block cur = bb;
  edge e, fall, taken;
  int checks = 0, preds = 0, first = bb->index, i;
  rtx p;
  if (join == EXIT_BLOCK_PTR || join->index <= bb->index + 1
      || RBI (join)->visited || !returnjump_p (join->end)
      || !join->succ || join->succ->succ_next
      || join->succ->dest != EXIT_BLOCK_PTR)
    return 0;
  /* Preserve the final suffix too. Otherwise the greedy layout
     merely moves the same epilogue ahead of the last two checks. */
  for (e = join->pred; e; e = e->pred_next)
    {
      if (e->flags & EDGE_COMPLEX)
        return 0;
      if (e->src == ENTRY_BLOCK_PTR || e->src->index >= join->index)
        return 0;
      if (e->src->index < first)
        first = e->src->index;
      ++preds;
    }
  if (preds < 4)
    return 0;
  /* Calls in the continuation can have different dynamic instruction
     costs after relocation; preserve their existing speed layout.
     Exclude calls after the first check, including the final suffix. */
  for (i = first + 1; i < join->index; ++i)
    {
      basic_block b = BASIC_BLOCK (i);
      for (p = b->head; ; p = NEXT_INSN (p))
        {
          if (GET_CODE (p) == CALL_INSN)
            return 0;
          if (p == b->end)
            break;
        }
    }
  while (cur != join)
    {
      fall = taken = NULL;
      for (e = cur->succ; e; e = e->succ_next)
        {
          if (e->flags & EDGE_COMPLEX)
            return 0;
          if (e->flags & EDGE_FALLTHRU)
            {
              if (fall)
                return 0;
              fall = e;
            }
          else
            {
              if (taken)
                return 0;
              taken = e;
            }
        }
      if (!fall || fall->dest == EXIT_BLOCK_PTR
          || fall->dest->index != cur->index + 1
          || RBI (fall->dest)->visited)
        return 0;
      if (taken)
        {
          if (!any_condjump_p (cur->end) || taken->dest != join)
            return 0;
          ++checks;
        }
      else if (fall->dest != join)
        return 0;
      cur = fall->dest;
    }
  return checks >= 1;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN_V1486
/* Preserve a forward check chain ending in a one-word Boolean result
   assignment.  The last condition can skip this assignment directly
   into the common return, avoiding a compensating branch.  Unlike the
   generic guessed hot-edge layout, this uses the actual target length.
   Do not change a layout selected using measured probabilities. */
static int
pdp10_terminal_result_chain (basic_block bb, basic_block join)
{
  basic_block cur, ret;
  edge e, fall, taken;
  rtx p, set, real = NULL_RTX;
  int first = bb->index, preds = 0, probability = -1;

  if (join == EXIT_BLOCK_PTR || join->index <= bb->index + 1
      || RBI (join)->visited || !join->succ || join->succ->succ_next
      || !(join->succ->flags & EDGE_FALLTHRU)
      || (join->succ->flags & EDGE_COMPLEX))
    return 0;
  ret = join->succ->dest;
  if (ret == EXIT_BLOCK_PTR || ret->index != join->index + 1
      || RBI (ret)->visited || !returnjump_p (ret->end)
      || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR)
    return 0;
  for (p = join->head; ; p = NEXT_INSN (p))
    {
      if (INSN_P (p))
        {
          if (GET_CODE (p) != INSN || real || recog_memoized (p) < 0
              || insn_default_length (p) != 1)
            return 0;
          set = single_set (p);
          if (!set || GET_CODE (PATTERN (p)) != SET
              || !REG_P (SET_DEST (set))
              || (SET_SRC (set) != const0_rtx && SET_SRC (set) != const1_rtx))
            return 0;
          real = p;
        }
      if (p == join->end)
        break;
    }
  if (!real)
    return 0;
  for (e = join->pred; e; e = e->pred_next)
    {
      if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
          || e->src->index >= join->index)
        return 0;
      /* Do not override a distinct branch estimate.  Only preserve
         the chain when every edge to the result has the same weight. */
      if (probability < 0)
        probability = e->probability;
      else if (e->probability != probability)
        return 0;
      if (e->src->index < first)
        first = e->src->index;
      ++preds;
    }
  if (preds < 3 || join->index - first != preds)
    return 0;
  for (cur = bb; cur != join; cur = fall->dest)
    {
      fall = taken = NULL;
      if (!any_condjump_p (cur->end))
        return 0;
      for (e = cur->succ; e; e = e->succ_next)
        {
          if (e->flags & EDGE_COMPLEX)
            return 0;
          if (e->flags & EDGE_FALLTHRU)
            {
              if (fall) return 0;
              fall = e;
            }
          else
            {
              if (taken) return 0;
              taken = e;
            }
        }
      if (!fall || !taken || fall->dest == EXIT_BLOCK_PTR
          || fall->dest->index != cur->index + 1
          || RBI (fall->dest)->visited
          || taken->dest != (fall->dest == join ? ret : join))
        return 0;
    }
  return 1;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN_V1486
/* Preserve the compact forward checks of a shared constant result
   which jumps to a common epilogue.  Require a uniform chain of
   guessed failure edges, ending in the adjacent result block. */
static int
pdp10_forward_error_chain (basic_block bb, basic_block join)
{
  basic_block cur, ret;
  edge e, fall, taken;
  rtx p, set;
  int first = bb->index, preds = 0, real = 0, probability = -1;
  if (join == EXIT_BLOCK_PTR || join->index <= bb->index
      || RBI (join)->visited || !join->succ || join->succ->succ_next
      || (join->succ->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
      || !simplejump_p (join->end))
    return 0;
  ret = join->succ->dest;
  if (ret == EXIT_BLOCK_PTR || ret->index <= join->index + 1
      || !returnjump_p (ret->end) || !ret->succ
      || ret->succ->succ_next || ret->succ->dest != EXIT_BLOCK_PTR)
    return 0;
  for (p = join->head; p != join->end; p = NEXT_INSN (p))
    if (INSN_P (p))
      {
        if (++real != 1 || GET_CODE (p) != INSN
            || recog_memoized (p) < 0 || insn_default_length (p) != 1
            || !(set = single_set (p)) || GET_CODE (PATTERN (p)) != SET
            || !REG_P (SET_DEST (set))
            || GET_CODE (SET_SRC (set)) != CONST_INT
            || INTVAL (SET_SRC (set)) <= 0)
          return 0;
      }
  if (real != 1)
    return 0;
  for (e = join->pred; e; e = e->pred_next)
    {
      if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
          || e->src->index >= join->index)
        return 0;
      if (probability < 0) probability = e->probability;
      else if (e->probability != probability) return 0;
      if (e->src->index < first) first = e->src->index;
      ++preds;
    }
  if (preds < 3 || join->index - first != preds)
    return 0;
  /* Keep the established call-containing check layout.  Only the
     first block may evaluate a call before the contiguous checks. */
  for (cur = BASIC_BLOCK (first + 1); cur->index < join->index;
       cur = BASIC_BLOCK (cur->index + 1))
    for (p = cur->head; ; p = NEXT_INSN (p))
      {
        if (GET_CODE (p) == CALL_INSN)
          return 0;
        if (p == cur->end)
          break;
      }
  for (cur = bb; cur != join; cur = fall->dest)
    {
      if (!any_condjump_p (cur->end)) return 0;
      fall = taken = NULL;
      for (e = cur->succ; e; e = e->succ_next)
        {
          if (e->flags & EDGE_COMPLEX) return 0;
          if (e->flags & EDGE_FALLTHRU)
            { if (fall) return 0; fall = e; }
          else
            { if (taken) return 0; taken = e; }
        }
      if (!fall || !taken || fall->dest == EXIT_BLOCK_PTR
          || fall->dest->index != cur->index + 1
          || RBI (fall->dest)->visited
          || taken->dest != (fall->dest == join
                              ? BASIC_BLOCK (join->index + 1) : join))
        return 0;
    }
  return 1;
}
#endif

/* A helper function for make_reorder_chain.

   We do not follow EH edges, or non-fallthru edges to noreturn blocks.
   These are assumed to be the error condition and we wish to cluster
   all of them at the very end of the function for the benefit of cache
   locality for the rest of the function.

   ??? We could do slightly better by noticing earlier that some subgraph
   has all paths leading to noreturn functions, but for there to be more
   than one block in such a subgraph is rare.  */

static basic_block
make_reorder_chain_1 (bb, prev)
     basic_block bb;
     basic_block prev;
{
  edge e;
  basic_block next;
  rtx note;

  /* Mark this block visited.  */
  if (prev)
    {
 restart:
      RBI (prev)->next = bb;

      if (rtl_dump_file && prev->index + 1 != bb->index)
	fprintf (rtl_dump_file, "Reordering block %d after %d\n",
		 bb->index, prev->index);
    }
  else
    {
      if (bb->index != 0)
	abort ();
    }
  RBI (bb)->visited = 1;
  prev = bb;

  if (bb->succ == NULL)
    return prev;

  /* Find the most probable block.  */

  next = NULL;
  if (any_condjump_p (bb->end)
      && (note = find_reg_note (bb->end, REG_BR_PROB, 0)) != NULL)
    {
      int taken, probability;
      edge e_taken, e_fall;

      probability = INTVAL (XEXP (note, 0));
      taken = probability > REG_BR_PROB_BASE / 2;

      /* Find the normal taken edge and the normal fallthru edge.

	 Note, conditional jumps with other side effects may not
	 be fully optimized.  In this case it is possible for
	 the conditional jump to branch to the same location as
	 the fallthru path.

	 We should probably work to improve optimization of that
	 case; however, it seems silly not to also deal with such
	 problems here if they happen to occur.  */

      e_taken = e_fall = NULL;
      for (e = bb->succ; e ; e = e->succ_next)
	{
	  if (e->flags & EDGE_FALLTHRU)
	    e_fall = e;
	  else if (! (e->flags & EDGE_EH))
	    e_taken = e;
	}

      /* JFFO bug?  */
#ifdef TARGET_SIZE_TERMINAL_CHAIN_V1486
      if (taken && e_taken && e_fall
          && TARGET_166 && !TARGET_EXTENDED
          && optimize >= 2 && !optimize_size && !flag_branch_probabilities
          && (pdp10_short_skip_chain_v1971 (bb, e_taken->dest)
              || pdp10_shared_terminal_checks_v2058 (bb, e_taken->dest)
              || pdp10_terminal_result_chain (bb, e_taken->dest)
              || pdp10_forward_error_chain (bb, e_taken->dest)))
        {
          taken = 0;
          if (rtl_dump_file)
            fprintf (rtl_dump_file, "V1971: retain short skip chain at %d\n",
                     bb->index);
        }
      /* The final comparison falls into the constant error result in
         the original chain.  Follow its success edge instead so that
         the suffix reaches the shared epilogue without a jump. */
      if (!taken && e_taken && e_fall
          && TARGET_166 && !TARGET_EXTENDED
          && optimize >= 2 && !optimize_size && !flag_branch_probabilities
          && e_fall->dest->index == bb->index + 1
          && pdp10_forward_error_chain (bb, e_fall->dest))
        taken = 1;
#endif
      next = ((taken && e_taken) ? e_taken : e_fall)->dest;
    }

  /* In the absence of a prediction, disturb things as little as possible
     by selecting the old "next" block from the list of successors.  If
     there had been a fallthru edge, that will be the one.  */
  if (! next)
    {
      for (e = bb->succ; e ; e = e->succ_next)
	if (e->dest->index == bb->index + 1)
	  {
	    if ((e->flags & EDGE_FALLTHRU)
	        || (e->dest->succ
	            && ! (e->flags & (EDGE_ABNORMAL_CALL | EDGE_EH))))
	      next = e->dest;
	    break;
	  }
    }

  /* Make sure we didn't select a silly next block.  */
  if (! next || next == EXIT_BLOCK_PTR || RBI (next)->visited)
    next = NULL;

  /* Recurse on the successors.  Unroll the last call, as the normal
     case is exactly one or two edges, and we can tail recurse.  */
  for (e = bb->succ; e; e = e->succ_next)
    if (e->dest != EXIT_BLOCK_PTR
	&& ! RBI (e->dest)->visited
	&& e->dest->succ
	&& ! (e->flags & (EDGE_ABNORMAL_CALL | EDGE_EH)))
      {
	if (next)
	  {
	    prev = make_reorder_chain_1 (next, prev);
	    next = RBI (e->dest)->visited ? NULL : e->dest;
	  }
	else
	  next = e->dest;
      }
  if (next)
    {
      bb = next;
      goto restart;
    }

  return prev;
}

/* Reorder basic blocks.  The main entry point to this file.  */

void
reorder_basic_blocks ()
{
  if (n_basic_blocks <= 1)
    return;

  if ((* targetm.cannot_modify_jumps_p) ())
    return;

  cfg_layout_initialize ();

  make_reorder_chain ();

  if (rtl_dump_file)
    dump_flow_info (rtl_dump_file);

  cfg_layout_finalize ();
}

/* Rotate the terminal fallthrough/return chain immediately after an
   earlier unconditional jump to that chain.  All existing fallthrough
   edges remain adjacent: the chain's old predecessor has no fallthrough,
   the selected jump has none, and the explicit return has none.  Thus
   normal CFG cleanup can delete the selected jump without introducing
   compensation branches or inverting a conditional.  Use the established
   layout machinery for labels, notes, scopes and block indices.  */
int
reorder_terminal_chain_for_size_v1486 (void)
{
  basic_block tail, ret, old_prev, from = NULL, bb;
  edge e;
  int i, n = n_basic_blocks;

  if (n < 4 || (*targetm.cannot_modify_jumps_p) ())
    return 0;
  ret = BASIC_BLOCK (n - 1);
  tail = BASIC_BLOCK (n - 2);
  old_prev = BASIC_BLOCK (n - 3);
  if (!returnjump_p (ret->end) || !ret->succ
      || ret->succ->succ_next || ret->succ->dest != EXIT_BLOCK_PTR
      || (ret->succ->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
      || !tail->succ || tail->succ->succ_next
      || tail->succ->dest != ret || !(tail->succ->flags & EDGE_FALLTHRU)
      || (tail->succ->flags & EDGE_COMPLEX))
    return 0;
  /* Do not rotate a table, EH region or abnormal control-flow graph. */
  for (i = 0; i < n; ++i)
    {
      bb = BASIC_BLOCK (i);
      for (e = bb->succ; e; e = e->succ_next)
        if ((e->flags & EDGE_COMPLEX)
            || (bb == old_prev && (e->flags & EDGE_FALLTHRU)))
          return 0;
      if (GET_CODE (bb->end) == JUMP_INSN
          && !simplejump_p (bb->end) && !any_condjump_p (bb->end)
          && !returnjump_p (bb->end))
        return 0;
    }
  /* Prefer the most frequently executed removable jump.  The old
     predecessor is already adjacent to the tail and cannot benefit. */
  for (e = tail->pred; e; e = e->pred_next)
    {
      bb = e->src;
      if (bb == ENTRY_BLOCK_PTR || bb->index >= n - 3
          || (e->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
          || bb->succ != e || e->succ_next || !simplejump_p (bb->end)
          || !onlyjump_p (bb->end))
        continue;
      if (!from || bb->frequency > from->frequency)
        from = bb;
    }
  if (!from)
    return 0;

  cfg_layout_initialize ();
  for (i = 0; i < n - 1; ++i)
    RBI (BASIC_BLOCK (i))->next = BASIC_BLOCK (i + 1);
  RBI (ret)->next = BASIC_BLOCK (from->index + 1);
  RBI (from)->next = tail;
  RBI (old_prev)->next = NULL;
  if (rtl_dump_file)
    fprintf (rtl_dump_file, "Size terminal chain: %d -> %d -> %d\n",
             from->index, tail->index, ret->index);
  cfg_layout_finalize ();
  return 1;
}
