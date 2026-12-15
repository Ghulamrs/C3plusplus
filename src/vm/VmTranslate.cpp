#include "Vm.h"

#include "../Abi.h"

#include <cstring>
#include <map>

namespace vm {

namespace {

struct Translator {
    const ir::Module &m;
    const TypeTable &types;
    const Target &target;
    Image img;
    std::map<std::string, long long> dataAt;    // a global's or a string's address
    std::map<std::string, int> funcAt;          // a function's index in img.functions
    int word;

    Translator(const ir::Module &mod, const TypeTable &t, const Target &tg) : m(mod), types(t), target(tg), word(tg.sizeOf(Kind::Pointer)) {}

    const Type &T(TypeId id) const { return *types.type(id); }
    bool isFloat(TypeId id) const { return id.valid() && T(id).isFloating(); }
    // A value's width in a register: a class or an array is its address.
    int width(TypeId id) const {
        if (!id.valid()) return 0;
        const Type &t = T(id);
        if (t.isVoid()) return 0;
        if (t.isBool()) return 1;
        if (t.isInteger() || t.isFloating()) return t.size(target);
        return word;
    }
    bool isSigned(TypeId id) const { return id.valid() && T(id).isInteger() && T(id).isSigned(target); }

    int function(const std::string &sym) {
        std::map<std::string, int>::const_iterator it = funcAt.find(sym);
        if (it != funcAt.end()) return it->second;
        VFunc f;
        f.symbol = sym;
        img.functions.push_back(f);
        return funcAt[sym] = static_cast<int>(img.functions.size()) - 1;
    }

    void layData();
    void body(const ir::Function &f, VFunc &out);
    long long stub(const std::string &sym);
    long long dataOf(const std::string &sym) {
        std::map<std::string, long long>::const_iterator it = dataAt.find(sym);
        return it != dataAt.end() ? it->second : m.find(sym).valid() ? 0 : stub(sym);
    }
};

void put(std::vector<std::uint8_t> &d, long long at, int size, unsigned long long v) {
    for (int k = 0; k < size && k < 8; k++) d[static_cast<std::size_t>(at + k)] = static_cast<std::uint8_t>(v >> (8 * k));
}

// The runtime's own data, 0 for a symbol that is none: a vtable of 16 slots, each a function the VM refuses by name; a
// builtin's type_info (its vtable, its name); a type's name.
long long Translator::stub(const std::string &sym) {
    if (sym.compare(0, 17, "_ZTVN10__cxxabiv1") != 0 && sym.compare(0, 4, "_ZTI") != 0 && sym.compare(0, 4, "_ZTS") != 0) return 0;
    if (const std::uint64_t had = img.stub(sym)) return static_cast<long long>(had);
    std::vector<std::uint8_t> &d = img.data;
    const std::string name = sym.substr(4);
    long long at = 0;
    if (sym[3] == 'S') {
        at = kDataBase + static_cast<long long>(d.size());
        d.insert(d.end(), name.begin(), name.end());
        d.push_back(0);
    } else if (sym[3] == 'I') {
        // A pointer's is a __pointer_type_info: its qualifiers' flags at 16 and its pointee's type_info at 24.
        const bool pointer = !name.empty() && name[0] == 'P';
        std::size_t q = 1;
        unsigned flags = 0;
        for (; pointer && q < name.size() && std::strchr("KVr", name[q]) != nullptr; q++) flags |= name[q] == 'K' ? 1u : name[q] == 'V' ? 2u : 4u;
        const long long pointee = pointer ? dataOf("_ZTI" + name.substr(q)) : 0;
        // A class's defined elsewhere has a vtable of no kind the unwinder knows (Machine::kind), so it is refused, not guessed.
        const bool builtin = name.size() == 1 || (name.size() == 2 && name[0] == 'D');
        const long long vt = stub(pointer ? "_ZTVN10__cxxabiv119__pointer_type_infoE" : builtin ? "_ZTVN10__cxxabiv123__fundamental_type_infoE"
                                  : "_ZTV (a class's type_info this unit does not define)");
        const long long str = stub("_ZTS" + name);
        while (d.size() % 8 != 0) d.push_back(0);
        at = kDataBase + static_cast<long long>(d.size());
        d.resize(d.size() + 32, 0);
        put(d, at - kDataBase, 8, static_cast<unsigned long long>(vt + 16));
        put(d, at - kDataBase + 8, 8, static_cast<unsigned long long>(str));
        put(d, at - kDataBase + 16, 4, flags);
        put(d, at - kDataBase + 24, 8, static_cast<unsigned long long>(pointee));
    } else {
        const int slot = function(sym + "'s slot (the runtime's vtable)");
        while (d.size() % 8 != 0) d.push_back(0);
        at = kDataBase + static_cast<long long>(d.size());
        d.resize(d.size() + 18 * 8, 0);
        for (int k = 2; k < 18; k++) put(d, at - kDataBase + 8 * k, 8, funcAddress(slot));
    }
    img.stubs.push_back(std::make_pair(sym, static_cast<std::uint64_t>(at)));
    return at;
}

void Translator::layData() {
    std::vector<std::uint8_t> &d = img.data;
    auto place = [&](int size, int align) {
        if (align < 1) align = 1;
        while ((kDataBase + static_cast<long long>(d.size())) % align != 0) d.push_back(0);
        const long long at = kDataBase + static_cast<long long>(d.size());
        d.resize(d.size() + static_cast<std::size_t>(size > 0 ? size : 1), 0);
        return at;
    };
    for (const StringLit &s : m.data.strings) {
        const long long at = place(static_cast<int>(s.bytes.size()) + (s.width > 0 ? s.width : 1), s.width > 0 ? s.width : 1);
        std::memcpy(&d[static_cast<std::size_t>(at - kDataBase)], s.bytes.data(), s.bytes.size());
        dataAt[s.label] = at;
    }
    for (const Global &g : m.data.globals) {
        const Type &t = T(g.type);
        int align = t.align(target);
        if (g.align > align) align = g.align;
        dataAt[g.symbol] = place(t.size(target), align);
    }
    for (const Global &g : m.data.globals) {
        const long long base = dataAt[g.symbol] - kDataBase;
        for (const GlobalPiece &p : g.init) {
            unsigned long long v = static_cast<unsigned long long>(p.value);
            if (!p.symbol.empty()) {
                std::map<std::string, long long>::const_iterator it = dataAt.find(p.symbol);
                const ir::FuncId fid = m.find(p.symbol);
                if (it != dataAt.end()) v += static_cast<unsigned long long>(it->second);
                else if (fid.valid() || p.symbol == "__cxa_pure_virtual") v += funcAddress(function(p.symbol));
                else if (const long long s = stub(p.symbol)) v += static_cast<unsigned long long>(s);
                else { img.refused = "static data naming '" + p.symbol + "', which the VM has no data for"; return; }
            }
            put(d, base + p.offset, p.size, v);
        }
    }
}

void Translator::body(const ir::Function &f, VFunc &out) {
    out.defined = true;
    out.registers = static_cast<int>(f.values.size());
    auto refuse = [&](const std::string &why) {
        VInst r; r.op = VOp::Refuse; r.imm = static_cast<long long>(out.refusals.size());
        out.refusals.push_back(why);
        out.code.push_back(r);
    };
    auto slot = [&](int size, int align) {
        if (align < 1) align = 1;
        if (align > out.frameAlign) out.frameAlign = align;
        out.frameBytes = (out.frameBytes + align - 1) / align * align;
        const int at = out.frameBytes;
        out.frameBytes += size > 0 ? size : 1;
        return at;
    };
    std::vector<int> allocaAt;
    for (const ir::AllocaInfo &a : f.frame) {
        const Type &t = T(a.type);
        int align = t.align(target);
        if (a.align > align) align = a.align;
        allocaAt.push_back(slot(t.size(target), align));
    }
    for (const ir::ValueId p : f.params) {
        const TypeId pt = f.value(p).type;
        ArgKind k = ArgKind();
        k.reg = p.v; k.w = static_cast<std::uint8_t>(width(pt)); k.fl = isFloat(pt) ? k.w : 0; k.sgn = isSigned(pt);
        const bool object = pt.valid() && T(pt).isStructOrUnion();
        k.object = object; k.size = object ? static_cast<std::uint32_t>(T(pt).size(target)) : 0;
        out.params.push_back(p.v);
        out.paramKinds.push_back(k);
        out.paramSlot.push_back(object ? slot(T(pt).size(target), T(pt).align(target)) : -1);
    }
    if (f.sret.valid()) out.sretReg = f.sret.v;
    std::map<std::uint32_t, long long> blockPc;
    auto edge = [&](const ir::Succ &s) {
        EdgeMove e;
        for (std::uint32_t n = 0; n < s.count; n++) {
            e.to.push_back(f.block(s.block).params[n].v);
            e.from.push_back(f.arg(s, n).v);
        }
        e.target = s.block.v;
        out.edges.push_back(e);
        return static_cast<long long>(out.edges.size()) - 1;
    };
    // Each Itanium landing pad: its catchpad's or cleanuppad's chain, which the unwinder reads to choose the selector.
    std::map<std::uint32_t, int> padOf;
    for (const ir::BlockId b : f.blocks) {
        const ir::Block &blk = f.block(b);
        if (!blk.pad) continue;
        Pad p = Pad();
        p.pc = b.v;
        const ir::Inst *first = blk.insts.empty() ? nullptr : &f.inst(blk.insts[0]);
        if (first == nullptr || (first->op != ir::Op::CatchPad && first->op != ir::Op::CleanupPad) || first->count != 0 || blk.params.size() != 2)
            p.refused = "exceptions: a landing pad of the Microsoft shape";
        else {
            p.ptr = blk.params[0].v; p.sel = blk.params[1].v;
            p.cleanup = first->op == ir::Op::CleanupPad || (first->bits & 1) != 0;
            for (std::size_t n = 0; n < first->syms.size() && n < first->cases.size(); n++) {
                if (first->cases[n] < 0) p.refused = "exceptions: a dynamic exception specification";
                const long long ti = first->syms[n].empty() ? 0 : dataOf(first->syms[n]);
                if (!first->syms[n].empty() && ti == 0) p.refused = "exceptions: a catch of '" + first->syms[n] + "', which the VM has no data for";
                p.types.push_back(static_cast<std::uint64_t>(ti));
                p.indices.push_back(first->cases[n]);
            }
        }
        padOf[b.v] = static_cast<int>(out.pads.size());
        out.pads.push_back(p);
    }
    for (const ir::BlockId b : f.blocks) {
        blockPc[b.v] = static_cast<long long>(out.code.size());
        const ir::Block &blk = f.block(b);
        if (blk.pad && !out.pads[static_cast<std::size_t>(padOf[b.v])].refused.empty()) { refuse(out.pads[static_cast<std::size_t>(padOf[b.v])].refused); continue; }
        std::vector<ir::InstId> all = blk.insts;
        if (blk.term.valid() && (all.empty() || all.back().v != blk.term.v)) all.push_back(blk.term);
        for (const ir::InstId id : all) {
            const ir::Inst &i = f.inst(id);
            VInst v;
            v.a = i.result.v;
            auto opnd = [&](std::uint32_t n) { return f.operand(i, n).v; };
            auto opType = [&](std::uint32_t n) { return f.value(f.operand(i, n)).type; };
            const int rw = width(i.type);
            switch (i.op) {
            case ir::Op::IConst: case ir::Op::Null: case ir::Op::Undef:
                v.op = VOp::Const; v.w = static_cast<std::uint8_t>(rw); v.imm = i.op == ir::Op::IConst ? i.k : 0;
                break;
            case ir::Op::FConst: {
                if (T(i.type).isX87(target)) { refuse("a long double"); continue; }
                double d = 0;
                if (rw == 4) { float x; const std::uint32_t bits = static_cast<std::uint32_t>(i.bits); std::memcpy(&x, &bits, 4); d = x; }
                else std::memcpy(&d, &i.bits, 8);
                v.op = VOp::Const; v.w = 8; std::memcpy(&v.imm, &d, 8);
                break;
            }
            case ir::Op::Addr: {
                v.op = VOp::Const; v.w = 8;
                std::map<std::string, long long>::const_iterator it = dataAt.find(i.sym);
                if (it != dataAt.end()) v.imm = it->second + i.k;     // a vtable's address point is its group's +16
                else if (i.sym.compare(0, 4, "_ZTV") == 0 || i.sym.compare(0, 4, "_ZTT") == 0) { refuse("a vtable this unit does not define"); continue; }
                else if (i.sym == "stdin" || i.sym == "stdout" || i.sym == "stderr") {
                    std::vector<std::uint8_t> &d = img.data;
                    while (d.size() % 8 != 0) d.push_back(0);
                    v.imm = dataAt[i.sym] = kDataBase + static_cast<long long>(d.size());
                    d.resize(d.size() + 8, 0);
                    put(d, v.imm - kDataBase, 8, kFileBase + 16 * (i.sym == "stdin" ? 0 : i.sym == "stdout" ? 1 : 2));
                } else if (!m.find(i.sym).valid() && stub(i.sym) != 0) v.imm = stub(i.sym) + i.k;
                else if (!m.find(i.sym).valid() && i.sym.compare(0, 3, "_ZT") == 0) { refuse("data '" + i.sym + "', which the VM has none of"); continue; }
                else v.imm = static_cast<long long>(funcAddress(function(i.sym)));
                break;
            }
            case ir::Op::Alloca:
                v.op = VOp::FrameAddr; v.imm = allocaAt[static_cast<std::size_t>(i.k)];
                break;
            case ir::Op::Load: {
                const Type &t = T(i.type);
                if (t.isX87(target)) { refuse("a long double"); continue; }
                if (t.isArray()) { v.op = VOp::Copy; v.b = opnd(0); break; }
                if (t.isStructOrUnion()) {
                    VInst fa; fa.op = VOp::FrameAddr; fa.a = i.result.v; fa.imm = slot(t.size(target), t.align(target));
                    out.code.push_back(fa);
                    v.op = VOp::Memcpy; v.a = i.result.v; v.b = opnd(0); v.imm = t.size(target);
                    break;
                }
                v.op = VOp::Load; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw); v.sgn = isSigned(i.type);
                v.fl = isFloat(i.type) ? static_cast<std::uint8_t>(rw) : 0;
                break;
            }
            case ir::Op::Store: {
                const TypeId vt = opType(1);
                if (vt.valid() && T(vt).isX87(target)) { refuse("a long double"); continue; }
                if (vt.valid() && T(vt).isStructOrUnion()) { v.op = VOp::Memcpy; v.a = opnd(0); v.b = opnd(1); v.imm = T(vt).size(target); break; }
                v.op = VOp::Store; v.a = opnd(0); v.b = opnd(1); v.w = static_cast<std::uint8_t>(width(vt));
                v.fl = isFloat(vt) ? v.w : 0;
                break;
            }
            case ir::Op::Memcpy: v.op = VOp::Memcpy; v.a = opnd(0); v.b = opnd(1); v.imm = i.k; break;
            case ir::Op::Memset:
                if (i.count != 1) { refuse("a memset of a value"); continue; }
                v.op = VOp::Memset; v.a = opnd(0); v.imm = i.k;
                break;
            case ir::Op::Gep:
                if (i.count == 1) { v.op = VOp::AddImm; v.b = opnd(0); v.imm = i.k; v.w = static_cast<std::uint8_t>(word); }
                else { v.op = VOp::Bin; v.op2 = static_cast<std::uint8_t>(ir::Op::Add); v.b = opnd(0); v.c = opnd(1); v.w = static_cast<std::uint8_t>(word); }
                break;
            case ir::Op::Add: case ir::Op::Sub: case ir::Op::Mul: case ir::Op::SDiv: case ir::Op::UDiv: case ir::Op::SRem:
            case ir::Op::URem: case ir::Op::SMulH: case ir::Op::UMulH: case ir::Op::And: case ir::Op::Or: case ir::Op::Xor:
            case ir::Op::Shl: case ir::Op::LShr: case ir::Op::AShr:
                v.op = VOp::Bin; v.op2 = static_cast<std::uint8_t>(i.op); v.b = opnd(0); v.c = opnd(1); v.w = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::Neg: case ir::Op::Not:
                v.op = i.op == ir::Op::Neg ? VOp::Neg : VOp::Not; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::ICmp:
                v.op = VOp::ICmp; v.op2 = static_cast<std::uint8_t>(i.cc); v.b = opnd(0); v.c = opnd(1);
                v.w = static_cast<std::uint8_t>(width(opType(0)));
                break;
            case ir::Op::FAdd: case ir::Op::FSub: case ir::Op::FMul: case ir::Op::FDiv:
                if (T(i.type).isX87(target)) { refuse("a long double"); continue; }
                v.op = VOp::FBin; v.op2 = static_cast<std::uint8_t>(i.op); v.b = opnd(0); v.c = opnd(1); v.fl = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::FNeg: v.op = VOp::FNeg; v.b = opnd(0); break;
            case ir::Op::FCmp:
                if (T(opType(0)).isX87(target)) { refuse("a long double"); continue; }
                v.op = VOp::FCmp; v.op2 = static_cast<std::uint8_t>(i.cc); v.b = opnd(0); v.c = opnd(1);
                break;
            case ir::Op::Trunc: case ir::Op::ZExt: case ir::Op::PtrToInt: case ir::Op::IntToPtr: case ir::Op::Bitcast:
                if (isFloat(i.type) != isFloat(opType(0))) { refuse("a bitcast between a float and an integer"); continue; }
                v.op = isFloat(i.type) ? VOp::Copy : VOp::Trunc; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw ? rw : word);
                break;
            case ir::Op::SExt:
                v.op = VOp::SExt; v.b = opnd(0); v.w = static_cast<std::uint8_t>(width(opType(0))); v.w2 = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::FpToSi: case ir::Op::FpToUi:
                if (T(opType(0)).isX87(target)) { refuse("a long double"); continue; }
                v.op = VOp::FToI; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw); v.sgn = i.op == ir::Op::FpToSi;
                break;
            case ir::Op::SiToFp: case ir::Op::UiToFp:
                if (T(i.type).isX87(target)) { refuse("a long double"); continue; }
                v.op = VOp::IToF; v.b = opnd(0); v.w = static_cast<std::uint8_t>(width(opType(0))); v.sgn = i.op == ir::Op::SiToFp;
                v.fl = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::FpExt: case ir::Op::FpTrunc:
                if (T(i.type).isX87(target) || T(opType(0)).isX87(target)) { refuse("a long double"); continue; }
                v.op = rw == 4 ? VOp::FTrunc : VOp::Copy; v.b = opnd(0);
                break;
            case ir::Op::Select:
                v.op = VOp::Select; v.b = opnd(0); v.c = opnd(1); v.imm = opnd(2);
                break;
            case ir::Op::Br: v.op = VOp::Edge; v.imm = edge(i.succ[0]); break;
            case ir::Op::CondBr:
                v.op = VOp::CondJump; v.b = opnd(0); v.imm = edge(i.succ[0]); v.c = static_cast<std::uint32_t>(edge(i.succ[1]));
                break;
            case ir::Op::Switch: {
                SwitchTable t;
                t.deflt = edge(i.succ[0]);
                for (std::size_t n = 1; n < i.succ.size(); n++) { t.values.push_back(i.cases[n - 1]); t.targets.push_back(edge(i.succ[n])); }
                out.switches.push_back(t);
                v.op = VOp::Switch; v.b = opnd(0); v.w = static_cast<std::uint8_t>(width(opType(0)));
                v.imm = static_cast<long long>(out.switches.size()) - 1;
                break;
            }
            case ir::Op::Ret:
                if (i.count == 0) { v.op = VOp::RetVoid; break; }
                v.op = VOp::Ret; v.b = opnd(0);
                if (!f.sret.valid() && f.returns.valid() && T(f.returns).isStructOrUnion()) v.imm = T(f.returns).size(target);   // into the caller's slot
                break;
            case ir::Op::Unreachable: case ir::Op::Trap: v.op = VOp::Trap; break;
            case ir::Op::CatchPad: case ir::Op::CleanupPad: continue;     // the unwinder reads them (padOf)
            case ir::Op::Call: case ir::Op::Invoke: {
                const ir::CallInfo &c = f.calls[i.call];
                if (i.type.valid() && T(i.type).isStructOrUnion()) { refuse("a call returning a class by value"); continue; }
                if (c.sret && !out.sretReg) { refuse("a call built in a result pointer this function has none of"); continue; }
                const std::uint32_t first = c.symbol.empty() ? 1 : 0;
                CallSite s;
                s.symbol = c.symbol;
                s.sret = c.sret;
                s.resultAt = c.resultAlloca >= 0 ? allocaAt[static_cast<std::size_t>(c.resultAlloca)] : -1;
                s.callee = c.symbol.empty() ? -1 : function(c.symbol);
                for (std::uint32_t n = first; n < i.count; n++) {
                    const TypeId at = opType(n);
                    ArgKind k = ArgKind();
                    k.reg = opnd(n); k.w = static_cast<std::uint8_t>(width(at)); k.fl = isFloat(at) ? k.w : 0; k.sgn = isSigned(at);
                    if (at.valid() && T(at).isX87(target)) { refuse("a long double argument"); goto next; }
                    k.object = at.valid() && T(at).isStructOrUnion(); k.size = k.object ? static_cast<std::uint32_t>(T(at).size(target)) : 0;
                    k.copyAt = -1;
                    const std::size_t p = n - first;      // the signature's parameters count `this`, as the selector reads them
                    if (c.signature.valid() && p < T(c.signature).params().size() && at.valid() && T(at).isPointer()) {
                        const Type &pt = *T(c.signature).params()[p];
                        if (pt.isStructOrUnion() && !pt.isMemberFunctionPointer() && !Abi::passedByAddress(pt, target)) {     // the callee's own copy
                            k.object = 1; k.size = static_cast<std::uint32_t>(pt.size(target));
                            k.copyAt = slot(pt.size(target), pt.align(target));
                        }
                    }
                    s.args.push_back(k);
                }
                s.retW = static_cast<std::uint8_t>(rw); s.retFl = isFloat(i.type) ? static_cast<std::uint8_t>(rw) : 0;
                if (i.op == ir::Op::Invoke) {
                    const std::map<std::uint32_t, int>::const_iterator pad = padOf.find(i.succ[1].block.v);
                    if (pad == padOf.end()) { refuse("exceptions: an invoke unwinding to a block that is no pad"); continue; }
                    s.pad = pad->second;
                }
                out.calls.push_back(s);
                v.op = c.symbol.empty() ? VOp::CallInd : VOp::Call; v.b = c.symbol.empty() ? opnd(0) : 0;
                v.imm = static_cast<long long>(out.calls.size()) - 1;
                if (i.op == ir::Op::Invoke) {      // the call, then its normal edge: the unwinder finds the call at pc - 1
                    out.code.push_back(v);
                    v = VInst(); v.op = VOp::Edge; v.imm = edge(i.succ[0]);
                }
                break;
            }
            case ir::Op::TlsAddr: refuse("thread_local"); continue;
            // A va_list holds the address of the next word of the frame's own variadic area (Machine::call).
            case ir::Op::VaStart: v.op = VOp::VaStart; v.a = opnd(0); break;
            case ir::Op::VaEnd: continue;
            case ir::Op::VaArg:
                if (T(i.type).isX87(target) || T(i.type).isStructOrUnion()) { refuse("va_arg of a long double or a class"); continue; }
                v.op = VOp::VaArg; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw); v.fl = isFloat(i.type) ? static_cast<std::uint8_t>(rw) : 0;
                break;
            default: refuse("exceptions: " + ir::opName(i.op)); continue;
            }
            out.code.push_back(v);
        next:;
        }
    }
    for (EdgeMove &e : out.edges) e.target = blockPc[static_cast<std::uint32_t>(e.target)];
    for (Pad &p : out.pads) p.pc = blockPc[static_cast<std::uint32_t>(p.pc)];
    out.frameBytes = (out.frameBytes + 15) / 16 * 16;
}

}   // namespace

Image translate(const ir::Module &m, const TypeTable &types, const Target &target) {
    Translator t(m, types, target);
    t.img.word = t.word;
    for (std::size_t n = 1; n < m.functions.size(); n++) t.function(m.functions[n].symbol);
    t.layData();
    if (!t.img.refused.empty()) return t.img;
    for (std::size_t n = 1; n < m.functions.size(); n++) {
        const ir::Function &f = m.functions[n];
        if (f.blocks.empty()) continue;
        const int at = t.function(f.symbol);
        VFunc built;
        built.symbol = f.symbol;
        t.body(f, built);
        t.img.functions[static_cast<std::size_t>(at)] = built;
    }
    // Itanium's C1/C2 and D1/D2 are one body where the unit defines only one of them (no virtual base): call either.
    for (VFunc &f : t.img.functions) {
        if (f.defined) continue;
        static const char *const pairs[][2] = {{"C1E", "C2E"}, {"C2E", "C1E"}, {"D1E", "D2E"}, {"D2E", "D1E"}};
        for (const auto &p : pairs) {
            const std::size_t at = f.symbol.compare(0, 2, "_Z") == 0 ? f.symbol.find(p[0]) : std::string::npos;
            if (at == std::string::npos) continue;
            std::map<std::string, int>::const_iterator other = t.funcAt.find(std::string(f.symbol).replace(at, 3, p[1]));
            if (other == t.funcAt.end() || !t.img.functions[static_cast<std::size_t>(other->second)].defined) continue;
            const std::string symbol = f.symbol;
            f = t.img.functions[static_cast<std::size_t>(other->second)];
            f.symbol = symbol;
            break;
        }
    }
    std::map<std::string, int>::const_iterator it = t.funcAt.find("main");
    if (it != t.funcAt.end() && t.img.functions[static_cast<std::size_t>(it->second)].defined) t.img.entry = it->second;
    if (!m.data.initFunction.empty()) {
        it = t.funcAt.find(m.data.initFunction);
        if (it != t.funcAt.end()) t.img.init = it->second;
    }
    return t.img;
}

}   // namespace vm
