# Todo

This is the single todo list for this PDP-10 GCC fork. It consolidates the
project todo list and PDP-10-specific unfinished work described in source
and documentation.

Generic GCC 3.2 comments for unrelated targets are not repeated here. They are
upstream historical maintenance notes rather than work specific to this fork.

## Current processor integration boundary (2026-12-04 v59)

Physical machines are unavailable. All processor and toolchain acceptance
uses historical documentation, emulator/model execution and independent
software oracles. Physical-hardware tests, measurements and calibration
are excluded from the project acceptance criteria for every CPU. Nominal
model prices are not measured hardware timings.

PDP-6 supported bare-target integration is functionally closed (v48-v50).
The following seven tasks are required before KA10:

- [x] Task A: Verify signed DIV/MOD memory-divisor cost selection;
  explicit register-divisor estimate, equivalent prices and focused tests
  complete (v55).
- [x] Task B: Revalidate the source-bound audit after the native DAS commit;
  current host build, exact retained objects and V8 review pass (v56).
- [x] Task C: Review exceptional RTL cost fallbacks within supported shapes;
  scalar QI memory extension pricing and bounded family checks complete (v57).
- [x] Task D: Benchmark shared libc routines against scalar alternatives;
  four memory members save 29 words, ten routines benchmarked (v58).
- [x] Task E: Validate BLT crossovers; distinct runtime and compile-time
  thresholds selected and qualified (v59).
- [ ] Task F: Implement and qualify optional native `-mpdp6-float` support,
  retaining portable D-format as the default.
- [ ] Task G: Complete source-based coverage of supported compiler-generated
  instruction forms, operand/address classes and runtime/assembler output,
  including the native floating mode. Use finite reviewed inventories,
  model checks and targeted execution tests. Formal verification and
  exhaustive enumeration of operand values are excluded.

Complete the final coverage ledger after native floating support so that
new forms are included. Reuse existing timing and runtime evidence;
require explicit classification of disabled and unsupported forms.
Task status: pdp10-doc/TOOLCHAIN/GCC-PDP6-PRE-KA10-TASKS-20261204-V55.MD.
Coverage: pdp10-doc/TOOLCHAIN/GCC-PDP6-SOURCE-COVERAGE-20261204-V54.MD.
No new full PDP-6-only sweep; defer the full cross-processor GCC/KCC
regression until processor integration is complete.

## Optimizer and code-size work

- [x] Correct optimized KS10 signed 9-bit and 18-bit byte pointer
  loads (`0245` at O1; `0344` at O2/Os). Distinguish actual scalar
  slots from pointers *to* bytes, and decode POINT 18 half selector
  before choosing HL/HR. Full 36-profile pointer test and dedicated
  v27 regression both pass 36/36 in independent strict checkpoints;
  ten adjacent regression sources pass 392/392 (464/464 total).
  See `docs/P10-KS10-SIGNED-BYTEPTR-LOAD-20261124-v27.md`.

- [x] Fix the nonterminating packed BLKmode byte-copy loop by binding
  count decrement and backward branch into one RTL/SOJN operation.
  At v23, the 27 old GCC packed-byvalue timeouts became 44
  independent packed-argument runtime failures. Those subsequent
  field extraction failures were fixed in v26. Dedicated v23
  termination regression: 36/36 GCC PASS.
  See `docs/P10-PACKED-BYTE-COPY-COUNTED-LOOP-20261124-v23.md`.

- [x] Repair packed 9-bit field extraction from by-value aggregate
  parameters before CSE. The original `gnu-packed-byvalue.c` now
  passes 44/44 GCC target profiles, with 36/36 PASS in the new v26
  signed/unsigned field regression. Direct formal-parameter MEMs
  are expanded to distinct ZERO_EXTRACT/SIGN_EXTRACT operations;
  late combined ADD/MOVE sources retain exact width and sign.
  See `docs/P10-PACKED-BYVALUE-FIELD-EXTRACTION-20261124-v26.md`.

- [x] Remove the invalid out-of-line AOJA literal branch from doubleword
  negation patterns. Use direct SKIPN/ADDI correction of the high word,
  including 71-bit sign-copy semantics; no extra runtime helper or
  scratch register. The formerly timed-out wide-int `950612-1.c`
  source passes staged O2 PDP-6/KA10/KI10/KS10 checks and all 36
  registered GCC profiles. Final cross-regression: 284/284 GCC/KCC
  PASS. See
  `docs/P10-DIMODE-NEGATION-CONTROLFLOW-20261124-v22.md`.

- [ ] Audit other literal-pool control-flow constructs in PDP-10
  arithmetic patterns, particularly `JCRY0 [AOJA ...]`, with focused
  zero/carry branch oracles before modifying them.

- [x] Correct the executable nested-function trampoline stack address.
  Avoid rounding PDP-10 word addresses as four nine-bit storage
  units, while preserving a compact word-aligned BLT template copy.
  The original 33 timeout cells now pass in the full 44-cell GCC
  trampoline test. See
  `docs/P10-TRAMPOLINE-STACK-ALIGNMENT-20261124-v21.md`.

- [x] Resolve the previously separate GCC wide-integer
  (`950612-1.c`) and packed aggregate by-value
  (`gnu-packed-byvalue.c`) timeout clusters. Wide-integer v22
  removed 36 timeouts, v23 repaired 27 packed byte-copy timeouts,
  and v26 repaired the remaining 44 packed parameter runtime
  failures without weakening the original tests. Independent full
  compiler-matrix acceptance remains separate.

- [x] Fix speculation of an opaque, untyped reverse-IBP search into
  the native short16 pointer branch. Lower S=1 pointer adjustments
  through typed visible RTL, preserving pointer selector bits and
  normalizing multiples of 36 bits without loops. All 16 prior
  `runtime-byte-pointer-diff.c` simulator timeouts are gone; the source
  then had 33/36 GCC PASS; the three remaining KS10 optimized load
  bugs were subsequently repaired in v27.
  Dedicated v20 regression: 36/36 PASS. Earlier regressions: 216/216
  PASS. See `docs/P10-LOGICAL-BITPOINTER-SPECULATION-20261124-v20.md`.

- [x] Correct indexed local byte-pointer construction in GCC's
  `*addsi3` emitter. A register-indexed full POINT constant must
  retain P/S: generate MOVEI of the word address followed by HRLI
  of its selector, accurately reporting the two-word sequence.
  New 36-profile v19 C89 test passes. The old broad O1 test now
  reaches later bugs (8 timeouts and 1 KS10 run failure), not a full
  pass. See `docs/P10-INDEXED-CONSTANT-BYTEPOINTER-20261124-v19.md`.

- [x] Correct GCC short16 dynamic pointer scaling, constant POINT 16
  address construction, optimized 16-bit signed loads and KS10 native
  ADJBP result-register aliasing. The permanent PDP-10 testkit v18
  regression passes 36/36 GCC cells, with the larger byte-pointer test
  now passing all 9 O0 cells. Preserve the 11 optimized assertion
  failures and 16 timeout cells as separate open work. See
  `docs/P10-SHORT16-BYTEPTR-SCALING-20261124-v18.md`.

- [x] Repair unsigned 36-bit `SImode` division/remainder on all PDP-10
  CPU profiles. Split numerator bit 35 into the high DIV accumulator
  before the 70-bit divide; correct general-case branch displacements.
  The 108 existing failing GCC reducer profiles now PASS, and a new
  36-profile constant-divisor regression also PASSes. No new runtime
  register or library helper is required. See
  `docs/P10-UNSIGNED-SI-DIVMOD-20261124-v17.md`.

- [x] Resolve the original 679-outcome correctness cohort in gccerrors.md:
  eight remaining B11 stdio cases, 627 shared strict C99 matrix cases
  and 44 separate-TU failures. All original outcomes recovered by
  successive focused installed replays, including the independent DAS
  repair. No full testkit sweep or simultaneous final 679-cell replay.
  Keep immutable upstream observations separate from native-width
  adaptations. See the 2026-12-01 v10 ledger entry and pdp10-doc.

- [x] Reconcile the dated 2026-12-01 C99 and GCC failure manifests:
  1317 distinct matrix keys, 1273 prior installed acceptances matched
  by current source hash, 44 remaining array-address failures repaired
  and verified. See gccerrors.md v11 and the reconciliation manifest.
- [x] Verify mixed GCC/KCC C99 UCN, long ASCII and external inline
  linkage: 352 mixed profiles and 176 exact negative link controls.
  All 86 shared C99 v9 sources have historical GCC pass evidence.
- [x] Restore host-only DOBJ2/P10X1 linking in the integrated DAIMOS
  host tools; retain local DXR and existing DOBJ1/DOBJ3/XIP behavior.
- [x] Complete existing extended-suite acceptance, repair caller-save
  word offsets, clean-build and install GCC; freeze compiler, tools,
  libraries and matrix inputs. All 27 suites pass staged and installed.
- [ ] Run a fresh full GCC matrix sweep after all processor integration
  stages are complete; select and freeze the then-current matrix. The
  historical 92,611-cell, 44-profile selection is not a new stage gate.
  Full-matrix admission and inventory/ownership audits already pass.
  General raw Unicode input, huge model, broader extended runtime,
  hosted-library expansion and optimization remain deferred.

- [x] Repair and verify native PDP-6 GCC 36-bit signed/unsigned
  SF and D-format conversions. Canonical normalized 27-bit SF,
  nearest/ties-even and full-range signed minimum are correct;
  `__fixunssfsi` and full 36-bit `__floatunsidf` are real separate
  target libgcc1 members. The PDP-6 unsigned SI-to-DF backend
  no longer loses precision through SF. Twenty native GCC O0/O1/
  O2/Os guests PASS five source-pinned conversion oracles. The
  installed libgcc and cc1 checksums and raw before/after evidence
  are in `docs/P10-FP36-NATIVE-CONVERSION-20261120-v1.md`.

- [x] Implement real GNU 71-bit SF/DF conversion runtime helpers for
  the PDP-6 compiler ABI: `__fixunssfdi`, `__fixsfdi`, `__fixunsdfdi`,
  `__fixdfdi`, `__floatdidf` and direct, nearest/even `__floatdisf`.
  All six PDP-6 KCC/GCC native profiles now PASS the **unchanged**
  `conversion.c` historical source, including its GNU 71-bit cases.
  A C89 raw 36+35-bit libgcc ABI test also PASSes all four GCC
  optimization profiles, including a 2^69 halfway/sticky rounding
  discriminator. The old library is retained and the rebuilt
  library contains only six changed/additional conversion members.
  See `docs/P10-71BIT-CONVERSION-20261121-v1.md`.

- [ ] Extend the verified 71-bit conversion ABI to later PDP-10 CPU
  profiles only after their actual floating-point representations
  and instruction behavior have been independently validated. Native
  PDP-6 success must not be treated as a full CPU-matrix PASS.

- [x] Correct GCC 3.2 builtin folding of PDP-10 packed 9-bit
  `STRING_CST` constants. `c_strlen` now interprets paired host
  bytes as logical target characters; generic `c_getstr` declines
  invalid host-string folds, and literal `memcpy` retains the
  target-aware store callback. Rebuilt installed `cc1`, with
  the original binary preserved. The old compiler had four
  independent PDP-6 string9 guest failures at ID 1, plus the
  three `strcpy` and three token-scanner optimization failures;
  all twelve corresponding fixed GCC PDP-6 cells now PASS.
  See `docs/P10-STRING9-BUILTIN-20261120-v1.md` and the
  source-pinned `pdp10-testkit` test archive.

- [ ] Benchmark the shared PDP-6 `libp10c-v2.a` assembly routines against
  byte-by-byte implementations across CPU and optimization profiles.
  Verify archive extraction with production link scripts and expand
  width/alignment cases. The staged archive and PDP-6 compiler tests pass.

- [ ] Investigate optimizer regressions where `-Os` produces larger code than
  `-O2` or even `-O1`.
  - Build focused regression cases for every confirmed inversion.
  - Identify which GCC passes or PDP-10 cost decisions cause the growth.
  - Fix the underlying target or optimizer issue rather than papering over it
    with per-test exceptions.
  - Keep `-Os` conservative about transformations already known to increase
    PDP-10 code size, including unnecessary save/restore traffic, forced
    memory operands, block reordering, and loop branch-count conversion.
- [ ] Build a benchmark corpus that can be compiled by both GCC for PDP-10 and
  KCC.
- [ ] Compare GCC `-Os` output against KCC output.
  - Acceptance: GCC `-Os` output is smaller than KCC output for each
    benchmark, or each exception is understood and documented.
- [ ] Compare GCC `-O2` output against KCC output.
  - Acceptance: GCC `-O2` output runs faster than KCC output for each
    benchmark, or each exception is understood and documented.
- [ ] Record the exact compiler revisions, flags, assembler, emulated target, model and measurement method used
  for each comparison.

## Cost model

- [ ] Define the instruction-size and runtime-cost metrics used by the PDP-10
  backend.
- [ ] Compare costs reported or implied by KCC, GCC, PDP-10 documentation,
  SIMH, and other PDP-10 emulators.
- [ ] Document disagreements between sources and choose the cost model GCC
  should optimize for.
- [ ] Add or update tests that catch regressions in the chosen cost model.

## PDP-10 backend

- [ ] Post-1.0: implement the full PDP-10 character-classification
  library (<ctype.h>, including isprint and case conversions) with a
  deliberate UTF-9 strategy. Do not publish a 7-bit ASCII-only
  classifier as UTF-9-aware. Define C-locale behavior separately
  from Unicode classification, handle 9-bit code units and EOF
  correctly, and specify decoding of multicode-unit UTF-9 characters
  before adding Unicode character properties. Keep this work out of
  the 1.0 scope; no test-only isprint substitute.
  The separately installed, genuine compiler-owned C-locale `isprint`
  and `isspace` functions now cover the complete nine-bit argument
  domain and EOF; they are not a substitute for the deferred UTF-9
  classification and remaining `<ctype.h>` functions. See
  `docs/P10-C-LOCALE-CTYPE-20261120-v1.md`.
- [x] Install a GCC-native PDP-10 freestanding stdio header and real
  independently linkable memory formatter (libp10stdio-v1.a);
  provide sprintf, vsprintf, snprintf and vsnprintf using GCC's
  own va_list ABI. Build at PDP-6-safe -Os, install only
  supported function declarations, and preserve separate library
  linkage. The hosted KCC sprintf ABI is not reused.
  See docs/P10-STDIO-FREESTANDING-20261120-v1.md.
- [ ] Extend GCC stdio to real FILE streams, fprintf, fopen,
  input scanning and remaining hosted interfaces only with an
  actual OS/device backend, never declarations or dummy stubs.
- [x] Provide separately linkable finite D-format floor and pow
  with errno in libp10math-v1.a. All eight original GCC math cells
  and 44 finite-math regression cells pass. This does not claim a
  full hosted libm or correctly rounded pow. See pdp10-doc/TOOLCHAIN/
  GCC-FINITE-MATH-20261130-V1.MD.
- [x] Add a separately linkable DAIMOS console adapter for GCC
  printf, vprintf, putchar and puts backed by dsys_writechar;
  keep the v2 shared buffer formatter freestanding. Generic
  buffer-formatting regression passes 16 native guest cells in
  pdp10-testkit; the DAIMOS console adapter passes 8 bare-machine
  ABI/fail-stop checks owned by daimos-testkit. The actual DAIMOS
  booted guest acceptance is still unverified (critical root-I/O
  halt before the test application). See
  docs/P10-STDIO-DAIMOS-20261120-v2.md.
- [ ] Accept the real DAIMOS monitor WRITECHAR console test after a
  successful OS boot and guest transcript; ABI recording alone is
  insufficient. FILE streams, fprintf and fopen remain pending.
- [ ] Add correctly rounded floating-point printf conversions to the
  GCC freestanding formatter when required target arithmetic and
  test oracles become available.

- [x] Fix non-extended PDP-10 packed BLKmode inline byte-copy from
  ordinary word addresses: form valid 9-bit byte pointers without
  changing incoming P,S-encoded pointers. Constant symbols and direct
  frame-relative word addresses avoid runtime checks to save code.
  The staged PDP-6 GCC O0 testkit regression fails with the previous
  installed backend and passes with the patched backend. See testkit
  test-gcc-packed-block-bytepointer-v1.sh; operational compiler
  installation and broader profiles remain pending.
- [x] Fix packed 18-bit static/dynamic halfword readback at PDP-6
  O0/O1/O2/Os in staged GCC. Normalizing a packed COMPONENT_REF to its
  containing 36-bit word preserves its selector; explicitly restoring
  physical word alignment prevents GCC's optimized byte-fragment
  decomposition from using incorrect C-unit displacements. The exact
  original upstream execute/20010518-2.c and independent halfword
  regression now pass all four native PDP-6 profiles. The earlier O2/Os
  failures disappeared without changing any original assertion.
- [ ] Install the verified staged GCC backend and check additional CPUs
  and wider regressions before closing the overall packed-field work.
  KCC's separate packed-aggregate failure is not resolved by this fix.

- [ ] Implement and qualify optional native `-mpdp6-float` support before KA10
  using the Type 166 representation, documented rounding, ABI isolation and
  targeted emulator oracles. Keep the qualified portable D-format
  default unchanged until native support is independently accepted.
- [ ] Implement working KA10/PDP-10 floating-point code generation for
  `-mka10-float`.
- [ ] Add enough floating-point runtime coverage to implement correct
  double-to-single rounding for positive and negative fraction edge cases.
- [ ] Revisit the generic libgcc floating conversions currently excluded from
  the freestanding PDP-10 runtime and provide target implementations where
  they are still required.
- [ ] Implement or deliberately retire PDP-10 string-instruction support.
- [ ] Implement multi-section function support for the huge code model.
- [ ] Review the disabled label-value call peephole. Enable folding to `PUSHJ`
  only with explicit applicability guards and targeted equivalence tests.
- [ ] Add an extended-addressing implementation for switch table labels and
  entries instead of relying on the current unextended-addressing form.
- [ ] Decide whether the freestanding target needs exception-unwind support
  and, if so, add the required libgcc unwinder objects.

## Wide integer modes and ABI

- [ ] Keep explicit regression coverage for the 71-bit and raw 72-bit
  `long long` modes, especially at ABI boundaries.
- [ ] Verify that DAIMOS and libgcc continue to use the normalized 71-bit ABI
  and that mixed 71-bit/72-bit calls require explicit adapters.
- [ ] Keep public headers using `int71_t`/`uint71_t` and
  `raw72_t`/`uraw72_t` where the representation matters.

## Target variants

- [x] Add orthogonal ITS target selection for KA10, KL10, and KS10.
- [x] Define `__PDP10_ITS__` and `TARGET_ITS` for ITS-targeted source.
- [x] Provide direct raw-pair `CIRC` access through `<pdp10-its.h>` without
  introducing a GCC builtin.
- [x] Add focused GCC target regression coverage for ITS `CIRC`.

- [x] Validate PDP-6 BLT speed and crossover thresholds with AAP modeled
  intervals and independent semantic controls (Task E v59). Extend the raw-byte regressions to later
  processors and additional pointer alignments and overlap conditions.
