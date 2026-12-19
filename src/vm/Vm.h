#pragma once

// **The VM** (M8.7, doc-cxx3/M8-PLAN-vm.md): compilerpp's machine - one flat byte memory, null at 0, a step cap - fed
// from the -O0 SSA of `ir::Module`. A register file per frame, one slot per SSA value; word and layout from `Target`.
// What it cannot run is refused by name when reached ("not run: ..."), never answered wrongly.

#include "../Type.h"
#include "../ir/Ir.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace vm {

const long long kMemory = 64LL * 1024 * 1024, kStack = 8LL * 1024 * 1024, kMaxSteps = 4000LL * 1000 * 1000;
// A function's address: kFuncBase + 16 x its index, never in memory, its low bit clear as Itanium's member pointers need.
const std::uint64_t kFuncBase = 0x7f000000ULL;
inline std::uint64_t funcAddress(int index) { return kFuncBase + 16ULL * static_cast<std::uint64_t>(index); }
inline int funcIndex(std::uint64_t p, std::size_t count) {
    return p < kFuncBase || (p - kFuncBase) % 16 != 0 || (p - kFuncBase) / 16 >= count ? -1 : static_cast<int>((p - kFuncBase) / 16);
}

enum class VOp : std::uint8_t {
    Const, FrameAddr, Load, Store, Memcpy, Memset, Copy, Bin, ICmp, FCmp, FBin, FNeg, Neg, Not,
    Trunc, SExt, FToI, IToF, FTrunc, AddImm, Select, CondJump, Switch, Edge, Call, CallInd, Ret, RetVoid, Refuse, Trap,
    VaStart, VaArg, TlsConst, CatchRet, CleanupRet
};

// One instruction: registers a, b, c; `w` an operand's width in bytes, `fl` a float's width, `op2` the ir::Op or ir::Cmp.
struct VInst {
    VOp op;
    std::uint8_t w, w2, sgn, fl, op2;
    std::uint32_t a, b, c;
    long long imm;
    VInst() : op(VOp::Refuse), w(0), w2(0), sgn(0), fl(0), op2(0), a(0), b(0), c(0), imm(0) {}
};

// `copyAt`: a plain class passed by value is copied by the caller into this frame offset, its address passed.
struct ArgKind { std::uint32_t reg; std::uint8_t w, fl, sgn, object; std::uint32_t size; int copyAt; };
// `resultAt`: the frame offset a class result comes back into, -1 none; `sret`: the caller's own result pointer passed on;
// `pad`: an invoke's landing pad in VFunc::pads, -1 for a call that unwinds out of the frame; `once`: run once a thread
// (Microsoft's __tls_init has no guard of its own - the CRT's __tls_guard is it).
struct CallSite {
    std::string symbol; int callee; std::vector<ArgKind> args; std::uint8_t retFl, retW, sret; int resultAt; int pad = -1;
    bool once = false;
};
// A Microsoft handler: block, pc, type descriptor (0: catch (...)), flags (1 reference, 2 const), its slot's register.
struct MsHandler { std::uint32_t block; long long pc; std::uint64_t desc; std::uint8_t bits; std::uint32_t slot; };
// An Itanium landing pad: the registers the exception and the selector arrive in, the chain's type_info addresses (0 for
// catch (...)) with their selector indices, and whether it lands with no type matched (a cleanup, selector 0).
// `allowed`: a throw(...) filter's type_infos where its index is below 0, which lands on a type none of them catches.
struct Pad {
    long long pc; std::uint32_t ptr, sel; std::vector<std::uint64_t> types; std::vector<long long> indices; bool cleanup;
    std::string refused; std::vector<std::vector<std::uint64_t> > allowed;
    // Microsoft: a try's dispatch (`handlers`) or a cleanup; `next` the pad it goes on to in this frame (-1 the caller,
    // -2 not found); `around` the handler blocks it sits inside, whose catches stay begun when it lands.
    bool ms = false; long long next = -1; std::vector<std::uint32_t> around; std::vector<MsHandler> handlers;
};
struct EdgeMove { std::vector<std::uint32_t> to, from; long long target; };
struct SwitchTable { std::vector<long long> values, targets; long long deflt; };

struct VFunc {
    std::string symbol;
    std::vector<VInst> code;
    std::vector<std::uint32_t> params;       // the registers the arguments arrive in
    std::vector<ArgKind> paramKinds;
    std::vector<int> paramSlot;              // a class parameter's copy in the frame, -1 for a scalar
    int frameBytes = 0, registers = 0, frameAlign = 16;
    std::uint32_t sretReg = 0;               // the register the result pointer arrives in, 0 for none
    std::vector<CallSite> calls;
    std::vector<EdgeMove> edges;
    std::vector<SwitchTable> switches;
    std::vector<Pad> pads;
    std::vector<std::string> refusals;      // a Refuse instruction's imm indexes here
    bool defined = false;
    bool msNoexcept = false;                 // Microsoft: an exception leaving it ends the program in the search (EHFlags 4)
};

struct Image {
    std::vector<VFunc> functions;
    std::vector<std::uint8_t> data;          // static data, placed at kDataBase
    int entry = -1;
    std::vector<int> inits;                  // each unit's dynamic initialisation, in the units' order
    int word = 8;
    bool vaListArray = false;                // System V's va_list, an array of one tag: a call passes its address
    bool threadLocals = false;               // a thread_local is read through its wrapper or its address
    bool microsoft = false;                  // the Microsoft ABI: long double is a double, std::bad_alloc the unit's own
    std::vector<std::pair<long long, long long> > tls;     // each thread_local's address and size: a thread's own copy
    std::vector<std::pair<std::uint64_t, unsigned> > longs;    // each x87 constant's significand and sign-exponent
    std::string refused;                    // the image could not be made at all, and why
    // The C++ runtime's data the unit names and does not define (a type_info's vtable, a builtin's type_info): stubs, by symbol.
    std::vector<std::pair<std::string, std::uint64_t> > stubs;
    std::uint64_t stub(const std::string &symbol) const {
        for (const auto &s : stubs) if (s.first == symbol) return s.second;
        return 0;
    }
};

const long long kDataBase = 4096;
// The C library's stdin, stdout and stderr: a word of data each holding kFileBase + 16 x (0, 1, 2), never in memory.
const std::uint64_t kFileBase = 0x7e000000ULL;

// An x87 long double: its register holds an index into the machine's values, the host's own x87 value where the host
// has one, else a double - false where the double would not be it exactly (the answer is then refused).
bool x87ToDouble(std::uint64_t significand, unsigned signExp, double &out);
void doubleToX87(double d, std::uint64_t &significand, unsigned &signExp);

// A translation unit's -O0 module and the table its types are in.
struct Unit { const ir::Module *module; const TypeTable *types; };
// The units linked into one image, in the order given, their data laid out by `target`.
Image translate(const std::vector<Unit> &units, const Target &target);
// Runs the image's main; `status` is the program's exit status, false with `why` for a refusal or a trap.
bool run(const Image &image, int &status, std::string &why);

}   // namespace vm
