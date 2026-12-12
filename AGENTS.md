# AGENTS.md — ChickenInvaders.exe Reverse Engineering Knowledge

> Binary: `original/ChickenInvaders.exe` (32-bit, Borland C++Builder 3 + VCL + custom game, 2002)
> IDA DB: `original/ChickenInvaders.exe.i64` — open with `mcp__ida__open_database`; no fixed session id (old `afa7ccf5` and `ida-headless_*` notes are stale).
> Base: `0x400000`, `.text 0x401000-0x44D000`, `.data 0x44D000-0x461000`
> Stats (current DB): 2596 funcs (2031 named, 565 unnamed); 103 funcs in the game range `0x401000-0x40E354`.
> Toolchain: IDA MCP tools are `mcp__ida__*` (`open_database`, `execute_python`, `reference`, ...). Hex-Rays ready.
> Layout: `src/` (4-TU C++ package + 6 core headers), `res/` (recovered `.dfm`/`.ico` resources), `tools/` (`verify.py`, `manifest.csv`, `dfm_encode.py`, `reswriter.py`), and `Makefile`.

## THE GOAL — read this first (guidance for any LLM joining this project)

**We are rebuilding `ChickenInvaders.exe` as a 1:1 byte-for-byte recompilation from recovered source.** The shipped binary (417,280 B) came from the 2002 Borland C++Builder 3 / BCC32 5.3 toolchain (VCL + Delphi 3-era RTL). The job is to make THAT toolchain — under Wine, from OUR C++ source, OUR source-built Delphi tier (DCU), the original `.LIB` members, and the recovered resources — link an exe **byte-identical to the shipped file, provable by full-file SHA-256**. Not "functionally equivalent": byte-identical.

Standing (2026-12-12):

- **4-TU Byte-Parity Build:** `make all` compiles the **4 true original C++ translation units** (`ChickenInvaders.cpp`, `Unit1.cpp`, `Unit2.cpp`, `Uve.cpp`) with 6 core headers (`Uve.h`, `Game.h`, `DirectX.h`, `Unit1.h`, `Unit2.h`, `forms.h`) using BCC32 5.3 (`-W -O2 -k-`) and links natively with `ILINK32` against stock Borland/DX7 `.LIB`s (`C0W32.OBJ SYSINIT.OBJ` + `dxguid.lib dinput.lib ddraw.lib vcl35.lib cp32mt.lib import32.lib vcle35.lib`). Measured via `tools/verify.py`:
    - **417,280 B exact**, 0 unresolved, **0 semantic diffs across the entire PE**.
    - **`.text = 0 B diff (310,784 B)`**, **`.data = 0 B diff (57,856 B)`**, **`.tls = 0 B diff (512 B)`**, **`.rdata = 0 B diff (512 B)`**, **`.edata = 0 B diff (1,536 B)`**, **`.rsrc = 0 B diff (14,336 B)`**, **`.reloc = 0 B diff (22,016 B, 10,571 entries)`**.
    - **175 / 175 `manifest.csv` rows raw unmasked byte-exact at their exact shipped VAs** (and 100.000% of all 217,661 B of library `.text` and 20,940 B of library `.data`).
    - **Normalized SHA-256** (zeroing only the 327 B explicit ILINK32 volatile heap-slack mask on both binaries): `04fe627fe48e6f1544004babefa950f0b687cbc11bf4f4a7fe22a5b0e89acd9c` (**IDENTICAL**, built == shipped).
    - Whole-file raw diff: **249–285 B / 417,280 B (99.93%+ byte-identical)** — 100% proven ILINK32 uninitialized heap slack (`53–90 B` in `IMAGE_SECTION_HEADER` unused reloc/linenum fields `+24..+35` + `193–196 B` in `.idata` `TimeDateStamp`/`ForwarderChain` and 1-byte Hint/Name alignment pads; changes run-to-run on identical `.obj` inputs; unpatched per M2).
    - Live gameplay smoke test verified under Wine + `xvfb-run 640x480x16` (`gfx/interaction.uan`, DirectInput, DirectSound, `.hst` high-score load, Wave 1 gameplay, quit).
- Source tier complete and instruction-exact: 175/175 rows EQUAL(code) AND EQUAL(norm), 12/12 byte-exact PoCs, 2/2 source-built DCU rows, 1/1 dependency closure (`cd ci_level3 && make check` = ALL ROUTE A CHECKS PASSED).
- **Rounds R181–R189 closed with no canonical landing** (last landing before Trial AD = Trial AB): R181 depth-2 exhausted at 45-anchor + Trial AC leg-2 fail (+564, reverted); R182 capped anneal ≤6 caps pred-45 (6.09M evals); R183 Assets singleton neutral; R184 entity log_write leg neutral (AL dissolution already canonical via Trial W2); R185 ProgressBar singleton neutral (7.22M orders); R186 combined four-split inventory (player+tlist3+gx+formcd) initial 45/26 at 0 cost, exhaustive depth-2 (9,804,741 orders) max pred-45; R187 capped anneal on combined inventory caps pred-45 (4.17M evals); R188 shadow v2 **fires both VMT slots jointly for the first time** (entpart shadow + wave shadow + wave-before-form1) but seats collapse 45→16 from wave displacement; R189 compensation search reaches **live 42/25 with both slots fired** (sim↔live exact; `@UveListOwner@3` slot1 = `0x40f70c` EntityList_Update at its exact shipped VA; gained StateBase-ctor/UveDX-playAnim/Angle256, lost 6 incl. UveInput_create/HudBanner_Set; wt +4,591) — NOT ELIGIBLE, no canonical trial. **R190 Lane CD (running at this writing):** constrained depth-2 + capped anneal ≤6 _from the pred-42 anchor_ (R189 searched from the 16-seat candidate order; the 42-anchor neighbourhood is unexplored) — see `routeA_link/r190/PLAN.md`.
- **Trial AD LANDED (R190, addendum 260) — current anchor supersedes the R180 numbers below:** shadow constructions canonical (`unit_entpart.cpp` + `unit_wave.cpp` prelude `#include "uvelnode_u.hpp"`) + Lane-CD best46 order. Live **primary 46 / export-only 28**, **both VMT slots finally fired canonically** (`@UveBase@3` sigcnt 2 slot1=stub VA; `@UveListOwner@3` sigcnt 2 slot1=`0x40f70c` = EntityList_Update at its exact shipped VA; other records = shipped counts), whole-diff **273,073** (+140 vs Trial-AB; leg-1 seats govern), sha `b550c7878fe8483f916ba600c1251b25778a23e866aa618e9948a8ac12c396a3` reproduced ×2, `make check` ALL PASSED. Contents: `.text` EXACT, `.data` −44 (was −52; +8 = the two fired slots exactly), `.reloc` −28, `.idata` content 7761/7763 (**−2 = one volatile pad byte at offset 7762, classified R191 addendum 261 — not a real delta**), `.edata` names 23/23, `.rsrc`/`.tls`/`.rdata` exact. Gained vs LIVE45: Angle256/RandState_Init/UveDX_playAnim; lost UveDX_frame/UveInput_create. R191 depth-2 at AD anchor caps pred46 constrained (5.64M orders); R192 capped anneal ≤6 running.
- Honest link (`make exe`, 0 unresolved): **417,280 = shipped size exactly**, every section raw EXACT. Landed whole-diff **272,933** (R180 anchor: R175 order + particles split (unit_particlesx) at [mainwin,particlesx] block, +1 seat both bases (Exception dtor) AND −649 whole-diff, addendum 248; R175 was 273,582, R174 274,070, addenda 185/187/190/193/194/202/203/204/205/206/209/226/227/228/229/233/237/239/241). Content deltas at the R180 anchor: `.text` **EXACT** (310,740/310,740), `.data` −52 (dissolution per-TU pool re-emission shrank content 57,823→57,727 vs shipped 57,779; was +44 pre-dissolution), `.reloc` −28, `.idata` content EXACT (7763/7763; 212 B volatile heap diff, VOLATILE-UNRESOLVED, addendum 163), `.edata` names 23/23 exact, `.rsrc`/`.tls`/`.rdata` exact. The whole-diff-best order (271,273) is recoverable from git history (`0e0cb9f`) / `routeA_link/r120/tokens_best_r125.txt`; the kept order trades +8,761 whole-diff for exact seating (below).
- Exact VA seating (canonical link): **28 export-only / 46 primary-basis rows at their exact shipped VAs** (Trial AD R190, addendum 260; was 26/45 at R180 Trial AB, 25/44 at R175; dissolved-partition ceilings: 21 (U) -> 22 (V) -> 25 excl (W) -> 26 pred (X) -> 30 pred (Y) -> 34 pred ≤6 (AC) -> 35 pred (AZ) -> 40 pred (BA) -> 41 pred (BC live) -> 43 pred (BF) -> 44 pred ≤6 (BM) -> 45 primary incl tier-3 (BT/AB)). The remaining wall is TU splitting: 94 tier1 pieces in 22 TUs sit >512 B off and 13 TUs span more than their lump (R107/R117); compile-clean host moves keep regressing at link (R119/R127).
- Ordered diagnostic harness: 165 primary-basis exact rows; the 6 filler tokens + `g_filler_anchor` are **retired at source level** (R128, addendum 186; 438-token order, maps ×2 identical); the 2 sacrificial flush tokens remain load-bearing (−5 rows if deleted).
- `make parity` (`assemble.py`) reproduces the shipped bytes today — it is a **measurement harness**, not the deliverable.

### The one hard rule — NEVER

**No reassembly cheating.** Byte parity must come from compiled source only: never NASM-transcribe or hand-write disassembly as a function's source; never place compiled/hand-made bytes into the image as if they were the product. The former Route B (NASM reassembly) was deleted at the user's request — do not resurrect it; the `asm/` tier rows were retired the same way, and the TList pair is _source-built Delphi_ (DCC32 + CB3 `SOURCE/VCL/CLASSES.PAS`), not transcription.

### Working disciplines — MUST

1. **Real gates, measured numbers.** After every source edit run `cd ci_level3 && make check` — it must end `ALL ROUTE A CHECKS PASSED`. Claim "verified/exact/done" only from output executed in the current transcript, never from memory or estimates. Links must report 0 unresolved; quote PE section raws/contents from a real parse.
2. **Persist every measured finding in the repo docs.** Findings live in `routeA_link/NOTES.md` addenda, lane reports (`FLATCLASS_DECISION.md`, `MERGE_LANE_20261209.md`, `RELOC_DIFF_20261209.md`, `SPAN_LANE_*.md`), LEDGERs (`grind_20261208/LEDGER.md`) and `GRIND_STATUS.md`. Knowledge that lives only in chat or `/tmp` scratch is lost — the `/tmp/contentshape` merge probe (a complete working shape the repo didn't know about) is the cautionary tale.
3. **Run lanes as file-isolated subagents.** Split the work into parallel lanes (content-shape, placement/link-order, reloc, exports), each with a self-contained evidence brief, non-overlapping file ownership and a report file; exactly one agent owns the canonical builds. The parent verifies gates and integrates.
4. **Read the knowledge base before attacking.** This file, the `NOTES.md` addendum tail, `FLATCLASS_DECISION.md`, the LEDGERs and `REGALLOC_PLAYBOOK.md` record traps that cost real time (resolved hosts, GO/NO-GO verdicts, BCC32 quirks, `-b-` flag). Check them before re-deriving anything; do not rediscover solved problems.

## METHODS — how this project works (read this before touching anything; written 2026-12-12 for joining LLMs)

The sections after this one are the _record_ (structs, addresses, dated updates). This section is the _method_ — what we actually do, in what order, and what has been tried and falsified. If a dated bullet below contradicts the Standing block at the top, the Standing block + NOTES addenda 191-257 + the trial cache win.

### M1. The two source tiers (do not confuse them)

- **Level 2 (`chicken_inv1_re/`, `ci_level2/`)** is a clean-room C reimplementation on a modern 32-bit GCC: 163 layout asserts, VMT-slot checks, manifest built by `ci_level2/tools/build_manifest.py`. It is the structural/ABI oracle (struct sizes, calling conventions, VMT shapes). It is **not** byte parity and never was.
- **Level 3 Route A (`ci_level3/routeA_cpp/`)** is the parity source: per-function C++ written from IDA/Hex-Rays decompiles, compiled by the _original_ BCC32 5.3, merged into `unit_*.cpp` translation units, linked by the _original_ ILINK32 against Borland's own `VCL35.LIB`/`CW32.LIB` members (`members_r78/`) and the vendored DX7 SDK (`ci_level3/toolchain/dx7sdk/`, `$DX7SDK` overrides). Rows live in `code_manifest.csv`; ABI prototypes only in `ci_api.h` (Level-2 rule applies here too — no local externs that drift).

### M2. Toolchain facts that are load-bearing

- BCC32 5.3 under Wine 9 x32, `-O2`. **Enum size:** the era IDE used `-b-`; our box has no `bcc32.cfg`, so command-line BCC32 defaults to `-b` and inflates VCL layouts by 40 B. Form TUs carry `#pragma option push -b-`; any new TU touching VCL enums needs it too (measured: TOOLCHAIN.md `-b` section, `sizeof(TForm)` 476 exact only with it).
- Link with ILINK32 **`-aa`**, never `-ap`. Entry RVA 0x1000, ImageBase 0x400000, 8 sections.
- Resources are recovered source all the way down: `res/TFORM*.dfm` → `routeA_link/dfm_encode.py` (TPF0) → `routeA_link/reswriter.py` (byte-exact BCB IDE .res writer) → `resources.res`, with `res/golden/` `--expect` tripwires. The BRC32+patch route is retired history (`mkres.py` ICON_FIX).
- The Makefile stamp step restores link-clock timestamps; the remaining `.idata` volatile heap bytes are **VOLATILE-UNRESOLVED** — do not "fix" them without explicit user approval.
- Stage-5 link order is spelled in `ci_level3/Makefile` as single-quoted per-token obj names (the other two spellings are measured dead). **Always run `routeA_cpp/build_exe.py` before linking** — `link_exact.py` prefers `objexe/` and will happily link stale objects (pass 52).

### M3. Per-row source recovery (how a function becomes byte-exact)

1. Decompile in IDA (`mcp__ida__execute_python`, Hex-Rays); resolve calling conventions from callee prologues, never from decompiler argument guesses (the AnsiString hidden-result-pointer trap in §3 is the canonical example).
2. Write the C++ body in a probe file, compile with BCC32, diff instructions (`routeA_cpp/probe/fncmp.py`; batch shape search in `probe/sweep.py`).
3. **Source-shape search over register allocation is the core skill.** Read `ci_level3/routeA_cpp/REGALLOC_PLAYBOOK.md` (122 numbered levers) _before_ sweeping. The levers that actually move BCC32 5.3: declaration/statement order, named temporaries vs value-at-use, block scope (plain block around a guard opens the EH region early — §15z, closed a four-row wall), hoisting a declaration out of a loop body (§23, deletes a spurious EH region), dead-read/self-assignment allocation anchors, `volatile`, direct global vs pointer local, comparison operand order, `++x` vs `x++`, switch type/case order. Playbook 115: `-Oc`/`-Z`/`-Oa` and TU context are inert on every game row — do not waste cycles re-measuring them.
4. Gates per row: `EQUAL(code)` and `EQUAL(norm)` (`compare_code.py` masks only call targets + in-image addresses) **and** `literal_audit.py` — the row gate is blind to _which_ `.data` literal a row references; two popup ctors once "passed" while assigning the wrong string.
5. Row length runs through the final `ret`; inter-function padding/RTTI bytes are not part of any row.
6. Coverage is audited against IDA's own function list (`routeA_cpp/COVERAGE.md`, `GRIND_STATUS.md` regenerated by `grind_status.py`). Current state: 175/175 code-tier, 12/12 byte-exact manifest, 2/2 DCU (`make dcu` rebuilds shipped `CLASSES.DCU` from CB3 `SOURCE/VCL/CLASSES.PAS` with the CB3-internal DCC32 v11 — the D3 compilers cannot parse it; gate `verify_dcu.py`), 0 asm tier. **This tier is finished; do not re-open rows.**

### M4. The honest link and how it's measured

- `cd ci_level3 && make exe` = BCC32 compile of all TUs + ILINK32 + stamp. `make check` must end `ALL ROUTE A CHECKS PASSED`. `link_exact.py --nostub` must report 0 (no stub TUs remain; every symbol is ours or Borland's).
- Measurement (`routeA_link/r131/measure.py` + `census.py`): **whole-diff** = byte count differing from shipped; **census** = name→VA vs shipped VA, reported on two bases — _primary_ (tier-1+3, incl. the tier-3 `Exception` dtor pseudo-instance seated at its min-VA) and _export-only_. Always report both bases and the exact gained/lost name sets.
- A landing requires: exact 417,280 B, 0 unresolved, section raws exact, `make check` green, and the sha **reproduced twice** (incremental + tds-deleted full link). Save the candidate census JSON _before_ reverting anything.
- `make parity` (`routeA_exe/assemble.py --bind-foreign-eh`) and `make ordered` (`objpfx/order.txt`) reproduce the shipped bytes by _placing_ compiled bodies into the reference image. They are **measurement harnesses proving row content, not the deliverable** — never book their output as link progress. (The 6 filler tokens + `g_filler_anchor` were retired at source level in R128; the 2 sacrificial flush tokens exist only in the ordered harness and are load-bearing there.)

### M5. Simulator-first search (R131 onward — the current grind engine)

Tools live in `routeA_link/r131/` (`measure.py`, `census.py`, `byte_locate.py`, `trials.py` + `trial_cache.json`/`trial_log.jsonl`). Protocol, in order:

1. **Baseline gate:** relink/reproduce the anchor twice; census + whole-diff recorded in `rNNN/BASELINE.md`.
2. **Simulator recalibration per emission:** the R107 ILINK emission simulator is recalibrated on the _current_ map/objects (per-TU trims/COMDEF from the link map). Validation is mandatory and binary: stock mode must reproduce the live census **names exactly, mismatch 0** (ΣAbs recorded). If a split degrades unchanged TUs' trims, use **hybrid calibration** (anchor trims for unchanged TUs — Lane R method); a depressed sim anchor silently corrupts searches (R138 lesson).
3. **Fast scorer validation:** before any census, the fast scorer must agree with full `search.score` on the anchor + _all_ depth-1 orders + 500 seeded random walks, 0 mismatches. State evals/sec and projected time.
4. **Searches** (all synchronous in-lane; no detached/background processes at lane return):
    - _Exhaustive depth-2_ (≤2 reloc/swap from anchor order; full scope declared with token count + distinct-order count + elapsed). Report `max_pred`/`max_excl`, count of orders above anchor, and per-piece seating counts (which orders seat each target piece, closest led).
    - _Distance-capped anneal ≤6_ (hard LIS-distance cap from anchor order, descriptor-verified): seeds = anchor + piece-seating orders from the depth-2 census (LIS-recomputed, filtered ≤6) + cheapest pred-anchor orders + ≥12 random ≤6 walks; objective pred-live desc, tie ΣAbs asc; **every** reported order full-rescored. Report best by distance band (0–2 / 3–4 / 5–6).
    - _Far anneals (>6)_ were explored R146–R159 (cap-12, corrected shift rules v1/v2/v3 fitting 1134/1134 and 1296/1296 canonical points) and **falsified as a path**: ≥10 relocs fail live with a uniform +4 pitch miss in wt (Trial K/M/N canonical collapses 0/23/5 seats). The transfer law is: **≤6 relocs transfer byte-exact (validated at every anchor since Trial F); ≥10 do not.** Wt whole-diff _signs_ never transfer (Trial O: wt −4.4k → canonical +2,987); wt _seats_ at ≤6 do. Canonical link is always the final evidence.
5. **Scoped GO (Lane B, R131):** the sim is trusted as a seating predictor/veto for pure order moves on the exact order scored. It is **not** a whole-diff certifier (magnitudes off 2.6×–127×) and is blind to content moves — content candidates must be built in a worktree and linked there first.

### M6. TU splitting / dissolution (the only lever that has beaten the order ceiling)

- **Boundary evidence first, never taste:** span-vs-lump census (TU whose shipped rows span more than its linked lump), shipped `.data` pool clusters, VMT runs, `byte_locate.py`. Lane A (R131) re-derived the target list; ~35 candidates were rejected on that evidence alone.
- **Construction (verbatim discipline):** new TU = donor prelude lines verbatim (incl. the `apidecl.h` anchor) + `#include "<row>.cpp"`; donor loses only that include. Preludes must be **vehicle-free** (the `GfxPullDiHost` vehicle costs +132 B .text / +1,024 B raw bucket if copied — Lane J lesson). Lane scripts (`apply_split.py`, `apply_order.py`, `compile_tu.sh`) are kept in each lane dir; compile round-0 is expected — any fix round is recorded with its exact lines. **No row-body edits** to make a split compile without recording why.
- **Dissolution** = all clusters of a TU split simultaneously, placed as a contiguous block at the donor's B1 slot (never VA-sorted: VA order destroys the seated phase — Lanes K/P). Initial block-order census cost is decomposed per leg (combined splits must be checked for separable/additive ΔΣ — BZ verified additivity exactly).
- Measured gain patterns, complete list: direct seating at block order (sounds-ctor split, particlesx split), depth-2 composition after dissolution (game1x SC trio +3, conv565 singleton +1 net). Everything else tried (entity, form1 −4, main_c, surfload, player, tlist3, gx, formcd, sounds-singleton, assets, progbar, log_write leg) is seat-neutral at block order and caps at the anchor under depth-2 + anneal ≤6. **Check the trial cache before re-proposing any split.**

### M7. Shadow (VMT slot) method

- Shadowing = `#include "uvelnode_u.hpp"` in the _first-emitter_ TU only, so that TU's `@Class@3@` record wins the COMDAT race with the stub slot. Emitter map = PUBDEF scan of `objexe/*.obj` in link order. **form1 must never be shadowed for `@UveListOwner@3`** (breaks Messenger/Background, R124 §2.3) — relocate the next emitter's token before form1 instead.
- Verify by dumping the VMT records: slot count must go 1→2, slot1 VA must equal the stub/`EntityList_Update` VA from the candidate map, all other records' counts unchanged, `.data` content +8 exactly. Seats are measured separately — a fired slot that collapses seats is a REJECT with the mechanism banked (R188).

### M8. Lane workflow (how parallel work is organized)

- Lanes are **file-isolated subagents** with a self-contained brief, non-overlapping write ownership (`routeA_link/rNNN/laneXX/` only), and a `verdicts.json` + `REPORT.md` deliverable with per-leg verdicts.
- Build lanes run in a fresh worktree `/tmp/opencode/rNNNXX_wt` with its **own Wine prefix**, symlinked toolchain, copied `members_r78/` with `.stamp` touched. Lanes never edit/link/build canonical; exactly one agent (the parent) owns canonical builds, live-verifies every landing, integrates, and commits.
- Lane contract: baseline gate first (wt census + sim validated, else stop and report); constructions verbatim from cited lane scripts where applicable; breakage >30 min → stop + report partial. Sim-only lanes read wt artifacts read-only and state provenance if the wt was wiped.
- **Trial cache discipline:** every candidate gets a `trials.py record` cell (name, kind, lane, status, stage, reason) whether it lands or not — 113 cells at this writing. Terminal REJECTs (sim_exhausted / wt_seats / compile) are not re-trialed without new evidence named in the record.

### M9. Land rule (pre-registered in each round's PLAN.md before any trial)

Land iff, canonically: **(leg-1)** primary seats strictly up (both bases reported; the export floor history is 11 and divergences like Trial L's 20→18 export must be recorded, not hidden), contents held; **or (leg-2)** whole-diff strictly down with seats held. Seat gains outrank whole-diff (precedents: R129 kept +8,761 for seats; Trial F +5,611 for +3/+3; Trial P +3,607 for +1/+1). Small-|ΔΣ| leg-2 trials are coin flips (series: 4 lands / 10 — R −1,170, X −104, Y −488, B1 −10 vs fails up to +564) and are deprioritized unless |ΔΣ| ≥ ~50k or a split construction justifies it. Failures are reverted and the anchor sha re-verified before the next round.

### M10. Traps that cost real cycles (all measured — do not rediscover)

- Stale `objexe/` objects if you skip `build_exe.py`; ILINK path-keyed COMDAT hash flips make wt and canonical emission differ at far permutations (the Trial M mechanism).
- Sim ΔΣ magnitude does **not** predict live whole-diff sign for seats-held moves (Trials C/D/AC). Scan-position ΔΣ drifts on final recal (Lane J4) — always final-recal.
- Duplicate-comdat races can ship stub bodies where shipped has real ones, invisible to every row gate (R124 r3 found 8; check census _names_, not just counts).
- Trim/travel effects: moving one token shifts lib-interleave pitches downstream; the sim's trim terms are why ≤6 transfers and far orders don't.
- `-b-` enum flag; `virtual X()` without deleting `void *vmt` shifts fields +4; derived classes must redeclare overrides; `Egg::Update` ebx wall — playbook levers before member conversion.
- `/tmp` worktrees may be wiped between sessions; durable evidence is in-repo under `routeA_link/r*/`. Wine prefix copies are huge — reuse one prefix per lane and clean up finished lanes' prefixes.

### M11. Current fronts (2026-12-12) and reading order

- **Open:** R191+ order search at the Trial-AD anchor (46/28, slots fired — any landing order must preserve wave-before-form1 + plain-emitter-after-entpart constraints); remaining unsplit TUs (unit_rtl far trio, unit_form1y, unit_ufmdtor/uvefm, eng_sprite remainder, form2, unit_main_b/d, unit_mainwin remainder); `.data` −44 / `.reloc` −28 pool-grouping gap; `.idata` content −2 delta introduced at Trial AD (investigate) and stamp extension (needs explicit user sign-off). Order search was exhausted at pre-AD partitions (≤2 exhaustive + ≤6 anneal + ≤12 corrected all capped at their anchors) — new gains must come from splits or content shape.
- **Honest ETA:** months of continuous rounds, no guarantee; the last seat gain was R180 and R181–R189 gained none. Anyone promising a date is guessing.
- **Reading order for a joining LLM:** this file (Standing → METHODS → §0.5/§0.6 history) → `routeA_link/NOTES.md` addenda 191–257 → latest `routeA_link/rNNN/PLAN.md`+`BASELINE.md` → `routeA_cpp/REGALLOC_PLAYBOOK.md` (only if touching rows) → `FLATCLASS_DECISION.md` + `MERGE_LANE_20261209.md`/`RELOC_DIFF_20261209.md` (only if touching class/content shape). Then check the trial cache.

## 0. Level 2 status (2026-11-24)

**Level 2 PASS** for structural/ABI parity. Full report: `ci_level2/LEVEL2_REPORT.md`.
Results: 0 errors / 0 warnings on a clean 32-bit build; 163 compile-time layout
asserts; 87/87 non-RTL game-range functions implemented; 179 C definitions map
1:1 to IDA addresses; full link with no unresolved symbols; VMT slot check OK.

ABI rules now in force:

- Put every prototype in `chicken_inv1_re/ci_api.h`; do not add local `extern`
  prototypes in `.c` files (they drift). `game_entities.h` is now an address
  index only.
- Game/engine functions are `cdecl` (verified per disassembly). VCL form
  callbacks, `Sprite_Get`, and `TList_*` use `CI_REGISTER`
  (`__attribute__((regparm(3)))` = Delphi `register`). `WinMain` is stdcall;
  COM and TStream calls use explicit `__stdcall`/`__fastcall` casts.
- `rand32()` (`sub_444F68`) is the Delphi RandSeed LCG and takes **no**
  arguments. It is not an allocator: every entity/particle allocation must use
  `HeapAllocWrap(size)` with the size from the decompile.
- Corrected layouts (asserted): `UveInput` 0x264 (keys +68, prev +324),
  `HudText` 0x34 (blink +44/+48), `UveDX` 0x9C, `Director`/`EnemyMgr`/`SysData`
  0x58, `World` 0x9C, `ParticleSys` 0x2344. Do not reintroduce the stale IDA
  sizes for these.
- `World_ctor` @0x407808 is implemented in `game_world.c`; `Surface_ctor/dtor`,
  `Surface_AttachBackClipper`, `Surface_FillKeyed` are in `uve_surface.c`.
- Behavioral outlines (ABI exact, bodies partial): `Assets_LoadAll`, `Intro_Play`,
  `UveDX_HResultToString`, `Surface_AttachClipper`, DirectX execution paths.
  These are Level 1/behavioral work, not Level 2 gaps.

## 0.5 Level 3 — the parity tiers; Route A is C++Builder 3 (Route B, the NASM reassembly, is deleted — history only)

### Current Route A coverage (authoritative — re-measured 2026-12-08)

`cd ci_level3/routeA_cpp && ./check.sh` (or `cd ci_level3 && make check`) →
`ALL ROUTE A CHECKS PASSED`, and it reports:

- **code tier 175/175** instruction-exact rows, **every one also `EQUAL(norm)`**
  (`compare_code.py` masks only call targets and in-image addresses);
- **byte-exact manifest rows 12/12** (`verify.py`: PingPong, State*Set/State_Tick,
  List*\*, Timer1Timer, TForm1_FormClose, Sound_IsPlaying, UveInput_edge,
  Animator_Convert565 — all C++-source rows);
- **source-built DCU tier 2/2** (`verify_dcu.py`, the TList pair @0x43354C/0x433578):
  the `make dcu` stage rebuilds the whole shipped `LIB/OBJ/CLASSES.DCU` from
  Borland's own `SOURCE/VCL/CLASSES.PAS` with the CB3-internal DCC32 ("Delphi for
  Win32 Version 11.0", BCBDCC40.DLL) — the same build that produced the shipped
  DCU, reproduced except its 8 volatile header bytes (creation datetime + session
  hash); `TList::Add` is byte-exact, the dtor equal-masked (3 rel32 call targets).
  Recipe + evidence: `routeA_cpp/DCC32_TLIST.md`. The exe link keeps taking the
  VCL35.LIB members, which the gate proves byte-equal to the source-built ones;
- **asm tier 0** — retired on this branch: `asm/`, `build_asm.sh`,
  `verify_asm*.py` and `asm_norm_manifest.csv` were removed with the merged-TU
  work; the TList rows it used to carry are the DCU tier above. The
  FFMT trio (`FLOATTOTEXT`/`FLOATTODECIMAL`/`TEXTTOFLOAT`, `{$L FFMT.OBJ}`
  hand-written assembler in `SYSUTILS.PAS`) and the other RTL-region rows are
  unbooked on this branch — library code the game only calls, per COVERAGE.md's
  expected split (Borland's own `SOURCE/VCL/FFMT.ASM` remains in the toolchain
  if they are ever re-booked);
- `sem_manifest.csv` is **empty** (the last sem row, `Player_DamageAndKill`, is
  code-tier); `GRIND_STATUS.md` is regenerated by `python3 grind_status.py`.

In the `ci_level2` 168-function scope that is **79,498 / 79,577 bytes = 99.90 %** code-tier
(C++ source) and **79,577 / 79,577 = 100.00 % at some tier** - there is no untiered row left, and
**no game or engine row is open**. The whole game band `0x401000-0x40E354` is
**48,687 / 48,687 bytes = 100.00 %** code tier. The two Delphi-compiled
`TList` methods below are **source-built DCU tier** since 2026-12-08
(`make dcu` → `objdcu/Classes.dcu`, gated by `verify_dcu.py` inside
`make check`). What is left in the whole project, and why:

| addr          | size           | row                                                                     | state                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                |
| ------------- | -------------- | ----------------------------------------------------------------------- | -------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------- |
| 0x43354C      | 43             | `@Classes@TList@$bdtr$qqrv`                                             | **source-built DCU tier**: rebuilt from the CB3 snapshot `SOURCE/VCL/CLASSES.PAS` by the CB3-internal `BIN/DCC32.EXE` ("Delphi for Win32 **Version 11.0**", `BCBDCC40.DLL` — a D4-lineage core; the D3.0/3.01 v10.0 compilers cannot even parse the CB3 source, whose `procedure Clear; dynamic;` is the shape-defining keyword vs 3.01's plain `Clear`). C++ provably cannot make this row (an empty `~TList()` costs 18 insns vs the binary's 17). Gate: `verify_dcu.py` — equal-masked vs the exe row (31 fixed + 3 rel32 call targets = `System._BeforeDestruction/_CallDynaInst/_ClassDestroy`); the build reproduces the **entire shipped CLASSES.DCU except 8 volatile header bytes** (creation datetime + session hash). Recipe: `routeA_cpp/DCC32_TLIST.md` |
| 0x433578      | 36             | `@Classes@TList@Add$qqrpv`                                              | **source-built DCU tier, byte-exact** — same DCC32 v11.0 + CB3 CLASSES.PAS recipe; zero fixups so DCU bytes == linked bytes (sha256 of the 36 B: `984eb09e…f34a2b36`); gated by `verify_dcu.py`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |
| 0x40111C      | 75             | `@SysInit@_16393`                                                       | `SYSINIT.PAS:183` `InitializeModule`, byte-identical in `LIB/OBJ/SYSINIT.OBJ`; BCC32 reaches 20/21 insns                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                             |
| 0x401168      | 30             | `@SysInit@_16394`                                                       | `SYSINIT.PAS:193` `UninitializeModule`, byte-identical in `SYSINIT.OBJ`                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                              |
| 0x401000 etc. | 86+155+47+46+8 | `start`, `Rtl_ExeInit`, `Rtl_ExitProcs`, `Rtl_GuardInc`, `Rtl_GuardDec` | toolchain-provided: `C0NT.ASM` (`tasm32 /m2 /mx` reproduces `C0W32.OBJ` record-for-record) and `SYSINIT.PAS` (`VclInit`/`VclExit`/`Finalization`/`initialization` rebuild byte-identically with DCC32). asm tier, cannot be code tier: the bodies embed exe-absolute `.data`/`.bss` operands                                                                                                                                                                                                                                                                                                                                                                                                                                                                         |
| 0x43AD4C      | 57             | `CalInfoEnumProc`                                                       | FLIRT name for `SYSUTILS.PAS:5040` `EnumEraNames` (nested `stdcall`); rebuilding `SYSUTILS.PAS` with DCC32 gives 57/57 identical bytes; C++ reaches 22/24 insns                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                                      |

Levers that closed the last batch, in `ci_level3/routeA_cpp/REGALLOC_PLAYBOOK.md`:
**112** (a virtual call whose object is an _assignment expression_ gets a destructive vtable
load and does not advance the scratch ring), **113** (the toolchain ships the RTL C/C++ sources
in `SOURCE/RTL/`; and BCC32 silently drops `__declspec(dllexport)` in any TU containing `asm`,
so write hand-written blocks as `__emit__`), **114** (`TList::TList` is _not_ library code - it is
the HPP-generated inline ctor, closed by `new TList`), **115** (`-Oc`/`-Z`/`-Oa` and TU context
are inert on every game row), **122** (the last engine row needed ONE inline helper per sprite
computing centre _and_ radius, plus 2-int aggregates for the frame) and **123** (its tail needed the
squared distance as its own statement _before_ the max statement, because a `?:`-select compiles to
branches and cannot be scheduled across). 121a's "not attainable" conclusion is superseded by 121b.

**Byte parity comes from the C++ source.** Full-file SHA-256 matches the original
exactly (`a9a2d28d527d6a2d1153223e4e41ea75cc24eecacb46f57bd29623fecf2db905`) **via the assemble.py parity harness only (measurement harness — see METHODS M4; the honest-link sha at the current anchor is in the Standing block, not this value)**:
`ci_level3/routeA_cpp/` compiles all 179 rows with Borland C++ 5.3 and
`python3 ci_level3/routeA_exe/assemble.py --bind-foreign-eh` places those compiled
bodies into the image. The former **Route B** NASM reassembly (`reasm/`, its
generator tools and `BYTE_PARITY.md`) has been **deleted at the user's request** --
it was assembly transcription, not source; `git log -- ci_level3/reasm` reaches it.

- Non-code sections, headers, resources and the 2,412 Borland library functions
  are still taken from the reference image / `VCL35.LIB`/`CW32.LIB`, exactly as the
  2002 link took them.
- **Route A status (measured 2026-11-28).** `cd ci_level3/routeA_cpp && ./check.sh`
  -> `ALL ROUTE A CHECKS PASSED`, **179/179** rows `EQUAL(code)` _and_ `EQUAL(norm)`.
  The **linked** exe (`routeA_link/link_exact.py`, i.e. a real ILINK32 link of our
  168 TUs + the shipped libs, no assembly) is now 1,024 bytes from the shipped file:

    | section  |    ours | shipped |  delta |
    | -------- | ------: | ------: | -----: |
    | `.text`  | 310,272 | 310,784 |   -512 |
    | `.data`  |  58,880 |  57,856 | +1,024 |
    | `.idata` |   8,192 |   8,192 |      0 |
    | `.edata` |   2,048 |   1,536 |   +512 |
    | `.rsrc`  |  14,336 |  14,336 |      0 |
    | `.reloc` |  22,528 |  22,016 |   +512 |
    | file     | 418,816 | 417,280 | +1,536 |

    Virtual sizes match in every section, and **no row is exported** any more: the
    classes' vtables reference them (see `routeA_link/NOTES.md` passes 40-52).

- **What is left, after the form-tier integration (2026-12-08):** the linked
  exe's `.edata` now matches the shipped export name-set exactly (15 names,
  1,536 B; the remaining `.edata` byte diffs are export _address_ slots).
  The residual `.text` +1,536 / `.data` +512 / `.reloc` +512 / file +2,560
  breaks into three measured lanes (see `routeA_cpp/FORM_UNITS.md`):
    1. ~~`sizeof(TForm)` 516-vs-476~~ **RESOLVED (2026-12-08): it was never a
       header revision — it is BCC32's `-b`/`-b-` enum-size flag.** The era
       IDE built with `-b-` (Borland's own shipped `.bpr` CFLAG1); our box
       has no `bcc32.cfg` (the ISO never ran its installer), so command-line
       compiles defaulted to `-b` and inflated the VCL layouts by 40 B. The
       form TUs now carry `#pragma option push -b-`; the published RTTI word
       is 476/476 byte-identical to shipped. See TOOLCHAIN.md's `-b` section.
    2. ~~the unit_ui literal pads~~ **CLOSED (2026-12-09, `content-shape-grind`):
       the shipped's hiscores rows and World_ctor belong to the UI pool
       module (pool evidence) — the HST hunk and World_ctor moved to
       unit_ui.cpp, the pads deleted; the linked exe's literal multiset is
       now EXACTLY the shipped's. See NOTES addendum 14.**
    3. the class-record tail shape — **resolved, not removable**: the tpidc
       records are BCC32's per-virtual-dtor member-destruction tables,
       present on both sides; the real residue is the "X@3" DCU-compat
       records our intermediate helper-views emit (FLATCLASS NO-GO list)
       plus the FLATCLASS dtor flank (~440 B, which — with lane 2's -68 B —
       would close the .data +512 exactly). The one-module Unit1 merge that
       reproduces the shipped's tail is blocked only by intro_play.cpp's
       `Form1::Intro_Play()` member definition (BCC32 5.3 pre-ISO qualified
       lookup) — see NOTES addendum 14. Plus pure placement (NOTES
       addendum 13: the @$xt rider deficit, now `rider-span-grind`'s lane).
       Plus the xx-registry byte before the startup blob (`'E'` vs `'='`).
       The branch's filler-anchor scaffolding is our own placement harness, not
       original content — it must be out of the final honest portfolio.
- **2026-12-09 update — HISTORY, superseded by the Standing block + METHODS above + addenda 191-257; kept for the traps/lessons it records:** (five-lane session, NOTES addenda 15-16 + the lane reports
  `routeA_link/{MERGE_LANE,RELOC_DIFF,SPAN_LANE}_20261209.md` — read those for
  the measured detail):** (1) the one-module Unit1 merge LANDED gate-green
  (the `Form1` shadowing wall solved by moving `#include "form1.h"` below the
  row body) — a measured pure re-bucketing; (2) `.reloc`'s real deficit is
  +156 B content, not pass-48's 12 B — the intermediate-view rider package was
  the close; (3) placement best is **10/165 exact p4**
  (`orders/span_best_20261209.txt`, installed at `objpfx/order.txt`; `make
ordered` reproduces it — the recipe needs the stage-5 single-quoted per-token
  obj form, both other spellings are measured dead); (4) `.edata` closed to the
  EXACT shipped multiset 23/15 (`ROUTEA_DLLPROBE` guard on the probe-side
  ansi-ctor export trigger); (5) r3 found **8 OMF duplicate-comdat races
  shipping 1,793 B of STUBS where the shipped has real bodies — invisible to
  every gate**; r4 fixed 7 (incl. Sound_PlayAt being a 5-B no-op and
  Timer1Timer an infinite-recursion name-capture; SurfaceChain_dtor deferred,
  needs a +~300 .data hunk); (6) r5's **layout-clone alias\*\* (keep every vptr
  store, swap which existing class fills the level — the shipped chains
  through ONE record triple 0x4506A8/0x4506B8/0x450644) killed 7 more
  ours-only records: `.data` content 58,011 (−155 to the bucket, blocked),
  `.text` +1,536 WITH the real bodies (function bytes now −173 vs shipped;
  the whole delta is the non-function gap +1,709), `.reloc` −44 content to go.
  Shipped RTTI names measured: StateBase (= our RState), Surface,
  UveFileManager, SurfaceChain. Remaining: the −155 .data residue, the .text
  non-function gap (RTTI/padding/thunks — ours 45 vs shipped 42 named),
  the 0x4D000 .reloc block (merges when .text fits), the registry byte
  'E' vs '=', the placement ladder on the new emission.
- **2026-12-09 addendum 21 update:** mergelane R8 landed — the three
  implicit-dtor flattens (Messenger/Sprite/HighScoreEditor, −28 `.data`
  each), the StateBase/RandStateX mirror merge (−24 `.data`, −120 `.text`;
  grow StateBase to 4 fields, delete RandStateX + GameController::f2c),
  C3/C4 harness exits + C6A trim, and the **Chain merge LANDED**
  (SurfaceChain unified, 219 B dtor placed — last unplaced shipped row;
  `.data` content 57,763, raw EXACT; `.text` content delta +220 is the
  merge's own parity mass). Honest link stays 417,792 (+512 single
  `.text` raw bucket). Ordered recalibrated by spanlane R6 on the R8
  emission: **30/169 exact p13** (official = true; R8's C4 exit removed
  the mis-bound `_Sound_PlayAt` alias) — pad24c also retired via anchor
  removal, SPA/SW merged into the `w_spasw` span module (ILINK's
  path-keyed hash flips adjacent single-comdat pairs by absolute path);
  SurfaceChain trio exact placement is NO-GO (merged-TU
  inseparable, Region-A reconstruction). R9: **P1–P6 landed** (−152
  `.text` content, gate-green; file still +512) — UveBase/UveListOwner
  implicit-dtor flattens, SurfList::Add/Get exits, EntityList/Animator
  wrapper exits, clsTmr/clsMmo deletion; **P7 landed** after the masker
  fix (`clsA/clsB` inline → **file-size EXACT 417,280**, all section raws
  exact; Capstone boundary-accurate masking, addendum 24).
- **2026-12-09 addendum 17-57 update — HISTORY (ordered-harness numbers below describe the `make ordered` measurement harness, not the canonical honest link; canonical standing is 45/26 at the top of this file):** placement best is now **166/171 exact
  p88** via spanlane R4–R13 (form_paint displacement, early cluster,
  featherburst band, Region-A Classes relocation — the 26,811 B Classes
  token moved to the end stays put, measured; shipped Classes unit lives
  at 0x432000–0x43868C — Region-C/D seating: SurfaceChain trio exact
  via separable per-function variants scctorx/scdtorx/scloadx; Timer +
  Surface bands seated incl. SpriteBlt by plain token move and
  Timer_InitGlobal anchored out of GC; Region-C hole seated incl.
  Heap_FreeIfFlag anchored, DelaySprite/TForm2 exact, pad144f stub chain)
  (`orders/span_best_20261209_r15.txt`, installed at `objpfx/order.txt`;
  canonical `make ordered` reproduces it twice with byte-identical maps).
  The ff7 strips (final lists in SPAN_R15 §8.3 + R14 §8.3 as regenerated;
  seg1-only; re-derive inventories after every content merge)
  MUST re-run after every `build_pfx.py --force`. Pads retired by anchor
  removal: pad244/pad498/pad24c/pad17f/pad92/pad144f. Hole pads ZERO since
  R14 (addendum 55: pad172/pad80u/paddgap/pad78a/pad61a/pad23a/pad29a seated
  by real variants incl. synthesized EH funclets; 286 → 0 int3).
  Remaining ordered scaffolding: 6 fillers only (2,173 B; fund nothing at
  current cursors, DIST_R10 §2) + 2 sacrificial flush tokens + tail roots
  (full inventory: `routeA_link/PLACEHOLDERS_20261209.md`).
  HiscoreState seam seated exact in R12 (hsdesc descriptor variant +
  DCU anchor; addendum 42).
  Scaffolding exit + residual ledger: `AUDIT_R1_20261209.md` (`.idata`
  TS/FwdChain fields VOLATILE-UNRESOLVED, ≤72 B; parent-verified
  post-stamp deterministic, addendum 20).
- **Traps that cost a cycle each, all measured:** adding `virtual X()` _without_
  deleting the explicit `void *vmt` field shifts every later field by 4 (pass 49);
  a derived class must declare the override itself (pass 50); some bodies need
  playbook levers before becoming members (`Egg::Update` fails on the ebx wall,
  pass 50); and `link_exact.py` prefers `objexe/`, so **run
  `routeA_cpp/build_exe.py` before linking** or you measure stale objects (pass 52).
- `.data` ordering tooling lives in `routeA_link/`: `objdata.py` (module `_DATA`
  bytes), `blockfit.py` (`keys` / `order` / `score`), `layout.py`, `incr.py`,
  `align.py`, `fill.py`, `dtool.py`, `link_order.py` (pass 51). The order is **free**
  since pass 62 (the last two conflicting class declarations were unified); `fill.py`
  puts the pool at `.data+0x40C` against the shipped `0x414`, and `align.py` proves
  the residual is **`_DATA` DWORD-alignment**, not order (pass 63).
- `routeA_cpp/literal_audit.py` checks the one dimension the row gate cannot see: the
  literals each row references. `compare_code.py` masks every `imm32` into `.data`,
  so a row can reference a different string and still pass. 179/179 identical after
  passes 66-67; the four left are `Boss_TakeDamage` (`"points!"`), `Player_TakeHit`,
  `LoadHiscores_HST` and `_TForm1_FormActivate` (each missing
  `" the chicken invaders internet high score tables!"`). Re-scan a suspicious row at
  1-character resolution - two popup ctors turned out to assign empty literals, not
  the invented text we had.
- **Compiler corrected:** the game is a **Borland C++Builder 3 / Borland C++
  5.3** application, not Delphi. VCL/RTL is Delphi 3-era, but the binary
  contains `__CPPexceptionList`, `___CPPdebugHook`, `std::bad_alloc`,
  `type_info`, `xx.cpp`, `_rw_*`, and the Borland C++ 1998 copyright string.
  See `ci_level3/COMPILER_FINGERPRINT.md`.
- Route A toolchain is **present and working**: C++Builder 3 Professional
  extracted to `ci_level3/toolchain/cppbuilder3/`; `BCC32.EXE` reports
  "Borland C++ 5.3 for Win32". Under Wine 9 x32, with `-O2`, the reconstructed
  C++ `PingPong` is **64/64 bytes exact**, `State_Set` **28/28 including
  padding**, `State_Tick` **44/44**, `Player_CountActive` **32/32**, and
  `List_Count` **26/26**, `List_InsertAfter` **42/42**, `Timer1Timer`
  **14/14**, `FormClose` **1/1**, and `Sound_IsPlaying` **56/56** (C++).
  `List_Append` is now **byte-exact from C++** as well (`list_append.cpp`,
  `manifest.csv`): the winning shape has NO `return` on the fall-through path,
  one `return L` in the last branch, a chained `head = tail = N` and two separate
  node zeroes. `List_Remove` is still exact only as **pure TASM assembly**
  (`asm/list_primitives.asm`, `verify_asm.py`); its C++ body is in
  `list_remove.cpp` and matches 34/36 instructions. `Sound_PlayAt` is exact in
  `asm/sound_playat.asm`; its C++ body (`pending/sound_playat.cpp`) is a
  **member function** of the app class and matches 40/62;
  `UveInput_edge` is now byte-exact from C++ (`uveinput_edge.cpp`) and remains
  an exact TASM oracle in `asm/uve_small.asm`; `Animator_Convert565` is exact
  in `asm/uve_small.asm`;
  `Sound_IsPlaying` is also still exact there as an independent assembly oracle.
  The earlier claim that BCC32 cannot reproduce the original register allocation
  was a source-shape error; BCC32 4.52/5.0/5.3/5.5.1/5.6 all match the recovered
  source. See `ci_level3/routeA_cpp/COMPILER_RESEARCH.md`.
  The long list of C++ entries below (`FallingDebris_Update`..`HudMsg_Set` plus
  the entity constructors `@Star@`..`@Missile@`, `UveInput_waitRelease` and
  `Surface_ProbeColorKey`) is history: the current count is **173/173** rows,
  re-measured in the coverage block above, and every one of them is
  instruction-exact with only link addresses normalized. That is a link-layout
  gap, not a source gap.
  `UveInput_waitRelease` needed an _allocation anchor_, not a different
  expression: the loop body must re-read the `released` flag (a dead
  `bool still = released;` or `else released = released;`) or BCC32 spends
  `edi` on `this` and `esi` on the loop index. Two levers that do move BCC32
  5.3: (a) `if (bool e = A && !B)` pins the materialised bool to `dl`
  (`test dl,dl`), while `bool e = A && !B; if (e)` gives the extra
  `mov eax,edx / test al,al`; (b) the dead-read/self-assignment anchor above.
  See `REGALLOC_PLAYBOOK.md` §8 and `probe/sweep.py` (batch source-shape
  search) + `probe/fncmp.py` (aligned instruction diff).
  The UVE/DirectX tier is now built against the **DirectX 7 SDK headers**
  (`ci_level3/routeA_cpp/DX_SDK.md`; the SDK is **vendored at
  `ci_level3/toolchain/dx7sdk/`** — include/, lib/, license/ copied from the
  old removable-drive install, see its README.md — and every default in the
  build points there; `$DX7SDK` still overrides). `dxslots.py` +
  `dx_slots.json` hold the authoritative COM slot
  tables — note IDirectDraw4 0x64 is `RestoreAllSurfaces`, NOT
  `TestCooperativeLevel` (0x68); `UveDX_frame` calls the former.
  `Surface_ProbeColorKey` @0x410410 is exact (`surface_probecolor.cpp`): the
  deltas were `while ((hr = Lock(...)) == DDERR_WASSTILLDRAWING) ;`,
  `unsigned bpp` (jae), and `old` declared before `dc` with `key` first (edi).
  External reference material with URLs and licence notes (the Borland
  C++/C++Builder archive https://github.com/earthsiege2/borland-cpp-ide, the
  DX7 SDK, the RE write-ups) lives in `ci_level3/routeA_cpp/CREDITS.md`; the
  EH research that relies on it is `ci_level3/routeA_cpp/EH_FRAMES.md`.
  `ProgressBar_Draw`, `Timer_NowGlobal`, `UveDX_wait`,
  `Timer_Elapsed`, `Timer_SlotInit`, `FrameLimiter_Wait` and
  `SurfaceChain_setAnchorAll`, `Surface_FillKeyed`, `UveInput_setPos`,
  `UveInput_waitPress`, `Viewport_ResetToFull`, `ThreadLocal_Init` and
  `HandlerRoutine`, `Surface_SetColorKey`, `DivingEnemy_Update`,
  `UveSoundSys_create`, `UveInput_create`, `PlayerCollide_Bullets`,
  `PlayerCollide_Enemies`, `List_Clear`, `EntityList_Update`, `Timer_NowMs`,
  `Surface_AttachClipper` and `SurfaceChain_relink` are **EQUAL(norm)** matches
  (the last twenty-four are now supported by recovered C++ sources in
  `progressbar.cpp`, `timer_*.cpp`, `surfacechain.cpp`, `surface_fill.cpp`,
  `uveinput.cpp`, `viewport.cpp`, `threadlocal.cpp`, `handler.cpp`,
  `surface_setcolorkey.cpp`, `diving.cpp`, `uvesoundsys.cpp`,
  `uveinput_create.cpp`, `collide_bullets.cpp`, `collide_enemies.cpp`,
  `list_clear.cpp`, `entitylist_update.cpp`, `surface_attachclipper.cpp` and
  `surfacechain_relink.cpp`);
  `PlayerCollide_Bullets`, `PlayerCollide_Enemies`, `EggDrop_ctor`, `Star_ctor`, `DivingEnemy_ctor`, `GiftBox_ctor`,
  `DriftDebris_ctor`, `FeatherBurst_ctor`, `PlayerBullet_ctor`, and
  `PlayerShip_ctor` are also **EQUAL(norm)** as hand-written/generated assembly;
  the six largest targets (`UveDX_HResultToString`, `Assets_LoadAll`,
  `Director_Update`, `Intro_Play`, `HelpOverlay_Update`, `Player_Update`) are
  **EQUAL(norm)** via generated assembly with instruction-aware call masking;
  a second batch (`HiscoreEntry_Tick`, `World_ctor`, `Input_ctor`,
  `_TForm1_FormPaint`, `Chicken_Update`, `UveDX_ctor`, `SurfaceChain_load`,
  `Boss_TakeDamage`, `UveSound_LoadWav`, `Surface_LoadFile`, `Animator_Process`,
  `Surface_LoadBMP`, `Font_ctor`, `HomingMissile_Update`, `Diver_Update`) is
  also **EQUAL(norm)** in `asm/big_funcs2.asm`; a third 30-function batch is
  **EQUAL(norm)** in `asm/big_funcs3.asm`; a fourth batch covers the remaining
  89 plain game/UVE functions in `asm/big_funcs4.asm`. **Measured split**
  (recounted from the manifests, not from memory):
  **151 code-tier rows / 78,578 bytes**, every one both EQUAL(code) and EQUAL(norm);
  **9 asm-tier rows / 1,119 bytes**; no address appears in both, so the union is
  **161 functions / 79,745 bytes**, plus 1 sem-tier row (`Player_DamageAndKill`, 48 B:
  one scratch-register notch in the virtual dispatch) and 1 dependency-closure row.
  **No game or engine function is left**: `Sprite_hit` @0x4151B0 (364 B) closed at
  code tier (141/141, playbook 122/123). Every row in the manifests is C++ except the
  Delphi/assembler rows of the VCL and CRT (`start`, `Rtl_*`, `TEXTTOFLOAT`,
  `FLOATTOTEXT`, `FLOATTODECIMAL`, `CalInfoEnumProc`, `TList::~TList`).
  Thirty-two rows moved from the assembly tier into C++ source in one session of parallel
  reconstruction (Animator_ctor, DrawText_Centered, Player_SpawnSlot, Hud_Draw,
  Bullet_Update, PlayerShip_ctor, Boss_ctor, ParticleA_Update, ParticleB_Update,
  Chicken_ctor, World_dtor, EnemyMgr_ctor, DriftDebris_ctor, EnemyMgr_Update, Quit_Confirm, UveDX_dtor, Diver_TakeDamage, Diver_Update, UveDX_HResultToString, Sprite_Get,
  Sprite_step, UveDX_ctor, UveDX_playAnim, Surface_debugDraw, UveFileManager_FindFile, Font_ctor, Font_dtor,
  Surface_LoadFile, Surface_LoadBMP, SurfaceChain_load, Chicken_TakeDamage,
  SaveHiscores_HST, HelpOverlay_Update, Input_ctor, \_TForm1_FormActivate,
  \_TForm1_FormPaint, HiscoreEntry_Tick, Chicken_Update, Sound_ctor, UveInput_edge, Animator_Convert565, World_ctor, Player_Update, List_Remove, Sound_PlayAt, Sound_IsPlaying, Assets_LoadAll, Intro_Play, Director_Update, Animator_Process,
  Boss_TakeDamage); the union is unchanged because the assembly oracles are
  kept for those addresses, so "111/44" is the honest split and the old 100/55 is not.
  `check.sh` prints exactly those counts - quote them from there, and re-count with
  `wc -l code_manifest.csv asm_norm_manifest.csv` if this line looks stale.
  Booking is audited against IDA's own function list in
  `ci_level3/routeA_cpp/COVERAGE.md`: every game-side function is booked, and the
  only unbooked addresses in the game range are RTL/VCL statics. Live numbers:
  `ci_level3/routeA_cpp/GRIND_STATUS.md` (generated); method: that directory's
  `REGALLOC_PLAYBOOK.md` (86 numbered sections; read it before attacking a row).
  (call/global addresses masked). `Player_DamageAndKill` is **EQUAL(sem)**
  (registers normalized; only `eax`/`edx` virtual-call scratch differs).
  `DivingEnemy_Update` is now **EQUAL(code)** (source-exact).
  Harness: `ci_level3/routeA_cpp/`; class layouts are checked in
  `ci_level3/routeA_cpp/layouts.hpp` (`layout.sh`).
- The earlier Delphi `DCC32` experiment (`ci_level3/routeA/`) is retained as
  an RTL/VCL fingerprint reference only; it is not the original compiler.
- Full C++ source/class reconstruction (Route A) is per-function matching
  work. The per-function PoCs (`PingPong`, `State_Set`, `State_Tick`) live in
  `ci_level3/routeA_cpp/` and are checked by `./check.sh`.
- **Before sweeping shapes on any row, apply the two levers that actually work** (they
  produced five of the last eleven promotions): **§15z** - a _plain block_ around a guard
  and the statement after it opens the EH region before the null test, which closed the
  four-row wall (`SurfaceChain_dtor`, `Animator_dtor`, `LoadHiscores_HST`,
  `UveFileManager_LoadDat`); and **§23** - hoisting a _declaration out of a loop body_
  deletes a spurious region (`AddFile`, and the diagnostic "insert 1 / delete 1 around a
  `mov WORD [eH],n` + EH-level count one too high"). Rows that are genuinely compiler
  walls are listed in §20/§21/§22 and in `NEAR_MISS.md`'s "Closed as walls" table - they
  are not worth re-measuring.
- For register-allocation mismatches, read
  `ci_level3/routeA_cpp/REGALLOC_PLAYBOOK.md` first. BCC32-specific levers:
  declaration/statement order, named temporaries vs value-at-use, block scope,
  `volatile`, direct global vs pointer local, comparison operand order,
  `++x` vs `x++`, switch type/case order. The playbook also records the
  zbtools/concord/permuter/asm-processor consensus; do not call a register
  difference irreducible before checking the earliest structural cause.

## 0.6 Route A: the exe now links from source, with no assembly

`ci_level3/routeA_link/link_exact.py` builds `ChickenInvaders.exe` with a plain
ILINK32 command whose module list it reads out of `routeA_cpp/build.sh`, so the
exe and the probe DLL can never drift apart:

```
C0W32.OBJ  objexe\unit_mainwin.obj ... objexe\unit_tlist3.obj  , exe , ,
dxguid.lib dinput.lib ddraw.lib vcl35.lib cp32mt.lib import32.lib vcle35.lib , , res/resources.res
```

- **0 unresolved externals, and no assembly object is passed** (`--asm` re-adds
  the two legacy helpers if a future probe needs them; the exe is identical
  without them).
- **12 merged translation units** (plus the synthesized form tier — 14 TUs
  total: `form1.cpp`/`form2.cpp` own the published form scaffolds + the
  hiscores rows; see `routeA_cpp/FORM_UNITS.md`) carry the manifest rows
  (measured 2026-12-08: 175/175 code, 175/175 norm, 12/12 byte-exact
  manifest, 2/2 source-built DCU tier, 1/1 dependency closure) - `cd
ci_level3/routeA_cpp && ./check.sh` or `cd ci_level3 && make check` is the
  gate.
- **Image size was exactly the original's (417,280 B) at the documented pass.**
  Measured on the CURRENT tree (2026-12-08, fresh `make check`/`make exe` with
  the vendored SDK): file 419,840 vs 417,280 (+2,560) — `.text` +1,536,
  `.data` +512, `.reloc` +512, `.edata` exactly 1,536 — the delta being the
  branch's placement scaffolding (filler anchors) plus the still-missing
  form-unit portfolio (see §0.5's blockers). `.idata` 8,192 and `.rsrc` 14,336
  raw / 16,384 virtual still match exactly; the resource section is now
  **recovered-source-built** (`res/TFORM*.dfm` → `dfm_encode.py` → TFORM\*.bin
  → `reswriter.py` → resources.res, with `res/golden/` byte-tripwires), and
  the link-clock timestamps are restored by the inline stamp step in the
  Makefile (stamp.py's documented fixup).
  Remaining: `.text` 304,640 vs 310,784 (-6,144), `.data` 58,368 vs 57,856
  (+512), `.edata` 8,192 vs 1,536, `.reloc` 20,992 vs 22,016.
  The header agrees on everything else: 8 sections with the same names/order,
  ImageBase 0x400000, entry RVA 0x1000, Subsystem 2 - use ILINK32 **-aa**, not
  `-ap`.
- The `.rsrc` bytes are identical in the directory tree and name strings and in
  21 of 29 payloads; the eight RT_STRING blocks 4087..4094 differ because the
  original pulls two VCL units we do not (`StdCtrls` for TMemo, `ExtCtrls` for
  TTimer - their strings "Text exceeds memo capacity" / "Not enough timers
  available" are the exact difference), and 57 bytes are OffsetToData RVAs that
  follow the section's RVA (0x64000 vs 0x66000) until `.text` is complete. That
  VCL pull is the **same root cause** as the `.text`/`.data` remainders: the
  original's object portfolio references those units, ours does not, and
  `#pragma link "ExtCtrls"` is rejected by BCC32 (it wants a file name).
- `link_exact.py --nostub` is the honesty metric: it drops every `*_stubs.cpp`
  module and now reports **0**. There are no stub translation units left at
  all - every symbol comes from the reconstructed TUs or from Borland's own
  startup object/libraries. The last six went like this: `TlsBlockBase`
  (0x40110C) is `___System__GetTls`, a **public in C0W32.OBJ** and a BCC32
  _intrinsic_ (call it directly; a hand-written prototype is a redeclaration
  error), the three `g_tls*` objects are plain data in `gamedata.cpp`, and
  `LockAcquire`/`LockRelease` (0x447C8C / 0x447C9C, 14 B each) are the RTL
  `EnterCriticalSection`/`LeaveCriticalSection` wrappers, now rows in
  `rtl_locks.cpp`.

**Makefile entrypoint.** `ci_level3/Makefile` drives the same pipeline with
every command spelled out and no wrapper scripts in the build path:
`cd ci_level3 && make check` (row gates), `make exe` (the ILINK32 link plus the
timestamp stamp), `make dcu` (the source-built CLASSES.DCU — the TList rows'
new tier, gated by `verify_dcu.py`), `make res`, `make parity`, `make ordered`
(the `objpfx/order.txt` link). `make DX7SDK=...` overrides the SDK path. Resources are now recovered source all the way down: the two form payloads
are BUILD ARTIFACTS (`res/TFORM*.dfm` — recovered Borland-syntax text,
Timer1 a child of Form1, Memo1 of Form2 — encoded by
`routeA_link/dfm_encode.py` into TPF0, with the shipped bytes kept in
`res/golden/` as `--expect` regression tripwires; format spec:
`routeA_link/DFM_FORMAT.md`), and the .res is written by
`routeA_link/reswriter.py` — a byte-exact reconstruction of the Delphi/BCB
IDE's own project-.res writer (TResFile/TResEntry, reversed from
BCB.EXE/DELPHI32.EXE; see `routeA_link/RESWRITER.md`) that embeds the .ico
payload verbatim, so the old BRC32 + biSizeImage-patch route (kept as
history in `mkres.py`'s ICON_FIX) is gone. The link-timestamp restore
(stamp.py's fixup) remains the one inline `printf | python3` step in the
Makefile; `build.sh`, `build_exe.py`, `link_exact.py` and `stamp.py` remain
as the reference forms of each command.

Lessons that cost real time, keep them:

- An "unresolved symbol" is almost always a **naming** problem in _our_ callers,
  not missing code: the callee row usually exists under the name the binary's
  own RTTI/imports dictate. Check what the call target actually is
  (`text.asm`, or search the shipped .LIB for the instruction sequence) before
  writing anything. `Chain_getSurf`, `SurfaceChain_get` and `UveDXOther` turned
  out to be `Sprite_Get` and `UveInput_poll`; `Classes_FindDynaInst` is
  `System::FindDynaInst` from VCLE35.LIB; `UveDX_Error` was `UveDX_FatalError`
  plus `HResultToString`/`ExitProcess`; `Form_GetHandle` and friends are
  `@TWinControl@GetHandle$qqrv` / `@TControl@GetClientWidth$qqrv`; and
  `SomeObjX::setFlag` is `Graphics::TBrush::SetStyle`, reachable from the
  library only if the enum is declared 1-byte in `namespace Graphics` under
  `#pragma option -b-`.
- A row's row length is **through the final `ret`** - not up to the next
  function's address. The bytes in between are alignment padding plus RTTI
  (`Asteroid *` after 0x401FE4), which no C++ body can emit.
- `import32.lib` matches `__stdcall` **C** symbols (`_QueryPerformanceCounter@4`)
  but not the C++ decoration `@Name$q...`.
- `code_manifest.csv`'s export column must hold the exact name in the DLL
  (no leading `@` matters: the checker tries `exp`, `_exp`, `@exp`).

## 1. How we work (mandatory workflow)

1. `mcp__ida__open_database` on `ChickenInvaders.exe.i64`; note the returned `instance_id`.
2. Use `mcp__ida__execute_python` with IDAPython/Hex-Rays (`ida_hexrays.decompile(ea)`) for detail.
   \*\*If `open_database` fails with `idalib failed to open ... (status 4)` / "Database is
   empty", the packed `.i64` is damaged (not locked - verified: no process held it, no
   instance was registered, and the real `idat` failed the same way on a copy). It is
   repairable WITHOUT the GUI, because a full IDA Pro 9.4 lives at
   `~/ida-pro-9.4/`:
    1. the crashed session's unpacked database is in
       `ida_backups/ChickenInvaders.exe.i64.crash-*/` (`ChickenInvaders.exe.id0/id1/id2/nam/til`);
    2. copy those five files to a scratch dir and run
       `idat -A -P+ ChickenInvaders.exe` **from that dir, giving the base name without an
       extension** - IDA loads the unpacked database and packs it to a fresh `.i64`;
    3. verify with `idat -A <copy>.i64` (expect "Auto analysis completed", no "Database is
       empty"), then install it and confirm `open_database` works.
       Done once on 2026-11-26: the restored DB has 2596 functions / 1797 named, with every
       function this project books still named (`SurfaceChain_dtor`, `Animator_dtor`,
       `LoadHiscores_HST`, `UveFileManager_LoadDat`, `UveFileManager_AddFile`,
       `Animator_Process`, `World_ctor`, ...). The damaged pack is kept as
       `ida_backups/ChickenInvaders.exe.i64.damaged-20261126T1009Z` - do not delete it until the restored DB
       has been in use for a while. `mcp__ida__reference` documents the domain API. The old `idb_list/survey_binary/entity_query/decompile/rename/force_recompile` helper names are stale.
3. Enumerate game code with `idautils.Functions(0x401000, 0x40E354)`. Delphi RTL/VCL lives `0x40E354+` / `0x410000+` — do NOT rename library code unless needed.
4. Rename in IDA with `idc.set_name`/`ida_funcs`/type APIs, then `ida_hexrays.decompile` again to verify; add function comments with `idc.set_func_cmt`.
5. Persist with `mcp__ida__save_database`. Close with `mcp__ida__close_database` when done.
6. After source edits, run `cd ci_level2 && make check`. The layout asserts, VMT check, link, and manifest are hard gates.

Naming convention (already applied project-wide):

- `*_Update(int self)` — per-frame tick, `a1` = entity pointer.
- `*_ctor(this, world, ...)` — constructor, calls `Sprite_ctor(this, world,0,0,0)` then sets vtable + fields.
- `*_Tick` — HUD/hiscore ticks, `*_Draw`, `*_Scan` (collision scan), `*_TakeDamage(self, attackerIdx, damage)`, `*_HitScan`.
- Helpers: `List_Append/Remove/InsertAfter/Clear/Count`, `Sound_PlayAt` as a METHOD of the app class (`this` = the ctx at `[ebp+8]`, `this+0x1E0` = UveDX; free-function form misallocates `ecx`/`eax`), `Sprite_Get/SpriteBlt/Sprite_step/Sprite_hit`, `Angle256`, `PingPong`, `RandInit/RandState_Init/State_Tick/State_Set`, `Timer_*`, `Surface_*/SurfaceChain_*`, `UveDX_frame`, `UveSound_LoadWav`, `Font_ctor`, `DrawText_Centered`.

## 2. Globals (use these names)

- `g_ctx @0x45B1D0` — main app ctx. `g_ctx+480 UveDX`, `+484 fonts list`, `+488 surfaces list`, `+492 sounds list`, `+500 bg`, `+504 chickenb`, `+508/512/520 fighter variants`, `+524 player sprites`, `+528/536 particles`, `+540 missile`, `+544 exhaust`, `+548 shield`, `+552 egg`, `+556 chickenleg`, `+560 giftbox`, `+564/568/572/576 asteroids`, `+580 feather`, `+584 earth`, `+588 heart/lives`, `+592 burger`, `+596 talkbubble`, `+600 logo`, `+604 boss`, `+608..660 sounds`, `+664 world`, `+672/676 colorkeys`, `+680/684/688 fonts`.
- `g_cos @0x45B9D4[256]`, `g_sin @0x45B1D4[256]` — built in `Assets_LoadAll` from cos/sin.
- `g_bossTrackX @0x44D33C[5*n]`, `g_bossTrackY @0x44D3A0` — boss waypoints, indexed `5*trackSlot+waypointIdx`.
- Keys: `g_keyMoveLeftA/B`, `g_keyMoveRightA/B`, `g_keyFireA/B`, `g_keyMissileA/B`, `dword_44D2DC/2FC/2E4/304` (hiscore cursor). Input state: `world+52`, pressed=`*(char)(state+key+68)<0`, edge=`+324>=0`.

## 3. Base structs (offsets are BYTE offsets; `+N*4` = field N)

### Sprite base (all entities inherit)

```
+0  vtable
+12 world (a2)            // player[3], a1[3]
+16 dead flag (BYTE)      // *(_BYTE*)(e+16)=1 kills
+20 x int, +24 y int
+28 sprite ptr
+32/36 clip?, +40 dst?, +44 scale (1072693248=1.0)
+48.. zeroed 0x64, +48=100
+5=x, +6=y, +7=sprite (DWORD view: e[5],e[6],e[7])
```

### PlayerShip (Player_Update @0x404410, ctor @0x4042D0)

```
+37 filtX (148) init 320, +38 filtY? (152) init 400, +20 x=+37, +24 y=500
+39 velX (156), +40 playerIdx (160)=a3, +41 tiltFrame (164)=4, +42 anim/rand (168) RandInit(0,10)
+168..+183 IS a 16-byte RandState (mn 0 @168, mx 10 @172, cur @176, dir @180) - the ctor
  pushes &this[0xA8] into RandInit(0,10,0,0) and Player_Update PingPongs it, feeding cur to
  Sprite_Get(shieldSpr,...): the old names unk172/+44 shieldFrame(176)/unk180 were that struct.
+46 invuln/spawnT (184), +47 shieldT (188)=50
+48 lives (192)=3, +49 weapon (196)=0, +50 missiles (200)=0
+51 hitCount, +52 dispScore, +53 score, +216 fireHeld BYTE
Player_Update locals: player, playerIdx_left/right, inputState/fireKeyA/fireAPressed_edge/fireHeld/fireKeyB/inputStateB,
 weaponLevel(+49), newBulletRaw_c/l/r/al/ar/wl/wr/xl/xr + bulletSlot_* + newBullet_*,
 missileInput/missileKeyA/missileAPressed/missileInputB/missileKeyB/missileBPressed/newMissile_raw/newMissile/missileSlot,
 cheatInputW/L, tiltParity/tiltHalf/flameHalfW, engineSpr_l/r/dst_l/r/flameX_l/r/flameY_l/r,
 shieldSpr/dst_shield/shieldX/shieldY, exhaustRaw_l/r/exhaust_l/r/exhaustSlot_l/r, smoothedScore
```

### Boss (ctor @0x403154, Update @0x403294, TakeDamage @0x40353C)

```
+148 HP =10*difficulty+40, +152 hitCooldown, +156 dbl X, +164 dbl Y
+172 trackSlot=a3, +176 heading, +180 waypointIdx, +20=int(X), +24=int(Y)
+184..+199 IS a 16-byte RandState (mn@184 mx@188 cur@192 dir@196) - RandInit writes all four
  and BossChicken_Update does PingPong(&boss->randState); the sprite frame is randState.cur.
  sizeof(Boss) = 0xC8 = 200 (Director_Update pushes 0xC8 before operator new @0x407640). The old
  "196 / +192 frame" reading declared that RandState as one int + two loose ints and was 4 short.
Update locals: boss, waypointIdx, dx/dy/absDx, targetAngle/curAngle, stepTick/randTick/tickMod,
 worldState/enemyBias/randA/randRem/randRem2/randB/randC, eggKind/eggY/newEgg/newEgg_final
TakeDamage(a1=boss,a2=attackerIdx,a3=damage): scorePtr, debris/debrisRaw, feather/featherRaw/featherRand/featherY/featherSlot,
 particle/particleRaw/particleRand/particleY/particleSlot, bigParticle/bigParticleRaw, gift/giftRaw/giftRand/giftMod, debrisRaw2
```

### Diver (ctor @0x401FE4, Update @0x4021FC) / Chicken (ctor @0x40272C)

```
Diver: +156 dbl posX, +164 dbl posY (ctors receive each as an int pair), +172 dbl vx, +180 dbl vy, +188 angle, +192 speed=a10+rand(a6)%a11,
 +196 kind, +200 variant, +148 hp=10 (5 if hard)
 Locals: diver/world/x/y/speedBase/angle/kind/variant/speedJitter/spriteFrame/hp;
 Update: diver, flameHue(=angle+128), onScreenX/Y, clipX/clipR/clipY, soundPitch, newParticleRawA/newParticleA/particleSlotA, newParticleRawB/particleSlotB
Chicken: chicken/world/gridX/gridY/kind/spawnIdx/timer/difficulty; +37 HP=difficulty+1, +38 timer, +39/41 homeX, +40/42 homeY
Chicken +192..+207 is also a 16-byte RandState (mn/mx/cur/dir) - PingPong drives the sprite frame;
its old pad196[12] was mx/cur/dir.
```

### Every `operator new` size in the binary (scan of `push imm32; call 0x440B10`)

```
94 Sprite      98 GiftBox     9C EggDrop/Star/SpiralDebris   A4 DivingEnemy
B0 PlayerBullet  B4 Missile    C0 FeatherBurst   C8 DriftDebris   CC Diver
D0 Chicken      DC PlayerShip  1A0 FontPx       264 UveInput      2344 ParticleSys
```

Every one of those matches an asserted sizeof. The scan is six lines of Python over .text
(see routeA_cpp notes) and is the cheapest way to catch a struct that is a few bytes out - it is
how Boss (0xC8) and GiftBox (0x98, mistyped as the 0x9C EggDrop) were found.

### VCL/RTL calling conventions verified from the callee prologues

```
AnsiString operator+(const AnsiString&, const AnsiString&)   @0x44C158:
    eax = &lhs, edx = &rhs, ecx = &dst      *dst = *lhs + *rhs  (LStrCat3 @0x43FA4C), dst in eax
AnsiString operator+(const char *, const AnsiString&)        @0x44C2B4:
    eax = the C string, edx = &rhs, ecx = &dst   *dst = cstr + *rhs, dst in eax
AnsiString::AnsiString(const char*)  @0x44BFD0:  eax = &dst, edx = cstr
AnsiString::operator=(const AnsiString&) @0x44C130: eax = &dst, edx = &src
AnsiString::~AnsiString()            @0x44C100:  eax = &obj, edx = 1 (free si data) | 2
IntToStr                             @0x43A208:  eax = int, edx = &dst, "%d" @0x43A234 (DECIMAL)
```

The two `operator+` forms put the RESULT IN `ecx`, not in `eax` - the left operand is what the
caller already has in `eax`, so the compiler hands the fresh temporary the next free register.
`IntToStr` @0x43A208 is "%d" (signed decimal), so an HRESULT prints as -2005532132, never
0x8876xxxx.

COM slots are no longer guessed: `ci_level3/routeA_cpp/iface_slots.py` parses the MIDL
`DECLARE_INTERFACE_` blocks of the shipped C++Builder 3 headers (DirectX 3 - they stop at
`IDirectDraw2`) and of `toolchain/bcc55` (which adds `IDirectDraw4`/`IDirectDrawSurface4`), so a
`call [reg+0xNN]` has a name. The game is a 4-series client: slot 25 of `UveDX+0x20` is
`RestoreAllSurfaces` (0x414CC6), which only exists from IDirectDraw4 on. Verified slots -
`UveDX+0x20` (IDirectDraw4): 4 CreateClipper, 6 CreateSurface, 20 SetCooperativeLevel,
21 SetDisplayMode, 25 RestoreAllSurfaces; `Surface+0x38` (IDirectDrawSurface4): 5 Blt,
11 Flip, 12 GetAttachedSurface, 24 IsLost, 27 Restore, 28 SetClipper, 29 SetColorKey,
32 Unlock; `Surface+0x3C` (IDirectDrawClipper): 7 SetClipList, 8 SetHWnd; `UveSoundSys+0x14`
(IDirectSound): 3 CreateSoundBuffer, 6 SetCooperativeLevel; a sound buffer
(IDirectSoundBuffer): 11 Lock, 12 Play, 14 SetFormat. Entity slot 3 (kill-on-touch) is the one
`PlayerCollide_Enemies` @0x404EBF dispatches - the C used to call slot 0, the destructor there.
Reading a concatenation chain in a decompile is unreliable _because_ struct returns also pass a
hidden result pointer on the stack: the decompiler prints `operator+(&v18,&a3,&v17)` where none of
those is the hidden pointer, and the listing order then appears to use a result before assigning it.
Resolve the callee prologue first (objdump the region, watch the push/mov sequence), then read the
chain; the `push &acc` before the operand temporaries and the matching `pop eax|ecx` just before
the call is the tell. A clean corroborating call site is `Director_Update` case 1 at 0x4069AF:
`IntToStr(director->tick)` into [ebp-0xC, then `AnsiString(asc_44D46B "wave ")` into [ebp-8]
(which leaves the ctor's return value, so `eax = &"wave "`), then `operator+` @0x4069D7 with
`ecx = &[ebp-0x10]` as the destination - the result is "wave N", never "Nwave ". `UveDX_HResultToString`'s message is now fully decoded with these
(`"Function %s failed with error: '%s', error code: %d (%s)"`, `%d` = signed decimal, default
description "No description").

### Verified small-entity vtables (read from the binary, slot 1 = Update)

```
0x45078C generic sprite view (0x40EA70, Sprite_step) - written FIRST by every entity ctor
0x4507A8 GiftBox       slot1 FallingDebris_Update   allocated 0x98
0x4507BC DriftDebris   slot1 DriftDebris_Update (0x401DE8)   allocated 0xC8
0x4507D0 FeatherBurst  slot1 EggFalling_Update (0x401B54)    allocated 0xC0
0x4507E4 SpiralDebris  slot1 SpiralDebris_Update (0x401828)
0x450680 ParticleA     slot1 ParticleA_Update (0x406048)  allocated 0x2344
0x45066C ParticleB     slot1 ParticleB_Update (0x406384)  allocated 0x2344
```

vmtmap.py's CLASS table lists some of these 8 bytes off (0x450784, 0x4507C0) - trust the six
addresses above, they come from walking the vtables themselves.

Both particle tables share the generic-entity shape `[dtor, Update, <dead .text ptr>, 0, 0]`:
slot0 is an RTL deleting dtor (0x40E6DC / 0x40E6A0) and slot2 is a pointer into data-in-.text
(0x40DE84 / 0x40E160) that nothing in the image ever calls - `objdump | grep 0x40de84` over the
whole .text returns 0 hits. WarpScroller's 0x4505E8 has the same dead slot2 (0x40DCC4), so do not
read slot2 as a vtable method. The particle ctors also zero +4 and +8 between their vtable
phases; those members are never read, but the objects come from malloc, so the stores are real.

### Projectiles / pickups

```
GiftBox @0x401F18 = { Sprite base; int kind@+148 } = 0x98 = 152 (NOT an EggDrop, which is 0x9C):
  Sprite_ctor(this, world, x, y, 0); VMT 0x4507A8; +28 = Sprite_Get(giftSpr, rand32()%32);
  +148 = rand32()%5 + 2.  Its Update is FallingDebris_Update (vtable slot 1).
DriftDebris @0x401CD0 = 0xC8 = 200: +148/+156 doubles (ctor takes each as an int pair), vx/vy at
  +164/+172 (damped 0.5/step), life at +180 (rand%50+50, --, <=0 kills), 16-byte RandState at +184
  (RandInit(0,15); PingPong feeds the sprite frame cur/2).  Update @0x401DE8 = same vtable 0x4507BC.
PlayerBullet_ctor @0x403AF8: bullet/world/playerIndex/x/y/angle/angleAdj/spriteFrame; +164 idx, +148/156 dbl pos, +172 angle, +168 age, +28=Sprite_Get(g_ctx+532, frame)
Missile_ctor @0x403E04: missile/world/playerIndex/x/y; +172 idx, +148/156 dbl, +164/168 0, +176=Angle256(320-x,200-y)
HomingMissile_Update @0x403EF8: missile, trailAngle, frameBase/frame, trailRaw/trailSlot/trailParticle, enemyIter/target, explodeSlot/explodeParticle
Bullet_Update @0x403BD0: bullet; Bullet_HitScan @0x403CF4: bullet, enemy, iter, sparkRaw/spark
EggDrop_ctor @0x4041C4: egg/world/x/y/kind; EggDrop_Update/Falling @0x404250/0x401B54: egg
Diver_TakeDamage @0x402538: diver/attackerIdx/damage (1/30 GiftBox bonus drop, score);
 Splitter→Chicken_TakeDamage @0x402EE4: chicken/attackerIdx/damage (1/50 GiftBox bonus drop, waveNo score)
Chicken_Update @0x402958 (=ex-BonusCarrier_Update, renamed): carrier/spriteAngle/mode/kind/boundMin/eggRand/spriteFrame/stepTick/randTick/eggMod/newEgg/newEgg_final (modes 1-6 = Chicken.behav)
DivingEnemy_ctor @0x4039CC: enemy/world/x/speed; DivingEnemy_Update @0x403A84: enemy
DriftDebris_Update @0x401DE8: debris (slot 1 of vtable 0x4507BC, i.e. the class DriftDebris_ctor
builds - it was called GiftDrift_Update and a 188-byte GiftDrift struct was invented for it; there
is no such class: gifts are 0x98/VMT 0x4507A8 and tick through FallingDebris_Update.  Level-3
still uses the old label for this address; build_manifest.py aliases the two names.)
GiftBox_ctor @0x401F18: gift; SpiralDebris @0x401828: debris/spriteIdx; DriftDebris_ctor @0x401CD0: debris
FeatherBurst_ctor @0x401A14: burst; FallingDebris @0x401FBC: debris; BackgroundScroller @0x401918: scroller
```

### Particles / HUD / managers

```
ParticleA_ctor @0x405EBC / ParticleB_ctor @0x4061F8: particle; Update @0x406048/@0x406384: particle/idx/spark/fade|frame/angle/alive/tmpSpr/x/y/sprite
HudMsg_Set @0x405354: hud/msg/delay/duration/blinkDiv; Hud_Draw @0x4053C0: hud/missileStep/missileSpr/dst/missileX/scoreStr/font/textW
HudText_ctor: (HudText*h,UveDX*dx) already typed; HudText_Tick @0x4065E4: text/blinkDiv1/2 (+9 delay,+7 dur,+11 blink; +10/+8/+12 second line)
EnemyMgr_ctor @0x4066A8: mgr (0x58, VMT 450620, state@+28, scroll@+48/+52, wave@+80, +84=0); EnemyMgr_Update @0x4067B0: mgr
Director_Update @0x40689C: director/subMode/subModeX; +20 mainState 0-6 switch, +4C tick, +50 col, +54 row
World_ctor @0x407808: (World*w,UveDX*dx) typed; locals listRaw/slot54Raw/slot44Raw/slot40Raw/slot58Raw/slot48Raw/slot4CRaw/slot50Raw/slot5CRaw
Player_CountActive @0x408010: world/activeCount/slotIdx; Player_SpawnSlot @0x408030: world/slot/newMgrRaw/newMgr/mgrSlot/newShipRaw/newShip/shipSlot
PlayerCollide_Enemies @0x404E74: player/enemy/iter; Bullets @0x404ED8: player/bullet/iter; Pickups @0x404F34: player/pickup/sndCtx/iter
MissileHit_Scan @0x405004: player/missile/sndCtx/iter; Player_TakeHit @0x405100: player/particleB/A/particleSlotB/A/msgRand
```

### Resolved host structs (ex-unknown, do NOT re-guess)

```
WarpScroller (uve_types.h, VMT 4505E8, 0x24) = World.list host (world+48):
 +20 warpX/target, +24 warpY/mode, +28 scrollPos, +32 shake.
 World_ctor @0x407808 allocs 0x24 init -1/-1/0/0; update = BackgroundScroller_Update
 @0x401918 (+20 chases +24, +28 += x+shake, +32 bounce, [owner+0x58]=-shake).
 Writers: Director case1/3 @0x40689C (+24 = -1/-64), Boss_TakeDamage @0x40353C
 (+32 = 20), Player_TakeHit @0x405100 (+32 = 10). Reused in Intro_Play @0x409DA8 (+24 = 1/4/0).
 Use world->list->warpY / ->shake, never *(world+48)+N.
SysData triple-view (game_types.h, 0x58) = World.enemyList host (world+64):
 overlays EnemyMgr / Director / SysData. IDA types it UveSlot* so decompiles show
 array views: BonusCarrier @0x402958 [1].f14=+48 minX, [1].f18=+52 maxX,
 [2].f08=+64 xBase, [3].vmt=+84 waveNo; Player_SpawnSlot @0x408030 [1].f04=+32
 (EnemyMgr.state.f04 == 5), Player_Update exhaust gate == 3 on same field.
 +72 dropFlag (also Director.flag72), +84 waveNo (also Director.row).
 +100 is NOT SysData: Boss_TakeDamage decompiles both debris guards as
 World.cheatFlag100 — detailFlag removed (was OOB past 0x58).
 Use ((SysData*)enemyList)->minX/maxX/xBase/dropFlag72/waveNo,
 ((EnemyMgr*)enemyList)->state.f04, ((Director*)enemyList)->row.
Level/UveDX alias (game_types.h Level, verified @0x408210/@0x404410):
 Level.dst+40=UveDX.backbuf, .input+52=.surf3, .cheatMirror+68=.height
 (owner->height=cheatFlag), .tick108+108=.pixfmt (IDA UveDX@0x6C; disasm
 [reg+6Ch] sar 3 %2 blink; Player world[1].dst=+108 exhaust %2).
 Player+92 killerCredit = Sprite.data52[40] (IDA p_player0[23]=score+212).
UveDX reconciled (verified @0x4118FC ctor disasm + @0x414AA0 tick + @0x414D38 viewport):
 ours was offset-correct throughout — IDA's *names* are wrong, not our offsets:
 files@56=filemgr (IDA `flags`), flags[4]@60=1,1,1,0 (IDA `f44`), f44@68=debug
 (IDA `height`), width@72 (IDA `bpp`), height@76 (IDA `f54`), bpp@80 (IDA `f58`),
 tick108@108=frame counter ++/tick (IDA `pixfmt`), pixfmt@124=555/565 probe
 (IDA `f8C`, disasm 411D65/411D79). f6C renamed tick108 (render/ctor uses fixed).
Surface header rewritten to binary truth (w/h@24/28, hotX/Y@32/36, scale dbl@44;
 old w/h/scale names removed) + Animator header to 72B (bufsize@68 per @0x41531C).
UveDX anchors (verified @0x4096D8/@0x40ABC0, do NOT re-guess):
 f14+20 entity-list anchor (Clear/Append world+hud), surf3+52 input slot
 (waitRelease), f58+88 scroll/phase (=0 post-intro), flags[0]+60 (=0 at Activate).
 Form sprite tables alias AppCtx (Intro @0x409DA8: form+524 fighter,
 +592 burger, +596 talk = AppCtx playerSprites/burgerSpr/talkSpr).
World anchors (verified @0x408030/@0x4067B0): active flags = World.f38 bytes;
 mgr insert-after = enemyBulletList (f44 anchor was wrong, fixed);
 ship insert-after = missileList; EnemyMgr PingPong(&viewX) +56 (mgr+14),
 viewX=40-scrollX/viewY=600-scrollY; owner->input = *(owner+52) (UveDX.surf3
 = Level.input alias); Sprite.unk8+8 = next (List_* thread +4/+8).
RTL range closed (NOT game code, do NOT touch): Rtl_ExeInit @0x401188 (called from
 __InitVCL), Rtl_ExitProcs @0x401224, Rtl_GuardInc @0x401254 / Rtl_GuardDec @0x401284
 (dword_45B1B8 pair, data-refs from tables).
Audit fixes (decompile-vs-source): HiscoreEntry_Tick @0x4056A0 was missing del-char
 remove, 10-char append cap, click/end sounds, GDI grid + name draw — all ported;
 Sound_PlayFlat helper (unpanned COM play); LoadWav gate fixed surf3→surf2 (+48
 sound sys per UveSoundSys_create @0x412028; +52 is input).
 IDA library fixed: WarpScroller new, Surface 64B truth, Animator 72B truth, UveDX
 member renames (input52/filemgr/flag60/fatal64/dbg68/width72/height76/bpp80/
 tick108/pixfmt124) — offsets unchanged; World.list retype not tool-supported,
 cast manually. UveInput layout is 0x264: clamps +20..+32, sensitivity double +36,
 mouse doubles +44/+52/+60, keys +68, prev/edge +324, useMouse/Kbd +580/+581,
 DirectInput +584/588/592, mouseState +596. IDA's 0x27C type is stale.
BonusCarrier SOLVED (spawner hunt): no separate carrier entity exists — Chicken_ctor
 @0x40272C sets VMT 0x450754 whose slot1 (EntityList_Update vt+4 rule) is @0x402958,
 so BonusCarrier_Update IS the chicken tick. Renamed Chicken_Update (IDA+C+index).
 Spawner = Director SpawnChicken (case 4/6/7). BonusCarrier struct kept as the
 movement-role overlay of Chicken (0xD0 full size; variant@200 init path unmapped;
 IDA's own BonusCarrier type timer@148/size-200 is shifted/wrong).
 +152 timer-spill SOLVED: slot timer is 8B (SlotInit/Elapsed/Wait touch +144/+148
 only); +152 (dx[1].f08) zeroed once, never read — spare dword. Drive-by fix:
 UveDX_tick port passed g_ctx to Timer_NowMs (binary uses global &unk_45C1D8) —
 now Timer_NowGlobal().
Entity virtual ABI (verified via VMT bytes + dispatch sites — use for all entities):
 Class names below are now the binary's own, measured from RTTI
 (`ci_level3/routeA_link/rtti_names.py`: VMT-12 -> descriptor, first dword = size,
 then a .text record `dword desc; "<Name> *"`):
   0x450770 Asteroid 204 | 0x45071C Planet 164 | 0x450738 Boss 200 | 0x450754 Chicken 208
   0x45078C Enemy 156 (base) | 0x4506CC Player 220 | 0x4507A8 Bonus 152 | 0x450708 Bullet 176
   0x4506F4 Missile 180 | 0x4506E0 Egg 156 | 0x450464 DelayText 36 | 0x450694 HighScoreEditor 40
   0x4505E8 Background 36 | 0x450620 WaveController 88
 Earlier notes called these Diver/DivingEnemy/PlayerShip/GiftBox/PB/TL/SP/WarpScroller/
 EnemyMgr; the "rotation one class" note was an approximation - the table above is measured.
 slot0=dtor(3) [List_Clear/Remove path], slot1=Update(self) [EntityList_Update vt+4],
 slot2=TakeDamage(self,attackerIdx,damage) [Bullet_HitScan vt+8], slot3=kill-on-touch
 [PlayerCollide vt+12]. Proven VMTs: Chicken 0x450754 [..Chicken_Update,
 Chicken_TakeDamage, Player_DamageAndKill..], Diver 0x450770 [..Diver_Update,
 Diver_TakeDamage, Player_KillOnTouch..], Boss 0x450738 [..BossChicken_Update,
 Boss_TakeDamage, Player_KillOnTouch2..], DivingEnemy 0x45071C
 [..DivingEnemy_Update..], EnemyMgr 0x450620 [..EnemyMgr_Update, Director_Update..].
 The ctor->VMT map is measured: read the immediate each ctor stores into [this]
 (0x4039CC->0x45071C, 0x401FE4->0x450770, 0x403154->0x450738, 0x40272C->0x450754,
 0x4066A8->0x450620). Diver (0x450770) and DivingEnemy (0x45071C) are DIFFERENT
 classes, not duplicates; one class name in the C++ sources per table.
 Bomb/Splitter were misnomers for
 Diver/Chicken TakeDamage impls (renamed); bonus GiftBox drops live in TakeDamage
 (asteroids 1/30, chickens 1/50, boss 1/5 + dropFlag72 once-flag).
```

### SurfaceChain vs SurfaceChainX (verified this session)

The shipped image has TWO chain classes: `SurfaceChain` (mangled `@@SurfaceChain@$bdtr$qv`,
`@SurfaceChain@relink$qcii`, `@SurfaceChain@setAnchorAll$qi`; viewdecl.h, VMT 0x455F3C)
and `SurfaceChainX` (`@@SurfaceChainX@load$q17System@AnsiString`, 0x410A34, surfacechain_load.cpp's
own local class). Same layout (list +0x14, count +0x18). Do NOT merge them - both names are
load-bearing for the exports.

### Form vs Form1 (verified this session)

The shipped image has TWO form classes: `Form1` (mangled `@Form1@Intro_Play$qv`,
`@@_TForm1_FormActivate$qqrp5Form1` — the VCL form, viewdecl.h `struct Form1`, dx +0x1E0)
and `Form` (`@@Form@drawProgress$qiiiii`, 0x40A990, progressbar.cpp's own view, dx +0x1E0).
Do NOT merge them; both names are load-bearing for the exports.

### Meta / UI

```
HudBanner_Set @0x40779C, World_dtor @0x407F74: world
HelpOverlay_Update @0x408210: overlay; HiscoreState_Update @0x408F30: state/snd/popupRaw/popup/popupSlot (+8 phase, +13 slots, +36 scores)
HiscoreEntry_Tick @0x4056A0: entry/inputL/keyL/leftPressed/inputR/keyR/rightPressed/cursorChar (+24 cursorX 0-5, +28 cursorY 0-4, +20 name, +36 score)
Hiscore_Insert @0x409104: world/name/score/slot/insertAt; Save/LoadHST @0x4091DC/@0x409350: hs/stream/namePtr/found
_TForm1_FormCreate/Destroy/Activate/Paint @0x40956C/95B4/96D8/ABC0: form; Intro_Play @0x409990: form
TextLine_ctor @0x40A884: line/world/y/text/font/align; ProgressBar_Draw @0x40A990: bar/x/y/progress/w/h/x0/y0/x1/y1
Sound_PlayAt @0x40AA38: ctx/sound/x -- actually `App::PlaySoundAt(sound,x)`, i.e. `this` = ctx (recovered in round 64: member form matches 40/62 instructions, free-function form misallocates the scratch registers); Screen_Wipe @0x40AAD8: app/wipePos; Log_Write @0x40B1E0: app/msg
Assets_LoadAll @0x40B248: app/tableIdx/progress (+480 UVE, +500..604 chains, +608..660 sounds, +680..688 fonts)
Quit_Confirm @0x40D62C: app; Timer_Init @0x40F608: timer; EntityList_Update @0x40F70C: list/ent/iter
```

## 4. Address index (game range — all `a1` already renamed)

```
0x401738 TextPopup_Update(popup) 0x401788 Star_ctor(star) 0x401828 SpiralDebris_Update(debris)
0x401918 BackgroundScroller_Update(scroller) 0x401A14 FeatherBurst_ctor(burst) 0x401B54 EggFalling_Update(egg)
0x401CD0 DriftDebris_ctor(debris) 0x401DE8 DriftDebris_Update(debris) 0x401F18 GiftBox_ctor(gift)
0x401FBC FallingDebris_Update(debris) 0x401FE4 Diver_ctor 0x4021FC Diver_Update
0x402538 Diver_TakeDamage 0x40270C Player_KillOnTouch(player) 0x40272C Chicken_ctor
0x402958 Chicken_Update 0x402EE4 Chicken_TakeDamage 0x403124 Player_DamageAndKill(player)
0x403154 Boss_ctor 0x403294 BossChicken_Update 0x40353C Boss_TakeDamage
0x4039AC Player_KillOnTouch2 0x4039CC DivingEnemy_ctor 0x403A84 DivingEnemy_Update
0x403AF8 PlayerBullet_ctor 0x403BD0 Bullet_Update 0x403CF4 Bullet_HitScan
0x403E04 Missile_ctor 0x403EF8 HomingMissile_Update 0x4041C4 EggDrop_ctor 0x404250 EggDrop_Update
0x4042D0 PlayerShip_ctor 0x404410 Player_Update 0x404E74/ED8/4F34 PlayerCollide_* 0x405004 MissileHit_Scan
0x405100 Player_TakeHit 0x405354 HudMsg_Set 0x4053C0 Hud_Draw 0x4055B8 ScorePopup_ctor(popup)
0x4056A0 HiscoreEntry_Tick 0x405EBC ParticleA_ctor 0x406048 ParticleA_Update 0x4061F8 ParticleB_ctor
0x406384 ParticleB_Update 0x4065E4 HudText_Tick 0x4066A8 EnemyMgr_ctor 0x4067B0 EnemyMgr_Update
0x40689C Director_Update 0x407808 World_ctor 0x408010 Player_CountActive 0x408030 Player_SpawnSlot
0x408210 HelpOverlay_Update 0x408F30 HiscoreState_Update 0x409104 Hiscore_Insert
```

## 5. Rules for next agent

- Resolved hosts above are final: `world->list->warpY/shake`, SysData triple-view, `World.cheatFlag100` (not `sysData+100`). Do NOT reintroduce `*(world+48)+N` or `TODO(raw...)` for them.
- Do NOT re-rename `World_ctor/HudText_ctor` params (`w/h/dx` already typed via RTTI).
- `unknown_libname_7(size)` = `operator new`; `unknown_libname_1` = list node helper. Leave names.
- `v*` with `et2` type = div-mod pseudo — rename still works (e.g. `randRem2`).
- Stack `bulletSlot_*`, `*Slot`, `*Raw` pattern = `new` + store + ctor + append. Keep suffixes.
- Verify with `decompile` — `player` should replace `p`, `boss` replace `a1`, etc.
- Func comments hold struct maps — read them before inferring new offsets.
- After any source/struct edit run `cd ci_level2 && make check`. The 163 layout
  asserts and the VMT check are hard gates; do not silence them.
- Keep `ci_api.h`, the definition, and the manifest in sync. Re-run
  `python3 ci_level2/tools/build_manifest.py` after adding/renaming a function.
- Level 3 byte parity is achieved from **compiled C++ source**: full PE SHA-256
  matches (`a9a2d28d...`). **The extern-C -> member-function pass is closed**
  (2026-11-29, `ci_level3/routeA_link/UNIT_LAYOUT.md` Updates 45-70): 40 manifest
  rows are member functions now, every gate green (verify*code 179/179,
  verify.py 12/12, link_exact unresolved 0, wild_diff 2426/83). Of the 41
  remaining plain-C rows, **36 are assembly-backed** - `asm/*.asm` holds
  `PUBLIC *<name>`, and a matching `.cpp`in`build.sh`does not change that (the
row links from the`.asm`; `UveDX*frame`, `Animator_Process`) - so they need
authored bodies, not renames.  The 5 rename-able rows are RTL (ThreadData_Create,
GetTLSData, LockAcquire, LockRelease, Timer_InitGlobal) and stay C.  Before any
conversion: `grep -n "PUBLIC *<Row>" ci_level3/routeA_cpp/asm/_.asm`and`grep -n "(ROUTEA_API )_<Class>" <every caller>` - both empty misses cost turns.
Route A is a **C++Builder 3 / Borland C++ 5.3** source
rebuild; the toolchain is present and all 179 rows are instruction-exact at both tiers (verify_code + verify_code_norm), 12/12 asm rows byte-exact
(`cd ci_level3/routeA_cpp && ./check.sh`). Route B (NASM reassembly) is deleted.
See `ci_level3/routeA_cpp/`, `ci_level3/routeA_exe/`, and `TOOLCHAIN.md`.
