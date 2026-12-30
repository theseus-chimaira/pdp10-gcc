/* Global common subexpression elimination/Partial redundancy elimination
   and global constant/copy propagation for GNU compiler.
   Copyright (C) 1997, 1998, 1999, 2000, 2001, 2002
   Free Software Foundation, Inc.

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

/* TODO
   - reordering of memory allocation and freeing to be more space efficient
   - do rough calc of how many regs are needed in each block, and a rough
     calc of how many regs are available in each class and use that to
     throttle back the code in cases where RTX_COST is minimal.
   - a store to the same address as a load does not kill the load if the
     source of the store is also the destination of the load.  Handling this
     allows more load motion, particularly out of loops.
   - ability to realloc sbitmap vectors would allow one initial computation
     of reg_set_in_block with only subsequent additions, rather than
     recomputing it for each pass

*/

/* References searched while implementing this.

   Compilers Principles, Techniques and Tools
   Aho, Sethi, Ullman
   Addison-Wesley, 1988

   Global Optimization by Suppression of Partial Redundancies
   E. Morel, C. Renvoise
   communications of the acm, Vol. 22, Num. 2, Feb. 1979

   A Portable Machine-Independent Global Optimizer - Design and Measurements
   Frederick Chow
   Stanford Ph.D. thesis, Dec. 1983

   A Fast Algorithm for Code Movement Optimization
   D.M. Dhamdhere
   SIGPLAN Notices, Vol. 23, Num. 10, Oct. 1988

   A Solution to a Problem with Morel and Renvoise's
   Global Optimization by Suppression of Partial Redundancies
   K-H Drechsler, M.P. Stadel
   ACM TOPLAS, Vol. 10, Num. 4, Oct. 1988

   Practical Adaptation of the Global Optimization
   Algorithm of Morel and Renvoise
   D.M. Dhamdhere
   ACM TOPLAS, Vol. 13, Num. 2. Apr. 1991

   Efficiently Computing Static Single Assignment Form and the Control
   Dependence Graph
   R. Cytron, J. Ferrante, B.K. Rosen, M.N. Wegman, and F.K. Zadeck
   ACM TOPLAS, Vol. 13, Num. 4, Oct. 1991

   Lazy Code Motion
   J. Knoop, O. Ruthing, B. Steffen
   ACM SIGPLAN Notices Vol. 27, Num. 7, Jul. 1992, '92 Conference on PLDI

   What's In a Region?  Or Computing Control Dependence Regions in Near-Linear
   Time for Reducible Flow Control
   Thomas Ball
   ACM Letters on Programming Languages and Systems,
   Vol. 2, Num. 1-4, Mar-Dec 1993

   An Efficient Representation for Sparse Sets
   Preston Briggs, Linda Torczon
   ACM Letters on Programming Languages and Systems,
   Vol. 2, Num. 1-4, Mar-Dec 1993

   A Variation of Knoop, Ruthing, and Steffen's Lazy Code Motion
   K-H Drechsler, M.P. Stadel
   ACM SIGPLAN Notices, Vol. 28, Num. 5, May 1993

   Partial Dead Code Elimination
   J. Knoop, O. Ruthing, B. Steffen
   ACM SIGPLAN Notices, Vol. 29, Num. 6, Jun. 1994

   Effective Partial Redundancy Elimination
   P. Briggs, K.D. Cooper
   ACM SIGPLAN Notices, Vol. 29, Num. 6, Jun. 1994

   The Program Structure Tree: Computing Control Regions in Linear Time
   R. Johnson, D. Pearson, K. Pingali
   ACM SIGPLAN Notices, Vol. 29, Num. 6, Jun. 1994

   Optimal Code Motion: Theory and Practice
   J. Knoop, O. Ruthing, B. Steffen
   ACM TOPLAS, Vol. 16, Num. 4, Jul. 1994

   The power of assignment motion
   J. Knoop, O. Ruthing, B. Steffen
   ACM SIGPLAN Notices Vol. 30, Num. 6, Jun. 1995, '95 Conference on PLDI

   Global code motion / global value numbering
   C. Click
   ACM SIGPLAN Notices Vol. 30, Num. 6, Jun. 1995, '95 Conference on PLDI

   Value Driven Redundancy Elimination
   L.T. Simpson
   Rice University Ph.D. thesis, Apr. 1996

   Value Numbering
   L.T. Simpson
   Massively Scalar Compiler Project, Rice University, Sep. 1996

   High Performance Compilers for Parallel Computing
   Michael Wolfe
   Addison-Wesley, 1996

   Advanced Compiler Design and Implementation
   Steven Muchnick
   Morgan Kaufmann, 1997

   Building an Optimizing Compiler
   Robert Morgan
   Digital Press, 1998

   People wishing to speed up the code here should read:
     Elimination Algorithms for Data Flow Analysis
     B.G. Ryder, M.C. Paull
     ACM Computing Surveys, Vol. 18, Num. 3, Sep. 1986

     How to Analyze Large Programs Efficiently and Informatively
     D.M. Dhamdhere, B.K. Rosen, F.K. Zadeck
     ACM SIGPLAN Notices Vol. 27, Num. 7, Jul. 1992, '92 Conference on PLDI

   People wishing to do something different can find various possibilities
   in the above papers and elsewhere.
*/

#include "config.h"
#include "system.h"
#include "toplev.h"

#include "rtl.h"
#include "tm_p.h"
#include "regs.h"
#include "hard-reg-set.h"
#include "flags.h"
#include "real.h"
#include "insn-config.h"
#include "insn-codes.h"
#include "recog.h"
#include "basic-block.h"
#include "output.h"
#include "function.h"
#include "expr.h" 
#include "except.h"
#include "ggc.h"
#include "params.h"

#include "obstack.h"
#define obstack_chunk_alloc gmalloc_obstack
#define obstack_chunk_free free

/* Propagate flow information through back edges and thus enable PRE's
   moving loop invariant calculations out of loops.

   Originally this tended to create worse overall code, but several
   improvements during the development of PRE seem to have made following
   back edges generally a win.

   Note much of the loop invariant code motion done here would normally
   be done by loop.c, which has more heuristics for when to move invariants
   out of loops.  At some point we might need to move some of those
   heuristics into gcse.c.  */
#define FOLLOW_BACK_EDGES 1

/* We support GCSE via Partial Redundancy Elimination.  PRE optimizations
   are a superset of those done by GCSE.

   We perform the following steps:

   1) Compute basic block information.

   2) Compute table of places where registers are set.

   3) Perform copy/constant propagation.

   4) Perform global cse.

   5) Perform another pass of copy/constant propagation.

   Two passes of copy/constant propagation are done because the first one
   enables more GCSE and the second one helps to clean up the copies that
   GCSE creates.  This is needed more for PRE than for Classic because Classic
   GCSE will try to use an existing register containing the common
   subexpression rather than create a new one.  This is harder to do for PRE
   because of the code motion (which Classic GCSE doesn't do).

   Expressions we are interested in GCSE-ing are of the form
   (set (pseudo-reg) (expression)).
   Function want_to_gcse_p says what these are.

   PRE handles moving invariant expressions out of loops (by treating them as
   partially redundant).

   Eventually it would be nice to replace cse.c/gcse.c with SSA (static single
   assignment) based GVN (global value numbering).  L. T. Simpson's paper
   (Rice University) on value numbering is a useful reference for this.

   **********************

   We used to support multiple passes but there are diminishing returns in
   doing so.  The first pass usually makes 90% of the changes that are doable.
   A second pass can make a few more changes made possible by the first pass.
   Experiments show any further passes don't make enough changes to justify
   the expense.

   A study of spec92 using an unlimited number of passes:
   [1 pass] = 1208 substitutions, [2] = 577, [3] = 202, [4] = 192, [5] = 83,
   [6] = 34, [7] = 17, [8] = 9, [9] = 4, [10] = 4, [11] = 2,
   [12] = 2, [13] = 1, [15] = 1, [16] = 2, [41] = 1

   It was found doing copy propagation between each pass enables further
   substitutions.

   PRE is quite expensive in complicated functions because the DFA can take
   awhile to converge.  Hence we only perform one pass.  The parameter max-gcse-passes can
   be modified if one wants to experiment.

   **********************

   The steps for PRE are:

   1) Build the hash table of expressions we wish to GCSE (expr_hash_table).

   2) Perform the data flow analysis for PRE.

   3) Delete the redundant instructions

   4) Insert the required copies [if any] that make the partially
      redundant instructions fully redundant.

   5) For other reaching expressions, insert an instruction to copy the value
      to a newly created pseudo that will reach the redundant instruction.

   The deletion is done first so that when we do insertions we
   know which pseudo reg to use.

   Various papers have argued that PRE DFA is expensive (O(n^2)) and others
   argue it is not.  The number of iterations for the algorithm to converge
   is typically 2-4 so I don't view it as that expensive (relatively speaking).

   PRE GCSE depends heavily on the second CSE pass to clean up the copies
   we create.  To make an expression reach the place where it's redundant,
   the result of the expression is copied to a new register, and the redundant
   expression is deleted by replacing it with this new register.  Classic GCSE
   doesn't have this problem as much as it computes the reaching defs of
   each register in each block and thus can try to use an existing register.

   **********************

   A fair bit of simplicity is created by creating small functions for simple
   tasks, even when the function is only called in one place.  This may
   measurably slow things down [or may not] by creating more function call
   overhead than is necessary.  The source is laid out so that it's trivial
   to make the affected functions inline so that one can measure what speed
   up, if any, can be achieved, and maybe later when things settle things can
   be rearranged.

   Help stamp out big monolithic functions!  */

/* GCSE global vars.  */

/* -dG dump file.  */
static FILE *gcse_file;

/* Note whether or not we should run jump optimization after gcse.  We
   want to do this for two cases.

    * If we changed any jumps via cprop.

    * If we added any labels via edge splitting.  */

static int run_jump_opt_after_gcse;

/* Bitmaps are normally not included in debugging dumps.
   However it's useful to be able to print them from GDB.
   We could create special functions for this, but it's simpler to
   just allow passing stderr to the dump_foo fns.  Since stderr can
   be a macro, we store a copy here.  */
static FILE *debug_stderr;

/* An obstack for our working variables.  */
static struct obstack gcse_obstack;

/* Non-zero for each mode that supports (set (reg) (reg)).
   This is trivially true for integer and floating point values.
   It may or may not be true for condition codes.  */
static char can_copy_p[(int) NUM_MACHINE_MODES];

/* Non-zero if can_copy_p has been initialized.  */
static int can_copy_init_p;

struct reg_use {rtx reg_rtx; };

/* Hash table of expressions.  */

struct expr
{
  /* The expression (SET_SRC for expressions, PATTERN for assignments).  */
  rtx expr;
  /* Index in the available expression bitmaps.  */
  int bitmap_index;
  /* Next entry with the same hash.  */
  struct expr *next_same_hash;
  /* List of anticipatable occurrences in basic blocks in the function.
     An "anticipatable occurrence" is one that is the first occurrence in the
     basic block, the operands are not modified in the basic block prior
     to the occurrence and the output is not used between the start of
     the block and the occurrence.  */
  struct occr *antic_occr;
  /* List of available occurrence in basic blocks in the function.
     An "available occurrence" is one that is the last occurrence in the
     basic block and the operands are not modified by following statements in
     the basic block [including this insn].  */
  struct occr *avail_occr;
  /* Non-null if the computation is PRE redundant.
     The value is the newly created pseudo-reg to record a copy of the
     expression in all the places that reach the redundant copy.  */
  rtx reaching_reg;
};

/* Occurrence of an expression.
   There is one per basic block.  If a pattern appears more than once the
   last appearance is used [or first for anticipatable expressions].  */

struct occr
{
  /* Next occurrence of this expression.  */
  struct occr *next;
  /* The insn that computes the expression.  */
  rtx insn;
  /* Non-zero if this [anticipatable] occurrence has been deleted.  */
  char deleted_p;
  /* Non-zero if this [available] occurrence has been copied to
     reaching_reg.  */
  /* ??? This is mutually exclusive with deleted_p, so they could share
     the same byte.  */
  char copied_p;
};

/* Expression and copy propagation hash tables.
   Each hash table is an array of buckets.
   ??? It is known that if it were an array of entries, structure elements
   `next_same_hash' and `bitmap_index' wouldn't be necessary.  However, it is
   not clear whether in the final analysis a sufficient amount of memory would
   be saved as the size of the available expression bitmaps would be larger
   [one could build a mapping table without holes afterwards though].
   Someday I'll perform the computation and figure it out.  */

/* Total size of the expression hash table, in elements.  */
static unsigned int expr_hash_table_size;

/* The table itself.
   This is an array of `expr_hash_table_size' elements.  */
static struct expr **expr_hash_table;

/* Total size of the copy propagation hash table, in elements.  */
static unsigned int set_hash_table_size;

/* The table itself.
   This is an array of `set_hash_table_size' elements.  */
static struct expr **set_hash_table;

/* Mapping of uids to cuids.
   Only real insns get cuids.  */
static int *uid_cuid;

/* Highest UID in UID_CUID.  */
static int max_uid;

/* Get the cuid of an insn.  */
#ifdef ENABLE_CHECKING
#define INSN_CUID(INSN) (INSN_UID (INSN) > max_uid ? (abort (), 0) : uid_cuid[INSN_UID (INSN)])
#else
#define INSN_CUID(INSN) (uid_cuid[INSN_UID (INSN)])
#endif

/* Number of cuids.  */
static int max_cuid;

/* Mapping of cuids to insns.  */
static rtx *cuid_insn;

/* Get insn from cuid.  */
#define CUID_INSN(CUID) (cuid_insn[CUID])

/* Maximum register number in function prior to doing gcse + 1.
   Registers created during this pass have regno >= max_gcse_regno.
   This is named with "gcse" to not collide with global of same name.  */
static unsigned int max_gcse_regno;

/* Maximum number of cse-able expressions found.  */
static int n_exprs;

/* Maximum number of assignments for copy propagation found.  */
static int n_sets;

/* Table of registers that are modified.

   For each register, each element is a list of places where the pseudo-reg
   is set.

   For simplicity, GCSE is done on sets of pseudo-regs only.  PRE GCSE only
   requires knowledge of which blocks kill which regs [and thus could use
   a bitmap instead of the lists `reg_set_table' uses].

   `reg_set_table' and could be turned into an array of bitmaps (num-bbs x
   num-regs) [however perhaps it may be useful to keep the data as is].  One
   advantage of recording things this way is that `reg_set_table' is fairly
   sparse with respect to pseudo regs but for hard regs could be fairly dense
   [relatively speaking].  And recording sets of pseudo-regs in lists speeds
   up functions like compute_transp since in the case of pseudo-regs we only
   need to iterate over the number of times a pseudo-reg is set, not over the
   number of basic blocks [clearly there is a bit of a slow down in the cases
   where a pseudo is set more than once in a block, however it is believed
   that the net effect is to speed things up].  This isn't done for hard-regs
   because recording call-clobbered hard-regs in `reg_set_table' at each
   function call can consume a fair bit of memory, and iterating over
   hard-regs stored this way in compute_transp will be more expensive.  */

typedef struct reg_set
{
  /* The next setting of this register.  */
  struct reg_set *next;
  /* The insn where it was set.  */
  rtx insn;
} reg_set;

static reg_set **reg_set_table;

/* Size of `reg_set_table'.
   The table starts out at max_gcse_regno + slop, and is enlarged as
   necessary.  */
static int reg_set_table_size;

/* Amount to grow `reg_set_table' by when it's full.  */
#define REG_SET_TABLE_SLOP 100

/* This is a list of expressions which are MEMs and will be used by load
   or store motion. 
   Load motion tracks MEMs which aren't killed by
   anything except itself. (ie, loads and stores to a single location).
   We can then allow movement of these MEM refs with a little special 
   allowance. (all stores copy the same value to the reaching reg used
   for the loads).  This means all values used to store into memory must have
   no side effects so we can re-issue the setter value.  
   Store Motion uses this structure as an expression table to track stores
   which look interesting, and might be moveable towards the exit block.  */

struct ls_expr
{
  struct expr * expr;		/* Gcse expression reference for LM.  */
  rtx pattern;			/* Pattern of this mem.  */
  rtx loads;			/* INSN list of loads seen.  */
  rtx stores;			/* INSN list of stores seen.  */
  struct ls_expr * next;	/* Next in the list.  */
  int invalid;			/* Invalid for some reason.  */
  int index;			/* If it maps to a bitmap index.  */
  int hash_index;		/* Index when in a hash table.  */
  rtx reaching_reg;		/* Register to use when re-writing.  */
};

/* Head of the list of load/store memory refs.  */
static struct ls_expr * pre_ldst_mems = NULL;

/* Bitmap containing one bit for each register in the program.
   Used when performing GCSE to track which registers have been set since
   the start of the basic block.  */
static regset reg_set_bitmap;

/* For each block, a bitmap of registers set in the block.
   This is used by expr_killed_p and compute_transp.
   It is computed during hash table computation and not by compute_sets
   as it includes registers added since the last pass (or between cprop and
   gcse) and it's currently not easy to realloc sbitmap vectors.  */
static sbitmap *reg_set_in_block;

/* Array, indexed by basic block number for a list of insns which modify
   memory within that block.  */
static rtx * modify_mem_list;
bitmap modify_mem_list_set;

/* This array parallels modify_mem_list, but is kept canonicalized.  */
static rtx * canon_modify_mem_list;
bitmap canon_modify_mem_list_set;
/* Various variables for statistics gathering.  */

/* Memory used in a pass.
   This isn't intended to be absolutely precise.  Its intent is only
   to keep an eye on memory usage.  */
static int bytes_used;

/* GCSE substitutions made.  */
static int gcse_subst_count;
/* Number of copy instructions created.  */
static int gcse_create_count;
/* Number of constants propagated.  */
static int const_prop_count;
/* Number of copys propagated.  */
static int copy_prop_count;

/* These variables are used by classic GCSE.
   Normally they'd be defined a bit later, but `rd_gen' needs to
   be declared sooner.  */

/* Each block has a bitmap of each type.
   The length of each blocks bitmap is:

       max_cuid  - for reaching definitions
       n_exprs - for available expressions

   Thus we view the bitmaps as 2 dimensional arrays.  i.e.
   rd_kill[block_num][cuid_num]
   ae_kill[block_num][expr_num]			 */

/* For reaching defs */
static sbitmap *rd_kill, *rd_gen, *reaching_defs, *rd_out;

/* for available exprs */
static sbitmap *ae_kill, *ae_gen, *ae_in, *ae_out;

/* Objects of this type are passed around by the null-pointer check
   removal routines.  */
struct null_pointer_info
{
  /* The basic block being processed.  */
  int current_block;
  /* The first register to be handled in this pass.  */
  unsigned int min_reg;
  /* One greater than the last register to be handled in this pass.  */
  unsigned int max_reg;
  sbitmap *nonnull_local;
  sbitmap *nonnull_killed;
};

static void compute_can_copy	PARAMS ((void));
static char *gmalloc		PARAMS ((unsigned int));
static void *gmalloc_obstack PARAMS ((long));
static char *grealloc		PARAMS ((char *, unsigned int));
static char *gcse_alloc		PARAMS ((unsigned long));
static void alloc_gcse_mem	PARAMS ((rtx));
static void free_gcse_mem	PARAMS ((void));
static void alloc_reg_set_mem	PARAMS ((int));
static void free_reg_set_mem	PARAMS ((void));
static int get_bitmap_width     PARAMS ((int, int, int));
static void record_one_set	PARAMS ((int, rtx));
static void record_set_info	PARAMS ((rtx, rtx, void *));
static void compute_sets	PARAMS ((rtx));
static void hash_scan_insn	PARAMS ((rtx, int, int));
static void hash_scan_set	PARAMS ((rtx, rtx, int));
static void hash_scan_clobber	PARAMS ((rtx, rtx));
static void hash_scan_call	PARAMS ((rtx, rtx));
static int want_to_gcse_p	PARAMS ((rtx));
static int oprs_unchanged_p	PARAMS ((rtx, rtx, int));
static int oprs_anticipatable_p PARAMS ((rtx, rtx));
static int oprs_available_p	PARAMS ((rtx, rtx));
static void insert_expr_in_table PARAMS ((rtx, enum machine_mode, rtx,
					  int, int));
static void insert_set_in_table PARAMS ((rtx, rtx));
static unsigned int hash_expr	PARAMS ((rtx, enum machine_mode, int *, int));
static unsigned int hash_expr_1 PARAMS ((rtx, enum machine_mode, int *));
static unsigned int hash_string_1 PARAMS ((const char *));
static unsigned int hash_set	PARAMS ((int, int));
static int expr_equiv_p	        PARAMS ((rtx, rtx));
static void record_last_reg_set_info PARAMS ((rtx, int));
static void record_last_mem_set_info PARAMS ((rtx));
static void record_last_set_info PARAMS ((rtx, rtx, void *));
static void compute_hash_table	PARAMS ((int));
static void alloc_set_hash_table PARAMS ((int));
static void free_set_hash_table PARAMS ((void));
static void compute_set_hash_table PARAMS ((void));
static void alloc_expr_hash_table PARAMS ((unsigned int));
static void free_expr_hash_table PARAMS ((void));
static void compute_expr_hash_table PARAMS ((void));
static void dump_hash_table	PARAMS ((FILE *, const char *, struct expr **,
					 int, int));
static struct expr *lookup_expr	PARAMS ((rtx));
static struct expr *lookup_set	PARAMS ((unsigned int, rtx));
static struct expr *next_set	PARAMS ((unsigned int, struct expr *));
static void reset_opr_set_tables PARAMS ((void));
static int oprs_not_set_p	PARAMS ((rtx, rtx));
static void mark_call		PARAMS ((rtx));
static void mark_set		PARAMS ((rtx, rtx));
static void mark_clobber	PARAMS ((rtx, rtx));
static void mark_oprs_set	PARAMS ((rtx));
static void alloc_cprop_mem	PARAMS ((int, int));
static void free_cprop_mem	PARAMS ((void));
static void compute_transp	PARAMS ((rtx, int, sbitmap *, int));
static void compute_transpout	PARAMS ((void));
static void compute_local_properties PARAMS ((sbitmap *, sbitmap *, sbitmap *,
					      int));
static void compute_cprop_data	PARAMS ((void));
static void find_used_regs	PARAMS ((rtx *, void *));
static int try_replace_reg	PARAMS ((rtx, rtx, rtx));
static struct expr *find_avail_set PARAMS ((int, rtx));
static int cprop_jump		PARAMS ((basic_block, rtx, rtx, rtx));
#ifdef HAVE_cc0
static int cprop_cc0_jump	PARAMS ((basic_block, rtx, struct reg_use *, rtx));
#endif
static void mems_conflict_for_gcse_p PARAMS ((rtx, rtx, void *));
static int load_killed_in_block_p    PARAMS ((basic_block, int, rtx, int));
static void canon_list_insert        PARAMS ((rtx, rtx, void *));
static int cprop_insn		PARAMS ((basic_block, rtx, int));
static int cprop		PARAMS ((int));
static int one_cprop_pass	PARAMS ((int, int));
static void alloc_pre_mem	PARAMS ((int, int));
static void free_pre_mem	PARAMS ((void));
static void compute_pre_data	PARAMS ((void));
static int pre_expr_reaches_here_p PARAMS ((basic_block, struct expr *, 
					    basic_block));
static void insert_insn_end_bb	PARAMS ((struct expr *, basic_block, int));
static void pre_insert_copy_insn PARAMS ((struct expr *, rtx));
static void pre_insert_copies	PARAMS ((void));
static int pre_delete		PARAMS ((void));
static int pre_gcse		PARAMS ((void));
static int one_pre_gcse_pass	PARAMS ((int));
static void add_label_notes	PARAMS ((rtx, rtx));
static void alloc_code_hoist_mem PARAMS ((int, int));
static void free_code_hoist_mem	PARAMS ((void));
static void compute_code_hoist_vbeinout	PARAMS ((void));
static void compute_code_hoist_data PARAMS ((void));
static int hoist_expr_reaches_here_p PARAMS ((basic_block, int, basic_block, 
					      char *));
static void hoist_code		PARAMS ((void));
static int one_code_hoisting_pass PARAMS ((void));
static void alloc_rd_mem	PARAMS ((int, int));
static void free_rd_mem		PARAMS ((void));
static void handle_rd_kill_set	PARAMS ((rtx, int, basic_block));
static void compute_kill_rd	PARAMS ((void));
static void compute_rd		PARAMS ((void));
static void alloc_avail_expr_mem PARAMS ((int, int));
static void free_avail_expr_mem PARAMS ((void));
static void compute_ae_gen	PARAMS ((void));
static int expr_killed_p	PARAMS ((rtx, basic_block));
static void compute_ae_kill	PARAMS ((sbitmap *, sbitmap *));
static int expr_reaches_here_p	PARAMS ((struct occr *, struct expr *,
					 basic_block, int));
static rtx computing_insn	PARAMS ((struct expr *, rtx));
static int def_reaches_here_p	PARAMS ((rtx, rtx));
static int can_disregard_other_sets PARAMS ((struct reg_set **, rtx, int));
static int handle_avail_expr	PARAMS ((rtx, struct expr *));
static int classic_gcse		PARAMS ((void));
static int preserve_loop_step PARAMS ((rtx));
extern int flag_loop_optimize;
static int one_classic_gcse_pass PARAMS ((int));
static void invalidate_nonnull_info PARAMS ((rtx, rtx, void *));
static void delete_null_pointer_checks_1 PARAMS ((unsigned int *,
						  sbitmap *, sbitmap *,
						  struct null_pointer_info *));
static rtx process_insert_insn	PARAMS ((struct expr *));
static int pre_edge_insert	PARAMS ((struct edge_list *, struct expr **));
static int expr_reaches_here_p_work PARAMS ((struct occr *, struct expr *,
					     basic_block, int, char *));
static int pre_expr_reaches_here_p_work	PARAMS ((basic_block, struct expr *,
						 basic_block, char *));
static struct ls_expr * ldst_entry 	PARAMS ((rtx));
static void free_ldst_entry 		PARAMS ((struct ls_expr *));
static void free_ldst_mems		PARAMS ((void));
static void print_ldst_list 		PARAMS ((FILE *));
static struct ls_expr * find_rtx_in_ldst PARAMS ((rtx));
static int enumerate_ldsts		PARAMS ((void));
static inline struct ls_expr * first_ls_expr PARAMS ((void));
static inline struct ls_expr * next_ls_expr  PARAMS ((struct ls_expr *));
static int simple_mem			PARAMS ((rtx));
static void invalidate_any_buried_refs	PARAMS ((rtx));
static void compute_ld_motion_mems	PARAMS ((void)); 
static void trim_ld_motion_mems		PARAMS ((void));
static void update_ld_motion_stores	PARAMS ((struct expr *));
static void reg_set_info		PARAMS ((rtx, rtx, void *));
static int store_ops_ok			PARAMS ((rtx, basic_block));
static void find_moveable_store		PARAMS ((rtx));
static int compute_store_table		PARAMS ((void));
static int load_kills_store		PARAMS ((rtx, rtx));
static int find_loads			PARAMS ((rtx, rtx));
static int store_killed_in_insn		PARAMS ((rtx, rtx));
static int store_killed_after		PARAMS ((rtx, rtx, basic_block));
static int store_killed_before		PARAMS ((rtx, rtx, basic_block));
static void build_store_vectors		PARAMS ((void));
static void insert_insn_start_bb	PARAMS ((rtx, basic_block));
static int insert_store			PARAMS ((struct ls_expr *, edge));
static void replace_store_insn		PARAMS ((rtx, rtx, basic_block));
static void delete_store		PARAMS ((struct ls_expr *, 
						 basic_block));
static void free_store_memory		PARAMS ((void));
static void store_motion		PARAMS ((void));
static void clear_modify_mem_tables	PARAMS ((void));
static void free_modify_mem_tables	PARAMS ((void));

/* Entry point for global common subexpression elimination.
   F is the first instruction in the function.  */

/* V2228: in call-free, loop-free functions, retain a repeated complete
   short modular product before classic GCSE computes availability.
   This lets the existing redundancy analysis share the result, rather
   than retaining one constituent shift across unrelated operations. */
static void
pdp10_complete_product (rtx first)
{
  rtx p, q, set, note, expr, other, source;
  int generic = !optimize_size && !pdp10_pdp6_speed_active ();
  int a, b, loops = 0, depth = 0, calls = 0;
  int local_only;
  rtx begin = NULL_RTX, end = NULL_RTX;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2)
    return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN)
        calls = 1;
      if (GET_CODE (p) == NOTE
          && NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
        ++loops;
    }
  /* Share exact repeated scalar products also in loop-free generic
     nonleaf functions. Ordinary GCSE accounts for call clobbers. */
  if ((optimize_size && loops) || (generic && loops))
    return;
  if (!calls && loops > 1)
    return;
  /* A straight-line nonleaf function may share an exact repeated
     product through ordinary GCSE; calls still participate in its
     availability and register-clobber analysis. Keep the existing
     innermost-loop restriction in functions containing loops. */
  local_only = calls && loops;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == NOTE)
        {
          if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
            {
              ++depth;
              begin = end = NULL_RTX;
              if (local_only)
                {
                  /* V2255: consider a nonvolatile call-free innermost loop
                     in a nonleaf function.
                     Do not lengthen live ranges across calls or loops. */
                  for (q = NEXT_INSN (p); q; q = NEXT_INSN (q))
                    {
                      if (GET_CODE (q) == CALL_INSN
                          || (GET_CODE (q) == INSN
                              && volatile_refs_p (PATTERN (q)))
                          || (GET_CODE (q) == NOTE
                              && NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_BEG))
                        break;
                      if (GET_CODE (q) == NOTE
                          && NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_END)
                        { begin = p; end = q; break; }
                    }
                }
            }
          else if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END)
            { --depth; begin = end = NULL_RTX; }
          continue;
        }
      /* Do not keep a compound product live across a whole loop. */
      if ((loops && !depth) || (local_only && !begin)
          || GET_CODE (p) != INSN
          || GET_CODE (PATTERN (p)) != SET)
        continue;
      set = PATTERN (p);
      source = SET_SRC (set);
      if (!REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != SImode
          || REGNO (SET_DEST (set)) < FIRST_PSEUDO_REGISTER
          || (generic ? (GET_CODE (source) != SUBREG
                         || GET_MODE (source) != SImode
                         || GET_MODE (SUBREG_REG (source)) != DImode
                         || SUBREG_BYTE (source) != UNITS_PER_WORD)
                       : (GET_CODE (source) != ASHIFT
                          && (GET_CODE (source) != MINUS
                              || optimize_size))))
        continue;
      note = find_reg_note (p, REG_EQUAL, NULL_RTX);
      if (!note)
        continue;
      expr = XEXP (note, 0);
      if (GET_CODE (expr) != MULT || GET_MODE (expr) != SImode
          || !REG_P (XEXP (expr, 0))
          || GET_CODE (XEXP (expr, 1)) != CONST_INT
          || !(GET_CODE (source) == MINUS
               ? pdp10_mul_shift_sub (XEXP (expr, 1), &a, &b)
                 && b != 0 && a + b <= 3
               : pdp10_mul_shift_add (XEXP (expr, 1), &a, &b)
                 && b != 0 && a + b <= 2))
        continue;
      for (q = local_only ? NEXT_INSN (begin) : first;
           q && (!local_only || q != end); q = NEXT_INSN (q))
        if (q != p && GET_CODE (q) == INSN
            && (other = find_reg_note (q, REG_EQUAL, NULL_RTX))
            && rtx_equal_p (XEXP (other, 0), expr))
          break;
      if (q && (!local_only || q != end))
        validate_change (p, &SET_SRC (set), copy_rtx (expr), 0);
    }
}

/* Expose the common odd factor of a bounded selector product and a
   later exact modular product.  Ordinary GCSE decides whether the
   factor remains available through the intervening control flow. */
static void
pdp10_share_residual_factor (rtx insn, rtx input, int a, int b)
{
  rtx p, note, expr, set, temp, pat, old;
  int budget = 128;
  if (a > 3 || b == 0) return;
  expr = gen_rtx_MULT (SImode, input, GEN_INT ((1 << a) + 1));
  for (p = NEXT_INSN (insn); p && budget-- > 0; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == NOTE
          && (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG
              || NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END)) return;
      if (INSN_P (p) && reg_set_p (input, p)) return;
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != SET
          || !(note = find_reg_note (p, REG_EQUAL, NULL_RTX))
          || REG_NOTES (p) != note || XEXP (note, 1)
          || !rtx_equal_p (XEXP (note, 0), expr)) continue;
      set = PATTERN (p);
      if (GET_CODE (SET_SRC (set)) != PLUS
          || !REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != SImode
          || REGNO (SET_DEST (set)) < FIRST_PSEUDO_REGISTER) return;
      temp = gen_reg_rtx (SImode);
      pat = gen_rtx_SET (VOIDmode, temp, copy_rtx (expr));
      if (recog (pat, NULL_RTX, NULL) < 0) return;
      old = PATTERN (insn);
      validate_change (insn, &SET_SRC (old),
                       gen_rtx_ASHIFT (SImode, temp, GEN_INT (b)), 1);
      validate_change (p, &SET_SRC (set), copy_rtx (expr), 1);
      if (apply_change_group ())
        emit_insn_before (pat, insn);
      return;
    }
}

/* Expose a bounded selector product before register allocation.  The
   existing REG_EQUAL describes the exact modular low word.  Use the
   recognized scalar multiply pattern rather than carrying a DI pair
   through allocation.  Limit this to small masked inputs and a local
   definition, without changing the general multiplication cost. */
static void
pdp10_small_residual_product (rtx first)
{
  rtx p, q, set, note, expr, input, value, def;
  int budget, a, b;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2 || optimize_size
      || pdp10_pdp6_speed_active ()) return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != SET
          || !(note = find_reg_note (p, REG_EQUAL, NULL_RTX))
          || REG_NOTES (p) != note || XEXP (note, 1)) continue;
      set = PATTERN (p); value = SET_SRC (set); expr = XEXP (note, 0);
      if (!REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != SImode
          || REGNO (SET_DEST (set)) < FIRST_PSEUDO_REGISTER
          || GET_CODE (value) != SUBREG || GET_MODE (value) != SImode
          || GET_MODE (SUBREG_REG (value)) != DImode
          || SUBREG_BYTE (value) != UNITS_PER_WORD
          || GET_CODE (expr) != MULT || GET_MODE (expr) != SImode
          || !pdp10_mul_shift_add (XEXP (expr, 1), &a, &b)
          || b == 0) continue;
      input = XEXP (expr, 0);
      if (!REG_P (input) || GET_MODE (input) != SImode
          || REGNO (input) < FIRST_PSEUDO_REGISTER
          || rtx_equal_p (input, SET_DEST (set))) continue;
      budget = 12;
      for (q = PREV_INSN (p); q && budget-- > 0; q = PREV_INSN (q))
        {
          if (GET_CODE (q) == CODE_LABEL || GET_CODE (q) == JUMP_INSN
              || GET_CODE (q) == CALL_INSN || GET_CODE (q) == BARRIER
              || (GET_CODE (q) == NOTE
                  && NOTE_LINE_NUMBER (q) == NOTE_INSN_BASIC_BLOCK)) break;
          if (!INSN_P (q) || !reg_set_p (input, q)) continue;
          def = PATTERN (q);
          if (GET_CODE (def) == SET && rtx_equal_p (SET_DEST (def), input)
              && GET_CODE (SET_SRC (def)) == AND
              && XEXP (SET_SRC (def), 1) == GEN_INT (3))
            {
              if (validate_change (p, &SET_SRC (set), copy_rtx (expr), 0))
                pdp10_share_residual_factor (p, input, a, b);
            }
          break;
        }
    }
}

/* Return the exact modular scalar product recorded for an existing
   decomposed shift/add calculation.  No new multiplication pattern
   or arithmetic operation is introduced by this optimization. */
static rtx
pdp10_affine_product_note (rtx insn)
{
  rtx set, note, expr, input, source;
  if (GET_CODE (insn) != INSN || GET_CODE (PATTERN (insn)) != SET
      || !(note = find_reg_note (insn, REG_EQUAL, NULL_RTX))
      || XEXP (note, 1) || REG_NOTES (insn) != note)
    return NULL_RTX;
  set = PATTERN (insn); source = SET_SRC (set);
  if (!REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != SImode
      || REGNO (SET_DEST (set)) < FIRST_PSEUDO_REGISTER
      || !((GET_CODE (source) == ASHIFT
            && GET_CODE (XEXP (source, 1)) == CONST_INT)
           || (!optimize_size && !pdp10_pdp6_speed_active ()
               && GET_CODE (source) == SUBREG
               && GET_MODE (SUBREG_REG (source)) == DImode
               && SUBREG_BYTE (source) == UNITS_PER_WORD)))
    return NULL_RTX;
  expr = XEXP (note, 0);
  if (GET_CODE (expr) != MULT || GET_MODE (expr) != SImode
      || GET_CODE (XEXP (expr, 1)) != CONST_INT
      || INTVAL (XEXP (expr, 1)) <= 2
      || (INTVAL (XEXP (expr, 1)) & 1))
    return NULL_RTX;
  input = XEXP (expr, 0);
  if (!REG_P (input) || GET_MODE (input) != SImode
      || REGNO (input) < FIRST_PSEUDO_REGISTER
      || rtx_equal_p (input, SET_DEST (set)))
    return NULL_RTX;
  return expr;
}

/* Check availability of an already computed product on every incoming
   path, using the existing CFG and register set predicates.  The first
   scan covers the prefix of the use block; a back edge must scan its
   entire block, including the suffix.  Stop a path at the definition.
   Calls and complex edges are deliberately excluded to avoid extending
   live ranges across calls.  The bounded search limits compiler work. */
static int
pdp10_affine_available (rtx def, rtx use, rtx input, rtx result,
                       sbitmap visited, basic_block *work)
{
  basic_block bb = BLOCK_FOR_INSN (use);
  rtx p;
  edge e;
  int count = 0, reached = 0, budget = 128;
  if (!bb || !BLOCK_FOR_INSN (def))
    return 0;
  sbitmap_zero (visited);
  p = PREV_INSN (use);
  for (;;)
    {
      if (p && use != bb->head)
        for (;; p = PREV_INSN (p))
          {
            if (p == def)
              {
                reached = 1;
                goto next_block;
              }
            if (INSN_P (p)
                && (--budget < 0 || GET_CODE (p) == CALL_INSN
                    || reg_set_p (input, p) || reg_set_p (result, p)))
              return 0;
            if (p == bb->head)
              break;
          }
      for (e = bb->pred; e; e = e->pred_next)
        {
          basic_block pred = e->src;
          if (pred == ENTRY_BLOCK_PTR || pred == EXIT_BLOCK_PTR
              || (e->flags & EDGE_COMPLEX))
            return 0;
          if (!TEST_BIT (visited, pred->index))
            {
              SET_BIT (visited, pred->index);
              work[count++] = pred;
            }
        }
    next_block:
      if (!count)
        return reached;
      bb = work[--count];
      p = bb->end;
      use = NULL_RTX;
    }
}

/* The native two-arm packed store can use the word quotient directly
   as an index, without materializing the symbol plus index.  Recognize
   two consecutive field stores to one symbolic base in each arm. */
static rtx
pdp10_affine_store_base (rtx jump, rtx word)
{
  basic_block bb = BLOCK_FOR_INSN (jump), arm;
  edge e;
  rtx p, x, addr, symbol, base = NULL_RTX;
  int arms = 0, stores, budget;
  if (!bb || jump != bb->end || !any_condjump_p (jump)) return NULL_RTX;
  for (e = bb->succ; e; e = e->succ_next)
    {
      arm = e->dest;
      if (++arms > 2 || (e->flags & EDGE_COMPLEX)
          || arm == EXIT_BLOCK_PTR || arm == ENTRY_BLOCK_PTR
          || arm->pred != e || e->pred_next) return NULL_RTX;
      stores = 0; budget = 8;
      for (p = arm->head; p && budget-- > 0; p = NEXT_INSN (p))
        {
          if (GET_CODE (p) == INSN && GET_CODE (PATTERN (p)) == SET)
            {
              x = SET_DEST (PATTERN (p));
              if (GET_CODE (x) == ZERO_EXTRACT
                  && GET_CODE (XEXP (x, 0)) == MEM
                  && GET_MODE (XEXP (x, 0)) == SImode)
                {
                  addr = XEXP (XEXP (x, 0), 0);
                  if (GET_CODE (addr) != PLUS
                      || !rtx_equal_p (XEXP (addr, 0), word)
                      || GET_CODE (XEXP (addr, 1)) != CONST)
                    return NULL_RTX;
                  symbol = XEXP (XEXP (addr, 1), 0);
                  if (GET_CODE (symbol) != PLUS
                      || GET_CODE (XEXP (symbol, 0)) != SYMBOL_REF
                      || GET_CODE (XEXP (symbol, 1)) != CONST_INT)
                    return NULL_RTX;
                  symbol = XEXP (symbol, 0);
                  if (base && !rtx_equal_p (base, symbol)) return NULL_RTX;
                  base = symbol;
                  ++stores;
                }
              else if (!REG_P (x)) return NULL_RTX;
            }
          else if (GET_CODE (p) == CALL_INSN) return NULL_RTX;
          if (p == arm->end) break;
        }
      if (stores != 2 || p != arm->end) return NULL_RTX;
    }
  return arms == 2 ? base : NULL_RTX;
}

/* For a single-stride packed word coordinate, the complete product
   supplies both the word quotient and the remaining halfword bit.
   Do not extend the lifetime of a partial product subsequently added
   to a second independent index.  Return the physical base only for
   the adjacent canonical quotient/address/selector expansion. */
static rtx
pdp10_direct_affine_base (rtx insn)
{
  rtx product = SET_DEST (PATTERN (insn)), p, set, x, word, base, selector;
  basic_block bb = BLOCK_FOR_INSN (insn);
  p = next_nonnote_insn (insn);
  if (!p || GET_CODE (p) != INSN || BLOCK_FOR_INSN (p) != bb
      || GET_CODE (PATTERN (p)) != SET)
    return NULL_RTX;
  set = PATTERN (p); x = SET_SRC (set); word = SET_DEST (set);
  if (!REG_P (word) || GET_MODE (word) != SImode
      || GET_CODE (x) != ASHIFTRT
      || !rtx_equal_p (XEXP (x, 0), product)
      || GET_CODE (XEXP (x, 1)) != NEG
      || XEXP (XEXP (x, 1), 0) != GEN_INT (-2))
    return NULL_RTX;
  p = next_nonnote_insn (p);
  if (!p || GET_CODE (p) != INSN || BLOCK_FOR_INSN (p) != bb
      || GET_CODE (PATTERN (p)) != SET)
    return NULL_RTX;
  set = PATTERN (p); x = SET_SRC (set);
  /* Native scheduling can compute the selector before the base. */
  selector = NULL_RTX;
  if (GET_CODE (x) == AND && rtx_equal_p (XEXP (x, 0), product)
      && XEXP (x, 1) == GEN_INT (2))
    {
      selector = p;
      p = next_nonnote_insn (p);
      if (p && GET_CODE (p) == JUMP_INSN && BLOCK_FOR_INSN (p) == bb
          && !optimize_size && pdp10_pdp6_speed_active ())
        return pdp10_affine_store_base (p, word);
      if (!p || GET_CODE (p) != INSN || BLOCK_FOR_INSN (p) != bb
          || GET_CODE (PATTERN (p)) != SET)
        return NULL_RTX;
      set = PATTERN (p); x = SET_SRC (set);
    }
  if (!REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != Pmode
      || GET_CODE (x) != PLUS)
    return NULL_RTX;
  if (rtx_equal_p (XEXP (x, 0), word)) base = XEXP (x, 1);
  else if (rtx_equal_p (XEXP (x, 1), word)) base = XEXP (x, 0);
  else return NULL_RTX;
  if (GET_CODE (base) != SYMBOL_REF
      && base != frame_pointer_rtx && base != virtual_stack_vars_rtx)
    return NULL_RTX;
  if (selector) return base;
  p = next_nonnote_insn (p);
  if (!p || GET_CODE (p) != INSN || BLOCK_FOR_INSN (p) != bb
      || GET_CODE (PATTERN (p)) != SET)
    return NULL_RTX;
  x = SET_SRC (PATTERN (p));
  if (GET_CODE (x) != AND || !rtx_equal_p (XEXP (x, 0), product)
      || XEXP (x, 1) != GEN_INT (2))
    return NULL_RTX;
  return base;
}

/* Prefer an available complete outer-loop coordinate to a repeated
   computation in its nested loop.  This avoids keeping partial
   products live and lets ordinary strength reduction share the
   existing coordinate.  Restrict the search to nested loop regions. */
static void
pdp10_reuse_affine (rtx first, int local)
{
  rtx p, q, expr, other, result, use, base = NULL_RTX, other_base;
  sbitmap visited = NULL;
  basic_block *work = NULL;
  int depth = 0, inner, a, b, budget;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2)
    return;
  if (!local && (optimize_size || !pdp10_pdp6_speed_active ()))
    return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == NOTE)
        {
          if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
            ++depth;
          else if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END)
            --depth;
          continue;
        }
      if (depth < 1 || !(expr = pdp10_affine_product_note (p)))
        continue;
      if (local
          && (!pdp10_mul_shift_add (XEXP (expr, 1), &a, &b)
              || b == 0 || a + b > 2
              || !(base = pdp10_direct_affine_base (p))))
        continue;
      result = SET_DEST (PATTERN (p));
      inner = depth;
      use = NULL_RTX;
      budget = 128;
      for (q = NEXT_INSN (p); q && (!local || budget-- > 0); q = NEXT_INSN (q))
        {
          if (GET_CODE (q) == NOTE)
            {
              if (local && (NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_BEG
                            || NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_END))
                break;
              if (NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_BEG)
                ++inner;
              else if (NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_END
                       && --inner < depth)
                break;
              continue;
            }
          if (local && GET_CODE (q) == CALL_INSN) break;
          if ((local ? inner != depth : inner <= depth)
              || (local && BLOCK_FOR_INSN (q) == BLOCK_FOR_INSN (p))
              || !(other = pdp10_affine_product_note (q))
              || !rtx_equal_p (expr, other)
              || rtx_equal_p (result, SET_DEST (PATTERN (q))))
            continue;
          if (local && (!(other_base = pdp10_direct_affine_base (q))
                        || rtx_equal_p (base, other_base)))
            continue;
          /* Multiple inner occurrences already offer strength reduction
             a shared calculation.  Avoid changing the recurrence and
             extending the outer value across these uses. */
          if (use)
            {
              use = NULL_RTX;
              break;
            }
          use = q;
        }
      if (!use)
        continue;
      if (!visited)
        {
          visited = sbitmap_alloc (n_basic_blocks);
          work = (basic_block *) xmalloc (n_basic_blocks * sizeof (*work));
        }
      if (pdp10_affine_available (p, use, XEXP (expr, 0), result,
                                  visited, work)
          && validate_change (use, &SET_SRC (PATTERN (use)), result, 0)
          && gcse_file)
        fprintf (gcse_file, "Reuse nested affine product %d at %d\n",
                 INSN_UID (p), INSN_UID (use));
    }
  if (visited)
    {
      sbitmap_free (visited);
      free (work);
    }
}

/* A scalar byte-store region has no loaded data competing with the
   address carrier.  Inspect the actual RTL, not source types. */
static int
pdp10_has_memory_reference (rtx *x, void *data ATTRIBUTE_UNUSED)
{
  return *x && GET_CODE (*x) == MEM;
}

int
pdp10_byte_store_region (rtx first, rtx last)
{
  rtx p, set;
  int stores = 0, selectors = 0;
  for (p = first; p && p != last; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN
          || (GET_CODE (p) == NOTE
              && NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG))
        return 0;
      if (!INSN_P (p))
        continue;
      if (GET_CODE (p) == INSN
          && (recog_memoized (p) == CODE_FOR_pdp10_symbolic_native9_destructive
              || recog_memoized (p) == CODE_FOR_pdp10_symbolic_native9_scratch))
        ++selectors;
      set = single_set (p);
      if (set && GET_CODE (PATTERN (p)) == SET
          && GET_CODE (SET_DEST (set)) == MEM
          && GET_MODE (SET_DEST (set)) == QImode
          && !for_each_rtx (&XEXP (SET_DEST (set), 0),
                            pdp10_has_memory_reference, NULL)
          && !for_each_rtx (&SET_SRC (set), pdp10_has_memory_reference, NULL))
        ++stores;
      else if (for_each_rtx (&PATTERN (p), pdp10_has_memory_reference, NULL))
        return 0;
    }
  return stores > 1 && selectors > 0;
}

/* Recover the input of a destructive native9 selector from its private
   index copy.  The caller confines the search to one basic block. */
static rtx
pdp10_native9_copy_source (rtx insn, rtx head, rtx *copy)
{
  rtx set, index, prev, move;
  if (GET_CODE (insn) != INSN
      || recog_memoized (insn) != CODE_FOR_pdp10_symbolic_native9_destructive)
    return NULL_RTX;
  set = single_set (insn);
  if (!set)
    return NULL_RTX;
  index = XVECEXP (SET_SRC (set), 0, 0);
  prev = PREV_INSN (insn);
  while (prev && prev != head && GET_CODE (prev) == NOTE)
    prev = PREV_INSN (prev);
  if (!prev || prev == head || GET_CODE (prev) != INSN
      || !(move = single_set (prev))
      || GET_CODE (PATTERN (prev)) != SET
      || !rtx_equal_p (SET_DEST (move), index)
      || !REG_P (SET_SRC (move)) || !REG_P (index)
      || REGNO (index) < FIRST_PSEUDO_REGISTER
      || REGNO (SET_SRC (move)) < FIRST_PSEUDO_REGISTER
      || rtx_equal_p (index, SET_SRC (move)))
    return NULL_RTX;
  *copy = prev;
  return SET_SRC (move);
}

/* Match another selector with the same original index and origin.
   Availability of the result is checked separately on the CFG. */
static int
pdp10_matching_selector (rtx insn, rtx source, rtx expr)
{
  basic_block bb;
  rtx copy, input, other;
  if (GET_CODE (insn) != INSN || REG_NOTES (insn)
      || !(bb = BLOCK_FOR_INSN (insn))
      || !(input = pdp10_native9_copy_source (insn, bb->head, &copy))
      || !rtx_equal_p (source, input))
    return 0;
  other = SET_SRC (single_set (insn));
  return (rtx_equal_p (XVECEXP (expr, 0, 1), XVECEXP (other, 0, 1))
          && rtx_equal_p (XVECEXP (expr, 0, 2), XVECEXP (other, 0, 2)));
}

/* Shared with the size PRE profitability bound below. */
#define PDP10_NATIVE9_PRE_MIN_DELETIONS 8

/* Expose a substantial repeated destructive-selector chain as pure
   expressions to GCSE.  A private index clobber conceals equality
   from PRE, although the original index, symbol and table suffice
   to reconstruct the pointer.  A long chain can pay for a saved
   accumulator, as in the size PRE profitability rule.  Keep the
   destructive form for isolated and short chains.  This changes
   representation only; GCSE still proves every actual reuse. */
static void
pdp10_expose_repeated_native9 (rtx first)
{
  rtx p, q, end, source, copy, set, expr, oldcopy;
  basic_block bb;
  int count, calls, last_calls, budget;
  if (!pdp10_pdp6_speed_active () || optimize < 2)
    return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) != INSN || REG_NOTES (p)
          || !(bb = BLOCK_FOR_INSN (p))
          || !(source = pdp10_native9_copy_source (p, bb->head, &copy)))
        continue;
      set = single_set (p);
      expr = SET_SRC (set);
      count = 1; calls = last_calls = 0; budget = 1024;
      for (q = NEXT_INSN (p); q && budget-- > 0; q = NEXT_INSN (q))
        {
          if (INSN_P (q) && reg_set_p (source, q))
            break;
          if (GET_CODE (q) == CALL_INSN) ++calls;
          /* Multiple selectors within one call-free region can be
             locally eliminated already.  Count only new regions,
             so a short call chain cannot inflate the saving. */
          if (calls != last_calls && pdp10_matching_selector (q, source, expr))
            {
              ++count;
              last_calls = calls;
            }
        }
      if (count <= PDP10_NATIVE9_PRE_MIN_DELETIONS
          || last_calls > 2 * (count - 1) - 3)
        continue;
      end = q;
      for (q = p; q != end; q = NEXT_INSN (q))
        {
          if (!pdp10_matching_selector (q, source, expr)) continue;
          set = single_set (q);
          oldcopy = SET_SRC (set);
          if (validate_change (q, &PATTERN (q),
                  gen_pdp10_symbolic_native9_scratch (SET_DEST (set), source,
                      XVECEXP (oldcopy, 0, 1), XVECEXP (oldcopy, 0, 2)), 0)
              && gcse_file)
            fprintf (gcse_file, "Expose repeated native9 selector at %d\n",
                     INSN_UID (q));
        }
    }
}

/* Find a third identical selector in the same call-free region.  Use
   the same bounded all-path availability proof as for the second use. */
static rtx
pdp10_next_available_selector (rtx def, rtx use, rtx source, rtx result,
                               rtx expr, sbitmap visited, basic_block *work)
{
  rtx p;
  int budget = 128;
  for (p = NEXT_INSN (use); p && budget-- > 0; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN
          || (INSN_P (p) && (reg_set_p (source, p) || reg_set_p (result, p))))
        return NULL_RTX;
      if (pdp10_matching_selector (p, source, expr)
          && pdp10_affine_available (def, p, source, result, visited, work))
        return p;
    }
  return NULL_RTX;
}

/* A short region containing one ordinary byte read and no other
   memory reference leaves less pressure than a volatile read or a
   compound value.  Permit a second selector in the sole fallthrough
   successor of the defining block when this region is available. */
static int
pdp10_selector_read_region (rtx def, rtx use, basic_block pred,
                            basic_block bb)
{
  rtx p, set;
  int reads = 0;
  if (!bb->pred || bb->pred->pred_next || bb->pred->src != pred
      || !(bb->pred->flags & EDGE_FALLTHRU)) return 0;
  for (p = NEXT_INSN (def); p && p != use; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN) return 0;
      if (!INSN_P (p)) continue;
      if (!for_each_rtx (&PATTERN (p), pdp10_has_memory_reference, NULL))
        continue;
      set = single_set (p);
      if (!set || GET_CODE (PATTERN (p)) != SET
          || !REG_P (SET_DEST (set)) || GET_CODE (SET_SRC (set)) != MEM
          || GET_MODE (SET_SRC (set)) != QImode
          || MEM_VOLATILE_P (SET_SRC (set)) || ++reads != 1)
        return 0;
    }
  return p == use && reads == 1;
}

/* Reuse an identical symbolic pointer without extending its lifetime
   across a call.  The existing affine availability walk also handles
   pure selectors: all incoming paths must reach the original pointer
   with both its index and result unchanged.  Leave private index copies
   to ordinary DCE.  Bound the search and use one reusable worklist. */
static void
pdp10_reuse_local_selector (rtx first)
{
  rtx p, q, copy, source, set, expr, oldcopy, oldsource, oldset, other;
  rtx result, next;
  basic_block bb, pred;
  sbitmap visited = NULL;
  basic_block *work = NULL;
  int budget, calls = 0, loops = 0;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2 || optimize_size
      || !pdp10_pdp6_speed_active ()) return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == NOTE && NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
        loops = 1;
      if (GET_CODE (p) == CALL_INSN) calls = 1;
    }
  if (!calls) return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) != INSN || REG_NOTES (p)
          || !(bb = BLOCK_FOR_INSN (p))
          || !(source = pdp10_native9_copy_source (p, bb->head, &copy)))
        continue;
      set = single_set (p); expr = SET_SRC (set);
      budget = 128;
      for (q = PREV_INSN (copy); q && budget-- > 0; q = PREV_INSN (q))
        {
          if (GET_CODE (q) == CALL_INSN) break;
          if (GET_CODE (q) != INSN || !(pred = BLOCK_FOR_INSN (q))) continue;
          oldsource = pdp10_native9_copy_source (q, pred->head, &oldcopy);
          if (!oldsource || !rtx_equal_p (source, oldsource)) continue;
          oldset = single_set (q); other = SET_SRC (oldset);
          result = SET_DEST (oldset);
          if (!REG_P (result) || REGNO (result) < FIRST_PSEUDO_REGISTER
              || reg_overlap_mentioned_p (source, result)
              || !rtx_equal_p (XVECEXP (expr, 0, 1), XVECEXP (other, 0, 1))
              || !rtx_equal_p (XVECEXP (expr, 0, 2), XVECEXP (other, 0, 2)))
            continue;
          if (!visited)
            {
              visited = sbitmap_alloc (n_basic_blocks);
              work = (basic_block *) xmalloc (n_basic_blocks * sizeof (*work));
            }
          if (!pdp10_affine_available (q, p, source, result, visited, work))
            continue;
          /* In loops, require another available identical selector before
             extending the original pointer's live range.  A single saved
             selector can cost a spill and an extra stack slot.  Keep the
             already accepted loop-free rule unchanged. */
          if (loops)
            {
              next = pdp10_next_available_selector (q, p, source, result,
                                                     expr, visited, work);
              if (!next)
                {
                  if (pdp10_selector_read_region (q, p, pred, bb)
                      && validate_change (p, &PATTERN (p),
                           gen_rtx_SET (VOIDmode, SET_DEST (set), result), 0))
                    break;
                  continue;
                }
              /* Rewrite both uses as one validated change group. */
              validate_change (p, &PATTERN (p),
                    gen_rtx_SET (VOIDmode, SET_DEST (set), result), 1);
              validate_change (next, &PATTERN (next),
                    gen_rtx_SET (VOIDmode, SET_DEST (single_set (next)), result), 1);
              if (apply_change_group ()) break;
            }
          else if (validate_change (p, &PATTERN (p),
                    gen_rtx_SET (VOIDmode, SET_DEST (set), result), 0))
            break;
        }
    }
  if (visited)
    {
      sbitmap_free (visited);
      free (work);
    }
}

/* The destructive selector computes a pure pointer from the original
   index and two immutable symbolic operands.  Reuse an available
   earlier result instead of reconstructing it.  Keep the original
   destructive expansion for single uses and leave the dead private
   copy to ordinary dead-code elimination.  Never cross a call or a
   control-flow boundary, or reuse a modified index or result. */
static void
pdp10_reuse_native9_pointer (void)
{
  int i;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2 || optimize_size
      || !pdp10_pdp6_speed_active ())
    return;
  for (i = 0; i < n_basic_blocks; ++i)
    {
      basic_block bb = BASIC_BLOCK (i);
      rtx insn, last = NEXT_INSN (bb->end);
      edge e;
      for (e = bb->succ; e && e->dest != bb; e = e->succ_next)
        ;
      if (!e || !pdp10_byte_store_region (bb->head, last))
        continue;
      for (insn = bb->head; insn != last; insn = NEXT_INSN (insn))
        {
          rtx copy, source, prev, oldcopy, oldsource, set, oldset;
          rtx result, expr, oldexpr;
          int distance = 0;
          if (GET_CODE (insn) != INSN || REG_NOTES (insn)
              || !(source = pdp10_native9_copy_source (insn, bb->head, &copy))
              || copy == bb->head)
            continue;
          set = single_set (insn);
          expr = SET_SRC (set);
          for (prev = PREV_INSN (copy); prev && prev != bb->head;
               prev = PREV_INSN (prev))
            {
              if (GET_CODE (prev) == CALL_INSN
                  || GET_CODE (prev) == JUMP_INSN
                  || GET_CODE (prev) == CODE_LABEL
                  || GET_CODE (prev) == BARRIER || ++distance > 40)
                break;
              if (INSN_P (prev) && reg_set_p (source, prev))
                break;
              oldsource = pdp10_native9_copy_source (prev, bb->head, &oldcopy);
              if (!oldsource || oldcopy == bb->head
                  || !rtx_equal_p (source, oldsource))
                continue;
              oldset = single_set (prev);
              oldexpr = SET_SRC (oldset);
              result = SET_DEST (oldset);
              if (!REG_P (result) || REGNO (result) < FIRST_PSEUDO_REGISTER
                  || !rtx_equal_p (XVECEXP (expr, 0, 1),
                                   XVECEXP (oldexpr, 0, 1))
                  || !rtx_equal_p (XVECEXP (expr, 0, 2),
                                   XVECEXP (oldexpr, 0, 2))
                  || reg_set_between_p (source, oldcopy, copy)
                  || reg_set_between_p (result, prev, insn))
                continue;
              if (validate_change (insn, &PATTERN (insn),
                                   gen_rtx_SET (VOIDmode, SET_DEST (set),
                                                result), 0))
                break;
            }
        }
    }
}

/* A read-only check block can use a pointer computed by its unique
   fallthrough predecessor.  Do not extend the optimization across
   calls, stores, volatile accesses or unrelated memory operands. */
static int
pdp10_byte_read_check (basic_block bb)
{
  rtx p, set, mem;
  int loads = 0;
  if (!any_condjump_p (bb->end) || !bb->succ || !bb->succ->succ_next
      || bb->succ->succ_next->succ_next) return 0;
  for (p = bb->head; ; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN) return 0;
      if (INSN_P (p)
          && for_each_rtx (&PATTERN (p), pdp10_has_memory_reference, NULL))
        {
          set = single_set (p);
          if (!set || GET_CODE (PATTERN (p)) != SET
              || !REG_P (SET_DEST (set))) return 0;
          mem = SET_SRC (set);
          if (GET_CODE (mem) != MEM || GET_MODE (mem) != QImode
              || MEM_VOLATILE_P (mem) || !REG_P (XEXP (mem, 0))) return 0;
          ++loads;
        }
      if (p == bb->end) break;
    }
  return loads == 1;
}

/* The nondestructive selector needs no private index copy.  The same
   availability proof applies, provided its index is a pseudo. */
static rtx
pdp10_read_selector_source (rtx insn, rtx head, rtx *copy)
{
  rtx set, index;
  if (optimize_size && GET_CODE (insn) == INSN
      && recog_memoized (insn) == CODE_FOR_pdp10_symbolic_native9_scratch
      && (set = single_set (insn)))
    {
      index = XVECEXP (SET_SRC (set), 0, 0);
      if (!REG_P (index) || REGNO (index) < FIRST_PSEUDO_REGISTER)
        return NULL_RTX;
      *copy = insn;
      return index;
    }
  return pdp10_native9_copy_source (insn, head, copy);
}

/* The original index and the previously computed pure pointer must
   remain unchanged along the only incoming path.  A common failure
   edge bounds the lifetime extension to a short straight check chain.
   Reuse the existing destructive-selector recognition and DCE. */
static void
pdp10_reuse_read_selector (void)
{
  int i;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2
      || (!optimize_size && !pdp10_pdp6_speed_active ())) return;
  for (i = 0; i < n_basic_blocks; ++i)
    {
      basic_block bb = BASIC_BLOCK (i), cur, pred, failure;
      rtx insn, copy, source, prev, oldcopy, oldsource, set, oldset;
      rtx expr, oldexpr, result;
      edge e, f;
      int depth, distance;
      if (!pdp10_byte_read_check (bb)) continue;
      for (insn = bb->head; ; insn = NEXT_INSN (insn))
        {
          if (GET_CODE (insn) == INSN && !REG_NOTES (insn)
              && (source = pdp10_read_selector_source (insn, bb->head, &copy)))
            {
              set = single_set (insn); expr = SET_SRC (set);
              cur = bb; distance = 0; failure = NULL;
              for (depth = 0; depth < 2; ++depth)
                {
                  e = cur->pred;
                  if (!e || e->pred_next || !(e->flags & EDGE_FALLTHRU)
                      || (e->flags & EDGE_COMPLEX)) break;
                  pred = e->src;
                  if (pred == ENTRY_BLOCK_PTR || pred->index + 1 != cur->index
                      || !pdp10_byte_read_check (pred)) break;
                  f = pred->succ == e ? pred->succ->succ_next : pred->succ;
                  if (!f || f == e || (f->flags & EDGE_COMPLEX)) break;
                  if (failure && f->dest != failure) break;
                  failure = f->dest;
                  for (f = cur->succ; f && f->dest != failure; f = f->succ_next)
                    ;
                  if (!f || (f->flags & EDGE_COMPLEX)) break;
                  for (prev = pred->end; prev != pred->head; prev = PREV_INSN (prev))
                    {
                      if (++distance > 64 || (INSN_P (prev) && reg_set_p (source, prev)))
                        goto next;
                      oldsource = pdp10_read_selector_source (prev, pred->head, &oldcopy);
                      if (!oldsource || !rtx_equal_p (source, oldsource)) continue;
                      oldset = single_set (prev); oldexpr = SET_SRC (oldset);
                      result = SET_DEST (oldset);
                      if (recog_memoized (prev) != recog_memoized (insn)
                          || !REG_P (result) || REGNO (result) < FIRST_PSEUDO_REGISTER
                          || !rtx_equal_p (XVECEXP (expr, 0, 1), XVECEXP (oldexpr, 0, 1))
                          || !rtx_equal_p (XVECEXP (expr, 0, 2), XVECEXP (oldexpr, 0, 2))
                          || reg_set_between_p (source, oldcopy, copy)
                          || reg_set_between_p (result, prev, insn)) continue;
                      if (validate_change (insn, &PATTERN (insn),
                            gen_rtx_SET (VOIDmode, SET_DEST (set), result), 0))
                        goto next;
                    }
                  cur = pred;
                }
            }
        next:
          if (insn == bb->end) break;
        }
    }
}

struct pdp10_frame_slice
{
  rtx insn, reg, frame;
};

/* Substitute only a physical memory coordinate, preserving the MEM's
   mode, volatility and alias attributes.  A numeric use of the masked
   pointer is not a frame address and must not be changed. */
static int
pdp10_frame_slice_use (rtx *loc, void *data)
{
  struct pdp10_frame_slice *slice = (struct pdp10_frame_slice *) data;
  rtx x = *loc, addr, replacement;
  if (!x || !reg_mentioned_p (slice->reg, x)) return -1;
  if (GET_CODE (x) == MEM)
    {
      /* Only native physical word accesses have this address form. */
      if (GET_MODE (x) != SImode || MEM_VOLATILE_P (x)) return 1;
      addr = XEXP (x, 0);
      if (rtx_equal_p (addr, slice->reg))
        replacement = copy_rtx (slice->frame);
      else if (GET_CODE (addr) == PLUS
               && rtx_equal_p (XEXP (addr, 0), slice->reg)
               && GET_CODE (XEXP (addr, 1)) == CONST_INT)
        replacement = plus_constant (copy_rtx (slice->frame),
                                     INTVAL (XEXP (addr, 1)));
      else return 1;
      if (!memory_address_p (GET_MODE (x), replacement)) return 1;
      if (!validate_change (slice->insn, loc,
                            replace_equiv_address_nv (x, replacement), 1))
        return 1;
      return -1;
    }
  if (REG_P (x)) return 1;
  return 0;
}

/* The decoded address must be a private pseudo with a single definition.
   Replace only its memory uses; any other mention cancels the group. */
static int
pdp10_direct_frame_slice (rtx first, rtx def, rtx frame, basic_block bb)
{
  struct pdp10_frame_slice slice;
  rtx p;
  int seen = 0, budget = 2048;
  slice.reg = SET_DEST (PATTERN (def));
  slice.frame = XVECEXP (frame, 0, 0);
  if (!REG_P (slice.reg) || REGNO (slice.reg) < FIRST_PSEUDO_REGISTER
      || GET_MODE (slice.reg) != Pmode) return 0;
  for (p = first; p && budget-- > 0; p = NEXT_INSN (p))
    {
      if (p == def) { seen = 1; continue; }
      if (!INSN_P (p)) continue;
      if (reg_set_p (slice.reg, p)
          || reg_mentioned_p (slice.reg, REG_NOTES (p))
          || (GET_CODE (p) == CALL_INSN
              && reg_mentioned_p (slice.reg, CALL_INSN_FUNCTION_USAGE (p))))
        return 0;
      if (!reg_mentioned_p (slice.reg, PATTERN (p))) continue;
      slice.insn = p;
      if (!seen || (bb && BLOCK_FOR_INSN (p) != bb)
          || for_each_rtx (&PATTERN (p), pdp10_frame_slice_use, &slice))
        return 0;
    }
  return p == NULL_RTX;
}

/* GCSE can rematerialize a frame coordinate for local word reads and
   writes.  If that private pseudo is used exclusively as a physical
   address in the defining block, fold the frame coordinate directly
   into those MEMs.  Unlike a numeric use of the masked pointer, the
   native effective address has the same low half.  Run after CSE2,
   before life analysis, to avoid another reload or saved accumulator. */
void
pdp10_fold_local_frame_mem (rtx first)
{
  rtx p, q, set, dst, x, base;
  basic_block bb;
  int k, changed = 0;

  if (!(TARGET_166 || TARGET_KA10) || TARGET_EXTENDED || !optimize_size
      || current_function_calls_alloca || current_function_calls_setjmp
      || current_function_has_nonlocal_label || current_function_has_nonlocal_goto
      || flag_non_call_exceptions || !basic_block_for_insn)
    return;
  for (p = first; p; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != SET
          || !(bb = BLOCK_FOR_INSN (p)))
        continue;
      set = PATTERN (p); dst = SET_DEST (set); x = SET_SRC (set);
      if (!REG_P (dst) || GET_MODE (dst) != Pmode
          || REGNO (dst) < FIRST_PSEUDO_REGISTER || REG_USERVAR_P (dst)
          || !pdp10_reload_frame_address (x))
        continue;
      base = XVECEXP (x, 0, 0);
      if (GET_CODE (base) == PLUS) base = XEXP (base, 0);
      /* Do not replace an address computed before an explicit frame
         modification (including inline asm or a call clobber). */
      for (q = NEXT_INSN (p); q && q != NEXT_INSN (bb->end); q = NEXT_INSN (q))
        if (INSN_P (q)
            && (reg_set_p (base, q) || FIND_REG_INC_NOTE (q, base)))
          break;
      if (q != NEXT_INSN (bb->end)) continue;
      k = num_validated_changes ();
      if (!pdp10_direct_frame_slice (first, p, x, bb))
        { cancel_changes (k); continue; }
      if (num_validated_changes () > k && apply_change_group ())
        {
          changed = 1;
          if (rtl_dump_file)
            fprintf (rtl_dump_file, "Fold local frame memory %d\n", INSN_UID (p));
        }
    }
  if (changed)
    reg_scan (first, max_reg_num (), 0);
}

/* Recover the invariant word address and selector of a local frame
   byte pointer initialized in the entry block.  A one-byte advance
   from byte zero stays in the same word.  Fold its immediately
   following address and position decodes, not any memory access.
   The original pointer remains available for all other uses. */
static void
pdp10_frame_byte_origin (rtx first)
{
  basic_block bb;
  rtx p, q, set, ptr, mask, x, frame, a, b, sa, sb, advance;
  int budget, k;
  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2
      || current_function_calls_alloca || current_function_calls_setjmp
      || current_function_has_nonlocal_label || current_function_has_nonlocal_goto)
    return;
  bb = BASIC_BLOCK (0);
  if (!bb->pred || bb->pred->pred_next || bb->pred->src != ENTRY_BLOCK_PTR)
    return;
  for (p = bb->head; p != NEXT_INSN (bb->end); p = NEXT_INSN (p))
    {
      if (GET_CODE (p) != INSN || GET_CODE (PATTERN (p)) != SET)
        continue;
      set = PATTERN (p); ptr = SET_DEST (set); x = SET_SRC (set);
      if (!REG_P (ptr) || GET_MODE (ptr) != Pmode
          || REGNO (ptr) < FIRST_PSEUDO_REGISTER || !REG_POINTER (ptr)
          || GET_CODE (x) != IOR || !REG_P (XEXP (x, 0))
          || XEXP (x, 1) != GEN_INT (((HOST_WIDE_INT) 27 << 30)
                                    | ((HOST_WIDE_INT) 9 << 24)))
        continue;
      mask = XEXP (x, 0);
      if (GET_MODE (mask) != Pmode
          || REGNO (mask) < FIRST_PSEUDO_REGISTER) continue;
      a = prev_nonnote_insn (p);
      if (!a || GET_CODE (a) != INSN || BLOCK_FOR_INSN (a) != bb
          || GET_CODE (PATTERN (a)) != SET)
        continue;
      sa = PATTERN (a); x = SET_SRC (sa);
      if (!rtx_equal_p (SET_DEST (sa), mask) || GET_CODE (x) != AND
          || XEXP (x, 1) != GEN_INT (0777777) || !REG_P (XEXP (x, 0)))
        continue;
      mask = XEXP (x, 0);
      if (GET_MODE (mask) != Pmode
          || REGNO (mask) < FIRST_PSEUDO_REGISTER) continue;
      b = prev_nonnote_insn (a);
      /* CSE can leave a redundant copy before the low-half mask. */
      if (b && GET_CODE (b) == INSN && BLOCK_FOR_INSN (b) == bb
          && GET_CODE (PATTERN (b)) == SET
          && rtx_equal_p (SET_SRC (PATTERN (b)), mask)
          && REG_P (SET_DEST (PATTERN (b)))
          && REGNO (SET_DEST (PATTERN (b))) >= FIRST_PSEUDO_REGISTER
          && !rtx_equal_p (SET_DEST (PATTERN (b)), mask))
        b = prev_nonnote_insn (b);
      if (!b || GET_CODE (b) != INSN || BLOCK_FOR_INSN (b) != bb
          || GET_CODE (PATTERN (b)) != SET
          || !rtx_equal_p (SET_DEST (PATTERN (b)), mask)
          || !pdp10_reload_frame_address (SET_SRC (PATTERN (b))))
        continue;
      frame = SET_SRC (PATTERN (b));
      /* The entry definition dominates the function.  Check that its
         pseudo is never assigned again, including implicit clobbers.
         Bound compile-time work and leave larger functions unchanged. */
      budget = 2048;
      for (q = first; q && budget-- > 0; q = NEXT_INSN (q))
        if (q != p && INSN_P (q) && reg_set_p (ptr, q)) break;
      if (q) continue;
      for (q = NEXT_INSN (p); q; q = NEXT_INSN (q))
        {
          if (GET_CODE (q) != INSN || GET_CODE (PATTERN (q)) != SET)
            continue;
          set = PATTERN (q); advance = SET_DEST (set); x = SET_SRC (set);
          if (!REG_P (advance) || GET_MODE (advance) != Pmode
              || REGNO (advance) < FIRST_PSEUDO_REGISTER
              || rtx_equal_p (advance, ptr) || GET_CODE (x) != UNSPEC
              || XINT (x, 1) != UNSPEC_ADJBP || XVECLEN (x, 0) != 2
              || !rtx_equal_p (XVECEXP (x, 0, 0), ptr)
              || XVECEXP (x, 0, 1) != const1_rtx)
            continue;
          a = next_nonnote_insn (q); b = a ? next_nonnote_insn (a) : NULL_RTX;
          if (!a || !b || GET_CODE (a) != INSN || GET_CODE (b) != INSN
              || BLOCK_FOR_INSN (a) != BLOCK_FOR_INSN (q)
              || BLOCK_FOR_INSN (b) != BLOCK_FOR_INSN (q)
              || REG_NOTES (a) || REG_NOTES (b)
              || GET_CODE (PATTERN (a)) != SET || GET_CODE (PATTERN (b)) != SET)
            continue;
          sa = PATTERN (a); sb = PATTERN (b); x = SET_SRC (sa);
          if (!REG_P (SET_DEST (sa)) || rtx_equal_p (SET_DEST (sa), advance)
              || GET_CODE (x) != AND || !rtx_equal_p (XEXP (x, 0), advance)
              || XEXP (x, 1) != GEN_INT (0777777))
            continue;
          x = SET_SRC (sb);
          if (!REG_P (SET_DEST (sb)) || GET_CODE (x) != LSHIFTRT
              || !rtx_equal_p (XEXP (x, 0), advance)
              || GET_CODE (XEXP (x, 1)) != NEG
              || XEXP (XEXP (x, 1), 0) != GEN_INT (-30))
            continue;
          k = num_validated_changes ();
          if (!pdp10_direct_frame_slice (first, a, frame, NULL)
              || !validate_change (a, &SET_SRC (sa), copy_rtx (frame), 1)
              || !validate_change (b, &SET_SRC (sb), GEN_INT (18), 1))
            { cancel_changes (k); continue; }
          if (apply_change_group () && gcse_file)
            fprintf (gcse_file, "Frame byte origin %d -> %d, %d\n",
                     INSN_UID (p), INSN_UID (a), INSN_UID (b));
        }
    }
}

int
gcse_main (f, file)
     rtx f;
     FILE *file;
{
  int changed, pass;
  /* Bytes used at start of pass.  */
  int initial_bytes_used;
  /* Maximum number of bytes used by a pass.  */
  int max_pass_bytes;
  /* Point to release obstack data from for each pass.  */
  char *gcse_obstack_bottom;

  /* Insertion of instructions on edges can create new basic blocks; we
     need the original basic block count so that we can properly deallocate
     arrays sized on the number of basic blocks originally in the cfg.  */
  int orig_bb_count;
  /* We do not construct an accurate cfg in functions which call
     setjmp, so just punt to be safe.  */
  if (current_function_calls_setjmp)
    return 0;
   
  /* Assume that we do not need to run jump optimizations after gcse.  */
  run_jump_opt_after_gcse = 0;

  /* For calling dump_foo fns from gdb.  */
  debug_stderr = stderr;
  gcse_file = file;

  /* Identify the basic block information for this function, including
     successors and predecessors.  */
  max_gcse_regno = max_reg_num ();

  if (file)
    dump_flow_info (file);

  orig_bb_count = n_basic_blocks;
  /* Return if there's nothing to do.  */
  if (n_basic_blocks <= 1)
    return 0;

  /* Trying to perform global optimizations on flow graphs which have
     a high connectivity will take a long time and is unlikely to be
     particularly useful.

     In normal circumstances a cfg should have about twice as many edges
     as blocks.  But we do not want to punish small functions which have
     a couple switch statements.  So we require a relatively large number
     of basic blocks and the ratio of edges to blocks to be high.  */
  if (n_basic_blocks > 1000 && n_edges / n_basic_blocks >= 20)
    {
      if (warn_disabled_optimization)
	warning ("GCSE disabled: %d > 1000 basic blocks and %d >= 20 edges/basic block",
		 n_basic_blocks, n_edges / n_basic_blocks);
      return 0;
    }

  /* If allocating memory for the cprop bitmap would take up too much
     storage it's better just to disable the optimization.  */
  if ((n_basic_blocks 
       * SBITMAP_SET_SIZE (max_gcse_regno)
       * sizeof (SBITMAP_ELT_TYPE)) > MAX_GCSE_MEMORY)
    {
      if (warn_disabled_optimization)
	warning ("GCSE disabled: %d basic blocks and %d registers",
		 n_basic_blocks, max_gcse_regno);

      return 0;
    }

  pdp10_frame_byte_origin (f);
  pdp10_complete_product (f);
  pdp10_small_residual_product (f);
  max_gcse_regno = max_reg_num ();
  pdp10_reuse_affine (f, 0);
  pdp10_reuse_affine (f, 1);
  pdp10_expose_repeated_native9 (f);
  pdp10_reuse_local_selector (f);
  pdp10_reuse_native9_pointer ();
  pdp10_reuse_read_selector ();
  if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2)
    {
      rtx p;
      for (p = f; p; p = NEXT_INSN (p))
        if (pdp10_reuse_adjusted_native9 (p) && gcse_file)
          fprintf (gcse_file, "Reuse adjusted native9 pointer at %d\n",
                   INSN_UID (p));
    }


  /* See what modes support reg/reg copy operations.  */
  if (! can_copy_init_p)
    {
      compute_can_copy ();
      can_copy_init_p = 1;
    }

  gcc_obstack_init (&gcse_obstack);
  bytes_used = 0;

  /* We need alias.  */
  init_alias_analysis ();
  /* Record where pseudo-registers are set.  This data is kept accurate
     during each pass.  ??? We could also record hard-reg information here
     [since it's unchanging], however it is currently done during hash table
     computation.

     It may be tempting to compute MEM set information here too, but MEM sets
     will be subject to code motion one day and thus we need to compute
     information about memory sets when we build the hash tables.  */

  alloc_reg_set_mem (max_gcse_regno);
  compute_sets (f);

  pass = 0;
  initial_bytes_used = bytes_used;
  max_pass_bytes = 0;
  gcse_obstack_bottom = gcse_alloc (1);
  changed = 1;
  while (changed && pass < MAX_GCSE_PASSES)
    {
      changed = 0;
      if (file)
	fprintf (file, "GCSE pass %d\n\n", pass + 1);

      /* Initialize bytes_used to the space for the pred/succ lists,
	 and the reg_set_table data.  */
      bytes_used = initial_bytes_used;

      /* Each pass may create new registers, so recalculate each time.  */
      max_gcse_regno = max_reg_num ();

      alloc_gcse_mem (f);

      /* Don't allow constant propagation to modify jumps
	 during this pass.  */
      changed = one_cprop_pass (pass + 1, 0);

      if (optimize_size)
	changed |= one_classic_gcse_pass (pass + 1);
      else
        {
	  changed |= one_pre_gcse_pass (pass + 1);
	  /* We may have just created new basic blocks.  Release and
	     recompute various things which are sized on the number of
	     basic blocks.  */
	  if (changed)
	    {
	      free_modify_mem_tables ();
	      modify_mem_list
		= (rtx *) gmalloc (n_basic_blocks * sizeof (rtx));
	      canon_modify_mem_list
		= (rtx *) gmalloc (n_basic_blocks * sizeof (rtx));
	      memset ((char *) modify_mem_list, 0, n_basic_blocks * sizeof (rtx));
	      memset ((char *) canon_modify_mem_list, 0, n_basic_blocks * sizeof (rtx));
	      orig_bb_count = n_basic_blocks;
	    }
	  free_reg_set_mem ();
	  alloc_reg_set_mem (max_reg_num ());
	  compute_sets (f);
	  run_jump_opt_after_gcse = 1;
	}

      if (max_pass_bytes < bytes_used)
	max_pass_bytes = bytes_used;

      /* Free up memory, then reallocate for code hoisting.  We can
	 not re-use the existing allocated memory because the tables
	 will not have info for the insns or registers created by
	 partial redundancy elimination.  */
      free_gcse_mem ();

      /* It does not make sense to run code hoisting unless we optimizing
	 for code size -- it rarely makes programs faster, and can make
	 them bigger if we did partial redundancy elimination (when optimizing
	 for space, we use a classic gcse algorithm instead of partial
	 redundancy algorithms).  */
      if (optimize_size)
        {
	  max_gcse_regno = max_reg_num ();
	  alloc_gcse_mem (f);
	  changed |= one_code_hoisting_pass ();
	  free_gcse_mem ();

	  if (max_pass_bytes < bytes_used)
	    max_pass_bytes = bytes_used;
        }

      if (file)
	{
	  fprintf (file, "\n");
	  fflush (file);
	}

      obstack_free (&gcse_obstack, gcse_obstack_bottom);
      pass++;
    }

  /* Keep the established size GCSE and hoisting results.  Add only
     the selected fully redundant expressions in one bounded PRE pass.
     Rebuild CUID and register-set data before using PRE. */
  if (optimize_size && TARGET_166 && !TARGET_EXTENDED)
    {
      int pre_changed;
      bytes_used = initial_bytes_used;
      max_gcse_regno = max_reg_num ();
      free_reg_set_mem ();
      alloc_reg_set_mem (max_gcse_regno);
      compute_sets (f);
      alloc_gcse_mem (f);
      pre_changed = one_pre_gcse_pass (pass + 1);
      if (max_pass_bytes < bytes_used)
        max_pass_bytes = bytes_used;
      free_gcse_mem ();
      obstack_free (&gcse_obstack, gcse_obstack_bottom);
      if (pre_changed)
        {
          free_reg_set_mem ();
          alloc_reg_set_mem (max_reg_num ());
          compute_sets (f);
          run_jump_opt_after_gcse = 1;
        }
    }

  /* Do one last pass of copy propagation, including cprop into
     conditional jumps.  */

  max_gcse_regno = max_reg_num ();
  alloc_gcse_mem (f);
  /* This time, go ahead and allow cprop to alter jumps.  */
  one_cprop_pass (pass + 1, 1);
  free_gcse_mem ();

  if (file)
    {
      fprintf (file, "GCSE of %s: %d basic blocks, ",
	       current_function_name, n_basic_blocks);
      fprintf (file, "%d pass%s, %d bytes\n\n",
	       pass, pass > 1 ? "es" : "", max_pass_bytes);
    }

  obstack_free (&gcse_obstack, NULL);
  free_reg_set_mem ();
  /* We are finished with alias.  */
  end_alias_analysis ();
  allocate_reg_info (max_reg_num (), FALSE, FALSE);

  if (!optimize_size && flag_gcse_sm)
    store_motion ();
  /* Record where pseudo-registers are set.  */
  return run_jump_opt_after_gcse;
}

/* Misc. utilities.  */

/* Compute which modes support reg/reg copy operations.  */

static void
compute_can_copy ()
{
  int i;
#ifndef AVOID_CCMODE_COPIES
  rtx reg, insn;
#endif
  memset (can_copy_p, 0, NUM_MACHINE_MODES);

  start_sequence ();
  for (i = 0; i < NUM_MACHINE_MODES; i++)
    if (GET_MODE_CLASS (i) == MODE_CC)
      {
#ifdef AVOID_CCMODE_COPIES
	can_copy_p[i] = 0;
#else
	reg = gen_rtx_REG ((enum machine_mode) i, LAST_VIRTUAL_REGISTER + 1);
	insn = emit_insn (gen_rtx_SET (VOIDmode, reg, reg));
	if (recog (PATTERN (insn), insn, NULL) >= 0)
	  can_copy_p[i] = 1;
#endif
      }
    else
      can_copy_p[i] = 1;

  end_sequence ();
}

/* Cover function to xmalloc to record bytes allocated.  */

static char *
gmalloc (size)
     unsigned int size;
{
  bytes_used += size;
  return xmalloc (size);
}

/* Obstack calls an allocator with a long size, not gmalloc's unsigned
   int argument.  Keep the accounting and call the matching allocator.  */
static void *
gmalloc_obstack (size)
     long size;
{
  bytes_used += size;
  return xmalloc_obstack (size);
}

/* Cover function to xrealloc.
   We don't record the additional size since we don't know it.
   It won't affect memory usage stats much anyway.  */

static char *
grealloc (ptr, size)
     char *ptr;
     unsigned int size;
{
  return xrealloc (ptr, size);
}

/* Cover function to obstack_alloc.
   We don't need to record the bytes allocated here since
   obstack_chunk_alloc is set to gmalloc.  */

static char *
gcse_alloc (size)
     unsigned long size;
{
  return (char *) obstack_alloc (&gcse_obstack, size);
}

/* Allocate memory for the cuid mapping array,
   and reg/memory set tracking tables.

   This is called at the start of each pass.  */

static void
alloc_gcse_mem (f)
     rtx f;
{
  int i, n;
  rtx insn;

  /* Find the largest UID and create a mapping from UIDs to CUIDs.
     CUIDs are like UIDs except they increase monotonically, have no gaps,
     and only apply to real insns.  */

  max_uid = get_max_uid ();
  n = (max_uid + 1) * sizeof (int);
  uid_cuid = (int *) gmalloc (n);
  memset ((char *) uid_cuid, 0, n);
  for (insn = f, i = 0; insn; insn = NEXT_INSN (insn))
    {
      if (INSN_P (insn))
	uid_cuid[INSN_UID (insn)] = i++;
      else
	uid_cuid[INSN_UID (insn)] = i;
    }

  /* Create a table mapping cuids to insns.  */

  max_cuid = i;
  n = (max_cuid + 1) * sizeof (rtx);
  cuid_insn = (rtx *) gmalloc (n);
  memset ((char *) cuid_insn, 0, n);
  for (insn = f, i = 0; insn; insn = NEXT_INSN (insn))
    if (INSN_P (insn))
      CUID_INSN (i++) = insn;

  /* Allocate vars to track sets of regs.  */
  reg_set_bitmap = BITMAP_XMALLOC ();

  /* Allocate vars to track sets of regs, memory per block.  */
  reg_set_in_block = (sbitmap *) sbitmap_vector_alloc (n_basic_blocks,
						       max_gcse_regno);
  /* Allocate array to keep a list of insns which modify memory in each
     basic block.  */
  modify_mem_list = (rtx *) gmalloc (n_basic_blocks * sizeof (rtx));
  canon_modify_mem_list = (rtx *) gmalloc (n_basic_blocks * sizeof (rtx));
  memset ((char *) modify_mem_list, 0, n_basic_blocks * sizeof (rtx));
  memset ((char *) canon_modify_mem_list, 0, n_basic_blocks * sizeof (rtx));
  modify_mem_list_set = BITMAP_XMALLOC ();
  canon_modify_mem_list_set = BITMAP_XMALLOC ();
}

/* Free memory allocated by alloc_gcse_mem.  */

static void
free_gcse_mem ()
{
  free (uid_cuid);
  free (cuid_insn);

  BITMAP_XFREE (reg_set_bitmap);

  sbitmap_vector_free (reg_set_in_block);
  free_modify_mem_tables ();
  BITMAP_XFREE (modify_mem_list_set);
  BITMAP_XFREE (canon_modify_mem_list_set);
}

/* Many of the global optimization algorithms work by solving dataflow
   equations for various expressions.  Initially, some local value is
   computed for each expression in each block.  Then, the values across the
   various blocks are combined (by following flow graph edges) to arrive at
   global values.  Conceptually, each set of equations is independent.  We
   may therefore solve all the equations in parallel, solve them one at a
   time, or pick any intermediate approach.

   When you're going to need N two-dimensional bitmaps, each X (say, the
   number of blocks) by Y (say, the number of expressions), call this
   function.  It's not important what X and Y represent; only that Y
   correspond to the things that can be done in parallel.  This function will
   return an appropriate chunking factor C; you should solve C sets of
   equations in parallel.  By going through this function, we can easily
   trade space against time; by solving fewer equations in parallel we use
   less space.  */

static int
get_bitmap_width (n, x, y)
     int n;
     int x;
     int y;
{
  /* It's not really worth figuring out *exactly* how much memory will
     be used by a particular choice.  The important thing is to get
     something approximately right.  */
  size_t max_bitmap_memory = 10 * 1024 * 1024;

  /* The number of bytes we'd use for a single column of minimum
     width.  */
  size_t column_size = n * x * sizeof (SBITMAP_ELT_TYPE);

  /* Often, it's reasonable just to solve all the equations in
     parallel.  */
  if (column_size * SBITMAP_SET_SIZE (y) <= max_bitmap_memory)
    return y;

  /* Otherwise, pick the largest width we can, without going over the
     limit.  */
  return SBITMAP_ELT_BITS * ((max_bitmap_memory + column_size - 1)
			     / column_size);
}

/* Compute the local properties of each recorded expression.

   Local properties are those that are defined by the block, irrespective of
   other blocks.

   An expression is transparent in a block if its operands are not modified
   in the block.

   An expression is computed (locally available) in a block if it is computed
   at least once and expression would contain the same value if the
   computation was moved to the end of the block.

   An expression is locally anticipatable in a block if it is computed at
   least once and expression would contain the same value if the computation
   was moved to the beginning of the block.

   We call this routine for cprop, pre and code hoisting.  They all compute
   basically the same information and thus can easily share this code.

   TRANSP, COMP, and ANTLOC are destination sbitmaps for recording local
   properties.  If NULL, then it is not necessary to compute or record that
   particular property.

   SETP controls which hash table to look at.  If zero, this routine looks at
   the expr hash table; if nonzero this routine looks at the set hash table.
   Additionally, TRANSP is computed as ~TRANSP, since this is really cprop's
   ABSALTERED.  */
 
static void
compute_local_properties (transp, comp, antloc, setp)
     sbitmap *transp;
     sbitmap *comp;
     sbitmap *antloc;
     int setp;
{
  unsigned int i, hash_table_size;
  struct expr **hash_table;
  
  /* Initialize any bitmaps that were passed in.  */
  if (transp)
    {
      if (setp)
	sbitmap_vector_zero (transp, n_basic_blocks);
      else
	sbitmap_vector_ones (transp, n_basic_blocks);
    }

  if (comp)
    sbitmap_vector_zero (comp, n_basic_blocks);
  if (antloc)
    sbitmap_vector_zero (antloc, n_basic_blocks);

  /* We use the same code for cprop, pre and hoisting.  For cprop
     we care about the set hash table, for pre and hoisting we
     care about the expr hash table.  */
  hash_table_size = setp ? set_hash_table_size : expr_hash_table_size;
  hash_table = setp ? set_hash_table : expr_hash_table;

  for (i = 0; i < hash_table_size; i++)
    {
      struct expr *expr;

      for (expr = hash_table[i]; expr != NULL; expr = expr->next_same_hash)
	{
	  int indx = expr->bitmap_index;
	  struct occr *occr;

	  /* The expression is transparent in this block if it is not killed.
	     We start by assuming all are transparent [none are killed], and
	     then reset the bits for those that are.  */
	  if (transp)
	    compute_transp (expr->expr, indx, transp, setp);

	  /* The occurrences recorded in antic_occr are exactly those that
	     we want to set to non-zero in ANTLOC.  */
	  if (antloc)
	    for (occr = expr->antic_occr; occr != NULL; occr = occr->next)
	      {
		SET_BIT (antloc[BLOCK_NUM (occr->insn)], indx);

		/* While we're scanning the table, this is a good place to
		   initialize this.  */
		occr->deleted_p = 0;
	      }

	  /* The occurrences recorded in avail_occr are exactly those that
	     we want to set to non-zero in COMP.  */
	  if (comp)
	    for (occr = expr->avail_occr; occr != NULL; occr = occr->next)
	      {
		SET_BIT (comp[BLOCK_NUM (occr->insn)], indx);

		/* While we're scanning the table, this is a good place to
		   initialize this.  */
		occr->copied_p = 0;
	      }

	  /* While we're scanning the table, this is a good place to
	     initialize this.  */
	  expr->reaching_reg = 0;
	}
    }
}

/* Register set information.

   `reg_set_table' records where each register is set or otherwise
   modified.  */

static struct obstack reg_set_obstack;

static void
alloc_reg_set_mem (n_regs)
     int n_regs;
{
  unsigned int n;

  reg_set_table_size = n_regs + REG_SET_TABLE_SLOP;
  n = reg_set_table_size * sizeof (struct reg_set *);
  reg_set_table = (struct reg_set **) gmalloc (n);
  memset ((char *) reg_set_table, 0, n);

  gcc_obstack_init (&reg_set_obstack);
}

static void
free_reg_set_mem ()
{
  free (reg_set_table);
  obstack_free (&reg_set_obstack, NULL);
}

/* Record REGNO in the reg_set table.  */

static void
record_one_set (regno, insn)
     int regno;
     rtx insn;
{
  /* Allocate a new reg_set element and link it onto the list.  */
  struct reg_set *new_reg_info;

  /* If the table isn't big enough, enlarge it.  */
  if (regno >= reg_set_table_size)
    {
      int new_size = regno + REG_SET_TABLE_SLOP;

      reg_set_table
	= (struct reg_set **) grealloc ((char *) reg_set_table,
					new_size * sizeof (struct reg_set *));
      memset ((char *) (reg_set_table + reg_set_table_size), 0,
	      (new_size - reg_set_table_size) * sizeof (struct reg_set *));
      reg_set_table_size = new_size;
    }

  new_reg_info = (struct reg_set *) obstack_alloc (&reg_set_obstack,
						   sizeof (struct reg_set));
  bytes_used += sizeof (struct reg_set);
  new_reg_info->insn = insn;
  new_reg_info->next = reg_set_table[regno];
  reg_set_table[regno] = new_reg_info;
}

/* Called from compute_sets via note_stores to handle one SET or CLOBBER in
   an insn.  The DATA is really the instruction in which the SET is
   occurring.  */

static void
record_set_info (dest, setter, data)
     rtx dest, setter ATTRIBUTE_UNUSED;
     void *data;
{
  rtx record_set_insn = (rtx) data;

  if (GET_CODE (dest) == REG && REGNO (dest) >= FIRST_PSEUDO_REGISTER)
    record_one_set (REGNO (dest), record_set_insn);
}

/* Scan the function and record each set of each pseudo-register.

   This is called once, at the start of the gcse pass.  See the comments for
   `reg_set_table' for further documenation.  */

static void
compute_sets (f)
     rtx f;
{
  rtx insn;

  for (insn = f; insn != 0; insn = NEXT_INSN (insn))
    if (INSN_P (insn))
      note_stores (PATTERN (insn), record_set_info, insn);
}

/* Hash table support.  */

/* For each register, the cuid of the first/last insn in the block
   that set it, or -1 if not set.  */
#define NEVER_SET -1

struct reg_avail_info
{
  int last_bb;
  int first_set;
  int last_set;
};

static struct reg_avail_info *reg_avail_info;
static int current_bb;


/* See whether X, the source of a set, is something we want to consider for
   GCSE.  */

static int
want_to_gcse_p (x)
     rtx x;
{
  static rtx test_insn = 0;
  int num_clobbers = 0;
  int icode;

  switch (GET_CODE (x))
    {
    case REG:
    case SUBREG:
    case CONST_INT:
    case CONST_DOUBLE:
    case CONST_VECTOR:
    case CALL:
      return 0;

    default:
      break;
    }

  /* If this is a valid operand, we are OK.  If it's VOIDmode, we aren't.  */
  if (general_operand (x, GET_MODE (x)))
    return 1;
  else if (GET_MODE (x) == VOIDmode)
    return 0;

  /* Otherwise, check if we can make a valid insn from it.  First initialize
     our test insn if we haven't already.  */
  if (test_insn == 0)
    {
      test_insn
	= make_insn_raw (gen_rtx_SET (VOIDmode,
				      gen_rtx_REG (word_mode,
						   FIRST_PSEUDO_REGISTER * 2),
				      const0_rtx));
      NEXT_INSN (test_insn) = PREV_INSN (test_insn) = 0;
      ggc_add_rtx_root (&test_insn, 1);
    }

  /* Now make an insn like the one we would make when GCSE'ing and see if
     valid.  */
  PUT_MODE (SET_DEST (PATTERN (test_insn)), GET_MODE (x));
  SET_SRC (PATTERN (test_insn)) = x;
  return ((icode = recog (PATTERN (test_insn), test_insn, &num_clobbers)) >= 0
	  && (num_clobbers == 0 || ! added_clobbers_hard_reg_p (icode)));
}

/* Return non-zero if the operands of expression X are unchanged from the
   start of INSN's basic block up to but not including INSN (if AVAIL_P == 0),
   or from INSN to the end of INSN's basic block (if AVAIL_P != 0).  */

static int
oprs_unchanged_p (x, insn, avail_p)
     rtx x, insn;
     int avail_p;
{
  int i, j;
  enum rtx_code code;
  const char *fmt;

  if (x == 0)
    return 1;

  code = GET_CODE (x);
  switch (code)
    {
    case REG:
      {
	struct reg_avail_info *info = &reg_avail_info[REGNO (x)];

	if (info->last_bb != current_bb)
	  return 1;
        if (avail_p)
	  return info->last_set < INSN_CUID (insn);
	else
	  return info->first_set >= INSN_CUID (insn);
      }

    case MEM:
      if (load_killed_in_block_p (BASIC_BLOCK (current_bb), INSN_CUID (insn),
				  x, avail_p))
	return 0;
      else
	return oprs_unchanged_p (XEXP (x, 0), insn, avail_p);

    case PRE_DEC:
    case PRE_INC:
    case POST_DEC:
    case POST_INC:
    case PRE_MODIFY:
    case POST_MODIFY:
      return 0;

    case PC:
    case CC0: /*FIXME*/
    case CONST:
    case CONST_INT:
    case CONST_DOUBLE:
    case CONST_VECTOR:
    case SYMBOL_REF:
    case LABEL_REF:
    case ADDR_VEC:
    case ADDR_DIFF_VEC:
      return 1;

    default:
      break;
    }

  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  /* If we are about to do the last recursive call needed at this
	     level, change it into iteration.  This function is called enough
	     to be worth it.  */
	  if (i == 0)
	    return oprs_unchanged_p (XEXP (x, i), insn, avail_p);

	  else if (! oprs_unchanged_p (XEXP (x, i), insn, avail_p))
	    return 0;
	}
      else if (fmt[i] == 'E')
	for (j = 0; j < XVECLEN (x, i); j++)
	  if (! oprs_unchanged_p (XVECEXP (x, i, j), insn, avail_p))
	    return 0;
    }

  return 1;
}

/* Used for communication between mems_conflict_for_gcse_p and
   load_killed_in_block_p.  Nonzero if mems_conflict_for_gcse_p finds a
   conflict between two memory references.  */
static int gcse_mems_conflict_p;

/* Used for communication between mems_conflict_for_gcse_p and
   load_killed_in_block_p.  A memory reference for a load instruction,
   mems_conflict_for_gcse_p will see if a memory store conflicts with
   this memory load.  */
static rtx gcse_mem_operand;

/* DEST is the output of an instruction.  If it is a memory reference, and
   possibly conflicts with the load found in gcse_mem_operand, then set
   gcse_mems_conflict_p to a nonzero value.  */

static void
mems_conflict_for_gcse_p (dest, setter, data)
     rtx dest, setter ATTRIBUTE_UNUSED;
     void *data ATTRIBUTE_UNUSED;
{
  while (GET_CODE (dest) == SUBREG
	 || GET_CODE (dest) == ZERO_EXTRACT
	 || GET_CODE (dest) == SIGN_EXTRACT
	 || GET_CODE (dest) == STRICT_LOW_PART)
    dest = XEXP (dest, 0);

  /* If DEST is not a MEM, then it will not conflict with the load.  Note
     that function calls are assumed to clobber memory, but are handled
     elsewhere.  */
  if (GET_CODE (dest) != MEM)
    return;

  /* If we are setting a MEM in our list of specially recognized MEMs,
     don't mark as killed this time.  */ 
  
  if (dest == gcse_mem_operand && pre_ldst_mems != NULL)
    {
      if (!find_rtx_in_ldst (dest))
	gcse_mems_conflict_p = 1;
      return;
    }

  if (true_dependence (dest, GET_MODE (dest), gcse_mem_operand,
		       rtx_addr_varies_p))
    gcse_mems_conflict_p = 1;
}

/* Return nonzero if the expression in X (a memory reference) is killed
   in block BB before or after the insn with the CUID in UID_LIMIT.
   AVAIL_P is nonzero for kills after UID_LIMIT, and zero for kills
   before UID_LIMIT.

   To check the entire block, set UID_LIMIT to max_uid + 1 and
   AVAIL_P to 0.  */

static int
load_killed_in_block_p (bb, uid_limit, x, avail_p)
     basic_block bb;
     int uid_limit;
     rtx x;
     int avail_p;
{
  rtx list_entry = modify_mem_list[bb->index];
  while (list_entry)
    {
      rtx setter;
      /* Ignore entries in the list that do not apply.  */
      if ((avail_p
	   && INSN_CUID (XEXP (list_entry, 0)) < uid_limit)
	  || (! avail_p
	      && INSN_CUID (XEXP (list_entry, 0)) > uid_limit))
	{
	  list_entry = XEXP (list_entry, 1);
	  continue;
	}

      setter = XEXP (list_entry, 0);

      /* If SETTER is a call everything is clobbered.  Note that calls
	 to pure functions are never put on the list, so we need not
	 worry about them.  */
      if (GET_CODE (setter) == CALL_INSN)
	return 1;

      /* SETTER must be an INSN of some kind that sets memory.  Call
	 note_stores to examine each hunk of memory that is modified. 

	 The note_stores interface is pretty limited, so we have to
	 communicate via global variables.  Yuk.  */
      gcse_mem_operand = x;
      gcse_mems_conflict_p = 0;
      note_stores (PATTERN (setter), mems_conflict_for_gcse_p, NULL);
      if (gcse_mems_conflict_p)
	return 1;
      list_entry = XEXP (list_entry, 1);
    }
  return 0;
}

/* Return non-zero if the operands of expression X are unchanged from
   the start of INSN's basic block up to but not including INSN.  */

static int
oprs_anticipatable_p (x, insn)
     rtx x, insn;
{
  return oprs_unchanged_p (x, insn, 0);
}

/* Return non-zero if the operands of expression X are unchanged from
   INSN to the end of INSN's basic block.  */

static int
oprs_available_p (x, insn)
     rtx x, insn;
{
  return oprs_unchanged_p (x, insn, 1);
}

/* Hash expression X.

   MODE is only used if X is a CONST_INT.  DO_NOT_RECORD_P is a boolean
   indicating if a volatile operand is found or if the expression contains
   something we don't want to insert in the table.

   ??? One might want to merge this with canon_hash.  Later.  */

static unsigned int
hash_expr (x, mode, do_not_record_p, hash_table_size)
     rtx x;
     enum machine_mode mode;
     int *do_not_record_p;
     int hash_table_size;
{
  unsigned int hash;

  *do_not_record_p = 0;

  hash = hash_expr_1 (x, mode, do_not_record_p);
  return hash % hash_table_size;
}

/* Hash a string.  Just add its bytes up.  */

static inline unsigned
hash_string_1 (ps)
     const char *ps;
{
  unsigned hash = 0;
  const unsigned char *p = (const unsigned char *) ps;
  
  if (p)
    while (*p)
      hash += *p++;

  return hash;
}

/* Subroutine of hash_expr to do the actual work.  */

static unsigned int
hash_expr_1 (x, mode, do_not_record_p)
     rtx x;
     enum machine_mode mode;
     int *do_not_record_p;
{
  int i, j;
  unsigned hash = 0;
  enum rtx_code code;
  const char *fmt;

  /* Used to turn recursion into iteration.  We can't rely on GCC's
     tail-recursion eliminatio since we need to keep accumulating values
     in HASH.  */

  if (x == 0)
    return hash;

 repeat:
  code = GET_CODE (x);
  switch (code)
    {
    case REG:
      hash += ((unsigned int) REG << 7) + REGNO (x);
      return hash;

    case CONST_INT:
      hash += (((unsigned int) CONST_INT << 7) + (unsigned int) mode
	       + (unsigned int) INTVAL (x));
      return hash;

    case CONST_DOUBLE:
      /* This is like the general case, except that it only counts
	 the integers representing the constant.  */
      hash += (unsigned int) code + (unsigned int) GET_MODE (x);
      if (GET_MODE (x) != VOIDmode)
	for (i = 2; i < GET_RTX_LENGTH (CONST_DOUBLE); i++)
	  hash += (unsigned int) XWINT (x, i);
      else
	hash += ((unsigned int) CONST_DOUBLE_LOW (x)
		 + (unsigned int) CONST_DOUBLE_HIGH (x));
      return hash;

    case CONST_VECTOR:
      {
	int units;
	rtx elt;

	units = CONST_VECTOR_NUNITS (x);

	for (i = 0; i < units; ++i)
	  {
	    elt = CONST_VECTOR_ELT (x, i);
	    hash += hash_expr_1 (elt, GET_MODE (elt), do_not_record_p);
	  }

	return hash;
      }

      /* Assume there is only one rtx object for any given label.  */
    case LABEL_REF:
      /* We don't hash on the address of the CODE_LABEL to avoid bootstrap
	 differences and differences between each stage's debugging dumps.  */
      hash += (((unsigned int) LABEL_REF << 7)
	       + CODE_LABEL_NUMBER (XEXP (x, 0)));
      return hash;

    case SYMBOL_REF:
      {
	/* Don't hash on the symbol's address to avoid bootstrap differences.
	   Different hash values may cause expressions to be recorded in
	   different orders and thus different registers to be used in the
	   final assembler.  This also avoids differences in the dump files
	   between various stages.  */
	unsigned int h = 0;
	const unsigned char *p = (const unsigned char *) XSTR (x, 0);

	while (*p)
	  h += (h << 7) + *p++; /* ??? revisit */

	hash += ((unsigned int) SYMBOL_REF << 7) + h;
	return hash;
      }

    case MEM:
      if (MEM_VOLATILE_P (x))
	{
	  *do_not_record_p = 1;
	  return 0;
	}

      hash += (unsigned int) MEM;
      hash += MEM_ALIAS_SET (x);
      x = XEXP (x, 0);
      goto repeat;

    case PRE_DEC:
    case PRE_INC:
    case POST_DEC:
    case POST_INC:
    case PC:
    case CC0:
    case CALL:
    case UNSPEC_VOLATILE:
      *do_not_record_p = 1;
      return 0;

    case ASM_OPERANDS:
      if (MEM_VOLATILE_P (x))
	{
	  *do_not_record_p = 1;
	  return 0;
	}
      else
	{
	  /* We don't want to take the filename and line into account.  */
	  hash += (unsigned) code + (unsigned) GET_MODE (x)
	    + hash_string_1 (ASM_OPERANDS_TEMPLATE (x))
	    + hash_string_1 (ASM_OPERANDS_OUTPUT_CONSTRAINT (x))
	    + (unsigned) ASM_OPERANDS_OUTPUT_IDX (x);

	  if (ASM_OPERANDS_INPUT_LENGTH (x))
	    {
	      for (i = 1; i < ASM_OPERANDS_INPUT_LENGTH (x); i++)
		{
		  hash += (hash_expr_1 (ASM_OPERANDS_INPUT (x, i),
					GET_MODE (ASM_OPERANDS_INPUT (x, i)),
					do_not_record_p)
			   + hash_string_1 (ASM_OPERANDS_INPUT_CONSTRAINT
					    (x, i)));
		}

	      hash += hash_string_1 (ASM_OPERANDS_INPUT_CONSTRAINT (x, 0));
	      x = ASM_OPERANDS_INPUT (x, 0);
	      mode = GET_MODE (x);
	      goto repeat;
	    }
	  return hash;
	}

    default:
      break;
    }

  hash += (unsigned) code + (unsigned) GET_MODE (x);
  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  /* If we are about to do the last recursive call
	     needed at this level, change it into iteration.
	     This function is called enough to be worth it.  */
	  if (i == 0)
	    {
	      x = XEXP (x, i);
	      goto repeat;
	    }

	  hash += hash_expr_1 (XEXP (x, i), 0, do_not_record_p);
	  if (*do_not_record_p)
	    return 0;
	}

      else if (fmt[i] == 'E')
	for (j = 0; j < XVECLEN (x, i); j++)
	  {
	    hash += hash_expr_1 (XVECEXP (x, i, j), 0, do_not_record_p);
	    if (*do_not_record_p)
	      return 0;
	  }

      else if (fmt[i] == 's')
	hash += hash_string_1 (XSTR (x, i));
      else if (fmt[i] == 'i')
	hash += (unsigned int) XINT (x, i);
      else
	abort ();
    }

  return hash;
}

/* Hash a set of register REGNO.

   Sets are hashed on the register that is set.  This simplifies the PRE copy
   propagation code.

   ??? May need to make things more elaborate.  Later, as necessary.  */

static unsigned int
hash_set (regno, hash_table_size)
     int regno;
     int hash_table_size;
{
  unsigned int hash;

  hash = regno;
  return hash % hash_table_size;
}

/* Return non-zero if exp1 is equivalent to exp2.
   ??? Borrowed from cse.c.  Might want to remerge with cse.c.  Later.  */

static int
expr_equiv_p (x, y)
     rtx x, y;
{
  int i, j;
  enum rtx_code code;
  const char *fmt;

  if (x == y)
    return 1;

  if (x == 0 || y == 0)
    return x == y;

  code = GET_CODE (x);
  if (code != GET_CODE (y))
    return 0;

  /* (MULT:SI x y) and (MULT:HI x y) are NOT equivalent.  */
  if (GET_MODE (x) != GET_MODE (y))
    return 0;

  switch (code)
    {
    case PC:
    case CC0:
      return x == y;

    case CONST_INT:
      return INTVAL (x) == INTVAL (y);

    case LABEL_REF:
      return XEXP (x, 0) == XEXP (y, 0);

    case SYMBOL_REF:
      return XSTR (x, 0) == XSTR (y, 0);

    case REG:
      return REGNO (x) == REGNO (y);

    case MEM:
      /* Can't merge two expressions in different alias sets, since we can
	 decide that the expression is transparent in a block when it isn't,
	 due to it being set with the different alias set.  */
      if (MEM_ALIAS_SET (x) != MEM_ALIAS_SET (y))
	return 0;
      break;

    /*  For commutative operations, check both orders.  */
    case PLUS:
    case MULT:
    case AND:
    case IOR:
    case XOR:
    case NE:
    case EQ:
      return ((expr_equiv_p (XEXP (x, 0), XEXP (y, 0))
	       && expr_equiv_p (XEXP (x, 1), XEXP (y, 1)))
	      || (expr_equiv_p (XEXP (x, 0), XEXP (y, 1))
		  && expr_equiv_p (XEXP (x, 1), XEXP (y, 0))));

    case ASM_OPERANDS:
      /* We don't use the generic code below because we want to
	 disregard filename and line numbers.  */

      /* A volatile asm isn't equivalent to any other.  */
      if (MEM_VOLATILE_P (x) || MEM_VOLATILE_P (y))
	return 0;

      if (GET_MODE (x) != GET_MODE (y)
	  || strcmp (ASM_OPERANDS_TEMPLATE (x), ASM_OPERANDS_TEMPLATE (y))
	  || strcmp (ASM_OPERANDS_OUTPUT_CONSTRAINT (x),
		     ASM_OPERANDS_OUTPUT_CONSTRAINT (y))
	  || ASM_OPERANDS_OUTPUT_IDX (x) != ASM_OPERANDS_OUTPUT_IDX (y)
	  || ASM_OPERANDS_INPUT_LENGTH (x) != ASM_OPERANDS_INPUT_LENGTH (y))
	return 0;

      if (ASM_OPERANDS_INPUT_LENGTH (x))
	{
	  for (i = ASM_OPERANDS_INPUT_LENGTH (x) - 1; i >= 0; i--)
	    if (! expr_equiv_p (ASM_OPERANDS_INPUT (x, i),
				ASM_OPERANDS_INPUT (y, i))
		|| strcmp (ASM_OPERANDS_INPUT_CONSTRAINT (x, i),
			   ASM_OPERANDS_INPUT_CONSTRAINT (y, i)))
	      return 0;
	}

      return 1;

    default:
      break;
    }

  /* Compare the elements.  If any pair of corresponding elements
     fail to match, return 0 for the whole thing.  */

  fmt = GET_RTX_FORMAT (code);
  for (i = GET_RTX_LENGTH (code) - 1; i >= 0; i--)
    {
      switch (fmt[i])
	{
	case 'e':
	  if (! expr_equiv_p (XEXP (x, i), XEXP (y, i)))
	    return 0;
	  break;

	case 'E':
	  if (XVECLEN (x, i) != XVECLEN (y, i))
	    return 0;
	  for (j = 0; j < XVECLEN (x, i); j++)
	    if (! expr_equiv_p (XVECEXP (x, i, j), XVECEXP (y, i, j)))
	      return 0;
	  break;

	case 's':
	  if (strcmp (XSTR (x, i), XSTR (y, i)))
	    return 0;
	  break;

	case 'i':
	  if (XINT (x, i) != XINT (y, i))
	    return 0;
	  break;

	case 'w':
	  if (XWINT (x, i) != XWINT (y, i))
	    return 0;
	break;

	case '0':
	  break;

	default:
	  abort ();
	}
    }

  return 1;
}

/* Insert expression X in INSN in the hash table.
   If it is already present, record it as the last occurrence in INSN's
   basic block.

   MODE is the mode of the value X is being stored into.
   It is only used if X is a CONST_INT.

   ANTIC_P is non-zero if X is an anticipatable expression.
   AVAIL_P is non-zero if X is an available expression.  */

static void
insert_expr_in_table (x, mode, insn, antic_p, avail_p)
     rtx x;
     enum machine_mode mode;
     rtx insn;
     int antic_p, avail_p;
{
  int found, do_not_record_p;
  unsigned int hash;
  struct expr *cur_expr, *last_expr = NULL;
  struct occr *antic_occr, *avail_occr;
  struct occr *last_occr = NULL;

  hash = hash_expr (x, mode, &do_not_record_p, expr_hash_table_size);

  /* Do not insert expression in table if it contains volatile operands,
     or if hash_expr determines the expression is something we don't want
     to or can't handle.  */
  if (do_not_record_p)
    return;

  cur_expr = expr_hash_table[hash];
  found = 0;

  while (cur_expr && 0 == (found = expr_equiv_p (cur_expr->expr, x)))
    {
      /* If the expression isn't found, save a pointer to the end of
	 the list.  */
      last_expr = cur_expr;
      cur_expr = cur_expr->next_same_hash;
    }

  if (! found)
    {
      cur_expr = (struct expr *) gcse_alloc (sizeof (struct expr));
      bytes_used += sizeof (struct expr);
      if (expr_hash_table[hash] == NULL)
	/* This is the first pattern that hashed to this index.  */
	expr_hash_table[hash] = cur_expr;
      else
	/* Add EXPR to end of this hash chain.  */
	last_expr->next_same_hash = cur_expr;

      /* Set the fields of the expr element.  */ 
      cur_expr->expr = x;
      cur_expr->bitmap_index = n_exprs++;
      cur_expr->next_same_hash = NULL;
      cur_expr->antic_occr = NULL;
      cur_expr->avail_occr = NULL;
    }

  /* Now record the occurrence(s).  */
  if (antic_p)
    {
      antic_occr = cur_expr->antic_occr;

      /* Search for another occurrence in the same basic block.  */
      while (antic_occr && BLOCK_NUM (antic_occr->insn) != BLOCK_NUM (insn))
	{
	  /* If an occurrence isn't found, save a pointer to the end of
	     the list.  */
	  last_occr = antic_occr;
	  antic_occr = antic_occr->next;
	}

      if (antic_occr)
	/* Found another instance of the expression in the same basic block.
	   Prefer the currently recorded one.  We want the first one in the
	   block and the block is scanned from start to end.  */
	; /* nothing to do */
      else
	{
	  /* First occurrence of this expression in this basic block.  */
	  antic_occr = (struct occr *) gcse_alloc (sizeof (struct occr));
	  bytes_used += sizeof (struct occr);
	  /* First occurrence of this expression in any block?  */
	  if (cur_expr->antic_occr == NULL)
	    cur_expr->antic_occr = antic_occr;
	  else
	    last_occr->next = antic_occr;

	  antic_occr->insn = insn;
	  antic_occr->next = NULL;
	}
    }

  if (avail_p)
    {
      avail_occr = cur_expr->avail_occr;

      /* Search for another occurrence in the same basic block.  */
      while (avail_occr && BLOCK_NUM (avail_occr->insn) != BLOCK_NUM (insn))
	{
	  /* If an occurrence isn't found, save a pointer to the end of
	     the list.  */
	  last_occr = avail_occr;
	  avail_occr = avail_occr->next;
	}

      if (avail_occr)
	/* Found another instance of the expression in the same basic block.
	   Prefer this occurrence to the currently recorded one.  We want
	   the last one in the block and the block is scanned from start
	   to end.  */
	avail_occr->insn = insn;
      else
	{
	  /* First occurrence of this expression in this basic block.  */
	  avail_occr = (struct occr *) gcse_alloc (sizeof (struct occr));
	  bytes_used += sizeof (struct occr);

	  /* First occurrence of this expression in any block?  */
	  if (cur_expr->avail_occr == NULL)
	    cur_expr->avail_occr = avail_occr;
	  else
	    last_occr->next = avail_occr;

	  avail_occr->insn = insn;
	  avail_occr->next = NULL;
	}
    }
}

/* Insert pattern X in INSN in the hash table.
   X is a SET of a reg to either another reg or a constant.
   If it is already present, record it as the last occurrence in INSN's
   basic block.  */

static void
insert_set_in_table (x, insn)
     rtx x;
     rtx insn;
{
  int found;
  unsigned int hash;
  struct expr *cur_expr, *last_expr = NULL;
  struct occr *cur_occr, *last_occr = NULL;

  if (GET_CODE (x) != SET
      || GET_CODE (SET_DEST (x)) != REG)
    abort ();

  hash = hash_set (REGNO (SET_DEST (x)), set_hash_table_size);

  cur_expr = set_hash_table[hash];
  found = 0;

  while (cur_expr && 0 == (found = expr_equiv_p (cur_expr->expr, x)))
    {
      /* If the expression isn't found, save a pointer to the end of
	 the list.  */
      last_expr = cur_expr;
      cur_expr = cur_expr->next_same_hash;
    }

  if (! found)
    {
      cur_expr = (struct expr *) gcse_alloc (sizeof (struct expr));
      bytes_used += sizeof (struct expr);
      if (set_hash_table[hash] == NULL)
	/* This is the first pattern that hashed to this index.  */
	set_hash_table[hash] = cur_expr;
      else
	/* Add EXPR to end of this hash chain.  */
	last_expr->next_same_hash = cur_expr;

      /* Set the fields of the expr element.
	 We must copy X because it can be modified when copy propagation is
	 performed on its operands.  */
      cur_expr->expr = copy_rtx (x);
      cur_expr->bitmap_index = n_sets++;
      cur_expr->next_same_hash = NULL;
      cur_expr->antic_occr = NULL;
      cur_expr->avail_occr = NULL;
    }

  /* Now record the occurrence.  */
  cur_occr = cur_expr->avail_occr;

  /* Search for another occurrence in the same basic block.  */
  while (cur_occr && BLOCK_NUM (cur_occr->insn) != BLOCK_NUM (insn))
    {
      /* If an occurrence isn't found, save a pointer to the end of
	 the list.  */
      last_occr = cur_occr;
      cur_occr = cur_occr->next;
    }

  if (cur_occr)
    /* Found another instance of the expression in the same basic block.
       Prefer this occurrence to the currently recorded one.  We want the
       last one in the block and the block is scanned from start to end.  */
    cur_occr->insn = insn;
  else
    {
      /* First occurrence of this expression in this basic block.  */
      cur_occr = (struct occr *) gcse_alloc (sizeof (struct occr));
      bytes_used += sizeof (struct occr);

      /* First occurrence of this expression in any block?  */
      if (cur_expr->avail_occr == NULL)
	cur_expr->avail_occr = cur_occr;
      else
	last_occr->next = cur_occr;

      cur_occr->insn = insn;
      cur_occr->next = NULL;
    }
}

/* Scan pattern PAT of INSN and add an entry to the hash table.  If SET_P is
   non-zero, this is for the assignment hash table, otherwise it is for the
   expression hash table.  */

static void
hash_scan_set (pat, insn, set_p)
     rtx pat, insn;
     int set_p;
{
  rtx src = SET_SRC (pat);
  rtx dest = SET_DEST (pat);
  rtx note;

  if (GET_CODE (src) == CALL)
    hash_scan_call (src, insn);

  else if (GET_CODE (dest) == REG)
    {
      unsigned int regno = REGNO (dest);
      rtx tmp;

      /* If this is a single set and we are doing constant propagation,
	 see if a REG_NOTE shows this equivalent to a constant.  */
      if (set_p && (note = find_reg_equal_equiv_note (insn)) != 0
	  && CONSTANT_P (XEXP (note, 0)))
	src = XEXP (note, 0), pat = gen_rtx_SET (VOIDmode, dest, src);

      /* Only record sets of pseudo-regs in the hash table.  */
      if (! set_p
	  && regno >= FIRST_PSEUDO_REGISTER
	  /* Don't GCSE something if we can't do a reg/reg copy.  */
	  && can_copy_p [GET_MODE (dest)]
	  /* GCSE commonly inserts instruction after the insn.  We can't
	     do that easily for EH_REGION notes so disable GCSE on these
	     for now.  */
	  && !find_reg_note (insn, REG_EH_REGION, NULL_RTX)
	  /* Is SET_SRC something we want to gcse?  */
	  && want_to_gcse_p (src)
	  /* Don't CSE a nop.  */
	  && ! set_noop_p (pat)
	  /* Don't GCSE if it has attached REG_EQUIV note.
	     At this point this only function parameters should have
	     REG_EQUIV notes and if the argument slot is used somewhere
	     explicitly, it means address of parameter has been taken,
	     so we should not extend the lifetime of the pseudo.  */
	  && ((note = find_reg_note (insn, REG_EQUIV, NULL_RTX)) == 0
	      || GET_CODE (XEXP (note, 0)) != MEM))
	{
	  /* An expression is not anticipatable if its operands are
	     modified before this insn or if this is not the only SET in
	     this insn.  */
	  int antic_p = oprs_anticipatable_p (src, insn) && single_set (insn);
	  /* An expression is not available if its operands are
	     subsequently modified, including this insn.  It's also not
	     available if this is a branch, because we can't insert
	     a set after the branch.  */
	  int avail_p = (oprs_available_p (src, insn)
			 && ! JUMP_P (insn));

	  insert_expr_in_table (src, GET_MODE (dest), insn, antic_p, avail_p);
	}

      /* Record sets for constant/copy propagation.  */
      else if (set_p
	       && regno >= FIRST_PSEUDO_REGISTER
	       && ((GET_CODE (src) == REG
		    && REGNO (src) >= FIRST_PSEUDO_REGISTER
		    && can_copy_p [GET_MODE (dest)]
		    && REGNO (src) != regno)
		   || CONSTANT_P (src))
	       /* A copy is not available if its src or dest is subsequently
		  modified.  Here we want to search from INSN+1 on, but
		  oprs_available_p searches from INSN on.  */
	       && (insn == BLOCK_END (BLOCK_NUM (insn))
		   || ((tmp = next_nonnote_insn (insn)) != NULL_RTX
		       && oprs_available_p (pat, tmp))))
	insert_set_in_table (pat, insn);
    }
}

static void
hash_scan_clobber (x, insn)
     rtx x ATTRIBUTE_UNUSED, insn ATTRIBUTE_UNUSED;
{
  /* Currently nothing to do.  */
}

static void
hash_scan_call (x, insn)
     rtx x ATTRIBUTE_UNUSED, insn ATTRIBUTE_UNUSED;
{
  /* Currently nothing to do.  */
}

/* Process INSN and add hash table entries as appropriate.

   Only available expressions that set a single pseudo-reg are recorded.

   Single sets in a PARALLEL could be handled, but it's an extra complication
   that isn't dealt with right now.  The trick is handling the CLOBBERs that
   are also in the PARALLEL.  Later.

   If SET_P is non-zero, this is for the assignment hash table,
   otherwise it is for the expression hash table.
   If IN_LIBCALL_BLOCK nonzero, we are in a libcall block, and should
   not record any expressions.  */

static void
hash_scan_insn (insn, set_p, in_libcall_block)
     rtx insn;
     int set_p;
     int in_libcall_block;
{
  rtx pat = PATTERN (insn);
  int i;

  if (in_libcall_block)
    return;

  /* Pick out the sets of INSN and for other forms of instructions record
     what's been modified.  */

  if (GET_CODE (pat) == SET)
    hash_scan_set (pat, insn, set_p);
  else if (GET_CODE (pat) == PARALLEL)
    for (i = 0; i < XVECLEN (pat, 0); i++)
      {
	rtx x = XVECEXP (pat, 0, i);

	if (GET_CODE (x) == SET)
	  hash_scan_set (x, insn, set_p);
	else if (GET_CODE (x) == CLOBBER)
	  hash_scan_clobber (x, insn);
	else if (GET_CODE (x) == CALL)
	  hash_scan_call (x, insn);
      }

  else if (GET_CODE (pat) == CLOBBER)
    hash_scan_clobber (pat, insn);
  else if (GET_CODE (pat) == CALL)
    hash_scan_call (pat, insn);
}

static void
dump_hash_table (file, name, table, table_size, total_size)
     FILE *file;
     const char *name;
     struct expr **table;
     int table_size, total_size;
{
  int i;
  /* Flattened out table, so it's printed in proper order.  */
  struct expr **flat_table;
  unsigned int *hash_val;
  struct expr *expr;

  flat_table 
    = (struct expr **) xcalloc (total_size, sizeof (struct expr *));
  hash_val = (unsigned int *) xmalloc (total_size * sizeof (unsigned int));

  for (i = 0; i < table_size; i++)
    for (expr = table[i]; expr != NULL; expr = expr->next_same_hash)
      {
	flat_table[expr->bitmap_index] = expr;
	hash_val[expr->bitmap_index] = i;
      }

  fprintf (file, "%s hash table (%d buckets, %d entries)\n",
	   name, table_size, total_size);

  for (i = 0; i < total_size; i++)
    if (flat_table[i] != 0)
      {
	expr = flat_table[i];
	fprintf (file, "Index %d (hash value %d)\n  ",
		 expr->bitmap_index, hash_val[i]);
	print_rtl (file, expr->expr);
	fprintf (file, "\n");
      }

  fprintf (file, "\n");

  free (flat_table);
  free (hash_val);
}

/* Record register first/last/block set information for REGNO in INSN.

   first_set records the first place in the block where the register
   is set and is used to compute "anticipatability".

   last_set records the last place in the block where the register
   is set and is used to compute "availability".

   last_bb records the block for which first_set and last_set are
   valid, as a quick test to invalidate them.

   reg_set_in_block records whether the register is set in the block
   and is used to compute "transparency".  */

static void
record_last_reg_set_info (insn, regno)
     rtx insn;
     int regno;
{
  struct reg_avail_info *info = &reg_avail_info[regno];
  int cuid = INSN_CUID (insn);

  info->last_set = cuid;
  if (info->last_bb != current_bb)
    {
      info->last_bb = current_bb;
      info->first_set = cuid;
      SET_BIT (reg_set_in_block[current_bb], regno);
    }
}


/* Record all of the canonicalized MEMs of record_last_mem_set_info's insn.
   Note we store a pair of elements in the list, so they have to be
   taken off pairwise.  */

static void 
canon_list_insert (dest, unused1, v_insn)
     rtx    dest ATTRIBUTE_UNUSED;
     rtx    unused1 ATTRIBUTE_UNUSED;
     void * v_insn;
{
  rtx dest_addr, insn;

  while (GET_CODE (dest) == SUBREG
      || GET_CODE (dest) == ZERO_EXTRACT
      || GET_CODE (dest) == SIGN_EXTRACT
      || GET_CODE (dest) == STRICT_LOW_PART)
    dest = XEXP (dest, 0);

  /* If DEST is not a MEM, then it will not conflict with a load.  Note
     that function calls are assumed to clobber memory, but are handled
     elsewhere.  */

  if (GET_CODE (dest) != MEM)
    return;

  dest_addr = get_addr (XEXP (dest, 0));
  dest_addr = canon_rtx (dest_addr);
  insn = (rtx) v_insn;  

  canon_modify_mem_list[BLOCK_NUM (insn)] = 
    alloc_INSN_LIST (dest_addr, canon_modify_mem_list[BLOCK_NUM (insn)]);
  canon_modify_mem_list[BLOCK_NUM (insn)] = 
    alloc_INSN_LIST (dest, canon_modify_mem_list[BLOCK_NUM (insn)]);
  bitmap_set_bit (canon_modify_mem_list_set, BLOCK_NUM (insn));
}

/* Record memory modification information for INSN.  We do not actually care
   about the memory location(s) that are set, or even how they are set (consider
   a CALL_INSN).  We merely need to record which insns modify memory.  */

static void
record_last_mem_set_info (insn)
     rtx insn;
{
  /* load_killed_in_block_p will handle the case of calls clobbering
     everything.  */
  modify_mem_list[BLOCK_NUM (insn)] = 
    alloc_INSN_LIST (insn, modify_mem_list[BLOCK_NUM (insn)]);
  bitmap_set_bit (modify_mem_list_set, BLOCK_NUM (insn));

  if (GET_CODE (insn) == CALL_INSN)
    {
      /* Note that traversals of this loop (other than for free-ing)
	 will break after encountering a CALL_INSN.  So, there's no
	 need to insert a pair of items, as canon_list_insert does.  */
      canon_modify_mem_list[BLOCK_NUM (insn)] = 
        alloc_INSN_LIST (insn, canon_modify_mem_list[BLOCK_NUM (insn)]);
      bitmap_set_bit (canon_modify_mem_list_set, BLOCK_NUM (insn));
    }
  else
    note_stores (PATTERN (insn), canon_list_insert, (void*) insn );
}

/* Called from compute_hash_table via note_stores to handle one
   SET or CLOBBER in an insn.  DATA is really the instruction in which
   the SET is taking place.  */

static void
record_last_set_info (dest, setter, data)
     rtx dest, setter ATTRIBUTE_UNUSED;
     void *data;
{
  rtx last_set_insn = (rtx) data;

  if (GET_CODE (dest) == SUBREG)
    dest = SUBREG_REG (dest);

  if (GET_CODE (dest) == REG)
    record_last_reg_set_info (last_set_insn, REGNO (dest));
  else if (GET_CODE (dest) == MEM
	   /* Ignore pushes, they clobber nothing.  */
	   && ! push_operand (dest, GET_MODE (dest)))
    record_last_mem_set_info (last_set_insn);
}

/* Top level function to create an expression or assignment hash table.

   Expression entries are placed in the hash table if
   - they are of the form (set (pseudo-reg) src),
   - src is something we want to perform GCSE on,
   - none of the operands are subsequently modified in the block

   Assignment entries are placed in the hash table if
   - they are of the form (set (pseudo-reg) src),
   - src is something we want to perform const/copy propagation on,
   - none of the operands or target are subsequently modified in the block

   Currently src must be a pseudo-reg or a const_int.

   F is the first insn.
   SET_P is non-zero for computing the assignment hash table.  */

static void
compute_hash_table (set_p)
     int set_p;
{
  unsigned int i;

  /* While we compute the hash table we also compute a bit array of which
     registers are set in which blocks.
     ??? This isn't needed during const/copy propagation, but it's cheap to
     compute.  Later.  */
  sbitmap_vector_zero (reg_set_in_block, n_basic_blocks);

  /* re-Cache any INSN_LIST nodes we have allocated.  */
  clear_modify_mem_tables ();
  /* Some working arrays used to track first and last set in each block.  */
  reg_avail_info = (struct reg_avail_info*)
    gmalloc (max_gcse_regno * sizeof (struct reg_avail_info));

  for (i = 0; i < max_gcse_regno; ++i)
    reg_avail_info[i].last_bb = NEVER_SET;

  for (current_bb = 0; current_bb < n_basic_blocks; current_bb++)
    {
      rtx insn;
      unsigned int regno;
      int in_libcall_block;

      /* First pass over the instructions records information used to
	 determine when registers and memory are first and last set.
	 ??? hard-reg reg_set_in_block computation
	 could be moved to compute_sets since they currently don't change.  */

      for (insn = BLOCK_HEAD (current_bb);
	   insn && insn != NEXT_INSN (BLOCK_END (current_bb));
	   insn = NEXT_INSN (insn))
	{
	  if (! INSN_P (insn))
	    continue;

	  if (GET_CODE (insn) == CALL_INSN)
	    {
	      bool clobbers_all = false;
#ifdef NON_SAVING_SETJMP 
	      if (NON_SAVING_SETJMP
		  && find_reg_note (insn, REG_SETJMP, NULL_RTX))
		clobbers_all = true;
#endif

	      for (regno = 0; regno < FIRST_PSEUDO_REGISTER; regno++)
		if (clobbers_all
		    || TEST_HARD_REG_BIT (regs_invalidated_by_call, regno))
		  record_last_reg_set_info (insn, regno);

	      mark_call (insn);
	    }

	  note_stores (PATTERN (insn), record_last_set_info, insn);
	}

      /* The next pass builds the hash table.  */

      for (insn = BLOCK_HEAD (current_bb), in_libcall_block = 0;
	   insn && insn != NEXT_INSN (BLOCK_END (current_bb));
	   insn = NEXT_INSN (insn))
	if (INSN_P (insn))
	  {
	    if (find_reg_note (insn, REG_LIBCALL, NULL_RTX))
              in_libcall_block = 1;
            else if (set_p && find_reg_note (insn, REG_RETVAL, NULL_RTX))
              in_libcall_block = 0;
            hash_scan_insn (insn, set_p, in_libcall_block);
            if (!set_p && find_reg_note (insn, REG_RETVAL, NULL_RTX))
              in_libcall_block = 0;
	  }
    }

  free (reg_avail_info);
  reg_avail_info = NULL;
}

/* Allocate space for the set hash table.
   N_INSNS is the number of instructions in the function.
   It is used to determine the number of buckets to use.  */

static void
alloc_set_hash_table (n_insns)
     int n_insns;
{
  int n;

  set_hash_table_size = n_insns / 4;
  if (set_hash_table_size < 11)
    set_hash_table_size = 11;

  /* Attempt to maintain efficient use of hash table.
     Making it an odd number is simplest for now.
     ??? Later take some measurements.  */
  set_hash_table_size |= 1;
  n = set_hash_table_size * sizeof (struct expr *);
  set_hash_table = (struct expr **) gmalloc (n);
}

/* Free things allocated by alloc_set_hash_table.  */

static void
free_set_hash_table ()
{
  free (set_hash_table);
}

/* Compute the hash table for doing copy/const propagation.  */

static void
compute_set_hash_table ()
{
  /* Initialize count of number of entries in hash table.  */
  n_sets = 0;
  memset ((char *) set_hash_table, 0,
	  set_hash_table_size * sizeof (struct expr *));

  compute_hash_table (1);
}

/* Allocate space for the expression hash table.
   N_INSNS is the number of instructions in the function.
   It is used to determine the number of buckets to use.  */

static void
alloc_expr_hash_table (n_insns)
     unsigned int n_insns;
{
  int n;

  expr_hash_table_size = n_insns / 2;
  /* Make sure the amount is usable.  */
  if (expr_hash_table_size < 11)
    expr_hash_table_size = 11;

  /* Attempt to maintain efficient use of hash table.
     Making it an odd number is simplest for now.
     ??? Later take some measurements.  */
  expr_hash_table_size |= 1;
  n = expr_hash_table_size * sizeof (struct expr *);
  expr_hash_table = (struct expr **) gmalloc (n);
}

/* Free things allocated by alloc_expr_hash_table.  */

static void
free_expr_hash_table ()
{
  free (expr_hash_table);
}

/* Compute the hash table for doing GCSE.  */

static void
compute_expr_hash_table ()
{
  /* Initialize count of number of entries in hash table.  */
  n_exprs = 0;
  memset ((char *) expr_hash_table, 0,
	  expr_hash_table_size * sizeof (struct expr *));

  compute_hash_table (0);
}

/* Expression tracking support.  */

/* Lookup pattern PAT in the expression table.
   The result is a pointer to the table entry, or NULL if not found.  */

static struct expr *
lookup_expr (pat)
     rtx pat;
{
  int do_not_record_p;
  unsigned int hash = hash_expr (pat, GET_MODE (pat), &do_not_record_p,
				 expr_hash_table_size);
  struct expr *expr;

  if (do_not_record_p)
    return NULL;

  expr = expr_hash_table[hash];

  while (expr && ! expr_equiv_p (expr->expr, pat))
    expr = expr->next_same_hash;

  return expr;
}

/* Lookup REGNO in the set table.  If PAT is non-NULL look for the entry that
   matches it, otherwise return the first entry for REGNO.  The result is a
   pointer to the table entry, or NULL if not found.  */

static struct expr *
lookup_set (regno, pat)
     unsigned int regno;
     rtx pat;
{
  unsigned int hash = hash_set (regno, set_hash_table_size);
  struct expr *expr;

  expr = set_hash_table[hash];

  if (pat)
    {
      while (expr && ! expr_equiv_p (expr->expr, pat))
	expr = expr->next_same_hash;
    }
  else
    {
      while (expr && REGNO (SET_DEST (expr->expr)) != regno)
	expr = expr->next_same_hash;
    }

  return expr;
}

/* Return the next entry for REGNO in list EXPR.  */

static struct expr *
next_set (regno, expr)
     unsigned int regno;
     struct expr *expr;
{
  do
    expr = expr->next_same_hash;
  while (expr && REGNO (SET_DEST (expr->expr)) != regno);

  return expr;
}

/* Clear canon_modify_mem_list and modify_mem_list tables.  */
static void
clear_modify_mem_tables ()
{
  int i;

  EXECUTE_IF_SET_IN_BITMAP
    (canon_modify_mem_list_set, 0, i,
     free_INSN_LIST_list (modify_mem_list + i));
  bitmap_clear (canon_modify_mem_list_set);

  EXECUTE_IF_SET_IN_BITMAP
    (canon_modify_mem_list_set, 0, i,
     free_INSN_LIST_list (canon_modify_mem_list + i));
  bitmap_clear (modify_mem_list_set);
}

/* Release memory used by modify_mem_list_set and canon_modify_mem_list_set.  */

static void
free_modify_mem_tables ()
{
  clear_modify_mem_tables ();
  free (modify_mem_list);
  free (canon_modify_mem_list);
  modify_mem_list = 0;
  canon_modify_mem_list = 0;
}

/* Reset tables used to keep track of what's still available [since the
   start of the block].  */

static void
reset_opr_set_tables ()
{
  /* Maintain a bitmap of which regs have been set since beginning of
     the block.  */
  CLEAR_REG_SET (reg_set_bitmap);

  /* Also keep a record of the last instruction to modify memory.
     For now this is very trivial, we only record whether any memory
     location has been modified.  */
  clear_modify_mem_tables ();
}

/* Return non-zero if the operands of X are not set before INSN in
   INSN's basic block.  */

static int
oprs_not_set_p (x, insn)
     rtx x, insn;
{
  int i, j;
  enum rtx_code code;
  const char *fmt;

  if (x == 0)
    return 1;

  code = GET_CODE (x);
  switch (code)
    {
    case PC:
    case CC0:
    case CONST:
    case CONST_INT:
    case CONST_DOUBLE:
    case CONST_VECTOR:
    case SYMBOL_REF:
    case LABEL_REF:
    case ADDR_VEC:
    case ADDR_DIFF_VEC:
      return 1;

    case MEM:
      if (load_killed_in_block_p (BLOCK_FOR_INSN (insn), 
				  INSN_CUID (insn), x, 0))
	return 0;
      else
	return oprs_not_set_p (XEXP (x, 0), insn);

    case REG:
      return ! REGNO_REG_SET_P (reg_set_bitmap, REGNO (x));

    default:
      break;
    }

  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  /* If we are about to do the last recursive call
	     needed at this level, change it into iteration.
	     This function is called enough to be worth it.  */
	  if (i == 0)
	    return oprs_not_set_p (XEXP (x, i), insn);

	  if (! oprs_not_set_p (XEXP (x, i), insn))
	    return 0;
	}
      else if (fmt[i] == 'E')
	for (j = 0; j < XVECLEN (x, i); j++)
	  if (! oprs_not_set_p (XVECEXP (x, i, j), insn))
	    return 0;
    }

  return 1;
}

/* Mark things set by a CALL.  */

static void
mark_call (insn)
     rtx insn;
{
  if (! CONST_OR_PURE_CALL_P (insn))
    record_last_mem_set_info (insn);
}

/* Mark things set by a SET.  */

static void
mark_set (pat, insn)
     rtx pat, insn;
{
  rtx dest = SET_DEST (pat);

  while (GET_CODE (dest) == SUBREG
	 || GET_CODE (dest) == ZERO_EXTRACT
	 || GET_CODE (dest) == SIGN_EXTRACT
	 || GET_CODE (dest) == STRICT_LOW_PART)
    dest = XEXP (dest, 0);

  if (GET_CODE (dest) == REG)
    SET_REGNO_REG_SET (reg_set_bitmap, REGNO (dest));
  else if (GET_CODE (dest) == MEM)
    record_last_mem_set_info (insn);

  if (GET_CODE (SET_SRC (pat)) == CALL)
    mark_call (insn);
}

/* Record things set by a CLOBBER.  */

static void
mark_clobber (pat, insn)
     rtx pat, insn;
{
  rtx clob = XEXP (pat, 0);

  while (GET_CODE (clob) == SUBREG || GET_CODE (clob) == STRICT_LOW_PART)
    clob = XEXP (clob, 0);

  if (GET_CODE (clob) == REG)
    SET_REGNO_REG_SET (reg_set_bitmap, REGNO (clob));
  else
    record_last_mem_set_info (insn);
}

/* Record things set by INSN.
   This data is used by oprs_not_set_p.  */

static void
mark_oprs_set (insn)
     rtx insn;
{
  rtx pat = PATTERN (insn);
  int i;

  if (GET_CODE (pat) == SET)
    mark_set (pat, insn);
  else if (GET_CODE (pat) == PARALLEL)
    for (i = 0; i < XVECLEN (pat, 0); i++)
      {
	rtx x = XVECEXP (pat, 0, i);

	if (GET_CODE (x) == SET)
	  mark_set (x, insn);
	else if (GET_CODE (x) == CLOBBER)
	  mark_clobber (x, insn);
	else if (GET_CODE (x) == CALL)
	  mark_call (insn);
      }

  else if (GET_CODE (pat) == CLOBBER)
    mark_clobber (pat, insn);
  else if (GET_CODE (pat) == CALL)
    mark_call (insn);
}


/* Classic GCSE reaching definition support.  */

/* Allocate reaching def variables.  */

static void
alloc_rd_mem (n_blocks, n_insns)
     int n_blocks, n_insns;
{
  rd_kill = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_insns);
  sbitmap_vector_zero (rd_kill, n_basic_blocks);

  rd_gen = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_insns);
  sbitmap_vector_zero (rd_gen, n_basic_blocks);

  reaching_defs = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_insns);
  sbitmap_vector_zero (reaching_defs, n_basic_blocks);

  rd_out = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_insns);
  sbitmap_vector_zero (rd_out, n_basic_blocks);
}

/* Free reaching def variables.  */

static void
free_rd_mem ()
{
  sbitmap_vector_free (rd_kill);
  sbitmap_vector_free (rd_gen);
  sbitmap_vector_free (reaching_defs);
  sbitmap_vector_free (rd_out);
}

/* Add INSN to the kills of BB.  REGNO, set in BB, is killed by INSN.  */

static void
handle_rd_kill_set (insn, regno, bb)
     rtx insn;
     int regno;
     basic_block bb;
{
  struct reg_set *this_reg;

  for (this_reg = reg_set_table[regno]; this_reg; this_reg = this_reg ->next)
    if (BLOCK_NUM (this_reg->insn) != BLOCK_NUM (insn))
      SET_BIT (rd_kill[bb->index], INSN_CUID (this_reg->insn));
}

/* Compute the set of kill's for reaching definitions.  */

static void
compute_kill_rd ()
{
  int bb, cuid;
  unsigned int regno;
  int i;

  /* For each block
       For each set bit in `gen' of the block (i.e each insn which
	   generates a definition in the block)
	 Call the reg set by the insn corresponding to that bit regx
	 Look at the linked list starting at reg_set_table[regx]
	 For each setting of regx in the linked list, which is not in
	     this block
	   Set the bit in `kill' corresponding to that insn.  */
  for (bb = 0; bb < n_basic_blocks; bb++)
    for (cuid = 0; cuid < max_cuid; cuid++)
      if (TEST_BIT (rd_gen[bb], cuid))
	{
	  rtx insn = CUID_INSN (cuid);
	  rtx pat = PATTERN (insn);

	  if (GET_CODE (insn) == CALL_INSN)
	    {
	      for (regno = 0; regno < FIRST_PSEUDO_REGISTER; regno++)
		if (TEST_HARD_REG_BIT (regs_invalidated_by_call, regno))
		  handle_rd_kill_set (insn, regno, BASIC_BLOCK (bb));
	    }

	  if (GET_CODE (pat) == PARALLEL)
	    {
	      for (i = XVECLEN (pat, 0) - 1; i >= 0; i--)
		{
		  enum rtx_code code = GET_CODE (XVECEXP (pat, 0, i));

		  if ((code == SET || code == CLOBBER)
		      && GET_CODE (XEXP (XVECEXP (pat, 0, i), 0)) == REG)
		    handle_rd_kill_set (insn,
					REGNO (XEXP (XVECEXP (pat, 0, i), 0)),
					BASIC_BLOCK (bb));
		}
	    }
	  else if (GET_CODE (pat) == SET && GET_CODE (SET_DEST (pat)) == REG)
	    /* Each setting of this register outside of this block
	       must be marked in the set of kills in this block.  */
	    handle_rd_kill_set (insn, REGNO (SET_DEST (pat)), BASIC_BLOCK (bb));
	}
}

/* Compute the reaching definitions as in 
   Compilers Principles, Techniques, and Tools. Aho, Sethi, Ullman,
   Chapter 10.  It is the same algorithm as used for computing available
   expressions but applied to the gens and kills of reaching definitions.  */

static void
compute_rd ()
{
  int bb, changed, passes;

  for (bb = 0; bb < n_basic_blocks; bb++)
    sbitmap_copy (rd_out[bb] /*dst*/, rd_gen[bb] /*src*/);

  passes = 0;
  changed = 1;
  while (changed)
    {
      changed = 0;
      for (bb = 0; bb < n_basic_blocks; bb++)
	{
	  sbitmap_union_of_preds (reaching_defs[bb], rd_out, bb);
	  changed |= sbitmap_union_of_diff_cg (rd_out[bb], rd_gen[bb],
					       reaching_defs[bb], rd_kill[bb]);
	}
      passes++;
    }

  if (gcse_file)
    fprintf (gcse_file, "reaching def computation: %d passes\n", passes);
}

/* Classic GCSE available expression support.  */

/* Allocate memory for available expression computation.  */

static void
alloc_avail_expr_mem (n_blocks, n_exprs)
     int n_blocks, n_exprs;
{
  ae_kill = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_exprs);
  sbitmap_vector_zero (ae_kill, n_basic_blocks);

  ae_gen = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_exprs);
  sbitmap_vector_zero (ae_gen, n_basic_blocks);

  ae_in = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_exprs);
  sbitmap_vector_zero (ae_in, n_basic_blocks);

  ae_out = (sbitmap *) sbitmap_vector_alloc (n_blocks, n_exprs);
  sbitmap_vector_zero (ae_out, n_basic_blocks);
}

static void
free_avail_expr_mem ()
{
  sbitmap_vector_free (ae_kill);
  sbitmap_vector_free (ae_gen);
  sbitmap_vector_free (ae_in);
  sbitmap_vector_free (ae_out);
}

/* Compute the set of available expressions generated in each basic block.  */

static void
compute_ae_gen ()
{
  unsigned int i;
  struct expr *expr;
  struct occr *occr;

  /* For each recorded occurrence of each expression, set ae_gen[bb][expr].
     This is all we have to do because an expression is not recorded if it
     is not available, and the only expressions we want to work with are the
     ones that are recorded.  */
  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr != 0; expr = expr->next_same_hash)
      for (occr = expr->avail_occr; occr != 0; occr = occr->next)
	SET_BIT (ae_gen[BLOCK_NUM (occr->insn)], expr->bitmap_index);
}

/* Return non-zero if expression X is killed in BB.  */

static int
expr_killed_p (x, bb)
     rtx x;
     basic_block bb;
{
  int i, j;
  enum rtx_code code;
  const char *fmt;

  if (x == 0)
    return 1;

  code = GET_CODE (x);
  switch (code)
    {
    case REG:
      return TEST_BIT (reg_set_in_block[bb->index], REGNO (x));

    case MEM:
      if (load_killed_in_block_p (bb, get_max_uid () + 1, x, 0))
	return 1;
      else
	return expr_killed_p (XEXP (x, 0), bb);

    case PC:
    case CC0: /*FIXME*/
    case CONST:
    case CONST_INT:
    case CONST_DOUBLE:
    case CONST_VECTOR:
    case SYMBOL_REF:
    case LABEL_REF:
    case ADDR_VEC:
    case ADDR_DIFF_VEC:
      return 0;

    default:
      break;
    }

  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  /* If we are about to do the last recursive call
	     needed at this level, change it into iteration.
	     This function is called enough to be worth it.  */
	  if (i == 0)
	    return expr_killed_p (XEXP (x, i), bb);
	  else if (expr_killed_p (XEXP (x, i), bb))
	    return 1;
	}
      else if (fmt[i] == 'E')
	for (j = 0; j < XVECLEN (x, i); j++)
	  if (expr_killed_p (XVECEXP (x, i, j), bb))
	    return 1;
    }

  return 0;
}

/* Compute the set of available expressions killed in each basic block.  */

static void
compute_ae_kill (ae_gen, ae_kill)
     sbitmap *ae_gen, *ae_kill;
{
  int bb;
  unsigned int i;
  struct expr *expr;

  for (bb = 0; bb < n_basic_blocks; bb++)
    for (i = 0; i < expr_hash_table_size; i++)
      for (expr = expr_hash_table[i]; expr; expr = expr->next_same_hash)
	{
	  /* Skip EXPR if generated in this block.  */
	  if (TEST_BIT (ae_gen[bb], expr->bitmap_index))
	    continue;

	  if (expr_killed_p (expr->expr, BASIC_BLOCK (bb)))
	    SET_BIT (ae_kill[bb], expr->bitmap_index);
	}
}

/* Actually perform the Classic GCSE optimizations.  */

/* Return non-zero if occurrence OCCR of expression EXPR reaches block BB.

   CHECK_SELF_LOOP is non-zero if we should consider a block reaching itself
   as a positive reach.  We want to do this when there are two computations
   of the expression in the block.

   VISITED is a pointer to a working buffer for tracking which BB's have
   been visited.  It is NULL for the top-level call.

   We treat reaching expressions that go through blocks containing the same
   reaching expression as "not reaching".  E.g. if EXPR is generated in blocks
   2 and 3, INSN is in block 4, and 2->3->4, we treat the expression in block
   2 as not reaching.  The intent is to improve the probability of finding
   only one reaching expression and to reduce register lifetimes by picking
   the closest such expression.  */

static int
expr_reaches_here_p_work (occr, expr, bb, check_self_loop, visited)
     struct occr *occr;
     struct expr *expr;
     basic_block bb;
     int check_self_loop;
     char *visited;
{
  edge pred;

  for (pred = bb->pred; pred != NULL; pred = pred->pred_next)
    {
      basic_block pred_bb = pred->src;

      if (visited[pred_bb->index])
	/* This predecessor has already been visited. Nothing to do.  */
	  ;
      else if (pred_bb == bb)
	{
	  /* BB loops on itself.  */
	  if (check_self_loop
	      && TEST_BIT (ae_gen[pred_bb->index], expr->bitmap_index)
	      && BLOCK_NUM (occr->insn) == pred_bb->index)
	    return 1;

	  visited[pred_bb->index] = 1;
	}

      /* Ignore this predecessor if it kills the expression.  */
      else if (TEST_BIT (ae_kill[pred_bb->index], expr->bitmap_index))
	visited[pred_bb->index] = 1;

      /* Does this predecessor generate this expression?  */
      else if (TEST_BIT (ae_gen[pred_bb->index], expr->bitmap_index))
	{
	  /* Is this the occurrence we're looking for?
	     Note that there's only one generating occurrence per block
	     so we just need to check the block number.  */
	  if (BLOCK_NUM (occr->insn) == pred_bb->index)
	    return 1;

	  visited[pred_bb->index] = 1;
	}

      /* Neither gen nor kill.  */
      else
	{
	  visited[pred_bb->index] = 1;
	  if (expr_reaches_here_p_work (occr, expr, pred_bb, check_self_loop, 
	      visited))

	    return 1;
	}
    }

  /* All paths have been checked.  */
  return 0;
}

/* This wrapper for expr_reaches_here_p_work() is to ensure that any
   memory allocated for that function is returned.  */

static int
expr_reaches_here_p (occr, expr, bb, check_self_loop)
     struct occr *occr;
     struct expr *expr;
     basic_block bb;
     int check_self_loop;
{
  int rval;
  char *visited = (char *) xcalloc (n_basic_blocks, 1);

  rval = expr_reaches_here_p_work (occr, expr, bb, check_self_loop, visited);
  
  free (visited);
  return rval;
}

/* Return the instruction that computes EXPR that reaches INSN's basic block.
   If there is more than one such instruction, return NULL.

   Called only by handle_avail_expr.  */

static rtx
computing_insn (expr, insn)
     struct expr *expr;
     rtx insn;
{
  basic_block bb = BLOCK_FOR_INSN (insn);

  if (expr->avail_occr->next == NULL)
    {    
      if (BLOCK_FOR_INSN (expr->avail_occr->insn) == bb)
	/* The available expression is actually itself
	   (i.e. a loop in the flow graph) so do nothing.  */
	return NULL;

      /* (FIXME) Case that we found a pattern that was created by
	 a substitution that took place.  */
      return expr->avail_occr->insn;
    }
  else
    {
      /* Pattern is computed more than once.
	 Search backwards from this insn to see how many of these 
	 computations actually reach this insn.  */
      struct occr *occr;
      rtx insn_computes_expr = NULL;
      int can_reach = 0;

      for (occr = expr->avail_occr; occr != NULL; occr = occr->next)
	{
	  if (BLOCK_FOR_INSN (occr->insn) == bb)
	    {
	      /* The expression is generated in this block.
		 The only time we care about this is when the expression
		 is generated later in the block [and thus there's a loop].
		 We let the normal cse pass handle the other cases.  */
	      if (INSN_CUID (insn) < INSN_CUID (occr->insn)
		  && expr_reaches_here_p (occr, expr, bb, 1))
		{
		  can_reach++;
		  if (can_reach > 1)
		    return NULL;

		  insn_computes_expr = occr->insn;
		}
	    }
	  else if (expr_reaches_here_p (occr, expr, bb, 0))
	    {
	      can_reach++;
	      if (can_reach > 1)
		return NULL;

	      insn_computes_expr = occr->insn;
	    }
	}

      if (insn_computes_expr == NULL)
	abort ();

      return insn_computes_expr;
    }
}

/* Return non-zero if the definition in DEF_INSN can reach INSN.
   Only called by can_disregard_other_sets.  */

static int
def_reaches_here_p (insn, def_insn)
     rtx insn, def_insn;
{
  rtx reg;

  if (TEST_BIT (reaching_defs[BLOCK_NUM (insn)], INSN_CUID (def_insn)))
    return 1;

  if (BLOCK_NUM (insn) == BLOCK_NUM (def_insn))
    {
      if (INSN_CUID (def_insn) < INSN_CUID (insn))
	{
	  if (GET_CODE (PATTERN (def_insn)) == PARALLEL)
	    return 1;
	  else if (GET_CODE (PATTERN (def_insn)) == CLOBBER)
	    reg = XEXP (PATTERN (def_insn), 0);
	  else if (GET_CODE (PATTERN (def_insn)) == SET)
	    reg = SET_DEST (PATTERN (def_insn));
	  else
	    abort ();

	  return ! reg_set_between_p (reg, NEXT_INSN (def_insn), insn);
	}
      else
	return 0;
    }

  return 0;
}

/* Return non-zero if *ADDR_THIS_REG can only have one value at INSN.  The
   value returned is the number of definitions that reach INSN.  Returning a
   value of zero means that [maybe] more than one definition reaches INSN and
   the caller can't perform whatever optimization it is trying.  i.e. it is
   always safe to return zero.  */

static int
can_disregard_other_sets (addr_this_reg, insn, for_combine)
     struct reg_set **addr_this_reg;
     rtx insn;
     int for_combine;
{
  int number_of_reaching_defs = 0;
  struct reg_set *this_reg;

  for (this_reg = *addr_this_reg; this_reg != 0; this_reg = this_reg->next)
    if (def_reaches_here_p (insn, this_reg->insn))
      {
	number_of_reaching_defs++;
	/* Ignore parallels for now.  */
	if (GET_CODE (PATTERN (this_reg->insn)) == PARALLEL)
	  return 0;

	if (!for_combine
	    && (GET_CODE (PATTERN (this_reg->insn)) == CLOBBER
		|| ! rtx_equal_p (SET_SRC (PATTERN (this_reg->insn)),
				  SET_SRC (PATTERN (insn)))))
	  /* A setting of the reg to a different value reaches INSN.  */
	  return 0;

	if (number_of_reaching_defs > 1)
	  {
	    /* If in this setting the value the register is being set to is
	       equal to the previous value the register was set to and this
	       setting reaches the insn we are trying to do the substitution
	       on then we are ok.  */
	    if (GET_CODE (PATTERN (this_reg->insn)) == CLOBBER)
	      return 0;
	    else if (! rtx_equal_p (SET_SRC (PATTERN (this_reg->insn)),
				    SET_SRC (PATTERN (insn))))
	      return 0;
	  }

	*addr_this_reg = this_reg; 
      }

  return number_of_reaching_defs;
}

static int pdp10_local_frame_byte_copy (rtx);
static int pdp10_pre_local_argument (rtx, int);

/* A cheap frame address should not acquire a fresh saved carrier
   solely to cross a call.  Bound the scan of the existing RTL stream;
   the ordinary availability proof remains responsible for legality. */
static int
pdp10_frame_carrier_crosses_call (rtx def, rtx use)
{
  rtx p;
  int budget = 256;
  if (INSN_CUID (def) >= INSN_CUID (use)) return 0;
  for (p = NEXT_INSN (def); p && p != use && budget-- > 0;
       p = NEXT_INSN (p))
    if (GET_CODE (p) == CALL_INSN) return 1;
  return 0;
}

/* Recognize the local index of a fixed frame coordinate.  Both
   full and partial redundancy elimination must leave compatible
   induction bases visible to the loop optimizer.  */
static rtx
pdp10_local_frame_index (rtx insn)
{
  rtx p, set, reg, x, idx;

  set = single_set (insn);
  if (!set || !REG_P (SET_DEST (set))) return NULL_RTX;
  reg = SET_DEST (set);
  if (REGNO (reg) < FIRST_PSEUDO_REGISTER || REG_USERVAR_P (reg))
    return NULL_RTX;
  p = next_nonnote_insn (insn);
  if (!p || BLOCK_FOR_INSN (p) != BLOCK_FOR_INSN (insn)
      || GET_CODE (p) != INSN || !(set = single_set (p)))
    return NULL_RTX;
  x = SET_SRC (set);
  if (GET_CODE (x) != PLUS || GET_MODE (x) != SImode
      || !rtx_equal_p (XEXP (x, 0), reg))
    return NULL_RTX;
  idx = XEXP (x, 1);
  if (!REG_P (idx) || !REG_USERVAR_P (idx) || REG_POINTER (idx))
    return NULL_RTX;
  return idx;
}

/* Find an unoffset frame access using the same index.  */
static int
pdp10_frame_index_companion (basic_block bb, rtx idx)
{
  rtx p, set, x;

  for (p = bb->head; ; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == INSN && (set = single_set (p)))
        {
          x = SET_SRC (set);
          if (GET_CODE (x) == PLUS && GET_MODE (x) == SImode
              && ((XEXP (x, 0) == frame_pointer_rtx
                   && rtx_equal_p (XEXP (x, 1), idx))
                  || (XEXP (x, 1) == frame_pointer_rtx
                      && rtx_equal_p (XEXP (x, 0), idx))))
            return 1;
        }
      if (p == bb->end) break;
    }
  return 0;
}

static int
pdp10_gcse_indexed_frame (rtx x, rtx insn)
{
  rtx idx;

  if (GET_CODE (x) != PLUS || GET_MODE (x) != SImode
      || XEXP (x, 0) != frame_pointer_rtx
      || GET_CODE (XEXP (x, 1)) != CONST_INT)
    return 0;
  idx = pdp10_local_frame_index (insn);
  return idx && pdp10_frame_index_companion (BLOCK_FOR_INSN (insn), idx);
}

/* A BLT control word is destroyed by the transfer.  Recognize the
   exact immediate consumer instead of assuming all UNSPEC expressions
   have the same register lifetime.  */
static int
pdp10_local_destructive_blt (rtx insn)
{
  rtx set = single_set (insn), reg, p, pat, x, clobber;

  if (!set || !REG_P (SET_DEST (set)))
    return 0;
  reg = SET_DEST (set);
  p = next_nonnote_insn (insn);
  if (!p || GET_CODE (p) != INSN
      || BLOCK_FOR_INSN (p) != BLOCK_FOR_INSN (insn))
    return 0;
  pat = PATTERN (p);
  if (GET_CODE (pat) != PARALLEL || XVECLEN (pat, 0) != 4)
    return 0;
  x = XVECEXP (pat, 0, 0);
  clobber = XVECEXP (pat, 0, 1);
  return GET_CODE (x) == UNSPEC_VOLATILE && XINT (x, 1) == VUNSPEC_BLT
    && XVECLEN (x, 0) == 1 && rtx_equal_p (XVECEXP (x, 0, 0), reg)
    && GET_CODE (clobber) == CLOBBER
    && rtx_equal_p (XEXP (clobber, 0), reg);
}

/* A local control word costs two instructions.  Sharing one across a
   call requires a destructive copy at every BLT and at least a saved
   accumulator pair of instructions.  Even if all replacements share
   one carrier, up to four local setups are no larger (2 * N versus
   2 + N + 2); they save a stack word on ties.  Let larger or nonlocal
   groups retain ordinary GCSE.  This filters profitability only:
   neither availability nor the BLT clobber semantics are changed.  */
static int
pdp10_short_call_blt (rtx x, rtx def, rtx use)
{
  rtx p, set;
  int count = 0;

  if ((optimize < 2 && !optimize_size)
      || (!TARGET_166 && !TARGET_KA10) || TARGET_EXTENDED
      || GET_CODE (x) != UNSPEC || GET_MODE (x) != SImode
      || XINT (x, 1) != UNSPEC_BLT_SETUP
      || !pdp10_frame_carrier_crosses_call (def, use)
      || !pdp10_local_destructive_blt (def)
      || !pdp10_local_destructive_blt (use))
    return 0;
  for (p = get_insns (); p; p = NEXT_INSN (p))
    if (GET_CODE (p) == INSN && (set = single_set (p))
        && rtx_equal_p (SET_SRC (set), x))
      {
        if (++count > 4 || !pdp10_local_destructive_blt (p))
          return 0;
      }
  return count >= 2;
}

/* A cheap expression used immediately by a branch does not need
   a separate lifetime beyond that branch.  */
static int
pdp10_local_branch_operand (rtx insn)
{
  rtx next = next_nonnote_insn (insn), set;
  return next && GET_CODE (next) == JUMP_INSN
    && (set = single_set (next))
    && reg_mentioned_p (SET_DEST (PATTERN (insn)), SET_SRC (set));
}

/* A cheap mask or immediate offset feeding local consumers can be
   recomputed from its still-available input.  Reusing it across a call
   instead needs another saved word, and local argument copies consume
   part of the nominal instruction saving.  Keep normal availability
   and recognition for every substitution that passes this cost test. */
static int
pdp10_local_call_mask (rtx x, rtx def, rtx use)
{
  rtx input;
  int def_arg, use_arg;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || GET_CODE (PATTERN (def)) != SET
      || GET_CODE (PATTERN (use)) != SET
      || (GET_CODE (x) != AND && GET_CODE (x) != PLUS)
      || GET_MODE (x) != SImode
      || !REG_P (XEXP (x, 0)) || GET_CODE (XEXP (x, 1)) != CONST_INT
      || INTVAL (XEXP (x, 1)) < 1 || INTVAL (XEXP (x, 1)) > 0777777
      || !pdp10_frame_carrier_crosses_call (def, use))
    return 0;
  input = XEXP (x, 0);
  if (!REG_USERVAR_P (input)) return 0;
  def_arg = pdp10_pre_local_argument (def, 0);
  use_arg = pdp10_pre_local_argument (use, 0);
  if (GET_CODE (x) == PLUS)
    return def_arg && use_arg;
  return (def_arg || pdp10_local_branch_operand (def))
    && (use_arg || pdp10_local_branch_operand (use));
}

/* A fixed memory reload occupies the same instruction count as a
   copy of its value on the early machines (one word, or two for DI).
   Across a long chain of terminal diagnostic arms, retaining several
   such values creates saved accumulators even on the live fallthrough
   path.  Prefer local loads when the interval contains multiple
   terminal calls and no returning call.  For a two-word pair, even
   a single terminal arm can make the reload cheaper than preserving
   the pair for the next check.  This is a profitability
   condition, not a change to the available-expression proof. */
static int
pdp10_classic_terminal_load (rtx x, rtx def, rtx use)
{
  rtx a, p;
  int i, start, end, terminal = 0;
  if (!TARGET_166 || TARGET_EXTENDED || !optimize_size
      || GET_CODE (x) != MEM || MEM_VOLATILE_P (x)
      || (GET_MODE (x) != QImode && GET_MODE (x) != HImode
          && GET_MODE (x) != SImode && GET_MODE (x) != DImode))
    return 0;
  a = XEXP (x, 0);
  if (GET_CODE (a) == CONST)
    {
      a = XEXP (a, 0);
      if (GET_CODE (a) != PLUS || GET_CODE (XEXP (a, 1)) != CONST_INT)
        return 0;
      a = XEXP (a, 0);
    }
  if (GET_CODE (a) != SYMBOL_REF)
    return 0;
  start = INSN_CUID (def);
  end = INSN_CUID (use);
  if (end <= start || end - start > 512)
    return 0;
  for (i = start + 1; i < end; ++i)
    {
      p = CUID_INSN (i);
      if (GET_CODE (p) == CALL_INSN)
        {
          if (!find_reg_note (p, REG_NORETURN, NULL_RTX))
            return 0;
          ++terminal;
        }
    }
  return terminal >= (GET_MODE (x) == DImode ? 1 : 3);
}

/* Expression computed by insn is available and the substitution is legal,
   so try to perform the substitution.

   The result is non-zero if any changes were made.  */

static int
handle_avail_expr (insn, expr)
     rtx insn;
     struct expr *expr;
{
  rtx pat, insn_computes_expr, expr_set;
  rtx to;
  struct reg_set *this_reg;
  int found_setting, use_src;
  int changed = 0;

  /* We only handle the case where one computation of the expression
     reaches this instruction.  */
  insn_computes_expr = computing_insn (expr, insn);
  if (insn_computes_expr == NULL)
    return 0;
  expr_set = single_set (insn_computes_expr);
  if (!expr_set)
    abort ();
  if (pdp10_local_call_mask (expr->expr, insn_computes_expr, insn)
      || pdp10_classic_terminal_load (expr->expr, insn_computes_expr, insn)
      || pdp10_short_call_blt (expr->expr, insn_computes_expr, insn))
    return 0;

  /* A direct word reload that feeds a local call argument takes the
     same instruction count as copying a saved carrier.  Do not make
     classic size GCSE introduce a call-spanning carrier for two such
     arguments.  Retain ordinary availability for other consumers. */
  if (optimize_size && !TARGET_KI10up && !TARGET_EXTENDED
      && GET_CODE (expr->expr) == MEM && GET_MODE (expr->expr) == SImode
      && !MEM_VOLATILE_P (expr->expr)
      && GET_CODE (XEXP (expr->expr, 0)) == SYMBOL_REF
      && pdp10_frame_carrier_crosses_call (insn_computes_expr, insn)
      && pdp10_pre_local_argument (insn_computes_expr, 1)
      && pdp10_pre_local_argument (insn, 1))
    return 0;

  /* A call-local coordinate is cheaper to rematerialize than to keep
     in a saved accumulator.  Preserve indexed frame coordinates too
     when sharing would conceal a common induction base.  */
  if (optimize_size && !TARGET_KI10up && !TARGET_EXTENDED
      && pdp10_frame_carrier_crosses_call (insn_computes_expr, insn)
      && ((pdp10_reload_frame_address (expr->expr)
           && pdp10_pre_local_argument (insn_computes_expr, 1)
           && pdp10_pre_local_argument (insn, 1))
          || pdp10_gcse_indexed_frame (expr->expr, insn)))
    return 0;

  found_setting = 0;
  use_src = 0;

  /* At this point we know only one computation of EXPR outside of this
     block reaches this insn.  Now try to find a register that the
     expression is computed into.  */
  if (GET_CODE (SET_SRC (expr_set)) == REG)
    {
      /* This is the case when the available expression that reaches
	 here has already been handled as an available expression.  */
      unsigned int regnum_for_replacing
	= REGNO (SET_SRC (expr_set));

      /* If the register was created by GCSE we can't use `reg_set_table',
	 however we know it's set only once.  */
      if (regnum_for_replacing >= max_gcse_regno
	  /* If the register the expression is computed into is set only once,
	     or only one set reaches this insn, we can use it.  */
	  || (((this_reg = reg_set_table[regnum_for_replacing]),
	       this_reg->next == NULL)
	      || can_disregard_other_sets (&this_reg, insn, 0)))
	{
	  use_src = 1;
	  found_setting = 1;
	}
    }

  if (!found_setting)
    {
      unsigned int regnum_for_replacing
	= REGNO (SET_DEST (expr_set));

      /* This shouldn't happen.  */
      if (regnum_for_replacing >= max_gcse_regno)
	abort ();

      this_reg = reg_set_table[regnum_for_replacing];

      /* If the register the expression is computed into is set only once,
	 or only one set reaches this insn, use it.  */
      if (this_reg->next == NULL
	  || can_disregard_other_sets (&this_reg, insn, 0))
	found_setting = 1;
    }

  if (found_setting)
    {
      pat = PATTERN (insn);
      if (use_src)
	to = SET_SRC (expr_set);
      else
	to = SET_DEST (expr_set);
      changed = validate_change (insn, &SET_SRC (pat), to, 0);

      /* We should be able to ignore the return code from validate_change but
	 to play it safe we check.  */
      if (changed)
	{
	  gcse_subst_count++;
	  if (gcse_file != NULL)
	    {
	      fprintf (gcse_file, "GCSE: Replacing the source in insn %d with",
		       INSN_UID (insn));
	      fprintf (gcse_file, " reg %d %s insn %d\n",
		       REGNO (to), use_src ? "from" : "set in",
		       INSN_UID (insn_computes_expr));
	    }
	}
    }

  /* A frame-coordinate MOVEI is already a one-word operation.  Do
     not introduce a separate reaching pseudo when the original
     destination is overwritten by pointer construction.  Reload can
     rematerialize the frame coordinate at its individual use. */
  else if (optimize_size
           && pdp10_frame_carrier_crosses_call (insn_computes_expr, insn)
           && (pdp10_reload_frame_address (expr->expr)
               || (TARGET_166 && !TARGET_EXTENDED
                   && pdp10_local_frame_byte_copy (insn_computes_expr)
                   && pdp10_local_frame_byte_copy (insn))))
    return 0;

  /* The register that the expr is computed into is set more than once.  */
  else if (1 /*expensive_op(this_pattrn->op) && do_expensive_gcse)*/)
    {
      /* Insert an insn after insnx that copies the reg set in insnx
	 into a new pseudo register call this new register REGN.
	 From insnb until end of basic block or until REGB is set
	 replace all uses of REGB with REGN.  */
      rtx new_insn;

      to = gen_reg_rtx (GET_MODE (SET_DEST (expr_set)));

      /* Generate the new insn.  */
      /* ??? If the change fails, we return 0, even though we created
	 an insn.  I think this is ok.  */
      new_insn
	= emit_insn_after (gen_rtx_SET (VOIDmode, to,
					SET_DEST (expr_set)),
			   insn_computes_expr);

      /* Keep register set table up to date.  */
      record_one_set (REGNO (to), new_insn);

      gcse_create_count++;
      if (gcse_file != NULL)
	{
	  fprintf (gcse_file, "GCSE: Creating insn %d to copy value of reg %d",
		   INSN_UID (NEXT_INSN (insn_computes_expr)),
		   REGNO (SET_SRC (PATTERN (NEXT_INSN (insn_computes_expr)))));
	  fprintf (gcse_file, ", computed in insn %d,\n",
		   INSN_UID (insn_computes_expr));
	  fprintf (gcse_file, "      into newly allocated reg %d\n",
		   REGNO (to));
	}

      pat = PATTERN (insn);

      /* Do register replacement for INSN.  */
      changed = validate_change (insn, &SET_SRC (pat),
				 SET_DEST (PATTERN
					   (NEXT_INSN (insn_computes_expr))),
				 0);

      /* We should be able to ignore the return code from validate_change but
	 to play it safe we check.  */
      if (changed)
	{
	  gcse_subst_count++;
	  if (gcse_file != NULL)
	    {
	      fprintf (gcse_file,
		       "GCSE: Replacing the source in insn %d with reg %d ",
		       INSN_UID (insn),
		       REGNO (SET_DEST (PATTERN (NEXT_INSN
						 (insn_computes_expr)))));
	      fprintf (gcse_file, "set in insn %d\n",
		       INSN_UID (insn_computes_expr)); 
	    }
	}
    }

  return changed;
}

/* Classify the cheap native pointer components that can be cheaper
   to recompute than to keep live across a residual-loop join. */
static int
pdp10_classic_carrier_kind (rtx x, rtx *input)
{
  if (GET_MODE (x) != SImode) return 0;
  if (GET_CODE (x) == AND && REG_P (XEXP (x, 0)))
    {
      *input = XEXP (x, 0);
      if (XEXP (x, 1) == GEN_INT (LEFT_HALF)) return 1;
      if (XEXP (x, 1) == GEN_INT (3)) return 2;
    }
  if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_SHIFTRT
      && XVECLEN (x, 0) == 2 && XVECEXP (x, 0, 1) == GEN_INT (2)
      && REG_P (XVECEXP (x, 0, 0)))
    {
      *input = XVECEXP (x, 0, 0);
      return 3;
    }
  return 0;
}

/* Classic GCSE runs before the size PRE filter.  Avoid extending all
   three cheap carriers across a join when the same block recomputes
   a halfword extraction and both components of a native byte index.
   Reuse availability information; this is solely a cost decision. */
static int
pdp10_classic_cheap_join (rtx insn, int bb)
{
  rtx p, set, input, target, mask = NULL_RTX, quotient = NULL_RTX;
  struct expr *expr;
  int kind, k, half = 0, budget = 32;
  kind = pdp10_classic_carrier_kind (SET_SRC (PATTERN (insn)), &target);
  if (!kind || !BASIC_BLOCK (bb)->pred
      || !BASIC_BLOCK (bb)->pred->pred_next) return 0;
  for (p = BLOCK_HEAD (bb); p != NEXT_INSN (BLOCK_END (bb)); p = NEXT_INSN (p))
    {
      if (--budget < 0 || GET_CODE (p) == CALL_INSN) return 0;
      if (GET_CODE (p) != INSN || !(set = single_set (p))) continue;
      k = pdp10_classic_carrier_kind (SET_SRC (set), &input);
      if (!k || !(expr = lookup_expr (SET_SRC (set)))
          || !TEST_BIT (ae_in[bb], expr->bitmap_index)) continue;
      if (k == 1) half = 1;
      else if (k == 2)
        {
          if (mask && !rtx_equal_p (mask, input)) return 0;
          mask = input;
        }
      else
        {
          if (quotient && !rtx_equal_p (quotient, input)) return 0;
          quotient = input;
        }
    }
  return half && mask && quotient && rtx_equal_p (mask, quotient)
    && (kind == 1 || rtx_equal_p (target, mask));
}

/* A word load with an ordinary indexed effective address takes a single
   MOVE, just as a register copy does.  Keeping many such values alive
   over a long region can instead force stores and reloads.  Estimate
   overlap from the available and anticipatable occurrences before
   changing any RTL.  This is a conservative profitability filter, not
   an availability or liveness proof.  */
static sbitmap
pdp10_load_pressure (sbitmap *eligible, sbitmap excluded)
{
  unsigned int i;
  int index, first, last, j, count = 0, budget = 0, pressure = 0;
  int *range, *event;
  sbitmap blocked;
  struct expr *expr;
  struct occr *o;
  rtx x, addr;

  if ((optimize < 2 && !optimize_size)
      || (!TARGET_166 && !TARGET_KA10) || TARGET_EXTENDED)
    return NULL;
  for (j = 0; j < FIRST_PSEUDO_REGISTER; ++j)
    if (!fixed_regs[j])
      ++budget;
  if (n_exprs <= budget)
    return NULL;

  range = (int *) xcalloc (2 * n_exprs, sizeof (int));
  event = (int *) xcalloc (max_cuid + 1, sizeof (int));
  for (i = 0; i < expr_hash_table_size; ++i)
    for (expr = expr_hash_table[i]; expr; expr = expr->next_same_hash)
      {
        x = expr->expr;
        if (GET_CODE (x) != MEM || GET_MODE (x) != SImode
            || MEM_VOLATILE_P (x))
          continue;
        addr = XEXP (x, 0);
        if (!REG_P (addr)
            && !(GET_CODE (addr) == PLUS && REG_P (XEXP (addr, 0))
                 && GET_CODE (XEXP (addr, 1)) == CONST_INT))
          continue;
        index = expr->bitmap_index;
        if (excluded && TEST_BIT (excluded, index))
          continue;
        first = max_cuid;
        last = -1;
        for (o = expr->avail_occr; o; o = o->next)
          if (INSN_CUID (o->insn) < first)
            first = INSN_CUID (o->insn);
        for (o = expr->antic_occr; o; o = o->next)
          if (TEST_BIT (eligible[BLOCK_NUM (o->insn)], index)
              && INSN_CUID (o->insn) > last)
            last = INSN_CUID (o->insn);
        if (last <= first)
          continue;
        range[2 * index] = first;
        range[2 * index + 1] = last;
        ++event[first];
        --event[last];
        ++count;
      }
  if (gcse_file)
    fprintf (gcse_file, "load pressure: candidates=%d budget=%d exprs=%d\n",
             count, budget, n_exprs);
  if (count <= budget)
    {
      free (range);
      free (event);
      return NULL;
    }

  /* Prefix count of positions at which even these candidate carriers
     alone exceed the entire allocatable accumulator set. */
  count = 0;
  for (j = 0; j < max_cuid; ++j)
    {
      pressure += event[j];
      if (pressure > budget)
        ++count;
      event[j] = count;
    }
  if (gcse_file)
    fprintf (gcse_file, "load pressure: excess positions=%d\n", count);
  if (!count)
    {
      free (range);
      free (event);
      return NULL;
    }
  blocked = sbitmap_alloc (n_exprs);
  sbitmap_zero (blocked);
  for (index = 0; index < n_exprs; ++index)
    {
      first = range[2 * index];
      last = range[2 * index + 1];
      if (last > first
          && event[last - 1] > (first ? event[first - 1] : 0))
        SET_BIT (blocked, index);
    }
  free (range);
  free (event);
  return blocked;
}

/* Perform classic GCSE.  This is called by one_classic_gcse_pass after all
   the dataflow analysis has been done.

   The result is non-zero if a change was made.  */

static int
classic_gcse ()
{
  int bb, changed;
  rtx insn;
  sbitmap blocked = pdp10_load_pressure (ae_in, NULL);

  /* Note we start at block 1.  */

  changed = 0;
  for (bb = 1; bb < n_basic_blocks; bb++)
    {
      /* Reset tables used to keep track of what's still valid [since the
	 start of the block].  */
      reset_opr_set_tables ();

      for (insn = BLOCK_HEAD (bb);
	   insn != NULL && insn != NEXT_INSN (BLOCK_END (bb));
	   insn = NEXT_INSN (insn))
	{
	  /* Is insn of form (set (pseudo-reg) ...)?  */
	  if (GET_CODE (insn) == INSN
	      && GET_CODE (PATTERN (insn)) == SET
	      && GET_CODE (SET_DEST (PATTERN (insn))) == REG
	      && REGNO (SET_DEST (PATTERN (insn))) >= FIRST_PSEUDO_REGISTER)
	    {
	      rtx pat = PATTERN (insn);
	      rtx src = SET_SRC (pat);
	      struct expr *expr;

	      if (want_to_gcse_p (src)
		  /* Is the expression recorded?  */
		  && ((expr = lookup_expr (src)) != NULL)
		  /* Is the expression available [at the start of the
		     block]?  */
		  && TEST_BIT (ae_in[bb], expr->bitmap_index)
		  /* Are the operands unchanged since the start of the
		     block?  */
		  && oprs_not_set_p (src, insn))
                {
                  if (TARGET_166 && !TARGET_EXTENDED && optimize_size
                      && flag_strength_reduce && flag_loop_optimize
                      && preserve_loop_step (insn))
                    {
                      if (gcse_file)
                        fprintf (gcse_file, "V2222: retain size loop step %d\n",
                                 INSN_UID (insn));
                    }
                  else if ((!blocked
                            || !TEST_BIT (blocked, expr->bitmap_index))
                           && !(TARGET_166 && !TARGET_EXTENDED && optimize_size
                                && pdp10_classic_cheap_join (insn, bb)))
                    changed |= handle_avail_expr (insn, expr);
                }
	    }

	  /* Keep track of everything modified by this insn.  */
	  /* ??? Need to be careful w.r.t. mods done to INSN.  */
	  if (INSN_P (insn))
	    mark_oprs_set (insn);
	}
    }

  if (blocked)
    sbitmap_free (blocked);
  return changed;
}

/* Top level routine to perform one classic GCSE pass.

   Return non-zero if a change was made.  */

static int
one_classic_gcse_pass (pass)
     int pass;
{
  int changed = 0;

  gcse_subst_count = 0;
  gcse_create_count = 0;

  alloc_expr_hash_table (max_cuid);
  alloc_rd_mem (n_basic_blocks, max_cuid);
  compute_expr_hash_table ();
  if (gcse_file)
    dump_hash_table (gcse_file, "Expression", expr_hash_table,
		     expr_hash_table_size, n_exprs);

  if (n_exprs > 0)
    {
      compute_kill_rd ();
      compute_rd ();
      alloc_avail_expr_mem (n_basic_blocks, n_exprs);
      compute_ae_gen ();
      compute_ae_kill (ae_gen, ae_kill);
      compute_available (ae_gen, ae_kill, ae_out, ae_in);
      changed = classic_gcse ();
      free_avail_expr_mem ();
    }

  free_rd_mem ();
  free_expr_hash_table ();

  if (gcse_file)
    {
      fprintf (gcse_file, "\n");
      fprintf (gcse_file, "GCSE of %s, pass %d: %d bytes needed, %d substs,",
	       current_function_name, pass, bytes_used, gcse_subst_count);
      fprintf (gcse_file, "%d insns created\n", gcse_create_count);
    }

  return changed;
}

/* Compute copy/constant propagation working variables.  */

/* Local properties of assignments.  */
static sbitmap *cprop_pavloc;
static sbitmap *cprop_absaltered;

/* Global properties of assignments (computed from the local properties).  */
static sbitmap *cprop_avin;
static sbitmap *cprop_avout;

/* Allocate vars used for copy/const propagation.  N_BLOCKS is the number of
   basic blocks.  N_SETS is the number of sets.  */

static void
alloc_cprop_mem (n_blocks, n_sets)
     int n_blocks, n_sets;
{
  cprop_pavloc = sbitmap_vector_alloc (n_blocks, n_sets);
  cprop_absaltered = sbitmap_vector_alloc (n_blocks, n_sets);

  cprop_avin = sbitmap_vector_alloc (n_blocks, n_sets);
  cprop_avout = sbitmap_vector_alloc (n_blocks, n_sets);
}

/* Free vars used by copy/const propagation.  */

static void
free_cprop_mem ()
{
  sbitmap_vector_free (cprop_pavloc);
  sbitmap_vector_free (cprop_absaltered);
  sbitmap_vector_free (cprop_avin);
  sbitmap_vector_free (cprop_avout);
}

/* For each block, compute whether X is transparent.  X is either an
   expression or an assignment [though we don't care which, for this context
   an assignment is treated as an expression].  For each block where an
   element of X is modified, set (SET_P == 1) or reset (SET_P == 0) the INDX
   bit in BMAP.  */

static void
compute_transp (x, indx, bmap, set_p)
     rtx x;
     int indx;
     sbitmap *bmap;
     int set_p;
{
  int bb, i, j;
  enum rtx_code code;
  reg_set *r;
  const char *fmt;

  /* repeat is used to turn tail-recursion into iteration since GCC
     can't do it when there's no return value.  */
 repeat:

  if (x == 0)
    return;

  code = GET_CODE (x);
  switch (code)
    {
    case REG:
      if (set_p)
	{
	  if (REGNO (x) < FIRST_PSEUDO_REGISTER)
	    {
	      for (bb = 0; bb < n_basic_blocks; bb++)
		if (TEST_BIT (reg_set_in_block[bb], REGNO (x)))
		  SET_BIT (bmap[bb], indx);
	    }
	  else
	    {
	      for (r = reg_set_table[REGNO (x)]; r != NULL; r = r->next)
		SET_BIT (bmap[BLOCK_NUM (r->insn)], indx);
	    }
	}
      else
	{
	  if (REGNO (x) < FIRST_PSEUDO_REGISTER)
	    {
	      for (bb = 0; bb < n_basic_blocks; bb++)
		if (TEST_BIT (reg_set_in_block[bb], REGNO (x)))
		  RESET_BIT (bmap[bb], indx);
	    }
	  else
	    {
	      for (r = reg_set_table[REGNO (x)]; r != NULL; r = r->next)
		RESET_BIT (bmap[BLOCK_NUM (r->insn)], indx);
	    }
	}

      return;

    case MEM:
      for (bb = 0; bb < n_basic_blocks; bb++)
	{
	  rtx list_entry = canon_modify_mem_list[bb];

	  while (list_entry)
	    {
	      rtx dest, dest_addr;

	      if (GET_CODE (XEXP (list_entry, 0)) == CALL_INSN)
		{
		  if (set_p)
		    SET_BIT (bmap[bb], indx);
		  else
		    RESET_BIT (bmap[bb], indx);
		  break;
		}
	      /* LIST_ENTRY must be an INSN of some kind that sets memory.
		 Examine each hunk of memory that is modified.  */

	      dest = XEXP (list_entry, 0);
	      list_entry = XEXP (list_entry, 1);
	      dest_addr = XEXP (list_entry, 0);
	      
	      if (canon_true_dependence (dest, GET_MODE (dest), dest_addr,
					 x, rtx_addr_varies_p))
		{
		  if (set_p)
		    SET_BIT (bmap[bb], indx);
		  else
		    RESET_BIT (bmap[bb], indx);
		  break;
		}
	      list_entry = XEXP (list_entry, 1);
	    }
	}

      x = XEXP (x, 0);
      goto repeat;

    case PC:
    case CC0: /*FIXME*/
    case CONST:
    case CONST_INT:
    case CONST_DOUBLE:
    case CONST_VECTOR:
    case SYMBOL_REF:
    case LABEL_REF:
    case ADDR_VEC:
    case ADDR_DIFF_VEC:
      return;

    default:
      break;
    }

  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  /* If we are about to do the last recursive call
	     needed at this level, change it into iteration.
	     This function is called enough to be worth it.  */
	  if (i == 0)
	    {
	      x = XEXP (x, i);
	      goto repeat;
	    }

	  compute_transp (XEXP (x, i), indx, bmap, set_p);
	}
      else if (fmt[i] == 'E')
	for (j = 0; j < XVECLEN (x, i); j++)
	  compute_transp (XVECEXP (x, i, j), indx, bmap, set_p);
    }
}

/* Top level routine to do the dataflow analysis needed by copy/const
   propagation.  */

static void
compute_cprop_data ()
{
  compute_local_properties (cprop_absaltered, cprop_pavloc, NULL, 1);
  compute_available (cprop_pavloc, cprop_absaltered,
		     cprop_avout, cprop_avin);
}

/* Copy/constant propagation.  */

/* Maximum number of register uses in an insn that we handle.  */
#define MAX_USES 8

/* Table of uses found in an insn.
   Allocated statically to avoid alloc/free complexity and overhead.  */
static struct reg_use reg_use_table[MAX_USES];

/* Index into `reg_use_table' while building it.  */
static int reg_use_count;

/* Set up a list of register numbers used in INSN.  The found uses are stored
   in `reg_use_table'.  `reg_use_count' is initialized to zero before entry,
   and contains the number of uses in the table upon exit.

   ??? If a register appears multiple times we will record it multiple times.
   This doesn't hurt anything but it will slow things down.  */

static void
find_used_regs (xptr, data)
     rtx *xptr;
     void *data ATTRIBUTE_UNUSED;
{
  int i, j;
  enum rtx_code code;
  const char *fmt;
  rtx x = *xptr;

  /* repeat is used to turn tail-recursion into iteration since GCC
     can't do it when there's no return value.  */
 repeat:
  if (x == 0)
    return;

  code = GET_CODE (x);
  if (REG_P (x))
    {
      if (reg_use_count == MAX_USES)
	return;

      reg_use_table[reg_use_count].reg_rtx = x;
      reg_use_count++;
    }

  /* Recursively scan the operands of this expression.  */

  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  /* If we are about to do the last recursive call
	     needed at this level, change it into iteration.
	     This function is called enough to be worth it.  */
	  if (i == 0)
	    {
	      x = XEXP (x, 0);
	      goto repeat;
	    }

	  find_used_regs (&XEXP (x, i), data);
	}
      else if (fmt[i] == 'E')
	for (j = 0; j < XVECLEN (x, i); j++)
	  find_used_regs (&XVECEXP (x, i, j), data);
    }
}

/* Try to replace all non-SET_DEST occurrences of FROM in INSN with TO.
   Returns non-zero is successful.  */

static int
try_replace_reg (from, to, insn)
     rtx from, to, insn;
{
  rtx note = find_reg_equal_equiv_note (insn);
  rtx src = 0;
  int success = 0;
  rtx set = single_set (insn);

  success = validate_replace_src (from, to, insn);

  /* If above failed and this is a single set, try to simplify the source of
     the set given our substitution.  We could perhaps try this for multiple
     SETs, but it probably won't buy us anything.  */
  if (!success && set != 0)
    {
      src = simplify_replace_rtx (SET_SRC (set), from, to);

      if (!rtx_equal_p (src, SET_SRC (set))
	  && validate_change (insn, &SET_SRC (set), src, 0))
	success = 1;
    }

  /* If we've failed to do replacement, have a single SET, and don't already
     have a note, add a REG_EQUAL note to not lose information.  */
  if (!success && note == 0 && set != 0)
    note = set_unique_reg_note (insn, REG_EQUAL, copy_rtx (src));

  /* If there is already a NOTE, update the expression in it with our
     replacement.  */
  else if (note != 0)
    XEXP (note, 0) = simplify_replace_rtx (XEXP (note, 0), from, to);

  /* REG_EQUAL may get simplified into register.
     We don't allow that. Remove that note. This code ought
     not to hapen, because previous code ought to syntetize
     reg-reg move, but be on the safe side.  */
  if (note && REG_P (XEXP (note, 0)))
    remove_note (insn, note);

  return success;
}

/* Find a set of REGNOs that are available on entry to INSN's block.  Returns
   NULL no such set is found.  */

static struct expr *
find_avail_set (regno, insn)
     int regno;
     rtx insn;
{
  /* SET1 contains the last set found that can be returned to the caller for
     use in a substitution.  */
  struct expr *set1 = 0;
 
  /* Loops are not possible here.  To get a loop we would need two sets
     available at the start of the block containing INSN.  ie we would
     need two sets like this available at the start of the block:

       (set (reg X) (reg Y))
       (set (reg Y) (reg X))

     This can not happen since the set of (reg Y) would have killed the
     set of (reg X) making it unavailable at the start of this block.  */
  while (1)
    {
      rtx src;
      struct expr *set = lookup_set (regno, NULL_RTX);

      /* Find a set that is available at the start of the block
	 which contains INSN.  */
      while (set)
	{
	  if (TEST_BIT (cprop_avin[BLOCK_NUM (insn)], set->bitmap_index))
	    break;
	  set = next_set (regno, set);
	}

      /* If no available set was found we've reached the end of the
	 (possibly empty) copy chain.  */
      if (set == 0)
 	break;

      if (GET_CODE (set->expr) != SET)
	abort ();

      src = SET_SRC (set->expr);

      /* We know the set is available.
	 Now check that SRC is ANTLOC (i.e. none of the source operands
	 have changed since the start of the block).  

         If the source operand changed, we may still use it for the next
         iteration of this loop, but we may not use it for substitutions.  */

      if (CONSTANT_P (src) || oprs_not_set_p (src, insn))
	set1 = set;

      /* If the source of the set is anything except a register, then
	 we have reached the end of the copy chain.  */
      if (GET_CODE (src) != REG)
	break;

      /* Follow the copy chain, ie start another iteration of the loop
	 and see if we have an available copy into SRC.  */
      regno = REGNO (src);
    }

  /* SET1 holds the last set that was available and anticipatable at
     INSN.  */
  return set1;
}

/* Subroutine of cprop_insn that tries to propagate constants into
   JUMP_INSNS.  INSN must be a conditional jump.  FROM is what we will try to
   replace, SRC is the constant we will try to substitute for it.  Returns
   nonzero if a change was made.  We know INSN has just a SET.  */

static int
cprop_jump (bb, insn, from, src)
     rtx insn;
     rtx from;
     rtx src;
     basic_block bb;
{
  rtx set = PATTERN (insn);
  rtx new = simplify_replace_rtx (SET_SRC (set), from, src);

  /* If no simplification can be made, then try the next
     register.  */
  if (rtx_equal_p (new, SET_SRC (set)))
    return 0;
 
  /* If this is now a no-op delete it, otherwise this must be a valid insn.  */
  if (new == pc_rtx)
    delete_insn (insn);
  else
    {
      if (! validate_change (insn, &SET_SRC (set), new, 0))
	return 0;

      /* If this has turned into an unconditional jump,
	 then put a barrier after it so that the unreachable
	 code will be deleted.  */
      if (GET_CODE (SET_SRC (set)) == LABEL_REF)
	emit_barrier_after (insn);
     }

  run_jump_opt_after_gcse = 1;

  const_prop_count++;
  if (gcse_file != NULL)
    {
      fprintf (gcse_file,
	       "CONST-PROP: Replacing reg %d in insn %d with constant ",
	       REGNO (from), INSN_UID (insn));
      print_rtl (gcse_file, src);
      fprintf (gcse_file, "\n");
    }
  purge_dead_edges (bb);

  return 1;
}

#ifdef HAVE_cc0

/* Subroutine of cprop_insn that tries to propagate constants into JUMP_INSNS
   for machines that have CC0.  INSN is a single set that stores into CC0;
   the insn following it is a conditional jump.  REG_USED is the use we will
   try to replace, SRC is the constant we will try to substitute for it.
   Returns nonzero if a change was made.  */

static int
cprop_cc0_jump (bb, insn, reg_used, src)
     basic_block bb;
     rtx insn;
     struct reg_use *reg_used;
     rtx src;
{
  /* First substitute in the SET_SRC of INSN, then substitute that for
     CC0 in JUMP.  */
  rtx jump = NEXT_INSN (insn);
  rtx new_src = simplify_replace_rtx (SET_SRC (PATTERN (insn)),
				      reg_used->reg_rtx, src);

  if (! cprop_jump (bb, jump, cc0_rtx, new_src))
    return 0;

  /* If we succeeded, delete the cc0 setter.  */
  delete_insn (insn);

  return 1;
}
#endif
 
/* Keep a user cursor's explicit constant-step update intact.  Copy
   propagation from the preceding block can replace its input by a
   different temporary on every step, obscuring the common register
   and forcing old cursor values to stay live.  Require the adjacent
   copy, addition and write-back in one block; other uses still allow
   ordinary propagation.  This changes profitability, not availability.  */
static int
pdp10_cprop_cursor_update (basic_block bb, rtx insn, rtx from, rtx to)
{
  rtx set, temp, step, p;

  if (!TARGET_166 || TARGET_EXTENDED || optimize < 2
      || GET_MODE (from) != SImode || GET_MODE (to) != SImode
      || !REG_USERVAR_P (from) || REG_USERVAR_P (to)
      || GET_CODE (insn) != INSN || GET_CODE (PATTERN (insn)) != SET)
    return 0;
  set = PATTERN (insn);
  temp = SET_DEST (set);
  if (!REG_P (temp) || GET_MODE (temp) != SImode
      || REGNO (temp) < FIRST_PSEUDO_REGISTER || REG_USERVAR_P (temp)
      || !rtx_equal_p (SET_SRC (set), from))
    return 0;
  p = next_nonnote_insn (insn);
  if (!p || GET_CODE (p) != INSN || BLOCK_FOR_INSN (p) != bb
      || GET_CODE (PATTERN (p)) != SET)
    return 0;
  set = PATTERN (p);
  step = SET_SRC (set);
  if (!REG_P (SET_DEST (set)) || GET_MODE (SET_DEST (set)) != SImode
      || REGNO (SET_DEST (set)) < FIRST_PSEUDO_REGISTER
      || REG_USERVAR_P (SET_DEST (set))
      || GET_CODE (step) != PLUS || GET_MODE (step) != SImode
      || !rtx_equal_p (XEXP (step, 0), temp)
      || GET_CODE (XEXP (step, 1)) != CONST_INT
      || INTVAL (XEXP (step, 1)) == 0)
    return 0;
  temp = SET_DEST (set);
  p = next_nonnote_insn (p);
  if (!p || GET_CODE (p) != INSN || BLOCK_FOR_INSN (p) != bb
      || GET_CODE (PATTERN (p)) != SET)
    return 0;
  set = PATTERN (p);
  return rtx_equal_p (SET_DEST (set), from)
    && rtx_equal_p (SET_SRC (set), temp);
}

/* A local pointer advance finishes by updating the copied pointer
   and restoring the descriptor from its zero-address carrier.  When
   the original copy reaches this block, propagating only the source
   of the destructive addition separates its input and result ACs
   and keeps the original pointer live through the intervening loop.
   Keep the tied addition; ordinary copy coalescing can then remove
   the original copy.  The source of that copy need not have the
   optional REG_POINTER annotation: arithmetic expansion may have
   constructed it as an integer temporary.  The copy and descriptor
   merge establish the relevant value and use, respectively.  */
static int
pdp10_cprop_pointer_merge (basic_block bb, rtx insn, rtx from, rtx to)
{
  rtx set, sum, carrier, next, merge;

  if ((!TARGET_166 && !TARGET_KA10) || TARGET_EXTENDED
      || (!optimize_size && optimize < 2)
      || GET_MODE (from) != SImode || GET_MODE (to) != SImode
      || !REG_POINTER (from)
      || GET_CODE (insn) != INSN)
    return 0;
  set = single_set (insn);
  if (!set || !rtx_equal_p (SET_DEST (set), from))
    return 0;
  sum = SET_SRC (set);
  if (GET_CODE (sum) != PLUS || GET_MODE (sum) != SImode
      || !rtx_equal_p (XEXP (sum, 0), from))
    return 0;
  carrier = XEXP (sum, 1);
  if (!REG_P (carrier))
    return 0;
  next = next_nonnote_insn (insn);
  if (!next || GET_CODE (next) != INSN || BLOCK_FOR_INSN (next) != bb
      || recog_memoized (next) != CODE_FOR_pdp10_merge_lh)
    return 0;
  merge = single_set (next);
  return merge && rtx_equal_p (SET_DEST (merge), from)
    && reg_mentioned_p (from, SET_SRC (merge))
    && reg_mentioned_p (carrier, SET_SRC (merge));
}

/* Perform constant and copy propagation on INSN.
   The result is non-zero if a change was made.  */

static int
cprop_insn (bb, insn, alter_jumps)
     basic_block bb;
     rtx insn;
     int alter_jumps;
{
  struct reg_use *reg_used;
  int changed = 0;
  rtx note;

  if (!INSN_P (insn))
    return 0;

  reg_use_count = 0;
  note_uses (&PATTERN (insn), find_used_regs, NULL);
  
  note = find_reg_equal_equiv_note (insn);

  /* We may win even when propagating constants into notes.  */
  if (note)
    find_used_regs (&XEXP (note, 0), NULL);

  for (reg_used = &reg_use_table[0]; reg_use_count > 0;
       reg_used++, reg_use_count--)
    {
      unsigned int regno = REGNO (reg_used->reg_rtx);
      rtx pat, src;
      struct expr *set;

      /* Ignore registers created by GCSE.
	 We do this because ...  */
      if (regno >= max_gcse_regno)
	continue;

      /* If the register has already been set in this block, there's
	 nothing we can do.  */
      if (! oprs_not_set_p (reg_used->reg_rtx, insn))
	continue;

      /* Find an assignment that sets reg_used and is available
	 at the start of the block.  */
      set = find_avail_set (regno, insn);
      if (! set)
	continue;
  
      pat = set->expr;
      /* ??? We might be able to handle PARALLELs.  Later.  */
      if (GET_CODE (pat) != SET)
	abort ();

      src = SET_SRC (pat);

      /* Constant propagation.  */
      if (CONSTANT_P (src))
	{
	  /* Handle normal insns first.  */
	  if (GET_CODE (insn) == INSN
	      && try_replace_reg (reg_used->reg_rtx, src, insn))
	    {
	      changed = 1;
	      const_prop_count++;
	      if (gcse_file != NULL)
		{
		  fprintf (gcse_file, "CONST-PROP: Replacing reg %d in ",
			   regno);
		  fprintf (gcse_file, "insn %d with constant ",
			   INSN_UID (insn));
		  print_rtl (gcse_file, src);
		  fprintf (gcse_file, "\n");
		}

	      /* The original insn setting reg_used may or may not now be
		 deletable.  We leave the deletion to flow.  */
	    }

	  /* Try to propagate a CONST_INT into a conditional jump.
	     We're pretty specific about what we will handle in this
	     code, we can extend this as necessary over time.

	     Right now the insn in question must look like
	     (set (pc) (if_then_else ...))  */
	  else if (alter_jumps
		   && GET_CODE (insn) == JUMP_INSN
		   && condjump_p (insn)
		   && ! simplejump_p (insn))
	    changed |= cprop_jump (bb, insn, reg_used->reg_rtx, src);

#ifdef HAVE_cc0
	  /* Similar code for machines that use a pair of CC0 setter and
	     conditional jump insn.  */
	  else if (alter_jumps
		   && GET_CODE (PATTERN (insn)) == SET
		   && SET_DEST (PATTERN (insn)) == cc0_rtx
		   && GET_CODE (NEXT_INSN (insn)) == JUMP_INSN
		   && condjump_p (NEXT_INSN (insn))
		   && ! simplejump_p (NEXT_INSN (insn))
		   && cprop_cc0_jump (bb, insn, reg_used, src))
	    {
	      changed = 1;
	      break;
	    }
#endif
	}
      else if (GET_CODE (src) == REG
	       && REGNO (src) >= FIRST_PSEUDO_REGISTER
	       && REGNO (src) != regno)
	{
          if (pdp10_cprop_cursor_update (bb, insn, reg_used->reg_rtx, src)
              || pdp10_cprop_pointer_merge (bb, insn, reg_used->reg_rtx, src))
            continue;
	  if (try_replace_reg (reg_used->reg_rtx, src, insn))
	    {
	      changed = 1;
	      copy_prop_count++;
	      if (gcse_file != NULL)
		{
		  fprintf (gcse_file, "COPY-PROP: Replacing reg %d in insn %d",
			   regno, INSN_UID (insn));
		  fprintf (gcse_file, " with reg %d\n", REGNO (src));
		}

	      /* The original insn setting reg_used may or may not now be
		 deletable.  We leave the deletion to flow.  */
	      /* FIXME: If it turns out that the insn isn't deletable,
		 then we may have unnecessarily extended register lifetimes
		 and made things worse.  */
	    }
	}
    }

  return changed;
}

/* Forward propagate copies.  This includes copies and constants.  Return
   non-zero if a change was made.  */

static int
cprop (alter_jumps)
     int alter_jumps;
{
  int bb, changed;
  rtx insn;

  /* Note we start at block 1.  */

  changed = 0;
  for (bb = 1; bb < n_basic_blocks; bb++)
    {
      /* Reset tables used to keep track of what's still valid [since the
	 start of the block].  */
      reset_opr_set_tables ();

      for (insn = BLOCK_HEAD (bb);
	   insn != NULL && insn != NEXT_INSN (BLOCK_END (bb));
	   insn = NEXT_INSN (insn))
	if (INSN_P (insn))
	  {
	    changed |= cprop_insn (BASIC_BLOCK (bb), insn, alter_jumps);

	    /* Keep track of everything modified by this insn.  */
	    /* ??? Need to be careful w.r.t. mods done to INSN.  Don't
	       call mark_oprs_set if we turned the insn into a NOTE.  */
	    if (GET_CODE (insn) != NOTE)
	      mark_oprs_set (insn);
	  }
    }

  if (gcse_file != NULL)
    fprintf (gcse_file, "\n");

  return changed;
}

/* Perform one copy/constant propagation pass.
   F is the first insn in the function.
   PASS is the pass count.  */

static int
one_cprop_pass (pass, alter_jumps)
     int pass;
     int alter_jumps;
{
  int changed = 0;

  const_prop_count = 0;
  copy_prop_count = 0;

  alloc_set_hash_table (max_cuid);
  compute_set_hash_table ();
  if (gcse_file)
    dump_hash_table (gcse_file, "SET", set_hash_table, set_hash_table_size,
		     n_sets);
  if (n_sets > 0)
    {
      alloc_cprop_mem (n_basic_blocks, n_sets);
      compute_cprop_data ();
      changed = cprop (alter_jumps);
      free_cprop_mem ();
    }

  free_set_hash_table ();

  if (gcse_file)
    {
      fprintf (gcse_file, "CPROP of %s, pass %d: %d bytes needed, ",
	       current_function_name, pass, bytes_used);
      fprintf (gcse_file, "%d const props, %d copy props\n\n",
	       const_prop_count, copy_prop_count);
    }

  return changed;
}

/* Compute PRE+LCM working variables.  */

/* Local properties of expressions.  */
/* Nonzero for expressions that are transparent in the block.  */
static sbitmap *transp;

/* Nonzero for expressions that are transparent at the end of the block.
   This is only zero for expressions killed by abnormal critical edge
   created by a calls.  */
static sbitmap *transpout;

/* Nonzero for expressions that are computed (available) in the block.  */
static sbitmap *comp;

/* Nonzero for expressions that are locally anticipatable in the block.  */
static sbitmap *antloc;

/* Nonzero for expressions where this block is an optimal computation
   point.  */
static sbitmap *pre_optimal;

/* Nonzero for expressions which are redundant in a particular block.  */
static sbitmap *pre_redundant;

/* Nonzero for expressions which should be inserted on a specific edge.  */
static sbitmap *pre_insert_map;

/* Nonzero for expressions which should be deleted in a specific block.  */
static sbitmap *pre_delete_map;

/* Contains the edge_list returned by pre_edge_lcm.  */
static struct edge_list *edge_list;

/* Redundant insns.  */
static sbitmap pre_redundant_insns;

/* Allocate vars used for PRE analysis.  */

static void
alloc_pre_mem (n_blocks, n_exprs)
     int n_blocks, n_exprs;
{
  transp = sbitmap_vector_alloc (n_blocks, n_exprs);
  comp = sbitmap_vector_alloc (n_blocks, n_exprs);
  antloc = sbitmap_vector_alloc (n_blocks, n_exprs);

  pre_optimal = NULL;
  pre_redundant = NULL;
  pre_insert_map = NULL;
  pre_delete_map = NULL;
  ae_in = NULL;
  ae_out = NULL;
  ae_kill = sbitmap_vector_alloc (n_blocks, n_exprs);

  /* pre_insert and pre_delete are allocated later.  */
}

/* Free vars used for PRE analysis.  */

static void
free_pre_mem ()
{
  sbitmap_vector_free (transp);
  sbitmap_vector_free (comp);

  /* ANTLOC and AE_KILL are freed just after pre_lcm finishes.  */

  if (pre_optimal)
    sbitmap_vector_free (pre_optimal);
  if (pre_redundant)
    sbitmap_vector_free (pre_redundant);
  if (pre_insert_map)
    sbitmap_vector_free (pre_insert_map);
  if (pre_delete_map)
    sbitmap_vector_free (pre_delete_map);
  if (ae_in)
    sbitmap_vector_free (ae_in);
  if (ae_out)
    sbitmap_vector_free (ae_out);

  transp = comp = NULL;
  pre_optimal = pre_redundant = pre_insert_map = pre_delete_map = NULL;
  ae_in = ae_out = NULL;
}

/* Top level routine to do the dataflow analysis needed by PRE.  */

static void
compute_pre_data ()
{
  sbitmap trapping_expr;
  int i;
  unsigned int ui;

  compute_local_properties (transp, comp, antloc, 0);
  sbitmap_vector_zero (ae_kill, n_basic_blocks);

  /* Collect expressions which might trap.  */
  trapping_expr = sbitmap_alloc (n_exprs);
  sbitmap_zero (trapping_expr);
  for (ui = 0; ui < expr_hash_table_size; ui++)
    {
      struct expr *e;
      for (e = expr_hash_table[ui]; e != NULL; e = e->next_same_hash)
	if (may_trap_p (e->expr))
	  SET_BIT (trapping_expr, e->bitmap_index);
    }

  /* Compute ae_kill for each basic block using:

     ~(TRANSP | COMP)

     This is significantly faster than compute_ae_kill.  */

  for (i = 0; i < n_basic_blocks; i++)
    {
      edge e;

      /* If the current block is the destination of an abnormal edge, we
	 kill all trapping expressions because we won't be able to properly
	 place the instruction on the edge.  So make them neither
	 anticipatable nor transparent.  This is fairly conservative.  */
      for (e = BASIC_BLOCK (i)->pred; e ; e = e->pred_next)
	if (e->flags & EDGE_ABNORMAL)
	  {
	    sbitmap_difference (antloc[i], antloc[i], trapping_expr);
	    sbitmap_difference (transp[i], transp[i], trapping_expr);
	    break;
	  }

      sbitmap_a_or_b (ae_kill[i], transp[i], comp[i]);
      sbitmap_not (ae_kill[i], ae_kill[i]);
    }

  edge_list = pre_edge_lcm (gcse_file, n_exprs, transp, comp, antloc,
			    ae_kill, &pre_insert_map, &pre_delete_map);
  sbitmap_vector_free (antloc);
  antloc = NULL;
  sbitmap_vector_free (ae_kill);
  ae_kill = NULL; 
  sbitmap_free (trapping_expr);
}

/* PRE utilities */

/* Return non-zero if an occurrence of expression EXPR in OCCR_BB would reach
   block BB.

   VISITED is a pointer to a working buffer for tracking which BB's have
   been visited.  It is NULL for the top-level call.

   We treat reaching expressions that go through blocks containing the same
   reaching expression as "not reaching".  E.g. if EXPR is generated in blocks
   2 and 3, INSN is in block 4, and 2->3->4, we treat the expression in block
   2 as not reaching.  The intent is to improve the probability of finding
   only one reaching expression and to reduce register lifetimes by picking
   the closest such expression.  */

static int
pre_expr_reaches_here_p_work (occr_bb, expr, bb, visited)
     basic_block occr_bb;
     struct expr *expr;
     basic_block bb;
     char *visited;
{
  edge pred;

  for (pred = bb->pred; pred != NULL; pred = pred->pred_next)
    {
      basic_block pred_bb = pred->src;

      if (pred->src == ENTRY_BLOCK_PTR
	  /* Has predecessor has already been visited?  */
	  || visited[pred_bb->index])
	;/* Nothing to do.  */

      /* Does this predecessor generate this expression?  */
      else if (TEST_BIT (comp[pred_bb->index], expr->bitmap_index))
	{
	  /* Is this the occurrence we're looking for?
	     Note that there's only one generating occurrence per block
	     so we just need to check the block number.  */
	  if (occr_bb == pred_bb)
	    return 1;

	  visited[pred_bb->index] = 1;
	}
      /* Ignore this predecessor if it kills the expression.  */
      else if (! TEST_BIT (transp[pred_bb->index], expr->bitmap_index))
	visited[pred_bb->index] = 1;

      /* Neither gen nor kill.  */
      else
	{
	  visited[pred_bb->index] = 1;
	  if (pre_expr_reaches_here_p_work (occr_bb, expr, pred_bb, visited))
	    return 1;
	}
    }

  /* All paths have been checked.  */
  return 0;
}

/* The wrapper for pre_expr_reaches_here_work that ensures that any
   memory allocated for that function is returned.  */

static int
pre_expr_reaches_here_p (occr_bb, expr, bb)
     basic_block occr_bb;
     struct expr *expr;
     basic_block bb;
{
  int rval;
  char *visited = (char *) xcalloc (n_basic_blocks, 1);

  rval = pre_expr_reaches_here_p_work (occr_bb, expr, bb, visited);

  free (visited);
  return rval;
}


/* Given an expr, generate RTL which we can insert at the end of a BB,
   or on an edge.  Set the block number of any insns generated to 
   the value of BB.  */

static rtx
process_insert_insn (expr)
     struct expr *expr;
{
  rtx reg = expr->reaching_reg;
  rtx exp = copy_rtx (expr->expr);
  rtx pat;

  start_sequence ();

  /* If the expression is something that's an operand, like a constant,
     just copy it to a register.  */
  if (general_operand (exp, GET_MODE (reg)))
    emit_move_insn (reg, exp);

  /* Otherwise, make a new insn to compute this expression and make sure the
     insn will be recognized (this also adds any needed CLOBBERs).  Copy the
     expression to make sure we don't have any sharing issues.  */
  else if (insn_invalid_p (emit_insn (gen_rtx_SET (VOIDmode, reg, exp))))
    abort ();
  
  pat = gen_sequence ();
  end_sequence ();

  return pat;
}
  
/* Add EXPR to the end of basic block BB.

   This is used by both the PRE and code hoisting.

   For PRE, we want to verify that the expr is either transparent
   or locally anticipatable in the target block.  This check makes
   no sense for code hoisting.  */

static void
insert_insn_end_bb (expr, bb, pre)
     struct expr *expr;
     basic_block bb;
     int pre;
{
  rtx insn = bb->end;
  rtx new_insn;
  rtx reg = expr->reaching_reg;
  int regno = REGNO (reg);
  rtx pat;
  int i;

  pat = process_insert_insn (expr);

  /* If the last insn is a jump, insert EXPR in front [taking care to
     handle cc0, etc. properly].  Similary we need to care trapping
     instructions in presence of non-call exceptions.  */

  if (GET_CODE (insn) == JUMP_INSN
      || (GET_CODE (insn) == INSN
	  && (bb->succ->succ_next || (bb->succ->flags & EDGE_ABNORMAL))))
    {
#ifdef HAVE_cc0
      rtx note;
#endif
      /* It should always be the case that we can put these instructions
	 anywhere in the basic block with performing PRE optimizations.
	 Check this.  */
      if (GET_CODE (insn) == INSN && pre
	  && !TEST_BIT (antloc[bb->index], expr->bitmap_index)
          && !TEST_BIT (transp[bb->index], expr->bitmap_index))
	abort ();

      /* If this is a jump table, then we can't insert stuff here.  Since
	 we know the previous real insn must be the tablejump, we insert
	 the new instruction just before the tablejump.  */
      if (GET_CODE (PATTERN (insn)) == ADDR_VEC
	  || GET_CODE (PATTERN (insn)) == ADDR_DIFF_VEC)
	insn = prev_real_insn (insn);

#ifdef HAVE_cc0
      /* FIXME: 'twould be nice to call prev_cc0_setter here but it aborts
	 if cc0 isn't set.  */
      note = find_reg_note (insn, REG_CC_SETTER, NULL_RTX);
      if (note)
	insn = XEXP (note, 0);
      else
	{
	  rtx maybe_cc0_setter = prev_nonnote_insn (insn);
	  if (maybe_cc0_setter
	      && INSN_P (maybe_cc0_setter)
	      && sets_cc0_p (PATTERN (maybe_cc0_setter)))
	    insn = maybe_cc0_setter;
	}
#endif
      /* FIXME: What if something in cc0/jump uses value set in new insn?  */
      new_insn = emit_insn_before (pat, insn);
    }

  /* Likewise if the last insn is a call, as will happen in the presence
     of exception handling.  */
  else if (GET_CODE (insn) == CALL_INSN
	   && (bb->succ->succ_next || (bb->succ->flags & EDGE_ABNORMAL)))
    {
      /* Keeping in mind SMALL_REGISTER_CLASSES and parameters in registers,
	 we search backward and place the instructions before the first
	 parameter is loaded.  Do this for everyone for consistency and a
	 presumtion that we'll get better code elsewhere as well.  

	 It should always be the case that we can put these instructions
	 anywhere in the basic block with performing PRE optimizations.
	 Check this.  */

      if (pre
	  && !TEST_BIT (antloc[bb->index], expr->bitmap_index)
          && !TEST_BIT (transp[bb->index], expr->bitmap_index))
	abort ();

      /* Since different machines initialize their parameter registers
	 in different orders, assume nothing.  Collect the set of all
	 parameter registers.  */
      insn = find_first_parameter_load (insn, bb->head);

      /* If we found all the parameter loads, then we want to insert
	 before the first parameter load.

	 If we did not find all the parameter loads, then we might have
	 stopped on the head of the block, which could be a CODE_LABEL.
	 If we inserted before the CODE_LABEL, then we would be putting
	 the insn in the wrong basic block.  In that case, put the insn
	 after the CODE_LABEL.  Also, respect NOTE_INSN_BASIC_BLOCK.  */
      while (GET_CODE (insn) == CODE_LABEL
	     || NOTE_INSN_BASIC_BLOCK_P (insn))
	insn = NEXT_INSN (insn);

      new_insn = emit_insn_before (pat, insn);
    }
  else
    new_insn = emit_insn_after (pat, insn);

  /* Keep block number table up to date.
     Note, PAT could be a multiple insn sequence, we have to make
     sure that each insn in the sequence is handled.  */
  if (GET_CODE (pat) == SEQUENCE)
    {
      for (i = 0; i < XVECLEN (pat, 0); i++)
	{
	  rtx insn = XVECEXP (pat, 0, i);
	  if (INSN_P (insn))
	    add_label_notes (PATTERN (insn), new_insn);

	  note_stores (PATTERN (insn), record_set_info, insn);
	}
    }
  else
    {
      add_label_notes (pat, new_insn);

      /* Keep register set table up to date.  */
      record_one_set (regno, new_insn);
    }

  gcse_create_count++;

  if (gcse_file)
    {
      fprintf (gcse_file, "PRE/HOIST: end of bb %d, insn %d, ",
	       bb->index, INSN_UID (new_insn));
      fprintf (gcse_file, "copying expression %d to reg %d\n",
	       expr->bitmap_index, regno);
    }
}

/* Insert partially redundant expressions on edges in the CFG to make
   the expressions fully redundant.  */

static int
pre_edge_insert (edge_list, index_map)
     struct edge_list *edge_list;
     struct expr **index_map;
{
  int e, i, j, num_edges, set_size, did_insert = 0;
  sbitmap *inserted;

  /* Where PRE_INSERT_MAP is nonzero, we add the expression on that edge
     if it reaches any of the deleted expressions.  */

  set_size = pre_insert_map[0]->size;
  num_edges = NUM_EDGES (edge_list);
  inserted = sbitmap_vector_alloc (num_edges, n_exprs);
  sbitmap_vector_zero (inserted, num_edges);

  for (e = 0; e < num_edges; e++)
    {
      int indx;
      basic_block bb = INDEX_EDGE_PRED_BB (edge_list, e);

      for (i = indx = 0; i < set_size; i++, indx += SBITMAP_ELT_BITS)
	{
	  SBITMAP_ELT_TYPE insert = pre_insert_map[e]->elms[i];

	  for (j = indx; insert && j < n_exprs; j++, insert >>= 1)
	    if ((insert & 1) != 0 && index_map[j]->reaching_reg != NULL_RTX)
	      {
		struct expr *expr = index_map[j];
		struct occr *occr;

		/* Now look at each deleted occurrence of this expression.  */
		for (occr = expr->antic_occr; occr != NULL; occr = occr->next)
		  {
		    if (! occr->deleted_p)
		      continue;

		    /* Insert this expression on this edge if if it would
		       reach the deleted occurrence in BB.  */
		    if (!TEST_BIT (inserted[e], j))
		      {
			rtx insn;
			edge eg = INDEX_EDGE (edge_list, e);

			/* We can't insert anything on an abnormal and
			   critical edge, so we insert the insn at the end of
			   the previous block. There are several alternatives
			   detailed in Morgans book P277 (sec 10.5) for
			   handling this situation.  This one is easiest for
			   now.  */

			if ((eg->flags & EDGE_ABNORMAL) == EDGE_ABNORMAL)
			  insert_insn_end_bb (index_map[j], bb, 0);
			else
			  {
			    insn = process_insert_insn (index_map[j]);
			    insert_insn_on_edge (insn, eg);
			  }

			if (gcse_file)
			  {
			    fprintf (gcse_file, "PRE/HOIST: edge (%d,%d), ",
				     bb->index,
				     INDEX_EDGE_SUCC_BB (edge_list, e)->index);
			    fprintf (gcse_file, "copy expression %d\n",
				     expr->bitmap_index);
			  }

			update_ld_motion_stores (expr);
			SET_BIT (inserted[e], j);
			did_insert = 1;
			gcse_create_count++;
		      }
		  }
	      }
	}
    }

  sbitmap_vector_free (inserted);
  return did_insert;
}

/* Copy the result of INSN to REG.  INDX is the expression number.  */

static void
pre_insert_copy_insn (expr, insn)
     struct expr *expr;
     rtx insn;
{
  rtx reg = expr->reaching_reg;
  int regno = REGNO (reg);
  int indx = expr->bitmap_index;
  rtx set = single_set (insn);
  rtx new_insn;

  if (!set)
    abort ();

  new_insn = emit_insn_after (gen_move_insn (reg, SET_DEST (set)), insn);

  /* Keep register set table up to date.  */
  record_one_set (regno, new_insn);

  gcse_create_count++;

  if (gcse_file)
    fprintf (gcse_file,
	     "PRE: bb %d, insn %d, copy expression %d in insn %d to reg %d\n",
	      BLOCK_NUM (insn), INSN_UID (new_insn), indx,
	      INSN_UID (insn), regno);
  update_ld_motion_stores (expr);
}

/* Copy available expressions that reach the redundant expression
   to `reaching_reg'.  */

static void
pre_insert_copies ()
{
  unsigned int i;
  struct expr *expr;
  struct occr *occr;
  struct occr *avail;

  /* For each available expression in the table, copy the result to
     `reaching_reg' if the expression reaches a deleted one.

     ??? The current algorithm is rather brute force.
     Need to do some profiling.  */

  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr != NULL; expr = expr->next_same_hash)
      {
	/* If the basic block isn't reachable, PPOUT will be TRUE.  However,
	   we don't want to insert a copy here because the expression may not
	   really be redundant.  So only insert an insn if the expression was
	   deleted.  This test also avoids further processing if the
	   expression wasn't deleted anywhere.  */
	if (expr->reaching_reg == NULL)
	  continue;

	for (occr = expr->antic_occr; occr != NULL; occr = occr->next)
	  {
	    if (! occr->deleted_p)
	      continue;

	    for (avail = expr->avail_occr; avail != NULL; avail = avail->next)
	      {
		rtx insn = avail->insn;

		/* No need to handle this one if handled already.  */
		if (avail->copied_p)
		  continue;

		/* Don't handle this one if it's a redundant one.  */
		if (TEST_BIT (pre_redundant_insns, INSN_CUID (insn)))
		  continue;

		/* Or if the expression doesn't reach the deleted one.  */
		if (! pre_expr_reaches_here_p (BLOCK_FOR_INSN (avail->insn), 
					       expr,
					       BLOCK_FOR_INSN (occr->insn)))
		  continue;

		/* Copy the result of avail to reaching_reg.  */
		pre_insert_copy_insn (expr, insn);
		avail->copied_p = 1;
	      }
	  }
      }
}

/* Delete redundant computations.
   Deletion is done by changing the insn to copy the `reaching_reg' of
   the expression into the result of the SET.  It is left to later passes
   (cprop, cse2, flow, combine, regmove) to propagate the copy or eliminate it.

   Returns non-zero if a change is made.  */

static int
pre_delete ()
{
  unsigned int i;
  int changed;
  struct expr *expr;
  struct occr *occr;

  changed = 0;
  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr != NULL; expr = expr->next_same_hash)
      {
	int indx = expr->bitmap_index;

	/* We only need to search antic_occr since we require
	   ANTLOC != 0.  */

	for (occr = expr->antic_occr; occr != NULL; occr = occr->next)
	  {
	    rtx insn = occr->insn;
	    rtx set;
	    basic_block bb = BLOCK_FOR_INSN (insn);

	    if (TEST_BIT (pre_delete_map[bb->index], indx))
	      {
		set = single_set (insn);
		if (! set)
		  abort ();

		/* Create a pseudo-reg to store the result of reaching
		   expressions into.  Get the mode for the new pseudo from
		   the mode of the original destination pseudo.  */
		if (expr->reaching_reg == NULL)
		  expr->reaching_reg
		    = gen_reg_rtx (GET_MODE (SET_DEST (set)));

		/* In theory this should never fail since we're creating
		   a reg->reg copy.

		   However, on the x86 some of the movXX patterns actually
		   contain clobbers of scratch regs.  This may cause the
		   insn created by validate_change to not match any pattern
		   and thus cause validate_change to fail.  */
		if (validate_change (insn, &SET_SRC (set),
				     expr->reaching_reg, 0))
		  {
		    occr->deleted_p = 1;
		    SET_BIT (pre_redundant_insns, INSN_CUID (insn));
		    changed = 1;
		    gcse_subst_count++;
		  }

		if (gcse_file)
		  {
		    fprintf (gcse_file,
			     "PRE: redundant insn %d (expression %d) in ",
			       INSN_UID (insn), indx);
		    fprintf (gcse_file, "bb %d, reaching reg is %d\n",
			     bb->index, REGNO (expr->reaching_reg));
		  }
	      }
	  }
      }

  return changed;
}

/* Perform GCSE optimizations using PRE.
   This is called by one_pre_gcse_pass after all the dataflow analysis
   has been done.

   This is based on the original Morel-Renvoise paper Fred Chow's thesis, and
   lazy code motion from Knoop, Ruthing and Steffen as described in Advanced
   Compiler Design and Implementation.

   ??? A new pseudo reg is created to hold the reaching expression.  The nice
   thing about the classical approach is that it would try to use an existing
   reg.  If the register can't be adequately optimized [i.e. we introduce
   reload problems], one could add a pass here to propagate the new register
   through the block.

   ??? We don't handle single sets in PARALLELs because we're [currently] not
   able to copy the rest of the parallel when we insert copies to create full
   redundancies from partial redundancies.  However, there's no reason why we
   can't handle PARALLELs in the cases where there are no partial
   redundancies.  */

/* V1854: one reusable worklist and one visited bitmap, rather than a
   second liveness matrix.  These checks are a size-profitability
   filter; PRE's existing dataflow/recognition still decides legality.
   Follow only edges carrying an available expression.  Inspect calls
   in the actual endpoint intervals, and all calls in transit blocks. */
static void
pre_size_push_preds (basic_block bb, sbitmap visited,
                           int *work, int *tail)
{
  edge e;
  for (e = bb->pred; e; e = e->pred_next)
    if (e->src != ENTRY_BLOCK_PTR
        && !TEST_BIT (visited, e->src->index))
      {
        SET_BIT (visited, e->src->index);
        work[(*tail)++] = e->src->index;
      }
}

/* Count only calls inside the existing CUID interval. */
static int
pre_size_calls (int first, int last)
{
  int k, n = 0;
  if (first < 0)
    return 0;
  for (k = first; k <= last; k++)
    if (GET_CODE (CUID_INSN (k)) == CALL_INSN)
      n++;
  return n;
}

/* V1909: bounded single-deletion exposure, in compact RTL UIDs.
   The limit is a conservative empirical profitability policy. */
#define PRE_SIZE_SINGLE_SPAN 72

static int
pre_size_profitable (struct expr *expr, const int *first_call,
                            const int *last_call, sbitmap visited,
                            int *work, int loops)
{
  struct occr *o, *a, *d;
  int i, head = 0, tail = 0, deletes = 0, calls = 0, span = 0, joined = 0;
  int index = expr->bitmap_index;
  int call_limit = 1;

  /* A fresh reaching pseudo needs a copy and may raise pressure.
     Prefer repeated elimination.  For a single deletion, require a
     CFG join, no call and a small static union of relevant intervals.
     The interval count is a pressure heuristic, not a liveness proof. */
  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
      deletes++;
  if (!deletes)
    return 0;

  /* A complete native9 selector costs at least five instruction
     words.  Even allowing a replacement MOVE, two spill/reload
     words per crossed call and two words to preserve an accumulator,
     repeated elimination can pay for carrying the single pointer.
     Require a substantial chain (at least eight deleted selectors)
     and a four-word safety margin: smaller chains can add a saved
     accumulator even when their text is smaller.
     Keep the old one-call pressure limit for all other expressions.
     The existing PRE availability test still establishes legality. */
  if (deletes >= PDP10_NATIVE9_PRE_MIN_DELETIONS
      && GET_CODE (expr->expr) == UNSPEC
      && XINT (expr->expr, 1) == UNSPEC_SYMBOLIC_NATIVE9_SCRATCH)
    call_limit = 2 * deletes - 3;

  sbitmap_zero (visited);
  for (o = expr->antic_occr; o; o = o->next)
    {
      i = BLOCK_FOR_INSN (o->insn)->index;
      if (!TEST_BIT (pre_delete_map[i], index))
        continue;
      calls += pre_size_calls (first_call[i],
                      MIN (last_call[i], INSN_CUID (o->insn) - 1));
      if (calls > call_limit)
        return 0;
      if (deletes == 1)
        {
          if (BASIC_BLOCK (i)->pred && BASIC_BLOCK (i)->pred->pred_next)
            joined = 1;
          span += INSN_CUID (o->insn) - INSN_CUID (BLOCK_HEAD (i));
          if (span > PRE_SIZE_SINGLE_SPAN || calls)
            return 0;
        }
      pre_size_push_preds (BASIC_BLOCK (i), visited, work, &tail);
    }

  while (head < tail)
    {
      i = work[head++];
      if (TEST_BIT (comp[i], index))
        {
          /* Stop at an available definition unless it is itself
             going to be replaced by a copy of the reaching value. */
          for (a = expr->avail_occr; a; a = a->next)
            if (BLOCK_FOR_INSN (a->insn)->index == i)
              break;
          if (!a)
            return 0;
          d = NULL;
          if (TEST_BIT (pre_delete_map[i], index))
            for (d = expr->antic_occr; d; d = d->next)
              if (d->insn == a->insn)
                break;
          if (!d)
            {
              if (last_call[i] > INSN_CUID (a->insn))
                calls += pre_size_calls (MAX (first_call[i],
                                  INSN_CUID (a->insn) + 1), last_call[i]);
              if (calls > call_limit)
                return 0;
              if (deletes == 1)
                {
                  span += INSN_CUID (BLOCK_END (i)) - INSN_CUID (a->insn);
                  if (span > PRE_SIZE_SINGLE_SPAN || calls)
                    return 0;
                }
              continue;
            }
        }
      else if (!TEST_BIT (transp[i], index))
        continue;

      calls += pre_size_calls (first_call[i], last_call[i]);
      if (calls > call_limit)
        return 0;
      if (deletes == 1)
        {
          if (BASIC_BLOCK (i)->pred && BASIC_BLOCK (i)->pred->pred_next)
            joined = 1;
          span += INSN_CUID (BLOCK_END (i)) - INSN_CUID (BLOCK_HEAD (i)) + 1;
          if (span > PRE_SIZE_SINGLE_SPAN || calls)
            return 0;
        }
      pre_size_push_preds (BASIC_BLOCK (i), visited, work, &tail);
    }
  /* A complete symbolic selector carried through a call can occupy
     a saved accumulator in addition to its still-live index.  For two
     deletions in a loop-free function, retain
     the local computations in size mode rather than lengthen that
     lifetime.  Ordinary PRE legality remains unchanged. */
  if (!loops && deletes == 2 && calls
      && GET_CODE (expr->expr) == UNSPEC
      && XINT (expr->expr, 1) == UNSPEC_SYMBOLIC_NATIVE9_SCRATCH)
    return 0;
  return deletes > 1 || joined;
}

/* A frame coordinate used to construct a call argument can usually
   be rematerialized directly in the argument accumulator.  A PRE copy
   instead extends the reaching value across calls.  Do not assume the
   same cost for a coordinate used by a comparison or memory operand:
   those consumers can reuse a saved pointer without an argument copy.
   Follow only a local chain of copies and immediate pointer masks.  */
static int
pdp10_pre_local_argument (rtx insn, int offset)
{
  basic_block bb = BLOCK_FOR_INSN (insn);
  rtx p, set, reg, src, dest;
  int budget = 32;

  set = single_set (insn);
  if (!set || !REG_P (SET_DEST (set))) return 0;
  reg = SET_DEST (set);
  for (p = NEXT_INSN (insn); p && BLOCK_FOR_INSN (p) == bb
         && budget-- > 0; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN)
        return REGNO (reg) < FIRST_PSEUDO_REGISTER
          && FUNCTION_ARG_REGNO_P (REGNO (reg))
          && reg_mentioned_p (reg, CALL_INSN_FUNCTION_USAGE (p));
      if (!INSN_P (p) || !reg_mentioned_p (reg, PATTERN (p))) continue;
      set = single_set (p);
      if (!set || !REG_P (SET_DEST (set))) return 0;
      dest = SET_DEST (set);
      src = SET_SRC (set);
      if (!rtx_equal_p (src, reg)
          && !((GET_CODE (src) == AND || GET_CODE (src) == IOR
               || (offset && GET_CODE (src) == PLUS))
               && rtx_equal_p (XEXP (src, 0), reg)
               && GET_CODE (XEXP (src, 1)) == CONST_INT))
        return 0;
      reg = dest;
    }
  return 0;
}

/* A fixed frame address can be materialized in an argument AC by
   MOVEI for the same instruction count as a copy.  When every available
   computation and every proposed deletion feeds a local call, keeping
   a carrier between calls can cost a saved AC even across joins.
   Check the original occurrences before PRE creates any pseudos.
   The caller excludes expressions requiring edge insertion.  */
static int
pdp10_pre_argument_carrier (struct expr *expr)
{
  struct occr *o;
  int index = expr->bitmap_index, used = 0;

  if (!expr->avail_occr || !pdp10_reload_frame_address (expr->expr))
    return 0;
  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
      {
        if (!pdp10_pre_local_argument (o->insn, 0)) return 0;
        used = 1;
      }
  if (!used) return 0;
  for (o = expr->avail_occr; o; o = o->next)
    if (!pdp10_pre_local_argument (o->insn, 0)) return 0;
  return 1;
}

/* Keep a single direct reload when PRE would carry its value across
   a call.  Both the original and the replacement occupy one word;
   a longer pseudo lifetime can require another saved accumulator.
   Use the existing PRE availability map and original instruction
   intervals.  Restrict to one reaching computation and one deletion,
   with no edge insertion.  This is a profitability filter only. */
static int
pdp10_pre_call_cheap (struct expr *expr)
{
  struct occr *o, *use = NULL;
  basic_block bb, pred;
  int index = expr->bitmap_index, calls, budget = 8;
  rtx x = expr->expr;
  int frame = pdp10_reload_frame_address (x);
  /* A fixed coordinate is MOVEI; a direct reload is MOVE.  Only
     price a coordinate as an argument when its consumer permits that
     local evaluation.  */
  if (GET_MODE (x) != SImode
      || (!frame && (GET_CODE (x) != MEM || MEM_VOLATILE_P (x)
                    || GET_CODE (XEXP (x, 0)) != SYMBOL_REF)))
    return 0;
  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
      {
        if (use) return 0;
        use = o;
      }
  if (!use || (frame && !pdp10_pre_local_argument (use->insn, 0))) return 0;
  bb = BLOCK_FOR_INSN (use->insn);
  calls = pre_size_calls (INSN_CUID (bb->head),
                               INSN_CUID (use->insn) - 1);
  while (budget-- > 0 && bb->pred && !bb->pred->pred_next
         && !(bb->pred->flags & EDGE_COMPLEX))
    {
      pred = bb->pred->src;
      if (pred == ENTRY_BLOCK_PTR || pred->index >= bb->index)
        return 0;
      bb = pred;
      if (TEST_BIT (comp[bb->index], index))
        {
          for (o = expr->avail_occr; o; o = o->next)
            if (BLOCK_FOR_INSN (o->insn) == bb)
              return calls + pre_size_calls (INSN_CUID (o->insn) + 1,
                                                    INSN_CUID (bb->end)) != 0;
          return 0;
        }
      if (!TEST_BIT (transp[bb->index], index)) return 0;
      calls += pre_size_calls (INSN_CUID (bb->head), INSN_CUID (bb->end));
    }
  return 0;
}

/* A repeated direct load into a call argument need not be hoisted
   into a saved accumulator.  Require each redundant occurrence to
   follow a single predecessor that supplies the value and calls with
   it, so each local load substitutes for an argument copy.  Do not
   change PRE insertion decisions.  */
static int
pdp10_pre_repeated_argument_load (struct expr *expr)
{
  rtx x = expr->expr;
  struct occr *o, *a;
  basic_block bb, pred;
  int index = expr->bitmap_index, count = 0;

  if (GET_CODE (x) != MEM || GET_MODE (x) != SImode
      || MEM_VOLATILE_P (x) || GET_CODE (XEXP (x, 0)) != SYMBOL_REF)
    return 0;
  for (o = expr->antic_occr; o; o = o->next)
    {
      bb = BLOCK_FOR_INSN (o->insn);
      if (!TEST_BIT (pre_delete_map[bb->index], index))
        continue;
      if (!pdp10_pre_local_argument (o->insn, 1)
          || !bb->pred || bb->pred->pred_next
          || (bb->pred->flags & EDGE_COMPLEX))
        return 0;
      pred = bb->pred->src;
      if (pred == ENTRY_BLOCK_PTR || pred->index >= bb->index
          || !TEST_BIT (comp[pred->index], index))
        return 0;
      for (a = expr->avail_occr; a; a = a->next)
        if (BLOCK_FOR_INSN (a->insn) == pred)
          break;
      if (!a || !pdp10_pre_local_argument (a->insn, 1))
        return 0;
      ++count;
    }
  return count > 1;
}

/* A cheap expression with a single redundant occurrence at a CFG
   join can cost more to retain than to recompute.  PRE remains
   responsible for legality; this only selects which deletions to keep. */
static basic_block
pdp10_pre_single_join (struct expr *expr)
{
  struct occr *o, *use = NULL;
  basic_block bb;
  int index = expr->bitmap_index;
  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
      {
        if (use) return NULL;
        use = o;
      }
  if (!use) return NULL;
  bb = BLOCK_FOR_INSN (use->insn);
  return bb->pred && bb->pred->pred_next ? bb : NULL;
}

/* A left-half extraction is one HLLZ.  The mask and quotient of a
   native byte index also cost very little, but retaining both often
   helps.  Recompute those only when the same join already carries an
   otherwise redundant halfword extraction and the complementary index
   component.  This bounds the additional live carrier set without
   introducing another liveness analysis or new pseudo registers. */
static int
pdp10_pre_cheap_join (struct expr *expr, sbitmap inserted)
{
  basic_block bb;
  struct expr *other;
  rtx x = expr->expr, input, y;
  unsigned int i;
  int half = 0, complement = 0, mask;
  if (GET_MODE (x) != SImode) return 0;
  if (GET_CODE (x) == AND && REG_P (XEXP (x, 0)))
    {
      if (XEXP (x, 1) == GEN_INT (LEFT_HALF))
        return pdp10_pre_single_join (expr) != NULL;
      if (XEXP (x, 1) != GEN_INT (3)) return 0;
      input = XEXP (x, 0);
      mask = 1;
    }
  else if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_SHIFTRT
           && XVECLEN (x, 0) == 2 && XVECEXP (x, 0, 1) == GEN_INT (2)
           && REG_P (XVECEXP (x, 0, 0)))
    {
      input = XVECEXP (x, 0, 0);
      mask = 0;
    }
  else return 0;
  bb = pdp10_pre_single_join (expr);
  if (!bb) return 0;
  for (i = 0; i < expr_hash_table_size; ++i)
    for (other = expr_hash_table[i]; other; other = other->next_same_hash)
      {
        if (other == expr || TEST_BIT (inserted, other->bitmap_index)
            || !TEST_BIT (pre_delete_map[bb->index], other->bitmap_index))
          continue;
        y = other->expr;
        if (GET_MODE (y) != SImode) continue;
        if (!half && GET_CODE (y) == AND && REG_P (XEXP (y, 0))
            && XEXP (y, 1) == GEN_INT (LEFT_HALF)
            && pdp10_pre_single_join (other) == bb)
          half = 1;
        if (!complement
            && (mask ? (GET_CODE (y) == UNSPEC
                        && XINT (y, 1) == UNSPEC_SHIFTRT
                        && XVECLEN (y, 0) == 2
                        && XVECEXP (y, 0, 1) == GEN_INT (2)
                        && rtx_equal_p (XVECEXP (y, 0, 0), input))
                     : (GET_CODE (y) == AND
                        && XEXP (y, 1) == GEN_INT (3)
                        && rtx_equal_p (XEXP (y, 0), input)))
            && pdp10_pre_single_join (other) == bb)
          complement = 1;
        if (half && complement) return 1;
      }
  return 0;
}

/* Classify the cheap word coordinate and descriptor portions of a
   local byte pointer.  Separate PRE carriers can keep both parts live
   in addition to the original pointer.  */
static int
pdp10_pre_pointer_part (rtx x, rtx *input)
{
  rtx reg;
  int kind;

  if (GET_MODE (x) != SImode) return 0;
  if (GET_CODE (x) == AND && XEXP (x, 1) == GEN_INT (0777777))
    kind = 1;
  else if (GET_CODE (x) == LSHIFTRT && GET_CODE (XEXP (x, 1)) == NEG)
    {
      rtx shift = XEXP (XEXP (x, 1), 0);
      if (shift == GEN_INT (-24)) kind = 2;
      else if (shift == GEN_INT (-30)) kind = 4;
      else return 0;
    }
  else return 0;
  reg = XEXP (x, 0);
  if (!REG_P (reg) || !REG_POINTER (reg) || !REG_USERVAR_P (reg))
    return 0;
  *input = reg;
  return kind;
}

static int
pdp10_pre_has_deletion (struct expr *expr)
{
  struct occr *o;
  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index],
                  expr->bitmap_index))
      return 1;
  return 0;
}

/* When PRE would retain both word and descriptor parts of an existing
   pointer, prefer their local extraction.  Require actual deletions
   of both the word coordinate and complete P/S descriptor, with no
   edge insertion.  Reuse of the position alone remains profitable
   in common packed-pointer arithmetic; it is not sufficient evidence
   of redundant descriptor carriers.  Do not disable GCSE
   for unrelated expressions or change its availability analysis.  */
static int
pdp10_pre_split_pointer (struct expr *expr, sbitmap inserted)
{
  rtx input, other_input;
  struct expr *other;
  unsigned int i;
  int kind, other_kind, parts;

  kind = pdp10_pre_pointer_part (expr->expr, &input);
  if (!kind || !pdp10_pre_has_deletion (expr)) return 0;
  parts = kind;
  for (i = 0; i < expr_hash_table_size; ++i)
    for (other = expr_hash_table[i]; other; other = other->next_same_hash)
      {
        if (other == expr || TEST_BIT (inserted, other->bitmap_index))
          continue;
        other_kind = pdp10_pre_pointer_part (other->expr, &other_input);
        if (other_kind && !(parts & other_kind)
            && rtx_equal_p (input, other_input)
            && pdp10_pre_has_deletion (other))
          parts |= other_kind;
        if ((parts & 3) == 3) return 1;
      }
  return 0;
}

/* Classify the quotient and remainder of a native two- or four-byte
   word index.  Both widths can appear in the same function when a
   logical index selects elements of different scalar types.  */
static int
pdp10_pre_index_part (rtx x, rtx *input)
{
  rtx reg;
  int kind;

  if (GET_MODE (x) != SImode) return 0;
  if (GET_CODE (x) == AND)
    {
      reg = XEXP (x, 0);
      if (XEXP (x, 1) == GEN_INT (1)) kind = 1;
      else if (XEXP (x, 1) == GEN_INT (3)) kind = 2;
      else return 0;
    }
  else if (GET_CODE (x) == UNSPEC && XINT (x, 1) == UNSPEC_SHIFTRT
           && XVECLEN (x, 0) == 2)
    {
      reg = XVECEXP (x, 0, 0);
      if (XVECEXP (x, 0, 1) == GEN_INT (1)) kind = 4;
      else if (XVECEXP (x, 0, 1) == GEN_INT (2)) kind = 8;
      else return 0;
    }
  else return 0;
  if (!REG_P (reg) || !REG_USERVAR_P (reg)) return 0;
  *input = reg;
  return kind;
}

/* A repeated pair of extractions keeps two carriers for one index.
   Require identical deletion blocks and at least two joint uses.  */
static int
pdp10_pre_repeated_pair (struct expr *a, struct expr *b)
{
  struct occr *o;
  int count = 0;
  sbitmap map;

  for (o = a->antic_occr; o; o = o->next)
    {
      map = pre_delete_map[BLOCK_FOR_INSN (o->insn)->index];
      if (!TEST_BIT (map, a->bitmap_index)) continue;
      if (!TEST_BIT (map, b->bitmap_index)) return 0;
      ++count;
    }
  if (count < 2) return 0;
  for (o = b->antic_occr; o; o = o->next)
    {
      map = pre_delete_map[BLOCK_FOR_INSN (o->insn)->index];
      if (TEST_BIT (map, b->bitmap_index)
          && !TEST_BIT (map, a->bitmap_index)) return 0;
    }
  return 1;
}

/* Retaining two complete decompositions of the same index can create
   four carriers for one cheap input.  Prefer local extraction only
   when both quotient/remainder pairs are actual PRE deletions and
   neither needs edge insertion.  Also consider repeated single-width pairs. */
static int
pdp10_pre_index_carrier (struct expr *expr, sbitmap inserted)
{
  rtx input, other_input;
  struct expr *other;
  unsigned int i;
  int kind, parts, first;

  first = parts = pdp10_pre_index_part (expr->expr, &input);
  if (!parts || !pdp10_pre_has_deletion (expr)) return 0;
  for (i = 0; i < expr_hash_table_size; ++i)
    for (other = expr_hash_table[i]; other; other = other->next_same_hash)
      {
        if (other == expr || TEST_BIT (inserted, other->bitmap_index))
          continue;
        kind = pdp10_pre_index_part (other->expr, &other_input);
        if (kind && !(parts & kind) && rtx_equal_p (input, other_input)
            && pdp10_pre_has_deletion (other))
          parts |= kind;
        if (parts == 15) return 1;
        /* Avoid duplicating work on a changing induction variable.  */
        if (((first | kind) == 5 || (first | kind) == 10)
            && rtx_equal_p (input, other_input)
            && REGNO (input) < (unsigned int) reg_set_table_size
            && reg_set_table[REGNO (input)]
            && !reg_set_table[REGNO (input)]->next
            && pdp10_pre_repeated_pair (expr, other))
          return 1;
      }
  return 0;
}

/* Identify a local equality consumer of a temporary coordinate.
   Permit a copy or constant offset before the comparison, but not
   an intervening call, memory use or update of a user variable.  */
static rtx
pdp10_pre_local_equality (rtx insn)
{
  basic_block bb = BLOCK_FOR_INSN (insn);
  rtx p, set, reg, src, dest, cond;
  int budget = 32;

  set = single_set (insn);
  if (!set || !REG_P (SET_DEST (set))
      || REG_USERVAR_P (SET_DEST (set)))
    return NULL_RTX;
  reg = SET_DEST (set);
  for (p = NEXT_INSN (insn); p && BLOCK_FOR_INSN (p) == bb
         && budget-- > 0; p = NEXT_INSN (p))
    {
      if (GET_CODE (p) == CALL_INSN) return NULL_RTX;
      if (!INSN_P (p) || !reg_mentioned_p (reg, PATTERN (p))) continue;
      set = single_set (p);
      if (!set) return NULL_RTX;
      src = SET_SRC (set);
      dest = SET_DEST (set);
      if (GET_CODE (p) == JUMP_INSN && dest == pc_rtx
          && GET_CODE (src) == IF_THEN_ELSE)
        {
          cond = XEXP (src, 0);
          if ((GET_CODE (cond) == EQ || GET_CODE (cond) == NE)
              && (rtx_equal_p (reg, XEXP (cond, 0))
                  || rtx_equal_p (reg, XEXP (cond, 1))))
            return p;
          return NULL_RTX;
        }
      if (!REG_P (dest) || REG_USERVAR_P (dest)
          || (!rtx_equal_p (src, reg)
              && !(GET_CODE (src) == PLUS
                   && rtx_equal_p (XEXP (src, 0), reg)
                   && GET_CODE (XEXP (src, 1)) == CONST_INT)))
        return NULL_RTX;
      reg = dest;
    }
  return NULL_RTX;
}

/* A fixed local address is MOVEI; a fixed local memory operand is
   MOVE, or can be used directly by CAM.  Do not admit AP-relative
   coordinates, indirect loads, volatile memory or the physical SP. */
static int
pdp10_pre_frame_cmp_kind (rtx x)
{
  rtx addr;
  int kind;

  if (GET_MODE (x) != SImode) return 0;
  if (pdp10_reload_frame_address (x))
    {
      kind = 1;
      addr = XVECEXP (x, 0, 0);
    }
  else if (GET_CODE (x) == MEM && !MEM_VOLATILE_P (x))
    {
      kind = 2;
      addr = XEXP (x, 0);
    }
  else return 0;
  if (GET_CODE (addr) == PLUS && GET_CODE (XEXP (addr, 1)) == CONST_INT)
    addr = XEXP (addr, 0);
  return addr == frame_pointer_rtx ? kind : 0;
}

/* All planned deletions must feed local equality comparisons.
   Return the comparison itself only for a single deletion.  */
static int
pdp10_pre_frame_cmp_uses (struct expr *expr, rtx *single)
{
  struct occr *o;
  rtx cmp;
  int count = 0, index = expr->bitmap_index;

  *single = NULL_RTX;
  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
      {
        cmp = pdp10_pre_local_equality (o->insn);
        if (!cmp) return 0;
        *single = ++count == 1 ? cmp : NULL_RTX;
      }
  return count;
}

/* Several local addresses retained solely for comparisons compete
   for accumulators with the live pointers being checked.  Regenerate
   these cheap coordinates at the comparison when at least two
   distinct addresses have actual, fully redundant PRE deletions.
   A fixed frame load may also be regenerated if its sole deleted
   occurrence is the other operand of such a comparison.  Keep
   unrelated loads and comparisons, and do not alter insertions. */
static int
pdp10_pre_frame_cmp (struct expr *expr, sbitmap inserted)
{
  struct expr *other;
  rtx cmp, other_cmp;
  unsigned int i;
  int kind, addresses, paired = 0;

  kind = pdp10_pre_frame_cmp_kind (expr->expr);
  if (!kind || !pdp10_pre_frame_cmp_uses (expr, &cmp)) return 0;
  if (kind == 2 && !cmp) return 0;
  addresses = kind == 1;
  for (i = 0; i < expr_hash_table_size; ++i)
    for (other = expr_hash_table[i]; other; other = other->next_same_hash)
      {
        if (other == expr || TEST_BIT (inserted, other->bitmap_index)
            || pdp10_pre_frame_cmp_kind (other->expr) != 1
            || !pdp10_pre_frame_cmp_uses (other, &other_cmp))
          continue;
        ++addresses;
        if (cmp && cmp == other_cmp) paired = 1;
        if (addresses >= 2 && (kind == 1 || paired)) return 1;
      }
  return 0;
}

/* Static PRE reuse before copy costs.  An insertion adds a
   computation; a deletion removes one.  This is a relative price for
   two shifts of the same input, not a dynamic execution count.  */
static int
pdp10_pre_net_reuse (struct expr *expr, struct edge_list *edges)
{
  struct occr *o;
  int e, count = 0, index = expr->bitmap_index;

  for (o = expr->antic_occr; o; o = o->next)
    if (TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
      ++count;
  for (e = 0; e < NUM_EDGES (edges); ++e)
    if (TEST_BIT (pre_insert_map[e], index))
      --count;
  return count;
}

/* Two partially redundant scales of a common index can compete
   for accumulators if PRE inserts both on the same edge.  On the
   native speed model the loop pass can recover locally scaled
   coordinates.  Require greater net reuse of the larger scale:
   the smaller scale then has relatively little amortized benefit.
   Preserve both expressions when that relationship is absent.
   Cancel both PRE carriers together, not just the smaller scale,
   so that the later induction pass sees the original arithmetic.
   Static reuse is a conservative profitability heuristic, not a
   dynamic execution count or a new legality test.  */
static int
pdp10_pre_scaled_index (struct expr *expr, sbitmap inserted,
                        struct edge_list *edges)
{
  rtx x = expr->expr, y, input;
  struct expr *other;
  unsigned int i;

  if (GET_MODE (x) != SImode || GET_CODE (x) != ASHIFT
      || !REG_P (XEXP (x, 0)) || !REG_USERVAR_P (XEXP (x, 0))
      || REG_POINTER (XEXP (x, 0))
      || GET_CODE (XEXP (x, 1)) != CONST_INT
      || INTVAL (XEXP (x, 1)) <= 0
      || !pdp10_pre_has_deletion (expr))
    return 0;
  input = XEXP (x, 0);

  for (i = 0; i < expr_hash_table_size; ++i)
    for (other = expr_hash_table[i]; other; other = other->next_same_hash)
      {
        if (other == expr || !TEST_BIT (inserted, other->bitmap_index))
          continue;
        y = other->expr;
        if (GET_MODE (y) == SImode && GET_CODE (y) == ASHIFT
            && rtx_equal_p (input, XEXP (y, 0))
            && GET_CODE (XEXP (y, 1)) == CONST_INT
            && INTVAL (XEXP (y, 1)) > 0
            && !rtx_equal_p (XEXP (x, 1), XEXP (y, 1))
            && pdp10_pre_has_deletion (other))
          {
            int e, reuse, other_reuse;
            for (e = 0; e < NUM_EDGES (edges); ++e)
              if (TEST_BIT (pre_insert_map[e], expr->bitmap_index)
                  && TEST_BIT (pre_insert_map[e], other->bitmap_index))
                break;
            if (e == NUM_EDGES (edges))
              continue;
            reuse = pdp10_pre_net_reuse (expr, edges);
            other_reuse = pdp10_pre_net_reuse (other, edges);
            if (INTVAL (XEXP (x, 1)) < INTVAL (XEXP (y, 1))
                ? reuse < other_reuse : reuse > other_reuse)
              return 1;
          }
      }
  return 0;
}

/* PRE must price the same wide load as classic GCSE.  Otherwise it
   can recreate the long-lived pair that the earlier pass deliberately
   left local.  Restrict this to actual deletion chains without edge
   insertion; all redundant occurrences must have a preceding direct
   load separated by a terminal diagnostic arm. */
static int
pdp10_pre_terminal_load (struct expr *expr)
{
  struct occr *o, *a;
  int count = 0, index = expr->bitmap_index;
  if (!optimize_size || GET_MODE (expr->expr) != DImode)
    return 0;
  for (o = expr->antic_occr; o; o = o->next)
    {
      if (!TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
        continue;
      for (a = expr->avail_occr; a; a = a->next)
        if (pdp10_classic_terminal_load (expr->expr, a->insn, o->insn))
          break;
      if (!a) return 0;
      ++count;
    }
  return count >= 3;
}

/* PRE and classic GCSE must make the same profitability decision for
   destructive control words.  With no edge insertion, every deleted
   occurrence must have a qualifying preceding setup across a call.  */
static int
pdp10_pre_short_call_blt (struct expr *expr)
{
  struct occr *o, *a;
  int count = 0, index = expr->bitmap_index;
  rtx x = expr->expr;

  if (GET_CODE (x) != UNSPEC || XINT (x, 1) != UNSPEC_BLT_SETUP)
    return 0;
  for (o = expr->antic_occr; o; o = o->next)
    {
      if (!TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index], index))
        continue;
      for (a = expr->avail_occr; a; a = a->next)
        if (pdp10_short_call_blt (x, a->insn, o->insn))
          break;
      if (!a)
        return 0;
      ++count;
    }
  return count != 0;
}

static void
pdp10_filter_call_loads (struct edge_list *edges)
{
  sbitmap inserted = sbitmap_alloc (n_exprs);
  sbitmap excluded = sbitmap_alloc (n_exprs);
  struct expr *expr;
  unsigned int i;
  int e, bb;
  sbitmap_zero (inserted);
  sbitmap_zero (excluded);
  for (e = 0; e < NUM_EDGES (edges); ++e)
    sbitmap_a_or_b (inserted, inserted, pre_insert_map[e]);
  for (i = 0; i < expr_hash_table_size; ++i)
    for (expr = expr_hash_table[i]; expr; expr = expr->next_same_hash)
      if (TEST_BIT (inserted, expr->bitmap_index)
          ? (TARGET_166 && pdp10_pdp6_speed_active ()
             && pdp10_pre_scaled_index (expr, inserted, edges))
          : (pdp10_pre_short_call_blt (expr)
             || (TARGET_166
                 && (pdp10_pre_terminal_load (expr)
                     || pdp10_pre_call_cheap (expr)
                     || pdp10_pre_argument_carrier (expr)
                     || pdp10_pre_repeated_argument_load (expr)
                     || pdp10_pre_split_pointer (expr, inserted)
                     || pdp10_pre_index_carrier (expr, inserted)
                     || (!optimize_size
                         && pdp10_pre_frame_cmp (expr, inserted))
                     || pdp10_pre_cheap_join (expr, inserted)))))
        SET_BIT (excluded, expr->bitmap_index);

  /* Apply the same carrier budget to fully redundant ALU-sized loads
     in PRE.  Do not count expressions already excluded or requiring
     edge insertion: their live ranges are not the proposed reuse. */
  {
    sbitmap blocked;
    sbitmap_a_or_b (inserted, inserted, excluded);
    blocked = pdp10_load_pressure (pre_delete_map, inserted);
    if (blocked)
      {
        sbitmap_a_or_b (excluded, excluded, blocked);
        sbitmap_free (blocked);
      }
  }
  for (bb = 0; bb < n_basic_blocks; ++bb)
    sbitmap_difference (pre_delete_map[bb], pre_delete_map[bb], excluded);
  if (pdp10_pdp6_speed_active ())
    for (e = 0; e < NUM_EDGES (edges); ++e)
      sbitmap_difference (pre_insert_map[e], pre_insert_map[e], excluded);
  sbitmap_free (excluded);
  sbitmap_free (inserted);
}

static void
pre_size_filter (struct edge_list *edges)
{
  int e, bb, k, loops = 0;
  rtx p;
  unsigned int i;
  struct expr *expr;
  sbitmap excluded = sbitmap_alloc (n_exprs);
  sbitmap visited = sbitmap_alloc (n_basic_blocks);
  int *scratch = (int *) xmalloc (3 * n_basic_blocks * sizeof (int));
  int *first_call = scratch;
  int *last_call = scratch + n_basic_blocks;
  int *work = last_call + n_basic_blocks;

  for (p = get_insns (); p; p = NEXT_INSN (p))
    if (GET_CODE (p) == NOTE && NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
      { loops = 1; break; }

  sbitmap_zero (excluded);
  for (e = 0; e < NUM_EDGES (edges); e++)
    sbitmap_a_or_b (excluded, excluded, pre_insert_map[e]);

  for (bb = 0; bb < n_basic_blocks; bb++)
    first_call[bb] = last_call[bb] = -1;
  for (k = 0; k < max_cuid; k++)
    if (GET_CODE (CUID_INSN (k)) == CALL_INSN)
      {
        bb = BLOCK_FOR_INSN (CUID_INSN (k))->index;
        if (first_call[bb] < 0)
          first_call[bb] = k;
        last_call[bb] = k;
      }

  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr; expr = expr->next_same_hash)
      if (!TEST_BIT (excluded, expr->bitmap_index)
          && !pre_size_profitable (expr, first_call, last_call,
                                        visited, work, loops))
        SET_BIT (excluded, expr->bitmap_index);

  for (bb = 0; bb < n_basic_blocks; bb++)
    sbitmap_difference (pre_delete_map[bb], pre_delete_map[bb], excluded);
  free (scratch);
  sbitmap_free (visited);
  sbitmap_free (excluded);
}

/* A scaled induction use supplies the reason to keep the explicit BIV.
   In the native cost model, non-power-of-two products are expanded to
   multiple arithmetic RTLs before PRE; retaining them can create several
   loop-carried pseudos.  Admit only a single-shift product there.  Generic
   O2 retains the modular product as one affine candidate (V2153).
   This is a profitability condition, not a legality proof. */
static int
pre_scaled_loop_use (rtx begin, rtx reg)
{
  rtx p;
  int depth = 1, found = 0, repeated = 0, volatile_read = 0;
  int native = pdp10_pdp6_speed_active ();
  HOST_WIDE_INT compound = 0;
  for (p = NEXT_INSN (begin); p; p = NEXT_INSN (p))
    {
      rtx set, x, note;
      HOST_WIDE_INT scale;
      if (GET_CODE (p) == NOTE)
        {
          if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
            depth++;
          else if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END && --depth == 0)
            break;
        }
      if (depth != 1 || GET_CODE (p) != INSN || !(set = single_set (p)))
        continue;
      x = SET_SRC (set);
      /* V2256: an explicit volatile load extends a value's live range.
         A two-position field store's matched memory operand is instead
         part of its indivisible read-modify-write operation.  This is
         a cost distinction only; retain the normal GCSE legality tests. */
      if (native && volatile_refs_p (x)
          && recog_memoized (p) != CODE_FOR_pdp10_even_field_store)
        volatile_read = 1;
      if (GET_CODE (x) != MULT)
        {
          note = find_reg_note (p, REG_EQUAL, NULL_RTX);
          if (!note)
            continue;
          x = XEXP (note, 0);
        }
      if (GET_CODE (x) != MULT || GET_MODE (x) != SImode
          || !rtx_equal_p (XEXP (x, 0), reg)
          || GET_CODE (XEXP (x, 1)) != CONST_INT)
        continue;
      scale = INTVAL (XEXP (x, 1));
      /* In size mode a repeated compound product can save more static
         instructions than preserving the existing increment copy. */
      if (optimize_size)
        {
          if (scale > 1 && (scale & (scale - 1)) != 0)
            {
              if (scale == compound)
                return 1;
              if (scale > compound)
                compound = scale;
            }
          continue;
        }
      if (scale > 1 && (!native || (scale & (scale - 1)) == 0))
        {
          /* Do not mistake a constituent shift of a non-power-of-two
             product for the complete address computation.  Continue
             scanning native loops to reject those compound products. */
          if (!native)
            return 1;
          found = 1;
        }
      else if (native && scale > 1)
        {
          if (scale == compound)
            repeated = 1;
          if (scale > compound)
            {
              compound = scale;
              repeated = 0;
            }
        }
    }
  /* Compound products can carry more than one intermediate GIV.
     Volatile reads constrain memory sharing and increase live pressure.
     Retain native compound steps only for a repeated largest scale
     without that additional constraint. */
  return compound ? repeated && !volatile_read : found;
}

/* Find an explicit self-update inside its innermost lexical loop.
   Both GCSE algorithms use this profitability predicate; neither
   changes the ordinary legality of expression elimination. */
static int
preserve_loop_step (rtx insn)
{
  rtx set = single_set (insn), dst, src, p;
  int depth = 0;
  if (!set)
    return 0;
  dst = SET_DEST (set);
  src = SET_SRC (set);
  if (!REG_P (dst) || GET_MODE (dst) != SImode
      || REGNO (dst) < FIRST_PSEUDO_REGISTER || GET_CODE (src) != PLUS
      || !rtx_equal_p (dst, XEXP (src, 0))
      || GET_CODE (XEXP (src, 1)) != CONST_INT
      || INTVAL (XEXP (src, 1)) == 0)
    return 0;
  for (p = PREV_INSN (insn); p; p = PREV_INSN (p))
    if (GET_CODE (p) == NOTE)
      {
        if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END)
          depth++;
        else if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
          {
            if (depth == 0)
              break;
            depth--;
          }
      }
  return p && pre_scaled_loop_use (p, dst);
}

/* A native byte pointer initialized from a fixed stack coordinate
   costs one MOVEI before its selector is installed.  PRE insertion
   at a loop entry replaces that MOVEI by a MOVE and can add a saved
   accumulator.  Keep the private, immediately decorated coordinate
   local in a calling loop.  This is a profitability filter only. */
static int
pdp10_local_frame_byte_copy (rtx insn)
{
  rtx set = single_set (insn), x, base, reg, p, q;
  int depth = 0, calls = 0;
  if (!set || GET_CODE (PATTERN (insn)) != SET)
    return 0;
  x = SET_SRC (set); reg = SET_DEST (set);
  if (!REG_P (reg) || GET_MODE (reg) != SImode
      || REGNO (reg) < FIRST_PSEUDO_REGISTER || REG_USERVAR_P (reg)
      || GET_CODE (x) != UNSPEC || GET_MODE (x) != Pmode
      || XINT (x, 1) != UNSPEC_ADDRESS || XVECLEN (x, 0) != 1)
    return 0;
  base = XVECEXP (x, 0, 0);
  if (GET_CODE (base) == PLUS && GET_CODE (XEXP (base, 1)) == CONST_INT)
    base = XEXP (base, 0);
  if (base != frame_pointer_rtx && base != arg_pointer_rtx
      && base != stack_pointer_rtx)
    return 0;
  p = NEXT_INSN (insn);
  while (p && GET_CODE (p) == NOTE) p = NEXT_INSN (p);
  if (!p || GET_CODE (p) != INSN || !(set = single_set (p))
      || !rtx_equal_p (SET_DEST (set), reg))
    return 0;
  x = SET_SRC (set);
  if (GET_CODE (x) != IOR || !rtx_equal_p (XEXP (x, 0), reg)
      || GET_CODE (XEXP (x, 1)) != CONST_INT
      || INTVAL (XEXP (x, 1)) != (((HOST_WIDE_INT) 27 << 30)
                                 | ((HOST_WIDE_INT) 9 << 24)))
    return 0;
  for (p = PREV_INSN (insn); p; p = PREV_INSN (p))
    if (GET_CODE (p) == NOTE)
      {
        if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END) ++depth;
        else if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
          { if (!depth) break; --depth; }
      }
  if (!p) return 0;
  depth = 1;
  for (q = NEXT_INSN (p); q; q = NEXT_INSN (q))
    {
      if (GET_CODE (q) == CALL_INSN) calls = 1;
      if (GET_CODE (q) == NOTE)
        {
          if (NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_BEG) ++depth;
          else if (NOTE_LINE_NUMBER (q) == NOTE_INSN_LOOP_END
                   && !--depth) break;
        }
    }
  return calls;
}

/* Keep a fixed word offset visible to induction optimization when
   every deleted occurrence immediately forms an indexed frame address.
   Hoisting the offset into a reaching pseudo hides the common frame
   base and can make strength reduction maintain separate induction
   pointers for accesses that could share one.  Require an explicit
   unoffset frame access with the same index in an affected block.
   This is a profitability
   rule for partial redundancy only; PRE legality is unchanged.  */
static int
pdp10_pre_indexed_frame (struct expr *expr)
{
  rtx x = expr->expr, p, idx;
  struct occr *o;
  int paired = 0, depth;

  if (GET_CODE (x) != PLUS || GET_MODE (x) != SImode
      || XEXP (x, 0) != frame_pointer_rtx
      || GET_CODE (XEXP (x, 1)) != CONST_INT)
    return 0;
  for (o = expr->antic_occr; o; o = o->next)
    {
      if (!TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index],
                     expr->bitmap_index))
        continue;
      idx = pdp10_local_frame_index (o->insn);
      if (!idx) return 0;
      depth = 0;
      for (p = PREV_INSN (o->insn); p; p = PREV_INSN (p))
        if (GET_CODE (p) == NOTE)
          {
            if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_END) ++depth;
            else if (NOTE_LINE_NUMBER (p) == NOTE_INSN_LOOP_BEG)
              { if (!depth) break; --depth; }
          }
      if (!p) return 0;
      /* A second indexed access can share this induction pointer only
         when the original frame base is also present.  Look for an
         explicit companion in at least one affected block.  */
      if (!paired)
        paired = pdp10_frame_index_companion (BLOCK_FOR_INSN (o->insn), idx);
    }
  return paired;
}

/* V2216: partial redundancy elimination of a loop-carried step can
   obscure a basic induction variable as a copy from a reaching pseudo.
   Preserve the explicit self-update when PRE would insert computations
   on edges.  The subsequent strength reduction can then price and
   share all scaled uses of the induction variable.  Fully redundant
   expressions and unrelated PRE opportunities remain eligible.  */
static void
pre_loop_step_filter (struct edge_list *edges)
{
  unsigned int i;
  int e, bb;
  struct expr *expr;
  sbitmap inserted = sbitmap_alloc (n_exprs);
  sbitmap excluded = sbitmap_alloc (n_exprs);
  sbitmap_zero (inserted);
  sbitmap_zero (excluded);
  for (e = 0; e < NUM_EDGES (edges); e++)
    sbitmap_a_or_b (inserted, inserted, pre_insert_map[e]);

  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr; expr = expr->next_same_hash)
      {
        struct occr *o;
        int index = expr->bitmap_index;
        if (!TEST_BIT (inserted, index))
          continue;
        if (pdp10_pre_indexed_frame (expr))
          {
            SET_BIT (excluded, index);
            continue;
          }
        for (o = expr->antic_occr; o; o = o->next)
          {
            if (!TEST_BIT (pre_delete_map[BLOCK_FOR_INSN (o->insn)->index],
                           index))
              continue;
            if (preserve_loop_step (o->insn)
                || pdp10_local_frame_byte_copy (o->insn))
              {
                SET_BIT (excluded, index);
                if (gcse_file)
                  fprintf (gcse_file, "V2216: retain loop step %d\n",
                           INSN_UID (o->insn));
                break;
              }
          }
      }
  for (bb = 0; bb < n_basic_blocks; bb++)
    sbitmap_difference (pre_delete_map[bb], pre_delete_map[bb], excluded);
  sbitmap_free (excluded);
  sbitmap_free (inserted);
}

static int
pre_gcse ()
{
  unsigned int i;
  int did_insert, changed;
  struct expr **index_map;
  struct expr *expr;

  /* Compute a mapping from expression number (`bitmap_index') to
     hash table entry.  */

  index_map = (struct expr **) xcalloc (n_exprs, sizeof (struct expr *));
  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr != NULL; expr = expr->next_same_hash)
      index_map[expr->bitmap_index] = expr;

  /* Reset bitmap used to track which insns are redundant.  */
  pre_redundant_insns = sbitmap_alloc (max_cuid);
  sbitmap_zero (pre_redundant_insns);

  /* Delete the redundant insns first so that
     - we know what register to use for the new insns and for the other
       ones with reaching expressions
     - we know which insns are redundant when we go to create copies  */

  if (optimize_size && TARGET_166 && !TARGET_EXTENDED)
    pre_size_filter (edge_list);
  else if (TARGET_166 && !TARGET_EXTENDED && optimize >= 2
           && flag_strength_reduce && flag_loop_optimize)
    pre_loop_step_filter (edge_list);

  if ((TARGET_166 || TARGET_KA10) && !TARGET_EXTENDED && optimize >= 2)
    pdp10_filter_call_loads (edge_list);

  changed = pre_delete ();

  did_insert = pre_edge_insert (edge_list, index_map);

  /* In other places with reaching expressions, copy the expression to the
     specially allocated pseudo-reg that reaches the redundant expr.  */
  pre_insert_copies ();
  if (did_insert)
    {
      commit_edge_insertions ();
      changed = 1;
    }

  free (index_map);
  sbitmap_free (pre_redundant_insns);
  return changed;
}

/* Top level routine to perform one PRE GCSE pass.

   Return non-zero if a change was made.  */

static int
one_pre_gcse_pass (pass)
     int pass;
{
  int changed = 0;

  gcse_subst_count = 0;
  gcse_create_count = 0;

  alloc_expr_hash_table (max_cuid);
  add_noreturn_fake_exit_edges ();
  if (flag_gcse_lm)
    compute_ld_motion_mems ();

  compute_expr_hash_table ();
  trim_ld_motion_mems ();
  if (gcse_file)
    dump_hash_table (gcse_file, "Expression", expr_hash_table,
		     expr_hash_table_size, n_exprs);

  if (n_exprs > 0)
    {
      alloc_pre_mem (n_basic_blocks, n_exprs);
      compute_pre_data ();
      changed |= pre_gcse ();
      free_edge_list (edge_list);
      free_pre_mem ();
    }

  free_ldst_mems ();
  remove_fake_edges ();
  free_expr_hash_table ();

  if (gcse_file)
    {
      fprintf (gcse_file, "\nPRE GCSE of %s, pass %d: %d bytes needed, ",
	       current_function_name, pass, bytes_used);
      fprintf (gcse_file, "%d substs, %d insns created\n",
	       gcse_subst_count, gcse_create_count);
    }

  return changed;
}

/* If X contains any LABEL_REF's, add REG_LABEL notes for them to INSN.
   If notes are added to an insn which references a CODE_LABEL, the
   LABEL_NUSES count is incremented.  We have to add REG_LABEL notes,
   because the following loop optimization pass requires them.  */

/* ??? This is very similar to the loop.c add_label_notes function.  We
   could probably share code here.  */

/* ??? If there was a jump optimization pass after gcse and before loop,
   then we would not need to do this here, because jump would add the
   necessary REG_LABEL notes.  */

static void
add_label_notes (x, insn)
     rtx x;
     rtx insn;
{
  enum rtx_code code = GET_CODE (x);
  int i, j;
  const char *fmt;

  if (code == LABEL_REF && !LABEL_REF_NONLOCAL_P (x))
    {
      /* This code used to ignore labels that referred to dispatch tables to
	 avoid flow generating (slighly) worse code.

	 We no longer ignore such label references (see LABEL_REF handling in
	 mark_jump_label for additional information).  */

      REG_NOTES (insn) = gen_rtx_INSN_LIST (REG_LABEL, XEXP (x, 0),
					    REG_NOTES (insn));
      if (LABEL_P (XEXP (x, 0)))
        LABEL_NUSES (XEXP (x, 0))++;
      return;
    }

  for (i = GET_RTX_LENGTH (code) - 1, fmt = GET_RTX_FORMAT (code); i >= 0; i--)
    {
      if (fmt[i] == 'e')
	add_label_notes (XEXP (x, i), insn);
      else if (fmt[i] == 'E')
	for (j = XVECLEN (x, i) - 1; j >= 0; j--)
	  add_label_notes (XVECEXP (x, i, j), insn);
    }
}

/* Compute transparent outgoing information for each block.

   An expression is transparent to an edge unless it is killed by
   the edge itself.  This can only happen with abnormal control flow,
   when the edge is traversed through a call.  This happens with
   non-local labels and exceptions.

   This would not be necessary if we split the edge.  While this is
   normally impossible for abnormal critical edges, with some effort
   it should be possible with exception handling, since we still have
   control over which handler should be invoked.  But due to increased
   EH table sizes, this may not be worthwhile.  */

static void
compute_transpout ()
{
  int bb;
  unsigned int i;
  struct expr *expr;

  sbitmap_vector_ones (transpout, n_basic_blocks);

  for (bb = 0; bb < n_basic_blocks; ++bb)
    {
      /* Note that flow inserted a nop a the end of basic blocks that
	 end in call instructions for reasons other than abnormal
	 control flow.  */
      if (GET_CODE (BLOCK_END (bb)) != CALL_INSN)
	continue;

      for (i = 0; i < expr_hash_table_size; i++)
	for (expr = expr_hash_table[i]; expr ; expr = expr->next_same_hash)
	  if (GET_CODE (expr->expr) == MEM)
	    {
	      if (GET_CODE (XEXP (expr->expr, 0)) == SYMBOL_REF
		  && CONSTANT_POOL_ADDRESS_P (XEXP (expr->expr, 0)))
		continue;
		
	      /* ??? Optimally, we would use interprocedural alias
		 analysis to determine if this mem is actually killed
		 by this call.  */
	      RESET_BIT (transpout[bb], expr->bitmap_index);
	    }
    }
}

/* Removal of useless null pointer checks */

/* Called via note_stores.  X is set by SETTER.  If X is a register we must
   invalidate nonnull_local and set nonnull_killed.  DATA is really a
   `null_pointer_info *'.

   We ignore hard registers.  */

static void
invalidate_nonnull_info (x, setter, data)
     rtx x;
     rtx setter ATTRIBUTE_UNUSED;
     void *data;
{
  unsigned int regno;
  struct null_pointer_info *npi = (struct null_pointer_info *) data;

  while (GET_CODE (x) == SUBREG)
    x = SUBREG_REG (x);

  /* Ignore anything that is not a register or is a hard register.  */
  if (GET_CODE (x) != REG
      || REGNO (x) < npi->min_reg
      || REGNO (x) >= npi->max_reg)
    return;

  regno = REGNO (x) - npi->min_reg;

  RESET_BIT (npi->nonnull_local[npi->current_block], regno);
  SET_BIT (npi->nonnull_killed[npi->current_block], regno);
}

/* Do null-pointer check elimination for the registers indicated in
   NPI.  NONNULL_AVIN and NONNULL_AVOUT are pre-allocated sbitmaps;
   they are not our responsibility to free.  */

static void
delete_null_pointer_checks_1 (block_reg, nonnull_avin,
			      nonnull_avout, npi)
     unsigned int *block_reg;
     sbitmap *nonnull_avin;
     sbitmap *nonnull_avout;
     struct null_pointer_info *npi;
{
  int bb;
  int current_block;
  sbitmap *nonnull_local = npi->nonnull_local;
  sbitmap *nonnull_killed = npi->nonnull_killed;
  
  /* Compute local properties, nonnull and killed.  A register will have
     the nonnull property if at the end of the current block its value is
     known to be nonnull.  The killed property indicates that somewhere in
     the block any information we had about the register is killed.

     Note that a register can have both properties in a single block.  That
     indicates that it's killed, then later in the block a new value is
     computed.  */
  sbitmap_vector_zero (nonnull_local, n_basic_blocks);
  sbitmap_vector_zero (nonnull_killed, n_basic_blocks);

  for (current_block = 0; current_block < n_basic_blocks; current_block++)
    {
      rtx insn, stop_insn;

      /* Set the current block for invalidate_nonnull_info.  */
      npi->current_block = current_block;

      /* Scan each insn in the basic block looking for memory references and
	 register sets.  */
      stop_insn = NEXT_INSN (BLOCK_END (current_block));
      for (insn = BLOCK_HEAD (current_block);
	   insn != stop_insn;
	   insn = NEXT_INSN (insn))
	{
	  rtx set;
	  rtx reg;

	  /* Ignore anything that is not a normal insn.  */
	  if (! INSN_P (insn))
	    continue;

	  /* Basically ignore anything that is not a simple SET.  We do have
	     to make sure to invalidate nonnull_local and set nonnull_killed
	     for such insns though.  */
	  set = single_set (insn);
	  if (!set)
	    {
	      note_stores (PATTERN (insn), invalidate_nonnull_info, npi);
	      continue;
	    }

	  /* See if we've got a usable memory load.  We handle it first
	     in case it uses its address register as a dest (which kills
	     the nonnull property).  */
	  if (GET_CODE (SET_SRC (set)) == MEM
	      && GET_CODE ((reg = XEXP (SET_SRC (set), 0))) == REG
	      && REGNO (reg) >= npi->min_reg
	      && REGNO (reg) < npi->max_reg)
	    SET_BIT (nonnull_local[current_block],
		     REGNO (reg) - npi->min_reg);

	  /* Now invalidate stuff clobbered by this insn.  */
	  note_stores (PATTERN (insn), invalidate_nonnull_info, npi);

	  /* And handle stores, we do these last since any sets in INSN can
	     not kill the nonnull property if it is derived from a MEM
	     appearing in a SET_DEST.  */
	  if (GET_CODE (SET_DEST (set)) == MEM
	      && GET_CODE ((reg = XEXP (SET_DEST (set), 0))) == REG
	      && REGNO (reg) >= npi->min_reg
	      && REGNO (reg) < npi->max_reg)
	    SET_BIT (nonnull_local[current_block],
		     REGNO (reg) - npi->min_reg);

#if 0
	  /* Handle register set to a non-null value.  */
	  if (GET_CODE (reg = SET_DEST (set)) == REG
	      && REGNO (reg) >= npi->min_reg
	      && REGNO (reg) < npi->max_reg
	      && CONSTANT_P (SET_SRC (set))
	      && !(GET_CODE (SET_SRC (set)) == CONST_INT
		   && INTVAL (SET_SRC (set)) == 0))
	    SET_BIT (nonnull_local[current_block],
		     REGNO (reg) - npi->min_reg);

	  /* Handle register set from a non-null register.  */
	  if (GET_CODE (reg = SET_DEST (set)) == REG
	      && REGNO (reg) >= npi->min_reg
	      && REGNO (reg) < npi->max_reg
	      && GET_CODE (SET_SRC (set)) == REG
	      && REGNO (SET_SRC (set)) >= npi->min_reg
	      && REGNO (SET_SRC (set)) < npi->max_reg
	      && TEST_BIT (nonnull_local[current_block],
			   REGNO (SET_SRC (set)) - npi->min_reg))
	    SET_BIT (nonnull_local[current_block],
		     REGNO (reg) - npi->min_reg);
#endif
	}
    }

  /* Now compute global properties based on the local properties.   This
     is a classic global availablity algorithm.  */
  compute_available (nonnull_local, nonnull_killed,
		     nonnull_avout, nonnull_avin);

  /* Now look at each bb and see if it ends with a compare of a value
     against zero.  */
  for (bb = 0; bb < n_basic_blocks; bb++)
    {
      rtx last_insn = BLOCK_END (bb);
      rtx condition, earliest;
      int compare_and_branch;

      /* Since MIN_REG is always at least FIRST_PSEUDO_REGISTER, and
	 since BLOCK_REG[BB] is zero if this block did not end with a
	 comparison against zero, this condition works.  */
      if (block_reg[bb] < npi->min_reg
	  || block_reg[bb] >= npi->max_reg)
	continue;

      /* LAST_INSN is a conditional jump.  Get its condition.  */
      condition = get_condition (last_insn, &earliest);

      /* If we can't determine the condition then skip.  */
      if (! condition)
	continue;

      /* Is the register known to have a nonzero value?  */
      if (!TEST_BIT (nonnull_avout[bb], block_reg[bb] - npi->min_reg))
	continue;

      /* Try to compute whether the compare/branch at the loop end is one or
	 two instructions.  */
      if (earliest == last_insn)
	compare_and_branch = 1;
      else if (earliest == prev_nonnote_insn (last_insn))
	compare_and_branch = 2;
      else
	continue;

      /* We know the register in this comparison is nonnull at exit from
	 this block.  We can optimize this comparison.  */
      if (GET_CODE (condition) == NE)
	{
	  rtx new_jump;

	  new_jump = emit_jump_insn_after (gen_jump (JUMP_LABEL (last_insn)),
					   last_insn);
	  JUMP_LABEL (new_jump) = JUMP_LABEL (last_insn);
	  LABEL_NUSES (JUMP_LABEL (new_jump))++;
	  emit_barrier_after (new_jump);
	}

      delete_insn (last_insn);
      if (compare_and_branch == 2)
        delete_insn (earliest);
      purge_dead_edges (BASIC_BLOCK (bb));

      /* Don't check this block again.  (Note that BLOCK_END is
	 invalid here; we deleted the last instruction in the 
	 block.)  */
      block_reg[bb] = 0;
    }
}

/* Find EQ/NE comparisons against zero which can be (indirectly) evaluated
   at compile time.

   This is conceptually similar to global constant/copy propagation and
   classic global CSE (it even uses the same dataflow equations as cprop).

   If a register is used as memory address with the form (mem (reg)), then we
   know that REG can not be zero at that point in the program.  Any instruction
   which sets REG "kills" this property.

   So, if every path leading to a conditional branch has an available memory
   reference of that form, then we know the register can not have the value
   zero at the conditional branch.  

   So we merely need to compute the local properies and propagate that data
   around the cfg, then optimize where possible.

   We run this pass two times.  Once before CSE, then again after CSE.  This
   has proven to be the most profitable approach.  It is rare for new
   optimization opportunities of this nature to appear after the first CSE
   pass.

   This could probably be integrated with global cprop with a little work.  */

void
delete_null_pointer_checks (f)
     rtx f ATTRIBUTE_UNUSED;
{
  sbitmap *nonnull_avin, *nonnull_avout;
  unsigned int *block_reg;
  int bb;
  int reg;
  int regs_per_pass;
  int max_reg;
  struct null_pointer_info npi;

  /* If we have only a single block, then there's nothing to do.  */
  if (n_basic_blocks <= 1)
    return;

  /* Trying to perform global optimizations on flow graphs which have
     a high connectivity will take a long time and is unlikely to be
     particularly useful.

     In normal circumstances a cfg should have about twice as many edges
     as blocks.  But we do not want to punish small functions which have
     a couple switch statements.  So we require a relatively large number
     of basic blocks and the ratio of edges to blocks to be high.  */
  if (n_basic_blocks > 1000 && n_edges / n_basic_blocks >= 20)
    return;

  /* We need four bitmaps, each with a bit for each register in each
     basic block.  */
  max_reg = max_reg_num ();
  regs_per_pass = get_bitmap_width (4, n_basic_blocks, max_reg);

  /* Allocate bitmaps to hold local and global properties.  */
  npi.nonnull_local = sbitmap_vector_alloc (n_basic_blocks, regs_per_pass);
  npi.nonnull_killed = sbitmap_vector_alloc (n_basic_blocks, regs_per_pass);
  nonnull_avin = sbitmap_vector_alloc (n_basic_blocks, regs_per_pass);
  nonnull_avout = sbitmap_vector_alloc (n_basic_blocks, regs_per_pass);

  /* Go through the basic blocks, seeing whether or not each block
     ends with a conditional branch whose condition is a comparison
     against zero.  Record the register compared in BLOCK_REG.  */
  block_reg = (unsigned int *) xcalloc (n_basic_blocks, sizeof (int));
  for (bb = 0; bb < n_basic_blocks; bb++)
    {
      rtx last_insn = BLOCK_END (bb);
      rtx condition, earliest, reg;

      /* We only want conditional branches.  */
      if (GET_CODE (last_insn) != JUMP_INSN
	  || !any_condjump_p (last_insn)
	  || !onlyjump_p (last_insn))
	continue;

      /* LAST_INSN is a conditional jump.  Get its condition.  */
      condition = get_condition (last_insn, &earliest);

      /* If we were unable to get the condition, or it is not an equality
	 comparison against zero then there's nothing we can do.  */
      if (!condition
	  || (GET_CODE (condition) != NE && GET_CODE (condition) != EQ)
	  || GET_CODE (XEXP (condition, 1)) != CONST_INT
	  || (XEXP (condition, 1) 
	      != CONST0_RTX (GET_MODE (XEXP (condition, 0)))))
	continue;

      /* We must be checking a register against zero.  */
      reg = XEXP (condition, 0);
      if (GET_CODE (reg) != REG)
	continue;

      block_reg[bb] = REGNO (reg);
    }

  /* Go through the algorithm for each block of registers.  */
  for (reg = FIRST_PSEUDO_REGISTER; reg < max_reg; reg += regs_per_pass)
    {
      npi.min_reg = reg;
      npi.max_reg = MIN (reg + regs_per_pass, max_reg);
      delete_null_pointer_checks_1 (block_reg, nonnull_avin,
				    nonnull_avout, &npi);
    }

  /* Free the table of registers compared at the end of every block.  */
  free (block_reg);

  /* Free bitmaps.  */
  sbitmap_vector_free (npi.nonnull_local);
  sbitmap_vector_free (npi.nonnull_killed);
  sbitmap_vector_free (nonnull_avin);
  sbitmap_vector_free (nonnull_avout);
}

/* Code Hoisting variables and subroutines.  */

/* Very busy expressions.  */
static sbitmap *hoist_vbein;
static sbitmap *hoist_vbeout;

/* Hoistable expressions.  */
static sbitmap *hoist_exprs;

/* Dominator bitmaps.  */
static sbitmap *dominators;

/* ??? We could compute post dominators and run this algorithm in
   reverse to to perform tail merging, doing so would probably be
   more effective than the tail merging code in jump.c.

   It's unclear if tail merging could be run in parallel with
   code hoisting.  It would be nice.  */

/* Allocate vars used for code hoisting analysis.  */

static void
alloc_code_hoist_mem (n_blocks, n_exprs)
     int n_blocks, n_exprs;
{
  antloc = sbitmap_vector_alloc (n_blocks, n_exprs);
  transp = sbitmap_vector_alloc (n_blocks, n_exprs);
  comp = sbitmap_vector_alloc (n_blocks, n_exprs);

  hoist_vbein = sbitmap_vector_alloc (n_blocks, n_exprs);
  hoist_vbeout = sbitmap_vector_alloc (n_blocks, n_exprs);
  hoist_exprs = sbitmap_vector_alloc (n_blocks, n_exprs);
  transpout = sbitmap_vector_alloc (n_blocks, n_exprs);

  dominators = sbitmap_vector_alloc (n_blocks, n_blocks);
}

/* Free vars used for code hoisting analysis.  */

static void
free_code_hoist_mem ()
{
  sbitmap_vector_free (antloc);
  sbitmap_vector_free (transp);
  sbitmap_vector_free (comp);

  sbitmap_vector_free (hoist_vbein);
  sbitmap_vector_free (hoist_vbeout);
  sbitmap_vector_free (hoist_exprs);
  sbitmap_vector_free (transpout);

  sbitmap_vector_free (dominators);
}

/* Compute the very busy expressions at entry/exit from each block.

   An expression is very busy if all paths from a given point
   compute the expression.  */

static void
compute_code_hoist_vbeinout ()
{
  int bb, changed, passes;

  sbitmap_vector_zero (hoist_vbeout, n_basic_blocks);
  sbitmap_vector_zero (hoist_vbein, n_basic_blocks);

  passes = 0;
  changed = 1;

  while (changed)
    {
      changed = 0;

      /* We scan the blocks in the reverse order to speed up
	 the convergence.  */
      for (bb = n_basic_blocks - 1; bb >= 0; bb--)
	{
	  changed |= sbitmap_a_or_b_and_c_cg (hoist_vbein[bb], antloc[bb],
					      hoist_vbeout[bb], transp[bb]);
	  if (bb != n_basic_blocks - 1)
	    sbitmap_intersection_of_succs (hoist_vbeout[bb], hoist_vbein, bb);
	}

      passes++;
    }

  if (gcse_file)
    fprintf (gcse_file, "hoisting vbeinout computation: %d passes\n", passes);
}

/* Top level routine to do the dataflow analysis needed by code hoisting.  */

static void
compute_code_hoist_data ()
{
  compute_local_properties (transp, comp, antloc, 0);
  compute_transpout ();
  compute_code_hoist_vbeinout ();
  calculate_dominance_info (NULL, dominators, CDI_DOMINATORS);
  if (gcse_file)
    fprintf (gcse_file, "\n");
}

/* Determine if the expression identified by EXPR_INDEX would
   reach BB unimpared if it was placed at the end of EXPR_BB.

   It's unclear exactly what Muchnick meant by "unimpared".  It seems
   to me that the expression must either be computed or transparent in
   *every* block in the path(s) from EXPR_BB to BB.  Any other definition
   would allow the expression to be hoisted out of loops, even if
   the expression wasn't a loop invariant.

   Contrast this to reachability for PRE where an expression is
   considered reachable if *any* path reaches instead of *all*
   paths.  */

static int
hoist_expr_reaches_here_p (expr_bb, expr_index, bb, visited)
     basic_block expr_bb;
     int expr_index;
     basic_block bb;
     char *visited;
{
  edge pred;
  int visited_allocated_locally = 0;
  

  if (visited == NULL)
    {
      visited_allocated_locally = 1;
      visited = xcalloc (n_basic_blocks, 1);
    }

  for (pred = bb->pred; pred != NULL; pred = pred->pred_next)
    {
      basic_block pred_bb = pred->src;

      if (pred->src == ENTRY_BLOCK_PTR)
	break;
      else if (visited[pred_bb->index])
	continue;

      /* Does this predecessor generate this expression?  */
      else if (TEST_BIT (comp[pred_bb->index], expr_index))
	break;
      else if (! TEST_BIT (transp[pred_bb->index], expr_index))
	break;

      /* Not killed.  */
      else
	{
	  visited[pred_bb->index] = 1;
	  if (! hoist_expr_reaches_here_p (expr_bb, expr_index,
					   pred_bb, visited))
	    break;
	}
    }
  if (visited_allocated_locally) 
    free (visited);

  return (pred == NULL);
}

/* Actually perform code hoisting.  */

static void
hoist_code ()
{
  int bb, dominated;
  unsigned int i;
  struct expr **index_map;
  struct expr *expr;

  sbitmap_vector_zero (hoist_exprs, n_basic_blocks);

  /* Compute a mapping from expression number (`bitmap_index') to
     hash table entry.  */

  index_map = (struct expr **) xcalloc (n_exprs, sizeof (struct expr *));
  for (i = 0; i < expr_hash_table_size; i++)
    for (expr = expr_hash_table[i]; expr != NULL; expr = expr->next_same_hash)
      index_map[expr->bitmap_index] = expr;

  /* Walk over each basic block looking for potentially hoistable
     expressions, nothing gets hoisted from the entry block.  */
  for (bb = 0; bb < n_basic_blocks; bb++)
    {
      int found = 0;
      int insn_inserted_p;

      /* Examine each expression that is very busy at the exit of this
	 block.  These are the potentially hoistable expressions.  */
      for (i = 0; i < hoist_vbeout[bb]->n_bits; i++)
	{
	  int hoistable = 0;

	  if (TEST_BIT (hoist_vbeout[bb], i) && TEST_BIT (transpout[bb], i))
	    {
	      /* We've found a potentially hoistable expression, now
		 we look at every block BB dominates to see if it
		 computes the expression.  */
	      for (dominated = 0; dominated < n_basic_blocks; dominated++)
		{
		  /* Ignore self dominance.  */
		  if (bb == dominated
		      || ! TEST_BIT (dominators[dominated], bb))
		    continue;

		  /* We've found a dominated block, now see if it computes
		     the busy expression and whether or not moving that
		     expression to the "beginning" of that block is safe.  */
		  if (!TEST_BIT (antloc[dominated], i))
		    continue;

		  /* Note if the expression would reach the dominated block
		     unimpared if it was placed at the end of BB. 

		     Keep track of how many times this expression is hoistable
		     from a dominated block into BB.  */
		  if (hoist_expr_reaches_here_p (BASIC_BLOCK (bb), i, 
						 BASIC_BLOCK (dominated), NULL))
		    hoistable++;
		}

	      /* If we found more than one hoistable occurrence of this
		 expression, then note it in the bitmap of expressions to
		 hoist.  It makes no sense to hoist things which are computed
		 in only one BB, and doing so tends to pessimize register
		 allocation.  One could increase this value to try harder
		 to avoid any possible code expansion due to register
		 allocation issues; however experiments have shown that
		 the vast majority of hoistable expressions are only movable
		 from two successors, so raising this threshhold is likely
		 to nullify any benefit we get from code hoisting.  */
	      if (hoistable > 1)
		{
		  SET_BIT (hoist_exprs[bb], i);
		  found = 1;
		}
	    }
	}
		
      /* If we found nothing to hoist, then quit now.  */
      if (! found)
	continue;

      /* Loop over all the hoistable expressions.  */
      for (i = 0; i < hoist_exprs[bb]->n_bits; i++)
	{
	  /* We want to insert the expression into BB only once, so
	     note when we've inserted it.  */
	  insn_inserted_p = 0;

	  /* These tests should be the same as the tests above.  */
	  if (TEST_BIT (hoist_vbeout[bb], i))
	    {
	      /* We've found a potentially hoistable expression, now
		 we look at every block BB dominates to see if it
		 computes the expression.  */
	      for (dominated = 0; dominated < n_basic_blocks; dominated++)
		{
		  /* Ignore self dominance.  */
		  if (bb == dominated
		      || ! TEST_BIT (dominators[dominated], bb))
		    continue;

		  /* We've found a dominated block, now see if it computes
		     the busy expression and whether or not moving that
		     expression to the "beginning" of that block is safe.  */
		  if (!TEST_BIT (antloc[dominated], i))
		    continue;

		  /* The expression is computed in the dominated block and
		     it would be safe to compute it at the start of the
		     dominated block.  Now we have to determine if the
		     expression would reach the dominated block if it was
		     placed at the end of BB.  */
		  if (hoist_expr_reaches_here_p (BASIC_BLOCK (bb), i, 
						 BASIC_BLOCK (dominated), NULL))
		    {
		      struct expr *expr = index_map[i];
		      struct occr *occr = expr->antic_occr;
		      rtx insn;
		      rtx set;

		      /* Find the right occurrence of this expression.  */
		      while (BLOCK_NUM (occr->insn) != dominated && occr)
			occr = occr->next;

		      /* Should never happen.  */
		      if (!occr)
			abort ();

		      insn = occr->insn;
		 
		      set = single_set (insn);
		      if (! set)
			abort ();

		      /* Create a pseudo-reg to store the result of reaching
			 expressions into.  Get the mode for the new pseudo
			 from the mode of the original destination pseudo.  */
		      if (expr->reaching_reg == NULL)
			expr->reaching_reg
			  = gen_reg_rtx (GET_MODE (SET_DEST (set)));

		      /* In theory this should never fail since we're creating
			 a reg->reg copy.

			 However, on the x86 some of the movXX patterns
			 actually contain clobbers of scratch regs.  This may
			 cause the insn created by validate_change to not
			 match any pattern and thus cause validate_change to
			 fail.  */
		      if (validate_change (insn, &SET_SRC (set),
					   expr->reaching_reg, 0))
			{
			  occr->deleted_p = 1;
			  if (!insn_inserted_p)
			    {
			      insert_insn_end_bb (index_map[i], 
						  BASIC_BLOCK (bb), 0);
			      insn_inserted_p = 1;
			    }
			}
		    }
		}
	    }
	}
    }

  free (index_map);
}

/* Top level routine to perform one code hoisting (aka unification) pass

   Return non-zero if a change was made.  */

static int
one_code_hoisting_pass ()
{
  int changed = 0;

  alloc_expr_hash_table (max_cuid);
  compute_expr_hash_table ();
  if (gcse_file)
    dump_hash_table (gcse_file, "Code Hosting Expressions", expr_hash_table,
		     expr_hash_table_size, n_exprs);

  if (n_exprs > 0)
    {
      alloc_code_hoist_mem (n_basic_blocks, n_exprs);
      compute_code_hoist_data ();
      hoist_code ();
      free_code_hoist_mem ();
    }

  free_expr_hash_table ();

  return changed;
}

/*  Here we provide the things required to do store motion towards
    the exit. In order for this to be effective, gcse also needed to
    be taught how to move a load when it is kill only by a store to itself.

	    int i;
	    float a[10];

	    void foo(float scale)
	    {
	      for (i=0; i<10; i++)
		a[i] *= scale;
	    }

    'i' is both loaded and stored to in the loop. Normally, gcse cannot move
    the load out since its live around the loop, and stored at the bottom 
    of the loop. 

      The 'Load Motion' referred to and implemented in this file is 
    an enhancement to gcse which when using edge based lcm, recognizes
    this situation and allows gcse to move the load out of the loop.

      Once gcse has hoisted the load, store motion can then push this
    load towards the exit, and we end up with no loads or stores of 'i'
    in the loop.  */

/* This will search the ldst list for a matching expression. If it
   doesn't find one, we create one and initialize it.  */

static struct ls_expr *
ldst_entry (x)
     rtx x;
{
  struct ls_expr * ptr;

  for (ptr = first_ls_expr(); ptr != NULL; ptr = next_ls_expr (ptr))
    if (expr_equiv_p (ptr->pattern, x))
      break;

  if (!ptr)
    {
      ptr = (struct ls_expr *) xmalloc (sizeof (struct ls_expr));

      ptr->next         = pre_ldst_mems;
      ptr->expr         = NULL;
      ptr->pattern      = x;
      ptr->loads        = NULL_RTX;
      ptr->stores       = NULL_RTX;
      ptr->reaching_reg = NULL_RTX;
      ptr->invalid      = 0;
      ptr->index        = 0;
      ptr->hash_index   = 0;
      pre_ldst_mems     = ptr;
    }
  
  return ptr;
}

/* Free up an individual ldst entry.  */

static void 
free_ldst_entry (ptr)
     struct ls_expr * ptr;
{
  free_INSN_LIST_list (& ptr->loads);
  free_INSN_LIST_list (& ptr->stores);

  free (ptr);
}

/* Free up all memory associated with the ldst list.  */

static void
free_ldst_mems ()
{
  while (pre_ldst_mems) 
    {
      struct ls_expr * tmp = pre_ldst_mems;

      pre_ldst_mems = pre_ldst_mems->next;

      free_ldst_entry (tmp);
    }

  pre_ldst_mems = NULL;
}

/* Dump debugging info about the ldst list.  */

static void
print_ldst_list (file)
     FILE * file;
{
  struct ls_expr * ptr;

  fprintf (file, "LDST list: \n");

  for (ptr = first_ls_expr(); ptr != NULL; ptr = next_ls_expr (ptr))
    {
      fprintf (file, "  Pattern (%3d): ", ptr->index);

      print_rtl (file, ptr->pattern);

      fprintf (file, "\n	 Loads : ");

      if (ptr->loads)
	print_rtl (file, ptr->loads);
      else
	fprintf (file, "(nil)");

      fprintf (file, "\n	Stores : ");

      if (ptr->stores)
	print_rtl (file, ptr->stores);
      else
	fprintf (file, "(nil)");

      fprintf (file, "\n\n");
    }

  fprintf (file, "\n");
}

/* Returns 1 if X is in the list of ldst only expressions.  */

static struct ls_expr *
find_rtx_in_ldst (x)
     rtx x;
{
  struct ls_expr * ptr;
  
  for (ptr = pre_ldst_mems; ptr != NULL; ptr = ptr->next)
    if (expr_equiv_p (ptr->pattern, x) && ! ptr->invalid)
      return ptr;

  return NULL;
}

/* Assign each element of the list of mems a monotonically increasing value.  */

static int
enumerate_ldsts ()
{
  struct ls_expr * ptr;
  int n = 0;

  for (ptr = pre_ldst_mems; ptr != NULL; ptr = ptr->next)
    ptr->index = n++;

  return n;
}

/* Return first item in the list.  */

static inline struct ls_expr *
first_ls_expr ()
{
  return pre_ldst_mems;
}

/* Return the next item in ther list after the specified one.  */

static inline struct ls_expr *
next_ls_expr (ptr)
     struct ls_expr * ptr;
{
  return ptr->next;
}

/* Load Motion for loads which only kill themselves.  */

/* Return true if x is a simple MEM operation, with no registers or
   side effects. These are the types of loads we consider for the
   ld_motion list, otherwise we let the usual aliasing take care of it.  */

static int 
simple_mem (x)
     rtx x;
{
  if (GET_CODE (x) != MEM)
    return 0;
  
  if (MEM_VOLATILE_P (x))
    return 0;
  
  if (GET_MODE (x) == BLKmode)
    return 0;

  if (!rtx_varies_p (XEXP (x, 0), 0))
    return 1;
  
  return 0;
}

/* Make sure there isn't a buried reference in this pattern anywhere.  
   If there is, invalidate the entry for it since we're not capable 
   of fixing it up just yet.. We have to be sure we know about ALL 
   loads since the aliasing code will allow all entries in the
   ld_motion list to not-alias itself.  If we miss a load, we will get
   the wrong value since gcse might common it and we won't know to 
   fix it up.  */

static void
invalidate_any_buried_refs (x)
     rtx x;
{
  const char * fmt;
  int i, j;
  struct ls_expr * ptr;

  /* Invalidate it in the list.  */
  if (GET_CODE (x) == MEM && simple_mem (x))
    {
      ptr = ldst_entry (x);
      ptr->invalid = 1;
    }

  /* Recursively process the insn.  */
  fmt = GET_RTX_FORMAT (GET_CODE (x));
  
  for (i = GET_RTX_LENGTH (GET_CODE (x)) - 1; i >= 0; i--)
    {
      if (fmt[i] == 'e')
	invalidate_any_buried_refs (XEXP (x, i));
      else if (fmt[i] == 'E')
	for (j = XVECLEN (x, i) - 1; j >= 0; j--)
	  invalidate_any_buried_refs (XVECEXP (x, i, j));
    }
}

/* Find all the 'simple' MEMs which are used in LOADs and STORES. Simple
   being defined as MEM loads and stores to symbols, with no
   side effects and no registers in the expression. If there are any 
   uses/defs which don't match this criteria, it is invalidated and
   trimmed out later.  */

static void 
compute_ld_motion_mems ()
{
  struct ls_expr * ptr;
  int bb;
  rtx insn;
  
  pre_ldst_mems = NULL;

  for (bb = 0; bb < n_basic_blocks; bb++)
    {
      for (insn = BLOCK_HEAD (bb);
	   insn && insn != NEXT_INSN (BLOCK_END (bb));
	   insn = NEXT_INSN (insn))
	{
	  if (GET_RTX_CLASS (GET_CODE (insn)) == 'i')
	    {
	      if (GET_CODE (PATTERN (insn)) == SET)
		{
		  rtx src = SET_SRC (PATTERN (insn));
		  rtx dest = SET_DEST (PATTERN (insn));

		  /* Check for a simple LOAD...  */
		  if (GET_CODE (src) == MEM && simple_mem (src))
		    {
		      ptr = ldst_entry (src);
		      if (GET_CODE (dest) == REG)
			ptr->loads = alloc_INSN_LIST (insn, ptr->loads);
		      else
			ptr->invalid = 1;
		    }
		  else
		    {
		      /* Make sure there isn't a buried load somewhere.  */
		      invalidate_any_buried_refs (src);
		    }
		  
		  /* Check for stores. Don't worry about aliased ones, they
		     will block any movement we might do later. We only care
		     about this exact pattern since those are the only
		     circumstance that we will ignore the aliasing info.  */
		  if (GET_CODE (dest) == MEM && simple_mem (dest))
		    {
		      ptr = ldst_entry (dest);
		      
		      if (GET_CODE (src) != MEM
			  && GET_CODE (src) != ASM_OPERANDS)
			ptr->stores = alloc_INSN_LIST (insn, ptr->stores);
		      else
			ptr->invalid = 1;
		    }
		}
	      else
		invalidate_any_buried_refs (PATTERN (insn));
	    }
	}
    }
}

/* Remove any references that have been either invalidated or are not in the 
   expression list for pre gcse.  */

static void
trim_ld_motion_mems ()
{
  struct ls_expr * last = NULL;
  struct ls_expr * ptr = first_ls_expr ();

  while (ptr != NULL)
    {
      int del = ptr->invalid;
      struct expr * expr = NULL;
      
      /* Delete if entry has been made invalid.  */
      if (!del) 
	{
	  unsigned int i;
	  
	  del = 1;
	  /* Delete if we cannot find this mem in the expression list.  */
	  for (i = 0; i < expr_hash_table_size && del; i++)
	    {
	      for (expr = expr_hash_table[i]; 
		   expr != NULL; 
		   expr = expr->next_same_hash)
		if (expr_equiv_p (expr->expr, ptr->pattern))
		  {
		    del = 0;
		    break;
		  }
	    }
	}
      
      if (del)
	{
	  if (last != NULL)
	    {
	      last->next = ptr->next;
	      free_ldst_entry (ptr);
	      ptr = last->next;
	    }
	  else
	    {
	      pre_ldst_mems = pre_ldst_mems->next;
	      free_ldst_entry (ptr);
	      ptr = pre_ldst_mems;
	    }
	}
      else
	{
	  /* Set the expression field if we are keeping it.  */
	  last = ptr;
	  ptr->expr = expr;
	  ptr = ptr->next;
	}
    }

  /* Show the world what we've found.  */
  if (gcse_file && pre_ldst_mems != NULL)
    print_ldst_list (gcse_file);
}

/* This routine will take an expression which we are replacing with
   a reaching register, and update any stores that are needed if
   that expression is in the ld_motion list.  Stores are updated by
   copying their SRC to the reaching register, and then storeing
   the reaching register into the store location. These keeps the
   correct value in the reaching register for the loads.  */

static void
update_ld_motion_stores (expr)
     struct expr * expr;
{
  struct ls_expr * mem_ptr;

  if ((mem_ptr = find_rtx_in_ldst (expr->expr)))
    {
      /* We can try to find just the REACHED stores, but is shouldn't 
	 matter to set the reaching reg everywhere...  some might be 
	 dead and should be eliminated later.  */

      /* We replace  SET mem = expr   with
	   SET reg = expr
	   SET mem = reg , where reg is the 
	   reaching reg used in the load.  */
      rtx list = mem_ptr->stores;
      
      for ( ; list != NULL_RTX; list = XEXP (list, 1))
	{
	  rtx insn = XEXP (list, 0);
	  rtx pat = PATTERN (insn);
	  rtx src = SET_SRC (pat);
	  rtx reg = expr->reaching_reg;
	  rtx copy, new;

	  /* If we've already copied it, continue.  */
	  if (expr->reaching_reg == src)
	    continue;
	  
	  if (gcse_file)
	    {
	      fprintf (gcse_file, "PRE:  store updated with reaching reg ");
	      print_rtl (gcse_file, expr->reaching_reg);
	      fprintf (gcse_file, ":\n	");
	      print_inline_rtx (gcse_file, insn, 8);
	      fprintf (gcse_file, "\n");
	    }
	  
	  copy = gen_move_insn ( reg, SET_SRC (pat));
	  new = emit_insn_before (copy, insn);
	  record_one_set (REGNO (reg), new);
	  SET_SRC (pat) = reg;

	  /* un-recognize this pattern since it's probably different now.  */
	  INSN_CODE (insn) = -1;
	  gcse_create_count++;
	}
    }
}

/* Store motion code.  */

/* This is used to communicate the target bitvector we want to use in the 
   reg_set_info routine when called via the note_stores mechanism.  */
static sbitmap * regvec;

/* Used in computing the reverse edge graph bit vectors.  */
static sbitmap * st_antloc;

/* Global holding the number of store expressions we are dealing with.  */
static int num_stores;

/* Checks to set if we need to mark a register set. Called from note_stores.  */

static void
reg_set_info (dest, setter, data)
     rtx dest, setter ATTRIBUTE_UNUSED;
     void * data ATTRIBUTE_UNUSED;
{
  if (GET_CODE (dest) == SUBREG)
    dest = SUBREG_REG (dest);

  if (GET_CODE (dest) == REG)
    SET_BIT (*regvec, REGNO (dest));
}

/* Return non-zero if the register operands of expression X are killed 
   anywhere in basic block BB.  */

static int
store_ops_ok (x, bb)
     rtx x;
     basic_block bb;
{
  int i;
  enum rtx_code code;
  const char * fmt;

  /* Repeat is used to turn tail-recursion into iteration.  */
 repeat:

  if (x == 0)
    return 1;

  code = GET_CODE (x);
  switch (code)
    {
    case REG:
	/* If a reg has changed after us in this
	   block, the operand has been killed.  */
	return TEST_BIT (reg_set_in_block[bb->index], REGNO (x));

    case MEM:
      x = XEXP (x, 0);
      goto repeat;

    case PRE_DEC:
    case PRE_INC:
    case POST_DEC:
    case POST_INC:
      return 0;

    case PC:
    case CC0: /*FIXME*/
    case CONST:
    case CONST_INT:
    case CONST_DOUBLE:
    case CONST_VECTOR:
    case SYMBOL_REF:
    case LABEL_REF:
    case ADDR_VEC:
    case ADDR_DIFF_VEC:
      return 1;

    default:
      break;
    }

  i = GET_RTX_LENGTH (code) - 1;
  fmt = GET_RTX_FORMAT (code);
  
  for (; i >= 0; i--)
    {
      if (fmt[i] == 'e')
	{
	  rtx tem = XEXP (x, i);

	  /* If we are about to do the last recursive call
	     needed at this level, change it into iteration.
	     This function is called enough to be worth it.  */
	  if (i == 0)
	    {
	      x = tem;
	      goto repeat;
	    }
	  
	  if (! store_ops_ok (tem, bb))
	    return 0;
	}
      else if (fmt[i] == 'E')
	{
	  int j;
	  
	  for (j = 0; j < XVECLEN (x, i); j++)
	    {
	      if (! store_ops_ok (XVECEXP (x, i, j), bb))
		return 0;
	    }
	}
    }

  return 1;
}

/* Determine whether insn is MEM store pattern that we will consider moving.  */

static void
find_moveable_store (insn)
     rtx insn;
{
  struct ls_expr * ptr;
  rtx dest = PATTERN (insn);

  if (GET_CODE (dest) != SET
      || GET_CODE (SET_SRC (dest)) == ASM_OPERANDS)
    return;

  dest = SET_DEST (dest);
  
  if (GET_CODE (dest) != MEM || MEM_VOLATILE_P (dest)
      || GET_MODE (dest) == BLKmode)
    return;

  if (GET_CODE (XEXP (dest, 0)) != SYMBOL_REF)
      return;

  if (rtx_varies_p (XEXP (dest, 0), 0))
    return;

  ptr = ldst_entry (dest);
  ptr->stores = alloc_INSN_LIST (insn, ptr->stores);
}

/* Perform store motion. Much like gcse, except we move expressions the
   other way by looking at the flowgraph in reverse.  */

static int
compute_store_table ()
{
  int bb, ret;
  unsigned regno;
  rtx insn, pat;

  max_gcse_regno = max_reg_num ();

  reg_set_in_block = (sbitmap *) sbitmap_vector_alloc (n_basic_blocks,
						       max_gcse_regno);
  sbitmap_vector_zero (reg_set_in_block, n_basic_blocks);
  pre_ldst_mems = 0;

  /* Find all the stores we care about.  */
  for (bb = 0; bb < n_basic_blocks; bb++)
    {
      regvec = & (reg_set_in_block[bb]);
      for (insn = BLOCK_END (bb);
	   insn && insn != PREV_INSN (BLOCK_HEAD (bb));
	   insn = PREV_INSN (insn))
	{
	  /* Ignore anything that is not a normal insn.  */
	  if (! INSN_P (insn))
	    continue;

	  if (GET_CODE (insn) == CALL_INSN)
	    {
	      bool clobbers_all = false;
#ifdef NON_SAVING_SETJMP 
	      if (NON_SAVING_SETJMP
		  && find_reg_note (insn, REG_SETJMP, NULL_RTX))
		clobbers_all = true;
#endif

	      for (regno = 0; regno < FIRST_PSEUDO_REGISTER; regno++)
		if (clobbers_all
		    || TEST_HARD_REG_BIT (regs_invalidated_by_call, regno))
		  SET_BIT (reg_set_in_block[bb], regno);
	    }
	  
	  pat = PATTERN (insn);
	  note_stores (pat, reg_set_info, NULL);
	  
	  /* Now that we've marked regs, look for stores.  */
	  if (GET_CODE (pat) == SET)
	    find_moveable_store (insn);
	}
    }

  ret = enumerate_ldsts ();
  
  if (gcse_file)
    {
      fprintf (gcse_file, "Store Motion Expressions.\n");
      print_ldst_list (gcse_file);
    }
  
  return ret;
}

/* Check to see if the load X is aliased with STORE_PATTERN.  */

static int
load_kills_store (x, store_pattern)
     rtx x, store_pattern;
{
  if (true_dependence (x, GET_MODE (x), store_pattern, rtx_addr_varies_p))
    return 1;
  return 0;
}

/* Go through the entire insn X, looking for any loads which might alias 
   STORE_PATTERN.  Return 1 if found.  */

static int
find_loads (x, store_pattern)
     rtx x, store_pattern;
{
  const char * fmt;
  int i, j;
  int ret = 0;

  if (!x)
    return 0;

  if (GET_CODE (x) == SET) 
    x = SET_SRC (x);

  if (GET_CODE (x) == MEM)
    {
      if (load_kills_store (x, store_pattern))
	return 1;
    }

  /* Recursively process the insn.  */
  fmt = GET_RTX_FORMAT (GET_CODE (x));
  
  for (i = GET_RTX_LENGTH (GET_CODE (x)) - 1; i >= 0 && !ret; i--)
    {
      if (fmt[i] == 'e')
	ret |= find_loads (XEXP (x, i), store_pattern);
      else if (fmt[i] == 'E')
	for (j = XVECLEN (x, i) - 1; j >= 0; j--)
	  ret |= find_loads (XVECEXP (x, i, j), store_pattern);
    }
  return ret;
}

/* Check if INSN kills the store pattern X (is aliased with it).  
   Return 1 if it it does.  */

static int 
store_killed_in_insn (x, insn)
     rtx x, insn;
{
  if (GET_RTX_CLASS (GET_CODE (insn)) != 'i')
    return 0;
  
  if (GET_CODE (insn) == CALL_INSN)
    {
      /* A normal or pure call might read from pattern,
	 but a const call will not.  */
      return ! CONST_OR_PURE_CALL_P (insn) || pure_call_p (insn);
    }
  
  if (GET_CODE (PATTERN (insn)) == SET)
    {
      rtx pat = PATTERN (insn);
      /* Check for memory stores to aliased objects.  */
      if (GET_CODE (SET_DEST (pat)) == MEM && !expr_equiv_p (SET_DEST (pat), x))
	/* pretend its a load and check for aliasing.  */
	if (find_loads (SET_DEST (pat), x))
	  return 1;
      return find_loads (SET_SRC (pat), x);
    }
  else
    return find_loads (PATTERN (insn), x);
}

/* Returns 1 if the expression X is loaded or clobbered on or after INSN
   within basic block BB.  */

static int 
store_killed_after (x, insn, bb)
     rtx x, insn;
     basic_block bb;
{
  rtx last = bb->end;
   
  if (insn == last)
    return 0;

  /* Check if the register operands of the store are OK in this block.
     Note that if registers are changed ANYWHERE in the block, we'll 
     decide we can't move it, regardless of whether it changed above 
     or below the store. This could be improved by checking the register
     operands while lookinng for aliasing in each insn.  */
  if (!store_ops_ok (XEXP (x, 0), bb))
    return 1;

  for ( ; insn && insn != NEXT_INSN (last); insn = NEXT_INSN (insn))
    if (store_killed_in_insn (x, insn))
      return 1;
   
  return 0;
}

/* Returns 1 if the expression X is loaded or clobbered on or before INSN
   within basic block BB.  */
static int 
store_killed_before (x, insn, bb)
     rtx x, insn;
     basic_block bb;
{
  rtx first = bb->head;

  if (insn == first)
    return store_killed_in_insn (x, insn);
   
  /* Check if the register operands of the store are OK in this block.
     Note that if registers are changed ANYWHERE in the block, we'll 
     decide we can't move it, regardless of whether it changed above 
     or below the store. This could be improved by checking the register
     operands while lookinng for aliasing in each insn.  */
  if (!store_ops_ok (XEXP (x, 0), bb))
    return 1;

  for ( ; insn && insn != PREV_INSN (first); insn = PREV_INSN (insn))
    if (store_killed_in_insn (x, insn))
      return 1;
   
  return 0;
}

#define ANTIC_STORE_LIST(x)	((x)->loads)
#define AVAIL_STORE_LIST(x)	((x)->stores)

/* Given the table of available store insns at the end of blocks,
   determine which ones are not killed by aliasing, and generate
   the appropriate vectors for gen and killed.  */
static void
build_store_vectors () 
{
  basic_block bb;
  int b;
  rtx insn, st;
  struct ls_expr * ptr;

  /* Build the gen_vector. This is any store in the table which is not killed
     by aliasing later in its block.  */
  ae_gen = (sbitmap *) sbitmap_vector_alloc (n_basic_blocks, num_stores);
  sbitmap_vector_zero (ae_gen, n_basic_blocks);

  st_antloc = (sbitmap *) sbitmap_vector_alloc (n_basic_blocks, num_stores);
  sbitmap_vector_zero (st_antloc, n_basic_blocks);

  for (ptr = first_ls_expr (); ptr != NULL; ptr = next_ls_expr (ptr))
    { 
      /* Put all the stores into either the antic list, or the avail list,
	 or both.  */
      rtx store_list = ptr->stores;
      ptr->stores = NULL_RTX;

      for (st = store_list; st != NULL; st = XEXP (st, 1))
	{
	  insn = XEXP (st, 0);
	  bb = BLOCK_FOR_INSN (insn);
	  
	  if (!store_killed_after (ptr->pattern, insn, bb))
	    {
	      /* If we've already seen an availale expression in this block,
		 we can delete the one we saw already (It occurs earlier in
		 the block), and replace it with this one). We'll copy the
		 old SRC expression to an unused register in case there
		 are any side effects.  */
	      if (TEST_BIT (ae_gen[bb->index], ptr->index))
		{
		  /* Find previous store.  */
		  rtx st;
		  for (st = AVAIL_STORE_LIST (ptr); st ; st = XEXP (st, 1))
		    if (BLOCK_FOR_INSN (XEXP (st, 0)) == bb)
		      break;
		  if (st)
		    {
		      rtx r = gen_reg_rtx (GET_MODE (ptr->pattern));
		      if (gcse_file)
			fprintf (gcse_file, "Removing redundant store:\n");
		      replace_store_insn (r, XEXP (st, 0), bb);
		      XEXP (st, 0) = insn;
		      continue;
		    }
		}
	      SET_BIT (ae_gen[bb->index], ptr->index);
	      AVAIL_STORE_LIST (ptr) = alloc_INSN_LIST (insn,
							AVAIL_STORE_LIST (ptr));
	    }
	  
	  if (!store_killed_before (ptr->pattern, insn, bb))
	    {
	      SET_BIT (st_antloc[BLOCK_NUM (insn)], ptr->index);
	      ANTIC_STORE_LIST (ptr) = alloc_INSN_LIST (insn,
							ANTIC_STORE_LIST (ptr));
	    }
	}
      
      /* Free the original list of store insns.  */
      free_INSN_LIST_list (&store_list);
    }
	  
  ae_kill = (sbitmap *) sbitmap_vector_alloc (n_basic_blocks, num_stores);
  sbitmap_vector_zero (ae_kill, n_basic_blocks);

  transp = (sbitmap *) sbitmap_vector_alloc (n_basic_blocks, num_stores);
  sbitmap_vector_zero (transp, n_basic_blocks);

  for (ptr = first_ls_expr (); ptr != NULL; ptr = next_ls_expr (ptr))
    for (b = 0; b < n_basic_blocks; b++)
      {
	if (store_killed_after (ptr->pattern, BLOCK_HEAD (b), BASIC_BLOCK (b)))
	  {
	    /* The anticipatable expression is not killed if it's gen'd.  */
	    /*
	      We leave this check out for now. If we have a code sequence 
	      in a block which looks like:
			ST MEMa = x
			L     y = MEMa
			ST MEMa = z
	      We should flag this as having an ANTIC expression, NOT
	      transparent, NOT killed, and AVAIL.
	      Unfortunately, since we haven't re-written all loads to
	      use the reaching reg, we'll end up doing an incorrect 
	      Load in the middle here if we push the store down. It happens in
		    gcc.c-torture/execute/960311-1.c with -O3
	      If we always kill it in this case, we'll sometimes do
	      uneccessary work, but it shouldn't actually hurt anything.
	    if (!TEST_BIT (ae_gen[b], ptr->index)).  */
	    SET_BIT (ae_kill[b], ptr->index);
	  }
	else
	  SET_BIT (transp[b], ptr->index);
      }

  /* Any block with no exits calls some non-returning function, so
     we better mark the store killed here, or we might not store to
     it at all.  If we knew it was abort, we wouldn't have to store,
     but we don't know that for sure.  */
  if (gcse_file) 
    {
      fprintf (gcse_file, "ST_avail and ST_antic (shown under loads..)\n");
      print_ldst_list (gcse_file);
      dump_sbitmap_vector (gcse_file, "st_antloc", "", st_antloc, n_basic_blocks);
      dump_sbitmap_vector (gcse_file, "st_kill", "", ae_kill, n_basic_blocks);
      dump_sbitmap_vector (gcse_file, "Transpt", "", transp, n_basic_blocks);
      dump_sbitmap_vector (gcse_file, "st_avloc", "", ae_gen, n_basic_blocks);
    }
}

/* Insert an instruction at the begining of a basic block, and update 
   the BLOCK_HEAD if needed.  */

static void 
insert_insn_start_bb (insn, bb)
     rtx insn;
     basic_block bb;
{
  /* Insert at start of successor block.  */
  rtx prev = PREV_INSN (bb->head);
  rtx before = bb->head;
  while (before != 0)
    {
      if (GET_CODE (before) != CODE_LABEL
	  && (GET_CODE (before) != NOTE
	      || NOTE_LINE_NUMBER (before) != NOTE_INSN_BASIC_BLOCK))
	break;
      prev = before;
      if (prev == bb->end)
	break;
      before = NEXT_INSN (before);
    }

  insn = emit_insn_after (insn, prev);

  if (gcse_file)
    {
      fprintf (gcse_file, "STORE_MOTION  insert store at start of BB %d:\n",
	       bb->index);
      print_inline_rtx (gcse_file, insn, 6);
      fprintf (gcse_file, "\n");
    }
}

/* This routine will insert a store on an edge. EXPR is the ldst entry for
   the memory reference, and E is the edge to insert it on.  Returns non-zero
   if an edge insertion was performed.  */

static int
insert_store (expr, e)
     struct ls_expr * expr;
     edge e;
{
  rtx reg, insn;
  basic_block bb;
  edge tmp;

  /* We did all the deleted before this insert, so if we didn't delete a
     store, then we haven't set the reaching reg yet either.  */
  if (expr->reaching_reg == NULL_RTX)
    return 0;

  reg = expr->reaching_reg;
  insn = gen_move_insn (expr->pattern, reg);
  
  /* If we are inserting this expression on ALL predecessor edges of a BB,
     insert it at the start of the BB, and reset the insert bits on the other
     edges so we don't try to insert it on the other edges.  */
  bb = e->dest;
  for (tmp = e->dest->pred; tmp ; tmp = tmp->pred_next)
    {
      int index = EDGE_INDEX (edge_list, tmp->src, tmp->dest);
      if (index == EDGE_INDEX_NO_EDGE)
	abort ();
      if (! TEST_BIT (pre_insert_map[index], expr->index))
	break;
    }

  /* If tmp is NULL, we found an insertion on every edge, blank the
     insertion vector for these edges, and insert at the start of the BB.  */
  if (!tmp && bb != EXIT_BLOCK_PTR)
    {
      for (tmp = e->dest->pred; tmp ; tmp = tmp->pred_next)
	{
	  int index = EDGE_INDEX (edge_list, tmp->src, tmp->dest);
	  RESET_BIT (pre_insert_map[index], expr->index);
	}
      insert_insn_start_bb (insn, bb);
      return 0;
    }
  
  /* We can't insert on this edge, so we'll insert at the head of the
     successors block.  See Morgan, sec 10.5.  */
  if ((e->flags & EDGE_ABNORMAL) == EDGE_ABNORMAL)
    {
      insert_insn_start_bb (insn, bb);
      return 0;
    }

  insert_insn_on_edge (insn, e);
  
  if (gcse_file)
    {
      fprintf (gcse_file, "STORE_MOTION  insert insn on edge (%d, %d):\n",
	       e->src->index, e->dest->index);
      print_inline_rtx (gcse_file, insn, 6);
      fprintf (gcse_file, "\n");
    }
  
  return 1;
}

/* This routine will replace a store with a SET to a specified register.  */

static void
replace_store_insn (reg, del, bb)
     rtx reg, del;
     basic_block bb;
{
  rtx insn;
  
  insn = gen_move_insn (reg, SET_SRC (PATTERN (del)));
  insn = emit_insn_after (insn, del);
  
  if (gcse_file)
    {
      fprintf (gcse_file, 
	       "STORE_MOTION  delete insn in BB %d:\n      ", bb->index);
      print_inline_rtx (gcse_file, del, 6);
      fprintf (gcse_file, "\nSTORE MOTION  replaced with insn:\n      ");
      print_inline_rtx (gcse_file, insn, 6);
      fprintf (gcse_file, "\n");
    }
  
  delete_insn (del);
}


/* Delete a store, but copy the value that would have been stored into
   the reaching_reg for later storing.  */

static void
delete_store (expr, bb)
     struct ls_expr * expr;
     basic_block bb;
{
  rtx reg, i, del;

  if (expr->reaching_reg == NULL_RTX)
    expr->reaching_reg = gen_reg_rtx (GET_MODE (expr->pattern));
  

  /* If there is more than 1 store, the earlier ones will be dead, 
     but it doesn't hurt to replace them here.  */  
  reg = expr->reaching_reg;
  
  for (i = AVAIL_STORE_LIST (expr); i; i = XEXP (i, 1))
    {
      del = XEXP (i, 0);
      if (BLOCK_FOR_INSN (del) == bb)
	{
	  /* We know there is only one since we deleted redundant 
	     ones during the available computation.  */
	  replace_store_insn (reg, del, bb);
	  break;
	}
    }
}

/* Free memory used by store motion.  */

static void 
free_store_memory ()
{
  free_ldst_mems ();
  
  if (ae_gen)
    sbitmap_vector_free (ae_gen);
  if (ae_kill)
    sbitmap_vector_free (ae_kill);
  if (transp)
    sbitmap_vector_free (transp);
  if (st_antloc)
    sbitmap_vector_free (st_antloc);
  if (pre_insert_map)
    sbitmap_vector_free (pre_insert_map);
  if (pre_delete_map)
    sbitmap_vector_free (pre_delete_map);
  if (reg_set_in_block)
    sbitmap_vector_free (reg_set_in_block);
  
  ae_gen = ae_kill = transp = st_antloc = NULL;
  pre_insert_map = pre_delete_map = reg_set_in_block = NULL;
}

/* Perform store motion. Much like gcse, except we move expressions the
   other way by looking at the flowgraph in reverse.  */

static void
store_motion ()
{
  int x;
  struct ls_expr * ptr;
  int update_flow = 0;

  if (gcse_file)
    {
      fprintf (gcse_file, "before store motion\n");
      print_rtl (gcse_file, get_insns ());
    }


  init_alias_analysis ();

  /* Find all the stores that are live to the end of their block.  */
  num_stores = compute_store_table ();
  if (num_stores == 0)
    {
      sbitmap_vector_free (reg_set_in_block);
      end_alias_analysis ();
      return;
    }

  /* Now compute whats actually available to move.  */
  add_noreturn_fake_exit_edges ();
  build_store_vectors ();

  edge_list = pre_edge_rev_lcm (gcse_file, num_stores, transp, ae_gen, 
				st_antloc, ae_kill, &pre_insert_map, 
				&pre_delete_map);

  /* Now we want to insert the new stores which are going to be needed.  */
  for (ptr = first_ls_expr (); ptr != NULL; ptr = next_ls_expr (ptr))
    {
      for (x = 0; x < n_basic_blocks; x++)
	if (TEST_BIT (pre_delete_map[x], ptr->index))
	  delete_store (ptr, BASIC_BLOCK (x));

      for (x = 0; x < NUM_EDGES (edge_list); x++)
	if (TEST_BIT (pre_insert_map[x], ptr->index))
	  update_flow |= insert_store (ptr, INDEX_EDGE (edge_list, x));
    }

  if (update_flow)
    commit_edge_insertions ();

  free_store_memory ();
  free_edge_list (edge_list);
  remove_fake_edges ();
  end_alias_analysis ();
}
