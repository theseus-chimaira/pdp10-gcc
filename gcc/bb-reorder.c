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
#ifdef TARGET_SIZE_TERMINAL_CHAIN
#include "insn-config.h"
#include "recog.h"
#include "insn-attr.h"
#include "tm_p.h"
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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* V1971: keep a forward short-circuit chain contiguous when its last
   conditional can become a one-word skip over a single instruction.
   Placing the common join before the chain can destroy the skip and
   require a compensation jump.  Without measured probabilities,
   prefer this structural saving to guessed hot-edge placement.
   Restrict to a pure comparison chain and a single Boolean register
   assignment, rather than a chain with calls or a memory update. */
static int
pdp10_short_skip_chain (basic_block bb, basic_block join)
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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* V2058: do not move a shared epilogue ahead of a forward chain of
   independent checks.  Doing so introduces a compensation jump on
   the final successful path, without removing an epilogue instruction.
   Only use the original layout for a contiguous chain which reaches
   the same terminal block through all of its taken edges. */
static int
pdp10_shared_terminal_checks (basic_block bb, basic_block join)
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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Keep a contiguous terminal fan-in in its original order.  Each
   interior block has exactly one incoming fallthrough; its optional
   conditional jump targets the shared terminal block or its adjacent
   return.  Moving that shared block ahead of the chain breaks the
   existing fallthrough and needs a compensation jump.  The PDP-6
   has no instruction cache benefit to offset the extra word.

   This is independent of the meaning of the guards and does not
   assume that diagnostics are never taken.  Calls may return within
   the chain.  Restrict the rule to an isolated, non-loop region and
   leave measured branch probabilities to the generic layout. */
static int
pdp10_contiguous_terminal_fanin (basic_block bb, basic_block join)
{
  basic_block cur, ret;
  edge e, fall, taken, incoming;
  int i, first = bb->index, guards = 0, last_fall = 0;

  if (join == EXIT_BLOCK_PTR || join->index <= bb->index + 1
      || RBI (join)->visited || bb->loop_depth || join->loop_depth
      || !join->succ || join->succ->succ_next
      || (join->succ->flags & EDGE_COMPLEX))
    return 0;
  ret = join;
  if (!returnjump_p (join->end))
    {
      if (!(join->succ->flags & EDGE_FALLTHRU))
        return 0;
      ret = join->succ->dest;
      if (ret == EXIT_BLOCK_PTR || ret->index != join->index + 1
          || ret->loop_depth || RBI (ret)->visited
          || !returnjump_p (ret->end) || !ret->succ
          || ret->succ->succ_next || (ret->succ->flags & EDGE_COMPLEX))
        return 0;
    }
  if (ret->succ->dest != EXIT_BLOCK_PTR)
    return 0;

  for (e = join->pred; e; e = e->pred_next)
    {
      if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
          || e->src->index >= join->index)
        return 0;
      if (e->flags & EDGE_FALLTHRU)
        {
          if (e->src->index != join->index - 1 || last_fall)
            return 0;
          last_fall = 1;
        }
      else
        ++guards;
      if (e->src->index < first)
        first = e->src->index;
    }
  if (!last_fall || !guards)
    return 0;

  /* A single guard around a contiguous arm is also a terminal fan-in.
     For a skip-format comparison, either direction needs a branch
     over the arm or the epilogue.  Moving the epilogue first adds a
     compensation jump on the arm's path.  Keep the original layout
     even when the arm contains calls; the CFG below proves that it
     has no other entry and rejoins the same return.  */
  if (guards == 1
      && (join != ret || recog_memoized (bb->end) < 0
          || get_attr_skip (bb->end) != SKIP_YES))
    return 0;

  /* The other exit must be part of the same isolated region. */
  if (ret != join)
    for (e = ret->pred; e; e = e->pred_next)
      if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
          || (e->src != join
              && (e->src->index < first || e->src->index >= join->index
                  || (e->flags & EDGE_FALLTHRU))))
        return 0;

  for (i = first; i < join->index; ++i)
    {
      cur = BASIC_BLOCK (i);
      if (cur->loop_depth || (i > bb->index && RBI (cur)->visited))
        return 0;
      if (i != first)
        {
          incoming = cur->pred;
          if (!incoming || incoming->pred_next
              || incoming->src != BASIC_BLOCK (i - 1)
              || !(incoming->flags & EDGE_FALLTHRU)
              || (incoming->flags & EDGE_COMPLEX))
            return 0;
        }
      fall = taken = NULL;
      for (e = cur->succ; e; e = e->succ_next)
        {
          if (e->flags & EDGE_COMPLEX) return 0;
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
      if (!fall || fall->dest != BASIC_BLOCK (i + 1))
        return 0;
      if (taken
          && (!any_condjump_p (cur->end) || !onlyjump_p (cur->end)
              || (taken->dest != join && taken->dest != ret)))
        return 0;
      if (!taken && i != join->index - 1)
        return 0;
    }
  return 1;
}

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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Preserve the compact forward checks of a shared constant result
   which jumps to a common epilogue.  Require a uniform chain of
   guessed failure edges, ending in the adjacent result block. */
/* Use the ordinary conditional-edge recognizer for layout policy. */
static rtx pdp10_layout_comparison (basic_block, edge *, edge *);

/* A pair of adjacent guards before a loop shares its failure result
   with the loop exits.  Prefer the contiguous success path to the
   guessed failure edge, which would interrupt both guards. */
static int
pdp10_preloop_error_chain (basic_block bb, basic_block join,
                           basic_block ret)
{
  basic_block first = NULL, second, setup;
  edge e, f, t, f2, t2;
  rtx c, c2;
  int guards = 0, exits = 0, fall_exit = 0;
  if (bb->loop_depth || ret->index != n_basic_blocks - 1
      || RBI (ret)->visited) return 0;
  for (e = join->pred; e; e = e->pred_next)
    {
      if (e->flags & EDGE_COMPLEX || e->src == ENTRY_BLOCK_PTR
          || e->src->index >= join->index) return 0;
      if (!e->src->loop_depth)
        {
          if (e->flags & EDGE_FALLTHRU
              || e->probability <= REG_BR_PROB_BASE / 2) return 0;
          if (!first || e->src->index < first->index) first = e->src;
          ++guards;
        }
      else
        {
          if (e->probability >= REG_BR_PROB_BASE / 2) return 0;
          ++exits;
          if (e->flags & EDGE_FALLTHRU) ++fall_exit;
        }
    }
  if (guards != 2 || exits < 2 || fall_exit != 1 || !first
      || first->index + 3 >= join->index) return 0;
  second = BASIC_BLOCK (first->index + 1);
  setup = BASIC_BLOCK (first->index + 2);
  if (bb != first && bb != second) return 0;
  c = pdp10_layout_comparison (first, &f, &t);
  c2 = pdp10_layout_comparison (second, &f2, &t2);
  if (!c || !c2 || GET_CODE (c) != NE || GET_CODE (c2) != NE
      || GET_CODE (XEXP (c, 1)) != CONST_INT
      || GET_CODE (XEXP (c2, 1)) != CONST_INT
      || t->dest != join || t2->dest != join
      || f->dest != second || f2->dest != setup
      || second->pred != f || f->pred_next
      || setup->pred != f2 || f2->pred_next
      || !setup->succ || setup->succ->succ_next
      || !(setup->succ->flags & EDGE_FALLTHRU)
      || (setup->succ->flags & EDGE_COMPLEX)
      || setup->succ->dest->loop_depth <= setup->loop_depth
      || (RBI (f->dest)->visited && bb == first)
      || RBI (f2->dest)->visited) return 0;
  return 1;
}

static int
pdp10_forward_error_chain (basic_block bb, basic_block join)
{
  basic_block cur, ret;
  edge e, fall, taken;
  rtx p, set;
  int first = bb->index, preds = 0, real = 0, probability = -1;
  int shared = 0, complement = 0;
  edge incoming;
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
            || !REG_P (SET_DEST (set)))
          return 0;
        if (GET_CODE (SET_SRC (set)) == NOT
            && GET_MODE (SET_DEST (set)) == SImode
            && rtx_equal_p (SET_DEST (set), XEXP (SET_SRC (set), 0)))
          complement = 1;
        else if (GET_CODE (SET_SRC (set)) != CONST_INT
                 || INTVAL (SET_SRC (set)) <= 0)
          return 0;
      }
  if (real != 1)
    return 0;
  if (pdp10_preloop_error_chain (bb, join, ret))
    return 1;
  /* A complemented result can share a bare return without executing
     a compensation jump on the normal path.  Restrict this admission
     to a leaf-style final return and exactly two guard predecessors. */
  if (complement)
    {
      if (ret->index != n_basic_blocks - 1
          || GET_CODE (PATTERN (ret->end)) != RETURN
          || !join->pred || !join->pred->pred_next
          || join->pred->pred_next->pred_next)
        return 0;
      for (p = ret->head; p != ret->end; p = NEXT_INSN (p))
        if (INSN_P (p) && GET_CODE (PATTERN (p)) != USE)
          return 0;
      for (e = ret->pred; e; e = e->pred_next)
        if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
            || (e->src != join
                && (e->src->index != ret->index - 1
                    || !(e->flags & EDGE_FALLTHRU)
                    || !e->src->succ || e->src->succ->succ_next)))
          return 0;
    }
  /* Keep successive normal check chains ahead of their common
     epilogue when the first chain follows a loop.  Require an exact
     one-word result and an ordinary forward edge to the epilogue. */
  if (!RBI (ret)->visited && ret->index == n_basic_blocks - 1)
    {
      int i;
      for (i = 1; i < join->index; ++i)
        {
          basic_block start = BASIC_BLOCK (i);
          incoming = start->pred;
          if (incoming && !incoming->pred_next
              && incoming->src != ENTRY_BLOCK_PTR
              && incoming->src->index == i - 1
              && incoming->src->loop_depth > start->loop_depth
              && (incoming->flags & EDGE_FALLTHRU)
              && !(incoming->flags & EDGE_COMPLEX))
            {
              basic_block f = BASIC_BLOCK (i + 2);
              if (i + 2 <= join->index && f->succ
                  && !f->succ->succ_next && f->succ->dest == ret
                  && simplejump_p (f->end) && f->pred
                  && f->pred->pred_next && !f->pred->pred_next->pred_next)
                shared = 1;
            }
        }
    }
  /* A direct conditional exit to the epilogue may benefit from
     placing the return early.  Preserve that existing layout.  Only
     defer a return with unconditional error-result predecessors
     and the adjacent normal-success predecessor. */
  if (shared)
    for (e = ret->pred; e; e = e->pred_next)
      {
        if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
            || !e->src->succ || e->src->succ->succ_next
            || ((e->flags & EDGE_FALLTHRU)
                ? e->src->index != ret->index - 1
                : !simplejump_p (e->src->end)))
          { shared = 0; break; }
      }
  for (e = join->pred; e; e = e->pred_next)
    {
      if ((e->flags & EDGE_COMPLEX) || e->src == ENTRY_BLOCK_PTR
          || e->src->index >= join->index)
        return 0;
      if (probability < 0) probability = e->probability;
      else if (e->probability != probability
               && ((!RBI (ret)->visited && !shared)
                   || e->probability < REG_BR_PROB_BASE / 2
                   || probability < REG_BR_PROB_BASE / 2))
        return 0;
      if (e->src->index < first) first = e->src->index;
      ++preds;
    }
  /* Two checks are sufficient when the shared return has already
     been placed.  Do not displace an unplaced epilogue merely to
     shorten this small chain. */
  if (preds < 2 || (preds == 2 && !RBI (ret)->visited && !shared && !complement)
      || join->index - first != preds)
    return 0;
  /* Before the common return is placed, preserve the existing
     restriction on intermediate calls.  Afterwards the return cannot
     be displaced; normal adjacent checks may include returning calls.
     Distinct guessed probabilities must still favour the same edge. */
  if (!RBI (ret)->visited && !shared)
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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* A returning diagnostic arm consists of constant setup, exactly
   one memory store and one final call.  No instruction is moved
   through the call; this describes the control-flow layout only. */
static int
pdp10_error_call_block (basic_block arm)
{
  rtx p, set;
  int stores = 0, calls = 0;
  for (p = arm->head; ; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN)
        {
          if (++calls != 1 || p != arm->end) return 0;
        }
      else if (INSN_P (p))
        {
          if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
              || GET_CODE (PATTERN (p)) != SET) return 0;
          set = PATTERN (p);
          if (GET_CODE (SET_DEST (set)) == MEM)
            {
              if (++stores != 1) return 0;
            }
          else if (!REG_P (SET_DEST (set))
                   || GET_CODE (SET_SRC (set)) != CONST_INT) return 0;
        }
      if (p == arm->end) break;
    }
  return calls == 1 && stores == 1;
}

/* Preserve a compact sequence of checks sharing a forward failure
   call.  The call may return: its fallthrough must be the same normal
   continuation as the last successful check.  Prefer this structural
   saving to guessed hot-edge placement, never measured probabilities. */
static int
pdp10_error_call_chain (basic_block bb, basic_block join)
{
  basic_block cur, after;
  edge e, fall, taken;
  rtx p;
  int count = 0;
  /* The final two checks also need to stay adjacent when the
     common continuation is a terminal return. */
  if (join == EXIT_BLOCK_PTR || join->index < bb->index + 2
      || RBI (join)->visited || !join->succ || join->succ->succ_next
      || (join->succ->flags & EDGE_COMPLEX)
      || !(join->succ->flags & EDGE_FALLTHRU)) return 0;
  after = join->succ->dest;
  if (after == EXIT_BLOCK_PTR || after->index != join->index + 1
      || RBI (after)->visited || GET_CODE (join->end) != CALL_INSN)
    return 0;
  if (!pdp10_error_call_block (join)) return 0;
  for (cur = bb; cur->index < join->index; cur = fall->dest)
    {
      if (!any_condjump_p (cur->end) || !onlyjump_p (cur->end)) return 0;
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
          || RBI (fall->dest)->visited) return 0;
      ++count;
      if (fall->dest == join)
        return taken->dest == after
          && (count >= 3
              || (count == 2 && returnjump_p (after->end)
                  && after->succ && !after->succ->succ_next
                  && after->succ->dest == EXIT_BLOCK_PTR));
      if (taken->dest != join) return 0;
      for (p = fall->dest->head; p != fall->dest->end; p = NEXT_INSN (p))
        if (GET_CODE (p) == CALL_INSN) return 0;
    }
  return 0;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* A conditional may skip a single-entry arm and rejoin immediately
   after it.  Both edges to the join must remain local, so selecting
   the original fallthrough cannot disrupt another incoming chain. */
static int
pdp10_rejoining_diamond (basic_block bb, edge fall, edge taken)
{
  basic_block arm = fall->dest, join = taken->dest;
  edge e, exit;
  int preds = 0;

  if (arm == EXIT_BLOCK_PTR || join == EXIT_BLOCK_PTR
      || arm->index != bb->index + 1 || join->index != arm->index + 1
      || RBI (arm)->visited || RBI (join)->visited
      || bb->loop_depth != arm->loop_depth
      || bb->loop_depth != join->loop_depth
      || (fall->flags & EDGE_COMPLEX) || (taken->flags & EDGE_COMPLEX)
      || arm->pred != fall || fall->pred_next
      || !(exit = arm->succ) || exit->succ_next || exit->dest != join
      || !(exit->flags & EDGE_FALLTHRU) || (exit->flags & EDGE_COMPLEX))
    return 0;
  for (e = join->pred; e; e = e->pred_next)
    {
      if (e != exit && e != taken) return 0;
      ++preds;
    }
  return preds == 2;
}

/* A skip-format comparison can jump over one machine word directly.
   Moving that one-word arm after its join changes the comparison to
   skip over a JRST and adds a compensation JRST on the arm's return.
   With the original layout neither is needed, regardless of which
   outcome is more frequent.  Use the recognized length and skip
   attributes, not the number of source statements or RTL sets. */
static int
pdp10_single_skip_diamond (basic_block bb, edge fall, edge taken)
{
  basic_block arm = fall->dest;
  rtx p, real = NULL_RTX;

  if (!onlyjump_p (bb->end) || recog_memoized (bb->end) < 0
      || get_attr_skip (bb->end) != SKIP_YES
      || insn_default_length (bb->end) != 2
      || !insn_variable_length_p (bb->end)
      || !pdp10_rejoining_diamond (bb, fall, taken))
    return 0;

  for (p = arm->head; ; p = NEXT_INSN (p))
    {
      if (INSN_P (p))
        {
          if (real || (GET_CODE (p) != INSN && GET_CODE (p) != CALL_INSN)
              || RTX_FRAME_RELATED_P (p) || recog_memoized (p) < 0
              || insn_default_length (p) != 1
              || get_attr_skip (p) != SKIP_NO)
            return 0;
          if (GET_CODE (p) == CALL_INSN
              && (SIBLING_CALL_P (p) || find_reg_note (p, REG_NORETURN, 0)))
            return 0;
          real = p;
        }
      else if (GET_CODE (p) != NOTE && GET_CODE (p) != CODE_LABEL)
        return 0;
      if (p == arm->end) break;
    }
  return real != NULL_RTX;
}

/* Keep a two-instruction floor-division correction contiguous.
   A register/zero conditional jump is one word in either direction.
   The original diamond needs only that jump; placing the join first
   adds a compensation JRST on the correction path.  Match destructive
   immediate updates of the quotient and the tested remainder, not
   an arbitrary two-instruction arm.  Measured profiles are excluded
   by the caller.  */
static int
pdp10_floor_correction_diamond (basic_block bb, edge fall, edge taken)
{
  rtx set, cond, rem, quotient = NULL_RTX, p, dest, src, amount;
  int count = 0;
  basic_block arm = fall->dest;

  if (!onlyjump_p (bb->end) || !(set = pc_set (bb->end))
      || GET_CODE (SET_SRC (set)) != IF_THEN_ELSE
      || !pdp10_rejoining_diamond (bb, fall, taken))
    return 0;
  cond = XEXP (SET_SRC (set), 0);
  if (GET_CODE (cond) != GE || !REG_P (rem = XEXP (cond, 0))
      || GET_MODE (rem) != SImode || XEXP (cond, 1) != const0_rtx
      || recog_memoized (bb->end) < 0
      || get_attr_skip (bb->end) != SKIP_NO)
    return 0;
  for (p = arm->head; ; p = NEXT_INSN (p))
    {
      if (INSN_P (p))
        {
          if (++count > 2 || GET_CODE (p) != INSN
              || RTX_FRAME_RELATED_P (p) || !(set = single_set (p))
              || !REG_P (dest = SET_DEST (set)) || GET_MODE (dest) != SImode
              || GET_CODE (src = SET_SRC (set)) != PLUS
              || !rtx_equal_p (dest, XEXP (src, 0))
              || GET_CODE (amount = XEXP (src, 1)) != CONST_INT
              || recog_memoized (p) < 0 || get_attr_skip (p) != SKIP_NO)
            return 0;
          if (count == 1)
            {
              if (INTVAL (amount) != -1 || rtx_equal_p (dest, rem))
                return 0;
              quotient = dest;
            }
          else if (!quotient || !rtx_equal_p (dest, rem)
                   || INTVAL (amount) <= 1 || INTVAL (amount) > 0777777)
            return 0;
        }
      else if (GET_CODE (p) != NOTE && GET_CODE (p) != CODE_LABEL)
        return 0;
      if (p == arm->end) break;
    }
  return count == 2;
}

/* Keep a contiguous conditional diagnostic call and its rejoining
   continuation.  Moving the call out of line creates a compensation
   JRST, while the PDP-6 has no instruction cache locality benefit.
   A direct one-word conditional jump costs the same for either
   outcome; a compare-and-skip plus JRST does not.  Preserve only
   the direct form, a single-entry arm and its two-edge join, and
   never override a measured branch profile. */
static int
pdp10_error_call_diamond (basic_block bb, edge fall, edge taken)
{
  rtx set, cond, reg;
  enum machine_mode mode;
  /* The default length of a conditional is the maximum over its
     alternatives, even when reload chose a one-word register jump.
     Use the actual skip attribute and require a register/zero test. */
  if (!onlyjump_p (bb->end) || !(set = pc_set (bb->end))
      || GET_CODE (SET_SRC (set)) != IF_THEN_ELSE)
    return 0;
  cond = XEXP (SET_SRC (set), 0);
  if (GET_RTX_CLASS (GET_CODE (cond)) != '<'
      || !REG_P (reg = XEXP (cond, 0)))
    return 0;
  mode = GET_MODE (reg);
  if ((mode != SImode && mode != SFmode && mode != DFmode)
      || !rtx_equal_p (XEXP (cond, 1), CONST0_RTX (mode))
      || recog_memoized (bb->end) < 0
      || get_attr_skip (bb->end) != SKIP_NO
      || !pdp10_rejoining_diamond (bb, fall, taken))
    return 0;
  return pdp10_error_call_block (fall->dest);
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
#ifdef TARGET_SIZE_TERMINAL_CHAIN
      if (taken && e_taken && e_fall
          && TARGET_166 && !TARGET_EXTENDED
          && optimize >= 2 && !optimize_size && !flag_branch_probabilities
          && (pdp10_short_skip_chain (bb, e_taken->dest)
              || pdp10_shared_terminal_checks (bb, e_taken->dest)
              || pdp10_contiguous_terminal_fanin (bb, e_taken->dest)
              || pdp10_terminal_result_chain (bb, e_taken->dest)
              || pdp10_forward_error_chain (bb, e_taken->dest)
              || pdp10_error_call_chain (bb, e_taken->dest)
              || pdp10_single_skip_diamond (bb, e_fall, e_taken)
              || pdp10_floor_correction_diamond (bb, e_fall, e_taken)
              || pdp10_error_call_diamond (bb, e_fall, e_taken)))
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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Identify an ordinary two-edge conditional block and its comparison. */
static rtx
pdp10_layout_comparison (basic_block bb, edge *fall, edge *taken)
{
  edge e;
  rtx set, cond;
  *fall = *taken = NULL;
  if (!any_condjump_p (bb->end) || !onlyjump_p (bb->end)
      || !(set = pc_set (bb->end))
      || GET_CODE (SET_SRC (set)) != IF_THEN_ELSE)
    return NULL_RTX;
  cond = XEXP (SET_SRC (set), 0);
  if ((GET_CODE (cond) != EQ && GET_CODE (cond) != NE)
      || !REG_P (XEXP (cond, 0))
      || GET_MODE (XEXP (cond, 0)) != SImode)
    return NULL_RTX;
  for (e = bb->succ; e; e = e->succ_next)
    {
      if (e->flags & EDGE_COMPLEX) return NULL_RTX;
      if (e->flags & EDGE_FALLTHRU)
        { if (*fall) return NULL_RTX; *fall = e; }
      else
        { if (*taken) return NULL_RTX; *taken = e; }
    }
  return *fall && *taken ? cond : NULL_RTX;
}

/* A balanced diamond checks one value against either of two constants.
   The original order has a single jump on the first successful arm.
   Greedy layout must not move the common failure result into the
   diamond and add a jump on the other successful arm as well. */
static int
pdp10_layout_compare_diamond (basic_block bb, basic_block failure)
{
  edge f, t, f1, t1, f2, t2;
  basic_block a, b, j, join;
  rtx c, c1, c2, p;
  c = pdp10_layout_comparison (bb, &f, &t);
  if (!c || f->probability != t->probability) return 0;
  a = f->dest; b = t->dest;
  if (a == EXIT_BLOCK_PTR || b == EXIT_BLOCK_PTR
      || a->index != bb->index + 1 || b->index != a->index + 2)
    return 0;
  c1 = pdp10_layout_comparison (a, &f1, &t1);
  c2 = pdp10_layout_comparison (b, &f2, &t2);
  if (!c1 || !c2 || GET_CODE (c1) != NE || GET_CODE (c2) != NE
      || t1->dest != failure || t2->dest != failure
      || t1->probability != t2->probability
      || !rtx_equal_p (XEXP (c1, 0), XEXP (c2, 0))
      || GET_CODE (XEXP (c1, 1)) != CONST_INT
      || GET_CODE (XEXP (c2, 1)) != CONST_INT
      || rtx_equal_p (XEXP (c1, 1), XEXP (c2, 1))) return 0;
  j = f1->dest; join = f2->dest;
  if (j == EXIT_BLOCK_PTR || join == EXIT_BLOCK_PTR
      || j->index != a->index + 1 || join->index != b->index + 1
      || !j->succ || j->succ->succ_next || j->succ->dest != join
      || (j->succ->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
      || !simplejump_p (j->end) || !onlyjump_p (j->end)) return 0;
  for (p = a->head; p != a->end; p = NEXT_INSN (p))
    if (INSN_P (p)) return 0;
  for (p = b->head; p != b->end; p = NEXT_INSN (p))
    if (INSN_P (p)) return 0;
  for (p = j->head; p != j->end; p = NEXT_INSN (p))
    if (INSN_P (p)) return 0;
  return 1;
}

/* Keep a short leaf check chain and its common return contiguous.
   Guessed early-return probabilities can put the error arm first,
   adding a jump to the useful arm or duplicating the return.  Only
   preserve the original order for the simple forward CFG shapes. */
static int
pdp10_preserve_leaf_return_layout (void)
{
  basic_block first, check, error, success, ret;
  edge f, t, f2, t2, e;
  rtx c, c2, p;
  int i, n = n_basic_blocks, words = 0;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2 || optimize_size
      || flag_branch_probabilities || (n != 3 && n != 5)) return 0;
  first = BASIC_BLOCK (0); ret = BASIC_BLOCK (n - 1);
  if (!returnjump_p (ret->end) || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR) return 0;
  for (i = 0; i < n; ++i)
    {
      basic_block bb = BASIC_BLOCK (i);
      for (e = bb->succ; e; e = e->succ_next)
        if ((e->flags & EDGE_COMPLEX)
            || (e->dest != EXIT_BLOCK_PTR && e->dest->index <= i)) return 0;
      for (p = bb->head; ; p = NEXT_INSN (p))
        {
          if (GET_CODE (p) == CALL_INSN) return 0;
          if (p == bb->end) break;
        }
    }
  c = pdp10_layout_comparison (first, &f, &t);
  if (!c || GET_CODE (c) != NE || t->probability <= f->probability
      || f->dest != BASIC_BLOCK (1)) return 0;
  if (n == 3)
    {
      success = f->dest;
      if (t->dest != ret) return 0;
    }
  else
    {
      check = f->dest; error = BASIC_BLOCK (2); success = BASIC_BLOCK (3);
      c2 = pdp10_layout_comparison (check, &f2, &t2);
      if (!c2 || GET_CODE (c2) != EQ || t->dest != error
          || f2->dest != error || t2->dest != success
          || t->probability != f2->probability
          || !error->succ || error->succ->succ_next || error->succ->dest != ret
          || !simplejump_p (error->end) || !onlyjump_p (error->end)) return 0;
      for (p = error->head; p != error->end; p = NEXT_INSN (p))
        if (INSN_P (p))
          {
            if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != SET
                || !REG_P (SET_DEST (PATTERN (p))) || RTX_FRAME_RELATED_P (p)
                || recog_memoized (p) < 0 || insn_default_length (p) != 1
                || ++words != 1) return 0;
          }
      if (words != 1) return 0;
    }
  if (!success->succ || success->succ->succ_next || success->succ->dest != ret
      || !(success->succ->flags & EDGE_FALLTHRU)) return 0;
  return 1;
}

/* Preserve a compact comparison-diamond layout ending in a one-word
   failure result and common return.  The original last check can skip
   that assignment directly.  Only override guessed probabilities;
   a measured layout remains authoritative. */
static int
pdp10_preserve_compare_layout (void)
{
  int i, n = n_basic_blocks, preds = 0, probability = -1;
  basic_block failure, ret, last;
  edge e, f, t;
  rtx p, set = NULL_RTX, cond;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2 || optimize_size
      || flag_branch_probabilities || n < 7) return 0;
  failure = BASIC_BLOCK (n - 2); ret = BASIC_BLOCK (n - 1);
  last = BASIC_BLOCK (n - 3);
  if (!returnjump_p (ret->end) || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR
      || !failure->succ || failure->succ->succ_next
      || failure->succ->dest != ret
      || !(failure->succ->flags & EDGE_FALLTHRU)
      || (failure->succ->flags & EDGE_COMPLEX)) return 0;
  for (p = failure->head; ; p = NEXT_INSN (p))
    {
      if (INSN_P (p))
        {
          if (set || GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != SET
              || RTX_FRAME_RELATED_P (p) || recog_memoized (p) < 0
              || insn_default_length (p) != 1) return 0;
          set = PATTERN (p);
        }
      if (p == failure->end) break;
    }
  if (!set || !REG_P (SET_DEST (set)) || SET_SRC (set) != const1_rtx)
    return 0;
  cond = pdp10_layout_comparison (last, &f, &t);
  if (!cond || GET_CODE (cond) != EQ || f->dest != failure
      || t->dest != ret || GET_CODE (XEXP (cond, 1)) != CONST_INT)
    return 0;
  for (e = failure->pred; e; e = e->pred_next)
    {
      if (e->src == ENTRY_BLOCK_PTR || e->src->index >= failure->index
          || !pdp10_layout_comparison (e->src, &f, &t)) return 0;
      if (probability < 0) probability = e->probability;
      else if (probability != e->probability) return 0;
      ++preds;
    }
  if (preds < 4) return 0;
  for (i = 0; i < n - 2; ++i)
    for (e = BASIC_BLOCK (i)->succ; e; e = e->succ_next)
      if (e->flags & EDGE_COMPLEX) return 0;
  for (i = 0; i < n - 6; ++i)
    if (pdp10_layout_compare_diamond (BASIC_BLOCK (i), failure)) return 1;
  return 0;
}
#endif

/* Reorder basic blocks.  The main entry point to this file.  */

#ifdef TARGET_SIZE_TERMINAL_CHAIN
static int pdp10_sink_shared_return_constant (void);
static void pdp10_size_halfword_copies (void);
#endif

void
reorder_basic_blocks ()
{
  if (n_basic_blocks <= 1)
    return;

  if ((* targetm.cannot_modify_jumps_p) ())
    return;

#ifdef TARGET_SIZE_TERMINAL_CHAIN
  /* Share the error result before laying out speed-oriented blocks. */
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2 && !optimize_size)
    {
      pdp10_size_halfword_copies ();
      pdp10_sink_shared_return_constant ();
    }
#endif
  cfg_layout_initialize ();

#ifdef TARGET_SIZE_TERMINAL_CHAIN
  if (pdp10_preserve_compare_layout ()
      || pdp10_preserve_leaf_return_layout ())
    {
      int i;
      for (i = 0; i < n_basic_blocks - 1; ++i)
        RBI (BASIC_BLOCK (i))->next = BASIC_BLOCK (i + 1);
      RBI (BASIC_BLOCK (n_basic_blocks - 1))->next = NULL;
    }
  else
#endif
    make_reorder_chain ();

  if (rtl_dump_file)
    dump_flow_info (rtl_dump_file);

  cfg_layout_finalize ();
}

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Share a constant return assignment that is needed only on a taken
   check edge.  The existing error block must perform exactly the same
   assignment and jump to the same epilogue.  Require a dead result AC
   on the other edge, using fresh post-reload liveness.  No instruction
   is moved across the comparison or a call. */
static int
pdp10_sink_shared_return_constant (void)
{
  basic_block ret = BASIC_BLOCK (n_basic_blocks - 1), join, bb;
  edge e, fall, taken;
  rtx p, set, common, dst;
  int i, changed = 0, live = 0;

  if (!returnjump_p (ret->end) || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR)
    return 0;

  for (i = 0; i < ret->index; ++i)
    {
      join = BASIC_BLOCK (i);
      if (!join->succ || join->succ->succ_next || join->succ->dest != ret
          || (join->succ->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
          || !simplejump_p (join->end) || !onlyjump_p (join->end))
        continue;
      common = NULL_RTX;
      for (p = join->head; p != join->end; p = NEXT_INSN (p))
        if (INSN_P (p))
          {
            if (common || GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
                || GET_CODE (PATTERN (p)) != SET
                || recog_memoized (p) < 0 || insn_default_length (p) != 1)
              { common = NULL_RTX; break; }
            common = PATTERN (p);
          }
      if (!common || !REG_P (SET_DEST (common))
          || GET_MODE (SET_DEST (common)) != SImode
          || GET_CODE (SET_SRC (common)) != CONST_INT)
        continue;
      dst = SET_DEST (common);
      if (REGNO (dst) >= FIRST_PSEUDO_REGISTER || fixed_regs[REGNO (dst)]
          || global_regs[REGNO (dst)])
        continue;
      for (e = ret->pred; e; )
        {
          edge next = e->pred_next;
          bb = e->src;
          taken = e;
          fall = NULL;
          if (bb == ENTRY_BLOCK_PTR || bb == join
              || (taken->flags & (EDGE_FALLTHRU | EDGE_COMPLEX))
              || taken->probability > REG_BR_PROB_BASE / 2
              || !any_condjump_p (bb->end) || !onlyjump_p (bb->end)
              || reg_overlap_mentioned_p (dst, PATTERN (bb->end)))
            goto next_edge;
          {
            edge f;
            for (f = bb->succ; f; f = f->succ_next)
              if (f != taken)
                {
                  if (fall || !(f->flags & EDGE_FALLTHRU)
                      || (f->flags & EDGE_COMPLEX))
                    goto next_edge;
                  fall = f;
                }
          }
          if (!fall || fall->dest == join || fall->dest == EXIT_BLOCK_PTR)
            goto next_edge;
          /* Limit the size fold to comparisons of two registers.  A
             zero comparison has the separate single-word JUMP family;
             retain its existing layout and placement policy. */
          {
            rtx branch = pc_set (bb->end);
            rtx cond;
            if (!branch || GET_CODE (SET_SRC (branch)) != IF_THEN_ELSE)
              goto next_edge;
            cond = XEXP (SET_SRC (branch), 0);
            if ((GET_CODE (cond) != EQ && GET_CODE (cond) != NE)
                || !REG_P (XEXP (cond, 0)) || !REG_P (XEXP (cond, 1)))
              goto next_edge;
          }
          p = PREV_INSN (bb->end);
          while (p && p != bb->head && GET_CODE (p) == NOTE)
            p = PREV_INSN (p);
          /* Reload and scheduling can place a comparison load between
             the redundant constant and its branch.  Look past one
             independent, ordinary scalar load at O2, without moving
             or changing that load.  Keep the existing Os rule intact. */
          if (!optimize_size && optimize >= 2 && p && p != bb->head
              && GET_CODE (p) == INSN && !RTX_FRAME_RELATED_P (p)
              && GET_CODE (PATTERN (p)) == SET
              && REG_P (SET_DEST (PATTERN (p)))
              && GET_CODE (SET_SRC (PATTERN (p))) == MEM
              && !side_effects_p (SET_SRC (PATTERN (p)))
              && !reg_overlap_mentioned_p (dst, PATTERN (p))
              && recog_memoized (p) >= 0 && insn_default_length (p) == 1)
            {
              p = PREV_INSN (p);
              while (p && p != bb->head && GET_CODE (p) == NOTE)
                p = PREV_INSN (p);
            }
          if (!p || p == bb->head || GET_CODE (p) != INSN
              || RTX_FRAME_RELATED_P (p) || GET_CODE (PATTERN (p)) != SET)
            goto next_edge;
          set = PATTERN (p);
          if (!rtx_equal_p (set, common))
            goto next_edge;
          if (!live)
            {
              update_life_info (NULL, UPDATE_LIFE_GLOBAL, 0);
              live = 1;
            }
          if (REGNO_REG_SET_P (fall->dest->global_live_at_start, REGNO (dst)))
            goto next_edge;
          if (redirect_edge_and_branch (taken, join))
            {
              delete_insn (p);
              changed = 1;
              if (rtl_dump_file)
                fprintf (rtl_dump_file, "Share return constant: %d -> %d\n",
                         bb->index, join->index);
            }
        next_edge:
          e = next;
        }
    }
  if (changed)
    update_life_info (NULL, UPDATE_LIFE_GLOBAL_RM_NOTES,
                      PROP_DEATH_NOTES | PROP_LOG_LINKS);
  return changed;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Put a shared one-word error result after the common return if it
   interrupts the success edge into a loop latch.  The latch then
   falls through instead of requiring a taken comparison branch.
   Use CFG layout to invert the comparison and preserve all edges. */
static int
pdp10_size_loop_error_layout (void)
{
  basic_block bb, error, latch, ret;
  edge f, t, e;
  rtx c, p, set;
  int i, j, n = n_basic_blocks, preds, words;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || flag_branch_probabilities || n < 6)
    return 0;
  ret = BASIC_BLOCK (n - 1);
  if (!returnjump_p (ret->end) || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR)
    return 0;
  for (i = 0; i < n; ++i)
    for (e = BASIC_BLOCK (i)->succ; e; e = e->succ_next)
      if (e->flags & EDGE_COMPLEX) return 0;
  for (i = 1; i < n - 3; ++i)
    {
      bb = BASIC_BLOCK (i);
      c = pdp10_layout_comparison (bb, &f, &t);
      if (!c || (GET_CODE (c) != EQ && GET_CODE (c) != NE)
          || !REG_P (XEXP (c, 0))
          || !((GET_CODE (XEXP (c, 1)) == CONST_INT
                && INTVAL (XEXP (c, 1)) != 0)
               || (REG_P (XEXP (c, 1))
                   && GET_MODE (XEXP (c, 1)) == SImode))
          || t->probability <= f->probability)
        continue;
      error = f->dest; latch = t->dest;
      if (error != BASIC_BLOCK (i + 1)
          || latch != BASIC_BLOCK (i + 2)
          || !error->succ || error->succ->succ_next
          || error->succ->dest != ret
          || !simplejump_p (error->end) || !onlyjump_p (error->end)
          || !latch->pred || latch->pred->pred_next
          || latch->pred->src != bb
          || !any_condjump_p (latch->end))
        continue;
      /* The success block is the loop latch, with a back edge and
         ordinary fallthrough.  It must not be a second error arm. */
      preds = 0;
      for (e = latch->succ; e; e = e->succ_next)
        if (e->dest != EXIT_BLOCK_PTR
            && e->dest->index < i && !(e->flags & EDGE_FALLTHRU))
          ++preds;
      if (preds != 1) continue;
      words = 0;
      for (p = error->head; p != error->end; p = NEXT_INSN (p))
        if (INSN_P (p))
          {
            if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
                || GET_CODE (PATTERN (p)) != SET
                || recog_memoized (p) < 0 || insn_default_length (p) != 1)
              { words = -1; break; }
            set = PATTERN (p);
            if (!REG_P (SET_DEST (set))
                || GET_CODE (SET_SRC (set)) != CONST_INT)
              { words = -1; break; }
            ++words;
          }
      if (words != 1) continue;
      preds = 0;
      for (e = error->pred; e; e = e->pred_next)
        {
          if (e->src == ENTRY_BLOCK_PTR
              || (e->src->index > i
                  && (!REG_P (XEXP (c, 1))
                      || (e->flags & EDGE_FALLTHRU)
                      || !any_condjump_p (e->src->end)
                      || !onlyjump_p (e->src->end)))
              || e->probability >= REG_BR_PROB_BASE / 2)
            { preds = -1; break; }
          ++preds;
        }
      if (preds < 3) continue;
      cfg_layout_initialize ();
      for (j = 0; j < n - 1; ++j)
        RBI (BASIC_BLOCK (j))->next = BASIC_BLOCK (j + 1);
      RBI (bb)->next = latch;
      RBI (ret)->next = error;
      RBI (error)->next = NULL;
      if (rtl_dump_file)
        fprintf (rtl_dump_file, "Size loop error layout: %d\n", i);
      cfg_layout_finalize ();
      return 1;
    }
  return 0;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Keep a sequence of checks contiguous when its last comparison
   jumps over the shared one-word failure result.  The error arm
   already jumps to the common epilogue, so placing it after that
   epilogue changes no memory access and adds no CFG edge. */
static int
pdp10_size_forward_return_layout (void)
{
  basic_block bb, error, success, ret, tail, prev;
  edge f, t, e, f1, t1;
  rtx c, p, set;
  int i, n = n_basic_blocks, preds, words, complement, changed = 0;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || flag_branch_probabilities || n < 6)
    return 0;
  ret = BASIC_BLOCK (n - 1);
  if (!returnjump_p (ret->end) || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR)
    return 0;
  for (i = 0; i < n; ++i)
    for (e = BASIC_BLOCK (i)->succ; e; e = e->succ_next)
      if (e->flags & EDGE_COMPLEX) return 0;
  for (i = 1; i < n - 2; ++i)
    {
      bb = BASIC_BLOCK (i);
      c = pdp10_layout_comparison (bb, &f, &t);
      if (!c || GET_CODE (c) != EQ
          || GET_CODE (XEXP (c, 1)) != CONST_INT
          || INTVAL (XEXP (c, 1)) == 0)
        continue;
      error = f->dest; success = t->dest;
      if (error != BASIC_BLOCK (i + 1)
          || success != BASIC_BLOCK (i + 2)
          || !error->succ || error->succ->succ_next
          || error->succ->dest != ret
          || !simplejump_p (error->end) || !onlyjump_p (error->end)
          || !success->pred || success->pred->pred_next
          || success->pred->src != bb)
        continue;
      words = 0; complement = 0;
      for (p = error->head; p != error->end; p = NEXT_INSN (p))
        if (INSN_P (p))
          {
            if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
                || GET_CODE (PATTERN (p)) != SET
                || recog_memoized (p) < 0 || insn_default_length (p) != 1)
              { words = -1; break; }
            set = PATTERN (p);
            if (!REG_P (SET_DEST (set)))
              { words = -1; break; }
            if (GET_CODE (SET_SRC (set)) == NOT
                && GET_MODE (SET_DEST (set)) == SImode
                && rtx_equal_p (SET_DEST (set), XEXP (SET_SRC (set), 0)))
              complement = 1;
            else if (GET_CODE (SET_SRC (set)) != CONST_INT)
              { words = -1; break; }
            ++words;
          }
      if (words != 1) continue;
      preds = 0;
      for (e = error->pred; e; e = e->pred_next)
        {
          if (e == f) { ++preds; continue; }
          if (e->src == ENTRY_BLOCK_PTR || e->src->index >= i
              || !pdp10_layout_comparison (e->src, &f1, &t1)
              || t1 != e)
            { preds = -1; break; }
          ++preds;
        }
      if (complement)
        {
          /* Two adjacent guards sharing an in-place complemented
             word result and a bare return.  The success path can
             fall through without an extra branch or saved AC. */
          basic_block first = BASIC_BLOCK (i - 1);
          rtx c1 = pdp10_layout_comparison (first, &f1, &t1);
          if (preds != 2 || !c1 || GET_CODE (c1) != NE
              || GET_CODE (XEXP (c1, 1)) != CONST_INT
              || f1->dest != bb || t1->dest != error
              || bb->pred != f1 || f1->pred_next
              || GET_CODE (PATTERN (ret->end)) != RETURN)
            continue;
          for (p = ret->head; p != ret->end; p = NEXT_INSN (p))
            if (INSN_P (p) && GET_CODE (PATTERN (p)) != USE) break;
          if (p != ret->end) continue;
        }
      else if (preds == 2)
        {
          /* Two adjacent checks immediately after a loop can share
             the same out-of-line return, without a jump between the
             last check and its successful continuation.  Require a
             unique fallthrough from the loop latch to the first check. */
          basic_block first = BASIC_BLOCK (i - 1), latch;
          edge in = first->pred;
          if (i < 2 || !in || in->pred_next
              || in->src != BASIC_BLOCK (i - 2)
              || !(in->flags & EDGE_FALLTHRU)
              || !bb->pred || bb->pred->pred_next
              || bb->pred->src != first
              || !pdp10_layout_comparison (first, &f1, &t1)
              || f1->dest != bb || t1->dest != error)
            continue;
          latch = in->src;
          if (!any_condjump_p (latch->end)) continue;
          for (e = latch->succ; e; e = e->succ_next)
            if (!(e->flags & EDGE_FALLTHRU)
                && e->dest != EXIT_BLOCK_PTR
                && e->dest->index < latch->index)
              break;
          if (!e) continue;
        }
      else if (preds < 3) continue;
      if (!changed)
        {
          cfg_layout_initialize ();
          for (words = 0; words < n - 1; ++words)
            RBI (BASIC_BLOCK (words))->next = BASIC_BLOCK (words + 1);
          RBI (ret)->next = NULL;
          tail = ret;
        }
      RBI (bb)->next = success;
      RBI (tail)->next = error;
      RBI (error)->next = NULL;
      tail = error;
      changed = 1;
      if (rtl_dump_file)
        fprintf (rtl_dump_file, "Size forward return layout: %d\n", i);
    }
  if (changed) cfg_layout_finalize ();
  return changed;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* A one-word halfword immediate need not be held in a separate AC
   when a short conditional region only copies it into other ACs.
   Substitute the constant in both copies and remove its definition.
   Use the existing postreload CFG liveness and recognizer. */
static void
pdp10_size_halfword_copies (void)
{
  basic_block bb, arm, join;
  edge f, t, e;
  rtx p, q, set, reg, value, note, copies[2], sets[2];
  int i, part, count, ok, k, live = 0;
  if (!TARGET_166 || TARGET_EXTENDED || (!optimize_size && optimize < 2))
    return;
  for (i = 0; i < n_basic_blocks - 2; ++i)
    {
      bb = BASIC_BLOCK (i);
      if (!any_condjump_p (bb->end) || !onlyjump_p (bb->end))
        continue;
      f = t = NULL;
      for (e = bb->succ; e; e = e->succ_next)
        {
          if (e->flags & EDGE_COMPLEX) break;
          if (e->flags & EDGE_FALLTHRU)
            { if (f) break; f = e; }
          else
            { if (t) break; t = e; }
        }
      if (e || !f || !t) continue;
      arm = f->dest; join = t->dest;
      if (arm != BASIC_BLOCK (i + 1) || join != BASIC_BLOCK (i + 2)
          || !arm->pred || arm->pred != f || arm->pred->pred_next
          || !(e = arm->succ) || e->succ_next || e->dest != join
          || !(e->flags & EDGE_FALLTHRU) || (e->flags & EDGE_COMPLEX))
        continue;
      for (p = bb->head; p != bb->end; p = NEXT_INSN (p))
        {
          if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
              || GET_CODE (PATTERN (p)) != SET)
            continue;
          set = PATTERN (p); reg = SET_DEST (set); value = SET_SRC (set);
          if (!REG_P (reg) || GET_MODE (reg) != SImode
              || REGNO (reg) >= FIRST_PSEUDO_REGISTER
              || fixed_regs[REGNO (reg)] || global_regs[REGNO (reg)]
              || GET_CODE (value) != CONST_INT || INTVAL (value) == 0
              || !CONST_OK_FOR_LETTER_P (INTVAL (value), 'L')
              || recog_memoized (p) < 0 || insn_default_length (p) != 1)
            continue;
          for (note = REG_NOTES (p); note; note = XEXP (note, 1))
            if ((REG_NOTE_KIND (note) != REG_EQUAL
                 && REG_NOTE_KIND (note) != REG_EQUIV)
                || !rtx_equal_p (XEXP (note, 0), value))
              break;
          if (note) continue;
          if (!live)
            {
              update_life_info (NULL, UPDATE_LIFE_GLOBAL, 0);
              live = 1;
            }
          if (REGNO_REG_SET_P (join->global_live_at_start, REGNO (reg)))
            continue;
          count = 0; ok = 1;
          for (part = 0; part < 2 && ok; ++part)
            {
              rtx end = part ? arm->end : bb->end;
              for (q = part ? arm->head : NEXT_INSN (p); q; q = NEXT_INSN (q))
                {
                  if (INSN_P (q))
                    {
                      if (GET_CODE (q) == CALL_INSN
                          || RTX_FRAME_RELATED_P (q))
                        { ok = 0; break; }
                      if (reg_overlap_mentioned_p (reg, PATTERN (q)))
                        {
                          if (count == 2 || GET_CODE (q) != INSN
                              || GET_CODE (PATTERN (q)) != SET)
                            { ok = 0; break; }
                          set = PATTERN (q);
                          if (!rtx_equal_p (SET_SRC (set), reg)
                              || !REG_P (SET_DEST (set))
                              || GET_MODE (SET_DEST (set)) != SImode
                              || reg_overlap_mentioned_p (reg, SET_DEST (set))
                              || recog_memoized (q) < 0
                              || insn_default_length (q) != 1)
                            { ok = 0; break; }
                          copies[count] = q; sets[count++] = set;
                        }
                      for (note = REG_NOTES (q); note; note = XEXP (note, 1))
                        if (reg_overlap_mentioned_p (reg, XEXP (note, 0))
                            && (REG_NOTE_KIND (note) != REG_DEAD
                                || count == 0 || copies[count-1] != q
                                || !rtx_equal_p (XEXP (note, 0), reg)))
                          { ok = 0; break; }
                      if (!ok) break;
                    }
                  if (q == end) break;
                }
              /* Exactly one copy on the common path and one in the
                 optional arm.  Neither path may leave the value live. */
              if (count != part + 1 || q != end) ok = 0;
            }
          if (!ok) continue;
          k = num_validated_changes ();
          if (!validate_change (copies[0], &SET_SRC (sets[0]), value, 1)
              || !validate_change (copies[1], &SET_SRC (sets[1]), value, 1))
            {
              cancel_changes (k);
              continue;
            }
          if (!apply_change_group ()) continue;
          if (rtl_dump_file)
            fprintf (rtl_dump_file, "Size halfword copies: %d\n", INSN_UID (p));
          delete_insn (p);
          /* Liveness is stale until the region has been updated. */
          update_life_info (NULL, UPDATE_LIFE_GLOBAL_RM_NOTES,
                            PROP_DEATH_NOTES | PROP_LOG_LINKS);
          break;
        }
    }
}
#endif

/* Rotate the terminal fallthrough/return chain immediately after an
   earlier unconditional jump to that chain.  All existing fallthrough
   edges remain adjacent: the chain's old predecessor has no fallthrough,
   the selected jump has none, and the explicit return has none.  Thus
   normal CFG cleanup can delete the selected jump without introducing
   compensation branches or inverting a conditional.  Use the established
   layout machinery for labels, notes, scopes and block indices.  */
static int
pdp10_size_terminal_chain (void)
{
  basic_block tail, ret, old_prev, from = NULL, bb;
  edge e;
  int i, n = n_basic_blocks;

  if (n < 4 || (*targetm.cannot_modify_jumps_p) ())
    return 0;
#ifdef TARGET_SIZE_TERMINAL_CHAIN
  {
    int shared;
    pdp10_size_halfword_copies ();
    shared = pdp10_sink_shared_return_constant ();
    if (pdp10_size_loop_error_layout () || shared)
      return 1;
  }
#endif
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

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Keep the frequent arm of a two-way loop check next to its latch.
   Move the less frequent comparison together with the shared failure
   result, retaining their fallthrough and explicit branch edges.
   The hot arm's otherwise empty jump block then reaches the latch
   without a jump.  No instruction is speculated or duplicated. */
static int
pdp10_size_loop_check_diamond (void)
{
  basic_block bb, hot, bridge, cold, error, latch, last, ret;
  edge f, t, hf, ht, cf, ct, e;
  rtx p, set;
  int i, j, words, n = n_basic_blocks;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || flag_branch_probabilities || n < 7
      || (*targetm.cannot_modify_jumps_p) ())
    return 0;
  last = BASIC_BLOCK (n - 1);
  for (j = 0; j < n; ++j)
    for (e = BASIC_BLOCK (j)->succ; e; e = e->succ_next)
      if ((e->flags & EDGE_COMPLEX)
          || (BASIC_BLOCK (j) == last && (e->flags & EDGE_FALLTHRU)))
        return 0;
  for (i = 0; i + 5 < n - 1; ++i)
    {
      bb = BASIC_BLOCK (i);
      if (!pdp10_layout_comparison (bb, &f, &t)
          || t->probability >= f->probability)
        continue;
      hot = f->dest; cold = t->dest;
      if (hot != BASIC_BLOCK (i + 1)
          || cold != BASIC_BLOCK (i + 3)
          || hot->pred != f || f->pred_next
          || cold->pred != t || t->pred_next
          || !pdp10_layout_comparison (hot, &hf, &ht)
          || ht->probability >= hf->probability
          || !pdp10_layout_comparison (cold, &cf, &ct)
          || cf->probability >= ct->probability)
        continue;
      bridge = hf->dest; error = ht->dest; latch = ct->dest;
      if (bridge != BASIC_BLOCK (i + 2)
          || error != BASIC_BLOCK (i + 4)
          || latch != BASIC_BLOCK (i + 5)
          || cf->dest != error || bridge->pred != hf || hf->pred_next
          || !bridge->succ || bridge->succ->succ_next
          || bridge->succ->dest != latch
          || !simplejump_p (bridge->end) || !onlyjump_p (bridge->end)
          || !error->pred || !error->pred->pred_next
          || error->pred->pred_next->pred_next
          || !error->succ || error->succ->succ_next
          || !simplejump_p (error->end) || !onlyjump_p (error->end))
        continue;
      ret = error->succ->dest;
      if (ret == EXIT_BLOCK_PTR || ret == ENTRY_BLOCK_PTR
          || !returnjump_p (ret->end) || !ret->succ
          || ret->succ->succ_next || ret->succ->dest != EXIT_BLOCK_PTR)
        continue;
      for (p = bridge->head; p != bridge->end; p = NEXT_INSN (p))
        if (INSN_P (p)) break;
      if (p != bridge->end) continue;
      for (p = cold->head; p != cold->end; p = NEXT_INSN (p))
        if (INSN_P (p)) break;
      if (p != cold->end) continue;
      words = 0;
      for (p = error->head; p != error->end; p = NEXT_INSN (p))
        if (INSN_P (p))
          {
            if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
                || GET_CODE (PATTERN (p)) != SET
                || recog_memoized (p) < 0 || insn_default_length (p) != 1)
              { words = -1; break; }
            set = PATTERN (p);
            if (!REG_P (SET_DEST (set))
                || GET_CODE (SET_SRC (set)) != CONST_INT)
              { words = -1; break; }
            ++words;
          }
      if (words != 1 || !any_condjump_p (latch->end)) continue;
      words = 0;
      for (e = latch->succ; e; e = e->succ_next)
        if (e->dest == bb && !(e->flags & EDGE_FALLTHRU)) ++words;
      if (words != 1) continue;
      cfg_layout_initialize ();
      for (j = 0; j < n - 1; ++j)
        RBI (BASIC_BLOCK (j))->next = BASIC_BLOCK (j + 1);
      RBI (bridge)->next = latch;
      RBI (last)->next = cold;
      RBI (error)->next = NULL;
      if (rtl_dump_file)
        fprintf (rtl_dump_file, "Size loop check diamond: %d\n", i);
      cfg_layout_finalize ();
      return 1;
    }
  return 0;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* Identify consecutive physical word stores of one packed pair arm.
   The arm is already expanded; no memory operation is rewritten. */
static rtx
pdp10_pair_arm_stores (basic_block bb, int count)
{
  rtx p, set, dst, addr, base = NULL_RTX;
  int words = 0;
  for (p = bb->head; ; p = NEXT_INSN (p))
    {
      if (INSN_P (p) && p != bb->end)
        {
          if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
              || !(set = single_set (p))) return NULL_RTX;
          dst = SET_DEST (set);
          if (GET_CODE (dst) == MEM)
            {
              if (GET_MODE (dst) != SImode || !REG_P (SET_SRC (set)))
                return NULL_RTX;
              addr = XEXP (dst, 0);
              if (!words)
                {
                  if (!REG_P (addr)) return NULL_RTX;
                  base = addr;
                }
              else if (GET_CODE (addr) != PLUS
                       || !rtx_equal_p (base, XEXP (addr, 0))
                       || XEXP (addr, 1) != GEN_INT (words))
                return NULL_RTX;
              ++words;
            }
          else if (!REG_P (dst)) return NULL_RTX;
        }
      if (p == bb->end) break;
    }
  /* The fallthrough arm's last insn is itself a store. */
  if (GET_CODE (bb->end) == INSN)
    {
      set = single_set (bb->end);
      if (!set || RTX_FRAME_RELATED_P (bb->end)
          || GET_CODE (SET_DEST (set)) != MEM
          || GET_MODE (SET_DEST (set)) != SImode
          || !REG_P (SET_SRC (set))) return NULL_RTX;
      addr = XEXP (SET_DEST (set), 0);
      if (GET_CODE (addr) != PLUS
          || !rtx_equal_p (base, XEXP (addr, 0))
          || XEXP (addr, 1) != GEN_INT (words)) return NULL_RTX;
      ++words;
    }
  return words == count ? base : NULL_RTX;
}

/* The canonical negative nine-bit shift count is zero for only one
   of four byte positions. Put the three-word store on the fallthrough
   path, relocating its two-word aligned alternative after the return.
   Restrict the rotation to the entry diamond and preserve all edges. */
static int
pdp10_size_pair_arm_layout (void)
{
  basic_block bb, hot, cold, join, ret;
  edge f, t, e;
  rtx c, p, set, x, selector, count, base, other;
  int i, copies = 0, n = n_basic_blocks;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || flag_branch_probabilities || n < 6
      || (*targetm.cannot_modify_jumps_p) ()) return 0;
  bb = BASIC_BLOCK (0); hot = BASIC_BLOCK (1); cold = BASIC_BLOCK (2);
  join = BASIC_BLOCK (3); ret = BASIC_BLOCK (n - 1);
  c = pdp10_layout_comparison (bb, &f, &t);
  if (!c || GET_CODE (c) != EQ || XEXP (c, 1) != const0_rtx
      || f->dest != hot || t->dest != cold
      || hot->pred != f || f->pred_next || cold->pred != t || t->pred_next
      || !hot->succ || hot->succ->succ_next || hot->succ->dest != join
      || !simplejump_p (hot->end) || !onlyjump_p (hot->end)
      || !cold->succ || cold->succ->succ_next || cold->succ->dest != join
      || !(cold->succ->flags & EDGE_FALLTHRU)
      || !returnjump_p (ret->end) || !ret->succ || ret->succ->succ_next
      || ret->succ->dest != EXIT_BLOCK_PTR) return 0;
  count = XEXP (c, 0);
  p = prev_nonnote_insn (bb->end);
  /* The volatile expansion may prepare two limb copies before the
     branch. They do not change the already computed count. */
  while (p && BLOCK_FOR_INSN (p) == bb && GET_CODE (p) == INSN
         && (set = single_set (p)) && REG_P (SET_DEST (set))
         && REG_P (SET_SRC (set)) && GET_MODE (SET_DEST (set)) == SImode
         && !reg_overlap_mentioned_p (count, SET_DEST (set))
         && !RTX_FRAME_RELATED_P (p) && copies++ < 2)
    p = prev_nonnote_insn (p);
  if (!p || BLOCK_FOR_INSN (p) != bb || GET_CODE (p) != INSN
      || !(set = single_set (p)) || !rtx_equal_p (SET_DEST (set), count))
    return 0;
  x = SET_SRC (set);
  if (GET_CODE (x) != MINUS || !rtx_equal_p (XEXP (x, 0), count)
      || !REG_P (XEXP (x, 1))) return 0;
  selector = XEXP (x, 1);
  p = prev_nonnote_insn (p);
  if (!p || BLOCK_FOR_INSN (p) != bb || GET_CODE (p) != INSN
      || !(set = single_set (p)) || !rtx_equal_p (SET_DEST (set), count))
    return 0;
  x = SET_SRC (set);
  if (GET_CODE (x) != ASHIFT || !rtx_equal_p (XEXP (x, 0), count)
      || XEXP (x, 1) != GEN_INT (3)) return 0;
  p = prev_nonnote_insn (p);
  if (!p || BLOCK_FOR_INSN (p) != bb || GET_CODE (p) != INSN
      || !(set = single_set (p)) || !rtx_equal_p (SET_DEST (set), count))
    return 0;
  x = SET_SRC (set);
  if (GET_CODE (x) != NEG || !rtx_equal_p (XEXP (x, 0), selector)) return 0;
  p = prev_nonnote_insn (p);
  if (!p || BLOCK_FOR_INSN (p) != bb || GET_CODE (p) != INSN
      || !(set = single_set (p)) || !rtx_equal_p (SET_DEST (set), selector))
    return 0;
  x = SET_SRC (set);
  if (GET_CODE (x) != AND || XEXP (x, 1) != GEN_INT (3)) return 0;
  base = pdp10_pair_arm_stores (hot, 3);
  other = pdp10_pair_arm_stores (cold, 2);
  if (!base || !other || !rtx_equal_p (base, other)) return 0;
  for (i = 0; i < n; ++i)
    for (e = BASIC_BLOCK (i)->succ; e; e = e->succ_next)
      if (e->flags & EDGE_COMPLEX) return 0;
  cfg_layout_initialize ();
  for (i = 0; i < n - 1; ++i)
    RBI (BASIC_BLOCK (i))->next = BASIC_BLOCK (i + 1);
  RBI (hot)->next = join;
  RBI (ret)->next = cold;
  RBI (cold)->next = NULL;
  if (rtl_dump_file)
    fprintf (rtl_dump_file, "Size packed pair arm layout\n");
  cfg_layout_finalize ();
  return 1;
}
#endif

#ifdef TARGET_SIZE_TERMINAL_CHAIN
/* A top-tested loop laid out with its body before its test needs an
   entry jump.  If its latch ends in a unit register increment, rotate
   the two contiguous regions: the entry jump disappears and the new
   latch jump combines with the increment as AOJA/SOJA.  Invert only a
   simple register/zero comparison, so the test stays one word.  */
static int
pdp10_size_loop_latch_layout (void)
{
  basic_block pre, head, body, latch, test;
  edge e, f, t;
  rtx p, set, src, cond;
  int i, j, h, k, n = n_basic_blocks;

  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || flag_no_peephole || flag_branch_probabilities
      || (*targetm.cannot_modify_jumps_p) ())
    return 0;
  for (i = 0; i < n; ++i)
    for (e = BASIC_BLOCK (i)->succ; e; e = e->succ_next)
      if (e->flags & EDGE_COMPLEX)
        return 0;

  for (i = 0; i < n - 3; ++i)
    {
      pre = BASIC_BLOCK (i);
      if (!simplejump_p (pre->end) || !onlyjump_p (pre->end)
          || !pre->succ || pre->succ->succ_next
          || pre->succ->dest == EXIT_BLOCK_PTR
          || (h = pre->succ->dest->index) <= i + 1 || h >= n - 1)
        continue;
      head = BASIC_BLOCK (h);
      body = BASIC_BLOCK (i + 1);
      latch = BASIC_BLOCK (h - 1);
      if (!latch->succ || latch->succ->succ_next
          || latch->succ->dest != head
          || !(latch->succ->flags & EDGE_FALLTHRU))
        continue;
      p = latch->end;
      if (GET_CODE (p) != INSN || RTX_FRAME_RELATED_P (p)
          || GET_CODE (PATTERN (p)) != SET)
        continue;
      set = PATTERN (p);
      src = SET_SRC (set);
      if (!REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != SImode
          || GET_CODE (src) != PLUS || GET_MODE (src) != SImode
          || !rtx_equal_p (SET_DEST (set), XEXP (src, 0))
          || GET_CODE (XEXP (src, 1)) != CONST_INT
          || (INTVAL (XEXP (src, 1)) != 1 && INTVAL (XEXP (src, 1)) != -1))
        continue;
      if (!head->pred || !head->pred->pred_next
          || head->pred->pred_next->pred_next
          || (head->pred->src != pre && head->pred->src != latch)
          || (head->pred->pred_next->src != pre
              && head->pred->pred_next->src != latch))
        continue;
      for (j = h; j < n - 1; ++j)
        {
          test = BASIC_BLOCK (j);
          cond = pdp10_layout_comparison (test, &f, &t);
          if (!cond || XEXP (cond, 1) != const0_rtx
              || f->dest != BASIC_BLOCK (j + 1) || t->dest != body
              || body->pred != t || t->pred_next)
            continue;
          /* Only the latch and test fallthroughs change.  The layout
             machinery removes the preheader jump, inverts the test
             and emits the compensating latch jump for the peephole.  */
          cfg_layout_initialize ();
          for (k = 0; k < n - 1; ++k)
            RBI (BASIC_BLOCK (k))->next = BASIC_BLOCK (k + 1);
          RBI (pre)->next = head;
          RBI (test)->next = body;
          RBI (latch)->next = BASIC_BLOCK (j + 1);
          if (rtl_dump_file)
            fprintf (rtl_dump_file, "Size loop latch layout: %d\n", h);
          cfg_layout_finalize ();
          return 1;
        }
    }
  return 0;
}
#endif

/* Prefer the established jump-eliminating terminal rotation.
   Only use the equal-size forward layout when it has no candidate. */
int
reorder_terminal_chain_for_size (void)
{
  int changed = pdp10_size_terminal_chain ();
#ifdef TARGET_SIZE_TERMINAL_CHAIN
  if (!changed && !(*targetm.cannot_modify_jumps_p) ())
    changed = pdp10_size_forward_return_layout ();
  if (pdp10_size_pair_arm_layout ())
    changed = 1;
  if (pdp10_size_loop_check_diamond ())
    changed = 1;
  if (pdp10_size_loop_latch_layout ())
    changed = 1;
#endif
  return changed;
}
