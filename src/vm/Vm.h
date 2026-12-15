#pragma once

// **The VM** (M8.7, doc-cxx3/M8-PLAN-vm.md): compilerpp's machine - one flat byte memory, null at 0, a step cap - fed
// from the -O0 SSA of `ir::Module`. A register file per frame, one slot per SSA value; word and layout from `Target`.
// What it cannot run is refused by name when reached ("not run: ..."), never answered wrongly.

#include "../Type.h"
#include "../ir/Ir.h"

#include <cstdint>
#include <string>
#include <vector>

namespace vm {

const long long kMemory = 64LL * 1024 * 1024, kStack = 8LL * 1024 * 1024, kMaxSteps = 50LL * 1000 * 1000;
const std::uint64_t kFuncBase = 0x7f000000ULL;     // a function's address: kFuncBase + its index, never in memory

enum class VOp : std::uint8_t {
    Const, FrameAddr, Load, Store, Memcpy, Memset, Copy, Bin, ICmp, FCmp, FBin, FNeg, Neg, Not,
    Trunc, SExt, FToI, IToF, FTrunc, AddImm, Select, CondJump, Switch, Edge, Call, CallInd, Ret, RetVoid, Refuse, Trap
};

// One instruction: registers a, b, c; `w` an operand's width in bytes, `fl` a float's width, `op2` the ir::Op or ir::Cmp.
struct VInst {
    VOp op;
    std::uint8_t w, w2, sgn, fl, op2;
    std::uint32_t a, b, c;
    long long imm;
    VInst() : op(VOp::Refuse), w(0), w2(0), sgn(0), fl(0), op2(0), a(0), b(0), c(0), imm(0) {}
};

struct ArgKind { std::uint32_t reg; std::uint8_t w, fl, sgn, object; std::uint32_t size; };
struct CallSite { std::string symbol; int callee; std::vector<ArgKind> args; std::uint8_t retFl, retW; };
struct EdgeMove { std::vector<std::uint32_t> to, from; long long target; };
struct SwitchTable { std::vector<long long> values, targets; long long deflt; };

struct VFunc {
    std::string symbol;
    std::vector<VInst> code;
    std::vector<std::uint32_t> params;       // the registers the arguments arrive in
    std::vector<ArgKind> paramKinds;
    std::vector<int> paramSlot;              // a class parameter's copy in the frame, -1 for a scalar
    int frameBytes = 0, registers = 0;
    std::vector<CallSite> calls;
    std::vector<EdgeMove> edges;
    std::vector<SwitchTable> switches;
    std::vector<std::string> refusals;       // a Refuse instruction's imm indexes here
    bool defined = false;
};

struct Image {
    std::vector<VFunc> functions;
    std::vector<std::uint8_t> data;          // static data, placed at kDataBase
    int entry = -1, init = -1;
    int word = 8;
    std::string refused;                     // the image could not be made at all, and why
};

const long long kDataBase = 4096;

// The module made into an image, its data laid out by `target`.
Image translate(const ir::Module &m, const TypeTable &types, const Target &target);
// Runs the image's main; `status` is the program's exit status, false with `why` for a refusal or a trap.
bool run(const Image &image, int &status, std::string &why);

}   // namespace vm
