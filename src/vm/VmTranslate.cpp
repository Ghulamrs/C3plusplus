#include "Vm.h"

#include "../Abi.h"

#include <cstring>
#include <map>
#include <set>
#if !defined(_WIN32)
extern char **environ;
#endif

namespace vm {

namespace {

// Several units are linked by symbol (open question 2): a unit's strings and internal-linkage names are its own (`name`
// gives them the unit's number), an inline function or object several units define is the first unit's.
struct Translator {
    const ir::Module *m = nullptr;
    const TypeTable *types = nullptr;
    const Target &target;
    Image img;
    std::map<std::string, long long> dataAt;    // a global's or a string's address
    std::map<std::string, int> funcAt;          // a function's index in img.functions
    std::set<std::string> known, local;         // every unit's function symbols; the unit's own names
    std::map<std::string, int> tlsInit;         // a thread_local some unit defines: its __tls_init, -1 for none
    std::vector<std::vector<bool> > laid;        // by unit, each global: laid here, not folded into an earlier unit's
    int word, unit = 0;

    explicit Translator(const Target &tg) : target(tg), word(tg.sizeOf(Kind::Pointer)) {}
    void enter(const Unit &u, int n) {
        m = u.module; types = u.types; unit = n; local.clear();
        for (const StringLit &s : m->data.strings) local.insert(s.label);
        for (const Global &g : m->data.globals) if (g.isStatic) local.insert(g.symbol);
        for (std::size_t k = 1; k < m->functions.size(); k++) if (m->functions[k].isStatic && !m->functions[k].blocks.empty()) local.insert(m->functions[k].symbol);
    }
    std::string name(const std::string &s) const { return unit > 0 && local.count(s) != 0 ? s + "#" + std::to_string(unit) : s; }

    const Type &T(TypeId id) const { return *types->type(id); }
    bool isFloat(TypeId id) const { return id.valid() && T(id).isFloating(); }
    // A value's width in a register: a class or an array is its address.
    int width(TypeId id) const {
        if (!id.valid()) return 0;
        const Type &t = T(id);
        if (t.isVoid()) return 0;
        if (t.isBool()) return 1;
        if (t.isInteger() || t.isFloating()) return t.size(target);
        if (t.isMemberPointer()) return t.size(target);     // Microsoft's data member pointer is an int, its null -1
        return word;
    }
    bool isSigned(TypeId id) const { return id.valid() && T(id).isInteger() && T(id).isSigned(target); }

    int function(const std::string &raw) {
        const std::string sym = name(raw);
        std::map<std::string, int>::const_iterator it = funcAt.find(sym);
        if (it != funcAt.end()) return it->second;
        VFunc f;
        f.symbol = sym;
        img.functions.push_back(f);
        return funcAt[sym] = static_cast<int>(img.functions.size()) - 1;
    }

    void layData();
    void layThrows();
    void layLocators();
    long long descriptorAt(const std::string &sym);
    void layInit();
    void body(const ir::Function &f, VFunc &out);
    long long stub(const std::string &sym);
    long long environment();
    long long dataOf(const std::string &sym) {
        std::map<std::string, long long>::const_iterator it = dataAt.find(name(sym));
        return it != dataAt.end() ? it->second : known.count(sym) != 0 ? 0 : stub(sym);
    }
};

void put(std::vector<std::uint8_t> &d, long long at, int size, unsigned long long v) {
    for (int k = 0; k < size && k < 8; k++) d[static_cast<std::size_t>(at + k)] = static_cast<std::uint8_t>(v >> (8 * k));
}

// libstdc++'s exception classes, whose vtables' three slots are natives (Machine::native): each one's base, "" for none.
const char *runtimeBase(const std::string &name) {
    if (name == "St8bad_cast" || name == "St13bad_exception" || name == "St9bad_alloc") return "St9exception";
    if (name == "St20bad_array_new_length") return "St9bad_alloc";
    return name == "St9exception" ? "" : nullptr;
}

// POSIX's environ: a word pointing at a copy of the host's environment in data, as the host-built program sees it.
long long Translator::environment() {
#if defined(_WIN32)
    return 0;
#else
    std::map<std::string, long long>::const_iterator had = dataAt.find("environ");
    if (had != dataAt.end()) return had->second;
    std::vector<std::uint8_t> &d = img.data;
    std::vector<long long> at;
    for (char **e = environ; e != nullptr && *e != nullptr; e++) {
        at.push_back(kDataBase + static_cast<long long>(d.size()));
        d.insert(d.end(), *e, *e + std::strlen(*e) + 1);
    }
    while (d.size() % 8 != 0) d.push_back(0);
    const long long vec = kDataBase + static_cast<long long>(d.size());
    d.resize(d.size() + 8 * (at.size() + 2), 0);
    for (std::size_t n = 0; n < at.size(); n++) put(d, vec - kDataBase + 8 * static_cast<long long>(n), 8, static_cast<unsigned long long>(at[n]));
    const long long word = vec + 8 * static_cast<long long>(at.size() + 1);
    put(d, word - kDataBase, 8, static_cast<unsigned long long>(vec));
    return dataAt["environ"] = word;
#endif
}

// The runtime's own data, 0 for a symbol that is none: a vtable of 16 slots, each a function the VM refuses by name; a
// builtin's type_info (its vtable, its name); a type's name.
long long Translator::stub(const std::string &sym) {
    const std::string name = sym.size() > 4 ? sym.substr(4) : std::string();
    const bool runtime = runtimeBase(name) != nullptr;
    if (!(runtime && sym[3] == 'V') && sym.compare(0, 17, "_ZTVN10__cxxabiv1") != 0 && sym.compare(0, 4, "_ZTI") != 0 && sym.compare(0, 4, "_ZTS") != 0) return 0;
    if (const std::uint64_t had = img.stub(sym)) return static_cast<long long>(had);
    std::vector<std::uint8_t> &d = img.data;
    long long at = 0;
    if (runtime && sym[3] == 'V') {
        const long long ti = dataOf("_ZTI" + name);
        std::vector<int> slots;
        slots.push_back(function("_ZN" + name + "D1Ev"));
        slots.push_back(function("_ZN" + name + "D0Ev"));
        slots.push_back(function("_ZNK" + name + "4whatEv"));
        while (d.size() % 8 != 0) d.push_back(0);
        at = kDataBase + static_cast<long long>(d.size());
        d.resize(d.size() + 5 * 8, 0);
        put(d, at - kDataBase + 8, 8, static_cast<unsigned long long>(ti));
        for (int k = 0; k < 3; k++) put(d, at - kDataBase + 16 + 8 * k, 8, funcAddress(slots[static_cast<std::size_t>(k)]));
    } else if (sym[3] == 'S') {
        at = kDataBase + static_cast<long long>(d.size());
        d.insert(d.end(), name.begin(), name.end());
        d.push_back(0);
    } else if (sym[3] == 'I') {
        // A pointer's is a __pointer_type_info: its qualifiers' flags at 16 and its pointee's type_info at 24.
        const bool pointer = !name.empty() && name[0] == 'P';
        std::size_t q = 1;
        unsigned flags = 0;
        for (; pointer && q < name.size() && std::strchr("KVr", name[q]) != nullptr; q++) flags |= name[q] == 'K' ? 1u : name[q] == 'V' ? 2u : 4u;
        const char *const above = runtimeBase(name);
        const long long pointee = pointer ? dataOf("_ZTI" + name.substr(q)) : 0, base = above != nullptr && *above != 0 ? dataOf(std::string("_ZTI") + above) : 0;
        // A class's defined elsewhere has a vtable of no kind the unwinder knows (Machine::kind), so it is refused, not guessed.
        const bool builtin = name.size() == 1 || (name.size() == 2 && name[0] == 'D');
        const long long vt = stub(pointer ? "_ZTVN10__cxxabiv119__pointer_type_infoE" : builtin ? "_ZTVN10__cxxabiv123__fundamental_type_infoE"
                                  : name == "St9exception" ? "_ZTVN10__cxxabiv117__class_type_infoE"
                                  : base != 0 ? "_ZTVN10__cxxabiv120__si_class_type_infoE" : "_ZTV (a class's type_info this unit does not define)");
        const long long str = stub("_ZTS" + name);
        while (d.size() % 8 != 0) d.push_back(0);
        at = kDataBase + static_cast<long long>(d.size());
        d.resize(d.size() + 32, 0);
        put(d, at - kDataBase, 8, static_cast<unsigned long long>(vt + 16));
        put(d, at - kDataBase + 8, 8, static_cast<unsigned long long>(str));
        if (base != 0) put(d, at - kDataBase + 16, 8, static_cast<unsigned long long>(base));     // __si_class_type_info's
        else put(d, at - kDataBase + 16, 4, flags);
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
    for (const StringLit &s : m->data.strings) {
        const long long at = place(static_cast<int>(s.bytes.size()) + (s.width > 0 ? s.width : 1), s.width > 0 ? s.width : 1);
        std::memcpy(&d[static_cast<std::size_t>(at - kDataBase)], s.bytes.data(), s.bytes.size());
        dataAt[name(s.label)] = at;
    }
    laid.push_back(std::vector<bool>());
    for (const Global &g : m->data.globals) {
        laid.back().push_back(dataAt.count(name(g.symbol)) == 0);
        if (!laid.back().back()) continue;     // another unit's, folded
        const Type &t = T(g.type);
        int align = t.align(target);
        if (g.align > align) align = g.align;
        if (!g.prefixWord.empty()) { if (align < 8) align = 8; place(8, align); }     // a vftable's locator word, before it
        dataAt[name(g.symbol)] = place(t.size(target), align);
        if (g.isThreadLocal) img.tls.push_back(std::make_pair(dataAt[name(g.symbol)], static_cast<long long>(t.size(target))));
    }
}

// A Microsoft type descriptor, one per name across the units: a type_info's shape - vftable 0, the undecorated name's
// cache, then the decorated name (`??_R0?AUD@@@8` is `.?AUD@@`).
long long Translator::descriptorAt(const std::string &sym) {
    std::map<std::string, long long>::const_iterator it = dataAt.find(sym);
    if (it != dataAt.end()) return it->second;
    std::vector<std::uint8_t> &d = img.data;
    while (d.size() % 8 != 0) d.push_back(0);
    const long long at = kDataBase + static_cast<long long>(d.size());
    const std::string decorated = sym.size() > 7 ? "." + sym.substr(5, sym.size() - 7) : std::string();
    d.resize(d.size() + 16, 0);
    d.insert(d.end(), decorated.begin(), decorated.end());
    d.push_back(0);
    return dataAt[sym] = at;
}

// Each class's Complete Object Locator in the VM's shape (Machine::msLocator reads it): its descriptor 8, then the
// address of its chain - its own descriptor and each base's up the single-inheritance line, 0 ended. Registered as a stub.
void Translator::layLocators() {
    for (const TypeId id : m->data.rtti)
        for (const Type *k = types->type(id); k != nullptr; k = k->base()) {
            MicrosoftRtti n;
            std::string why;
            if (!microsoftClassRttiNames(k, &n, &why) || dataAt.count(n.locator) != 0) continue;
            std::vector<long long> chain;
            for (const Type *b = k; b != nullptr; b = b->base()) {
                MicrosoftRtti bn;
                if (!microsoftClassRttiNames(b, &bn, &why)) break;
                chain.push_back(descriptorAt(bn.descriptor));
            }
            std::vector<std::uint8_t> &d = img.data;
            while (d.size() % 8 != 0) d.push_back(0);
            const long long at = kDataBase + static_cast<long long>(d.size());
            d.resize(d.size() + 16 + 8 * (chain.size() + 1), 0);
            put(d, at - kDataBase, 8, static_cast<unsigned long long>(chain[0]));
            put(d, at - kDataBase + 8, 8, static_cast<unsigned long long>(at + 16));
            for (std::size_t c = 0; c < chain.size(); c++) put(d, at - kDataBase + 16 + 8 * static_cast<long long>(c), 8, static_cast<unsigned long long>(chain[c]));
            dataAt[n.locator] = at;
            img.stubs.push_back(std::make_pair(n.locator, static_cast<std::uint64_t>(at)));
        }
}

// Each ThrowInfo `_TI...` in the VM's own shape (Machine::msThrown reads it): const 4, count 4, destructor 8, then per
// catchable type its descriptor 8, simple 4, mdisp 4, size 8, copy constructor 8.
void Translator::layThrows() {
    for (const MicrosoftThrow &n : m->data.msThrows) {
        for (const MicrosoftThrow::Catchable &c : n.catchables) descriptorAt(c.descriptor);
        if (!n.thrown || dataAt.count(n.info) != 0) continue;
        std::vector<std::uint8_t> &d = img.data;
        while (d.size() % 8 != 0) d.push_back(0);
        const long long at = kDataBase + static_cast<long long>(d.size()), base = at - kDataBase;
        d.resize(d.size() + 16 + 32 * n.catchables.size(), 0);
        put(d, base, 4, n.isConst ? 1 : 0);
        put(d, base + 4, 4, n.catchables.size());
        if (!n.destructor.empty()) put(d, base + 8, 8, funcAddress(function(n.destructor)));
        for (std::size_t k = 0; k < n.catchables.size(); k++) {
            const MicrosoftThrow::Catchable &c = n.catchables[k];
            const long long e = base + 16 + 32 * static_cast<long long>(k);
            put(d, e, 8, static_cast<unsigned long long>(descriptorAt(c.descriptor)));
            put(d, e + 8, 4, c.simple ? 1 : 0);
            put(d, e + 12, 4, static_cast<unsigned long long>(static_cast<unsigned>(c.mdisp)));
            put(d, e + 16, 8, static_cast<unsigned long long>(c.size));
            if (!c.copyCtor.empty()) put(d, e + 24, 8, funcAddress(function(c.copyCtor)));
        }
        dataAt[n.info] = at;
    }
}

// Each global's pieces, once every unit's data is laid: one unit may name another's.
void Translator::layInit() {
    std::vector<std::uint8_t> &d = img.data;
    for (std::size_t n = 0; n < m->data.globals.size(); n++) {
        const Global &g = m->data.globals[n];
        if (!laid[static_cast<std::size_t>(unit)][n]) continue;
        const long long base = dataAt[name(g.symbol)] - kDataBase;
        const std::map<std::string, long long>::const_iterator loc = dataAt.find(g.prefixWord);
        if (!g.prefixWord.empty() && loc != dataAt.end()) put(d, base - 8, 8, static_cast<unsigned long long>(loc->second));
        for (const GlobalPiece &p : g.init) {
            unsigned long long v = static_cast<unsigned long long>(p.value);
            if (!p.symbol.empty()) {
                std::map<std::string, long long>::const_iterator it = dataAt.find(name(p.symbol));
                if (it != dataAt.end()) v += static_cast<unsigned long long>(it->second);
                else if (known.count(p.symbol) != 0 || p.symbol == "__cxa_pure_virtual" || p.symbol == "_purecall") v += funcAddress(function(p.symbol));
                else if (const long long s = stub(p.symbol)) v += static_cast<unsigned long long>(s);
                else { img.refused = "static data naming '" + p.symbol + "', which the VM has no data for"; return; }
            }
            put(d, base + p.offset, p.size, v);
        }
    }
}

void Translator::body(const ir::Function &f, VFunc &out) {
    out.defined = true;
    out.msNoexcept = target.microsoftNames() && f.noexcept_;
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
    const bool ms = target.microsoftNames();
    std::map<std::uint32_t, std::uint32_t> handlerOf, dispatchUp;     // a handler block's dispatch; a dispatch's enclosing block
    auto firstOf = [&](const ir::Block &blk) { return blk.insts.empty() ? nullptr : &f.inst(blk.insts[0]); };
    for (const ir::BlockId b : f.blocks) {
        const ir::Block &blk = f.block(b);
        const ir::Inst *first = firstOf(blk);
        if (!ms || !blk.pad || first == nullptr || first->op != ir::Op::CatchPad || first->k != -1 || !blk.term.valid()) continue;
        const ir::Inst &cs = f.inst(blk.term);
        dispatchUp[b.v] = cs.op == ir::Op::CatchSwitch ? static_cast<std::uint32_t>(cs.k) : 0;
        for (const ir::Succ &s : cs.succ) handlerOf[s.block.v] = b.v;
    }
    // The handler blocks a block sits inside: its funclet's chain, a handler going on through its try's dispatch.
    std::map<std::uint32_t, std::uint32_t> cleanupUp;     // a cleanup's handler, or the pad its cleanupret unwinds to
    for (const ir::BlockId b : f.blocks) {
        const ir::Block &blk = f.block(b);
        if (!ms || !blk.term.valid() || f.inst(blk.term).op != ir::Op::CleanupRet) continue;
        const ir::Inst &cr = f.inst(blk.term), *head = firstOf(blk);
        const std::uint32_t owner = blk.pad && head != nullptr && head->op == ir::Op::CleanupPad ? b.v : blk.funclet;
        cleanupUp[owner] = !cr.succ.empty() ? cr.succ[0].block.v : cr.k > 0 ? static_cast<std::uint32_t>(cr.k) : 0;
    }
    // A pad's funclet is its catchswitch's or cleanupret's parent, which Block::funclet leaves 0 for a try in a handler.
    auto parent = [&](std::uint32_t b) {
        const std::uint32_t at = f.block(ir::BlockId(b)).funclet;
        if (at != 0) return at;
        const std::map<std::uint32_t, std::uint32_t>::const_iterator up = dispatchUp.find(b), cl = cleanupUp.find(b);
        return up != dispatchUp.end() ? up->second : cl != cleanupUp.end() ? cl->second : 0u;
    };
    auto around = [&](std::uint32_t b) {
        std::vector<std::uint32_t> out;
        std::uint32_t at = parent(b);
        for (int n = 0; at != 0 && n < 64; n++) {
            const std::map<std::uint32_t, std::uint32_t>::const_iterator h = handlerOf.find(at);
            if (h != handlerOf.end()) { out.push_back(at); at = parent(h->second); }
            else at = parent(at);
        }
        return out;
    };
    for (const ir::BlockId b : f.blocks) {
        const ir::Block &blk = f.block(b);
        if (!blk.pad) continue;
        if (ms) {
            const ir::Inst *first = firstOf(blk);
            if (handlerOf.count(b.v) != 0) continue;     // a handler: its dispatch's pad jumps to it
            Pad p = Pad();
            p.pc = b.v; p.ms = true; p.cleanup = first != nullptr && first->op == ir::Op::CleanupPad; p.next = -2;
            if (blk.params.size() == 2) { p.ptr = blk.params[0].v; p.sel = blk.params[1].v; }
            p.around = around(b.v);
            if (!p.cleanup && dispatchUp.count(b.v) == 0) p.refused = "exceptions: a Microsoft pad of no shape the VM knows";
            if (!p.cleanup && p.refused.empty()) {
                for (const ir::Succ &s : f.inst(blk.term).succ) {
                    const ir::Inst *hp = firstOf(f.block(s.block));
                    if (hp == nullptr || hp->op != ir::Op::CatchPad || hp->syms.empty()) { p.refused = "exceptions: a Microsoft handler with no catchpad"; break; }
                    MsHandler h = MsHandler();
                    h.block = s.block.v; h.pc = s.block.v; h.bits = static_cast<std::uint8_t>(hp->bits);
                    h.desc = hp->syms[0].empty() ? 0 : static_cast<std::uint64_t>(descriptorAt(hp->syms[0]));
                    h.slot = hp->count != 0 ? f.operand(*hp, 0).v : 0;
                    p.handlers.push_back(h);
                }
            }
            padOf[b.v] = static_cast<int>(out.pads.size());
            out.pads.push_back(p);
            continue;
        }
        Pad p = Pad();
        p.pc = b.v;
        const ir::Inst *first = blk.insts.empty() ? nullptr : &f.inst(blk.insts[0]);
        if (first == nullptr || (first->op != ir::Op::CatchPad && first->op != ir::Op::CleanupPad) || first->count != 0 || blk.params.size() != 2)
            p.refused = "exceptions: a landing pad of the Microsoft shape";
        else {
            p.ptr = blk.params[0].v; p.sel = blk.params[1].v;
            p.cleanup = first->op == ir::Op::CleanupPad || (first->bits & 1) != 0;
            for (std::size_t n = 0; n < first->syms.size() && n < first->cases.size(); n++) {
                p.allowed.push_back(std::vector<std::uint64_t>());
                if (first->cases[n] < 0) {     // `$spec,<type_info>...`: the list a filter allows
                    const std::string &s = first->syms[n];
                    if (s.compare(0, 5, "$spec") != 0) p.refused = "exceptions: a filter that is not a throw(...) list";
                    for (std::size_t from = 6; from < s.size(); ) {
                        const std::size_t to = s.find(',', from) == std::string::npos ? s.size() : s.find(',', from);
                        const long long ti = dataOf(s.substr(from, to - from));
                        if (ti == 0) p.refused = "exceptions: a throw(...) list naming '" + s.substr(from, to - from) + "', which the VM has no data for";
                        p.allowed.back().push_back(static_cast<std::uint64_t>(ti));
                        from = to + 1;
                    }
                    p.types.push_back(0);
                    p.indices.push_back(first->cases[n]);
                    continue;
                }
                const long long ti = first->syms[n].empty() ? 0 : dataOf(first->syms[n]);
                if (!first->syms[n].empty() && ti == 0) p.refused = "exceptions: a catch of '" + first->syms[n] + "', which the VM has no data for";
                p.types.push_back(static_cast<std::uint64_t>(ti));
                p.indices.push_back(first->cases[n]);
            }
        }
        padOf[b.v] = static_cast<int>(out.pads.size());
        out.pads.push_back(p);
    }
    // A Microsoft pad's block, or a handler's (where that handler unwinds: its try's enclosing pad), as a pad: -1 none.
    auto resolve = [&](std::uint32_t b) -> long long {
        for (int n = 0; n < 64; n++) {
            if (b == 0) return -1;
            const std::map<std::uint32_t, std::uint32_t>::const_iterator h = handlerOf.find(b);
            if (h != handlerOf.end()) { b = dispatchUp[h->second]; continue; }
            const std::map<std::uint32_t, int>::const_iterator p = padOf.find(b);
            return p == padOf.end() ? -2 : p->second;
        }
        return -2;
    };
    for (Pad &p : out.pads) if (p.ms && !p.cleanup && p.refused.empty()) p.next = resolve(dispatchUp[static_cast<std::uint32_t>(p.pc)]);
    for (const ir::BlockId b : f.blocks) {
        blockPc[b.v] = static_cast<long long>(out.code.size());
        const ir::Block &blk = f.block(b);
        if (blk.pad && padOf.count(b.v) != 0 && !out.pads[static_cast<std::size_t>(padOf[b.v])].refused.empty()) { refuse(out.pads[static_cast<std::size_t>(padOf[b.v])].refused); continue; }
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
                double d = 0;
                if (T(i.type).isX87(target)) {     // its ten bytes kept; the machine makes the value
                    img.longs.push_back(std::make_pair(i.bits, static_cast<unsigned>(i.k)));
                    v.op = VOp::Const; v.w = 8; v.fl = 16; v.imm = static_cast<long long>(img.longs.size()) - 1;
                    break;
                }
                if (rw == 4) { float x; const std::uint32_t bits = static_cast<std::uint32_t>(i.bits); std::memcpy(&x, &bits, 4); d = x; }
                else std::memcpy(&d, &i.bits, 8);
                v.op = VOp::Const; v.w = 8; std::memcpy(&v.imm, &d, 8);
                break;
            }
            case ir::Op::Addr: {
                v.op = VOp::Const; v.w = 8;
                std::map<std::string, long long>::const_iterator it = dataAt.find(name(i.sym));
                if (it != dataAt.end()) v.imm = it->second + i.k;     // a vtable's address point is its group's +16
                else if (target.microsoftNames() && i.sym.compare(0, 5, "??_R0") == 0) v.imm = descriptorAt(i.sym) + i.k;
                else if (i.sym.compare(0, 4, "_ZTV") == 0 && runtimeBase(i.sym.substr(4)) != nullptr && known.count(i.sym) == 0) v.imm = stub(i.sym) + i.k;
                else if (i.sym.compare(0, 4, "_ZTV") == 0 || i.sym.compare(0, 4, "_ZTT") == 0) { refuse("a vtable this unit does not define"); continue; }
                else if (i.sym == "stdin" || i.sym == "stdout" || i.sym == "stderr") {
                    std::vector<std::uint8_t> &d = img.data;
                    while (d.size() % 8 != 0) d.push_back(0);
                    v.imm = dataAt[i.sym] = kDataBase + static_cast<long long>(d.size());
                    d.resize(d.size() + 8, 0);
                    put(d, v.imm - kDataBase, 8, kFileBase + 16 * (i.sym == "stdin" ? 0 : i.sym == "stdout" ? 1 : 2));
                } else if (i.sym == "environ" && known.count(i.sym) == 0) {
                    v.imm = environment();
                    if (v.imm == 0) { refuse("'environ', which the VM has only on a POSIX host"); continue; }
                } else if (known.count(i.sym) == 0 && stub(i.sym) != 0) v.imm = stub(i.sym) + i.k;
                else if (known.count(i.sym) == 0 && i.sym.compare(0, 3, "_ZT") == 0) { refuse("data '" + i.sym + "', which the VM has none of"); continue; }
                else v.imm = static_cast<long long>(funcAddress(function(i.sym)));
                break;
            }
            case ir::Op::Alloca:
                v.op = VOp::FrameAddr; v.imm = allocaAt[static_cast<std::size_t>(i.k)];
                break;
            case ir::Op::Load: {
                const Type &t = T(i.type);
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
                v.op = VOp::FBin; v.op2 = static_cast<std::uint8_t>(i.op); v.b = opnd(0); v.c = opnd(1); v.fl = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::FNeg: v.op = VOp::FNeg; v.b = opnd(0); v.fl = static_cast<std::uint8_t>(rw); break;
            case ir::Op::FCmp:
                v.op = VOp::FCmp; v.op2 = static_cast<std::uint8_t>(i.cc); v.b = opnd(0); v.c = opnd(1);
                v.fl = static_cast<std::uint8_t>(width(opType(0)));
                break;
            case ir::Op::Trunc: case ir::Op::ZExt: case ir::Op::PtrToInt: case ir::Op::IntToPtr: case ir::Op::Bitcast:
                if (isFloat(i.type) != isFloat(opType(0))) { refuse("a bitcast between a float and an integer"); continue; }
                v.op = isFloat(i.type) ? VOp::Copy : VOp::Trunc; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw ? rw : word);
                break;
            case ir::Op::SExt:
                v.op = VOp::SExt; v.b = opnd(0); v.w = static_cast<std::uint8_t>(width(opType(0))); v.w2 = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::FpToSi: case ir::Op::FpToUi:
                v.op = VOp::FToI; v.b = opnd(0); v.w = static_cast<std::uint8_t>(rw); v.sgn = i.op == ir::Op::FpToSi;
                v.fl = static_cast<std::uint8_t>(width(opType(0)));
                break;
            case ir::Op::SiToFp: case ir::Op::UiToFp:
                v.op = VOp::IToF; v.b = opnd(0); v.w = static_cast<std::uint8_t>(width(opType(0))); v.sgn = i.op == ir::Op::SiToFp;
                v.fl = static_cast<std::uint8_t>(rw);
                break;
            case ir::Op::FpExt: case ir::Op::FpTrunc:
                v.op = rw == 4 || rw == 16 || width(opType(0)) == 16 ? VOp::FTrunc : VOp::Copy; v.b = opnd(0);
                v.w = static_cast<std::uint8_t>(width(opType(0))); v.fl = static_cast<std::uint8_t>(rw);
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
            case ir::Op::CatchRet:
                if (!ms || i.succ.empty()) { refuse("exceptions: a catchret off the Microsoft shape"); continue; }
                v.op = VOp::CatchRet; v.imm = edge(i.succ[0]);
                break;
            case ir::Op::CleanupRet: {     // ends its cleanup's funclet: the unwinding goes on at the pad it names
                const ir::Inst *head = firstOf(blk);
                const std::uint32_t owner = blk.pad && head != nullptr && head->op == ir::Op::CleanupPad ? b.v : blk.funclet;
                if (!ms || padOf.count(owner) == 0) { refuse("exceptions: a cleanupret of no cleanup the VM found"); continue; }
                v.op = VOp::CleanupRet;
                v.imm = !i.succ.empty() ? resolve(i.succ[0].block.v) : i.k > 0 ? resolve(static_cast<std::uint32_t>(i.k)) : -1;
                Pad &mine = out.pads[static_cast<std::size_t>(padOf[owner])];
                mine.next = v.imm;
                if (i.succ.empty() && handlerOf.count(static_cast<std::uint32_t>(i.k)) != 0) {     // inside that handler
                    const std::uint32_t h = static_cast<std::uint32_t>(i.k);
                    mine.around = around(handlerOf[h]);
                    mine.around.insert(mine.around.begin(), h);
                } else if (v.imm >= 0) mine.around = out.pads[static_cast<std::size_t>(v.imm)].around;
                break;
            }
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
            case ir::Op::TlsAddr: {     // a thread_local's address in main's copy; its wrapper runs the defining unit's __tls_init
                const std::map<std::string, long long>::const_iterator it = dataAt.find(name(i.sym));
                const std::map<std::string, int>::const_iterator init = tlsInit.find(name(i.sym));
                if (it == dataAt.end() || (i.k != 0 && init == tlsInit.end())) { refuse("thread_local through its wrapper or another unit"); continue; }
                img.threadLocals = true;
                if (i.k != 0 && init->second >= 0) {
                    CallSite s;
                    s.symbol = img.functions[static_cast<std::size_t>(init->second)].symbol; s.callee = init->second;
                    s.retFl = 0; s.retW = 0; s.sret = 0; s.resultAt = -1; s.once = target.microsoftNames();
                    out.calls.push_back(s);
                    VInst c; c.op = VOp::Call; c.imm = static_cast<long long>(out.calls.size()) - 1;
                    out.code.push_back(c);
                }
                v.op = VOp::TlsConst; v.w = 8; v.imm = it->second;     // the running thread's copy (Machine::threads)
                break;
            }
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
        }
    }
    for (EdgeMove &e : out.edges) e.target = blockPc[static_cast<std::uint32_t>(e.target)];
    for (Pad &p : out.pads) {
        p.pc = blockPc[static_cast<std::uint32_t>(p.pc)];
        for (MsHandler &h : p.handlers) h.pc = blockPc[h.block];
    }
    out.frameBytes = (out.frameBytes + 15) / 16 * 16;
}

}   // namespace

Image translate(const std::vector<Unit> &units, const Target &target) {
    Translator t(target);
    t.img.word = t.word;
    t.img.vaListArray = !target.microsoftNames() && !target.armArrayCookie() && target.realignsFrame();
    t.img.microsoft = target.microsoftNames();
    const int count = static_cast<int>(units.size());
    for (int u = 0; u < count; u++) {
        t.enter(units[static_cast<std::size_t>(u)], u);
        for (std::size_t n = 1; n < t.m->functions.size(); n++) { t.known.insert(t.m->functions[n].symbol); t.function(t.m->functions[n].symbol); }
    }
    for (int u = 0; u < count; u++) {
        t.enter(units[static_cast<std::size_t>(u)], u);
        t.layData();
        if (target.microsoftNames()) { t.layThrows(); t.layLocators(); }
        for (const TlsWrapper &w : t.m->data.tlsWrappers)
            if (w.definedHere) t.tlsInit[t.name(w.symbol)] = w.dynamicInit && !t.m->data.tlsInitFunction.empty() ? t.function(t.m->data.tlsInitFunction) : -1;
    }
    for (int u = 0; u < count && t.img.refused.empty(); u++) { t.enter(units[static_cast<std::size_t>(u)], u); t.layInit(); }
    if (!t.img.refused.empty()) return t.img;
    for (int u = 0; u < count; u++) {
        t.enter(units[static_cast<std::size_t>(u)], u);
        for (std::size_t n = 1; n < t.m->functions.size(); n++) {
            const ir::Function &f = t.m->functions[n];
            const int at = t.function(f.symbol);
            if (f.blocks.empty() || t.img.functions[static_cast<std::size_t>(at)].defined) continue;     // an inline's first unit
            VFunc built;
            built.symbol = t.name(f.symbol);
            t.body(f, built);
            t.img.functions[static_cast<std::size_t>(at)] = built;
        }
        if (!t.m->data.initFunction.empty()) t.img.inits.push_back(t.function(t.m->data.initFunction));
    }
    // Itanium's C1/C2 and D1/D2 are one body where the unit defines only one of them (no virtual base): call either.
    for (VFunc &f : t.img.functions) {
        if (f.defined) continue;
        static const char *const pairs[][2] = {{"C1E", "C2E"}, {"C2E", "C1E"}, {"D1E", "D2E"}, {"D2E", "D1E"}, {"CI1", "CI2"}, {"CI2", "CI1"}};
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
    if (t.funcAt.count("__cxa_bad_cast") != 0 && t.dataAt.count("_ZTVSt8bad_cast") == 0) t.stub("_ZTVSt8bad_cast");     // what it throws
    if (t.funcAt.count("__cxa_call_unexpected") != 0 && t.dataAt.count("_ZTVSt13bad_exception") == 0) t.stub("_ZTVSt13bad_exception");
    if ((t.funcAt.count("_Znwm") != 0 || t.funcAt.count("_Znam") != 0) && t.dataAt.count("_ZTVSt9bad_alloc") == 0) t.stub("_ZTVSt9bad_alloc");
    // Microsoft's operator new throws the unit's own std::bad_alloc: its vftable and ThrowInfo, where the unit has both.
    std::map<std::string, long long>::const_iterator vft = t.dataAt.find("??_7bad_alloc@std@@6B@");
    for (std::map<std::string, long long>::const_iterator d = t.dataAt.begin(); vft != t.dataAt.end() && d != t.dataAt.end(); ++d)
        if (d->first.compare(0, 3, "_TI") == 0 && d->first.size() > 18 && d->first.compare(d->first.size() - 18, 18, "?AVbad_alloc@std@@") == 0) {
            t.img.stubs.push_back(std::make_pair(std::string("ms bad_alloc vftable"), static_cast<std::uint64_t>(vft->second)));
            t.img.stubs.push_back(std::make_pair(std::string("ms bad_alloc throw"), static_cast<std::uint64_t>(d->second)));
            break;
        }
    std::map<std::string, int>::const_iterator it = t.funcAt.find("main");
    if (it != t.funcAt.end() && t.img.functions[static_cast<std::size_t>(it->second)].defined) t.img.entry = it->second;
    return t.img;
}

}   // namespace vm
