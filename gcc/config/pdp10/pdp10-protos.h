/* Prototypes for exported functions defined in pdp10.c.
   Copyright (C) 2001, 2002 Free Software Foundation, Inc.
   Contributed by Lars Brinkhoff (lars@nocrew.org), funded by XKL, LLC.
   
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

#ifndef GCC_PDP10_PROTOS_H
#define GCC_PDP10_PROTOS_H

#ifndef HOST_WIDE_INT
#include "hwint.h"
#endif

#ifndef HAVE_MACHINE_MODES
#include "machmode.h"
#endif

#ifdef RTX_CODE
#define Rcode enum rtx_code
#else
#define Rcode int
#endif

#ifdef GCC_OPTABS_H
#define Optab optab
#define Optab_methods enum optab_methods
#else
#define Optab void *
#define Optab_methods int
#endif

/* Physical target words are independent of HOST_WIDE_INT size.
   Keep the RTL representation behind the backend interface.  */
typedef unsigned long long pdp10_word36;
#define PDP10_WORD36_MASK ((((pdp10_word36) 1) << 36) - 1)

/* Narrow exact-width integer operands before comparison and shifts.  */
extern int pdp10_exact_integer_operand_p PARAMS ((tree, int *, int *));
extern rtx pdp10_extend_exact_integer_operand PARAMS ((rtx, int, int));

extern rtx pdp10_gen_word36_constant PARAMS ((pdp10_word36));
extern rtx pdp10_plus_constant_word36 PARAMS ((rtx, pdp10_word36));
extern int pdp10_decompose_symbolic_word36 PARAMS ((rtx, rtx *,
                                                   pdp10_word36 *));

int		pdp10_pointer_alignment PARAMS ((rtx x));
int		pdp10_pointer_offset PARAMS ((rtx x));
int		pdp10_scalar_mem_p PARAMS ((rtx op));
int		pdp10_scalar_qi_word_slot_p PARAMS ((rtx op));
extern int	pdp10_halfword_constant PARAMS ((rtx, int));
int		pdp10_qi_mem_expr_bitpos PARAMS ((rtx mem, int *bitposp));

extern rtx pdp10_reuse_pointer PARAMS ((rtx *, int));
extern int pdp10_reuse_adjusted_native9 PARAMS ((rtx));

/* Run-time Target Specification.  */
extern void	pdp10_override_options PARAMS ((void));

/* Storage Layout.  */
extern rtx	pdp10_align_stack_pointer PARAMS ((rtx x, unsigned align));
extern int	pdp10_data_alignment PARAMS ((int align, tree type));
extern int	pdp10_adjust_field_align PARAMS ((tree field, int align));
extern rtx	pdp10_data_padding PARAMS ((tree decl, rtx x));
extern int	pdp10_constant_alignment PARAMS ((int align, tree exp));
extern int	pdp10_local_alignment PARAMS ((int align, tree type));
extern int	pdp10_local_size PARAMS ((int size, tree type));

/* Register usage.  */
extern void	pdp10_conditional_register_usage PARAMS ((void));

/* Register Classes.  */
extern int pdp10_positive_word_divisor_p PARAMS ((rtx));
extern int	pdp10_const_ok_for_letter_p PARAMS ((HOST_WIDE_INT, int));
extern int	pdp10_const_double_ok_for_letter_p PARAMS ((rtx x, int c));
extern int	pdp10_extra_constraint PARAMS ((rtx x, int c));
extern int	pdp10_blt_address_operand PARAMS ((rtx, enum machine_mode));

/* Stack Layout and Calling Conventions.  */
extern int	pdp10_starting_frame_offset PARAMS ((void));
extern int	pdp10_stack_pointer_offset PARAMS ((void));
extern int	pdp10_first_parm_offset PARAMS ((void));
extern int	pdp10_stack_dynamic_offset PARAMS ((void));
extern rtx	pdp10_return_addr_rtx PARAMS ((rtx));
extern int	pdp10_initial_elimination_offset PARAMS ((int, int));
extern rtx	pdp10_gen_stack_adjust PARAMS ((rtx adjust));
extern void	pdp10_output_func_prologue PARAMS ((FILE *, HOST_WIDE_INT));
extern void	pdp10_output_func_epilogue PARAMS ((FILE *, HOST_WIDE_INT));
extern void	pdp10_function_profiler PARAMS ((FILE *, int));
extern int	pdp10_setup_incoming_varargs PARAMS ((CUMULATIVE_ARGS, int));
extern enum machine_mode
		pdp10_function_value_mode PARAMS ((tree type));

/* Addressing Modes.  */
extern int	pdp10_legitimate_address_p PARAMS ((enum machine_mode mode,
						    rtx x, int strict));
extern rtx	pdp10_legitimize_address PARAMS ((rtx x, rtx oldx,
						  enum machine_mode mode));

/* Describing Relative Costs of Operations.  */
extern int	pdp10_const_int_costs PARAMS ((HOST_WIDE_INT i,
					       Rcode outer_code));
extern int	pdp10_const_double_costs PARAMS ((rtx x, Rcode code,
						  Rcode outer_code));
extern int pdp10_mul_shift_add PARAMS ((rtx, int *, int *));
extern int pdp10_mul_shift_sub PARAMS ((rtx, int *, int *));
extern int	pdp10_pdp6_speed_active PARAMS ((void));
extern int	pdp10_memory_move_cost PARAMS ((enum machine_mode, int));
extern int pdp10_pdp6_word_spill_cost PARAMS ((void));
extern int	pdp10_register_move_cost PARAMS ((enum machine_mode));
extern int	pdp10_speed_cost PARAMS ((rtx x, Rcode outer_code));
extern int pdp10_cse_typed_residual_p PARAMS ((rtx));
extern rtx pdp10_cse_fold_typed_residual PARAMS ((rtx, rtx));
extern int pdp10_cse_expire_pointer PARAMS ((rtx));
extern int pdp10_reload_frame_address PARAMS ((rtx));
extern void pdp10_fold_local_frame_mem PARAMS ((rtx));
extern int	pdp10_combine_pattern_ticks PARAMS ((rtx, int));
extern rtx	pdp10_expand_word_preinc PARAMS ((rtx, rtx));
extern rtx	pdp10_fold_pair_load PARAMS ((rtx *));
extern rtx	pdp10_prepare_wide_mem PARAMS ((rtx));
extern int	pdp10_operand_cost PARAMS ((rtx x, Rcode outer_code));
extern int	pdp10_address_cost PARAMS ((rtx address));

/* Dividing the Output into Sections.  */
extern void	pdp10_encode_section_info PARAMS ((tree decl));

/* Defining the Output Assembler Language.  */
extern const char *
		pdp10_print_insn PARAMS ((FILE *stream, const char *insn));
extern int	bytesize_for_ps PARAMS ((int ps));
extern void	pdp10_asm_declare_object_name PARAMS ((FILE *stream,
						       const char *name,
						       tree decl));
extern void	pdp10_asm_output_labelref PARAMS ((FILE *file,
						   const char *name));
extern void	pdp10_asm_output_symbol_ref PARAMS ((FILE *stream, rtx sym));
extern const char *
		pdp10_asm_output_opcode PARAMS ((FILE *stream,
						 const char *ptr));
extern void	pdp10_print_operand PARAMS ((FILE *stream, rtx x, int code));
extern void	pdp10_print_operand_address PARAMS ((FILE *stream, rtx x,
						     enum machine_mode,
						     int flags));

/* Miscellaneous Parameters.  */
extern void	pdp10_register_target_pragmas PARAMS ((void *pfile));
extern void	pdp10_machine_dependent_reorg PARAMS ((rtx first));
extern void pdp10_elide_extensions PARAMS ((rtx first));

/* Built-in Functions.  */
extern void	pdp10_init_builtins PARAMS ((void));
extern rtx	pdp10_expand_builtin PARAMS ((tree exp, rtx target,
					      rtx subtarget,
					      enum machine_mode mode,
					      int ignore));
extern tree	pdp10_build_va_list_type PARAMS ((void));
extern void	pdp10_expand_builtin_va_start PARAMS ((int stdarg_p,
						       tree valist,
						       rtx nextarg));
extern rtx	pdp10_expand_builtin_va_arg PARAMS ((tree valist, tree type));

/* Optimizations.  */
extern int pdp10_unsigned_range_length PARAMS ((rtx offset, rtx bound,
                                                int lt, int early, int branch));
extern const char *pdp10_output_unsigned_range_bool PARAMS ((rtx *operands,
                                                            int plus, int lt));
extern const char *
		pdp10_output_range_compare PARAMS ((rtx insn, rtx *operands,
						    int trna));

/* Data Movement.  */
extern int	zero_extended_p PARAMS ((rtx x, int bits, rtx insn));
extern int	sign_extended_p PARAMS ((rtx x, int bits, rtx insn));
extern const char *
		pdp10_output_load_unsigned_byte PARAMS ((rtx insn,
							 rtx *operands));
extern const char *
		pdp10_output_load_signed_byte PARAMS ((rtx insn,
						       rtx *operands));
extern const char *
		pdp10_output_store_byte PARAMS ((rtx insn, rtx *operands));
extern const char *
		pdp10_output_movhi PARAMS ((rtx *operands, int sign_extend));
extern int	pdp10_signed_qi_word_load_p PARAMS ((rtx mem));
extern int	pdp10_loadhi_length PARAMS ((rtx mem));
extern const char *pdp10_output_constant_hi_store PARAMS ((rtx *));
extern int pdp10_constant_storehi_length PARAMS ((rtx, rtx));
extern int	pdp10_signed_storehi_length PARAMS ((rtx mem, int store,
						 int low_alignment));
extern const char *
		pdp10_output_halfword_insv PARAMS ((rtx insn, rtx *operands,
						    int pos));
extern const char *
		pdp10_output_halfword_extv PARAMS ((rtx insn, rtx *operands,
						    int pos));
extern int	pdp10_expand_extv PARAMS ((rtx *operands));
extern int	pdp10_expand_extzv PARAMS ((rtx *operands));
extern const char *
		pdp10_output_extv PARAMS ((rtx insn, rtx *operands));
extern const char *
		pdp10_output_extv_sequence PARAMS ((rtx *operands));
extern int pdp10_extv_length PARAMS ((rtx *operands));
extern const char *
		pdp10_output_extzv PARAMS ((rtx insn, rtx *operands));
extern const char *
		pdp10_output_extzv_sequence PARAMS ((rtx *operands));
extern const char *
		pdp10_output_lshiftrt_memory PARAMS ((rtx insn, rtx *operands));
extern int pdp10_extzv_sequence_length PARAMS ((rtx *));
extern int pdp10_ashiftrt_memory_length PARAMS ((rtx));
extern int pdp10_nested_add_length PARAMS ((rtx *, int));
extern const char *pdp10_output_nested_add PARAMS ((rtx *, int));
extern int pdp10_lshiftrt_memory_length PARAMS ((rtx, rtx *));
extern const char *
		pdp10_output_ashiftrt_memory PARAMS ((rtx insn, rtx *operands));
extern const char *
		pdp10_output_extzv_foo PARAMS ((rtx insn, rtx *operands));
extern int pdp10_redundant_insert_mask PARAMS ((rtx, rtx, rtx, rtx));
extern const char *
		pdp10_output_insv PARAMS ((rtx insn, rtx *operands));
extern const char *
		pdp10_output_movsi_cdi_subreg PARAMS ((rtx insn,
						     rtx *operands));
extern const char *
		pdp10_output_movsi_from_cdi_subreg PARAMS ((rtx insn,
							  rtx *operands));
extern const char *
		pdp10_output_movsi PARAMS ((rtx insn, int which_alternative));
extern const char *
		pdp10_output_addsi PARAMS ((rtx insn, rtx *operands,
					     int which_alternative));
extern int	pdp10_packed_word_store_position PARAMS ((rtx mem));
extern int	pdp10_expand_packed_word_store PARAMS ((rtx dest, rtx src));
extern int	pdp10_expand_narrow_subreg_move PARAMS ((rtx dest, rtx src));
extern int	pdp10_packed_parm_byte_position PARAMS ((rtx mem));
extern int	pdp10_packed_parm_byte_signed_p PARAMS ((rtx mem));
extern int	pdp10_expand_packed_parm_byte_load PARAMS ((rtx dst, rtx src));
extern const char *
		pdp10_output_movdi PARAMS ((rtx insn, rtx *operands,
					       int which_alternative, int have_dmove));
extern int pdp10_movdi_length PARAMS ((rtx, rtx *, int, int));
extern const char *pdp10_output_movdf PARAMS ((rtx *, int, int));
extern int	pdp10_expand_dmove PARAMS ((rtx destination, rtx source));
extern int	pdp10_pair_load_low_first PARAMS ((rtx, rtx));
extern int	pdp10_expand_move_4 PARAMS ((rtx destination, rtx source));
extern int	pdp10_expand_movstrsi PARAMS ((rtx *operands));
extern int	pdp10_expand_memmove_words PARAMS ((rtx destination, rtx source, rtx length));
extern int pdp10_expand_soft_dfscale PARAMS ((rtx, rtx, rtx, int));
extern int pdp10_loop_header_copy_p PARAMS ((rtx, rtx, int));
extern void pdp10_reduce_call_live_regs PARAMS ((rtx));
extern int pdp10_aligned_memop_inline_p PARAMS ((rtx, rtx, HOST_WIDE_INT,
                                               unsigned HOST_WIDE_INT));
extern void pdp10_expand_aligned_memop PARAMS ((rtx, rtx, HOST_WIDE_INT,
                                               unsigned HOST_WIDE_INT));
extern int	pdp10_expand_clrstrsi PARAMS ((rtx *operands));
extern int	pdp10_expand_cmpstrsi PARAMS ((rtx *operands));

/* Pointer Arithmetic.  */
extern int	pdp10_bytesize PARAMS ((tree type));
extern int pdp10_static_label_diff_p PARAMS ((tree));
extern rtx pdp10_expand_pointer_diff PARAMS ((tree, rtx, int));
extern int pdp10_const_logical_bit_pointer_p PARAMS ((rtx));
extern int pdp10_exact32_type_p PARAMS ((tree));
extern rtx pdp10_global_word_symbolic_add PARAMS ((rtx, HOST_WIDE_INT));
extern tree pdp10_fold_global_scalar_add PARAMS ((tree, tree, int));
extern tree pdp10_null_member_ref_offset PARAMS ((tree));
extern tree pdp10_null_member_offset PARAMS ((tree));
extern tree pdp10_fold_global_scalar_diff PARAMS ((tree, tree, tree));
extern tree pdp10_fold_global_scalar_compare PARAMS ((tree));
extern rtx pdp10_global_exact32_order PARAMS ((rtx));
extern rtx pdp10_global_void_compare PARAMS ((rtx));
extern void pdp10_gas_file_end PARAMS ((FILE *));
extern rtx pdp10_global_exact_address PARAMS ((tree, int));
extern int pdp10_continuous_record_p PARAMS ((tree));
extern void pdp10_load_global_record_words PARAMS ((rtx, int, unsigned HOST_WIDE_INT,
                                                     unsigned HOST_WIDE_INT,
                                                     int, rtx *));
extern int pdp10_aligned_native_record_p PARAMS ((tree));
extern int pdp10_native_scalar_record_p PARAMS ((tree));
extern int pdp10_narrow_array_record_p PARAMS ((tree));
extern rtx	pdp10_expand_addbp3 PARAMS ((tree type, rtx target, rtx op0,
					     rtx op1));
extern rtx pdp10_expand_addbp_units PARAMS ((int, rtx, rtx, rtx));
extern rtx	pdp10_expand_addbp_elements PARAMS ((tree type, rtx target, rtx op0,
					     rtx op1));
extern int pdp10_symbolic_mem_overlap PARAMS ((rtx, int, rtx, int));
extern rtx pdp10_first_byte_word_address PARAMS ((rtx));
extern int	pdp10_const_word36_byte_pointer_p PARAMS ((rtx x));

/* Unconditional Jumps.  */
extern int	pdp10_output_call_as_jrst_p PARAMS ((rtx insn));

/* Conditional Jumps.  */
extern int	pdp10_generate_cbranchdi PARAMS ((Rcode, rtx op0, rtx op1));
extern const char *
		pdp10_output_jrst (rtx label);
extern rtx	pdp10_flip_sign_bit PARAMS ((rtx x));
#define pdp10_remove_unnecessary_label(INSN, LABEL)			\
do {									\
  /* A register RTX must never be treated as a label.  */		\
  if (GET_CODE (LABEL) != CODE_LABEL)				\
    abort ();								\
  /* Also see maybe_remove_label_and_following_code.  */		\
  if (get_attr_length (INSN) == 1 && --LABEL_NUSES (LABEL) == 0		\
      && !(LABEL_PRESERVE_P (LABEL) || LABEL_NAME (LABEL)))		\
    INSN_DELETED_P (LABEL) = 1;						\
} while (0)
extern const char *
		pdp10_output_test_and_skip PARAMS ((rtx insn, rtx *operands));
extern const char *
		pdp10_output_cbranch PARAMS ((rtx insn, rtx *operands,
					    int alternative, int float_p));

/* Function Prologue and Epilogue.  */
extern void	pdp10_expand_prologue PARAMS ((void));
extern void	pdp10_expand_epilogue PARAMS ((int));
extern const char *
		pdp10_output_return PARAMS ((void));

/* Random stuff.  */
#ifdef RTX_CODE
extern void	pdp10_output_byte PARAMS ((FILE *stream, rtx exp,
					   int byte_size));
extern void	pdp10_asm_output_skip PARAMS ((FILE *stream, int nbytes));
extern void pdp10_output_zero_elements PARAMS ((FILE *, HOST_WIDE_INT, int));
extern rtx	pdp10_compare_op0, pdp10_compare_op1;
#endif

extern int	pdp10_byte_count;

extern void	macro_file_start PARAMS ((FILE *));
extern void	macro_file_end PARAMS ((FILE *));
extern void	output_ascii_pseudo_op PARAMS ((FILE *stream, unsigned char *p,
						int len));
extern void	asm_output_ascii PARAMS ((FILE *stream, const char *ptr,
					  int len));
extern void	pdp10_gas_output_ascii PARAMS ((FILE *stream,
					      const char *ptr,
					      int len));
extern void	macro_section_end PARAMS ((FILE *stream));
extern void	macro_output_ascii PARAMS ((FILE *stream, const char *ptr,
					    int len));
extern int	pdp10_align_with_pad PARAMS ((int pad));
extern void	macro_globalize_label PARAMS ((FILE *stream,
					       const char *name));
extern void	macro_output_def PARAMS ((FILE *stream, const char *label,
					  const char *value));
extern void	pdp10_extern_symbol PARAMS ((const char *name, int flags));
extern void	pdp10_rodata_section PARAMS ((void));
extern rtx	pdp10_expand_binop PARAMS ((enum machine_mode mode,
					    Optab optab, rtx op0, rtx op1,
					    rtx target, int unsignedp,
					    Optab_methods methods, tree exp));
extern rtx	pdp10_native_ref_address PARAMS ((tree object));
extern rtx pdp10_native_record_lvalue_address PARAMS ((tree));
extern int	pdp10_known_byte_origin PARAMS ((rtx));
extern int	pdp10_expand_known_narrow_store PARAMS ((rtx, rtx));
extern int	pdp10_low9_frame_word PARAMS ((rtx));
extern rtx	pdp10_expand_ADDR_EXP PARAMS ((tree exp, tree type, rtx target,
					       int ignore, int mod));
extern rtx	pdp10_convert_pointer PARAMS ((tree exp, rtx op0, rtx target,
					       int modifier, int sp, int nn));
extern rtx	pdp10_convert_ptr PARAMS ((tree exp, rtx op0, rtx target,
					   int from, int to, int not_null));
extern rtx	pdp10_simplify_unspec PARAMS ((rtx x, rtx insn));
extern rtx	pdp10_negate_wide_constant PARAMS ((rtx x));
extern rtx pdp10_wide_coefficient_sum PARAMS ((rtx *, rtx *, int *));
extern void	pdp10_md_array_offset PARAMS ((tree exp, tree index,
					       tree unit_size, tree *offset,
					       tree *bit_offset));
extern void	pdp10_compare_and_jump PARAMS ((tree exp, rtx op0, rtx op1,
						Rcode code, int unsignedp,
						enum machine_mode mode,
						rtx size,
						rtx if_false_label,
						rtx if_true_label));

extern int	pdp10_opcode_indentation;
extern int	pdp10_register_args;
extern int	pdp10_string_literal_byte_size;
extern int	pdp10_bits_per_unit;

extern int	pdp10_giw;
extern tree	char6_signed_type_node;
extern tree	char6_unsigned_type_node;
extern tree	char7_signed_type_node;
extern tree	char7_unsigned_type_node;
extern tree	char8_signed_type_node;
extern tree	char8_unsigned_type_node;
extern tree	char9_signed_type_node;
extern tree	char9_unsigned_type_node;
#define pdp10_char7_unsigned_type_node \
  ((void) pdp10_build_machine_types (), char7_unsigned_type_node)

extern void     pdp10_build_machine_types PARAMS ((void));
extern tree     pdp10_char6_type_decl PARAMS ((void));
extern void     pdp10_asm_output_align PARAMS ((FILE *, int));

#endif /* GCC_PDP10_PROTOS_H */
