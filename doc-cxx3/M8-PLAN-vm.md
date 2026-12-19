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

## 2026-12-15, lane m8vm2: wrong answers to 0

THE MEASURE: 694 equal under -run / 1176 (631 before), differ 0 (17 wrong stdout and 14 traps before), 482 refused
by reason (exceptions: an invoke 282; class_type_info/si_class_type_info vtable data 144; varargs 9; long double 9;
`__cxa_guard_acquire` 8; two units 7; the rest natives). x86_64-linux, g++, at main 4193650e + this branch.

- A class returned by value: the callee's `ret` of a pointer, in a function returning a class, copies the bytes into
  the caller's `resultAlloca` slot; an sret function gets that slot (or the caller's own result pointer) in `f.sret`.
- A plain class passed by value (the signature's parameter, trivially copyable, not a member function pointer) is
  copied by the caller into a frame slot of its own: the IR passes the object's address and nothing copied it.
- A function's address is kFuncBase + 16 x its index: an odd index read as "virtual" in a member function pointer.
- Frames are aligned to their largest alloca (alignas); `stdout`/`stderr` are data words the file natives (fputs,
  fputc, putc, fwrite, fprintf) read; C1/C2 and D1/D2 resolve to the one body the unit defines; `_ZT*` data the unit
  lacks is refused at its `addr`; a trap names its function.
- vm.sh joins the program's stderr to its stdout, as run.sh reads a program.

Gates on Linux: make -Werror; run.sh 1554 passed, 0 failed; emit.sh 0 of 4675 changed against main's golden; make
comments 0; memory-gate lower (new files only); exclusions 0 uncited, 0 stale. ide/ regenerated (generate.py takes
src/vm). Owed: Windows (cl's build of src/vm).

Left: the measure's rest - stub typeinfo data, the exception path, the exception path, vtables and RTTI data (from the
generators' tables, not UnitData), varargs, the natives the refusal list names; `make test` wiring once the
measure is recorded; Windows (cl's build of src/vm) owed.

## 2026-12-15, lane m8vm3: exceptions, the runtime's data, vm.sh in make test

THE MEASURE: 1003 equal under -run / 1176 (694 before), differ 1 (a trap: default-argument-template-id, "an access
outside memory in 'main'", not found in the hour), 172 refused by reason (a class's vtable 99; long double 10;
`__cxa_pure_virtual` 9; varargs 9; two units 7; natives the rest). x86_64-linux, g++, a7d433fb over main 4193650e.

- The runtime's data the unit names and does not define is stubbed: `_ZTVN10__cxxabiv1*` (18 words, each slot a
  function the VM refuses by name), a builtin's or a pointer's `_ZTI` (its vtable, its `_ZTS`, a pointer's qualifier
  flags and pointee), `_ZTS` (the name). A class's `_ZTI` defined elsewhere gets a vtable of no known kind: refused.
- A class's own vtable (`addr @_ZTV...`) is refused by name: virtual dispatch through the VM trapped on 50 cases
  (a call through a pointer that is no function) - owed, the next slice's first item.
- `__cxa_guard_acquire`/`release`/`abort`; main gets argc 1 and argv {"a.out", 0} (the conditional cases read argc).
- Itanium exceptions: an `invoke` is a call then its normal edge; each pad block's `catchpad`/`cleanuppad` is a `Pad`
  (its two parameters, its type_info chain with selector indices, cleanup or not). `__cxa_throw`/`__cxa_rethrow`
  search the frames for a handler first (none: refused as std::terminate), then unwind to the first pad that lands -
  a type matched (exact, a public non-virtual base through si/vmi type_info, a pointer's pointee and qualifiers) or a
  cleanup with selector 0; `_Unwind_Resume` unwinds on with no search. begin/end_catch count the catches, the
  exception's destructor run at the last end unless rethrown. A filter (`$spec`), a void pointer, a virtual base and
  nullptr as a pointer are refused by name.
- tests/vm.sh is in `make test`: a differ fails it, and tests/vm.ceiling's equal count may only rise (VM_RECORD=1).
  An output with no final newline is compared as it is (grep had added one).

Gates on Linux at a7d433fb: make -Werror; run.sh 1554 passed, 0 failed; emit.sh 0 of 4675 changed against main's
golden; make comments 0; memory-gate lower; exclusions 0 uncited, 0 stale. vm.sh FAILS on the one trap above (make
test with it). Owed: Windows (cl's build of src/vm).

## 2026-12-15, lane m8vm4: the trap, a class's own vtable, varargs

THE MEASURE: 1111 equal under -run / 1176 (1003 before), differ 0 (wrong 0, traps 0), 65 refused by reason (long
double 10; two units 7; a vtable this unit does not define 7; set_terminate 5; thread_local 4; isdigit 4; close 3;
`__dynamic_cast` 3; natives and exception shapes the rest). x86_64-linux, g++, d67e021a over main 4193650e.

- The trap (default-argument-template-id): a class passed by value was looked up at the signature's index less one
  for `this`, but a member's signature counts `this` (the selector reads it unshifted) - a member taking a class by
  value after an int copied from the int's value. Now the selector's index, an operand that is a pointer, and
  `Abi::passedByAddress` (one implementation) decide the caller's copy.
- A class's own vtable is data already (Classes::emitVtableGroup puts the group in the unit's globals): `addr` had
  dropped its offset (`@_ZTV1B +16`, the address point). With the offset read, virtual calls run; a vtable the unit
  does not define stays refused by name. `__cxa_pure_virtual` in a slot is a function the VM refuses when called.
- Varargs: a variadic callee's words past its parameters sit after its frame, one word each; `va_start` stores their
  address in the va_list, `va_arg` reads a word and steps it, `va_copy` is the memcpy the lowering already makes. A
  class through `...`, va_arg of a float, a long double or a class, and va_arg past the words given are refused.
- Natives: snprintf, isspace, strchr. tests/vm.ceiling x86_64-linux 1111.

Left: long double (10: refused - a double would print wrong digits); `__dynamic_cast`; the runtime's set_* handlers;
isdigit, close, getpid and one-case natives; two units. Owed: Windows (cl's build of src/vm).

## 2026-12-15, lane m8vm5: two units, terminate, `__dynamic_cast`, small natives

THE MEASURE: 1129 equal under -run / 1176 (1111 before), differ 0 (wrong 0, traps 0), 47 refused by reason (long
double 10; a vtable this unit does not define 7; sscanf 3; the rest two cases or one). x86_64-linux, g++, 7985e161.
src/vm compiles under cxx3 (tools/self-host lists it; stage 0 104 of 104).

- **Open question 2, decided: `cxx3 -run a.cpp b.cpp` links its units in the VM, by symbol**, as run.sh links
  `<case>.part.cpp` into the program. Each job keeps its -O0 module and its TypeTable (Driver::runUnits_); after the
  last job `vm::translate` takes them all: every unit's functions registered, then every unit's data laid, then every
  global's pieces (one unit may name another's), then the bodies. A unit's strings and internal-linkage names
  (`isStatic` globals and functions) carry its number (`name`); an inline function or object several units define is
  the first unit's; each unit's dynamic initialisation runs in the order the inputs were named. vm.sh passes the part.
- `std::terminate` ([except.terminate]): the handler `set_terminate` gave runs, then abort's status 134; with no
  handler the runtime writes its message to stderr, which the VM does not - refused, unless `close(2)` closed stderr
  (what is written there is then dropped). `set_unexpected`, `set_new_handler`, their getters.
- `__dynamic_cast`: the most-derived object by offset-to-top, `dst` as its one public non-virtual base, else 0; a
  base found twice and a virtual base are refused by name.
- A `thread_local` reached directly is its global (one thread); through the ABI's wrapper stays refused.
- Natives: the `<ctype.h>` twelve (the host's answers), close(2), getpid, `_Exit`, atoi/atol/atoll, labs, trunc,
  sqrt, round, floor, ceil, fabs, sched_yield, nothrow new (null past the heap); malloc or new past the heap refused.

Left: long double 10 (refused); a vtable this unit does not define 7; sscanf/scanf and the file and POSIX natives;
dynamic exception specifications (`$spec`) 4; a void pointer caught 2; thread_local through a wrapper 2;
`__cxa_bad_cast`. Owed: Windows (cl's build of src/vm, Driver's runUnits_).

## 2026-12-16, lane m8vm6: long double, the runtime's std::exception, sscanf and files, thread_local's wrapper

THE MEASURE: 1152 equal under -run / 1176 runnable host cases (1129 before), differ 0, 24 refused by reason (x86_64-linux,
g++, tests/vm.sh at the lane's last commit).

- **long double on x86_64-linux is held as a double, and only where the double is it exactly.** Memory keeps x87's
  ten bytes (fstpt's; the padding untouched); a load, an x87 constant, an integer converted, and each `+ - * /` is
  checked - two-sum for `+ -`, `fma` for `*` and `/` - and refused by name ("a long double a double cannot hold")
  where the 64-bit significand would round differently. `printf("%Lf")` formats the double, which is then the same
  value; `%La` refused (x87's own hex digits); a long double through `...` to a defined function refused.
- **libstdc++'s `std::exception` and `std::bad_cast`** (key functions in the runtime, so no unit defines their vtables):
  stub vtables whose three slots are natives (D1, D0, what() with libstdc++'s strings), `std::exception`'s type_info a
  `__class_type_info`, `std::bad_cast`'s a `__si_class_type_info` over it; `__cxa_bad_cast` throws one.
- sscanf: each conversion asked of the host's own sscanf alone with `%n` (widths by length letter; `%L` refused);
  fopen/fclose/fgets/fgetc/fread/feof/ungetc/remove on the host's files, FILE kFileBase + 16 x (3 + n);
  `__errno_location` a VM word that failing natives set; strtoll/strtoull, strtold (refused where a double is not the
  x87 value, and on a host whose long double is a double), pow.
- **thread_local through its wrapper**: the defining unit's `__tls_init` (itself guarded by `__tls_guard`) is called,
  then the object's address; `__cxa_thread_atexit`'s destructors run before atexit's, as glibc's exit runs them.
- cxx3 refuses an array initialised from class temporaries with destructors (VmTranslate's stub, caught by self-host
  stage 0): written as push_backs.

Left: `$spec` 4; a void pointer caught 2; mkdir 2; clock_gettime 2; vsnprintf, scanf, fscanf, gets, sysconf,
pthread_*, an inheriting constructor's `_ZN1DCI21BEd`, a virtual-base catch, the step cap; heap/new_handler.
Owed: Windows (cl's build of src/vm).

## 2026-12-16, lane m8vm7: throw(...) lists, void * and virtual bases in a catch, the runtime's handlers

THE MEASURE: 1168 equal under -run / 1176 runnable host cases (1152 before), differ 0, 8 refused by reason (x86_64-linux,
g++, tests/vm.sh at d347ab8d; ceiling recorded 1168).

- **A throw(...) list is a filter** (the `$spec` refusals were these, not specializations): a pad's entry of index
  below 0 carries the list's type_infos (`Pad::allowed`) and lands, in both phases, where none of them catches the
  exception. `__cxa_call_unexpected` begins the exception and runs set_unexpected's handler; what the handler throws
  (taken by `Machine::escapes`: a raise that no frame above the native's own call takes) goes on where the list
  allows it, a libstdc++ `std::bad_exception` (stubs as std::bad_cast's, what() its string) where the list names
  that, else std::terminate. One `endCatch` and one `throwRuntime` serve `__cxa_end_catch` and `__cxa_bad_cast` too.
- A catch of `void *` takes any object pointer whose pointee's qualifiers it holds ([conv.ptr]/2); a base reached
  through a virtual base is found by the vbase offset the object's vtable holds (a null pointer through one refused);
  a diamond's one virtual subobject counts once.
- Itanium's CI1/CI2 are one body as C1/C2 are; nothrow new calls the new_handler until it clears itself or the
  allocation fits (a handler that throws refused); fscanf/scanf read the rest of a seekable stream, scan it as sscanf
  does and seek back past what was taken; gets, vsnprintf (System V's va_list only), clock_gettime (real-time and
  monotonic), nanosleep, log10/log, strncmp; stdin is a FILE.
- POSIX directories on a POSIX host (refused by name on Windows): mkdir, rmdir, unlink, and opendir/readdir/closedir
  with a DIR handle per opendir, readdir's host struct dirent copied whole into a buffer in memory.

Left (honest): posix-headers' stat (then glob, posix_spawn, waitpid, realpath), sysconf and pthread_* 3,
the step cap, heap past (new-header's bad_alloc), strtold inexact, chrono-clocks' long double. Owed: Windows (cl's
/W4 build of src/vm).

## 2026-12-17, lane m8vm8: bad_alloc, the POSIX block, threads on one thread

THE MEASURE: 1173 equal under -run / 1176 runnable host cases (1168 before), differ 0, 3 refused by reason (x86_64-linux,
g++, tests/vm.sh JOBS=2 at 9a5c4b61 + the stat call unqualified; ceiling recorded 1173).

- **A heap request past the limit throws**: `_Znwm`/`_Znam` call the new_handler until it clears itself or the request
  fits (a handler's exception goes on from the call), then throw libstdc++'s std::bad_alloc through `throwRuntime`.
  bad_alloc and bad_array_new_length are runtime stubs as std::bad_cast is (`runtimeBase` names each one's base, what()
  libstdc++'s string); malloc past the limit is null with ENOMEM.
- POSIX only (refused by name on Windows): sysconf (the host's answer), stat (the host's struct copied whole), glob
  (flags 0, the paths copied into memory), posix_spawn/posix_spawnp (no file actions or attributes; stdout flushed
  first), waitpid, realpath, getcwd; `environ` is a copy of the host's environment laid in data. strrchr. posix-headers
  now runs its rmdir, so /tmp/cxx3-posix-4242 is gone after each run.
- **Threads on one thread**: pthread_create runs the start to its end at once (as a join at once would), its result
  kept for pthread_join; its thread_locals are a fresh copy of main's span from the image, reached through
  `VOp::TlsConst` (address + the running thread's shift), and its own `__cxa_thread_atexit` handlers run at its end.
  A mutex is a held list: lock of a held mutex refused (it would wait for ever), trylock answers EBUSY.
- cxx3 takes `::stat(` for the struct (a refusal in self-host stage 0): the call is unqualified.

Left (honest): the step cap, strtold inexact, chrono-clocks' long double (the VM's long double is a double). Owed:
Windows (cl /W4 build of src/vm, the POSIX block under #if !defined(_WIN32)); a program whose second thread waits on the
first would meet the step cap, not a wrong answer.

## 2026-12-17, lane m8vm9: the x87 long double exact, the step cap named, Windows measured

THE MEASURE: 1175 equal under -run / 1176 runnable host cases (1173 before), differ 0, 1 refused - the step cap
(x86_64-linux, g++, tests/vm.sh JOBS=2 at dfb7bc69 and again at d6ac1851; ceiling recorded 1175).

- **An x87 long double is exact**: a long double register holds an index into the machine's own values (index 0 is
  0.0L; past 8 million made, refused by name). Where the host's long double is x87's (64 bits of significand: g++ on
  x86_64) the value is the host's, its ten bytes moved as they are, and + - * /, compare, negate, the conversions to and
  from integers, float and double, strtold and printf's %L are the host's x87 answers. On a host without one (cl,
  arm64) the value is a double and every step still refuses where the double is not exact. A target whose long double
  is a double (Microsoft, arm64-darwin) never makes one: its long double is fl 8. A native takes a long double only as
  printf's argument and gives one only as strtold's result; anything else is refused by name. string-stoi
  (`stold`) and chrono-clocks (`duration_cast` through long double) now run equal. Not done: software x87 arithmetic,
  so a Windows-hosted -run of an x86_64-linux image refuses its long doubles.
- **The step cap is the program's own work**: algorithm-sort-large sorts 200,000 ints seven ways; at -O0 the first
  sort alone passes 50 million VM steps (nothing printed), and the VM runs those 50 million in 0.58 s on the Linux box -
  a loop the program means, not a slow VM. The cap is kept.
- **Windows measured** (winride, cl /W4 /WX build of every source clean, tests/vm.sh under Git's sh, JOBS=4,
  /belownormal /affinity F, target x86_64-windows, at d6ac1851): **974 equal / 1148 runnable** (913 before the Microsoft
  operator new/delete natives `??2`, `??_U`, `??3`, `??_V`); vm.sh now strips Windows' CRLF from the program's stdout (916 cases differed on line ends alone). **5 wrong
  answers on Windows, owed**: member-pointer, member-pointer-null-neighbours, memptr-value-initialised,
  ssa-data-member-pointer (stdout: the Microsoft member-pointer shape), return-virtual-base-reference (trapped in
  `?fromGlobal@@YAAEAUV@@XZ`). Refused there by name: _CxxThrowException 105 (Microsoft EH), _Init_thread_header 18,
  __acrt_iob_func 10, _purecall data 9, set_terminate 5, __std_exception_copy 5 and a tail of runtime calls. No Windows
  ceiling is recorded while 5 differ.

## 2026-12-18, lane m8vm10: Windows wrong answers to 0

THE MEASURE: Windows (winride, target x86_64-windows, cl /W4 /WX build, tests/vm.sh JOBS=4): **0 wrong answers** (5
before), 1015 equal / 1148 runnable at d2a60080 (974 before); x86_64-linux unchanged, 1175 / 1176, differ 0.
Ceiling recorded: x86_64-windows 1015.

- **A Microsoft data member pointer is an int**: the VM's register width for a member pointer is now the type's own size
  (4 on Microsoft, its null -1 in 4 bytes), not the word - an 8-byte store ran over the next member and a 4-byte load
  never compared equal to the 8-byte -1. member-pointer, member-pointer-null-neighbours, memptr-value-initialised and
  ssa-data-member-pointer run equal.
- **return-virtual-base-reference is refused by name, the cause a lowering defect (owed, src/ir, not this lane's
  file)**: `_GLOBAL__sub_I_...` calls `??0W@@QEAA@XZ(this)` with no most-derived flag, so the constructor skips its
  vbptr; the native program passes only because rdx happens to be nonzero. The VM now refuses any call that passes
  fewer arguments than the callee takes ("a call of 'X' passing 1 of its 2 parameters") - a missing one read as 0.
- Natives: `_Init_thread_header`/`_footer`/`_abort` (guard 0 unbuilt, -1 building, 1 built), `__acrt_iob_func`
  (stdin/stdout/stderr), `_purecall` in a vtable (refused if called), `set_terminate`, `?terminate@@YAXXZ`,
  `?set_new_handler@std@@...`, `?get_new_handler@std@@...`, `__tlregdtor`, `GetCurrentProcessId`, `SwitchToThread`.
- **Microsoft's `__tls_init` runs once a thread**: it has no guard of its own (the CRT's `__tls_guard` is it), so a
  wrapper's call of it is a `CallSite::once`; thread-local-extern built `counted` twice once `__tlregdtor` let it run.
- `-run` with `-arch` another host's target: no longer refused as "cannot assemble" - the VM assembles nothing, so
  `cxx3 -arch x86_64-windows -run` runs a Windows image on Linux (how the four were found and fixed).
- tests/vm.ceiling records `x86_64-windows` beside `x86_64-linux`.
- **Left: `_CxxThrowException` (112 cases), the plan**: the translator refuses a pad of the Microsoft shape (catchpad
  with a catch object, catchret, cleanupret funclets). Needed: (1) the ThrowInfo read at throw - its catchable-type
  array (each `??_R0` type descriptor, its this-displacement), the copy constructor and destructor; (2) a pad table per
  function from the IR's catchpad/cleanuppad chain with each handler's type descriptor, adjectives (reference, const)
  and catch-object slot; (3) a funclet run as a call on the frame it belongs to, catchret continuing at its target and
  cleanupret unwinding on; (4) `__std_exception_copy`/`_destroy` and `__RTtypeid`/`__RTDynamicCast`/`__RTCastToVoid` on
  the `??_R4` locator. A slice of its own (about an hour).

## 2026-12-18, lane m8vm11: Microsoft C++ exceptions under -run

THE MEASURE: Windows (winride, target x86_64-windows, cl /W4 /WX build clean, tests/vm.sh JOBS=4): **1119 equal / 1148
runnable, 0 wrong** (1015 at vm10); `_CxxThrowException` no longer refused. x86_64-linux unchanged, 1175 / 1176, differ
0. Ceiling recorded: x86_64-windows 1119.

- **`_CxxThrowException` is a native**: `(object, ThrowInfo)` makes an exception; `(0, 0)` rethrows the innermost
  caught. The translator lays each unit's `MicrosoftThrow` (UnitData::msThrows) at its `_TI...` symbol in the VM's own
  shape (const, count, destructor, then per catchable type its descriptor, simple, mdisp, size, copy constructor); a
  type descriptor `??_R0...` is eight bytes of data of its own, one per name, so a handler matches by address.
- **The Microsoft pads run in place**, as the Itanium ones do: a try's dispatch pad (CatchPad k -1, its CatchSwitch's
  handlers) and a cleanup pad are `Pad`s with `ms`; `next` is where the unwinding goes on in the frame (a CatchSwitch's
  parent, a cleanupret's target; a handler block named there is where that handler unwinds - its try's parent), and
  `around` the handler blocks the pad sits in (Block::funclet's chain). Phase one finds the handler and builds its
  catch object then, before any frame unwinds, as the CRT does (a reference's address, a scalar's bytes with a pointer
  adjusted by mdisp, a class by its copy constructor); phase two lands each cleanup (VOp::CleanupRet goes on) and then
  the chosen handler. A catch landed past is ended (its object destroyed unless rethrown); VOp::CatchRet ends the catch,
  destroying the thrown object by the ThrowInfo's destructor.
- **The thrown object lives in the thrower's frame**, popped before the handler runs: the machine keeps the stack below
  that frame's end (`keep_`) from the throw to its catchret, so no call made meanwhile writes over it.
- **[except.terminate] on Microsoft**: an exception the search finds leaving a frame whose cleanup funclet is running
  (a destructor that throws while the stack unwinds) or leaving a `noexcept` function (ir::Function::noexcept_, cl's
  EHFlags 4: the CRT terminates in its search, before any cleanup) ends the program, as cl's does.
- A cleanup whose cleanupret names a handler sits inside that handler: the catch stays begun while it runs, so the
  thrown object is destroyed after the handler's locals (ssa-handler-exits' throwOut).
- Left: 8 cases refused "a catchret with no catch of its frame begun" (a catch ended early: `around` reads
  Block::funclet, which for a pad inside a handler seems not to name it - refused, never answered); __std_exception_copy
  5, __RTtypeid 2, __RTDynamicCast/__RTCastToVoid 1 each, QueryPerformanceCounter 2, a tail of single Windows calls; the
  src/ir most-derived-flag defect (m8vm10).

**m8-irvb, 2026-12-18 (landed in w95)**: the lowering of a static object's constructor passes cl's most-derived flag on
x86_64-windows - a global (edx=1), a global with arguments (r8d=1), a static local (r8d=1), a global array's elements
(through ??_J); a global array of a class with a virtual base, refused on every target before, builds. New case
virtual-base-static-objects runs natively on winride in both spellings as cl's build does. Emit: one file changed,
return-virtual-base-reference.x86_64-windows (the flag before ??0W) - the case -run refuses by name may be un-refused.
Left, refused by name: `const W &r = W(3)` (constructedClass/destroyedClass exclude a virtual base) and a local array of
such a class (the flag is in place for it).

## 2026-12-18, lane m8vm12: the Windows tail, and M8.7 closed

THE MEASURE: Windows (winride, target x86_64-windows, cl /W4 /WX build clean, tests/vm.sh JOBS=4, at 10ced295): **1145 equal
/ 1149 runnable, 0 wrong** (1119 / 1148 at vm11). x86_64-linux 1176 / 1177 (the new virtual-base-static-objects runs),
differ 0. Ceilings recorded: x86_64-linux 1176, x86_64-windows 1145.

- **The 8 "catchret with no catch of its frame begun"**: a try inside a handler has a dispatch block whose Block::funclet
  is 0, so `around` never named the handler and the inner exception's landing ended the outer catch early. A pad's parent
  is now, where funclet is 0, its catchswitch's parent (the `unwind ^h` of the dispatch) or its cleanupret's (the handler
  or pad it unwinds to); the chain walks those. goto-out-of-handler, handler-exit-end-catch, microsoft-shapes-builder,
  ms-handler-reads-body, nested-handler-exits, ssa-try-catch, ssa-try-in-handler, try-in-handler run equal.
- **Microsoft RTTI**: each class of UnitData::rtti gets a locator in the VM's shape (its descriptor, then its chain of
  descriptors up the single-inheritance line), laid in the word in front of its vftable (Global::prefixWord); a type
  descriptor is a type_info (vftable 0, the undecorated cache, the decorated name), and `addr @??_R0...` names it.
  Natives: `__RTtypeid`, `__RTCastToVoid`, `__RTDynamicCast` (a failed cast to a reference refused as std::bad_cast;
  a vfdelta not 0 refused), `__std_type_info_compare/hash/name` (name undecorates the builtins and `struct X`/`class X`,
  else refused by name). typeid-ms, ssa-flow-shapes, dynamic-cast, dynamic-cast-void run equal.
- Natives: `__std_exception_copy`/`_destroy` (vcruntime's {what, doFree}), QueryPerformanceCounter/Frequency (100 ns),
  GetSystemTimePreciseAsFileTime, Sleep, `_errno`, the Microsoft nothrow `new`/`new[]`, vsnprintf over Microsoft's
  pointer va_list; threads on one thread as pthreads are - CreateThread runs its start at once, SRW locks are held
  mutexes, WaitForSingleObject, CloseHandle, GetActiveProcessorCount 1.
- return-virtual-base-reference runs equal: w95's most-derived flag (m8-irvb) passes the second parameter, so the VM's
  "a call passing 1 of its 2 parameters" no longer fires. Nothing to un-refuse in src/vm.

### Open question 1, decided

**`-run` runs the whole of the language cxx3 compiles, at -O0, from the SSA, on both ABIs**, with the C and C++ runtime as
natives inside the VM: what a case does is answered, or refused by name - never guessed.

- **Runs**: classes by value (sret, by-value copies), virtual dispatch, virtual bases, member pointers (Microsoft's int
  data member pointer), exceptions on both ABIs - Itanium's invoke and landing pads (type match through si/vmi
  type_info, void *, virtual bases, throw(...) filters, std::terminate and set_unexpected) and Microsoft's dispatch and
  cleanup funclets (catch objects built before unwinding, nested trys in handlers, noexcept and destructor-throws
  terminate); RTTI (`__dynamic_cast`; Microsoft's locators), thread_local through either ABI's wrapper, varargs (System V
  and Microsoft va_list), dynamic initialisation and atexit/`__cxa_atexit` in order, function-local statics on both
  guards, x87 long double exact on an x87 host, two translation units linked by symbol, threads run one at a time.
- **Natives**: 192 named symbols in VmMachine.cpp's `sym ==` tests plus the `<ctype.h>` twelve - stdio, the heap and
  operator new/delete in both manglings, string.h, math, strto*, the C++ runtime's exception, guard and RTTI entries,
  POSIX's block (files, directories, stat, glob, posix_spawn, waitpid, pthreads), and 47 of Microsoft's (the CRT,
  vcruntime, Win32's clocks, threads and locks).
- **Refused by name, and why** (Windows' four): the 50-million-step cap (algorithm-sort-large: the program's own 50
  million steps at -O0, on both hosts); long-double-values' `%L` (a long double the host cannot hold exactly - software
  x87 not built); new-header (operator new past the heap on the Microsoft ABI: no Microsoft std::bad_alloc of its shape);
  windows-unwind-api (RtlCaptureContext: a CPU context the VM has no registers for). Beyond the suite: a native the VM
  lacks, a pad of no known shape, multiple-inheritance RTTI, a failed dynamic_cast to a reference. Cross-run on Linux
  as x86_64-windows, string-stoi's strtold also refuses, and typeid.cpp (.notarget there: its own Itanium type_info) traps.

**M8.7 closed, the measures**: x86_64-linux 1176 / 1177 equal, differ 0, the one refusal the step cap; x86_64-windows
1145 / 1149 equal, 0 wrong, four refused by name. tests/vm.ceiling holds both.

### 2026-12-19, lane m8vm13: three of Windows' four refusals run

**The measure**: Windows -run 1148 / 1149 equal, wrong 0, at 11e6b85e: the three cases equal on winride (cl /W4 /WX
build clean), with a sample of 62 more (every 20th case) all equal, run at one processor; the full census was not run
at one processor, so 1148 is 1145 plus the three. x86_64-linux 1176 / 1177, differ 0 (the step cap). Cross-run as
x86_64-windows on Linux: 1150 / 1177 (1148 at vm12), only typeid's known trap and string-stoi's strtold left.
Ceilings: x86_64-linux 1176, x86_64-windows 1148.

- **long-double-values**: on the Microsoft ABI a long double is a double (Image::microsoft), so `%L` there prints the
  double's value as `%` without the `L` would; `%La` stays refused (cl's hex digits are not the host's).
- **new-header**: Microsoft's `operator new`/`new[]` past the heap runs the new handler as Itanium's does, then throws
  `<new>`'s own std::bad_alloc - an object of {vftable, "bad allocation", no free} thrown through the unit's ThrowInfo
  `_TI..?AVbad_alloc@std@@` (translate() names it and the vftable as stubs). A unit that throws no bad_alloc itself has
  no ThrowInfo for it: refused by name there. A handler that throws under Microsoft's new is refused by name.
- **windows-unwind-api**: `RtlCaptureContext` writes the caller's Rsp and a Rip inside its function's VM address (no
  other register); `RtlLookupFunctionEntry` answers from the VM's own table (each defined function spans its 16 bytes
  from kFuncBase, ImageBase kFuncBase, no unwind data); `RtlVirtualUnwind` has no native and stays refused by name.
  `__uncaught_exception(s)`/`std::uncaught_exception` answer 0 before any throw and are refused by name after one.
- **algorithm-sort-large stays refused** (the step cap): measured on Linux with the cap at 1,000 million, the VM ran
  ~75 million steps a second and had printed 4 of the case's 8 lines when the cap stopped it at 13.3 s - the program
  needs well over 2,000 million steps at -O0, past vm.sh's 20-second CPU limit. The cap is not the only limit, so it
  stays 50 million.

### 2026-12-19, the full Windows census at main ce1265c1

**The measure**: x86_64-windows -run 1148 / 1149 equal, differ 0, did not compile 0 - the census lane m8vm13 owed,
now run whole. The one refusal is algorithm-sort-large ("the 50-million-step cap"). Run on winride: cxx3-msvc.exe built
by cl from ce1265c1 (6.5 minutes), then `tests/vm.sh --one` over every case in eight parts of about 65 seconds each, all
at one processor (`/belownormal /affinity 1`); counted as vm.sh counts. tests/vm.ceiling's x86_64-windows 1148 stands.

### 2026-12-20, lane m8vm14: the VM made faster, and algorithm-sort-large runs

**The measure**: algorithm-sort-large runs equal under -run within vm.sh's unchanged `ulimit -t 20` - x86_64-linux
1177 / 1177 and x86_64-windows 1149 / 1149 equal, differ 0, did not compile 0, no refusal left in either census.
Steps per second on Linux (the case run to the old 50-million cap, CPU less its 0.11 s compile): main 35957632 0.78 s,
about 64 million a second on a loaded box (75 million measured by m8vm13); with the allocation fixes 0.16 s, about 310
million - roughly 5x, past the 1.4x the slice asked. The whole case now runs in 8.1 s CPU. vm.sh's whole run (JOBS=2)
38 s -> 31 s wall; pipelined-loops and ssa-loops are too short to time (0.03 s -> 0.02 s, mostly compile).
Ceilings: x86_64-linux 1177, x86_64-windows 1149.

- **Where a step's time went**: heap allocation, not dispatch. Every edge built a `std::vector` for its parallel move;
  every call built one for its arguments, built a Frame whose register file was allocated, then copied it (a second
  allocation) onto the stack; and a load or store of width `w` was a `memcpy` of a variable size (a library call).
- **What changed** (src/vm/VmMachine.cpp only; no answer changes): loads and stores of 1, 2, 4 and 8 bytes are
  fixed-size copies; an edge's move goes through one reused vector (`edge()`, also CatchRet's); call arguments come
  from a pool of reused vectors; a popped frame's register file goes to a pool (`popFrame()`, at most 256) that the next
  call takes; the new Frame is moved, not copied; the running frame and function are looked up again only after a
  call, a return or a funclet's end (`fresh`).
- **The step cap's meaning changed**: kMaxSteps 50 -> 4,000 million, because a step costs about a fifth of what it
  did. At ~300 million a second the cap is ~13 s of CPU, inside vm.sh's 20 s with the compile, so a runaway program is
  still refused by name ("the 4000-million-step cap", the reason now made from kMaxSteps) rather than killed by ulimit.
- **Windows**: cl /W4 /WX built clean on winride (_CL_=/MP3); the full census ran there as eight parts of every eighth
  case, three at a time under `/belownormal /affinity 7`, in 217 s.
