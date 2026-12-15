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
