# M8.7: the VM and `-run` - the lane's plan entries

The M8.7 row of `M8-PLAN.md` is the goal; this file holds its rounds. `tests/vm.sh` prints THE MEASURE: cases equal
under `-run` / runnable host cases, and the refusals counted by reason.

## 2026-12-15, lane m8vm1: the first slice

- `src/vm/` (Vm.h, VmTranslate.cpp, VmMachine.cpp): compilerpp's machine as its shape - one flat byte memory, null
  at 0, static data at 4096, then an 8 MB stack and a bump heap, 64 MB in all, the 50-million-step cap - fed from
  `ir::Module` after lowering at -O0 (no SSA pass, no MIR). compilerpp's stack bytecode was not copied: the SSA
  is already a register program, so the image is one register per SSA value per frame and the translation is an
  instruction for an instruction; block arguments are parallel copies on the edge. Word and layout from `Target`
  (`sizeOf(Kind::Pointer)`, `Type::size`/`align`), static data from `UnitData` (strings, globals, their pieces).
- Natives: printf, sprintf, puts, putchar, malloc, calloc, free, operator new/delete (Itanium names), strlen,
  strcmp, strcpy, memcpy, memmove, memset, memcmp, abs, exit, abort, atexit, `__cxa_atexit`, fflush.
- Refused by name when reached (`-run: not run: <reason>`, exit status 125): exceptions (invoke, pads), a class
  returned by value (sret), `thread_local`, long double, a function's own varargs, a call to a symbol with no
  native, static data naming a symbol the unit does not hold, the step cap, two translation units.
- `cxx3 -run file.cpp`: one input; the program's stdout and exit status are cxx3's.
- Open question 2 (several translation units) is answered for this slice as "one unit": a case with a
  `<case>.part.cpp` is refused by that reason.

Left: the measure's rest - sret and class returns, the exception path, vtables and RTTI data (from the
generators' tables, not UnitData), varargs, the natives the refusal list names; `make test` wiring once the
measure is recorded; Windows (cl's build of src/vm) owed.
