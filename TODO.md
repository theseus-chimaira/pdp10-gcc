# Todo

This is the single todo list for this PDP-10 GCC fork. It consolidates the
project todo list and PDP-10-specific unfinished work described in source
and documentation.

Generic GCC 3.2 comments for unrelated targets are not repeated here. They are
upstream historical maintenance notes rather than work specific to this fork.

## Current processor integration boundary (2026-12-04 v120)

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
- [x] Task F: Implement and qualify native Type 166 floating point selected
  by `-march=pdp6` (existing alias `-march=166`). No separate floating
  option. The default/base architecture retains portable D-format.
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

### Task F: source review and implementation plan (2026-12-04 v60)

Planning baseline: GCC 1966cc54, with Tasks A-E closed. This section
supersedes the optional-mode/default wording in the historical v53
native-floating feasibility study and v55 A-G status document. No
compiler or runtime implementation has been changed by this review.

Architecture contract: explicit `-march=pdp6` and `-march=166` select
the same native instruction set and floating representation. `-mcpu`
must select the same architecture where used as its shorthand; `-mtune`
must not change the representation, macros, or archives. Preserve the
default/base D-format and all other CPU profiles. No independent
`-mpdp6-float` mode; retire the warning-only placeholder rather than
turning it into a second selector. Decide and test diagnostics for
obsolete/incompatible options (including `-mgfloat`); do not silently
select a conflicting representation. `-mlong-long-72bit` remains an
independent integer ABI, not a floating-point option.

#### Source findings

| Source | Current implementation / affected surface |
| --- | --- |
| `gcc/config/pdp10/pdp10.c`, `pdp10.h` | `cpu_alias` maps `pdp6` to `166`; `pdp10_override_options` resolves CPU; `TARGET_166_NATIVE` distinguishes explicit native from base even though both use CPU_166. `OPT_PDP6_FLOAT` only warns; `TARGET_ANY_FLOAT` is zero. `CPP_CPU_ARCH_SPEC` spells `166` but not `pdp6`; driver and cc1 must agree, including conflicting `-mcpu`/`-march` and normalized aliases. |
| `gcc/real.c`, `real.h`, `config/float-pdp10.h` (under gcc) | Static PDP10 format family; `pdp10toe`, `etopdp10`, `topdp10`, `pdp10negate`, `asctoe53`, `asctoeg`, `emdnorm`, mode-significand selection and `earith_mode` assume existing D-format encoding/62-bit DF precision or KI10 division behavior. Public `float.h` reports D-format limits. Native precision, exponent and rounding need an independently established contract before edits. |
| `pdp10.c` constant handling | `pdp10_const_double_ok_for_letter_p`, operand printing, immediate recognition, and `pdp10_expand_move_2`/`_4` consume packed `REAL_VALUE_TO_TARGET_DOUBLE` output. SF operand emission also extracts the high word of that conversion. Audit every caller, literal, initializer, and split; SF must not accidentally acquire native DF semantics. |
| `pdp10.md` | `movdf` uses a pre-KI10 pair transfer; SF arithmetic already selects FADR/FSBR/FMPR/FDVR. DF add/sub/mul/div/neg hardware patterns require KI10 or later; pre-KI10 arithmetic uses helpers. `cmpdf` calls `__cmpdf2` except the zero case. `extendsfdf2` copies the D-format sign and `truncdfsf2` drops the low word (rounding already deferred). QI/HI-to-DF and SI/DI conversion expanders also embed representation assumptions. Review compare/skip/branch, signed zero, abs/neg, constant constraints and generic optabs. |
| `libgcc1.s`, `pdp10-softdf*.c`, `pdp10-raw72-{fixdf,floatdf}-v37.s`, `t-none` | Existing D-format add/sub/mul/div/neg, comparison and integer conversions are representation-specific; raw72 has distinct DI conversions. The current build forces `-march=base` for libgcc2 and has only default/raw72 multilibs. Do not feed native pairs to D-format helpers. |
| `none.h`, `gcc/gcc.c:find_file`, `build.sh` | Assembly emits only integer `.abi`; links pass only `--integer-abi`; missing raw72 libgcc is diagnosed but no floating variant exists. Installation builds common KCC-owned libc plus GCC-specific stdio/math and raw72 variants. Driver lookup and builds must be architecture-aware. |
| `../das/das.c`, `../daimos-tools/{dobj.c,dobj.h,dlink.c,p10run.c,pdp10-objdump.c}` | Current `.abi`, DOBJ header and linker compatibility checks encode only integer ABI. p10run selects raw72 archives and passes integer ABI separately. Floating incompatibility needs end-to-end metadata and archive selection, not just cc1 changes. Audit DARC and other DOBJ readers/writers/transformers. |
| `../kcc/runtime/libc` and GCC `freestanding/` | Shared `p10math-df-v1.h`, floor/pow and stdio float formatting assume D-format; review all floating varargs and public interfaces. KCC `ccout.c` simdfop/outdmovn and its float.h remain D-format. Keep representation-independent members shared where verified; preserve KCC compatibility, do not implement a KCC native mode as part of F. |
| `../pdp6/emu/apr.c`, `../sims/PDP10/kx10_cpu.c` | AAP `IR_FP_REM`/`SAC2` selects the additional AC; prior v53 review identifies SIMH PDP6-specific MQ handling. These do not alone prove a complete native double arithmetic sequence. |
| `pdp10.c:pdp10_pdp6_softdf_ticks_v42`, `pdp6-prices-v43.h` | Existing DF timing is based on sampled D-format helper costs. Native arithmetic, literals, pair transfers and helper calls must be repriced according to actual sequences, preserving existing SF and base costs. |

#### Representation decision (v70; supersedes format-split assumptions below)

Select the existing canonical packed 62-bit D-compatible stored double
for the PDP-6 architecture, not raw Type 166 MQ. Native selection means
native arithmetic lowering/runtime, not a gratuitously different data
format. Two 36-bit words, copied sign, excess-128 positive exponent and
71-bit two's-complement negative encoding remain unchanged. The new
54/62-bit full signed MUL/DIV prototypes have identical resident sizes;
54-bit precision saves no RAM and cannot justify breaking existing
constants, varargs, libc, KCC or mixed translation-unit compatibility.
The 62-bit prototypes preserve canonical D-format results and rounding
and use native MUL, DIV and combined shifts. F2 must verify the ABI
contract and driver selection before exposing it, including scalar SF
rounding, explicit -march aliases and conflicting options. Keep the
base/default portable implementation. Do not invent a separate floating
ABI identity or change DOBJ/DARC layout unless an actual incompatibility
is demonstrated; F6 still must qualify architecture-aware runtime
selection, both integer ABIs, and mixed-object compatibility. Four
logical architecture/integer-library combinations can share members.
F3/F4/F7 retain audits and fixes but need no second constant encoding,
float.h layout, conversion or libc variant merely for native DF.
F5 must minimize and integrate actual separate helpers, qualify ADD/SUB
and NEG and remaining noncanonical behavior, not ship the feasibility
prototypes unchanged without review. Native long-result instructions
remain candidates only when independently correct and profitable.

#### Ordered subtasks and acceptance gates

- [x] F0: Inspect current compiler, runtime, ABI and documentation; record
  this architecture contract and split. Source inspection only, no builds.
- [x] F1: Establish Type 166 native format and instruction semantics (v70,
  bounded qualification; representation decision below). Read
  DEC F-67 and historical software; trace AAP/SIMH floating paths and
  test FADL/FSBL/FMPL/FDVL plus required supporting instructions. Derive
  actual AC pair encoding, sign/zero, exponent displacement and endpoints,
  effective precision, normalization, rounding, overflow/underflow and
  flags. Use an independent host exact-arithmetic oracle and focused
  emulator probes. Resolve simulator/assembler defects before lowering.
  Distinguish machine long-result format from the chosen stored C double
  if a conversion is necessary; do not assume 54 or 62 bits in advance.
  - [x] F1a: Initial long-result diagnostic and rounded ADD/SUB repair
    (v61-v63, bounded domain; see progress below).
  - [x] F1b: Resolve SIMH FDVL/FDVRL negative-result normalization,
    divide failure and raw remainder discrepancies. Build a full signed
    quotient/remainder and NRT oracle, including flags and noncanonical
    cases. Validate rounded/unrounded long and scalar controls (v64,
    1872 paired cases, bounded domain; see progress below).
  - [x] F1c: Extend ADD/SUB/MUL/DIV coverage to operand order, all
    exponent endpoints, zero/noncanonical operands, flags, rounded
    variants and supporting instructions. Compare independent model,
    historical descriptions and both emulators; establish exact native
    storage and arithmetic contract before F2.
- [x] F2: Specify native C representation/ABI and implement consistent
  architecture selection across driver, cc1 and CPP. Preserve two-word
  DF storage and existing calling layout if F1 permits; specify alignment,
  argument/return pairs, structures, varargs, float.h and incompatible
  options. Plan legacy placeholder removal and migration of explicit
  166 callers (v73; focused qualification below). No public activation until the required pieces below are
  ready together; use a private staged toolchain throughout development.
- [x] F3: Qualify canonical D-compatible constant encoding/decoding and
  native scalar folding in GCC real arithmetic (v74-v78). Correct shared
  conversion and double-rounding defects; retain unchanged representation
  and unaffected architecture controls. Exact-word, runtime and literal
  return checks complete for the bounded finite domain (result below).
  Runtime conversions belong to F4; exceptional flag equivalence is not
  claimed by the constant folder.
- [x] F4: Qualify native DF movement, negation, absolute value,
  comparisons and SF/DF/integer conversions (QI/HI/SI/DI, signed/unsigned,
  native71/raw72), including correct DF-to-SF rounding (v79-v85).
  Canonical finite PDP6 domain qualified, including pair liveness,
  overlaps, indexed memory and reload. The redundant continuation sign
  bit is ignored when narrowing. Separate pre-existing KI10 hardware
  DF conversion sign discrepancy recorded below for later CPU work.
- [x] F5: Implement add/sub/mul/div with useful Type 166 native long
  instructions and compact supporting sequences. Compare inline and
  separately extractable helper alternatives in complete resident words,
  stack and modeled ticks. Check cancellation, carries/borrows, division,
  normalization, rounding and exceptional domains against F1. Never
  equate a long-result single-operand-pair instruction with a complete
  double-by-double operation without evidence. Keep implementation
  representation-correct, not a wrapper around portable D-format.
  - [x] F5.1: Implement and qualify independently extractable native
    MUL/DIV members (v86-v87, 112/116 words). Both integer ABIs;
    direct exact-word and compiler-generated arithmetic checks, ABI
    and link replay, matched modeled ticks and stack writes complete.
  - [x] F5.2: Optimize ADD/SUB and NEG (v88-v91): shared 132-word
    ADD/SUB, separate 29-word NEG, exact alignment/rounding and
    cancellation qualification. Repair portable normalization sticky
    bit loss, with dedicated ordinary and directed regressions.
  - [x] F5.3: Normalize noncanonical input fractions, qualify mixed
    operations and final arithmetic (v92-v94). Keep the qualified
    limb kernels; raw long results fail canonical DF equivalence.
    Scope: software result bits, not hardware exception flags.
- [x] F6: Implement architecture-aware multilib/install selection (v95-v99).
  Verify D-compatible mixed objects and the existing integer ABI checks;
  do not introduce a floating ABI tag without proven incompatibility.
  Four logical libgcc combinations: portable/native arithmetic x native71/raw72.
  Select by normalized architecture, reject missing/incompatible
  archives, keep tune-only changes ABI-neutral. Test GCC direct link,
  `-S`/DAS, p10run, archive extraction, partial links, old object reading,
  and explicit mismatches. F2-F5 development and F6 may overlap, but
  do not install or expose an incomplete architecture combination.
  - [x] F6.1: Build and install four static multilib combinations,
    canonical driver selection, strict missing-archive diagnostics,
    p10run architecture propagation (v95-v96). No runtime dispatch.
  - [x] F6.2: Complete link/fixture qualification (v97-v99), including
    legacy ABI replay, supported relocatable MRES packages, old object
    controls, and architecture propagation in the semantic matrix.
    Generic GNU -r remains unsupported and is explicitly tested.
- [x] F7: Qualify all shipped floating-dependent libc/optional runtime
  members (printf varargs, math, any conversions) for native format and
  both integer ABIs. Preserve common KCC-owned sources and portable
  archives; do not duplicate neutral code unnecessarily. Review DAIMOS
  interfaces and explicit 166 build sites; document rebuild/migration
  requirements. Test calls across translation units, archive member
  selection, formatting and public headers. Share D-format members only
  after verifying equivalent storage and interfaces.
  - [x] F7.1: Rebuild optional archives from canonical sources, qualify
    shared portable members with both static runtime selections and
    integer ABIs; propagate architecture to actual DAIMOS links (v100-v102).
  - [x] F7.2: Cross-TU floating varargs and public header tests, conversion
    archive inventory and finite math/formatter qualification (v103-v105).
  - [x] F7.3: DAIMOS-specific formatter and console interfaces, migration
    and rebuild qualification (v106-v108). Preserve KCC behavior and
    shared ownership within the existing native71 OS contract.
- [x] F8: Calibrate native RTL size and speed costs against F4/F5 actual
  sequences (including calls, literals and address effects). RAM first,
  modeled speed second; measure linked resident TEXT/DATA/BSS and stack,
  not just isolated instruction counts. Preserve base and other CPU
  controls. Extend source-form inventory for Task G.
  - [x] F8.1: Recalibrate arithmetic helper execution prices from actual
    static archives, both integer ABIs, and preserve non-bare and other
    CPU controls (v109-v110).
  - [x] F8.2: Qualify conversion and comparison RTL prices, call-site
    word costs, literal/address effects and unsupported form boundaries
    (v111-v114); eliminate redundant unsigned DF conversion dependency.
  - [x] F8.3: Composed resident/stack and speed comparisons, source-form
    inventory for Task G and final F8 cost-policy review (v115-v117).
- [x] F9: Focused integration and acceptance. Fresh private build, both
  integer ABIs, PDP-6 AAP and SIMH, O0/O1/O2/Os, architecture aliases,
  portable and other-CPU controls. Check actual assembly, DOBJ/DARC/DXR,
  exact results and modeled costs. Reconcile source-bound audit and list
  unsupported forms explicitly; no new full PDP-6 sweep. Update completed
  task evidence in pdp10-doc and mark F closed only after all gates pass.

Use the pdp10-testkit for compiler/assembler probes (existing
`test-gcc-softdf-v43.py`, `test-gcc-raw72-float-v37.py`,
`test-gcc-multilib-v39.py`, `test-gcc-object-abi-v40.py` and v59 private
prefix as controls); DAIMOS OS integration tests belong in daimos-testkit.
Use versioned fixtures and private prefixes under TMPDIR (HOME/tmp if
unset). Task G remains open until F's additional reachable forms and
runtime members are fully classified. The next implementation step is F1,
not an option flag or a premature change to real.c.

#### F1 progress, v63 (2026-12-04)

AAP 8bb0fea, SIMH source 264563e, installed SIMH reports fc6a8e0a
+uncommitted-changes. The installed binaries were used for the initial
diagnostic; candidate is a fresh private build of the current SIMH tree.
Reviewed AAP IR_FP_REM, SAC2/ST6, FAC2, FAT, FMT, DST, FDT and NRT
paths and corresponding SIMH floating cases. The DEC-derived reference
models in pdp10-testkit/misc/compat/pdp6-fp-{price,addsub-price}-v1.h
and existing F-67 vol. 2 research (FP166/FPADD v1 documents) are the
historical basis. A fresh retrieval of F-67 and SAIL 10TO6.TED was not
successful; no fresh manual reading or physical-hardware result is
claimed. The historical documentation check remains open.

All eight long/rounded-long encodings (141/145/151/155/161/165/171/175)
were assembled and run on identical images. AAP does not fetch AC+1 for
these operations (FAC2 covers shifts and integer DIV). It stores the
physical MQ register into AC+1, not a separately normalized floating
number. No exponent displacement belongs to that raw MQ register.
The two initial AC+1 seeds affect neither successful result in the
examined cases; divide failure preserves the destination pair.

Selected AAP results (octal):

| Operation | AC | AC+1 |
| --- | --- | --- |
| FADL 1 + 2^-27 | 201400000000 | 200000000000 |
| FADRL 1 + 2^-27 | 201400000001 | 200000000000 |
| FMPL 1 * (-1) | 576400000000 | 400000000776 |
| FDVL 1 / 3 | 177525252525 | 000200000000 |

Rounded long addition retains the low fraction across NRT5 and the
normalization return, even after incrementing AC. Multiply retains
sign-extension residue in the low word (E negative; eight bits before
normalization, shifted left once in the example). Division's MQ
contains shifted quotient/remainder state, not the low bits of an
ideal extended quotient: a canonical truncation of 1/3 to 27+35
fraction bits would have low word 125252525252. Thus treating raw long
results as universal canonical doubles is incorrect. A storage-format
decision and precision guarantee remain open. No GCC code changed.

New permanent diagnostic: pdp10-testkit/tools/test-pdp6-long-fp-v61.py
(manual entry in SPECIAL_TESTS.tsv). Two matrices: 128 initial cases
(8 opcodes x 8 operand pairs x 2 AC+1 seeds) and 88 rounded add/sub
cases (11 exponent separations x 4 sign combinations x 2 opcodes).
The independent Python Fraction oracle checks exact unrounded results
in its stated domain; signed fixed-point model checks both words and
flags of rounded add/sub from documented FAT/EMNF rules. Unpriced
fields remain outside the independent oracle; neither emulator is
accepted solely by agreement. Final counts per emulator:

| Matrix | Installed pair agreement | v63 pair agreement | AAP oracle | v63 SIMH oracle |
| --- | ---: | ---: | ---: | ---: |
| Initial | 114/128 | 116/128 | 274/274 | 258/274 |
| Rounded ADD/SUB | 32/88 | 88/88 | 264/264 | 264/264 |

Both images HALT and match byte-for-byte in each backend pair.
Three SIMH rounded ADD/SUB errors corrected in PDP10/kx10_cpu.c:
1. Already-physical MQ was shifted again by generic packing.
2. NRT2 left shifts retained a displaced bit in the redundant sign
   position. Use CMASK, not FMASK, for both register shifts.
3. Alignment beyond 63 kept sign-extension residue instead of taking
   the FAT discard path. Set the smaller fraction to zero.
The first experiment (v61, skipping packing alone) exposed the second
error and was not accepted; v62 corrected the sign mask but left
12/88 sweep differences; v63 resolves all 88. No guest workaround.
Remaining 12 initial disagreements are FDVL/FDVRL only: negative exact
powers of two use a noncanonical high word in SIMH; zero divisor writes
both ACs rather than retaining them and setting overflow. SIMH long
division's old path also reads AC+1 before immediately discarding it;
its remainder reconstruction and normalization require full review.

Reproduce using the staged executable:
`SIMH_PDP6=$HOME/tmp/pdp6-simh-long-v63.Rj6CyTUf/pdp6-v63 python3 tools/test-pdp6-long-fp-v61.py --rounded-sweep`
and the same invocation without --rounded-sweep, with --report-only
to collect the known division failures. Strict mode intentionally
fails while division disagrees. Testkit ownership: 732 scripts, zero
issues. SIMH register sanity checks PASS; production installation
unchanged. Candidate SHA256:
d4c47d4f8ae85f2ab775b5eecff6b7632f33a67b450a3a84590ac975ac54e79a.
Evidence: HOME/tmp/pdp6-long-fp-v61.iyvgesd8 (installed initial),
HOME/tmp/pdp6-long-fp-v61.ufursnj_ (installed sweep),
HOME/tmp/pdp6-long-fp-v61.i23aibqy and .fyob7pck (final v63 matrices),
HOME/tmp/pdp6-simh-long-v63.Rj6CyTUf (build and candidate).
F1 remains OPEN. Next: F1b. Do not select or expose a C double ABI yet.

#### F1b progress, v64 (2026-12-04)

F1b CLOSED within the focused qualification domain. F1c remains open.
Reviewed the existing independently checked DST quotient/remainder model
in pdp10-testkit/misc/compat/pdp6-fp-price-v1.h, the AAP DST0-DST21,
FPT/FDT and EMNF/NRT paths, and both SIMH PDP6 division implementations.
The v1 price reference previously checked the 30-step non-restoring
division and finite quotient/remainder against AAP for ordinary inputs.
No fresh original manual retrieval or physical-hardware verification.

All eight Type 166 FDV forms now share one SIMH arithmetic path.
Let x,y be the magnitudes of the signed 27-bit encoded fractions,
including the negative sign-only fraction magnitude 2^27. The initial
DST failure condition is y=0 or x>=2*y; no AC, AC+1 or E is stored,
and the arithmetic overflow flag is set. Otherwise the finite quotient
and remainder are divmod(x<<28,y), with quotient sign from the two
operand signs and remainder sign from the dividend. The physical AR/MQ
registers then undergo FDT1/NRT0 right shifts, NRT2 normalization
(including the FP HALF condition), NRT3 exponent overflow and, for
rounded forms, the one NRT5/NRT5A return preserving MQ. The exponent
before normalization is the decoded exponent difference plus 129.
Raw MQ is not an extended mathematical quotient. All forms use one
operand word in each input; only long forms store AC+1. Remove the
obsolete PDP6-specific scalar and long paths, keep later CPU code
unchanged, and reuse existing instruction-specific store dispatch.

New permanent regression: pdp10-testkit/tools/test-pdp6-fdv-v64.py,
registered in SPECIAL_TESTS.tsv. The independent Python oracle forms
the exact integer quotient/remainder and models the normalization in
one signed fixed-point integer rather than duplicating the SIMH
register shifts. Four physical result fields per case: AC, AC+1, E,
and JSP flags. Both emulators HALT and the linked images match exactly.

| Matrix | Cases per emulator | AAP pass | SIMH v64 pass |
| --- | ---: | ---: | ---: |
| All eight division forms, 154 operand pairs | 1232 | 1232 | 1232 |
| Address/seed sweep, all forms | 640 | 640 | 640 |
| Original v61 long-result diagnostic | 128 | 128 | 128 |
| Rounded ADD/SUB sweep | 88 | 88 | 88 |

The first matrix includes 64 signed representative mantissa pairs,
44 signed exponent-endpoint/crossing pairs, 14 zero and selected
noncanonical pairs, and 32 reproducibly seeded random pairs per opcode.
The address sweep uses eight operand pairs, five address forms (direct,
indexed, indirect, indexed-indirect and fast AC), and two AC+1 seeds.
Both division matrices have zero cross-emulator disagreements and
7488/7488 physical-word/flag checks per backend. The old v63 SIMH
passes only 1096/1232 first-matrix cases (136 failures across all eight
opcodes). Final v64 reproduces all first-matrix results after adding
address/seed fields to the fixture. The adjacent v61 initial and
rounded-sweep independent oracle checks pass 274/274 and 264/264 per
backend; the IDIV v49 fixture passes 150/150 across both emulators.
SIMH register sanity checks PASS. Preprocess the original 264563e
and current CPU source with actual KA10/KI10/KL10/KS10 make flags:
all four outputs identical after normalizing the source filename.
This establishes source isolation, not a new later-CPU runtime sweep.
Testkit script ownership 733, zero issues.

Reproduce from pdp10-testkit with the private simulator:
`SIMH_PDP6=$HOME/tmp/pdp6-simh-fdv-v64.xGbn9GJ9/pdp6-v64 python3 tools/test-pdp6-fdv-v64.py`
and repeat with --address-sweep. Strict mode is the default.
Evidence directories under HOME/tmp:
pdp6-fdv-v64.asc1lbn3 (initial AAP), .3qg88fj7 (v63 baseline),
.gzc5pzto (final 1232 cases), .94y9odt7 (640 address/seed cases),
pdp6-long-fp-v61.fw7gxkh9 and .f3pab1jt (adjacent long regressions),
pdp6-idiv-test-v49.7msapdta (IDIV),
pdp6-fdv-isolation-v64.yllvWtVc (four CPU preprocessed comparisons),
pdp6-simh-fdv-v64.xGbn9GJ9 (build log and candidate).
Candidate SHA256:
c75f2b881e0383f1d702c362150d9461450133ce28a2ac3a46ff61ba10c3775b.
Final division table SHA256:
56ecea52be743fe1a139629f6bc82a6da51239752ebc796a22136b386d750f1f.
Address table SHA256:
6a7d613bdfa976424c13efd31d5948c34f20db29a0cf3f8730c86048f21f8c89.

Production unchanged; no GCC implementation changes. No exhaustive
enumeration of raw operands or arbitrary EA claim. F1c must complete
the native representation investigation (including FMPL residual bits,
unrounded ADD/SUB, full exceptional domains and supporting instructions)
and historical documentation before fixing C double storage/precision.
Next: F1c.

#### F1c progress and conclusion, v65-v70 (2026-12-04)

F1c CLOSED within the bounded machine-semantics and representation
feasibility domain. See pdp10-doc/TOOLCHAIN/
GCC-PDP6-NATIVE-DF-REPRESENTATION-20261204-V70.MD for evidence,
algorithm descriptions, footprint/timing comparison and constraints.
The completed F1 characterization does not qualify a compiler release.
New permanent testkit fixtures: fam-v65, fp-support-v65, df-limbs-v67,
df-digit-v68, df-rounded-v69, df-profile-v70 (all registered manually).
AAP and SIMH pass 6192 ADD/SUB/MUL cases (v65), 1920 address/seed cases
(v66), 1232 FDV cases (v66), 768 FSC/shift cases (v67), and 640 FDV EA
cases and 128 original long-result cases (v67). FAM and FDT use shared
Type 166 EMNF; FSC and shift boundary corrections complete. KA/KI/KL/KS
preprocessed CPU source identical to original 264563e; not full runtime
regression. 136 four-MUL and 124 native DIV cases, 284 digit estimates,
384 rounded normalized quotient cases, 1708 signed canonical full
MUL/DIV cases pass per backend; all 108 v69 DXRs match. Independent
reference checks and preserved callee-saved ACs/SP. v70 timing: 121/122
words for MUL/DIV at both 54 and 62 bits vs 277/216 installed portable
words. 62-bit sample average 613796/694436 ticks vs 3521014/7768093.
Retain canonical 62-bit D-compatible storage, with architecture-selected
native arithmetic. No new floating ABI split solely for instruction use.
No physical hardware, exhaustive raw operands or fresh full F-67 manual
retrieval. Full ADD/SUB optimization, noncanonical runtime equivalence,
raw72 integration, actual archive selection, compiler folding/lowering,
full costs and cross-profile acceptance remain F2-F9. No GCC code or
production installation changes. F1 CLOSED; F2 next.


#### F2 result, v71-v73 (2026-12-04)

F2 CLOSED in the focused architecture/ABI domain. Shared canonical CPU
name/capability table in pdp10-cpu-names-v71.h. Driver normalizes and
retains the last value per CPU option before specs/multilib selection;
cc1 validates the same names. Explicit -march and -mtune independently
override -mcpu defaults irrespective of ordering. CPP gets a single
architecture macro (including all existing aliases and SC/KL profiles).
Unknown effective names fail instead of silently selecting the base.
Retire -mpdp6-float; reject it (and its negative spelling) at the driver
and as unsupported in direct cc1. Reject explicit -mgfloat with native
166, even if a trailing -mdfloat appears (existing sticky G policy).
Other G-format, KA10/no-float policies unchanged. Existing
TARGET_166_NATIVE remains the selector; no new option, runtime switch,
constant encoding, float.h or floating ABI metadata. Native/portable
still use the existing helper members pending F5/F6.

F2 ABI probe found a pre-existing compiler defect: full-word address
unit (36 bits) was mistaken for a double/long-long storage extent
(72 bits), and ordinary native scalar record classification excluded
these fields and REAL_TYPE. Static member pointers and offsetof after
a double were one word short; static record constructors also added
an extra tail-padding word. v73 uses actual multiword scalar extents
in initializer and expr helpers, and declared native layout for
ordinary real/integer records and qualifying word-aligned native
subrecords/arrays. Packed/non-native field paths retained. No guest
or header workaround; DOBJ/DARC unchanged.

Private build and strict regressions: 162 architecture/alias cases
and 162 byte-identical canonical assembly controls vs v59, 24 bad
option/phase diagnostics, 32 mixed native/base TU ABI executions
(71/72, O0/O1/O2/Os, both directions, AAP/SIMH; identical paired DXRs).
Native double = 8 9-bit bytes, alignment 4 bytes, 62 significant bits;
float = 4 bytes, 27 bits. Default regparm=4; pair returns AC1:2,
ordinary arguments/stack/varargs unchanged. Multiword member and v61d
adjacent regression each 48/48 (base and native PDP6, KA10/KI10/KS10,
both ABIs, four opt levels); existing 48 negative diagnostics pass.
Testkit 741 scripts and inventory 2697 matrix sources, 595 special
entries, zero issues; corrected pre-existing das-relative-layout-v46
manual execution profile (not a DAS code change). New fixtures
arch-v71 and multiword-member-v72 registered; new semantic source
registered for qualified GCC profiles. Permanent result:
pdp10-doc/TOOLCHAIN/GCC-PDP6-ARCH-ABI-20261204-V73.MD.

No production installation, commits, pushes or new libgcc members.
F3 next: audit D-compatible constants/folding and scalar Type 166
hardware rounding (including nonideal historical results), do not
invent a second DF representation. F4-F9 and Task G remain open.


#### F3 result, v74-v78 (2026-12-04)

F3 CLOSED in the bounded canonical finite domain. Keep the existing
27-bit SF and 62-bit D-compatible DF formats, without an alternate
encoding or ABI. Shared real.c repairs remove the inappropriate denormal
rounding shift at the minimum exponent, perform exact decimal conversion
using 40 integer and 192 fractional decimal places plus sticky, and
round software DF arithmetic directly to 62 bits. Out-of-range literal
conversion is deterministic (flush below minimum, saturate above maximum),
not a claim of hardware exceptional arithmetic equivalence. Correct the
five-element packed output initialization and exact DBL_EPSILON (2^-61).
Native SF folding follows Type 166 FAT/FMT/FDT/EMNF, rather than ideal
nearest-even arithmetic. Strict native SF tree/RTL identities and exact
reciprocal substitutions are restricted where the hardware changes
finite boundary results; portable/unsafe-math policies retained.

Final private v78: 5988/5988 exact assembled constant checks each on
PDP6, base and KA10; 3016/3016 finite real-to-integer constant casts.
156/156 guest configurations (78 identical paired AAP/SIMH DXRs):
1380 SF arithmetic cases (both ABIs, four opt levels), 336 directed DF
cases (both ABIs, O2), 400 native SF identity cases and 409 DF literal
return cases (both ABIs, four opt levels). 29824 folded/runtime operation
comparisons and 6544 additional DF literal returns across both emulators.
162 architecture assembly controls identical to v73. Testkit ownership
744 scripts; inventory 2697 matrix sources, 598 special tests, zero issues.
No target runtime changes or new storage. C++ header correction not built.
Exceptional arithmetic flag equivalence, noncanonical operands and full
later CPU qualification not established by F3. F4 next: native movement,
comparisons and runtime conversions, including DF-to-SF rounding and both
integer ABIs. F5-F9 and Task G remain open. No production installation,
commit or push. Permanent result:
pdp10-doc/TOOLCHAIN/GCC-PDP6-CONSTANT-FOLDING-20261204-V78.MD.

#### F4 result, v79-v85 (2026-12-04)

F4 CLOSED for the canonical finite PDP6 domain. Replace DF-to-SF word
truncation with a shared independently extracted nearest-even assembly
helper (23 text words including literals, zero data/BSS/local stack,
no calls). It ignores the redundant continuation sign and saturates
rounding overflow consistently with F3. Correct narrow unsigned SF/DF
casts: mask the narrow value, install exponent 0233, normalize by
FADRI 0; FSC does not normalize on Type 166. Select existing exact
unsigned DI helpers directly for native71 as well as raw72.
No alternate representation or user option.

Final v83 compiler, v85 archives: 752/752 native integer conversion
runs, 143048 conversions; 160/160 pair operation runs, 613 distinct
pairs. Final narrowing 1714 patterns, 224/224 PDP6, 224/224 base,
112/112 KA10, 112/112 KI10 runs; 6856 direct helper calls with register
and stack preservation and link replay. 48/48 compact semantic
regression runs. All paired PDP6 executable images identical.
Base integer controls 188/188; KA10 94/94. KI10 82/94: the unchanged
hardware DFAD normalization path clears the low sign for negative
integer conversions. Minimal -1 witness yields 576400000000:000000000000
rather than canonical 576400000000:400000000000, identical v78/v83
assembly and observation. Record for KI10 hardware representation audit;
no simulator change or unsupported canonicalization assumption made.

Three registered special regressions and ordinary semantic matrix
case gcc-pdp6-conversion-rounding-v84.c. Ownership 747 scripts;
inventory 2698 matrix sources, 601 special entries, zero issues.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-CONVERSIONS-20261204-V85.MD.
F5-F9 and G open; private staging only, no install/commit/push.

#### F5.1 result, v86-v87 (2026-12-04)

Native MUL/DIV source pdp10-166-df-muldiv-v86.s is included by libgcc1.s
with distinct L_166_muldf3/L_166_divdf3 selectors. Actual separately
extractable canonical helpers staged in private archives only; other
members unchanged from v85. No architecture-aware selection until F6.
Shared source, separate assembled members; six callee-saved ACs, direct
product or two quotient digits, no static temporaries/dependencies.
MUL 277 -> 112 words, DIV 216 -> 116 words; combined 265 words saved
(53.8%). Same footprint in both integer ABIs. Twelve matched AAP V2
inputs per member and ABI: mean MUL ticks 3521126 -> 555612, DIV
7766363 -> 663559. Stack sentinel high-water writes 38 -> 8 and
22 -> 8 words; sample lower bounds, native source bound eight words.
33888/33888 direct calls, 272/272 guests, 136 identical paired DXRs,
independent archive extraction and image replay, preserved AC10-16/SP.
28/28 compiler-generated directed DF guest configurations. Zero and
zero divisor return zero; normalized finite magnitudes, exponent wrap,
nearest-even and both redundant continuation sign states qualified.
Arbitrary noncanonical magnitudes remain F5.3. F5.2 ADD/SUB/NEG next.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NATIVE-MULDIV-20261204-V87.MD.
Testkit ownership 749 scripts, 2698 matrix sources, 603 special entries,
zero audit errors. No production installation, commit or push.

#### F5.2 result, v88-v91 (2026-12-04)

Native ADD/SUB/NEG source pdp10-166-df-addneg-v88.s, included by
libgcc1.s with L_166_adddf3 or L_166_negdf2. ADD/SUB shared 132-word
member (302 before); NEG independently extractable 29 words (46
before). Both ABIs, zero data/BSS/dependencies. Two callee-saved ACs
for ADD/SUB, no saved ACs for NEG. Normalize decoded magnitude, sort
by exponent and magnitude, align by native combined shifts with
sticky, round once to nearest even; preserve sticky on carry shift.
Exponent wrap and redundant continuation sign handling unchanged from
F5.1. Selected noncanonical fractions and zero included. No claim of
processor status flag equivalence; ASHC/ADD may affect integer flags.

35728 direct calls, 288/288 guest configurations, paired DXRs and
independent link replay. Adjacent compiler-generated 28 arithmetic
and 160 pair-operation runs pass. Native 12-input AAP V2 matched
mean ticks 605693 ADD, 513531 SUB, 108217 NEG. Stack high-water writes
4/4/1 (source bounds including return), portable 16/16/1 on sample.
Native complete arithmetic suite now 389 words, down from original
841 (452 words saved, 53.7%). No architecture-aware selection yet.

Portable softdf carry normalization discarded bit zero, incorrectly
turning above-halfway into a tie. Confirmed old result
202400177777:377777777776 instead of 202400177777:377777777777 for
201777777777:377777777774 + 170400000000:000000001003 on both emulators.
Fix in pdp10-softdf.c preserves sticky during right normalization.
Rebuilt portable member 306 words, both ABIs; corrected portable
suite 845 words. 152 native + 152 corrected portable carry-specific
runs, 18880 calls per archive combination. Compact semantic regression
48/48 corrected, 24/24 intended old failures. Portable 28/28 adjacent
DF runs. Repaired portable means 1552059/1336558/148344 ticks; native
speedups 2.56x/2.60x/1.37x on sample only. No hardware timing claim.

Permanent regression gcc-df-add-sticky-v91.c and manual scripts
native-addneg-v88/addneg-profile-v89 registered. Inventory 751 scripts,
2699 matrix sources, 605 special entries; zero issues. Permanent
result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NATIVE-ADDNEG-20261204-V91.MD.
F5.3 next: arbitrary noncanonical MUL/DIV domain and mixed-operation
qualification, useful native long-result instruction review.
No production installation, commit or push.

#### F5.3 result, v92-v94 (2026-12-04)

F5 CLOSED in the software arithmetic result-bit domain. Native MUL/DIV
normalize any nonzero decoded fraction before arithmetic, retain signed
exponent until packing, and return zero for zero fractions/divisors.
The original normalized-input kernels and both portable MUL/DIV C
members lacked this normalization; fixed in both paths. Portable
ADD/SUB now normalizes before alignment, fixing noncanonical
cancellation. Witness 201000000000:000000000001 minus
104400000000:000000000001: old 703400000000:400000000000,
correct 770400000000:400000000000 (AAP/SIMH). Native NEG and ADD/SUB
unchanged. Full native text 395 words (132/29/115/119), final portable
903 (327/46/295/235); no static data/BSS or dependencies. Six words
added to native v88, 508 fewer than corrected portable (56.3%).

254064 direct calls, 2016/2016 guest executions: native original
MUL/DIV 33888, native/portable noncanonical 47648 each, native
cancellation 35136, portable ADD/SUB/NEG 70864, portable carry 18880.
Paired native machine DXRs identical and independent link replay.
Mixed C SF/DF/DI arithmetic 96/96 native and 96/96 final portable,
61440 intermediate checks; compact noncanonical helper case 48/48.
Both integer ABIs and all four optimization levels for C matrices.

Final matched AAP V2 12-input mean ticks native/portable:
ADD 605693/1616518, SUB 513531/1401017, NEG 108217/148344,
MUL 584787/3589137, DIV 692694/7839492. Stack writes 4/4/1/8/8
vs 16/16/1/38/22; identical model results both ABIs. Native stack
bounds include return words. No hardware timing claim.
Raw F1 model long-result SF-input exact DF matches FADL 214/230,
FSBL 212/230, FMPL 93/192, FDVL 90/224; not valid as general DF
operations. No specialized shortcut or inline duplication added.
Runtime exponent wrap and zero-divisor-zero are preserved explicit
helper policies. Out-of-range C arithmetic and physical FP flags
are not promised equivalent to folding/hardware; no new fenv ABI.
Noncanonical arithmetic helper inputs are accepted, not a second C
storage format or a promise of noncanonical compare/cast semantics.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ARITHMETIC-DOMAIN-20261204-V94.MD.
Expanded direct regression defaults, new mixed script and compact
semantic case gcc-df-noncanonical-v94.c registered. Inventory 752
scripts, 2700 matrix sources, 606 special entries; zero issues.
Native and portable archives still private, F6 architecture-aware
selection next. F6-F9 and G open; no production installation,
commit or push.

#### F6.1 result, v95-v96 (2026-12-04)

User decision: architecture-specific static linking only; no runtime
processor detection, two resident implementations or dispatch code.
Canonical march=166 (pdp6 alias) selects pdp6/libgcc.a, plus raw72
subdirectory when requested. Default/base and other architectures
retain portable archives in . and raw72. Effective mcpu default is
materialized as march only absent explicit march; tune-only neutral.
Missing required multilib or archive is fatal, not cross-variant
fallback. No additional target option or floating ABI tag.

Normal GCC multilib generation and mklibgcc rules build exactly one
arithmetic implementation per archive; generic LIB2ADD_EXCLUDE mirrors
existing per-directory assembly exclusion. Standard install-libgcc
installs four byte-identical build outputs to a private destination.
Build script checks all four staged archives and installs native
assembly include sources. Stale generated specs required normal
specs target regeneration; rebuilt driver and specs agree.

57/55 members (native71/raw72), 65 public symbols each. Arithmetic
395 native vs 903 portable words; exact v94 arithmetic and narrowing
member identity. All portable members identical to v94; native raw72
all identical to v92; native71 only __addvdi3 (76 -> 72 words) and
__subvdi3 (82 -> 80) differ among other members. Trapv 768/768 passes.
p10run queries libgcc with the same machine-derived architecture and
extra options as compilation; shared raw72 libc still selected from
portable raw72 directory, no library duplication. F7 owns later libc
qualification. Assembly inputs require appropriate explicit architecture
when machine default differs, as for the portable PDP6 control.

162 architecture selections, 24 expected rejections; 192 mixed
arithmetic guests (96 native, 96 portable), 61440 intermediate checks.
New static multilib test 8 GCC/direct-link identical images plus 4 old
compiler object links, 24 guest runs, 8 incompatible-ABI rejections,
2 missing-native archive rejections. Independently reconstruct linked
image; exactly one arithmetic body plus required startup member.
Relocated-tool checks all four links; prior multilib v39 selection
5/5 compiled ABI probes pass. Standard install-libgcc only, not full
fresh production install. F6.2 remains open: older raw72/software DF
cost/replay fixtures still assume old archive layout, and complete
partial-link and legacy object checks remain. No install/commit/push.
Permanent build/selection result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-MULTILIB-20261204-V96.MD.

#### F6.2 result, v97-v99 (2026-12-04)

F6 CLOSED for the supported static link/install contract. No production
source change from F6.1, same private standard-built v95 compiler and
four archives. Update legacy raw72 division/float/runtime/cost, softdf,
DF cost, native archive replay and ordinary semantic runner to select
and independently audit the intended architecture/ABI. In particular,
base assembly executed on PDP6 must not silently use native libgcc.
Historical softdf-v43 expected results reproduced pre-F5 alignment and
rounding defects; retain physical input inventory, use independent
exact rational nearest-even oracle with helper exponent wrap instead.
Keep historical portable cost sampling explicitly base until F8.

Raw72 division 16 direct + 20 compiled, float 20 compiled, runtime
52 direct, constant arithmetic 20, DF cost compiler 24, softdf 232
(28080 direct arithmetic calls), all pass. Runtime ABI v30 28/28
(852 calls), tables v32 2/2. Checked archive v31 768/768 with correct
base/native selection, libc 21/21; v39 42/42 neutral libc controls,
both ABIs. Ordinary semantic matrix 16/16, eight each correct archive
path. No full later-CPU or complete legacy-suite sweep claimed.

Object ABI v40: 101 command checks, tagged/untagged image identity,
DOBJ2A/3A host extended relocation controls, integer ABI mismatch and
MRES tag preservation. Expanded v96 fixture: 12 links (including four
old compiler objects), 24/24 guests, four GCC/DLINK byte-identical MRES
packages with independent member/image replay, twelve incompatible ABI
rejections, two missing-native archive rejections. Generic GNU -r not
implemented by DLINK; all four requests reject without output. Do not
introduce a general partial linker as part of this task. Supported
closed relocatable MRES packages retain selected arithmetic and ABI.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-LINK-20261204-V99.MD.
Inventory 753 scripts, 2700 matrix sources, 607 special tests, zero
issues. F7 floating-dependent libc/optional library integration next;
F8 prices and F9 fresh full private build/integration remain open.
Future shared-library load-time CPU selection separately deferred in
DAIMOS TODO.MD P7. No production install, commit or push.

#### F7.1 result, v100-v102 (2026-12-04)

Rebuilt optional formatter v1/v2/v3, native71 DAIMOS console adapter,
math floor/pow/errno and raw72 heap using ordinary build scripts and
canonical KCC source checkout. Every rebuilt archive and assembly file
byte-identical to previous portable outputs (10 archives, 14 assembly
files). Retain one optional build per integer ABI, no processor-specific
copy. Shared arithmetic representation; formatter v1/v2 integer-only,
v3 full finite D-format output; math uses link-selected DF helpers.
Native71 console adapter remains native71 only. Raw72 OS support is
not inferred from raw72 freestanding optional library qualification.

Updated optional-v46 direct archive fixture to select the intended
libgcc independently of common freestanding archive location, both
AAP/SIMH on exactly the same independently replayed linked images,
all four optimization levels. 40 native + 40 portable configurations
(160 guest runs), all pass; 20 negative links per selection rejected.
Initial AAP subset 60/60 and 40 negative links also passed. Math
independent member extraction 4/4; stdio v1/v2 archive extraction
and 12 existing script negative controls pass. No changes to canonical
library C/assembly sources needed for this milestone.

DAIMOS userland/Makefile queries libgcc with GCCFLAGS and rejects
missing archives. Boot KCORE query uses matching GCCFLAGS for GCC
builds, retains portable archive for KCC builds; fail on query/file
error. Existing unrelated boot/module-table edits preserved. Userland
make database resolves all four GCC archive combinations; actual
native71 init and KCORE fresh links for base and PDP6 pass. New
DAIMOS testkit test-daimos-gcc-static-libgcc-v102 records exact archive
argument to real DLINK, 4/4 PASS. No complete guest boot or raw72 OS
qualification claimed. Use a fresh build tree after changing compiler,
architecture or ABI; existing make rules do not invalidate every object
on GCCFLAGS changes.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-OPTIONAL-LIBRARIES-20261204-V102.MD.
F7.2 next: mixed TU floating varargs, conversions and public headers;
F7.3 DAIMOS-specific formatting and console interfaces. F7 not closed.
F8-F9 and G open; no production installation, commit or push.

#### F7.2 result, v103-v105 (2026-12-04)

Independent archive replay and identical DXR execution on AAP/SIMH:
32 separately compiled caller/bridge configurations, both base/PDP6
architecture directions, native71/raw72, O0/O1/O2/Os. 64/64 guests
pass on the final corrected-header prefix, 45 finite SF/DF pairs per
guest (2880 rows). Check narrow argument promotion, SF->DF physical
words, interleaved full-width unsigned DI and pointer arguments,
forwarded va_list into actual vsnprintf, exact Decimal output and
truncated buffer bounds, exact rational floor, pow range/domain errno,
and public SF/DF limits. Retain the F7.1 broader formatter and math
fixtures. No claim of universally correctly rounded pow or support
for arbitrary noncanonical math inputs. No new long-double ABI.

Shared KCC-private conversion inventory: core native71 DI member
116 words (2 exports), FP36 member 168 words (6 exports), signed DF
member 32 words (2 exports, depends on FP36). All untagged, no data
or BSS, byte-identical KCC/GCC common archive copies. Raw72 core
excludes the native71 DI member; optional KCC private conversion
archives are not installed in the raw72 view; no KCC-private exports
in any libgcc combination. 1417 canonical in-range operand vectors,
56 actual links and 112/112 guest executions, 5668 exact conversion
calls including AC10..AC16 and SP preservation. No shared conversion
source changes or retagging. Untagged members do not themselves
promise raw72 compatibility. GCC conversions already qualified F4.

Header defect: FLT_DIG 8 -> 7, D-format DECIMAL_DIG 18 -> 20;
C++ single precision digits10 declaration 8 -> 7. G-format
DECIMAL_DIG formula 17 -> 19, not a G-format runtime qualification.
Exact counterexamples: 9.9999997f rounds back to 9.9999996 at eight
significant digits; 1+2^-61 formats as 1 at nineteen digits and
1.0000000000000000004 at twenty, with exact decimal parse back.
KCC header already correct. Fix Makefile stmp-int-hdrs dependency on
selected target float header; normal header build regenerates it.
Existing disabled LDBL declarations remain disabled, C++ target
library itself not rebuilt. No libgcc or optional archive changes.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-LIBRARY-ABI-20261204-V105.MD.
Testkit 755 scripts, 2700 matrix sources, 609 special entries, zero
issues. F7.3 next: DAIMOS formatter/console ABI and migration. F7,
F8-F9 and G remain open. No production install, commit or push.

#### F7.3 result, v106-v108 (2026-12-04)

F7 CLOSED for existing supported library interfaces. DAIMOS libc
printf/sprintf retains explicit %.0f/%.0F, optional GCC console v1
retains integer formatter v2, optional buffered v3 remains separate.
No feature extension, duplicate formatter, runtime dispatch or BC
change. DAIMOS dformat-f0-v33.s accepted exponent <=35 despite its
published unsigned 36-bit magnitude contract. Correct limit to 36;
AOJE rejects rounding carry beyond 2^36-1 instead of wrapping to zero.
TEXT remains 95 words, DATA/BSS zero, same calling convention and stack.
Test canonical positive/negative 2^35, 2^36-1, overflow at 2^36-0.5,
2^36 and ties-to-even. No KCC compiler or common library body changes.

Fresh real DAIMOS libc archives built separately with KCC, GCC base
and GCC PDP6. New daimos-testkit test-daimos-float-libc-v107: nine
caller/library pairs, two optional console links, actual boot and
login on corrected Type166 SIMH, all 11/11 guest probes pass. Verify
actual printf/vprintf/sprintf/vsprintf/converter exports and selected
libgcc helper symbols for dynamic GCC DF arithmetic. Compile-time
caller/library architecture selects native static archive if either
is PDP6; otherwise portable. Same compiler owns va_list forwarding;
no cross-compiler va_list layout claim. Check actual native syscall
console output and exit status; no substitute recording sink.

Initial guest 11/11 pass; expanded test edit accidentally shortened
raw octal literals (9 failures at first check); restore from exact
rational oracle and rerun 11/11 with dynamic arithmetic. Initial
SDL environment stall resolved by normal headless video/audio drivers
and isolated media; no guest boot change. Three old formatter scripts
now query libgcc with matching march=pdp6; syntax checked, not rerun
individually. Other legacy OS test scripts not migrated wholesale.
Fresh build tree when compiler/architecture/ABI changes remains required.
No raw72 OS, full later-CPU or C++ qualification implied.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAIMOS-FORMAT-20261204-V108.MD.
F8 cost calibration next, F9 final clean integration and G open.
No production install, commit or push.

#### F8.1 result, v109-v110 (2026-12-04)

Reprice actual native and corrected portable arithmetic members using
existing v42 exact-rational matched-call/control fixture, selected
archive independently audited. 257 canonical/in-range samples per
ABI/implementation (56 ADD, 56 SUB, 56 MUL, 55 DIV, 34 NEG), 1028
matched pairs, 2056 guest executions, all pass. Complete AAP V2 opcode
histograms reconcile. Both integer ABI totals identical. Generated
separate native/portable v109 headers, regenerated byte-identically
from saved sample JSON. Native sample maxima ADD536374 SUB1366245
MUL647784 DIV798955 NEG117951; portable ADD1424921 SUB3658662
MUL3795223 DIV9182342 NEG154148. These are sample estimates, not
worst-case bounds. The two MOVE/POPJ matched-control body and PUSHJ
prices use the existing v42 nominal correction convention. Preserve
historical v43 estimates for non-bare environments; native choice
requires the bare target and effective march=166, not mtune alone.
Retain existing register copy and guarded memory/constant load
allowances. Size-mode and unsupported comparison/conversion costs
unchanged; no new DF inline expansion or runtime body changes.

Final v110 cc1, previous v105 and intermediate v109: each 24/24 compiled
arithmetic cells (257 exact results per cell), byte-identical assembly
and DXR, aggregate resident 72146 words and AAP 8897658636 ticks per
build. 32/32 KA10/KI10/KL10/KS10 assembly-only comparisons identical
between v105 and v110. Four libgcc archives unchanged. Fresh v87/v89
profiles of normal-built archives reproduce v94 call-inclusive means
and stack sentinel observations exactly: native 4/4/1/8/8 vs portable
16/16/1/38/22 words for ADD/SUB/NEG/MUL/DIV. Native arithmetic TEXT
395 vs portable 903 words; count ADD/SUB shared member once. No new
code-size or runtime performance gain from repricing alone claimed.
Initial native fixture assertion incorrectly referenced portable archive;
fixed before successful measurement. Full natural RTL price use across
all forms and composed costs remain open; historical sample maxima not
universal, and later-CPU execution not retested here.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DF-PRICES-20261204-V110.MD.
F8.2 conversion/comparison and size/address pricing next; F8.3
composed resident/stack and Task G inventory remain open. No production
installation, commit or push.

#### F8.2 result, v111-v114 (2026-12-04)

Actual static helper measurements: 18 conversion/comparison entries,
782 matched exact call/control pairs (1564 AAP executions) before and
again after the runtime improvement. Independent DOBJ/DARC/DXR replay,
physical results, preserved registers/SP and model histogram checks.
The generic __fixunsdfsi performed DF subtraction to handle the upper
unsigned half, extracting the signed conversion, comparison and DF
arithmetic. The existing signed magnitude extraction handles all 36
bits directly in the representable unsigned domain. Bare DOBJ exports
__fixunsdfsi and __fixdfsi at the same entry in libgcc1.s; exclude the
old generic member. No extra instructions, DATA or BSS, no arithmetic
helper dependency. Isolated extraction 216 native / 411 portable ->
40 words; sample maxima 1266079 / 2896005 -> 123180 ticks (both ABIs).
Signed conversion body unchanged, C defined conversion domain only.
All four normal-built archives lose one member (57->56 or 55->54),
65 exports preserved, all unaffected decoded objects identical.

Five measured inline forms: unsigned QI/HI->SF 19878 ticks (3 words),
unsigned QI/HI->DF 23629 (4), SF->DF 13147 (3). 225 exact matched
pairs, 450 AAP executions; reproduced on final compiler. Generated
pdp6-inline-float-prices-v113.h matches the measurements. Price these
forms through RTX_COSTS and existing speed-active guard, bare D-format
only, ordinary SET expression, register inputs with possible MOVE,
or guarded SF full-word memory load with existing address allowance.
Volatile/unsupported addresses, packed/narrow memory and other
conversion modes retain fallback. Size-mode and non-bare policy
unchanged. Wide casts and nonzero DF comparisons lower to calls before
this hook, not fabricated inline prices; SF comparison model retained.
__cmpdf2: 15 words, sample max 40997 call-inclusive ticks; narrowing
23 words, 108144 ticks. No whole-member cost charged per call site.

19 independently compiled function forms, two architectures, two
integer ABIs, four opt levels = 304 DOBJ inventories with literal
words, relocs, imports and independently replayed resident sections.
v112/v114 all 304 assembly outputs and inventories identical (sum
5140 linked words across separate functions). Native71 O2 isolated
unsigned cast 2 caller + 40 helper words; nonzero DF register comparison
5+15, literal 8+15, indexed 11+15; zero sign comparison 2 words with
no helper. SF widening 4 register/5 memory/6 indexed words including
return and surrounding code. No new size gain from price adapter alone.
Final v114 compiled conversions 94/94 (35762 checks); DF pair suite
80/80 paired batches (9808 cases), AAP and SIMH. Static multilib 12
links, 24 guests, four MRES packages, 12 ABI, four unsupported -r and
two missing archive rejections. Native arithmetic TEXT stays 395 vs
portable 903. Testkit fixtures v111/v113 registered, static multilib
asserts shared conversion member. No blanket later-CPU regression
or natural optimizer consumption of every form claimed. F8.3 retains
composed resident/stack measurements, actual hook-use inventory and
final policy review. F9 clean-build integration and G remain open.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONVERSION-COST-20261204-V114.MD.
No production install, commit or push.

#### F8.3 result, v115-v117 (2026-12-04)

F8 CLOSED within the bounded Type166 cost domain. No production source
or archive changes beyond v114. New composed-cost-v115 runs independent
mixed SF/DF/DI arithmetic, measurement casts and combined programs,
separately compiled, exact rational vectors, v110/v114, base/PDP6,
both ABIs and O0/O1/O2/Os. 96 real links, 192/192 AAP/SIMH executions,
identical paired DXRs and independent symbol/relocation/archive replay.
Each workload uses 16 input rows (combined uses both sets), 10 mixed
intermediates or 3 cast results per row. Full resident sections and
unique archive extraction recorded, 128 sentinel stack words reserved;
observed high water is a lower bound, not a proven stack requirement.
For all 24 current native/base pairs, native TEXT/ticks no greater.
Native71 O2 current mixed TEXT 1194 vs base 1702, BSS30 each,
stack33/63, ticks 99281859/280767397. Cast pipeline TEXT287 each,
BSS11, stack15, ticks16909986 each. Combined TEXT1478/1986,
BSS39, stack34/64, ticks116172066/297643352; DATA0 excluding stack.
Native combined saves 508 TEXT words, 2.56x modeled speed. v114/v110
unchanged mixed, cast saves 176 native/371 base TEXT words, observed
stack 6/18 words, combined saves 29 TEXT words across every ABI/opt
cell (all arithmetic already extracted), no observed stack difference.
No code growth from cost-only adapter claimed. Preserve size policy;
charge per-call instructions/literals/copies, one-time archive closure
once, stack separately. Do not equate modeled ticks with hardware.

New floating-price-hooks-v116 observes actual unmodified debug cc1
with GDB. 16 natural traces and 384 synthetic price/fallback checks
pass. Both integer ABIs, native O0/O1/O2/Os, portable O2/Os tuned166,
KA10 tuned166 and PDP6 tunedKA10. 474 successful price evaluations;
all five DF arithmetic operations and all five inline conversion
forms reached naturally at O2, both active architecture selections;
SF memory/reg widening and SF comparison observed. Correct distinct
native/portable prices, disabled size/other CPU/incompatible tune
profiles no speed-hook entry. Synthetic probes verify copy/core-load
allowances, unsupported and volatile/unaligned fallback, early-lowered
calls not falsely priced. Initial synthetic harness used a debugger
register name as a variable and default memory attribute encoding;
fixed with unique variables and explicit 18-bit alignment. No target
compiler failure. Natural reachability only for these finite inputs.

New source-form supplement in pdp10-testkit manifests/
PDP6-GCC-FLOAT-FORMS-20261204-V117.json, reproducible by
inventory-gcc-pdp6-floating-v117.py, byte-identical replay. 24 source
hashes, 240 lexical source candidates, 158 emitted assembly files,
38 emitted mnemonics with lexical operand shapes, 85 executed numeric
opcodes, all have historical direct samples. Unique archive member
inventory, natural hook traces, reviewed bounded/context/excluded
floating forms. Lexical names not proof of actual operand residency;
numeric opcode sample not proof of all address forms. Keep historical
V11 review and supplement it, not claim Task G closed/deployment ready.
760 scripts, 2700 matrix sources, 614 special entries, zero issues.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMPOSED-COST-20261204-V117.MD.
F9 next: fresh private build and focused integration; Task F remains
open until F9 acceptance. Task G current source-based review remains
open. No production installation, commit or push.

#### F9 result, v118-v120 (2026-12-04)

Task F CLOSED for the supported bare Type166 canonical D-format ABI.
Two independent empty-directory normal C compiler builds/installations,
v118 with autotools regeneration and v119 after a driver-only fix.
Neither destination inherited old GCC code, headers or libgcc. All four
normal-built installed libgcc archives, all freestanding archives and
float.h byte-identical to qualified v114; v119 cc1 TEXT, DATA and
relocated read-only data identical to v118, ordinary rodata differs
only in nine configured path characters. Bootstrap DAS/DLINK/KCC/AAP
and corrected SIMH retained, p10run rebuilt from current source.

Fresh v118 exposed relocated driver fallback to original configured
libgcc despite a missing selected archive in the relocated tree.
Fix bare compiler-owned libgcc search with dedicated libgcc_prefixes:
active explicit/relocated GCC_EXEC_PREFIX or configured root and
explicit -B prefixes; no ordinary startfile/LIBRARY_PATH fallback.
Other startfile search unchanged; architecture and integer ABI
selection remains strict. Fresh v119 rebuild passes 12 actual driver
links, 24 guests, four MRES packages, 12 incompatible ABI and four
unsupported -r rejections, eight missing archive rejections covering
all four variants with/without LIBRARY_PATH, eight explicit overrides
(-B and GCC_EXEC_PREFIX). Relocated tool selection PASS. 162 alias/ABI
selection and identical assembly controls, 24 invalid-option phase
rejections, 32 mixed architecture guests PASS on both clean builds.

Focused v118 arithmetic/constant tests: 5988 constant cases per arch
PDP6/base/KA10, all pass; v77 78 paired batches (156 guests), SF22080,
DF1344, identity6400 and pool6544 exact observations. v37 272 helper
batches, 8430 direct calls per backend, 20 compiled cells x768 checks;
v43 232 batches, 3510 calls per ABI/backend, all pass with later CPU
KA10/KI10 controls. v40 101 tagged/untagged command checks pass;
v103 32 real links, 64 guest runs, 45 finite rows each pass. These
suites use v118; the v119 driver fix leaves cc1 executable sections
and installed archives unchanged. Both clean builds pass 24 compiled
arithmetic cost cells x257 exact results. Final v119 composed 48
links/96 guests reproduce v114 and v118 DXRs and every section/stack/
timing record byte-identically; 16 natural traces/384 synthetic cost
checks pass. v39 five compiled ABI-selection checks pass. Installed
common core/ctype/FP36/signed DF/heap parity and split/common build,
two-view install, hardlink and missing-member checks pass on v119.

DAIMOS final v119 fresh native/portable INIT and KCORE 4/4 links and
actual SIMH boot, 11/11 mixed KCC/GCC formatter/console probes PASS.
Initial isolated prefix omitted platform headers and then KCC headers;
restore bootstrap headers/runtime, no guest or compiler workaround.
No change to DAIMOS raw72 boundary. Preserve prior unrelated dirty OS
changes. F8 native TEXT/stack/cost savings retained, no target code
change from the driver fix. No production installation, commit, push.

Reconcile F8 source supplement: manifests/
PDP6-GCC-FLOAT-FORMS-20261204-V120.json regenerates byte-identically;
only source_sha256 field differs from V117 (gcc.c). All 85 observed
numeric opcodes have direct samples, but no all-address-class or
assembler-rewrite proof. Keep historical V11 and V117. Task G remains
open: full current source-bound ledger and deployment gate, including
unsupported/disabled/other CPU branches. G-format execution, C++
library, later-CPU physical sign/DF compare discrepancy and full
cross-processor regression remain separate; no noncanonical cast or
comparison contract, no hardware timing or tests. No runtime dispatch.

Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-TASK-F-ACCEPTANCE-20261204-V120.MD.
Next: Task G, current source-based coverage and final bounded audit.

### Task G: initial source inspection and work plan (2026-12-04 v121)

Task F is closed. Task G is a finite supported-domain coverage and
deployment gate, not another full compiler sweep or an ISA extension.
Baseline: GCC HEAD 1966cc54 plus the existing uncommitted F changes;
the retained clean F9 candidate is prefix-v119 in
HOME/tmp/pdp6-task-f9-v118.pEGzwUJV. Preserve the current worktree.
The initial survey below is complete; per-alternative review is not.

#### Current source findings

| Source / evidence | Inspection result and remaining obligation |
| --- | --- |
| `gcc/config/pdp10/pdp10.md` | 8422 lines; 434 define_insn, 97 define_expand, 10 define_peephole, 27 define_peephole2 and one define_insn_and_split (`*extzv_di_mem_low9`). 698 lexical constraint alternatives in define_insn (699 including the split); 25 insn blocks call output_asm_insn. These are candidate counts, not reachable forms. Review unnamed and disabled definitions as well as named patterns, constraints, guards, output alternatives, splits and replacement RTL. |
| `pdp10.c`, `pdp10.h`, `pdp10-cpu-names-v71.h` | 21981 and 2444 lines in C and H; respectively 140 and 4 lexical output_asm_insn sites (MD: 42). `pdp10_override_options`, `TARGET_166_NATIVE`, `TARGET_71BIT`, addressing/model and tuning guards determine profile reachability. Native/base both use CPU_166, but must not be conflated. `pdp10_legitimate_address_p`, `pdp10_legitimize_address`, operand/address printers, move/byte/halfword/bitfield emitters, block expansions and branch/call/return output can introduce distinct forms independently of literal MD templates. Review frame and reorg output, computed mnemonic suffixes, assembly directives and executable literal words too. |
| `pdp10_speed_cost_v6`, `pdp10_operand_cost`, `pdp10_address_cost`, move costs, `pdp6-cost-model-v7.h` and price headers | Native/portable and inline-FP tables added by F; speed adapter is guarded and may return -1 for fallback. Retain the 32 exceptional RTL classifications and eight cost-consumer reviews from V11 where still valid; distinguish complete pattern prices, compositional costs and deliberate heuristics (e.g. branch/constant costs). Revalidate current predicates and context, not only mnemonic samples. |
| `gcc/real.c`, `fold-const.c`, `simplify-rtx.c`, `expr.c`, `config/float-pdp10.h` | F changed folding/representation/conversion paths. Review their effect on the emitted literals and RTL families; reuse F3-F5 exact-result evidence. A literal pool or jump table is not automatically executed code. |
| `libgcc1.s`, raw72 and Type166 assembly includes, `pdp10-softdf*.c`, `abort.asm`, `gcc/libgcc2.c`, `t-none`, `t-pdp10`, `mklibgcc.in` | Four static libgcc variants. Base uses portable DF; explicit 166 uses native DF members; raw72 changes integer helpers independently. Inventory actual selected build sources, preprocessor branches, generated generic helpers, exports/imports, relocations and independently extractable members, including rarely selected helpers. |
| `build.sh`, `freestanding/`, `../kcc/runtime/libc` | Common libraries have KCC source ownership; GCC-specific stdio and ABI wrappers remain local. The retained v119 GCC directory contains 20 target archives: 4 libgcc (56/56/54/54 members for base71/166-71/base72/166-72), 10 native71 optional archives (24 members) and 6 raw72 optional archives (19 members): 263 member instances by DARC header counts, before deduplication. Reconcile all payloads and variants, not just the members extracted by the old benchmark. Exclude host libiberty and duplicate KCC installation views from the GCC archive count; shared code remains in scope. |
| `none.h`, `gcc/gcc.c`, `../das/das.c`, `../daimos-tools/{darc.c,dlink.c,p10run.c}` | Normal GCC assembly uses `-c` (DOBJ), ABI metadata and static selection. DAS has separate encoding, directive/literal processing and layout-sensitive optimizer paths. Inspect `pass1_line`, `pass2_stmt`, `opt_drop_line`, `opt_move_literal_immediate`, jump/skip and memory folds; classify normal object output versus explicitly supported DXR optimization paths. Review relocation, literal pools, indexed XCT and skip barriers; do not assume every DAS optimizer runs on GCC DOBJ output. DLINK final relocation and archive extraction must be included. |
| `../pdp10-testkit/tools/{inventory-p10perf-source-v2.py,audit-pdp6-gcc-price-forms-v8.py,inventory-gcc-pdp6-floating-v117.py}` | Existing collectors count mnemonic occurrences, and audits verify retained execution, price evidence and archive/image replay. Neither enumerates every source alternative or computes the final deployment gate; the V8 audit sets deployment_ready=False unconditionally. Reuse rather than discard these evidence channels. |

Recomputed source SHA256 comparisons: V11 has 77 bound sources, of
which 16 differ (14 GCC, p10run.c and SIMH kx10_cpu.c). V120 has 24
bound sources, all matching. V120 has 240 lexical mnemonic candidates,
158 assembly files, 38 emitted spellings and 85 executed numeric
opcodes with historical direct-sample evidence; it does not establish
all operand/address classes. V11's 928-cell evidence and V120's F
evidence remain historical, not a fresh test of the combined source.
Keep both manifests immutable and reconcile each changed dependency
against its actual evidence. Do not copy old PASS status onto new hashes.

#### Subtasks and acceptance

- [x] G0 - Initial survey and task decomposition (v121). Read current
  backend, build/driver, DAS and audit source, compare source identities,
  inspect installed candidate archive headers, reconcile Task F scope.
  No exhaustive per-branch review or new qualification claimed.
- [x] G1 - Freeze supported profiles and inventory MD (v122, bounded). Define stable IDs
  for all definitions (including unnamed ones), alternatives, guards,
  expanders, splits and peepholes. Extract using MD-aware parsing and
  cross-check generated compiler tables, not only regex counts. Resolve
  base/default versus explicit 166, native71/raw72, D-format, local
  addressing, optimization and tuning selectors. Record other CPUs,
  disabled features and unsupported options with source reasons. Exit:
  all source entries accounted for; no unclassified profile guards.
- [ ] G2 - Review dynamic emission and lowering. Walk every reachable
  MD output/template and C/H emission site, including prologue/epilogue,
  reorg, call/return, byte pointers, packed fields, wide carries, float
  constants, control flow, block copy/fill and generic helper lowering.
  Expand computed mnemonics and distinguish instruction words from
  data/relocation records. Exit: each supported branch maps to finite
  normalized form IDs or an explicitly equivalent reviewed family.
- [x] G3 - Review host DAS and link transformations (v163, bounded compiler-facing domain). Enumerate source
  encoding aliases, pseudoinstructions, executable words and literals,
  optimizer rewrite families with applicability guards, and DOBJ/DARC/
  DXR relocations. Verify final opcode/AC/I/X/Y and destination semantics
  with direct, indexed, indirect, literal and skip/XCT/layout controls.
  Exit: every relevant encoder/rewrite has a source-bound mapping and
  positive/negative evidence or an explicit exclusion by output mode.
- [x] G4 - Review all shipped runtime members (v171a, bounded scope). Enumerate actual four
  libgcc and sixteen optional archives, map member hashes, ABI tags,
  exports/imports, build inputs, instruction and address families, and
  extraction/relocation dependencies. Deduplicate only proven identical
  objects or equivalent reviewed families; include optional stdio, heap,
  math, ctype and FP helpers and GCC/KCC shared primitives. Reuse F,
  D and E qualification. Exit: every member instance mapped, including
  those never extracted by the 928-cell corpus; unused/unsupported
  public domains explicit, no unaccounted instruction-generating body.
- [ ] G5 - Close form, semantic and pricing gaps. Join G1-G4 against
  ordinary fixed forms, special formulas, exceptional RTL and F evidence.
  Normalize opcode/result variant, operand residency, immediate/literal
  vs AC/core, index/indirection depth, overlap/alias, skip/jump outcomes,
  pair/byte pointer boundaries, flags when observable, and variable
  latency domains. Review cost hooks and documented fallback policy;
  size optimization remains primary. Test only missing/changed classes
  using independent oracles, AAP modeled timing and SIMH semantics.
  Fix compiler/assembler bugs before proceeding; add focused regressions.
  Exit: no unresolved supported form or unsupported observed instruction.
- [ ] G6 - Integrate the current source-bound acceptance ledger. Version
  the manifest and audit in pdp10-testkit; bind exact source, compiler,
  DAS/linker, archive, emulator and model identities. Require inventory
  reconciliation, per-form evidence links, exact archive/image replay,
  explicit exclusions and zero unresolved supported entries. Negative
  controls: omitted form/member/rewrite, changed source or tool identity,
  unsupported emitted opcode, wrong ABI/runtime. Replace the historical
  always-false gate only with a computed finite-domain result. Exit:
  reproducible audit PASS and independently failing negative controls.
- [ ] G7 - Final candidate and deployment gate. Reconcile any fixes,
  rebuild privately as needed, verify actual selected tool/archive
  identities and targeted regression/installation controls. Record RAM
  and modeled speed effects where changed. Produce permanent completed
  results in pdp10-doc and update project status. No production install
  until acceptance and explicit deployment decision. No KA10 work until
  G is closed; full cross-CPU sweep remains deferred.

Dependency order: G0 -> G1 -> G2; G3 and G4 can proceed after G1 in
parallel with G2. G5 consumes G2-G4; G6 consumes G5; G7 consumes G6.
Any source fix invalidates affected inventory/evidence entries and loops
back to the relevant subtask. Keep tests in pdp10-testkit (DAIMOS guest
integration tests in daimos-testkit). Begin with G1, not broad new tests.
The v54 7-14 development-day estimate is historical; reassess after G1
reachability classification rather than assuming all candidates reachable.

Exclusions: arbitrary inline assembly, unsupported extended/G-format/
string/hosted/C++ features, later CPU integration, noncanonical cast and
comparison domains outside F, exhaustive numerical enumeration, formal
verification, physical machines and hardware timing claims. Supported
base/native variants share canonical D storage, not necessarily native
instruction sequences. DAIMOS remains native71; no raw72 OS promise.
Coverage requires finite reviewed forms, not every possible C program.

Planning only: no compiler, runtime, DAS, test or installation changes;
no new guest executions. DAIMOS PROJECT-STATE already records G open.
The working plan stays here until individual qualification results are
complete; permanent documentation is updated on completion.

#### G1 result (2026-12-04 v122)

Completed the structural MD inventory and direct profile-guard
classification for the current supported bare local small D-format
domain. All 575 top-level definitions accounted for, including six
metadata definitions, unnamed instructions and the implicit split.
The actual v119 genoutput and gencodes regenerate insn-output.c and
insn-codes.h byte-identically. All 570 generated rows reconcile in
order, operand and alternative counts; all 220 named codes agree.
There are 693 explicit instruction constraint alternatives (five
additional expansion alternatives) and 16 implicit output paths,
including the old-style peepholes: 709 output paths total. 584 remain
candidates and 125 are excluded by their enclosing guards.

64 initialized cc1 states match the two architecture, two integer
ABI, eight implicit/explicit tuning and two size/nonsize profiles.
The implicit tune must not be conflated with explicit -mtune=166:
the speed predicate distinguishes the NULL tune name in base mode.
355 source definitions have true guards throughout the profile grid,
127 are conditional/profile-specific, 87 are excluded throughout
(including ten literal-disabled definitions). Ten attribute profile
predicates and seven contextual attribute expressions retained.
66 context-dependent guard atoms remain deliberately unevaluated;
no unresolved direct architecture/tune/bare/size/speed guard atoms.
An enabled guard does not prove a realizable RTL operand alternative.
G2 must resolve the dynamic action branches and G5 must qualify
operand/address reachability and semantics. Non-small code models,
extended, G-format, hosted and later-CPU execution are outside this
bounded ledger; non-small local overrides have not been qualified.

Tool: pdp10-testkit/tools/inventory-gcc-pdp6-md-v122.py (registered
manual). Manifest: PDP6-GCC-MD-INVENTORY-20261204-V122.json. Ten bound
source identities; compiler and generator SHA256 identities recorded.
Three deliberately invalid generated table controls (omitted row,
altered alternatives, stale unnamed location) rejected. Ownership
audit: 761 scripts, zero issues. Two complete independent manifest
generations are byte-identical. Manifest SHA256:
79273530f0488fb3e4e70558a49ce1b6828d8608655251828cb4eada16e82e4e.
Evidence: HOME/tmp/gcc-task-g1-v122.nY1BZWAy.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MD-INVENTORY-20261204-V122.MD.
No compiler/runtime/assembler code or installed tool change; no guest
sweep. G1 complete for inventory and direct guard classification only;
G2-G7 and deployment remain open. Next G2: enumerate dynamic emission
families using the v122 definition/alternative IDs; G3/G4 can proceed
independently on this same baseline.

#### G2 interim result (2026-12-04 v123)

- [x] G2.1: reconcile static output templates and inventory all dynamic
  output and lowering roots. 394 static paths, 640 instruction-template
  occurrences, one split sentinel and four empty/comment-only paths.
  The static corpus contains 23 operand-value literals and one POINT
  byte-pointer literal, not executable literal code. Resolve comparison
  suffixes from the actual six-condition predicate and printer; JCRY0
  is the fixed-AC JFCL alias, not a missing mnemonic.
- [x] G2.2: resolve dynamic output and helper families (closed at the
  MD template-family level in v128; see final subsection below).
  Initial v123 checkpoint: 52 of 119 dynamic
  roots reviewed, covering 66 of 190 alternative paths and 117 branch
  sequences. Reviewed: local addresses, calls and return, subreg word
  transfer, DF pair overlap, BLT setup, direct signed division, unsigned
  comparisons, integer extension/truncation, nested constant addition,
  stack adjustment, shift combinations and four old-style peepholes.
  67 roots / 124 paths remain unresolved. The 394 static and 66 reviewed
  dynamic paths yield 407 template families and 187 mnemonic spellings
  (186 opcode numbers). These are not operand-instantiated form counts.
- [ ] G2.3: review lowering and non-MD output. All original 106 candidate
  generated lowering functions (82 expanders, 23 peephole2, one split)
  have exact genemit bodies and call expressions recorded. After the
  v131 POP repair, all 104 surviving roots are source-family mapped
  (v132); transitive generic lowering and semantic obligations remain.
  Retained insn-emit.c regenerated byte-identically. Queue 147 direct output calls
  (143 C, four H; includes asm_fprintf) and 254 stream/label/data writer
  calls for reachability and semantic classification. These counts include
  diagnostics, inactive branches and noninstruction output.

Actual staged host DAS encodes all 187 spellings to the expected full
36-bit words at one direct numeric probe operand each. JCRY0 fixed
AC=04; 14 supported SF spellings carry the DAS historical strict-base
flag, which is not an authoritative Type166 exclusion. No semantic
execution, all-address-class or rewrite qualification claimed by this
probe. Six negative controls reject omitted/duplicate paths, unknown
mnemonic, unknown literal payload and unknown suffix operand. Two full
manifest runs byte-identical; ownership audit 762 scripts, zero issues.
Manifest: pdp10-testkit/manifests/PDP6-GCC-EMISSION-20261204-V123.json.
Tool: pdp10-testkit/tools/inventory-gcc-pdp6-emission-v123.py.
SHA256: 5f03ce24ad29ccb0a4501e75a9a7ab62f44f3d3395927c075722df1180126cf1.
Evidence: HOME/tmp/gcc-task-g2-v123.rGWcBHQT.
Permanent G2.1 result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EMISSION-20261204-V123.MD.
G2 remains open. Next review the 67 unresolved dynamic roots, starting
with the shared byte/halfword/bitfield emitters, then wide arithmetic,
pointer adjustment and conditional control. Continue with lowering and
direct output review; G3/G4 can proceed independently. No compiler or
assembler implementation change, guest sweep or production installation.

#### G2.2 byte/halfword/bitfield review (2026-12-04 v124)

Completed the next bounded dynamic-emission subset: 34 additional MD
roots / 38 alternatives, through 16 shared helper families and 87
parameterized branch descriptions. The source-bound supplement records
132 output/helper/format sink expressions mapped to branch IDs and 21
additional direct printer/label calls. It retains exact C helper bodies,
operand adaptations, guarded alternatives, abort/decline dispositions,
computed halfword mnemonic stems, local POINT data and bounded IBP
repetitions. The exact16 packed logical pointer path emits a 16-bit
stream, including scratch saves/restores, selector dispatch and a
native-pointer branch. Do not equate this path with one LDB/DPB.

The staged DAS word-encoding probe accepts all 36 spellings in this
subset, five additional to V123 (CAIE, HLLE, HRLE, IDPB, ILDB). The
halfword generator's spelling envelope is conservative, not a proof
that each combination is realizable. Across V123/V124: 192 distinct
spellings / 191 numeric opcodes. An exhaustive local POINT data-word
probe passes all 666 valid (size,position) pairs, each with a direct
and indexed numeric address, 1332 cases. Compare all 36 bits of the
literal words and the referencing instruction placeholders; relocation
target linkage and instruction execution remain G3/G5 work.

G2.2 now 86/119 dynamic roots and 104/190 alternatives reviewed;
33 roots / 86 alternatives remain. Across the static and reviewed
dynamic paths, 498/584 have a template/family mapping. G2.3 remains
open. Next review the residual word/pair move and integer arithmetic
emitters, wide carries/shifts, pointer adjustment and conditional
control families. G5 must verify metadata-sensitive addressing,
operand feasibility, scratch/overlap, extension and bitstream semantics.
No new compiler bug established by these encoding tests; no compiler,
assembler, runtime, installation or guest execution change.

Tool: pdp10-testkit/tools/inventory-gcc-pdp6-bitfield-emission-v124.py.
Manifest: pdp10-testkit/manifests/PDP6-GCC-BITFIELD-EMISSION-20261204-V124.json.
SHA256: 15afb5bb6cefe16c47cf840fb8600af945816866488e1c277fdd2993ce87b9ee.
Two complete independent generations byte-identical; ownership audit
763 scripts, zero issues. Evidence: HOME/tmp/gcc-task-g2-v124.0ScogZNk.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BITFIELD-EMISSION-20261204-V124.MD.
V122/V123 unchanged. source_complete=false, deployment_ready=false.

#### G2.2 integer arithmetic and pair movement (2026-12-04 v125)

Nine additional MD roots / 44 alternative paths reviewed, including
movsi_nocache, movdi, addsi3, native71 add/subtract, raw72 subtract and
multiply, and native71 wide left/right shifts. Four C helper bodies,
39 helper branch descriptions, 30 MD branch descriptions and 65
mapped helper sink expressions retained. Native71 CRY1 and replicated
sign repair remain distinct from raw72 CRY0 and full low-word payload.
Portable versus native166 subtraction, same/distinct pair, dead-word
suppression with volatile protection, packed-field byte extraction,
minimum-value MUL paths, and constant/variable shift forms retained.
The cache-only inline constant and later-CPU branches are excluded
within the V122 domain. Actual staged DAS encodes 39 spellings, five
new relative to V123/V124: ADDM, HRLOI, HRROI, SETOM, TLZE. Combined
envelope: 197 spellings / 196 numeric opcode fields.

Focused existing independent physical-word oracle replay at -O2:
native71 carry and shifts/rotations; raw72 arithmetic and shifts;
base/native166 on AAP and SIMH. 16/16 guest cells PASS. Exact tool,
fixture and assembly hashes retained. This is not a full matrix or
an exhaustive operand/cost qualification. No compiler implementation
change or installation. Three negative inventory controls reject
omitted/duplicate root and missing wide template. Two independent
inventory generations byte-identical; ownership audit 765 scripts,
zero issues.

G2.2 now 95/119 roots and 148/190 alternatives; 24 roots / 42 paths
remain, or 542/584 static+dynamic candidate paths mapped. Next review
pointer adjustment and shared conditional-control emitters. Prioritize
investigating the negative memory-alternative constant ADJBP emitter's
fixed host buffer and count bounds: source inspection raises a concern,
but no supported C reachability witness or failure was established.
Do not classify that branch as safe or close G2.2 until reviewed.
G2.3 and G3-G7 remain open.

Tool: pdp10-testkit/tools/inventory-gcc-pdp6-arithmetic-emission-v125.py.
Replay: pdp10-testkit/tools/test-gcc-pdp6-arithmetic-emission-v125.py.
Manifests: PDP6-GCC-ARITHMETIC-EMISSION-20261204-V125.json and
PDP6-GCC-ARITHMETIC-REPLAY-20261204-V125.json in pdp10-testkit/manifests.
Inventory SHA256: 9cede124ea6a86584d4fdaeaba4e556149d66a7696b46d9ef36d9d123fd155ba.
Replay SHA256: 82739215a5383a1c25ba2266cea07f11803f6838af9007dc7113827669ff946a.
Evidence: HOME/tmp/gcc-task-g2-v125.U4owyi8C.
Permanent bounded result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ARITHMETIC-EMISSION-20261204-V125.MD.
V122-V124 unchanged. source_complete=false, deployment_ready=false.

#### G2.2 ADJBP repair and source-family rebase (2026-12-04 v127)

- [x] Repair the two pre-KL10 raw constant adjustment emitters. Remove
  count-dependent host string construction, reload memory destinations
  into an index AC before changing SP, and use full-word counts where
  required. Replace reverse IBP searches with direct P/S predecessor
  arithmetic, using a bounded remainder loop and preserving the other
  local pointer fields. Keep signed negative counters and correct
  relative control displacements and length attributes. The first
  v126 candidate failed raw boundary checks; v127 replaces it rather
  than dropping the cases. No assembler/emulator modification.
  For valid in-word P/S, negative adjustments use local Y modulo 2^18;
  positive raw IBP retains actual Type166 carry semantics at wrap.
  No equivalence to later-CPU ADJBP at raw wrap is asserted for positive
  counts. Negative constant emission is 24/25 instruction words plus
  literals, with three saved stack words, independent of magnitude;
  minus-one 19/20 words plus literals, two saved stack words. Positive
  5/6 words plus a literal for counts outside the immediate field.
- [x] Fresh private v127 build. Direct tests instantiate actual generated
  templates: 1629 cases on each of AAP and SIMH, all pass, including
  all 666 valid in-word P/S pairs at two negative counts, actual raw
  positive wrap behavior, full-width positive count, AC0/SP preservation.
  Existing C pointer torture guard 12/12 PASS (base/native166, AAP/SIMH,
  O0/O2/Os). That guard does not instantiate the repaired negative raw
  pattern; supported C reachability and actual reload witness remain
  unestablished. Direct template tests are not a full RTL replay.
- [x] Re-run G1: 575 stable IDs, 570 generated rows, all 64 actual
  initialized profiles unchanged. Exactly two MD definitions changed;
  other 573 identical modulo generated source locations. insn-codes.h
  and insn-emit.c byte-identical to v119. Remove two alternatives;
  393 static paths, 189 dynamic paths, 582 total. Reviewed dynamic
  96/119 roots and 150/189 alternatives; 543/582 total paths mapped.
  Repair 17 spelling encodings PASS, one additional CAIG. Earlier
  semantic execution evidence remains historical, not a v127 replay.
  Two source-family rebase generations byte-identical.

G2.2 remains open: 23 dynamic roots / 39 alternatives (conditional
control); check the raw dynamic ADJBP nonpositive-count guard/caller
domain before final source completeness. No negative dynamic C failure
was established here. G2.3/G3-G7 remain open. No production installation,
commit or DAIMOS source change. V122-V125 retained unchanged.
Tools: pdp10-testkit/tools/test-gcc-pdp6-adjbp-v127.py and
rebase-gcc-pdp6-md-v127.py. Manifests in pdp10-testkit/manifests:
PDP6-GCC-MD-INVENTORY-20261204-V127.json,
PDP6-GCC-MD-REBASE-20261204-V127.json,
PDP6-GCC-ADJBP-REPLAY-20261204-V127.json.
Rebase SHA256: 82900972527936e5aca9e7d3e65443c1c81d7185fc65bf53e5c983709a9c1f5e.
Private evidence: HOME/tmp/gcc-task-g2-v127.ulMUZtgB; failed predecessor
candidate retained at HOME/tmp/gcc-task-g2-v126.ShCr7Qvw.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ADJBP-REPAIR-20261204-V127.MD.
Ownership audit: 767 scripts, zero issues.

#### G2.2 signed dynamic ADJBP and conditional-control closure (2026-12-04 v128)

- [x] A C witness with runtime negative displacement from a constant
  packed logical exact16 array interior reaches the raw dynamic ADJBP
  fallback. v127 incorrectly treats negative displacement as zero;
  exact registered witness fails on both AAP and SIMH. The repaired
  raw dynamic pattern accepts signed counts, dispatches positive/zero/
  negative, reuses the bounded v127 P/S predecessor calculation and
  keeps the original earlyclobber index-AC result constraints. It
  preserves count AC, AC0, SP and local pointer fields on negative
  adjustment; positive IBP retains Type166 raw address-wrap semantics.
  Code size 7 -> 30 instruction words plus literals; one saved stack
  word positive/zero, three negative; no permanent writable storage.
  Negative cost is still linear in displacement magnitude. This is a
  correctness repair, not a size/speed optimum.
- [x] Fresh private v128 build. Dynamic generated-template cases
  3407/3407 per emulator (6814 total), including all 666 valid P/S
  pairs at both signs and zero, literal and stack-relative source,
  count preservation, scratch and stack integrity. Actual C exact16
  witness 12/12 native71 cells PASS, base/native166 AAP/SIMH O0/O2/Os;
  emitted raw signed pattern required. Additional workspace-provided
  exact32/native71/raw72 and exact16/raw72 replay 36/36 PASS, source,
  tool, assembly and logs independently checked, tests registered.
  v127 constant template replay 1629/1629 per emulator and C guard
  12/12 PASS on v128. No general cross-CPU sweep.
- [x] Review all remaining 23 dynamic conditional roots / 39 paths:
  45 root branch descriptions, four shared output helpers with 40
  branch descriptions, ten supporting routines. Record skip reversal,
  CAI operand exchange, immediate vs literal masks/range bounds,
  signed/float comparison families, conditional increment/decrement,
  label-following and cycle-guarded final_scan_insn continuation.
  Generic cbranchsi comparison predicate is wider than the six
  conditions accepted by the target printer: unsigned sign-flip
  lowering and absence of unsupported condition codes remain G2.3/G5
  reachability obligations. No full semantic proof claimed.
- [x] Actual DAS 73 subset spelling encodings PASS, 23 additional to
  v127. Combined conservative envelope 221 names / 220 numeric
  opcode fields. Comparison and live-loop-label guest replay 16/16;
  cyclic goto compile/assemble 4/4 (do not execute infinite loop).
- [x] Regenerated G1: 575 IDs, 570 generated rows, all 64 profile
  states unchanged. Only the raw dynamic ADJBP MD definition changed
  relative to v127; generated instruction codes and lowering unchanged.
  Rebased prior static and dynamic source-family ledger: 393 static
  and 189 dynamic paths, all 119 dynamic roots mapped. 582/582
  candidate output paths. Two control ledger generations identical.

G2.2 CLOSED within the bare local small canonical D MD template-family
scope; G2.3 remains open (106 generated lowering roots, shared helpers,
147 direct and 254 stream/label/data writer sites). G3-G7 remain open.
Prior execution evidence remains historical unless replayed on v128.
source_complete=false, deployment_ready=false. No production install,
commit, assembler/emulator or DAIMOS source change.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-control-emission-v128.py,
test-gcc-pdp6-dynamic-adjbp-v128.py, test-gcc-pdp6-control-emission-v128.py,
test-gcc-pdp6-signed-adjbp-abi-v128.py. Versioned MD inventory, control
ledger, constant/dynamic/ABI and control guard replays in manifests.
Control SHA256: 9474702828569fe7664baa76133f39c39316004ac2da4bef026fc05939a1c128.
Private cc1 SHA256: 3281f1a8a6a818ca66c824d80ec08303812bfc1dc9d4bf6637c1f1d2ea049e1b.
Evidence: HOME/tmp/gcc-task-g2-v128.0oC6701s.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONTROL-EMISSION-20261204-V128.MD.

#### G2.3 comparison and conditional peephole lowering (2026-12-04 v129)

Reviewed 29 of 106 candidate generated lowering roots at the source
constructor level: ten setcc expanders, three compare-state expanders,
ten bcc expanders and six conditional/unconditional increment/decrement
peephole2 rules. 38 branch descriptions, nine supporting C function
bodies and links to 38 conservative downstream output families.
Exact generated bodies and IDs reconciled with V123 and V128; actual
genemit regeneration byte-identical. No compiler implementation change.

Generated insn-opinit.c dispatches the ten relation codes via setcc
and bcc expanders and SI/SF/DF compare-state setup. No combined cbranch
optab handler is installed. Unsigned expanders construct signed RTL
relations after XOR of bit 35 in both operands; constants fold, other
operands use xorsi3. DF zero retains compare state, nonzero DF uses
__cmpdf2 on pre-KI10, later DF subtract excluded. bne's DI helper
returns zero. DF setcc FAIL path delegates to generic expansion.
Conditional peepholes preserve the updated value, branch target and
relation; copy forms require nonzero destination AC. Local pointer
ordering has distinct sign/position transformation from unsigned scalar
ordering. Generic cbranchsi predicate accepts more conditions than the
printer; the reviewed source routes and observed final RTL are consistent
with the six supported codes, but generic optimizer-wide absence of
unsupported conditions remains unproved (G2.3/G5). Downstream family
links are conservative, not exhaustive reachability assertions.

Independent host integer oracle: 121 ordered pairs of 36-bit values,
both signed/unsigned materialized and branch masks, all six relations.
16 compiler cells x AAP/SIMH = 32/32 guest PASS on retained v128
(base/native166, native71/raw72, O0/O1/O2/Os). 340 final cbranchsi
occurrences in machine RTL dumps, exact counts reconciled: EQ 64,
NE 72, LT 40, LE 60, GT 40, GE 64. No unsupported observed code.
Three inventory negative controls reject omitted/duplicate roots and
missing sign flip. Two inventory generations byte-identical.

G2.3 remains open: 77 lowering roots still to review at this level,
plus the non-MD writer inventory (147 direct and 254 stream sites,
overlapping with already reviewed helpers). Next group: movement,
packed fields and pointer construction, then arithmetic/FP and frame/
call/stack/block lowering. G3-G7 remain open. No new compiler defect
established. Earlier semantic evidence stays historical where not replayed.
source_complete=false, deployment_ready=false. No install or commit.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-compare-lowering-v129.py
and test-gcc-pdp6-compare-lowering-v129.py. Manifests in testkit:
PDP6-GCC-COMPARE-LOWERING-20261204-V129.json,
PDP6-GCC-COMPARE-LOWERING-REPLAY-20261204-V129.json.
Inventory SHA256: 8019e2e92ef53f771a19f3eeabe45de4e71f773c4c0397a62d34103b249445b8.
Replay SHA256: d235bb6006a7b5f9ea03485d393118e9ff0242c020608faa1d535f60ce37c0b1.
Evidence: HOME/tmp/gcc-task-g23-v129.iYPAJUyq.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMPARE-LOWERING-20261204-V129.MD.
Ownership audit: 773 scripts, zero issues.

#### G2.3 movement and packed-field lowering (2026-12-04 v130)

20 additional source-constructor roots mapped (10 expanders, one
split, nine peephole2), 39 branch descriptions, 18 supporting C
function bodies, 59 candidate downstream output families and 15
generic expr.c pointer-construction call sites. Cumulative 49/106
lowering roots; 57 remain. Exact generated bodies and current MD
identities retained, genemit regeneration byte-identical.

Preserve packed parameter field positions before CSE, signed versus
unsigned extracts, full-word versus partial insertion, native71
truncation sign reconstruction and pair overlap ordering. Distinguish
constant logical S=1 pointers, runtime selector dispatch, native
typed byte pointers and raw signed ADJBP. Typed adjustment uses
explicit RTL loops or quotient/remainder and IBP, not the hidden
raw fallback. Local symbolic Y adjustment preserves pointer fields.
Short16 C-unit scaling differs from short18 element scaling.

Focused native71 replay of five existing fixtures (packed convert,
packed by-value extract, indexed physical bitfields, packed physical
pointer words, short16 scaling): 30/30 compiler cells, 60/60 guest
checks PASS, base/native166 AAP/SIMH O0/O2/Os on v128. Preliminary
failures were harness errors (startup duplicate __test_exit and
missing support/gcc and support/common include paths); accepted
replay corrects the harness without changing the fixtures or GCC.
Three inventory negative controls reject omitted/duplicate roots
and unknown output family. Two inventory generations identical.

Semantic questions remain explicitly open: prioritize POP combines
(547/548) for temporary liveness, destination/address alias and
observable left-half update; check scalar-slot whole-word store
invariants (436/439), assignment-combine liveness/alias (541/542/
544/545), split pair MEM metadata and volatility (448/450), typed
full-word pointer ADD at raw address wrap, and constant ADJBP fold
count narrowing. No new compiler failure established by the current
replay. Source family mapping is not semantic equivalence. Investigate
possible POP defects before advancing to arithmetic lowering.
The 147 direct/254 other stream-writer inventory remains open.
G2.3/G3-G7 open; source_complete=false, deployment_ready=false.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-movement-lowering-v130.py
and test-gcc-pdp6-movement-lowering-v130.py. Manifests in testkit:
PDP6-GCC-MOVEMENT-LOWERING-20261204-V130.json,
PDP6-GCC-MOVEMENT-LOWERING-REPLAY-20261204-V130.json.
Inventory SHA256: 1064ca2c6be31b08ffc9699a409c130989ed5d005153985d37ac8dfbd678d03c.
Replay SHA256: 534f637145dc30e7ea83cadf7a800a1c99ca9c6992a51801892180356eab8bce.
Evidence: HOME/tmp/gcc-task-g23-v130.Q6SmizGi.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MOVEMENT-LOWERING-20261204-V130.MD.
Ownership audit: 775 scripts, zero issues. No install or commit.

#### G2.3 invalid scalar POP repair (2026-12-04 v131)

Reproduced both incorrect ordinary pointer decrement and loss of a
live loaded value through supported C at -Os, on AAP and SIMH. The
local PDP-6 POP updates both halves of a pushdown pointer, not a
scalar address, and may signal pushdown overflow. The old three-SET
peephole also discarded the load temporary without proving it dead.
Remove the two invalid SI/SF combines and their two recognition
patterns, rather than guard only the liveness symptom. Genuine
stack POP and the existing stack adjustment mechanisms remain.
No additional runtime helper or permanent writable storage.

Fresh private v131 build: all three isolated old-compiler negative
controls reproduce on both emulators (6/6). New compiler passes
32/32 guest checks (base/native166, native71/raw72, AAP/SIMH,
O0/O1/O2/Os). Packed-pointer stack guard passes 4/4; four actual
POP 17 instructions in each of two compiled size-mode fixtures.
No general-register POP in the new regression assembly. The
ordinary load/copy/decrement needs three words rather than one;
this is necessary for correctness, not a size optimization.

G1 refreshed: exactly four definitions removed, 571 surviving
definitions and 566 generated rows; all 64 actual profile states
unchanged. Stable ID mapping verifies all 132 surviving dynamic
output bodies and 123 generated lowering bodies byte-identical
under renumbering (including excluded definitions). G2.2 remains
mapped at 580/580 paths (391 static, 189 dynamic, 119 dynamic roots).
G2.3 now 47/104 reviewed surviving roots, 57 remaining. The two
removed lowering roots were already included in v130's 49/106.
Old ledgers are immutable; execution evidence is historical unless
replayed on v131. Two rebase runs identical; two negative controls
reject omitted survivor and retained invalid pattern.

Next: investigate remaining v130 semantic obligations (scalar-slot
stores, assignment combines, pair metadata, typed pointer wrap,
constant ADJBP count narrowing), prioritizing actual compiler bugs;
then continue arithmetic lowering. Non-MD writers and G3-G7 open.
source_complete=false, deployment_ready=false. No production install,
commit or DAIMOS source change.

Tools: pdp10-testkit/tools/rebase-gcc-pdp6-pop-v131.py and
test-gcc-pdp6-pop-scalar-v131.py. Regression:
tests/semantic/regression/gcc-pdp6-pop-scalar-decrement-v131.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V131.json,
PDP6-GCC-POP-REBASE-20261204-V131.json,
PDP6-GCC-POP-REPLAY-20261204-V131.json.
Rebase SHA256: 04eed4a537649a96fd44d72d11383f797259f1ae2dbe70bc7cd4aa1f71fed8ff.
Evidence: HOME/tmp/gcc-task-pop-v131.7Yg0QHs7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-POP-REPAIR-20261204-V131.MD.
Ownership audit: 777 scripts, zero issues.

#### G2.3 remaining generated lowering roots (2026-12-04 v132)

All 57 remaining surviving roots mapped: 17 integer/logical, 10 shift
and rotate, 10 FP, two block, five control/call, five frame, and eight
peephole2 roots. Cumulative 104/104 after removal of two invalid scalar
POP rules in v131. 86 branch descriptions, 21 shared helper bodies,
105 distinct candidate output families. Stable-ID code-map reconciliation
with the actual v131 generated C, source and binary identities; genemit
regeneration byte-identical. Direct runtime symbol edges distinguished
from generic FAIL/fallback paths and excluded later-CPU branches.

Integer lowering retains the native71/raw72 distinction, signed Type166
division and low-word product canonicalization, and unsigned divide
one/positive/general routes. Shift lowering distinguishes native71 pair
sign copies, raw72 sign fill and variable negative hardware counts.
Canonical D-format conversions use bare libgcc helpers; pre-KI10 DFSC
declines and needs a generic fallback trace if selected. Block transfers
retain exact byte-copy loops versus local whole-word BLT and scalar/seed
clear policy. Calls, casesi absolute table dispatch, genuine frame PUSH/
POP, fixed/BLT register saves, return-address relocation and dynamic/
constant ADJSP are mapped separately.

Focused v131 replay of eleven existing fixtures/generators: 68/68
compiler cells, 136/136 guest checks (72 native71, 64 raw72), base/
native166, AAP/SIMH, O2/Os. No compiler implementation change or new
failure established in this replay. Two inventory generations identical;
three negative controls reject omitted/duplicate roots and the removed
scalar POP output family. Earlier evidence stays historical where not
replayed. This is not exhaustive execution coverage of each constructor.

Outstanding obligations: legacy BLT peephole (old code 543) requires
dataflow, liveness, volatility and overlap proof, not just address
adjacency; AOS/SOS copy combines need address/interference checks;
raw72 constant ASHR mask has signed host shift concerns. Preserve the
remaining v130 obligations and generic condition-code reachability.
Review non-MD writers and transitive generic lowering next (147 direct
and 254 stream sites, overlapping earlier helpers). G2.3/G3-G7 open;
source_complete=false, deployment_ready=false. No install or commit.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-remaining-lowering-v132.py
and test-gcc-pdp6-remaining-lowering-v132.py. Manifests in testkit:
PDP6-GCC-REMAINING-LOWERING-20261204-V132.json,
PDP6-GCC-REMAINING-LOWERING-REPLAY-20261204-V132.json.
Inventory SHA256: 7f63f9e3a3361c43b3b2acd36df66e0720d2fe63483473e379e503c8c2e44bdd.
Replay SHA256: 49fb526795898c6201fdeffafbce7676f6cde29896dcb27731563085ad81307c.
Evidence: HOME/tmp/gcc-task-g23-v132.Ai0MulQC.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REMAINING-LOWERING-20261204-V132.MD.
The two tools added by this checkpoint are registered. The separate
POP-focused v132 work is now reconciled below; its five frame roots
overlap this ledger and must not be added to the 104-root count.

#### G2.3 priority POP and frame audit (2026-12-04 v132)

- [x] Independently replay the v131 scalar POP removal: three original
  C witnesses fail as expected on both models (6/6 negative controls),
  repaired scalar cases 32/32 and packed scratch-stack guards 4/4 PASS.
  All 21 compilation cells reproduce identical assembly and results;
  final RTL dumps match after removing only host addresses from block
  notes. Original and replay raw RTL hashes retained separately.
- [x] Qualify genuine frame POP independently of the scratch-stack
  guards. Ordinary C functions keep one through four values across a
  call; assembly caller checks results, all AC10..16 sentinels, and
  the entire 36-bit SP. 20 configurations, 40/40 guest checks PASS,
  base/native166, both ABIs, O0/O1/O2/Os and Os with explicit frame
  pointer. 52 actual frame POP instructions across compiled fixtures.
  Pure one-word saves use PUSH/POP at O1/O2/Os; two/three-word saves
  at Os, fixed slots at O1/O2; four-word runs use BLT in optimized
  default-frame cases. FP saved first and restored last. Existing
  optimized true-stack paths remain intact.
- [x] Source review of prologue, epilogue, sibcall_epilogue,
  allocate_stack, ADJSP: 13 branch descriptions, 16 helper bodies,
  13 candidate output families. Six live MD POP/POPJ families, two
  direct C scratch POP sites, and profiling register POP macro mapped.
  True POP operand requires MEM:SI POST_DEC of actual SP in the local
  profile. No surviving scalar POP peephole. The profiler hook is empty;
  no profiling runtime qualification. PUSH combine restricted to real
  SP; generic SP-specific RTL/alias domain remains to review.
- [x] Dynamic VLA aggregate/argument and split sibling-call guards:
  16/16 compiler configurations, 32/32 guest checks PASS, both ABIs,
  base/native166, O2/Os, both models. 16 dynamic stack-adjust and 12
  O2 sibling-call final RTL occurrences; Os does not select sibling
  calls for this fixture. Initial native71 link failure was missing
  libc at the runner's conventional path, not guest failure. Isolated
  v132 prefix copies v131 and provides lib/libc.a as a relative alias
  of the existing native71 freestanding archive. Record both archive
  hashes. Original prefix unchanged. Native71 runner lookup layout
  remains an integration obligation for G3/G4.

Raw register-count ADJSP replicates the count's right half and adds.
For negative counts, carry from the right half gives the wrong left
half even for an in-range stack. Current identified runtime callers
allocate nonnegative word counts; constant negative frame adjustment
uses SUB. No supported C negative-register witness established.
Prove the full producer domain or repair and qualify before G5 closure.

The separate remaining-lowering v132 ledger appeared during this audit.
Verified its parent/source identities, compiler and replay hashes, and
104 stable root IDs; the five overlapping roots match current codes,
MD hashes and generated-body hashes. The 52/104 subtotal in the stack
ledger is based on v131; the union is 104/104, not 109. Do not count
overlapping execution as additional coverage of distinct roots.
G2.3 remains open for non-MD writers, generic transitive lowering and
semantic obligations. No compiler implementation change in this audit,
production install or commit. Ownership audit: 782 scripts, zero issues.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-stack-lowering-v132.py,
test-gcc-pdp6-pop-frame-v132.py, test-gcc-pdp6-stack-lowering-v132.py.
New frame fixture: tests/semantic/regression/gcc-pdp6-pop-frame-v132.c.
Manifests: PDP6-GCC-STACK-LOWERING-20261204-V132.json,
PDP6-GCC-POP-FRAME-REPLAY-20261204-V132.json,
PDP6-GCC-POP-SCALAR-REPLAY-20261204-V132.json,
PDP6-GCC-STACK-LOWERING-REPLAY-20261204-V132.json.
Inventory SHA256: 4d477a8e44db7fc297d52f2a2dfc94e2e057640ca280b66cfbb48160142d5d13.
Evidence: HOME/tmp/gcc-task-pop-v132.EUmgohxy.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-POP-FRAME-AUDIT-20261204-V132.MD.

#### G2.3 stack-adjustment domain and obsolete repack removal (2026-12-04 v133)

ADJSP source audit: four actual pdp10_gen_stack_adjust callers. Frame
prologue/epilogue supply positive/negative constants. allocate_stack
and variable-sized outgoing argument allocation supply nonnegative
word counts for valid allocations within local stack capacity. Generic
stack restoration moves a previously saved SP, not a negative runtime
adjustment. No supported C negative register-count producer identified.
Retain this bounded domain, not arbitrary signed raw ADJSP correctness.
Independent arithmetic control: SP 777000,,001000, count -1, current
replicated-half ADD gives 777000,,000777; correct within-stack decrement
gives 776777,,000777. Revisit if a new lowering introduces such counts.

Removed obsolete aggregate-repack BLT peephole (stable ID
define_peephole2:a3dd9e4b51b925fc, v131 code 541 / original 543)
and four late word-repack recognizers plus seven associated helpers.
The v60s get_inner_reference repair already retains physical BLKmode
for complete aligned aggregate subobjects. The removed transformations
were insufficiently constrained by shape/address adjacency, without
general dataflow, liveness, volatility or overlap equivalence. Removal
is source-level cleanup of an obsolete workaround, not a newly reproduced
C miscompilation. Normal BLT expansion, clobber and aggregate repair
remain; no speculative guard added to the old transformations.

Fresh private v133 build: seven fixtures including original v60s,
nested copy, struct local/array copies, register record, BLT crossover,
new volatile two-word aggregate/self-copy/sentinel oracle. 84/84 cells
byte-identical assembly versus v131 (base/native166, both ABIs,
O0/O2/Os), 168/168 AAP/SIMH guest checks PASS. 502 BLT occurrences
remain; all 20 target archives byte-identical. No sampled target
instruction or storage regression. Native71 test prefix uses the existing
freestanding libc alias as in v132; production prefix unchanged.

Rebase: exactly one MD definition removed; 570 surviving definitions,
565 generated rows, all 64 actual profile states identical. 132 dynamic
output bodies and 122 generated lowering bodies (including excluded
roots), 63 previously reviewed C helper bodies unchanged. 391 static
and 189 dynamic output paths remain mapped, 103/103 surviving generated
lowering roots mapped. Two rebase generations byte-identical; omitted
survivor and retained-repack negative controls rejected. Earlier execution
evidence historical where not replayed. Ownership audit 784 scripts,
zero issues. No commit, production install or DAIMOS source change.

Next: AOS/SOS copy interference and raw72/native71 shift-mask host UB
review; reconcile non-MD writer and transitive lowering inventory.
G2.3/G3-G7 remain open; source_complete=false, deployment_ready=false.

Tools: pdp10-testkit/tools/rebase-gcc-pdp6-repack-v133.py and
test-gcc-pdp6-repack-removal-v133.py. New test source:
tests/semantic/regression/gcc-pdp6-aggregate-copy-v133.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V133.json,
PDP6-GCC-REPACK-REBASE-20261204-V133.json,
PDP6-GCC-REPACK-REPLAY-20261204-V133.json.
Rebase SHA256: 38c64bf6352fa7d3e7c8f95a16ab895d336046dbe9bc70fadfaf93896d030e20.
Evidence: HOME/tmp/gcc-task-repack-v133.GoyqeMvq.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REPACK-REMOVAL-20261204-V133.MD.

#### G2.3 AOS/SOS clamp and shift-mask repair (2026-12-04 v134)

Four legacy AOS/SOS min/max peepholes accepted all constants because
their range predicate used OR rather than AND. Templates support
only -1, 0, 1. Supported C ++*p followed by max(value,5) generated
AOSGE/SETO and returned 1 for input 0 instead of 5; memory became 1.
Reproduced expected guest failure on both AAP and SIMH with v133.
Correct all four range guards. Keep valid small-constant fusions and
the previously qualified live-result/retarget AOS/SOS optimization.

Four sequential update/compare peephole2 rules now explicitly reject
volatile memory operands. A separate volatile read cannot be replaced
by the value returned by the prior update. This is conservative guard
strengthening; no separate old volatile miscompilation demonstrated.
Nonzero result AC condition remains; single-instruction preincrement
and dead-result retarget preserve EA-before-AC-write semantics. The
general optimizer alias/interference domain remains a G5 obligation.

Remove signed host shift UB in LSHC_right_71 using unsigned right-shift
complement mask for -18 <= n <= 0. Raw72 ashrdi3 uses unsigned
HOST_WIDE_INT for sign-fill calculation, masks to 36 target bits before
conversion to gen_int_mode. Legal supported C count domain unchanged.
Initial build failed because GCC 3.2 lacks MEM_P; corrected guard to
GET_CODE != MEM and rebuilt successfully. No failed build accepted.

New 28-function clamp oracle: seven bounds (-5,-2,-1,0,1,2,5),
17 input values (-8..8), 476 clamp/update cases per guest plus 68
volatile and address-live checks. Both ABIs, base/native166,
O0/O1/O2/Os. Together with existing preincrement and native71/raw72
physical-word shift oracles: 48/48 compiler cells, 96/96 guest checks
PASS on AAP/SIMH. 32/32 preincrement/shift cells assembly-identical;
10 clamp cells changed, six unchanged. 648 AOS/SOS occurrences across
all new compiled cells; actual +5 clamp correct, -1 fusion retained,
separate volatile load observed. All 20 runtime archives identical.

Exactly ten MD definitions changed (eight unnamed guards and two
named shift patterns); 560 unchanged, 565 generated rows and all 64
actual profile states unchanged. Rebase old/new stable IDs and exact
generated functions: 131 unchanged dynamic bodies, 121 unchanged
lowering bodies, 580/580 output paths and 103/103 lowering roots mapped.
Two rebase generations byte-identical. Ownership audit 786 scripts,
zero issues. No production install, commit or DAIMOS source change.

Tools: pdp10-testkit/tools/rebase-gcc-pdp6-aos-shift-v134.py and
test-gcc-pdp6-aos-shift-v134.py. Fixture:
tests/semantic/regression/gcc-pdp6-aos-clamp-v134.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V134.json,
PDP6-GCC-AOS-SHIFT-REBASE-20261204-V134.json,
PDP6-GCC-AOS-SHIFT-REPLAY-20261204-V134.json.
Rebase SHA256: df7a82c484a2e25a48bb1989fed095d372cc840a4a8a1ff0df7512d56b7123cd.
Evidence: HOME/tmp/gcc-task-aos-v134.jdGhohLh.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-AOS-SHIFT-REPAIR-20261204-V134.MD.
Next: reconcile non-MD writer sites and generic transitive lowering;
retain prior semantic obligations not closed by this sampled replay.
G2.3/G3-G7 open; source_complete=false, deployment_ready=false.

#### G2.3 non-MD writer classification and numeric printer (2026-12-04 v135)

- [x] Repair signed host left shift of -1 in pdp10_print_number. Use
  unsigned HOST_WIDE_INT high-bit mask and value, truncate to the
  target field before converting back. Same valid target-word
  arithmetic; no new supported C miscompilation demonstrated.
- [x] Reconcile all original 147 direct output and 254 stream writer
  sites by exact call argument sequence and original ordinal. Actual
  configured bare GAS preprocessing distinguishes 94 inactive sites;
  nine extended-domain, four non-small-model and two overridden
  macro sites separately excluded. 152 sites in 24 unchanged prior
  MD helper bodies; 65 operand/opcode printer fragments; 30 data or
  relocation, 21 directives, 14 host diagnostics, one invalid-output
  marker, two formatting sites. Remaining seven executable-related
  sites: two CDI word move/store sinks (eight existing MD roots),
  one local direct nested-entry MOVE, two local trampoline instructions,
  two generic profiling stack macros. Ten additional symbol/address
  wrappers inventoried separately, four inactive under preprocessing.
  Counts are source sites, not executed or distinct opcode counts.
- [x] Pin 11 generic final/varasm/function entry bodies. Trace ordinary
  output via final_scan_insn/get_insn_template/output_asm_insn and
  target operand/opcode printers; prologue/epilogue hooks; integer
  emission via targetm.asm_out.integer; trampoline template emitted
  once, copied as two aligned words, HRR patches context and entry+1.
  Profile_function generic PUSH/POP uses genuine SP; profiler hook
  empty, no profiling runtime qualification. Data/relocation and
  complete operand domain semantics remain G3/G5 obligations.
- [x] Replay seven writer regression fixtures (nested closure,
  trampoline, AC14 preservation, static label difference, packed
  initializers, large indexed relocation, wide string constants).
  84/84 compiler cells, 168/168 AAP/SIMH checks PASS; assembly and
  DOBJ byte-identical before/after in all cells. Both ABIs, base/native166,
  O0/O2/Os. Observed 36 local two-word templates, 84 direct-entry
  moves, 96 symbolic BYTE directives in emitted assembly. All 20
  target runtime archives byte-identical. No sampled target size or
  instruction change. Native71 test prefix retains isolated libc alias.
- [x] Fresh MD inventory: 570 definitions, 565 generated rows and
  all 64 actual profile states identical; genemit/genoutput/code table
  exact identities unchanged. 580/580 output paths and 103/103
  lowering roots still mapped. Writer ledger regenerated byte-identically;
  omitted/duplicate-site negative controls rejected. Ownership audit
  788 scripts, zero issues.

G2.3 non-MD original lexical queue classified. Do not equate this
with exhaustive transitive generic RTL reachability or proof of
printer domain correctness. Earlier runtime evidence historical
where not replayed. Remaining G2.3: trace actual optab/generic RTL
fallbacks, reload and final transformations into supported families;
resolve outstanding semantic obligations. G3-G7 open.
source_complete=false, deployment_ready=false. No production install,
commit or DAIMOS source change.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-writers-v135.py and
test-gcc-pdp6-writers-v135.py. Manifests:
PDP6-GCC-MD-INVENTORY-20261204-V135.json,
PDP6-GCC-WRITERS-20261204-V135.json,
PDP6-GCC-WRITERS-REPLAY-20261204-V135.json.
Writer SHA256: df01f57796d21e72cf174d7bf417727f8b8a7609a00ffec8230d015fcd0421b7.
Evidence: HOME/tmp/gcc-task-writers-v135.GY4Ks9Ys.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-WRITERS-20261204-V135.MD.

#### G2.3 generic dispatch inventory and DFSC rejection (2026-12-04 v137)

The unfinished v136 inventory passed 64 live table comparisons but
failed extraction of the generic sign_expand_binop body (wrong name
in the inventory). Superseded by v137, including implicit libfuncs.

Pre-KI10 __builtin_dfsc returns null RTL from its machine-specific
expander, not a generic optab fallback. v135 crashes on a validly
parsed explicit call. Diagnose the unsupported builtin in
expand_builtin_fsc before attempting expansion; return mode-typed
zero only for error recovery. No new software DFSC implementation.
12/12 old crashes reproduced; 12/12 corrected diagnostic, no output
assembly, base/native166, both ABIs, O0/O2/Os. KI10/XKL2 compile-only
positive controls retain identical assembly. No later-CPU execution
qualification claimed. Ordinary C arithmetic unchanged.

Six ordinary C fixtures, 72 compiler cells, 144/144 AAP/SIMH guest
checks PASS; assembly identical before/after in every cell. New DF
comparison oracle: eight exact dyadic values, 64 ordered pairs,
six relations, value and branch forms, zero comparison. Retain
wide arithmetic, DF register-pair reload, addressed stack parameters,
nested-call reload and packed pointer movement regressions. All 20
runtime archives byte-identical. Observed 15,756 named final RTL
occurrences, 66 patterns, all map to candidate MD codes. 940
cbranchsi occurrences all in EQ/NE/LT/LE/GT/GE. Emitted call sites:
216 __cmpdf2, 24 __adddf3, 12 __divdi3 and 72 __main. Counts are
compiled occurrences, not execution frequency or universal proof.

109 generated optab registrations (118 assignment destinations),
64 actual profile states checked against MD guards and initialized
slots (25,481 direct slots per profile). Native71/raw72 have 96/92
populated direct entries respectively, including 10 branch functions
each; 143 populated optab libfunc slots and 96 of 97 implicit slots
in both configurations, 223 distinct potential library names.
These are initialized names, not all reachable or exported. No
combined branch optab registered. 34 generic function bodies pinned,
859 lexical calls inventoried. Failed constructor rollback, widening,
decomposition, libcall, reload and final dispatch distinguished.
Post-reload subreg ZERO_EXTRACT and local SP EA repair reviewed.
Omitted, unsupported direct branch and wrong ABI negative controls
rejected. Unchanged generated code, 570 MD definitions, 565 rows,
580 mapped output paths and 103 mapped lowering roots; all previous
writer call sequences unchanged. The new host error diagnostic is
not target emission. Prior runtime evidence historical unless replayed.

Ownership audit 790 scripts, zero issues. Remaining G2.3: review
outstanding scalar store, combined assignment/alias, split pair
metadata, pointer wrap and constant ADJBP count-narrowing semantic
obligations; bounded generic audit is not exhaustive proof. G3-G7
remain open; source_complete=false, deployment_ready=false. No commit,
production installation or DAIMOS source change.

Tools: pdp10-testkit/tools/inventory-gcc-pdp6-optabs-v137.py and
test-gcc-pdp6-generic-v137.py. Manifests:
PDP6-GCC-MD-INVENTORY-20261204-V137.json,
PDP6-GCC-OPTABS-20261204-V137.json,
PDP6-GCC-GENERIC-REPLAY-20261204-V137.json.
Optab SHA256: 1bed2cb4588773dff6ac4bd0e21998539b8bf9ebab9b8ea5aa49bfa422580329.
Evidence: HOME/tmp/gcc-task-dfsc-v137.pi5Kk1lG.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-OPTABS-DFSC-20261204-V137.MD.

#### G2.3 scalar-store peephole repair (v138)

- [x] Reproduce unsigned char/short live promoted result corruption
  with ordinary C, volatile and nonvolatile scalar global destinations.
  v137 late peepholes omit the required register extension. All four
  old witnesses fail as expected on both models (8/8 negative checks).
- [x] Remove four late output rules and two raw SI-store peephole2
  rules. MEM_SCALAR_P includes full-word C scalars, not just narrow
  slots. Replace with three post-reload rules requiring result death
  and no destination-address overlap. QI/HI narrow-store RTL remains
  unchanged; the full SI halfword store retains ZERO_EXTEND and uses
  existing *zstorehi HRRZM. No raw unmasked SI replacement. No new
  output families. Separate SI-rule C failure not established.
- [x] New regression: 16 compiler cells, 32/32 guest checks across
  both ABIs, base/native166, O0/O1/O2/Os. Three existing scalar/stack
  fixtures: 24 compiler cells, 48/48 guest checks. Dead QI/HI stores
  remain one instruction; existing dead witnesses simplify before
  peephole2. Observed full-word HI store saves one instruction with
  HRRZM. Live-result witnesses require the previously omitted word.
  All 20 target archives byte-identical; no new target RAM scratch.
- [x] Source rebase: six removed, three added, 564 unchanged stable
  definitions; 567 total, 562 generated rows. 64 profile states match,
  132 unchanged dynamic output and 120 unchanged lowering bodies.
  All 576 candidate output paths and 104 lowering roots mapped;
  three new constructors link to existing output families. Two rebase
  runs byte-identical; three negative controls rejected. Ownership
  audit 792 scripts, zero issues. Full static test inventory initially
  found three pre-existing unowned v132/v133/v134 fixtures; registered
  existing manual-suite owners. Recheck passes with zero orphans/errors.

Scalar-store peephole obligation closed in the bounded v138 scope.
General scalar MEM predicate and standalone store domain remain G5
obligations. Next: combined assignment alias and liveness audit
(v137 codes 539-542; reconcile by stable ID after v138 renumbering).
Then split pair MEM metadata, constant ADJBP count narrowing and typed
pointer wrap. G2.3/G3-G7 remain open; source_complete=false,
deployment_ready=false. No production install, commit or DAIMOS
implementation change.

Tools: pdp10-testkit/tools/test-gcc-pdp6-scalar-store-v138.py,
rebase-gcc-pdp6-scalar-store-v138.py. Regression:
tests/semantic/regression/gcc-pdp6-scalar-store-v138.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261204-V138.json,
PDP6-GCC-SCALAR-STORE-REPLAY-20261204-V138.json,
PDP6-GCC-SCALAR-STORE-REBASE-20261204-V138.json.
Rebase SHA256: 8c9ad2631cc69f7690939159064f0cbff002db328cc96ec8f18aa5532b59cd3e.
Evidence: HOME/tmp/gcc-task-scalar-v138.tztgiN0o.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-STORE-20261204-V138.MD.

#### G2.3 combined-assignment correctness (2026-12-05 v139)

- [x] Reproduce changing-index EXCH miscompilation in ordinary C,
  including volatile array access. Sequential register update changes
  the later EA; EXCH evaluates only the old EA. Four expected old
  guest failures confirmed on AAP/SIMH. Correct code retains three
  moves; independent-address and stable-index exchanges stay EXCH.
- [x] Guard EXCH (536) with temporary death after the sequence,
  operand/EA interference checks and non-side-effecting REG/MEM
  operands. SETZB (537) allows memory-before-register clear with old
  index, rejects reverse-order dependency and side-effecting addresses.
  Ordinary and volatile memory-clear/zero-return controls retain SETZB.
- [x] Guard halfword-address constructors 538/539 and named literal
  output move_two_halves (116) with pdp10_halfword_constant_v139.
  Local numeric/symbolic address fields must be representable; adjacent
  pair additionally checks source death, distinct ACs and increment
  range, then uses plus_constant. No raw encoded pointer or extended
  symbolic address admitted. No separate C failure of these other
  three rules established. Dedicated BLT setup unchanged.
- [x] 16 repaired compiler cells, 32/32 guest checks; 24 adjacent BLT,
  aggregate and scalar regressions assembly-identical, 48/48 guest
  checks, 256 BLT occurrences retained. Total C replay 42/42 cells,
  84 checks including four old expected failures. Actual cc1 GDB
  predicate 220/220 and constructor/recog 32/32 checks pass; eight
  linked literal-pair guest configurations (48 case executions) pass.
  Synthetic RTL calls do not prove natural address-peephole reachability.
  All 20 runtime archives identical.
- [x] Five changed definitions, 562 unchanged, 567 total, 562
  generated rows, all 64 profiles unchanged. 132 dynamic output and
  120 lowering bodies unchanged; 576 output paths and 104 lowering
  roots mapped. Actual generator replays match, two rebase generations
  identical; four negative controls reject. Test ownership and full
  static inventory pass (795 scripts, zero issues).

Combined-assignment obligation closed in the bounded v139 scope.
General operand domains and relocation semantics remain G5/G3 work.
Next: split DI/DF MEM metadata, volatility, address-unit semantics
and overlap (pdp10_expand_dmove, v138/v139 codes 443/445; identify
by stable name, not obsolete ordinal), then ADJBP count narrowing
and typed pointer wrap. G2.3/G3-G7 remain open.
source_complete=false, deployment_ready=false. No production install,
commit or DAIMOS implementation change.

Tools: pdp10-testkit/tools/test-gcc-pdp6-assignment-combine-v139.py,
test-gcc-pdp6-halfword-constant-v139.py,
rebase-gcc-pdp6-assignment-combine-v139.py.
Manifests: PDP6-GCC-MD-INVENTORY-20261205-V139.json,
PDP6-GCC-ASSIGNMENT-COMBINE-REPLAY-20261205-V139.json,
PDP6-GCC-HALFWORD-CONSTANT-20261205-V139.json,
PDP6-GCC-ASSIGNMENT-COMBINE-REBASE-20261205-V139.json.
Rebase SHA256: fcc5218779a34879c1fa195cd05d7fca16f9336669955bf94c020ae26bee4da9.
Evidence: HOME/tmp/gcc-task-assign-v139.BnIY7klF.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ASSIGNMENT-COMBINE-20261205-V139.MD.

#### G2.3 split pair memory repair (2026-12-05 v140)

- [x] Reproduce discarded volatile DI/DF memory accesses in actual
  C compiler output, direct fields and pointer-held addresses. O0
  volatile pointer evaluated twice, O2 required pointee reads omitted.
  Eight old negative codegen/RTL cells; not guest failure claims.
- [x] Preserve MEM metadata in scalar splitting, stabilize indirect
  pair address and reject it in pre-KI10 pair address predicate.
  Read complete source before split MEM/MEM destination stores.
  Separate physical word stride (1) from C metadata stride (4).
  Repair generic direct store_field producer of invalid -3 field
  offset; new high/low metadata offsets 0/4. General historical
  MEM producers/alias domains remain G5 work.
- [x] New fixture 16 cells, adjacent replay 52 cells, 136/136 guest
  checks (both ABIs, base/native166, AAP/SIMH). Additional field
  replay 80/80 cells, 160/160 guest checks after harness correction.
  60 matched DOBJ storage comparisons: 41 same, eight save one
  word, eleven grow (eight corrected volatile fixture cells and
  three aggregate-copy cells). All 20 target archives identical.
- [x] 567 MD definitions, 562 rows, 64 profiles unchanged. 576 output
  paths and 104 lowering roots mapped; all six generated tables
  identical. Two rebase runs identical, three negative controls
  rejected. Both static audits pass (798 scripts, zero errors).

Split pair obligation closed within bounded v140 scope. Next:
constant ADJBP count narrowing (adjust_ps and all callers), then
prove or repair typed byte-pointer address-wrap semantics. G2.3 and
G3-G7 remain open; source_complete=false, deployment_ready=false.
No production install, commit or DAIMOS implementation change.
Tools: pdp10-testkit/tools/test-gcc-pdp6-volatile-pair-v140.py,
rebase-gcc-pdp6-volatile-pair-v140a.py, test-gcc-pdp6-field-offset-v140.py.
Regression: tests/semantic/regression/gcc-pdp6-volatile-pair-v140.c.
Manifests: PDP6-GCC-MD-INVENTORY-20261205-V140.json,
PDP6-GCC-VOLATILE-PAIR-REPLAY-20261205-V140.json,
PDP6-GCC-VOLATILE-PAIR-REBASE-20261205-V140A.json (current),
PDP6-GCC-VOLATILE-PAIR-REBASE-20261205-V140.json (historical),
PDP6-GCC-FIELD-OFFSET-REPLAY-20261205-V140.json.
Current v140a rebase SHA256: 158239bc99d14835bd21d1768b5816bf0a0095c5b26297847ae7c4ff444b3317.
Supersedes earlier v140 ledger after generating-script collision;
original manifest retained. Both replay hashes and both retained sets
of 60 DOBJ size comparisons verified. No change to v140 compiler.
Evidence: HOME/tmp/gcc-task-pair-v140.n0FWBS69.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-VOLATILE-PAIR-20261205-V140.MD.


#### G2.3 signed constant ADJBP count repair (2026-12-05 v141a)

- [x] Audit sole adjust_ps caller and constant expansion paths.
  Nine v140 full-width RTL misfold controls reproduced; not defined
  C object-domain failures. Preserve signed target count and use
  floor quotient/remainder without overflowing host int.
- [x] Reject v141 after direct numeric pointer construction regression;
  v141a retains canonical absolute constants and symbolic addresses.
- [x] 2116 repaired fold checks, 412 additional constructor checks,
  64 emitted sequences, 72 compiler cells/144 AAP+SIMH guest checks.
  All 72 C assembly cells and 20 archives identical to v140.
- [x] 567 definitions, 562 rows, 64 profiles, six generated tables
  unchanged; 576 output paths and 104 lowering roots mapped. Two
  rebase runs identical, three negative controls rejected. Ownership
  and inventory audits clean (801 scripts, 655 special suites).

G2.3d closed in bounded scope. Next G2.3e: prove or repair typed byte
pointer address wrap, including intermediate Y-address wrap, raw vs
valid C object domain and full-word increment paths. G3-G7 remain open.
No physical hardware, 32-bit host or later-CPU execution qualification.
No production install, commit or DAIMOS implementation change.
Tools: pdp10-testkit/tools/test-gcc-pdp6-adjbp-count-v141.py,
test-gcc-pdp6-adjbp-construct-v141a.py,
rebase-gcc-pdp6-adjbp-count-v141a.py.
Manifests: PDP6-GCC-ADJBP-COUNT-REPLAY-20261205-V141A.json,
PDP6-GCC-ADJBP-CONSTRUCT-20261205-V141A.json,
PDP6-GCC-MD-INVENTORY-20261205-V141A.json,
PDP6-GCC-ADJBP-COUNT-REBASE-20261205-V141A.json.
Historical rejected replay: PDP6-GCC-ADJBP-COUNT-REPLAY-20261205-V141.json.
Rebase SHA256: d9c2c502bb6187842d134243a243cc475b9e9a953808c53c2db8fa2cf21aed9e.
Evidence: HOME/tmp/gcc-task-adjcount-v141a.MEWMDL7c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ADJBP-COUNT-20261205-V141A.MD.
source_complete=false, deployment_ready=false.


#### G2.3 typed local byte-pointer wrap (2026-12-05 v142d)

- [x] Reproduce five typed lowering failures on both models; distinguish
  synthetic pointer-word tests from defined C object-domain accesses.
- [x] Preserve metadata with isolated Y addition and zero-Y IBP carrier;
  floor quotient/remainder bounds residuals to at most 35 steps.
  Retain raw IBP semantics. Explicit x/I constrained local HRRI fixes
  the rejected v142b O0 reload failure.
- [x] 116856 repaired synthetic checks, ten old mismatch checks,
  2352 direct constructors, 144 C guest checks (72 cells), raw ADJBP
  template replays, 80 optional archive configurations on both models.
- [x] 568 definitions, 563 generated rows, 64 profiles, 577 output
  paths, 104 lowering roots; 567 prior definitions unchanged. Two
  identical rebases; three negative ledger controls rejected. Inventory
  and ownership audits clean (805 scripts, 659 special suites).

12 archives byte-identical including all four libgcc archives; eight
optional archives change. v142d saves 88 resident words across changed
archive instances versus v142c, but grows versus faulty v141a.
G2.3e/G2.3 closed in bounded scope. Next G3: DAS and link transformations.
G4-G7 remain open. No production install, commit, DAIMOS implementation
change or later-CPU/physical-hardware execution qualification.
Evidence: HOME/tmp/gcc-task-pointer-wrap-v142d.cFmaKNjs.
Rebase: PDP6-GCC-TYPED-WRAP-REBASE-20261205-V142D.json.
SHA256: 48713f971fa5cc0ea3fe63f19c7a000b8a234eac2b5d9d6bb28d4e6708e0c22d.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-TYPED-POINTER-WRAP-20261205-V142D.MD.
source_complete=false, deployment_ready=false.



#### G3a host DAS optimizer repair and inventory (2026-12-05 v143)

- [x] Repair signed immediate value normalization and opaque executable
  word skip guards; include standard I/O next-word protection.
- [x] 23 result cases, five output modes, both models: 230 repaired
  comparisons pass, 108 expected old mismatches; direct file/pipe agree.
  Correct folded image 131 words vs plain 140, old defective 118.
- [x] Existing host fast/full, streaming, DOBJ/DARC/DLINK integration,
  phase/layout and optimizer checks pass. Correct stale indexed-dot
  zero-store oracle without weakening existing guard.
- [x] Source inventory: 48 optimizer functions, 22 rewrite families.
  72 actual GCC -c objects byte-identical; compiler and 20 archives
  unchanged. Two inventory/object replays identical.

G3a closed in bounded scope. G3b next: audit base encoding/aliases and
strict profile checks. Confirmed outstanding -B acceptance probes:
XJRSTF, XPCW, RDUBR, JRST AC=5, ADJBP and IBP with AC=1. Establish
actual PDP-6/KA10 subfunction and instruction-vs-raw-data domains
before correcting the gate. Do not equate opcode number alone with
native instruction semantics. G3c relocation/link review follows,
including fold-plan, ordinary and optional linker modes. G4-G7 open.
No production installation, commit, physical hardware or DAIMOS
implementation change.
Evidence: HOME/tmp/gcc-task-g3-das-v143.MSDA7f52.
PDP6-GCC-DAS-OPTIMIZER-INVENTORY-20261205-V143.json.
SHA256: 4943c3c530135d7720d809ac6cb1529e423eead4db8dda1b0bc494133e6c2a48.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-OPTIMIZER-20261205-V143.MD.
source_complete=false, deployment_ready=false.



#### G3b1 DAS shared strict-profile encoding (2026-12-05 v144)

- [x] Establish early JRST bitmask semantics; preserve explicit masks,
  reject later aliases, ADJSP/ADJBP and noncanonical IBP/XCT fields
  in historical DAIMOS -B/-K profile. Keep raw numeric data unchanged.
- [x] Centralize strict checks in shared instruction encoder, including
  WORD and literal contexts; retain unrestricted encoding.
- [x] 457 spellings, 8226 unrestricted comparisons, 2742 strict checks
  per version, 520 old strict acceptances rejected. 342 focused mode
  controls; G3a's 230 candidate comparisons pass again.
- [x] 72 GCC -c objects identical, all 20 archives unchanged; two
  identical rebases; existing DAS suites and inventory audits pass.
- [x] Native builds: DAS2 saves three words; DAS/DAS1 unchanged.
  Existing native DAS1 16K process and image gates remain unmet.

G3b1 closed in bounded scope. G3b2 next: confirmed silent AC0 encoding
for invalid AC tokens (20, 8, bogus), ignored literal index (2), and
ignored arbitrary literal suffix. Investigate operand parsing and
literal/POINT/BYTE domains before G3c relocation/link review.
No production install, commit, physical hardware or native guest
execution qualification. G4-G7 open.
Evidence: HOME/tmp/gcc-task-g3-encoding-v144.IEMt626D.
PDP6-GCC-DAS-ENCODING-REBASE-20261205-V144.json.
SHA256: cedafc245f39cadf36813d15c13cd86671b7cbf29e8fed3a0f7a7fb004b9595e.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-BASE-ENCODING-20261205-V144.MD.
source_complete=false, deployment_ready=false.



#### G3b2a DAS operand fields and data directives (2026-12-05 v145b)

- [x] Share bounded AC/index/device scanner; reject invalid tokens
  and field overflow. Preserve indexed literal EAs and reject suffix
  garbage. Nested POINT addresses and BYTE widths parse correctly;
  reject empty BYTE fields, preserve intentional value truncation.
- [x] 4495 candidate matrix words, 512 literal RH18 relocations,
  six positive controls, 145 invalid mode controls (115 previously
  accepted). 50 correct guest comparisons, 20 old mismatches on
  both models; old nested POINT rejected in five modes.
- [x] G3a/G3b1 replays and existing DAS suites pass. 72 GCC objects
  byte-identical, 20 archives unchanged; two identical rebases.
  Inventory and ownership audits pass.
- [x] Native builds: compact v145b saves 39 image words per phase
  vs v145a. DAS1 grows 37, DAS2 saves 37 vs v144; process peak
  grows 37, DAS1 process 16752 (368 over 16K). No gate relaxation.

G3b2a closed in bounded scope. G3b2b next: exact mnemonic and alias
recognition. Confirmed MOV1E, MOVEI1, CONO0, JRSTF0 are accepted as
other instructions; .set JEN,3 corrupts literal [JEN 0123] via
canonicalization. Preserve JCRY0/1 and valid aliases, resolve shared
phase membership without unnecessary native RAM growth.
G3c and G4-G7 open. No production install, commit, physical hardware
or native guest execution qualification.
Evidence: HOME/tmp/gcc-task-g3-operands-v145.6tGYkYl1.
PDP6-GCC-DAS-OPERAND-REBASE-20261205-V145B.json.
SHA256: f851d68e46ddcb62d9ac5f88657551802ca288b4b25756e1991a12bbf582a074.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-OPERANDS-20261205-V145B.MD.
source_complete=false, deployment_ready=false.



#### G3b2b DAS exact mnemonics and literal symbols (2026-12-05 v146b)

- [x] Exact mnemonic and directive keys; shared 35-word fixed-AC
  alias table. Preserve JCRY0/1 and valid aliases; reject malformed
  spellings. Snapshot bare mutable symbols and preserve nested
  instruction operators. Protect SIXBIT text and fix padding.
- [x] 457 spellings, 8226 word comparisons, 2742 strict checks
  per version; 457 collision controls (35 old failures); 240
  malformed mode checks (180 old acceptances); 45 extra controls.
  90 repaired literal guest comparisons on both models.
- [x] G3a/G3b2a and existing suites pass; 72 GCC objects and
  20 archives unchanged. Source reconciliation and identical
  repeat ledger; ownership/inventory audits pass.
- [x] Native builds: final v146b saves 283 image words compared
  with first v146; DAS1 +105, DAS2 +42 vs v145b. DAS1 process
  16857 words, 473 over 16K. No gate relaxation.

G3b2b closed in bounded scope. G3b2c next: quote-aware literal
scanning and documented data/literal boundaries. Confirmed
.ascii /[123]/ emits a spurious octal 123 literal, and bracket
characters inside SIXBIT literal text cause failure. WORD-wrapped
SIXBIT also fails. G3c relocation/link and G4-G7 open.
No production install, commit, native guest execution or physical
hardware qualification.
Evidence: HOME/tmp/gcc-task-g3-mnemonic-v146.ctgBrzkt.
PDP6-GCC-DAS-MNEMONIC-REBASE-20261205-V146B.json.
SHA256: 932e36a4d9126239faef752cdb14b0fb282087a36e9e1342cee30deb7eb7709a.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-MNEMONICS-20261205-V146B.MD.
source_complete=false, deployment_ready=false.



#### G3b2c1 DAS quoted text and literal boundaries (2026-12-05 v147e)

- [x] Shared quote boundary handling; no phantom literals from text.
  Preserve quoted punctuation and raw text before C-comment removal.
  WORD-wrapped SIXBIT and LONG quoted comma handling corrected.
- [x] 170 mode controls (95 old failures), 1415 matrix words,
  315 literal relocations, 90 AAP/SIMH candidate comparisons pass.
- [x] G3a/G3b2a/G3b2b and existing suites pass; 72 GCC objects and
  20 archives unchanged; source reconciliation and two identical
  repeat ledgers. Ownership and inventory audits pass.
- [x] Native builds: compact v147e saves 29 DAS1 words vs complete
  v147d, adds five DAS2 words. Compared with v146b, DAS1 +439,
  DAS2 +265. DAS1 process 17296 words (912 over 16K). No gate relaxation.

G3b2c1 closed in bounded scope. G3b2c2 next: macro argument
LOAD [SIXBIT /]/] rejects; mixed pair [1,SIXBIT /A,B/] rejects
while /AB/ is accepted; LONG 1,SIXBIT /*A/ still loses the text
delimiter to C-comment parsing. Fix shared field-context handling
before claiming quote/literal scope closed. G3c and G4-G7 open.
No production install, commit, physical hardware or native guest
execution qualification.
Evidence: HOME/tmp/gcc-task-g3-quotes-v147.Mb5I2ldX.
PDP6-GCC-DAS-QUOTED-REBASE-20261205-V147E.json.
SHA256: ad567e71d9064dc4750115c632b5222e1e1de8e9c858f0fc7c98f62b363cfa27.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-QUOTED-LITERALS-20261205-V147E.MD.
source_complete=false, deployment_ready=false.



#### G3b2c2 DAS mixed literal fields (2026-12-05 v148c)

- [x] Share raw two-word literal separator for sizing, emission
  and mutable symbol resolution; preserve quoted punctuation,
  nested pairs and halfword expressions.
- [x] Reuse quoted spans in macro argument scan and comment
  boundaries in macro/iterator substitution; reader distinguishes
  LONG/raw pair fields from instruction operands via shared
  classifier. The v148 comment-collision regression is repaired.
- [x] 180 mode controls (95 old failures), 2520 independent
  words, 630 relocations and 90 AAP/SIMH comparisons pass.
- [x] Prior G3a/G3b2 replays and existing suites pass; 72 actual
  GCC objects and 20 archives unchanged; source reconciliation
  and two identical repeat ledgers. Inventory audits pass.
- [x] Native v148c saves 160 image words vs v148b; vs v147e,
  DAS1 +343, DAS2 +211. DAS1 process 17639 (1255 over 16K).
  Native gates remain unmet; no gate relaxation.

G3b2c2 and G3b2 closed in bounded compiler-facing scope. Not an
exhaustive general macro/iterator grammar proof. G3c next:
relocation and linker transformations, including ordinary GCC
object/link paths, literal offsets, relocation kinds and opt-in
link transformations. G4-G7 open. No production install, commit,
physical hardware or native guest execution qualification.
Evidence: HOME/tmp/gcc-task-g3-fields-v148.KlHlcCT7.
PDP6-GCC-DAS-MIXED-REBASE-20261205-V148C.json.
SHA256: 29d06cf0670eaf39fb2cbdccbeaf15dfea5834f6fb9898f0ee617040a23351a9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-MIXED-LITERALS-20261205-V148C.MD.
source_complete=false, deployment_ready=false.



#### G3c1 DXR LH18 representability (2026-12-05 v149)

- [x] Reproduce installed integrated host DLINK byte-for-byte; repair
  DAIMOS host/native DXR LH18 load-map loss. Fixed-base and absolute
  LH18 preserved, RH18 unchanged. MRES two-bit map unchanged; paired
  output requiring relative LH18 rejects invalid DXR companion.
- [x] 378 link configurations: 306 identical valid images and 72 old
  silent losses rejected. Six AAP/SIMH comparisons pass.
- [x] DOBJ1/DOBJ3 and negative RH18 suites pass. 80 archive cells,
  40 negative links and four relocated GCC architecture/ABI links
  pass. 20 archives unchanged; v148c object evidence inherited.
  Two source-bound rebase manifests identical; inventory audits pass.
- [x] Native DLINK image 6727 -> 6731 words, BSS 2803 unchanged.
  Native guest execution outstanding. DAS1 deployment gate unchanged.

G3c1 closed in bounded scope. G3c2 next: DAS dot section identity.
DATA first word .word .-1 incorrectly emits TEXT+0; multi-object
link places DATA at 01004, expected 01003, emitted 01000. MOVE,
POINT and LH18 show same wrong target. Preserve original section
and review addend representability before changing serialization.
Remaining G3c and G4-G7 open. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-reloc-v149.xMuYerb0.
PDP6-GCC-DLINK-LH18-REBASE-20261205-V149.json.
SHA256: 6aed89d648547230e3ac5983ddb45324b809e65f7ba5c5f9dc39d7eb8a063fca.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-LH18-20261205-V149.MD.
source_complete=false, deployment_ready=false.



#### G3c2a DAS dot section identity (2026-12-05 v150a)

- [x] Retain explicit dot section before evaluation, including
  assignments, conditionals, repeats and TEXT literals. Preserve
  leading dots in raw data expressions and numeric local labels.
- [x] Original multi-object result corrected from 01000 to 01003.
  242 object cells (186 old failures), 246 relocations, 1186
  linked images, six negative and 15 direct controls, 60 candidate
  AAP/SIMH comparisons pass.
- [x] Prior G3a/G3b and existing suites pass; 201 v149 link
  fixture objects, 72 GCC objects, 20 archives unchanged.
  Two identical source-bound ledgers; inventory audits pass.
- [x] Native DAS1/DAS2 image 15735/13799; BSS 836/638.
  Process savings 44/64 words. DAS1 remains 1211 over 16K.

G3c2a closed in bounded scope. G3c2b next: addend representability.
Explicit RH/LH operands silently truncate out-of-range values;
distinguish full-word packed metadata from address addends.
External EQU aliases also lose relocation identity (external+1
becomes local TEXT+1); review assignment metadata and phase replay.
Remaining G3c and G4-G7 open. No production install, commit,
native guest execution or physical hardware qualification.
Evidence: HOME/tmp/gcc-task-g3-dot-v150.y0LcNrwW.
PDP6-GCC-DAS-DOT-REBASE-20261205-V150A.json.
SHA256: cd748e4944e87fbf6a98b9416e52bfb39aa588fcef06f1fff333897f4cd9714c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-DOT-SECTION-20261205-V150A.MD.
source_complete=false, deployment_ready=false.


#### G3c2b DOBJ halfword addends and imported assignments (2026-12-05 v151)

- [x] Validate exact signed-negative/unsigned RH18 and LH18 addends.
  Preserve legacy packed full-word data and separate WORD36.
- [x] Retain external EQU/SET identity in the shared spill symbol store;
  remove the host-only snapshot relocation array and flattened fallback.
- [x] Clear omitted-half metadata; 348 object and 26 assignment/link
  cells PASS, 116 old failures. G3a/G3b and dot replays pass.
- [x] 201 prior link fixture objects, 72 GCC objects and 20 archives
  unchanged; two identical rebase ledgers; inventory audit PASS.
- [ ] G3c2c: direct DXR explicit-address overflow still accepted;
  review representability against load-map semantics. Classify
  forward EQU of a later local label (both parent and candidate reject).
- [ ] Remaining relocation/link review and G4-G7.

Native DAS1/DAS2 built and validated; processes 17710/15551 words
with the assumed 1024-word stack. DAS1 1326 words over 16K.
Native DAS size optimization deferred by project owner, not a gate
relaxation; native guest execution remains outstanding.
G3c2b closed in bounded DOBJ scope; no install or commit.
Evidence: HOME/tmp/gcc-task-g3-addend-v151.g2qrlBKX.
PDP6-GCC-DAS-RELOC-REBASE-20261205-V151.json.
SHA256: 39b198a68f777621d0f3e230f6f3bcc941363fc1d1501a8a2600de3e69847617.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-RELOC-ADDENDS-20261205-V151.MD.
source_complete=false, deployment_ready=false.


#### G3c2c1 direct DXR RH18 validation (2026-12-05 v152)

- [x] Check resolved image-relative explicit relocatable RH18 fields
  before masking, in shared host/native phase 2. Preserve absolute
  and legacy packed full-word semantics.
- [x] 315 direct cases PASS, 90 old failures, nine unchanged controls.
  All seven earlier G3 replays, host fast/full and DOBJ link suites pass.
- [x] 201 linker fixtures, 72 GCC objects, 20 archive hashes unchanged;
  two identical source-bound rebases; inventory PASS.
- [ ] G3c2c2: forward local EQU classification and source-order replay.
  v152 still rejects the prior later-label example as a redefinition.
- [ ] Remaining G3c and G4-G7.

Native DAS1/DAS2 process 17710/15591 words, DAS2 +40 vs v151.
Size optimization remains deferred; native guest execution outstanding.
G3c2c1 closed in bounded scope. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-dxr-v152.OV6nZrmC.
PDP6-GCC-DAS-DIRECT-RH18-REBASE-20261205-V152.json.
SHA256: 839196e39a9afb45db8bb3fa6758aa23f6f6259d4603f5c63862855012c53a63.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-DIRECT-RH18-20261205-V152.MD.
source_complete=false, deployment_ready=false.


#### G3c2c2 forward assignment identity (2026-12-05 v153)

- [x] Separate private forward anchors from DOBJ imports; finalize
  single-base EQU/SET chains against completed symbol table before
  phase export. Preserve true section identity for direct DXR.
- [x] Retain source-order literal snapshots and duplicate-definition
  checks. Deferred multi-base expressions replay at their assignment;
  no general multi-base forward layout or dependency resolution claim.
- [x] 288 assignment cells, 212 linked images, 174 old failures,
  30 AAP/SIMH guest comparisons PASS. All eight prior G3 replays
  and fast/full/link suites pass.
- [x] 201 linker fixtures, 72 GCC objects, 20 archive hashes unchanged;
  two identical source-bound rebases; inventory PASS.
- [ ] G3c3: remaining relocation producer/consumer inventory and
  fold-plan, DOBJ3 WORD36, DARC and optional DXR/MRES modes.
- [ ] G4-G7.

Native DAS1/DAS2 process 18196/15842 words, +486/+251 vs v152.
Native size optimization deferred; native guest acceptance outstanding.
G3c2c2 closed in bounded scope. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-forward-v153.Zg6vUqqr.
PDP6-GCC-DAS-FORWARD-ASSIGNMENT-REBASE-20261205-V153.json.
SHA256: e8d30c9c4e7cc515e05dcebd158e7285f6b3a6fd08063ccf5dd905b7a9a34666.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-FORWARD-ASSIGNMENT-20261205-V153.MD.
source_complete=false, deployment_ready=false.


#### G3c3a absolute WORD36 constants (2026-12-05 v154)

- [x] Host/native DLINK consume full 36-bit absolute symbol values
  without address-range truncation; preserve address validation and
  full symbol map values.
- [x] 224 DXR, 14 MRES, four negative host controls; 136 old failures;
  32 guest comparisons. Resident harness 112 positive/20 negative PASS.
- [x] LH18, DOBJ1/2/3, WORD36, driver and archive replays pass.
  1398 prior images, 72 GCC objects, 201 linker fixtures and 20
  archive hashes unchanged; two identical canonical rebases.
- [ ] G3c3b: remaining fold-plan and relocation/output domain inventory.
- [ ] G4-G7.

Native DLINK image 6760 words (+29), BSS 2803, process 10587.
DAS size work deferred. Resident harness qualified, booted native
guest acceptance outstanding. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-word36-v154.ZNRxwLRT.
PDP6-GCC-DLINK-WORD36-ABSOLUTE-REBASE-20261205-V154.json.
SHA256: 102baf8843a8b3d801c2dc38be8a65cfac59d6c9d5c2976c7dc0c2c643258ed2.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-WORD36-ABSOLUTE-20261205-V154.MD.
source_complete=false, deployment_ready=false.


#### G3c3b named TEXT fold addends (2026-12-05 v155)

- [x] Remap original symbol offset plus addend, not mapped symbol
  plus addend. Preserve ordinary links and section-end targets.
- [x] 336 fold cases, 56 MRES, 160 old failures, 12 guest checks.
- [x] Exact fold contract and v1141 regression; correct obsolete
  zero-base LH18 expectation. Prior link/WORD36/LH18 suites pass.
- [x] 1398 prior images, 72 GCC objects, 20 archive hashes unchanged.
  Two identical rebases; native DLINK image byte-identical.
- [ ] G3c3c: remaining relocation/output producer-consumer inventory,
  absolute import maps and optional image modes.
- [ ] G4-G7.

DAS size work deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-fold-v155.ktvg4o7p.
PDP6-GCC-DLINK-FOLD-ADDEND-REBASE-20261205-V155.json.
SHA256: b94d0362c63bf5efad8baea09189ded7e2d85cee1fda9d754ce6e524bb41f6b4.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-FOLD-ADDEND-20261205-V155.MD.
source_complete=false, deployment_ready=false.


#### G3c3c1 absolute import map validation (2026-12-05 v156)

- [x] Reject malformed complete-map input, validate bounded unsigned
  octal addresses; preserve the address-only -A contract.
- [x] 240 valid configurations, 20 MRES cases, 17 malformed controls;
  12 old incorrect acceptances reproduced.
- [x] Prior fold/WORD36/LH18/DOBJ/link/driver/archive suites and XIP
  v218 pass. 1398 prior images, 72 GCC objects, 20 archives unchanged.
  Two identical rebases; native DLINK image byte-identical.
- [ ] G3c3c2: optional output modes and UUO relaxation review.
- [ ] Remaining producer/consumer inventory and G4-G7.

DAS size work deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-absmap-v156.dJs0pscj.
PDP6-GCC-DLINK-ABSOLUTE-MAP-REBASE-20261205-V156.json.
SHA256: 0f17219939340f3e6a4de4f687c7c3629cb21099d81fc48ed82c870cf930d7ca.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-ABSOLUTE-MAP-20261205-V156.MD.
source_complete=false, deployment_ready=false.


#### G3c3c2a relocation-aware PURE check (2026-12-05 v157)

- [x] Host/native direct TEXT-write check uses existing RH bitmap.
- [x] 1728 host policy/image cases; 20 old missed writes; 416
  resident candidate cases, optimized and unoptimized.
- [x] Old PURE-marked image modifies TEXT on SIMH; fixed link rejects.
- [x] Prior linker, XIP and archive suites pass. 1398 prior images,
  72 GCC objects and 20 archives unchanged; two identical rebases.
- [ ] G3c3c2b: remaining optional output and UUO relaxation audit.
- [ ] Final relocation producer/consumer inventory and G4-G7.

Resident DLINK image 6788 (+28), BSS unchanged 2803. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-pure-v157.GC9mxoPU.
PDP6-GCC-DLINK-PURE-REBASE-20261205-V157.json.
SHA256: 21d9882181cb94748743eceb679a5ee8f3cc09bf9f82093fb0e3fec16c6a8755.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-PURE-20261205-V157.MD.
source_complete=false, deployment_ready=false.


#### G3c3c2b1 resident UUO reference classification (2026-12-05 v158)

- [x] Exact direct-call predicate in native archive resolution and
  relocation; preserve address-taking and instruction-shaped DATA.
- [x] 124 host, 320 resident candidate configurations; 52 old
  incorrect resident results reproduced.
- [x] PURE and native WORD36 replays; unchanged host tool/source
  and archive identities; two identical acceptance ledgers.
- [ ] G3c3c2b2: paired halfword interaction, full veneer table and
  remaining optional output modes.
- [ ] Final relocation producer/consumer inventory and G4-G7.

Resident DLINK image 6886 (+98), BSS 2803 unchanged. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-uuo-v158.Qnu3vpx1.
PDP6-GCC-DLINK-UUO-REFERENCES-REBASE-20261205-V158.json.
SHA256: ce8096a1a0d684a42b6a35c9bec00bfabe16097d17e4f9c804b8a76abd14045b.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-UUO-REFERENCES-20261205-V158.MD.
source_complete=false, deployment_ready=false.


#### G3c3c2b2 paired UUO relocations and veneer table (2026-12-05 v159)

- [x] Whole-instruction rewrite requires exclusive relocation site
  in both host and native archive classification and relocation.
- [x] 224 host, 124 resident candidate cases, 36 host and 98 native
  old failures. All 29 existing veneer names checked; legacy 065
  continues to return unsupported.
- [x] Previous 124 host references, PURE/native WORD36 and prior
  linker/archive replays PASS. 1398 images, 72 GCC objects, 20
  archive hashes unchanged; two identical rebases.
- [x] G3c3c2c: remaining optional image modes and boundary checks (v160a).
- [ ] Final relocation producer/consumer inventory and G4-G7.

Resident DLINK image 7047 (+161), BSS unchanged 2803. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-uuo-paired-v159.GzHSgtUG.
PDP6-GCC-DLINK-UUO-PAIRED-REBASE-20261205-V159.json.
SHA256: a4dce86f99a957d7f4f286a16f78e7853402c8e83d0f3f987353bce9f49d6ae7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-UUO-PAIRED-20261205-V159.MD.
source_complete=false, deployment_ready=false.


#### G3c3c2c DXR image extent validation (2026-12-05 v160a)

- [x] Host BSS and fixed-base extent guards; native empty image guard.
- [x] Preserve large unmarked non-DAIMOS DXR2; retain existing
  native and mutable-compressible 0300000 image limit.
- [x] 120 host DXR, 33 XIP cases; 30 old incorrect acceptances.
  Native optimized/unoptimized layout and header checks pass.
- [x] Prior linker/archive replays PASS. 1398 images, 72 GCC
  objects, 20 archive hashes unchanged; two identical rebases.
- [ ] G3c3d: final relocation producer/consumer inventory.
- [ ] G4-G7.

Resident DLINK image 7050 (+3), BSS unchanged 2803. DAS size
optimization deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-dxr-limits-v160.jTqwm7fd.
PDP6-GCC-DLINK-DXR-LIMITS-REBASE-20261205-V160A.json.
SHA256: 5977f5aa74396b519aba11cd601fd94211c293f7f54e70a3c732b5308c4e84f8.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DLINK-DXR-LIMITS-20261205-V160A.MD.
source_complete=false, deployment_ready=false.


#### G3c3d1 source-bound relocation inventory (2026-12-05 v161)

- [x] Inventory all seven kind numbers, 15 source families (one
  extended-mode exclusion), 17 replay and 11 suite identities.
  Retain 47 optimizer functions and 22 rewrite families.
- [x] Parse 201 fixture objects, 72 GCC objects, 263 archive
  member instances (150 unique) across all 20 archives.
  11916 observed relocation records, ABI/index/exports/imports
  bound. Five companion host tools independently rebuilt identical.
- [x] Two identical inventory manifests; distinguish integrated
  DAIMOS tools from standalone daimos-tools bootstrap.
- [ ] G3c3d2: fix malformed DARC member-count and member-length
  acceptance reproduced on v160a, review host/native archive
  boundary contract and final G3 reconciliation.
- [ ] G4: build-input, instruction/body and semantic coverage
  of all members; initial structural inventory available.
- [ ] G5-G7.

No implementation changes in v161. DAS size work deferred.
Manifest: PDP6-GCC-RELOCATION-INVENTORY-20261205-V161.json.
SHA256: 5db46f28d733630dee88038fb9df7a4b4dda5f128d28184840a4772bdc3cd98f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RELOCATION-INVENTORY-20261205-V161.MD.
source_complete=false, deployment_ready=false.


#### G3c3d2a DARC member framing (2026-12-05 v162a)

- [x] Host/resident member count, framing and selected length checks;
  writer length/index-offset guards; preserve large unindexed tails.
- [x] 36 host and 72 resident candidate cases, 22 old host failures.
  Two writer overflow controls and one compatibility control pass.
- [x] All 20 archives reconstructed from 263 member instances,
  byte-identical. 1398 prior images, 72 GCC objects unchanged;
  prior linker and archive replays pass, two identical rebases.
- [ ] G3c3d2b: remaining index/member semantic contract, resident
  writer qualification, historical native reference replay and
  final G3 inventory reconciliation.
- [ ] G4-G7.

Resident DLINK 7203 image words (+153), BSS unchanged 2803.
DAS size work deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g3-darc-v162.57Zi9DBY.
PDP6-GCC-DARC-FRAMING-REBASE-20261205-V162A.json.
SHA256: 2fedab9b4d5b3daaa53fd5b43adce4014f8a84d3dd033bc0190e7715e4b2a61c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DARC-FRAMING-20261205-V162A.MD.
source_complete=false, deployment_ready=false.


#### G3c3d2b DARC index semantics and final G3 reconciliation (2026-12-05 v163)

- [x] Selected archive entry must resolve its exported definition;
  retain first-match duplicate selection and lazy unselected members.
- [x] 12 host, 48 resident index cases; four old host acceptances.
- [x] Complete v158 historical resident reference matrix: 320
  candidate cases. Previous host reference replay: 124.
- [x] Resident DARC writer: 16 complete small-output cases and
  24 large sparse-input preflight cases, normal/short reads,
  optimized/unoptimized. Large payload copy not executed.
- [x] All prior linker/archive replays PASS; 1398 images, 72 GCC
  objects and 20 archive hashes unchanged. Two identical rebases.
- [x] Final inventory reconciled: 15 source families, 20 replay
  and 11 suite identities; 11916 relocations. Original v161
  malformed archive probes rejected. Two identical inventories.
- [ ] G4: build-input, decoded instruction/body and semantic coverage
  for 263 member instances (150 distinct objects).
- [ ] G5-G7.

G3 closed in bounded compiler-facing scope. G2 parent and G5
coverage gates unchanged. Resident DLINK image 7210 (+7), BSS
2803 unchanged. Native writer large tests are preflight only;
no booted native or arbitrary grammar qualification.
DAS size work deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g3-darc-index-v163.cOw3KFE6.
PDP6-GCC-RELOCATION-INVENTORY-FINAL-20261205-V163.json.
SHA256: 188f6308543404aa7ca28caecc031b2d06864da212f2453b15c7726c04002a7b.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DARC-INDEX-G3-FINAL-20261205-V163.MD.
source_complete=false, deployment_ready=false.


#### G4a runtime build-input provenance (2026-12-05 v164)

- [x] Recompile all 220 libgcc members from original actual
  v142d command recipes using selected v163 compiler/assembler.
  Independent assembly emission/preprocessing and reassembly
  byte-identical; four archives exact.
- [x] Rebuild all 16 optional archives (43 member instances)
  from canonical GCC/KCC scripts; separate exact member reassembly.
- [x] All 263 instances (150 distinct bytes), 20 archives exact.
  Source, dependency, generated header, recipe and tool hashes bound.
  Two independent rebuild manifests identical.
- [x] Initial TEXT bit-pattern inventory: 19726 words, 161 numeric
  opcode candidates and 239 address classes, not reachability proof.
- [ ] G4b: executable instruction/data classification, relocation
  dependency and exact semantic/extraction evidence reconciliation;
  qualify remaining supported bodies, including unused corpus members.
- [ ] G2 parent reconciliation and G5-G7.

No runtime or toolchain implementation change. No new guest
execution, clean compiler bootstrap, production install or commit.
DAS size optimization deferred.
Evidence: HOME/tmp/gcc-task-g4-runtime-v164.eYyFQiu5.
PDP6-GCC-RUNTIME-BUILD-20261205-V164.json.
SHA256: 2db86e106a2c25c400ad6b08ba470eaaaf381f9842a61b1fda77bfd35563a566.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-BUILD-20261205-V164.MD.
source_complete=false, deployment_ready=false.


#### G4b1 runtime stored-word provenance (2026-12-05 v165)

- [x] Strict-base private instrumented DAS reassembly of all
  263 runtime instances, exact original object bytes.
- [x] 19726 TEXT words: 19021 instructions, 377 literals, 328
  inline data. 680 DATA words; 15 optimizer replacements traced.
- [x] 121 instruction opcodes; 193 comparable address classes
  (214 with absolute/relocated distinction). All 4667 relocation
  sites classified; 3646 examined direct local targets in code.
- [x] Two identical manifests, source/tool/assembly/object/trace
  identities bound. No production assembler instrumentation.
- [x] G4b2: dependency, control-transfer and address/operand
  reconciliation (v166).
- [ ] G4c: exact semantic/extraction evidence reconciliation
  and uncovered supported bodies.
- [ ] G2 parent and G5-G7.

No implementation change or fresh guest execution. Emission
classification is not dynamic reachability or semantic proof.
DAS size deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g4-words-v165.2ABwXIlh.
PDP6-GCC-RUNTIME-WORDS-20261205-V165.json.
SHA256: 2afdab3f89ab984643d87d8cdf61fbf1433e548cabbe5170c72a893b44525074.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-WORDS-20261205-V165.MD.
source_complete=false, deployment_ready=false.


#### G4b2 runtime dependency and operand review (2026-12-05 v166)

- [x] All 263 member roots, 306 architecture/ABI profiles,
  612 exact image/map links with independent relocation oracle.
  Four missing external console service controls reject.
- [x] All 19 imported names and transitive extraction edges
  recorded; 333 local, 127 imported and four callback PUSHJ sites.
- [x] 3646 local and 227 symbolic control targets checked;
  496 stack returns, 26 never-branch AOJ and four HALT sites
  classified. Callback semantics retained for G4c.
- [x] 177 semantic operand/address categories. All 121 numeric
  opcodes and candidate ordinary sample keys have prior samples;
  no general dynamic pricing or execution claim.
- [x] Two identical manifests, current source/tool identities.
- [ ] G4c: exact semantic/execution evidence and uncovered
  supported runtime member bodies.
- [ ] G2 parent and G5-G7.

No implementation change or fresh guest execution. Console
service address synthetic, callback/exceptional and dynamic
operand semantics not established by linking.
DAS size deferred. No production installation or commit.
Evidence: HOME/tmp/gcc-task-g4-deps-v166.BVTDwHVs.
PDP6-GCC-RUNTIME-DEPENDENCIES-20261205-V166.json.
SHA256: 148976b1b457c408736a7023d4f6e7bd0147e7a2b628b6d0e61f324565412c28.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-DEPENDENCIES-20261205-V166.MD.
source_complete=false, deployment_ready=false.


#### G4c1 integer runtime semantic qualification (2026-12-05 v167)

- [x] 24 directly called integer exports per libgcc profile;
  four architecture/ABI profiles, both PDP-6 emulators.
- [x] 190 exact linked images/maps, 380 guest runs, 33352
  result-word/callee-save/SP oracle calls. 84 direct member
  instances, 44 distinct object identities.
- [x] Reuse v30/v36/v38 and add native71 division/checked vectors.
  Initial unsigned sign-copy oracle corrected to documented v59m
  ABI; entire final matrix passed. No implementation change.
- [x] Two identical independent revalidation ledgers; exact
  tested exports and status for all 263 archive instances.
- [x] G4c2: floating/conversion semantic evidence, exact providers (v168).
- [ ] G4c3: checked terminal paths, local tables/data and
  compatibility helpers, core libc and optional runtime semantics.
- [ ] G2 parent and G5-G7.

179 member instances (106 remaining byte identities) are not
directly exercised by v167; historical evidence still to reconcile.
No exhaustive proof or duplicate full execution run claimed.
DAS size deferred. No production install or commit.
Evidence: HOME/tmp/gcc-task-g4-integer-v167.gE1LCmQ8.
PDP6-GCC-RUNTIME-INTEGER-REBASE-20261205-V167.json.
SHA256: 4593fff8bc6493989a4a97ad2c910162ece8772949042cd6125b7758930b8552.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-INTEGER-20261205-V167.MD.
source_complete=false, deployment_ready=false.


#### G4c2 floating runtime semantic qualification (2026-12-05 v168)

- [x] All 23 libgcc floating/conversion exports per four profiles,
  plus ten native-only KCC conversion entry points on both archs.
- [x] 112 exact image/map links, 224 guest runs, 20352 oracle
  calls; 75 direct member instances and 47 distinct objects.
- [x] Two identical independent revalidation ledgers; exact
  cumulative member/export coverage joined to v167.
- [x] Cumulative 159/263 member instances and 91/150 distinct
  object identities directly exercised; 302 links, 604 guest runs,
  53704 calls.
- [ ] G4c3: checked terminal paths, table/data and compatibility
  classification, remaining libc/optional runtime semantics.
- [ ] G2 parent and G5-G7.

Bounded deterministic witnesses, not a full historical F-phase
replay or all-input proof. No implementation change or second
full execution run. DAS size deferred; no install or commit.
Evidence: HOME/tmp/gcc-task-g4-float-v168.Zz2Zchke.
PDP6-GCC-RUNTIME-FLOAT-REBASE-20261205-V168.json.
SHA256: 94bded49643a5cdce48fec72377b6420824b0e9cd9ece8c49d2cdfe5c61cd343.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-FLOAT-20261205-V168.MD.
source_complete=false, deployment_ready=false.


#### G4c3a libgcc compatibility and terminal paths (2026-12-05 v169)

- [x] 88 exact image/map links, 176 AAP/SIMH guest runs,
  76 terminal links (72 overflow and four direct abort controls).
- [x] Five local BADL tables in each of four profiles:
  134 affine intervals per profile, 2144 executed endpoints.
- [x] __main, __gcc_bcmp and __clear_cache execution; explicit
  structural scope for 28 compatibility/data member instances,
  including extended BADX exclusion and unsupported dummy divider.
- [x] All 220 libgcc member instances have export dispositions.
  Cumulative 223/263 instances, 122/150 distinct identities
  accounted for (execution, data, or explicit exclusions).
- [x] Two audit-only manifests match the execution manifest.
- [ ] G4c3b: 40 optional member instances (28 distinct identities):
  libc/string/byte, ctype, heap, math/errno, stdio and console.
- [ ] G2 parent and G5-G7.

No repeat full execution run or arbitrary overflow/all-input
proof. No implementation change. DAS size deferred; no install
or commit.
Evidence: HOME/tmp/gcc-task-g4-compat-v169.vwf6PNtf.
PDP6-GCC-RUNTIME-COMPAT-20261205-V169.json.
SHA256: ebac747a0fb9e8622c2e5909fc54c4ef27b6f83eabcc14390d9a89292c78a980.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-COMPAT-20261205-V169.MD.
source_complete=false, deployment_ready=false.


#### G4c3a remaining libgcc contracts (2026-12-05 v169)

- [x] All 18 remaining exports per libgcc profile accounted for.
  All local byte-pointer adjustment tables: 134 affine intervals,
  50855839 slot/difference combinations per profile; 268 endpoint
  witnesses per profile on both PDP-6 emulators.
- [x] Byte comparison, cache no-op, startup no-op, checked SI/DI
  overflow and actual abort; 68 terminal cases per full run.
- [x] All 220 libgcc member instances accounted for: 192 with
  guest evidence, 28 static classifications. Extended pointer
  tables excluded; generic division dummy not a division helper.
- [x] Two full runs: each 80 links, 160 guest executions. Images
  and results match; three SIMH post-HALT disassembly differences
  retained in raw evidence. Two identical revalidation ledgers.
- [ ] G4c3b: remaining 40 optional member instances (28 identities),
  core libc, ctype, heap, math, stdio and console adapter.
- [ ] G2 parent and G5-G7.

Cumulative 195/263 instances (108/150 identities) with guest
evidence, 28 instances (14 identities) static classification.
No implementation change. No exhaustive numerical or hosted
runtime proof. DAS size deferred; no install or commit.
Evidence: HOME/tmp/gcc-task-g4-remaining-v169.ycwbjYJp.
PDP6-GCC-RUNTIME-REMAINING-REBASE-20261205-V169.json.
SHA256: ea5989f88652a5a1de72fc34e42fcb326827e7587054040333f09d596d081e20.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-REMAINING-20261205-V169.MD.
source_complete=false, deployment_ready=false.


#### G4c3b1 core libc and ctype semantics (2026-12-05 v170a)

- [x] 74 exact image/map links, 148 AAP/SIMH guest results,
  all remaining core libc exports on both ABIs and native ctype.
- [x] Memory/BLT/string/packed-byte tests; bounded independent
  search witnesses (960 per profile); all 512 C-locale characters
  plus EOF. Exact caller relocation and provider identities.
- [x] 25 additional member instances, 13 distinct identities.
  Cumulative 248/263 instances and 135/150 identities with
  dispositions. Two audit-only manifests equal execution.
- [x] G4c3b2 (v171a): remaining 15 instances and distinct identities:
  heap, math/errno, stdio v1/v2/v3 and native console adapter.
- [ ] G2 parent and G5-G7.

Initial Cartesian search stopped for simulator wall-time cost;
v170a bounded matrix retains 42 completed non-search cells,
adds 32 new cells. No full v170 result or exhaustive proof.
No implementation change. DAS size deferred; no install or commit.
Evidence: HOME/tmp/gcc-task-g4-core-v170.bkryrf6v.
PDP6-GCC-RUNTIME-CORE-20261205-V170A.json.
SHA256: a59614196234308a1e0698e6cc9565c0888f7e3b9f4bc9eb8cdf0ea19f0f7cad.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-CORE-20261205-V170A.MD.
source_complete=false, deployment_ready=false.


#### G4c3b2 remaining optional runtime semantics and G4 closure (2026-12-05 v171a)

- [x] 102 exact image/map links, 204 AAP/SIMH runs, all 15
  remaining member instances (15 distinct objects).
- [x] Heap, math/errno, stdio v1/v2/v3, explicit callback and
  mock WRITECHAR console semantics; actual provider identities.
- [x] Two genuine console veneer links and two missing-veneer
  controls; no booted monitor execution claimed.
- [x] Every export of all 263 instances (150 distinct objects)
  accounted for: 235/136 guest, 28/14 static/excluded.
- [x] 566 cumulative exact semantic links, 1132 guest runs.
  Two final source-bound G4 ledgers identical.
- [ ] G2 parent reconciliation and G5-G7.

G4 closed in bounded compiler-facing scope. Finite witness
execution, not full dynamic path or pricing proof. Initial GCC
variadic include-path error and veneer oracle literal corrected.
No implementation change or repeated full execution matrix.
DAS size deferred; no production installation or commit.
Evidence: HOME/tmp/gcc-task-g4-optional-v171.aEGLRAAl.
PDP6-GCC-RUNTIME-FINAL-20261205-V171A.json.
SHA256: b34aa99ca3dee98402e5f076322649f555b735e1b9784869b6bb4d128ed93bcd.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-OPTIONAL-FINAL-20261205-V171A.MD.
source_complete=false, deployment_ready=false.


#### G5a1 scalar domain / named record array selector repair (2026-12-05 v172a)

- [x] Reproduce direct dynamic right-half member-array selector
  bug on both models: 01234 instead of 1.
- [x] Correct shared native reference coordinate eligibility
  for named word-addressed records with dynamic member subscripts.
- [x] Private corrected cc1; 104 exact image/map links, 208
  guest checks, two identical evidence audits. All 20 archives
  and 263 members rebuild exactly.
- [x] Rebase G1-G3 compiler source/tool and bounded emitted corpus
  evidence to the new cc1 (v173; G2 semantic parent remains open).
- [ ] General scalar predicate, standalone-store pricing and
  remaining G5 semantic/cost domains.
- [ ] G2 parent and G6-G7.

Initial wider failure and shared dump collision not counted as
passing. No measured speed/RAM comparison, production install or
commit. DAS size deferred. G4 member identities retained.
Evidence: HOME/tmp/gcc-task-g5-scalar-v172.hmeqK0bG.
Candidate: prefix-v172a.
PDP6-GCC-SCALAR-DOMAIN-REPAIR-20261205-V172A.json.
SHA256: fe8c547af8712f2a3c3c3ca5aba521cd8a8253390bb68f12c001861e1d7a22d0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-DOMAIN-20261205-V172A.MD.
source_complete=false, deployment_ready=false.


#### G5a2 compiler evidence rebase (2026-12-05 v173)

- [x] Actual corrected cc1: 568 unchanged MD definitions,
  563 generated rows, 64 profile states; six regenerated
  tables byte-identical. 577 output paths and 104 lowering
  root identities retained. Exact reviewed backend delta.
- [x] Recompile 72 G3 objects: 60 byte-identical, 12 changed
  byte-pointer torture configurations. 12 exact image/map
  replays and 24 guest results PASS.
- [x] 7004 relocations (previously 7068); unchanged form domain,
  ABI and import/export identities (offsets may change).
  All 20 archive hashes and G3 tool/source identities verified.
- [x] Two identical audit manifests; three negative controls reject.
- [ ] General scalar predicate, standalone-store pricing and
  remaining G2/G5 semantic domains; G6/G7.

No production change in v173. Retained object-level evidence
is not a full historical guest replay or general semantic proof.
No speed measurement or deployment. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-rebase-v173.0gIYadBB.
PDP6-GCC-SCALAR-DOMAIN-REBASE-20261205-V173.json.
SHA256: 116108f693ac36e29cc6525ba95ff5e4dcc8ec6d199a717f8ea7937d596676e0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-DOMAIN-REBASE-20261205-V173.MD.
source_complete=false, deployment_ready=false.


#### G5a3a direct standalone scalar-store pricing (2026-12-05 v174a)

- [x] Actual cc1 audit identifies three recognized direct
  stores with missing prices: scalar QI MOVEM, scalar HI HRRM,
  full-word HI zero-extension HRRZM.
- [x] One bounded shared helper for both cost hooks:
  5650/8216/8216 ticks (6/8/8 GCC cost units). No MD or
  general scalar predicate change.
- [x] 444 old and 444 new recognition/cost probes; six
  corrected positives, other 438 records identical.
  62496 existing ordinary word timing samples validated.
- [x] 104 exact semantic links, 208 guest results, all 104
  assembly/object/image/map identities preserved. 20 archives
  and 263 members independently rebuilt byte-identically.
- [x] 72 G3 objects unchanged; 568 definitions, 563 generated
  rows, 64 profiles and six generated tables preserved.
  Two identical audit ledgers for each cost/semantic/rebase.
- [ ] G5a3b: general scalar MEM predicate and remaining
  standalone store forms, including metadata/frame fallback.
- [ ] Remaining G2/G5 semantic/pricing and G6-G7.

No observed code-size or measured speed improvement; bounded
model prices, not physical timing. No general predicate proof,
full historical replay, production installation or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-store-price-v174.Cq0jVXly.
Candidate: prefix-v174a.
PDP6-GCC-SCALAR-PRICE-FINAL-20261205-V174A.json.
SHA256: 5135e05614b4f3fabe02de990887b8ba66965f280bd97e46c1cb6ed86e7092c3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-PRICE-20261205-V174A.MD.
source_complete=false, deployment_ready=false.


#### G5a3b1 scalar field insert correctness repair (2026-12-05 v175a)

- [x] Reproduce destructive low-nine-bit insert into full word:
  old MOVEM loses upper 27 bits; both PDP-6 models fail.
- [x] Require proven narrow declaration for destructive scalar
  selection; use existing field insert emitter otherwise.
  Three MD definitions changed; general predicate unchanged.
- [x] 120 exact links, 240 guest results pass; four separate
  old/new controls. Previous 104 semantic and 72 G3 objects
  byte-identical. All 20 archives/263 members rebuilt exactly.
- [x] Regenerated 568 definitions, 563 rows, 64 profiles and
  six compiler tables verified; two matching audit passes.
- [ ] General metadata/frame fallback predicate and remaining
  standalone-store pricing; other G2/G5 domains; G6/G7.

Bounded local qualification, not all-CPU or all-metadata proof.
No measured speed/RAM change, production install or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-scalar-metadata-v175.FZ2Z5ozH.
Candidate: prefix-v175a.
PDP6-GCC-SCALAR-FIELDS-FINAL-20261205-V175A.json.
SHA256: 59c61f031017f3a01a9a838e735eaafe68685fa5e4aa54e2b393e636577e24b8.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-FIELDS-20261205-V175A.MD.
source_complete=false, deployment_ready=false.


#### G5a3b2a scalar metadata and frame qualification (2026-12-05 v176a)

- [x] Actual cc1 metadata classifier matrix: 240 shapes,
  12 profiles, 2880 probes; 8 narrow-slot, 113 general-only,
  119 rejected. No profile differences.
- [x] 96 exact semantic links, 192 guest results. Stack pointer
  insertion, packed storage and new volatile local pointer/
  scalar/record-array guard fixture.
- [x] Two matching audit-only revalidations of both manifests.
- [ ] G5a3b2b: bind broad-only classification to actual legal
  producer/consumer RTL; general frame fallback and remaining
  standalone store pricing.
- [ ] Remaining G2/G5 domains and G6-G7.

Initial compile-only/stdio fixture links excluded; all final cells
executed. No new implementation change, speed/RAM measurement,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-frame-v176.Gl2gFElM.
Candidate: prefix-v175a.
PDP6-GCC-SCALAR-METADATA-FINAL-20261205-V176A.json.
SHA256: c0d2ce986e4959fde9478ec7f1711433d0bad0bc7a9fe51152ac444c7d4f285f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-METADATA-20261205-V176A.MD.
source_complete=false, deployment_ready=false.


#### G5a3b2b bounded actual scalar provenance (2026-12-05 v177)

- [x] 200 unique v175a/v176a caller configurations recompiled
  under actual cc1 GDB trace; all assembly hashes identical.
- [x] 1444 accepted calls at 15 branch/caller sites, all scalar
  flag; no frame fallback observed. Every accepted MEM has
  integer VAR/PARM declaration metadata and known zero offset.
  All 88 gen_movhi calls concern 18-bit scalar declarations.
- [x] Both fallback trace positive controls pass; repeated
  evidence validation matches both reports.
- [ ] Unobserved producer/consumer domains and remaining
  standalone-store / indexed/indirect pricing; G2/G5-G7.

No blanket frame fallback removal or complete predicate proof.
No new compiler defect, implementation change, guest execution,
runtime rebuild, speed/RAM measurement, install or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-provenance-v177.Gh7TnT1q.
PDP6-GCC-SCALAR-PROVENANCE-FINAL-20261205-V177.json.
SHA256: 1243744f8d72f3f1c5d75cae237e64b25861f361f7994e2d1ccc166f74b0f728.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-PROVENANCE-20261205-V177.MD.
source_complete=false, deployment_ready=false.


#### G5a3c preserving field-store pricing (2026-12-05 v178a)

- [x] Three recognized but unpriced field-store shapes:
  masked QI, QI subreg and HI subreg low-field inserts.
- [x] Bounded shared helper: proven direct-symbol full-word
  integer declaration, known zero offset, alignment and
  no destination side effects. DPB 13167, HRRM 8216 ticks.
- [x] 480 probes per compiler: 12 corrected, 468 unchanged.
  62496 word samples and 400 byte components validated.
- [x] 120 exact links, 240 guest results pass. All 120 prior
  objects/images/maps, all 72 G3 objects, all 20 runtime
  archives and 263 members unchanged. MD/profile and six
  generated table identities retained. Matching audits.
- [ ] Remaining indexed/indirect and uncertain-metadata
  scalar/store pricing; general fallback producer reachability.
- [ ] Other G2/G5 domains and G6-G7.

No measured RAM/speed improvement or new v176a/v177 replay,
no production installation or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-field-price-v178.nPdMOz2l.
Candidate: prefix-v178a.
PDP6-GCC-FIELD-PRICE-FINAL-20261205-V178A.json.
SHA256: 0fcc446630efca79f6765a92aea8d4f60b3f3db89ac1f321d8211105d62d1100.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FIELD-PRICE-20261205-V178A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d1 indexed and indirect HRRZM pricing (2026-12-05 v179b)

- [x] Ordinary indexed/indirect HRRZM priced by existing core
  overlap model with binary-read rather than MOVEM schedule.
- [x] 1512 probes per compiler, 40 corrected, 1472 unchanged.
  62496 word samples, 224 additional EA bounds and five
  representative schedule witnesses validated.
- [x] 120 exact links, 240 guest runs, all prior 120 semantic
  objects/images/maps, 72 G3 objects, 20 runtime archives and
  263 member instances unchanged. MD/profile and six tables
  unchanged. Two identical retained-evidence audits.
- [ ] Remaining indexed narrow/field stores and uncertain
  metadata, symbolic indexed and other excluded address forms.
- [ ] General predicate reachability, remaining G2/G5 and G6-G7.

Corrected v179b probe harness explicitly establishes unaligned
MEM metadata; v179a compiler unchanged by this correction.
No measured RAM/speed improvement or exhaustive new guest
EA fixture. No production installation or commit. DAS deferred.
Evidence: HOME/tmp/gcc-task-g5-index-store-v179.k6AtUcWc.
Candidate: prefix-v179a.
PDP6-GCC-INDEX-STORE-FINAL-20261205-V179B.json.
SHA256: a387fab69ff49c3e5e9e71396644f410502f95c63e92e5feaba7e67b44803027.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INDEX-STORE-20261205-V179B.MD.
source_complete=false, deployment_ready=false.


#### G5a3d2 indexed narrow scalar store pricing (2026-12-05 v180a)

- [x] Price proven word-addressed indexed QI MOVEM and HI
  HRRM using actual declaration metadata and shared EA model.
- [x] 2112 probes per compiler: 48 corrected, 2064 unchanged.
  62496 word samples and 192 additional EA bounds validated.
- [x] 120 exact links, 240 guest results pass. All 120 prior
  assemblies/objects/images/maps, 72 G3 objects, 20 runtime
  archives and 263 member instances unchanged. MD/profile
  inventory and six generated tables unchanged. Matching audits.
- [ ] G5a3d3 indexed preserving field-store pricing.
- [ ] Other excluded scalar metadata/address forms, general
  fallback provenance, remaining G2/G5 domains and G6-G7.

No measured RAM/speed improvement or exhaustive new guest
EA fixture. No new v176a/v177 replay, install or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-narrow-index-v180.fW240mdt.
Candidate: prefix-v180a.
PDP6-GCC-NARROW-INDEX-FINAL-20261205-V180A.json.
SHA256: 1db67a1bc3a572873553b4f6ddfe06074223d466545b85e5ab5a844562ff6c7c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NARROW-INDEX-20261205-V180A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d3 indexed preserving field-store pricing (2026-12-05 v181a)

- [x] Reuse explicit-field timing for proven full-word indexed
  masked QI and narrow subreg stores: DPB 14578, HRRM 8216-8296.
- [x] 1392 probes per compiler: 96 corrected, 1296 unchanged.
  62496 word samples, 400 byte components, 128 EA bounds.
- [x] 120 exact links, 240 guest results pass. Prior 120
  assembly/object/image/map identities, 72 G3 objects, 20
  archives and 263 members unchanged. MD/profile inventory
  and six generated tables unchanged; matching audits.
- [ ] Remaining symbolic indexed, indirect and ambiguous
  scalar/field domains; general fallback reachability.
- [ ] Other G2/G5 and G6-G7 obligations.

No measured speed/RAM change or exhaustive new guest EA
fixture, v176a/v177 replay, production installation or commit.
DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-field-index-v181.a5tnl84O.
Candidate: prefix-v181a.
PDP6-GCC-FIELD-INDEX-FINAL-20261205-V181A.json.
SHA256: 38744a78d6fc3e261267d47d3326ffd9ca3af9e01bd7205e79acfb88caa447b6.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FIELD-INDEX-20261205-V181A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d4 symbolic indexed store pricing (2026-12-05 v182b)

- [x] Share ordinary local symbolic index guard and existing
  unknown-Y carry prices across narrow, zero-extending and
  preserving field stores.
- [x] 1080 probes per compiler: 140 corrected, 940 unchanged.
  62496 word samples, 400 byte components and 336 EA bounds.
  Corrected audit expectation for eight legitimate unflagged
  narrow frame fallbacks; candidate unchanged.
- [x] 120 exact links, 240 guest results pass. All 120 prior
  assemblies/objects/images/maps, 72 G3 objects, 20 runtime
  archives and 263 members unchanged. MD/profile inventory
  and six generated tables unchanged; matching audits.
- [ ] Indirect reconstruction and remaining excluded
  scalar/field and metadata domains; fallback reachability.
- [ ] Other G2/G5 and G6-G7 obligations.

No measured speed/RAM improvement, exhaustive symbolic
relocation/guest EA fixture, v176a/v177 replay, install or
commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-symbol-index-v182.9g7JEj9s.
Candidate: prefix-v182a.
PDP6-GCC-SYMBOL-INDEX-FINAL-20261205-V182B.json.
SHA256: 15f3b6826a21bff0afc11481d7fab678737fa41fd6ccdf5a56f471f68f860413.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SYMBOL-INDEX-20261205-V182B.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5a indirect field reconstruction pricing (2026-12-05 v183a)

- [x] Correct HRRZ pointer-fetch overlap in existing rebuilt
  field access model; admit proven zero-offset full-word
  declaration-backed nested SI field stores.
- [x] 10584 probes per compiler: 80 new prices, 48 corrected
  store and 36 corrected load prices; 10420 unchanged.
  62496 word samples, 400 byte components, 176 EA bounds.
- [x] Actual emitter fragments assembled into independent
  preservation oracle; 72 stores and 72 readbacks on each
  of both PDP-6 emulators. Exact DXR/map replay.
- [x] 120 ordinary exact links, 240 guest runs, all prior
  120 assembly/object/image/map hashes, 72 G3 objects,
  20 archives and 263 members unchanged. MD/profile inventory
  and six generated tables unchanged; matching audits.
- [ ] G5a3d5b optional ADDI / PLUS(MEM,Y) output provenance
  and prior unrecognized anonymous price domain.
- [ ] Remaining scalar metadata/fallback and G2/G5-G7.

No natural producer proof from synthetic emitter guest,
measured speed/RAM improvement, new v176a/v177 replay,
production installation or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-rebuild-field-v183.bVRLVwlp.
Candidate: prefix-v183a.
PDP6-GCC-REBUILD-FIELD-FINAL-20261205-V183A.json.
SHA256: adad35f19d10ee2ef4cf07a80d40ddbbc8767e1d9ef127e34d6dc2ac3b2862e7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBUILD-FIELD-20261205-V183A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5b displaced indirect field selector repair (2026-12-05 v185a)

- [x] Reproduce negative-offset ADDI carry into pointer I/X:
  old TLO corrupts adjacent memory on AAP and SIMH.
- [x] Replace full selector half with HRLI after nonzero
  displacement; keep zero-displacement TLO. Same instruction
  count and scratch requirement.
- [x] 189 stores/189 readbacks per emulator, seven offsets,
  three widths, wrap and neighbour checks. Minimal old/new
  controls pass their corrected expected failure/success.
- [x] Reject invalid anonymous nested address prices:
  4320 probes per compiler, 20 removed, 4300 unchanged.
- [x] 120 ordinary links, 240 guest runs, prior 120 semantic
  and 72 G3 objects, 20 archives/263 members unchanged.
  MD/profile and six tables unchanged; matching audits.
- [ ] Natural derived-address producer reachability, AC0
  alias/interference, remaining scalar metadata/fallback,
  pair operands and G2/G5-G7 obligations.

Initial minimal expected octal word corrected by masking;
ad hoc tools PYTHONPATH corrected. No new displacement
cost estimate, measured RAM/speed improvement, installation
or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-selector-v185.hubMx1VS.
Candidate: prefix-v185a.
PDP6-GCC-SELECTOR-FINAL-20261205-V185A.json.
SHA256: 933b3ff24ca41fe3b37b2525109a861d660cd1b227e5953001df6a6e5ebf16d8.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SELECTOR-20261205-V185A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5c AC0 field reconstruction provenance (2026-12-05 v186)

- [x] Review fixed AC0 and explicit split-store/fragment callers.
- [x] 200 retained caller assemblies identical; 2392 final emitter
  calls, 44 genuine reconstructions, all nonzero data registers.
- [x] 84 additional exact links, 168 guest runs PASS; 1116 more
  traced output calls and new packed cross-word preservation fixture.
- [x] Actual emitter synthetic AC0-source collision reproduced;
  five valid controls pass on both models. Two matching audits.
- [ ] Natural split-store AC0 and derived-address producer reachability,
  remaining alias/interference, scalar metadata/fallback, pair
  operands and G2/G5-G7.

No natural failure established, no compiler change or runtime rebuild,
measured RAM/speed change, install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-ac0-v186.rWwOb7L0.
Candidate: HOME/tmp/gcc-task-g5-selector-v185.hubMx1VS/prefix-v185a.
PDP6-GCC-AC0-FINAL-20261205-V186.json.
SHA256: 542d8ad93a379d3adaaf79cc1c2759e662fca53a77cc5850b0e8053e9f43dfed.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-AC0-PROVENANCE-20261205-V186.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5d named packed scalar lowering (2026-12-05 v187c)

- [x] Natural named volatile packed-word regression fails on both
  models; first correction exposes independent memory-home parameter
  failure. Preserve both negative control cohorts.
- [x] Admit proven direct volatile and memory-resident parameter
  scalar roots to early physical slices, preserving volatility and
  assignment value without a reread.
- [x] 316 candidate exact links, 632 guest runs PASS; six old/mid
  negative control links and 12 expected-failure guest results.
- [x] All 284 prior assemblies, 72 G3 objects, 20 archives and
  263 runtime members unchanged; MD/profile/table rebase passes.
- [x] Actual late split calls 54 old / 18 intermediate / 0 new;
  48 volatile assignment functions have exact destination accesses.
  Two matching audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-split-v187.2h2wI2TG.
Candidate: prefix-v187c.
PDP6-GCC-PACKED-NAMED-FINAL-20261205-V187C.json.
SHA256: 89168a42a186555c5145110fcddbc90fc8de57336bf5bf7928c923deae16e390.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-NAMED-20261205-V187C.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5e volatile packed array and parameter lowering (2026-12-05 v188a)

- [x] Reproduce constant/dynamic array, volatile memory-home parameter
  and multidimensional packed scalar failures.
- [x] Admit already proven continuous-record array element and parameter
  roots in the volatile access guard; retain physical coordinates.
- [x] 364 candidate exact links, 728 guest runs PASS; five old
  negative control links and ten expected-failure results.
- [x] 316 historical assemblies, 72 G3 objects, all 20 archives and
  263 runtime members identical. MD/profile/table rebase passes.
- [x] Old late split calls 36, new zero; 32 exact constant-index
  assignment functions without reread. Two matching audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-volatile-array-v188.nLJBW3G3.
Candidate: prefix-v188a.
PDP6-GCC-PACKED-VOLATILE-ARRAY-FINAL-20261205-V188A.json.
SHA256: eb1e17d9a49d821844ac8576ae18f08fdbef7f8b77111a2664e30795a1e95e4e.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-VOLATILE-ARRAY-20261205-V188A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5f dynamic packed parameter subobjects (2026-12-05 v189a)

- [x] Reproduce dynamic packed parameter stride error on both models.
- [x] Admit proven memory-home continuous-record parameter scalar
  subobjects with dynamic byte strides in the existing coordinate walker.
- [x] 380 candidate exact links, 760 guest runs PASS; three old
  negative control links and six expected-failure results.
- [x] 364 historical assemblies, 72 G3 objects, all 20 archives
  and 263 members identical. MD/profile/table rebase passes.
- [x] 12 old/0 new late split calls in focused traces.
  Two matching retained-evidence audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-param-array-v189.cDz1WP8S.
Candidate: prefix-v189a.
PDP6-GCC-PACKED-PARAM-ARRAY-FINAL-20261205-V189A.json.
SHA256: c60f4b95d118ec20aa730e31fa3a22bb0750a31dd729c8b6e979c358149560b3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-PARAM-ARRAY-20261205-V189A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5g packed subobjects of named enclosing aggregates (2026-12-05 v190a)

- [x] Reproduce the enclosing-record volatile scalar failure.
- [x] Accept proven named word-addressed record and union roots
  in the existing physical-coordinate path.
- [x] 396 candidate exact links, 792 guest runs PASS; three old
  negative control links and six expected-failure results.
- [x] 380 historical assemblies, 72 G3 objects, all 20 archives
  and 263 members identical. MD/profile/table rebase passes.
- [x] 12 old/0 new late split calls; 32 assignment deposit checks.
  Two matching retained-evidence audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-nested-root-v190.89o7BPl1.
Candidate: prefix-v190a.
PDP6-GCC-PACKED-NESTED-ROOT-FINAL-20261205-V190A.json.
SHA256: 11ed037e17e9f8a7d22918fe66faea2699e250cac79e2184488746b2c2cf792f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-NESTED-ROOT-20261205-V190A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5h packed indirect and parameter enclosing roots (2026-12-05 v191a)

- [x] Reproduce indirect and dynamic word-stride parameter failures.
- [x] Admit proven word-addressed indirect and memory-home parameter
  roots; preserve word-stride coordinates in physical scalar lowering.
- [x] 428 candidate exact links, 856 guest runs PASS; four old
  negative control links and eight expected-failure results.
- [x] 396 historical assemblies, 72 G3 objects, all 20 archives
  and 263 members identical. MD/profile/table rebase passes.
- [x] 22 old/0 new late split calls; two matching retained audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-indirect-root-v191.xJho5gAd.
Candidate: prefix-v191a.
PDP6-GCC-PACKED-INDIRECT-ROOT-FINAL-20261205-V191A.json.
SHA256: 0c8a9b71af336ef7cd0b0ba7e58e3150759442a00d67b6b38cc6a78ec8ec18e6.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-INDIRECT-ROOT-20261205-V191A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5i packed union root qualification (2026-12-05 v192)

- [x] Qualify indirect and memory-home union roots with dynamic
  word strides, three crossing field positions and one-word
  register/memory-home parameter forms.
- [x] 32 new exact links, 64 guest results PASS; 700 traced calls
  without nested/derived reconstruction or late scratch stores.
- [x] Twenty O2 selector/function checks and two matching audits.
- [x] Bind unchanged v191a source, compiler, tools and archives.
  Retain 428 prior links; 460 distinct bounded cells overall.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, general alias/interference,
  pair operands and G2/G5-G7.

No compiler change, runtime rebuild, measured RAM/speed improvement,
full cross-CPU sweep, production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-union-root-v192.wxtrpVHL.
Candidate remains v191a.
PDP6-GCC-PACKED-UNION-FINAL-20261205-V192.json.
SHA256: fefc246890c827003c14b0ea4cc59ba773730ef286ed3ca709550d8babcf86f5.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-UNION-20261205-V192.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5j packed byte-stride subobjects of word roots (2026-12-05 v193a)

- [x] Reproduce the mixed-stride packed scalar failure on both models.
- [x] Preserve the byte/word displacement distinction, convert word
  roots to byte zero for mixed strides and use existing physical lowering.
- [x] 476 candidate exact links, 952 guest runs PASS; three old controls
  and six expected-failure results.
- [x] 460 historical assemblies, 72 G3 objects, all 20 archives and 263
  members identical. MD/profile/table rebase passes.
- [x] 36 old/0 new late split calls. Two matching retained audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  mixed dynamic word/byte strides and narrower fields, remaining scalar
  metadata/fallback, alias/interference, pair operands and G2/G5-G7.

No measured RAM/speed improvement; corrected dynamic access requires
more instructions than the old erroneous sequence. No full cross-CPU
sweep, production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-mixed-stride-v193.D4Kn96qw.
Candidate: prefix-v193a.
PDP6-GCC-PACKED-MIXED-STRIDE-FINAL-20261205-V193A.json.
SHA256: b9306acca0ff762b36dd59bb387f8bc2754f30000ab19bf858c30430aaafa462.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-MIXED-STRIDE-20261205-V193A.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5k combined packed word/byte stride qualification (2026-12-05 v194)

- [x] Qualify combined dynamic word and byte strides, narrower
  signed/unsigned crossing fields and aligned nine-bit parameter fields.
- [x] 32 new exact links, 64 guest results PASS; 116 traced calls
  in byte fixture, dynamic grid uses ordinary word operations.
- [x] Sixteen O2 function checks and two matching evidence audits.
- [x] Bind unchanged v193a sources, compiler, tools and archives.
  Retain 476 previous cells; 508 distinct bounded cells overall.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  mixed-stride pair fields, general scalar metadata/fallback,
  alias/interference, exceptional RTL and G2/G5-G7.

No compiler change, runtime rebuild, measured RAM/speed improvement,
full cross-CPU sweep, production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-mixed-grid-v194.cHiCCilo.
Candidate remains v193a.
PDP6-GCC-PACKED-MIXED-GRID-FINAL-20261205-V194.json.
SHA256: 43f5ef21c1883c73679f77eb0d81491eafefa54b6d48387e56f7fe9cd4df34d3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-MIXED-GRID-20261205-V194.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5l mixed-stride D-format pair fields (2026-12-06 v195b)

- [x] Reproduce the mixed-stride D-format pair failure on both models.
- [x] Admit DFmode to existing physical-coordinate pair lowering;
  retain the other pair-mode exclusions.
- [x] 540 candidate exact links, 1080 guest runs PASS; three old
  controls and six expected failures.
- [x] Independent 24-word representation oracle in 16 new cells.
- [x] 508 historical assemblies, 72 G3 objects, all 20 archives
  and 263 members identical. MD/profile/table rebase passes.
  Two matching retained audits.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  mixed-stride SCmode, volatile/memory-home pair fields, general
  scalar metadata/fallback, alias/interference and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-mixed-pair-v195.ygrXOtFC.
Candidate: prefix-v195b.
PDP6-GCC-PACKED-MIXED-PAIR-FINAL-20261206-V195B.json.
SHA256: 5de649ba98bc3b7738af310abdfd73ee4e3ee93cfbdca73ca40fb5b8e7da2136.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-MIXED-PAIR-20261206-V195B.MD.
source_complete=false, deployment_ready=false.


#### G5a3d5m volatile and memory-home D-format pairs (2026-12-06 v196a)

- [x] Reproduce volatile mixed-stride and by-value pair failures.
- [x] Admit DFmode through existing memory-home and volatile root
  guards, preserving volatile MEM metadata at all static consumers.
- [x] 572 candidate exact links, 1144 guest runs PASS; six old
  controls and twelve expected failures.
- [x] Sixteen volatile physical-word oracle cells and twenty O2
  final RTL volatility checks.
- [x] 540 historical assemblies, 72 G3 objects, all 20 archives
  and 263 members identical; two matching retained audits.
- [ ] Mixed-stride SCmode and other pair layouts; repeated middle
  word accesses and volatile physical transaction semantics.
- [ ] Natural nested split-store AC0 and derived-address reachability,
  remaining scalar metadata/fallback, alias/interference and G2/G5-G7.

No measured RAM/speed improvement, full cross-CPU sweep,
production install or commit. DAS size deferred.
Evidence: HOME/tmp/gcc-task-g5-volatile-pair-v196.RCR84OqQ.
Candidate: prefix-v196a.
PDP6-GCC-PACKED-VOLATILE-PAIR-FINAL-20261206-V196A.json.
SHA256: 04f8eb4beb5fc46909ad7fcdbce5437fcc2748104cd652c369f27b89bcce1342.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-VOLATILE-PAIR-20261206-V196A.MD.
source_complete=false, deployment_ready=false.


#### G5 packed SF and full-width constant conversion (2026-12-06 v197b)

- [x] Repair full-width packed SFmode coordinate lowering and raw-bit
  assignment/result handling in expr.c.
- [x] Repair the 32-bit truncation in the SF constant encoding and
  decoding interfaces (real.c), and raw constant RTL (emit-rtl.c).
- [x] 48 new configurations, 96 fresh guest passes; six v196a negative
  control executions. Recompile all 572 historical assemblies exactly;
  retain 1144 previously verified guest results, not fresh executions.
- [x] Source-rebuild 20 archives / 263 members; 72 G3 objects and six
  generated tables identical. Consolidate validation after related fixes.
- [ ] Remaining packed pair modes, volatile transaction semantics,
  nested AC0 interference, derived reachability, and G2/G5-G7 coverage.

Candidate: HOME/tmp/gcc-packed-sf-v197.nauzWRgi/prefix-v197b.
Manifest: PDP6-GCC-PACKED-SF-FINAL-20261206-V197B.json.
SHA256: 287d3215f8eed03d9554e9595a04db383558e14dfcc71cfc7a905a5c412d8bec.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-SF-20261206-V197B.MD.
No production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 shared-word packed pair accesses (2026-12-06 v198b)

- [x] Repair the shared 72-bit physical access path in expr.c:
  read middle word once, construct complete middle-word stores,
  preserve boundaries, access two words when aligned.
- [x] 16 new and 76 changed historical configurations, plus 32
  existing SCmode configurations; 248 fresh candidate guest passes.
  544 historical assemblies unchanged, 1088 retained guest results.
- [x] Four v197b O2 controls reproduce duplicate middle-word
  references; 32 old and 32 new fixed assembly/RTL function checks.
- [x] Rebuild 20 archives / 263 members; 72 G3 objects and six
  generated tables remain identical. New O2 PDP-6 regression
  TEXT decreases by 61 words; DATA/BSS unchanged.
- [ ] Mixed-stride SCmode, other pair layouts, dynamic volatile
  bus-level qualification, AC0/derived reachability and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-pair-v198.FRBL3kd1/prefix-v198b.
Manifest: PDP6-GCC-PACKED-PAIR-ACCESS-FINAL-20261206-V198B.json.
SHA256: a6fe77351739decf3aa9084091aaf4a3f9462d0eccd9fe35f9b7767ba18f7188.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-PAIR-ACCESS-20261206-V198B.MD.
No production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 packed integer pairs (2026-12-06 v199b)

- [x] Repair full-width packed DImode physical lowering, including
  mixed byte stride, volatile roots, by-value parameters, conversions
  and local constructors, reusing the v198b raw pair helper.
- [x] 32 new configurations / 64 fresh guest passes across both
  integer ABIs, base/PDP-6 and O0/O1/O2/Os. Four old controls,
  eight expected failures. 32 fixed assembly/RTL function checks.
- [x] All 668 historical assemblies byte-identical; retain 1336
  verified guest results through their actual artifact origins.
- [x] Rebuild 20 archives / 263 members; 72 G3 objects and six
  generated tables remain identical.
- [ ] Mixed-stride SCmode and other pair layouts, dynamic volatile
  bus-level qualification, AC0/derived reachability and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-di-v199.XueslEgu/prefix-v199b.
Manifest: PDP6-GCC-PACKED-DI-FINAL-20261206-V199B.json.
SHA256: 9a92ff147599b42ffbaf2d0d6010d7270479e0344a0bdc6fab5977bebd01fadc.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-DI-20261206-V199B.MD.
No RAM/speed claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 early packed word store splitting (2026-12-06 v200b)

- [x] Lower local packed full-word stores into two explicit
  preserving RTL slices before reload; snapshot the indirect
  address and avoid AC0 source/pointer collision. Reject malformed
  residual local late SETs instead of silently corrupting data.
- [x] 12 injected configurations, 24 variants each, 24 fresh
  candidate guest passes. Actual v199b final-output injection
  reproduces failure on both models. Synthetic, not natural.
- [x] All 700 prior natural assemblies identical; retain 1400
  verified guest results through their original artifact origins.
- [x] Rebuild 20 archives / 263 members, 72 G3 objects identical.
  Three changed MD definitions out of 568; six regenerated tables,
  three changed and three identical, unchanged generator binaries.
- [ ] Natural former late split/derived producer reachability,
  symbolic selector normalization control, exact price joining,
  remaining metadata, pair/volatile domains and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-split-v200.r7JJNpjJ/prefix-v200b.
Manifest: PDP6-GCC-PACKED-SPLIT-FINAL-20261206-V200B.json.
SHA256: 252e090339ae387c61de1eae13a7601404754a524688d0e5a4fb27f196c8f31f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-SPLIT-20261206-V200B.MD.
No RAM/speed claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 signed symbolic packed word addresses (2026-12-06 v201a)

- [x] Repair signed local RH18 addends in packed word normalization
  and common word address printing. Old symbol+0777777 relocation
  rejected; corrected symbol-1 links successfully.
- [x] 12 injected configurations, 48 variants each, 24 guest passes.
  One old negative control fails at checked relocation, as expected.
- [x] All 700 prior natural and 12 prior injected configurations
  recompile identically; retain 1424 verified guest results.
- [x] 20 archives / 263 members rebuilt identically; 72 G3 objects
  and six generated tables identical.
- [ ] Exact price joining, natural late split/derived reachability,
  remaining pair/volatile domains and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-symbol-v201.EWt3mEDi/prefix-v201a.
Manifest: PDP6-GCC-PACKED-SYMBOL-FINAL-20261206-V201A.json.
SHA256: d4d9aa8d3847900a6fda0c3ebbb6cbea9c942757c24a2f599db4484d9461e7fc.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-SYMBOL-20261206-V201A.MD.
No RAM/speed claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 dynamic packed scalar transactions (2026-12-06 v202a)

- [x] Repair redundant read before aligned dynamic full-word
  volatile stores in expr.c. Preserve crossing and narrow paths.
- [x] Address-specific modeled AAP request trace: 16 configurations,
  256 marked intervals, exact scalar/DI dynamic physical requests.
  Old control reproduces extra aligned read despite correct RAM values.
- [x] 716 natural configurations: 548 identical, 152 changed,
  16 new; 336 fresh guest passes, 1096 retained. All 24 earlier
  split/symbol injection configurations identical, 48 retained passes.
- [x] All 20 archives / 263 members rebuilt identically; 60 G3
  objects identical, 12 changed decoded/independently replayed,
  24 guest passes. Six generated tables unchanged.
- [x] Focused PDP-6/native71 O2 fixture TEXT 395 -> 398 words,
  DATA/BSS unchanged; AAP instructions 12764 -> 12760.
  Accept three extra TEXT words for correct volatile access.
- [ ] Remaining SCmode/pair and volatile access families, natural
  late split/derived reachability, exact cost joining and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-scalar-v202.KLHQL5us/prefix-v202a.
Manifest: PDP6-GCC-PACKED-SCALAR-FINAL-20261206-V202A.json.
SHA256: 804aaa1838997321530a790d43a262f7e1d36d1fd4a64d2ec0efaa09fdb9ace3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-SCALAR-TRANSACTIONS-20261206-V202A.MD.
No physical timing or general RAM/speed claim, production install,
commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 dynamic packed wide bitfields (2026-12-06 v203a)

- [x] Repair partial DImode packed field coordinates and arithmetic
  payload conversion in expr.c. Preserve adjacent bits; truncate
  assignment results without volatile reread.
- [x] Generated independent signed/unsigned 37/45/52/53/70/71-bit
  grid; 48 new fixture configurations plus 32 existing v60b cells.
  160 fresh guest passes; four old expected failures.
- [x] 16 modeled AAP request traces / 256 marked partial-wide
  intervals, exact physical requests; retain prior 256 intervals.
- [x] 716 historical assemblies and 24 injected configurations
  identical; retain 1432 + 48 verified guest results.
- [x] 20 archives / 263 members rebuilt identically; 72 G3
  objects identical to v202a; six generated tables unchanged.
- [x] Independent EDCORE-only Makefile delta reconciled by exact
  old hash and four actual driver/Makefile archive queries.
  No complete DAIMOS integration qualification.
- [ ] Remaining SCmode/pair and volatile access families, scalar
  metadata/frame and derived reachability, exact cost joining,
  G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-width-v203.iNo9d35x/prefix-v203a.
Manifest: PDP6-GCC-PACKED-WIDE-FINAL-20261206-V203A.json.
SHA256: c5af8a69228bc14e45ca91e004e659257f82fbb628ff37b251a143d4e1e8d478.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-WIDE-FIELDS-20261206-V203A.MD.
No fair RAM/speed comparison with incorrect baseline, physical
timing claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 embedded packed element addresses (2026-12-06 v204c)

- [x] Repair local dynamic ADDR_EXPR stride scaling for embedded
  packed record arrays; use declared record extent.
- [x] Admit existing SCmode mixed-stride and memory-home parameter
  access paths; use physical slices for fixed parameter components.
- [x] Ordinary 3/7/11-byte address regression plus two mechanically
  derived existing SCmode fixtures; 48 new configurations, 96 fresh
  guest passes and eight expected old failures.
- [x] All 796 historical and 24 injected assemblies identical;
  retain 1592 + 48 guest results and 512 prior pulse intervals.
- [x] 20 archives / 263 members rebuilt identically; 72 G3
  objects and six generated tables unchanged.
- [x] Independent EDCORE v1-to-v3 include dependency delta checked
  against prior exact hash and four actual archive selection queries.
- [ ] Remaining SCmode-specific volatile whole-pair store and
  transaction provenance; scalar metadata/frame and derived
  reachability, exact cost joining, G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-ctor-v204.pRbldIFR/prefix-v204c.
Manifest: PDP6-GCC-PACKED-ELEMENT-FINAL-20261206-V204C.json.
SHA256: 754bf005e362adedef5b57dad9c458f1674ab5a0249b0c13093b3518284662ca.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-ELEMENT-ADDRESS-20261206-V204C.MD.
No fair RAM/speed comparison with incorrect baseline, full DAIMOS
integration claim, production install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 packed store cost admission (2026-12-06 v205a)

- [x] Dynamic named SCmode whole-pair transaction grid: 16
  configurations, 32 fresh guest passes on v204c, 128 SCmode
  plus 128 scalar intervals, 16 negative traces rejected.
- [x] Reject unsplit crossing packed word stores in both cost hooks,
  matching movsi recognition. Synthetic 288 records per compiler:
  24 corrected admissions, 264 unchanged, recognition unchanged.
- [x] All 844 historical and 24 injected assemblies identical;
  retain 1688 + 48 guest results and 512 prior trace intervals.
  All 16 new SCmode assemblies identical, retain 32 results
  and 256 intervals on v205a.
- [x] 20 archives / 263 members rebuilt identically; 72 G3
  objects and six generated tables unchanged.
- [ ] Static/parameter SCmode transaction variants, scalar metadata
  and frame fallbacks, derived address provenance, exact cost
  joining and G2/G5-G7.

Candidate: HOME/tmp/gcc-packed-sc-v205.BqNSuPN2/prefix-v205a.
Manifest: PDP6-GCC-PACKED-PRICE-FINAL-20261206-V205A.json.
SHA256: e4ee02b5fa0f05d6724baede3aa1f08aeb04096ff447aa1a019aa69c81f623b3.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PACKED-PRICE-20261206-V205A.MD.
No natural producer or full timing claim, production install,
commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 SCmode root transactions and scalar provenance (2026-12-06 v206)

- [x] Static named and variable/fixed by-value parameter SCmode
  whole-pair transactions. 48 configurations, 96 fresh guest passes,
  384 SCmode and 384 scalar intervals. No compiler change.
- [x] Recheck 296 current scalar provenance compilations against
  exact assembly hashes; 1480 accepted calls, 16 sites, all scalar
  flag, integer VAR/PARM metadata and zero offset.
- [x] Both actual fallback trace sites confirmed by synthetic controls;
  no natural fallback observed in the bounded corpus.
- [x] 5832 VAR/PARM/RESULT metadata classification probes pass.
  Preserve general frame fallbacks; no natural closure implied.
- [ ] General fallback producer reachability outside this corpus,
  derived addresses, exact instruction price joining, G2/G5-G7.
- [ ] Future candidate must rebind the v205/v206 supplementary
  SCmode grids as well as the main 844-cell regression.

Compiler remains v205a. Evidence-only checkpoint v206.
Manifest: PDP6-GCC-SC-ROOT-SCALAR-FINAL-20261206-V206.json.
SHA256: aeb6e1c7828ed39c202843343145581d0d20e032c246c84d891fbc629cb1d71f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SC-ROOT-SCALAR-20261206-V206.MD.
No compiler or runtime change, production install, commit,
physical timing claim or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 derived address provenance and RH18 boundary (2026-12-06 v207)

- [x] Trace complete main 844-cell regression on v205a with
  identical assembly. 13232 final field calls, 672 nested,
  64 reconstructions; no natural derived address or early split.
  No AC0 store-source collision. Do not infer unreachability.
- [x] Positive controls replay prior v200b early-split injection
  and v185a derived emitter: 24 early splits, 42 reconstructions;
  both assemblies identical to qualified originals.
- [x] Natural signed RH18 half-range boundary regression:
  word offsets 131071/131072/131073, byte selectors, pointer
  initializers and preserving stores. 16 links, 32 guest passes.
  Negative displacement spelling is correct modulo local RH18.
- [ ] Join remaining emitted forms and prices; classify explicit
  conservative fallback and unobserved producers. G2/G5-G7.
- [ ] Future candidate must rebind new offset grid in addition
  to main and supplementary SCmode grids.

Compiler remains v205a. Evidence-only checkpoint v207.
Manifest: PDP6-GCC-DERIVED-PROVENANCE-FINAL-20261206-V207.json.
SHA256: 332dffdc0a19b36b5c21f3fd0ac8951724a38c0fbfda8c91fe2504e689a50003.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DERIVED-PROVENANCE-20261206-V207.MD.
No compiler/runtime change, physical timing claim, production
install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 emitted instruction price join (2026-12-06 v208)

- [x] Strict DAS provenance reassembly: 667 distinct assembly/object
  pairs plus startup; exact archive selection, DXR and map replay
  of all 924 configurations; all 263 runtime members mapped.
- [x] 2149 normalized encoded forms, 140 distinct numeric opcodes
  including HALT in linked/runtime union. Every nonterminal
  opcode has basic timing evidence; no context-other classification.
- [x] 440 fixed isolated sample classes and 45 direct AC-alias
  forms; all 16224 isolated alias timing/result probes match
  existing formula, three negative controls reject.
- [x] Independent EDCORE line editor/DSH size guard Makefile delta
  reconciled to exact prior hash; four archive selections pass.
- [ ] Join 1663 contextual encoded forms to bounded formula/policy
  evidence (886 family, 745 address, 32 unlinked relocation).
  Not a count of missing instructions or necessarily missing hook prices.
- [ ] Reconcile remaining source families beyond packed corpus,
  particularly native floating arithmetic, with current candidate;
  finish G2/G5, G6 and G7.

Compiler remains v205a. Evidence-only checkpoint v208.
Manifest: PDP6-GCC-EMITTED-PRICE-FINAL-20261206-V208.json.
SHA256: 7447dfc1b89e611e490649fb3d8236f2bc102e62782aa38b3d5262d36667eba0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-EMITTED-PRICE-20261206-V208.MD.
No compiler/runtime change, physical timing claim, production
install, commit or full cross-CPU sweep.
source_complete=false, deployment_ready=false.


#### G5 ordinary indexed word price join (2026-12-06 v209)

- [x] Bind all 745 v208 context-address forms to the existing
  bounded word/EA formula (649 decoded shapes, 44 opcodes, 39
  index-AC forms). 22790 isolated IT0/result checks pass; all
  three negative controls reject; two runs byte-identical.
- [x] Revalidate 62496 retained ordinary word intervals and
  26853 EA instruction intervals plus 26853 FT0 stages.
- [ ] Join 886 family-dependent and 32 unlinked relocation forms
  (918 remaining v208 contextual forms). Finalize conservative
  policies for address contexts beyond the bounded fixture.
- [ ] Reconcile native floating and other unobserved producers,
  close G2/G5, then G6/G7.

Unchanged v205a compiler; no compiler or model defect established.
Scope: fast AC/core operand aliases and one indirect hop through a
nonaliasing pointer in one 16K core bank; no arbitrary EA claim.
Manifest: PDP6-GCC-ADDRESS-PRICE-FINAL-20261206-V209.json.
SHA256: 1c140d42f0f55d3a9c86ba2dc123868c5e0bd3d80c12c919c1fc9b52b8d4163c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-ADDRESS-PRICE-20261206-V209.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 control instruction price join (2026-12-06 v210)

- [x] Bind 614 v208 control forms (613 decoded shapes, 56 opcodes)
  to word/EA and jump formulas. 83618 isolated IT0/result/PC
  checks exact, including all 96 JFCL flag probes. Revalidate
  74 historical branch samples; four negative controls reject.
  Two executions produce identical vectors, samples and report.
- [ ] Join 138 shift, 70 byte-pointer, 45 multiply/divide, 10 BLT,
  9 stack and 32 unlinked relocation forms (304 remaining).
- [ ] Reconcile native floating and other unobserved producers,
  out-of-fixture policies, close G2/G5, then G6/G7.

Unchanged v205a; no compiler or model defect established.
Bounded executive fast-AC/16K core fixture; no arbitrary timing,
interrupt or arithmetic-flag qualification. Independent manual
revision bound by old/new hash, executable inputs unchanged.
Manifest: PDP6-GCC-CONTROL-PRICE-FINAL-20261206-V210.json.
SHA256: 9168ad670e1b438ad72746838e1437bf089c193164c83a310774fee408baf03f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONTROL-PRICE-20261206-V210.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 shift instruction price join (2026-12-06 v211)

- [x] Bind 138 v208 shift forms to the existing v23/v24 count/EA
  formula. 73208 isolated IT0/result/flag/PC checks pass, 512
  signed counts, 16 flag seed classes, 50718 indexed and 6548 pair
  samples. Revalidate 24576 historical samples; three negative
  controls reject. Two reproducible executions.
- [x] Reconcile concurrent native DAS changes for the host-only
  GCC evidence: baseline hashes verified, preprocessing brace-only
  delta, stripped host binaries identical. Selected tools unchanged.
- [ ] Native DAS changes require separate requalification.
- [ ] Join 70 byte-pointer, 45 multiply/divide, 10 BLT, 9 stack,
  32 unlinked relocation forms (166 remaining).
- [ ] Reconcile native floating and other unobserved producers,
  out-of-fixture policies, close G2/G5, then G6/G7.

Unchanged v205a; no compiler or model defect established.
Bounded executive fast-AC/16K core fixture; no arbitrary timing,
interrupt or full native DAS qualification.
Manifest: PDP6-GCC-SHIFT-PRICE-FINAL-20261206-V211.json.
SHA256: 2375a14e8cc3ed14cdfb57a35972435ce9307ef2615cb71f876df31b6b6605bf.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SHIFT-PRICE-20261206-V211.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 byte instruction price join (2026-12-06 v212a)

- [x] Bind 70 v208 byte forms (5 IBP, 34 LDB, 31 DPB) to bounded
  byte/EA components. Initial v212 timing mismatches (26580)
  explained by fixed inner-index carry; v212a extends the evidence
  formula without modifying existing GCC tables. 145758 isolated
  IT0/result/PC checks pass; 266400 historical samples and 400
  components revalidated, three negative controls reject, two
  byte-identical runs.
- [ ] General byte contexts beyond the fixed inner unit-index/core
  indirect and IBP even-Y fixture need explicit policy.
- [ ] Join 45 multiply/divide, 10 BLT, 9 stack and 32 unlinked
  relocation forms (96 remaining).
- [ ] Reconcile native floating and other unobserved producers,
  native DAS requalification and out-of-fixture policies, close
  G2/G5, then G6/G7.

Unchanged v205a. No compiler semantic or general cost-hook defect
established. The old fixed-address model remains valid in its scope.
Manifest: PDP6-GCC-BYTE-PRICE-FINAL-20261206-V212A.json.
SHA256: dd47d9f55514dcfd0f92d21ef1b6b3e557d018ec57ecce5fc559a92633005a9d.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BYTE-PRICE-20261206-V212A.MD.
No new full guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 multiply/divide price join (2026-12-06 v213)

- [x] Bind 45 emitted mul/div forms to bounded Booth/divider and EA
  formulas. 28030 isolated IT0/result/PC checks pass; 16344 old
  mul/div and 5376 additional wide division samples replay exactly.
  Three negative controls reject; two byte-identical runs.
- [x] Reconcile native loader-only DAS Makefile addition by exact
  reconstruction of prior hash. Host tools unchanged.
- [ ] Exceptional arithmetic, minimum negative input, overflow and
  flags require explicit policy beyond new success fixture.
- [ ] Join 10 BLT, 9 stack and 32 unlinked relocation forms (51).
- [ ] Reconcile native floating and other unobserved producers,
  native DAS requalification and out-of-fixture policies, close
  G2/G5, then G6/G7.

Unchanged v205a. No compiler or timing-model defect established.
Manifest: PDP6-GCC-MULDIV-PRICE-FINAL-20261206-V213.json.
SHA256: 0f6540f26f39e4811fa0d1b7bd07a933087dad120639a9cf82dbb075b4afcda7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MULDIV-PRICE-20261206-V213.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 BLT price join (2026-12-06 v214)

- [x] Bind all ten emitted BLT AC/X forms to the existing full-width
  EA and transfer schedule. 22408 isolated IT0/result/PC probes,
  649189 word transfers, 6788 overlap and 6674 fast/core crossing
  cases. 5442 transfer and 16128 callee-save historical rows exact.
  Three negative controls reject; two byte-identical runs.
- [ ] BLT interrupt/restart, wrap, code/control-AC overlap and lengths
  outside the selected grid require explicit policy. Final control
  AC remains architecturally unspecified.
- [ ] Join 9 stack and 32 unlinked relocation forms (41).
- [ ] Reconcile native floating and other unobserved producers,
  native DAS requalification and out-of-fixture policies, close
  G2/G5, then G6/G7.

Unchanged v205a. No compiler or timing-model defect established.
Manifest: PDP6-GCC-BLT-PRICE-FINAL-20261206-V214.json.
SHA256: 34f660166cff71013b7e74912eb20f94c3ac3831a4c97e7476bd00ac7336c4f9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-BLT-PRICE-20261206-V214.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 stack price join (2026-12-06 v215)

- [x] Bind all nine emitted stack forms to existing transfer and EA
  formulas. 21180 isolated IT0/result/PC/flag probes exact, including
  1765 PDL overflow cases; 5442 historical rows revalidated. Three
  negative controls reject; two byte-identical final runs.
- [x] Preserve exact retained DAS source binding via hash-matching
  old copies; record new native stage-partition hashes separately.
- [ ] Requalify current DAS source and rebuilt host tool before
  current-source closure; native DAS qualification remains open.
- [ ] Join 32 unlinked relocation forms. All 886 v208 context-family
  forms now have bounded formula membership.
- [ ] Stack RH wrap, interrupt delivery, SP aliases and other
  out-of-fixture paths require explicit policy. Reconcile native
  floating and other unobserved producers; close G2/G5, then G6/G7.

Retained v205a. No compiler or timing-model defect established.
Manifest: PDP6-GCC-STACK-PRICE-FINAL-20261206-V215.json.
SHA256: f86291e8e40cf8bcb0ed1b6e937e3f725c6d04964eae01307e66fdd0fdb8f031.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STACK-PRICE-20261206-V215.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 relocation price join (2026-12-06 v216)

- [x] Bind 32 unlinked ordinary forms to conditional direct word
  prices. All 611 RH18 sites in 93 member instances independently
  resolve in retained G4 links; 5004 relocated instruction instances
  exact. 51570 isolated probes pass, three negative timing controls
  reject, two byte-identical runs.
- [x] Complete bounded timing classification of the v208 contextual
  inventory (1663/1663), retaining exact original candidate sources
  and toolchain identities. No unconditional pre-link price.
- [ ] Consolidate per-form v208-v216 acceptance evidence and explicit
  out-of-fixture policies; no G5/source closure inferred.
- [ ] Requalify current DAS sources and rebuilt host tool; native DAS
  acceptance separate. Reconcile native floating and other unobserved
  producers; close G2/G5, then G6/G7.

Retained v205a. No compiler, linker or timing-model defect established.
Manifest: PDP6-GCC-RELOCATION-PRICE-FINAL-20261206-V216.json.
SHA256: 3907ea40a66c1c42bfe4665c12eb6c83bedada84104176c97ec3df06f9ba5b26.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RELOCATION-PRICE-20261206-V216.MD.
No new guest sweep, production installation or commit.
source_complete=false, deployment_ready=false.


#### G5 consolidated emitted price ledger (2026-12-06 v217)

- [x] Consolidate all 2149 v208 forms with per-form evidence and
  explicit bounded-domain/outside-domain policy identifiers. Bind
  464786 isolated rows, eight exact regenerated vector hashes,
  nine final, 19 detail and 14 historical manifests. Five negative
  controls reject; two final reports identical.
- [ ] Requalify current DAS host sources and rebuilt binary; native
  DAS acceptance separate. Retained v205a source/tool identities
  remain unchanged.
- [ ] Bind current native floating and remaining unobserved source
  producers; resolve supported out-of-fixture policy applicability.
- [ ] Close G2/G5, compute finite G6 acceptance, G7 private build.

No new emulator runs, compiler/cost table changes, install or commit.
Manifest: PDP6-GCC-PRICE-LEDGER-FINAL-20261206-V217.json.
SHA256: 19e5226a89049b7c55db308b6d307841fc62d7931303a3e06f7c29eee8516a33.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PRICE-LEDGER-20261206-V217.MD.
source_complete=false, deployment_ready=false.


#### G5 current host DAS requalification (2026-12-06 v218)

- [x] Rebuild retained/current DAS host binaries, reproduce current
  build, review preprocessed host delta. DAS2 unchanged. Reassemble
  669 compiler/startup, 263 runtime and 201 G3 relocation objects;
  all 932 instruction traces exact. Actual v205a driver 72 old/new
  object pairs and four CPU/ABI selections exact; fast suite 16/16.
- [x] Correct stale native WORD36 mock section context, preserve
  all assertions; old and new sources pass the mock.
- [ ] Native DAS overlay acceptance remains separate.
- [ ] Bind native floating and other unobserved source producers;
  resolve supported out-of-fixture policy applicability; close G2/G5,
  compute G6 acceptance, G7 private build.

Private prefix HOME/tmp/gcc-das-host-v218.qWzTNH9h/prefix-v218.
No compiler change, new guest sweep, installation or commit.
Manifest: PDP6-GCC-DAS-HOST-REQUALIFICATION-FINAL-20261206-V218.json.
SHA256: 4d8a988375a526e2f993c89d0ea97f6d9504196c14a8d86be3091d8069021193.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DAS-HOST-REQUALIFICATION-20261206-V218.MD.
source_complete=false, deployment_ready=false.


#### G5 floating evidence rebind (2026-12-06 v219)

- [x] Rebind F77 156 assembly TUs and 78 retained paired images;
  historical emulator identities preserved. 48 fresh F115 cells,
  96 AAP/SIMH successes, 126 exact paired image/map replays and
  426 root objects. 16 v116 traces/384 synthetic checks match F120.
- [x] Inventory 678 supplemental shapes: 575 prior matches, 83 new
  nonfloating, 18 rounded FP candidates, 2 FADRI 0 sequence forms.
  Union 2252; exact new price join pending, not full source closure.
- [ ] Investigate RAM regression first: 36 TEXT increases (max 33),
  44 observed stack increases (max 12), 44 modeled tick increases
  (max 7258701). O0 mixed-op frame increment 12->22 already at
  v196a, unchanged v205a. Identify introducing change and minimize
  safe temporary use without reverting correctness fixes.
- [ ] Join 18 rounded FP, 2 FADRI and 83 other forms, cover remaining
  supported source paths and policies; close G2/G5, then G6/G7.
  Native DAS overlay remains separate.

Unchanged v205a/v218. Two identical audit reports; no full guest
sweep, production installation or commit.
Manifest: PDP6-GCC-FLOATING-REBIND-FINAL-20261206-V219.json.
SHA256: cbdd822048b01169bc8461d83a6e6db0158ff73f50e7b0a3a579024d073c67cd.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FLOATING-REBIND-20261206-V219.MD.
source_complete=false, deployment_ready=false.


#### G5 split-pair frame repair (2026-12-06 v220b)

- [x] Isolate v140 split MEM/MEM pair pseudo spills with 46 distinct
  retained compilers. Independent SI pseudos retain both source reads
  before destination stores, reduce O0 frame 22->12 words. All 48 F115
  observed stack occupancies equal F119; 36 TEXT/44 tick improvements
  vs v205a, no F115 regression vs v205a. Both private builds pass 392
  focused guests each.
- [x] Recompile 924 natural cases: 844 identical, 80 changed; all
  160 changed guest checks and exact object/image/map replays pass.
  80 supplementary assemblies and 156 F77 assemblies identical;
  16 hook traces/384 controls match F120.
- [ ] Rebuild 20 archives and rebind G3, synthetic and transaction
  observer evidence; regenerate current emitted form ledger. Retained
  v218 DAS host tools unchanged, concurrent V4 source changes open.
- [ ] Review four O2 +1-word packed-double cases and eight remaining
  O0 F115 +13-word cases vs F119. Preserve v140 correctness. Inspect
  raw CONST_DOUBLE dump nondeterminism if semantically relevant.
- [ ] Join native FP and remaining ordinary/source forms, policies;
  close G2/G5-G7. Native DAS separate.

Private prefix HOME/tmp/gcc-frame-v220.5RpypukQ/prefix-v220b.
No full guest sweep, production installation or commit.
Manifest: PDP6-GCC-FRAME-REPAIR-FINAL-20261206-V220B.json.
SHA256: 5414af24bea719ff3eefc38e3ab2057c882f81e3bb990ed5fc79e8a422a6d192.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FRAME-REPAIR-20261206-V220B.MD.
source_complete=false, deployment_ready=false.


#### G5 current runtime and host DAS rebind (2026-12-06 v221)

- [x] Rebuild 20 archives / 263 members; all exact. 220 libgcc
  objects and 72 G3 driver objects exact, six tables unchanged.
- [x] V4 host DAS and DAS2 independently rebuilt; concurrent native
  descriptor delta has identical host preprocessing and binaries.
  Fast suite 16/16. Runtime 263 exact traces, 201 G3 fixture objects,
  669 natural objects, 924 natural and 126 floating image/map replays
  exact. All 14 eligible hook objects unchanged. No new guest runs.
- [x] Current normalized inventory 2253 shapes, 2141 retained bounded
  policy entries, 100 pending v219 and 12 new. Two final reports exact.
- [ ] Rebind synthetic injections, current producer and transaction
  observers. Join 112 pending shapes (20 FP, 92 integer). Review
  residual size increases and supported source/policy coverage.
- [ ] Close G2/G5, G6 computed acceptance, G7 private build.
  Native DAS separate. No production installation.

Private prefix HOME/tmp/gcc-runtime-v221.7VFGSCf8/prefix-v221.
Manifest: PDP6-GCC-RUNTIME-REBIND-FINAL-20261206-V221.json.
SHA256: 12354b44f05eb2544970f2e45576d3e5edfbd36d0e983f6b1ef36b317eb1ea5a.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-REBIND-20261206-V221.MD.
source_complete=false, deployment_ready=false.


#### G5 static ownership follow-up (v221a)

- [x] Repair 44 missing manual roots, six delegated/helper owners and
  12 companion owners. 1003 scripts / 851 special entries / 2706
  matrix sources; both ownership and inventory audits have zero issues.
  No new guest evidence. Manifest: PDP6-GCC-TEST-OWNERSHIP-20261206-V221A.json.


#### G5 injection and transaction rebind (2026-12-06 v222)

- [x] Re-run 24 synthetic configurations / 864 injection witnesses;
  all original assembly, objects, links and 48 guest results exact.
- [x] Rebind 96 transaction configurations / 1536 intervals. Eight
  changed O0 cells freshly observed, 88 exact retained; all contracts
  and negative controls pass. Two independent verifications identical.
- [ ] Rebind natural producer provenance and trace controls; complete
  112 remaining price joins. Current V5 DAS host requalification open;
  retained v221 source and tools used. G2/G5-G7 remain open.

Manifest: PDP6-GCC-OBSERVER-REBIND-FINAL-20261206-V222.json.
SHA256: 8053097de5d7373b3a8597aafc87474eda6ff3e27370aef52c971c69cdc19beb.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-OBSERVER-REBIND-20261206-V222.MD.
source_complete=false, deployment_ready=false.


#### G5 current producer provenance and V5 host equivalence (v223)

- [x] Rebind 844 main derived traces and 296 scalar subgrid traces
  to v220b exact assemblies. 13232 final bitfield calls, 64 actual
  reconstructions, 1480 scalar flag acceptances; no AC0 conflict or
  early split in this natural domain. 14 changed register assignments
  already qualified by v220b. Independent reparse exact.
- [x] Repeat 24 early split, 42 derived and two fallback positive
  controls; all 5832 declaration probes pass.
- [x] V5 host preprocessing and all six rebuilt host binaries exact
  to V4, 16/16 fast suite. Host sources rebound; DSH Makefile freeze
  remains. Native acceptance separate. No new guest runs.
- [ ] Join 112 remaining forms (20 FP, 92 integer). Close supported
  producer/policy inventory, including unobserved paths, then G2/G5,
  G6/G7. Residual size regressions remain. No production install.

Manifest: PDP6-GCC-PROVENANCE-REBIND-FINAL-20261206-V223.json.
SHA256: edcfc6590685bfd496723532eff88b08d8249504260ae8ae695337cb62096c40.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PROVENANCE-REBIND-20261206-V223.MD.
source_complete=false, deployment_ready=false.


#### G5 current integer form joins (v224)

- [x] All 92 integer forms (90 decoded shapes) have bounded policies;
  14324 new exact intervals, 266400 historical byte samples rechecked,
  13 negative controls. Two independent runs identical. Conditional
  unlinked DPB pointer class only. Current ledger 2233/2253 joined.
- [ ] Join 20 FP forms; finish supported source producers and policy
  closure. Current V6 host source rebind pending; exact qualified V5
  snapshots retained. DSH Makefile still frozen. Residual size review,
  G2/G5, G6/G7 open. No production install.

Manifest: PDP6-GCC-INTEGER-JOIN-FINAL-20261206-V224.json.
SHA256: 7ac593233d2c3e086bb4a3c5dda1a6d8470865517a3a2620a86ca966876b1df7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INTEGER-JOIN-20261206-V224.MD.
source_complete=false, deployment_ready=false.


#### G5 Type 166 narrow unsigned FP conversion repair (v225)

- [x] Opcode 0145 is FADRL on PDP-6, not FADRI. Old conversion
  reads AC0 and writes AC+1. Reproduce 5->6 and old compiled
  negative results on both models. Correct four narrow SF/DF
  machine patterns (base/PDP6); later profiles unchanged.
- [x] 19068 full-sequence AAP checks twice exact; six old controls,
  32 positive guest runs/10112 conversions, eight old negative
  runs, eight unchanged later-CPU controls; 384 hook checks pass.
- [ ] Rebuild archives, G3, natural/synthetic/observer/producer
  rebinds; regenerate actual v225 form ledger. Old FADRI immediate
  classification invalid. Join normalized FP and remaining source
  policies. V5 host retained, newer DAS source rebind pending.
- [ ] G2/G5, G6/G7, residual size review. No production install.

Manifest: PDP6-GCC-NARROW-FLOAT-FINAL-20261206-V225.json.
SHA256: 6d3029ec66aa5083306bb3f7676c6f1eb6bdd51ca576eda2d773df54c9ac2e72.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-NARROW-FLOAT-REPAIR-20261206-V225.MD.
source_complete=false, deployment_ready=false.


#### G5 current runtime and form rebind (v226)

- [x] Rebuild 20 archives/263 members, 72 G3 objects, all identical.
- [x] Recompile 924 natural and 126 floating cells; all assemblies
  identical, retain 2100 exact guest results. No new guest runs.
- [x] Reassemble/trace 14 hook objects, confirm all 56 corrected FADR
  sequence occurrences. Remove two 145 forms, add three conversion-only
  FADR forms; 2236/2254 bounded policies, 18 ordinary FP joins remain.
- [ ] Synthetic/transaction/producer rebinds, 18 FP joins, finite
  source/policy closure. Retained V5 host source; newer DAS/DSH
  reconciliation pending. G2/G5-G7, residual size review.

Manifest: PDP6-GCC-RUNTIME-REBIND-FINAL-20261206-V226.json.
SHA256: 651eee63167c01659740ec5328489636f93009b8fa61e3aa3af88277f184f032.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-RUNTIME-REBIND-20261206-V226.MD.
source_complete=false, deployment_ready=false.


#### G5 current normalized floating joins (v227)

- [x] All 18 ordinary rounded FP forms joined to existing models;
  74494 new exact intervals and 140832 historical intervals, 96
  components revalidated. Five negative controls, two identical runs.
- [x] Current 2254/2254 bounded policies; distinguish shared FADR
  ordinary and narrow-conversion contexts. No exact universal price.
- [ ] Rebind synthetic controls, observer transactions and producer
  provenance to v225. Finish finite source/policy coverage, residual
  size review, G2/G5-G7 and current host source reconciliation.

Manifest: PDP6-GCC-FLOATING-JOIN-FINAL-20261206-V227.json.
SHA256: 5a345c697a1e63c2a11addd21d6e7ddf3476f6dfec6c65808725e74da7941ce7.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FLOATING-JOIN-20261206-V227.MD.
source_complete=false, deployment_ready=false.


#### G5 current synthetic and transaction rebind (v228)

- [x] Re-run 24 synthetic injection cells / 864 witnesses on v225;
  exact objects, links and 48 retained guest results.
- [x] Reparse 96 observer cells / 1536 intervals against exact
  v226 image/map identities. All negative controls pass; two
  verification reports identical. No new guest runs.
- [ ] Rebind natural derived/scalar producer traces and positive
  metadata controls. Complete finite supported producer and policy
  coverage, residual size review, G2/G5-G7; host source reconciliation.

Manifest: PDP6-GCC-OBSERVER-REBIND-FINAL-20261206-V228.json.
SHA256: 53235d24ed294341944ede26d172284ca461ecb5ea57bc84f613891103edea91.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-OBSERVER-REBIND-20261206-V228.MD.
source_complete=false, deployment_ready=false.


#### G5 current extended producer provenance and V8 host equivalence (v229)

- [x] Rebind 844 main derived and 296 scalar observer cells to v225;
  per-cell semantic counts exact to v223, assemblies exact to v226.
- [x] Trace all 80 supplementary SCmode/RH18 cells with both
  observers. Total 924 derived / 376 scalar cells; 13540 bitfield
  calls, 64 reconstructions, 1492 scalar flag acceptances. No natural
  AC0 conflict or early split; exact independent trace reparses.
- [x] Repeat 24 early split, 42 derived, two fallback and 5832
  metadata positive controls. V8 host preprocessing and six rebuilt
  binaries exact to V5, fast suite 16/16; native acceptance separate.
- [ ] Close finite supported producer/policy inventory including
  unobserved paths, residual size review, G2/G5, G6/G7. DSH Makefile
  freeze remains. No production install.

Manifest: PDP6-GCC-PROVENANCE-REBIND-FINAL-20261206-V229.json.
SHA256: 6f3398a0644339a5b78038f4af1dd782456750799607e7b3621009129b0b5655.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-PROVENANCE-REBIND-20261206-V229.MD.
source_complete=false, deployment_ready=false.


#### G2 current source inventory (v230)

- [x] Regenerate 568 definitions/563 rows and 64 profiles. Seven
  changed definitions from v196a tied to v200b/v225 repairs.
- [x] Account for 577 alternatives and 104 lowering roots; 178
  spellings encode exactly; 62 additional static opcodes in 94
  alternatives all have historical samples. Four v225 conversions
  context-qualified; no claim of general operand-form acceptance.
- [ ] Join actual static operand/result/address classes, 121
  remaining dynamic roots and 104 lowering roots to current
  transitive helper and producer evidence. Reuse earlier reviewed
  families, resolve unsupported and unobserved paths explicitly.
- [ ] G2/G5 closure, residual size review, G6/G7. V9 host source
  reconciliation and DSH freeze pending; no production install.

Manifest: PDP6-GCC-SOURCE-INVENTORY-FINAL-20261206-V230.json.
SHA256: f2c04e01ffe3abfa7782fcce1651396c671bcbbf7e2d78460692a57de33a2de9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SOURCE-INVENTORY-20261206-V230.MD.
source_complete=false, deployment_ready=false.


#### G2 static ordinary-word context extension (v231)

- [x] 50 additional ordinary opcodes, 295245 exact isolated
  intervals, all fast ACs, selected operand/EA/alias contexts;
  five negative controls and two identical full runs.
- [x] 72/94 static gap alternatives sampled for all additional
  opcodes. Preserve 2254 observed-form count separately.
- [ ] 12 special opcodes in 22 static alternatives; complete
  constraint/sequence joins, 121 dynamic and 104 lowering roots.
- [ ] G2/G5 closure, residual size review, G6/G7; current host
  source and DSH freeze reconciliation. No production install.

Manifest: PDP6-GCC-STATIC-WORD-FINAL-20261206-V231.json.
SHA256: e34f2766f19d79f05b6d4347ac04c19d0457b9b193c7ef97133fbf22e9dfcbdd.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-WORD-20261206-V231.MD.
source_complete=false, deployment_ready=false.


#### G2 static special context extension (v232)

- [x] 12 additional special opcodes, 496691 intervals; ROTC/FSC,
  rounded FP M/B, successful IMULB/DIVM. Two exact measurement
  sets, twelve negative controls. All 62 additional static opcode
  contexts / 94 gap paths sampled (791936 intervals v231+v232).
- [ ] Full 382 static alternative constraint/sequence joins, 121
  dynamic and 104 lowering roots; no inference of full reachability.
- [ ] G2/G5 closure, residual size review, G6/G7; current host
  source and DSH freeze reconciliation. No production install.

Manifest: PDP6-GCC-STATIC-SPECIAL-FINAL-20261206-V232.json.
SHA256: fdaeba86c17402d6622b1e0aa39731937349efbd0c9fc0925fa7a1484f516279.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-SPECIAL-20261206-V232.MD.
source_complete=false, deployment_ready=false.


#### G2 static sequence and length audit (v233)

- [x] Inventory 382 static alternatives and repair seven missing length
  attributes; 350 observed length errors corrected. All 381 non-split
  templates now have exact lengths. 94 natural alternatives, 209778
  complete static sequence matches, three negative controls.
- [x] Private v233 build; 64 unchanged profiles, 924 ordinary and
  300 floating translation units (126 configurations) byte-identical.
- [ ] Rebind v233 archives, hooks, synthetic and transaction/producer
  observers and form ledger. Join 283 unwitnessed static templates,
  121 dynamic and 104 lowering roots; G2/G5, G6/G7 remain open.

Manifest: PDP6-GCC-STATIC-LENGTH-FINAL-20261206-V233.json.
SHA256: 598ee9d5c111d8e3e1282a366cf774f272d6b43a6c84198adde0303d60bd6d61.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-LENGTH-20261206-V233.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 current compiler rebind (v234)

- [x] v233: rebuild 20 archives / 263 members; 72 G3 objects,
  669 natural roots and 426 FP roots exact. Replayed 924 natural and
  126 FP images/maps; 2254 observed bounded forms, no pending join.
- [x] 24 injections / 864 witnesses, 96 transaction observations /
  1536 marked intervals; 924 producer cells / 376 scalar cells;
  16 hook traces / 384 hook checks; 5832 declaration probes exact.
- [x] Rebind current MD inventory and all dynamic/lowering bodies.
- [ ] Join 283 unwitnessed static templates and full operand/sequence
  contexts, 121 dynamic and 104 lowering roots; G2/G5, G6/G7 open.
  Live DAS/DSH freeze reconciliation; no production installation.

Manifest: PDP6-GCC-REBIND-FINAL-20261206-V234.json.
SHA256: d49a27bc4ff9fea98882da1fcfce9f99926ffd7fea8939c072375b8c1095d335.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBIND-20261206-V234.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 static count template context extension (v235)

- [x] Actual current compiler printer: 51 count alternatives, 3818
  cases / four profiles, 12800 added indirect cases; 16618 exact
  result/flag/PC/timing intervals, repeat machine samples and objects.
  42 formerly unwitnessed templates now have synthetic output contexts.
- [ ] 241 static templates still lack natural or synthetic printer
  witnesses. Complete semantic/RTL and operand/sequence reconciliation
  (283 prior review obligations), 121 dynamic and 104 lowering roots.
- [ ] KCC shared binary drift detected; separate probe prefix without
  KCC; no new KCC qualification. Current DAS/DSH source reconciliation,
  G2/G5, G6/G7, residual size review. No production installation.

Manifest: PDP6-GCC-COUNT-CONTEXT-FINAL-20261206-V235.json.
SHA256: 0c07ce56300de8b7269a7868cd58764631b409dcadff232b1514da2953ccf458.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COUNT-CONTEXT-20261206-V235.MD.
source_complete=false, deployment_ready=false.


#### G2 AC0 indexed-immediate and sign-store repair (v236)

- [x] Repair five reproduced AC0 index failures (XORI/MOVNI/TLC),
  plus same tablejump constraint and inconsistent sstorehi predicate.
  32 positive / 40 old-negative guest runs; 7680 positive checks,
  four later-CPU compile controls. Eight synthetic recognizer cells,
  12 HRREM words / 504 intervals exact. 924 prior natural outputs
  byte-identical; 64 profiles and 563 generated rows unchanged.
- [ ] Rebind new cc1 v236 runtime, floating hooks, injection,
  transaction, producer, form and source context inventories.
- [ ] Resume Boolean/halfword context matrix; initial failed broad
  probe not accepted. Prior 42 count witnesses need current rebind;
  241 still unwitnessed, 121 dynamic and 104 lowering roots open.
  Live KCC/DAS/DSH reconciliation; G2/G5, G6/G7 open.

Manifest: PDP6-GCC-INDEX-REPAIR-FINAL-20261206-V236.json.
SHA256: a93cc3f094656c5f7a46799eba19b54cc8712b00e2721dc023e2fef0f0315f6b.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INDEX-REPAIR-20261206-V236.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 current compiler rebind (v237)

- [x] v236: 20 runtime archives / 263 members and 72 G3 objects
  exact. Current KCC string recipe exact (not full KCC qualification).
  924 natural / 126 floating image and form replays, 300 FP TUs,
  16 hooks / 384 checks, 24 injections / 864 witnesses,
  96 transaction configurations / 1536 intervals, 924 producer cells
  and 5832 declaration probes exact.
- [x] 2254 historical bounded forms plus eight actual linked AC0
  regression forms / 544 exact intervals, 2262 total. Rebind 51
  count templates / 3818 printer cases / 16618 exact intervals.
- [x] Current 382 static IDs and operand definitions rebound;
  235 still lack an output witness (six v236 witnesses added).
- [ ] Resume Boolean/halfword context matrix; finish all 283 prior
  semantic/RTL/operand/sequence context review obligations,
  121 dynamic and 104 lowering roots. Reconcile live KCC/DAS/DSH,
  residual size review, G6/G7. No production installation.

Manifest: PDP6-GCC-REBIND-FINAL-20261206-V237.json.
SHA256: 489f6e4e70d4c24535e4a19dd31c528088d3c948b1241e0284dee7742c75bd82.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBIND-20261206-V237.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 Boolean and halfword template contexts (v238)

- [x] 128 single-word logical/halfword templates, 16272 actual GCC
  printer words / 216 literal relocations, 130176 exact result/PC/timing
  intervals, repeat machine samples and DOBJ objects identical.
  83 additional bounded synthetic output witnesses.
- [ ] 152 static alternatives still lack an output witness; complete
  all 283 prior semantic/RTL/operand/sequence context reviews, 121
  dynamic and 104 lowering roots. Live tool reconciliation and G6/G7.

Manifest: PDP6-GCC-LOGIC-CONTEXT-FINAL-20261206-V238.json.
SHA256: 92fac019369760519daee91c40ec48555597f35bedb057a92ee47f2bb2077869.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-LOGIC-CONTEXT-20261206-V238.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 ordinary movement and arithmetic contexts (v239)

- [x] 45 single-word MOVE/ADD/SUB templates; 5208 actual printer
  words / 72 literal relocations, 41664 exact result/PC/timing intervals;
  repeat samples and objects identical. 34 additional bounded witnesses.
- [ ] 118 static alternatives still lack an output witness; special
  movement operands, EXCH, multiply/divide, other opcodes and multiword
  sequences remain. Complete 283 prior semantic/RTL/operand/sequence
  context reviews, 121 dynamic and 104 lowering roots, live tools and G6/G7.

Manifest: PDP6-GCC-MOVE-ARITH-FINAL-20261206-V239.json.
SHA256: 9f43f64033537f8bc804bfa71e014d7f9df1f6384960eea52d9584b7b5f6c6c6.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MOVE-ARITH-20261206-V239.MD.
source_complete=false, deployment_ready=false.


#### G2 DIV single-word literal repair (v240)

- [x] Repair *DIV/alt2: SI divisor uses %2, not %D2. Direct actual
  emitter witness, 4 positive / 24 old-negative guest runs,
  504 positive checks and 252 exact repeated timing intervals.
  924 prior natural outputs exact; 64 profiles / 563 generated rows
  unchanged. Only insn-output.c changes.
- [ ] Rebind current v240 runtime, FP/hooks, synthetic, producer,
  observer, form and static-context evidence. One new synthetic DIV
  witness pending inventory join. Special movement/EXCH and remaining
  multiplication/division and other static contexts remain.
- [ ] Full RTL/semantic/sequence joins, 121 dynamic and 104 lowering
  roots, live KCC/DAS/DSH, residual size review, G6/G7.

Manifest: PDP6-GCC-DIV-LITERAL-FINAL-20261206-V240.json.
SHA256: dec8fb1393607b98e5412d02bdbc58766ba18177709de282c4c8b685738944fe.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-DIV-LITERAL-20261206-V240.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 differential compiler rebind (v241)

- [x] v240 runtime/FP/images/hooks/injections/transactions exact.
  397 host objects, only output table object changes; exact loaded
  ELF delta and four negative controls. 563 actual table rows / 475
  strings, 924 annotated output pairs / 723913 annotations exact.
- [x] Fresh 136 main and 80 supplementary producer cells; 708 main
  traces retained by exact delta. 2157 fresh printer cases; retain
  188458 prior isolated intervals (not fresh). 2262 observed forms.
  One new synthetic DIV witness integrated: 260/377, 117 unwitnessed.
- [ ] Resume special movement, EXCH and multiplication/division;
  all 283 semantic/RTL/operand/sequence reviews, 121 dynamic and
  104 lowering roots; live tools, residual size review, G6/G7.

Manifest: PDP6-GCC-REBIND-FINAL-20261206-V241.json.
SHA256: 4bc75a90fe0f6c27c366b54a9b50a542c7cbac9306bae23d4b5dc0df45010a89.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBIND-20261206-V241.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 special movement and integer arithmetic (v242)

- [x] 15 additional static alternatives: MOVS, EXCH, two-half
  literals, indexed IMULI, IMULB, MUL/MULI, DIV/DIVI/DIVM.
  1726 actual printer words / 90 literal relocations, 27112 exact
  result/PC/timing intervals; full repeated outputs identical.
- [ ] 102 static alternatives lack an output witness; scalar QI/HI
  metadata, test masks, floating, control/stack, multiword sequences.
  All 283 prior semantic/RTL/operand/sequence reviews, 121 dynamic
  and 104 lowering roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-SPECIAL-CONTEXT-FINAL-20261206-V242.json.
SHA256: 15c82b58ab6b8998e494f20169c837dcf80682837f41fa21892de1ee929844cb.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SPECIAL-CONTEXT-20261206-V242.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 scalar QI and test-mask contexts (v243)

- [x] Eight additional static alternatives; 1676 actual printer
  words, 756 positive and 1512 negative metadata checks, 26816 exact
  result/PC/timing intervals. Repeat samples and DOBJ objects exact.
- [ ] 94 static alternatives lack an output witness; floating,
  control/stack and multiword sequences. All 283 prior semantic/RTL/
  operand/sequence reviews remain. Specifically prove or repair
  scalar SI sign_extract upper-bit observability and UNSPEC widths.
  121 dynamic and 104 lowering roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-SCALAR-MASK-FINAL-20261206-V243.json.
SHA256: c88fad139446212d1b9ebcea4ce90ae49a3c0db831945c8933334459a671c1c0.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-SCALAR-MASK-20261206-V243.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 rounded floating arithmetic contexts (v244)

- [x] 18 additional SF arithmetic alternatives, 12 opcodes, 2640
  actual printer cases / 96 literal relocations, 61632 exact
  result/PC/timing intervals. Two full runs, predictor and repeat
  samples/objects identical.
- [ ] 76 static alternatives lack an output witness; control/stack,
  floating comparisons/conversions and multiword sequences. All 283
  semantic/RTL/operand/sequence reviews, 121 dynamic and 104 lowering
  roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-FP-CONTEXT-FINAL-20261206-V244.json.
SHA256: a432e370bc13a66452382569008aeb4add24a5f46327cf6d8021465302758d33.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-FP-CONTEXT-20261206-V244.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 control flow and stack contexts (v245)

- [x] 11 additional control/stack alternatives, 488 actual printer
  cases / 96 label and 36 literal relocations, 7808 exact result/PC/
  timing intervals. Two full strengthened runs identical.
- [ ] 65 static alternatives lack an output witness; multiword
  sequences, including floating comparisons/conversions. All 283
  semantic/RTL/operand/sequence reviews, 121 dynamic and 104 lowering
  roots, live tools and G6/G7 remain.

Manifest: PDP6-GCC-CONTROL-STACK-FINAL-20261206-V245.json.
SHA256: 4bf37e3737768bcab05bbe06eb472452657b816972ad5121c19e2b4f8cd4693f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CONTROL-STACK-20261206-V245.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 comparison and widening sequences (v246)

- [x] 13 additional templates, 1020 actual sequences / 3024 words /
  60 local branch relocations. 80 positive / 4 negative guest runs,
  9180 positive sequence checks; 42 image/map and log replays exact.
- [ ] 52 unwitnessed alternatives; min/max, conditional assignments,
  pair arithmetic, shifts and byte adjustment. 283 semantic reviews,
  121 dynamic and 104 lowering roots; timing joins and G6/G7 open.

Manifest: PDP6-GCC-COMPARE-SEQUENCE-FINAL-20261206-V246.json.
SHA256: af794737bb7a575f3c52137e0d86a9098f4d5ec5016f188e51f76ffe6edcac1c.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-COMPARE-SEQUENCE-20261206-V246.MD.


#### G2/G5 signed and unsigned min/max sequences (v247)

- [x] 22 additional templates, 1056 actual sequences / 2592 words /
  216 literal relocations. 124 positive / 4 negative guest runs,
  14784 positive sequence checks; 64 image/map and log replays exact.
- [ ] 30 unwitnessed static alternatives; QI extensions, carry,
  pair arithmetic, shifts, masks, byte/stack adjustment. 283 semantic
  reviews, 121 dynamic and 104 lowering roots; timing joins and G6/G7.

Manifest: PDP6-GCC-MINMAX-SEQUENCE-FINAL-20261206-V247.json.
SHA256: 3bdf400935d207495f9fd61dd2f16ae809a2bf430ad9932773df4ccb957a0e78.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-MINMAX-SEQUENCE-20261206-V247.MD.


#### G2/G5 carry overlap repair (v248)

- [x] Repair codes 135/136: tied five-word and separate earlyclobber
  six-word alternatives. 200 strict constraint checks, 24 unsafe
  rejections, 136 guest runs, 4864 current positive checks; 924
  natural assemblies identical. All 68 images/maps/logs revalidated.
- [ ] Rebind v248 archives/G3/hooks/producer/observer/emitted forms
  and retained static witnesses. 27 remaining unwitnessed static
  alternatives after rebind; 283 semantic reviews, 121 dynamic and
  104 lowering roots. Timing joins, live tools and G6/G7 open.

Manifest: PDP6-GCC-CARRY-REPAIR-FINAL-20261207-V248.json.
SHA256: 2aeb1e720f256b39c3b801b5a7629e8896d14e3383f332e8cb36f5bcade2e629.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-CARRY-REPAIR-20261207-V248.MD.


#### G2/G5 partial v248 evidence rebind (v249)

- [x] Rebuild 20 archives / 263 members; 72 G3 objects, 300 FP TUs,
  924 natural and 126 FP images, 16 hook traces / 384 checks exact.
  2254 historical forms; 16 AC0 and four HRREM configurations exact.
- [x] 24 injections / 864 witnesses, 96 transaction bindings / 1536
  intervals, 80 supplementary producer/scalar traces identical to v241.
- [ ] Rebind 844 main producer cells and retained static contexts;
  integrate eight additional index forms into current 2262-form ledger.
  352/379 candidate witnesses, exact list of 27 pending alternatives
  in v249 manifest; 283 semantic reviews, 121 dynamic and 104 lowering
  roots, timing, live tools and G6/G7 still open.

Manifest: PDP6-GCC-REBIND-PARTIAL-20261207-V249.json.
SHA256: 678f463a4b7c86f22fd43e0877a75d0836fad46b4f8749cea5bb05f366a35206.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBIND-PARTIAL-20261207-V249.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 producer and partial static rebind (v250)

- [x] All 844 main producer configurations / 296 scalar observations
  freshly replayed and exact against v237; including v249 supplementary
  evidence, 924 / 376 current. All 24 split, 42 reconstruction, two
  fallback and 5832 declaration controls exact.
- [x] Rebind all 2262 observed forms; 544 exact index-model intervals.
  563 compiled MD rows / 477 strings, only carry codes 135/136 differ.
  924 annotated outputs / 723913 annotations exact.
- [x] Rebind 87 static paths (8606 printer cases) and 36 DIV literal
  printer cases; 193/352 candidate witnesses current.
- [ ] Rebind remaining 159 candidate witnesses (count, logic, movement
  matrices); qualify 27 unwitnessed static alternatives. 283 semantic
  reviews, 121 dynamic and 104 lowering roots, timing, live tools and
  G6/G7 remain.

Manifest: PDP6-GCC-REBIND-PARTIAL-20261207-V250.json.
SHA256: ae3d5ec8b915ef8c61870e9c5ca73b63c3c9afdc5da481c0b104346f5d45f744.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBIND-PARTIAL-20261207-V250.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 complete static v248 rebind (v251), raw-pair XOR repair (v252)

- [x] Rebind remaining 159 old static witnesses: 25298 printer cases,
  188458 retained machine intervals. All 352/352 current for v248.
- [x] Correct xordisi3 code 274: earlyclobber, noncommutative tied
  operand, raw-72 guard. 48 strict probes, 24 guest runs, 924 ordinary
  assemblies and six targeted configurations identical; only MD and
  compiled operand entry 274 changed semantically.
- [ ] Rebind historical evidence to new v252 compiler identity using
  precise generated/compiled delta, re-emission and affected probes;
  do not redo initial discovery for the previous 352.
- [ ] Qualify 26 genuinely unwitnessed paths; 283 semantic reviews,
  121 dynamic and 104 lowering roots, timing, live tools and G6/G7 open.

v251 manifest: PDP6-GCC-STATIC-REBIND-FINAL-20261207-V251.json.
SHA256: ef3a30c04c0d4294a8ce25cdf3bef877b6c09672012102c9c1c6b682b91f3549.
v252 manifest: PDP6-GCC-XORDISI-REPAIR-FINAL-20261207-V252.json.
SHA256: 41c53558a5fe206967a60616c4f925878e9a3c6c61523656adfde468da8f172d.
Permanent results: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-REBIND-20261207-V251.MD,
GCC-PDP6-XORDISI-REPAIR-20261207-V252.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 complete v252 rebind and pair arithmetic witnesses (v253)

- [x] Rebuild 20 archives / 263 members; 72 G3 objects exact.
  924 final annotated outputs, 300 FP TUs, 2262 observed forms,
  544 index-model intervals and 924 producer configurations current.
- [x] Verify four shifted scalar observer sites from exact recognizer
  insertion; 128 site-only changes in 32 cells. All 376 scalar
  observer configurations and 5832 declaration controls current.
- [x] Rebind all 353 previous static candidates, 33904 historical
  printer cases, 36 DIV cases and 100 carry checks.
- [x] New five pair paths 195/0, 195/1, 196/0, 217/0, 240/0:
  60 strict printer cases, 816 positive guest checks, 14 guest runs.
  358/379 static candidates current; 21 unwitnessed.
- [ ] Qualify the 21 remaining paths, 283 semantic/context reviews,
  121 dynamic and 104 lowering roots, timing joins, live tools,
  G6/G7. Retain the v133 ADJSP positive-allocation scope.

Manifest: PDP6-GCC-REBIND-FINAL-20261207-V253.json.
SHA256: 0e3329cb2b50eeff48329b48816e735fff8a464453bad05f3f1eab262b6add0f.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-REBIND-AND-PAIR-ARITHMETIC-20261207-V253.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 complete static candidate coverage (v254)

- [x] Qualify final 21 static alternatives: 15 integer/shift/mask/
  positive-stack cases and six QI/ADJBP paths. 852 actual strict
  printer cases, 31272 positive guest checks, 556 AAP/SIMH runs.
- [x] Exact source-bound ledger: all 384 static dispositions,
  379/379 nonempty witnesses current for compiler v252; four zero
  and one split. Five ledger negative controls. Compiler unchanged.
- [ ] Resolve 283 semantic/context obligations. Keep static witnesses
  separate from full RTL semantic proof and timing joins.
- [ ] Qualify 121 dynamic emission and 104 lowering roots, reconcile
  live DAS/KCC, complete timing and G6/G7. Do not rediscover the
  379 already qualified candidate alternatives.

Manifest: PDP6-GCC-STATIC-COVERAGE-FINAL-20261207-V254.json.
SHA256: d78c251257b2682f1376a9cd92b37df8489cdf0d7f53acafe3185633a1db8f47.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-STATIC-CANDIDATE-COVERAGE-20261207-V254.MD.
source_complete=false, deployment_ready=false.


#### G2/G5 indexed mask semantic ledger (v255)

- [x] Reconstruct 283 original v233 semantic obligation groups:
  285 current alternatives after carry expansion. Separate 99
  natural/zero/split dispositions; all static witnesses current.
- [x] Close 17 indexed register-mask word equivalences (136
  algebraic bit checks, 940 actual strict printer cases, 65800
  positive checks / 740 simulator runs, 176 invalid constraints).
- [ ] 266 historical groups / 268 current paths remain. Next
  review Boolean memory/both-destination alias and volatile
  access semantics. Retain independent timing/lowering obligations.
- [ ] 121 dynamic / 104 lowering roots, timing, live tools, G6/G7.

Manifest: PDP6-GCC-SEMANTIC-LEDGER-FINAL-20261207-V255.json.
SHA256: 2ad85175556310c4b7ecbc6d5dd2bf7044db6c799db5e31ac110cb0c4c9bf1f9.
Permanent result: pdp10-doc/TOOLCHAIN/GCC-PDP6-INDEXED-MASK-SEMANTICS-20261207-V255.MD.
source_complete=false, deployment_ready=false.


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

- [ ] Implement and qualify architecture-selected native Type 166 floating
  point before KA10; see Task F above. Preserve the qualified portable
  D-format default/base profile. No separate `-mpdp6-float` switch.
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
