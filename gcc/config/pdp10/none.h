/* Freestanding DAIMOS/PDP-10 driver specifications.  */
#ifndef __PDP10_NONE_H__
#define __PDP10_NONE_H__

#undef PDP10_BARE_LIBGCC_CONVERSIONS
#define PDP10_BARE_LIBGCC_CONVERSIONS 1

/* DAS defaults to final DXR output.  Compiler assembly must instead produce
   relocatable DOBJ members for DARC/DLINK.  */
#undef ASM_SPEC
#define ASM_SPEC "-c"

/* Emit the selected integer representation as assembler metadata even
   for -S output, which p10run and other tools assemble separately. */
#undef ASM_FILE_START
#define ASM_FILE_START(STREAM) \
  do { \
    pdp10_build_machine_types (); \
    fprintf ((STREAM), "\t.abi %s\n", TARGET_71BIT ? "native71" : "raw72"); \
  } while (0)

/* Check the requested ABI even if no compiler helper is extracted. */
#undef LINK_SPEC
#define LINK_SPEC "%{mlong-long-72bit:--integer-abi=72} %{!mlong-long-72bit:--integer-abi=71}"

/* DAS parses ordinary source and inline assembly identically.  Unlike
   GNU as, it has no APP preprocessing mode to enable or disable.  */
#undef ASM_APP_ON
#define ASM_APP_ON ""
#undef ASM_APP_OFF
#define ASM_APP_OFF ""

/* The bare target uses the DOBJ/DARC linker from pdp10-tools.  Do not route
   links through collect2/host ld: those tools do not understand PDP-10 DOBJ
   objects.  dlink also has no -L/-l search syntax, so have the GCC driver
   locate libgcc.a itself and pass the full archive pathname.  */
#undef LINKER_NAME
#define LINKER_NAME "dlink"

#define LINK_LIBGCC_SPECIAL 1

/* Prefer the installed or explicitly selected assembler to the absolute
   configure-time bootstrap path.  The latter is a build-only fallback. */
#define PDP10_RELOCATABLE_TOOL_LOOKUP 1

/* A missing architecture or integer-ABI archive is a link error,
   not a reason to select a different static implementation. */
#define PDP10_STRICT_LIBGCC_MULTILIB 1

#undef STARTFILE_SPEC
#define STARTFILE_SPEC ""

#undef ENDFILE_SPEC
#define ENDFILE_SPEC ""

#undef LIB_SPEC
#define LIB_SPEC ""

#undef LINK_GCC_C_SEQUENCE_SPEC
#define LINK_GCC_C_SEQUENCE_SPEC "%G"

#endif /* __PDP10_NONE_H__ */
