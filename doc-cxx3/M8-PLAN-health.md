# M8.8 - `--health` on the typed tree

M8-PLAN.md's row M8.8 and its open questions 3-5, worked here so the plan file itself stays R5's. Entries are dated
and appended; the first one is the first slice (lane m8health1).

## 2026-12-15 - the first slice: the body rules, E100, the text report, `tests/health.sh`

**What landed.** `cxx3 --health file.cpp` preprocesses and parses the unit under `-keep-going` (100 errors unless a
number is given), runs `sema::healthChecks` (`src/sema/HealthChecks.{h,cpp}`) over the syntax tree the parser
recorded - the tree Sema types - and writes cppparse's text report (`renderHealthText`'s shape: the rule, the
counts line, the `--- errors ---` / `--- warnings ---` / `--- infos ---` groups, `1>file(line): severity CODE:
message`). Nothing is compiled. A quoted `#include` found nowhere is noted by the preprocessor (`noteMissing`, used
by `--health` alone) as E100 and skipped, so the rest of the unit is still read, as cppparse reads it.

**Rules ported** (codes and wording are cppparse's `Health.cpp` / `Parser.cpp`):

| code | rule | how here |
|------|------|----------|
| E100 | include file not found | the preprocessor's note, quoted includes only |
| W147 | destructor throws | a `throw` in a `~X` body outside a `try` or lambda |
| W150 | unused parameter | a named parameter no `Name` of the body or mem-initialisers reads (not `main`, not an empty body) |
| W151 | unused local | a `Var` of the body no `Name` reads; warning for a built-in type, info for a class (cppparse's split) |
| W152 | local shadows a parameter | a body `Var` named as a parameter |
| W153 | assignment in condition | an `if`/`while` whose condition is `Assign "="` |
| W154 | empty statement after if/for/while | the controlled statement is `Null` |
| W155 | catch by value | a handler's `Var` of class type with no `&` or `*` |
| E156 | handler after `catch (...)` | a `Catch` after the `...` one (cxx3 refuses this first: see the split) |
| W157 | unreachable statement | a statement after `return`/`break`/`continue`/`goto`/`throw` in one block, before a label |

**Not yet** (later slices): the class rules W122, W125-W128, I127 and the project rules W132, W133, W126, W161,
W164, W165, E160, E163, which need the class table and all of a project's units in one report (open question 5);
W137/W138 (mem-initialiser order and coverage); W140/W141 (need the declared return type on the syntax node); W102,
I103 (header shape); cppparse's T1xx type checks and T190 (its own compiler's subset - no cxx3 counterpart); the
HTML, PDF and SVG reports.

**THE MEASURE, measured at main 4193650e + this lane on Linux (g++):** cppparse 6.1.13 (built from
`cpp/cppparse` with g++ on the Linux box) run `--health Sample.vcxproj` on its own example `examples/sample` reports
**23 rows**: E100 x1, W151 x1, W132 x3, T190 x18 (`tests/health/sample.cppparse.txt`). `cxx3 --health` agrees with
**2 of 23** - `src/main.cpp(9) error E100` and `src/main.cpp(25) info W151`, file, line, code, severity and message
alike - and writes no row cppparse lacks. Of the rows whose rule is ported, 2 of 2. The 21 others: W132 x3 needs
the project's units in one report (open question 5, next slice); T190 x18 is cppparse's own compiler declining a body
("outside the version 3 subset") and has no cxx3 counterpart, so it leaves the denominator when the shared rows are
counted (M8-PLAN's acceptance says "the shared rows"): **2 of 5 shared rows**.

`tests/health.sh` runs `--health` on every `.cpp` of `sample` and `sample-bad` and holds the reports against
`tests/health/<example>.txt` (recorded today: 4 findings - sample 2, sample-bad 2, both E100). It is not in `make
test` yet: the examples live outside the tree (`HEALTH_EXAMPLES`, default `../cpp/examples`), and where they are
absent the script says so and passes nothing. sample-bad gives few rows because cxx3 refuses most of it first: its
`Widget.cpp` leaves an `#if` open (E101, fatal in the preprocessor), and `TypeErrors.cpp`/`Other.cpp` stop on
`Widget.h`'s refused declarations. The body rules are held by a probe (`boxkit/m8h1-probes/Wbody.cpp`, the lane's,
not the tree's): W147, W150-W155 and W157 each reported once where cppparse's rule puts them.

**Open question 3, measured.** Each E code cppparse counts was written as the smallest probe and compiled `-S` by
cxx3 (`boxkit/m8h1-probes/E*.cpp`):

- **The compiler refuses it with its own diagnostic** - E101, E110, E120, E123, E124, E130, E131, E134, E135, E136,
  E142, E143, E144, E145, E156, E162, and W141 (an error in C++). **Decision:** these stay the compiler's errors;
  `--health` runs under `-keep-going` and the refusals go to stderr as they are written, never relabelled as rows.
  The rule ported for E156 fires only where the parser accepted the handler, which today it does not.
- **E100** is refused too, but in the preprocessor, which stops the unit; `--health` alone notes a missing quoted
  include (`Preprocessor::noteMissing`) and reads on, so E100 is a row - cppparse's - and the unit's rest is checked.
- **E121** (a base listed twice, `struct A : B, B {}`) is **accepted** by cxx3: an over-acceptance ([class.mi]/3),
  owed as a refusal, not as a health row.
- E160 and E163 (one definition in two units) and E113 were not probed: they need two units or a broken body.

**Found on the way:** cxx3 refuses `examples/sample/src/Shape.cpp:82`, `Rect::Rect(double w, double h) :
Named("rect")` where `Named`, a virtual base, takes `const std::string &` - "'geom::Named' is 'const class
basic_string<char> &' and this is 'const char *'". clang accepts it; a wrong refusal, owed to `tests/open`.

**Owed:** names/Windows checks do not apply (no case added); `--health` on Windows and the Mac is unrun (no Windows
box); the class and project rules; W140/W141 need the return type on the `function` syntax node; the qualified name
cppparse prints (`Base::~Base` - the syntax node holds `~Base`).

## 2026-12-15 - the second slice: one report over several units, W133, the sample in the tree, `make test`

**Open question 5, decided: every input of one `--health` run is one project, and gets one report.** cppparse reads a
project (`.vcxproj`, a directory) and reports once; `cxx3 --health a.cpp b.cpp` now does the same - each unit is
preprocessed and parsed alone (its refusals on stderr as before), the findings are pooled, a row two units both
produce (a header's, read twice) is written once, and the project rules run over every unit's functions after the
last. The report's `Input:` line names the inputs. Reports per unit are `--health` run once per file.

**W133 ported** (`healthFunctions`, `healthProject`): a function declared at namespace scope that no unit defines.
The tree holds a `function` root for every namespace-scope declaration and definition (an in-class member is a root
only where its body is written in the class - the probe's dump, below). Two simplifications, both towards fewer rows:
a declaration is defined where any unit defines the same unqualified name with as many parameters (the parser
describes a parameter's type, `const struct Account &`, not as written, and a namespace member's definition is
spelled `geom::f` where its declaration is `f`); and a bodiless function of a unit the compiler refused in part
counts as a definition, since under `-keep-going` a definition whose body was refused keeps no `block` (sample-bad
gave three such false rows before this). The message prints the parser's parameter descriptions, not cppparse's text.

**W132, W126 and the class rules (W125, W128, I127, W122) cannot be ported inside this lane's split.** An in-class
member declaration without a body makes no syntax node (`-dump=syntax` of `boxkit/m8h2-probes/proj.cpp`: `S(double)`
and `area() const` absent, `inl()` present), `Type.h` keeps a class's data members and statics but no methods and no
declaration positions, and the one table that has them - `sema::Lookup::functions_`, each `Signature` with `owner`,
`defined`, `pos`, `isVirtual`, `access` - is private to `Parser` (`lookup_`). One read-only accessor in
`src/parser/Parser.h` (e.g. `const std::vector<sema::Signature> &functionTable() const`) would serve W132, W125, W128
and I127; `StaticMember` would need a declaration position for W126. **Owed: that accessor, by whoever owns
`src/parser/`.** W140/W141 stay owed to the parser too (the return type on the `function` node).

**THE MEASURE, re-measured at 411b2155 + this slice on Linux (g++):** cppparse's report on `examples/sample` has
**23 rows; `cxx3 --health` agrees with 2** (E100 `src/main.cpp(9)`, W151 `src/main.cpp(25)`), unchanged, and writes
no row cppparse lacks (W133 reports none on the sample, as cppparse). The 21 others, re-read this slice:
- T190 x18: cppparse's own compiler's subset; no cxx3 counterpart.
- W132 `Shape.h(83)` and `(84)` (`geom::Sphere`): **inside `#ifdef SAMPLE_WITH_3D`**, never defined. cppparse does not
  evaluate `#if` (its report's own closing note says a row can be a false positive so); cxx3's preprocessor drops the
  class, so these two rows are not shareable by any port.
- W132 `Container.h(90)` (`util::Matrix2::rows() const`): shareable; needs the accessor above.

So the shared rows are 3, not 5 as slice 1 counted: **2 of 3 agree**; the third is owed to the parser hook.

**The sample in the tree.** `tests/health/sample/{include,src}` is cppparse's `examples/sample` sources (6 files, no
`.sln`/`.vcxproj`, no `.DS_Store`/`.git`), written with LF endings where the originals are CRLF - every line number
is the same. `tests/health.sh` reads an example from `tests/health/<example>/` first, else `$HEALTH_EXAMPLES`
(sample-bad stays outside, and is skipped by name without it), runs all its `.cpp` files as one `--health`, and holds
the report against `tests/health/<example>.txt`; the report file keeps the compiler's stderr refusals beside the rows.
It is in `make test` (after `c90.sh`). Recorded: sample 2 rows; sample-bad 1 (E100) - 5 before the refused-unit rule,
whose four W133 rows were three refused bodies and `declaredOnly` (`Widget.h:48`, a true row cppparse's own rule
would give, lost because every unit that reads `Widget.h` is refused in part: the price of the rule, recorded).

**Defects owed, not fixed here (the brief's order):** E121 accepted (`struct A : B, B {}`, [class.mi]/3); the wrong
refusal at `examples/sample/src/Shape.cpp:82` (a virtual base's `const std::string &` from `"rect"` in a
mem-initialiser - clang accepts), which the recorded `tests/health/sample.txt` now shows on every run; both owed to
`tests/open` by a lane that may edit the parser.

**Owed:** the parser accessor (W132, W125, W128, I127), a declaration position on `StaticMember` (W126); W140/W141;
HTML/PDF/SVG; `--health` on Windows (no box).

## Slice 3 (m8health3, 2026-12-15): W132, W140, W141 through the typed tree, src/parser untouched

**The function list without the parser.** The syntax tree cannot give it: `-dump=syntax` of
`boxkit/m8h3-probes/tp.cpp` shows no node for an in-class declaration without a body, and a class template's member
(`Matrix2::rows() const`) makes neither a node nor a pattern. The typed tree can: `sema::Typer` is already the parser's
friend, and two read-only members declared in `src/sema/Typing.h` and defined in `HealthChecks.cpp` -
`Typer::functionTable()` (`lookup_.functions_`) and `Typer::spelled(TypeId)` (a string, so the memory gate's
raw-pointer count in `Typing*` stays 89: a `const Type *` accessor raised it to 90 on the first gate) - give every `Signature` (`owner`,
`defined`, `pos` a source offset, `constThis`, `access`, `isVirtual`, `implicit`, `deleted`) and
`Typer::declaredReturn(fn)` the return type the parser declared a `function` node with. No file of `src/parser/` changed.

**Ported (11 -> 14 rules): W132, W140, W141.**
- W132 (`healthMembers`, through `healthProject` as W133 is): a written member function no unit defines, keyed by
  `owner::name`, arity and const. Skipped as cppparse skips: implicit, deleted, a private constructor or `operator=`.
  Skipped where the table cannot say: a virtual never defined (no pure flag on `Signature`, so a pure virtual and a
  missing one look alike) and every member of a class template specialization (`owner` with `<`): the table holds those
  only once instantiated, each with `defined` false until a call makes its body - the first run gave nine false
  `FixedStack<int,16>` rows on the sample before this skip. The message prints parameter types, not names.
- W140/W141 (`Checker::returns`): cppparse's conditions - not a constructor, destructor, conversion or `main`, no
  `return <value>` and no `throw` in the body (lambdas apart); void with a `return <value>`. W141 is a refusal in cxx3
  for a non-void value ([stmt.return]/2), so it can fire only on `return f();` of a void `f` - cppparse's own over-count.

**Open question 3, the split for the three:** W132 and W140 are accepted by cxx3 (a declared-only member links or
fails at the link; falling off a non-void function is undefined behaviour, not ill-formed - cxx3 compiled `tp.cpp`'s
`int h(int y) { y++; }`); W141 with a value of non-void type is refused already, so it is a health row only for the
void-expression form.

**THE MEASURE on `examples/sample`:** still **2 of 3 shared rows agree**. The third, W132 `Container.h(90)`
`util::Matrix2::rows() const`, is a member of a class template the sample never instantiates: no syntax node, no
pattern, no `Signature` - nothing in either tree or the table holds it. **Owed: a record of a class template's member
declarations at the template (M8.1's pattern read keeps function templates' signatures, not a class template's
members), by whoever owns `src/parser/`/`src/sema/Templates*`.** No new row cppparse lacks on the sample.
W125, W128, I127 (now reachable through `functionTable()` with `isVirtual`/`owner` and `Type::bases()`) and W126
(`StaticMember` has no position) not done this slice; HTML/PDF/SVG not begun.

## Slice 4 (m8health4, 2026-12-15): W125, W128, I127 from the classes the parser typed; the HTML report

**Ported (14 -> 17 rules): W125, W128, I127** in `Typer::healthClasses` (declared in `Typing.h`, defined in
`HealthChecks.cpp`; no `src/parser/` file changed): every class type of `TypeTable` (handles 1..`typeCount()`) with a
written member, its members from the function table, its direct bases from `Type::directBases()`, and a pure virtual
as a slot its own class's vtable (`Classes::vtables_`) still holds `pure`. cppparse's `checkClasses` logic otherwise as
written: collectVirtuals depth first, W128's key name+parameter types+const, I127 skipped for a class with a pure of its own.
Two deviations, both forced: **a class's line is its first member's** (no record keeps a class head's position:
`boxkit/m8h4-probes/tp.cpp` gives W125 A at 2 where cppparse says 1, I127 B at 6 for 5), and **`isVirtual` is the
table's, true for an override**, so a member counts toward W125 only if it overrides no base virtual (cppparse reads the
keyword). On the probe code, severity and message agree for all three rules; on sample-bad W125 `Base` (Widget.h 13)
agrees exactly; cppparse's W128/I127 on `Tool` (Widget.h 32-35, after the missing `;` the unit is refused at) are not
produced, and an I127 on `Widget` (which declares `value() const`; it lists `Base` twice, E121's accepted defect) is a
false row of ours, recorded in `tests/health/sample-bad.txt` - owed to the next slice.

**Open question 3, the split:** W125, W128 and I127 are all accepted by cxx3 (each is legal C++; an I127 class refused
only where an object of it is made, [class.abstract]/3), so all three are health rows with nothing to borrow from a refusal.

**HTML: `--health=html`** writes renderHtmlReport's page with its Health section alone - the three cards and Visual
Studio's Error List columns (Severity, Code, Description, Project, File, Line); `tests/health/<example>.html` recorded and
compared by `health.sh`. The rest of cppparse's page (summary, classes, diagram, files, totals) is a project report, not
a health report, and is not ported. SVG (Diagram.cpp: the class diagram) and PDF (Pdf.cpp) not begun.

## Slice 5 (m8health5, 2026-12-15): the false I127 gone; our HTML held against cppparse's

**False rows 1 -> 0.** `Widget` (sample-bad `Widget.h:16`, `class Widget : public Base, public Base`) drew an I127 that
cppparse does not give: the unit is refused at `Widget.h:20` (`run` declared twice), so `value() const` (line 21) never
reaches the function table, and `Base::value() const` looked unimplemented. **A class whose direct-base list repeats a
base is skipped by every class rule** (`Typer::healthClasses`): E121 leaves it half read, and no row may be one cppparse
would not write. E121 itself (accepted, [class.mi]/3) stays a compiler defect owed. `tests/health/sample-bad.{txt,html}`
re-recorded: 2 rows (E100, W125 `Base`), both cppparse's.

**The two notes of a refused unit go to stderr** (`Driver::health`): they were on stdout, so `--health=html`'s file began
with "./src/Shape.cpp: the compiler refused part of the unit" before `<!DOCTYPE html>`. The text report as `health.sh`
records it (stdout and stderr together) moves each note up beside its unit's errors.

**Our HTML against cppparse's, on `examples/sample`** (cppparse 6.1.13 `-o <dir> -n sample Sample.vcxproj`,
`sample-report.html`; ours `tests/health/sample.html`):
- Same: the doctype, `<html lang="en">`, charset and viewport metas, the title's shape (`<input> - cppparse report`),
  the style sheet's rules for what the Health section uses (copied now: body, header, nav, main, h2, table, cards, warn/
  ok/dim), `<header><h1>... &mdash; C++ project report</h1><div class="dim">`, `<section id="health">`, the three cards'
  markup and colours, the Error List's six columns and each row's cell classes, the closing legend's first sentence.
- Differs, by design: the nav names only Health (cppparse's other nine sections are its project report, not health);
  the header's line says `Generated by cxx3 --health. Input: <files>` where cppparse names the project and a base
  directory; the Project cell is `1>` plus the inputs (cppparse's project name, `1>Sample`, comes from a `.vcxproj`
  cxx3 does not read); the legend leaves out cppparse's "macros are not expanded and #if conditions are not evaluated"
  (false of cxx3).
- Differs, owed: cppparse writes a second line under a description (`<br><span class="dim">detail</span>`, e.g. E100's
  "searched next to the including file and in the project include directories"); the details are Health.cpp's, per rule.
- **Rows:** cppparse's page has 23 (1 error, 3 warnings, 19 info), the same 23 as its text report; ours 2, both among
  them (E100 `src/main.cpp:9`, W151 `src/main.cpp:25`, severity, code, message, file and line alike). Shared rows
  agreeing: **2 of 3**, as in text (W132 `Container.h:90` owed to a class template's member record).

**SVG and PDF not begun this slice** (the hour went to the false row, the HTML comparison and the full gates slice 4
skipped). cppparse's `sample-diagram.svg` (13.6 KB, Diagram.cpp's layered class diagram) and `sample-report.pdf` (Pdf.cpp,
the text report paginated) are the oracles; both are project-report pictures - the SVG has no health row at all - so a
port needs the class list with positions (owed, as for W126) before it can agree.

**THE MEASURE:** report formats 2 of 4 (text, HTML); false rows 1 -> 0; rules 17; shared rows agreeing 2 of 3.

**Gates on the final tree** (Linux, g++ -Werror, f36b94b5 + this slice): run.sh 1554 passed, 0 failed; emit.sh 0 of 4675
changed against main 4193650e's golden; comments 0 over; memory-gate below the baseline; exclusions --check and
ast-residue --check pass; health.sh 2 examples, 0 failed. src/ +21 lines (HealthChecks.cpp). Windows: owed (no box).

## Slice 6 (m8health6, 2026-12-15): cppparse's detail line; the PDF

**The detail line.** `HealthFinding::detail` holds the second line cppparse's `Ctx::add` takes per rule (Health.cpp), word
for word: E100, W125 (two wordings, by whether the class has derived classes), W128, I127, W132, W140, W151 (class-typed
locals only), W155, E156. W133, W141, W147, W150, W152 (parameter), W153, W154, W157 have none in cppparse either; W150's
on a virtual override is owed with W150's severity (cxx3 says warning where cppparse says info for a virtual). HTML writes
it as `<br><span class="dim">detail</span>` inside the Description cell, text as `1>    detail` under the row, as
Html.cpp and renderHealthText do. On sample both shared rows now carry cppparse's own detail (E100 `main.cpp:9`, W151
`main.cpp:25`, against `sample.cppparse.txt` lines 12 and 60), and so does sample-bad's W125. `health.sh` counts a row as
`^1>[^ ]`, so a detail line is not a finding.

**`--health=pdf`** (Pdf.cpp's `PdfBuilder`, `wrapLines`, `textAt`, footer): PDF 1.4, A4, the four base fonts as objects
3-6, a page and its stream as objects 7+2i and 8+2i, the xref and trailer as cppparse writes them. Held against cppparse's
`sample-report.pdf` (`-o <dir> -n sample Sample.vcxproj`, 16 pages, 127,799 bytes):
- Same: the header bytes, catalog and pages objects, the font objects and their numbers, each page's MediaBox and
  resources, the title page's first lines (F3 20 at 40,752; F2 12 at 40,732; `input:` lines F1 9 from 40,692), the
  "Contents" head, the text pages (F1 8, leading 10, 107 columns wrapped under indent+2, from 40,802), the footer
  (`<title> - cppparse report  -  page i of n`, F2 8 at 40,25, a 0.6 grey rule at y 34). Rows: each finding and its detail
  line is one `Tj` as in cppparse's (`1>src/main.cpp\(9\): error E100: ...`, `1>    searched next to ...`).
- Differs, by design: the subtitle says "C++ health report generated by cxx3 --health"; the title page has no Totals and
  its Contents names "Health findings" alone; no class-diagram pages (the diagram is the project report's, as the SVG);
  the text pages are the health report, where cppparse's are its whole project report (health is its section 7). So
  ours is 2 pages to cppparse's 16.
- Checked: each xref offset lands on its `N 0 obj` and each `/Length` on its `endstream` (a python check on the box);
  `tests/health/<example>.pdf` recorded, `health.sh` compares it byte for byte (no date or path in it but the inputs').

**SVG not begun.** `sample-diagram.svg` is Diagram.cpp's layered class diagram: a box per class with its fields and
methods by access, rows by inheritance depth, inheritance/association/nesting edges. No health row is on it; it needs
a class list with fields, access and positions (the record W126 also owes), a slice of its own.

**THE MEASURE:** report formats 3 of 4 (text, HTML, PDF); false rows 0; rules 17; shared rows agreeing 2 of 3 (now with
their detail lines).

**Gates on the final tree** (Linux, g++ -Werror, cafe85a2 + this slice): make rc 0; run.sh 1554 passed, 0 failed;
emit.sh 0 of 4675 changed against main 4193650e's golden; comments 0 over; memory-gate below the baseline; exclusions
--check and ast-residue --check pass; health.sh 2 examples, 0 failed (compare and record). src/ +118 -16 (HealthChecks.cpp
.h, Driver.cpp's option and help line). Windows: owed (no box).

## Slice 7 (m8health7, 2026-12-15): the class diagram, `--health=svg`

**The record.** `Typer::healthDiagram` takes each complete written class from TypeTable (tag, `declaredClass`, `members()`
the class wrote, `staticMembers()`, `directBases()` with access and `virtual`), its methods from the function table (no
implicit or template-made one: access, `static`, `virtual`, parameters' types, return type, pure by its vtable's slot),
and abstract as "its vtable holds a pure slot". src/parser is not read. A class from this compiler's own headers (by its
first member function's file), a `std::` or `__` tag, or a specialization (`<` in the tag) is not drawn. Two units' copy
of a header's class is one box. **`healthSvg`** is Diagram.cpp's `build`/`computeDepths`/`placeNodes`/`routeEdges`/
`renderSvg`: edges for bases (an undefined base an external box), "has member of type" where a field's type names a
drawn class as a whole qualified name, "nested in" where the tag's prefix is a drawn class; the same sizes, rows,
barycentre order, arrow heads, legend and colours.

**Against cppparse** (`cppparse.bin --no-compile -o <dir> -n <ex> examples/<ex>`, its `<ex>-diagram.svg` recorded as
`tests/health/<ex>.cppparse.svg`; `health.sh` prints the boxes by title in common and records ours as `<ex>.svg`):
- sample: **8 of cppparse's 14 classes**, 0 it lacks. Each of the 8 has cppparse's fields and methods, in its order, with
  the same access, `static`, `virtual` and `= 0` marks and the same abstract fill (Shape); the 8 edges among them are
  cppparse's (Circle->Shape, Circle->Named private, Rect->Shape, Rect->Named virtual, Rect->Corner and Corner nested in
  Rect, Canvas->Rect, Canvas->Shape), so the rows (depth) are too.
- sample-bad: **5 of 9** (Base, Account, Dup, GadgetInfo, LoopInfo); cppparse's "Unknown" is its external box.
- Owed, each by the fact it needs: **5 class templates** (FixedStack, its Iterator, `<bool, 8>`, `<T*, 4>`, Matrix2) -
  a template's pattern is no class in TypeTable, only its specializations, and the pattern record is src/sema/Templates*
  and the parser's (not this lane's); **Sphere** - not in the typed classes of either unit (Shape.cpp's wrong refusal,
  owed since slice 4, is the first suspect); sample-bad's **Ext, Tool, Widget** - units cxx3 refuses (an undefined base,
  a repeated base), so no complete class. **Written spellings**: a field's and a parameter's type are TypeTable's
  (`class geom::Rect`, `unsigned int`, `const char *`), where cppparse prints the text written (`Rect`, `unsigned`,
  `const char*`), and a parameter's name is in no table: both are the parser's tokens, so the box widths differ and the
  method lines give types alone. The x positions follow the widths; the structure does not.
- W126 not begun: the record holds no class head's position (the first member function's is the nearest).

**THE MEASURE:** report formats 4 of 4 (text, HTML, PDF, SVG); false rows 0; diagram classes agreeing 8 of 14 (sample),
5 of 9 (sample-bad), none extra.

**Gates on the final tree** (Linux, g++ -Werror, 30aff404 + this slice): make rc 0; run.sh 1554 passed, 0 failed; emit.sh
0 of 4675 changed against main 4193650e's golden; comments 0 over; memory-gate below the baseline; exclusions --check and
ast-residue --check pass; health.sh 2 examples, 0 failed (recorded). src/ +305 -5 (HealthChecks.cpp .h, Typing.h's one
declaration, Driver.cpp/.h's option). Windows: owed (no box).

## Slice 8 (m8health8, 2026-12-17): why Sphere is absent, Shape.cpp's refusal reduced, W126's position

**Sphere is no refusal: it is a configuration.** `class Sphere` sits under `#ifdef SAMPLE_WITH_3D` (Shape.h:80), which
neither the sample's project (Sample.vcxproj defines WIN32, _DEBUG, _CONSOLE, SAMPLE_STATIC) nor health.sh defines.
cppparse's analyzer does not preprocess: it reads every branch but `#if 0` / `#elif 0` and tags each declaration with
its condition (cppparse `analyzer/Parser.cpp`, `case Directive::Ifdef` and `skipDisabledRegion`), so it draws Sphere
and reports its two W132 rows. A compiler, and clang with it, sees no Sphere. Measured: `cxx3 -DSAMPLE_WITH_3D
--health=svg` on sample draws 9 boxes of cppparse's 14, Sphere among them, none extra. health.sh is left as it is (no
macro the project lacks); the diagram's reachable classes are 14 - 5 templates - Sphere = 8, and all 8 agree.

**Shape.cpp's refusal, reduced** (the one slice 4 suspected; it does not touch Sphere). `boxkit/m8h8-probes/p5.cpp`:
`struct Str { Str(const char *); }; struct Named { Named(const Str &); }; struct Rect : virtual Named { Rect(); };
Rect::Rect() : Named("rect") {}` is refused at the mem-initialiser, "'Named' is 'const struct Str &' and this is 'const
char *'"; the same with a non-virtual base (p4) compiles, as does `std::string` with a non-virtual base (p2), so the
fault is the virtual-base path alone. Its root is `src/parser/ParserClass.cpp:451`: a virtual base's mem-initialiser
converts each argument by `checkAssignable` and `convert`, which take no converting constructor. **Owed to the
parser's owner** (src/parser is not this lane's). clang not run (the Mac runs no compiler and no box here has clang);
the program is well-formed by [over.ics.user]/[dcl.init.ref], and cxx3's own non-virtual path accepts it. Its cost here:
Shape.cpp is refused in part, and a unit refused in part counts its bodiless declarations as defined, so cppparse's
W132 for `util::Matrix2::rows() const` cannot fire.

**W126's position: the parser's alone.** `Type::StaticMember` (filled at ParserClass.cpp:1890 and 1926) carries name,
type, access, symbol and the folded value, no position; `TypeTable::structType(kind, tag)` takes none, so no class
record holds its head; the syntax tree has no class node and no node for an in-class declaration without a body. W126
needs the static member's declaration position (cppparse's `v.file, v.line`), or at least the class head's: **owed, a
`pos` on `StaticMember` or on the class, set by the parser.** sample-bad's one W126 (Widget::s_instances) is in a unit
cxx3 refuses anyway (E121, E110), so it would not fire before Widget's refusals are mended.

**THE MEASURE:** report formats 4 of 4; false rows 0; diagram classes agreeing 8 of 14 (sample) - 8 of the 8 a
compiler can see without the templates' pattern record; 9 of 14 under `-DSAMPLE_WITH_3D`. src/ unchanged (+0 -0).

**Gates** (Linux, g++ -Werror, main b4634657, src/ as main's): make rc 0; run.sh 1554 passed, 0 failed; emit.sh 0 of
4675 changed against b4634657's golden; comments 0 over; memory-gate below the baseline; exclusions --check and
ast-residue --check pass; health.sh 2 examples, 0 failed. Windows: owed (no box).

## Slice 9 (m8health9, 2026-12-17): the 23 rows accounted for, W150's severity, `--health` on Windows

**cppparse's 23 rows on `examples/sample`, each placed** (`tests/health/sample.cppparse.txt` against `cxx3 --health`):

| # | cppparse's row | here | why |
|---|----------------|------|-----|
| 1 | E100 `src/main.cpp(9)` `Missing.h` | **agrees** | file, line, code, severity, message and detail |
| 2 | W151 `src/main.cpp(25)` `fn` in `main` | **agrees** | the same, info for a class-typed local |
| 3 | W132 `Container.h(90)` `util::Matrix2::rows() const` | **owed** (src/sema/Templates*, src/parser) | a member of a class template never instantiated: no syntax node, no pattern record, no `Signature` (slice 3); and Shape.cpp, refused in part at its line 82 (the virtual-base mem-initialiser, slice 8's p5.cpp), makes every bodiless declaration of that unit count as defined |
| 4-5 | W132 `Shape.h(83)`, `(84)` `geom::Sphere` | **not reachable** (configuration) | under `#ifdef SAMPLE_WITH_3D`, defined by neither Sample.vcxproj nor health.sh; cppparse reads every branch but `#if 0`. With `-DSAMPLE_WITH_3D` cxx3 still gives none: Sphere's declarations are read by Shape.cpp, refused in part, so they count as defined (row 3's second cause) |
| 6-23 | T190 x18 (`Named::name` ... `main`) | **not reachable** (no counterpart) | cppparse's own compiler declining a body it cannot compile ("outside the version 3 subset": a field of a class holding a `std::string`, a `std::ostream` or `std::vector` by value). It is a fact about cppparse's back end, not about the program: cxx3 accepts 17 of the 18 bodies (its one refusal on the sample is `Rect::Rect`'s mem-initialiser, Shape.cpp:82, the wrong refusal owed since slice 1), so there is nothing to port and nothing it refuses to borrow. Open question 3's split: a T190 is neither a refusal nor a health rule of cxx3's |

**Ported now: none on the sample** - no rule cppparse runs there is one the typed tree can answer and does not already.
So the sample stays **2 of 23** (2 of the 3 shareable; 20 not reachable, 1 owed), with no false row.

**W150 on a function declared `virtual`: info, as cppparse.** cppparse's `isVirtual` is the keyword, written on the
declaration and carried to an out-of-line definition (CodeBase.cpp); the row is then info with the detail "common for
virtual overrides; remove the name or cast it to void to document the intent". `Checker::virtualKeyword` finds the
function's `Signature` (its own position, else `owner::name` by arity for a qualified definition), and asks the source
for `virtual` between the declaration's start and its name - the table's `isVirtual` alone is true for an override
written without the keyword, which cppparse reports as a warning. Probe `boxkit/m8h9-probes/w150.cpp` (a virtual, an
override with and without `virtual`, an out-of-line virtual, a member and a free function): cppparse 6.1.13 gives
3 info + 3 warnings; cxx3 now gives the same six rows, severity, name and detail alike (before: 6 warnings). The function's name is now
the one written for an out-of-line definition (`B::h`, cppparse's `fullName`; the node holds `h` and points at `B`),
which every body rule's message uses - the slice-1 owed item "`Base::~Base`" closed with it.

**`--health` on Windows** (winride, `cxx3-msvc.exe` built by `tools/windows/winbuild.sh`, cl 19.44 `/W4 /WX`: no
warning), run on sample and sample-bad in all four formats, three ways:
- **`-arch x86_64-linux`** (Linux's target): text, HTML, SVG and PDF **byte-identical** to the Linux reports recorded in
  `tests/health/` for both examples (the text's stderr refusals apart, which carry CRLF). The first run found the one
  host defect: the report went to stdout in text mode, so every LF became CRLF and the PDF's xref offsets and `/Length`s
  were wrong (the first run's `sample-bad.svg` held 62 CRs; each PDF differed from byte 9). `Driver` now
  sets stdout binary under `_WIN32` before writing a report (any format), and the PDFs compare equal.
- **the host's own target, x86_64-windows, with `-DSAMPLE_STATIC`** (as Sample.vcxproj defines it): sample 1 row (E100)
  where Linux gives 2, diagram 4 boxes where Linux draws 8; sample-bad 2 rows, its W125 info where Linux says warning.
  The cause is not the host but the target's ABI refusals in the parser: "`geom::Circle` has virtual functions in a base
  that is not the first ... measured for Itanium only", "`geom::Rect` has a virtual base ... vtordisp ... not supported
  for this target yet", then `Canvas::m_bounds` incomplete and every `Circle::`/`Rect::` definition undeclared, and
  main.cpp refused with them (so W151 is lost); sample-bad's `Widget` refused the same way, so `Base` has no derived class
  and W125 takes its other wording (info). No false row: every row written is one cppparse writes.
- **the host's target without `-DSAMPLE_STATIC`**: as above, and first `class __declspec(dllexport) Named` refused
  ("expected ';'" at `Shape.h:17`, `Config.h`'s `SAMPLE_API` under `_WIN32`) - `__declspec` in a class head is not read.
**Owed, by the parser's owner:** `__declspec(dllexport)` in a class head on x86_64-windows; the Microsoft-ABI layout
refusals (a non-first polymorphic base, a polymorphic virtual base) are recorded refusals of the compiler, not health's.
**Decision taken for `--health`'s target: left as the host's** (a report should say what this compiler reads for the
target asked); a Windows user who wants the Itanium-shaped report passes `-arch x86_64-linux`. Recorded, not changed.

**THE MEASURE:** report formats 4 of 4 on Linux and on Windows (byte-identical at the same target); false rows 0;
sample rows agreeing with cppparse's **2 of 23** (unchanged: 2 agree, 0 ported, 20 not reachable, 1 owed); W150 on
the probe 3 of 6 -> 6 of 6. src/ +33 -1 (HealthChecks.cpp, Driver.cpp).

**Gates on the final tree** (Linux, g++ -Werror, 745c7692 + bfaa484e's src): make rc 0; run.sh 1554 passed, 0 failed;
emit.sh 0 of 4675 changed against 745c7692's golden; comments 0 over; memory-gate below the baseline; exclusions --check
and ast-residue --check pass; health.sh 2 examples, 0 failed (records unchanged). Windows (winride, bfaa484e): cl /W4
/WX clean; the four formats on both examples equal to Linux's at `-arch x86_64-linux`. names.sh: no case added.

## 2026-12-18 (m8health10): open question 4 decided; M8.8 closed

Documentation only: no number below was measured this slice; each is cited to where it was recorded.

**Open question 4, decided: the first recorded number is the baseline.** R1.2 asks for "`--health` findings on the
examples" at or above a target the design never states (M8-PLAN, "What the design asks"), so M8.8's row takes the
first recorded measure as the baseline, and a later run is judged against it. The baseline, as `tests/health.sh`'s
records hold it (`tests/health/<example>.{txt,html,pdf,svg}`, the text and HTML last re-recorded at 30aff404, slice 6,
the SVG added at 7458503e, slice 7; unchanged by slices 8 and 9, whose gates ran health.sh "2 examples, 0 failed
(records unchanged)" at b4634657 and at 745c7692 + bfaa484e):

| measure | baseline | where recorded |
|---------|----------|----------------|
| findings, `examples/sample` | 2 (E100 `src/main.cpp(9)`, W151 `src/main.cpp(25)`) | `tests/health/sample.txt`; slices 1, 2, 9 |
| findings, `sample-bad` | 2 (E100 `Widget.h(4)`, W125 `Base` `Widget.h(13)`) | `tests/health/sample-bad.txt`; slice 5 |
| report formats | 4 of 4 (text, HTML, PDF, SVG); byte-identical on Windows at `-arch x86_64-linux` | slices 7 and 9 |
| false rows (a row cppparse does not write) | 0 | slices 5 (1 -> 0) to 9 |
| rules ported | 17 | slices 4-7; M6-PLAN's m8-w90 landing |
| sample rows agreeing with cppparse's 23 | 2 of 23: 2 agree, 20 not reachable, 1 owed | slice 9's table |
| diagram classes (sample / sample-bad) | 8 of 14 / 5 of 9, none extra | slices 7 and 8 |

The 20 not reachable are T190 x18 (cppparse's own compiler declining a body; no cxx3 counterpart) and W132 x2 on
`geom::Sphere` (under `#ifdef SAMPLE_WITH_3D`, which neither Sample.vcxproj nor health.sh defines); the 1 owed is W132
`Container.h(90)` `util::Matrix2::rows() const` (slice 9, rows 3-23).

**M8.8 closed** - the row's criteria (M8-PLAN, the M8.8 row) against what landed:

- *`sema::Checks` runs cppparse's rules over the typed tree after Sema, under `-keep-going`.* Landed as
  `src/sema/HealthChecks.{h,cpp}` (the name the tree took) with `Typer`'s read-only members in `Typing.h`: 17 rules
  (slices 1-7), `--health` under `-keep-going` (slice 1), the class and member rules from the function table and
  TypeTable, src/parser untouched (slices 3-4).
- *Open question 3 settled by measuring each code against what cxx3 refuses, the split recorded.* Slice 1 ("Open
  question 3, measured": the refused E codes stay the compiler's errors on stderr, never relabelled; E100 a row; E121
  an over-acceptance owed), slice 3 (W132, W140, W141), slice 4 (W125, W128, I127), slice 9 (T190: neither).
- *Text, then HTML, PDF and SVG in cppparse's shapes.* Slices 1, 4-5, 6, 7: 4 of 4, each held against cppparse's own
  output on the sample and recorded in `tests/health/`; on Windows byte-identical at the same target (slice 9).
- *`tests/health.sh` over the examples, the findings recorded as R1.2's measure.* The table above (open question 4).
- *Acceptance: the report agrees with cppparse's on the shared rows for its own example.* The shared rows are 3 of
  cppparse's 23: E100 `src/main.cpp(9)` and W151 `src/main.cpp(25)` agree in file, line, code, severity, message and
  detail (slices 2, 6, 9); W132 `Matrix2::rows` is shared but not producible until the parser's owner records a class
  template's members and mends Shape.cpp:82's refusal (below). The other 20 are not shared: T190 is a fact about
  cppparse's back end, not the program, and the two Sphere rows exist only where `#if` is not evaluated, which cxx3's
  preprocessor always does (slices 2, 8, 9). No row is written that cppparse lacks. **2 of 3 shared rows agree, 0
  false**; the third is owed, not blocking.
- *Acceptance: `make test` green with `health.sh`.* `health.sh` joined `make test` at bf3dca50 (slice 2; Makefile's
  `./tests/health.sh` line) and reached main with m8-w90's wave (gate m8w90g, 44 passed, 0 failed - M6-PLAN's landing
  entry of 2026-12-16); every wave gate since, m8w91g to m8w95g (main 64d43f2c), passed with 0 failed (M6-PLAN's
  entries), and each slice's own gate gave health.sh "2 examples, 0 failed" (slices 5-9).

**Open questions 3-5, where each is answered:** 3 - slice 1's "Open question 3, measured", completed for the later
rules in slices 3, 4 and 9; 4 - this entry; 5 - slice 2's "Open question 5, decided" (every input of one run is one
project and one report).

**Owed outside this file's code, not blocking M8.8** (each by the parser's or the templates' owner; health took no
src/parser edit under the split):
- the virtual-base mem-initialiser refusal: a converting constructor not taken for a virtual base's argument,
  `src/parser/ParserClass.cpp:451` (slice 8, `boxkit/m8h8-probes/p5.cpp`; `examples/sample/src/Shape.cpp:82`) - a wrong
  refusal, owed to `tests/open`;
- W126's position: a `pos` on `Type::StaticMember` or on the class head, set by the parser (slice 8);
- `util::Matrix2::rows() const`: a record of a class template's member declarations at the template
  (src/parser / `src/sema/Templates*`, slices 3 and 9) - with the refusal above, it would make the third shared row;
- on x86_64-windows: the Microsoft-ABI layout refusals (a non-first polymorphic base, a polymorphic virtual base) and
  `class __declspec(dllexport) X` read as "expected ';'" (slice 9);
- E121 accepted (`struct A : B, B {}`, [class.mi]/3), a compiler over-acceptance (slices 1, 5).

