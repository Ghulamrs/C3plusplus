// ir::Lowering - see Lowering.h. The subset it reaches at M3b.1 is the scalar core of the adapter's: free functions
// over scalars, pointers, 1-D arrays of scalars and plain structs' scalar members, with every statement kind but
// `try`; a class object, a temporary, a member call, `this`, a static local or a throw leaves the function outside.

#include "Lowering.h"
#include "../Abi.h"
#include "../sema/ConstArith.h"

#include <cctype>
#include <cstring>

namespace ir {

Lowering::Lowering(const sema::TypedTree &tree, const syntax::Tree &syntax, TypeTable &types, const Target &target,
                   Module &into)
    : tree_(tree), syntax_(syntax), types_(types), target_(target), module_(into), fnIndex_(0), handlerDepth_(0), skippable_(0), hasGoto_(false) {}

void Lowering::outside(const std::string &why) { throw Outside(why); }
void Lowering::broken(const std::string &why) { throw Outside("internal error: " + why); }

bool Lowering::scalarArithmetic(const Type &t) { return t.isArithmetic() && !t.isScopedEnumeration(); }
// A scoped enumeration and a pointer to a data member are scalars: an integer stored, passed and compared (M3b.2).
bool Lowering::scalar(const Type &t) { return t.isArithmetic() || t.isPointer() || t.isMemberPointer(); }
// [class]/6 and [basic.types]/9 as far as the lowering needs them: a complete class with no vptr, no virtual base, no
// destructor, no copy of its own and no constructor - an object of it is its bytes, made and copied as such.
bool Lowering::plainClass(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete()) return false;
    const Type &c = *t.unqualified();
    return !c.polymorphic() && !c.hasVirtualBase() && !c.hasDestructor() && !c.nonTrivialCopy() &&
           !(constructed_ && constructed_(c.id()));
}

// A class no constructor builds, no vptr and no virtual base: its bytes are its initialisation - a `new` of it, a
// braced list placing it - whether or not a destructor ends it.
bool Lowering::bytesClass(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete()) return false;
    const Type &c = *t.unqualified();
    return !c.polymorphic() && !c.hasVirtualBase() && !(constructed_ && constructed_(c.id()));
}

// [class.base.init] for a class with no base and no vptr whose members are scalars or plain classes: nothing is
// built but what the list names, so every member's code is in the constructor's syntax but a default initialiser.
bool Lowering::simpleLayout(const Type &cls) const {
    if (cls.polymorphic() || cls.hasVirtualBase() || !cls.bases().empty()) return false;
    for (const Member &m : cls.members()) {
        const Type &t = *m.type->unqualified();
        if (m.width != 0 || m.anonUnion != nullptr || m.type->isReference()) return false;
        if (!scalar(t) && !plainClass(t) && !(t.isArray() && t.pointee()->isComplete() && scalar(*t.pointee()))) return false;
    }
    return true;
}

// A member a constructor or destructor of its own builds or destroys: a class that is not its bytes, no virtual base in it.
bool Lowering::builtMember(const Type &t) const {
    return t.isStructOrUnion() && t.isComplete() && !plainClass(t) && !t.unqualified()->hasVirtualBase();
}

// simpleLayout's class with members of class type and non-virtual bases besides, each built by what the parser chose;
// `vptr`, one with a vptr a written constructor or destructor stores; `arrays`, members arrays of such classes; `vbases`,
// virtual bases and bases that have them, left to the most-derived object.
bool Lowering::buildableLayout(const Type &cls, bool vptr, bool arrays, bool vbases) const {
    if ((cls.polymorphic() && !vptr) || (cls.hasVirtualBase() && !vbases)) return false;
    for (const Type::BaseSpec &b : cls.bases()) {
        if (b.isVirtual && vbases) continue;     // not this function's to build or destroy
        if (b.isVirtual || !b.direct || !b.type->isComplete() || (b.type->unqualified()->hasVirtualBase() && !vbases) ||
            (b.type->unqualified()->polymorphic() && !vptr))
            return false;
    }
    long long elems = 0;
    for (const Member &m : cls.members()) {
        const Type &t = *m.type->unqualified();
        if (m.width != 0 && !scalar(t)) return false;
        if (m.type->isReference() ? !referable(*m.type->referent()) && !m.type->referent()->isFunction()
                                  : !scalar(t) && !plainClass(t) && !builtMember(t) && !bytesArray(t) && !(arrays && builtArray(t, elems).valid()))
            return false;
    }
    return true;
}

// An array, of any depth, of complete scalars or plain classes: its bytes, built by nothing.
bool Lowering::bytesArray(const Type &t) const {
    if (!t.isArray() || !t.pointee()->isComplete()) return false;
    const Type &e = *t.pointee()->unqualified();
    return scalar(e) || plainClass(e) || bytesArray(e);
}

// An array, of any depth, of a class builtMember takes - builtClass, as a `local` - its elements counted into `count`:
// its element class, or none.
TypeId Lowering::builtArray(const Type &t, long long &count, bool local) const {
    if (!t.isArray()) return TypeId();
    long long n = 1;
    TypeId e = tid(t);
    while (T(e).isArray()) {
        if (T(e).length() <= 0) return TypeId();
        n *= T(e).length();
        e = tid(*T(e).pointee()->unqualified());
    }
    if (local ? !builtClass(T(e)) : !builtMember(T(e))) return TypeId();
    count = n;
    return e;
}

// [class.base.init]/8 for an array member: each element, first to last, by the default constructor the parser chose;
// [except.ctor]/3, each element built is destroyed - the last built first - if a later element or part throws.
void Lowering::buildElements(const Member &m, const Type &et, long long elems) {
    const bool guarded = et.hasDestructor();
    const std::string dtor = guarded && destructor_ ? destructor_(et.id()) : std::string();
    if (guarded && dtor.empty()) broken("an array member destroyed on unwinding by no destructor the parser recorded");
    std::string symbol;
    TypeId sig;
    bool defaulted = false;
    if (!memberBuilt_ || !memberBuilt_(key_, m.name, 0, symbol, sig, defaulted)) {
        if (constructed_ && constructed_(et.id())) outside("an array member built by no constructor the parser recorded");
        if (guarded) guardUnbuilt(m, et, elems);
        return;
    }
    // [dcl.fct.default]/9: the defaults the parser completed the call with, evaluated again for every element.
    const sema::TypedId defaults = defaulted && memberDefault_ ? memberDefault_(key_, "^." + m.name) : sema::TypedId();
    if (defaulted && !defaults.valid()) outside("an array member built with default arguments the parser recorded none of");
    const Type &ft = T(sig);
    if ((ft.params().size() != 1 && !defaulted) || ft.params()[0]->pointee()->unqualified() != &et) outside("an array member's constructor of another class");
    std::vector<sema::TypedId> args;
    for (std::uint32_t i = 0; defaults.valid() && i < count(defaults); i++) args.push_back(child(defaults, i));
    if (elems > (guarded ? 16 : 64)) {
        // Past the count built one by one, the parser's loop: `$i` counts the elements built, which the class's vector
        // loop (guardElements's record) destroys, last first, if a later element or part throws.
        std::string loop;
        TypeId loopSig;
        bool none = false;
        // Where the parser recorded no loop of the class's, the element's own destructor: destroy() loops over it.
        if (guarded && !memberBuilt_(key_, "~[]" + m.name, 0, loop, loopSig, none)) loop = destructor_ ? destructor_(et.id()) : std::string();
        if (guarded && loop.empty()) outside("an array member destroyed on unwinding by no destructor the parser recorded");
        const TypeId intT = types_.intType()->id();
        const ValueId i = entryAlloca(intT, "$i");
        const InstId first = add(Op::Gep, tid(*ft.params()[0]), std::vector<ValueId>(1, this_));
        at(first).k = m.offset;
        store(i, iconst(intT, 0));
        if (guarded) { guard(result(first), et, loop); live_.back().count = i; }
        const BlockId cond = newBlock(), body = newBlock(), done = newBlock();
        br(cond);
        place(cond);
        const ValueId now = load(i, intT);
        std::vector<ValueId> cmp(1, now);
        cmp.push_back(iconst(intT, elems));
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
        at(c).cc = Cmp::Slt;
        condbr(result(c), body, done);
        place(body);
        std::vector<ValueId> ops(1, elementAt(result(first), now, et));
        openFull();
        argumentList(ft, 1, false, args, false, ops);
        directCall(symbol, sig, ops);
        closeFull();
        store(i, op2(Op::Add, intT, now, iconst(intT, 1)));
        br(cond);
        place(done);
        return;
    }
    for (long long k = 0; k < elems; k++) {
        const InstId g = add(Op::Gep, tid(*ft.params()[0]), std::vector<ValueId>(1, this_));
        at(g).k = m.offset + k * et.size(target_);
        std::vector<ValueId> ops(1, result(g));
        openFull();
        argumentList(ft, 1, false, args, false, ops);
        directCall(symbol, sig, ops);
        closeFull();
        if (guarded) guard(result(g), et, dtor);
    }
}

// [except.ctor]/2: an array member of a class with a destructor and no constructor, its elements complete with no call:
// each destroyed, last first, if a later part throws - one by one, or past sixteen by a loop over the count `$i` holds.
void Lowering::guardUnbuilt(const Member &m, const Type &et, long long elems) {
    const std::string dtor = destructor_(et.id());     // buildElements asked
    const TypeId pt = types_.pointerTo(et.id());
    const bool looped = elems > 16;
    for (long long k = 0; k < (looped ? 1 : elems); k++) {
        const InstId g = add(Op::Gep, pt, std::vector<ValueId>(1, this_));
        at(g).k = m.offset + k * et.size(target_);
        guard(result(g), et, dtor);
    }
    if (!looped) return;
    const TypeId intT = types_.intType()->id();
    const ValueId i = entryAlloca(intT, "$i");
    store(i, iconst(intT, elems));
    live_.back().count = i;
}

// A call of a function the parser chose by symbol, its type the record's: a constructor or a destructor of a member.
void Lowering::directCall(const std::string &symbol, TypeId signature, const std::vector<ValueId> &ops) {
    CallInfo info;
    info.symbol = symbol;
    info.signature = signature;
    info.namedArgs = static_cast<int>(T(signature).params().size());
    Function &f = F();
    const std::uint32_t callIndex = static_cast<std::uint32_t>(f.calls.size());
    f.calls.push_back(info);
    const InstId c = callOrInvoke(TypeId(), ops);
    at(c).call = callIndex;
}

// [class.base.init]/8 for a member of class type: the constructor the parser chose for it from the list's entry - or,
// the list leaving it, its default constructor - called on its address with the entry's values; none where none was.
void Lowering::buildMember(ValueId at, const Member &m, sema::TypedId entry) {
    const Type &mt = *m.type->unqualified();
    const std::uint32_t pos = entry.valid() ? syn(entry).loc : 0;
    std::string symbol;
    TypeId sig;
    bool defaulted = false;
    sema::ListBuilt lb;
    if (entry.valid() && listBuilt_ && listBuilt_(tree_.node(entry).syntax, lb) && lb.members) {
        // [dcl.init.aggr]/3: a braced list on an aggregate member, built member by member as the parser recorded.
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = 0; i < count(entry); i++) parts.push_back(child(entry, i));
        aggregateBuilt(at, mt, parts, lb);
        return;
    }
    if (!memberBuilt_ || !memberBuilt_(key_, m.name, pos, symbol, sig, defaulted)) {
        if (!entry.valid() && !(constructed_ && constructed_(mt.id()))) return;
        broken("a member built by no constructor the parser recorded");
    }
    // [dcl.fct.default]/9: the defaults the parser completed the entry with, evaluated here after the ones written.
    const sema::TypedId defaults = defaulted && memberDefault_ ? memberDefault_(key_, "^." + m.name) : sema::TypedId();
    if (defaulted && !defaults.valid()) outside("a member built with default arguments");
    // A member the parser copied as bytes - one object of its type, the class having no copy constructor of its own.
    if (symbol == "$bytes") {
        if (!entry.valid() || count(entry) != 1) outside("a member copied from what is not an object");
        // `m = {...}` on such a class, [dcl.init.list]/3: the parser's temporary copied in - built here in place, its bytes.
        if (bracedNode(child(entry, 0)) && T(sig).unqualified() == &mt) {
            std::string ctor;
            TypeId ctorSig;
            bool zero = false;
            if (!temporaryBuilt_ || !temporaryBuilt_(tree_.node(child(entry, 0)).syntax, ctor, ctorSig, zero))
                broken("a member copied from a braced list the parser recorded no constructor for");
            constructFromList(at, ctor, ctorSig, mt, zero, child(entry, 0), 0);
            return;
        }
        if (!objectNode(child(entry, 0))) outside("a member copied from what is not an object");
        Val src = object(child(entry, 0));
        if (T(src.type).isStructOrUnion() && T(src.type).unqualified() != &mt) src = baseSubobject(src, mt, "a member copied from another type");
        if (T(src.type).unqualified() != &mt || T(sig).unqualified() != &mt) outside("a member copied from another type");
        copyObject(at, src.v, mt);
        return;
    }
    const Type &ft = T(sig);
    if (ft.params().empty() || ft.params()[0]->pointee()->unqualified() != &mt) outside("a member's constructor of another class");
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, at))));
    TypeId listParam;
    std::uint32_t listed = 0;
    if (entry.valid() && memberList_ && memberList_(key_, m.name, pos, listParam, listed)) {
        if (ft.params().size() != 2 || ft.params()[1] != &T(listParam)) outside("a member's initializer_list of another parameter");
        ops.push_back(initializerList(entry, T(listParam), listed));
    } else if (entry.valid() || defaults.valid()) {
        std::vector<sema::TypedId> args;
        for (std::uint32_t i = 0; entry.valid() && i < count(entry); i++) args.push_back(child(entry, i));
        for (std::uint32_t i = 0; defaults.valid() && i < count(defaults); i++) args.push_back(child(defaults, i));
        argumentList(ft, 1, false, args, false, ops);
    } else if (ft.params().size() != 1) {
        outside("a member's default constructor of parameters");
    }
    directCall(symbol, sig, ops);
}

// [class.dtor]/8: after a destructor's body, the members a destructor of their own destroys, last declared first.
void Lowering::destroyMembers(const Type &cls) {
    if (cls.kind() == Kind::Union) return;     // [class.union]/4: its destructor destroys no member
    const std::vector<Member> &ms = cls.members();
    for (std::size_t n = ms.size(); n-- > 0; ) {
        const Type &mt = *ms[n].type->unqualified();
        long long elems = 1;
        const TypeId array = builtArray(mt, elems);
        const Type &et = array.valid() ? T(array) : mt;
        if (ms[n].declaredIn != nullptr || ms[n].anonUnion != nullptr || !builtMember(et) || !destructor_) continue;
        const std::string symbol = destructor_(et.id());
        if (symbol.empty()) continue;
        // An array's elements in the reverse of the order they were built.
        const TypeId self = types_.pointerTo(et.id());
        if (elems > 64) {     // past the count destroyed one by one, the parser's loop: `$i` from the count down
            const TypeId intT = types_.intType()->id();
            const ValueId i = entryAlloca(intT, "$i");
            const InstId first = add(Op::Gep, self, std::vector<ValueId>(1, this_));
            at(first).k = ms[n].offset;
            store(i, iconst(intT, elems));
            const BlockId cond = newBlock(), body = newBlock(), done = newBlock();
            br(cond);
            place(cond);
            const ValueId now = load(i, intT);
            std::vector<ValueId> cmp(1, now);
            cmp.push_back(iconst(intT, 0));
            const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
            at(c).cc = Cmp::Sgt;
            condbr(result(c), body, done);
            place(body);
            const ValueId index = op2(Op::Sub, intT, now, iconst(intT, 1));
            store(i, index);
            directCall(symbol, types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, self)),
                       std::vector<ValueId>(1, elementAt(result(first), index, et)));
            br(cond);
            place(done);
            continue;
        }
        for (long long k = elems; k-- > 0; ) {
            const InstId g = add(Op::Gep, self, std::vector<ValueId>(1, this_));
            at(g).k = ms[n].offset + k * et.size(target_);
            directCall(symbol, types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, self)),
                       std::vector<ValueId>(1, result(g)));
        }
    }
}

// Which of the class's bases a mem-initialiser's name is - its tag or its own name, else the one specialization of a template
// named so (a made body's `__atomic_base<T>` for `__atomic_base<int>`) - or -1.
int Lowering::baseNamed(const Type &cls, const std::string &name) const {
    int byTemplate = -1, matches = 0;
    for (std::size_t b = 0; b < cls.bases().size(); b++) {
        const Type &bt = *cls.bases()[b].type->unqualified();
        if (bt.tag() == name || bt.localName() == name) return static_cast<int>(b);
        if (bt.isSpecialization() && bt.templateName() == name.substr(0, name.find('<'))) byTemplate = static_cast<int>(b), matches++;
    }
    return matches == 1 ? byTemplate : -1;
}

// The address of a non-virtual base: this, moved to where the layout put it.
ValueId Lowering::baseAddress(const Type::BaseSpec &b) {
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(b.type->unqualified())), std::vector<ValueId>(1, this_));
    at(g).k = b.offset;
    return result(g);
}

// A base built by the base-object constructor the parser chose for it - Itanium's C2 - from its entry or by default.
void Lowering::buildBase(const Type::BaseSpec &b, sema::TypedId entry) {
    const Type &bt = *b.type->unqualified();
    std::string symbol;
    TypeId sig;
    bool defaulted = false;
    if (!memberBuilt_ || !memberBuilt_(key_, "^" + bt.tag(), 0, symbol, sig, defaulted)) {
        if (!entry.valid() && !(constructed_ && constructed_(bt.id()))) return;
        if (!entry.valid()) broken("a base built by no constructor the parser recorded");
        copiedBase(b, entry);
        return;
    }
    const Type &ft = T(sig);
    if (ft.params().empty() || ft.params()[0]->pointee()->unqualified() != &bt) outside("a base's constructor of another class");
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, baseAddress(b)))));
    const std::size_t skip = baseVttArgument(bt, ft, ops);
    // [dcl.fct.default]/9: the defaults the parser completed the entry with, evaluated here after the ones written.
    std::vector<sema::TypedId> args;
    for (std::uint32_t i = 0; entry.valid() && i < count(entry); i++) args.push_back(child(entry, i));
    if (defaulted) {
        const sema::TypedId d = memberDefault_ ? memberDefault_(key_, "^" + bt.tag()) : sema::TypedId();
        if (!d.valid()) outside("a base built with default arguments");
        for (std::uint32_t i = 0; i < count(d); i++) args.push_back(child(d, i));
    }
    if (entry.valid() || defaulted) argumentList(ft, skip, false, args, false, ops);
    // [class.inhctor]/8: an inheriting constructor hands its own parameters, as they came, to the base it inherits from.
    else if (!forwarded_.empty() && ft.params().size() == skip + forwarded_.size()) ops.insert(ops.end(), forwarded_.begin(), forwarded_.end());
    else if (ft.params().size() != skip) outside("a base's default constructor of parameters");
    const TypeId called = msFlagged(symbol, sig, ops, 0);
    directCall(symbol, called, ops);
}

// [class.copy]/12: `: B(b)` of a trivially copyable base, which the parser copies as `B c(b);` does - its bytes, from
// the object named or its B part, there being no constructor to call.
void Lowering::copiedBase(const Type::BaseSpec &b, sema::TypedId entry) {
    const Type &bt = *b.type->unqualified();
    if (b.isVirtual || bt.hasDestructor() || bt.nonTrivialCopy() || bt.polymorphic() || count(entry) != 1 || !isLvalueNode(child(entry, 0)))
        broken("a base built by no constructor the parser recorded");
    Val a = lvalue(child(entry, 0));
    if (!T(a.type).isStructOrUnion()) broken("a base built by no constructor the parser recorded");
    if (T(a.type).unqualified() != &bt) a = baseSubobject(a, bt, "a base copied from another type");
    copyObject(baseAddress(b), a.v, bt);
}

// Whether this constructor delegates ([class.base.init]/6): the parser recorded its target as a base's is, "^C".
bool Lowering::delegating(const Type &cls) {
    std::string symbol;
    TypeId sig;
    bool defaulted = false;
    return memberBuilt_ && memberBuilt_(key_, "^" + cls.tag(), 0, symbol, sig, defaulted);
}

// A delegating constructor's one entry: the target, called as a base at offset 0 is, builds the bases, members and vptrs;
// once it returns the object is whole, so the body's exception destroys it ([except.ctor]/2) - the parser's "~C".
void Lowering::delegateTo(const Type &cls, sema::TypedId entry) {
    openFull();
    buildBase(Type::BaseSpec(&cls), entry);
    closeFull();
    std::string symbol;
    TypeId sig;
    bool defaulted = false;
    if (memberBuilt_(key_, "~" + cls.tag(), 0, symbol, sig, defaulted)) guard(this_, cls, symbol);
}

// cl's most-derived flag, last, where the constructor `symbol` takes one ([class.base.init]/7): 1 for a complete object,
// 0 for a subobject, pushed on `ops`; the signature to call it by, the flag's int among its parameters.
TypeId Lowering::msFlagged(const std::string &symbol, TypeId sig, std::vector<ValueId> &ops, int flag) {
    if (!target_.microsoftNames() || !msVbaseCtor_ || !msVbaseCtor_(symbol)) return sig;
    std::vector<TypeId> ps;
    for (const Type *p : T(sig).params()) ps.push_back(p->id());
    ps.push_back(types_.intType()->id());
    ops.push_back(iconst(types_.intType()->id(), flag));
    return types_.functionType(types_.voidType()->id(), ps);
}

// cl's `if (mostDerived)` in front of a constructor of a class with virtual bases: the vbtable pointers the parser
// stored, then each virtual base it built, in its order, by the constructor it chose ([class.base.init]/10).
void Lowering::msVirtualBases(const Type &cls, const std::map<std::string, sema::TypedId> &named, ValueId from) {
    std::vector<sema::VptrStore> vbptrs;
    std::vector<std::string> order;
    if (!msVbaseInit_ || !msVbaseInit_(key_, vbptrs, order)) broken("a most-derived guard the parser recorded nothing of");
    // The guarded bases' cleanups ([except.ctor]/3) read their addresses and the count outside the guard, which they are not under.
    std::map<std::string, Live> guarded;
    ValueId count;
    for (std::size_t b = 0; b < cls.bases().size(); b++)
        if (cls.bases()[b].isVirtual && cls.bases()[b].type->unqualified()->hasDestructor()) {
            if (!count.valid()) {
                count = entryAlloca(types_.intType()->id(), "$vb");
                store(count, iconst(types_.intType()->id(), 0));
            }
            guarded[cls.bases()[b].type->unqualified()->tag()] = msGuardedVirtualBase(cls.bases()[b], count);
        }
    const BlockId then = newBlock(), join = newBlock();
    condbr(truth(Val(msFlag_, types_.intType()->id())).v, then, join);
    place(then);
    long long built = 0;
    const TypeId word = types_.pointerTo(types_.voidType()->id());
    for (const sema::VptrStore &s : vbptrs) {
        const InstId g = add(Op::Gep, types_.pointerTo(word), std::vector<ValueId>(1, this_));
        at(g).k = s.at;
        const InstId a = add(Op::Addr, word, std::vector<ValueId>());
        at(a).sym = s.symbol;
        store(result(g), result(a));
    }
    for (const std::string &tag : order) {
        int which = -1;
        for (std::size_t b = 0; b < cls.bases().size(); b++)
            if (cls.bases()[b].isVirtual && cls.bases()[b].type->unqualified()->tag() == tag) which = static_cast<int>(b);
        if (which < 0) outside("a virtual base the class does not lay out");
        sema::TypedId entry;
        for (std::map<std::string, sema::TypedId>::const_iterator e = named.begin(); e != named.end(); ++e)
            if (cls.findMember(e->first) == nullptr && baseNamed(cls, e->first) == which) entry = e->second;
        std::string symbol;
        TypeId sig;
        bool defaulted = false;
        if (!from.valid()) buildBase(cls.bases()[which], entry);
        else if (!memberBuilt_ || !memberBuilt_(key_, "^" + tag, 0, symbol, sig, defaulted) || T(sig).params().size() != 2 ||
                 !T(sig).params()[1]->isReference())
            broken("a virtual base copied by no constructor the parser recorded");
        else {     // a copy's: out of the source's own, at the same offset (virtualBaseCalls), handed flag 0
            const Type::BaseSpec &b = cls.bases()[which];
            const TypeId chars = types_.pointerTo(types_.charType()->id());
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(sig).params()[0]), std::vector<ValueId>(1, baseAddress(b)))));
            const InstId g = add(Op::Gep, chars, std::vector<ValueId>(1, result(add(Op::Bitcast, chars, std::vector<ValueId>(1, from)))));
            at(g).k = b.offset;
            ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(T(sig).params()[1]->referent())), std::vector<ValueId>(1, result(g)))));
            directCall(symbol, msFlagged(symbol, sig, ops, 0), ops);
        }
        const std::map<std::string, Live>::const_iterator g = guarded.find(tag);
        if (g == guarded.end()) continue;
        // Built: alive to the cleanups, which destroy it only where the count says so - the bases built so far, one more.
        guard(g->second.slot, T(g->second.cls), g->second.dtor);
        live_.back().when = count;
        live_.back().above = built++;
        store(count, iconst(types_.intType()->id(), built));
    }
    br(join);
    place(join);
}

// [except.ctor]/3 for a virtual base cl's flag guards: destroyed if a later part throws, only where this constructor
// built it - the walker's `$vb` count, 0 before the guard and the bases built so far after each; its cleanup asks it.
// The destructor is the base's own, as the walker's baseDestructorCall names it, on the address the layout gives it.
Lowering::Live Lowering::msGuardedVirtualBase(const Type::BaseSpec &b, ValueId count) {
    const Type &bt = *b.type->unqualified();
    Live l;
    std::string own;
    TypeId sig;
    bool defaulted = false;
    // One with virtual bases of its own by its ??1, its own part alone (the guard's "~V"), where destructor_ names its ??_D.
    if (bt.hasVirtualBase() && (!memberBuilt_ || !memberBuilt_(key_, "~" + bt.tag(), 0, own, sig, defaulted)))
        broken("a virtual base with virtual bases destroyed on unwinding by no destructor the parser recorded");
    l.dtor = bt.hasVirtualBase() ? own : destructor_ ? destructor_(bt.id()) : std::string();
    if (l.dtor.empty()) broken("a virtual base destroyed on unwinding whose destructor the parser recorded none for");
    l.cls = bt.id();
    l.when = count;
    l.slot = baseAddress(b);
    return l;
}

// [2.6.2]: a base with virtual bases of its own is handed its sub-VTT, `vtt + n` in this C2's or D2's - the entry
// the parser chose for it - as its second argument. What the ops take before the written arguments: 1, or 2.
std::size_t Lowering::baseVttArgument(const Type &base, const Type &ft, std::vector<ValueId> &ops) {
    const int entry = baseVtt_ ? baseVtt_(key_, base.tag()) : -1;
    if (entry < 0 && base.hasVirtualBase() && !target_.microsoftNames()) broken("a base handed a VTT the parser recorded no entry for");
    if (entry < 0) return 1;
    if (!vtt_.valid() || ft.params().size() < 2) outside("a base handed a VTT where this function has none");
    ops.push_back(vttAt(entry));
    return 2;
}

// Entry `entry` of this function's VTT, as the address a sub-VTT is: `vtt + entry` words.
ValueId Lowering::vttAt(int entry) {
    const InstId g = add(Op::Gep, F().value(vtt_).type, std::vector<ValueId>(1, vtt_));
    at(g).k = static_cast<long long>(entry) * T(types_.pointerTo(types_.voidType()->id())).size(target_);
    return result(g);
}

// [class.dtor]/8: last of all, the bases by their base-object destructors - Itanium's D2 - in the reverse order.
void Lowering::destroyBases(const Type &cls) {
    for (std::size_t n = cls.bases().size(); n-- > 0; ) {
        const Type::BaseSpec &b = cls.bases()[n];
        if (b.isVirtual) continue;     // the most-derived object's to destroy, never a base-object destructor's
        const Type &bt = *b.type->unqualified();
        std::string symbol;
        TypeId sig;
        bool defaulted = false;
        if (!memberBuilt_ || !memberBuilt_(key_, "~" + bt.tag(), 0, symbol, sig, defaulted)) {
            if (destructor_ && !destructor_(bt.id()).empty()) broken("a base destroyed by no destructor the parser recorded");
            continue;
        }
        const Type &ft = T(sig);
        if (ft.params().empty() || ft.params()[0]->pointee()->unqualified() != &bt) outside("a base's destructor of another class");
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, baseAddress(b)))));
        if (ft.params().size() != baseVttArgument(bt, ft, ops)) outside("a base's destructor of another class");
        directCall(symbol, sig, ops);
    }
}

// The members in declaration order: each named in the list initialised from it - `m()` and `m{}` value-initialised,
// one value stored or a plain class copied - and one the list leaves alone default-initialised, which is nothing.
void Lowering::memberInits(sema::TypedId fnNode, std::uint32_t from, std::uint32_t to) {
    const Type &cls = *T(thisType_).pointee()->unqualified();
    if (to == from + 1 && delegating(cls)) {
        delegateTo(cls, child(fnNode, from));
        return;
    }
    std::map<std::string, sema::TypedId> named;
    for (std::uint32_t i = from; i < to; i++) {
        const sema::TypedId mi = child(fnNode, i);
        if (syn(mi).kind != syntax::Kind::MemInit) outside("a constructor part that is not a mem-initialiser");
        if (cls.findMember(text(mi)) == nullptr && baseNamed(cls, text(mi)) < 0) outside("a mem-initialiser of the class itself or of no base");
        named[text(mi)] = mi;
    }
    if (msFlag_.valid()) msVirtualBases(cls, named);
    // [class.base.init]/10: the bases first, in the order the class names them, each by the constructor the parser chose.
    for (std::size_t b = 0; b < cls.bases().size(); b++) {
        if (cls.bases()[b].isVirtual && (vtt_.valid() || msFlag_.valid())) continue;     // C1's, or the guard's, never here
        sema::TypedId entry;
        for (std::map<std::string, sema::TypedId>::const_iterator e = named.begin(); e != named.end(); ++e)
            if (cls.findMember(e->first) == nullptr && baseNamed(cls, e->first) == static_cast<int>(b)) entry = e->second;
        openFull();     // [class.base.init]/7: each entry a full expression of its own
        buildBase(cls.bases()[b], entry);
        closeFull();
        // [except.ctor]/3: a base with a destructor, built, is destroyed - by its D2 - if a later part throws.
        const Type &bt = *cls.bases()[b].type->unqualified();
        if (bt.hasDestructor()) {
            std::string symbol;
            TypeId sig;
            bool defaulted = false;
            if (!memberBuilt_ || !memberBuilt_(key_, "~" + bt.tag(), 0, symbol, sig, defaulted))
                broken("a base destroyed on unwinding by no destructor the parser recorded");
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(sig).params()[0]), std::vector<ValueId>(1, baseAddress(cls.bases()[b])))));
            if (T(sig).params().size() != baseVttArgument(bt, T(sig), ops)) outside("a base's destructor of another class");
            guard(ops[0], bt, symbol);
            if (ops.size() == 2) live_.back().vtt = ops[1];     // its D2, handed the same sub-VTT
        }
    }
    // [class.cdtor]/4: once the bases are built the object is of this class - its vptrs, before any member.
    storeVptrs();
    for (const Member &m : cls.members()) {
        if (m.declaredIn != nullptr) continue;     // a base's, which its constructor built
        std::map<std::string, sema::TypedId>::const_iterator e = named.find(m.name);
        const Type &mt = *m.type->unqualified();
        long long elems = 0;
        const TypeId array = builtArray(mt, elems);
        if (array.valid()) {
            // `: m()` over elements no constructor builds ([dcl.init]/8): zeroed, and theirs from there.
            const bool zeroed = e != named.end() && count(e->second) == 0 && !(constructed_ && constructed_(array));
            if (zeroed) {
                const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, this_));
                at(g).k = m.offset;
                const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, result(g)));
                at(z).k = mt.size(target_);
            }
            if ((e != named.end() && !zeroed) || (e == named.end() && defaultInit_ && defaultInit_(cls.id(), m.name))) outside("an array member given an initialiser");
            buildElements(m, T(array), elems);
            continue;
        }
        if (e == named.end() && defaultInit_ && defaultInit_(cls.id(), m.name)) {
            // [class.base.init]/9: the member's own initialiser, which the parser replayed as this constructor's entry.
            const sema::TypedId d = memberDefault_ ? memberDefault_(key_, cls.tag() + "::" + m.name) : sema::TypedId();
            if (!d.valid()) outside("a member's default initialiser");
            e = named.insert(std::make_pair(m.name, d)).first;
        } else if (e == named.end() && (!builtMember(mt) || cls.kind() == Kind::Union || m.anonUnion != nullptr)) {
            continue;     // [class.union]/4: a union's members the list leaves out are not built
        }
        if (m.type->isReference()) {
            // [class.base.init]/8: a reference member bound to an object of its referent's type - the address stored.
            if (count(e->second) != 1 || !isLvalueNode(child(e->second, 0))) outside("a reference member bound to what is not an object");
            Val a = lvalue(child(e->second, 0));
            const Type &referent = *m.type->referent();
            // [dcl.init.ref]/5: a derived object binds as its base subobject.
            if (T(a.type).isStructOrUnion() && referent.isStructOrUnion() && T(a.type).unqualified() != referent.unqualified())
                a = baseSubobject(a, referent, "a reference member bound to another type");
            if (T(a.type).unqualified() != referent.unqualified() || (T(a.type).isConst() && !referent.isConst())) outside("a reference member bound to another type");
            const TypeId held = types_.pointerTo(referent.id());
            const InstId r = add(Op::Gep, types_.pointerTo(held), std::vector<ValueId>(1, this_));
            at(r).k = m.offset;
            store(result(r), result(add(Op::Bitcast, held, std::vector<ValueId>(1, a.v))));
            continue;
        }
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, this_));
        at(g).k = m.offset;
        if (builtMember(mt)) {
            // `: m()` ([dcl.init]/8): zeroed first where the default constructor is implicit, then built as one not named is.
            const bool valueInit = e != named.end() && count(e->second) == 0;
            if (valueInit && memberZeroed_ && memberZeroed_(key_, m.name)) {
                const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, result(g)));
                at(z).k = mt.size(target_);
            }
            openFull();
            buildMember(result(g), m, e != named.end() && !valueInit ? e->second : sema::TypedId());
            closeFull();
            // [except.ctor]/3: a member with a destructor, built, is destroyed if a later part of the constructor throws.
            if (mt.hasDestructor()) {
                const std::string dtor = destructor_ ? destructor_(mt.id()) : std::string();
                if (dtor.empty()) broken("a member destroyed on unwinding by no destructor the parser recorded");
                guard(result(g), mt, dtor);
            }
            continue;
        }
        const std::uint32_t k = count(e->second);
        if (m.width != 0 && k <= 1) {
            // A bit-field's initialiser goes into its unit beside the unit's other fields; `: b()` is its zero.
            openFull();
            bitStore(Val(result(g), tid(mt)), m, k == 1 ? exprTo(child(e->second, 0), tid(mt)) : Val(zeroOf(tid(mt)), tid(mt)));
            closeFull();
        } else if (k == 0) {
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, result(g)));
            at(z).k = mt.size(target_);
        } else if (k == 1 && scalar(mt)) {
            openFull();
            store(result(g), exprTo(child(e->second, 0), tid(mt)).v);
            closeFull();
        } else if (k == 1 && mt.isArray() && syn(child(e->second, 0)).kind == syntax::Kind::StringLit) {
            stringArray(child(e->second, 0), result(g), mt);     // [dcl.init.string]: `= "ab"`, `{"ab"}`, `: m("ab")`
        } else if (k == 1 && plainClass(mt) && objectNode(child(e->second, 0))) {
            const Val src = object(child(e->second, 0));
            if (T(src.type).unqualified() != &mt) outside("a member built from another type");
            copyObject(result(g), src.v, mt);
        } else if (mt.isArray() || plainClass(mt)) {
            // A member's own `= {...}` or `{...}` on an aggregate or an array of scalars, [dcl.init.aggr]: placed leaf by leaf.
            std::vector<sema::TypedId> parts;
            for (std::uint32_t i = 0; i < k; i++) parts.push_back(child(e->second, i));
            openFull();
            aggregateInit(result(g), mt, parts);
            closeFull();
        } else {
            outside("a mem-initialiser of " + std::to_string(k) + " values for '" + m.name + "'");
        }
    }
}

// The vptrs the parser stores in this constructor or destructor: each the address point of a table, at its offset -
// or, in Itanium's C2 or D2, the VTT's entry, into a word below a virtual base found through the vptr stored first.
void Lowering::storeVptrs() {
    const TypeId word = types_.pointerTo(types_.voidType()->id());
    for (const sema::VptrStore &s : vptrs_) {
        ValueId where;
        if (s.viaVBase) {
            // `this` + the vbase_offset `vbaseSlot` bytes from the vptr at `this`, + `fromVBase`: clang's getVTablePointers.
            const TypeId chars = types_.pointerTo(types_.charType()->id());
            const ValueId vptr = load(result(add(Op::Bitcast, types_.pointerTo(chars), std::vector<ValueId>(1, this_))), chars);
            const InstId slot = add(Op::Gep, types_.pointerTo(ptrdiffType()), std::vector<ValueId>(1, vptr));
            at(slot).k = s.vbaseSlot;
            std::vector<ValueId> moved(1, result(add(Op::Bitcast, chars, std::vector<ValueId>(1, this_))));
            moved.push_back(load(result(slot), ptrdiffType()));
            const InstId g = add(Op::Gep, types_.pointerTo(word), std::vector<ValueId>(1, result(add(Op::Gep, chars, moved))));
            at(g).k = s.fromVBase;
            where = result(g);
        } else {
            const InstId g = add(Op::Gep, types_.pointerTo(word), std::vector<ValueId>(1, this_));
            at(g).k = s.at;
            where = result(g);
        }
        if (s.fromVtt) {
            if (!vtt_.valid()) outside("a vptr out of a VTT this function is not handed");
            store(where, load(result(add(Op::Bitcast, types_.pointerTo(word), std::vector<ValueId>(1, vttAt(s.vttEntry)))), word));
            continue;
        }
        if (s.symbol.empty()) outside("a vptr out of no table the parser named");
        const InstId a = add(Op::Addr, word, std::vector<ValueId>());
        at(a).sym = s.symbol;
        at(a).k = s.addend;
        store(where, result(a));
    }
}

// A plain class's local from its form ([dcl.init]): default-initialised, it is left as it is; `{}` zeroes it;
// a braced list of scalars stores each member in order and zeroes the rest; `= o` or `(o)` copies o's bytes.
void Lowering::classLocal(sema::TypedId var, ValueId slot, const Type &t) {
    const sema::TypedNode &v = tree_.node(var);
    if (tree_.resolution(var).what == sema::Resolution::Call) outside("a local a constructor builds");
    const long long size = t.size(target_);
    switch (v.initForm) {
    case 0:
        if (v.count != 0) outside("a class local's initialiser of no form");
        return;
    case 3:
        zeroBlock(slot, size);
        return;
    case 1: {
        if (v.count != 1) outside("a class local initialised by " + std::to_string(v.count) + " values");
        if (nullMemberFunction(child(var, 0), t)) { zeroBlock(slot, size); return; }     // `int (S::*p)() = 0;`
        if (convertedLocal(var, *t.unqualified(), slot, false)) return;     // built in its slot by a conversion function
        // A call's plain class result, in the slot it came back into: its bytes are the local's ([class.copy]/12).
        if (!objectNode(child(var, 0)) && classResult(child(var, 0)) && !t.unqualified()->nonTrivialCopy()) {
            const sema::TypedId c = child(var, 0);
            openFull();     // the result, with a destructor, ends with the declarator's full expression
            const Val r = syn(c).kind == syntax::Kind::Call ? call(c) : operatorCall(c);
            if (!r.type.valid() || !T(r.type).isPointer() || T(r.type).pointee()->unqualified() != t.unqualified())
                outside("a class local initialised by a call's result of another type");
            copyObject(slot, r.v, t);
            closeFull();
            return;
        }
        // [expr.cond]/6: a conditional of two objects of the class, no destructor - the chosen arm's bytes are the local's.
        if (!objectNode(child(var, 0)) && classConditionalNode(child(var, 0)) && !t.hasDestructor() && !t.unqualified()->nonTrivialCopy()) {
            openFull();
            const Val o = conditionalObject(child(var, 0));
            if (T(o.type).unqualified() != t.unqualified()) outside("a class local initialised by a conditional of another type");
            copyObject(slot, o.v, t);
            closeFull();
            return;
        }
        if (!objectNode(child(var, 0)))
            outside(std::string("a class local initialised by a '") + syntax::kindName(syn(child(var, 0)).kind) + "' that is not an object");
        openFull();     // a call's arguments' temporaries die after the copy, at the declarator's end
        Val o = object(child(var, 0));
        if (t.isMemberFunctionPointer() && T(o.type).unqualified() != t.unqualified()) {
            memberFunctionPointerInto(slot, o, t);
            closeFull();
            return;
        }
        // [class.copy]/12 with [conv.ptr]/3: a derived object's base subobject is what is copied - its bytes.
        if (T(o.type).isStructOrUnion() && T(o.type).unqualified() != t.unqualified())
            o = baseSubobject(o, t, "a class local initialised from another type");
        if (T(o.type).unqualified() != t.unqualified()) outside("a class local initialised from another type");
        copyObject(slot, o.v, t);
        closeFull();
        return;
    }
    default:
        if (listFits(t, v.count)) { listInit(slot, t, var, 0); return; }
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = 0; i < v.count; i++) parts.push_back(child(var, i));
        aggregateInit(slot, t, parts);
        return;
    }
}

// An object's bytes zeroed: past 64 of them by the platform's memset, as `new T[n]()`'s are, never one store a word.
void Lowering::zeroBlock(ValueId slot, long long bytes) {
    if (bytes <= 64) { const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot)); at(z).k = bytes; return; }
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    std::vector<ValueId> args(1, result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, slot))));
    args.push_back(iconst(tid(*types_.get(Kind::Int)), 0));
    args.push_back(iconst(tid(*types_.get(target_.sizeType())), bytes));
    runtimeCall("memset", voidPtr, args);
}

// [dcl.init.aggr] for a plain class from a list the flat one does not fit: zeroed, then each value placed in order -
// a `{}` node initialising the member it reaches whole, a value reaching into a member that is an aggregate (brace
// elision, [dcl.init.aggr]/11) - as the parser's emitAggregate places them; a value past the last member is refused.
void Lowering::aggregateInit(ValueId slot, const Type &t, const std::vector<sema::TypedId> &parts) {
    zeroBlock(slot, t.size(target_));
    std::size_t next = 0;
    aggregateFill(slot, *t.unqualified(), parts, next);
    if (next != parts.size()) outside("a braced list with values past its aggregate");
}

// The members of a class, or the elements of an array, at `slot`, each from the cursor while values are left:
// a scalar or a scoped enumeration stored, a reference bound, a class of bytes or an array filled in turn. The forms
// the parser groups - a bit-field, a base - are refused by name; an anonymous union is one slot of its own type.
void Lowering::aggregateFill(ValueId slot, const Type &t, const std::vector<sema::TypedId> &parts, std::size_t &next) {
    if (t.isArray()) {
        if (t.length() <= 0 || !t.pointee()->isComplete())
            outside("a braced list reaching an array of '" + t.pointee()->describe() + "'");
        const Type &et = *t.pointee()->unqualified();
        const TypeId ep = tid(*types_.pointerTo(&et));
        const ValueId base = result(add(Op::Bitcast, ep, std::vector<ValueId>(1, slot)));
        for (long long i = 0; i < t.length() && (next < parts.size() || !aggCtors_.empty() || !aggDefaults_.empty()); i++) {
            const InstId g = add(Op::Gep, ep, std::vector<ValueId>(1, base));
            at(g).k = i * et.size(target_);
            if (next < parts.size()) aggregateItem(result(g), et, parts, next);
            else aggregateTail(result(g), et);
        }
        return;
    }
    // An aggregate recordedAggregate walks may hold members of classes with constructors.
    const bool walked = aggWalk_ && t.isStructOrUnion() && t.isComplete() && !t.polymorphic() && !t.hasVirtualBase();
    if ((!bytesClass(t) && !walked) || !t.bases().empty()) outside("a braced list reaching a '" + t.describe() + "'");
    for (const Member &m : t.members()) {
        // [dcl.init.aggr]/16: a union takes one value, for its first member.
        if (t.kind() == Kind::Union && &m != &t.members().front()) return;
        if (next >= parts.size() && aggCtors_.empty() && aggDefaults_.empty()) return;
        // [class.union]/5: an anonymous union's run of members is one slot of the union's type, filled as a member of it.
        if (m.anonUnion != nullptr) {
            if (&m != &t.members().front() && m.continuesUnion(&m - 1)) continue;
            if (next >= parts.size() && aggCtors_.empty()) continue;
            if (next >= parts.size()) outside("an anonymous union past a braced list's end");
            const InstId u = add(Op::Gep, tid(*types_.pointerTo(m.anonUnion)), std::vector<ValueId>(1, slot));
            at(u).k = m.offset;
            aggregateItem(result(u), *m.anonUnion, parts, next);
            continue;
        }
        if (m.name.empty() || (m.width != 0 && !scalar(*m.type->unqualified()))) outside("a braced list reaching a member the lowering does not place");
        if (m.width != 0) {
            // [dcl.init.aggr] on a bit-field: its value, or its zero, put into its unit beside the unit's other fields.
            const TypeId ft = tid(*m.type->unqualified());
            const InstId u = add(Op::Gep, tid(*types_.pointerTo(&T(ft))), std::vector<ValueId>(1, slot));
            at(u).k = m.offset;
            bitStore(Val(result(u), ft), m, next < parts.size() ? exprTo(parts[next++], ft) : Val(zeroOf(ft), ft));
            continue;
        }
        if (m.type->isReference()) {
            if (next >= parts.size()) continue;
            // [dcl.init.aggr]/2: a reference member is bound by its value - an object of its referent's type, its address.
            const sema::TypedId p = parts[next++];
            if (!isLvalueNode(p) || !referable(*m.type->referent())) outside("a braced list binding a reference member to what is not an object");
            Val b = lvalue(p);
            if (T(b.type).isStructOrUnion() && m.type->referent()->isStructOrUnion() && T(b.type).unqualified() != m.type->referent()->unqualified())
                b = baseSubobject(b, *m.type->referent(), "a braced list binding a reference member to another type");
            if (T(b.type).unqualified() != m.type->referent()->unqualified() || (T(b.type).isConst() && !m.type->referent()->isConst()))
                outside("a braced list binding a reference member to another type");
            const TypeId pt = tid(*types_.pointerTo(m.type->referent()));
            const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(pt))), std::vector<ValueId>(1, slot));
            at(g).k = m.offset;
            store(result(g), result(add(Op::Bitcast, pt, std::vector<ValueId>(1, b.v))));
            continue;
        }
        const Type &mt = *m.type->unqualified();
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, slot));
        at(g).k = m.offset;
        if (next < parts.size()) aggregateItem(result(g), mt, parts, next);
        else aggregateTail(result(g), mt, MemberAt(t.unqualified()->id(), static_cast<std::uint32_t>(&m - t.members().data())));
    }
}

// One member or element from the cursor: `{}` takes the next value as a list of its own - empty, it leaves the zero;
// a scalar's `{v}` is v ([dcl.init.list]/3) - and any other value is stored in a scalar or elided into an aggregate.
void Lowering::aggregateItem(ValueId at0, const Type &mt, const std::vector<sema::TypedId> &parts, std::size_t &next) {
    if (recordedMember(mt)) { aggregateMember(at0, mt, parts, next); return; }
    const AggMark mark = { live_.size(), aggGuarded_, aggLive_.size() };
    const BlockId madeIn = cur_;
    const sema::TypedId p = parts[next];
    const bool braces = syn(p).kind == syntax::Kind::Other && text(p) == "{}";
    // A class with a destructor is walked member by member, each member built as recorded - not copied in whole.
    const bool walked = mt.isArray() || (mt.isStructOrUnion() && mt.kind() != Kind::Union && (braces ||
                        tree_.node(p).type == nullptr || tree_.node(p).type->unqualified() != &mt));
    if (aggGuards_ && mt.hasDestructor() && !walked) outside("an aggregate's member with a destructor that no constructor builds");
    const bool leaf = scalar(mt) || mt.isScopedEnumeration();
    if (braces) {
        next++;
        std::vector<sema::TypedId> inner;
        for (std::uint32_t i = 0; i < count(p); i++) inner.push_back(child(p, i));
        if (inner.empty()) return;
        if (leaf) {
            if (inner.size() != 1) outside("a scalar's braces holding more than one value");
            store(at0, exprTo(inner[0], tid(mt)).v);
            return;
        }
        if (inner.size() == 1 && mt.isArray() && syn(inner[0]).kind == syntax::Kind::StringLit && !mt.pointee()->isPointer()) {
            stringArray(inner[0], at0, mt);     // [dcl.init.string]/1: the literal in braces
            return;
        }
        std::size_t k = 0;
        aggregateFill(at0, mt, inner, k);
        if (k != inner.size()) outside("a braced list with values past its aggregate");
        guardWhole(at0, mt, madeIn, mark);
        return;
    }
    if (leaf) {
        store(at0, exprTo(p, tid(mt)).v);
        next++;
        return;
    }
    if (syn(p).kind == syntax::Kind::StringLit) {
        // [dcl.init.string]: a character array's string, its own list.
        if (!mt.isArray() || mt.pointee()->isPointer()) outside("a string inside a braced list");
        stringArray(p, at0, mt);
        next++;
        return;
    }
    // [dcl.init.aggr]/11: an object of the member's own class initialises it whole - no braces are elided into it.
    const sema::TypedNode &pn = tree_.node(p);
    if (mt.isStructOrUnion() && pn.type != nullptr && pn.type->unqualified() == &mt && objectNode(p) && !mt.nonTrivialCopy()) {
        copyObject(at0, object(p).v, mt);
        next++;
        return;
    }
    aggregateFill(at0, mt, parts, next);     // brace elision: the value reaches into the member
    guardWhole(at0, mt, madeIn, mark);
}

// [dcl.init.aggr]/2 for an aggregate whose members' classes have constructors, as the parser recorded building each
// (Parser::noteAggregateMember): the list placed as aggregateInit places it, those members built as recorded - by the var, or
// by the record a namespace-scope object's guard holds (Parser::emitRecordedInit). False: no record.
bool Lowering::recordedAggregate(sema::TypedId var, ValueId slot, const Type &t, bool guarded) {
    sema::ListBuilt lb;
    return listBuilt_ && listBuilt_(tree_.node(var).syntax, lb) && recordedAggregate(var, slot, t, lb, guarded);
}

bool Lowering::recordedAggregate(sema::TypedId var, ValueId slot, const Type &t, const sema::ListBuilt &lb, bool guarded) {
    if (!lb.members) return false;
    std::vector<sema::TypedId> parts;
    for (std::uint32_t i = tree_.node(var).bounds; i < tree_.node(var).count; i++) parts.push_back(child(var, i));
    TypeId leaf = tid(t);
    while (T(leaf).isArray()) leaf = tid(*T(leaf).pointee());
    if (T(leaf).hasDestructor() && (!guarded || t.isArray())) outside("an aggregate with a destructor built member by member");
    openFull();
    aggregateBuilt(slot, t, parts, lb);
    closeFull();
    return true;
}

// The list placed as recorded; with a destructor, [except.ctor]/2: each member a constructor built is guarded until the
// whole is made, so a later member's throw destroys those before it - then their guards end, the whole's the caller's.
void Lowering::aggregateBuilt(ValueId slot, const Type &t, const std::vector<sema::TypedId> &parts, const sema::ListBuilt &lb) {
    const std::vector<sema::ListElement> outerCtors = aggCtors_;
    const std::size_t outerNext = aggNext_, outerGuarded = aggGuarded_, mark = live_.size();
    const bool outerGuards = aggGuards_;
    std::vector<AggLive> outerLive;
    outerLive.swap(aggLive_);
    aggCtors_ = lb.elems;
    aggNext_ = 0;
    const std::vector<std::pair<MemberAt, sema::TypedId> > outerDefaults = aggDefaults_;
    const std::size_t outerDefault = aggDefault_;
    aggDefaults_ = lb.defaults;
    aggDefault_ = 0;
    const bool outerWalk = aggWalk_;
    aggWalk_ = true;
    aggGuards_ = t.hasDestructor();
    aggGuarded_ = 0;
    aggregateInit(slot, t, parts);
    if (aggNext_ != aggCtors_.size() || aggDefault_ != aggDefaults_.size()) outside("an aggregate whose members the parser built otherwise");
    if (aggGuards_ && live_.size() != mark + aggGuarded_) {
        madeWhole(0);
    } else if (aggGuards_) {
        closeScope(mark, true);
    }
    aggLive_.swap(outerLive);
    aggCtors_ = outerCtors;
    aggNext_ = outerNext;
    aggDefaults_ = outerDefaults;
    aggDefault_ = outerDefault;
    aggWalk_ = outerWalk;
    aggGuards_ = outerGuards;
    aggGuarded_ = outerGuarded;
}

// [class.temporary]/3: the values' temporaries outlive the list, so each member's guard from `aggMark` on stays under
// them, a flag set where the member's address was made and cleared here, the whole made.
void Lowering::madeWhole(std::size_t aggMark) {
    if (fullFrom() == kNoFull) outside("an aggregate with a destructor whose members' values leave temporaries");
    for (std::size_t k = aggMark; k < aggLive_.size(); k++) {
        const AggLive &g = aggLive_[k];
        if (!live_[g.live].built.valid() && !flagUnder(g.live, g.block, g.made)) outside("an aggregate's member guarded from no address of this block");
        store(live_[g.live].built, iconst(tid(*types_.get(Kind::Bool)), 0));
    }
}

// [except.ctor]/2: a member class with a destructor, its members placed, is made - its members' guards end and one for
// the whole takes their place, so a later member's throw runs the member's own destructor.
void Lowering::guardWhole(ValueId at0, const Type &mt, BlockId madeIn, const AggMark &m) {
    if (!aggGuards_ || !mt.isStructOrUnion() || mt.kind() == Kind::Union || !mt.hasDestructor()) return;
    const std::string dtor = destructor_ ? destructor_(mt.id()) : std::string();
    if (dtor.empty()) return;
    if (live_.size() == m.live + aggGuarded_ - m.guarded) closeScope(m.live, true);
    else madeWhole(m.agg);
    if (live_.size() == m.live) aggGuarded_ = m.guarded;
    aggLive_.resize(m.agg);
    guard(at0, mt, dtor);
    aggGuarded_++;
    const AggLive g = { live_.size() - 1, madeIn, at0 };
    aggLive_.push_back(g);
}

// Whether the next recorded member is one of class `mt`.
bool Lowering::recordedMember(const Type &mt) const {
    return aggNext_ < aggCtors_.size() && mt.isStructOrUnion() && T(aggCtors_[aggNext_].signature).isFunction() &&
           T(aggCtors_[aggNext_].signature).params()[0]->pointee()->unqualified() == mt.unqualified();
}

// Such a member, built as recorded: its bytes from an object of its class, or the constructor called with the value the
// list gives it, a `{}`'s values, or - past the list's end, the zeroing done - none.
void Lowering::aggregateMember(ValueId at0, const Type &mt, const std::vector<sema::TypedId> &parts, std::size_t &next) {
    const sema::ListElement e = aggCtors_[aggNext_++];
    const BlockId madeIn = cur_;
    std::vector<sema::TypedId> args;
    if (next < parts.size()) {
        const sema::TypedId p = parts[next++];
        if (syn(p).kind == syntax::Kind::Other && text(p) == "{}") for (std::uint32_t i = 0; i < count(p); i++) args.push_back(child(p, i));
        else args.push_back(p);
    }
    if (e.defaulted || args.size() != e.count) outside("an aggregate's member built from values the parser counted otherwise");
    const Type &ct = T(e.signature);     // bytes, or the copy constructor: either way `M(...)` may be built in place
    const bool copied = e.bytes || (e.count == 1 && ct.params().size() == 2 && ct.params()[1]->isReference() &&
                                    ct.params()[1]->pointee()->unqualified() == mt.unqualified());
    sema::Resolution conv;
    if (copied && aggGuards_ && mt.hasDestructor() && destroyedTemporary(args[0]) && tree_.node(args[0]).type->unqualified() == mt.unqualified() &&
        !convertedTemporary(args[0], conv)) {
        constructHere(args[0], at0, mt);     // [dcl.init]/17: `M(...)` built in the member, no temporary left to outlive it
    } else if (e.bytes) {     // an object of its class, or a temporary of it (`{ V(1), 2 }`): its bytes
        copyObject(at0, classValue(args[0], mt).v, mt);
    } else {
        const Type &ft = T(e.signature);
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, at0))));
        argumentList(ft, 1, false, args, false, ops);
        directCall(e.symbol, msFlagged(e.symbol, e.signature, ops, 1), ops);
    }
    if (!aggGuards_ || !mt.hasDestructor()) return;
    const std::string dtor = destructor_ ? destructor_(mt.id()) : std::string();
    if (dtor.empty()) broken("an aggregate's member whose destructor the parser recorded none for");
    guard(at0, mt, dtor);
    aggGuarded_++;
    const AggLive g = { live_.size() - 1, madeIn, at0 };
    aggLive_.push_back(g);
}

// `base + i * size`: element `i` of an array of `et`, through char arithmetic as indexBytes writes it.
ValueId Lowering::elementAt(ValueId base, ValueId i, const Type &et) {
    const TypeId chars = tid(*types_.pointerTo(types_.charType()));
    const TypeId diff = ptrdiffType();
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, chars, std::vector<ValueId>(1, base))));
    const ValueId index = convert(Val(i, types_.intType()->id()), diff).v;  // named first: argument order is unspecified
    ops.push_back(op2(Op::Mul, diff, index, iconst(diff, et.size(target_))));
    return result(add(Op::Bitcast, types_.pointerTo(et.id()), std::vector<ValueId>(1, result(add(Op::Gep, chars, ops)))));
}

// A guard that must stay under what was built after it: live_[live] given a flag - zeroed where the full expression
// began, set in `block` after `after` was made (the block's start: false) - which its owner clears, the object made.
bool Lowering::flagUnder(std::size_t live, BlockId block, ValueId after) {
    const TypeId boolT = tid(*types_.get(Kind::Bool));
    const ValueId flag = entryAlloca(boolT, "$built");
    live_[live].built = flag;
    store(flag, iconst(boolT, 0));
    moveStore(full_.back().block, full_.back().at);
    store(flag, iconst(boolT, 1));
    const std::vector<InstId> &g = F().blockArena[block.v].insts;
    std::size_t pos = 0;
    for (std::size_t k = 0; k < g.size(); k++)
        if (g[k].v == F().values[after.v].def.v) pos = k + 1;
    const bool found = pos != 0;
    moveStore(block, pos);
    return found;
}

// The flag's setting just made, its constant and its store, moved to `block` at `pos`, past which `pos` then stands.
void Lowering::moveStore(BlockId block, std::size_t &pos) {
    std::vector<InstId> &here = F().blockArena[cur_.v].insts;
    if (here.size() < 2 || at(here.back()).op != Op::Store || at(here[here.size() - 2]).op != Op::IConst)
        outside("a built flag's setting not where it was made");
    const InstId value = here[here.size() - 2], put = here.back();
    here.resize(here.size() - 2);
    std::vector<InstId> &to = F().blockArena[block.v].insts;
    to.insert(to.begin() + static_cast<std::ptrdiff_t>(pos), put);
    to.insert(to.begin() + static_cast<std::ptrdiff_t>(pos), value);
    pos += 2;
}

// Past the list's end ([dcl.init.aggr]/8, the zeroing done): each member left to a constructor, in the parser's order.
// A member's own initialiser builds it where the parser recorded one; [dcl.init.aggr]/7 as C++14 has it.
void Lowering::aggregateTail(ValueId at0, const Type &t, MemberAt own) {
    if (own.cls.valid() && aggDefault_ < aggDefaults_.size() && aggDefaults_[aggDefault_].first == own) {
        std::vector<sema::TypedId> one(1, aggDefaults_[aggDefault_++].second);
        std::size_t next = 0;
        aggregateItem(at0, t, one, next);
        return;
    }
    const bool walked = t.isArray() || (t.isStructOrUnion() && t.kind() != Kind::Union);
    if (aggGuards_ && t.hasDestructor() && !recordedMember(t) && !walked) outside("an aggregate's member with a destructor that no constructor builds");
    if (aggNext_ >= aggCtors_.size() && aggDefault_ >= aggDefaults_.size()) return;
    if (recordedMember(t)) {
        std::size_t none = 0;
        aggregateMember(at0, t, std::vector<sema::TypedId>(), none);
    } else if (t.isArray() && t.length() > 0) {
        const Type &et = *t.pointee()->unqualified();
        const TypeId ep = tid(*types_.pointerTo(&et));
        for (long long i = 0; i < t.length(); i++) {
            const InstId g = add(Op::Gep, ep, std::vector<ValueId>(1, result(add(Op::Bitcast, ep, std::vector<ValueId>(1, at0)))));
            at(g).k = i * et.size(target_);
            aggregateTail(result(g), et);
        }
    } else if (t.isStructOrUnion()) {
        const AggMark mark = { live_.size(), aggGuarded_, aggLive_.size() };
        const BlockId madeIn = cur_;
        for (const Member &m : t.members()) {
            if (t.kind() == Kind::Union && &m != &t.members().front()) return;
            if (m.type->isReference()) continue;
            const Type &mt = *m.type->unqualified();
            const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, at0));
            at(g).k = m.offset;
            aggregateTail(result(g), mt, MemberAt(t.unqualified()->id(), static_cast<std::uint32_t>(&m - t.members().data())));
        }
        guardWhole(at0, t, madeIn, mark);
    }
}

// [dcl.init.aggr]/2 for a list a plain class takes member by member: no base, no more values than members, every
// member a plain scalar or a scoped enumeration - so no value reaches into an array or a nested class, which the
// flattened list cannot say.
bool Lowering::listFits(const Type &t, std::uint32_t values) const {
    const std::vector<Member> &ms = t.unqualified()->members();
    if (!t.unqualified()->bases().empty() || values > ms.size()) return false;
    for (std::size_t i = 0; i < ms.size(); i++)
        if (!(scalar(*ms[i].type) || ms[i].type->isScopedEnumeration()) || ms[i].width != 0 || ms[i].anonUnion != nullptr) return false;
    return true;
}

// Such a list into `slot`: zeroed, then each value stored in its member in order - the values node `list`'s parts from `from`.
// A list storing every member of a class with no padding leaves no byte for the zeroing to decide: none is made.
void Lowering::listInit(ValueId slot, const Type &t, sema::TypedId list, std::uint32_t from) {
    const std::vector<Member> &ms = t.unqualified()->members();
    int stored = 0;
    for (std::size_t i = 0; count(list) - from == ms.size() && i < ms.size(); i++) stored += ms[i].type->size(target_);
    if (stored != t.size(target_)) {
        const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
        at(z).k = t.size(target_);
    }
    for (std::uint32_t i = from; i < count(list); i++) {
        const TypeId mt = tid(*ms[i - from].type->unqualified());
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(mt))), std::vector<ValueId>(1, slot));
        at(g).k = ms[i - from].offset;
        store(result(g), exprTo(child(list, i), mt).v);
    }
}

// A class whose local a constructor builds or a destructor destroys, the lowering calling both: no vptr, no base, the
// layout simpleLayout or buildableLayout takes - the constructors and destructors the lowering itself reaches (M3b.2).
bool Lowering::builtClass(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete() || plainClass(t)) return false;
    const Type &c = *t.unqualified();
    return simpleLayout(c) || buildableLayout(c, false, true);     // a union of scalars, its one initialiser set, among them
}

// A local of a class builtClass does not take - a vptr, a polymorphic base, a virtual base, a member of any - built and
// destroyed by the calls the parser recorded as builtLocal's is: its layout is its constructors' business.
bool Lowering::heldClass(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete() || plainClass(t) || builtClass(t)) return false;
    const Type &c = *t.unqualified();
    return constructed_ && constructed_(c.id());
}

// [dcl.init]/17 and [class.dtor]/4 for such a local: the constructor the parser chose called on
// its slot with the declarator's values - after a zeroing where [dcl.init]/8 asked one - or, where none built it, the
// plain forms; then, with a destructor, alive to its scope's end and its region unwinding to a cleanup that destroys it.
void Lowering::builtLocal(sema::TypedId var, ValueId slot, const Type &t) {
    const Type &c = *t.unqualified();
    const sema::TypedNode &v = tree_.node(var);
    if (tree_.resolution(var).what == sema::Resolution::Call) {
        std::string symbol;
        TypeId sig;
        bool defaulted = false, zeroed = false;
        if (!localBuilt_ || !localBuilt_(v.syntax, symbol, sig, defaulted, zeroed)) broken("a local built by no constructor the parser recorded");
        const Type &ft = T(sig);
        // [dcl.fct.default]/9: a default is evaluated here, in the caller's frame - the `var` node's last parts.
        if (defaulted && v.count + 1 != ft.params().size()) outside("a local built with default arguments");
        TypeId listParam;
        std::uint32_t listed = 0;
        const bool list = localList_ && localList_(v.syntax, listParam, listed);
        // [dcl.init.list]/3: braces reach a constructor as parentheses do, one value per parameter, unless a parameter
        // is the initializer_list the parser built a backing array for.
        if (v.initForm == 2 && !list)
            for (std::size_t i = 1; i < ft.params().size(); i++) {
                const Type &p = ft.params()[i]->isReference() ? *ft.params()[i]->referent()->unqualified() : *ft.params()[i]->unqualified();
                if (p.isStructOrUnion() && p.isSpecialization() && p.templateName() == "initializer_list")
                    outside("a local's initializer_list of braced elements");
            }
        if (ft.params().empty() || ft.params()[0]->pointee()->unqualified() != &c) outside("a local's constructor of another class");
        if (zeroed) {
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
            at(z).k = c.size(target_);
        }
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, slot))));
        // [class.temporary]/4: the arguments' temporaries are destroyed at the declarator's end, before the local is alive.
        openFull();
        if (list) {
            if (ft.params().size() != 2 || ft.params()[1] != &T(listParam)) outside("a local's initializer_list of another parameter");
            ops.push_back(initializerList(var, T(listParam), listed));
        } else if (v.count != 0) {
            arguments(var, 0, ft, 1, false, ops);
        } else if (ft.params().size() != 1) {
            outside("a local's default constructor of parameters");
        }
        const TypeId called = msFlagged(symbol, sig, ops, 1);
        directCall(symbol, called, ops);
        closeFull();
    } else if (c.hasVirtualBase()) {
        outside("a local of a class with a virtual base built by no constructor");
    } else if (v.initForm == 1 && v.count == 1 && closureBuiltNode(child(var, 0))) {
        // `auto f = [h]...`: the closure is the local itself, built in its slot ([expr.prim.lambda]/2, the parser's choice).
        if (T(TypeTable::id(tree_.node(child(var, 0)).type)).unqualified() != &c) outside("a class local initialised by a lambda of another type");
        closure(child(var, 0), slot);
    } else if (convertedLocal(var, c, slot, false)) {
        // built in its slot by the initialiser's conversion function
    } else if (elidedLocal(var)) {
        elidedCall(child(var, 0), slot);
    } else if (v.initForm == 1 && v.count == 1 && temporaryNode(child(var, 0)) && !plainTemporary(child(var, 0))) {
        // `T x = T(...)` copied, not built in place: the temporary's bytes, the temporary destroyed at the full expression's end.
        openFull();
        Val o = temporary(child(var, 0));
        // [class.copy]/12 with [conv.ptr]/3: a derived temporary's base subobject is what is copied - its bytes.
        if (T(o.type).isStructOrUnion() && T(o.type).unqualified() != &c && !c.nonTrivialCopy())
            o = baseSubobject(o, c, "a class local initialised from a temporary of another type");
        if (T(o.type).unqualified() != &c) outside("a class local initialised from a temporary of another type");
        copyObject(slot, o.v, c);
        closeFull();
    } else if (v.initForm == 1 && v.count == 1 && heldTemporaryInto(child(var, 0), slot, c)) {
        // built in place: the copy it would have been is the bytes of a class nothing destroys ([class.copy]/31)
    } else if (v.initForm == 2 && c.isSpecialization() && c.templateName() == "initializer_list") {
        // [dcl.init.list]/5-6: `auto a = {1, 2}` - a backing array of this frame, alive as long as the local, and its bytes.
        std::vector<sema::TypedId> elems;
        for (std::uint32_t i = 0; i < v.count; i++) elems.push_back(child(var, i));
        copyObject(slot, initializerListOf(elems, c), c);
    } else if ((v.initForm == 2 || v.initForm == 3) && recordedAggregate(var, slot, c, true)) {
        // [dcl.init.aggr]/2: an aggregate built member by member, as the parser recorded
    } else {
        // No constructor ran: a copy of bytes, which a class whose copy is a constructor would have recorded as a call.
        if (constructed_ && constructed_(c.id()) && v.initForm != 1) outside("a local of a constructed class built by no constructor");
        classLocal(var, slot, t);
    }
    if (!c.hasDestructor()) return;
    Live l;
    l.dtor = destructor_ ? destructor_(c.id()) : std::string();
    if (l.dtor.empty()) broken("a local whose destructor the parser recorded none for");
    guard(slot, c, l.dtor);
}

// [dcl.init.list]/5: `parent`'s `n` parts, each copy-initialising an element of a backing array of this frame, and an
// initializer_list over it laid as <initializer_list> lays it - `first_`, `count_` - for parameter `param`: its address.
ValueId Lowering::initializerList(sema::TypedId parent, const Type &param, std::uint32_t n) {
    if (n == 0 || count(parent) != n) outside("an initializer_list of no layout the lowering knows");
    std::vector<sema::TypedId> elems;
    for (std::uint32_t i = 0; i < n; i++) elems.push_back(child(parent, i));
    sema::ListBuilt lb;
    if (listBuilt_) listBuilt_(tree_.node(parent).syntax, lb);
    return initializerListOf(elems, param, lb);
}

// The same over the elements themselves - a braced argument's, which may be one scalar (the list of one the syntax tree
// flattens) or none: `{}` is a null `first_` and a `count_` of 0. Elements of a class are built as the parser's record
// `lb` says, each alive to the full expression's end where the class has a destructor ([dcl.init.list]/6).
ValueId Lowering::initializerListOf(const std::vector<sema::TypedId> &elems, const Type &param, const sema::ListBuilt &lb) {
    const std::uint32_t n = static_cast<std::uint32_t>(elems.size());
    const Type &il = param.isReference() ? *param.referent()->unqualified() : *param.unqualified();
    if (!param.isReference() && !bytesReturned(il)) outside("an initializer_list parameter passed as no other class is");
    if (il.findMember("first_") == nullptr || il.findMember("count_") == nullptr) outside("an initializer_list of no layout the lowering knows");
    const Member &firstM = *il.findMember("first_");
    const Member &countM = *il.findMember("count_");
    if (!firstM.type->isPointer()) outside("an initializer_list of no layout the lowering knows");
    const Type &e = *firstM.type->pointee()->unqualified();
    const ValueId base = backingArray(elems, e, lb);
    const ValueId object = entryAlloca(tid(il), "$il");
    const ValueId self = result(add(Op::Bitcast, tid(*types_.pointerTo(&il)), std::vector<ValueId>(1, object)));
    const InstId f = add(Op::Gep, tid(*types_.pointerTo(firstM.type)), std::vector<ValueId>(1, self));
    at(f).k = firstM.offset;
    store(result(f), result(add(Op::Bitcast, tid(*firstM.type), std::vector<ValueId>(1, base))));
    const InstId c = add(Op::Gep, tid(*types_.pointerTo(countM.type)), std::vector<ValueId>(1, self));
    at(c).k = countM.offset;
    store(result(c), iconst(tid(*countM.type), n));
    return result(add(Op::Bitcast, tid(*types_.pointerTo(param.isReference() ? param.referent() : &il)), std::vector<ValueId>(1, self)));
}

// An initializer_list's backing array of `e` over its parts: a scalar each converted, a class's element built as the
// parser's record `lb` says, alive to the full expression's end where it has a destructor; the first's address, or null.
ValueId Lowering::backingArray(const std::vector<sema::TypedId> &elems, const Type &e, const sema::ListBuilt &lb) {
    const std::uint32_t n = static_cast<std::uint32_t>(elems.size());
    const bool built = !scalar(e);
    // No record of the elements is their bytes, where the class has no copy of its own or destructor to have been recorded.
    const bool bytes = built && lb.elems.empty() && n != 0 && e.isStructOrUnion() && !e.nonTrivialCopy() && !e.hasDestructor();
    if (built && (!e.isStructOrUnion() || !e.isComplete() || (lb.elems.size() != n && !bytes)))
        outside("an initializer_list of '" + e.describe() + "' elements");
    const std::string dtor = built && e.hasDestructor() && destructor_ ? destructor_(e.id()) : std::string();
    if (built && e.hasDestructor() && (dtor.empty() || fullFrom() == kNoFull)) outside("an initializer_list of elements with a destructor outside a full expression");
    const TypeId ptr = tid(*types_.pointerTo(&e));
    ValueId base;
    if (n == 0) {
        base = result(add(Op::Null, ptr, std::vector<ValueId>()));
    } else {
        const ValueId backing = entryAlloca(tid(*types_.arrayOf(&e, n)), "$ilbacking");
        base = result(add(Op::Bitcast, ptr, std::vector<ValueId>(1, backing)));
    }
    for (std::uint32_t i = 0; i < n; i++) {
        const InstId g = add(Op::Gep, ptr, std::vector<ValueId>(1, base));
        at(g).k = static_cast<long long>(i) * e.size(target_);
        if (!built) { store(result(g), exprTo(elems[i], tid(e)).v); continue; }
        if (bytes) {
            sema::ListElement copied;
            copied.bytes = true;
            listElement(result(g), e, elems[i], copied);
            continue;
        }
        if (lb.elems[i].first != i || lb.elems[i].count != 1) broken("an initializer_list element the record does not place");
        listElement(result(g), e, elems[i], lb.elems[i]);
        if (!dtor.empty()) guard(result(g), e, dtor);
    }
    return base;
}

// One element of an initializer_list's backing array at `at0` from its part, as the parser built it: a trivially copyable
// object's bytes; the constructor it chose over the part - a `{}` node's values as the arguments, or made into the one
// initializer_list the constructor takes (the record of that inner list by the node), or the part itself, copied in.
void Lowering::listElement(ValueId at0, const Type &et, sema::TypedId part, const sema::ListElement &e) {
    if (e.bytes) {
        // [over.ics.user]: a value of another type reaches it through the converting constructor the parser chose.
        ValueId made;
        if (convertedTemporary(part, et, true, made)) { copyObject(at0, made, et); return; }
        if (!objectNode(part)) outside("an initializer_list element copied from what is not an object");
        Val o = object(part);
        if (T(o.type).isStructOrUnion() && T(o.type).unqualified() != et.unqualified())
            o = baseSubobject(o, et, "an initializer_list element copied from another type");     // slicing: the base's bytes
        if (T(o.type).unqualified() != et.unqualified()) outside("an initializer_list element copied from another type");
        copyObject(at0, o.v, et);
        return;
    }
    // [dcl.fct.default]/9: the defaults the parser completed the element's constructor with, keyed by its braces.
    const sema::TypedId defaults = e.defaulted && memberDefault_ ? memberDefault_(key_, "^$list:" + std::to_string(syn(part).loc)) : sema::TypedId();
    if (e.defaulted && !defaults.valid()) outside("an initializer_list element built with default arguments");
    if (e.symbol.empty() || !e.signature.valid()) broken("an initializer_list element built by no constructor the parser recorded");
    const Type &ft = T(e.signature);
    if (!ft.isFunction() || ft.params().empty() || ft.params()[0]->pointee()->unqualified() != et.unqualified())
        outside("an initializer_list element's constructor of another class");
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, at0))));
    const bool bracedPart = syn(part).kind == syntax::Kind::Other && text(part) == "{}";
    if (e.braced != bracedPart) broken("an initializer_list element the record does not place");
    if (e.list) {
        if (ft.params().size() != 2) outside("an initializer_list element's constructor of another arity");
        std::vector<sema::TypedId> inner;
        for (std::uint32_t i = 0; i < count(part); i++) inner.push_back(child(part, i));
        sema::ListBuilt lb;
        if (listBuilt_) listBuilt_(tree_.node(part).syntax, lb);
        ops.push_back(initializerListOf(inner, *ft.params()[1], lb));
    } else {
        std::vector<sema::TypedId> args;
        if (bracedPart) for (std::uint32_t i = 0; i < count(part); i++) args.push_back(child(part, i));
        else args.push_back(part);
        for (std::uint32_t i = 0; defaults.valid() && i < count(defaults); i++) args.push_back(child(defaults, i));
        if (ft.params().size() != args.size() + 1) outside("an initializer_list element's constructor of another arity");
        argumentList(ft, 1, false, args, false, ops);
    }
    directCall(e.symbol, e.signature, ops);
}

// `T x = f();` where the parser built f's result straight into x ([class.copy]/31): a call of f or an operator.
bool Lowering::elidedLocal(sema::TypedId var) const {
    const sema::TypedNode &v = tree_.node(var);
    if (v.initForm != 1 || v.count != 1 || !elidedInto_) return false;
    sema::TypedId c = child(var, 0);
    while (syn(c).kind == syntax::Kind::Comma && count(c) == 2) c = child(c, 1);      // [expr.comma]/1: its right operand
    if (syn(c).kind != syntax::Kind::Call && !operatorCalls(c)) return false;
    const sema::Resolution &r = tree_.resolution(c);
    if (!(r.what == sema::Resolution::Call && r.type.valid() && T(r.type).isFunction() && T(r.type).returns()->unqualified() == v.type->unqualified()))
        return false;
    // A class with a copy of its own is never copied as bytes: where no constructor built the local from the call's result
    // (the var's record would be that Call), the parser built the result in place - a virtual call's slot it does not record.
    // It builds a constructed class with a destructor in place too, and a call chosen under a binding leaves no slot to say so.
    const Type &cls = *v.type->unqualified();
    const bool destroyed = cls.hasDestructor() && constructed_ && constructed_(cls.id());
    return elidedInto_(v.syntax, tree_.node(c).syntax) ||
           ((cls.nonTrivialCopy() || destroyed) && tree_.resolution(var).what != sema::Resolution::Call);
}

// That call, its result coming back into the local's alloca - the local's guard, not its full expression, destroys it;
// the arguments' temporaries are destroyed at the full expression's end, before the local is alive.
void Lowering::elidedCall(sema::TypedId c, ValueId slot) {
    openFull();
    while (syn(c).kind == syntax::Kind::Comma && count(c) == 2) { expr(child(c, 0)); c = child(c, 1); }
    intoCall_ = c;
    intoAlloca_ = static_cast<int>(F().inst(F().values[slot.v].def).k);
    const Val r = operatorCalls(c) ? operatorCall(c) : call(c);
    intoCall_ = sema::TypedId();
    intoAlloca_ = -1;
    if (!r.v.valid() || F().calls.empty() || F().calls.back().resultAlloca != static_cast<int>(F().inst(F().values[slot.v].def).k))
        outside("an elided call that did not come back into its local");
    closeFull();
}

// A new-expression's storage, freed by its pad should the constructor throw: alive only while this `new` runs, so it never
// needs the flag an operand that may not run gives a temporary.
void Lowering::storageGuard(ValueId p, const Type &made, const std::string &release) {
    const std::size_t skipped = skippable_;
    skippable_ = 0;
    guard(p, made, release);
    skippable_ = skipped;
}

// Whether a temporary built in an operand that may not run can carry a built flag - one predicate for guard and its
// refusal. On Microsoft the cleanup funclet tests it in blocks tagged with its pad (msCountedDestroy's way).
bool Lowering::canFlag() const {
    return skippable_ != 0 && fullFrom() != kNoFull;
}

// An object alive from here: destroyed by `dtor` at its scope's end, and by a cleanup where a call in its region unwinds.
void Lowering::guard(ValueId slot, const Type &c, const std::string &dtor) {
    Live l;
    l.slot = slot;
    l.cls = c.id();
    l.dtor = dtor;
    // One built in an operand that may not be evaluated carries a flag: zeroed where its full expression began, set here.
    if (canFlag()) {
        const TypeId boolT = tid(*types_.get(Kind::Bool));
        l.built = entryAlloca(boolT, "$built");
        store(l.built, iconst(boolT, 0));
        moveStore(full_.back().block, full_.back().at);
        store(l.built, iconst(boolT, 1));
    }
    Pad p;
    p.cleanup = true;
    p.own = 0;
    if (!pads_.empty()) { p.types = pads_.back().types; p.indices = pads_.back().indices; }
    l.pad = pads_.size();
    pads_.push_back(p);
    live_.push_back(l);
}

// An array a guard builds: by its class's loop, from its braced list, or of scalars placed leaf by leaf.
void Lowering::builtAtRunTime(const Type &t, const sema::StaticGuard &g, const std::string &what) {
    const Type &e = *t.innermostElement()->unqualified();
    if (t.isArray() && !g.array && !g.laid && !g.elements.recorded() && !scalar(e) && !bytesClass(e))
        outside(what + " array built at run time");
}

// [stmt.dcl]/4: a static local built the first time control passes, under the guard guardOnce named - a byte read, then
// __cxa_guard_acquire and _release on Itanium; _Init_thread_header and _footer with the guard at -1 on Microsoft. A throw
// out of the construction aborts the guard, as the parser's cleanup does, so the next pass tries again.
void Lowering::guardedStatic(sema::TypedId var, const std::string &symbol) {
    const sema::TypedNode &v = tree_.node(var);
    sema::StaticGuard g;
    if (!staticGuard_ || !staticGuard_(symbol, g)) broken("a static local built at run time with no guard recorded");
    builtAtRunTime(*v.type, g, "a static");
    const bool ms = target_.microsoftNames();
    if (ms && handlerDepth_ != 0) outside("a static local built at run time inside a handler on the Microsoft ABI");
    staticLocals_[v.syntax.v] = std::make_pair(symbol, tid(*v.type));
    const TypeId gt = tid(*types_.get(ms ? Kind::Int : Kind::LongLong)), gp = tid(*types_.pointerTo(&T(gt)));
    const TypeId intT = tid(*types_.get(Kind::Int)), boolT = tid(*types_.get(Kind::Bool)), voidT = tid(*types_.voidType());
    const BlockId build = newBlock(), done = newBlock();
    std::vector<ValueId> ops;
    if (!ms) {
        const TypeId byte = tid(*types_.get(Kind::UChar));
        ops.push_back(promote(Val(load(addrOf(g.guard, tid(*types_.pointerTo(&T(byte)))), byte), byte)).v);
        ops.push_back(iconst(intT, 0));
        const BlockId acquire = newBlock();
        const InstId fresh = add(Op::ICmp, boolT, ops);
        at(fresh).cc = Cmp::Eq;
        condbr(result(fresh), acquire, done);
        place(acquire);
        condbr(truth(runtimeCall("__cxa_guard_acquire", intT, std::vector<ValueId>(1, addrOf(g.guard, gp)))).v, build, done);
    } else {
        runtimeCall("_Init_thread_header", voidT, std::vector<ValueId>(1, addrOf(g.guard, gp)));
        ops.push_back(load(addrOf(g.guard, gp), gt));
        ops.push_back(iconst(gt, -1));
        const InstId unbuilt = add(Op::ICmp, boolT, ops);
        at(unbuilt).cc = Cmp::Eq;
        condbr(result(unbuilt), build, done);
    }
    place(build);
    // The abort's region: a cleanup pad of its own, under every pad the construction makes.
    Pad p;
    p.cleanup = true;
    p.own = 0;
    if (!pads_.empty()) { p.types = pads_.back().types; p.indices = pads_.back().indices; }
    const std::size_t mark = pads_.size(), liveMark = live_.size();
    if (g.aborts) pads_.push_back(p);
    staticConstruction(var, symbol, g);
    if (live_.size() != liveMark || pads_.size() != mark + (g.aborts ? 1 : 0)) outside("a static local whose construction left a scope open");
    if (g.aborts) {
        p = pads_.back();
        pads_.pop_back();
    }
    if (g.aborts && p.block.valid()) {
        const BlockId back = cur_;
        place(p.block);
        const InstId cl = add(Op::CleanupPad, TypeId(), std::vector<ValueId>());
        at(cl).syms = p.types;
        for (std::size_t k = 0; k < p.indices.size(); k++) at(cl).cases.push_back(p.indices[k]);
        at(cl).bits = (p.types.empty() ? 0u : 1u) | (!pads_.empty() ? 2u : 0u);
        runtimeCall(ms ? "_Init_thread_abort" : "__cxa_guard_abort", voidT, std::vector<ValueId>(1, addrOf(g.guard, gp)));
        if (ms) {
            msCleanupRet(p);
        } else {
            resumeFrom(p, pads_.size());
        }
        place(back);
    }
    runtimeCall(ms ? "_Init_thread_footer" : "__cxa_guard_release", voidT, std::vector<ValueId>(1, addrOf(g.guard, gp)));
    br(done);
    place(done);
}

// guardOnceThread's guard: a thread_local byte read without a lock and set after the construction, so one that throws is tried again.
void Lowering::threadStatic(sema::TypedId var, const std::string &symbol) {
    const sema::TypedNode &v = tree_.node(var);
    sema::StaticGuard g;
    if (!staticGuard_ || !staticGuard_(symbol, g) || !threadLocalGlobal(g.guard)) broken("a thread_local built at run time with no guard recorded");
    builtAtRunTime(*v.type, g, "a thread_local");
    staticLocals_[v.syntax.v] = std::make_pair(symbol, tid(*v.type));
    const TypeId byte = tid(*types_.get(Kind::UChar)), bp = tid(*types_.pointerTo(&T(byte)));
    const BlockId build = newBlock(), done = newBlock();
    std::vector<ValueId> ops(1, promote(Val(load(staticAddr(g.guard, bp), byte), byte)).v);
    ops.push_back(iconst(tid(*types_.get(Kind::Int)), 0));
    const InstId fresh = add(Op::ICmp, tid(*types_.get(Kind::Bool)), ops);
    at(fresh).cc = Cmp::Eq;
    condbr(result(fresh), build, done);
    place(build);
    const std::size_t mark = pads_.size(), liveMark = live_.size();
    staticConstruction(var, symbol, g);
    if (live_.size() != liveMark || pads_.size() != mark) outside("a thread_local whose construction left a scope open");
    store(staticAddr(g.guard, bp), iconst(byte, 1));
    br(done);
    place(done);
}

// What guardOnce guards: emitInit's store of a scalar or a plain class's bytes; or the constructor the parser chose, its
// temporaries destroyed after it, then the destructor registered - __cxa_atexit with D1 on Itanium, atexit(helper) on Microsoft.
void Lowering::staticConstruction(sema::TypedId var, const std::string &symbol, const sema::StaticGuard &g) {
    const sema::TypedNode &v = tree_.node(var);
    const Type &c = *v.type->unqualified();
    // [basic.start.term]: one laid down as data has its destructor to register and nothing to build.
    if (g.laid && c.isArray()) { registeredArray(staticAddr(symbol, tid(*types_.pointerTo(c.innermostElement()->unqualified()))), symbol, g); return; }
    if (g.laid) { registeredObject(staticAddr(symbol, tid(*types_.pointerTo(&c))), symbol, c, g); return; }
    // An aggregate whose members' classes have constructors: each member as emitRecordedInit recorded building it.
    if (g.elements.members) {
        if (!recordedAggregate(var, staticAddr(symbol, tid(*types_.pointerTo(&c))), c, g.elements)) outside("a static aggregate built otherwise");
        return;
    }
    openFull();
    // bindStaticReference's binding: the global holds the address of the lvalue, as a local reference's alloca would.
    if (c.isReference()) {
        if (v.count != 1) outside("a static reference of " + std::to_string(v.count) + " parts");
        if (!g.temporary.empty()) { staticTemporary(child(var, 0), symbol, c, g); return; }
        // [dcl.init.ref]/5: a reference to a function holds the function's address, as boundLocal's does.
        Val b = c.referent()->isFunction() ? decay(expr(child(var, 0))) : lvalue(child(var, 0));
        if (c.referent()->isFunction()) {
            if (!T(b.type).isPointer() || T(b.type).pointee()->unqualified() != c.referent()->unqualified()) outside("a static reference to a function bound to what is not that function");
            b.type = tid(*c.referent());
        }
        if (T(b.type).isStructOrUnion() && c.referent()->isStructOrUnion() && T(b.type).unqualified() != c.referent()->unqualified())
            b = baseOfObject(b, c);
        if (T(b.type).unqualified() != c.referent()->unqualified()) outside("a static reference bound to another type");
        if (T(b.type).isConst() && !c.referent()->isConst()) outside("a static reference that can write bound to a const");
        const TypeId slotType = tid(*types_.pointerTo(c.referent()));
        const ValueId slot = staticAddr(symbol, tid(*types_.pointerTo(&T(slotType))));   // before the bitcast, whatever the host's compiler
        store(slot, result(add(Op::Bitcast, slotType, std::vector<ValueId>(1, b.v))));
        closeFull();
        return;
    }
    if (c.isArray()) { staticArray(var, symbol, c, g); return; }
    const ValueId obj = staticAddr(symbol, tid(*types_.pointerTo(&c)));
    if (g.built && !g.copied) {
        if (g.list && !g.listOf.valid()) outside("a static local built from a braced list of no initializer_list");
        if (g.ctor.empty() || !g.ctorSig.valid()) broken("a static local built by no constructor the parser recorded");
        const Type &ft = T(g.ctorSig);
        if (g.defaulted && v.count + 1 != ft.params().size()) outside("a static local built with default arguments");
        if (ft.params().empty() || ft.params()[0]->pointee()->unqualified() != &c) outside("a static local's constructor of another class");
        if (g.zeroed) {
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, obj));
            at(z).k = c.size(target_);
        }
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, obj))));
        if (g.list) {
            // [dcl.init.list]/3: the braces' elements, the `var` node's parts, made into the constructor's initializer_list.
            if (ft.params().size() != 2 || ft.params()[1] != &T(g.listOf)) outside("a static local's initializer_list of another parameter");
            std::vector<sema::TypedId> elems;
            for (std::uint32_t i = 0; i < v.count; i++) elems.push_back(child(var, i));
            ops.push_back(initializerListOf(elems, T(g.listOf), g.elements));
        } else if (v.count != 0) {
            arguments(var, 0, ft, 1, false, ops);
        } else if (ft.params().size() != 1) {
            outside("a static local's default constructor of parameters");
        }
        directCall(g.ctor, msFlagged(g.ctor, g.ctorSig, ops, 1), ops);     // a complete object: cl's most-derived flag set
    } else if ((plainClass(c) && !(v.count == 1 && objectNode(child(var, 0)))) || (v.initForm == 2 && bytesClass(c) && c.hasDestructor())) {
        std::vector<sema::TypedId> parts;     // [stmt.dcl]/4: `static P p = { g(x), 1 };`, placed leaf by leaf
        for (std::uint32_t i = 0; i < v.count; i++) parts.push_back(child(var, i));
        aggregateInit(obj, c, parts);
    } else if (c.isStructOrUnion() && v.count == 1 && zeroedTemporary(child(var, 0))) {
        zeroBlock(obj, c.size(target_));     // `T x = T();`, the temporary elided ([class.copy]/31)
    } else if (c.isStructOrUnion() && v.count == 1 && !c.nonTrivialCopy() && destroyedResult(child(var, 0)) &&
               T(tree_.resolution(child(var, 0)).type).returns()->unqualified() == &c) {
        // `T x = f();`: the result comes back into a slot of this frame that nothing destroys, and its bytes are the object's.
        const ValueId slot = entryAlloca(tid(c), "$tmp");
        elidedCall(child(var, 0), slot);
        copyObject(obj, slot, c);
    } else if (c.isStructOrUnion()) {
        if (v.count != 1) outside("a static class of " + std::to_string(v.count) + " parts");
        const Val o = classValue(child(var, 0), c);
        copyObject(obj, o.v, c);
    } else {
        if (!scalar(c) && !c.isNullPtr()) outside("a static local of type '" + c.describe() + "'");
        if (v.count != 1) outside("a static local of " + std::to_string(v.count) + " parts");
        store(obj, exprTo(child(var, 0), tid(c)).v);
    }
    closeFull();
    registeredObject(obj, symbol, c, g);
}

void Lowering::registeredObject(ValueId obj, const std::string &symbol, const Type &c, const sema::StaticGuard &g) {
    if (!c.isStructOrUnion() || !c.hasDestructor()) return;
    if (!g.registered) outside("a static local whose destructor the parser registered none for");
    destroyedAtExit(obj, c, g.helper, symbol);
}

// The exit's registration of a static object: __cxa_atexit with D1, the object and __dso_handle on Itanium; atexit(helper)
// on Microsoft, the helper the parser made destroying it.
void Lowering::destroyedAtExit(ValueId obj, const Type &c, const std::string &helper, const std::string &symbol) {
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType())), intT = tid(*types_.get(Kind::Int));
    std::vector<ValueId> args;
    if (target_.microsoftNames()) {
        if (helper.empty()) broken("a static local with no atexit helper recorded");
        args.push_back(addrOf(helper, types_.pointerTo(types_.functionType(types_.voidType()->id(), std::vector<TypeId>()))));
        runtimeCall(atexitFor(symbol), intT, args);
        return;
    }
    const std::string dtor = destructor_ ? destructor_(c.id()) : std::string();
    if (dtor.empty()) broken("a static local whose destructor the parser recorded none for");
    args.push_back(addrOf(dtor, types_.pointerTo(types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, types_.pointerTo(c.id()))))));
    args.push_back(result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, obj))));
    args.push_back(addrOf("__dso_handle", voidPtr));
    runtimeCall(atexitFor(symbol), intT, args);
}

// [class.temporary]/5: the parser's static object for a static reference's temporary - a class built by its constructor, a
// scalar stored - then the reference bound to it, and its destructor registered as a static object's is.
void Lowering::staticTemporary(sema::TypedId init, const std::string &symbol, const Type &ref, const sema::StaticGuard &g) {
    const Type &t = *ref.referent()->unqualified();
    const ValueId obj = staticAddr(g.temporary, tid(*types_.pointerTo(&t)));
    const sema::TypedNode &n = tree_.node(init);
    const bool same = n.type != nullptr && n.type->unqualified() == &t;
    const bool built = same && (destroyedTemporary(init) || constructedTemporary(init));
    // A call's result with a destructor comes back only into an alloca (elidedCall): refused, not copied and destroyed twice.
    if (t.isStructOrUnion() && !built && (!same || t.hasDestructor() || t.nonTrivialCopy()))
        outside("a static reference's temporary built otherwise");
    if (!t.isStructOrUnion()) store(obj, exprTo(init, tid(t)).v);
    else if (built) constructHere(init, obj, t);
    else copyObject(obj, classValue(init, t).v, t);
    const TypeId slotType = tid(*types_.pointerTo(ref.referent()));
    store(staticAddr(symbol, tid(*types_.pointerTo(&T(slotType)))), result(add(Op::Bitcast, slotType, std::vector<ValueId>(1, obj))));
    closeFull();
    if (t.isStructOrUnion() && t.hasDestructor()) destroyedAtExit(obj, t, g.temporaryHelper, symbol);
}

// buildStaticArrayConstruction's array of a class: its elements built by the class's loop, or each from its braced list
// as a local's are, then the helper that destroys them last first registered - __cxa_atexit given the array on Itanium,
// atexit on Microsoft, where the helper names it.
void Lowering::staticArray(sema::TypedId var, const std::string &symbol, const Type &array, const sema::StaticGuard &g) {
    TypeId elem = tid(array);
    long long n = 1;
    for (; T(elem).isArray(); elem = tid(*T(elem).pointee())) n *= T(elem).length();
    const TypeId ep = tid(*types_.pointerTo(T(elem).unqualified())), sizeT = tid(*types_.get(target_.sizeType()));
    const ValueId first = staticAddr(symbol, ep);
    if (g.elements.recorded()) {
        closeFull();     // each element is a full expression of its own; nothing destroys one built, the guard aborting instead
        listArray(var, first, *T(elem).unqualified(), n, g.elements, std::string());
    } else if (g.vectorLoop.empty() && !g.array && (scalar(*T(elem).unqualified()) || bytesClass(*T(elem).unqualified()))) {
        // [stmt.dcl]/4: an array of scalars or plain classes whose list is not constant - its values after the written bounds, placed leaf by leaf.
        const sema::TypedNode &v = tree_.node(var);
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = v.bounds; i < v.count; i++) parts.push_back(child(var, i));
        aggregateInit(staticAddr(symbol, tid(*types_.pointerTo(&array))), array, parts);
        closeFull();
    } else {
        if (!g.vectorLoop.empty()) {
            std::vector<TypeId> params(1, ep);
            params.push_back(sizeT);
            std::vector<ValueId> ops(1, first);
            ops.push_back(iconst(sizeT, n));
            directCall(g.vectorLoop, types_.functionType(types_.voidType()->id(), params), ops);
        }
        closeFull();
    }
    registeredArray(first, symbol, g);
}

// The array's registration, by its helper: `first`, its first element's address.
void Lowering::registeredArray(ValueId first, const std::string &symbol, const sema::StaticGuard &g) {
    if (!g.registered) return;
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType())), intT = tid(*types_.get(Kind::Int));
    const bool ms = target_.microsoftNames();
    std::vector<ValueId> args(1, addrOf(g.helper, types_.pointerTo(types_.functionType(types_.voidType()->id(),
                                                                                      ms ? std::vector<TypeId>() : std::vector<TypeId>(1, voidPtr)))));
    if (!ms) {
        args.push_back(result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, first))));
        args.push_back(addrOf("__dso_handle", voidPtr));
    }
    runtimeCall(atexitFor(symbol), intT, args);
}

// A namespace-scope object's address: a thread_local's the thread's own, reached directly as __tls_init reaches it.
ValueId Lowering::staticAddr(const std::string &symbol, TypeId type) {
    sema::Resolution r;
    r.isThreadLocal = threadLocalGlobal(symbol);
    return objectAddr(symbol, type, r);
}

// What registers its destruction: [basic.stc.thread]'s per-thread call for a thread_local, the exit's otherwise.
std::string Lowering::atexitFor(const std::string &symbol) const {
    return threadLocalGlobal(symbol) ? target_.threadAtexit() : target_.microsoftNames() ? "atexit" : "__cxa_atexit";
}

// The destructor called on the object: a call on the normal path, as the walker's is; an invoke in a cleanup's terminate scope.
void Lowering::destroy(const Live &l, bool invoke) {
    std::vector<TypeId> params(1, types_.pointerTo(l.cls));
    std::vector<ValueId> ops(1, l.slot);
    // An array counted and guarded by its element's own destructor (arrayGuard): the elements built, the last built first.
    const bool each = l.count.valid() && destructor_ && destructor_(l.cls) == l.dtor;
    const TypeId intT = types_.intType()->id();
    const BlockId cond = each ? newBlock() : BlockId(), body = each ? newBlock() : BlockId(), done = each ? newBlock() : BlockId();
    if (each) {
        br(cond);
        place(cond);
        const ValueId now = load(l.count, intT);
        std::vector<ValueId> cmp(1, now);
        cmp.push_back(iconst(intT, 0));
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
        at(c).cc = Cmp::Sgt;
        condbr(result(c), body, done);
        place(body);
        const ValueId index = op2(Op::Sub, intT, now, iconst(intT, 1));
        store(l.count, index);
        ops[0] = elementAt(l.slot, index, T(l.cls));
    }
    if (l.vtt.valid()) { params.push_back(F().value(l.vtt).type); ops.push_back(l.vtt); }     // a base's D2, handed its sub-VTT
    if (l.count.valid() && !each) {     // the elements built so far, as the loop's size_t
        params.push_back(tid(*types_.get(target_.sizeType())));
        ops.push_back(convert(Val(load(l.count, types_.intType()->id()), types_.intType()->id()), params.back()).v);
    }
    CallInfo info;
    info.symbol = l.dtor;
    info.signature = types_.functionType(types_.voidType()->id(), params);
    info.namedArgs = static_cast<int>(params.size());
    Function &f = F();
    const std::uint32_t callIndex = static_cast<std::uint32_t>(f.calls.size());
    f.calls.push_back(info);
    at(invoke ? callOrInvoke(TypeId(), ops) : add(Op::Call, TypeId(), ops)).call = callIndex;
    if (!each) return;
    br(cond);
    place(done);
}

// The destructor of one built in an operand that may not have run, only where its flag says it was.
void Lowering::destroyWhen(const Live &l, bool invoke) {
    if (!l.built.valid()) { destroy(l, invoke); return; }
    const BlockId yes = newBlock(), done = newBlock();
    condbr(load(l.built, tid(*types_.get(Kind::Bool))), yes, done);
    place(yes);
    destroy(l, invoke);
    br(done);
    place(done);
}

// A jump out of the scopes above `mark`: their objects destroyed, last built first; they stay alive on the path not taken.
void Lowering::destroyLive(std::size_t mark) {
    for (std::size_t k = live_.size(); k-- > mark; )
        if (live_[k].slot.v != elidedSlot_.v) destroyWhen(live_[k]);     // the named return value a `return` hands back
}

// A scope's end: each object it built destroyed on the way out, last built first, and its cleanup - made where a call in
// its region could unwind - destroying it and handing on to the enclosing pad, or out of the frame. `keep`: a
// constructor's own parts, which its normal way out leaves built and only its cleanups destroy ([except.ctor]/3).
void Lowering::closeScope(std::size_t mark, bool keep) {
    while (live_.size() > mark) {
        const Live l = live_.back();
        live_.pop_back();
        if (l.pad == kNoFull) { if (!terminated() && !keep) destroyWhen(l); continue; }
        if (l.pad + 1 != pads_.size()) outside("a scope's cleanup that is not the innermost pad");
        const Pad p = pads_.back();
        pads_.pop_back();
        if (!terminated() && !keep) destroyWhen(l);
        if (!p.block.valid()) continue;
        const BlockId back = cur_;
        place(p.block);
        const InstId cl = add(Op::CleanupPad, TypeId(), std::vector<ValueId>());
        at(cl).syms = p.types;
        for (std::size_t k = 0; k < p.indices.size(); k++) at(cl).cases.push_back(p.indices[k]);
        at(cl).bits = (p.types.empty() ? 0u : 1u) | (!pads_.empty() ? 2u : 0u);
        // Microsoft (M3-IR 3.6): the funclet destroys and returns to the runtime, which ends the program itself should the
        // destructor throw, as the walker's cleanup does; the cleanupret names the pad whose state this one chains to.
        if (target_.microsoftNames()) {
            const BlockId was = funclet_;
            if (l.count.valid()) funclet_ = p.block;     // destroy()'s loop over an array's elements is this funclet's
            if (l.when.valid() || l.built.valid()) msCountedDestroy(l, p.block); else destroyWhen(l);
            funclet_ = was;
            msCleanupRet(p);
            place(back);
            continue;
        }
        // [except.terminate]: a destructor that throws while the stack unwinds ends the program - a catch-all row's pad.
        Pad t;
        t.cleanup = false;
        t.own = 1;
        t.types.push_back(std::string());
        t.indices.push_back(typeIndexFor(std::string()));
        pads_.push_back(t);
        destroyWhen(l, true);
        t = pads_.back();
        pads_.pop_back();
        resumeFrom(p, pads_.size());
        if (t.block.valid()) {
            place(t.block);
            const InstId tp = add(Op::CatchPad, TypeId(), std::vector<ValueId>());
            at(tp).syms = t.types;
            at(tp).cases.push_back(t.indices[0]);
            at(tp).k = 1;
            runtimeCall("__cxa_begin_catch", tid(*types_.pointerTo(types_.voidType())), std::vector<ValueId>(1, t.ptr));
            runtimeCall("_ZSt9terminatev", tid(*types_.voidType()), std::vector<ValueId>());
            add(Op::Unreachable, TypeId(), std::vector<ValueId>());
        }
        place(back);
    }
}

// An empty class ([class]/4: no member, no vptr, every base empty) has no value to copy: its one byte is padding.
void Lowering::copyObject(ValueId to, ValueId from, const Type &t) {
    const Type &k = *t.unqualified();
    bool empty = k.isStructOrUnion() && k.isComplete() && k.kind() != Kind::Union && k.members().empty() && !k.hasVptr();
    for (std::size_t i = 0; empty && i < k.bases().size(); i++) empty = k.bases()[i].type->unqualified()->members().empty();
    if (empty) return;
    std::vector<ValueId> ops;
    ops.push_back(to);
    ops.push_back(from);
    const InstId c = add(Op::Memcpy, TypeId(), ops);
    at(c).k = t.size(target_);
}

// A plain class's temporary as the parser recorded it, `P()` or `P(o)`: a call of the class's name that no constructor
// built; or `P{...}`, a call `{}` the parser records only where no value is a list, of values listFits takes.
bool Lowering::plainTemporary(sema::TypedId id) const {
    const bool list = text(id) == "{}";
    if (syn(id).kind != syntax::Kind::Call || count(id) == 0 || (count(id) > 2 && !list)) return false;
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId t = TypeTable::id(tree_.node(id).type);
    return r.what == sema::Resolution::Temporary && r.symbol.empty() && t.valid() && plainClass(T(t)) &&
           tree_.resolution(child(id, 0)).what == sema::Resolution::TypeName && (!list || listFits(T(t), count(id) - 1));
}

// A made body's `T()` of a plain class (R5-b, Templates::valueInitClass): a cast of no operand, no constructor recorded - zeroed.
bool Lowering::zeroedCast(sema::TypedId id) const {
    const TypeId t = TypeTable::id(tree_.node(id).type);
    return syn(id).kind == syntax::Kind::Cast && count(id) == 0 && tree_.resolution(id).what == sema::Resolution::None && t.valid() &&
           plainClass(T(t));
}

// A made body's `C(c)` of c's own class copied by its bytes (Templates::classCastTemporary): a cast of one operand, a
// temporary record no constructor built.
bool Lowering::copiedCast(sema::TypedId id) const {
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId t = TypeTable::id(tree_.node(id).type);
    if (syn(id).kind != syntax::Kind::Cast || count(id) != 1 || r.what != sema::Resolution::Temporary || !r.symbol.empty() || !t.valid()) return false;
    const TypeId from = TypeTable::id(tree_.node(child(id, 0)).type);
    if (!from.valid()) return false;
    const Type &object = T(from).isReference() ? *T(from).referent() : T(from);
    return T(t).isStructOrUnion() && T(t).isComplete() && !T(t).unqualified()->nonTrivialCopy() &&
           object.unqualified() == T(t).unqualified() && classObjectNode(child(id, 0));
}

// A class with constructors the lowering can build on storage it has: buildableLayout's, with no destructor to run
// at a temporary's end and no virtual base - the constructor the parser chose called on the address, nothing else; a
// member array of a class is that constructor's to build, as any member is.
bool Lowering::constructedClass(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete()) return false;
    const Type &c = *t.unqualified();
    return constructed_ && constructed_(c.id()) && !c.hasDestructor() && !c.hasVirtualBase() && buildableLayout(c, false, true);
}

// [expr.new] of a class a constructor builds: the one the parser chose called on the storage, which the class's layout - a
// vptr, a virtual base, a destructor the `new` never runs - does not enter into; cl's most-derived flag is construct's.
bool Lowering::newBuilt(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete()) return false;
    const Type &c = *t.unqualified();
    return constructed_ && constructed_(c.id()) && c.kind() != Kind::Union;
}

// constructedClass's layout with a destructor besides, which the end of the temporary's full expression runs.
bool Lowering::destroyedClass(const Type &t) const {
    if (!t.isStructOrUnion() || !t.isComplete()) return false;
    const Type &c = *t.unqualified();
    return constructed_ && constructed_(c.id()) && c.hasDestructor() && !c.hasVirtualBase() && c.kind() != Kind::Union &&
           buildableLayout(c, false, true);
}

// [dcl.init]/8: `T()` of a class with a destructor and no constructor at all - zeroed, no constructor to call, and
// destroyed at its full expression's end as any temporary with a destructor is.
bool Lowering::zeroedTemporary(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Call || count(id) != 1 || tree_.resolution(child(id, 0)).what != sema::Resolution::TypeName) return false;
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId t = TypeTable::id(tree_.node(id).type);
    if (r.what != sema::Resolution::Temporary || !r.symbol.empty() || !t.valid() || !T(t).isStructOrUnion() || !T(t).isComplete()) return false;
    const Type &c = *T(t).unqualified();
    return constructed_ && !constructed_(c.id()) && c.hasDestructor() && !c.polymorphic() && !c.hasVirtualBase() &&
           c.kind() != Kind::Union && buildableLayout(c);
}

// A class temporary a constructor built, `*(ctor(&$tmp, ...), &$tmp)`: `T(...)`, a call whose head names the type, its
// arguments from child 1; or `(T)v` and `static_cast<T>(v)` through T's converting constructor, a cast of one operand,
// a made body's `T()` a cast of none (R5-b) and its `T(a, b)` one of each.
bool Lowering::temporaryShape(sema::TypedId id, std::uint32_t &from) const {
    const bool cast = syn(id).kind == syntax::Kind::Cast;
    if (tree_.resolution(id).what != sema::Resolution::Temporary || !temporaryBuilt_) return false;
    // `static_cast<T &&>(T(v))` names the temporary its operand built, not one of its own (M3b.2).
    if (cast ? count(id) == 1 && referenceCast(id) : syn(id).kind != syntax::Kind::Call || count(id) == 0 ||
                                tree_.resolution(child(id, 0)).what != sema::Resolution::TypeName)
        return false;
    from = cast ? 0 : 1;
    return true;
}

// Such a temporary of a class the lowering builds, the constructor the parser chose recorded for the node.
bool Lowering::builtTemporary(sema::TypedId id, bool destroyed) const {
    std::uint32_t from = 0;
    const TypeId t = TypeTable::id(tree_.node(id).type);
    if (!temporaryShape(id, from) || !t.valid() || !(destroyed ? destroyedClass(T(t)) : constructedClass(T(t)))) return false;
    std::string symbol;
    TypeId sig;
    bool zero;
    if (!temporaryBuilt_(tree_.node(id).syntax, symbol, sig, zero)) return false;
    // `T{a, b}` reaches its constructor as `T(a, b)` does where each value is one argument: none a list, none a class's.
    if (text(id) == "{}") {
        if (listTemporaryNode(id)) return false;
        for (std::uint32_t i = 1; i < count(id) && i < T(sig).params().size(); i++)
            if (!scalar(*T(sig).params()[i]) && syn(child(id, i)).kind == syntax::Kind::Other && text(child(id, i)) == "{}") return false;
    }
    return true;
}

// The recorded constructor called on `at`: zeroed first where `T()` of an implicit one is ([dcl.init]/8), then the
// arguments from child `from` of `args` on against the constructor's type, then `defaults`' parts where the parser completed it.
void Lowering::construct(ValueId where, const std::string &symbol, TypeId sig, const Type &cls, bool zeroFirst, sema::TypedId args,
                         std::uint32_t from, sema::TypedId defaults) {
    const Type &ft = T(sig);
    if (!ft.isFunction() || ft.params().empty() || ft.params()[0]->pointee()->unqualified() != cls.unqualified())
        outside("a constructor of another class");
    std::vector<sema::TypedId> parts;
    for (std::uint32_t i = from; i < count(args); i++) parts.push_back(child(args, i));
    // A temporary's defaults, which the parser recorded by its node where it completed the constructor's arguments.
    if (!defaults.valid() && memberDefault_ && ft.params().size() > parts.size() + 1)
        defaults = memberDefault_(key_, "^$tmp:" + std::to_string(tree_.node(args).syntax.v));
    for (std::uint32_t i = 0; defaults.valid() && i < count(defaults); i++) parts.push_back(child(defaults, i));   // [dcl.fct.default]/9
    if (ft.params().size() != parts.size() + 1) outside("a constructor called with arguments its parameters do not match");
    if (zeroFirst) {
        const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, where));
        at(z).k = cls.size(target_);
    }
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, where))));
    argumentList(ft, 1, false, parts, false, ops);
    directCall(symbol, msFlagged(symbol, sig, ops, 1), ops);     // a complete object: cl's most-derived flag set
}

// [class.temporary]/5: a temporary bound to a reference lives as long as the reference - built under the declarator's
// full expression, which destroys its arguments' temporaries, then alive to the scope's end as a local is.
Lowering::Val Lowering::extendedTemporary(sema::TypedId id) {
    const Type &t = *tree_.node(id).type->unqualified();
    const std::string dtor = destructor_ ? destructor_(t.id()) : std::string();
    if (dtor.empty()) broken("a class temporary whose destructor the parser recorded none for");
    const ValueId slot = entryAlloca(tid(t), "$tmp");
    openFull();
    constructHere(id, slot, t);
    closeFull();
    guard(slot, t, dtor);
    return Val(slot, tid(t));
}

// A temporary's constructor, the one the parser recorded for the node, run on `at`: the temporary's slot, or the object
// it initialises where nothing is left to copy ([dcl.init]/17).
void Lowering::constructHere(sema::TypedId id, ValueId at, const Type &t) {
    std::string symbol;
    TypeId sig;
    bool zero = false;
    std::uint32_t from = 1;
    temporaryShape(id, from);
    temporaryBuilt_(tree_.node(id).syntax, symbol, sig, zero);
    construct(at, symbol, sig, t, zero, id, from);
}

// `T x = T(...)` or `(T)v` of a class whose layout is its constructors' business, as a held local's is, its copy its
// bytes and nothing to destroy: the temporary's constructor, the parser's record, run on the local's slot.
bool Lowering::heldTemporaryInto(sema::TypedId id, ValueId slot, const Type &c) {
    std::uint32_t from = 0;
    std::string symbol;
    TypeId sig;
    bool zero = false;
    const sema::TypedNode &n = tree_.node(id);
    if (!temporaryShape(id, from) || n.type == nullptr || n.type->unqualified() != c.unqualified() || c.hasDestructor() ||
        c.nonTrivialCopy() || !temporaryBuilt_(n.syntax, symbol, sig, zero))
        return false;
    openFull();
    construct(slot, symbol, sig, c, zero, id, from);
    closeFull();
    return true;
}

// The same for a call's result with a destructor, `const T &r = f();`: built in its slot as an elided call builds a local.
Lowering::Val Lowering::extendedResult(sema::TypedId id) {
    const Type &t = *T(tree_.resolution(id).type).returns()->unqualified();
    const std::string dtor = destructor_ ? destructor_(t.id()) : std::string();
    if (dtor.empty()) broken("a call's result whose destructor the parser recorded none for");
    const ValueId slot = entryAlloca(tid(t), "$tmp");
    elidedCall(id, slot);
    guard(slot, t, dtor);
    return Val(slot, tid(t));
}

// And for a class conditional, `const T &r = c ? T() : t;` ([expr.cond]/6): each arm's object under its flag, its full
// expression left open into the scope, as a range-based for's range is; what else it builds ends with it.
Lowering::Val Lowering::extendedConditional(sema::TypedId id) {
    std::vector<ValueId> arms;
    std::vector<ValueId> *const was = armSlots_;
    armSlots_ = &arms;
    openFull();
    const Val o = conditionalObject(id);
    armSlots_ = was;
    keepFull(arms, false);
    return o;
}

// `W().l`, `W().a.b`: the class temporary with a destructor that a chain of `.` members reaches, else none.
sema::TypedId Lowering::temporaryUnderMembers(sema::TypedId id) const {
    sema::TypedId in = id;
    bool member = false;
    for (;;) {
        while (syn(in).kind == syntax::Kind::Paren && count(in) == 1) in = child(in, 0);
        if (syn(in).kind != syntax::Kind::Member || count(in) != 1 || text(in).compare(0, 2, "->") == 0 ||
            tree_.resolution(in).what == sema::Resolution::StaticMember) break;
        in = child(in, 0);
        member = true;
    }
    return member && (destroyedTemporary(in) || destroyedResult(in)) ? in : sema::TypedId();
}

// [class.temporary]/5: a reference to a member of a temporary keeps the whole temporary, built and alive to the scope's end.
Lowering::Val Lowering::extendedMember(sema::TypedId id) {
    extendObject_ = true;
    const Val v = lvalue(id);
    extendObject_ = false;
    return v;
}

// The innermost full expression left open into its scope: what it built besides `kept`'s objects is destroyed at its end,
// as [class.temporary]/5 has it, and flagged gone for the scope's end and its cleanups; `kept`'s live to the scope's end.
void Lowering::keepFull(const std::vector<ValueId> &kept, bool needed) {
    Full &f = full_.back();
    auto own = [&](std::size_t k) {
        for (std::size_t j = 0; j < kept.size(); j++)
            if (kept[j].v == live_[k].slot.v) return true;
        return false;
    };
    bool refused = needed && kept.empty();
    for (std::size_t k = f.from == kNoFull ? live_.size() : f.from; k < live_.size(); k++)
        refused = refused || (!own(k) && (live_[k].when.valid() || live_[k].count.valid()));
    if (refused) outside("a full expression kept to its scope that builds more than its object");
    for (std::size_t k = live_.size(); f.from != kNoFull && k-- > f.from; ) {
        if (own(k)) continue;
        const TypeId boolT = tid(*types_.get(Kind::Bool));
        if (!live_[k].built.valid()) {      // built wherever the full expression runs: set where it begins
            live_[k].built = entryAlloca(boolT, "$built");
            store(live_[k].built, iconst(boolT, 1));
            moveStore(f.block, f.at);
        }
        if (terminated()) continue;
        destroyWhen(live_[k]);
        store(live_[k].built, iconst(boolT, 0));
    }
    full_.pop_back();
}

// [expr.type.conv] into a slot of this frame: `P()` zeroed ([dcl.init]/8), `P(o)` o's bytes, a class with constructors built
// by the one the parser chose - with a destructor, alive to its full expression's end ([class.temporary]/3), which
// destroys it, as its cleanup does. The slot's address is the temporary's value.
Lowering::Val Lowering::temporary(sema::TypedId id) {
    const Type &t = *tree_.node(id).type->unqualified();
    const ValueId slot = entryAlloca(tid(t), "$tmp");
    sema::Resolution conv;
    // `T(o)` made by o's conversion function ([class.conv.fct]): its result built in the temporary, destroyed as one.
    if (convertedTemporary(id, conv)) {
        const Val o = classObject(child(id, 1));
        intoNow_ = static_cast<int>(F().inst(F().values[slot.v].def).k);
        convertedObject(o, conv, true);
        if (t.hasDestructor()) guard(slot, t, temporaryDestructor(t));
        return Val(slot, tid(t));
    }
    const bool destroyed = destroyedTemporary(id);
    if (destroyed || constructedTemporary(id)) {
        const std::string dtor = destroyed ? temporaryDestructor(t) : std::string();
        constructHere(id, slot, t);
        if (destroyed) guard(slot, t, dtor);
        return Val(slot, tid(t));
    }
    if (listTemporaryNode(id)) {
        listTemporary(id, slot);
    } else if (recordedTemporaryNode(id)) {
        // `A{...}` of an aggregate whose members' classes have constructors: built as the parser recorded, alive to the
        // full expression's end where it has a destructor ([class.temporary]/3).
        const std::string dtor = t.hasDestructor() ? temporaryDestructor(t) : std::string();
        sema::ListBuilt lb;
        listBuilt_(tree_.node(id).syntax, lb);
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = 1; i < count(id); i++) parts.push_back(child(id, i));
        aggregateBuilt(slot, t, parts, lb);
        if (!dtor.empty()) guard(slot, t, dtor);
    } else if (text(id) == "{}") {
        if (!plainTemporary(id)) outside("a class temporary from a braced list");
        listInit(slot, t, id, 1);      // `P{a, b}`, an aggregate's list ([dcl.init.list]/3)
    } else if (copiedCast(id)) {
        copyObject(slot, classObject(child(id, 0)).v, t);
    } else if (count(id) == 1 || zeroedCast(id)) {
        const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
        at(z).k = t.size(target_);
        if (zeroedTemporary(id)) guard(slot, t, temporaryDestructor(t));
    } else {
        if (!classObjectNode(child(id, 1))) outside("a class temporary from what is not an object");
        Val o = classObject(child(id, 1));
        // [class.copy]/12 with [conv.ptr]/3: `B(d)` of a derived object copies its base subobject's bytes.
        if (T(o.type).isStructOrUnion() && T(o.type).unqualified() != &t) o = baseSubobject(o, t, "a class temporary from another type");
        if (T(o.type).unqualified() != &t) outside("a class temporary from another type");
        copyObject(slot, o.v, t);
    }
    return Val(slot, tid(t));
}

// `A{...}` of an aggregate (Parser::aggregateTemporary) whose members the parser recorded building, by the braces.
bool Lowering::recordedTemporaryNode(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Call || text(id) != "{}" || count(id) == 0) return false;
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId t = TypeTable::id(tree_.node(id).type);
    sema::ListBuilt lb;
    return r.what == sema::Resolution::Temporary && r.symbol.empty() && t.valid() && T(t).isStructOrUnion() && T(t).isComplete() &&
           tree_.resolution(child(id, 0)).what == sema::Resolution::TypeName && listBuilt_ && listBuilt_(tree_.node(id).syntax, lb) && lb.members;
}

// `T{...}` whose constructor, the one the parser chose, takes the braces as an initializer_list ([dcl.init.list]/3):
// a call `{}` of a class the lowering builds, with or without a destructor.
bool Lowering::listTemporaryNode(sema::TypedId id) const {
    std::uint32_t from = 0;
    const TypeId t = TypeTable::id(tree_.node(id).type);
    if (text(id) != "{}" || !temporaryShape(id, from) || !t.valid() || !(constructedClass(T(t)) || destroyedClass(T(t)))) return false;
    std::string symbol;
    TypeId sig;
    bool zero = false;
    if (!temporaryBuilt_(tree_.node(id).syntax, symbol, sig, zero) || zero || T(sig).params().size() != 2) return false;
    const Type &p = T(sig).params()[1]->isReference() ? *T(sig).params()[1]->referent()->unqualified() : *T(sig).params()[1]->unqualified();
    return p.isStructOrUnion() && p.isSpecialization() && p.templateName() == "initializer_list";
}

// Such a temporary into `slot`: the list's backing array from the parser's record of the braces - the call's parts past
// the name - and the constructor called with it; with a destructor, alive to the full expression's end ([class.temporary]/3).
void Lowering::listTemporary(sema::TypedId id, ValueId slot) {
    const Type &t = *tree_.node(id).type->unqualified();
    std::string symbol;
    TypeId sig;
    bool zero = false;
    temporaryBuilt_(tree_.node(id).syntax, symbol, sig, zero);
    constructFromList(slot, symbol, sig, t, false, id, 1);
    if (t.hasDestructor()) guard(slot, t, temporaryDestructor(t));
}

// The recorded constructor called on `where` over the braces' values, `args`'s parts from `from`: one per parameter as
// construct calls it, or - the constructor's one parameter an initializer_list - all of them its backing array.
void Lowering::constructFromList(ValueId where, const std::string &symbol, TypeId sig, const Type &cls, bool zeroFirst,
                                 sema::TypedId args, std::uint32_t from) {
    const Type &ft = T(sig);
    const TypeId p = ft.isFunction() && ft.params().size() == 2 ? tid(*ft.params()[1]) : TypeId();
    const TypeId il = p.valid() ? tid(T(p).isReference() ? *T(p).referent()->unqualified() : *T(p).unqualified()) : TypeId();
    if (!il.valid() || !T(il).isStructOrUnion() || !T(il).isSpecialization() || T(il).templateName() != "initializer_list") {
        construct(where, symbol, sig, cls, zeroFirst, args, from);
        return;
    }
    if (ft.params()[0]->pointee()->unqualified() != cls.unqualified()) outside("a class temporary's constructor of another class");
    std::vector<sema::TypedId> elems;
    for (std::uint32_t i = from; i < count(args); i++) elems.push_back(child(args, i));
    sema::ListBuilt lb;
    if (listBuilt_) listBuilt_(tree_.node(args).syntax, lb);
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, where))));
    ops.push_back(initializerListOf(elems, T(p), lb));
    directCall(symbol, sig, ops);
}

// `V()` or `V(a)` of a polymorphic class bound to a reference: built in a slot of this frame by the constructor the parser
// chose, which stores the vptr ([class.temporary]/5), destroyed at the full expression's end where it has a destructor.
bool Lowering::polymorphicTemporary(sema::TypedId id, ValueId &slot) {
    std::uint32_t from = 0;
    const TypeId t = TypeTable::id(tree_.node(id).type);
    if (!temporaryShape(id, from) || !t.valid() || text(id) == "{}") return false;
    const Type &c = *T(t).unqualified();
    if (!c.isStructOrUnion() || !c.isComplete() || !c.polymorphic() || !constructed_ || !constructed_(c.id()) ||
        c.hasVirtualBase() || !buildableLayout(c, true))
        return false;
    std::string symbol;
    TypeId sig;
    bool zero = false;
    if (!temporaryBuilt_(tree_.node(id).syntax, symbol, sig, zero)) return false;
    const std::string dtor = c.hasDestructor() ? temporaryDestructor(c) : std::string();
    slot = entryAlloca(tid(c), "$tmp");
    construct(slot, symbol, sig, c, zero, id, from);
    if (!dtor.empty()) guard(slot, c, dtor);
    return true;
}

// `T(o)` of a class with constructors whose copy is its bytes and that has no destructor: a temporary record no
// constructor built, its one value a class object - of T, or of a class derived from it.
bool Lowering::copiedTemporary(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Call || count(id) != 2) return false;
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId t = TypeTable::id(tree_.node(id).type), from = TypeTable::id(tree_.node(child(id, 1)).type);
    if (r.what != sema::Resolution::Temporary || !r.symbol.empty() || !t.valid() || !from.valid() ||
        tree_.resolution(child(id, 0)).what != sema::Resolution::TypeName)
        return false;
    return constructedClass(T(t)) && !T(t).unqualified()->nonTrivialCopy() && T(from).isStructOrUnion() && classObjectNode(child(id, 1));
}

// What a class value's object is - [class.temporary], a prvalue materialised: an lvalue's; a temporary's slot; a
// call's result with a destructor, the full expression's to destroy; or any object objectNode copies from.
bool Lowering::classObjectNode(sema::TypedId id) const {
    return isLvalueNode(id) || temporaryNode(id) || destroyedResult(id) || objectNode(id) || classResult(id) || classConditionalNode(id);
}

// That object's address and its class, const kept on the type.
Lowering::Val Lowering::classObject(sema::TypedId id) {
    if (isLvalueNode(id)) return lvalue(id);
    if (temporaryNode(id)) return temporary(id);
    if (objectNode(id)) return object(id);
    if (classConditionalNode(id)) return conditionalObject(id);
    if (destroyedResult(id) || classResult(id)) {
        const Val r = syn(id).kind == syntax::Kind::Call ? call(id) : operatorCall(id);
        if (!r.type.valid() || !T(r.type).isPointer()) outside("a call's class result that is no object");
        return Val(r.v, tid(*T(r.type).pointee()));
    }
    if (!objectNode(id)) outside("a class value that is not an object");
    return object(id);
}

// [over.ref]: `->` on a class asks its operator-> for a pointer, and asks again while a class answers - each hop the
// member call the parser recorded on the operand's node, its object the answer before; a pointer operand reads as it is.
Lowering::Val Lowering::arrowPointer(sema::TypedId member) {
    const sema::TypedId o = child(member, 0);
    const TypeId ot = TypeTable::id(tree_.node(o).type);
    if (!ot.valid() || !T(ot).isStructOrUnion()) return decay(expr(o));
    std::vector<sema::Resolution> hops;
    if (!arrowCalls_ || !arrowCalls_(tree_.node(o).syntax, hops) || hops.empty()) broken("a '->' on a class with no operator-> recorded");
    if (!classObjectNode(o)) outside("a '->' on a class value that is not an object");
    Val object = classObject(o);
    Val p;
    for (std::size_t h = 0; h < hops.size(); h++) {
        const sema::Resolution &r = hops[h];
        if (r.what != sema::Resolution::Call || r.symbol.empty() || !r.hasThis || r.indirect || !r.type.valid() || !T(r.type).isFunction())
            outside("an operator-> the lowering does not call");
        const Type &ft = T(r.type);
        if (ft.params().size() != 1 || !ft.params()[0]->isPointer() || !ft.params()[0]->pointee()->isStructOrUnion())
            outside("an operator-> of another shape");
        const Type &self = *ft.params()[0];
        if (!T(object.type).isStructOrUnion()) outside("an operator-> asked of what is not a class");
        if (T(object.type).isConst() && !self.pointee()->isConst()) broken("an operator-> that drops const");   // the parser refuses a non-const one on a const object
        Val at(object.v, tid(*types_.pointerTo(&T(object.type))));
        if (T(object.type).unqualified() != self.pointee()->unqualified()) at = toBase(at, tid(self));
        CallInfo info;
        info.symbol = r.symbol;
        info.hasThis = true;
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(self), std::vector<ValueId>(1, at.v))));
        p = callTail(r.type, info, ops, 1, std::vector<sema::TypedId>(), false);
        if (!p.type.valid() || !T(p.type).isPointer()) outside("an operator-> answering with no pointer");
        // A class answered - its result slot, or the object a reference names - is asked again; a pointer is the answer.
        if (ft.returns()->isStructOrUnion() || ft.returns()->isReference()) object = Val(p.v, tid(*T(p.type).pointee()));
        else return p;
    }
    outside("an operator-> whose last answer is a class");
    return Val();
}

// A class value the parser converted by its own conversion function ([class.conv.fct]), where a scalar was wanted: the
// node's type is the class, and the record is the member call the parser made of it.
bool Lowering::convertedNode(sema::TypedId id, sema::Resolution &r) const {
    const sema::TypedNode &n = tree_.node(id);
    if (n.type == nullptr || !n.type->isStructOrUnion() || !conversionCall_ || !conversionCall_(n.syntax, r)) return false;
    return r.what == sema::Resolution::Call && !r.symbol.empty() && r.hasThis && !r.indirect && r.vslot < 0 && r.type.valid() &&
           T(r.type).isFunction() && T(r.type).params().size() == 1 && T(r.type).params()[0]->isPointer() &&
           T(r.type).params()[0]->pointee()->isStructOrUnion();
}

// `T(o)` made by o's conversion function: the conversion, where its result is the temporary's class.
bool Lowering::convertedTemporary(sema::TypedId id, sema::Resolution &r) const {
    return count(id) == 2 && tree_.node(id).type != nullptr && convertedNode(child(id, 1), r) && classObjectNode(child(id, 1)) &&
           T(r.type).returns()->unqualified() == tree_.node(id).type->unqualified();
}

// That conversion: the object the value names - an lvalue, a temporary, a call's result slot - its address handed as
// `this`, as arrowPointer hands one; a scalar comes back as the value, a reference to one is read.
Lowering::Val Lowering::converted(sema::TypedId id, const sema::Resolution &r) {
    if (!classObjectNode(id)) outside("a conversion function of what is not an object");
    return convertedObject(classObject(id), r);
}

// The conversion function called on the object at `o` - what `converted` does once it has the object's address; with
// `object`, a plain class's result comes back as the address of its slot.
Lowering::Val Lowering::convertedObject(Val o, const sema::Resolution &r, bool object) {
    const Type &ft = T(r.type);
    const Type &self = *ft.params()[0];
    const Type &gives = *ft.returns();
    const bool byRef = gives.isReference() && scalar(*gives.referent()), sret = intoSret_, into = intoNow_ >= 0;
    intoSret_ = false;
    if (!byRef && !scalar(gives) && !(object && plainClass(gives)) && !((sret || into) && gives.isStructOrUnion()))
        outside("a conversion function returning '" + gives.describe() + "'");
    if (T(o.type).isConst() && !self.pointee()->isConst()) broken("a conversion function that drops const");   // the parser refuses a non-const one on a const object
    Val at(o.v, tid(*types_.pointerTo(&T(o.type))));
    if (T(o.type).unqualified() != self.pointee()->unqualified()) at = toBase(at, tid(self));
    CallInfo info;
    info.symbol = r.symbol;
    info.hasThis = true;
    info.sret = sret;
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(self), std::vector<ValueId>(1, at.v))));
    const Val v = callTail(r.type, info, ops, 1, std::vector<sema::TypedId>(), false);
    if (byRef && object) return Val(v.v, tid(*gives.referent()));      // the lvalue it answers, as its address
    return byRef ? readOf(v.v, tid(*gives.referent())) : v;
}

// [class.conv.fct] with [class.copy]/31: `C x(o)` where o's conversion function makes the C, built in x's slot - or,
// with `sret`, through this function's result pointer, x being its named return value.
bool Lowering::convertedLocal(sema::TypedId var, const Type &c, ValueId slot, bool sret) {
    const sema::TypedNode &v = tree_.node(var);
    sema::Resolution r;
    if (v.initForm != 1 || v.count != 1 || !convertedNode(child(var, 0), r) || !classObjectNode(child(var, 0)) ||
        T(r.type).returns()->unqualified() != &c)
        return false;
    openFull();
    const Val o = classObject(child(var, 0));
    const int slotAlloca = static_cast<int>(F().inst(F().values[slot.v].def).k);
    if (sret) intoSret_ = true;
    else intoNow_ = slotAlloca;
    convertedObject(o, r, true);
    if (!sret && (F().calls.empty() || F().calls.back().resultAlloca != slotAlloca)) outside("a converted local that did not come back into its slot");
    closeFull();
    return true;
}

// [class.conv.fct]: `(C)o` or `static_cast<C>(o)` through o's conversion function the parser called, its plain result C.
bool Lowering::convertedCast(sema::TypedId id, sema::Resolution &r) const {
    if (syn(id).kind != syntax::Kind::Cast || count(id) == 0 || tree_.node(id).type == nullptr) return false;
    const sema::TypedId o = child(id, count(id) - 1);
    return convertedNode(o, r) && T(r.type).returns()->unqualified() == tree_.node(id).type->unqualified() && classObjectNode(o);
}

// What a plain class's value can be copied from: an lvalue, a call's result, a temporary, an assignment, a class's
// conversion to it, or a conditional of two such.
bool Lowering::objectNode(sema::TypedId id) const {
    if (isLvalueNode(id) || plainTemporary(id) || memberAddressNode(id)) return true;
    const syntax::Kind k = syn(id).kind;
    sema::Resolution conv;
    if (k == syntax::Kind::Cast) return convertedCast(id, conv) || zeroedCast(id);
    if (k == syntax::Kind::Paren) return count(id) == 1 && objectNode(child(id, 0));
    if (k == syntax::Kind::Lambda) return closureNode(id);
    // [expr.ass]/1: an assignment's value is its left object, which a plain class's copy assignment hands back.
    if (k == syntax::Kind::Assign) return text(id) == "=" && tree_.node(id).type != nullptr && plainClass(*tree_.node(id).type);
    if (k != syntax::Kind::Conditional || count(id) != 3) return false;
    const TypeId meet = conditionalClass(id);     // `k ? &S::h : 0`
    if (meet.valid() && nullMemberFunction(child(id, 1), T(meet))) return objectNode(child(id, 2));
    if (meet.valid() && nullMemberFunction(child(id, 2), T(meet))) return objectNode(child(id, 1));
    const TypeId x = TypeTable::id(tree_.node(child(id, 1)).type), y = TypeTable::id(tree_.node(child(id, 2)).type);
    return x.valid() && y.valid() && T(x).unqualified() == T(y).unqualified() && plainClass(T(x)) &&
           objectNode(child(id, 1)) && objectNode(child(id, 2));
}

// Such a value's address: a conditional's is the chosen arm's, each built in its own branch, as a conditional lvalue's.
Lowering::Val Lowering::object(sema::TypedId id) {
    if (isLvalueNode(id)) return lvalue(id);
    if (memberAddressNode(id)) return memberFunctionPair(id);
    if (plainTemporary(id) || zeroedCast(id)) return temporary(id);
    if (syn(id).kind == syntax::Kind::Paren && count(id) == 1) return object(child(id, 0));
    if (syn(id).kind == syntax::Kind::Assign && objectNode(id)) return assign(id);
    if (syn(id).kind == syntax::Kind::Lambda && closureNode(id)) return closure(id);
    sema::Resolution conv;
    if (convertedCast(id, conv)) {
        const Val v = convertedObject(classObject(child(id, count(id) - 1)), conv, true);
        return Val(v.v, tid(*T(conv.type).returns()->unqualified()));
    }
    if (syn(id).kind != syntax::Kind::Conditional || !objectNode(id)) outside("a class value that is not an object");
    return conditionalObject(id);
}

// [expr.cond]/6: a conditional whose arms are class objects of one type - each made in its own branch, a temporary with
// a destructor under the arm's flag (skippable_) - its object the arm taken; an lvalue conditional is lvalue's.
bool Lowering::classConditionalNode(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Conditional || count(id) != 3 || isLvalueNode(id)) return false;
    const TypeId c = conditionalClass(id);
    for (std::uint32_t arm = 1; c.valid() && arm <= 2; arm++)
        if (!convertedArm(child(id, arm), T(c)) && !nullMemberFunction(child(id, arm), T(c)) && !classObjectNode(child(id, arm))) return false;
    return c.valid();
}

// [expr.cond]/3: an arm of another type the parser converted to class `c` - its converting constructor recorded by the arm.
bool Lowering::convertedArm(sema::TypedId arm, const Type &c) const {
    std::string symbol;
    TypeId sig;
    const TypeId t = TypeTable::id(tree_.node(arm).type);
    if (!t.valid() || T(t).unqualified() == &c || !convertedBuilt_ || !convertedBuilt_(tree_.node(arm).syntax, symbol, sig)) return false;
    const Type &ft = T(sig);
    return ft.isFunction() && ft.params().size() == 2 && ft.params()[0]->pointee()->unqualified() == &c;
}

// The class the arms meet at: both arms', or the one arm's the other converts to; no type where they meet at none.
TypeId Lowering::conditionalClass(sema::TypedId id) const {
    const TypeId xi = TypeTable::id(tree_.node(child(id, 1)).type), yi = TypeTable::id(tree_.node(child(id, 2)).type);
    if (!xi.valid() || !yi.valid()) return TypeId();
    const Type &x = *T(xi).unqualified(), &y = *T(yi).unqualified();
    if (x.isStructOrUnion() && (&x == &y || convertedArm(child(id, 2), x) || nullMemberFunction(child(id, 2), x))) return tid(x);
    return y.isStructOrUnion() && (convertedArm(child(id, 1), y) || nullMemberFunction(child(id, 1), y)) ? tid(y) : TypeId();
}

// The result is a prvalue: an lvalue arm is copied into a temporary of the frame by the constructor the parser chose
// (buildInto), or as its bytes, destroyed with the full expression; any other arm's object is the result's.
Lowering::Val Lowering::conditionalArm(sema::TypedId arm, const Type &cls) {
    if (nullMemberFunction(arm, cls)) return zeroMemberFunction(cls);
    ValueId made;
    std::vector<ValueId> *const kept = armSlots_;
    sema::TypedId bare = arm;
    while (syn(bare).kind == syntax::Kind::Paren && count(bare) == 1) bare = child(bare, 0);
    if (!classConditionalNode(bare)) armSlots_ = nullptr;     // only a result's arms are kept, not an operand's
    // A converted arm is the result itself, made by its constructor under the arm's flag ([class.temporary]/3).
    if (convertedArm(arm, cls) && convertedTemporary(arm, cls, true, made)) {
        armSlots_ = kept;
        if (kept != nullptr) kept->push_back(made);
        return Val(made, tid(cls));
    }
    const std::size_t before = live_.size();
    const Val o = classObject(arm);
    armSlots_ = kept;
    if (!isLvalueNode(arm)) {
        if (kept != nullptr && !classConditionalNode(bare) && live_.size() > before && T(live_.back().cls).unqualified() == &cls)
            kept->push_back(live_.back().slot);
        return o;
    }
    const Type &c = *T(o.type).unqualified();
    const std::string dtor = c.hasDestructor() ? temporaryDestructor(c) : std::string();
    const ValueId copy = entryAlloca(tid(c), "$cond");
    std::string symbol;
    TypeId sig;
    bool elided = false;
    if (!c.nonTrivialCopy()) {
        copyObject(copy, o.v, c);
    } else if (!argumentCopy_ || !argumentCopy_(tree_.node(arm).syntax, TypeId(), symbol, sig, elided) || elided || T(sig).params().size() != 2 ||
               !T(sig).params()[1]->isReference() || T(sig).params()[0]->pointee()->unqualified() != &c) {
        broken("a conditional's lvalue arm whose copy the parser recorded none for");
    } else {
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(sig).params()[0]), std::vector<ValueId>(1, copy))));
        ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(T(sig).params()[1]->referent())), std::vector<ValueId>(1, o.v))));
        directCall(symbol, msFlagged(symbol, sig, ops, 1), ops);
    }
    if (!dtor.empty()) guard(copy, c, dtor);
    if (kept != nullptr) kept->push_back(copy);
    return Val(copy, tid(c));
}

// The object `o.m` and `o.f()` name: an lvalue, or a class conditional's result materialised ([class.temporary]/2).
Lowering::Val Lowering::memberObject(sema::TypedId o) {
    sema::TypedId in = o;
    while (syn(in).kind == syntax::Kind::Paren && count(in) == 1) in = child(in, 0);
    if (extendObject_ && (destroyedTemporary(in) || destroyedResult(in))) {
        extendObject_ = false;
        return destroyedTemporary(in) ? extendedTemporary(in) : extendedResult(in);
    }
    return classConditionalNode(in) ? conditionalObject(in) : lvalue(o);
}

Lowering::Val Lowering::conditionalObject(sema::TypedId id) {
    std::vector<ValueId> *const kept = armSlots_;
    armSlots_ = nullptr;
    const Val c = truth(tested(child(id, 0)));
    armSlots_ = kept;
    const BlockId a = newBlock(), b = newBlock(), merge = newBlock();
    condbr(c.v, a, b);
    place(a);
    skippable_++;
    const TypeId meet = conditionalClass(id);
    if (!meet.valid()) outside("a conditional of two objects apart in type");
    const Type &cls = T(meet);
    const Val x = conditionalArm(child(id, 1), cls);
    if (T(x.type).unqualified() != &cls) outside("a conditional of two objects apart in type");
    const TypeId pt = tid(*types_.pointerTo(&cls));
    br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, pt, std::vector<ValueId>(1, x.v)))));
    place(b);
    const Val y = conditionalArm(child(id, 2), cls);
    skippable_--;
    if (T(y.type).unqualified() != &cls) outside("a conditional of two objects apart in type");
    br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, pt, std::vector<ValueId>(1, y.v)))));
    place(merge);
    return Val(param(merge, pt), tid(cls));
}

// A lambda whose closure is copied as bytes, its captures the parser recorded: locals, or the enclosing lambda's captures.
bool Lowering::closureNode(sema::TypedId id) const {
    sema::ClosureFacts f;
    // A closure is never built by a constructor, so one marked only for a member's class is copied as bytes all the same.
    return closure_ && closure_(tree_.node(id).syntax, f) && f.closure.valid() &&
           (plainClass(T(f.closure)) || bytesReturned(T(f.closure)));
}

// One a local is: built in the local's slot by the copy constructors the parser recorded, and destroyed as the local is.
bool Lowering::closureBuiltNode(sema::TypedId id) const {
    sema::ClosureFacts f;
    return syn(id).kind == syntax::Kind::Lambda && closure_ && closure_(tree_.node(id).syntax, f) && f.closure.valid();
}

// [expr.prim.lambda]/2: the closure a temporary of this frame - each by-copy member the local's value, each by-reference
// one its address ([expr.prim.lambda]/21) - and the slot's address the lambda's value, as a plain temporary's is; or
// built `into` a local's slot, a by-copy class member by its copy constructor where the parser recorded one.
Lowering::Val Lowering::closure(sema::TypedId id, ValueId into) {
    sema::ClosureFacts f;
    closure_(tree_.node(id).syntax, f);
    const Type &cls = *T(f.closure).unqualified();
    const ValueId slot = into.valid() ? into : entryAlloca(tid(cls), "$closure");
    // [expr.prim.lambda]/18: `this` captured is the enclosing member function's own, copied in; a closure's is not.
    if (f.thisOffset >= 0) {
        if (!this_.valid() || !f.thisType.valid()) outside("a lambda capturing a `this` that is not the member function's");
        const Val self = ownThis(T(f.thisType));
        if (!self.v.valid()) outside("a lambda capturing a `this` that is not the member function's");
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(f.thisType))), std::vector<ValueId>(1, slot));
        at(g).k = f.thisOffset;
        store(result(g), result(add(Op::Bitcast, f.thisType, std::vector<ValueId>(1, self.v))));
    }
    for (const sema::ClosureCapture &c : f.captures) {
        if (c.constant) {
            // A constant read for its value: held whole, or by reference to a temporary of this frame holding it.
            const Type &ct = T(c.type), &src = *(ct.isReference() ? ct.referent() : &ct)->unqualified();
            ValueId v = iconst(tid(src), c.value);
            if (ct.isReference()) {
                const ValueId temp = entryAlloca(tid(src), "$constant");
                store(temp, v);
                v = temp;
            }
            const TypeId held = ct.isReference() ? tid(*types_.pointerTo(&src)) : tid(src);
            const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(held))), std::vector<ValueId>(1, slot));
            at(g).k = c.offset;
            store(result(g), v);
            continue;
        }
        // The source's slot and declared type: a local of the body, or the enclosing closure's member through `this`.
        ValueId holder;
        TypeId declaredId;
        if (c.outer >= 0) {
            if (!this_.valid() || !c.outerType.valid()) outside("a lambda capturing a capture with no closure to read it from");
            declaredId = c.outerType;
            const Type &d = T(declaredId);
            const InstId m = add(Op::Gep, tid(*types_.pointerTo(d.isReference() ? types_.pointerTo(d.referent()) : &d)),
                                 std::vector<ValueId>(1, this_));
            at(m).k = c.outer;
            holder = result(m);
        } else {
            const std::map<std::uint32_t, std::pair<ValueId, TypeId> >::const_iterator l = locals_.find(c.source.v);
            if (l == locals_.end()) outside("a lambda capturing what is not a local of the body");
            holder = l->second.first;
            declaredId = l->second.second;
        }
        // A reference local captures what it refers to; a class is held by reference, or by value where its copy is bytes.
        const Type &declared = T(declaredId), &mt = T(c.type);
        const Type &src = *(declared.isReference() ? declared.referent() : &declared)->unqualified();
        const bool byRef = mt.isReference();
        TypeId leaf = tid(src);
        while (T(leaf).isArray() && T(leaf).length() > 0) leaf = tid(*T(leaf).pointee()->unqualified());
        if (!scalar(src) && !(src.isArray() && (byRef || scalar(T(leaf)))) &&
            !(src.isStructOrUnion() && src.isComplete() && (byRef || plainClass(src) || bytesReturned(src) || !c.copy.empty())))
            outside("a lambda capturing what is not a scalar or a class it holds");
        if ((byRef ? mt.referent() : &mt)->unqualified() != &src) outside("a lambda's capture of another type");
        const TypeId held = byRef ? tid(*types_.pointerTo(&src)) : tid(src);
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(held))), std::vector<ValueId>(1, slot));
        at(g).k = c.offset;
        const ValueId from = declared.isReference() ? load(holder, tid(*types_.pointerTo(declared.referent()))) : holder;
        const ValueId at0 = result(add(Op::Bitcast, tid(*types_.pointerTo(&src)), std::vector<ValueId>(1, from)));
        if (!byRef && !c.copy.empty()) {
            if (!c.copySig.valid() || T(c.copySig).params().size() != 2 || !T(c.copySig).params()[1]->isReference()) broken("a lambda's capture copied by no constructor of the record's shape");
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(c.copySig).params()[0]), std::vector<ValueId>(1, result(g)))));
            ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(T(c.copySig).params()[1]->referent())), std::vector<ValueId>(1, at0))));
            directCall(c.copy, msFlagged(c.copy, c.copySig, ops, 1), ops);
        } else if (!byRef && !scalar(src)) {
            copyObject(result(g), at0, src);
        } else {
            store(result(g), byRef ? at0 : load(at0, held));
        }
    }
    return Val(slot, tid(cls));
}

// What a reference may refer to here: a scalar, or a complete class, which a reference only ever names by its address.
// Whether two types are one but for cv at each level of pointer.
static bool sameBelowCv(const Type &a, const Type &b) {
    if (a.isPointer() && b.isPointer()) return sameBelowCv(*a.pointee(), *b.pointee());
    return a.unqualified() == b.unqualified();
}

// Whether `d` has `b` as a base, direct or not ([class.derived]).
static bool derivesFrom(const Type &d, const Type &b) {
    for (const Type::BaseSpec &s : d.unqualified()->bases()) if (s.type->unqualified() == b.unqualified()) return true;
    return false;
}

// [dcl.init.ref]/5 for a local reference `t` the lvalue path does not take: a function's address, or a scalar prvalue - or a
// scalar of another type - bound to a const or rvalue reference through a temporary of the frame, alive as the reference is.
bool Lowering::boundLocal(sema::TypedId init, const Type &t, ValueId slot) {
    const Type &ref = *t.referent();
    const TypeId slotType = tid(*types_.pointerTo(&ref));
    ValueId bound;
    if (ref.isFunction()) {
        const Val f = decay(expr(init));
        if (!T(f.type).isPointer() || T(f.type).pointee()->unqualified() != ref.unqualified()) outside("a reference to a function bound to what is not that function");
        bound = f.v;
    } else {
        const TypeId it = TypeTable::id(tree_.node(init).type);
        sema::Resolution conv;       // a conversion function answering an lvalue binds it, below
        if (!scalar(ref) || !(ref.isConst() || t.isRValueReference()) || !it.valid() ||
            (isLvalueNode(init) && T(it).unqualified() == ref.unqualified()) ||
            (!t.isRValueReference() && convertedNode(init, conv) && T(conv.type).returns()->isReference() &&
             !T(conv.type).returns()->isRValueReference()))
            return false;
        bound = entryAlloca(tid(*ref.unqualified()), "$bound");
        store(bound, exprTo(init, tid(*ref.unqualified())).v);
    }
    store(slot, result(add(Op::Bitcast, slotType, std::vector<ValueId>(1, bound))));
    return true;
}

bool Lowering::referable(const Type &t) {
    return scalar(t) || t.isNullPtr() || (t.isStructOrUnion() && t.isComplete()) || (t.isArray() && t.isComplete() && referable(*t.pointee()));
}

// A constant as the walker keeps every value in a register: sign- or zero-extended to 64 bits by its type.
long long Lowering::normalise(long long v, const Type &t, const Target &target) {
    return sema::canonical(v, t.size(target), t.isSigned(target), t.isBool());
}

// ----- the builder

InstId Lowering::add(Op op, TypeId type, const std::vector<ValueId> &ops) {
    Function &f = F();
    if (!cur_.valid() || f.block(cur_).term.valid()) place(newBlock());    // code past a terminator: unreachable, kept
    Inst i;
    i.op = op;
    i.type = type;
    i.first = static_cast<std::uint32_t>(f.operands.size());
    i.count = static_cast<std::uint32_t>(ops.size());
    for (ValueId v : ops) f.operands.push_back(v);
    i.lines.swap(marks_);
    const InstId id(static_cast<std::uint32_t>(f.insts.size()));
    if (type.valid() && !T(type).isVoid() && op != Op::Store && op != Op::Memcpy && op != Op::Memset && (!isTerminator(op) || op == Op::Invoke)) {
        Value v;
        v.type = type;
        v.def = id;
        i.result = ValueId(static_cast<std::uint32_t>(f.values.size()));
        f.values.push_back(v);
    }
    // Through a volatile object's address: the access marked, an address made from it volatile in turn.
    const bool through = !ops.empty() && volatileAt(ops[0]);
    i.isVolatile = through && (op == Op::Load || op == Op::Store);
    if (through && (op == Op::Gep || op == Op::Bitcast) && i.result.valid() && T(type).isPointer())markVolatile(Val(i.result, type), true);
    f.insts.push_back(i);
    Block &b = f.blockArena[cur_.v];
    if (isTerminator(op)) b.term = id; else b.insts.push_back(id);
    return id;
}

Lowering::Val Lowering::markVolatile(Val p, bool written) {
    if (!written || !p.v.valid()) return p;
    if (volatile_.size() <= p.v.v) volatile_.resize(p.v.v + 1, 0);
    volatile_[p.v.v] = 1;
    return p;
}

BlockId Lowering::newBlock() {
    Function &f = F();
    const BlockId b(static_cast<std::uint32_t>(f.blockArena.size()));
    f.blockArena.push_back(Block());
    f.blockArena.back().funclet = funclet_.v;
    f.blocks.push_back(b);
    return b;
}

void Lowering::place(BlockId b) { cur_ = b; }

bool Lowering::terminated() const { return cur_.valid() && F().block(cur_).term.valid(); }

// Whether no branch of the body reaches block b, which is not its entry: the end of a body every path of which returned.
bool Lowering::unreached(BlockId b) const {
    const Function &f = F();
    if (b.v == f.entry.v) return false;
    for (std::size_t i = 1; i < f.insts.size(); i++)
        for (const Succ &s : f.insts[i].succ) if (s.block.v == b.v) return false;
    return true;
}

void Lowering::br(BlockId to, const std::vector<ValueId> &args) {
    if (terminated()) return;
    Function &f = F();
    Succ s;
    s.block = to;
    s.first = static_cast<std::uint32_t>(f.operands.size());
    s.count = static_cast<std::uint32_t>(args.size());
    for (ValueId v : args) f.operands.push_back(v);
    at(add(Op::Br, TypeId(), std::vector<ValueId>())).succ.push_back(s);
}

// A conditional branch; an edge into a block with parameters carries its arguments, made before the branch.
void Lowering::condbr(ValueId c, BlockId t, BlockId f, const std::vector<ValueId> &tArgs, const std::vector<ValueId> &fArgs) {
    if (terminated()) return;
    Function &fn = F();
    Succ a, b;
    a.block = t;
    a.first = static_cast<std::uint32_t>(fn.operands.size());
    a.count = static_cast<std::uint32_t>(tArgs.size());
    fn.operands.insert(fn.operands.end(), tArgs.begin(), tArgs.end());
    b.block = f;
    b.first = static_cast<std::uint32_t>(fn.operands.size());
    b.count = static_cast<std::uint32_t>(fArgs.size());
    fn.operands.insert(fn.operands.end(), fArgs.begin(), fArgs.end());
    const InstId id = add(Op::CondBr, TypeId(), std::vector<ValueId>(1, c));
    at(id).succ.push_back(a);
    at(id).succ.push_back(b);
}

ValueId Lowering::param(BlockId b, TypeId type) {
    Function &f = F();
    Value v;
    v.type = type;
    v.param = b;
    v.index = static_cast<std::uint16_t>(f.block(b).params.size());
    const ValueId id(static_cast<std::uint32_t>(f.values.size()));
    f.values.push_back(v);
    f.blockArena[b.v].params.push_back(id);
    return id;
}

ValueId Lowering::iconst(TypeId type, long long k) {
    const InstId id = add(Op::IConst, type, std::vector<ValueId>());
    at(id).k = normalise(k, T(type), target_);
    return result(id);
}

// A float's or double's IEEE bits; an x87 value's significand, with its sign and exponent in `k` (x87Parts, the walker's).
ValueId Lowering::fconst(TypeId type, long double v) {
    const InstId c = add(Op::FConst, type, std::vector<ValueId>());
    if (T(type).isX87(target_)) {
        unsigned int signExp = 0;
        x87Parts(v, &at(c).bits, &signExp);
        at(c).k = signExp;
    } else if (T(type).kind() == Kind::Float) {
        const float f = static_cast<float>(v);
        unsigned int bits = 0;
        std::memcpy(&bits, &f, 4);
        at(c).bits = bits;
    } else {
        const double d = static_cast<double>(v);
        std::memcpy(&at(c).bits, &d, 8);
    }
    return result(c);
}

ValueId Lowering::addrOf(const std::string &sym, TypeId type) {
    const InstId id = add(Op::Addr, type, std::vector<ValueId>());
    at(id).sym = sym;
    return result(id);
}

// An object's address by its symbol: a thread_local's the thread's own (Op::TlsAddr), through the ABI's wrapper where the
// parser's use went through it.
ValueId Lowering::objectAddr(const std::string &sym, TypeId type, const sema::Resolution &r) {
    if (!r.isThreadLocal) return addrOf(sym, type);
    const InstId id = add(Op::TlsAddr, type, std::vector<ValueId>());
    at(id).sym = sym;
    at(id).k = r.viaWrapper ? 1 : 0;
    return result(id);
}

ValueId Lowering::load(ValueId p, TypeId type) { return result(add(Op::Load, type, std::vector<ValueId>(1, p))); }

ValueId Lowering::op2(Op o, TypeId type, ValueId a, ValueId b) {
    std::vector<ValueId> ops(1, a);
    ops.push_back(b);
    return result(add(o, type, ops));
}

// [expr]/6: what is read from an object is a value, and a value of a scalar type carries no cv-qualifier.
Lowering::Val Lowering::readOf(ValueId p, TypeId type) {
    const TypeId u = tid(*T(type).unqualified());
    return Val(load(p, u), u);
}

void Lowering::store(ValueId p, ValueId v) {
    std::vector<ValueId> ops;
    ops.push_back(p);
    ops.push_back(v);
    add(Op::Store, TypeId(), ops);
}

// ----- the conversion rules

TypeId Lowering::promoted(TypeId t) const {
    const Type &ty = T(t);
    if (ty.isScopedEnumeration()) return t;
    const Type &u = ty.isEnumeration() ? *types_.get(ty.kind()) : ty;
    if (u.isInteger() && u.rank() < types_.intType()->rank()) return tid(*types_.intType());
    if (u.kind() == Kind::Char32) return tid(*types_.get(Kind::UInt));
    return tid(u);
}

TypeId Lowering::unsignedVersion(TypeId t) const {
    switch (T(t).kind()) {
    case Kind::Int:      return tid(*types_.get(Kind::UInt));
    case Kind::Long:     return tid(*types_.get(Kind::ULong));
    case Kind::LongLong: return tid(*types_.get(Kind::ULongLong));
    default:             return t;
    }
}

TypeId Lowering::usualArithmetic(TypeId a, TypeId b) const {
    const Type &ta = T(a), &tb = T(b);
    if (ta.isScopedEnumeration() || tb.isScopedEnumeration()) {
        if (ta.unqualified() == tb.unqualified()) return tid(*ta.unqualified());
        outside("a scoped enumeration mixed with another type");
    }
    if (ta.kind() == Kind::LongDouble || tb.kind() == Kind::LongDouble) return tid(*types_.get(Kind::LongDouble));
    if (ta.kind() == Kind::Double || tb.kind() == Kind::Double) return tid(*types_.doubleType());
    if (ta.kind() == Kind::Float || tb.kind() == Kind::Float) return tid(*types_.get(Kind::Float));
    const TypeId pa = promoted(a), pb = promoted(b);
    if (pa == pb) return pa;
    const Type &x = T(pa), &y = T(pb);
    const bool xs = x.isSigned(target_), ys = y.isSigned(target_);
    const TypeId hi = x.rank() >= y.rank() ? pa : pb;
    if (xs == ys) return hi;
    const TypeId uns = xs ? pb : pa, sig = xs ? pa : pb;
    if (T(uns).rank() >= T(sig).rank()) return uns;
    if (T(sig).size(target_) > T(uns).size(target_)) return sig;
    return unsignedVersion(sig);
}

TypeId Lowering::ptrdiffType() const {
    return tid(*types_.get(target_.sizeOf(Kind::Long) == target_.sizeOf(Kind::Pointer) ? Kind::Long : Kind::LongLong));
}

// ----- the function

void Lowering::beginFunction(const FunctionFacts &facts) {
    fnIndex_ = module_.functions.size();
    module_.functions.push_back(Function());
    locals_.clear();
    volatile_.clear();
    aggCtors_.clear();
    unionSlots_.clear();
    bitWanted_ = false;
    bitField_ = Member();
    staticLocals_.clear();
    loops_.clear();
    switches_.clear();
    labels_.clear();
    labelScope_.clear();
    pendingGotos_.clear();
    hasGoto_ = false;
    pads_.clear();
    live_.clear();
    liveFloor_ = 0;
    typeTable_.clear();
    handlerDepth_ = 0;
    handlerLive_.clear();
    msHandlers_.clear();
    full_.clear();
    skippable_ = 0;
    funclet_ = BlockId();
    msTryPad_ = BlockId();
    msTryFunclet_ = BlockId();
    funcletPads_ = 0;
    sret_ = ValueId();
    funcletSlots_.clear();
    elidedSlot_ = ValueId();
    intoSret_ = false;
    vptrs_.clear();
    key_ = facts.recordKey.empty() ? facts.symbol : facts.recordKey;
    localAligns_ = facts.localAligns;
    vtt_ = ValueId();
    forwarded_.clear();
    msFlag_ = ValueId();
    noexceptWrap_ = facts.noexceptWrap;
    Function &f = F();
    f.symbol = facts.symbol;
    f.displayName = facts.displayName;
    f.isStatic = facts.isStatic;
    f.isInline = facts.isInline;
    f.noexcept_ = facts.noexcept_;
    f.spec = facts.spec;
    f.variadic = facts.variadic;
    f.pos = facts.pos;
    marks_.clear();
    returns_ = T(facts.returns).isReference() ? facts.returns : tid(*T(facts.returns).unqualified());
    f.returns = returns_;
    const Type &rt = T(returns_);
    if (!(rt.isVoid() || scalar(rt) || rt.isNullPtr() || plainClass(rt) || bytesReturned(rt) || destroyedReturned(rt) || copiedReturn(rt) ||
          (rt.isReference() && referable(*rt.referent()))))
        outside("a return type of '" + rt.describe() + "'");
    f.entry = newBlock();
    place(f.entry);
    // [class.this]: `this` is the first parameter, a value never stored to - nothing can assign to it.
    this_ = ValueId();
    thisType_ = TypeId();
    f.hasThis = facts.hasThis;
    if (!facts.hasThis) return;
    if (!facts.thisType.valid() || !T(facts.thisType).isPointer() || !T(facts.thisType).pointee()->isStructOrUnion()) broken("a `this` not recorded");
    thisType_ = facts.thisType;
    this_ = param(f.entry, thisType_);
    f.params.push_back(this_);
    // [2.6.2]: Itanium's C2 or D2 of a class with virtual bases is handed its VTT second.
    if (facts.takesVtt) {
        vtt_ = param(f.entry, types_.pointerTo(types_.pointerTo(types_.voidType()->id())));
        f.params.push_back(vtt_);
    }
}

// A scalar or reference parameter `p`, arrived as `pv`: copied into an alloca so that every local is one (no mem2reg at M3b.1);
// past the entry block - a C1 binding its C2's parameters (M3b.3) - the alloca is the entry's still.
void Lowering::bindParameter(sema::TypedId p, ValueId pv, TypeId slotType) {
    Function &f = F();
    ValueId slot;
    if (cur_.v != f.entry.v) slot = entryAlloca(slotType, text(p));
    else {
        AllocaInfo a;
        a.type = slotType;
        a.align = T(slotType).align(target_);
        a.name = text(p);
        const InstId al = add(Op::Alloca, tid(*types_.pointerTo(&T(slotType))), std::vector<ValueId>());
        at(al).k = static_cast<long long>(f.frame.size());
        at(al).align = a.align;
        f.frame.push_back(a);
        slot = result(al);
    }
    markVolatile(Val(slot, slotType), tree_.resolution(p).isVolatile);
    store(slot, pv);
    const Type &pt = *tree_.node(p).type;
    locals_[tree_.node(p).syntax.v] = std::make_pair(slot, pt.isReference() ? tid(pt) : slotType);
}

// The return block, reached by a branch carrying the value: one `ret`, of the address a reference or a class is returned as.
void Lowering::finishFunction(bool landingPads) {
    const Type &rt = T(returns_);
    place(returnBlock_);
    if (rt.isVoid()) {
        add(Op::Ret, TypeId(), std::vector<ValueId>());
    } else {
        // A reference and a class are returned as an address: the selector copies a class out by the ABI's rule.
        const TypeId carried = rt.isReference() ? tid(*types_.pointerTo(rt.referent()))
                             : rt.isStructOrUnion() ? tid(*types_.pointerTo(&rt)) : returns_;
        const ValueId rv = param(returnBlock_, carried);
        add(Op::Ret, TypeId(), std::vector<ValueId>(1, rv));
    }
    // The parser's pads, or the lowering's own where the parser left an unwinding object be (its leak, CONFORMANCE.md).
    F().landingPads = landingPads || madePads();
}

FuncId Lowering::lower(sema::TypedId fnNode, const FunctionFacts &facts, std::string &why) {
    const std::size_t index = module_.functions.size();
    at_ = syn(fnNode).loc;
    try {
        beginFunction(facts);
        if (facts.wrappedBody) outside("a function try block or an exception specification");
        // A noexcept body with pads of its own is not wrapped (wrappedBody says when it is): its pads are any function's.
        Function &f = F();
        const Type &rt = T(returns_);
        // A constructor and a destructor of a class with a base, a vptr or a member that needs building or
        // destroying are M3b.3's: what they do beyond their syntax comes from the class's layout.
        bool isCtor = false, isDtor = false, destroys = false;
        if (facts.hasThis && facts.thisType.valid() && T(facts.thisType).isPointer()) {
            const Type &cls = *T(facts.thisType).pointee()->unqualified();
            isCtor = facts.isConstructor;
            isDtor = !text(fnNode).empty() && text(fnNode)[0] == '~';
            // A destructor of a class with a virtual base destroys its own part: cl's ??1, the virtual bases left to ??_D;
            // Itanium's C2 and D2, handed a VTT, build and destroy theirs, the virtual bases left to C1 and D1.
            const bool msVbaseDtor = isDtor && cls.hasVirtualBase() && target_.microsoftNames();
            const bool vbaseParts = (isCtor || isDtor) && cls.hasVirtualBase() && (msVbaseDtor || facts.takesVtt || (isCtor && facts.msFlag));
            if (isDtor && cls.hasVirtualBase() && !vbaseParts) outside("a destructor of a class with a virtual base, handed a VTT");
            if ((isCtor || isDtor) && !simpleLayout(cls) && !(isCtor && delegating(cls))) {
                if (!buildableLayout(cls, true, true, vbaseParts)) outside(isCtor ? "a constructor of a class with bases, a vptr or members to build"
                                                                : "a destructor of a class with bases, a vptr or members to destroy");
                // The vptr stores are the parser's record, made where it stores them: one, out of the class's own table -
                // or, in a C2 or D2, every vptr in the object, the VTT's where the complete object decides it.
                if (cls.hasVptr() && !(target_.microsoftNames() && !cls.polymorphic())) {
                    if (!vptrStores_ || !vptrStores_(key_, vptrs_) || vptrs_.empty()) broken("a vptr the parser recorded no store for");
                    if (!vptrs_[0].fromVtt && vptrs_[0].symbol.empty()) outside("a vptr out of a VTT");
                }
                // A destructor's members are destroyed after its body and not on its unwinding, as the parser's are.
                destroys = isDtor;
            }
        }
        std::uint32_t n = count(fnNode);
        if (n == 0) outside("a function with no body");
        // A constructor's function try block: its handlers follow the body, which is then the last block.
        std::vector<sema::TypedId> ctorHandlers;
        while (facts.ctorTry && n > 1 && syn(child(fnNode, n - 1)).kind == syntax::Kind::Catch) ctorHandlers.insert(ctorHandlers.begin(), child(fnNode, --n));
        if (facts.ctorTry && (ctorHandlers.empty() || !(isCtor || isDtor)))
            outside("a function try block or an exception specification");
        const sema::TypedId body = child(fnNode, n - 1);
        if (syn(body).kind != syntax::Kind::Block) outside("a body that is not a block");
        // The parameters, then a constructor's mem-initialisers, then the body. A declarator's array bounds and a
        // template-id's arguments are noted among the parameters: constants the parameter types already hold, never run.
        std::vector<sema::TypedId> paramNodes;
        std::uint32_t inits = n - 1;
        for (std::uint32_t i = 0; i + 1 < n; i++) {
            const syntax::Kind k = syn(child(fnNode, i)).kind;
            if (k == syntax::Kind::MemInit) { inits = i; break; }
            if (k == syntax::Kind::Var) paramNodes.push_back(child(fnNode, i));
        }
        if (inits != n - 1 && !isCtor) broken("a mem-initialiser outside a constructor");   // the parser reads a list only after a constructor
        const std::uint32_t params = static_cast<std::uint32_t>(paramNodes.size());
        if (params + (facts.hasThis ? 1 : 0) + (facts.takesVtt ? 1 : 0) + (facts.msFlag ? 1 : 0) != facts.paramCount)
            broken("a parameter list the typed tree and the function disagree about");
        // The caller's result pointer, which the parser's prologue keeps in its slot: every `return` of such a class
        // builds there and hands it back (buildReturned). Not among params: the selector copies it from that slot.
        if (copiedReturn(rt)) {
            if (!facts.sret) outside("a class with a copy of its own returned with no result pointer");
            sret_ = param(f.entry, tid(*types_.pointerTo(&rt)));
            f.sret = sret_;
        }
        // The parameters: a value each, copied into an alloca so that every local is one (no mem2reg at M3b.1).
        for (std::uint32_t i = 0; i < params; i++) {
            const sema::TypedId p = paramNodes[i];
            if (syn(p).kind != syntax::Kind::Var) outside("a parameter that is not a var");
            if (tree_.node(p).type == nullptr) outside("a parameter not typed");
            const Type &pt = *tree_.node(p).type;
            TypeId slotType;
            if (pt.isReference()) {
                // A class incomplete here, `const Abi &` beside a forward declaration, is its address all the same.
                if (!referable(*pt.referent()) && !pt.referent()->isFunction() && !pt.referent()->isStructOrUnion())
                    outside("a reference parameter to '" + pt.referent()->describe() + "'");
                slotType = tid(*types_.pointerTo(pt.referent()));
            } else if (pt.isArray()) {
                slotType = tid(*types_.pointerTo(pt.pointee()));
            } else if (plainClass(pt) || bytesReturned(pt)) {
                // A plain class by value is the callee's own copy, in the slot the receive fills on both ABIs: its address.
                const ValueId pv = param(f.entry, tid(*types_.pointerTo(&pt)));
                f.params.push_back(pv);
                locals_[tree_.node(p).syntax.v] = std::make_pair(pv, tid(pt));
                continue;
            } else if (pt.isStructOrUnion()) {
                // A class that is not its bytes: the caller's copy, by address, where copying or destroying it is a call on
                // Itanium or copying it is one on Microsoft; else Microsoft's own copy in the slot - destroyed here (guardParameter).
                const ValueId pv = param(f.entry, tid(*types_.pointerTo(&pt)));
                f.params.push_back(pv);
                locals_[tree_.node(p).syntax.v] = std::make_pair(pv, tid(pt));
                guardParameter(pv, pt);
                continue;
            } else {
                if (!scalar(pt) && !pt.isNullPtr()) outside("a parameter of type '" + pt.describe() + "'");
                slotType = tid(pt);
            }
            const ValueId pv = param(f.entry, slotType);
            f.params.push_back(pv);
            bindParameter(p, pv, slotType);
        }
        // cl's most-derived flag, after every written parameter.
        if (facts.msFlag) {
            msFlag_ = param(f.entry, types_.intType()->id());
            f.params.push_back(msFlag_);
        }
        // The return block: one `ret`, reached by a branch carrying the value.
        returnBlock_ = newBlock();
        const BlockId ret = returnBlock_;
        // A destructor's every way out of its body goes through the members' destruction first; a Microsoft constructor's
        // through its by-value parameters', which it destroys and its parts below them it keeps (guardParameter).
        const std::vector<Live> ctorParams = isCtor ? live_ : std::vector<Live>();
        if (destroys || !ctorParams.empty()) returnBlock_ = newBlock();
        const BlockId first = newBlock();
        br(first);
        place(first);
        // [except.unexpected]: a throw(...) list is one filter row over the body - a constructor's mem-initialisers and its
        // function try block included - under every pad the body makes.
        if (!facts.specFilter.empty()) {
            if (target_.microsoftNames()) outside("a throw(...) list on the Microsoft ABI");
            Pad spec;
            spec.cleanup = false;
            spec.own = 1;
            spec.types.push_back(facts.specFilter);
            spec.indices.push_back(-1);
            pads_.push_back(spec);
        }
        // A constructor's function try block: one region over its mem-initialisers and its body, the parts' cleanups in it.
        TryState ctorTry;
        MsTryState msCtorTry;
        if (facts.ctorTry && target_.microsoftNames()) msTryOpen(ctorHandlers, msCtorTry);
        else if (facts.ctorTry) tryOpen(ctorHandlers, ctorTry);
        if (isCtor) memberInits(fnNode, inits, n - 1);
        else if (destroys) storeVptrs();
        // [except.spec]/9: a noexcept body the parser wrapped is under a catch-all, inside the constructor's own parts.
        if (facts.noexceptWrap) {
            if (target_.microsoftNames() || !facts.specFilter.empty()) outside("a noexcept wrap beside another");
            Pad wrap;
            wrap.cleanup = false;
            wrap.own = 1;
            wrap.types.push_back(std::string());
            wrap.indices.push_back(typeIndexFor(std::string()));
            pads_.push_back(wrap);
        }
        const std::size_t wrapAt = pads_.size();
        // A constructor's parts, below the floor, are kept by a return; its by-value parameters below them go in the return block.
        liveFloor_ = isCtor ? live_.size() : 0;
        block(body);
        if (!pendingGotos_.empty()) broken("a goto to a label the body does not place");
        if (!terminated() && !rt.isVoid() && unreached(cur_)) {
            add(Op::Unreachable, TypeId(), std::vector<ValueId>());    // every way through the body returned
        } else if (!terminated()) {
            destroyLive(liveFloor_);
            if (rt.isVoid()) br(returnBlock_);
            else if (rt.isStructOrUnion()) add(Op::Unreachable, TypeId(), std::vector<ValueId>());  // [stmt.return]/2: undefined
            else br(returnBlock_, std::vector<ValueId>(1, fallOffValue(rt)));
        }
        if (facts.noexceptWrap) {
            if (pads_.size() != wrapAt) outside("a noexcept body that left a pad open");
            const Pad wrap = pads_.back();
            pads_.pop_back();
            if (wrap.block.valid()) noexceptAbort(wrap);
        }
        closeScope(0, true);
        // A destructor's function try block covers the members and bases it destroys after its body.
        if (destroys && facts.ctorTry) {
            place(returnBlock_);
            destroyMembers(*T(thisType_).pointee()->unqualified());
            destroyBases(*T(thisType_).pointee()->unqualified());
            br(ret);
            returnBlock_ = ret;
            destroys = false;
        }
        if (facts.ctorTry && target_.microsoftNames()) msTryClose(msCtorTry, true);
        else if (facts.ctorTry) tryClose(ctorTry, true);
        if (!facts.specFilter.empty()) {
            const Pad spec = pads_.back();
            pads_.pop_back();
            if (spec.block.valid()) specFilterChain(spec);
        }
        if (destroys || !ctorParams.empty()) {
            place(returnBlock_);
            for (std::size_t k = ctorParams.size(); k-- > 0; ) destroyWhen(ctorParams[k]);
            if (destroys) destroyMembers(*T(thisType_).pointee()->unqualified());
            if (destroys) destroyBases(*T(thisType_).pointee()->unqualified());
            br(ret);
            returnBlock_ = ret;
        }
        finishFunction(facts.landingPads);
        return FuncId(static_cast<std::uint32_t>(index));
    } catch (const Outside &o) {
        why = o.why;
        module_.functions.pop_back();
        return FuncId();
    }
}

// Whether the body has a pad: an invoke, or a pad a region opened.
bool Lowering::madePads() const {
    const Function &f = F();
    for (std::size_t i = 1; i < f.insts.size(); i++) {
        const Op k = f.insts[i].op;
        if (k == Op::Invoke || k == Op::CleanupPad || k == Op::CatchPad || k == Op::CatchSwitch) return true;
    }
    return false;
}

// [basic.start.main]/5 for main, and the walker's answer for any other body that falls off its end: a zero of the
// return type in the return register; a reference's is a null address (a class's end is unreachable instead).
ValueId Lowering::fallOffValue(const Type &rt) {
    if (rt.isReference()) return result(add(Op::Null, tid(*types_.pointerTo(rt.referent())), std::vector<ValueId>()));
    // A class's and void's ends are the caller's; arrays, functions and nullptr_t are never returned here.
    if (!scalar(rt)) broken("a body that falls off its end without a value");
    return zeroOf(returns_);
}

// ----- statements

void Lowering::block(sema::TypedId id) {
    const std::size_t mark = live_.size();
    this->mark(id);
    markBlock(id, kBlockOpens);
    for (std::uint32_t i = 0; i < count(id); i++) stmt(child(id, i));
    closeScope(mark);
    markBlock(id, kBlockCloses);
}

// A substatement is a scope of its own ([stmt.select]/1, [stmt.iter]/2): what a bare declaration there builds ends with it.
// The destructor of a temporary this full expression builds, which only an unconditional operand of one may hold.
std::string Lowering::temporaryDestructor(const Type &c) {
    if (fullFrom() == kNoFull) outside("a class temporary with a destructor outside a full expression the lowering ends");
    if (skippable_ != 0 && !canFlag()) outside("a class temporary with a destructor in an operand that may not be evaluated");
    const std::string dtor = destructor_ ? destructor_(c.id()) : std::string();
    if (dtor.empty()) broken("a class temporary whose destructor the parser recorded none for");
    return dtor;
}

// A class a call returns into its caller's temporary, the caller destroying it ([class.temporary]/3): any with a destructor.
bool Lowering::destroyedResultClass(const Type &t) const {
    return t.isStructOrUnion() && t.isComplete() && t.unqualified()->hasDestructor() && t.unqualified()->kind() != Kind::Union;
}

// A call, or an operator the parser resolved to one, whose result is such a class.
bool Lowering::destroyedResult(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Call && !operatorCalls(id)) return false;
    const sema::Resolution &r = tree_.resolution(id);
    return r.what == sema::Resolution::Call && r.type.valid() && T(r.type).isFunction() && destroyedResultClass(*T(r.type).returns());
}

// A call, or an operator the parser resolved to one, returning a class by value.
bool Lowering::classResult(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Call && !operatorCalls(id)) return false;
    const sema::Resolution &r = tree_.resolution(id);
    return r.what == sema::Resolution::Call && r.type.valid() && T(r.type).isFunction() && T(r.type).returns()->isStructOrUnion();
}

// A full expression opened: the temporaries it builds are alive from live_'s size now; closeFull destroys them at its end.
void Lowering::openFull(std::size_t from) {
    full_.push_back(Full(from, cur_, F().block(cur_).insts.size()));
}

void Lowering::closeFull() {
    if (full_.back().from != kNoFull) closeScope(full_.back().from);
    full_.pop_back();
}

std::size_t Lowering::fullFrom() const { return full_.empty() ? kNoFull : full_.back().from; }

void Lowering::scopedStmt(sema::TypedId id) {
    const std::size_t mark = live_.size();
    stmt(id);
    closeScope(mark);
}

void Lowering::stmt(sema::TypedId id) {
    const syntax::Node &s = syn(id);
    const std::uint32_t n = count(id);
    at_ = s.loc;
    // A label's mark waits for its block: the record stands after the jump in, as the walker's stands at its label.
    const bool label = s.kind == syntax::Kind::Case || s.kind == syntax::Kind::Default || s.kind == syntax::Kind::Label;
    if (s.kind != syntax::Kind::Block && !label) mark(id);
    switch (s.kind) {
    case syntax::Kind::Block: block(id); return;
    case syntax::Kind::Null: case syntax::Kind::Typedef: return;
    case syntax::Kind::DeclStmt: declaration(id); return;
    case syntax::Kind::ExprStmt:
        if (n != 1) outside("an expression statement of " + std::to_string(n) + " parts");
        {
            openFull();
            expr(child(id, 0));
            closeFull();
        }
        return;
    case syntax::Kind::Return: returnStmt(id); return;
    case syntax::Kind::Try: tryStatement(id); return;
    case syntax::Kind::If: {
        if (n != 2 && n != 3) outside("an if of " + std::to_string(n) + " parts");
        const std::size_t scope = live_.size();      // [stmt.select]/3: a condition's object lives to the statement's end
        if (syn(child(id, 0)).kind == syntax::Kind::DeclStmt) mark(child(id, 0));    // the walker's: an if's declaration, not a while's
        const Val c = condition(child(id, 0));
        const BlockId then = newBlock(), merge = newBlock();
        const BlockId otherwise = n == 3 ? newBlock() : merge;
        condbr(c.v, then, otherwise);
        place(then);
        scopedStmt(child(id, 1));
        br(merge);
        if (n == 3) {
            place(otherwise);
            scopedStmt(child(id, 2));
            br(merge);
        }
        place(merge);
        closeScope(scope);
        return;
    }
    case syntax::Kind::While: {
        if (n != 2) outside("a while of " + std::to_string(n) + " parts");
        const BlockId cond = newBlock(), body = newBlock(), exit = newBlock();
        br(cond);
        place(cond);
        const Val c = condition(child(id, 0));
        condbr(c.v, body, exit);
        place(body);
        loops_.push_back(Loop{ exit, cond, handlerDepth_, live_.size() });
        scopedStmt(child(id, 1));
        loops_.pop_back();
        br(cond);
        place(exit);
        return;
    }
    case syntax::Kind::Do: {
        if (n != 2) outside("a do of " + std::to_string(n) + " parts");
        const BlockId body = newBlock(), cond = newBlock(), exit = newBlock();
        br(body);
        place(body);
        loops_.push_back(Loop{ exit, cond, handlerDepth_, live_.size() });
        scopedStmt(child(id, 0));
        loops_.pop_back();
        br(cond);
        place(cond);
        openFull();
        const Val c = truth(tested(child(id, 1)));
        closeFull();
        condbr(c.v, body, exit);
        place(exit);
        return;
    }
    case syntax::Kind::For: forStmt(id); return;
    case syntax::Kind::Switch: switchStmt(id); return;
    case syntax::Kind::Case: case syntax::Kind::Default: {
        if (switches_.empty() || n == 0) broken("a case label outside a switch");
        SwitchCtx &sw = switches_.back();
        const BlockId here = newBlock();
        br(here);
        place(here);
        mark(id);
        if (s.kind == syntax::Kind::Default) {
            if (sw.deflt.valid()) broken("two default labels");
            sw.deflt = here;
        } else {
            if (n != 2) outside("a case of " + std::to_string(n) + " parts");
            long long v = 0;
            // The value the parser folded the label to ([stmt.switch]/2), where the lowering's own folding has no answer.
            if (!foldConstant(child(id, 0), v)) {
                if (!tree_.node(id).folded.has) broken("a case label the parser did not fold");     // caseLabel folds every one
                v = tree_.node(id).folded.value;
            }
            for (long long k : sw.values) if (k == v) broken("two case labels of one value");
            sw.values.push_back(v);
            sw.targets.push_back(here);
        }
        stmt(child(id, n - 1));
        return;
    }
    case syntax::Kind::Break:
        if (loops_.empty()) broken("a break outside a loop or switch");
        leaveHandlers(handlerDepth_ - loops_.back().handlers, loops_.back().live, loops_.back().brk);
        return;
    case syntax::Kind::Continue: {
        for (std::size_t i = loops_.size(); i-- > 0; )
            if (loops_[i].cont.valid()) { leaveHandlers(handlerDepth_ - loops_[i].handlers, loops_[i].live, loops_[i].cont); return; }
        broken("a continue outside a loop");
        return;
    }
    case syntax::Kind::Label: {
        if (n != 1) outside("a label of " + std::to_string(n) + " parts");
        const BlockId b = labelBlock(text(id));
        br(b);
        labelReached(text(id), b);
        place(b);
        mark(id);
        stmt(child(id, 0));
        return;
    }
    case syntax::Kind::Goto:
        gotoStmt(text(id));
        return;
    default:
        outside(std::string("a '") + syntax::kindName(s.kind) + "' statement");
    }
}

// [stmt.jump]/2 for a goto: what it leaves destroyed and the catches it leaves ended, as a jump out of a scope does. A
// label already passed says where it stands; a later one is reached through a block of the goto's own, filled there.
void Lowering::gotoStmt(const std::string &name) {
    if (elidedSlot_.valid()) outside("a goto in a function with a named return value");
    hasGoto_ = true;
    const std::map<std::string, std::pair<std::size_t, std::size_t> >::const_iterator at = labelScope_.find(name);
    if (at != labelScope_.end()) {
        if (at->second.first > live_.size() || at->second.second > handlerDepth_) outside("a goto into a scope it is not in");
        // On the Microsoft ABI a jump out of a handler leaves its funclet through an exit, as a return or a break does.
        leaveHandlers(handlerDepth_ - at->second.second, at->second.first, labelBlock(name));
        return;
    }
    PendingGoto g;
    g.label = name;
    g.msHandlers = msHandlers_;
    g.from = newBlock();
    g.live = live_;
    g.handlerLive = handlerLive_;
    br(g.from);
    pendingGotos_.push_back(g);
}

// A label placed: each goto that went ahead of it destroys, in a block of its own, what it leaves beyond the label's
// objects - which [stmt.dcl]/3 makes a prefix of its own, checked here - ending its catches on the way, then joins it.
void Lowering::labelReached(const std::string &name, BlockId b) {
    labelScope_[name] = std::make_pair(live_.size(), handlerDepth_);
    for (std::size_t i = 0; i < pendingGotos_.size(); ) {
        const PendingGoto g = pendingGotos_[i];
        if (g.label != name) { i++; continue; }
        pendingGotos_.erase(pendingGotos_.begin() + static_cast<std::ptrdiff_t>(i));
        const std::size_t keep = live_.size(), depth = handlerLive_.size();
        if (keep > g.live.size() || depth > g.handlerLive.size()) outside("a goto into a scope it is not in");
        for (std::size_t k = 0; k < keep; k++) if (g.live[k].slot.v != live_[k].slot.v) outside("a goto into a scope it is not in");
        for (std::size_t k = 0; k < depth; k++) if (g.handlerLive[k] != handlerLive_[k]) outside("a goto into a scope it is not in");
        place(g.from);
        if (target_.microsoftNames() && depth < g.handlerLive.size()) { msGotoExit(g, b, keep, depth); continue; }
        std::size_t upper = g.live.size();
        for (std::size_t h = g.handlerLive.size(); h-- > depth; ) {
            for (std::size_t k = upper; k-- > g.handlerLive[h]; ) destroy(g.live[k]);
            endCatches(1);
            upper = g.handlerLive[h];
        }
        for (std::size_t k = upper; k-- > keep; ) destroy(g.live[k]);
        br(b);
    }
}

// A goto that went ahead of its label out of Microsoft handlers, filled where the label is placed: msLeave from the goto's
// objects and handlers, the last exit destroying down to the label's objects and joining it.
void Lowering::msGotoExit(const PendingGoto &g, BlockId label, std::size_t keep, std::size_t depth) {
    std::vector<Live> live = g.live;
    std::vector<std::size_t> handlers = g.handlerLive;
    std::vector<std::pair<BlockId, BlockId> > tries = g.msHandlers;
    live_.swap(live);
    handlerLive_.swap(handlers);
    msHandlers_.swap(tries);
    msLeave(handlerLive_.size() - depth, keep, label, std::vector<ValueId>(), live_.size());
    live_.swap(live);
    handlerLive_.swap(handlers);
    msHandlers_.swap(tries);
}

BlockId Lowering::labelBlock(const std::string &name) {
    std::map<std::string, BlockId>::const_iterator l = labels_.find(name);
    if (l != labels_.end()) return l->second;
    const BlockId b = newBlock();
    labels_[name] = b;
    return b;
}

void Lowering::returnStmt(sema::TypedId id) {
    const std::uint32_t n = count(id);
    const Type &rt = T(returns_);
    if (n == 0) {
        if (copiedReturn(rt)) { returnCopied(id, sema::TypedId()); return; }     // `return {};`: the braces hold no child
        // [dcl.init.list]/3: `return {};` of a scalar or a plain class is its zero (a bare `return` the parser refuses).
        if (scalar(rt) || rt.isNullPtr()) { leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, zeroOf(returns_))); return; }
        if (plainClass(rt)) {
            const ValueId slot = entryAlloca(tid(*rt.unqualified()), "$ret");
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
            at(z).k = rt.size(target_);
            const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, slot));
            leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, result(c)));
            return;
        }
        if (rt.isVoid()) { leaveHandlers(handlerDepth_, liveFloor_, returnBlock_); return; }
        // otherwise a class with a destructor or a constructor and its copy trivial: the braces' constructor, below
    }
    sema::ListBuilt own;
    const bool itself = n == 1 && tree_.node(child(id, 0)).type &&
                        tree_.node(child(id, 0)).type->unqualified() == rt.unqualified();
    if (rt.isStructOrUnion() && n != 0 && listBuilt_ && listBuilt_(tree_.node(id).syntax, own) && own.members &&
        (n != 1 || !own.defaults.empty() || !itself)) {
        // [stmt.return]/2 with [dcl.init.aggr]/2: an aggregate built member by member as recorded, in the caller's object
        // where it has a copy of its own, else in a slot of this frame the return copies out.
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = 0; i < n; i++) parts.push_back(child(id, i));
        const bool copied = copiedReturn(rt);
        const ValueId slot = copied ? sret_ : entryAlloca(tid(*rt.unqualified()), "$ret");
        openFull();
        aggregateBuilt(slot, *rt.unqualified(), parts, own);
        closeFull();
        const ValueId made = copied ? slot : result(add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, slot)));
        leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, made));
        return;
    }
    if (n == 1 && rt.isVoid()) {
        openFull();
        const Val v = expr(child(id, 0));
        closeFull();
        if (v.type.valid() && !T(v.type).isVoid()) broken("a return of a value from a void function");
        leaveHandlers(handlerDepth_, liveFloor_, returnBlock_);
        return;
    }
    if (n != 1) {
        // [stmt.return]/2 with [dcl.init.list]/3: `return { a, b };` of a class returned by its bytes - the braces'
        // constructor, the parser's record under the return's node, on a slot of this frame the return copies out.
        std::string symbol;
        TypeId sig;
        bool zero = false;
        const Type &cls = *rt.unqualified();
        // its bytes the caller's object: a destructor of a class whose copy is trivial runs there once
        const bool built = copiedReturn(rt) ? constructed_ && constructed_(cls.id()) && !cls.hasVirtualBase()
                                            : constructedClass(rt) || (rt.isStructOrUnion() && rt.isComplete() && cls.hasDestructor() &&
                                                                       constructed_ && constructed_(cls.id()) && !cls.hasVirtualBase() &&
                                                                       buildableLayout(cls, false, true) &&
                                                                       (handlerDepth_ == 0 || !target_.microsoftNames()));
        if (!rt.isStructOrUnion() || !built || !temporaryBuilt_ ||
            !temporaryBuilt_(tree_.node(id).syntax, symbol, sig, zero)) {
            if (n == 0) outside("a return with no value");
            outside("a return of " + std::to_string(n) + " parts");
        }
        if (copiedReturn(rt)) {     // a copy of its own: the braces' constructor builds the caller's object, never destroyed here
            openFull();
            constructFromList(sret_, symbol, sig, *rt.unqualified(), zero, id, 0);
            closeFull();
            leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, sret_));
            return;
        }
        const ValueId slot = entryAlloca(tid(*rt.unqualified()), "$ret");
        openFull();
        constructFromList(slot, symbol, sig, *rt.unqualified(), zero, id, 0);
        closeFull();
        const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, slot));
        leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, result(c)));
        return;
    }
    if (rt.isReference()) {
        // [stmt.return]/2 with [class.temporary]/4: the address taken, then the full expression's temporaries destroyed.
        openFull();
        Val a = lvalue(child(id, 0));
        closeFull();
        if (T(a.type).isStructOrUnion() && rt.referent()->isStructOrUnion() && T(a.type).unqualified() != rt.referent()->unqualified())
            a = baseSubobject(a, *rt.referent(), "a reference returned to another type");
        if (T(a.type).unqualified() != rt.referent()->unqualified()) outside("a reference returned to another type");
        if (T(a.type).isConst() && !rt.referent()->isConst()) outside("a reference that can write returned from a const");
        const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(rt.referent())), std::vector<ValueId>(1, a.v));
        leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, result(c)));
        return;
    }
    if (copiedReturn(rt)) { returnCopied(id, child(id, 0)); return; }
    if (rt.isStructOrUnion() && !plainClass(rt)) { returnConstructed(child(id, 0)); return; }
    if (rt.isStructOrUnion()) {
        const bool null = nullMemberFunction(child(id, 0), rt);     // `return 0;`
        if (!null && !objectNode(child(id, 0))) outside("a class returned from what is not an object");
        Val a = null ? zeroMemberFunction(rt) : object(child(id, 0));
        if (T(a.type).isStructOrUnion() && T(a.type).unqualified() != &rt) a = baseSubobject(a, rt, "a class returned from another type");
        if (T(a.type).unqualified() != &rt) outside("a class returned from another type");
        if (!live_.empty()) {
            // Its bytes saved, then the destructors: a destructor may write what `return *p;` names ([stmt.return]/3).
            if (target_.microsoftNames() && handlerDepth_ != 0) outside("a class returned while a local with a destructor is alive");
            const ValueId saved = entryAlloca(tid(rt), "$ret");
            copyObject(saved, a.v, rt);
            const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, saved));
            leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, result(c)));
            return;
        }
        const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, a.v));
        br(returnBlock_, std::vector<ValueId>(1, result(c)));
        return;
    }
    // [stmt.return]: the value computed, then its full expression's temporaries destroyed, then the scopes left.
    openFull();
    const Val v = exprTo(child(id, 0), returns_);
    closeFull();
    leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, v.v));
}

// A class with constructors and no copy of its own or destructor, returned as a plain one is - its bytes, which the
// walker's return copies out by the ABI's rule: so the parser builds no copy for its own local or for `T(...)`.
bool Lowering::bytesReturned(const Type &t) const {
    return t.isStructOrUnion() && t.isComplete() && constructedClass(t) && !t.unqualified()->nonTrivialCopy();
}

// The forms the parser elides for such a class - a local of the function, a temporary the return builds - and any other
// object of it, a call's result among them (a slot of this frame, by the same ABI rule): its bytes copied out from there.
void Lowering::returnConstructed(sema::TypedId value) {
    const Type &rt = T(returns_);
    if (destroyedReturned(rt)) { returnDestroyed(value); return; }
    const bool beside = !live_.empty() || handlerDepth_ != 0;     // its bytes saved, then the destructors and handlers left
    while (syn(value).kind == syntax::Kind::Paren && count(value) == 1) value = child(value, 0);
    Val a;
    ValueId made;
    openFull();     // the value's temporaries die before the return copies its bytes out of a slot of this frame
    if (constructedTemporary(value) || recordedTemporaryNode(value)) {
        a = temporary(value);
    } else if (convertedTemporary(value, rt, false, made)) {
        a = Val(made, tid(*rt.unqualified()));     // [stmt.return]/2: `return it;` into a const_iterator, through its constructor
    } else if (classConditionalNode(value)) {
        a = conditionalObject(value);   // [expr.cond]/6: the chosen arm's object, its bytes copied out as any other's
    } else if ((syn(value).kind == syntax::Kind::Call || operatorCalls(value)) && isLvalueNode(value)) {
        a = lvalue(value);      // a call's result: the slot of this frame the callee built into, or the object it names
    } else if (!(syn(value).kind == syntax::Kind::Name && tree_.node(value).decl.valid() &&
                 locals_.find(tree_.node(value).decl.v) != locals_.end()) && isLvalueNode(value)) {
        a = lvalue(value);      // `*this`, a member, an element, a global: an object whose bytes the return copies out
    } else {
        const sema::TypedNode &n = tree_.node(value);
        if (syn(value).kind != syntax::Kind::Name || !n.decl.valid() || locals_.find(n.decl.v) == locals_.end())
            outside("a constructed class returned from what is neither a local nor a temporary");
        a = nameAddress(value);     // a local, or the object a reference local names
    }
    closeFull();
    // [class.copy]/12 with [conv.ptr]/3: a derived object's base subobject is what is returned - its bytes.
    if (T(a.type).isStructOrUnion() && T(a.type).unqualified() != rt.unqualified())
        a = baseSubobject(a, rt, "a constructed class returned from another type");
    if (T(a.type).unqualified() != rt.unqualified()) outside("a constructed class returned from another type");
    if (beside) {
        const ValueId saved = entryAlloca(tid(*rt.unqualified()), "$ret");
        copyObject(saved, a.v, *rt.unqualified());
        a = Val(saved, tid(*rt.unqualified()));
    }
    const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, a.v));
    if (beside) leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, result(c)));
    else br(returnBlock_, std::vector<ValueId>(1, result(c)));
}

// A class with a destructor and no copy of its own, returned as the parser returns it: its bytes, copied out by the ABI's
// rule, the source not destroyed where the parser elides it - a local it built, a temporary it released.
bool Lowering::destroyedReturned(const Type &t) const {
    return builtClass(t) && t.unqualified()->hasDestructor() && !t.unqualified()->nonTrivialCopy() && !t.unqualified()->polymorphic();
}

// [class.copy]/31 as the parser takes it: a local this function built keeps its bytes for the `ret` and every other object
// alive is destroyed; `T(...)` is built in a slot no scope destroys; any other object's bytes are saved before the
// destructors run. A parameter, a call's result and a handler's way out stay the walker's.
void Lowering::returnDestroyed(sema::TypedId value) {
    const Type &rt = T(returns_);
    if (handlerDepth_ != 0 && target_.microsoftNames()) outside("a class with a destructor returned inside a handler");
    while (syn(value).kind == syntax::Kind::Paren && count(value) == 1) value = child(value, 0);
    const sema::TypedNode &n = tree_.node(value);
    ValueId at0, kept;
    std::uint32_t from = 1;
    if (syn(value).kind == syntax::Kind::Name && n.decl.valid() && locals_.find(n.decl.v) != locals_.end()) {
        const std::pair<ValueId, TypeId> &l = locals_.find(n.decl.v)->second;
        if (T(l.second).unqualified() != rt.unqualified()) outside("a class with a destructor returned from another type");
        for (std::size_t k = liveFloor_; k < live_.size(); k++)
            if (live_[k].slot.v == l.first.v) kept = l.first;
        if (!kept.valid()) outside("a class with a destructor returned from a local no scope destroys");
        at0 = kept;
    } else if (temporaryShape(value, from)) {
        std::string symbol;
        TypeId sig;
        bool zero = false;
        if (!temporaryBuilt_(n.syntax, symbol, sig, zero)) outside("a class with a destructor returned from a temporary no constructor built");
        if (T(TypeTable::id(n.type)).unqualified() != rt.unqualified()) outside("a class with a destructor returned from another type");
        at0 = entryAlloca(tid(*rt.unqualified()), "$tmp");
        construct(at0, symbol, sig, *rt.unqualified(), zero, value, from);
    } else if (syn(value).kind != syntax::Kind::Call && !operatorCalls(value) && isLvalueNode(value)) {
        const Val a = lvalue(value);
        if (T(a.type).unqualified() != rt.unqualified()) outside("a class with a destructor returned from another type");
        at0 = entryAlloca(tid(*rt.unqualified()), "$ret");
        copyObject(at0, a.v, *rt.unqualified());
    } else {
        outside("a class with a destructor returned from what is neither a local, a temporary nor an object");
    }
    if (handlerDepth_ == 0) {
        for (std::size_t k = live_.size(); k-- > liveFloor_; )
            if (live_[k].slot.v != kept.v) destroyWhen(live_[k]);
    }
    const InstId c = add(Op::Bitcast, tid(*types_.pointerTo(&rt)), std::vector<ValueId>(1, at0));
    if (handlerDepth_ == 0) { br(returnBlock_, std::vector<ValueId>(1, result(c))); return; }
    const ValueId elided = elidedSlot_;
    elidedSlot_ = kept;     // every other object alive is destroyed, and the handlers left ([except.handle]/7)
    leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, result(c)));
    elidedSlot_ = elided;
}

// A class with a copy or move constructor of its own: the parser builds the caller's object through the hidden
// pointer (buildReturned), and the lowering does what it recorded for each `return`.
bool Lowering::copiedReturn(const Type &t) const {
    return t.isStructOrUnion() && t.isComplete() && t.unqualified()->nonTrivialCopy();
}

// The named return value is built where it is declared, by its constructor, into the caller's object: builtLocal
// again, over the result pointer - its guard destroys it on every way out but the `return` that names it.
void Lowering::namedReturnLocal(sema::TypedId var, ValueId slot, const Type &t) {
    const Type &c = *t.unqualified();
    const sema::TypedNode &v = tree_.node(var);
    if (tree_.resolution(var).what != sema::Resolution::Call && slot.v == sret_.v && convertedLocal(var, c, slot, true)) {
        // built through the result pointer by the initialiser's conversion function
    } else if (tree_.resolution(var).what != sema::Resolution::Call) {
        // `T r = f();` with f's result built in r ([class.copy]/31): the callee builds through this function's result pointer.
        if (!elidedLocal(var) || slot.v != sret_.v) outside("a named return value built by no constructor");
        openFull();
        sema::TypedId e = child(var, 0);
        while (syn(e).kind == syntax::Kind::Comma && count(e) == 2) { expr(child(e, 0)); e = child(e, 1); }
        intoSret_ = true;
        const Val r = syn(e).kind == syntax::Kind::Call ? call(e) : operatorCall(e);
        intoSret_ = false;
        if (!r.type.valid() || !T(r.type).isPointer() || T(r.type).pointee()->unqualified() != &c)
            outside("a named return value built in place by a call of another type");
        closeFull();
    } else {
        std::string symbol;
        TypeId sig;
        bool defaulted = false, zeroed = false;
        if (!localBuilt_ || !localBuilt_(v.syntax, symbol, sig, defaulted, zeroed)) outside("a named return value built by no constructor the parser recorded");
        const Type &ft = T(sig);
        // As builtLocal: the defaults are the `var` node's last parts, braces reach a constructor as parentheses do.
        TypeId listParam;
        std::uint32_t listed = 0;
        if ((defaulted && v.count + 1 != ft.params().size()) ||
            (v.initForm == 2 && (ft.params().size() != v.count + 1 || (localList_ && localList_(v.syntax, listParam, listed)))))
            outside("a named return value built with defaults, zeroed or from a braced list");
        if (ft.params().empty() || ft.params()[0]->pointee()->unqualified() != &c) outside("a named return value's constructor of another class");
        if (zeroed) {
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
            at(z).k = c.size(target_);
        }
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, slot))));
        openFull();     // [class.temporary]/4: the arguments' temporaries die at the declarator's end, before it is alive
        if (v.count != 0) arguments(var, 0, ft, 1, false, ops);
        else if (ft.params().size() != 1) outside("a named return value's default constructor of parameters");
        directCall(symbol, sig, ops);
        closeFull();
    }
    if (!c.hasDestructor()) return;
    if (handlerDepth_ != 0 && target_.microsoftNames()) outside("a named return value inside a handler");
    const std::string dtor = destructor_ ? destructor_(c.id()) : std::string();
    if (dtor.empty()) outside("a named return value whose destructor the parser recorded none for");
    guard(slot, c, dtor);
}

// The forms buildReturned records: the named return value, already the caller's object; a temporary `T(...)` built
// there; and any other object copied there by the constructor it chose - then the destructors every return runs.
void Lowering::returnCopied(sema::TypedId id, sema::TypedId value) {
    const Type &rt = T(returns_);
    int form = 0;
    std::string symbol;
    TypeId sig;
    if (!returnBuilt_ || !returnBuilt_(tree_.node(id).syntax, form, symbol, sig)) outside("a class with a copy of its own returned with no record of how");
    while (value.valid() && syn(value).kind == syntax::Kind::Paren && count(value) == 1) value = child(value, 0);
    if (!value.valid() && form == 4) {
        // `return {};` of a class value-initialised by its constructor, the temporary's record: built in the caller's object.
        std::string ctor;
        TypeId csig;
        bool zero = false;
        if (temporaryBuilt_ && temporaryBuilt_(tree_.node(id).syntax, ctor, csig, zero) && T(csig).isFunction() && T(csig).params().size() == 1) {
            openFull();
            construct(sret_, ctor, csig, rt, zero, id, 0);
            closeFull();
            leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, sret_));
            return;
        }
    }
    if (!value.valid() && form != 3) outside("a return with no value");
    if (form == 1) {
        const sema::TypedNode &n = tree_.node(value);
        if (syn(value).kind != syntax::Kind::Name || !n.decl.valid() || locals_.find(n.decl.v) == locals_.end() ||
            locals_.find(n.decl.v)->second.first.v != sret_.v)
            broken("a named return value that is not the recorded local");
        elidedSlot_ = sret_;
        leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, sret_));
        elidedSlot_ = ValueId();
        return;
    } else if (form == 3) {
        // Built in the caller's object and never destroyed here, so a destructor is no bar, as it is for a temporary of the frame.
        bool zero = false;
        std::uint32_t from = 1;
        openFull();     // [stmt.return]/2: the arguments' temporaries die once the caller's object is built
        if (!value.valid()) {
            // [dcl.init.list]/3: `return {};` value-initialises the caller's object by the default constructor recorded.
            const Type &ft = sig.valid() ? T(sig) : rt;
            if (!ft.isFunction() || ft.params().empty() || ft.params()[0]->pointee()->unqualified() != rt.unqualified())
                outside("a return with no value");
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, sret_))));
            if (ft.params().size() != 1) {     // [dcl.fct.default]/9: a constructor of defaults, as the parser completed it
                const sema::TypedId d = memberDefault_ ? memberDefault_(key_, "^$ret:" + std::to_string(syn(id).loc)) : sema::TypedId();
                if (!d.valid()) outside("a return with no value");
                std::vector<sema::TypedId> args;
                for (std::uint32_t i = 0; i < count(d); i++) args.push_back(child(d, i));
                argumentList(ft, 1, false, args, false, ops);
            }
            directCall(symbol, msFlagged(symbol, sig, ops, 1), ops);
        } else if (temporaryShape(value, from)) {
            if (!temporaryBuilt_(tree_.node(value).syntax, symbol, sig, zero)) broken("a return's temporary the parser recorded no constructor for");
            construct(sret_, symbol, sig, rt, zero, value, from);
        } else {
            // [stmt.return]/2 by [class.conv.ctor]: the converting constructor the return recorded, the value its one argument.
            const Type &ft = sig.valid() ? T(sig) : rt;
            if (!ft.isFunction() || ft.params().size() != 2 || ft.params()[0]->pointee()->unqualified() != rt.unqualified() ||
                tree_.node(value).type == nullptr || tree_.node(value).type->unqualified() == rt.unqualified())
                broken("a return's temporary the parser recorded no constructor for");
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, sret_))));
            argumentList(ft, 1, false, std::vector<sema::TypedId>(1, value), false, ops);
            const TypeId called = msFlagged(symbol, sig, ops, 1);
            directCall(symbol, called, ops);
        }
        closeFull();
    } else if (form == 4) {
        ValueId built;
        Val a;
        openFull();     // [stmt.return]/2: the copy's operand's temporaries die after it, before the locals do
        if (polymorphicTemporary(value, built)) a = Val(built, TypeTable::id(tree_.node(value).type->unqualified()));
        else if (!classObjectNode(value)) outside("a class copied on return from what is not an object");
        else a = classObject(value);
        if (T(a.type).unqualified() != rt.unqualified()) outside("a class copied on return from another type");
        const Type &ft = T(sig);
        if (!ft.isFunction() || ft.params().size() != 2 || !ft.params()[1]->isReference() ||
            ft.params()[0]->pointee()->unqualified() != rt.unqualified())
            outside("a return's copy constructor of another shape");
        std::vector<ValueId> ops;
        ops.push_back(result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, sret_))));
        ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(ft.params()[1]->referent())), std::vector<ValueId>(1, a.v))));
        directCall(symbol, sig, ops);
        closeFull();
    } else if (form == 2) {
        // `return f();`: the callee builds the caller's object through this function's own result pointer.
        if (syn(value).kind != syntax::Kind::Call && !operatorCalls(value)) outside("a return built in place by what is not a call");
        openFull();
        intoSret_ = true;
        const Val v = syn(value).kind == syntax::Kind::Call ? call(value) : operatorCall(value);
        intoSret_ = false;
        if (!v.type.valid() || !T(v.type).isPointer() || T(v.type).pointee()->unqualified() != rt.unqualified())
            outside("a return built in place by a call of another type");
        closeFull();
    } else {
        broken("a class with a copy of its own returned by a form not recorded");
    }
    leaveHandlers(handlerDepth_, liveFloor_, returnBlock_, std::vector<ValueId>(1, sret_));
}

// [stmt.select]/2: a condition, or a declaration whose variable's value is the condition - declared where the test
// runs, so a `while` declares it again each turn. Only a scalar's value is converted to bool here.
Lowering::Val Lowering::condition(sema::TypedId id) {
    if (syn(id).kind != syntax::Kind::DeclStmt) {
        openFull();
        const Val c = truth(tested(id));
        closeFull();
        return c;
    }
    return declaredCondition(id, true);
}

// A condition's declaration, its variable read back - tested as a bool, or (a switch's) its value as it is.
Lowering::Val Lowering::declaredCondition(sema::TypedId id, bool test) {
    if (count(id) != 1 || syn(child(id, 0)).kind != syntax::Kind::Var) outside("a condition declaring more than one name");
    const sema::TypedId var = child(id, 0);
    const TypeId t = TypeTable::id(tree_.node(var).type);
    // A reference's value is its referent's: `if (auto &&e = i)` tests i.
    const TypeId v = t.valid() && T(t).isReference() ? tid(*T(t).referent()) : t;
    // A class declared is read by its conversion function, [stmt.select]/4 - the parser's record is on the `decl` node.
    sema::Resolution conv;
    const bool byConversion = v.valid() && T(v).isStructOrUnion() && conversionCall_ && conversionCall_(tree_.node(id).syntax, conv) &&
                              conv.what == sema::Resolution::Call && !conv.symbol.empty() && conv.hasThis && !conv.indirect &&
                              conv.vslot < 0 && conv.type.valid() && T(conv.type).isFunction() && T(conv.type).params().size() == 1 &&
                              T(conv.type).params()[0]->isPointer() && T(conv.type).params()[0]->pointee()->isStructOrUnion();
    if (!v.valid() || !(scalar(T(v)) || (byConversion && test))) outside("a condition declaring what is not a scalar");
    declaration(id);      // the object lives to the statement's end, which closes the scope it is declared in
    const std::map<std::uint32_t, std::pair<ValueId, TypeId> >::const_iterator l = locals_.find(tree_.node(var).syntax.v);
    if (l == locals_.end()) outside("a condition's variable the lowering did not declare");
    const ValueId where = v.v == t.v ? l->second.first : load(l->second.first, tid(*types_.pointerTo(&T(v))));
    openFull();
    const Val c = !test ? readOf(where, v) : byConversion ? truth(convertedObject(Val(where, v), conv)) : truth(readOf(where, v));
    closeFull();
    return c;
}

// A `for` keeps its parts in order and leaves an empty one out; which ones it has the parser records on the node
// (8 says it did - a range-based `for` is not recorded, being a rewrite of its own).
void Lowering::forStmt(sema::TypedId id) {
    const std::uint32_t n = count(id);
    const int parts = tree_.node(id).forParts;
    if (!(parts & 8)) { rangeForStmt(id); return; }
    const std::uint32_t want = 1 + ((parts & 1) ? 1 : 0) + ((parts & 2) ? 1 : 0) + ((parts & 4) ? 1 : 0);
    if (n != want) broken("a for whose parts the record and the syntax disagree about");
    std::uint32_t at = 0;
    const std::size_t scope = live_.size();      // [stmt.for]/1: the init's objects live to the loop's end
    markBlock(id, kBlockOpens);
    if (parts & 1) {
        const sema::TypedId init = child(id, at++);
        if (syn(init).kind == syntax::Kind::DeclStmt) { mark(init); declaration(init); }
        else { openFull(); expr(init); closeFull(); }
    }
    const sema::TypedId condNode = (parts & 2) ? child(id, at++) : sema::TypedId();
    const sema::TypedId stepNode = (parts & 4) ? child(id, at++) : sema::TypedId();
    const BlockId cond = newBlock(), body = newBlock(), step = newBlock(), exit = newBlock();
    br(cond);
    place(cond);
    if (condNode.valid()) {
        mark(id);       // the walker's: the `for`'s line again at its condition and at its step
        const Val c = condition(condNode);      // a declaration made afresh each turn, as a `while`'s is
        condbr(c.v, body, exit);
    } else {
        br(body);
    }
    place(body);
    loops_.push_back(Loop{ exit, step, handlerDepth_, live_.size() });
    scopedStmt(child(id, n - 1));
    loops_.pop_back();
    br(step);
    place(step);
    if (stepNode.valid()) { mark(id); openFull(); expr(stepNode); closeFull(); }
    br(cond);
    place(exit);
    closeScope(scope);
    markBlock(id, kBlockCloses);
}

// [stmt.ranged]/1 for a class range whose iterators are pointers, as the parser rewrote it: `begin` or `end` - its member
// on the range's address, or the free function given the range - called once, by the record the parser made of it.
ValueId Lowering::rangeEnd(const sema::Resolution &r, Val range, TypeId &iter) {
    if (r.what != sema::Resolution::Call || r.indirect || r.symbol.empty() || !r.type.valid() || !T(r.type).isFunction())
        outside("a range-based for whose begin or end is not a direct call");
    const Type &ft = T(r.type), &cls = *T(range.type).unqualified();
    if (ft.isVariadicFn() || ft.params().size() != 1 || !ft.returns()->isPointer()) outside("a range-based for's begin or end of another shape");
    const Type &p = *ft.params()[0];
    TypeId to;
    if (r.hasThis ? p.isPointer() : p.isReference()) to = tid(r.hasThis ? *p.pointee() : *p.referent());
    if (!to.valid() || (T(to).unqualified() != &cls && !derivesFrom(cls, *T(to).unqualified())) || (T(range.type).isConst() && !T(to).isConst()))
        outside("a range-based for's begin or end taking another type");
    CallInfo info;
    info.symbol = r.symbol;
    info.signature = r.type;
    info.hasThis = r.hasThis;
    info.namedArgs = 1;
    const std::uint32_t callIndex = static_cast<std::uint32_t>(F().calls.size());
    F().calls.push_back(info);
    const TypeId rt = tid(*ft.returns()->unqualified());
    const ValueId self = T(to).unqualified() == &cls
        ? result(add(Op::Bitcast, types_.pointerTo(to), std::vector<ValueId>(1, range.v)))
        : toBase(Val(range.v, tid(*types_.pointerTo(&T(range.type)))), tid(*types_.pointerTo(&T(to)))).v;
    const InstId c = callOrInvoke(rt, std::vector<ValueId>(1, self));
    at(c).call = callIndex;
    if (iter.valid() && iter.v != rt.v) outside("a range-based for whose begin and end differ in type");
    iter = rt;
    return result(c);
}

// [stmt.ranged]/1, the parser's rewrite: `__b` walks from the first element to one past the last - an array's, a braced
// range's backing array's, or what a class range's `begin` and `end` hand back - the range read once, and the variable
// takes `*__b` - or binds it - each turn. A class range with class iterators, or a range not an object, stays outside.
void Lowering::rangeForStmt(sema::TypedId id) {
    if (count(id) != 3 || syn(child(id, 1)).kind != syntax::Kind::Var) outside("a range-based for of other parts");
    const sema::TypedId range = child(id, 0), var = child(id, 1);
    const TypeId rid = TypeTable::id(tree_.node(range).type), vid = TypeTable::id(tree_.node(var).type);
    sema::Resolution rb, re;
    std::vector<sema::Resolution> ops3;      // a class iterator's `!=`, `*` and `++`
    const bool braced = syn(range).kind == syntax::Kind::Other && text(range) == "{}";     // an initializer_list's braces
    const bool calls = (braced || (rid.valid() && T(rid).unqualified()->isStructOrUnion())) && rangeCalls_ &&
                       rangeCalls_(tree_.node(id).syntax, rb, re, ops3);
    if (!calls && (!rid.valid() || !T(rid).isArray() || T(rid).length() <= 0)) outside("a range-based for over what is not an array");
    // A class range that is a temporary - a call's result, `T(...)` - lives to the loop's end, [class.temporary]/5.
    const bool temporary = calls && !braced && !isLvalueNode(range) && classObjectNode(range);
    if (!braced && !isLvalueNode(range) && !temporary) outside("a range-based for over what is not an object");
    TypeId iter;
    // [stmt.ranged]/1 with a class iterator: copied by its bytes, walked by its own `!=`, `*` and `++` the parser recorded.
    const bool classIter = calls && rb.type.valid() && T(rb.type).isFunction() && T(rb.type).returns()->isStructOrUnion() && ops3.size() == 3;
    if (calls) {
        if (rb.type.valid() && T(rb.type).isFunction() && (T(rb.type).returns()->isPointer() || classIter))
            iter = tid(*T(rb.type).returns()->unqualified());
        if (!iter.valid()) broken("a range-based for whose begin is neither a pointer nor a plain class with its operators recorded");
    }
    const TypeId gives = classIter && ops3[1].type.valid() && T(ops3[1].type).isFunction() ? tid(*T(ops3[1].type).returns()) : TypeId();
    if (classIter && (!gives.valid() || !(T(gives).isReference() || scalar(T(gives)))))
        outside("a range-based for whose iterator's '*' gives no reference or scalar");
    const bool byValue = classIter && !T(gives).isReference();      // `*__b` a scalar value rather than an element
    const Type &elem = classIter ? (byValue ? T(gives) : *T(gives).referent()) : calls ? *T(iter).pointee() : *T(rid).pointee();
    if (!vid.valid() || !elem.isComplete() || (!calls && !scalar(elem) && !plainClass(elem) && !T(vid).isReference()))
        outside("a range-based for over an array of '" + elem.describe() + "'");
    const Type &vt = T(vid);
    // The variable: a reference to the element, a scalar converted from it, or a class whose copy is its bytes.
    const bool copied = (plainClass(vt) || (bytesReturned(vt) && !vt.unqualified()->polymorphic())) && vt.unqualified() == elem.unqualified();
    // Or a class of its bytes a converting constructor makes from the element each turn, as the parser recorded it.
    std::string convSym;
    TypeId convSig;
    const bool converted = !vt.isReference() && !copied && !byValue && vt.isStructOrUnion() && !vt.hasDestructor() &&
                           !vt.nonTrivialCopy() && convertedBuilt_ && convertedBuilt_(tree_.node(var).syntax, convSym, convSig) &&
                           T(convSig).params().size() == 2 && T(convSig).params()[1]->isReference() &&
                           T(convSig).params()[1]->referent()->unqualified() == elem.unqualified();
    TypeId slotType;
    if (vt.isReference()) {
        if (byValue || vt.referent()->unqualified() != elem.unqualified() || (elem.isConst() && !vt.referent()->isConst()))
            outside("a range-based for's reference of another type");
        slotType = tid(*types_.pointerTo(vt.referent()));
    } else if (copied || converted) {
        slotType = tid(*vt.unqualified());
    } else {
        if (!scalar(vt) || !scalar(elem))
            outside("a range-based for's variable of type '" + vt.describe() + "'");
        slotType = vid;
    }
    const std::size_t scope = live_.size();
    Val first;
    ValueId past;
    if (braced) {
        first = bracedRange(range, *elem.unqualified(), iter, scope);
        const InstId e = add(Op::Gep, iter, std::vector<ValueId>(1, first.v));
        at(e).k = static_cast<long long>(count(range)) * elem.size(target_);
        past = result(e);
    } else if (calls) {
        // The temporary's full expression is left open into the loop's scope, whose end destroys what it built.
        if (temporary) openFull();
        // An lvalue range's temporaries end with `auto &&__range = init;`, before the loop ([stmt.ranged]/1, [class.temporary]/4).
        const bool member = !temporary && temporaryUnderMembers(range).valid();     // `W().l`: the W kept to the loop's end
        if (!temporary && !member) openFull();
        sema::TypedId bare = range;
        while (syn(bare).kind == syntax::Kind::Paren && count(bare) == 1) bare = child(bare, 0);
        // Or, the range a conditional ([expr.cond]/6): each arm's object, under the arm's flag.
        std::vector<ValueId> kept;
        std::vector<ValueId> *const was = armSlots_;
        if (temporary && classConditionalNode(bare)) armSlots_ = &kept;
        const Val object = temporary ? classObject(range) : member ? extendedMember(range) : lvalue(range);
        armSlots_ = was;
        if (!temporary && !member) closeFull();
        // What it keeps to the loop's end is the range alone - the last object of its class built, which has a destructor.
        const Type &rc = *T(object.type).unqualified();
        if (temporary && !classConditionalNode(bare) && live_.size() > scope && T(live_.back().cls).unqualified() == &rc
            && !live_.back().built.valid() && !live_.back().when.valid())
            kept.push_back(live_.back().slot);
        if (temporary) keepFull(kept, rc.hasDestructor());
        if (classIter) {
            first = iteratorCall(rb, std::vector<Val>(1, object), iter);
            past = iteratorCall(re, std::vector<Val>(1, object), iter).v;
        } else {
            TypeId same = iter;
            first = Val(rangeEnd(rb, object, same), iter);
            past = rangeEnd(re, object, same);
        }
    } else {
        first = decay(lvalue(range));
        const InstId e = add(Op::Gep, first.type, std::vector<ValueId>(1, first.v));
        at(e).k = T(rid).length() * elem.size(target_);
        past = result(e);
    }
    const ValueId cursor = classIter ? ValueId() : entryAlloca(first.type, "$range");
    if (!classIter) store(cursor, first.v);
    const ValueId slot = entryAlloca(slotType, text(var));
    locals_[tree_.node(var).syntax.v] = std::make_pair(slot, vid);
    const BlockId cond = newBlock(), body = newBlock(), step = newBlock(), exit = newBlock();
    br(cond);
    place(cond);
    const Val bIt(first.v, iter), eIt(past, iter);
    if (classIter) {
        std::vector<Val> both(1, bIt);
        both.push_back(eIt);
        condbr(truth(iteratorCall(ops3[0], both, TypeId())).v, body, exit);
    } else {
        std::vector<ValueId> ops;
        ops.push_back(load(cursor, first.type));
        ops.push_back(past);
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), ops);
        at(c).cc = Cmp::Ne;
        condbr(result(c), body, exit);
    }
    place(body);
    const Val got = classIter ? iteratorCall(ops3[1], std::vector<Val>(1, bIt), TypeId()) : Val(load(cursor, first.type), first.type);
    const ValueId here = got.v;
    if (vt.isReference()) store(slot, result(add(Op::Bitcast, slotType, std::vector<ValueId>(1, here))));
    else if (copied) copyObject(slot, here, T(slotType));
    else if (converted) {
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(convSig).params()[0]), std::vector<ValueId>(1, slot))));
        ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(T(convSig).params()[1]->referent())), std::vector<ValueId>(1, here))));
        directCall(convSym, msFlagged(convSym, convSig, ops, 1), ops);
    } else store(slot, convert(byValue ? got : readOf(here, tid(elem)), slotType).v);
    loops_.push_back(Loop{ exit, step, handlerDepth_, live_.size() });
    scopedStmt(child(id, 2));
    loops_.pop_back();
    br(step);
    place(step);
    if (classIter) {
        iteratorCall(ops3[2], std::vector<Val>(1, bIt), TypeId());
    } else {
        const InstId next = add(Op::Gep, first.type, std::vector<ValueId>(1, load(cursor, first.type)));
        at(next).k = elem.size(target_);
        store(cursor, result(next));
    }
    br(cond);
    place(exit);
    closeScope(scope);
}

// A braced range, the initializer_list [stmt.ranged]/1 binds: its backing array of `e` under a full expression left open
// into the loop's scope (live_ from `scope`), whose end destroys the elements - refused where it builds anything else.
Lowering::Val Lowering::bracedRange(sema::TypedId range, const Type &e, TypeId iter, std::size_t scope) {
    std::vector<sema::TypedId> elems;
    for (std::uint32_t i = 0; i < count(range); i++) elems.push_back(child(range, i));
    sema::ListBuilt lb;
    if (listBuilt_) listBuilt_(tree_.node(range).syntax, lb);
    openFull();
    const ValueId base = backingArray(elems, e, lb);
    for (std::size_t i = scope; i < live_.size(); i++)
        if (T(live_[i].cls).unqualified() != &e || live_[i].built.valid() || live_[i].when.valid())
            outside("a range-based for whose braced range builds more than its elements");
    full_.pop_back();
    return Val(result(add(Op::Bitcast, iter, std::vector<ValueId>(1, base))), iter);
}

// One of a class-iterator range-for's calls the parser recorded - begin or end on the range, or the iterator's `!=`, `*`,
// `++` - each object given by its address, as `this` or a reference parameter of exactly its class; `cls` a class result,
// built in a slot of the loop's scope that destroys it, with a destructor, at the loop's end and on unwinding.
Lowering::Val Lowering::iteratorCall(const sema::Resolution &r, const std::vector<Val> &objects, TypeId cls) {
    if (r.what != sema::Resolution::Call || r.indirect || r.symbol.empty() || r.vslot >= 0 || !r.type.valid() || !T(r.type).isFunction())
        outside("a range-based for's iterator call that is not a direct call");
    const Type &ft = T(r.type);
    if (ft.isVariadicFn() || ft.params().size() != objects.size()) outside("a range-based for's iterator call of another shape");
    if (cls.valid() && ft.returns()->unqualified() != T(cls).unqualified()) outside("a range-based for whose begin and end differ in type");
    std::vector<ValueId> ops;
    for (std::size_t k = 0; k < objects.size(); k++) {
        const Type &p = *ft.params()[k], &o = T(objects[k].type);
        const TypeId to = p.isPointer() && (k == 0 && r.hasThis) ? tid(*p.pointee()) : p.isReference() ? tid(*p.referent()) : TypeId();
        if (!to.valid() || T(to).unqualified() != o.unqualified() || (o.isConst() && !T(to).isConst()))
            outside("a range-based for's iterator call on another class");
        ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&T(to))), std::vector<ValueId>(1, objects[k].v))));
    }
    CallInfo info;
    info.symbol = r.symbol;
    info.hasThis = r.hasThis;
    if (!cls.valid()) return callTail(r.type, info, ops, ops.size(), std::vector<sema::TypedId>(), false);
    const Type &c = *T(cls).unqualified();
    const ValueId slot = entryAlloca(tid(c), "$iterator");
    intoNow_ = static_cast<int>(F().frame.size() - 1);
    callTail(r.type, info, ops, ops.size(), std::vector<sema::TypedId>(), false);
    if (c.hasDestructor()) {
        const std::string dtor = destructor_ ? destructor_(c.id()) : std::string();
        if (dtor.empty()) broken("a range-based for's iterator whose destructor the parser recorded none for");
        guard(slot, c, dtor);
    }
    return Val(slot, tid(c));
}

void Lowering::switchStmt(sema::TypedId id) {
    if (count(id) != 2) outside("a switch of " + std::to_string(count(id)) + " parts");
    Val c = syn(child(id, 0)).kind == syntax::Kind::DeclStmt ? declaredCondition(child(id, 0), false) : decay(expr(child(id, 0)));
    if (!T(c.type).isInteger()) outside("a switch on what is not an integer");
    c = convert(c, promoted(c.type));
    const BlockId head = cur_, exit = newBlock();
    const BlockId body = newBlock();
    SwitchCtx ctx;
    ctx.brk = exit;
    switches_.push_back(ctx);
    loops_.push_back(Loop{ exit, BlockId(), handlerDepth_, live_.size() });
    place(body);
    stmt(child(id, 1));
    br(exit);
    loops_.pop_back();
    const SwitchCtx done = switches_.back();
    switches_.pop_back();
    place(head);
    const InstId sw = add(Op::Switch, TypeId(), std::vector<ValueId>(1, c.v));
    Succ d;
    d.block = done.deflt.valid() ? done.deflt : exit;
    at(sw).succ.push_back(d);
    for (std::size_t i = 0; i < done.values.size(); i++) {
        Succ s;
        s.block = done.targets[i];
        at(sw).succ.push_back(s);
        at(sw).cases.push_back(normalise(done.values[i], T(c.type), target_));
    }
    at(sw).k = static_cast<long long>(done.values.size());
    // The body's first block is reached only through a label; the walker's switch body is the same.
    (void)body;
    place(exit);
}

// A declaration: each `var` an alloca of its declared type, its initialiser stored; a reference's alloca holds the
// address it binds; an array of scalars is filled from its flat list and zeroed past it.
void Lowering::declaration(sema::TypedId id) {
    for (std::uint32_t i = 0; i < count(id); i++) {
        const sema::TypedId var = child(id, i);
        if (syn(var).kind != syntax::Kind::Var) continue;
        const sema::TypedNode &v = tree_.node(var);
        if (v.type == nullptr) outside("a var not typed");
        const sema::Resolution &r = tree_.resolution(var);
        if (r.what == sema::Resolution::Local && !r.symbol.empty()) {
            // [stmt.dcl]/4: a static local is the global the parser laid down, its address taken where it is named;
            // one built at run time under a guard, a thread_local and a reference stay outside.
            const bool tls = r.isThreadLocal || threadLocalGlobal(r.symbol);
            if (tls && v.type->isReference()) outside("a thread_local reference");
            if (v.type->isReference() && !referable(*v.type->referent()) && !v.type->referent()->isFunction()) outside("a static reference to '" + v.type->referent()->describe() + "'");
            if (!guarded_) outside("a static local built at run time");
            if (guarded_(r.symbol) && tls) { threadStatic(var, r.symbol); continue; }
            if (guarded_(r.symbol)) { guardedStatic(var, r.symbol); continue; }
            if (v.type->isStructOrUnion() && v.type->unqualified()->hasDestructor()) outside("a static local with a destructor");
            staticLocals_[v.syntax.v] = std::make_pair(r.symbol, tid(*v.type));
            continue;
        }
        const Type &t = *v.type;
        TypeId slotType;
        if (t.isReference()) {
            if (!referable(*t.referent()) && !t.referent()->isFunction()) outside("a reference to '" + t.referent()->describe() + "'");
            slotType = tid(*types_.pointerTo(t.referent()));
        } else if (t.isArray()) {
            long long elems = 0;
            // Scalars, or plain classes left as they are or zeroed (a va_list is one): either is its bytes.
            TypeId e = tid(*t.pointee());
            while (T(e).isArray() && T(e).length() > 0) e = tid(*T(e).pointee());
            if (!builtArray(t, elems, true).valid() &&
                (!T(e).isComplete() || !(scalar(T(e)) || plainClass(T(e))) || T(e).isArray() || t.length() <= 0))
                outside("an array of '" + t.pointee()->describe() + "'");
            slotType = tid(t);
        } else if (plainClass(t) || builtClass(t) || heldClass(t)) {
            slotType = tid(*t.unqualified());
        } else {
            if (!scalar(t) && !t.isNullPtr()) outside("a local of type '" + t.describe() + "'");
            slotType = tid(t);
        }
        // nrvoCandidate's local is built in the caller's object: alive as any local - its scope's end, a jump out and a
        // cleanup destroy it - but for the `return` that names it, which hands it back ([class.copy]/31).
        if (namedReturn_ && namedReturn_(v.syntax)) {
            if (!sret_.valid() || !t.isStructOrUnion() || t.unqualified() != T(returns_).unqualified()) outside("a named return value of another type");
            locals_[v.syntax.v] = std::make_pair(sret_, tid(t));
            namedReturnLocal(var, sret_, t);
            continue;
        }
        const ValueId slot = markVolatile(Val(localAlloca(var, slotType), slotType), tree_.resolution(var).isVolatile).v;
        locals_[v.syntax.v] = std::make_pair(slot, tid(t));
        // A pointer's or a reference's declarator may write a bound, `int (*p)[3]`: its value follows the bounds.
        const std::uint32_t first = v.bounds;
        if (t.isReference()) {
            if (v.count != first + 1) outside("a reference of " + std::to_string(v.count) + " parts");
            if (boundLocal(child(var, first), t, slot)) continue;
            const sema::TypedId init = child(var, first);
            sema::TypedId bare = init;
            while (syn(bare).kind == syntax::Kind::Paren && count(bare) == 1) bare = child(bare, 0);
            sema::Resolution conv;     // [dcl.init.ref]/5.1.2: a class bound by its `operator int &()` names the lvalue that answers
            const bool byConversion = convertedNode(init, conv) && T(conv.type).returns()->isReference() &&
                                      !T(conv.type).returns()->isRValueReference() && classObjectNode(init);
            const bool armed = !byConversion && !isLvalueNode(init) && classConditionalNode(bare);
            const bool member = !byConversion && !armed && temporaryUnderMembers(init).valid();
            const bool called = !armed && !member && !destroyedTemporary(init) && !destroyedResult(init);
            if (called) openFull();     // the initialiser's temporaries die at the declarator's end, `*f(std::string("x"))`'s too
            Val b = byConversion ? convertedObject(classObject(init), conv, true) : armed ? extendedConditional(bare) : member ? extendedMember(init)
                  : destroyedTemporary(init) ? extendedTemporary(init) : destroyedResult(init) ? extendedResult(init) : lvalue(init);
            if (called) closeFull();
            // [dcl.init.ref]/5: a class lvalue bound to a reference to its base binds the base subobject.
            if (T(b.type).isStructOrUnion() && t.referent()->isStructOrUnion() && T(b.type).unqualified() != t.referent()->unqualified())
                b = baseOfObject(b, t);
            if (T(b.type).unqualified() != t.referent()->unqualified()) outside("a reference bound to another type");
            if (T(b.type).isConst() && !t.referent()->isConst()) outside("a reference that can write bound to a const");
            store(slot, result(add(Op::Bitcast, slotType, std::vector<ValueId>(1, b.v))));
            continue;
        }
        if (t.isArray()) {
            long long elems = 0;
            const TypeId e = builtArray(t, elems, true);
            if (e.valid()) builtArrayLocal(var, slot, T(e), elems);
            else localArray(var, slot, slotType);
            continue;
        }
        if (t.isStructOrUnion()) { if (plainClass(t)) classLocal(var, slot, t); else builtLocal(var, slot, t); continue; }
        if (v.count > first + 1) outside("a var of " + std::to_string(v.count) + " parts");
        if (v.count == first) {
            // [dcl.init]/8: `int n = {}` and `int n{}` are value-initialised - zero; a scalar with no initialiser is left as it is.
            if (v.initForm == 3) store(slot, zeroOf(slotType));
            continue;
        }
        openFull();
        store(slot, exprTo(child(var, first), slotType).v);
        closeFull();
    }
}

// [dcl.init]/7 and [class.dtor]/10 for an array of such a class with no initialiser: each element, first to last, by the
// default constructor the parser chose - where it chose one - and alive to the scope's end, the last built destroyed first.
void Lowering::builtArrayLocal(sema::TypedId var, ValueId slot, const Type &et, long long elems) {
    const sema::TypedNode &v = tree_.node(var);
    const bool dies = et.hasDestructor();
    if (dies && handlerDepth_ != 0) outside("a local with a destructor inside a handler");
    const std::string dtor = dies && destructor_ ? destructor_(et.id()) : std::string();
    if (dies && dtor.empty()) outside("an array whose elements' destructor the parser recorded none for");
    if (v.initForm != 0) {
        if (tree_.node(var).type != nullptr && recordedAggregate(var, slot, *tree_.node(var).type)) return;
        sema::ListBuilt lb;
        if (!listBuilt_ || !listBuilt_(v.syntax, lb)) outside("an array of a class initialised from a list the parser recorded none for");
        listArray(var, slot, et, elems, lb, dtor);
        return;
    }
    std::string symbol;
    TypeId sig;
    bool defaulted = false, zeroed = false;
    const bool built = localBuilt_ && localBuilt_(v.syntax, symbol, sig, defaulted, zeroed);
    if (!built && constructed_ && constructed_(et.id())) outside("an array built by no constructor the parser recorded");
    if (zeroed) outside("an array zeroed before its elements are built");
    // [dcl.fct.default]/9: the defaults, the `var` node's parts past its bounds, evaluated once per element.
    std::vector<sema::TypedId> defaults;
    for (std::uint32_t i = v.bounds; defaulted && i < v.count; i++) defaults.push_back(child(var, i));
    if (built && (T(sig).params().size() != defaults.size() + 1 || T(sig).params()[0]->pointee()->unqualified() != &et))
        outside("an array's constructor of another class");
    const TypeId self = types_.pointerTo(et.id());
    if (elems > (dies ? 16 : 64)) {
        // Past the count built one by one, a loop: `$i` counts the elements built, which destroy() takes down again, last
        // first, at the scope's end or if a later element throws; what no constructor builds is whole at once.
        const TypeId intT = types_.intType()->id();
        const ValueId i = entryAlloca(intT, "$i");
        const ValueId first = result(add(Op::Bitcast, self, std::vector<ValueId>(1, slot)));
        store(i, iconst(intT, built ? 0 : elems));
        if (dies) { guard(first, et, dtor); live_.back().count = i; }
        if (!built) return;
        const BlockId cond = newBlock(), body = newBlock(), done = newBlock();
        br(cond);
        place(cond);
        const ValueId now = load(i, intT);
        std::vector<ValueId> cmp(1, now);
        cmp.push_back(iconst(intT, elems));
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
        at(c).cc = Cmp::Slt;
        condbr(result(c), body, done);
        place(body);
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(sig).params()[0]), std::vector<ValueId>(1, elementAt(first, now, et)))));
        openFull();     // each element's defaults a full expression of their own
        argumentList(T(sig), 1, false, defaults, false, ops);
        directCall(symbol, msFlagged(symbol, sig, ops, 1), ops);
        closeFull();
        store(i, op2(Op::Add, intT, now, iconst(intT, 1)));
        br(cond);
        place(done);
        return;
    }
    for (long long k = 0; k < elems; k++) {
        const InstId g = add(Op::Gep, self, std::vector<ValueId>(1, slot));
        at(g).k = k * et.size(target_);
        if (built && defaults.empty()) {
            std::vector<ValueId> ops(1, result(g));
            directCall(symbol, msFlagged(symbol, sig, ops, 1), ops);
        }
        if (built && !defaults.empty()) {
            openFull();     // each element's defaults a full expression of their own, their temporaries gone before the next
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*T(sig).params()[0]), std::vector<ValueId>(1, result(g)))));
            argumentList(T(sig), 1, false, defaults, false, ops);
            directCall(symbol, msFlagged(symbol, sig, ops, 1), ops);
            closeFull();
        }
        if (dies) guard(result(g), et, dtor);
    }
}

// [dcl.init.aggr]/2 for an array of a class from a braced list, as constructLocalArrayFromList built it: each element from
// the `var` node's parts the record gives it - a trivially copyable object's bytes, or the constructor the parser chose,
// zeroed first for `{}` - then the tail by the default constructor; each a full expression, alive once built where `dtor` is.
void Lowering::listArray(sema::TypedId var, ValueId base, const Type &et, long long elems, const sema::ListBuilt &lb,
                         const std::string &dtor) {
    const sema::TypedNode &v = tree_.node(var);
    const TypeId self = types_.pointerTo(et.id());
    std::uint32_t used = v.bounds;
    // [dcl.fct.default]/9 for the tail: its defaults are the `var` node's last parts, evaluated once per element.
    const bool tailBuilt = lb.tailSig.valid() && T(lb.tailSig).isFunction() && !T(lb.tailSig).params().empty();
    const std::uint32_t tailDefaults = lb.tailDefaulted && tailBuilt ? static_cast<std::uint32_t>(T(lb.tailSig).params().size()) - 1u : 0u;
    if (lb.tailDefaulted && (tailDefaults == 0 || v.bounds + tailDefaults > v.count)) broken("an array's tail built with default arguments the record does not place");
    const std::uint32_t values = v.count - tailDefaults;
    if (static_cast<long long>(lb.elems.size()) > elems) outside("an array's list of more elements than the array holds");
    for (std::size_t k = 0; k < lb.elems.size(); k++) {
        const sema::ListElement &e = lb.elems[k];
        if ((e.count != 0 && v.bounds + e.first != used) || used + e.count > values) broken("an array's list whose parts the record does not match");
        const InstId g = add(Op::Gep, self, std::vector<ValueId>(1, base));
        at(g).k = static_cast<long long>(k) * et.size(target_);
        openFull();
        if (e.bytes) {
            if (e.count != 1 || !objectNode(child(var, used))) outside("an array element copied from what is not an object");
            const Val o = object(child(var, used));
            if (T(o.type).unqualified() != et.unqualified()) outside("an array element copied from another type");
            copyObject(result(g), o.v, et);
        } else {
            // Its defaults, keyed by its first value's position, after the values written.
            const sema::TypedId defaults = e.defaulted && e.count != 0 && memberDefault_
                ? memberDefault_(key_, "^$elem:" + std::to_string(syn(child(var, used)).loc)) : sema::TypedId();
            if (e.defaulted && !defaults.valid()) outside("an array element built with default arguments");
            if (e.symbol.empty() || !e.signature.valid()) broken("an array element built by no constructor the parser recorded");
            const Type &ft = T(e.signature);
            if (!ft.isFunction() || ft.params().empty() || ft.params()[0]->pointee()->unqualified() != et.unqualified())
                outside("an array element's constructor of another class");
            if (e.zeroed) {
                const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, result(g)));
                at(z).k = et.size(target_);
            }
            std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, result(g)))));
            std::vector<sema::TypedId> args;
            for (std::uint32_t i = 0; i < e.count; i++) args.push_back(child(var, used + i));
            for (std::uint32_t i = 0; defaults.valid() && i < count(defaults); i++) args.push_back(child(defaults, i));
            if (ft.params().size() != args.size() + 1) outside("an array element's constructor of another arity");
            argumentList(ft, 1, false, args, false, ops);
            directCall(e.symbol, e.signature, ops);
        }
        closeFull();
        used += e.count;
        if (!dtor.empty()) guard(result(g), et, dtor);
    }
    if (used != values) outside("an array's list with parts its record does not place");
    if (static_cast<long long>(lb.elems.size()) == elems) return;
    // The tail: [dcl.init.aggr]/7, each element value-initialised - the default constructor, zeroed first where it is implicit.
    if (lb.tail.empty() || !tailBuilt) broken("an array's tail built by no constructor the parser recorded");
    const Type &ft = T(lb.tailSig);
    if (ft.params().size() != tailDefaults + 1 || ft.params()[0]->pointee()->unqualified() != et.unqualified())
        outside("an array's tail constructor of another class");
    std::vector<sema::TypedId> defaults;
    for (std::uint32_t i = values; i < v.count; i++) defaults.push_back(child(var, i));
    const long long listed = static_cast<long long>(lb.elems.size());
    if (elems - listed > (dtor.empty() ? 64 : 16)) {
        // A tail past the count built one by one, a loop as builtArrayLocal's: `$i` counts the tail's elements built.
        const TypeId intT = types_.intType()->id();
        const ValueId i = entryAlloca(intT, "$i");
        const InstId g = add(Op::Gep, self, std::vector<ValueId>(1, base));
        at(g).k = listed * et.size(target_);
        store(i, iconst(intT, 0));
        if (!dtor.empty()) { guard(result(g), et, dtor); live_.back().count = i; }
        const BlockId cond = newBlock(), body = newBlock(), done = newBlock();
        br(cond);
        place(cond);
        const ValueId now = load(i, intT);
        std::vector<ValueId> cmp(1, now);
        cmp.push_back(iconst(intT, elems - listed));
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
        at(c).cc = Cmp::Slt;
        condbr(result(c), body, done);
        place(body);
        const ValueId one = elementAt(result(g), now, et);
        if (lb.tailZeroed) {
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, one));
            at(z).k = et.size(target_);
        }
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, one))));
        openFull();
        argumentList(ft, 1, false, defaults, false, ops);
        directCall(lb.tail, lb.tailSig, ops);
        closeFull();
        store(i, op2(Op::Add, intT, now, iconst(intT, 1)));
        br(cond);
        place(done);
        return;
    }
    for (long long k = listed; k < elems; k++) {
        const InstId g = add(Op::Gep, self, std::vector<ValueId>(1, base));
        at(g).k = k * et.size(target_);
        if (lb.tailZeroed) {
            const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, result(g)));
            at(z).k = et.size(target_);
        }
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, result(g)))));
        if (defaults.empty()) {
            directCall(lb.tail, lb.tailSig, ops);
        } else {
            openFull();
            argumentList(ft, 1, false, defaults, false, ops);
            directCall(lb.tail, lb.tailSig, ops);
            closeFull();
        }
        if (!dtor.empty()) guard(result(g), et, dtor);
    }
}

// An array's `var` holds its written bounds first - the parser counts them - and its values after. A list of scalars
// is stored and the tail past it zeroed; a list reaching into nested arrays or plain classes is placed as
// aggregateInit places a class's.
void Lowering::localArray(sema::TypedId var, ValueId slot, TypeId type) {
    const sema::TypedNode &v = tree_.node(var);
    const std::uint32_t first = v.bounds;
    // With no initialiser every part is a written bound: nothing to store; `T a[n] = {}` is value-initialised: zeroed.
    if (v.initForm == 0) return;
    if (recordedAggregate(var, slot, T(type))) return;
    const Type &t = T(type);
    const long long length = t.length();
    const long long items = static_cast<long long>(v.count) - first;
    if (items <= 0) {
        if (v.initForm >= 2) zeroBlock(slot, t.size(target_));
        return;
    }
    if (items == 1 && syn(child(var, first)).kind == syntax::Kind::StringLit && !t.pointee()->isPointer()) {
        stringArray(child(var, first), slot, t);
        return;
    }
    if (!scalar(*t.pointee()) || length - items > 64) {
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = first; i < v.count; i++) parts.push_back(child(var, i));
        aggregateInit(slot, t, parts);
        return;
    }
    if (items > length) outside("an array initialised with more values than it holds");
    const TypeId elem = tid(*t.pointee());
    const long long size = t.pointee()->size(target_);
    const ValueId base = result(add(Op::Bitcast, tid(*types_.pointerTo(&T(elem))), std::vector<ValueId>(1, slot)));
    for (long long i = 0; i < length; i++) {
        ValueId value;
        if (i < items) {
            value = exprTo(child(var, static_cast<std::uint32_t>(first + i)), elem).v;
        } else if (T(elem).isFloating()) {
            const InstId z = add(Op::FConst, elem, std::vector<ValueId>());
            at(z).bits = 0;
            value = result(z);
        } else if (T(elem).isPointer()) {
            value = result(add(Op::Null, elem, std::vector<ValueId>()));
        } else {
            value = iconst(elem, 0);
        }
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(elem))), std::vector<ValueId>(1, base));
        long long offset = size;
        offset *= i;
        at(g).k = offset;
        store(result(g), value);
    }
}

// [dcl.init.string]: an array of characters from a string literal - the literal's code units with their terminating
// zero, which the program holds as bytes under the literal's label, copied in, and the elements past them zeroed.
void Lowering::stringArray(sema::TypedId lit, ValueId slot, const Type &t) {
    const std::string &label = tree_.stringLabel(lit);
    if (!tree_.node(lit).literal || label.empty()) broken("an array initialised from a string whose label was not recorded");
    std::size_t found = module_.data.strings.size();
    for (std::size_t k = 0; k < module_.data.strings.size(); k++)
        if (module_.data.strings[k].label == label) found = k;
    if (found == module_.data.strings.size()) outside("an array initialised from a string the program does not hold");
    const StringLit &s = module_.data.strings[found];
    const long long size = t.size(target_), copied = static_cast<long long>(s.bytes.size());
    if (s.width != t.pointee()->size(target_) || copied > size) outside("an array initialised from a string of another width");
    std::vector<ValueId> ops;
    ops.push_back(slot);
    ops.push_back(addrOf(label, tid(*types_.pointerTo(&t))));
    const InstId c = add(Op::Memcpy, TypeId(), ops);
    at(c).k = copied;
    if (copied == size) return;
    const TypeId elem = tid(*types_.pointerTo(t.pointee()));
    const InstId g = add(Op::Gep, elem, std::vector<ValueId>(1, result(add(Op::Bitcast, elem, std::vector<ValueId>(1, slot)))));
    at(g).k = copied;
    const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, result(g)));
    at(z).k = size - copied;
}

// A scalar's zero: a null pointer, 0.0, or 0 of the integer type.
ValueId Lowering::zeroOf(TypeId type) {
    if (T(type).isMemberPointer()) return nullMemberPointer(type);
    if (T(type).isPointer() || T(type).isNullPtr()) return result(add(Op::Null, type, std::vector<ValueId>()));
    if (!T(type).isFloating()) return iconst(type, 0);
    const InstId z = add(Op::FConst, type, std::vector<ValueId>());
    at(z).bits = 0;
    return result(z);
}

// ----- expressions

bool Lowering::isLvalueNode(sema::TypedId id) const {
    const syntax::Node &s = syn(id);
    if (operatorCalls(id)) {
        const sema::Resolution &r = tree_.resolution(id);
        return r.type.valid() && T(r.type).isFunction() &&
               (T(r.type).returns()->isReference() || plainClass(*T(r.type).returns()) || bytesReturned(*T(r.type).returns()));
    }
    switch (s.kind) {
    case syntax::Kind::Name: {
        if (tree_.node(id).decl.valid()) return true;
        const sema::Resolution &r = tree_.resolution(id);
        // A static data member with storage is an object as a global is; a folded one has none.
        return r.what == sema::Resolution::Global || r.what == sema::Resolution::Member || blockExtern(r) ||
               (r.what == sema::Resolution::StaticMember && r.serial != 1) || anonymousUnionMember(id);
    }
    case syntax::Kind::StringLit: case syntax::Kind::Member: case syntax::Kind::Subscript: return true;
    case syntax::Kind::Sizeof: return typeidNode(id);
    case syntax::Kind::Unary: return text(id) == "*" || (count(id) == 1 && (text(id) == "++" || text(id) == "--"));
    case syntax::Kind::Assign: {
        // A class's operator= the parser called: what it returns, `X &`, names an object (`(b = a).v`, `c = b = a`).
        std::string symbol;
        TypeId sig;
        return count(id) == 2 && ((text(id) == "=" && assignCall_ && assignCall_(tree_.node(child(id, 1)).syntax, child(id, 1), symbol, sig)) ||
                                  scalarAssignNode(id));
    }
    case syntax::Kind::Paren: return count(id) == 1 && isLvalueNode(child(id, 0));
    case syntax::Kind::Binary: return dataMemberPointerNode(id);
    // An xvalue too: `static_cast<M &&>(M(6))` names the object its class prvalue is materialised in.
    case syntax::Kind::Cast:
        if (dynamicReference(id)) return isLvalueNode(child(id, 0));
        return referenceCast(id) && (isLvalueNode(child(id, 0)) || (tree_.node(child(id, 0)).type != nullptr &&
                                     tree_.node(child(id, 0)).type->isStructOrUnion() && classObjectNode(child(id, 0))));
    case syntax::Kind::Conditional:
        return count(id) == 3 && isLvalueNode(child(id, 1)) && isLvalueNode(child(id, 2)) &&
               tree_.node(child(id, 1)).type != nullptr && (tree_.node(child(id, 1)).type == tree_.node(child(id, 2)).type ||
                                                            constApartScalars(id) || constApartClasses(id));
    case syntax::Kind::Call: {
        if (baseAssignNode(id)) return true;
        const sema::Resolution &r = tree_.resolution(id);
        return r.what == sema::Resolution::Call && r.type.valid() && T(r.type).isFunction() &&
               (T(r.type).returns()->isReference() || plainClass(*T(r.type).returns()) || bytesReturned(*T(r.type).returns()));
    }
    default: return false;
    }
}

// A cast that names its operand's object: to a reference, an xvalue, or a static_cast or const_cast written to an
// lvalue reference, which the parser notes as its referent - where the operand has that type, or a class a step from it.
bool Lowering::referenceCast(sema::TypedId id) const {
    const sema::TypedNode &n = tree_.node(id);
    if (reinterpretsReference(id)) return true;     // [expr.reinterpret.cast]/11: the operand's object, whatever its type
    if (count(id) != 1 || !n.castType.valid()) return false;
    if (T(n.castType).isReference() || n.category == sema::ValueCategory::Xvalue) return true;
    const std::string &w = text(id);
    const TypeId from = TypeTable::id(tree_.node(child(id, 0)).type);
    if (w.find("&>") != std::string::npos && w.compare(0, 17, "reinterpret_cast<") == 0) return true;   // [expr.reinterpret.cast]/11
    return w.find("&>") != std::string::npos && (w.compare(0, 12, "static_cast<") == 0 || w.compare(0, 11, "const_cast<") == 0) &&
           from.valid() && (T(from).unqualified() == T(n.castType).unqualified() ||
                            (T(from).isStructOrUnion() && T(n.castType).isStructOrUnion()));
}

// `reinterpret_cast<T &>(o)`, noted by the parser as its referent T: o's address read as a T's.
bool Lowering::reinterpretsReference(sema::TypedId id) const {
    const std::string &w = text(id);
    return syn(id).kind == syntax::Kind::Cast && count(id) == 1 && tree_.node(id).type != nullptr &&
           w.compare(0, 17, "reinterpret_cast<") == 0 && w.find("&>") != std::string::npos;
}

// An object's address and its type, const kept on the type.
Lowering::Val Lowering::lvalue(sema::TypedId id) {
    const syntax::Node &s = syn(id);
    if (operatorCalls(id)) {
        const Val r = operatorCall(id);
        if (!T(r.type).isPointer()) outside("an operator that is no lvalue");
        return Val(r.v, tid(*T(r.type).pointee()));
    }
    switch (s.kind) {
    case syntax::Kind::Name: return nameAddress(id);
    case syntax::Kind::Paren:
        if (count(id) != 1) outside("a parenthesis of " + std::to_string(count(id)) + " parts");
        return lvalue(child(id, 0));
    case syntax::Kind::StringLit: {
        if (tree_.node(id).type == nullptr || !tree_.node(id).literal) outside("a string not typed");
        const std::string &label = tree_.stringLabel(id);
        if (label.empty()) broken("a string whose label was not recorded");
        return Val(addrOf(label, tid(*types_.pointerTo(tree_.node(id).type))), tid(*tree_.node(id).type));
    }
    case syntax::Kind::Member: return memberAddress(id);
    case syntax::Kind::Sizeof:
        if (!typeidNode(id)) outside("an address of a 'sizeof'");
        return typeidAddress(id);
    case syntax::Kind::Binary:
        if (!dataMemberPointerNode(id)) outside("an address of a '" + text(id) + "'");
        return memberPointerLvalue(id);
    case syntax::Kind::Subscript: {
        if (count(id) != 2) outside("a subscript of " + std::to_string(count(id)) + " parts");
        const Val base = expr(child(id, 0));   // the operands lowered in order, not in the argument order of the host's compiler
        const Val sum = arithmetic("+", base, expr(child(id, 1)));
        if (!T(sum.type).isPointer()) outside("a subscript of what is not a pointer");
        return Val(sum.v, tid(*T(sum.type).pointee()));
    }
    case syntax::Kind::Unary: {
        // [expr.pre.incr]/1: `++x` is x, stepped.
        if ((text(id) == "++" || text(id) == "--") && count(id) == 1) {
            ValueId where;
            const Val v = step(child(id, 0), text(id) == "++", true, where);
            if (!where.valid()) outside("a stepped bit-field as an object");
            return Val(where, v.type);
        }
        if (text(id) != "*" || count(id) != 1) outside("an address of a '" + text(id) + "'");
        const Val p = decay(expr(child(id, 0)));
        const Type &pt = T(p.type);
        if (!pt.isPointer() || pt.pointee()->isVoid() || pt.pointee()->isFunction()) outside("a '*' of what is not an object pointer");
        return Val(p.v, tid(*pt.pointee()));
    }
    case syntax::Kind::Cast: {
        if (temporaryNode(id)) return temporary(id);     // `(T)v` through T's converting constructor: its slot
        if (dynamicReference(id)) return dynamicCastReference(id);
        // A cast to a reference names its operand's object: the same type, const or an rvalue's && aside - a class
        // prvalue's the object it is materialised in ([class.temporary]).
        const bool prvalue = !isLvalueNode(child(id, 0)) && referenceCast(id) && tree_.node(child(id, 0)).type != nullptr &&
                             tree_.node(child(id, 0)).type->isStructOrUnion() && classObjectNode(child(id, 0));
        if (!isLvalueNode(id) && !prvalue) outside("a cast to a reference of what is not an object");
        // static_cast<T &&> is noted as T, an xvalue; a reinterpret_cast to a reference is unrecorded, its node typed T.
        const Type &cast = tree_.node(id).castType.valid() ? T(tree_.node(id).castType) : *tree_.node(id).type;
        const Type &to = cast.isReference() ? *cast.referent() : cast;
        const Val a = prvalue ? classObject(child(id, 0)) : lvalue(child(id, 0));
        if (T(a.type).isConst() && !to.isConst() && text(id).compare(0, 10, "const_cast") != 0) outside("a cast that takes a const away");
        if (reinterpretsReference(id)) return Val(a.v, tid(to));
        // [expr.static.cast]/2 and /11: a reference to a base names the base subobject, one to a derived class steps back.
        if (T(a.type).unqualified() != to.unqualified() && T(a.type).isStructOrUnion() && to.isStructOrUnion()) {
            const Val p = toBase(Val(a.v, tid(*types_.pointerTo(&T(a.type)))), tid(*types_.pointerTo(&to)), true);
            return Val(p.v, tid(to));
        }
        if (T(a.type).unqualified() != to.unqualified()) outside("a cast to a reference to another type");
        return Val(a.v, tid(to));
    }
    case syntax::Kind::Conditional: {
        if (!isLvalueNode(id)) outside("a conditional that is no lvalue");
        const Val c = truth(tested(child(id, 0)));
        const BlockId a = newBlock(), b = newBlock(), merge = newBlock();
        condbr(c.v, a, b);
        place(a);
        skippable_++;
        // [expr.cond]/4: arms one type but for const meet at the const one, each arm's address converted to it.
        const TypeId t = constApartScalars(id) || constApartClasses(id) ? tid(*types_.withConst(tree_.node(child(id, 1)).type)) : TypeId();
        const Val x = lvalue(child(id, 1));
        const TypeId rt = t.valid() ? t : x.type, pt = tid(*types_.pointerTo(&T(rt)));
        // An arm's address is converted by its own IR type: a const local's is the unqualified pointer its alloca made.
        br(merge, std::vector<ValueId>(1, F().value(x.v).type == pt ? x.v : result(add(Op::Bitcast, pt, std::vector<ValueId>(1, x.v)))));
        place(b);
        const Val y = lvalue(child(id, 2));
        skippable_--;
        if (T(y.type).unqualified() != T(rt).unqualified() || (!t.valid() && y.type != x.type))
            outside("a conditional of two lvalues apart in type");
        br(merge, std::vector<ValueId>(1, F().value(y.v).type == pt ? y.v : result(add(Op::Bitcast, pt, std::vector<ValueId>(1, y.v)))));
        place(merge);
        return Val(param(merge, pt), rt);
    }
    case syntax::Kind::Assign: {
        Val o;
        if (classAssign(id, o)) {
            if (!o.v.valid()) outside("an assignment that is no lvalue");
            return o;
        }
        // [expr.ass]/1: a scalar assignment is an lvalue naming its left operand, `return a = b;` into an `int &`.
        if (count(id) != 2 || !isLvalueNode(child(id, 0))) outside("an assignment that is no lvalue");
        assignScalar(id, o);
        if (!o.v.valid()) outside("an assignment that is no lvalue");
        return o;
    }
    case syntax::Kind::Call: {
        if (temporaryNode(id)) return temporary(id);
        if (baseAssignNode(id)) return baseAssigned(id);
        const Val r = call(id);
        if (!T(r.type).isPointer()) outside("a call that is no lvalue");
        return Val(r.v, tid(*T(r.type).pointee()));
    }
    default:
        outside(std::string("an address of a '") + syntax::kindName(s.kind) + "'");
    }
    return Val();
}

Lowering::Val Lowering::expr(sema::TypedId id) {
    const syntax::Node &s = syn(id);
    const sema::TypedNode &n = tree_.node(id);
    const std::uint32_t k = n.count;
    if (s.kind == syntax::Kind::Other && text(id) == "{}") outside("a braced list as an argument");
    // What the typer left untyped - a pack's name in a list, a form past its subset - the lowering does not read either.
    if (n.type == nullptr) outside(std::string("a '") + syntax::kindName(s.kind) + "' the typer did not type");
    { sema::Resolution r; if (convertedNode(id, r)) return converted(id, r); }     // a class read by its conversion function
    if (operatorCalls(id)) {
        const Val c = operatorCall(id);
        const Type &gives = *T(tree_.resolution(id).type).returns();
        // A scalar returned by reference is read; a class's address is no value - the statement is the call.
        if (gives.isReference()) return scalar(*gives.referent()) ? readOf(c.v, tid(*gives.referent())) : Val();
        return gives.isStructOrUnion() ? Val() : c;
    }
    Val e;
    switch (s.kind) {
    case syntax::Kind::IntLit: case syntax::Kind::CharLit: case syntax::Kind::FloatLit: case syntax::Kind::WordLit:
        e = literal(id);
        break;
    case syntax::Kind::StringLit: case syntax::Kind::Member: case syntax::Kind::Subscript: {
        if (s.kind == syntax::Kind::Member && pseudoDestructor(id, tree_.resolution(id))) {
            // cl's ??_G, called through the slot, hands `this` back; the typer gives the call that type, and its value goes unused.
            const bool msThis = target_.microsoftNames() && n.type != nullptr && n.type->isPointer() && n.type->pointee()->isVoid();
            e = Val(ValueId(), msThis ? TypeId() : tid(*types_.get(Kind::Void)));
            break;
        }
        Member bf;
        const Val a = fieldAddress(id, bf);
        if (bf.isBitField()) { e = bitRead(a, bf); break; }
        e = decay(Val(a.v, a.type));
        if (T(e.type).isPointer() && (T(a.type).isArray() || T(a.type).isFunction())) break;
        if (!scalar(T(a.type))) outside("a read of an object of type '" + T(a.type).describe() + "'");
        e = readOf(a.v, a.type);
        break;
    }
    case syntax::Kind::Name: e = name(id); break;
    case syntax::Kind::This:
        if (!this_.valid()) outside("`this` where there is none");
        e = Val(this_, thisType_);
        // [expr.prim.lambda]/18: `this` in a closure's body is the one it captured.
        if (n.type->isPointer() && n.type->pointee()->isStructOrUnion()) { const Val o = ownThis(*n.type); if (o.v.valid()) e = o; }
        break;
    case syntax::Kind::Paren:
        if (k != 1) outside("a parenthesis of " + std::to_string(k) + " parts");
        e = expr(child(id, 0));
        break;
    case syntax::Kind::Unary: e = unary(id); break;
    case syntax::Kind::Postfix: {
        if (k != 1) outside("a postfix of " + std::to_string(k) + " parts");
        if (text(id) != "++" && text(id) != "--") outside("a postfix '" + text(id) + "'");
        ValueId where;
        e = step(child(id, 0), text(id) == "++", false, where);
        break;
    }
    case syntax::Kind::Binary:
        if (k != 2) outside("a binary of " + std::to_string(k) + " parts");
        if (dataMemberPointerNode(id)) {
            const Val a = lvalue(id);
            e = decay(Val(a.v, a.type));
            if (T(e.type).isPointer() && T(a.type).isArray()) break;
            if (!scalar(T(a.type))) outside("a read of an object of type '" + T(a.type).describe() + "'");
            e = readOf(a.v, a.type);
            break;
        }
        if (memberPointerNode(id)) outside("a member function's pointer applied and not called");
        e = binary(text(id), child(id, 0), child(id, 1));
        break;
    case syntax::Kind::Assign: e = assign(id); break;
    case syntax::Kind::Comma:
        if (k != 2) outside("a comma of " + std::to_string(k) + " parts");
        expr(child(id, 0));
        e = expr(child(id, 1));
        break;
    case syntax::Kind::Conditional: e = conditional(id); break;
    case syntax::Kind::Call: {
        if (vaBuiltinNode(id)) { e = vaBuiltin(id); break; }
        if (baseAssignNode(id)) { baseAssigned(id); e = Val(); break; }
        if (temporaryNode(id)) { temporary(id); e = Val(); break; }      // a class value as a statement: built, unread
        e = call(id);
        const sema::Resolution &r = tree_.resolution(id);
        if (r.what == sema::Resolution::Call && T(r.type).returns()->isReference())
            e = readOf(e.v, tid(*T(r.type).returns()->referent()));
        else if (r.what == sema::Resolution::Call && T(r.type).returns()->isStructOrUnion())
            e = Val();      // a class result read as no value: its statement is the call
        break;
    }
    case syntax::Kind::Cast: {
        if (temporaryNode(id)) { temporary(id); e = Val(); break; }     // a made body's `T();`, `T(k + 1);` or `T(a, b);` of a class
        if (k == 0 && n.castType.valid() && T(n.castType).isVoid()) { e = Val(ValueId(), n.castType); break; }     // `void()`
        if (k == 0) { e = valueInitialised(id); break; }
        if (k == 1 && text(id).compare(0, 12, "dynamic_cast") == 0) { e = dynamicCastPointer(id); break; }
        if (k != 1 || !n.castType.valid()) broken("a cast not recorded");
        const Type &to = T(n.castType);
        const Type &named = to.isReference() ? *to.referent() : to;
        if (referenceCast(id) && scalar(named) && isLvalueNode(id)) {
            const Val a = lvalue(id);            // a cast to a reference read as a value: the object it names
            e = readOf(a.v, a.type);
            break;
        }
        if (to.isReference() || n.category == sema::ValueCategory::Xvalue) outside("a cast to a reference");
        // [expr.static.cast]/6: a class value discarded is its object made and left - a temporary, a call's result.
        if (to.isVoid() && tree_.node(child(id, 0)).type != nullptr && tree_.node(child(id, 0)).type->isStructOrUnion() &&
            classObjectNode(child(id, 0))) {
            classObject(child(id, 0));
            e = Val(ValueId(), n.castType);
            break;
        }
        const Val v = decay(expr(child(id, 0)));
        if (to.isVoid()) { e = Val(ValueId(), n.castType); break; }
        if (!scalar(to)) outside("a cast to '" + to.describe() + "'");
        if (!scalar(T(v.type)) && !T(v.type).isNullPtr()) outside("a cast of what is not a scalar");
        // [expr.reinterpret.cast]/7: a pointer reinterpreted is the same address, never stepped to a base or back.
        if (text(id).compare(0, 16, "reinterpret_cast") == 0 && to.isPointer() && T(v.type).isPointer()) {
            e = Val(result(add(Op::Bitcast, n.castType, std::vector<ValueId>(1, v.v))), n.castType);
            break;
        }
        e = convert(v, n.castType, true);
        break;
    }
    case syntax::Kind::Throw: {
        // [except.throw]/3 destroys the operand's temporaries before the throw, which no full expression here ends.
        openFull(kNoFull);
        throwExpr(id);
        full_.pop_back();
        e = Val();
        break;
    }
    case syntax::Kind::New: skippable_++; e = newExpression(id); skippable_--; break;
    case syntax::Kind::Delete: skippable_++; e = deleteExpression(id); skippable_--; break;
    case syntax::Kind::Sizeof:
        if (!n.folded.has) outside("a sizeof not folded");
        e = Val(iconst(n.folded.type, n.folded.value), n.folded.type);
        break;
    default:
        outside(std::string("a '") + syntax::kindName(s.kind) + "' expression");
    }
    if (n.type != nullptr && e.type.valid()) {
        // C's comparisons and logical operators are int (C90 6.3.8-6.3.14); the lowering makes them bool.
        if (T(e.type).isBool() && !n.type->isReference() && n.type->isInteger() && !n.type->isBool())
            e = convert(e, tid(*n.type));
        const Type &mine = T(e.type);
        const Type &theirs = n.type->isReference() ? *n.type->referent() : *n.type;
        const bool decayed = mine.isPointer() && ((theirs.isArray() && mine.pointee() == theirs.pointee()) ||
                                                  (theirs.isFunction() && mine.pointee() == &theirs));
        if (&mine != &theirs && mine.unqualified() != theirs.unqualified() && !decayed)
            outside(std::string("a '") + syntax::kindName(s.kind) + "' the typer and the lowering type apart: '" +
                    mine.describe() + "' against '" + theirs.describe() + "'");
    }
    return e;
}

Lowering::Val Lowering::literal(sema::TypedId id) {
    const sema::TypedNode &n = tree_.node(id);
    if (n.type == nullptr) outside("a literal not typed");
    const TypeId t = tid(*n.type);
    if (syn(id).kind == syntax::Kind::WordLit) {
        if (text(id) == "nullptr") return Val(result(add(Op::Null, t, std::vector<ValueId>())), t);
        return Val(iconst(t, text(id) == "true" ? 1 : 0), t);
    }
    if (!n.literal) broken("a literal whose token was not recorded");
    const Token &tok = tree_.literal(id);
    if (!tok.udSuffix.empty()) outside("a user-defined literal");
    if (!tok.isFloat) {
        if (!n.folded.has) outside("an integer literal not folded");
        return Val(iconst(t, n.folded.value), t);
    }
    return Val(fconst(t, tok.dvalue), t);
}

// [expr.type.conv]/2: `T()` of a scalar is value-initialised - zero, a null pointer, `false`.
Lowering::Val Lowering::valueInitialised(sema::TypedId id) {
    const TypeId id0 = TypeTable::id(tree_.node(id).type);
    if (id0.valid() && T(id0).isMemberPointer()) return Val(nullMemberPointer(tid(*T(id0).unqualified())), tid(*T(id0).unqualified()));
    if (!tree_.node(id).folded.has) broken("a cast not recorded");
    if (!id0.valid() || !scalar(T(id0))) outside("a value-initialised cast to what is not a scalar");
    const TypeId ut = tid(*T(id0).unqualified());
    if (T(ut).isPointer()) return Val(result(add(Op::Null, ut, std::vector<ValueId>())), ut);
    if (!T(ut).isFloating()) return Val(iconst(ut, 0), ut);
    return Val(result(add(Op::FConst, ut, std::vector<ValueId>())), ut);
}

// A name's address: a local's alloca, a global's symbol; a reference holds the address it binds.
Lowering::Val Lowering::nameAddress(sema::TypedId id) {
    const sema::TypedNode &n = tree_.node(id);
    if (n.decl.valid()) {
        const std::map<std::uint32_t, std::pair<std::string, TypeId> >::const_iterator s = staticLocals_.find(n.decl.v);
        if (s != staticLocals_.end() && T(s->second.second).isReference()) {
            // A static reference is a global holding the address it binds, as a local reference's alloca does.
            const TypeId pt = tid(*types_.pointerTo(T(s->second.second).referent()));
            return Val(load(addrOf(s->second.first, tid(*types_.pointerTo(&T(pt)))), pt), tid(*T(s->second.second).referent()));
        }
        if (s != staticLocals_.end())   // a thread_local's address by the name's record, which says whether through its wrapper
            return markVolatile(Val(objectAddr(s->second.first, tid(*types_.pointerTo(&T(s->second.second))), tree_.resolution(id)),
                                    s->second.second), tree_.resolution(id).isVolatile);
        std::map<std::uint32_t, std::pair<ValueId, TypeId> >::const_iterator l = locals_.find(n.decl.v);
        if (l == locals_.end()) outside("a name whose local the lowering did not declare");
        const sema::Resolution &r = tree_.resolution(id);
        if (r.what == sema::Resolution::Local && !r.symbol.empty()) outside("a static local");
        const Type &t = T(l->second.second);
        if (t.isReference()) {
            const TypeId pt = tid(*types_.pointerTo(t.referent()));
            return Val(load(l->second.first, pt), tid(*t.referent()));
        }
        return markVolatile(Val(l->second.first, l->second.second), r.isVolatile);
    }
    const sema::Resolution &r = tree_.resolution(id);
    if (anonymousUnionMember(id)) return unionMemberAddress(id);
    if (r.what == sema::Resolution::Member) return memberOfThis(id);
    if (r.what == sema::Resolution::StaticMember && r.serial == 1) outside("a folded static member, which has no storage");
    if (r.what != sema::Resolution::Global && r.what != sema::Resolution::StaticMember && !blockExtern(r)) outside("the name '" + text(id) + "' is no object");
    return globalAddress(r);
}

// A global's or a static member's object: its symbol's address, or a reference's referent.
Lowering::Val Lowering::globalAddress(const sema::Resolution &r) {
    if (!r.type.valid()) outside("a global not typed");
    const Type &t = T(r.type);
    if (t.isReference() && r.isThreadLocal) outside("a thread_local reference");
    if (t.isReference()) {
        const TypeId pt = tid(*types_.pointerTo(t.referent()));
        if (!referable(*t.referent())) outside("a reference to '" + t.referent()->describe() + "'");
        return Val(load(addrOf(r.symbol, tid(*types_.pointerTo(&T(pt)))), pt), tid(*t.referent()));
    }
    return markVolatile(Val(objectAddr(r.symbol, tid(*types_.pointerTo(&t)), r), r.type), r.isVolatile);
}

Lowering::Val Lowering::name(sema::TypedId id) {
    const sema::TypedNode &n = tree_.node(id);
    if (!n.decl.valid()) {
        const sema::Resolution &r = tree_.resolution(id);
        if (r.what == sema::Resolution::Enumerator) {
            // A scoped enumeration's enumerator is a constant of its type too; what may be done with it is checked where it is used.
            if (!r.type.valid() || !T(r.type).isArithmetic()) outside("an enumerator of no arithmetic type");
            return Val(iconst(r.type, r.value), r.type);
        }
        if (r.what == sema::Resolution::Function) {
            if (!r.type.valid() || !T(r.type).isFunction()) broken("a function named as a value whose type was not recorded");
            const TypeId pt = tid(*types_.pointerTo(&T(r.type)));
            return Val(addrOf(r.symbol, pt), pt);
        }
        // A static member folded in its class is its value; any other is the one object its symbol names.
        if (r.what == sema::Resolution::StaticMember && r.serial == 1) {
            if (!r.type.valid() || !scalarArithmetic(T(r.type)) || !T(r.type).isInteger()) outside("a folded static member of no integer type");
            const TypeId ut = tid(*T(r.type).unqualified());
            return Val(iconst(ut, r.value), ut);
        }
        if (r.what != sema::Resolution::Global && r.what != sema::Resolution::Member && r.what != sema::Resolution::StaticMember &&
            !blockExtern(r) && !anonymousUnionMember(id))
            outside("the name '" + text(id) + "', " + (r.what == sema::Resolution::StaticMember ? "a static member"
                                                        : r.what == sema::Resolution::This ? "this" : "of another kind"));
    }
    Member bf;
    const Val a = fieldAddress(id, bf);
    if (bf.isBitField()) return bitRead(a, bf);
    const Type &t = T(a.type);
    if (t.isArray() || t.isFunction()) return decay(Val(a.v, a.type));
    // [conv.lval]/2: a std::nullptr_t object read is a null pointer constant - no value is fetched.
    if (t.isNullPtr()) return Val(result(add(Op::Null, tid(*t.unqualified()), std::vector<ValueId>())), tid(*t.unqualified()));
    if (!scalar(t)) outside("a read of an object of type '" + t.describe() + "'");
    return readOf(a.v, a.type);
}

// [expr.ref]: `o.m` and `p->m` of a struct's scalar data member, the object's const carried onto the member.
Lowering::Val Lowering::memberAddress(sema::TypedId id) {
    const std::string &t = text(id);
    if (count(id) != 1) outside("a member of " + std::to_string(count(id)) + " parts");
    const bool arrow = t.compare(0, 2, "->") == 0;
    const std::string mname = t.substr(arrow ? 2 : 1);
    // [expr.ref]/4: `o.s` of a static member is the one object - the object expression read for nothing where it is a name.
    const sema::Resolution &sr = tree_.resolution(id);
    if (sr.what == sema::Resolution::StaticMember) {
        const syntax::Kind ok = syn(child(id, 0)).kind;
        // [expr.ref]/1: the object expression is evaluated all the same - a call's result made and left, an lvalue reached.
        if (ok != syntax::Kind::Name && ok != syntax::Kind::This && !arrow) {
            if (!classObjectNode(child(id, 0))) outside("a static member reached through what is not a name");
            classObject(child(id, 0));
        }
        if (sr.serial == 1) outside("a folded static member, which has no storage");
        if (arrow && ok != syntax::Kind::Name && ok != syntax::Kind::This) arrowPointer(id);     // the pointer is still evaluated
        return globalAddress(sr);
    }
    const bool wantBits = bitWanted_;
    bitWanted_ = false;
    if (mname.empty() || mname.find_first_of(":~<") != std::string::npos || mname == "template" || mname.compare(0, 9, "template ") == 0) outside("a member named '" + mname + "'");
    Val object;
    if (arrow) {
        const Val p = arrowPointer(id);
        if (!T(p.type).isPointer() || !T(p.type).pointee()->isStructOrUnion()) outside("a '->' of what is not a pointer to a struct");
        object = Val(p.v, tid(*T(p.type).pointee()));
    } else {
        object = memberObject(child(id, 0));
    }
    const Type &obj = T(object.type);
    if (!obj.isStructOrUnion()) outside("a member of '" + obj.describe() + "'");
    if (obj.unqualified()->findStaticMember(mname) != nullptr) outside("a static member");
    const bool named = obj.unqualified()->findMember(mname) != nullptr;
    // `o.A::m`, its text the qualifier's: the member the parser recorded, by its name and its offset in the object.
    const std::vector<Member> &ms = obj.unqualified()->members();
    std::size_t matches = 0, qualified = 0;
    for (std::size_t i = 0; !named && sr.what == sema::Resolution::Member && !sr.symbol.empty() && i < ms.size(); i++)
        if (ms[i].name == sr.symbol && ms[i].offset == sr.serial && ++matches == 1) qualified = i;
    if (!named && matches != 1) outside("a member '" + mname + "' that is not a data member");
    const Member &m = named ? *obj.unqualified()->findMember(mname) : ms[qualified];
    if (wantBits && m.width != 0 && !(m.ambiguous && named) && m.inVirtualBase == nullptr) return bitUnit(object.v, m, obj.isConst() && !m.isMutable);
    if ((m.ambiguous && named) || m.width != 0) outside("a member '" + mname + "' the lowering does not reach");     // a qualifier settles it
    if (m.type->isReference()) return referenceMember(object.v, *obj.unqualified(), m);
    const Type &mt = obj.isConst() && !m.isMutable ? *types_.withConst(m.type) : *m.type;
    if (!scalar(mt) && !mt.isArray() && !mt.isStructOrUnion()) outside("a member of type '" + mt.describe() + "'");
    if (m.inVirtualBase != nullptr) return markVolatile(Val(virtualBaseMember(object.v, *obj.unqualified(), m, tid(mt)), tid(mt)), m.isVolatile);
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, object.v));
    at(g).k = m.offset;
    return markVolatile(Val(result(g), tid(mt)), m.isVolatile);
}

Lowering::Val Lowering::member(sema::TypedId id) { return memberAddress(id); }

// [dcl.ref]: a reference member is a slot holding the address it was bound to - read, it names its referent, whose
// const the object's does not reach.
Lowering::Val Lowering::referenceMember(ValueId object, const Type &cls, const Member &m) {
    const Type &ref = *m.type->referent();
    if (!referable(ref) && !ref.isFunction()) outside("a reference member to '" + ref.describe() + "'");
    const TypeId pt = tid(*types_.pointerTo(&ref)), slot = tid(*types_.pointerTo(&T(pt)));
    ValueId where;
    if (m.inVirtualBase != nullptr) {
        where = virtualBaseMember(object, cls, m, pt);
    } else {
        const InstId g = add(Op::Gep, slot, std::vector<ValueId>(1, object));
        at(g).k = m.offset;
        where = result(g);
    }
    return Val(load(where, pt), tid(ref));
}

// [class.mfct.non-static]/3: a member's bare name in a member function is `(*this).m` - the record's offset from
// `this`, its type the access's. One reached through another object - a lambda's captured `this` - is refused.
Lowering::Val Lowering::memberOfThis(sema::TypedId id) {
    const sema::Resolution &r = tree_.resolution(id);
    const bool wantBits = bitWanted_;
    bitWanted_ = false;
    if (!this_.valid()) outside("a member named where there is no `this`");
    if (text(id).find("::") != std::string::npos) return qualifiedMemberOfThis(id);
    Val self(this_, thisType_);
    // [expr.prim.lambda]/7: in a closure's body a name of the enclosing class is reached through the `this` it captured.
    if (T(thisType_).pointee()->unqualified()->findMember(text(id)) == nullptr) {
        const Val outer = capturedThis();
        if (outer.v.valid()) self = outer;
    }
    const Type &cls = *T(self.type).pointee()->unqualified();
    if (cls.findMember(text(id)) == nullptr) outside("a member reached through another object's `this`");
    const Member &m = *cls.findMember(text(id));
    if (m.offset != r.serial || !r.type.valid()) outside("a member reached through another object's `this`");
    if (wantBits && m.width != 0 && !m.ambiguous && m.inVirtualBase == nullptr)
        return bitUnit(self.v, m, T(self.type).pointee()->isConst() && !m.isMutable);
    if (m.ambiguous || m.width != 0) outside("a member '" + text(id) + "' the lowering does not reach");
    if (m.type->isReference()) return referenceMember(self.v, cls, m);
    const Type &mt = T(r.type);
    if (!scalar(mt) && !mt.isArray() && !mt.isStructOrUnion()) outside("a member of type '" + mt.describe() + "'");
    if (m.inVirtualBase != nullptr) return markVolatile(Val(virtualBaseMember(self.v, cls, m, r.type), r.type), m.isVolatile);
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, self.v));
    at(g).k = m.offset;
    return markVolatile(Val(result(g), r.type), m.isVolatile);
}

// [class.bit]: a bit-field is `width` bits from `bitOffset` up in the unit of its declared type at its offset, read and
// written in 64 bits as the walker's bitFieldExtract and bitFieldInsert are. `bf` is the bit-field the access named, if any.
Lowering::Val Lowering::fieldAddress(sema::TypedId id, Member &bf) {
    const syntax::Kind k = syn(id).kind;
    bitWanted_ = k == syntax::Kind::Member || k == syntax::Kind::Name;
    bitField_ = Member();
    const Val a = lvalue(id);
    bf = bitField_;
    bitWanted_ = false;
    bitField_ = Member();
    return a;
}

// The unit as an unsigned integer of its size, so that a bool's or an enumeration's bits are kept as they lie.
Lowering::Val Lowering::bitUnit(ValueId object, const Member &m, bool constant) {
    const int size = m.type->size(target_);
    const Kind raw = size == 1 ? Kind::UChar : size == 2 ? Kind::UShort : size == 4 ? Kind::UInt : Kind::ULongLong;
    const TypeId u = tid(constant ? *types_.withConst(types_.get(raw)) : *types_.get(raw));
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(u))), std::vector<ValueId>(1, object));
    at(g).k = m.offset;
    bitField_ = m;
    return markVolatile(Val(result(g), u), m.isVolatile);
}

Lowering::Val Lowering::bitRead(const Val &unit, const Member &m) {
    const bool sign = m.type->isSigned(target_);
    const TypeId w = tid(*types_.get(sign ? Kind::LongLong : Kind::ULongLong));
    ValueId v = convert(readOf(unit.v, unit.type), w).v;
    if (64 - m.bitOffset - m.width > 0) v = op2(Op::Shl, w, v, iconst(w, 64 - m.bitOffset - m.width));
    if (64 - m.width > 0) v = op2(sign ? Op::AShr : Op::LShr, w, v, iconst(w, 64 - m.width));
    return convert(Val(v, w), tid(*m.type->unqualified()), true);
}

// `o.b = v` or `o.b op= v`: the unit's other bits kept, the value's low `width` bits put in; yields what the field holds.
Lowering::Val Lowering::bitAssign(sema::TypedId id, const Val &unit, const Member &m) {
    if (T(unit.type).isConst()) outside("an assignment to a const bit-field");
    const std::string &op = text(id);
    const TypeId decl = tid(*m.type->unqualified());
    const Val old = op == "=" ? Val() : bitRead(unit, m);  // read before the operand: argument order is unspecified
    return bitStore(unit, m, convert(op == "=" ? exprTo(child(id, 1), decl) : arithmetic(op.substr(0, op.size() - 1), old, expr(child(id, 1))), decl));
}

// The value's low `width` bits put in the unit, its other bits kept; yields what the field holds then.
Lowering::Val Lowering::bitStore(const Val &unit, const Member &m, const Val &value) {
    const TypeId w = tid(*types_.get(Kind::ULongLong));
    const unsigned long long ones = m.width == 64 ? ~0ULL : (1ULL << m.width) - 1;
    const ValueId wide = convert(value, w, true).v;
    ValueId put = op2(Op::And, w, wide, iconst(w, static_cast<long long>(ones)));
    if (m.bitOffset != 0) put = op2(Op::Shl, w, put, iconst(w, m.bitOffset));
    const ValueId whole = convert(readOf(unit.v, unit.type), w).v;
    const ValueId kept = op2(Op::And, w, whole, iconst(w, static_cast<long long>(~(ones << m.bitOffset))));
    store(unit.v, convert(Val(op2(Op::Or, w, kept, put), w), tid(*T(unit.type).unqualified()), true).v);
    return bitRead(unit, m);
}

// The address of a virtual base of the object at `object`, of class `owner`: on Itanium moved by the vbase_offset behind
// its vptr, the slot the parser's record names; on Microsoft by vbptr + the int at its vbtable's entry for the base, the
// n-th virtual base in `owner`'s list (Classes::microsoftVirtualBaseStep) - the walks the parser's virtualBaseMember makes.
ValueId Lowering::virtualBaseAddress(ValueId object, const Type &owner, const Type &vbase) {
    const TypeId chars = types_.pointerTo(types_.charType()->id());
    if (target_.microsoftNames()) {
        int slot = 0, seen = 0;
        for (const Type::BaseSpec &b : owner.bases())
            if (b.isVirtual && ++seen && b.type->unqualified() == vbase.unqualified()) { slot = seen; break; }
        if (owner.vbptrOffset() < 0 || slot == 0) outside("a virtual base the class lays out no vbtable entry for");
        const InstId vb = add(Op::Gep, chars, std::vector<ValueId>(1, result(add(Op::Bitcast, chars, std::vector<ValueId>(1, object)))));
        at(vb).k = owner.vbptrOffset();
        const ValueId table = load(result(add(Op::Bitcast, types_.pointerTo(chars), std::vector<ValueId>(1, result(vb)))), chars);
        const TypeId intT = tid(*types_.get(Kind::Int));
        const InstId entry = add(Op::Gep, types_.pointerTo(intT), std::vector<ValueId>(1, table));
        at(entry).k = 4LL * slot;
        std::vector<ValueId> moved(1, result(vb));
        moved.push_back(convert(Val(load(result(entry), intT), intT), ptrdiffType()).v);
        return result(add(Op::Gep, chars, moved));
    }
    const long long slot = vbaseSlot_ ? vbaseSlot_(owner.id(), vbase.id()) : 0;
    if (slot == 0) broken("a virtual base the parser recorded no vbase_offset for");
    const ValueId vptr = load(result(add(Op::Bitcast, types_.pointerTo(chars), std::vector<ValueId>(1, object))), chars);
    const InstId back = add(Op::Gep, types_.pointerTo(ptrdiffType()), std::vector<ValueId>(1, vptr));
    at(back).k = slot;
    std::vector<ValueId> moved(1, result(add(Op::Bitcast, chars, std::vector<ValueId>(1, object))));
    moved.push_back(load(result(back), ptrdiffType()));
    return result(add(Op::Gep, chars, moved));
}

// A member of a virtual base: the base's address, then where the member sits inside it, which is constant.
ValueId Lowering::virtualBaseMember(ValueId object, const Type &owner, const Member &m, TypeId type) {
    int baseAt = -1;
    for (const Type::BaseSpec &b : owner.bases())
        if (b.isVirtual && b.type->unqualified() == m.inVirtualBase->unqualified()) baseAt = b.offset;
    if (baseAt < 0) outside("a member of a virtual base the class does not lay out");
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(type))), std::vector<ValueId>(1, virtualBaseAddress(object, owner, *m.inVirtualBase)));
    at(g).k = m.offset - baseAt;
    return result(g);
}

// Whether a call's head `f` names the member function the parser reached, as `this->f()`: its last name is in the
// symbol where the ABI spells it; an operator() - a class object called by its name - is not.
bool Lowering::namesCalledFunction(const std::string &head, const std::string &symbol) const {
    std::string last = head.substr(head.rfind(':') == std::string::npos ? 0 : head.rfind(':') + 1);
    last = last.substr(0, last.find('<'));
    if (last.empty() || symbol.empty()) return false;
    // `operator=(o)`, `B::operator+(n)`: an operator function called by its name, which no object can be named.
    if (last.compare(0, 8, "operator") == 0 && (last.size() == 8 || !(std::isalnum(static_cast<unsigned char>(last[8])) || last[8] == '_')))
        return true;
    if (symbol[0] == '?')
        return symbol.compare(0, last.size() + 2, "?" + last + "@") == 0 || symbol.compare(0, last.size() + 4, "??$" + last + "@") == 0;
    // Each <length><name> stepped over whole, so `cl` and the head are seen only where a name begins (`12TemplateDeclE`,
    // `7Tms67477genAddrE`): an operator() anywhere is not the head; otherwise the head's own name followed by E or I is.
    for (int pass = 0; pass < 2; pass++)
        for (std::size_t i = 0; i < symbol.size(); ) {
            if (std::isdigit(static_cast<unsigned char>(symbol[i]))) {
                std::size_t n = 0;
                while (i < symbol.size() && std::isdigit(static_cast<unsigned char>(symbol[i]))) n = n * 10 + std::size_t(symbol[i++] - '0');
                if (pass == 1 && n == last.size() && symbol.compare(i, n, last) == 0 && i + n < symbol.size() &&
                    (symbol[i + n] == 'E' || symbol[i + n] == 'I'))
                    return true;
                i += n;
            } else if (pass == 0 && (symbol.compare(i, 3, "clE") == 0 || symbol.compare(i, 3, "clI") == 0)) {
                return false;
            } else {
                i++;
            }
        }
    const std::string spelt = std::to_string(last.size()) + last;     // and a name a literal's digits stepped past
    for (std::size_t at = symbol.find(spelt); at != std::string::npos; at = symbol.find(spelt, at + 1)) {
        const std::size_t end = at + spelt.size();
        if (at > 0 && std::isdigit(static_cast<unsigned char>(symbol[at - 1]))) continue;
        if (end < symbol.size() && (symbol[end] == 'E' || symbol[end] == 'I')) return true;
    }
    return false;
}

// The member object `m` of `m(x)`, found as `this`'s data member of that name - the class whose operator() the parser
// called, at its own offset; anything else (a global, a static member, an inherited ambiguity) stays outside.
Lowering::Val Lowering::functorMember(sema::TypedId head, const Type &self) {
    const Type &cls = *T(thisType_).pointee()->unqualified();
    if (cls.findMember(text(head)) == nullptr) outside("a class object called by its name");
    const Member &m = *cls.findMember(text(head));
    const Type &named = *(m.type->isReference() ? m.type->referent() : m.type);     // a reference member: the object it names
    if (m.ambiguous || m.inVirtualBase != nullptr || m.anonUnion != nullptr || m.width != 0 ||
        named.unqualified() != self.pointee()->unqualified())
        outside("a class object called by its name");
    const bool constant = T(thisType_).pointee()->isConst() && !m.isMutable && !m.type->isReference();
    const Type &mt = constant ? *types_.withConst(named.unqualified()) : named;
    const TypeId pt = tid(*types_.pointerTo(&mt));
    const InstId g = add(Op::Gep, m.type->isReference() ? tid(*types_.pointerTo(&T(pt))) : pt, std::vector<ValueId>(1, this_));
    at(g).k = m.offset;
    return Val(m.type->isReference() ? load(result(g), pt) : result(g), pt);
}

// [class.union.anon]/1: a member of an anonymous union in a block names the union's object - a static one the global
// the parser laid down under its symbol, any other a slot of its own made where a member is first named.
bool Lowering::anonymousUnionMember(sema::TypedId id) const {
    const sema::Resolution &r = tree_.resolution(id);
    if (syn(id).kind != syntax::Kind::Name || tree_.node(id).decl.valid() || r.what != sema::Resolution::Local || r.isThreadLocal ||
        !r.type.valid() || T(r.type).isReference())
        return false;
    if (r.symbol.empty()) return r.owner.valid() && T(r.owner).kind() == Kind::Union && T(r.owner).findMember(text(id)) != nullptr;
    for (const ::Global &g : module_.data.globals)
        if (g.symbol == r.symbol) return !g.isThreadLocal && T(g.type).kind() == Kind::Union && T(g.type).findMember(text(id)) != nullptr;
    return false;
}

Lowering::Val Lowering::unionMemberAddress(sema::TypedId id) {
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId pt = tid(*types_.pointerTo(&T(r.type)));
    if (!r.symbol.empty()) return Val(addrOf(r.symbol, pt), r.type);
    if (unionSlots_.count(r.owner.v) == 0) unionSlots_[r.owner.v] = entryAlloca(r.owner, "$union");
    return Val(result(add(Op::Bitcast, pt, std::vector<ValueId>(1, unionSlots_[r.owner.v]))), r.type);
}

// [class.mfct.non-static]/3: `B::m` in a member function is `(*this).B::m` - the parser's record its offset in `this`'s
// class, which the base's path is held to; a virtual base, a reference or a bit-field stays outside.
Lowering::Val Lowering::qualifiedMemberOfThis(sema::TypedId id) {
    const sema::Resolution &r = tree_.resolution(id);
    const std::string name = text(id).substr(text(id).rfind(':') + 1);
    if (!r.owner.valid() || !r.type.valid() || T(r.owner).unqualified()->findMember(name) == nullptr)
        broken("a qualified member the parser recorded no class for");
    const Type &cls = *T(thisType_).pointee()->unqualified(), &q = *T(r.owner).unqualified();
    const Member &m = *q.findMember(name);
    int found = &cls == &q ? 1 : 0, offset = 0;
    if (found == 0) basePaths(cls, q, 0, found, offset);
    if (found != 1 || m.offset + offset != r.serial || m.ambiguous || m.width != 0 || m.inVirtualBase != nullptr ||
        m.anonUnion != nullptr || m.type->isReference())
        outside("a qualified member the lowering does not reach");
    const Type &mt = T(r.type);
    if (!scalar(mt) && !mt.isArray() && !mt.isStructOrUnion()) outside("a member of type '" + mt.describe() + "'");
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(&mt)), std::vector<ValueId>(1, this_));
    at(g).k = r.serial;
    return Val(result(g), r.type);
}

// [expr.call]/1: `B::operator=(o)` in a member of a class derived from B whose copy assignment is trivial - the
// parser's record a value of B, naming no function: the base subobject of `this` assigned by its bytes.
bool Lowering::baseAssignNode(sema::TypedId id) const {
    const sema::Resolution &r = tree_.resolution(id);
    if (syn(id).kind != syntax::Kind::Call || count(id) != 2 || r.what != sema::Resolution::Value || !r.type.valid()) return false;
    const std::string &h = text(child(id, 0));
    return h.size() > 11 && h.compare(h.size() - 11, 11, "::operator=") == 0 && T(r.type).isStructOrUnion() &&
           !(assigned_ && assigned_(r.type));
}

Lowering::Val Lowering::baseAssigned(sema::TypedId id) {
    const Type &b = *T(tree_.resolution(id).type).unqualified();
    if (!this_.valid()) outside("a base's operator= where there is no `this`");
    const Val self(this_, tid(*T(thisType_).pointee()));
    const Val target = T(self.type).unqualified() == &b ? self : baseSubobject(self, b, "a base's operator= of no one base");
    if (T(target.type).isConst()) outside("a base's operator= on a const object");
    const Val from = classValue(child(id, 1), b);
    copyObject(target.v, from.v, b);
    return target;
}

// [over.call.object] on a namespace-scope class object called by its name, `g(5)`: its operator(), on that object.
bool Lowering::globalFunctor(sema::TypedId head, const std::string &symbol, const Type &self, Val &object) {
    const sema::Resolution &h = tree_.resolution(head);
    if (tree_.node(head).decl.valid() || namesCalledFunction(text(head), symbol) || !h.type.valid() || !self.isPointer()) return false;
    if (h.what != sema::Resolution::Global && !(h.what == sema::Resolution::StaticMember && h.serial != 1)) return false;
    const Type &g = T(h.type).isReference() ? *T(h.type).referent() : T(h.type);
    if (g.unqualified() != self.pointee()->unqualified()) return false;
    const Val o = globalAddress(h);
    object = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
    return true;
}

// The enclosing object's address in a closure that captured `this`: its `$this` member, the parser's name for it;
// none (an invalid value) in any other function.
// `this` as the class `want` sees it: the member function's own, or in a closure's body the one the closure captured.
Lowering::Val Lowering::ownThis(const Type &want) {
    if (!this_.valid() || T(thisType_).pointee()->unqualified() == want.pointee()->unqualified()) return Val(this_, thisType_);
    const Val outer = capturedThis();
    return outer.v.valid() && T(outer.type).pointee()->unqualified() == want.pointee()->unqualified() ? outer : Val();
}

Lowering::Val Lowering::capturedThis() {
    if (!this_.valid() || T(thisType_).pointee()->unqualified()->findMember("$this") == nullptr) return Val();
    const Member &held = *T(thisType_).pointee()->unqualified()->findMember("$this");
    if (!held.type->isPointer() || !held.type->pointee()->isStructOrUnion() || held.width != 0) return Val();
    const TypeId pt = tid(*held.type->unqualified());
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(&T(pt))), std::vector<ValueId>(1, this_));
    at(g).k = held.offset;
    return Val(load(result(g), pt), pt);
}

Lowering::Val Lowering::unary(sema::TypedId id) {
    const std::string &op = text(id);
    const sema::Resolution &mp = tree_.resolution(id);
    if (op == "&" && mp.what == sema::Resolution::Value && mp.type.valid() && T(mp.type).isMemberPointer()) return dataMemberPointer(id);
    // [over.over]: `&f` of an overload set the parameter chose from - the function the parser recorded on the `&`.
    if (op == "&" && mp.what == sema::Resolution::Function && !mp.symbol.empty() && mp.type.valid() && T(mp.type).isFunction()) {
        const TypeId pt = tid(*types_.pointerTo(&T(mp.type)));
        return Val(addrOf(mp.symbol, pt), pt);
    }
    if (count(id) != 1) outside("a unary of " + std::to_string(count(id)) + " parts");
    const sema::TypedId o = child(id, 0);
    if (op == "&") {
        // [conv.func]: `&f` and `f` are one address.
        if (syn(o).kind == syntax::Kind::Name && !tree_.node(o).decl.valid() && tree_.resolution(o).what == sema::Resolution::Function)
            return name(o);
        if (!isLvalueNode(o)) outside("an address of what is not an object");
        const Val a = lvalue(o);
        return Val(a.v, tid(*types_.pointerTo(&T(a.type))));
    }
    ValueId where;
    if (op == "++" || op == "--") return step(o, op == "++", true, where);
    const Val a = op == "!" ? tested(o) : decay(expr(o));
    const Type &t = T(a.type);
    if (op == "*") {
        if (t.isPointer() && t.pointee()->isFunction()) return a;      // the function it designates, read as its pointer again
        if (!t.isPointer() || t.pointee()->isVoid()) outside("a '*' of what is not an object pointer");
        const Type &e = *t.pointee();
        if (e.isArray()) return decay(Val(a.v, tid(e)));     // [expr.unary.op]/1: an lvalue array, which decays here
        if (!scalar(e)) outside("a read through a pointer to '" + e.describe() + "'");
        return readOf(a.v, tid(e));
    }
    if (op == "!") {
        if (!scalar(t) && !t.isNullPtr()) outside("a '!' of what is not a scalar");
        const TypeId b = tid(*types_.get(Kind::Bool));
        const Val tr = truth(a);
        std::vector<ValueId> ops;
        ops.push_back(tr.v);
        ops.push_back(iconst(b, 0));
        const InstId c = add(Op::ICmp, b, ops);
        at(c).cc = Cmp::Eq;
        return Val(result(c), b);
    }
    if (op == "+" && t.isPointer()) return a;      // [expr.unary.op]/7: a pointer's value
    if (!scalarArithmetic(t)) outside("a unary '" + op + "' of what is not a number");
    if (op == "+") return promote(a);
    if (op == "-") {
        const Val p = promote(a);
        return Val(result(add(T(p.type).isFloating() ? Op::FNeg : Op::Neg, p.type, std::vector<ValueId>(1, p.v))), p.type);
    }
    if (op == "~") {
        if (!t.isInteger()) outside("'~' of what is not an integer");
        const Val p = promote(a);
        return Val(result(add(Op::Not, p.type, std::vector<ValueId>(1, p.v))), p.type);
    }
    outside("a unary '" + op + "'");
    return Val();
}

// `++x`, `x++` and their decrements on a scalar object: one load, one add or gep, one store.
Lowering::Val Lowering::step(sema::TypedId target, bool increment, bool prefix, ValueId &where) {
    if (!isLvalueNode(target)) outside("a step of what is not an object");
    Member bf;
    const Val a = fieldAddress(target, bf);
    where = a.v;
    // [class.bit]: a bit-field steps in its promoted type and is put back in its bits; its address is no object's.
    if (bf.isBitField()) {
        const Val was = bitRead(a, bf);
        if (!T(was.type).isInteger() || T(was.type).isBool() || T(was.type).isEnumeration() || T(a.type).isConst()) outside("a step of what is not a scalar object");
        where = ValueId();
        const Val p = promote(was);
        const Val now = bitStore(a, bf, convert(Val(op2(increment ? Op::Add : Op::Sub, p.type, p.v, iconst(p.type, 1)), p.type), was.type));
        return prefix ? now : was;
    }
    const Type &t = T(a.type);
    if (t.isBool() && increment && !t.isConst()) {      // [expr.post.incr]/1 (deprecated): a bool's increment makes it true
        const ValueId old = load(a.v, a.type), made = iconst(a.type, 1);
        store(a.v, made);
        return Val(prefix ? made : old, a.type);
    }
    if (!scalar(t) || t.isBool() || t.isEnumeration() || t.isConst()) outside("a step of what is not a scalar object");
    if (t.isPointer() && (t.pointee()->isFunction() || !t.pointee()->isComplete())) outside("a step of a pointer to an incomplete type");
    const ValueId old = load(a.v, a.type);
    ValueId made;
    if (t.isPointer()) {
        const InstId g = add(Op::Gep, a.type, std::vector<ValueId>(1, old));
        at(g).k = (increment ? 1 : -1) * static_cast<long long>(t.pointee()->size(target_));
        made = result(g);
    } else if (t.isFloating()) {
        std::vector<ValueId> ops;
        ops.push_back(old);
        ops.push_back(fconst(a.type, 1));
        made = result(add(increment ? Op::FAdd : Op::FSub, a.type, ops));
    } else {
        // In the promoted type, as `x + 1` is, then back - which is what the parser writes for a `short`.
        const TypeId pt = promoted(a.type);
        const Val p = convert(Val(old, a.type), pt);
        std::vector<ValueId> ops;
        ops.push_back(p.v);
        ops.push_back(iconst(pt, 1));
        const Val sum(result(add(increment ? Op::Add : Op::Sub, pt, ops)), pt);
        made = convert(sum, a.type).v;
    }
    store(a.v, made);
    return Val(prefix ? made : old, a.type);
}

Lowering::Val Lowering::truth(Val v) {
    const TypeId b = tid(*types_.get(Kind::Bool));
    const Type &t = T(v.type);
    if (t.isBool()) return v;
    if (t.isMemberPointer()) return memberPointerCompare("!=", v, Val(nullMemberPointer(v.type), v.type));     // [conv.bool]
    if (!scalar(t) && !t.isNullPtr()) outside("a condition that is not a scalar");
    std::vector<ValueId> ops;
    ops.push_back(v.v);
    if (t.isFloating()) {
        const InstId z = add(Op::FConst, v.type, std::vector<ValueId>());
        at(z).bits = 0;
        ops.push_back(result(z));
        const InstId c = add(Op::FCmp, b, ops);
        at(c).cc = Cmp::Une;
        return Val(result(c), b);
    }
    if (t.isNullPtr()) return Val(iconst(b, 0), b);
    ops.push_back(t.isPointer() ? result(add(Op::Null, v.type, std::vector<ValueId>())) : iconst(v.type, 0));
    const InstId c = add(Op::ICmp, b, ops);
    at(c).cc = Cmp::Ne;
    return Val(result(c), b);
}

// [conv]: a scalar to another, as the parser's convertNode has them; to bool a comparison with zero.
Lowering::Val Lowering::convert(Val v, TypeId to, bool cast) {
    if (v.type == to) return v;
    const Type &from = T(v.type), &t = T(to);
    if (from.unqualified() == t.unqualified()) return Val(result(add(Op::Bitcast, to, std::vector<ValueId>(1, v.v))), to);
    if (t.isBool()) return truth(v);
    if (from.isNullPtr() && t.isMemberPointer()) return Val(nullMemberPointer(to), to);
    if (from.isMemberPointer() || t.isMemberPointer()) return memberPointerConversion(v, to);
    if (from.isNullPtr()) {
        if (!t.isPointer()) outside("a nullptr converted to '" + t.describe() + "'");
        return Val(result(add(Op::Null, to, std::vector<ValueId>())), to);
    }
    if (!scalar(from) || !scalar(t)) outside("a conversion of '" + from.describe() + "' to '" + t.describe() + "'");
    if (t.isPointer()) {
        if (from.isPointer()) {
            if (from.pointee()->unqualified()->isStructOrUnion() && t.pointee()->unqualified()->isStructOrUnion() &&
                from.pointee()->unqualified() != t.pointee()->unqualified())
                return toBase(v, to, cast);
            return Val(result(add(Op::Bitcast, to, std::vector<ValueId>(1, v.v))), to);
        }
        if (!cast) outside("a conversion of a number to a pointer");
        return Val(result(add(Op::IntToPtr, to, std::vector<ValueId>(1, v.v))), to);
    }
    if (from.isPointer()) {
        if (!cast || !t.isInteger()) outside("a conversion of a pointer to a number");
        return Val(result(add(Op::PtrToInt, to, std::vector<ValueId>(1, v.v))), to);
    }
    const bool ff = from.isFloating(), tf = t.isFloating();
    Op op = Op::Bitcast;
    if (!ff && !tf) {
        const int a = from.size(target_), b = t.size(target_);
        op = a < b ? (from.isSigned(target_) ? Op::SExt : Op::ZExt) : a > b ? Op::Trunc : Op::Bitcast;
    } else if (!ff) {
        op = from.isSigned(target_) ? Op::SiToFp : Op::UiToFp;
    } else if (!tf) {
        op = t.isSigned(target_) ? Op::FpToSi : Op::FpToUi;
    } else {
        const int a = from.size(target_), b = t.size(target_);
        op = a < b ? Op::FpExt : a > b ? Op::FpTrunc : Op::Bitcast;
    }
    return Val(result(add(op, to, std::vector<ValueId>(1, v.v))), to);
}

// A node's value converted to `to`: the literal 0 and `nullptr` are a null pointer where a pointer is wanted.
Lowering::Val Lowering::exprTo(sema::TypedId id, TypeId to) {
    if ((T(to).isPointer() || T(to).isNullPtr()) && isNullConstant(id)) return Val(result(add(Op::Null, to, std::vector<ValueId>())), to);
    if (T(to).isMemberPointer() && isNullConstant(id)) return Val(nullMemberPointer(to), to);
    return convert(T(to).isBool() ? tested(id) : decay(expr(id)), to);
}

Lowering::Val Lowering::promote(Val v) {
    const TypeId t = promoted(v.type);
    return t == v.type ? v : convert(v, t);
}

// An array is its first element's address; a function named as a value is already its address.
Lowering::Val Lowering::decay(Val v) {
    // A class a call hands back is no value (expr) - `f()->m` reaches its operator->, which the lowering does not take.
    if (!v.type.valid()) outside("a class value read where a value is wanted");
    const Type &t = T(v.type);
    if (t.isFunction()) return Val(v.v, tid(*types_.pointerTo(&t)));       // [conv.func]: its address
    if (!t.isArray()) return v;
    const TypeId to = tid(*types_.pointerTo(t.pointee()));
    return Val(result(add(Op::Bitcast, to, std::vector<ValueId>(1, v.v))), to);
}

Lowering::Val Lowering::pointerAdd(Val p, Val n) {
    const Type &pt = T(p.type);
    if (pt.pointee()->isFunction() || !pt.pointee()->isComplete() || pt.pointee()->isVoid()) outside("arithmetic on a pointer to an incomplete type");
    const TypeId pd = ptrdiffType();
    const Val index = convert(n, pd);
    std::vector<ValueId> ops;
    ops.push_back(index.v);
    ops.push_back(iconst(pd, pt.pointee()->size(target_)));
    const ValueId bytes = result(add(Op::Mul, pd, ops));
    std::vector<ValueId> g;
    g.push_back(p.v);
    g.push_back(bytes);
    return Val(result(add(Op::Gep, p.type, g)), p.type);
}

Lowering::Val Lowering::pointerSub(Val a, Val b) {
    const TypeId pd = ptrdiffType();
    if (T(a.type).pointee()->unqualified() != T(b.type).pointee()->unqualified() || !T(a.type).pointee()->isComplete())
        outside("a difference of two pointers apart in type");
    const ValueId x = result(add(Op::PtrToInt, pd, std::vector<ValueId>(1, a.v)));
    const ValueId y = result(add(Op::PtrToInt, pd, std::vector<ValueId>(1, b.v)));
    std::vector<ValueId> ops;
    ops.push_back(x);
    ops.push_back(y);
    const ValueId diff = result(add(Op::Sub, pd, ops));
    std::vector<ValueId> d;
    d.push_back(diff);
    d.push_back(iconst(pd, T(a.type).pointee()->size(target_)));
    return Val(result(add(Op::SDiv, pd, d)), pd);
}

bool Lowering::isNullConstant(sema::TypedId id) const {
    const syntax::Node &s = syn(id);
    if (s.kind == syntax::Kind::WordLit) return text(id) == "nullptr";
    if (s.kind == syntax::Kind::Paren && count(id) == 1) return isNullConstant(child(id, 0));
    const sema::TypedNode &n = tree_.node(id);
    return (s.kind == syntax::Kind::IntLit || s.kind == syntax::Kind::CharLit) && n.folded.has && n.folded.value == 0;
}

namespace {
struct Opcode { const char text[3]; Op op; bool compare; Cmp s, u, f; };
const Opcode kOps[] = {
    { "+", Op::Add, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq }, { "-", Op::Sub, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq },
    { "*", Op::Mul, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq }, { "/", Op::SDiv, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq },
    { "%", Op::SRem, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq }, { "<<", Op::Shl, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq },
    { ">>", Op::AShr, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq }, { "&", Op::And, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq },
    { "|", Op::Or, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq }, { "^", Op::Xor, false, Cmp::Eq, Cmp::Eq, Cmp::Oeq },
    { "==", Op::ICmp, true, Cmp::Eq, Cmp::Eq, Cmp::Oeq }, { "!=", Op::ICmp, true, Cmp::Ne, Cmp::Ne, Cmp::Une },
    { "<", Op::ICmp, true, Cmp::Slt, Cmp::Ult, Cmp::Olt }, { "<=", Op::ICmp, true, Cmp::Sle, Cmp::Ule, Cmp::Ole },
    { ">", Op::ICmp, true, Cmp::Sgt, Cmp::Ugt, Cmp::Ogt }, { ">=", Op::ICmp, true, Cmp::Sge, Cmp::Uge, Cmp::Oge },
};
}   // namespace

// The parser's arithmetic, comparison and logical operators: [expr.arith.conv] for two numbers, [expr.shift]
// promoting each alone, a pointer scaled, a pointer compared unsigned as it stands.
Lowering::Val Lowering::arithmetic(const std::string &op, Val a, Val b) {
    a = decay(a);
    b = decay(b);
    int opAt = -1;
    for (int i = 0; i < static_cast<int>(sizeof kOps / sizeof kOps[0]); i++) if (op == kOps[i].text) opAt = i;
    if (opAt < 0) outside("the operator '" + op + "'");
    const Opcode &found = kOps[opAt];
    const Type &ta = T(a.type), &tb = T(b.type);
    const bool nullA = ta.isNullPtr(), nullB = tb.isNullPtr();
    if ((!scalar(ta) && !nullA) || (!scalar(tb) && !nullB)) outside("'" + op + "' of what is not a scalar");
    if (ta.isMemberPointer() || tb.isMemberPointer()) outside("'" + op + "' of a pointer to a data member");
    const TypeId boolT = tid(*types_.get(Kind::Bool));
    if (found.compare && (ta.isPointer() || tb.isPointer() || nullA || nullB)) {
        if (!(ta.isPointer() || nullA) || !(tb.isPointer() || nullB)) outside("a pointer compared with a number");
        if (nullA && nullB) return Val(iconst(boolT, found.s == Cmp::Eq || found.s == Cmp::Sle || found.s == Cmp::Sge ? 1 : 0), boolT);
        const TypeId pt = ta.isPointer() ? a.type : b.type;
        if (nullA) a = convert(a, pt);
        if (nullB) b = convert(b, pt);
        // [expr.eq]/2: a pointer to a class and one to its base compare as pointers to the base.
        if (ta.isPointer() && tb.isPointer() && ta.pointee()->isStructOrUnion() && tb.pointee()->isStructOrUnion()) {
            if (derivesFrom(*tb.pointee(), *ta.pointee())) b = toBase(b, a.type, false);
            else if (derivesFrom(*ta.pointee(), *tb.pointee())) a = toBase(a, b.type, false);
        }
        if (T(a.type).isPointer() && T(b.type).isPointer() && T(a.type).pointee()->unqualified() != T(b.type).pointee()->unqualified() &&
            !T(a.type).pointee()->isVoid() && !T(b.type).pointee()->isVoid())
            outside("two pointers to different types compared");
        if (a.type != b.type) b = Val(result(add(Op::Bitcast, a.type, std::vector<ValueId>(1, b.v))), a.type);
        std::vector<ValueId> ops;
        ops.push_back(a.v);
        ops.push_back(b.v);
        const InstId c = add(Op::ICmp, boolT, ops);
        at(c).cc = found.u;
        return Val(result(c), boolT);
    }
    if (nullA || nullB) outside("arithmetic on a nullptr");
    if (op == "+" && ta.isPointer() && tb.isInteger()) return pointerAdd(a, b);
    if (op == "+" && ta.isInteger() && tb.isPointer()) return pointerAdd(b, a);
    if (op == "-" && ta.isPointer() && tb.isInteger()) {
        const Val p = promote(b);
        return pointerAdd(a, Val(result(add(Op::Neg, p.type, std::vector<ValueId>(1, p.v))), p.type));
    }
    if (op == "-" && ta.isPointer() && tb.isPointer()) return pointerSub(a, b);
    // [expr.rel]/5, [expr.eq]/4: two of one scoped enumeration compare as its integers; nothing else of one is arithmetic.
    const bool scoped = found.compare && ta.isScopedEnumeration() && ta.unqualified() == tb.unqualified();
    if (!scoped && (!scalarArithmetic(ta) || !scalarArithmetic(tb))) outside("'" + op + "' of a pointer");
    if ((op == "%" || op == "<<" || op == ">>" || op == "&" || op == "|" || op == "^") && (!ta.isInteger() || !tb.isInteger()))
        outside("'" + op + "' of what is not an integer");
    if (op == "<<" || op == ">>") {
        const Val x = promote(a), y = promote(b);
        std::vector<ValueId> ops;
        ops.push_back(x.v);
        ops.push_back(convert(y, x.type).v);
        const Op o = op == "<<" ? Op::Shl : T(x.type).isSigned(target_) ? Op::AShr : Op::LShr;
        return Val(result(add(o, x.type, ops)), x.type);
    }
    const TypeId t = usualArithmetic(a.type, b.type);
    const Type &tt = T(t);
    const Val x = convert(a, t), y = convert(b, t);
    std::vector<ValueId> ops;
    ops.push_back(x.v);
    ops.push_back(y.v);
    if (found.compare) {
        const InstId c = add(tt.isFloating() ? Op::FCmp : Op::ICmp, boolT, ops);
        at(c).cc = tt.isFloating() ? found.f : tt.isSigned(target_) ? found.s : found.u;
        return Val(result(c), boolT);
    }
    Op o = found.op;
    if (tt.isFloating()) {
        o = o == Op::Add ? Op::FAdd : o == Op::Sub ? Op::FSub : o == Op::Mul ? Op::FMul : Op::FDiv;
    } else if (!tt.isSigned(target_)) {
        if (o == Op::SDiv) o = Op::UDiv;
        if (o == Op::SRem) o = Op::URem;
    }
    return Val(result(add(o, t, ops)), t);
}

Lowering::Val Lowering::binary(const std::string &op, sema::TypedId l, sema::TypedId r) {
    if (op == "&&" || op == "||") return logical(op == "&&", l, r);
    // [expr.eq]/2: a pointer to a member function against a null is its code word against a null pointer, on both ABIs.
    const bool equality = op == "==" || op == "!=";
    Val a = equality && memberFunctionAgainstNull(l, r) ? codeWord(l) : expr(l);
    Val b = equality && memberFunctionAgainstNull(r, l) ? codeWord(r) : expr(r);
    // A pointer against the literal 0: the null pointer constant takes the pointer's type ([expr.eq]/2). In `p + 0` and
    // `p - 0` the 0 is an integer ([expr.add]/1).
    if (op == "+" || op == "-") return arithmetic(op, a, b);
    if (T(a.type).isPointer() && isNullConstant(r)) b = Val(result(add(Op::Null, a.type, std::vector<ValueId>())), a.type);
    else if (T(b.type).isPointer() && isNullConstant(l)) a = Val(result(add(Op::Null, b.type, std::vector<ValueId>())), b.type);
    else if (T(a.type).isNullPtr() && isNullConstant(r)) b = Val(result(add(Op::Null, a.type, std::vector<ValueId>())), a.type);
    else if (T(b.type).isNullPtr() && isNullConstant(l)) a = Val(result(add(Op::Null, b.type, std::vector<ValueId>())), b.type);
    if (T(a.type).isMemberPointer() || T(b.type).isMemberPointer()) {
        if (T(a.type).isMemberPointer() && isNullConstant(r)) b = Val(nullMemberPointer(a.type), a.type);
        else if (T(b.type).isMemberPointer() && isNullConstant(l)) a = Val(nullMemberPointer(b.type), b.type);
        return memberPointerCompare(op, a, b);
    }
    return arithmetic(op, a, b);
}

// `a && b` and `a || b`: the second operand in a block of its own, the answer a bool parameter of the merge.
Lowering::Val Lowering::logical(bool isAnd, sema::TypedId l, sema::TypedId r) {
    const TypeId boolT = tid(*types_.get(Kind::Bool));
    const Val a = truth(tested(l));
    const BlockId rhs = newBlock(), merge = newBlock();
    // The merge's parameter: the short-circuit value from here, the second operand's truth from the other block.
    const std::vector<ValueId> decided(1, iconst(boolT, isAnd ? 0 : 1));
    if (isAnd) condbr(a.v, rhs, merge, std::vector<ValueId>(), decided); else condbr(a.v, merge, rhs, decided);
    place(rhs);
    skippable_++;
    const Val b = truth(tested(r));
    skippable_--;
    br(merge, std::vector<ValueId>(1, b.v));
    place(merge);
    return Val(param(merge, boolT), boolT);
}

// [expr.cond]/6 for scalars: both arms converted to one type, the answer the merge's parameter.
Lowering::Val Lowering::conditional(sema::TypedId id) {
    if (count(id) != 3) outside("a conditional of " + std::to_string(count(id)) + " parts");
    // Scalar arms apart in const are read in their own branches, as any prvalue conditional's are.
    if (isLvalueNode(id) && !constApartScalars(id)) {
        const Val a = lvalue(id);
        const Type &t = T(a.type);
        if (t.isArray()) return decay(a);
        if (!scalar(t)) outside("a conditional of lvalues of type '" + t.describe() + "'");
        return readOf(a.v, a.type);
    }
    const Val c = truth(tested(child(id, 0)));
    const BlockId a = newBlock(), b = newBlock(), merge = newBlock();
    condbr(c.v, a, b);
    // The arms are typed first, which the parser does too: the result type decides what each arm converts to.
    const sema::TypedNode &xn = tree_.node(child(id, 1)), &yn = tree_.node(child(id, 2));
    if (xn.type == nullptr || yn.type == nullptr) outside("a conditional's arm not typed");
    if (xn.type->isVoid() && yn.type->isVoid()) return voidConditional(id, a, b, merge);
    const TypeId txid = xn.type->isArray() ? tid(*types_.pointerTo(xn.type->pointee())) : tid(*xn.type);
    const TypeId tyid = yn.type->isArray() ? tid(*types_.pointerTo(yn.type->pointee())) : tid(*yn.type);
    const Type &tx = T(txid), &ty = T(tyid);
    if (!(scalar(tx) || tx.isNullPtr()) || !(scalar(ty) || ty.isNullPtr())) outside("a conditional of what is not a scalar");
    TypeId t;
    if (scalarArithmetic(tx) && scalarArithmetic(ty)) {
        // [expr.cond]/6: arms of one type give that type, as the typer says (the parser promotes and converts back).
        const bool oneType = tx.unqualified() == ty.unqualified();
        t = oneType ? tid(*tx.unqualified()) : usualArithmetic(tid(tx), tid(ty));
    } else if (literalPointers(id, tx, ty)) {
        t = tid(*tree_.node(id).type);
    } else if (&tx == &ty) {
        t = tid(tx);
    } else if (tx.unqualified() == ty.unqualified()) {
        t = tid(*tx.unqualified());
    } else if (tx.isPointer() && (ty.isNullPtr() || isNullConstant(child(id, 2)))) {
        t = tid(tx);
    } else if (ty.isPointer() && (tx.isNullPtr() || isNullConstant(child(id, 1)))) {
        t = tid(ty);
    } else if (tx.isMemberPointer() && isNullConstant(child(id, 2))) {
        t = tid(*tx.unqualified());
    } else if (ty.isMemberPointer() && isNullConstant(child(id, 1))) {
        t = tid(*ty.unqualified());
    } else if (tx.isPointer() && ty.isPointer() && compositePointer(id, tx, ty)) {
        t = tid(*tree_.node(id).type);
    } else {
        outside("a conditional of '" + tx.describe() + "' and '" + ty.describe() + "'");
    }
    place(a);
    skippable_++;
    const Val x = exprTo(child(id, 1), t);       // an arm that is the literal 0 is the null pointer, [conv.ptr]/1
    br(merge, std::vector<ValueId>(1, x.v));
    place(b);
    const Val y = exprTo(child(id, 2), t);
    skippable_--;
    br(merge, std::vector<ValueId>(1, y.v));
    place(merge);
    return Val(param(merge, t), t);
}

// [expr.cond]/4: two scalar arms of one type but for const, which an lvalue conditional of them meets at the const one.
bool Lowering::constApartScalars(sema::TypedId id) const {
    const sema::TypedNode &x = tree_.node(child(id, 1)), &y = tree_.node(child(id, 2));
    return x.type != nullptr && y.type != nullptr && x.type != y.type && x.type->unqualified() == y.type->unqualified() && scalar(*x.type);
}

// [expr.cond]/3: two class lvalues of one type but for const are an lvalue of the const type - no copy is made.
bool Lowering::constApartClasses(sema::TypedId id) const {
    if (count(id) != 3 || !isLvalueNode(child(id, 1)) || !isLvalueNode(child(id, 2))) return false;
    const sema::TypedNode &x = tree_.node(child(id, 1)), &y = tree_.node(child(id, 2));
    return x.type != nullptr && y.type != nullptr && x.type != y.type && x.type->unqualified() == y.type->unqualified() &&
           x.type->isStructOrUnion();
}

// [expr.cond]/2: both arms void - `assert`'s `(void)0 : abort()`, a call in each - run for their effects in their own
// branches, a temporary either makes under the arm's flag (skippable_); the conditional is no value.
Lowering::Val Lowering::voidConditional(sema::TypedId id, BlockId a, BlockId b, BlockId merge) {
    for (std::uint32_t arm = 1; arm <= 2; arm++) {
        sema::TypedId x = child(id, arm);
        while ((syn(x).kind == syntax::Kind::Paren || syn(x).kind == syntax::Kind::Cast) && count(x) == 1) x = child(x, 0);
        if (syn(x).kind == syntax::Kind::Throw) outside("a conditional whose arm throws");
    }
    place(a);
    skippable_++;
    expr(child(id, 1));
    br(merge, std::vector<ValueId>());
    place(b);
    expr(child(id, 2));
    skippable_--;
    br(merge, std::vector<ValueId>());
    place(merge);
    return Val(ValueId(), tid(*types_.get(Kind::Void)));
}

// C90 6.1.4: a string literal is `char []`, so C's conditional over one is the parser's `char *` where the typer's
// arm is `const char *` - pointers to one type but for cv, met at the node's own less qualified pointer.
bool Lowering::literalPointers(sema::TypedId id, const Type &tx, const Type &ty) const {
    if (tree_.node(id).type == nullptr || !tree_.node(id).type->isPointer() || !tx.isPointer() || !ty.isPointer()) return false;
    const Type &to = *tree_.node(id).type->pointee();
    return !to.isConst() && (tx.pointee()->isConst() || ty.pointee()->isConst()) && !to.isFunction() &&
           tx.pointee()->unqualified() == to.unqualified() && ty.pointee()->unqualified() == to.unqualified();
}

// [expr.cond]/6 with [expr]/13: two pointers whose composite pointer type the typer gave the node - the pointees one
// type apart in cv, a pointer to void, or a class and its base - each arm converted to it.
bool Lowering::compositePointer(sema::TypedId id, const Type &tx, const Type &ty) const {
    if (tree_.node(id).type == nullptr || !tree_.node(id).type->isPointer()) return false;
    const Type &c = *tree_.node(id).type;
    const Type &cp = *c.pointee()->unqualified();
    const auto fits = [&](const Type &a) -> bool {
        const Type &ap = *a.pointee();
        if (ap.isConst() && !c.pointee()->isConst()) return false;
        if (ap.unqualified() == &cp || (cp.isVoid() && !ap.isFunction())) return true;
        // [conv.qual]: pointers a level or more down, one type but for cv - the typer's composite is the wider.
        if (ap.isPointer() && cp.isPointer()) return sameBelowCv(ap, cp);
        return ap.unqualified()->isStructOrUnion() && cp.isStructOrUnion();
    };
    return fits(tx) && fits(ty);
}

// `a = b` converts b to a's type; `a op= b` is `a = a op b` with a read once.
Lowering::Val Lowering::assign(sema::TypedId id) {
    Val target;
    return assignScalar(id, target);
}

// The assignment, its value; `target` the left object it names, for an `int &` bound to it ([expr.ass]/1).
Lowering::Val Lowering::assignScalar(sema::TypedId id, Val &target) {
    const std::string &op = text(id);
    if (count(id) != 2) outside("an assignment of " + std::to_string(count(id)) + " parts");
    if (syn(child(id, 1)).kind == syntax::Kind::Other && text(child(id, 1)) == "{}") return bracedAssign(id, target);
    { Val c; if (classAssign(id, c)) return Val(); }     // a class's value is no value: the statement is the assignment
    const sema::TypedId tn = child(id, 0);
    if (!isLvalueNode(tn)) outside("an assignment to what is not an object");
    Member bf;
    target = fieldAddress(tn, bf);
    if (bf.isBitField()) { const Val v = bitAssign(id, target, bf); target = Val(); return v; }
    const Type &t = T(target.type);
    // [class.copy]/18: a plain class's implicit copy assignment copies its bytes; a written operator= is a call.
    if (op == "=" && plainClass(t) && !t.isConst() && !(assigned_ && assigned_(t.id())) && objectNode(child(id, 1))) {
        Val from = object(child(id, 1));
        if (t.isMemberFunctionPointer() && T(from.type).unqualified() != t.unqualified()) {
            memberFunctionPointerInto(target.v, from, t);
            return target;
        }
        if (T(from.type).isStructOrUnion() && T(from.type).unqualified() != t.unqualified())
            from = baseSubobject(from, t, "a class assigned from another type");    // [class.copy]/12: its base's bytes
        if (T(from.type).unqualified() != t.unqualified()) outside("a class assigned from another type");
        copyObject(target.v, from.v, t);
        return target;
    }
    if (!scalar(t) || t.isConst()) outside("an assignment to what is not a scalar object");
    Val value;
    if (op == "=") {
        value = exprTo(child(id, 1), target.type);
    } else {
        if (t.isEnumeration()) outside("a compound assignment to an enumeration");     // a bool's is `b = b op v` ([expr.ass]/7)
        const Val old(load(target.v, target.type), target.type);
        value = arithmetic(op.substr(0, op.size() - 1), old, expr(child(id, 1)));
    }
    value = convert(value, target.type);
    store(target.v, value.v);
    return value;
}

// [expr.ass]/9: `x = {...}` - a scalar takes the one value, or its zero for `{}`; a class whose assignment is its bytes
// takes the temporary the braces make, as bracedArgument makes one for a parameter. `target` the left object.
Lowering::Val Lowering::bracedAssign(sema::TypedId id, Val &target) {
    const sema::TypedId tn = child(id, 0), vn = child(id, 1);
    if (text(id) != "=" || !isLvalueNode(tn)) outside("a braced list assigned to what is not an object");
    Member bf;
    target = fieldAddress(tn, bf);
    const Type &t = T(target.type);
    if (bf.isBitField() || t.isConst()) outside("a braced list assigned to a bit-field or a const");
    if (scalar(t)) {
        if (count(vn) > 1) outside("a scalar assigned a braced list of " + std::to_string(count(vn)) + " values");
        const Val v = count(vn) == 0 ? Val(zeroOf(target.type), target.type) : convert(exprTo(child(vn, 0), target.type), target.type);
        store(target.v, v.v);
        return v;
    }
    ValueId made;
    if (!t.isStructOrUnion() || (assigned_ && assigned_(t.id())) || !bracedArgument(vn, t, made))
        outside("a braced list assigned to a '" + t.describe() + "'");
    copyObject(target.v, made, t);
    return target;
}

// [expr.ass]/1: `a = b` or `a op= b` on a scalar object the lowering assigns - an lvalue naming a.
bool Lowering::scalarAssignNode(sema::TypedId id) const {
    if (count(id) != 2 || tree_.node(child(id, 0)).type == nullptr) return false;
    const Type &t = *tree_.node(child(id, 0)).type;
    return scalar(t) && !t.isConst() && isLvalueNode(child(id, 0));
}

// [class.copy]/18 and /25 for a class that is not plain: the copy or move assignment the parser called, by its record,
// on the left object, the right bound to its parameter; or, where the class has no operator= of its own, the right
// object's bytes copied over the left's, as the parser's assignment copies them. `out` is the object it yields.
bool Lowering::classAssign(sema::TypedId id, Val &out) {
    const sema::TypedId tn = child(id, 0), vn = child(id, 1);
    const TypeId lt = TypeTable::id(tree_.node(tn).type);
    if (text(id) != "=" || !lt.valid() || !T(lt).isStructOrUnion() || !T(lt).isComplete()) return false;
    if (syn(vn).kind == syntax::Kind::Other && text(vn) == "{}") return false;     // bracedAssign's
    const Type &t = *T(lt).unqualified();
    std::string symbol;
    TypeId sig;
    const bool called = assignCall_ && assignCall_(tree_.node(vn).syntax, vn, symbol, sig);
    if (!called && (plainClass(t) || (assigned_ && assigned_(t.id())))) return false;     // a plain class's copy assignment written by hand is called
    if (!isLvalueNode(tn)) outside("a class assigned to what is not an object");
    const Val target = lvalue(tn);
    if (T(target.type).isConst() || T(target.type).unqualified() != &t) outside("a class assigned to a const or another object");
    out = target;
    if (!called) {
        const Val from = classValue(vn, t);
        copyObject(target.v, from.v, t);
        return true;
    }
    const Type &ft = T(sig);
    if (!ft.isFunction() || ft.params().size() != 2 || !ft.params()[0]->isPointer() || ft.params()[0]->pointee()->unqualified() != &t ||
        !ft.params()[1]->isReference() || !ft.returns()->isPointer())
        outside("an assignment's operator= of another shape");
    CallInfo info;
    info.symbol = symbol;
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, target.v))));
    const Val r = callTail(sig, info, ops, 1, std::vector<sema::TypedId>(1, vn), false);
    out = Val(r.v, tid(t));      // [over.ass]: what the operator= returns, the object it names
    return true;
}

// A class value's object for a copy of its bytes: a temporary built in a slot of this frame, a call's result with a
// destructor (the full expression's to destroy), or any object objectNode takes.
Lowering::Val Lowering::classValue(sema::TypedId id, const Type &t) {
    ValueId made;
    if (convertedTemporary(id, t, true, made)) return Val(made, tid(*t.unqualified()));    // [over.ics.user]: `c = i` through C(const I &)
    if (!classObjectNode(id)) outside("a class assigned from what is not an object");
    Val v = classObject(id);
    if (T(v.type).isStructOrUnion() && T(v.type).unqualified() != t.unqualified())
        v = baseSubobject(v, t, "a class assigned from another type");    // [class.copy]/12: the base subobject's bytes
    if (T(v.type).unqualified() != t.unqualified()) outside("a class assigned from another type");
    return v;
}

// A call of the function the parser recorded, by its symbol, or through a pointer to a function.
// [conv.ptr]/3: a pointer to a class to one to its unambiguous non-virtual base, by the base's offset in the class,
// a null pointer kept null. A cast down, across, or to a virtual base stays outside.
Lowering::Val Lowering::toBase(Val v, TypeId to, bool cast) {
    const Type &from = *T(v.type).pointee()->unqualified(), &base = *T(to).pointee()->unqualified();
    // A virtual base, direct or not, which [class.mi]/4 makes one subobject however many paths reach it.
    for (const Type::BaseSpec &b : from.bases())
        if (b.isVirtual && b.type->unqualified() == &base) {
            const Val nonNull = truth(v);
            const BlockId step = newBlock(), null = newBlock(), merge = newBlock();
            condbr(nonNull.v, step, null);
            place(step);
            br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, to, std::vector<ValueId>(1, virtualBaseAddress(v.v, from, base))))));
            place(null);
            br(merge, std::vector<ValueId>(1, result(add(Op::Null, to, std::vector<ValueId>()))));
            place(merge);
            return Val(param(merge, to), to);
        }
    int found = 0, offset = 0;
    basePaths(from, base, 0, found, offset);
    // [expr.static.cast]/11: a cast down from a non-virtual base to the class steps back by the base's offset.
    if (found == 0 && cast) {
        basePaths(base, from, 0, found, offset);
        offset = -offset;
    }
    // [expr.cast]/4: classes neither derived from the other - a C-style cast is then a reinterpret_cast, the same address.
    if (found == 0 && cast) return Val(result(add(Op::Bitcast, to, std::vector<ValueId>(1, v.v))), to);
    if (found != 1) outside("a conversion of a pointer to a class to one that is not its base");
    if (offset == 0) return Val(result(add(Op::Bitcast, to, std::vector<ValueId>(1, v.v))), to);
    const Val nonNull = truth(v);
    const BlockId step = newBlock(), null = newBlock(), merge = newBlock();
    condbr(nonNull.v, step, null);
    place(step);
    const InstId g = add(Op::Gep, to, std::vector<ValueId>(1, v.v));
    at(g).k = offset;
    br(merge, std::vector<ValueId>(1, result(g)));
    place(null);
    br(merge, std::vector<ValueId>(1, result(add(Op::Null, to, std::vector<ValueId>()))));
    place(merge);
    return Val(param(merge, to), to);
}

// Every path from `cls` down its direct bases to `base`, as the parser walks them; a virtual one stays outside.
void Lowering::basePaths(const Type &cls, const Type &base, int at, int &found, int &offset) {
    for (const Type::BaseSpec &b : cls.bases()) {
        if (!b.direct) continue;
        const Type &bt = *b.type->unqualified();
        if (b.isVirtual) {
            int through = &bt == &base ? 1 : 0, ignored = 0;
            if (through == 0) basePaths(bt, base, 0, through, ignored);
            if (through != 0) outside("a conversion through a virtual base");
            continue;
        }
        if (&bt == &base) { found++; offset = at + b.offset; }
        else basePaths(bt, base, at + b.offset, found, offset);
    }
}

// [basic.link]/6: a name a block's `extern` declared - a local's record with a symbol and no `var` - is that global.
bool Lowering::blockExtern(const sema::Resolution &r) { return r.what == sema::Resolution::Local && !r.symbol.empty(); }

// Whether the program's global of this symbol is a thread_local: a block-scope one's record is made before its mark.
bool Lowering::threadLocalGlobal(const std::string &symbol) const {
    for (const ::Global &g : module_.data.globals)
        if (g.symbol == symbol) return g.isThreadLocal;
    return false;
}

// [expr.pseudo]: `p->~T()` of a scalar or a class with nothing to destroy ends no one's life but by name - the
// object is evaluated and nothing more is done. The syntax notes the call as the member alone, or inside a call.
bool Lowering::pseudoDestructor(sema::TypedId member, const sema::Resolution &called) {
    const std::string &t = text(member);
    const bool arrow = t.compare(0, 2, "->") == 0;
    const std::string name = t.size() > (arrow ? 2u : 1u) ? t.substr(arrow ? 2 : 1) : std::string();
    // `p->S::~S()` is noted as its whole qualified name; only the object's own class's is taken, a base's destroying less.
    const std::size_t q = name.find("::~");
    if (count(member) != 1 || name.empty() || (name[0] != '~' && q == std::string::npos)) return false;
    const Val o = arrow ? decay(expr(child(member, 0))) : lvalue(child(member, 0));
    if (arrow && !T(o.type).isPointer()) outside("a destructor called through what is not a pointer");
    Val obj = arrow ? Val(o.v, tid(*T(o.type).pointee())) : o;
    // `p->~Base()` through a typedef or `q->B::~B()`, the parser's call a base's destructor: that base subobject's life ended alone.
    if (T(obj.type).isStructOrUnion() && called.what == sema::Resolution::Call && destructor_)
        for (const Type::BaseSpec &b : T(obj.type).unqualified()->bases())
            if (b.type->hasDestructor() && destructor_(b.type->id()) == called.symbol) {
                obj = baseSubobject(obj, *b.type, "a destructor named through a base reached twice");
                break;
            }
    const Type &ot = T(obj.type);
    if (q != std::string::npos) {
        const std::string qual = name.substr(0, q), own = ot.unqualified()->isStructOrUnion() ? ot.unqualified()->localName() : std::string();
        if (own.empty() || name.substr(q + 3) != own || qual.substr(qual.rfind(':') == std::string::npos ? 0 : qual.rfind(':') + 1) != own)
            outside("a destructor named through another class");
    }
    if (scalar(ot) || plainClass(*ot.unqualified())) return true;
    // A class with no destructor of its own, a constructor or a vptr notwithstanding: the call does nothing.
    if (ot.unqualified()->isStructOrUnion() && ot.unqualified()->isComplete() && !ot.unqualified()->hasDestructor()) return true;
    // [class.dtor]/14: a class's own destructor, called on the object; a virtual one, unqualified, through the slot the
    // parser read - Itanium's D1, Microsoft's ??_G given 0, as deleteDestroying reads D0 and ??_G given 1.
    const Type &cls = *ot.unqualified();
    if (!cls.isStructOrUnion() || cls.hasVirtualBase()) outside("a destructor called by name");
    if (called.what == sema::Resolution::Call && called.indirect && called.vslot >= 0 && q == std::string::npos && called.type.valid()) {
        const Type &ft = T(called.type);
        if (!ft.isFunction() || ft.params().empty() || !ft.params()[0]->isPointer()) broken("a destructor whose type was not recorded");
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, obj.v))));
        if (ft.params().size() > 1) ops.push_back(iconst(tid(*ft.params()[1]), 0));
        ops.insert(ops.begin(), virtualCallee(ops[0], called.type, called.vslot));
        CallInfo info;
        info.signature = called.type;
        info.namedArgs = static_cast<int>(ft.params().size());
        const std::uint32_t callIndex = static_cast<std::uint32_t>(F().calls.size());
        F().calls.push_back(info);
        at(callOrInvoke(ft.returns()->isVoid() ? TypeId() : tid(*ft.returns()), ops)).call = callIndex;
        return true;
    }
    const std::string sym = destructor_ ? destructor_(cls.id()) : std::string();
    if (sym.empty() || sym.find_first_of(" ()*&[") != std::string::npos) broken("a destructor called by name whose symbol is not recorded");
    if (cls.hasVptr() && !(called.what == sema::Resolution::Call && called.symbol == sym && !called.indirect))
        outside("a destructor called by name");
    // `p->~Base()`, a typedef naming a base, destroys that base alone: taken where the parser's call is this one, or the name is.
    if (!(called.what == sema::Resolution::Call && called.symbol == sym) && name.substr(q == std::string::npos ? 1 : q + 3) != cls.localName())
        outside("a destructor named through another class");
    const TypeId self = tid(*types_.pointerTo(&cls));
    CallInfo info;
    info.symbol = sym;
    info.hasThis = true;
    info.signature = types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, self));
    info.namedArgs = 1;
    info.byName = true;
    Function &f = F();
    const std::uint32_t callIndex = static_cast<std::uint32_t>(f.calls.size());
    f.calls.push_back(info);
    const InstId c = callOrInvoke(TypeId(), std::vector<ValueId>(1, result(add(Op::Bitcast, self, std::vector<ValueId>(1, obj.v)))));
    at(c).call = callIndex;
    return true;
}

// A `typeid` the parser recorded: its `sizeof`-kind node carries the type_info's symbol, or none for a polymorphic glvalue.
bool Lowering::typeidNode(sema::TypedId id) const {
    std::string sym;
    return syn(id).kind == syntax::Kind::Sizeof && text(id).compare(0, 6, "typeid") == 0 && typeid_ && typeid_(tree_.node(id).syntax, sym);
}

// [expr.typeid]: an lvalue of `const std::type_info` - the symbol's object for a type or a non-polymorphic operand, which
// is not evaluated; for a polymorphic glvalue the one the object's vptr names, a word below its address point on Itanium
// and `__RTtypeid`'s answer on Microsoft, as the parser lowers it.
Lowering::Val Lowering::typeidAddress(sema::TypedId id) {
    const sema::TypedNode &n = tree_.node(id);
    std::string sym;
    if (!typeid_ || !typeid_(n.syntax, sym) || n.type == nullptr || !n.type->isStructOrUnion()) broken("a typeid not recorded");
    const TypeId info = TypeTable::id(n.type), infoPtr = tid(*types_.pointerTo(n.type));
    if (!sym.empty()) return Val(addrOf(sym, infoPtr), info);
    if (count(id) != 1 || !isLvalueNode(child(id, 0))) outside("a typeid of a polymorphic value that is not an object");
    const Val o = lvalue(child(id, 0));
    if (!T(o.type).isStructOrUnion() || !T(o.type).unqualified()->polymorphic()) outside("a typeid read at run time of what is not polymorphic");
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    const ValueId obj = result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, o.v)));
    if (target_.microsoftNames()) {
        const Val got = runtimeCall("__RTtypeid", voidPtr, std::vector<ValueId>(1, obj));
        return Val(result(add(Op::Bitcast, infoPtr, std::vector<ValueId>(1, got.v))), info);
    }
    const TypeId slotPtr = tid(*types_.pointerTo(&T(infoPtr)));
    const ValueId vptr = load(result(add(Op::Bitcast, slotPtr, std::vector<ValueId>(1, obj))), infoPtr);
    const InstId back = add(Op::Gep, slotPtr, std::vector<ValueId>(1, result(add(Op::Bitcast, slotPtr, std::vector<ValueId>(1, vptr)))));
    at(back).k = -target_.sizeOf(Kind::Pointer);
    return Val(load(result(back), infoPtr), info);
}

// `__builtin_va_start(p)` and `__builtin_va_arg(p, T)`, the forms <stdarg.h> spells the macros by, recorded as a call of
// no function over the list's address: va_start the op alone, va_arg the T the typer took from the parser (whose rules
// promote and refuse an aggregate). The selector reads both with the walker's own code over the save area its prologue lays.
bool Lowering::vaBuiltinNode(sema::TypedId id) const {
    return syn(id).kind == syntax::Kind::Call && text(id).compare(0, 13, "__builtin_va_") == 0;
}

Lowering::Val Lowering::vaBuiltin(sema::TypedId id) {
    if (count(id) != 1) outside("a va builtin of another shape");
    const Val list = decay(expr(child(id, 0)));
    if (!list.type.valid() || !T(list.type).isPointer()) outside("a va_list that is not a pointer");
    if (text(id) == "__builtin_va_start") { add(Op::VaStart, TypeId(), std::vector<ValueId>(1, list.v)); return Val(); }
    const TypeId want = TypeTable::id(tree_.node(id).type);
    if (!want.valid() || !scalar(T(want)) || T(want).isX87(target_)) outside("a va_arg of type '" + (want.valid() ? T(want).describe() : std::string("?")) + "'");
    const TypeId t = tid(*T(want).unqualified());
    return Val(result(add(Op::VaArg, t, std::vector<ValueId>(1, list.v))), t);
}

// A function declared in a block ([basic.link]/6): its name there is no object's - no pointer, reference or class to call.
bool Lowering::blockFunction(sema::TypedId name) const {
    const TypeId t = TypeTable::id(tree_.node(name).type);
    return !t.valid() || !(T(t).isPointer() || T(t).isReference() || T(t).isStructOrUnion());
}

Lowering::Val Lowering::call(sema::TypedId id) {
    const bool sret = intoSret_;
    intoSret_ = false;
    const std::uint32_t n = count(id);
    if (n == 0) outside("a call of nothing");
    const sema::TypedId head = child(id, 0);
    const sema::Resolution &r = tree_.resolution(id);
    if (r.what == sema::Resolution::Temporary && !r.symbol.empty()) outside("a class temporary a constructor builds");
    if (r.what == sema::Resolution::Temporary || r.what == sema::Resolution::TypeName) outside("a class temporary");
    if (n == 1 && syn(head).kind == syntax::Kind::Member && pseudoDestructor(head, r)) return Val(ValueId(), tid(*types_.get(Kind::Void)));
    CallInfo info;
    info.sret = sret;
    std::vector<ValueId> ops;
    TypeId sig;
    // A call by name reaches the recorded function; one through a value - a local, a call's result - is read as such.
    const bool direct = r.what == sema::Resolution::Call && !r.symbol.empty() && !r.hasThis && !r.indirect && syn(head).kind == syntax::Kind::Name &&
                        (!tree_.node(head).decl.valid() || blockFunction(head)) && r.symbol.find_first_of(" ()*&[") == std::string::npos;
    // A member function called by name, its object's address the first argument: `o.f()`, `p->f()`, `f()` for `this->f()`.
    sema::TypedId through = head;
    while (syn(through).kind == syntax::Kind::Paren && count(through) == 1) through = child(through, 0);
    if (r.what == sema::Resolution::Call && r.hasThis && r.indirect && r.vslot < 0 && memberPointerNode(through))
        return memberPointerCall(id, through, info);
    if (r.what == sema::Resolution::Call && r.hasThis && r.indirect && r.vslot < 0) outside("a call through a member pointer");
    const bool member = r.what == sema::Resolution::Call && !r.symbol.empty() && r.hasThis &&
                        r.symbol.find_first_of(" ()*&[") == std::string::npos;
    const bool staticThrough = r.what == sema::Resolution::Call && !r.symbol.empty() && !r.hasThis && !r.indirect &&
                               syn(head).kind == syntax::Kind::Member && count(head) == 1 && r.symbol.find_first_of(" ()*&[") == std::string::npos;
    if (member) {
        if (!r.type.valid() || !T(r.type).isFunction() || T(r.type).params().empty()) broken("a member call whose function type was not recorded");
        const Type &self = *T(r.type).params()[0];
        if (!self.isPointer() || !self.pointee()->isStructOrUnion()) outside("a member call whose object is not a class");
        Val object;
        if (syn(head).kind == syntax::Kind::Name && tree_.node(head).decl.valid()) {
            // [over.call.object]: a local or a parameter of class type called - its operator(), on that object.
            const Val o = lvalue(head);
            object = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
        } else if (syn(head).kind == syntax::Kind::Name && globalFunctor(head, r.symbol, self, object)) {
        } else if (syn(head).kind == syntax::Kind::Name) {
            if (!this_.valid()) outside("a member call where there is no `this`");
            object = Val(this_, thisType_);
            // A closure's body calling a member of the class whose `this` it captured: on that object.
            if (T(thisType_).pointee()->unqualified() != self.pointee()->unqualified()) {
                const Val outer = capturedThis();
                if (outer.v.valid()) object = outer;
            }
            // `m(x)` for a member object m: its operator(), on the member - never `this` ([over.call.object]).
            if (!namesCalledFunction(text(head), r.symbol)) object = functorMember(head, self);
        } else if (syn(head).kind == syntax::Kind::Member && count(head) == 1 && tree_.node(head).type != nullptr &&
                   tree_.node(head).type->unqualified()->isStructOrUnion() && isLvalueNode(head)) {
            // `o.m(x)` for a member object m: its operator(), on the member - never on o ([over.call.object]).
            const Val o = lvalue(head);
            object = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
        } else if (syn(head).kind == syntax::Kind::Member && count(head) == 1) {
            const bool arrow = text(head).compare(0, 2, "->") == 0;
            if (arrow) object = arrowPointer(head);
            else { const Val o = memberObject(child(head, 0)); object = Val(o.v, tid(*types_.pointerTo(&T(o.type)))); }
        } else if (syn(head).kind == syntax::Kind::Unary && text(head) == "*" && count(head) == 1) {
            // [over.call.object] on `*p`: the class object p points at is the object, p its address.
            object = decay(expr(child(head, 0)));
            if (!T(object.type).isPointer() || !T(object.type).pointee()->isStructOrUnion()) outside("a member call through '*' of what is not a pointer to a class");
        } else if ((syn(head).kind == syntax::Kind::Call && temporaryNode(head)) || (syn(head).kind == syntax::Kind::Lambda && closureNode(head))) {
            // [over.call.object] on a class temporary, `F()(x)`, or a lambda called where it is written, `[](int a){...}(1)`:
            // built in a slot of this frame, its operator() called on it.
            const Val o = syn(head).kind == syntax::Kind::Lambda ? closure(head) : temporary(head);
            object = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
        } else if (syn(head).kind == syntax::Kind::Call && classObjectNode(head)) {
            // [over.call.object] on a call's class result, `outer(10)(100)`: its operator(), on the object it came back in.
            const Val o = classObject(head);
            object = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
        } else if (syn(head).kind == syntax::Kind::Subscript && isLvalueNode(head)) {
            // [over.call.object] on an element, `v[i](x)`: its operator(), on the object the subscript names.
            const Val o = lvalue(head);
            object = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
        } else {
            outside("a member call through '" + text(head) + "'");
        }
        if (!T(object.type).isPointer()) outside("a member call whose object is not a pointer");
        if (T(object.type).pointee()->isConst() && !self.pointee()->isConst()) outside("a member call that drops const");
        // A base's function, found through a derived object: `this` is the base subobject's address.
        if (T(object.type).pointee()->unqualified() != self.pointee()->unqualified()) object = toBase(object, tid(self));
        info.symbol = r.symbol;
        info.hasThis = true;
        sig = r.type;
        ops.push_back(result(add(Op::Bitcast, tid(self), std::vector<ValueId>(1, object.v))));
        if (r.indirect) {
            ops.insert(ops.begin(), virtualCallee(ops[0], r.type, r.vslot));
            info.symbol.clear();
        }
    } else if (direct || staticThrough) {
        if (!r.type.valid() || !T(r.type).isFunction()) broken("a call whose function type was not recorded");
        // [expr.ref]/4: a static member function named through an object - the object is evaluated, and nothing more.
        if (staticThrough) {
            const sema::TypedId o = child(head, 0);
            if (text(head).compare(0, 2, "->") == 0) arrowPointer(head);
            else if (isLvalueNode(o)) lvalue(o);
            else outside("a static member function called through what is not an object");
        }
        info.symbol = r.symbol;
        sig = r.type;
    } else {
        // A data member holding a pointer to a function, read and called; a member function reaches no data member and stays outside.
        if (syn(head).kind == syntax::Kind::Member && count(head) != 1) outside("a member call");
        const Val callee = decay(expr(head));
        const Type &ct = T(callee.type);
        if (!ct.isPointer() || !ct.pointee()->isFunction()) outside("a call of what is not a function pointer");
        sig = tid(*ct.pointee());
        ops.push_back(callee.v);
    }
    std::vector<sema::TypedId> args;
    for (std::uint32_t i = 1; i < n; i++) args.push_back(child(id, i));
    intoNow_ = id.v == intoCall_.v ? intoAlloca_ : -1;
    return callTail(sig, info, ops, member ? 1 : 0, args, false);
}

// `&S::f` of a non-static member function: the parser's record names the pair's type and its code word (M3b.2).
bool Lowering::memberAddressNode(sema::TypedId id) const {
    if (syn(id).kind != syntax::Kind::Unary || text(id) != "&") return false;
    const sema::Resolution &r = tree_.resolution(id);
    return r.what == sema::Resolution::Value && r.type.valid() && T(r.type).isMemberFunctionPointer() &&
           (!r.symbol.empty() || r.value != 0);
}

// Its pair in a slot of this frame, as the parser builds it: the function's address - on Microsoft a vcall thunk's
// for a virtual one - or Itanium's 1 + the slot's byte offset, and every other word zero.
Lowering::Val Lowering::memberFunctionPair(sema::TypedId id) {
    const sema::Resolution &r = tree_.resolution(id);
    const Type &mp = T(r.type);
    const ValueId slot = entryAlloca(r.type, "$mfp");
    const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
    at(z).k = mp.size(target_);
    const Member code = *mp.findMember("$fn");
    const TypeId word = tid(*code.type);
    ValueId value;
    if (!r.symbol.empty()) value = addrOf(r.symbol, word);
    else value = result(add(Op::IntToPtr, word, std::vector<ValueId>(1, iconst(ptrdiffType(), r.value))));
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(code.type)), std::vector<ValueId>(1, slot));
    at(g).k = code.offset;
    store(result(g), value);
    return Val(slot, r.type);
}

// A pointer to a member function that is an object, its code word there to read.
bool Lowering::memberFunctionObject(sema::TypedId p) const {
    const sema::TypedNode &n = tree_.node(p);
    return n.type != nullptr && n.type->unqualified()->isMemberFunctionPointer() &&
           n.type->unqualified()->findMember("$fn") != nullptr && classObjectNode(p);
}

// One beside a null pointer constant.
bool Lowering::memberFunctionAgainstNull(sema::TypedId p, sema::TypedId null) const {
    return memberFunctionObject(p) && isNullConstant(null);
}

// [conv.mem]/1: a null pointer constant where a pointer to a member function `t` is wanted, whose null is zero bytes.
bool Lowering::nullMemberFunction(sema::TypedId id, const Type &t) const {
    return t.unqualified()->isMemberFunctionPointer() && t.unqualified()->findMember("$vbi") == nullptr && isNullConstant(id);
}

Lowering::Val Lowering::zeroMemberFunction(const Type &t) {
    const ValueId made = entryAlloca(tid(*t.unqualified()), "$tmp");
    zeroBlock(made, t.size(target_));
    return Val(made, tid(*t.unqualified()));
}

// What a condition tests, [conv.bool]: a pointer to a member function's code word, any other expression's value.
Lowering::Val Lowering::tested(sema::TypedId id) {
    return memberFunctionObject(id) ? codeWord(id) : decay(expr(id));
}

// Its code word read: the function's address, Itanium's 1 + a vtable offset, or null for the null member pointer.
Lowering::Val Lowering::codeWord(sema::TypedId p) {
    const Val pair = classObject(p);
    const Member code = *T(pair.type).unqualified()->findMember("$fn");
    const InstId g = add(Op::Gep, tid(*types_.pointerTo(code.type)), std::vector<ValueId>(1, pair.v));
    at(g).k = code.offset;
    return Val(load(result(g), tid(*code.type)), tid(*code.type));
}

// `o.*p` or `q->*p`, the binary node the parser records for a pointer to a member applied (M3b.2).
bool Lowering::memberPointerNode(sema::TypedId id) const {
    return syn(id).kind == syntax::Kind::Binary && count(id) == 2 && (text(id) == ".*" || text(id) == "->*");
}

// [expr.mptr.oper] called: the object converted to the pointer's class ([expr.mptr.oper]/3), moved by the pair's `this`
// adjustment, and the code read as the parser reads it - on Itanium a set low bit is 1 + a vtable offset, read
// through the vptr; on Microsoft cl's single and multiple forms, a vcall thunk standing in for a virtual one.
Lowering::Val Lowering::memberPointerCall(sema::TypedId id, sema::TypedId mp, CallInfo info) {
    const sema::Resolution &r = tree_.resolution(id);
    const sema::TypedId l = child(mp, 0), pr = child(mp, 1);
    const TypeId held = TypeTable::id(tree_.node(pr).type);
    if (!held.valid() || !T(held).unqualified()->isMemberFunctionPointer() || T(held).enclosing() == nullptr)
        outside("a call through what is not a pointer to a member function");
    const Type &mpt = *T(held).unqualified();
    if (!r.type.valid() || !T(r.type).isFunction() || T(r.type).params().empty() || !T(r.type).params()[0]->isPointer())
        broken("a call through a member pointer whose function type was not recorded");
    if (!objectNode(pr)) outside("a pointer to a member function that is not an object");
    // cl's virtual form holds a vbtable index after the adjustment, which the call does not read, as the parser's does not.
    if (mpt.findMember("$fn") == nullptr || (!target_.microsoftNames() && mpt.findMember("$adj") == nullptr))
        outside("a pointer to a member function with no code word or adjustment");
    const Member code = *mpt.findMember("$fn");
    const bool adjusts = mpt.findMember("$adj") != nullptr;
    const Member adj = adjusts ? *mpt.findMember("$adj") : code;
    // The object's address, then the pair: [expr.mptr.oper]/1 evaluates the object first.
    Val obj;
    if (text(mp) == "->*") obj = decay(expr(l));
    else {
        if (!classObjectNode(l)) outside("a '.*' of what is not an object");
        const Val o = classObject(l);
        obj = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
    }
    if (!T(obj.type).isPointer() || !T(obj.type).pointee()->isStructOrUnion()) outside("a '->*' of what is not a pointer to a class");
    const Type &owner = *mpt.enclosing()->unqualified();
    if (T(obj.type).pointee()->unqualified() != &owner) {
        const TypeId to = tid(*types_.pointerTo(T(obj.type).pointee()->isConst() ? types_.withConst(&owner) : &owner));
        obj = toBase(obj, to);
    }
    const Val pair = object(pr);
    const TypeId sig = r.type;
    const TypeId fnPtr = tid(*types_.pointerTo(&T(sig)));
    const TypeId chars = tid(*types_.pointerTo(types_.charType()));
    const TypeId pd = ptrdiffType();
    const auto field = [&](const Member &m) {
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(m.type)), std::vector<ValueId>(1, pair.v));
        at(g).k = m.offset;
        return load(result(g), tid(*m.type));
    };
    const ValueId word = field(code);
    ValueId self = result(add(Op::Bitcast, chars, std::vector<ValueId>(1, obj.v)));
    if (adjusts) {
        std::vector<ValueId> g(1, self);
        g.push_back(convert(Val(field(adj), tid(*adj.type)), pd).v);
        self = result(add(Op::Gep, chars, g));
    }
    ValueId callee;
    if (target_.microsoftNames()) {
        callee = result(add(Op::Bitcast, fnPtr, std::vector<ValueId>(1, word)));
    } else {
        const ValueId bits = result(add(Op::PtrToInt, pd, std::vector<ValueId>(1, word)));
        std::vector<ValueId> lowOps(1, bits);
        lowOps.push_back(iconst(pd, 1));
        const ValueId low = result(add(Op::And, pd, lowOps));
        std::vector<ValueId> testOps(1, low);
        testOps.push_back(iconst(pd, 0));
        const InstId test = add(Op::ICmp, tid(*types_.get(Kind::Bool)), testOps);
        at(test).cc = Cmp::Ne;
        const BlockId table = newBlock(), plain = newBlock(), merge = newBlock();
        condbr(result(test), table, plain);
        place(table);
        const ValueId vptr = load(result(add(Op::Bitcast, tid(*types_.pointerTo(&T(chars))), std::vector<ValueId>(1, self))), chars);
        std::vector<ValueId> offOps(1, bits);
        offOps.push_back(iconst(pd, -1));
        std::vector<ValueId> entryOps(1, vptr);
        entryOps.push_back(result(add(Op::Add, pd, offOps)));
        const ValueId entry = result(add(Op::Gep, chars, entryOps));
        br(merge, std::vector<ValueId>(1, load(result(add(Op::Bitcast, tid(*types_.pointerTo(&T(fnPtr))), std::vector<ValueId>(1, entry))), fnPtr)));
        place(plain);
        br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, fnPtr, std::vector<ValueId>(1, word)))));
        place(merge);
        callee = param(merge, fnPtr);
    }
    info.hasThis = true;
    info.symbol.clear();
    std::vector<ValueId> ops(1, callee);
    ops.push_back(result(add(Op::Bitcast, tid(*T(sig).params()[0]), std::vector<ValueId>(1, self))));
    std::vector<sema::TypedId> args;
    for (std::uint32_t i = 1; i < count(id); i++) args.push_back(child(id, i));
    intoNow_ = id.v == intoCall_.v ? intoAlloca_ : -1;
    return callTail(sig, info, ops, 1, args, false);
}

// `o.*p` or `q->*p` whose right operand is a pointer to a data member: an lvalue, the member it names (M3b.2).
bool Lowering::dataMemberPointerNode(sema::TypedId id) const {
    if (!memberPointerNode(id)) return false;
    const sema::TypedNode &held = tree_.node(child(id, 1));
    return held.type != nullptr && held.type->unqualified()->isMemberPointer();
}

// cl's virtual model holds a vbtable index beside the offset: `&S::m` and `.*` read the offset alone, as the parser
// does; a null, a comparison and a conversion in that model are refused by name.
void Lowering::offsetModel(const Type &mp) {
    if (target_.microsoftNames() && mp.size(target_) != 4) outside("a null, comparison or conversion of a pointer to a data member in cl's virtual model");
}

// `&S::m`: the member's offset, recorded with the node where the parser built it ([expr.unary.op]/3).
Lowering::Val Lowering::dataMemberPointer(sema::TypedId id) {
    const sema::Resolution &r = tree_.resolution(id);
    const TypeId t = tid(*T(r.type).unqualified());
    return Val(iconst(t, r.value), t);
}

// [conv.mem]/1: a null pointer to a data member is -1 on both ABIs, an offset of 0 being a member.
ValueId Lowering::nullMemberPointer(TypeId mp) {
    offsetModel(T(mp));
    return iconst(tid(*T(mp).unqualified()), -1);
}

// [conv.mem]/2: a base's member pointer becomes a derived class's, the offset grown by the base's and a null kept null,
// as the parser's convertMemberPointer builds it; anything else - another member type, a virtual base - is refused.
Lowering::Val Lowering::memberPointerConversion(Val v, TypeId to) {
    const Type &from = T(v.type), &t = T(to);
    if (!from.isMemberPointer() || !t.isMemberPointer()) outside("a conversion of '" + from.describe() + "' to '" + t.describe() + "'");
    offsetModel(from);
    offsetModel(t);
    if (from.enclosing() == nullptr || t.enclosing() == nullptr || from.pointee()->unqualified() != t.pointee()->unqualified())
        outside("a conversion of '" + from.describe() + "' to '" + t.describe() + "'");
    const Type &fc = *from.enclosing()->unqualified(), &tc = *t.enclosing()->unqualified();
    const TypeId ut = tid(*t.unqualified());
    if (&fc == &tc) return Val(result(add(Op::Bitcast, ut, std::vector<ValueId>(1, v.v))), ut);
    int found = 0, offset = 0;
    basePaths(tc, fc, 0, found, offset);
    if (found == 0) {           // [expr.static.cast]/12: back to a base's, the offset shrunk by the base's
        basePaths(fc, tc, 0, found, offset);
        offset = -offset;
    }
    if (found != 1) outside("a conversion of a pointer to a data member to one of a class not derived from its own");
    if (offset == 0) return Val(result(add(Op::Bitcast, ut, std::vector<ValueId>(1, v.v))), ut);
    std::vector<ValueId> test(1, v.v);
    test.push_back(nullMemberPointer(v.type));
    const InstId isNull = add(Op::ICmp, tid(*types_.get(Kind::Bool)), test);
    at(isNull).cc = Cmp::Eq;
    const BlockId step = newBlock(), merge = newBlock();
    condbr(result(isNull), merge, step, std::vector<ValueId>(1, nullMemberPointer(ut)));
    place(step);
    const TypeId lane = from.size(target_) == 4 ? tid(*types_.get(Kind::Int)) : ptrdiffType();
    std::vector<ValueId> sum(1, result(add(Op::Bitcast, lane, std::vector<ValueId>(1, v.v))));
    sum.push_back(iconst(lane, offset));
    const ValueId moved = result(add(Op::Add, lane, sum));
    br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, ut, std::vector<ValueId>(1, moved)))));
    place(merge);
    return Val(param(merge, ut), ut);
}

// [conv.mem]/2 for a pointer to a member function, into `slot`, as the parser's convertMemberPointer rebuilds the pair: each
// field of `to` from `from`'s or 0, the adjustment grown by the base's offset where the code word is not null.
void Lowering::memberFunctionPointerInto(ValueId slot, Val from, const Type &to) {
    const Type &f = *T(from.type).unqualified(), &t = *to.unqualified();
    int found = 0, offset = 0;
    if (f.isMemberFunctionPointer() && f.enclosing() != nullptr && t.enclosing() != nullptr && f.pointee() == t.pointee())
        basePaths(*t.enclosing()->unqualified(), *f.enclosing()->unqualified(), 0, found, offset);
    if (found != 1) outside("a pointer to a member function converted from one not of a base");
    const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, slot));
    at(z).k = t.size(target_);
    const auto field = [&](ValueId base, const Member &m) {
        const InstId g = add(Op::Gep, tid(*types_.pointerTo(m.type)), std::vector<ValueId>(1, base));
        at(g).k = m.offset;
        return result(g);
    };
    const Member code = *f.findMember("$fn");
    const ValueId word = load(field(from.v, code), tid(*code.type));
    const std::string names[] = { "$fn", "$adj", "$vbi" };
    for (const std::string &name : names) {
        if (t.findMember(name) == nullptr) continue;
        const Member tm = *t.findMember(name);
        const TypeId mt = tid(*tm.type);
        Val v = name == "$fn" ? Val(word, mt) : f.findMember(name) == nullptr ? Val(zeroOf(mt), mt) :
                convert(Val(load(field(from.v, *f.findMember(name)), tid(*f.findMember(name)->type)), tid(*f.findMember(name)->type)), mt);
        if (name == "$adj" && offset != 0) {
            std::vector<ValueId> test(1, word);
            test.push_back(result(add(Op::Null, tid(*code.type), std::vector<ValueId>())));
            const InstId live = add(Op::ICmp, tid(*types_.get(Kind::Bool)), test);
            at(live).cc = Cmp::Ne;
            const BlockId grow = newBlock(), merge = newBlock();
            condbr(result(live), grow, merge, std::vector<ValueId>(), std::vector<ValueId>(1, v.v));
            place(grow);
            std::vector<ValueId> sum(1, v.v);
            sum.push_back(iconst(mt, offset));
            br(merge, std::vector<ValueId>(1, result(add(Op::Add, mt, sum))));
            place(merge);
            v = Val(param(merge, mt), mt);
        }
        store(field(slot, tm), v.v);
    }
}

// [expr.eq]/2 for two pointers to data members, or one and a null: the offsets compared whole; one of another class or
// a relational operator, which the parser refuses, stays outside.
Lowering::Val Lowering::memberPointerCompare(const std::string &op, Val a, Val b) {
    if (op != "==" && op != "!=") outside("'" + op + "' of a pointer to a data member");
    if (T(a.type).isNullPtr() && T(b.type).isMemberPointer()) a = Val(nullMemberPointer(b.type), tid(*T(b.type).unqualified()));
    if (T(b.type).isNullPtr() && T(a.type).isMemberPointer()) b = Val(nullMemberPointer(a.type), tid(*T(a.type).unqualified()));
    if (!T(a.type).isMemberPointer() || !T(b.type).isMemberPointer() || T(a.type).unqualified() != T(b.type).unqualified())
        outside("a pointer to a data member compared with another type");
    offsetModel(T(a.type));
    std::vector<ValueId> ops(1, a.v);
    ops.push_back(result(add(Op::Bitcast, a.type, std::vector<ValueId>(1, b.v))));
    const TypeId boolT = tid(*types_.get(Kind::Bool));
    const InstId c = add(Op::ICmp, boolT, ops);
    at(c).cc = op == "==" ? Cmp::Eq : Cmp::Ne;
    return Val(result(c), boolT);
}

// [expr.mptr.oper] for a data member: the object converted to the pointer's class (/3), the member at its address and
// the offset, const where the object is (/6) - as the parser's applyMemberPointer builds it, the object first.
Lowering::Val Lowering::memberPointerLvalue(sema::TypedId id) {
    const sema::TypedId l = child(id, 0), pr = child(id, 1);
    const Type &mpt = *tree_.node(pr).type->unqualified();
    if (mpt.enclosing() == nullptr) outside("a pointer to a data member of no class");
    Val obj;
    if (text(id) == "->*") obj = decay(expr(l));
    else {
        if (!classObjectNode(l)) outside("a '.*' of what is not an object");
        const Val o = classObject(l);
        obj = Val(o.v, tid(*types_.pointerTo(&T(o.type))));
    }
    if (!T(obj.type).isPointer() || !T(obj.type).pointee()->isStructOrUnion()) outside("a '->*' of what is not a pointer to a class");
    const bool constObject = T(obj.type).pointee()->isConst();
    const Type &owner = *mpt.enclosing()->unqualified();
    if (T(obj.type).pointee()->unqualified() != &owner)
        obj = toBase(obj, tid(*types_.pointerTo(constObject ? types_.withConst(&owner) : &owner)));
    const Val mp = decay(expr(pr));
    if (!T(mp.type).isMemberPointer()) outside("a '.*' of what is not a pointer to a data member");
    const TypeId pd = ptrdiffType();
    ValueId off = mp.v;
    if (T(mp.type).size(target_) == 4) off = result(add(Op::Bitcast, tid(*types_.get(Kind::Int)), std::vector<ValueId>(1, off)));
    off = result(add(T(mp.type).size(target_) == 4 ? Op::SExt : Op::Bitcast, pd, std::vector<ValueId>(1, off)));
    const TypeId chars = tid(*types_.pointerTo(types_.charType()));
    std::vector<ValueId> g(1, result(add(Op::Bitcast, chars, std::vector<ValueId>(1, obj.v))));
    g.push_back(off);
    const TypeId mt = constObject && !mpt.pointee()->isReference() ? tid(*types_.withConst(mpt.pointee())) : tid(*mpt.pointee());
    const ValueId at0 = result(add(Op::Gep, chars, g));
    return Val(result(add(Op::Bitcast, tid(*types_.pointerTo(&T(mt))), std::vector<ValueId>(1, at0))), mt);
}

// [class.virtual]: a virtual call reads the vptr at the object's first word and the function at the slot the parser
// recorded, as its own dispatch does on both ABIs; `self` is the object's address, already the slot's class.
ValueId Lowering::virtualCallee(ValueId self, TypeId fnType, int slot) {
    const TypeId fnPtr = tid(*types_.pointerTo(&T(fnType)));
    const TypeId table = tid(*types_.pointerTo(&T(fnPtr)));
    const ValueId vptr = load(result(add(Op::Bitcast, tid(*types_.pointerTo(&T(table))), std::vector<ValueId>(1, self))), table);
    const Val entry = pointerAdd(Val(vptr, table), Val(iconst(tid(*types_.get(Kind::Int)), slot), tid(*types_.get(Kind::Int))));
    return load(entry.v, fnPtr);
}

// A call once its function is known: the arguments by the parameters' rules, a class result's temporary, the call
// itself - an invoke inside a try. `skip` parameters are taken already (`this`); `dummyInt` is a postfix ++'s 0.
Lowering::Val Lowering::callTail(TypeId sig, CallInfo info, std::vector<ValueId> ops, std::size_t skip,
                                 const std::vector<sema::TypedId> &args, bool dummyInt) {
    const int into = intoNow_;      // the local elidedCall builds this call's result in, which no full expression destroys
    intoNow_ = -1;
    const Type &ft = T(sig);
    info.signature = sig;
    info.variadic = ft.isVariadicFn();
    info.namedArgs = static_cast<int>(ft.params().size());
    const Type &gives = *ft.returns();
    // info.sret: a class with a copy of its own built in this function's result object, which no scope here destroys.
    if (info.sret && !(copiedReturn(gives) && sret_.valid())) outside("a call built in place of what is not this function's result");
    const bool destroyed = !info.sret && destroyedResultClass(gives);
    // A class with a copy of its own and no destructor comes back into its slot as a plain one does: bytes nothing destroys.
    if (!(gives.isVoid() || scalar(gives) || gives.isNullPtr() || plainClass(gives) || bytesReturned(gives) || destroyed || info.sret || copiedReturn(gives) ||
          (gives.isReference() && referable(*gives.referent()))))
        outside("a call returning '" + gives.describe() + "'");
    std::string dtor;
    if (destroyed && into < 0) dtor = temporaryDestructor(*gives.unqualified());
    argumentList(ft, skip, info.variadic, args, dummyInt, ops);
    if (dummyInt) ops.push_back(iconst(tid(*types_.get(Kind::Int)), 0));      // [over.inc]/1: the postfix form's 0
    // A plain class comes back into a temporary of this frame, and the call carries its address, as a reference's does.
    ValueId resultSlot;
    if (gives.isStructOrUnion() && !info.sret && into >= 0) {
        info.resultAlloca = into;
    } else if (gives.isStructOrUnion() && !info.sret) {
        resultSlot = entryAlloca(tid(*gives.unqualified()), "$result");
        info.resultAlloca = static_cast<int>(F().frame.size() - 1);
    }
    Function &f = F();
    const std::uint32_t callIndex = static_cast<std::uint32_t>(f.calls.size());
    f.calls.push_back(info);
    const TypeId carries = gives.isVoid() ? TypeId() : gives.isReference() ? tid(*types_.pointerTo(gives.referent()))
                         : gives.isStructOrUnion() ? tid(*types_.pointerTo(gives.unqualified())) : tid(gives);
    const InstId c = callOrInvoke(carries, ops);
    at(c).call = callIndex;
    // [class.temporary]/3: a result with a destructor is the caller's, alive once the call has returned it.
    if (destroyed && into < 0) guard(resultSlot, *gives.unqualified(), dtor);
    return Val(result(c), carries.valid() ? carries : tid(gives));
}

// A call's arguments against function type `ft` whose first `skip` parameters are already given: a variadic one
// promoted, a plain class by its address, a reference bound, a scalar converted; `dummyInt` is a postfix ++'s 0.
void Lowering::argumentList(const Type &ft, std::size_t skip, bool variadic, const std::vector<sema::TypedId> &args,
                            bool dummyInt, std::vector<ValueId> &ops) {
    const std::size_t argc = args.size() + (dummyInt ? 1 : 0);
    const std::size_t paramCount = ft.params().size() - skip;
    // [dcl.fct.default]/9: a default with no syntax - a braced one, `= {}` - has nothing here to evaluate.
    if (argc < paramCount) outside("a call with a default the parser recorded no syntax for");
    if (argc > paramCount && !variadic) outside("a call of more arguments than its parameters");
    for (std::size_t i = 0; i < args.size(); i++) {
        const sema::TypedId an = args[i];
        if (i >= paramCount) {
            Val a = decay(expr(an));
            const Type &t = T(a.type);
            if (t.isPointer()) { ops.push_back(a.v); continue; }
            // [expr.call]/7: a std::nullptr_t through `...` is a void *.
            if (t.isNullPtr()) { ops.push_back(result(add(Op::Null, tid(*types_.pointerTo(types_.voidType())), std::vector<ValueId>()))); continue; }
            if (!scalarArithmetic(t)) outside("a variadic argument of type '" + t.describe() + "'");
            a = t.kind() == Kind::Float ? convert(a, tid(*types_.doubleType())) : promote(a);
            ops.push_back(a.v);
            continue;
        }
        const Type &p = *ft.params()[i + skip];
        if (p.isStructOrUnion() && !plainClass(p) && !bytesReturned(p)) { ops.push_back(byValueArgument(an, p)); continue; }
        if (plainClass(p) || bytesReturned(p)) {
            // A plain class by value: its address, which the selector hands the walker as the object to copy in; one with
            // constructors and no copy of its own goes the same way, a temporary of it built in a slot of this frame first.
            ValueId made;
            if (convertedTemporary(an, p, false, made) || bracedArgument(an, p, made)) {
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(p.unqualified())), std::vector<ValueId>(1, made))));
                continue;
            }
            // [conv.mem]/1: a null pointer constant, `= nullptr` as a default, is a pointer to member function's zero bytes.
            if (nullMemberFunction(an, p)) {
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(p.unqualified())), std::vector<ValueId>(1, zeroMemberFunction(p).v))));
                continue;
            }
            if (!classObjectNode(an) && !closureNode(an)) outside("a class argument that is not an object");
            Val a = classObjectNode(an) ? classObject(an) : closure(an);
            if (T(a.type).unqualified() != p.unqualified()) a = baseSubobject(a, p, "a class argument of another type");
            ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(p.unqualified())), std::vector<ValueId>(1, a.v))));
            continue;
        }
        if (p.isReference()) {
            // [dcl.init.ref]/5: an object of the referent's type, its address passed; a scalar value bound to a const
            // or an rvalue reference is a temporary of the frame holding it, alive until the call is done.
            const Type &ref = *p.referent();
            ValueId made;
            if ((ref.isConst() || p.isRValueReference()) && convertedTemporary(an, ref, true, made)) {
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, made))));
                continue;
            }
            if (!isLvalueNode(an) && scalar(ref) && (ref.isConst() || p.isRValueReference())) {
                const ValueId temp = entryAlloca(tid(*ref.unqualified()), "$bound");
                store(temp, exprTo(an, tid(*ref.unqualified())).v);
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, temp))));
                continue;
            }
            // `nullptr` bound to a `std::nullptr_t &&`, `make_owned<T>(nullptr)`: a temporary holding the null, [dcl.init.ref]/5.
            if (!isLvalueNode(an) && ref.isNullPtr() && (ref.isConst() || p.isRValueReference()) && tree_.node(an).type != nullptr &&
                tree_.node(an).type->isNullPtr()) {
                expr(an);
                const ValueId temp = entryAlloca(tid(*ref.unqualified()), "$bound");
                store(temp, result(add(Op::Null, tid(*ref.unqualified()), std::vector<ValueId>())));
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, temp))));
                continue;
            }
            // [over.ics.list]: a braced list bound to one is the temporary the parser made of it, in a slot of the frame.
            if (ref.isStructOrUnion() && (ref.isConst() || p.isRValueReference()) && syn(an).kind == syntax::Kind::Other && text(an) == "{}") {
                if (!bracedArgument(an, ref, made)) outside("a braced list bound to a reference to '" + ref.describe() + "'");
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, made))));
                continue;
            }
            // A class prvalue bound to one - a temporary or a closure in a slot of the frame, alive to the call's end;
            // neither has a destructor for the full expression's end to run.
            if (!isLvalueNode(an) && (ref.isConst() || p.isRValueReference()) && (temporaryNode(an) || closureNode(an))) {
                Val a = closureNode(an) ? closure(an) : temporary(an);
                // [dcl.init.ref]/5: a temporary of a class derived from the referent binds its base subobject.
                if (T(a.type).isStructOrUnion() && ref.isStructOrUnion() && T(a.type).unqualified() != ref.unqualified())
                    a = baseOfObject(a, p);
                if (T(a.type).unqualified() != ref.unqualified()) outside("a reference parameter bound to a temporary of another type");
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, a.v))));
                continue;
            }
            // A call's class result, in a slot of this frame to its full expression's end - destroyed there where it has
            // a destructor - bound the same way.
            if (!isLvalueNode(an) && (ref.isConst() || p.isRValueReference()) && (destroyedResult(an) || classResult(an))) {
                Val a = syn(an).kind == syntax::Kind::Call ? call(an) : operatorCall(an);
                if (!a.type.valid() || !T(a.type).isPointer()) outside("a reference parameter bound to a call's result of another type");
                if (T(a.type).pointee()->isStructOrUnion() && ref.isStructOrUnion() && T(a.type).pointee()->unqualified() != ref.unqualified())
                    a = baseOfObject(Val(a.v, tid(*T(a.type).pointee())), p);    // its base subobject, as a temporary's
                else if (T(a.type).pointee()->unqualified() != ref.unqualified())
                    outside("a reference parameter bound to a call's result of another type");
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, a.v))));
                continue;
            }
            // A reference to a function binds the function itself: its address is what goes, as `&f` would.
            if (ref.isFunction()) {
                const Val a = expr(an);
                if (!a.type.valid() || !T(a.type).isPointer() || T(a.type).pointee()->unqualified() != ref.unqualified())
                    outside("a reference to a function bound to what is not that function");
                ops.push_back(a.v);
                continue;
            }
            ValueId built;
            if (!isLvalueNode(an) && ref.isStructOrUnion() && (ref.isConst() || p.isRValueReference()) && polymorphicTemporary(an, built)) {
                Val a(built, TypeTable::id(tree_.node(an).type->unqualified()));
                if (T(a.type).unqualified() != ref.unqualified()) a = baseOfObject(a, p);
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, a.v))));
                continue;
            }
            // Any other class value the lowering can make an object of - [dcl.init.ref]/5's materialised prvalue -
            // bound by its object's address, a base subobject's where the referent is a base.
            if (!isLvalueNode(an) && ref.isStructOrUnion() && (ref.isConst() || p.isRValueReference()) && classObjectNode(an)) {
                Val a = classObject(an);
                if (T(a.type).unqualified() != ref.unqualified()) a = baseOfObject(a, p);
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, a.v))));
                continue;
            }
            if (!isLvalueNode(an)) outside(std::string("a reference parameter bound to a '") + syntax::kindName(syn(an).kind) + "' that is not an object");
            if (scalar(ref) && (ref.isConst() || p.isRValueReference()) && tree_.node(an).type != nullptr &&
                tree_.node(an).type->unqualified() != ref.unqualified()) {
                ops.push_back(boundConverted(an, p));
                continue;
            }
            Val a = lvalue(an);
            if (arrayBinds(T(a.type), ref)) {
                ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, a.v))));
                continue;
            }
            if (T(a.type).isStructOrUnion() && ref.isStructOrUnion() && T(a.type).unqualified() != ref.unqualified())
                a = baseOfObject(a, p);
            if (T(a.type).unqualified() != p.referent()->unqualified()) outside("a reference parameter bound to another type");
            if (T(a.type).isConst() && !p.referent()->isConst()) outside("a reference that can write bound to a const");
            if (!referable(T(a.type)) && !T(a.type).isStructOrUnion()) outside("a reference parameter to '" + p.referent()->describe() + "'");
            ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(p.referent())), std::vector<ValueId>(1, a.v))));
            continue;
        }
        // [conv.ptr]/1: a std::nullptr_t parameter takes a null pointer constant, a value with nothing in it to read.
        if (p.isNullPtr()) {
            // A glvalue of it, `std::forward<std::nullptr_t>(a)`, is evaluated and not read: there is nothing in it.
            if (tree_.node(an).type != nullptr && tree_.node(an).type->isNullPtr()) { if (isLvalueNode(an)) lvalue(an); else expr(an); }
            else if (!isNullConstant(an)) outside("a std::nullptr_t parameter given what is not a null pointer constant");
            ops.push_back(result(add(Op::Null, tid(*p.unqualified()), std::vector<ValueId>())));
            continue;
        }
        if (!scalar(p)) outside("a parameter of type '" + p.describe() + "'");
        if (syn(an).kind == syntax::Kind::Other && text(an) == "{}") {
            // [dcl.init.list]/3: a scalar's `{v}` is v, never narrowed - the parser checked - and `{}` its zero.
            if (count(an) > 1) outside("a scalar parameter given a braced list of " + std::to_string(count(an)) + " values");
            ops.push_back(count(an) == 0 ? zeroOf(tid(p)) : exprTo(child(an, 0), tid(p)).v);
            continue;
        }
        ops.push_back(exprTo(an, tid(p)).v);
    }
}

// [dcl.init]/17 for a by-value parameter of a class that is not its bytes, as Parser::materialiseCopy makes it: the caller's
// copy by address where copying or destroying it is a call (Itanium) or copying it is (Microsoft) - by the recorded constructor,
// or built by the producing call ([class.copy]/31) - destroyed at the full expression's end on Itanium; else its bytes, the callee destroying.
ValueId Lowering::byValueArgument(sema::TypedId an, const Type &p) {
    const Type &c = *p.unqualified();
    if (!c.isComplete() || c.kind() == Kind::Union || c.hasVirtualBase()) outside("a parameter of type '" + p.describe() + "'");
    const bool ms = target_.microsoftNames();
    if (!c.nonTrivialCopy()) {
        const Val src = classArgumentSource(an, c);
        if (ms) return result(add(Op::Bitcast, tid(*types_.pointerTo(&c)), std::vector<ValueId>(1, src.v)));
        const std::string dtor = temporaryDestructor(c);
        const ValueId copy = entryAlloca(tid(c), "$copy");
        copyObject(copy, src.v, c);
        guard(copy, c, dtor);
        return copy;
    }
    std::string symbol;
    TypeId sig;
    bool elided = false;
    // [expr.prim.lambda]/2: a lambda is a prvalue, its closure built in the parameter's copy itself.
    const bool lambda = closureBuiltNode(an) && T(TypeTable::id(tree_.node(an).type)).unqualified() == &c;
    if (!lambda && (!argumentCopy_ || !argumentCopy_(tree_.node(an).syntax, TypeId(), symbol, sig, elided))) {
        // [over.ics.user]: the converting constructor the parser chose builds the copy, the caller destroying it - on
        // Microsoft the callee does, so it is built unguarded.
        ValueId made;
        if (convertedTemporary(an, c, !ms, made)) return made;
        // Where that constructor's by-value parameter copied the same node, the copy is the one of this class.
        if (!argumentCopy_(tree_.node(an).syntax, tid(c), symbol, sig, elided))
            broken("a by-value argument whose copy the parser recorded none for");
    }
    const std::string dtor = c.hasDestructor() && !Abi::calleeDestroys(c, target_) ? temporaryDestructor(c) : std::string();
    const ValueId copy = entryAlloca(tid(c), "$copy");
    if (lambda) {
        closure(an, copy);
    } else if (elided) {
        // The producing call builds its result in the copy, as elidedCall's does in a local: no full expression destroys it.
        sema::TypedId made = an;
        while (syn(made).kind == syntax::Kind::Paren && count(made) == 1) made = child(made, 0);
        if (syn(made).kind != syntax::Kind::Call && !operatorCalls(made)) outside("a by-value argument built in place from what is not a call");
        const sema::TypedId wasCall = intoCall_;
        const int wasAlloca = intoAlloca_, idx = static_cast<int>(F().inst(F().values[copy.v].def).k);
        intoCall_ = made;
        intoAlloca_ = idx;
        const Val r = operatorCalls(made) ? operatorCall(made) : call(made);
        intoCall_ = wasCall;
        intoAlloca_ = wasAlloca;
        if (!r.v.valid() || F().calls.empty() || F().calls.back().resultAlloca != idx) outside("a by-value argument's call that did not come back into its copy");
    } else {
        const Type &ft = T(sig);
        if (!ft.isFunction() || ft.params().size() != 2 || ft.params()[0]->pointee()->unqualified() != &c) outside("a by-value argument copied by a constructor of another shape");
        std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, copy))));
        argumentList(ft, 1, false, std::vector<sema::TypedId>(1, an), false, ops);
        directCall(symbol, sig, ops);
    }
    if (!dtor.empty()) guard(copy, c, dtor);
    return copy;
}

// The object a by-value class argument of `c` is copied from, its address: an lvalue - a call's result in its slot of this
// frame among them, destroyed at the full expression's end - or a temporary the parser's constructor built.
Lowering::Val Lowering::classArgumentSource(sema::TypedId an, const Type &c) {
    while (syn(an).kind == syntax::Kind::Paren && count(an) == 1) an = child(an, 0);
    Val a;
    if (isLvalueNode(an)) {
        a = lvalue(an);
    } else if (temporaryNode(an)) {
        a = temporary(an);
    } else if (destroyedResult(an)) {
        const Val r = syn(an).kind == syntax::Kind::Call ? call(an) : operatorCall(an);
        if (!r.type.valid() || !T(r.type).isPointer()) outside("a class argument from a call's result of another shape");
        a = Val(r.v, tid(*T(r.type).pointee()));
    } else if (bracedNode(an)) {
        ValueId made;     // [dcl.init.list]/3: the temporary the parser made of the braces, in a slot of this frame
        if (!bracedArgument(an, c, made)) outside("a class argument from a braced list the lowering does not build");
        a = Val(made, tid(c));
    } else {
        outside("a class argument that is not an object");
    }
    if (T(a.type).unqualified() != &c) a = baseSubobject(a, c, "a class argument of another type");    // [class.copy]/12: sliced
    return a;
}

// Microsoft's rule for a by-value class parameter with a destructor: the callee destroys its own copy on every way out, a
// cleanup funclet's when its body unwinds - a guard like a local's, below every other object; Itanium's caller destroys.
void Lowering::guardParameter(ValueId pv, const Type &pt) {
    const Type &c = *pt.unqualified();
    if (!c.isComplete() || c.kind() == Kind::Union || c.hasVirtualBase()) outside("a parameter of type '" + pt.describe() + "'");
    if (!Abi::calleeDestroys(c, target_)) return;
    const std::string dtor = destructor_ ? destructor_(c.id()) : std::string();
    if (dtor.empty()) broken("a parameter whose destructor the parser recorded none for");
    guard(pv, c, dtor);
}

// [dcl.init.ref]/5: a scalar lvalue of another type bound to a const or an rvalue reference - converted into a
// temporary of the frame, which the reference binds, alive until the call is done.
ValueId Lowering::boundConverted(sema::TypedId an, const Type &p) {
    const Type &ref = *p.referent();
    const ValueId temp = entryAlloca(tid(*ref.unqualified()), "$bound");
    store(temp, exprTo(an, tid(*ref.unqualified())).v);
    return result(add(Op::Bitcast, tid(*types_.pointerTo(&ref)), std::vector<ValueId>(1, temp)));
}

// [over.ics.user]: a value of another type made a temporary of class `c` in a slot of the frame by the converting
// constructor the parser chose - with a destructor, alive to the full expression's end; `slot` its address. False
// where the parser built none; `destroys`, whether a class with a destructor may be made.
bool Lowering::convertedTemporary(sema::TypedId an, const Type &c, bool destroys, ValueId &slot) {
    std::string symbol;
    TypeId sig;
    if (!c.isStructOrUnion() || !convertedBuilt_ || !convertedBuilt_(tree_.node(an).syntax, symbol, sig)) return false;
    // The record is for the class the parser converted to; the same node bound to that constructor's own parameter of
    // the value's type - `Far(const Near &)` given a Near - is no conversion, and reads as the object it is.
    if (tree_.node(an).type == nullptr || tree_.node(an).type->unqualified() == c.unqualified()) return false;
    const bool destroyed = destroys && destroyedClass(c);
    if (!destroyedClass(c) && !constructedClass(c)) outside("a converted value of a class the lowering does not build");
    const Type &ft = T(sig);
    // [dcl.fct.default]/9: the constructor's defaults past the value, which the parser recorded by the value's node.
    std::vector<sema::TypedId> parts(1, an);
    const sema::TypedId defaults = ft.isFunction() && ft.params().size() > 2 && memberDefault_
                                       ? memberDefault_(key_, "^$conv:" + std::to_string(tree_.node(an).syntax.v)) : sema::TypedId();
    for (std::uint32_t i = 0; defaults.valid() && i < count(defaults); i++) parts.push_back(child(defaults, i));
    if (!ft.isFunction() || ft.params().size() != parts.size() + 1 || ft.params()[0]->pointee()->unqualified() != c.unqualified())
        outside("a converted value built by a constructor of another shape");
    const std::string dtor = destroyed ? temporaryDestructor(*c.unqualified()) : std::string();
    if (destroyed && skippable_ != 0 && !canFlag()) outside("a class temporary with a destructor in an operand that may not be evaluated");
    slot = entryAlloca(tid(*c.unqualified()), "$tmp");
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, slot))));
    argumentList(ft, 1, false, parts, false, ops);
    directCall(symbol, sig, ops);
    if (destroyed) guard(slot, *c.unqualified(), dtor);
    return true;
}

// [dcl.init.list]/3: a braced list as a by-value class argument, `f({1, 2})` - an initializer_list parameter's backing
// array and object, or an aggregate's members placed in a slot of this frame; `slot` its address. False for any other.
bool Lowering::bracedArgument(sema::TypedId an, const Type &p, ValueId &slot) {
    const bool braced = syn(an).kind == syntax::Kind::Other && text(an) == "{}";
    const Type &c = *p.unqualified();
    if (c.isSpecialization() && c.templateName() == "initializer_list") {
        // Nothing but a braced list reaches an initializer_list parameter: a scalar node here is the list of one the
        // syntax tree flattened, `f({7})`.
        std::vector<sema::TypedId> elems;
        if (braced) for (std::uint32_t i = 0; i < count(an); i++) elems.push_back(child(an, i));
        else if (tree_.node(an).type != nullptr && scalar(*tree_.node(an).type)) elems.push_back(an);
        else return false;
        sema::ListBuilt lb;
        if (braced && listBuilt_) listBuilt_(tree_.node(an).syntax, lb);
        slot = initializerListOf(elems, p, lb);
        return true;
    }
    if (!braced) return false;     // `{}` too: value-initialisation, the constructor the parser chose or the zeroes
    std::string symbol;
    TypeId sig;
    bool zero = false;
    const bool destroyed = destroyedClass(c);
    if (temporaryBuilt_ && temporaryBuilt_(tree_.node(an).syntax, symbol, sig, zero) && (destroyed || constructedClass(c))) {
        slot = entryAlloca(tid(c), "$tmp");       // [dcl.init.list]/3: braces reaching a constructor, the one the parser chose
        constructFromList(slot, symbol, sig, c, zero, an, 0);
        if (destroyed) guard(slot, c, temporaryDestructor(c));
        return true;
    }
    sema::ListBuilt lb;     // an aggregate whose members' classes have constructors, built as the parser recorded
    if (listBuilt_ && listBuilt_(tree_.node(an).syntax, lb) && lb.members) {
        slot = entryAlloca(tid(c), "$tmp");
        std::vector<sema::TypedId> parts;
        for (std::uint32_t i = 0; i < count(an); i++) parts.push_back(child(an, i));
        aggregateBuilt(slot, c, parts, lb);
        if (c.hasDestructor()) guard(slot, c, temporaryDestructor(c));
        return true;
    }
    if (!plainClass(c) || !listFits(c, count(an))) outside("a braced list as an argument of '" + p.describe() + "'");
    slot = entryAlloca(tid(c), "$tmp");
    listInit(slot, c, an, 0);
    return true;
}

// [dcl.init.ref]/5: an array lvalue bound to a reference to an array of its shape, the element gaining const at most.
bool Lowering::arrayBinds(const Type &from, const Type &referent) {
    return from.isArray() && referent.isArray() && from.sameArrayShape(&referent) &&
           from.innermostElement()->unqualified() == referent.innermostElement()->unqualified() &&
           (referent.innermostElement()->isConst() || !from.innermostElement()->isConst());
}

// [dcl.init.ref]/5: an lvalue of a class bound to a reference to its unambiguous non-virtual base - the base subobject.
Lowering::Val Lowering::baseOfObject(Val a, const Type &p) { return baseSubobject(a, *p.referent(), "a reference parameter bound to another type"); }

// The unambiguous base `base` of the class object at `a`, at its offset, keeping a's const - an object is
// never null, so there is nothing to test; refused as `why` where there is no one such base.
Lowering::Val Lowering::baseSubobject(Val a, const Type &base, const std::string &why) {
    const Type &bt = T(a.type).isConst() ? *types_.withConst(base.unqualified()) : *base.unqualified();
    const TypeId pt = tid(*types_.pointerTo(&bt));
    // A virtual base, [class.mi]/4's one subobject, wherever its vbase_offset puts it.
    for (const Type::BaseSpec &b : T(a.type).unqualified()->bases())
        if (b.isVirtual && b.type->unqualified() == base.unqualified())
            return Val(result(add(Op::Bitcast, pt, std::vector<ValueId>(
                1, virtualBaseAddress(a.v, *T(a.type).unqualified(), *base.unqualified())))), tid(bt));
    int found = 0, offset = 0;
    basePaths(*T(a.type).unqualified(), *base.unqualified(), 0, found, offset);
    if (found != 1) outside(why);
    if (offset == 0) return Val(result(add(Op::Bitcast, pt, std::vector<ValueId>(1, a.v))), tid(bt));
    const InstId g = add(Op::Gep, pt, std::vector<ValueId>(1, a.v));
    at(g).k = offset;
    return Val(result(g), tid(bt));
}

// A call's arguments from child `from` of node `id` on.
void Lowering::arguments(sema::TypedId id, std::uint32_t from, const Type &ft, std::size_t skip, bool variadic,
                         std::vector<ValueId> &ops) {
    std::vector<sema::TypedId> args;
    for (std::uint32_t i = from; i < count(id); i++) args.push_back(child(id, i));
    argumentList(ft, skip, variadic, args, false, ops);
}

// Whether a node is an operator the parser resolved to a function - [over.match.oper] - rather than a built-in one.
bool Lowering::operatorCalls(sema::TypedId id) const {
    const syntax::Kind k = syn(id).kind;
    if (k != syntax::Kind::Binary && k != syntax::Kind::Unary && k != syntax::Kind::Postfix && k != syntax::Kind::Assign &&
        k != syntax::Kind::Subscript)
        return false;
    const sema::Resolution &r = tree_.resolution(id);
    return r.what == sema::Resolution::Call && !r.symbol.empty();
}

// An overloaded operator as the call it is: a member operator's left operand its object, a free one's operands all
// arguments, a postfix ++ or -- given its 0. What it returns is what the call carries.
Lowering::Val Lowering::operatorCall(sema::TypedId id) {
    const bool sret = intoSret_;
    intoSret_ = false;
    const sema::Resolution &r = tree_.resolution(id);
    if (r.indirect) outside("a virtual operator");
    if (!r.type.valid() || !T(r.type).isFunction()) broken("an operator whose function type was not recorded");
    if (r.symbol.find_first_of(" ()*&[") != std::string::npos) outside("an operator of no plain symbol");
    const Type &ft = T(r.type);
    std::vector<sema::TypedId> operands;
    for (std::uint32_t i = 0; i < count(id); i++) operands.push_back(child(id, i));
    if (operands.empty()) outside("an operator of no operands");
    CallInfo info;
    info.symbol = r.symbol;
    info.sret = sret;
    std::vector<ValueId> ops;
    std::size_t skip = 0;
    if (r.hasThis) {
        if (ft.params().empty() || !ft.params()[0]->isPointer()) broken("a member operator whose `this` was not recorded");
        const Type &self = *ft.params()[0];
        if (!classObjectNode(operands[0])) outside("a member operator of what is not an object");
        const Val o = classObject(operands[0]);
        if (T(o.type).isConst() && !self.pointee()->isConst()) outside("a member operator that drops const");
        Val object(o.v, tid(*types_.pointerTo(&T(o.type))));
        if (T(o.type).unqualified() != self.pointee()->unqualified()) object = toBase(object, tid(self));
        ops.push_back(result(add(Op::Bitcast, tid(self), std::vector<ValueId>(1, object.v))));
        info.hasThis = true;
        operands.erase(operands.begin());
        skip = 1;
    }
    const std::size_t want = ft.params().size() - skip;
    const bool dummyInt = syn(id).kind == syntax::Kind::Postfix && want == operands.size() + 1;
    intoNow_ = id.v == intoCall_.v ? intoAlloca_ : -1;
    return callTail(r.type, info, ops, skip, operands, dummyInt);
}

// The parser's facts for a `new` or `delete` node, which the lowering takes only for a scalar or a plain class.
sema::NewFacts Lowering::newFacts(sema::TypedId id, const std::string &what) {
    sema::NewFacts f;
    if (!newFacts_ || !newFacts_(tree_.node(id).syntax, id, f) || (f.why.empty() && f.symbol.empty()))
        broken(std::string("a '") + what + "' not recorded");
    if (!f.why.empty()) outside(f.why);
    const Type &t = T(f.made);
    if (!(scalar(t) || bytesClass(t) || constructedClass(t) || newBuilt(t)))
        outside(std::string("a '") + what + "' of '" + t.describe() + "'");
    return f;
}

// [expr.new] for a scalar or a plain class: the global allocation function the parser called, given the bytes - n of
// them times the size for an array, counted first - then the initialiser's stores: none, zeroes, or the one value.
// A class with constructors takes the constructor the parser chose, called on the storage with the trailing parts.
Lowering::Val Lowering::newExpression(sema::TypedId id) {
    const sema::NewFacts f = newFacts(id, "new");
    const Type &made = T(f.made);
    const bool copied = f.bytesCopied && made.isStructOrUnion();     // `new T(t)`, [class.copy]/12: t's bytes, no constructor
    const bool loop = !f.vectorLoop.empty() && f.array && newBuilt(made);     // `new T[n]`: each element by the parser's loop
    const bool aggregate = f.init == 3 && f.list.members && !f.array;    // `new T{...}` of an aggregate whose members' own initialisers or constructors build them
    const bool built = !copied && !loop && !aggregate && (constructedClass(made) || newBuilt(made));
    if (built && f.ctor.empty()) outside("a 'new' of a class with constructors");
    if (built && f.array) outside("an array 'new' of a class with constructors");
    // [dcl.fct.default]/9: the defaults the parser completed the constructor with, keyed by the `new`'s position.
    const sema::TypedId defaults = built && f.ctorDefaulted && memberDefault_ ? memberDefault_(key_, "^$new:" + std::to_string(syn(id).loc)) : sema::TypedId();
    if (built && f.ctorDefaulted && !defaults.valid()) broken("a 'new' with default arguments the parser recorded no syntax for");
    const std::uint32_t defaulted = defaults.valid() ? count(defaults) : 0u;
    // [expr.new]/20: a constructor that throws has the storage freed; no placement form frees (no placement delete is matched).
    const bool frees = (built || loop) && !f.placed && f.userArgs == 0;
    // The placement's address, the nothrow tag, or the program's allocation function's placement arguments, first.
    const std::uint32_t lead = f.placed || f.nothrow ? 1u : static_cast<std::uint32_t>(f.userArgs);
    if (f.nothrow && f.cookie != 0) outside("a nothrow array 'new' with a cookie");
    // [expr.new]/15 with [dcl.init.list]/3: a braced list reaches a constructor as its arguments, an aggregate as its
    // members; an initializer_list constructor stays outside.
    const bool listed = f.init == 3 && !built && made.isStructOrUnion();
    if (f.init == 3 && built)
        for (std::size_t k = 0; k < T(f.ctorSig).params().size(); k++) {
            const Type &w = *T(f.ctorSig).params()[k], &q = w.isReference() ? *w.referent()->unqualified() : *w.unqualified();
            if (q.isSpecialization() && q.templateName() == "initializer_list") outside("a 'new' of an initializer_list");
        }
    const std::uint32_t argc = built ? static_cast<std::uint32_t>(T(f.ctorSig).params().size()) - 1u - defaulted
                             : listed ? count(id) - lead - (f.array ? 1u : 0u) : (f.init >= 2 || copied ? 1u : 0u);
    const std::uint32_t parts = lead + (f.array ? 1u : 0u) + argc;
    if (count(id) != parts) outside("a 'new' of " + std::to_string(count(id)) + " parts");
    const TypeId sizeT = tid(*types_.get(target_.sizeType()));
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    ValueId at0 = f.placed ? exprTo(child(id, 0), voidPtr).v : ValueId(), tag;
    if (f.nothrow) tag = result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, lvalue(child(id, 0)).v)));
    ValueId bytes = iconst(sizeT, made.size(target_)), n;
    if (f.array) {
        std::vector<ValueId> ops;
        n = exprTo(child(id, lead), sizeT).v;
        ops.push_back(n);
        ops.push_back(bytes);
        bytes = result(add(Op::Mul, sizeT, ops));
    }
    const ValueId elements = bytes;
    if (f.cookie != 0) {
        std::vector<ValueId> ops(1, bytes);
        ops.push_back(iconst(sizeT, f.cookie));
        bytes = result(add(Op::Add, sizeT, ops));
    }
    if (!f.placed) {
        CallInfo info;
        info.symbol = f.symbol;
        std::vector<TypeId> params(1, sizeT);
        std::vector<ValueId> ops(1, bytes);
        if (f.nothrow) { params.push_back(voidPtr); ops.push_back(tag); }
        info.signature = types_.functionType(voidPtr, params);
        if (f.userArgs != 0) {
            const Type &at = T(f.allocSig);
            if (!at.isFunction() || at.params().size() != lead + 1u || !at.returns()->isPointer()) outside("a placement 'new' of another allocation function");
            std::vector<sema::TypedId> placement;
            for (std::uint32_t i = 0; i < lead; i++) placement.push_back(child(id, i));
            argumentList(at, 1, false, placement, false, ops);
            info.signature = f.allocSig;
        }
        info.namedArgs = static_cast<int>(T(info.signature).params().size());
        const std::uint32_t callIndex = static_cast<std::uint32_t>(F().calls.size());
        F().calls.push_back(info);
        const InstId c = callOrInvoke(voidPtr, ops);      // bad_alloc may unwind
        at(c).call = callIndex;
        at0 = result(c);
    }
    const TypeId pt = tid(*types_.pointerTo(&made));
    const ValueId raw = at0;
    if (f.cookie != 0) at0 = arrayCookie(at0, n, made, f.cookie);
    const ValueId p = result(add(Op::Bitcast, pt, std::vector<ValueId>(1, at0)));
    // [expr.new]/13: a null from the nothrow allocator initialises nothing.
    const BlockId nonNull = f.nothrow ? newBlock() : BlockId(), done = f.nothrow ? newBlock() : BlockId();
    if (f.nothrow) { condbr(truth(Val(p, pt)).v, nonNull, done); place(nonNull); }
    // The storage a throw gives back is the allocation's start, in front of a cookie; the nothrow release takes the tag.
    const ValueId freed = f.cookie != 0 ? result(add(Op::Bitcast, pt, std::vector<ValueId>(1, raw))) : p;
    if (loop) {
        // [expr.new]/17 and /20: the elements built by the loop, the storage given back by operator delete[] if one throws.
        const std::size_t mark = live_.size();
        if (frees) storageGuard(freed, made, !f.release.empty() ? f.release : target_.microsoftNames() ? "??_V@YAXPEAX@Z" : "_ZdaPv");
        if (frees && f.nothrow) live_.back().vtt = tag;      // the release's second operand, as a D2's VTT is
        std::vector<TypeId> params;
        params.push_back(pt);
        params.push_back(sizeT);
        std::vector<ValueId> ops;
        ops.push_back(p);
        ops.push_back(n);
        directCall(f.vectorLoop, types_.functionType(types_.voidType()->id(), params), ops);
        if (frees) closeScope(mark, true);
    } else if (built) {
        const std::size_t mark = live_.size();
        const BlockId guardAt = cur_;
        if (frees) storageGuard(p, made, !f.release.empty() ? f.release : target_.microsoftNames() ? "??3@YAXPEAX@Z" : "_ZdlPv");
        if (frees && f.nothrow) live_.back().vtt = tag;
        construct(p, f.ctor, f.ctorSig, made, f.ctorZero, id, lead, defaults);
        if (frees && live_.size() != mark + 1) {
            // [expr.new]/20: the arguments' temporaries outlive the constructor, so the guard stays under them, a flag -
            // zeroed where the full expression began, set where the guard began - cleared once the object is made.
            if (fullFrom() == kNoFull) outside("a 'new' whose constructor's arguments outlive it");
            flagUnder(mark, guardAt, p);
            store(live_[mark].built, iconst(tid(*types_.get(Kind::Bool)), 0));
        } else if (frees) {
            closeScope(mark, true);      // the object made: the storage's guard ends without a free
        }
    } else if (copied) {
        const sema::TypedId v = child(id, parts - 1);
        if (!isLvalueNode(v)) outside("a 'new' of a class copied from what is not an object");
        const Val o = lvalue(v);
        if (T(o.type).unqualified() != made.unqualified()) outside("a 'new' of a class copied from another type");
        copyObject(p, o.v, made);
    } else if (f.init == 1 && f.array) {
        // `new T[n]()` zeroes n elements with the platform's memset, as the parser and clang do.
        std::vector<ValueId> args;
        args.push_back(at0);
        args.push_back(iconst(tid(*types_.get(Kind::Int)), 0));
        args.push_back(elements);
        runtimeCall("memset", voidPtr, args);
    } else if (f.init == 1) {
        const InstId z = add(Op::Memset, TypeId(), std::vector<ValueId>(1, p));      // [dcl.init]/8: zero
        at(z).k = made.size(target_);
    } else if (listed) {
        std::vector<sema::TypedId> values;
        for (std::uint32_t i = lead; i < count(id); i++) values.push_back(child(id, i));
        if (aggregate) aggregateBuilt(p, made, values, f.list);
        else aggregateInit(p, made, values);
    } else if (f.init == 2 && made.isStructOrUnion()) {
        const sema::TypedId v = child(id, parts - 1);
        if (!isLvalueNode(v)) outside("a 'new' of a class copied from what is not an object");
        const Val o = lvalue(v);
        if (T(o.type).unqualified() != made.unqualified()) outside("a 'new' of a class copied from another type");
        copyObject(p, o.v, made);
    } else if (f.init >= 2) {
        store(p, exprTo(child(id, parts - 1), tid(*made.unqualified())).v);
    }
    if (f.nothrow) { if (!terminated()) br(done); place(done); }
    return Val(p, pt);
}

// An array's cookie, [expr.new]/12 as the ABI lays it: n in the last size_t in front of the array - on ARM the element
// size in the word before it - and the array beginning `cookie` bytes into the allocation.
ValueId Lowering::arrayCookie(ValueId raw, ValueId n, const Type &made, int cookie) {
    const TypeId sizeT = tid(*types_.get(target_.sizeType())), cell = tid(*types_.pointerTo(&T(sizeT)));
    const int word = T(sizeT).size(target_);
    InstId g = add(Op::Gep, cell, std::vector<ValueId>(1, raw));
    at(g).k = cookie - word;
    store(result(g), n);
    if (target_.armArrayCookie()) {
        g = add(Op::Gep, cell, std::vector<ValueId>(1, raw));
        at(g).k = cookie - 2 * word;
        store(result(g), iconst(sizeT, made.size(target_)));
    }
    g = add(Op::Gep, F().value(raw).type, std::vector<ValueId>(1, raw));
    at(g).k = cookie;
    return result(g);
}

// [expr.delete] for a scalar or a plain class: nothing to destroy, the pointer handed to the global deallocation
// function the parser called - which takes a null and does nothing, [expr.delete]/2.
Lowering::Val Lowering::deleteExpression(sema::TypedId id) {
    sema::NewFacts d;
    if (newFacts_ && newFacts_(tree_.node(id).syntax, id, d) && d.why.empty() && (!d.dtor.empty() || d.dslot >= 0)) return deleteDestroying(id, d);
    if (newFacts_ && newFacts_(tree_.node(id).syntax, id, d) && d.why.empty() && d.array && !d.vectorLoop.empty()) return deleteArray(id, d);
    const sema::NewFacts f = newFacts(id, "delete");
    if (count(id) != 1) outside("a 'delete' of " + std::to_string(count(id)) + " parts");
    const Val p = decay(expr(child(id, 0)));
    if (!T(p.type).isPointer() || T(p.type).pointee()->unqualified() != T(f.made).unqualified()) outside("a 'delete' of another type");
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    CallInfo info;
    info.symbol = f.symbol;
    info.signature = types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, voidPtr));
    info.namedArgs = 1;
    const std::uint32_t callIndex = static_cast<std::uint32_t>(F().calls.size());
    F().calls.push_back(info);
    const InstId c = add(Op::Call, TypeId(), std::vector<ValueId>(1, result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, p.v)))));
    at(c).call = callIndex;
    return Val(ValueId(), tid(*types_.voidType()));
}

// [expr.delete]/6 for `delete[]` of a class with a destructor, as the parser built it: a null pointer is not destroyed
// (/2); the count read from the cookie, the elements destroyed last first by the class's loop, the allocation freed
// from its start in front of the cookie.
Lowering::Val Lowering::deleteArray(sema::TypedId id, const sema::NewFacts &f) {
    if (count(id) != 1) outside("a 'delete' of " + std::to_string(count(id)) + " parts");
    const Val p = decay(expr(child(id, 0)));
    const Type &made = *T(f.made).unqualified();
    if (!T(p.type).isPointer() || T(p.type).pointee()->unqualified() != &made) outside("a 'delete' of another type");
    const TypeId sizeT = tid(*types_.get(target_.sizeType())), voidPtr = tid(*types_.pointerTo(types_.voidType()));
    const TypeId pt = tid(*types_.pointerTo(&made));
    const BlockId run = newBlock(), done = newBlock();
    condbr(truth(p).v, run, done);
    place(run);
    const InstId c = add(Op::Gep, tid(*types_.pointerTo(&T(sizeT))), std::vector<ValueId>(1, p.v));
    at(c).k = -T(sizeT).size(target_);
    std::vector<TypeId> params(1, pt);
    params.push_back(sizeT);
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, pt, std::vector<ValueId>(1, p.v))));
    ops.push_back(load(result(c), sizeT));
    directCall(f.vectorLoop, types_.functionType(types_.voidType()->id(), params), ops);
    const InstId start = add(Op::Gep, voidPtr, std::vector<ValueId>(1, result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, p.v)))));
    at(start).k = -f.cookie;
    directCall(f.symbol, types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, voidPtr)), std::vector<ValueId>(1, result(start)));
    if (!terminated()) br(done);
    place(done);
    return Val(ValueId(), tid(*types_.voidType()));
}

// [expr.delete]/6 for a class with a destructor, as the parser built it: a null pointer is not destroyed (/2); the
// destructor the parser called, then the global operator delete - or, a virtual one, the deleting slot it read, which
// frees as well: Itanium's D0, Microsoft's ??_G given 1.
Lowering::Val Lowering::deleteDestroying(sema::TypedId id, const sema::NewFacts &f) {
    if (count(id) != 1) outside("a 'delete' of " + std::to_string(count(id)) + " parts");
    const Val p = decay(expr(child(id, 0)));
    if (!T(p.type).isPointer() || T(p.type).pointee()->unqualified() != T(f.made).unqualified()) outside("a 'delete' of another type");
    const Type &ft = T(f.dtorSig);
    if (!ft.isFunction() || ft.params().empty() || !ft.params()[0]->isPointer()) broken("a destructor whose type was not recorded");
    const BlockId run = newBlock(), done = newBlock();
    condbr(truth(p).v, run, done);
    place(run);
    std::vector<ValueId> ops(1, result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, p.v))));
    CallInfo info;
    info.symbol = f.dtor;
    info.signature = f.dtorSig;
    info.namedArgs = static_cast<int>(ft.params().size());
    if (f.dslot >= 0) {
        if (ft.params().size() > 1) ops.push_back(iconst(tid(*ft.params()[1]), 1));
        ops.insert(ops.begin(), virtualCallee(ops[0], f.dtorSig, f.dslot));
        info.symbol.clear();
    }
    if (ops.size() != ft.params().size() + (info.symbol.empty() ? 1 : 0)) outside("a destructor of another shape");
    const std::uint32_t callIndex = static_cast<std::uint32_t>(F().calls.size());
    F().calls.push_back(info);
    const InstId c = callOrInvoke(ft.returns()->isVoid() ? TypeId() : tid(*ft.returns()), ops);
    at(c).call = callIndex;
    if (!terminated()) br(done);
    place(done);
    if (f.dslot >= 0) return Val(ValueId(), tid(*types_.voidType()));
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    CallInfo release;
    release.symbol = f.symbol;
    release.signature = types_.functionType(types_.voidType()->id(), std::vector<TypeId>(1, voidPtr));
    release.namedArgs = 1;
    const std::uint32_t freeIndex = static_cast<std::uint32_t>(F().calls.size());
    F().calls.push_back(release);
    const InstId g = add(Op::Call, TypeId(), std::vector<ValueId>(1, result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, p.v)))));
    at(g).call = freeIndex;
    return Val(ValueId(), tid(*types_.voidType()));
}

// ----- exceptions (M3-IR 3.6, the Itanium half)

// A call inside a try's body or a handler is an invoke: it continues in a fresh block and unwinds to the innermost pad.
InstId Lowering::callOrInvoke(TypeId carries, const std::vector<ValueId> &ops) {
    if (pads_.empty()) return add(Op::Call, carries, ops);
    const BlockId pad = padBlock(pads_.back());
    const BlockId normal = newBlock();
    const InstId c = add(Op::Invoke, carries, ops);
    // Microsoft: a pad opened inside a handler's funclet is a state of its own there, which the selector's rows name;
    // one enclosing the try is not - the call stays in the handler's state (M3-IR 3.6).
    if (funclet_.valid() && pads_.size() > funcletPads_) at(c).bits = 1;
    Succ n, u;
    n.block = normal;
    u.block = pad;
    at(c).succ.push_back(n);
    at(c).succ.push_back(u);
    place(normal);
    return c;
}

// A call of the runtime's own: never an invoke, the way the parser's runtimeCall is written.
// [expr.dynamic.cast]: a pointer to a base converted as any is; otherwise the runtime walks from the operand's class to the
// target's - __dynamic_cast with no hint on Itanium, __RTDynamicCast on Microsoft - and a null operand stays null.
Lowering::Val Lowering::dynamicCastPointer(sema::TypedId id) {
    const sema::TypedNode &n = tree_.node(id);
    if (n.type == nullptr || !n.type->isPointer()) broken("a dynamic_cast the parser recorded no walk for");
    return dynamicWalk(id, decay(expr(child(id, 0))), tid(*n.type));
}

// [expr.dynamic.cast]/9: `dynamic_cast<T &>(o)` is the pointer form on o's address, a null answer __cxa_bad_cast's throw
// - the parser's lowering; the object it names is the answer's.
bool Lowering::dynamicReference(sema::TypedId id) const {
    const std::string &w = text(id);
    return syn(id).kind == syntax::Kind::Cast && count(id) == 1 && w.compare(0, 13, "dynamic_cast<") == 0 &&
           w.find("&>") != std::string::npos && tree_.node(id).type != nullptr;
}

Lowering::Val Lowering::dynamicCastReference(sema::TypedId id) {
    const Type &named = *tree_.node(id).type;
    const Type &to = named.isReference() ? *named.referent() : named;
    if (!to.isStructOrUnion() || !isLvalueNode(child(id, 0))) outside("a dynamic_cast to a reference of what is not an object");
    const Val a = lvalue(child(id, 0));
    const TypeId pt = tid(*types_.pointerTo(&to));
    const Val p = dynamicWalk(id, Val(a.v, tid(*types_.pointerTo(&T(a.type)))), pt);
    std::vector<ValueId> ops(1, p.v);
    ops.push_back(result(add(Op::Null, pt, std::vector<ValueId>())));
    const InstId found = add(Op::ICmp, tid(*types_.get(Kind::Bool)), ops);
    at(found).cc = Cmp::Ne;
    const BlockId ok = newBlock(), bad = newBlock();
    condbr(result(found), ok, bad);
    place(bad);
    throwCall("__cxa_bad_cast", std::vector<ValueId>());
    place(ok);
    return Val(p.v, tid(to));
}

// The walk itself, of a pointer `v` to the target pointer type `to`.
Lowering::Val Lowering::dynamicWalk(sema::TypedId id, const Val &v, TypeId to) {
    std::string src, dst;
    const int kind = dynamicCast_ ? dynamicCast_(tree_.node(id).syntax, src, dst) : 0;
    if (kind == 0) broken("a dynamic_cast the parser recorded no walk for");
    if (!T(v.type).isPointer()) outside("a dynamic_cast of what is not a pointer");
    if (kind == 2) return convert(v, to, true);
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    const TypeId boolT = tid(*types_.get(Kind::Bool));
    const BlockId walk = newBlock(), merge = newBlock();
    std::vector<ValueId> ops;
    ops.push_back(v.v);
    ops.push_back(result(add(Op::Null, v.type, std::vector<ValueId>())));
    const InstId some = add(Op::ICmp, boolT, ops);
    at(some).cc = Cmp::Ne;
    // The null operand's edge carries a null of the target type.
    condbr(result(some), walk, merge, std::vector<ValueId>(), std::vector<ValueId>(1, result(add(Op::Null, to, std::vector<ValueId>()))));
    place(walk);
    const bool ms = target_.microsoftNames();
    if (kind == 3) {
        // [expr.dynamic.cast]/7: the most derived object - offset-to-top, two words before the vptr's address point, on
        // Itanium; __RTCastToVoid, which reads the locator, on Microsoft.
        ValueId whole;
        if (ms) {
            whole = runtimeCall("__RTCastToVoid", voidPtr, std::vector<ValueId>(1, result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, v.v))))).v;
        } else {
            const TypeId chars = tid(*types_.pointerTo(types_.charType())), pd = ptrdiffType();
            const ValueId p = result(add(Op::Bitcast, chars, std::vector<ValueId>(1, v.v)));
            const ValueId vptr = load(result(add(Op::Bitcast, tid(*types_.pointerTo(&T(chars))), std::vector<ValueId>(1, p))), chars);
            const InstId top = add(Op::Gep, tid(*types_.pointerTo(&T(pd))), std::vector<ValueId>(1, vptr));
            at(top).k = -2 * static_cast<long long>(T(chars).size(target_));
            std::vector<ValueId> moved(1, p);
            moved.push_back(load(result(top), pd));
            whole = result(add(Op::Gep, chars, moved));
        }
        br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, to, std::vector<ValueId>(1, whole)))));
    } else {
        std::vector<ValueId> args(1, result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, v.v))));
        if (ms) args.push_back(iconst(tid(*types_.get(Kind::Int)), 0));
        args.push_back(addrOf(src, voidPtr));
        args.push_back(addrOf(dst, voidPtr));
        args.push_back(ms ? iconst(tid(*types_.get(Kind::Int)), 0) : iconst(tid(*types_.get(Kind::LongLong)), -1));
        const Val found = runtimeCall(ms ? "__RTDynamicCast" : "__dynamic_cast", voidPtr, args);
        br(merge, std::vector<ValueId>(1, result(add(Op::Bitcast, to, std::vector<ValueId>(1, found.v)))));
    }
    place(merge);
    return Val(param(merge, to), to);
}

Lowering::Val Lowering::runtimeCall(const std::string &symbol, TypeId returns, const std::vector<ValueId> &args) {
    std::vector<TypeId> params;
    for (std::size_t i = 0; i < args.size(); i++) params.push_back(F().value(args[i]).type);
    CallInfo info;
    info.symbol = symbol;
    info.signature = types_.functionType(returns, params);
    info.namedArgs = static_cast<int>(params.size());
    Function &f = F();
    const std::uint32_t callIndex = static_cast<std::uint32_t>(f.calls.size());
    f.calls.push_back(info);
    const TypeId carries = T(returns).isVoid() ? TypeId() : returns;
    const InstId c = add(Op::Call, carries, args);
    at(c).call = callIndex;
    return Val(result(c), returns);
}

// One selector index per type_info, however many rows name it - the parser's typeIndexFor, per function.
int Lowering::typeIndexFor(const std::string &sym) {
    for (std::size_t i = 0; i < typeTable_.size(); i++) if (typeTable_[i] == sym) return static_cast<int>(i) + 1;
    typeTable_.push_back(sym);
    return static_cast<int>(typeTable_.size());
}

// A pad's block, made on first use: the runtime arrives with the exception pointer and the selector as its parameters.
BlockId Lowering::padBlock(Pad &p) {
    if (p.block.valid()) return p.block;
    // Inside a Microsoft handler a pad is a cleanup funclet of its own, emitted apart from the handler's blocks.
    const BlockId was = funclet_;
    funclet_ = BlockId();
    p.block = newBlock();
    funclet_ = was;
    F().blockArena[p.block.v].pad = true;
    p.ptr = param(p.block, tid(*types_.pointerTo(types_.voidType())));
    p.sel = param(p.block, tid(*types_.get(Kind::Int)));
    return p.block;
}

// A virtual base's cleanup destroys it only where its constructor's count says it was built (msGuardedVirtualBase), a
// temporary only where its built flag is set: the funclet's own blocks, tagged with its pad so the selector emits them
// inside it, and the cleanupret after them.
void Lowering::msCountedDestroy(const Live &l, BlockId pad) {
    const BlockId was = funclet_;
    funclet_ = pad;
    const BlockId yes = newBlock(), after = newBlock();
    funclet_ = was;
    const TypeId intT = types_.intType()->id();
    std::vector<ValueId> cmp;
    if (l.built.valid()) {
        condbr(load(l.built, tid(*types_.get(Kind::Bool))), yes, after);
    } else {
        cmp.push_back(load(l.when, intT));
        cmp.push_back(iconst(intT, l.above));
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
        at(c).cc = Cmp::Sgt;
        condbr(result(c), yes, after);
    }
    place(yes);
    destroy(l);
    br(after);
    place(after);
}

// The state a pad made inside a Microsoft handler chains to (the walker's toState): a pad opened inside the funclet,
// else the handler's own, whose state goes on to the try's parent; outside a handler, the innermost pad or none.
BlockId Lowering::msEnclosingPad() {
    if (pads_.size() > funcletPads_) return padBlock(pads_.back());
    return funclet_;
}

// A cleanup funclet's cleanupret: an edge to the pad it chains to, with the pointer and the selector; inside a handler
// with no pad of its own, `k` names the handler, whose state it chains to, and control goes where the handler unwinds.
void Lowering::msCleanupRet(const Pad &p) {
    const InstId r = add(Op::CleanupRet, TypeId(), std::vector<ValueId>());
    const BlockId to = msEnclosingPad();
    if (!to.valid()) return;
    if (to.v == funclet_.v) { at(r).k = static_cast<long long>(to.v); return; }
    Succ s;
    s.block = to;
    s.first = static_cast<std::uint32_t>(F().operands.size());
    s.count = 2;
    F().operands.push_back(p.ptr);
    F().operands.push_back(p.sel);
    at(r).succ.push_back(s);
}

// A local's alloca: entryAlloca's, raised to the alignment `alignas` asked of it (FunctionFacts::localAligns, by the
// parser's serial on its record - a constructed class's is its constructor's call) - the walker's prologue realigns
// the frame to it, as for its own slots. A local with no serial, where the function has such a local, is refused.
ValueId Lowering::localAlloca(sema::TypedId var, TypeId slotType) {
    const ValueId slot = entryAlloca(slotType, text(var));
    F().frame.back().serial = tree_.resolution(var).serial;
    if (localAligns_.empty()) return slot;
    const sema::Resolution &r = tree_.resolution(var);
    if (r.serial < 0) outside("a local with alignas beside one the parser gave no serial");
    const std::map<int, int>::const_iterator a = localAligns_.find(r.serial);
    if (a == localAligns_.end()) return slot;
    Function &f = F();
    AllocaInfo &info = f.frame.back();
    if (a->second > info.align) { info.align = a->second; f.insts.back().align = a->second; }
    if (a->second > f.frameAlign) f.frameAlign = a->second;
    return slot;
}

// An alloca in the entry block, whatever block the statement stands in; its value is the object's address. A frame
// object of 16 bytes or more is aligned at 16, as the walker lays it.
ValueId Lowering::entryAlloca(TypeId slotType, const std::string &name) {
    Function &f = F();
    AllocaInfo a;
    a.type = slotType;
    a.align = T(slotType).align(target_);
    const Type &st = T(slotType);
    if ((st.isArray() || st.isStructOrUnion()) && st.size(target_) >= 16 && a.align < 16) a.align = 16;
    a.name = name;
    Inst in;
    in.op = Op::Alloca;
    in.type = tid(*types_.pointerTo(&T(slotType)));
    in.first = static_cast<std::uint32_t>(f.operands.size());
    in.k = static_cast<long long>(f.frame.size());
    in.align = a.align;
    const InstId al(static_cast<std::uint32_t>(f.insts.size()));
    Value val;
    val.type = in.type;
    val.def = al;
    in.result = ValueId(static_cast<std::uint32_t>(f.values.size()));
    f.values.push_back(val);
    f.insts.push_back(in);
    f.blockArena[f.entry.v].insts.push_back(al);
    f.frame.push_back(a);
    return result(al);
}

// Where a pad goes when it is done: the enclosing pad with the same pointer and selector, or out of the frame.
void Lowering::resumeFrom(const Pad &p, std::size_t enclosing) {
    if (enclosing != 0) {
        std::vector<ValueId> args;
        args.push_back(p.ptr);
        args.push_back(p.sel);
        br(padBlock(pads_[enclosing - 1]), args);
        return;
    }
    // TI's runtime keeps the exception itself: `__cxa_end_cleanup()` (Target::resumeTakesException, measured from cl6x).
    if (target_.resumeTakesException()) runtimeCall("_Unwind_Resume", tid(*types_.voidType()), std::vector<ValueId>(1, p.ptr));
    else runtimeCall("__cxa_end_cleanup", tid(*types_.voidType()), std::vector<ValueId>());
    add(Op::Unreachable, TypeId(), std::vector<ValueId>());
}

// The thrown operand and the type the exception object takes: a plain class lvalue's bytes, or a scalar's value. A
// class the lowering cannot copy into the object by its bytes - one a constructor builds - stays out.
Lowering::Val Lowering::thrownValue(sema::TypedId id, TypeId &thrown) {
    if (count(id) != 1) outside("a throw of " + std::to_string(count(id)) + " parts");
    const sema::TypedId operand = child(id, 0);
    Val v;
    if (tree_.node(operand).type != nullptr && plainClass(*tree_.node(operand).type->unqualified()) && objectNode(operand)) {
        v = object(operand);        // `throw e`, `throw P()`: the object whose bytes the exception object takes
    } else {
        if (tree_.node(operand).type != nullptr && tree_.node(operand).type->unqualified()->isStructOrUnion())
            outside("a throw of a class that is not plain");
        v = decay(expr(operand));
        if (!v.type.valid() || !scalar(T(v.type))) outside("a throw of what is not a scalar");
        if (T(v.type).isMemberPointer()) outside("a throw of a pointer to a data member");
    }
    thrown = T(v.type).unqualified()->id();
    return v;
}

// [except.throw]/3 for a class a constructor builds: the exception object - the runtime's on Itanium, the frame's on
// Microsoft - copied by the copy constructor the parser chose, or by its bytes where the copy is trivial, from an object or
// from a temporary built here that dies after it; where the parser made pads, those of a copy that throws. False otherwise.
bool Lowering::classThrow(sema::TypedId id, ValueId &object, TypeId &thrown) {
    if (count(id) != 1) return false;
    const sema::TypedId operand = child(id, 0);
    const TypeId ot = TypeTable::id(tree_.node(operand).type);
    if (!ot.valid() || !T(ot).unqualified()->isStructOrUnion() || plainClass(*T(ot).unqualified())) return false;
    const Type &t = *T(ot).unqualified();
    std::string copy;
    TypeId sig;
    bool defaulted = false;
    // No copy constructor recorded: a class whose copy is trivial, which the parser stores as bytes ([class.copy]/12).
    const bool bytes = !memberBuilt_ || !memberBuilt_(key_, "$throw", syn(id).loc, copy, sig, defaulted);
    if (bytes && (t.nonTrivialCopy() || t.polymorphic())) outside("a throw of a class that is not plain");
    if (t.hasVirtualBase()) outside("a throw of a class with a virtual base");
    if (!bytes) {
        const Type &ft = T(sig);
        if (ft.params().size() != 2 || ft.params()[0]->pointee()->unqualified() != &t || !ft.params()[1]->isReference() ||
            ft.params()[1]->referent()->unqualified() != &t)
            outside("a throw copied by a constructor of another class");
    }
    const bool temporaryOperand = syn(operand).kind == syntax::Kind::Call && count(operand) != 0 && temporaryBuilt_ &&
                                  tree_.resolution(operand).what == sema::Resolution::Temporary &&
                                  tree_.resolution(child(operand, 0)).what == sema::Resolution::TypeName;
    if (!isLvalueNode(operand) && !temporaryOperand) outside("a throw of a class value that is not an object or a temporary");
    const std::string dtor = t.hasDestructor() && destructor_ ? destructor_(t.id()) : std::string();
    if (t.hasDestructor() && dtor.empty()) broken("a throw of a class whose destructor the parser recorded none for");
    thrown = t.id();
    const std::size_t mark = live_.size();
    // The storage is the parser's temporary only where the copy is a constructor's call that may throw.
    const bool storageGuard = !bytes && !target_.microsoftNames();
    if (target_.microsoftNames()) {
        object = entryAlloca(thrown, ".ex");
    } else {
        const TypeId size = tid(*types_.get(target_.sizeType()));
        const Val got = runtimeCall("__cxa_allocate_exception", tid(*types_.pointerTo(types_.voidType())),
                                    std::vector<ValueId>(1, iconst(size, t.size(target_))));
        object = result(add(Op::Bitcast, types_.pointerTo(thrown), std::vector<ValueId>(1, got.v)));
        if (storageGuard) guard(object, t, "__cxa_free_exception");
    }
    ValueId from;
    if (isLvalueNode(operand)) {
        const Val o = lvalue(operand);
        if (T(o.type).unqualified() != &t) outside("a throw of an object of another class");
        if (!bytes && T(o.type).isConst() && !T(sig).params()[1]->referent()->isConst()) outside("a throw whose copy drops const");
        from = o.v;
    } else {
        // A polymorphic class's constructor stores its own vptr: the temporary is that call on a slot of the frame.
        if (!constructed_ || !constructed_(t.id()) || !buildableLayout(t, true)) outside("a throw of a temporary the lowering cannot build");
        std::string symbol;
        TypeId built;
        bool zero = false;
        const bool ctor = temporaryBuilt_(tree_.node(operand).syntax, symbol, built, zero), braced = !ctor && text(operand) == "{}";
        if (!ctor && !braced) broken("a thrown temporary built by no constructor the parser recorded");
        // Its arguments' temporaries are the operand's: alive to the copy below, which destroys them before the throw.
        openFull();
        if (braced) {    // [except.throw]/3, [dcl.init.list]/3: an aggregate's braces build it member by member
            sema::ListBuilt lb;     // `T{a, b}`, a call `{}` whose parts after the class's name are the members' values
            if (!listBuilt_ || !listBuilt_(tree_.node(operand).syntax, lb) || !lb.members) outside("a thrown temporary list-initialised");
            from = entryAlloca(thrown, "$tmp");
            std::vector<sema::TypedId> parts;
            for (std::uint32_t i = 1; i < count(operand); i++) parts.push_back(child(operand, i));
            aggregateBuilt(from, t, parts, lb);
            full_.pop_back();
            if (t.hasDestructor()) guard(from, t, dtor);
        } else {
            from = entryAlloca(thrown, "$tmp");
            construct(from, symbol, built, t, zero, operand, 1);
            full_.pop_back();
            if (t.hasDestructor()) guard(from, t, dtor);
        }
    }
    if (bytes) {
        copyObject(object, from, t);
    } else {
        const Type &ft = T(sig);
        std::vector<ValueId> ops;
        ops.push_back(result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, object))));
        ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(ft.params()[1]->referent())), std::vector<ValueId>(1, from))));
        directCall(copy, sig, ops);
    }
    // [except.throw]/3: the object made, the operand's temporaries destroyed, last made first; the storage's guard ends without a free.
    closeScope(mark + (storageGuard ? 1 : 0));
    closeScope(mark, true);
    return true;
}

// The target's std::terminate ([except.terminate]): the UCRT's, of C linkage, on Windows; a set_terminate handler runs.
static std::string terminateName(const Target &t) { return t.microsoftNames() ? "terminate" : "_ZSt9terminatev"; }

// [except.spec]/9: `throw e` in a noexcept function outside every try and handler of its own is e's value, then
// std::terminate - no handler could take it. The noexcept wrap's catch-all is the one catching pad that is no try.
bool Lowering::abortingThrow(sema::TypedId id) {
    if (!F().noexcept_ || count(id) == 0 || handlerDepth_ != 0) return false;
    if (!noexceptWrap_)
        for (const Pad &p : pads_)
            if (!p.cleanup) return false;
    TypeId thrown;
    thrownValue(id, thrown);
    runtimeCall(terminateName(target_), types_.voidType()->id(), std::vector<ValueId>());
    return true;
}

// [except.throw] on the Itanium ABI, as the parser writes it: the exception object allocated by the runtime, the
// operand stored into it - a scalar's value or a plain class's bytes - and __cxa_throw, an invoke inside a try;
// `throw;` is __cxa_rethrow. A class with a copy of its own stays outside; that ABI's own shape is below.
void Lowering::throwExpr(sema::TypedId id) {
    if (abortingThrow(id)) return;
    if (target_.microsoftNames()) { microsoftThrow(id); return; }
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    if (count(id) == 0) {
        throwCall("__cxa_rethrow", std::vector<ValueId>());
        return;
    }
    TypeId thrown;
    ValueId built;
    if (classThrow(id, built, thrown)) {
        if (!typeInfo_) outside("a throw with no type_info to name");
        const std::string info = typeInfo_(thrown);
        if (info.empty()) outside("a throw of a type with no type_info");
        const std::string dtor = T(thrown).hasDestructor() && destructor_ ? destructor_(thrown) : std::string();
        std::vector<ValueId> args;
        args.push_back(result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, built))));
        args.push_back(addrOf(info, voidPtr));
        args.push_back(dtor.empty() ? result(add(Op::Null, voidPtr, std::vector<ValueId>())) : addrOf(dtor, voidPtr));
        throwCall("__cxa_throw", args);
        return;
    }
    const Val v = thrownValue(id, thrown);
    if (!typeInfo_) outside("a throw with no type_info to name");
    const std::string info = typeInfo_(thrown);
    if (info.empty()) outside("a throw of a type with no type_info");
    const TypeId size = tid(*types_.get(target_.sizeType()));
    const Val object = runtimeCall("__cxa_allocate_exception", voidPtr,
                                   std::vector<ValueId>(1, iconst(size, T(thrown).size(target_))));
    const ValueId typed = result(add(Op::Bitcast, types_.pointerTo(thrown), std::vector<ValueId>(1, object.v)));
    if (T(thrown).isStructOrUnion()) copyObject(typed, v.v, T(thrown));
    else store(typed, convert(v, thrown).v);
    std::vector<ValueId> args;
    args.push_back(object.v);
    args.push_back(addrOf(info, voidPtr));
    args.push_back(result(add(Op::Null, voidPtr, std::vector<ValueId>())));
    throwCall("__cxa_throw", args);
}

// **The Microsoft ABI throws from the stack**, as the parser writes it: the object in a slot of the frame, then
// _CxxThrowException(&object, &_TI...) with the ThrowInfo chain the parser finished for this type - an invoke inside
// a cleanup's region. `throw;` is the same call with two nulls. A class with a copy of its own stays outside.
void Lowering::microsoftThrow(sema::TypedId id) {
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    std::vector<ValueId> args;
    if (count(id) == 0) {
        args.push_back(result(add(Op::Null, voidPtr, std::vector<ValueId>())));
        args.push_back(args[0]);
        throwCall("_CxxThrowException", args);
        return;
    }
    TypeId thrown;
    ValueId object;
    if (!classThrow(id, object, thrown)) {
        const Val v = thrownValue(id, thrown);
        object = entryAlloca(thrown, ".ex");
        if (T(thrown).isStructOrUnion()) copyObject(object, v.v, T(thrown));
        else store(object, convert(v, thrown).v);
    }
    if (!msThrowInfo_) outside("a throw with no ThrowInfo to name");
    const std::string info = msThrowInfo_(thrown);
    if (info.empty()) outside("a throw of a type whose ThrowInfo the parser did not finish");
    args.push_back(result(add(Op::Bitcast, voidPtr, std::vector<ValueId>(1, object))));
    args.push_back(addrOf(info, voidPtr));
    throwCall("_CxxThrowException", args);
}

// A runtime call that does not return: an invoke inside a try or a handler, so the throw reaches its pad, then the
// end of the block.
void Lowering::throwCall(const std::string &symbol, const std::vector<ValueId> &args) {
    std::vector<TypeId> params;
    for (std::size_t i = 0; i < args.size(); i++) params.push_back(F().value(args[i]).type);
    CallInfo info;
    info.symbol = symbol;
    info.signature = types_.functionType(types_.voidType()->id(), params);
    info.namedArgs = static_cast<int>(params.size());
    Function &f = F();
    const std::uint32_t callIndex = static_cast<std::uint32_t>(f.calls.size());
    f.calls.push_back(info);
    const InstId c = callOrInvoke(TypeId(), args);
    at(c).call = callIndex;
    add(Op::Unreachable, TypeId(), std::vector<ValueId>());
}

// [except.handle]/16: a jump out of n handlers ends each catch, innermost first.
void Lowering::endCatches(std::size_t n) {
    for (std::size_t i = 0; i < n; i++) runtimeCall("__cxa_end_catch", tid(*types_.voidType()), std::vector<ValueId>());
}

// [except.handle]/16 for a jump out of n Itanium handlers: each handler's own objects destroyed, then its catch ended,
// innermost first; then what the jump leaves above `mark` outside them.
void Lowering::leaveCatches(std::size_t n, std::size_t mark) {
    if (n > handlerLive_.size()) outside("a jump out of handlers the lowering did not open");
    std::size_t upper = live_.size();
    for (std::size_t h = 0; h < n; h++) {
        const std::size_t from = handlerLive_[handlerLive_.size() - 1 - h];
        for (std::size_t k = upper; k-- > from; ) if (live_[k].slot.v != elidedSlot_.v) destroyWhen(live_[k]);
        endCatches(1);
        upper = from;
    }
    for (std::size_t k = upper; k-- > mark; ) if (live_[k].slot.v != elidedSlot_.v) destroyWhen(live_[k]);
}

// **A `try` and its handlers, as the parser writes them for the Itanium ABI**: the body's calls unwind to one pad, whose
// chain tests the selector against each handler's index and hands what nothing matched to the enclosing pad or to
// _Unwind_Resume; a handler begins its catch, binds its object, and ends it on every way out (a jump: endCatches; a throw: its own cleanup pad).
void Lowering::tryStatement(sema::TypedId id) {
    if (target_.microsoftNames()) { microsoftTry(id); return; }
    const std::uint32_t n = count(id);
    if (n < 2) outside("a try with no handler");
    std::vector<sema::TypedId> handlers;
    for (std::uint32_t i = 1; i < n; i++) handlers.push_back(child(id, i));
    TryState st;
    tryOpen(handlers, st);
    block(child(id, 0));
    tryClose(st, false);
}

// What an Itanium handler takes by value: a scalar that is no pointer, or a class copied by the copy constructor the parser
// recorded for the handler, or by its bytes ([class.copy]/12) - with its destructor known where it has one.
bool Lowering::caughtByValue(sema::TypedId handler, const Type &c) {
    if (!c.isStructOrUnion()) return scalar(c) && !c.isMemberPointer();
    if (!c.isComplete() || c.kind() == Kind::Union || c.hasVirtualBase()) return false;
    std::string copy;
    TypeId sig;
    if (!(caughtCopy_ && caughtCopy_(tree_.node(handler).syntax, copy, sig)) && (c.nonTrivialCopy() || c.polymorphic())) return false;
    return !c.hasDestructor() || (destructor_ && !destructor_(c.id()).empty());
}

// [except.handle]/3: the caught object copy-initialised from the exception object by its copy constructor, which ends the
// program should it throw - a catch-all row's pad, as the parser's terminate scope around the copy is.
void Lowering::caughtCopied(ValueId slot, ValueId from, const std::string &copy, TypeId sig) {
    const Type &ft = T(sig);
    if (ft.params().size() != 2 || !ft.params()[0]->isPointer() || !ft.params()[1]->isReference())
        outside("a catch copied by a constructor of another shape");
    Pad t;
    t.cleanup = false;
    t.own = 1;
    t.types.push_back(std::string());
    t.indices.push_back(typeIndexFor(std::string()));
    pads_.push_back(t);
    std::vector<ValueId> ops;
    ops.push_back(result(add(Op::Bitcast, tid(*ft.params()[0]), std::vector<ValueId>(1, slot))));
    ops.push_back(result(add(Op::Bitcast, tid(*types_.pointerTo(ft.params()[1]->referent())), std::vector<ValueId>(1, from))));
    directCall(copy, sig, ops);
    t = pads_.back();
    pads_.pop_back();
    if (!t.block.valid()) return;
    const BlockId back = cur_;
    place(t.block);
    const InstId tp = add(Op::CatchPad, TypeId(), std::vector<ValueId>());
    at(tp).syms = t.types;
    at(tp).cases.push_back(t.indices[0]);
    at(tp).k = 1;
    runtimeCall("__cxa_begin_catch", tid(*types_.pointerTo(types_.voidType())), std::vector<ValueId>(1, t.ptr));
    runtimeCall("_ZSt9terminatev", tid(*types_.voidType()), std::vector<ValueId>());
    add(Op::Unreachable, TypeId(), std::vector<ValueId>());
    place(back);
}

void Lowering::tryOpen(const std::vector<sema::TypedId> &handlers, TryState &st) {
    std::vector<TryHandler> &hs = st.hs;
    Pad p;
    p.cleanup = false;
    p.own = handlers.size();
    for (std::size_t i = 0; i < handlers.size(); i++) {
        TryHandler h;
        h.node = handlers[i];
        if (syn(h.node).kind != syntax::Kind::Catch) outside("a try whose part is not a handler");
        const std::uint32_t parts = count(h.node);
        h.caught = TypeId();
        h.index = 0;
        if (parts == 1 && text(h.node) == "...") {
            h.body = child(h.node, 0);
        } else if (parts == 2 && syn(child(h.node, 0)).kind == syntax::Kind::Var) {
            h.var = child(h.node, 0);
            h.body = child(h.node, 1);
            if (tree_.node(h.var).type == nullptr) outside("a caught object not typed");
            const Type &t = *tree_.node(h.var).type;
            h.caught = (t.isReference() ? t.referent()->unqualified() : t.unqualified())->id();
            const Type &c = T(h.caught);
            if (t.isReference() ? !referable(c) : !caughtByValue(h.node, c))
                outside("a catch of '" + t.describe() + "'");
            if (!typeInfo_) outside("a catch with no type_info to name");
            h.sym = typeInfo_(h.caught);
            if (h.sym.empty()) outside("a catch of a type with no type_info");
        } else if (parts == 1 && text(h.node).empty() && unnamedCaught_ && !unnamedCaught_(tree_.node(h.node).syntax).empty()) {
            // `catch (T)` with no name: nothing to bind, only the type_info the parser named for it.
            h.body = child(h.node, 0);
            h.sym = unnamedCaught_(tree_.node(h.node).syntax);
        } else {
            // A named handler whose var node the tree lost, in one shape of the suite (M3-PLAN), stays the parser's.
            outside(parts == 1 ? "a handler whose caught object the syntax tree does not hold" : "a handler of " + std::to_string(parts) + " parts");
        }
        h.index = typeIndexFor(h.sym);
        hs.push_back(h);
        p.types.push_back(h.sym);
        p.indices.push_back(h.index);
    }
    // The chain goes on with the enclosing pads' types, each once; a cleanup anywhere outside asks for the filter-0 row.
    for (std::size_t k = pads_.size(); k-- > 0; ) {
        const Pad &outer = pads_[k];
        if (outer.cleanup) p.cleanup = true;
        for (std::size_t t = 0; t < outer.types.size(); t++) {
            bool have = false;
            for (std::size_t c = 0; c < p.types.size(); c++) if (p.types[c] == outer.types[t] && p.indices[c] == outer.indices[t]) have = true;
            if (!have) { p.types.push_back(outer.types[t]); p.indices.push_back(outer.indices[t]); }
        }
    }
    st.done = newBlock();
    pads_.push_back(p);
}

void Lowering::tryClose(TryState &st, bool rethrows) {
    const std::vector<TryHandler> &hs = st.hs;
    const BlockId done = st.done;
    const TypeId voidPtr = tid(*types_.pointerTo(types_.voidType()));
    Pad p = pads_.back();
    pads_.pop_back();
    br(done);
    if (!p.block.valid()) {     // nothing in the body could throw: the handlers are dead code
        place(done);
        if (rethrows && !terminated()) add(Op::Unreachable, TypeId(), std::vector<ValueId>());
        return;
    }
    // The enclosing pad by index: pads_ grows under a handler and a pointer into it would not survive.
    const std::size_t encAt = pads_.size();

    place(p.block);
    const InstId cp = add(Op::CatchPad, TypeId(), std::vector<ValueId>());
    at(cp).syms = p.types;
    for (std::size_t i = 0; i < p.indices.size(); i++) at(cp).cases.push_back(p.indices[i]);
    at(cp).k = static_cast<long long>(p.own);
    at(cp).bits = (p.cleanup ? 1u : 0u) | (encAt != 0 ? 2u : 0u);
    std::vector<BlockId> handlerBlocks;
    for (std::size_t i = 0; i < hs.size(); i++) {
        const BlockId hb = newBlock(), next = newBlock();
        handlerBlocks.push_back(hb);
        std::vector<ValueId> cmp;
        cmp.push_back(p.sel);
        cmp.push_back(iconst(tid(*types_.get(Kind::Int)), hs[i].index));
        const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
        at(c).cc = Cmp::Eq;
        condbr(result(c), hb, next);
        place(next);
    }
    resumeFrom(p, encAt);

    for (std::size_t i = 0; i < hs.size(); i++) {
        place(handlerBlocks[i]);
        const sema::TypedId hv = hs[i].var;
        const TypeId declared = hv.valid() ? TypeTable::id(tree_.node(hv).type) : TypeId();
        const bool byValueClass = declared.valid() && !T(declared).isReference() && T(hs[i].caught).isStructOrUnion();
        std::string copy;
        TypeId copySig;
        const bool copies = byValueClass && caughtCopy_ && caughtCopy_(tree_.node(hs[i].node).syntax, copy, copySig);
        // [except.handle]/3: a class with a copy constructor is copied from __cxa_get_exception_ptr's pointer, the catch begun after.
        const bool copyFirst = copies && target_.hasGetExceptionPtr();
        ValueId slot;
        if (copyFirst) {
            slot = entryAlloca(declared, text(hv));
            caughtCopied(slot, runtimeCall("__cxa_get_exception_ptr", voidPtr, std::vector<ValueId>(1, p.ptr)).v, copy, copySig);
        }
        const Val obj = runtimeCall("__cxa_begin_catch", voidPtr, std::vector<ValueId>(1, p.ptr));
        if (hv.valid()) {
            const Type &t = T(declared);
            // By value, the scalar is copied out of the exception object; a reference holds what __cxa_begin_catch handed back.
            const TypeId objPtr = types_.pointerTo(hs[i].caught);
            const ValueId asT = result(add(Op::Bitcast, objPtr, std::vector<ValueId>(1, obj.v)));
            if (t.isReference()) {
                const TypeId slotType = tid(*types_.pointerTo(t.referent()));
                slot = entryAlloca(slotType, text(hv));
                store(slot, result(add(Op::Bitcast, slotType, std::vector<ValueId>(1, asT))));
            } else if (byValueClass) {
                if (!copyFirst) slot = entryAlloca(tid(t), text(hv));
                if (copies && !copyFirst) caughtCopied(slot, obj.v, copy, copySig);
                else if (!copies) copyObject(slot, asT, T(hs[i].caught));      // a copy that is its bytes, [class.copy]/12
            } else if (T(hs[i].caught).isPointer() && !target_.beginCatchReturnsObject()) {
                // A pointer caught is the value __cxa_begin_catch hands back, adjusted to the base the handler names.
                slot = entryAlloca(tid(t), text(hv));
                store(slot, result(add(Op::Bitcast, hs[i].caught, std::vector<ValueId>(1, obj.v))));
            } else {
                slot = entryAlloca(tid(t), text(hv));
                store(slot, load(asT, hs[i].caught));
            }
            locals_[tree_.node(hv).syntax.v] = std::make_pair(slot, tid(t));
        }
        // The handler's own cleanup: an exception out of it ends this catch and goes on to what encloses the try.
        Pad cleanup;
        cleanup.cleanup = true;
        cleanup.own = 0;
        if (encAt != 0) { cleanup.types = pads_[encAt - 1].types; cleanup.indices = pads_[encAt - 1].indices; }
        pads_.push_back(cleanup);
        handlerDepth_++;
        handlerLive_.push_back(live_.size());
        // [except.handle]/16: the object caught by value is the handler's, destroyed on each way out before the catch ends.
        const std::size_t caughtMark = live_.size();
        if (byValueClass && T(hs[i].caught).hasDestructor()) {
            const std::string dtor = destructor_ ? destructor_(hs[i].caught) : std::string();
            if (dtor.empty()) broken("a catch of a class whose destructor the parser recorded none for");
            guard(slot, T(hs[i].caught), dtor);
        }
        block(hs[i].body);
        // A constructor's handler that falls off its end rethrows, inside its own cleanup: the catch ends as the exception goes.
        if (rethrows && !terminated()) throwCall("__cxa_rethrow", std::vector<ValueId>());
        closeScope(caughtMark);
        handlerLive_.pop_back();
        handlerDepth_--;
        cleanup = pads_.back();
        pads_.pop_back();
        if (!terminated()) {
            endCatches(1);
            br(done);
        }
        if (cleanup.block.valid()) {
            place(cleanup.block);
            const InstId cl = add(Op::CleanupPad, TypeId(), std::vector<ValueId>());
            at(cl).syms = cleanup.types;
            for (std::size_t k = 0; k < cleanup.indices.size(); k++) at(cl).cases.push_back(cleanup.indices[k]);
            // A row of no types is a cleanup by its action 0; the filter-0 record is asked only where the chain has types.
            at(cl).bits = (cleanup.types.empty() ? 0u : 1u) | (encAt != 0 ? 2u : 0u);
            endCatches(1);
            resumeFrom(cleanup, encAt);
        }
    }
    place(done);
    if (rethrows && !terminated()) add(Op::Unreachable, TypeId(), std::vector<ValueId>());     // a constructor's body returned
}

// The filter's chain: a selector below 0 is an exception the list does not allow, handed to __cxa_call_unexpected;
// anything else the list allowed, and the frame unwinds on.
// The catch-all a noexcept body is wrapped in: the exception begun, then std::terminate, as clang's __clang_call_terminate.
void Lowering::noexceptAbort(const Pad &p) {
    const BlockId back = cur_;
    place(p.block);
    const InstId cp = add(Op::CatchPad, TypeId(), std::vector<ValueId>());
    at(cp).syms = p.types;
    at(cp).cases.push_back(p.indices[0]);
    at(cp).k = 1;
    runtimeCall("__cxa_begin_catch", tid(*types_.pointerTo(types_.voidType())), std::vector<ValueId>(1, p.ptr));
    runtimeCall(terminateName(target_), tid(*types_.voidType()), std::vector<ValueId>());
    add(Op::Unreachable, TypeId(), std::vector<ValueId>());
    place(back);
}

void Lowering::specFilterChain(const Pad &p) {
    const BlockId back = cur_;
    place(p.block);
    const InstId cp = add(Op::CatchPad, TypeId(), std::vector<ValueId>());
    at(cp).syms = p.types;
    at(cp).cases.push_back(p.indices[0]);
    at(cp).k = 1;
    const BlockId unexpected = newBlock(), allowed = newBlock();
    std::vector<ValueId> cmp;
    cmp.push_back(p.sel);
    cmp.push_back(iconst(tid(*types_.get(Kind::Int)), 0));
    const InstId c = add(Op::ICmp, tid(*types_.get(Kind::Bool)), cmp);
    at(c).cc = Cmp::Slt;
    condbr(result(c), unexpected, allowed);
    place(unexpected);
    runtimeCall("__cxa_call_unexpected", tid(*types_.voidType()), std::vector<ValueId>(1, p.ptr));
    add(Op::Unreachable, TypeId(), std::vector<ValueId>());
    place(allowed);
    resumeFrom(p, 0);
    place(back);
}

// A jump out of n handlers: the catches ended, what the jump leaves destroyed, and the branch. On the Microsoft ABI a
// handler is a funclet, so it hands the runtime an exit block's address (a catchret, M3-IR 3.6) and the exit, in the
// body, destroys and branches on; the exit is listed on the try's CatchPad for the selector's flow.
void Lowering::leaveHandlers(std::size_t n, std::size_t mark, BlockId target, const std::vector<ValueId> &args) {
    if (!target_.microsoftNames() || n == 0) {
        leaveCatches(n, mark);
        br(target, args);
        return;
    }
    if (terminated()) return;
    if (n > handlerLive_.size() || handlerLive_[handlerLive_.size() - n] < mark) outside("a jump out of Microsoft handlers the lowering did not open");
    msLeave(n, mark, target, args, live_.size());
}

// An instruction appended to a block that has ended: its terminator and the pending line marks set aside meanwhile.
InstId Lowering::addInto(BlockId b, Op op, TypeId type, const std::vector<ValueId> &ops) {
    const BlockId back = cur_;
    const InstId term = F().blockArena[b.v].term;
    F().blockArena[b.v].term = InstId();
    auto marks = std::move(marks_);
    marks_.clear();
    place(b);
    const InstId id = add(op, type, ops);
    marks_ = std::move(marks);
    F().blockArena[b.v].term = term;
    place(back);
    return id;
}

// The frame slot a Microsoft funclet reads body value v from (the M3a.4 rule), stored where v is made: after its
// instruction, at the head of the block it is a parameter of, or at the entry's end, past the slot's own alloca.
ValueId Lowering::funcletSlot(ValueId v) {
    const std::map<std::uint32_t, ValueId>::const_iterator known = funcletSlots_.find(v.v);
    if (known != funcletSlots_.end()) return known->second;
    const Value val = F().value(v);
    if (!scalar(T(val.type))) outside("a handler reading a value of the body that is no scalar on the Microsoft ABI");
    BlockId home = val.param;
    for (std::size_t b = 0; !home.valid() && b < F().blocks.size(); b++) {
        const Block &blk = F().block(F().blocks[b]);
        for (std::size_t k = 0; k < blk.insts.size(); k++) if (blk.insts[k].v == val.def.v) home = F().blocks[b];
    }
    if (!home.valid()) outside("a handler reading a call's value across its unwind edge on the Microsoft ABI");
    const ValueId slot = entryAlloca(val.type, "$held");
    std::vector<ValueId> ops(1, slot);
    ops.push_back(v);
    const InstId st = addInto(home, Op::Store, TypeId(), ops);
    std::vector<InstId> &ins = F().blockArena[home.v].insts;
    if (home.v != F().entry.v) {
        ins.pop_back();
        std::size_t after = 0;
        while (!val.param.valid() && ins[after++].v != val.def.v) {}
        ins.insert(ins.begin() + static_cast<std::ptrdiff_t>(after), st);
    }
    funcletSlots_[v.v] = slot;
    return slot;
}

// A funclet runs on the parent's frame with none of its registers: a handler reads an alloca, made afresh there, and
// what its own blocks compute; any other value of the body it loads from the slot funcletSlot keeps it in.
void Lowering::spillFuncletUses(BlockId hb) {
    std::vector<char> inBlock(F().blockArena.size(), 0), inInst(F().insts.size(), 0);
    for (std::size_t b = 0; b < F().blocks.size(); b++) {
        const Block &blk = F().block(F().blocks[b]);
        if (F().blocks[b].v != hb.v && blk.funclet != hb.v) continue;
        inBlock[F().blocks[b].v] = 1;
        for (std::size_t k = 0; k < blk.insts.size(); k++) inInst[blk.insts[k].v] = 1;
        if (blk.term.valid()) inInst[blk.term.v] = 1;
    }
    for (std::size_t b = 0; b < F().blocks.size(); b++) {
        const BlockId at = F().blocks[b];
        if (!inBlock[at.v]) continue;
        std::vector<InstId> old;
        old.swap(F().blockArena[at.v].insts);
        std::map<std::uint32_t, ValueId> loaded;        // one load a block: the slot is written once, where the value is made
        for (std::size_t k = 0; k <= old.size(); k++) {
            const InstId id = k < old.size() ? old[k] : F().block(at).term;
            if (!id.valid()) continue;
            std::vector<std::uint32_t> uses;
            for (std::uint32_t n = 0; n < F().inst(id).count; n++) uses.push_back(F().inst(id).first + n);
            for (std::size_t s = 0; s < F().inst(id).succ.size(); s++)
                for (std::uint32_t a = 0; a < F().inst(id).succ[s].count; a++) uses.push_back(F().inst(id).succ[s].first + a);
            for (std::size_t u = 0; u < uses.size(); u++) {
                const ValueId used = F().operands[uses[u]];
                const Value v = F().value(used);
                const bool own = v.param.valid() ? inBlock[v.param.v] != 0
                               : !v.def.valid() || v.def.v >= inInst.size() || inInst[v.def.v] != 0 || F().inst(v.def).op == Op::Alloca;
                if (own) continue;
                if (loaded.find(used.v) == loaded.end())
                    loaded[used.v] = result(addInto(at, Op::Load, v.type, std::vector<ValueId>(1, funcletSlot(used))));
                F().operands[uses[u]] = loaded[used.v];
            }
            if (k < old.size()) F().blockArena[at.v].insts.push_back(id);
        }
    }
}

// **A `try` on the Microsoft ABI** (M3-IR 3.6): the body's calls unwind to a dispatch pad - a CatchPad of k -1 whose `cases`
// list the exits, ended by a CatchSwitch over the handlers - and each handler is a pad of its own: a CatchPad naming the
// descriptor, the flags in `bits` (1 by reference, 2 const), the object's alloca, the try's pad in `k`; a CatchRet exits.
void Lowering::microsoftTry(sema::TypedId id) {
    const std::uint32_t n = count(id);
    if (n < 2) outside("a try with no handler");
    std::vector<sema::TypedId> handlers;
    for (std::uint32_t i = 1; i < n; i++) handlers.push_back(child(id, i));
    MsTryState st;
    msTryOpen(handlers, st);
    block(child(id, 0));
    msTryClose(st, false);
}

// The handlers read and the dispatch pad made; what follows, up to msTryClose, is the try's body.
void Lowering::msTryOpen(const std::vector<sema::TypedId> &handlers, MsTryState &st) {
    std::vector<MsTryHandler> &hs = st.hs;
    for (std::size_t i = 0; i < handlers.size(); i++) {
        MsTryHandler h;
        h.node = handlers[i];
        h.byRef = h.isConst = false;
        if (syn(h.node).kind != syntax::Kind::Catch) outside("a try whose part is not a handler");
        const std::uint32_t parts = count(h.node);
        if (parts == 1 && text(h.node) == "...") {
            h.body = child(h.node, 0);
        } else if (parts == 2 && syn(child(h.node, 0)).kind == syntax::Kind::Var) {
            h.var = child(h.node, 0);
            h.body = child(h.node, 1);
            if (tree_.node(h.var).type == nullptr) outside("a caught object not typed");
            const Type &t = *tree_.node(h.var).type;
            h.byRef = t.isReference();
            h.caught = (h.byRef ? t.referent()->unqualified() : t.unqualified())->id();
            const Type &c = T(h.caught);
            // The runtime makes the object in the slot - a scalar's bytes, a class's by its copy constructor, or a pointer to
            // it - and the handler destroys a class caught by value on every way out, as cl's funclet does.
            if (h.byRef ? !referable(c) : !(scalar(c) || (c.isStructOrUnion() && c.isComplete())) || c.isX87(target_) || c.isMemberPointer())
                outside("a catch of '" + t.describe() + "'");
            if (!h.byRef && c.isStructOrUnion() && c.unqualified()->hasDestructor()) {
                h.dtor = destructor_ ? destructor_(c.unqualified()->id()) : std::string();
                if (h.dtor.empty()) broken("a catch of a class whose destructor the parser recorded none for");
            }
            if (!msCatch_ || !msCatch_(h.caught, h.descriptor, h.isConst)) outside("a catch of a type whose descriptor the parser did not finish");
        } else if (parts == 1 && text(h.node).empty() && msUnnamedCaught_ &&
                   msUnnamedCaught_(tree_.node(h.node).syntax, h.descriptor, h.byRef, h.isConst)) {
            // `catch (T)` with no name: no slot for the runtime to fill, only the descriptor the parser named.
            h.body = child(h.node, 0);
        } else {
            outside(parts == 1 ? "a handler whose caught object the syntax tree does not hold" : "a handler of " + std::to_string(parts) + " parts");
        }
        hs.push_back(h);
    }
    // The enclosing pad's block before the try's, so its state precedes tryLow; the try's before the body's, so the
    // states made inside the body are tryLow..tryHigh, and the handlers', made after it, follow (the walker's numbering).
    // Inside a handler the enclosing state is a pad opened in its funclet, else the handler's own (M3-IR 3.6).
    st.enclosing = msEnclosingPad();
    Pad &p = st.pad;
    p.cleanup = false;
    p.own = handlers.size();
    padBlock(p);
    const BlockId body = cur_;
    place(p.block);
    const InstId dispatch = add(Op::CatchPad, TypeId(), std::vector<ValueId>());
    at(dispatch).k = -1;
    place(body);
    st.done = newBlock();
    at(dispatch).cases.push_back(st.done.v);
    pads_.push_back(p);
}

// The handlers, each a funclet; a constructor's or destructor's (`rethrows`) ends rethrowing, [except.handle]/15.
void Lowering::msTryClose(MsTryState &st, bool rethrows) {
    const std::vector<MsTryHandler> &hs = st.hs;
    const Pad p = st.pad;
    const BlockId enclosing = st.enclosing, done = st.done;
    pads_.pop_back();
    br(done);
    // A handler's funclet is emitted apart from the one the try stands in, so its block belongs to no funclet.
    const BlockId wasTry = msTryPad_, wasFunclet = funclet_, wasTryFunclet = msTryFunclet_;
    const std::size_t wasPads = funcletPads_;
    funclet_ = BlockId();
    std::vector<BlockId> handlerBlocks;
    for (std::size_t i = 0; i < hs.size(); i++) {
        handlerBlocks.push_back(newBlock());
        F().blockArena[handlerBlocks.back().v].pad = true;
    }
    funclet_ = wasFunclet;
    place(p.block);
    const InstId cs = add(Op::CatchSwitch, TypeId(), std::vector<ValueId>());
    at(cs).k = enclosing.valid() ? static_cast<long long>(enclosing.v) : 0;
    for (std::size_t i = 0; i < hs.size(); i++) {
        Succ s;
        s.block = handlerBlocks[i];
        at(cs).succ.push_back(s);
    }
    msTryPad_ = p.block;
    msTryFunclet_ = wasFunclet;
    funcletPads_ = pads_.size();
    for (std::size_t i = 0; i < hs.size(); i++) {
        place(handlerBlocks[i]);
        funclet_ = handlerBlocks[i];
        std::vector<ValueId> ops;
        if (hs[i].var.valid()) {
            const Type &t = *tree_.node(hs[i].var).type;
            const TypeId slotType = hs[i].byRef ? tid(*types_.pointerTo(t.referent())) : tid(t);
            const ValueId slot = entryAlloca(slotType, text(hs[i].var));
            locals_[tree_.node(hs[i].var).syntax.v] = std::make_pair(slot, tid(t));
            ops.push_back(slot);
        }
        const InstId cp = add(Op::CatchPad, TypeId(), ops);
        at(cp).syms.push_back(hs[i].descriptor);
        at(cp).bits = (hs[i].byRef ? 1u : 0u) | (hs[i].isConst ? 2u : 0u);
        at(cp).k = static_cast<long long>(p.block.v);
        at(cp).pos = syn(hs[i].node).loc;
        handlerDepth_++;
        handlerLive_.push_back(live_.size());
        msHandlers_.push_back(std::make_pair(msTryPad_, msTryFunclet_));
        const std::size_t caughtMark = live_.size();
        if (!hs[i].dtor.empty()) guard(ops[0], T(hs[i].caught), hs[i].dtor);
        block(hs[i].body);
        if (rethrows && !terminated()) {
            std::vector<ValueId> nulls(2, result(add(Op::Null, tid(*types_.pointerTo(types_.voidType())), std::vector<ValueId>())));
            throwCall("_CxxThrowException", nulls);
        }
        closeScope(caughtMark);
        handlerLive_.pop_back();
        msHandlers_.pop_back();
        handlerDepth_--;
        if (!terminated()) {
            Succ s;
            s.block = done;
            at(add(Op::CatchRet, TypeId(), std::vector<ValueId>())).succ.push_back(s);
        }
        funclet_ = wasFunclet;
        spillFuncletUses(handlerBlocks[i]);
    }
    // The last block the handlers made: the states inside them end there (the selector's catchHigh).
    at(cs).bits = F().blockArena.size() - 1;
    msTryPad_ = wasTry;
    msTryFunclet_ = wasTryFunclet;
    funcletPads_ = wasPads;
    place(done);
    if (rethrows && !terminated()) add(Op::Unreachable, TypeId(), std::vector<ValueId>());     // the body returned
}

// A case label's constant: a literal, an enumerator, a sizeof, a sign or a parenthesis over one.
bool Lowering::foldConstant(sema::TypedId id, long long &out) {
    const syntax::Node &s = syn(id);
    const sema::TypedNode &n = tree_.node(id);
    switch (s.kind) {
    case syntax::Kind::IntLit: case syntax::Kind::CharLit: case syntax::Kind::WordLit: case syntax::Kind::Sizeof:
        if (!n.folded.has) return false;
        out = n.folded.value;
        return true;
    case syntax::Kind::Name: {
        const sema::Resolution &r = tree_.resolution(id);
        if (n.decl.valid() || r.what != sema::Resolution::Enumerator) return false;
        out = r.value;
        return true;
    }
    case syntax::Kind::Paren:
        return count(id) == 1 && foldConstant(child(id, 0), out);
    case syntax::Kind::Unary: {
        if (count(id) != 1 || !foldConstant(child(id, 0), out)) return false;
        const std::string &op = text(id);
        if (op == "-") out = -out;
        else if (op == "~") out = ~out;
        else if (op == "!") out = out == 0 ? 1 : 0;
        else if (op != "+") return false;
        return true;
    }
    case syntax::Kind::Cast:
        // The cast narrows: `(char)258` is 2 ([conv.integral]/3, as the parser's fold reads it).
        if (count(id) != 1 || !n.castType.valid() || !T(n.castType).isInteger() || T(n.castType).isBool()) return false;
        if (!foldConstant(child(id, 0), out)) return false;
        out = normalise(out, T(n.castType), target_);
        return true;
    default:
        return false;
    }
}

}   // namespace ir
