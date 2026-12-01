# PDP-10 GCC error ledger

## 2026-12-01 - extended acceptance and full-sweep freeze (v13)

GCC fb6aba46, integrated DAIMOS host tools c0fd9d07 and testkit
d4cd2e13. Restore host-only DOBJ2/P10X1 fixed-address linking
in DAIMOS/tools/host from the documented contract. Historical
standalone source unavailable. Legacy DOBJ1/DOBJ3, DXR and XIP
paths retained; no native tool or guest change.

Extended exact16 replay exposed a caller-save word/byte unit
error. setup_save_areas now addresses adjacent save slots in
PDP-10 words. Paired DMOVEM remains enabled. All 20 exact16
profiles pass on both SIMH and KLH10.

Clean build and installation accepted: 27/27 suites staged and
installed, including 19 GCC global suites. Installed replay:
105 SIMH and 105 KLH10 extended observations, 32 local wide
observations. All 244 local guard cells retain their outcomes
(208 pass, 36 compile_only) and identical assembly before,
staged and installed. All 148 measured image/BSS pairs unchanged.
Reference local DXR byte-identical. Full matrix admission dry run:
92,611 cells, 44 profiles, no admission errors. Inventory and
ownership audits pass. Historical 1317-key reconciliation unchanged.

Installed cc1 SHA256:
54cda05f465c43224590f6b68f8f593c02ef020bb7aed7f0d4f01a9c88b87e46
Installed dlink SHA256:
b62f6c40121099c8c53882409abab07e7e7b43f0d9527e8ddfdd76a2e56690d4

Evidence: pdp10-testkit/manifests/
PDP10-GCC-P10X-ACCEPTANCE-20261201-v1.tsv,
PDP10-GCC-CALLER-SAVE-GUARDS-20261201-v1.tsv,
PDP10-GCC-SWEEP-FREEZE-20261201-v1.tsv.
Raw evidence and rollback: $HOME/tmp/p10x-recovery-v1.hvULZw.
Freeze accepted; fresh full GCC sweep is next, not yet executed.
No complete conformance, unrestricted extended runtime, raw Unicode
input, huge-model, peak-memory or execution-speed claim.

## 2026-12-01 - mixed C99 linkage verified (v12)

Installed compiler unchanged at 41fad5df. Testkit 2473fd51:
352 mixed GCC/KCC linkage profiles pass (176 UCN, 88 long ASCII,
88 external inline). All 176 missing/duplicate inline-provider
links reject with the required diagnostics. Four mixed unit
assignments, 11 local CPU/ISA profiles, paired optimization
levels; no complete Cartesian product or ABI-wide claim.
Installed toolchain hashes unchanged, no compiler or ABI change.
All 86 shared C99 v9 sources have prior passing evidence for
44 GCC profiles each. Historical evidence is not a new replay.

Extended prerequisites: four global static-pointer object
profiles pass with installed GCC/DAS; independent KL10B paging
controls, 92 ISA assertions and 20 memory observations pass.
Extended-link test stops at unsupported --extended in installed
dlink. The historical host-only P10X implementation is absent
from current daimos-tools HEAD. Restore/recover this capability
before extended C runtime acceptance, retaining legacy DXR behavior.
No linker change in this increment.

Evidence: pdp10-testkit/manifests/PDP10-C99-MIXED-LINKAGE-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-kcc-mixed-ucn-v1.nqbxAy.
The prior 1317-key failure reconciliation remains unchanged.
No full sweep, raw Unicode input, complete C99 conformance,
extended C execution, peak memory or execution speed claim.

## 2026-12-01 - native array row stride installed (v11)

Compiler 41fad5df, testkit 31431a1c. Constant MD_ARRAY_OFFSET
must not add scalar native-byte word-tail padding to a laid-out
array-valued element. In the shared address/array/function fixture
a three-char row received nine extra bits of padding. Direct
stores disagreed with pointer-to-row addressing. Retain the array
extent without changing scalar or record padding policies.

Original fixture: 36 run_fail, eight timeout -> 44 pass.
New gcc-c99-native-row-stride-v1.c: 44 run_fail -> 44 pass.
All 88 pass staged and installed; emitted assembly matches.
428 adjacent guards pass before and after with identical assembly.
Measured target image deltas -5..0 words, guard images unchanged,
all measured BSS unchanged. Inventory and ownership audits pass.

Reconcile distinct GCC matrix failures in the dated 20261201 C99
candidate/after/status and GCC staged failure manifests with
test/machine/compiler/profile/kind columns: 1317 keys. Earlier
installed successes match the current source hash for 1273.
The remaining 44 are the address/array/function fixture, now
verified on the installed compiler. This is cumulative acceptance,
not a new simultaneous replay of all 1317 keys or a full sweep.
Separate-TU failures retain their separate acceptance records.
The new 44-cell regression is outside the reconciled population.

Installed cc1 SHA256:
dca9a70f8b3b2f80e140792c17f62f23e27fcf2d9af64568c88d01c858265b17.
Evidence: pdp10-testkit/manifests/PDP10-GCC-C99-NATIVE-ROW-STRIDE-20261201-v1.tsv,
PDP10-GCC-FAILURE-RECONCILIATION-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-residual-v1.9URC66.
Extended-section execution, arbitrary nonnative row layouts,
peak RAM, execution speed and complete C99 conformance remain
unverified.

## 2026-12-01 - UCN identifiers installed, original queue closed (v10)

Compiler bb56d4a7, testkit ddc1833b. Canonical lowercase BMP
escape keys validated against C99 Annex D distinguish identifier
identity from source spelling. Alternate raw token spellings
reuse existing token payload space. External assembler labels
use the reversible KCC $$U encoding; private names use unique
declaration serials. Reject overlong external keys and reserved
assembler prefixes. Narrow unrepresentable execution characters
map to '?'; invalid literal UCNs above U+10FFFF are rejected.
UCN function-name literals retain execution characters.

616 targeted cells: 440 pass, 88 compile_fail, 44 compiler_ice
and 44 policy_fail before; all 616 pass staged and installed.
All 132 previously passing positive assemblies remain identical.
Separate-TU GCC linkage 0/44 before, 44/44 staged and installed;
132 staged/installed assembly pairs match. All 37 exact lexical,
diagnostic and driver probes pass staged and installed.
308 adjacent guards pass both before and after with identical
assembly. Measured paired image and BSS sizes unchanged.
Pragma round-trip, inventory and ownership audits pass.

Installed cc1 SHA256:
69d524ad99160a24186450af55293e860ac3af46369d84d50b982bed9c865ce7.
Evidence: pdp10-testkit/manifests/PDP10-GCC-C99-UCN-20261201-v1.tsv,
PDP10-GCC-C99-UCN-LINKAGE-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-ucn-v1.BCh9fk.

Original 679-outcome installed failure baseline: 679 recovered,
zero remain in that specific historical cohort. Cumulative
targeted acceptance, not one simultaneous replay of all 679 on
this binary. Additional 132 matrix and 44 separate-TU recoveries
in this repair are outside that baseline. Newer tests and defects
remain independent. No full sweep, raw Unicode source input,
mixed GCC/KCC UCN linkage, complete C99 conformance, peak RAM
or speed claim.

## 2026-12-01 - Boolean constraints and native stdint.h installed (v9)

Compiler 5ea1090d, testkit 9321c326. Strict C99 rejects Boolean
fields wider than one bit; GNU99 retains its historical storage
width extension outside pedantic mode. Wider-than-storage fields
are rejected in C99/GNU99. Legal layout and runtime are unchanged.
Compiler-owned stdint.h is installed by the bare-target USER_H
mechanism and supplies native least/fast/max/pointer integer types
and their limits and constant macros, without false exact-width
8/16/32/64 typedefs. Native 71-bit and raw 72-bit header limits are
verified; size_t/ptrdiff_t limits use the actual GCC long types.

220 targeted cells: 88 pass, 88 compile_fail, 44
unexpected_compile_success before; all 220 pass staged and installed.
All emitted target assemblies match staged/installed; 88 previously
passing Boolean assemblies remain identical to baseline.
110 host diagnostic/header probes pass staged and installed.
468 adjacent guards pass both before and after (424 positive
assembly-identical, 44 negative). Measured image/BSS sizes unchanged.
Inventory and script ownership audits pass.

Installed cc1 SHA256:
f4cea055351739d64432ed322b506b451af4553cf37cf5ad46328faadb77c754.
Installed stdint.h SHA256:
8b3e486d524ed79cd1f4635d95cb3b140dbe5b5ef297f144f4423889a8573bd6.
Evidence: pdp10-testkit/manifests/PDP10-GCC-BOOL-STDINT-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-bool-stdint-v1.LxHYhR.

Original 679-outcome baseline: 635 recovered, 44 queued
(UCN identifiers). The new header-contract 44 recoveries are outside
that baseline. Next: UCN identifiers, including newer shared
identifier identity and linkage fixtures. No full sweep, raw-72-bit
guest execution, complete C99 conformance, peak RAM or speed claim.

## 2026-12-01 - target-width preprocessing integers installed (v8)

Compiler 85f08b37, testkit 0ce8dbe0. cpplib now evaluates
preprocessing integers in a pair of unsigned host words, normalized
to target intmax/uintmax precision (71 native, 72 explicit raw).
Literal range checks, arithmetic, shifts, signed/unsigned comparison
and conversions avoid host signed overflow. Logical negation produces
a signed result; skipped operands retain their type. The driver
forwards the raw integer mode through separate preprocessing.

Original limits fixture and new wide-integer regression:
88 compile_fail -> 88 pass staged and installed. Emitted assemblies
match staged/installed. The independent Python oracle checks 66436
truth values, 56 diagnostics and two integrated/separate driver
assembly parity pairs on both builds; baseline fails. All 528
adjacent guards pass both before and after with identical assembly
and unchanged measured linked image/BSS sizes. Previous pragma
checker and inventory/ownership audits pass.

Installed driver, CPP driver and cc1 are identical to the accepted
candidate. Installed cc1 SHA256:
0101a6a6680120686125dade39dc457d291d0bdc3e31a39509f878b531e23cf9.
Evidence: pdp10-testkit/manifests/PDP10-GCC-CPP-INTEGER-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-cpp-integer-v1.FocFjU.

Original 679-outcome baseline: 547 recovered, 132 remain queued:
44 _Bool bitfield constraints, 44 stdint.h and 44 UCN identifiers.
New 44-cell regression is separate. Next: _Bool bitfield constraints.
No full sweep, raw-72-bit guest execution, complete C99 conformance,
peak RAM or speed claim.

## 2026-12-01 - strict VLA and restrict repair installed (v7)

Compiler 0176875f, testkit 28b10d77. Correct strict C99 VLA
dialect gating, array typedef restrict qualification, prototype-only
[*] extent representation, composite array extent preference and
parameter-bound ownership. Pending entry sizes belong to their
prospective parameter list, with execution only for the definition.
Deferred ISO inline providers retain their entry sizes. Internal-linkage
references in parameter declarators are recorded before folding.
Reject invalid VLA compound literals before temporary object creation;
invalid local [*] recovery and symbolic tree traversal are corrected.

792 selected cells: 484 pass, 220 compile_fail, 44 compiler_ice and
44 unexpected_compile_success before; all 792 pass staged and installed.
All emitted target assemblies match staged/installed. 118 exact type
and diagnostic probes pass on both builds. Existing VLA switch
checker 608/608 and inline checker 112/112 pass staged. Adjacent
guards: all 484 pass before/after, 352 positive assemblies identical
and 132 negative cases rejected. Measured linked image/BSS unchanged
in guards; no comparable successful target runtime images before.
Inventory and script ownership clean.

Installed cc1 SHA256:
343cf9467b727efa8b05fcc32e0cf53cdb46353984a7a9abfa3eb0adbb4db19a.
Evidence: pdp10-testkit/manifests/PDP10-GCC-C99-VLA-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-vla-repair-v1.sssrJS.

Original 679-outcome baseline: 503 recovered, 176 remain queued:
44 preprocessing integer limits, 44 _Bool bitfield constraints,
44 stdint.h and 44 UCN identifiers. The 44 legal restricted-type
failures, 44 multidimensional VLA compound-literal ICEs and 44 new
entry regression failures are separate additional recoveries.
Next: preprocessing integer limits. No other original failures
freshly replayed; no full testkit sweep, general C99 conformance,
GNU nested-function VLA, extended-section, peak RAM or speed claim.

## 2026-12-01 - ISO C99 inline linkage installed (v6)

Compiler d17ef680, testkit b854e0f7. ISO C99/GNU99 inline-only
definitions now use file-scope declaration provenance independent
of optimizer inline flags. Pending definitions retain their
existing function trees until end of file; any ordinary or extern
file-scope declaration promotes the definition to external emission.
Block-scope extern declarations do not promote it. GNU89 policy
is unchanged. Body references and static local object constraints
are recorded before folding and diagnosed after final classification.
Nonfunction inline specifiers including empty tags are diagnosed.

Targeted matrix: 77 pass, 55 link_fail, 264 unexpected_compile_success
before; 396/396 pass staged and installed. 44/44 separate-TU profiles
pass staged and installed (0/44 before), including actual missing
and duplicate provider rejection. All 112 exact emission and
diagnostic probes pass staged and installed. 24 GNU89 assembly pairs
are identical. 269 adjacent cells: 225 pass -> pass, all assembly
identical; same 44 compile_fail in newer c99-constraint-valid-types-v1.c
(invalid restrict and C89 VLA diagnostics under strict C99).
All measured paired image and BSS sizes unchanged.

Installed cc1 SHA256:
e5aebf0f5cc0e88c52d0aac22ad181af474a473f224f535d020635680477352b.
All staged/installed target and multi-unit assembly pairs match.

DAS 0be5de8 was installed independently. Fresh GCC identifier
replay: 44/44 pass, all assembly identical to the original failure
baseline. No DAS modifications in this task.
Original 679-outcome baseline: 327 recovered, 352 remain queued:
132 VLA, 44 preprocessing integer limits, 88 remaining constraint
rejections (_Bool bitfield width and [*] in function definition),
44 stdint.h and 44 UCN identifier. Other original failures not
replayed. Outside that baseline 132 additional inline failures
recovered; the 44 newer valid-types guard failures remain separate.

Evidence: pdp10-testkit/manifests/
PDP10-GCC-C99-INLINE-20261201-v1.tsv,
PDP10-GCC-C99-INLINE-LINKAGE-20261201-v1.tsv,
PDP10-GCC-DAS-INSTALLED-IDENTIFIERS-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-inline-repair-v1.AgoNxs.
No full sweep, complete C99 conformance or peak RAM claim.
Parameter-declarator reference constraints remain unverified.
Next: strict VLA/restrict, including the newer valid-types fixture.

## 2026-12-01 - stack narrow-array address repair installed (v5)

Compiler 1a5f5a25; testkit 1fc06c65. The separately reproduced
stackvar-pointers.c crash is repaired: 36/36 unchanged cells
complete their existing compile-only oracle. GDB identified the
invalid nested XEXP on SUBREG(REG). The underlying native array
field addressing also required coordinated layout, address and
initializer corrections, rather than a null check or temporary copy.

Two new runtime regressions cover native 6/7/8-bit array members,
scalar/member pointer identity, word crossings, dynamic subscripts,
adjacent fields, static initialization and relocated pointer fields.
44 former ICEs and 44 former runtime failures now pass. All 124
target cells pass again after installation with identical assembly.
All 596 adjacent guards retain their prior successful statuses
(524 runtime pass, 72 compile_only); 560 assemblies unchanged.
The 36 changed runtime-struct-subword images shrink by 17..22 words.
New relocation regression image delta 0..+1 words; measured BSS
unchanged. Affected record layouts may change; rebuild affected
translation units together. No extended-section, peak RAM,
timing or general binary compatibility acceptance.

Installed cc1 SHA256:
f91b03d1da362510988b7ee9d6d141e791b12c37e5d4d39c37c4c077f299c5d1.
Replay: pdp10-testkit/manifests/PDP10-GCC-STACK-NARROW-ARRAY-20261201-v1.tsv.
Evidence: $HOME/tmp/gcc-stack-aggregate-v1.sYqsF7.
No full testkit sweep. Original 679-outcome baseline remains
52 repaired and 627 queued; the stack cohort is separate.
DAS 0be5de8 has since been independently installed; replay the
44 GCC identifier cells against the installed pair before updating
that baseline. Then proceed with C99 inline linkage.

## 2026-12-01 - B11 stdio and stack address repair installed (v4)

Compiler c79fac2f; testkit e8d9feba. All eight B11 outcomes
recovered, closing the original historical 2280-cell repair cohort.
The format checker parses 9-bit target characters with a storage
stride and does not truncate high-bit characters to host syntax.
Printf/fprintf literal folds preserve representation, arity, argument
effects, return values and writable-string policy; fputs uses the
bounded target C-string reader. Reload canonicalizes local stack
effective addresses into UNSPEC_ADDRESS before hard-register
propagation, preventing raw AC17 comparisons.

12 historical stdio and 44 new regression cells pass staged and
installed, with exact console transcripts. The host diagnostics
and fold guards pass. All 560 previously passing adjacent cells
pass again; 445 assembly-identical, 115 changed. The same 36
existing stackvar-pointers.c compiler ICEs reproduce on both builds.
Guard image size deltas 0..+3 words; all measured BSS unchanged.

Installed cc1 SHA256 (identical to tested staged binary):
93e090f90ecbcaabe550940e63f7c7adf1f7f577a8cd4ca73e8f9f73c0a0436a.
Replay: pdp10-testkit/manifests/PDP10-GCC-B11-STDIO-20261201-v1.tsv.
Raw evidence: $HOME/tmp/gcc-b11-repair-v1.COSbwU.

Original 679-outcome installed failure baseline: 52 repaired,
627 still queued (583 GCC, 44 staged DAS dependency).
Other original failures not freshly replayed.

### P0 - separately reproduced stack aggregate address ICE

36 active guard cells in
tests/semantic/regression/stackvar-pointers.c fail identically on
both pre-B11 and repaired compilers. This is an existing additional
failure cohort, not included in the original 679-outcome baseline.
The source is a compile-only addressing/layout fixture, despite its
current matrix classification as semantic. Do not mask the crash by
changing the test classification or removing profiles.
GDB stops in pdp10_expand_ADDR_EXP at pdp10.c:18737, while compiling
stack_struct_char7. The nested XEXP access on a SUBREG's operand
requires inspection of its actual RTL code and addressable storage.
Evidence: stackvar-gdb-v1.log and exact 36 guard rows in replay.
Next fix this crash, then return to ISO C99 inline linkage.

## 2026-12-01 - _Pragma repair installed (v3)

Compiler a8a4f830, testkit 919d9d0f. The original 44 macro-expanded
_Pragma ICE cells now pass. The unchanged extended shared fixture
was newly admitted to all 44 GCC profiles and also recovers from
44 ICEs. The 44 negative operand controls and 280 adjacent macro
guards all pass; 236 positive guard assemblies are byte-identical.
The dedicated host preprocessor test passes staged and installed,
including final rescan, stringization, discarded arguments, token
run boundaries, text round trip, file ownership and diagnostics.

Installed cc1 SHA256 (identical to tested staged binary):
0551f70c4ac280b833da75d766168341a1f7136d39e220712a8bc5ecce014a43.
The normal build helper installed the incremental rebuild from the
previous clean source build. All 132 target cells pass on installed
GCC; stage and installed assembly artifacts match.

| Earlier failure cohort | Remaining queued outcomes |
|---|---:|
| Historical B11 stdio | 8 |
| Shared C99 matrix (44 pragma ICEs removed) | 583 |
| Separate-TU inline linkage | 44 |
| Total on installed toolchain baseline | 635 |

Of these, 44 are the DAS long-identifier dependency already fixed
in a separate staged assembler, not installed. The other 591
outcomes remain GCC investigation obligations. No replay of the
other outstanding cells, full sweep or target RAM claim.

Next GCC source repair: B11 stdio builtin folding and side effects.
Keep the DAS dependency tracked separately.

Replay manifest: pdp10-testkit/manifests/
PDP10-GCC-PRAGMA-REPLAY-20261201-v1.tsv.
Raw evidence and pre-repair installation backup:
$HOME/tmp/gcc-pragma-repair-v1.E04eIB.
Design: pdp10-doc/TOOLCHAIN/GCC-C99-PRAGMA-20261201-V1.MD.

## 2026-12-01 - installed source-verified baseline (v2)

Compiler source revision: 40b3b1f1, clean out-of-tree build and
installation with build.sh --no-regen, into PDP10_PREFIX.
Testkit revision at execution: 4fd91e0f; replay evidence recorded
in testkit 40ed9784. The installed cc1 is byte-identical to the
clean build output.

- Driver SHA256: b0c163097119684db4c7b45729d9f164f11f3f7dbc48248830fcbb8399070c4a
- cc1 SHA256: 9bb2df806dcd3961eb7d470a4a3d315ef2cb2a5a59bd98efdfad9b171f0ce0c5

All 635 previously failing matrix cells were replayed, and every
cell key and raw status matched the original observations.
All 44 separate-TU inline profiles also failed with duplicate
global shared. In total 679/679 prior failure outcomes persist.
All 44 _Pragma ICEs still report segmentation fault, and all 44
long-identifier assembly failures still report duplicate symbol.
The eight B11 cells remain run_fail. The repair sequence below
remains unchanged; no compiler fix or DAS change was made.

No full matrix sweep and no previously passing cell replay.
Use these results as the verified failure baseline, not evidence
of regression-free behavior across untested cells.

Exact manifests in pdp10-testkit/manifests:
- PDP10-GCC-INSTALLED-40B3B1F1-20261201-v1.tsv
- PDP10-GCC-INSTALLED-40B3B1F1-LINKAGE-20261201-v1.tsv

Raw evidence, build log and previous compiler backup:
$HOME/tmp/gcc-install-40b3b1f1-v1.S4gDc7.

### Concurrent DAS repair (not installed)

After the installed replay, testkit origin/main advanced to 1e4818d5.
Its independent staged DAS 0be5de8 replay passed all 44 GCC identifier
cells, with identical GCC assembly artifacts before/after. The installed
DAS was not replaced in this GCC task. The staged DAS native resident
size gates remain open, so do not mark the installed identifier failures
resolved until that repair is accepted and installed. Track this as a
DAS dependency, not new GCC source work. See the DAS repair entry and
PDP10-C99-DAS-LONG-IDENTIFIERS-20261201-v1.tsv in pdp10-testkit.

## 2026-12-01 - consolidated active repair queue (v1)

GCC work is active again. Use focused source/profile replays only; do
not run a full testkit sweep. Preserve the historical observations below.

Testkit consolidation: 4fd91e0f, merging the local GCC repair snapshot
2ccdc5b4 with shared C99 admission 97e64a1a. The installed driver and
cc1 hashes still match the C99 baseline below. The earlier GCC repair
series and its evidence are preserved; a source rebuild has not yet
established identity with the installed compiler.

| Cohort | Outstanding observed cells |
|---|---:|
| Historical GCC repair queue B11 | 8 |
| Shared strict C99 matrix | 627 |
| Separate-TU C99 inline linkage | 44 |

The B11 queue is freshly reproduced, 8/8 failures, on the consolidated
runner. The C99 counts are historical on the same installed binary,
not a new replay. Counts describe separate cohorts, not independent
root causes or a full-matrix result.

### Repair sequence

1. Reproduce and repair macro-expanded _Pragma ICE; investigate the
   shared DAS long-identifier collision without shortening test names.
2. Repair B11 stdio builtin folding and argument side effects:
   stdio-opt-1.c (2), stdio-opt-2.c (3), stdio-opt-3.c (3).
   Inspect builtins.c and real linked console runtime. No stub or
   oracle relaxation.
3. Correct ISO inline linkage and associated constraints, then strict
   VLA dialect gating and C99 array parameter semantics.
4. Repair integer-limit preprocessing, mandatory stdint.h, Boolean
   bit-field and remaining strict constraints, then UCN identifiers.

For B11 use the exact eight-cell manifest from pdp10-testkit:

```sh
export TMPDIR=${TMPDIR:-$HOME/tmp}
mkdir -p "$TMPDIR"
w=$(mktemp -d "$TMPDIR/gcc-b11-replay-v1.XXXXXX")
./run-tests.sh --compiler gcc \
    --cell-file manifests/PDP10-GCC-RUNTIME-CLASSIFIED-20261201-v25.tsv \
    --out-dir "$w" -j 4
```

For C99 select individual source paths from the census below and the
separate-TU linkage script. Test all legal profiles for each repaired
feature and retain adjacent previously passing controls.

Four target-width adaptations were split out of the byte-exact
upstream originals into gcc-native-oracle-*-v1.c regressions.
All 176 adapted cells pass; historical originals remain observations
and are not claimed repaired by these passes. Do not count their
known width-oracle discrepancies as compiler defects.

Consolidation evidence:
pdp10-testkit/manifests/PDP10-GCC-CONSOLIDATION-REPLAY-20261201-v1.tsv
and the consolidation section of its errors.md. Both test inventory
and script ownership audits are clean. The broader GCC TODO remains
separate from this correctness queue.

## 2026-12-01 - shared strict ISO C99 baseline (v1)

Historical status: open; observations only at report creation.
Keep every shared C99 cell active.
Do not treat this report as evidence of a current source-tree regression:
the installed compiler was tested, not a rebuild of the dirty checkout.

### Reproducibility

- Compiler: installed PDP-10 GCC 3.2 20020416 (experimental).
- GCC checkout HEAD at report creation: `a52f1321`; source-to-binary
  identity has not been established. Existing local changes are unrelated
  to creation of this report.
- Testkit revision: `97e64a1a` (shared C99 admission and results).
- Driver SHA256: `dfd4f59b9fefef9013b28eae3e6fa1b1ad3603b3fa075a01c83a285dd9104d87`.
- cc1 SHA256: `f6c6e45aa6c4dfb4bed45649b812626b2dafaba45d6bcb70e186f454d2753513`.
- Mode: `-std=iso9899:1999 -pedantic-errors -ffreestanding`.
- 11 legal CPU/architecture profiles, each at `-O0`, `-O1`, `-O2`, `-Os`.
- 43 shared sources; mandatory-header probes use actual compiler headers,
  not substitute testkit headers.

### Results

| Raw matrix status | Cells |
|---|---:|
| pass | 1265 |
| compile_fail | 264 |
| unexpected_compile_success | 264 |
| compiler_ice | 44 |
| link_fail | 11 |
| run_fail | 44 |
| Total | 1892 |

1265 passed; 627 failed. The 44 raw `run_fail` observations are actually
DAS assembly failures, not executed guest failures. No incomplete cells.
In addition, all 44 separate-TU inline profiles failed at link time.
These are separate from the matrix: combined 671 failed profile outcomes
out of 1936. A profile is not an independent root cause.

### Priority defects and missing features

#### P0 - internal compiler error in macro-expanded _Pragma (44 cells)

`tests/semantic/c99/c99-pragma-v1.c`: cc1 reports `internal error:
Segmentation fault` in every profile. Reduced reproducer (also saved as
`pragma-isolate-twice-only-v1.c` in the evidence directory):

```c
#define DO(x) _Pragma(#x)
#define TWICE(x) x x
TWICE(DO(unknown_pragma))
int main(void) { return 0; }
```

Direct, single macro, wide, pasted and other isolated invocations passed.
Investigate preprocessing expansion/ownership (cpplex.c, cpplib and
macro-expansion machinery); the exact root cause is not yet established.
Fix the crash, then replay all 44 cells and existing macro regressions.

#### P0 - shared assembler identifier collision (44 cells; DAS dependency)

`tests/semantic/c99/c99-limit-identifiers-v1.c` supplies distinct 63-character
internal and 31-character external identifiers. DAS reports duplicate
symbol definition after truncating the long internal names to the same
prefix. The recorded raw `run_fail` is before execution. Investigate
name handling across GCC output, DAS symbol storage and object/linker
format; do not rename the test's identifiers to evade the collision.
This is a shared toolchain issue, not yet attributed to a GCC source bug.
DAS is deferred during the KCC-only repair scope.

#### P1 - ISO C99 inline linkage (11 matrix + 44 separate-TU failures)

`tests/semantic/c99/c99-inline-linkage-v1.c`: every -O0 profile fails
with `dlink: undefined symbol: provider`; 33 optimized cells pass.
The optimizer can conceal an emission defect, so retain all modes.
`tools/test-c99-dual-linkage-v1.py`: all 44 GCC profiles fail with
`dlink: duplicate global: shared` for two callers and one external
provider from the same header. KCC passes the same 22-profile contract.

Implement ISO linkage independently of actual inlining: declarations
that are exclusively inline without extern supply an inline-only body;
a file-scope ordinary or extern declaration may require external
emission, including when it follows the definition. Preserve address
identity, static inline internal linkage and GNU89 semantics separately.
Review c-decl.c and emission paths; no weak-symbol workaround. Test real
missing/duplicate-provider links and late declarations in every mode.

#### P1 - valid variable-length arrays rejected (132 cells, overlapping [*] gap)

`tests/semantic/base/base_vla.c`,
`tests/semantic/regression/kcc-vla-parameter-bounds-v61w.c`, and
`tests/semantic/regression/kcc-c99-array-param-v66l.c` all fail in strict
C99 with `ISO C89 forbids variable-size array`. Review dialect gating
rather than suppressing diagnostics globally. The third source also
exposes incomplete prototype [*] handling (`array type has incomplete
element type`, warning that [*] is not properly implemented, and
`static or type qualifiers in abstract declarator`). Test adjusted
pointer qualifiers, actual entry-bound evaluation and nested VLA stride.
The definition-scope [*] negative case is counted under constraints.

#### P1 - integer-limit preprocessing (44 cells)

`tests/semantic/c99/c99-float-limits-v1.c`: valid wide integer constants
used in #if report `integer constant out of range`; the test's
`#error incomplete integer limits` follows. Distinguish missing/wrong
limits macros from preprocessing integer width and evaluation bugs.
The runtime long-long test passes; that does not prove #if correctness.
Do not replace the wide constants with smaller ones.

#### P2 - missing strict constraint rejection (264 cells)

Six sources each compile successfully in all 44 strict profiles:

| Source basename | Required diagnostic / strict rejection |
|---|---|
| `c99-bool-bitfield-negative-v1.c` | _Bool bit-field width greater than 1 |
| `c99-inline-empty-tag-negative-v1.c` | inline on a non-function declaration |
| `kcc-c99-array-param-star-v66l.c` | explicit [*] in a function definition |
| `kcc-c99-inline-internal-v66m.c` | internal-linkage reference in inline-only external definition |
| `kcc-c99-inline-missing-v66m.c` | inline external function declared but not defined in its TU |
| `kcc-c99-inline-static-v66m.c` | modifiable static-duration object in inline-only external definition |

The empty-tag case emits a warning but exits successfully. ISO requires
constraint diagnostics; the suite additionally requires rejection under
`-pedantic-errors`. A generic negative PASS does not establish that the
correct constraint was diagnosed. Add targeted diagnostic verification
when repairing each feature, including legal counterpart declarations.

#### P3 - missing freestanding stdint.h (44 cells)

`tests/semantic/c99/c99-stdint-v1.c`: `stdint.h: No such file or directory`,
then missing least/fast/max-width types, limits and constant macros.
Implement the actual PDP-10 C data model; do not invent exact-width
8/16/32/64-bit types when the representation does not satisfy C99.
Keep header tests independent of testkit substitutes. Recheck integer
constant macros and #if support after repairing preprocessing.

#### P3 - UCN identifiers (44 cells)

`tests/semantic/c99/c99-ucn-identifier-v1.c`: valid universal-character
names rejected as stray backslashes. Implement C99 identifier UCN
recognition, validity restrictions and collision-free symbol identity.
Wide and narrow literal tests in the current shared set passed; their
full mapping/conformance is not established by those tests alone.

### Complete failing-source census

Paths are relative to pdp10-testkit. Counts below are the original raw
matrix observations; partial inline passes are included.

| Source | Pass | Fail status | Fail |
|---|---:|---|---:|
| `tests/negative/c99/c99-bool-bitfield-negative-v1.c` | 0 | `unexpected_compile_success` | 44 |
| `tests/negative/c99/c99-inline-empty-tag-negative-v1.c` | 0 | `unexpected_compile_success` | 44 |
| `tests/negative/kcc-pdp10/kcc-c99-array-param-star-v66l.c` | 0 | `unexpected_compile_success` | 44 |
| `tests/negative/kcc-pdp10/kcc-c99-inline-internal-v66m.c` | 0 | `unexpected_compile_success` | 44 |
| `tests/negative/kcc-pdp10/kcc-c99-inline-missing-v66m.c` | 0 | `unexpected_compile_success` | 44 |
| `tests/negative/kcc-pdp10/kcc-c99-inline-static-v66m.c` | 0 | `unexpected_compile_success` | 44 |
| `tests/semantic/base/base_vla.c` | 0 | `compile_fail` | 44 |
| `tests/semantic/c99/c99-float-limits-v1.c` | 0 | `compile_fail` | 44 |
| `tests/semantic/c99/c99-inline-linkage-v1.c` | 33 | `link_fail` | 11 |
| `tests/semantic/c99/c99-limit-identifiers-v1.c` | 0 | `run_fail` | 44 |
| `tests/semantic/c99/c99-pragma-v1.c` | 0 | `compiler_ice` | 44 |
| `tests/semantic/c99/c99-stdint-v1.c` | 0 | `compile_fail` | 44 |
| `tests/semantic/c99/c99-ucn-identifier-v1.c` | 0 | `compile_fail` | 44 |
| `tests/semantic/regression/kcc-c99-array-param-v66l.c` | 0 | `compile_fail` | 44 |
| `tests/semantic/regression/kcc-vla-parameter-bounds-v61w.c` | 0 | `compile_fail` | 44 |

### Replay and evidence

From the testkit checkout containing the shared manifest, using the
installed compiler under PDP10_PREFIX:

```sh
export TMPDIR=${TMPDIR:-$HOME/tmp}
mkdir -p "$TMPDIR"
w=$(mktemp -d "$TMPDIR/gcc-c99-replay-v1.XXXXXX")
cut -f2 manifests/PDP10-C99-DUAL-COMPILER-20261201-v1.tsv \
    | tail -n +2 > "$w/sources-v1.txt"
./run-tests.sh --compiler gcc --kind all \
    --source-file "$w/sources-v1.txt" --out-dir "$w/matrix-v1" -j 4
python3 tools/test-c99-dual-linkage-v1.py --compiler gcc \
    --out-dir "$w/linkage-v1"
```

The exact historical observations are committed in testkit:

- `manifests/PDP10-C99-DUAL-COMPILER-20261201-v1.tsv`
- `manifests/PDP10-C99-DUAL-RESULTS-20261201-v1.tsv`
- `manifests/PDP10-C99-DUAL-LINKAGE-RESULTS-20261201-v1.tsv`
- `errors.md`, shared ISO C99 conformance replay section.

Raw logs: `$HOME/tmp/c99-dual-compiler-20261201-v1.wPCEM0/`
(`replay-v1`, `replay-extra-v1`, `linkage-final-v1`). The scratch path
is local evidence, not a portable repository dependency.

Related design/coverage documentation:
`pdp10-doc/TOOLCHAIN/KCC-FREESTANDING-C99-20261201-V1.MD`.

This ledger covers the focused strict C99 replay, not all outstanding
GCC defects or a full regression sweep. No source fixes, compiler
installation, or new GCC execution were performed to create it.
