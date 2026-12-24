// The parser: initialisers. Braced initialisers flattened onto an object's
// bytes, the run-time stores a local needs against the static image a global
// gets, and the integer, floating and address folding that chooses between them.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <algorithm>
#include <cctype>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstdio>
#include <cstring>

// Whether `base` is a base class of `cls`, at any depth.
static bool hasBaseClass(const Type *cls, const Type *base) {
    for (const Type::BaseSpec &b : cls->unqualified()->bases())
        if (b.type->unqualified() == base || hasBaseClass(b.type, base)) return true;
    return false;
}

Parser::Init Parser::parseInitialiser() {
    Init in;
    in.pos = peek().pos;
    if (consume("{")) {
        const Nesting deep(this, in.pos, "braced list");
        in.isList = true;
        // **`{}` is not an empty list, it is value-initialisation.** [dcl.init]/11
        // sends it to /8, the paragraph `T()` already follows here; every reader
        // of an `Init` below takes no items as "zero it", so none tests for this.
        if (consume("}")) return in;
        for (;;) {
            // A nested braced list is one syntax node, `{}` over its values, so the tree says where the braces were (M3b.2).
            const std::size_t mark = syntaxTree_.size(), lo = peek().pos;
            const bool nested = peek().is("{");
            if (!expandPackInitialiser(in.items)) {
                in.items.push_back(parseInitialiser());
                if (nested) noteParts(syntax::Kind::Other, "{}", lo, mark, lo);
            }
            if (consume("}")) break;
            expect(",");
            if (consume("}")) break;
        }
        return in;
    }
    in.value = assign();
    return in;
}

// `T x{...}` - direct-list-initialisation, [dcl.init.list]/3: for an aggregate or a scalar
// the same braces `= {...}` reads, and the readers of the Init that follows do the rest.
bool Parser::atBracedInitialiser(const std::string &) {
    return peek().is("{");
}

// From an `=`, `(` or `{` to the end of its initialiser: a depth-0 `,` or `;`, the
// bracket that closes a `(` or `{` form, or the `)` that ends a condition.
bool Parser::initialiserNames(const std::string &name) const {
    const Token &first = peek();
    const bool bracketed = first.is("(") || first.is("{");
    if (!bracketed && !first.is("=")) return false;
    int depth = 0;
    for (std::size_t k = 0; ; k++) {
        const Token &t = peekAt(k);
        if (t.kind == TokenKind::End) return false;
        if (t.is("(") || t.is("[") || t.is("{")) { depth++; continue; }
        if (t.is(")") || t.is("]") || t.is("}")) {
            if (--depth < 0 || (bracketed && depth == 0)) return false;
            continue;
        }
        if (depth == 0 && (t.is(",") || t.is(";"))) return false;
        if (t.kind != TokenKind::Ident || t.text != name) continue;
        const Token &before = peekAt(k - 1);
        if (!before.is(".") && !before.is("->") && !before.is("::")) return true;
    }
}

const StrLit *Parser::stringInitialiser(const Init &in, const Type *type) {
    if (in.isList || !type->isArray()) return nullptr;
    const StrLit *s = dynamic_cast<const StrLit *>(in.value.get());
    if (s == nullptr) return nullptr;

    Kind want = type->pointee()->kind();
    Kind have = s->type()->pointee()->kind();
    bool wantNarrow = (want == Kind::Char || want == Kind::SChar || want == Kind::UChar);
    bool haveNarrow = (have == Kind::Char || have == Kind::SChar || have == Kind::UChar);
    if (wantNarrow != haveNarrow) return nullptr;
    if (!wantNarrow && want != have) return nullptr;
    return s;
}

// The literal's own type counts its '\0' and its code units, which its text does not.
void Parser::requireStringFits(const Type *array, const StrLit *s, std::size_t pos) {
    const long long need = s->type()->length();
    if (need <= array->length()) return;
    src_.fail(pos, "the array holds " + std::to_string(array->length()) +
                   " characters and the string needs " + std::to_string(need) +
                   " with its terminating '\\0' - C may drop the '\\0', C++ may not "
                   "([dcl.init.string]/2). Make the array one longer, or leave its "
                   "length out");
}

void Parser::skipInit(const Type *type, InitCursor &c) {
    if (c.done()) return;
    Init &item = c.cur();

    if (item.isList)                        { c.at++; return; }
    if (stringInitialiser(item, type))      { c.at++; return; }

    if (type->isArray()) {
        const Type *elem = type->pointee();
        for (long long i = 0; i < type->length() && !c.done(); i++) skipInit(elem, c);
        return;
    }
    if (type->isStructOrUnion()) {
        const std::vector<Member> &members = type->members();
        std::size_t count = type->kind() == Kind::Union
                          ? (members.empty() ? std::size_t(0) : std::size_t(1))
                          : members.size();
        for (std::size_t i = 0; i < count && !c.done(); i++) {
            if (members[i].name.empty()) continue;
            // An anonymous union's members are one slot, taking one initialiser as the union would.
            if (members[i].continuesUnion(i > 0 ? &members[i - 1] : nullptr)) continue;
            skipInit(members[i].anonUnion != nullptr ? members[i].anonUnion : members[i].type, c);
        }
        return;
    }
    c.at++;
}

long long Parser::inferredLength(const Init &in, const Type *element, std::size_t pos) {
    if (const StrLit *s = stringInitialiser(in, types_.arrayOf(element, 1)))
        return static_cast<long long>(s->text().size()) + 1;
    if (!in.isList)
        src_.fail(pos, "an array with no length needs a braced initialiser to "
                       "count, or a string to measure");
    // `{}` counts nothing, and an array of no elements is not C++ - clang says
    // the same, calling it an extension it will not take under -pedantic-errors.
    if (in.items.empty())
        src_.fail(pos, "'{}' gives an array with no length nothing to count "
                       "from, and an array of no elements is not C++ - write a "
                       "length, or a value to take one from");

    if (element->isArray() || element->isStructOrUnion()) {
        InitCursor c{ const_cast<std::vector<Init> *>(&in.items), 0 };
        long long rows = 0;
        while (!c.done()) {
            std::size_t before = c.at;
            skipInit(element, c);
            if (c.at == before) break;
            rows++;
        }
        return rows;
    }
    return static_cast<long long>(in.items.size());
}

ExprPtr Parser::targetFor(const std::string &name,
                          const std::vector<InitStep> &path) {
    return pathAccess(memberRoot_ != nullptr && name.empty()
                          ? thisMember(memberRoot_->thisSlot, memberRoot_->cls, *memberRoot_->member)
                          : objectRef(name), path);
}

// [dcl.init.aggr]/1: no constructor the program wrote, no private or protected member, no base, no
// virtual function. A member initialiser is allowed, as C++14 allows it, unless -aggregates=c++11 holds to C++11's
// rule. The implicit constructors do not count.
bool Parser::isAggregateClass(const Type *t) const {
    t = t->unqualified();
    if (!t->isStructOrUnion() || t->tag().empty() || !t->bases().empty() || t->polymorphic() ||
        (!cxx14Aggregates_ && hasMemberInitialiser(t->tag())))
        return false;
    for (const Member &m : t->members())
        if (m.declaredIn == nullptr && m.access != Access::Public) return false;
    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(constructorKey(t->tag())))
        for (std::size_t i : *set)
            if (!lookup_.functions_[i].implicit) return false;
    return true;
}

// `= {` or `{` ahead: the list an aggregate is initialised from.
bool Parser::bracedInitialiserAhead() const {
    return peek().is("{") || (peek().is("=") && peekAt(1).is("{"));
}

// A class built by calling one of its constructors, rather than member by member from a list.
bool Parser::constructedClass(const Type *t) const {
    t = t->unqualified();
    return t->isStructOrUnion() && !t->tag().empty() && hasConstructors(t->tag()) && !isAggregateClass(t);
}

// Whether building `t` runs a constructor anywhere inside it.
bool Parser::needsConstruction(const Type *t) const {
    t = t->unqualified();
    while (t->isArray()) t = t->pointee()->unqualified();
    if (!t->isStructOrUnion()) return false;
    if (constructedClass(t)) return true;
    for (const Member &m : t->members())
        if (m.declaredIn == nullptr && needsConstruction(m.type)) return true;
    return false;
}

// **An aggregate's member whose class has a constructor is built where the list reaches it**,
// [dcl.init.aggr]/2: copy-initialised from its value, or value-initialised where the list ends.
void Parser::initConstruct(const std::string &name, std::vector<InitStep> &path, const Type *type,
                           std::vector<ExprPtr> args, bool valueInit, std::size_t pos,
                           std::vector<Effect> &out) {
    const Type *cls = type->unqualified();
    if (args.size() == 1 && args[0]->type() != nullptr && args[0]->type()->unqualified() == cls &&
        !cls->nonTrivialCopy()) {
        noteAggregateMember(cls, nullptr, 1, false);
        initStore(name, path, std::move(args[0]), pos, out);
        return;
    }
    checkNotAbstract(cls, pos, "'" + name + "'");
    const Signature &ctor = overload_.resolveOverload(constructorKey(cls->tag()), args, pos);
    const std::size_t written = args.size();
    applyDefaults(ctor, args, pos);
    if (ctor.isExplicit && !valueInit)
        src_.fail(pos, "'" + cls->describe() + "' has a constructor taking these arguments and it is "
                       "'explicit', so copy-initialising a member of '" + name + "' will not choose it");
    if (ctor.access != Access::Public && !insideAccessOf(cls, ctor.access) && !isFriendOf(cls))
        src_.fail(pos, "'" + cls->describe() + "' has no public constructor taking these arguments - "
                       "the one that matches is " + (ctor.access == Access::Private ? "private" : "protected"));
    const Type *thisType = types_.pointerTo(cls);
    ExprPtr addr(new Unary('&', targetFor(name, path)));
    addr->setType(thisType);
    std::vector<ExprPtr> all;
    all.push_back(std::move(addr));
    for (ExprPtr &a : args) all.push_back(std::move(a));
    std::vector<const Type *> full(1, thisType);
    for (const Type *p : ctor.params) full.push_back(p);
    noteAggregateMember(cls, &ctor, written, valueInit && ctor.implicit);
    ExprPtr call = completeCall(cls->tag(), ctor.symbol, nullptr, types_.get(Kind::Void), full, false, pos,
                                std::move(all));
    if (valueInit && ctor.implicit)
        if (ExprPtr chain = zeroChain(*targetFor(name, path), cls)) {
            call = typedAs(make_owned<Comma>(std::move(chain), std::move(call)), types_.get(Kind::Void));
        }
    out.push_back(Effect{ std::move(call), 0 });
}

// emitInit, and - for an aggregate whose members' classes have constructors - what built each, as noteAggregateMember records it.
Parser::ListBuilt Parser::emitRecordedInit(const std::string &name, std::vector<InitStep> &path, const Type *type, Init &in,
                                           std::vector<Effect> &out) {
    const Type *leaf = type;
    while (leaf->isArray()) leaf = leaf->pointee();
    const ListBuilt outerRecord = aggregateRecord_;
    const bool outerRecording = aggregateRecording_;
    aggregateRecord_ = ListBuilt();
    aggregateRecording_ = leaf->isStructOrUnion() && !constructedClass(leaf) && (needsConstruction(leaf) || holdsMemberDefault(leaf));
    emitInit(name, path, type, in, out);
    ListBuilt made;
    if (aggregateRecording_ && (!aggregateRecord_.elems.empty() || !aggregateRecord_.defaults.empty() || holdsMemberDefault(leaf))) {
        made = aggregateRecord_;
        made.members = true;
    }
    aggregateRecord_ = outerRecord;
    aggregateRecording_ = outerRecording;
    return made;
}

// One record per braces: a body replayed with other bindings that built them otherwise leaves none, so the lowering refuses.
void Parser::noteListBuilt(std::uint32_t key, const ListBuilt &record) {
    const std::map<std::uint32_t, ListBuilt>::iterator had = listsAt_.find(key);
    bool same = had != listsAt_.end() && had->second.elems.size() == record.elems.size() && had->second.members == record.members &&
                had->second.defaults.size() == record.defaults.size();
    for (std::size_t i = 0; same && i < record.elems.size(); i++) {
        const ListElement &x = had->second.elems[i], &y = record.elems[i];
        same = x.symbol == y.symbol && x.signature == y.signature && x.bytes == y.bytes && x.braced == y.braced &&
               x.list == y.list && x.defaulted == y.defaulted;
    }
    if (had == listsAt_.end()) listsAt_[key] = record;
    else if (!same) had->second = ListBuilt();
}

// While an aggregate local's list is read, each member initConstruct builds, for the SSA lowering (M3b.2): its bytes from a
// value of its class (`ctor` null), or the constructor with `written` arguments, defaults added after them.
void Parser::noteAggregateMember(const Type *cls, const Signature *ctor, std::size_t written, bool zeroed) {
    if (!aggregateRecording_) return;
    ListElement e;
    e.count = static_cast<std::uint32_t>(written);
    e.bytes = ctor == nullptr;
    std::vector<const Type *> full(1, types_.pointerTo(cls));
    if (ctor != nullptr) {
        e.symbol = ctor->symbol;
        full.insert(full.end(), ctor->params.begin(), ctor->params.end());
        e.defaulted = ctor->params.size() != written;
    }
    e.signature = types_.functionType(types_.get(Kind::Void), full, false);
    e.zeroed = zeroed;
    aggregateRecord_.elems.push_back(e);
}

void Parser::initStore(const std::string &name, std::vector<InitStep> &path,
                       ExprPtr value, std::size_t pos,
                       std::vector<Effect> &out) {
    ExprPtr target = targetFor(name, path);
    const Type *to = target->type();
    checkAssignable(*value, to, pos, "'" + name + "'");
    ExprPtr a(new Assign(std::move(target), convert(std::move(value), to)));
    a->setType(to);
    out.push_back(Effect{ std::move(a), 0 });
}

void Parser::initZero(const std::string &name, std::vector<InitStep> &path,
                      const Type *type, std::size_t pos,
                      std::vector<Effect> &out) {
    if (zeroRun(name, path, type, 1, out)) return;
    if (type->isArray()) {
        const Type *elem = type->pointee();
        for (long long i = 0; i < type->length(); i++) {
            path.push_back(InitStep{ nullptr, i });
            initZero(name, path, elem, pos, out);
            path.pop_back();
        }
        return;
    }
    if (constructedClass(type)) {
        initConstruct(name, path, type, std::vector<ExprPtr>(), true, pos, out);
        return;
    }
    if (type->isStructOrUnion() && holdsMemberDefault(type)) {
        std::vector<Init> none;
        InitCursor c{ &none, 0 };
        emitAggregate(name, path, type, c, pos, out);
        return;
    }
    if (type->isStructOrUnion()) {
        const std::vector<Member> &members = type->members();
        std::size_t count = type->kind() == Kind::Union
                          ? (members.empty() ? std::size_t(0) : std::size_t(1))
                          : members.size();
        for (std::size_t i = 0; i < count; i++) {
            if (members[i].name.empty()) continue;
            path.push_back(InitStep{ &members[i], 0 });
            initZero(name, path, members[i].type, pos, out);
            path.pop_back();
        }
        return;
    }
    ExprPtr z;
    if (type->isFloating()) { z.reset(new Num(0.0L)); z->setType(types_.doubleType()); }
    else                    { z.reset(new Num(0LL));  z->setType(types_.intType()); }
    // Zero is a value of every enumeration; this store is not the program converting an int.
    if (type->unqualified()->isEnumeration()) z->setType(type->unqualified());
    initStore(name, path, std::move(z), pos, out);
}

// [dcl.init.aggr]/8 for n objects of `type` from the path's on, in a local's list: past 64 bytes with nothing to
// construct, one memset of their bytes, as a member's `= {}` (ParserClass.cpp) and `new T[n]()` are; else false.
bool Parser::zeroRun(const std::string &name, std::vector<InitStep> &path, const Type *type, long long n, std::vector<Effect> &out) {
    const long long bytes = n * type->size(target_);
    if (!blockZero_ || bytes <= 64 || needsConstruction(type) || holdsMemberDefault(type) || type->isReference()) return false;
    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
    ExprPtr addr = make_owned<Unary>('&', targetFor(name, path));
    addr->setType(types_.pointerTo(type));
    ExprPtr asVoid = make_owned<Cast>(voidPtr, std::move(addr));
    asVoid->setType(voidPtr);
    std::vector<ExprPtr> args;
    args.push_back(std::move(asVoid));
    ExprPtr zero = make_owned<Num>(0LL);
    zero->setType(types_.intType());
    args.push_back(std::move(zero));
    ExprPtr size = make_owned<Num>(bytes);
    size->setType(types_.get(target_.sizeType()));
    args.push_back(std::move(size));
    std::vector<int> argSlots(args.size(), 0);
    std::unique_ptr<Call> fill = make_owned<Call>("memset", nullptr, std::move(args), false, 0, -1, std::move(argSlots));
    fill->setSymbol("memset");
    ExprPtr filled(std::move(fill));
    filled->setType(voidPtr);
    out.push_back(Effect{ std::move(filled), 0 });
    return true;
}

void Parser::emitString(const std::string &name, std::vector<InitStep> &path,
                        const Type *type, const StrLit *s, std::size_t pos,
                        std::vector<Effect> &out) {
    long long len = type->length();
    const std::string &text = s->text();
    requireStringFits(type, s, pos);
    if (!patternUses_) copiedStrings_.insert(s->label());   // a pattern's label is a count of its own
    for (long long i = 0; i < len; i++) {
        path.push_back(InitStep{ nullptr, i });
        long long ch = i < static_cast<long long>(text.size())
                ? static_cast<long long>(static_cast<unsigned char>(
                      text[static_cast<std::size_t>(i)]))
                : 0L;
        ExprPtr c(new Num(ch));
        c->setType(types_.intType());
        initStore(name, path, std::move(c), pos, out);
        path.pop_back();
    }
}

void Parser::emitFill(const std::string &name, std::vector<InitStep> &path,
                      const Type *type, InitCursor &c,
                      std::vector<Effect> &out) {
    if (c.done()) return;
    Init &item = c.cur();

    // [dcl.init.aggr]/11: an object of the member's own class initialises it whole - no braces are elided into it.
    const bool whole = type->isStructOrUnion() && item.value != nullptr && item.value->type()->unqualified() == type->unqualified();
    // A member of a class with a constructor takes one value, or a list of its arguments; one initialised whole is
    // copied by its implicit copy or move constructor where that is more than its bytes.
    if (constructedClass(type) || (whole && type->unqualified()->nonTrivialCopy() && hasConstructors(type->unqualified()->tag()))) {
        c.at++;
        std::vector<ExprPtr> args;
        if (!item.isList) args.push_back(decay(std::move(item.value)));
        for (Init &a : item.items) {
            if (a.isList) src_.fail(a.pos, "a braced list inside the arguments of '" + type->describe() +
                                           "''s constructor is not supported yet - write the value");
            args.push_back(decay(std::move(a.value)));
        }
        initConstruct(name, path, type, std::move(args), item.isList && item.items.empty(), item.pos, out);
        return;
    }
    if (item.isList) {
        c.at++;
        emitInit(name, path, type, item, out);
        return;
    }
    if (const StrLit *s = stringInitialiser(item, type)) {
        c.at++;
        emitString(name, path, type, s, item.pos, out);
        return;
    }
    // A pointer to a member function is laid out as a struct here, and it is still one value:
    // `{&B::vf, &B::nf}` fills two of them, not the first one's fields (1.27, 2026-10-21, review
    // of 1.25, item 3 - the array's first element was asked to take `&B::vf` as a `void *`).
    if (!whole && (type->isArray() || (type->isStructOrUnion() && !type->isMemberFunctionPointer()))) {
        emitAggregate(name, path, type, c, item.pos, out);
        return;
    }

    c.at++;
    // A reference member is bound, not assigned ([dcl.init.aggr]/2): the slot holds the address.
    if (type->isReference()) {
        ExprPtr field = targetFor(name, path);
        const Type *held = types_.pointerTo(type->referent());
        field->setType(held);
        out.push_back(Effect{ typedAs(make_owned<Assign>(std::move(field), bindReference(type, std::move(item.value), item.pos, "'" + name + "'")), held), 0 });
        return;
    }
    checkNarrowing(type, *item.value, item.pos, "'" + name + "'");
    initStore(name, path, decay(std::move(item.value)), item.pos, out);
}

void Parser::emitAggregate(const std::string &name, std::vector<InitStep> &path,
                           const Type *type, InitCursor &c, std::size_t pos,
                           std::vector<Effect> &out) {
    if (type->isArray()) {
        const Type *elem = type->pointee();
        for (long long i = 0; i < type->length(); i++) {
            path.push_back(InitStep{ nullptr, i });
            const bool run = c.done() && zeroRun(name, path, elem, type->length() - i, out);
            if (c.done() && !run) initZero(name, path, elem, pos, out);
            else if (!run)        emitFill(name, path, elem, c, out);
            path.pop_back();
            if (run) return;
        }
        return;
    }
    const std::vector<Member> &members = type->members();
    std::size_t count = type->kind() == Kind::Union
                      ? (members.empty() ? std::size_t(0) : std::size_t(1))
                      : members.size();
    std::vector<Init> kept;
    for (std::size_t i = 0; i < count; i++) {
        if (members[i].name.empty()) continue;
        // An anonymous union's members are one slot: the step is the union itself, at its offset, and
        // one initialiser reaches its first member as it would a named union's - [dcl.init.aggr].
        if (members[i].continuesUnion(i > 0 ? &members[i - 1] : nullptr)) continue;
        const Member slot{ std::string(), members[i].anonUnion, members[i].offset };
        const bool grouped = members[i].anonUnion != nullptr;
        path.push_back(InitStep{ grouped ? &slot : &members[i], 0 });
        const Type *t = grouped ? members[i].anonUnion : members[i].type;
        if (!c.done()) emitFill(name, path, t, c, out);
        else if (grouped || !memberDefault(type, members[i], kept)) initZero(name, path, t, pos, out);
        else {
            InitCursor d{ &kept, 0 };
            emitFill(name, path, t, d, out);
        }
        path.pop_back();
    }
}

void Parser::emitInit(const std::string &name, std::vector<InitStep> &path,
                      const Type *type, Init &in, std::vector<Effect> &out) {
    // Value-initialisation, which for everything that reaches here is zeroing:
    // a class with a constructor to run never does, the declaration parser
    // takes that shape before an `Init` is built for it.
    if (in.isList && in.items.empty()) {
        initZero(name, path, type, in.pos, out);
        return;
    }
    if (const StrLit *s = stringInitialiser(in, type)) {
        emitString(name, path, type, s, in.pos, out);
        return;
    }
    // [dcl.init.string]/1: the literal may be enclosed in braces.
    if (in.isList && in.items.size() == 1 && type->isArray())
        if (const StrLit *s = stringInitialiser(in.items[0], type)) {
            emitString(name, path, type, s, in.items[0].pos, out);
            return;
        }

    if (type->isArray()) {
        if (!in.isList)
            src_.fail(in.pos, "'" + name + "' is an array and needs a braced "
                              "initialiser");
    } else if (type->isStructOrUnion()) {

        if (!in.isList) {
            initStore(name, path, decay(std::move(in.value)), in.pos, out);
            return;
        }
    } else {
        if (!in.isList) {
            initStore(name, path, decay(std::move(in.value)), in.pos, out);
            return;
        }
        if (in.items.size() != 1)
            src_.fail(in.pos, "'" + name + "' is not an aggregate and takes one "
                              "value");
        if (!in.items[0].isList)
            checkNarrowing(type, *in.items[0].value, in.items[0].pos,
                           "'" + name + "'");
        emitInit(name, path, type, in.items[0], out);
        return;
    }

    InitCursor c{ &in.items, 0 };
    emitAggregate(name, path, type, c, in.pos, out);
    if (!c.done())
        src_.fail(c.cur().pos, "'" + name + "' is full, and there are " +
                               std::to_string(in.items.size() - c.at) +
                               " more initialiser(s) after this one");
}

// Whether every value of `from` is a value of `to` - the question
// [dcl.init.list]/7 asks about an integer source that is not a constant.
static bool holdsEvery(const Type *from, const Type *to, const Target &target) {
    if (from->isBool()) return true;
    if (to->isBool()) return false;
    const bool fromUnsigned = !from->isSigned(target);
    const bool toUnsigned = !to->isSigned(target);
    const int fs = from->size(target), ts = to->size(target);
    if (fromUnsigned == toUnsigned) return ts >= fs;
    if (toUnsigned) return false;
    return ts > fs;
}

// Whether an integer survives a trip through the floating type F - the question
// the same paragraph asks of a constant going to `float` or `double`. The bounds
// guard the way back: at or beyond 2^63 there is no integer to come back to.
template <typename F>
static bool roundTrips(long long v, bool isUnsigned) {
    if (isUnsigned) {
        const unsigned long long u = static_cast<unsigned long long>(v);
        const F f = static_cast<F>(u);
        if (f >= static_cast<F>(18446744073709551616.0L)) return false;
        return static_cast<unsigned long long>(f) == u;
    }
    const F f = static_cast<F>(v);
    if (f >= static_cast<F>(9223372036854775808.0L) ||
        f < -static_cast<F>(9223372036854775808.0L)) return false;
    return static_cast<long long>(f) == v;
}

static int floatingRank(const Type *t) {
    if (t->kind() == Kind::Float) return 0;
    if (t->kind() == Kind::Double) return 1;
    return 2;
}

bool Parser::mayNarrow(const Type *from, const Type *to) const {
    if (from->isFloating() || to->isFloating()) return !from->isFloating() || !to->isFloating() || floatingRank(to) < floatingRank(from);
    return !holdsEvery(from, to, target_);
}

// **[dcl.init.list]/7: a braced initialiser does not narrow.** `char c = {300}`
// gave 44 here without a word. The four conversions, and each "unless a constant
// whose value survives", were measured against clang over forty shapes.
void Parser::checkNarrowing(const Type *to, const Expr &value, std::size_t pos,
                            const std::string &what) {
    const Type *from = value.type();
    if (to == nullptr || from == nullptr) return;
    if (patternBody_ && !currentFunction_.empty() && value.syntax().valid() &&
        (dependentType(to) || dependentType(from) || valueWaits(value.syntax()))) narrowWaits_[value.syntax().v] = to;
    if (!to->isArithmetic() || !from->isArithmetic()) return;

    const std::string target = "'" + to->describe() + "'" +
                               (what.empty() ? std::string() : " for " + what);
    const std::string fromName = "'" + from->describe() + "'";
    const std::string cannotHoldEvery =
        "a value of type " + fromName + " cannot be narrowed to " + target +
        " in a braced initialiser - '" + to->describe() + "' cannot hold "
        "every " + fromName + ", and braces refuse the conversion unless the "
        "value is a constant that fits. Convert it with a cast, or take the "
        "braces off";

    if (from->isFloating() && to->isInteger())
        src_.fail(pos, "a value of type " + fromName + " cannot be narrowed "
                       "to " + target + " in a braced initialiser - a floating "
                       "value never converts to an integer inside braces, even "
                       "a constant. Convert it with a cast, or take the braces "
                       "off");

    if (from->isInteger()) {
        const bool fromUnsigned = !from->isBool() && !from->isSigned(target_);
        long long v = 0;
        if (!constant_.fold(value, &v, pos)) {
            if (narrowWaits_.count(value.syntax().v) != 0 && valueWaits(value.syntax())) return;     // the binding's constant to fit
            if (to->isFloating())
                src_.fail(pos, "a value of type " + fromName + " cannot be "
                               "narrowed to " + target + " in a braced "
                               "initialiser - an integer converts to a "
                               "floating type inside braces only as a constant "
                               "that survives the trip. Convert it with a cast, "
                               "or take the braces off");
            if (!holdsEvery(from, to, target_)) src_.fail(pos, cannotHoldEvery);
            return;
        }
        if (!currentFunction_.empty() && foldedInRead(value.syntax()) && !holdsEvery(from, to, target_)) standInLost_ = true;     // cx-m87s
        const std::string shown = fromUnsigned
            ? std::to_string(static_cast<unsigned long long>(v))
            : std::to_string(v);
        bool fits;
        if (to->isFloating()) {
            if (to->kind() == Kind::LongDouble && to->isX87(target_)) fits = true;
            else if (to->kind() == Kind::Float) fits = roundTrips<float>(v, fromUnsigned);
            else fits = roundTrips<double>(v, fromUnsigned);
            if (!fits)
                src_.fail(pos, shown + " cannot be narrowed to " + target +
                               " - converting it to '" + to->describe() + "' "
                               "and back does not give " + shown + " again, "
                               "and a braced initialiser refuses a conversion "
                               "that changes the value");
            return;
        }
        if (to->isBool()) fits = (v == 0 || v == 1);
        else if (to->size(target_) >= 8)
            // Between two 64-bit types only the sign bit can be lost.
            fits = v >= 0 || fromUnsigned == !to->isSigned(target_);
        else fits = !(fromUnsigned && v < 0) && constant_.narrowTo(v, to) == v;
        if (!fits)
            src_.fail(pos, shown + " cannot be narrowed to " + target + " - it "
                           "is not a value '" + to->describe() + "' can hold, "
                           "and a braced initialiser refuses a conversion that "
                           "changes the value. Write one that fits, or convert "
                           "it with a cast");
        return;
    }

    // Floating to floating: only a step down in rank can narrow, and a constant
    // still within range after the step has not. `long double` to `double` is
    // the step even where the target gives the two one representation.
    if (floatingRank(to) >= floatingRank(from)) return;
    long double d = 0;
    // **The two flags are read and dropped, and that is the merge's answer.**
    // foldDouble's flags ask what the build host can represent; this rule asks
    // what the target type can hold. Different questions - see the handover.
    bool past53 = false, x87Rounded = false;
    if (!constant_.foldDouble(value, target_, &d, &past53, &x87Rounded))
        src_.fail(pos, cannotHoldEvery);
    const long double limit = to->kind() == Kind::Float
                            ? static_cast<long double>(FLT_MAX)
                            : static_cast<long double>(DBL_MAX);
    if (std::isfinite(d) && std::fabs(d) > limit)
        src_.fail(pos, "this constant cannot be narrowed to " + target +
                       " - it is outside the range '" + to->describe() +
                       "' can hold, and a braced initialiser refuses a "
                       "conversion that changes the value");
}

void Parser::flattenFill(const Type *type, InitCursor &c, int base,
                         std::vector<GlobalPiece> &out) {
    if (c.done()) return;
    Init &item = c.cur();

    if (item.isList) {
        c.at++;
        flattenInit(type, item, base, out);
        return;
    }
    if (const StrLit *s = stringInitialiser(item, type)) {
        c.at++;
        const std::string &text = s->text();
        requireStringFits(type, s, item.pos);

        int w = type->pointee()->size(target_);
        for (std::size_t i = 0; i < text.size(); i++)
            out.push_back(GlobalPiece{ base + static_cast<int>(i) * w, w,
                                       static_cast<long long>(
                                           static_cast<unsigned char>(text[i])), std::string() });
        return;
    }
    if (type->isArray() || type->isStructOrUnion()) {
        flattenAggregate(type, c, base, out);
        return;
    }

    checkNarrowing(type, *item.value, item.pos, std::string());
    flattenScalar(type, item, base, out);
    c.at++;
}

void Parser::flattenAggregate(const Type *type, InitCursor &c, int base,
                              std::vector<GlobalPiece> &out) {
    if (type->isArray()) {
        const Type *elem = type->pointee();
        int step = elem->size(target_);
        const bool defaults = holdsMemberDefault(elem);
        for (long long i = 0; i < type->length() && (defaults || !c.done()); i++) {
            if (c.done()) flattenAggregate(elem, c, base + static_cast<int>(i) * step, out);
            else          flattenFill(elem, c, base + static_cast<int>(i) * step, out);
        }
        return;
    }
    const std::vector<Member> &members = type->members();
    std::size_t count = type->kind() == Kind::Union
                      ? (members.empty() ? std::size_t(0) : std::size_t(1))
                      : members.size();
    std::vector<Init> kept;
    for (std::size_t i = 0; i < count; i++) {
        const Member &m = members[i];
        if (m.name.empty()) continue;
        if (m.continuesUnion(i > 0 ? &members[i - 1] : nullptr)) continue;
        if (c.done()) {
            if (m.anonUnion != nullptr) continue;
            if (memberDefault(type, m, kept)) {
                InitCursor d{ &kept, 0 };
                flattenFill(m.type, d, base + m.offset, out);
            } else if (holdsMemberDefault(m.type)) {
                flattenAggregate(m.type, c, base + m.offset, out);
            }
            continue;
        }
        if (m.anonUnion != nullptr) { flattenFill(m.anonUnion, c, base + m.offset, out); continue; }
        if (m.isBitField())
            src_.fail(c.cur().pos,
                      "a bit-field cannot be initialised at file scope yet - "
                      "assign to it in a function");
        flattenFill(m.type, c, base + m.offset, out);
    }
}

void Parser::flattenInit(const Type *type, Init &in, int base,
                         std::vector<GlobalPiece> &out) {
    // The same value-initialisation `emitInit` spells with `initZero`, said the
    // way a global says it: no pieces at all, which `segmentFor` reads as .bss. Members' own initialisers are laid.
    if (in.isList && in.items.empty()) {
        if (holdsMemberDefault(type)) {
            InitCursor c{ &in.items, 0 };
            flattenAggregate(type, c, base, out);
        }
        return;
    }
    if (in.isList && in.items.size() == 1 && type->isArray() && stringInitialiser(in.items[0], type)) {
        flattenInit(type, in.items[0], base, out);     // [dcl.init.string]/1: the literal in braces
        return;
    }
    if (const StrLit *s = stringInitialiser(in, type)) {
        const std::string &text = s->text();
        requireStringFits(type, s, in.pos);
        int w = type->pointee()->size(target_);
        for (std::size_t i = 0; i < text.size(); i++)
            out.push_back(GlobalPiece{ base + static_cast<int>(i) * w, w,
                                       static_cast<long long>(
                                           static_cast<unsigned char>(text[i])), std::string() });
        return;
    }

    if (type->isArray() || type->isStructOrUnion()) {
        if (!in.isList)
            src_.fail(in.pos, type->isArray()
                              ? "an array at file scope needs a braced initialiser"
                              : "a struct or union at file scope needs a braced "
                                "initialiser");
        InitCursor c{ &in.items, 0 };
        flattenAggregate(type, c, base, out);
        if (!c.done())
            src_.fail(c.cur().pos, "this is full, and there are " +
                                   std::to_string(in.items.size() - c.at) +
                                   " more initialiser(s) after it");
        return;
    }

    if (in.isList) {
        if (in.items.size() != 1)
            src_.fail(in.pos, "this is not an aggregate and takes one value");
        if (!in.items[0].isList)
            checkNarrowing(type, *in.items[0].value, in.items[0].pos,
                           std::string());
        flattenInit(type, in.items[0], base, out);
        return;
    }
    flattenScalar(type, in, base, out);
}

void Parser::flattenScalar(const Type *type, Init &in, int base,
                           std::vector<GlobalPiece> &out) {
    ExprPtr value = decay(std::move(in.value));
    refuseConvertedConstant(value->type(), type, in.pos);

    if (type->isFloating()) {
        long double d;
        bool past53 = false, x87Rounded = false;
        if (!constant_.foldDouble(*value, target_, &d, &past53, &x87Rounded))
            src_.fail(in.pos, "expected a constant initialiser, and this is not "
                              "a constant");
        // **The same refusal the literal gets, for the same reason.** The gate
        // sat on the literal alone and one folded `+` walked past it, so the
        // emitted constant differed by which machine had built the compiler.
        if (x87Rounded || (past53 && type->isX87(target_)))
            src_.fail(in.pos, "this 'long double' constant expression needs "
                              "more precision than a double holds, and a "
                              "double is what this compiler folds constants "
                              "in - the target would keep more of it than "
                              "the build machine can promise. It is refused "
                              "rather than approximated; compute it at run "
                              "time, or write the value as a 'double'");
        floatingPieces(type, d, base, out);
        return;
    }

    if (type->isPointer()) {
        std::string sym;
        long long off = 0;
        if (foldAddress(*value, &sym, &off)) {
            // **A derived object's address as a base pointer moves to the base
            // subobject** - `V3 *p = &v4;` with V3 the second base is v4 + 8 -
            // and a virtual base is not at a constant offset at all.
            const Expr *inner = value.get();
            while (const Cast *c = dynamic_cast<const Cast *>(inner)) inner = &c->value();
            if (inner->type()->isPointer() && inner->type()->pointee()->isStructOrUnion() &&
                type->pointee()->isStructOrUnion()) {
                const Type *from = inner->type()->pointee()->unqualified();
                const Type *to = type->pointee()->unqualified();
                const int adjust = publicBaseOffset(from, to);
                if (adjust > 0) off += adjust;
                if (adjust < 0 && from != to && from->hasVirtualBase())
                    src_.fail(in.pos, "expected a constant initialiser: the address of a "
                                      "virtual base is read from the object at run time");
            }
            out.push_back(GlobalPiece{ base, type->size(target_), off, sym });
            return;
        }
    }

    long long v;
    if (!constant_.fold(*value, &v, in.pos))
        src_.fail(in.pos, "expected a constant initialiser, and this is not an "
                          "integer constant expression");
    if (type->isInteger()) v = constant_.narrowTo(v, type);
    out.push_back(GlobalPiece{ base, type->size(target_), v, std::string() });
}

// A floating value's bytes: the x87 significand and exponent, or a float's or a double's bits.
void Parser::floatingPieces(const Type *type, long double d, int base, std::vector<GlobalPiece> &out) {
    long long bits = 0;
    if (type->isX87(target_)) {
        unsigned long long sig = 0;
        unsigned int hi = 0;
        x87Parts(d, &sig, &hi);
        out.push_back(GlobalPiece{ base, 8, static_cast<long long>(sig), std::string() });
        out.push_back(GlobalPiece{ base + 8, 2, static_cast<long long>(hi), std::string() });
        return;
    }
    if (type->kind() == Kind::Float) {
        float f = static_cast<float>(d);
        unsigned int u;
        std::memcpy(&u, &f, sizeof u);
        bits = static_cast<long long>(u);
    } else {
        double dd = static_cast<double>(d);
        unsigned long long u;
        std::memcpy(&u, &dd, sizeof u);
        bits = static_cast<long long>(u);
    }
    out.push_back(GlobalPiece{ base, type->size(target_), bits, std::string() });
}

void Parser::typedefFunctionSuffix(Declared &td) {
    if (!peek().is("(")) return;
    std::vector<const Type *> params;
    bool variadic = false;
    parameterTypes(params, variadic);
    td.type = types_.functionType(td.type, std::move(params), variadic);
}

bool Parser::foldAddress(const Expr &e, std::string *sym, long long *off) const {
    if (const Cast *c = dynamic_cast<const Cast *>(&e))
        return e.type()->isPointer() && foldAddress(c->value(), sym, off);

    if (const StrLit *s = dynamic_cast<const StrLit *>(&e)) {
        *sym = s->label();
        *off = 0;
        return true;
    }

    if (e.type()->isArray() || e.type()->isFunction())
        return addressOfObject(e, sym, off);

    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        if (u->op() == '&') return addressOfObject(u->operand(), sym, off);

        if (u->op() == '*') return foldAddress(u->operand(), sym, off);
        return false;
    }

    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        if (b->op() != BinOp::Add && b->op() != BinOp::Sub) return false;
        long long n = 0;

        if (foldAddress(b->lhs(), sym, off) && constant_.fold(b->rhs(), &n, 0)) {
            *off += (b->op() == BinOp::Add) ? n : -n;
            return true;
        }

        if (b->op() == BinOp::Add && constant_.fold(b->lhs(), &n, 0) &&
            foldAddress(b->rhs(), sym, off)) {
            *off += n;
            return true;
        }
        return false;
    }
    // A constexpr pointer read back: `constexpr const char *b = a;` where a is one.
    if (const Var *v = dynamic_cast<const Var *>(&e))
        if (!v->isLocal()) {
            std::map<std::string, std::pair<std::string, long long> >::const_iterator
                it = constAddresses_.find(v->name());
            if (it != constAddresses_.end()) { *sym = it->second.first; *off = it->second.second; return true; }
        }
    return false;
}

// [expr.const]/4: an address constant expression - null, a string literal, or an object of static
// storage with an offset - is what a `constexpr` pointer may be initialised with (M1 L6).
bool Parser::addressConstant(const Type *t, const Init &in) {
    if (!t->isPointer() || in.isList || in.value == nullptr) return false;
    std::string sym;
    long long off = 0;
    return isNullConstant(*in.value) || foldAddress(*in.value, &sym, &off);
}

bool Parser::addressOfObject(const Expr &e, std::string *sym, long long *off) const {
    if (const Var *v = dynamic_cast<const Var *>(&e)) {

        if (v->isLocal()) return false;
        *sym = v->symbol();
        *off = 0;
        return true;
    }
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        if (m->isBitField()) return false;
        if (!addressOfObject(m->object(), sym, off)) return false;
        *off += m->offset();
        return true;
    }
    if (const Unary *u = dynamic_cast<const Unary *>(&e))
        if (u->op() == '*') return foldAddress(u->operand(), sym, off);
    return false;
}


// **What a class with constructors is initialised from**, read once for every
// storage duration: a local, a static local, a file-scope object and a static
// data member all take the same forms and are refused the same forms.
void Parser::readConstructorArguments(const Declared &d, CtorInit &ci) {
    bool valueInitCopied = false;
    // **`C c{};` and `C c = {};` value-initialise.** [dcl.init]/11 sends
    // an empty list to /8, which is the default constructor - and the
    // zeroing before it that `constructObject` puts in for an implicit one.
    if ((peek().is("{") && peekAt(1).is("}")) ||
        (peek().is("=") && peekAt(1).is("{") && peekAt(2).is("}"))) {
        // `= {}` is copy-initialisation and `{}` is not, which is the
        // whole difference an `explicit` default constructor makes.
        valueInitCopied = consume("=");
        expect("{");
        expect("}");
        ci.valueInit = true;
    }

    std::vector<ExprPtr> &args = ci.args;
    ci.copyInit = valueInitCopied;

    // **A braced initialiser, [over.match.list].** An initializer_list constructor takes the
    // braces as a list; otherwise the elements are the arguments and every constructor is a
    // candidate - unless the class wrote only a member initialiser, which is C++14's aggregate.
    if (peek().is("{") || (peek().is("=") && peekAt(1).is("{"))) {
        const Type *ilType = nullptr;
        const Signature *ilCtor =
            initializerListConstructor(d.type->unqualified(), &ilType);
        if (isInitializerListType(d.type)) {
            // [dcl.init.list]/3: the list object itself, over its backing array.
            consume("=");
            Init in = parseInitialiser();
            args.push_back(buildInitializerList(d.type->unqualified(), in, d.pos, ci.ilSetup));
            ci.copyInit = true;
            ci.listInit = true;
        } else {
            const bool copyList = consume("=");
            Init in = parseInitialiser();
            if (ilCtor != nullptr && elementsConvert(ilType->unqualified(), in)) {
                ci.ilType = ilType;
                ci.ilCount = in.items.size();
                ci.ilPos = static_cast<std::uint32_t>(in.pos);
                args.push_back(buildInitializerList(ilType, in, d.pos, ci.ilSetup));
                ci.copyInit = true;
            } else {
                listConstructor(d.type->unqualified(), in, args, copyList, d.pos);
                ci.copyInit = copyList;
            }
            ci.listInit = true;
        }
    }
    // **A braced list written as the argument**, `Row r({1, 2})`: [dcl.init]/16
    // and [over.match.list] reach the initializer_list constructor. Built here,
    // where the target type is known - parseArguments cannot build one alone.
    if (!ci.listInit && peek().is("(") && peekAt(1).is("{")) {
        const Type *ilType = nullptr;
        if (initializerListConstructor(d.type->unqualified(), &ilType)
                != nullptr) {
            at_++;                       // the '('
            Init in = parseInitialiser();
            ci.ilType = ilType;
            ci.ilCount = in.items.size();
            ci.ilPos = static_cast<std::uint32_t>(in.pos);
            args.push_back(buildInitializerList(ilType, in, d.pos,
                                                ci.ilSetup));
            expect(")");
            ci.listInit = true;
        }
    }
    if (!ci.listInit && consume("(")) {
        if (peek().is(")"))
            src_.fail(d.pos, "'" + d.name + "()' declares a function "
                             "taking nothing and returning '" +
                             d.type->describe() + "' - C++ reads it that "
                             "way and not as a construction. Write '" +
                             d.type->describe() + " " + d.name +
                             ";' for the default constructor");
        parseArguments(args);
        buildBracedArguments(constructorKey(d.type->tag()), args, d.pos);
    } else if (consume("=")) {
        // **Copy-initialisation.** `X b = a;` is a constructor called with one
        // argument, chosen by the ordinary overload rules. What separates it
        // from `X b(a);` is that an `explicit` constructor may not be picked.
        ci.copyInit = true;
        args.push_back(assign());
    }
}

Parser::CtorInit Parser::readConstructorInitialiser(const Declared &d) {
    CtorInit ci;
    MadeBuild *const made = madeBuild_;
    madeBuild_ = nullptr;
    if (made != nullptr) madeConstructorArguments(*made, ci);
    else readConstructorArguments(d, ci);
    std::vector<ExprPtr> &args = ci.args;

    // **One argument of another class that converts to this one through
    // a conversion function** becomes a T here - [over.ics.user], and
    // for `T t(v)` an explicit one too, [over.match.copy]/1.
    if (!ci.listInit && !ci.valueInit)
        convertThroughConversionFunction(args, d.type, !ci.copyInit, d.pos);

    // **A derived object copied into a base whose copy is trivial is sliced**: `V v = q;` copies
    // q's V subobject, and with no copy constructor function to choose the bytes are the copy.
    if (!ci.listInit && !ci.valueInit && args.size() == 1 && args[0]->type() != nullptr &&
        isGlvalue(*args[0])) {
        const Type *argType = args[0]->type();
        const Type *to = d.type->unqualified(), *from = argType->unqualified();
        if (from != to && from->isStructOrUnion() && to->isStructOrUnion() &&
            classes_.copyConstructorOf(to) == nullptr && classes_.moveConstructorOf(to) == nullptr &&
            hasBaseClass(from, to)) {
            const Type *target = argType->isConst() ? types_.withConst(to) : to;
            ExprPtr addr(new Unary('&', std::move(args[0])));
            addr->setType(types_.pointerTo(argType));
            ExprPtr base(new Unary('*', convert(std::move(addr), types_.pointerTo(target))));
            base->setType(target);
            args[0] = std::move(base);
        }
    }

    // **An elided copy still needs a copy constructor that may be chosen.**
    // [class.copy]/31 selects and checks it even where the copy itself is
    // elided. Checked here: both branches below reach past `constructLocal`.
    if (ci.copyInit && args.size() == 1 && args[0]->type() != nullptr &&
        args[0]->type()->unqualified() == d.type->unqualified()) {
        // The constructor the rule checks is the one resolution would pick:
        // the move for a source that is not an lvalue and has one, the copy
        // otherwise. An explicit copy beside a plain move does not bite.
        const Signature *mc = classes_.moveConstructorOf(d.type->unqualified());
        const Signature *sel = !isLvalue(*args[0]) && mc != nullptr
                             ? mc
                             : classes_.copyConstructorOf(d.type->unqualified());
        if (sel != nullptr && sel->isExplicit)
            src_.fail(d.pos, "'" + d.type->describe() + "' has an "
                             "'explicit' " +
                             (sel == mc ? "move" : "copy") +
                             " constructor, so it "
                             "will not be chosen for '" + d.name +
                             " = ...' - write '" +
                             d.type->describe() + " " + d.name +
                             "(...)'. The copy may well be elided, "
                             "and the rule is checked all the same");
    }
    const Signature *mover = classes_.moveConstructorOf(d.type->unqualified());
    const bool sameClass =
        args.size() == 1 && args[0]->type() != nullptr &&
        args[0]->type()->unqualified() == d.type->unqualified();
    // An lvalue is what the deleted copy would be asked to take; an
    // xvalue moves, and so does a prvalue - `S d = make();` is a
    // temporary and the move constructor is exactly what it is for.
    if (mover != nullptr && sameClass && isLvalue(*args[0]) &&
        classes_.copyConstructorOf(d.type->unqualified()) == nullptr)
        src_.fail(d.pos, "'" + d.type->describe() + "' declares a move "
                         "constructor, so its copy constructor is "
                         "deleted and '" + d.name + "' cannot be built "
                         "from an lvalue - write 'static_cast<" +
                         d.type->describe() + " &&>(...)' to move out "
                         "of it, or give the class a copy constructor");

    ci.trivialCopy =
        sameClass && mover == nullptr &&
        classes_.copyConstructorOf(d.type->unqualified()) == nullptr;
        return ci;
}

// ---- Dynamic initialisation: the objects that are built before main --------

// The init function's frame is entered the way every other re-entry door enters one, the state saved,
// cleared and the frame put in its place - holding the slots a namespace-scope initialiser read before
// this made its temporaries in: `int g = f(S(3));` wrote past it.
Parser::FunctionState Parser::enterInitFunction() {
    const Type *scope = currentClass_;     // a static member's construction and destruction keep its class's scope
    const bool scopeStatic = inStaticMember_;
    const int parsed = atFunctionBody_ ? 0 : frameSize_;
    FunctionState outer = captureFunctionState();
    clearFunctionState();
    currentClass_ = scope;
    inStaticMember_ = scopeStatic;
    frameSize_ = std::max(tlsObject_ ? tlsInitFrame_ : dynInitFrame_, parsed);
    functionName_ = tlsObject_ ? "__tls_init" : linkage_.initFunctionSymbol();
    currentFunction_ = functionName_;
    atFunctionBody_ = true;
    initGuardMark_ = guardSlots_.size();
    dynInitMark_ = initSink().size();
    return outer;
}

// The frame comes back out, and so do the guards made inside - they are not
// part of the state struct, so they are moved by hand. The token index is put
// back to where the initialiser ended, since the restore rewinds it.
void Parser::leaveInitFunction(const FunctionState &outer, const std::string &symbol) {
    if (initSink().size() > dynInitMark_) dynInits_.push_back(DynamicInit{ symbol, syntax::NodeId(), initSink().size() - dynInitMark_, tlsObject_ });
    (tlsObject_ ? tlsInitFrame_ : dynInitFrame_) = frameSize_;
    for (std::size_t i = initGuardMark_; i < guardSlots_.size(); i++)
        (tlsObject_ ? tlsInitGuards_ : dynInitGuards_).push_back(guardSlots_[i]);
    guardSlots_.resize(initGuardMark_);
    const std::size_t resume = at_;
    restoreFunctionState(outer);
    at_ = resume;
}

// One function for the file, static, its guards cleared at entry as every
// function's are. The backends register it; nothing here calls it.
void Parser::finishDynamicInit(Program &program) {
    if (dynInit_.empty()) return;
    dynInitStatements_ = dynInit_.size();
    std::vector<Kept> body;
    for (std::size_t i = 0; i < dynInitGuards_.size(); i++)
        body.push_back(Kept(setGuard(dynInitGuards_[i], 0)));
    for (std::size_t i = 0; i < dynInit_.size(); i++)
        body.push_back(std::move(dynInit_[i]));
    dynInit_.clear();
    dynInitGuards_.clear();
    const std::string symbol = linkage_.initFunctionSymbol();
    program.functions.push_back(Function(symbol, types_.get(Kind::Void),
                                         std::vector<Param>(),
                                         Kept(std::move(body)),
                                         alignTo(dynInitFrame_, 16), true, 0,
                                         false, 0, 0, std::vector<::Local>()));
    program.functions.back().setSynthesised("init function");
    program.functions.back().setSymbol(symbol);
    program.module.data.initFunction = symbol;
}

// **`__tls_init`, the per-thread twin of the function above**, measured from clang: Itanium runs it
// from a `_ZTH` alias the first time a thread reaches an object it built, under a thread_local guard
// byte of its own; the Microsoft CRT runs it once per thread from .CRT$XDU and keeps the guard itself.
void Parser::finishTlsInit(Program &program) {
    for (const std::string &s : tlsDefined_)
        program.module.data.tlsWrappers.push_back(TlsWrapper{ s, true, tlsDynamic_.count(s) != 0, false });
    for (const std::string &s : tlsReached_)
        if (tlsDefined_.count(s) == 0) program.module.data.tlsWrappers.push_back(TlsWrapper{ s, false, false, false });
    for (const std::string &s : tlsInternalDynamic_)
        program.module.data.tlsWrappers.push_back(TlsWrapper{ s, true, true, true });
    if (tlsInit_.empty()) return;
    tlsInitStatements_ = tlsInit_.size();
    std::vector<Kept> body;
    for (std::size_t i = 0; i < tlsInitGuards_.size(); i++)
        body.push_back(Kept(setGuard(tlsInitGuards_[i], 0)));
    if (target_.microsoftNames()) {
        for (std::size_t i = 0; i < tlsInit_.size(); i++) body.push_back(std::move(tlsInit_[i]));
    } else {
        const Type *byte = types_.get(Kind::UChar);
        program.module.data.globals.push_back(Global{ "__tls_guard", "__tls_guard", byte,
                                          std::vector<GlobalPiece>(), false, true, false });
        program.module.data.globals.back().isThreadLocal = true;
        auto guard = [&]() {
            Var *g = Var::global("__tls_guard");
            g->setSymbol("__tls_guard");
            tlsVar(g, false, false);
            ExprPtr e(g);
            e->setType(byte);
            return e;
        };
        ExprPtr zero(new Num(0LL));
        zero->setType(byte);
        ExprPtr fresh(new Binary(BinOp::Eq, guard(), std::move(zero)));
        fresh->setType(types_.get(Kind::Bool));
        ExprPtr one(new Num(1LL));
        one->setType(byte);
        ExprPtr mark(new Assign(guard(), std::move(one)));
        mark->setType(byte);
        std::vector<Kept> once;
        once.push_back(Kept(std::move(mark)));
        for (std::size_t i = 0; i < tlsInit_.size(); i++) once.push_back(std::move(tlsInit_[i]));
        body.push_back(ifStatement(std::move(fresh), Kept(std::move(once)), Kept()));
    }
    tlsInit_.clear();
    tlsInitGuards_.clear();
    program.functions.push_back(Function("__tls_init", types_.get(Kind::Void),
                                         std::vector<Param>(),
                                         Kept(std::move(body)),
                                         alignTo(tlsInitFrame_, 16), true, 0,
                                         false, 0, 0, std::vector<::Local>()));
    program.functions.back().setSynthesised("tls init");
    program.functions.back().setSymbol("__tls_init");
    program.module.data.tlsInitFunction = "__tls_init";
}

// `&f` for a function named by its linkage symbol, the shape a designator
// decays to: a Var of the function's type under an address-of.
ExprPtr Parser::functionAddress(const std::string &symbol, const Type *fnType) {
    Var *f = Var::global(symbol);
    f->setSymbol(symbol);
    ExprPtr fn(f);
    fn->setType(fnType);
    ExprPtr addr(new Unary('&', std::move(fn)));
    addr->setType(types_.pointerTo(fnType));
    return addr;
}

// The object as an expression: a global named by its symbol, or a frame slot.
ExprPtr Parser::objectAt(const Declared &d, const std::string &symbol, int offset) {
    // The slot the hidden return pointer is in names the caller's object, `*sret` - an NRVO local.
    if (symbol.empty() && offset != 0 && offset == sretSlot_) {
        ExprPtr held(Var::local(".sret", sretSlot_));
        held->setType(types_.pointerTo(d.type->unqualified()));
        ExprPtr obj(make_owned<Unary>('*', std::move(held)));
        obj->setType(d.type);
        return obj;
    }
    Var *v = symbol.empty() ? Var::local(d.name, offset) : Var::global(d.name);
    if (!symbol.empty()) v->setSymbol(symbol);
    if (!symbol.empty() && tlsObject_) tlsVar(v, false, false);
    ExprPtr e(v);
    e->setType(d.type);
    if (symbol.empty() || offset == 0) return e;
    // An element of a global array: `*(T *)((char *)&g + offset)`, the add in bytes.
    const Type *chars = types_.pointerTo(types_.get(Kind::Char));
    const Type *ptr = types_.pointerTo(d.type);
    ExprPtr addr(new Unary('&', std::move(e)));
    addr->setType(ptr);
    ExprPtr asChars(new Cast(chars, std::move(addr)));
    asChars->setType(chars);
    ExprPtr step(new Num(static_cast<long long>(offset)));
    step->setType(types_.get(Kind::LongLong));
    ExprPtr moved(new Binary(BinOp::Add, std::move(asChars), std::move(step)));
    moved->setType(chars);
    ExprPtr back(new Cast(ptr, std::move(moved)));
    back->setType(ptr);
    ExprPtr there(new Unary('*', std::move(back)));
    there->setType(d.type);
    return there;
}

// The construction of one object with static storage duration, in whatever
// frame is in force, its temporaries destroyed after it, and then the
// destructor registered - [basic.start.term], in reverse order of completion.
std::vector<Parser::Effect> Parser::buildStaticConstruction(const Declared &d, const std::string &symbol,
                                                            const std::string &helper) {
    // A braced list's backing array lives to the end of this full expression, [dcl.init.list]/6 - so inside a
    // static local's guard, not to every return of the function, built or not (M1: threadJumps' `tests` set).
    const std::size_t aliveFrom = alive_.size();
    CtorInit ci = readConstructorInitialiser(d);
    if (ci.listInit && isInitializerListType(d.type))
        src_.fail(d.pos, "'" + d.name + "' is a 'std::initializer_list' with static storage made "
                         "from braces, whose array would have to be static too - that is not "
                         "supported yet; give the list automatic storage");
    std::vector<Effect> out;
    StaticGuard &record = staticGuards_[symbol];
    record.built = true;
    record.list = !ci.ilSetup.empty();
    record.listOf = ci.ilType;
    if (ci.ilType != nullptr) record.elements = listsAt_[ci.ilPos];     // empty for a list of scalars
    record.copied = ci.trivialCopy;
    out.swap(ci.ilSetup);
    if (ci.trivialCopy) {
        ExprPtr store(new Assign(objectAt(d, symbol, 0), std::move(ci.args[0])));
        store->setType(d.type);
        out.push_back(Effect(std::move(store)));
    } else {
        out.push_back(constructObject(d, symbol, 0, std::move(ci.args), ci.copyInit, ci.valueInit));
    }
    temporaryEffects(out);
    if (alive_.size() > aliveFrom) {
        emitDestructors(out, aliveFrom, d.pos);
        alive_.resize(aliveFrom);
    }
    registerDestruction(d, symbol, helper, out);
    return out;
}

// **An array of a class with static storage duration**: built by the class's
// loop before main, destroyed last first at exit by a helper calling the
// other loop - __cxa_atexit with the array on Itanium, atexit on Microsoft.
std::vector<Kept> Parser::buildStaticArrayConstruction(Declared &d,
                                                          const std::string &symbol,
                                                          const std::string &helper) {
    long long count = 0;
    const Type *plain = memberElements(d.type, &count)->unqualified();
    if (peek().is("("))
        src_.fail(d.pos, "an array is initialised from a braced list - "
                         "write '" + d.name + "[...] = { ... }'");
    const bool listed = peek().is("{") || (peek().is("=") && peekAt(1).is("{"));
    if (peek().is("=") && !listed)
        src_.fail(d.pos, "an array of '" + plain->describe() + "' is "
                         "initialised from a braced list, '= { ... }'");
    if (listed && !hasConstructors(plain->tag()))     // an aggregate's list never comes here
        src_.fail(d.pos, "a braced list for an array of '" + plain->describe() +
                         "', a class with a destructor and no constructor, is "
                         "not supported yet");
    if (!listed && d.type->length() < 0)
        src_.fail(d.pos, "'" + d.name + "' has no length and no initialiser "
                         "to take one from");
    // `S g[] = {...}`: each element copy-initialised from its initialiser, as a local's are.
    std::vector<Kept> out;
    if (listed) {
        consume("=");
        out.push_back(constructLocalArrayFromList(d, 0, [] { return 0; }, symbol));
    }
    staticGuards_[symbol].array = !listed;     // for the SSA lowering (M3b.2)
    if (!listed && hasConstructors(plain->tag())) {
        const std::string loop = vectorConstructor(plain, d.pos);
        staticGuards_[symbol].vectorLoop = loop;
        out.push_back(Kept(callVectorLoop(loop, plain, firstElement(d, symbol),
                                          typedAs(make_owned<Num>(count), types_.get(target_.sizeType())), d.pos)));
    }
    registerAtExit(d, symbol, helper, out);
    return out;
}

// A static array's address as its first element's.
ExprPtr Parser::firstElement(const Declared &d, const std::string &symbol) {
    const Type *ptr = types_.pointerTo(d.type->innermostElement()->unqualified());
    ExprPtr addr(new Unary('&', objectAt(d, symbol, 0)));
    addr->setType(types_.pointerTo(d.type));
    ExprPtr first(new Cast(ptr, std::move(addr)));
    first->setType(ptr);
    return first;
}

// The array's helper, in a frame of its own: `(void *)` on Itanium, the array's address arriving as the argument
// __cxa_atexit was given; nothing on Microsoft, where it names the array itself.
void Parser::registerArrayDestruction(const Declared &d, const std::string &symbol, const std::string &helper, std::vector<Kept> &out) {
    staticDestructorAccess(d.type, d.pos);
    long long count = 0;
    const Type *plain = memberElements(d.type, &count)->unqualified();
    const Type *ptr = types_.pointerTo(plain);
    const Type *sizeT = types_.get(target_.sizeType());
    const bool ms = target_.microsoftNames();
    const std::string fn = ms ? helper : "__cxx1_vec_exit_" + symbol;
    const FrameSave savedFrame = openFrame();
    std::vector<Param> params;
    ExprPtr first;
    if (ms) {
        first = firstElement(d, symbol);
    } else {
        const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
        const int argSlot = allocateFrameSlot(voidPtr);
        params.push_back(Param{ voidPtr, argSlot });
        ExprPtr arg(Var::local("a0", argSlot));
        arg->setType(voidPtr);
        first.reset(new Cast(ptr, std::move(arg)));
    }
    first->setType(ptr);
    std::vector<Kept> body;
    const std::string loop = vectorDestructor(plain, d.pos);
    // For the SSA builder (M3b.3): the loop the helper calls, "~elements", and the array it destroys, "$array", by its type.
    const MemberBuilt u = { loop, types_.functionType(types_.get(Kind::Void), std::vector<const Type *>{ ptr, sizeT }, false), false, false };
    memberBuilt_[fn + "|~elements|0"] = u;
    const MemberBuilt a = { symbol, d.type, false, false };
    memberBuilt_[fn + "|$array|0"] = a;
    body.push_back(Kept(callVectorLoop(loop, plain, std::move(first), typedAs(make_owned<Num>(count), sizeT), d.pos)));
    body.push_back(returnStatement(nullptr));
    current_->functions.push_back(Function(fn, types_.get(Kind::Void),
                                           std::move(params),
                                           Kept(std::move(body)),
                                           alignTo(frameSize_, 16), true, 0,
                                           false, 0, d.pos, std::vector<::Local>()));
    current_->functions.back().setSynthesised("array destructor helper");
    current_->functions.back().setSymbol(fn);
    closeFrame(savedFrame);
    staticGuards_[symbol].registered = true;
    staticGuards_[symbol].helper = fn;

    out.push_back(Kept(exitRegistration(fn, types_.pointerTo(types_.get(Kind::Void)), ms ? nullptr : firstElement(d, symbol))));
}

// What registers `function` for the exit, or for the thread's: atexit(function), or __cxa_atexit(function, object,
// &__dso_handle), the function given `object` as a `param`. __cxa_thread_atexit and _tlv_atexit take the same three.
ExprPtr Parser::exitRegistration(const std::string &function, const Type *param, ExprPtr object) {
    const bool ms = object == nullptr;
    std::vector<const Type *> params;
    if (!ms) params.push_back(param);
    std::vector<ExprPtr> args;
    args.push_back(functionAddress(function, types_.functionType(types_.get(Kind::Void), params, false)));
    if (!ms) {
        const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
        args.push_back(typedAs(make_owned<Cast>(voidPtr, std::move(object)), voidPtr));
        args.push_back(typedAs(functionAddress("__dso_handle", types_.get(Kind::Char)), voidPtr));
        current_->module.data.usesDsoHandle = true;
    }
    return runtimeCall(tlsObject_ ? target_.threadAtexit() : ms ? "atexit" : "__cxa_atexit", types_.intType(), std::move(args));
}

// Itanium: __cxa_atexit(&D1, &object, &__dso_handle), the complete-object
// destructor. Microsoft: atexit(&helper), the helper a function of its own
// that calls the destructor on the object - measured from cl and clang.
void Parser::registerDestruction(const Declared &d, const std::string &symbol,
                                 const std::string &helper,
                                 std::vector<Effect> &into) {
    const Type *cls = d.type->unqualified();
    const Signature *dtor = destructorOf(cls);
    if (dtor == nullptr) return;
    checkDestructorAccess(cls, *dtor, d.pos);
    markUsed(dtor);
    staticGuards_[symbol].registered = true;
    staticGuards_[symbol].helper = helper;
    const Type *clsPtr = types_.pointerTo(cls);

    if (!target_.microsoftNames()) {
        into.push_back(Effect{ exitRegistration(dtor->symbol, clsPtr, typedAs(make_owned<Unary>('&', objectAt(d, symbol, 0)), clsPtr)), 0 });
        return;
    }

    // The helper: no parameters, one destructor call, file-local - but an inline function's, External in a COMDAT as
    // cl makes it (its object is one for the program). Built in a frame of its own, as the implicit special members are.
    const bool shared = sharedStaticLocal(symbol);
    const FrameSave savedFrame = openFrame();
    std::vector<Kept> body;
    ExprPtr addr(new Unary('&', objectAt(d, symbol, 0)));
    addr->setType(clsPtr);
    ExprPtr call = destructorCall(std::move(addr), *dtor, d.pos);
    // For the SSA builder (M3b.3): the object the helper destroys, "$object", and the destructor it calls, "~object".
    if (call->resolved() != 0 && resolvedTable_[call->resolved()].what == Resolved::Call) {
        const MemberBuilt o = { symbol, d.type, false, false }, k = { resolvedTable_[call->resolved()].symbol, types_.functionType(types_.get(Kind::Void), std::vector<const Type *>{ clsPtr }, false), false, false };
        memberBuilt_[helper + "|$object|0"] = o;
        memberBuilt_[helper + "|~object|0"] = k;
    }
    body.push_back(Kept(std::move(call)));
    current_->functions.push_back(Function(helper, types_.get(Kind::Void),
                                           std::vector<Param>(),
                                           Kept(std::move(body)),
                                           alignTo(frameSize_, 16), !shared, 0,
                                           false, 0, d.pos,
                                           std::vector<::Local>()));
    current_->functions.back().setInline(shared);
    current_->functions.back().setSynthesised("atexit helper");
    current_->functions.back().setSymbol(helper);
    closeFrame(savedFrame);

    into.push_back(Effect{ exitRegistration(helper, clsPtr, nullptr), 0 });
}

// A file-scope object with a constructor, or a static data member of one,
// built inside the init function. `once` is a template's static member: a
// weak guard beside it keeps a second unit's copy from building it again.
void Parser::dynamicInitialise(Declared &d, const std::string &symbol,
                               const std::string &helper, bool once, std::vector<GlobalPiece> *folded) {
    const bool written = madeBuild_ != nullptr ? madeBuild_->written.written : peek().is("=") || peek().is("(") || peek().is("{");
    if (d.type->isConst() && !written)
        requireConstInitialised(d.type, d.name, d.pos);
    const FunctionState outer = enterInitFunction();
    std::vector<Kept> built;
    std::vector<Effect> steps;
    if (d.type->isArray()) built = buildStaticArrayConstruction(d, symbol, helper);
    else steps = buildStaticConstruction(d, symbol, helper);
    // **A `constexpr` object is folded from these steps and laid down as data**, [basic.start.init]/2.
    if (folded != nullptr) {
        const std::unique_ptr<Var> self(Var::global(d.name));
        self->setSymbol(symbol);
        self->setType(d.type);
        ConstObject value;
        if (d.type->isArray() || !constant_.foldDeclaredObject(steps, *self, &value, d.pos))
            constant_.refuseConstexprClassObject(d.name, d.pos);
        constant_.constObjects_[symbol] = value;
        constant_.constObjectPieces(value, *folded);
        leaveInitFunction(outer);
        return;
    }
    appendEffects(steps, built);
    intoInitFunction(symbol, std::move(built), once);
    leaveInitFunction(outer, symbol);
}

// One object's steps, a template's static member's under its once-guard.
void Parser::intoInitFunction(const std::string &symbol, std::vector<Kept> built, bool once) {
    if (once) {
        initSink().push_back(guardTemplateMember(symbol, std::move(built)));
        return;
    }
    for (Kept &step : built) initSink().push_back(std::move(step));
}

// [basic.start.term]/1: a static object's destructor, or its elements', registered where its class has one.
void Parser::registerAtExit(const Declared &d, const std::string &symbol, const std::string &helper, std::vector<Kept> &into) {
    if (!memberHasDestructor(d.type)) return;
    if (d.type->isArray()) { registerArrayDestruction(d, symbol, helper, into); return; }
    std::vector<Effect> steps;
    registerDestruction(d, symbol, helper, steps);
    appendEffects(steps, into);
}

// An object laid down as data: its bytes stay in the image, and the registration alone is made before main.
void Parser::registerLaidDown(const Declared &d, const std::string &symbol, const std::string &helper, bool once) {
    const FunctionState outer = enterInitFunction();
    std::vector<Kept> built;
    staticGuards_[symbol].laid = true;
    registerAtExit(d, symbol, helper, built);
    intoInitFunction(symbol, std::move(built), once);
    leaveInitFunction(outer, symbol);
}

// The Microsoft helper of a file-scope object is scoped innermost first: ??__Fmg@M@N@@YAXXZ for N::M::mg, measured.
std::string Parser::fileScopeHelper(const std::string &gname) const {
    if (!target_.microsoftNames()) return std::string();
    std::string scoped;
    std::size_t end = gname.size();
    for (std::size_t at; (at = gname.rfind("::", end - 1)) != std::string::npos && at < end; end = at)
        scoped += gname.substr(at + 2, end - at - 2) + "@";
    return linkage_.atexitHelperName(scoped + gname.substr(0, end) + "@");
}

// The shapes flattenInit lays down as bytes. A class object here has no
// constructor - that path was taken earlier - so `P g = P();` and `P g = f();`
// are trivial copies made at run time; a braced list stays with flattenInit.
bool Parser::staticallyInitialisable(const Type *t, Init &in) {
    if (needsConstruction(t)) return false;
    const Type *elem = t->isArray() ? t->innermostElement()->unqualified() : nullptr;
    if (in.isList && elem != nullptr && !elem->isStructOrUnion() && !elem->isMemberPointer()) return leavesFold(elem, in);
    if (in.value == nullptr && !(in.isList && (t->isStructOrUnion() || elem != nullptr))) return true;
    if (in.isList && !classLeavesFold(in)) return false;     // [stmt.dcl]/4: `static P p = { g(x), 1 };`
    if (in.value == nullptr) return true;
    if (in.isList)
        return in.items.size() != 1 || in.items[0].isList || t->isArray() ||
               t->isStructOrUnion() || staticallyInitialisable(t, in.items[0]);
    if (t->isArray()) return true;
    if (t->isStructOrUnion()) return false;
    in.value = decay(std::move(in.value));
    if (t->isFloating()) { long double d; return constant_.foldFloating(*in.value, &d); }
    long long v;
    if (t->isPointer()) {
        std::string sym;
        if (foldAddress(*in.value, &sym, &v)) return true;
    }
    return constant_.fold(*in.value, &v, in.pos);
}

// An array of scalars' braced list is data only where every value folds; a string literal is its own array's data.
bool Parser::leavesFold(const Type *elem, Init &in) {
    for (std::size_t i = 0; i < in.items.size(); i++) {
        Init &item = in.items[i];
        if (item.isList ? !leavesFold(elem, item)
                        : item.value != nullptr && !(item.value->type() != nullptr && item.value->type()->isArray()) &&
                              !staticallyInitialisable(elem, item))
            return false;
    }
    return true;
}

// A class's or an array of classes' list, data unless a number or a pointer in it is neither a constant nor an address.
bool Parser::classLeavesFold(Init &in) {
    for (Init &item : in.items) {
        if (item.isList) { if (!classLeavesFold(item)) return false; continue; }
        const Type *vt = item.value == nullptr || item.value->type() == nullptr ? nullptr : item.value->type()->unqualified();
        if (vt == nullptr || !(vt->isArithmetic() || vt->isPointer())) continue;
        item.value = decay(std::move(item.value));
        long long v;
        long double d;
        std::string sym;
        if (!constant_.fold(*item.value, &v, item.pos) && !constant_.foldFloating(*item.value, &d) &&
            !foldAddress(*item.value, &sym, &v))
            return false;
    }
    return true;
}

void Parser::dynamicInitialiseScalar(const Declared &d, const std::string &symbol, const std::string &helper, Init &in) {
    const FunctionState outer = enterInitFunction();
    std::vector<InitStep> path;
    std::vector<Effect> laid;
    const ListBuilt made = emitRecordedInit(d.name, path, d.type, in, laid);
    appendEffects(laid, initSink());
    if (made.members) staticGuards_[symbol].elements = made;     // for the SSA builder (M3b.3)
    flushTemporaries(initSink());
    registerAtExit(d, symbol, helper, initSink());
    leaveInitFunction(outer, symbol);
}

Kept Parser::guardTemplateMember(const std::string &symbol,
                                    std::vector<Kept> built) {
    const bool ms = target_.microsoftNames();
    const std::string guard = ms ? symbol + "$guard"
                                 : "_ZGV" + symbol.substr(symbol.compare(0, 2, "_Z") == 0 ? 2 : 0);
    dynInitOnce_[symbol] = guard;
    const Type *guardType = types_.get(ms ? Kind::Int : Kind::LongLong);
    current_->module.data.globals.push_back(Global{ guard, guard, guardType,
                                        std::vector<GlobalPiece>(), false,
                                        false, false });
    current_->module.data.globals.back().isInline = true;
    // The first byte is what Itanium reads; the whole int on Microsoft.
    const Type *readAs = types_.get(ms ? Kind::Int : Kind::UChar);
    Var *seen = Var::global(guard);
    seen->setSymbol(guard);
    ExprPtr flag(seen);
    flag->setType(readAs);
    ExprPtr zero(new Num(0LL));
    zero->setType(readAs);
    ExprPtr fresh(new Binary(BinOp::Eq, std::move(flag), std::move(zero)));
    fresh->setType(types_.get(Kind::Bool));

    Var *mark = Var::global(guard);
    mark->setSymbol(guard);
    ExprPtr marked(mark);
    marked->setType(readAs);
    ExprPtr one(new Num(1LL));
    one->setType(readAs);
    ExprPtr set(new Assign(std::move(marked), std::move(one)));
    set->setType(readAs);

    std::vector<Kept> body;
    body.push_back(Kept(std::move(set)));
    for (std::size_t i = 0; i < built.size(); i++)
        body.push_back(std::move(built[i]));
    return ifStatement(std::move(fresh), Kept(std::move(body)),
                          Kept());
}

void Parser::dynamicInitialiseStaticMember(const Declared &d, const std::string &symbol, const std::string &helper,
                                           Init &in, bool once) {
    const std::string &name = d.name;
    const Type *type = d.type;
    if (in.isList)
        src_.fail(d.pos, "a static data member initialised from a braced list whose values are not constants is not supported yet");
    const FunctionState outer = enterInitFunction();
    std::vector<Kept> built;
    Var *v = Var::global(name);
    v->setSymbol(symbol);
    if (tlsObject_) tlsVar(v, false, false);
    ExprPtr target(v);
    target->setType(type);
    checkAssignable(*in.value, type, in.pos, "'" + name + "'");
    ExprPtr a(new Assign(std::move(target), convert(decay(std::move(in.value)), type)));
    a->setType(type);
    built.push_back(Kept(std::move(a)));
    flushTemporaries(built);
    registerAtExit(d, symbol, helper, built);
    intoInitFunction(symbol, std::move(built), once);
    leaveInitFunction(outer, symbol);
}

// **A block-scope thread_local built once per thread** - [stmt.dcl]/4 - needs no lock: the
// guard is a thread_local byte of its own, set after the construction so that one which throws
// is tried again. Measured from clang, which writes `_ZGV<name>` in .tbss and no __cxa_guard call.
Kept Parser::guardOnceThread(const std::string &symbol, std::vector<Kept> body) {
    const std::string guard = symbol + (target_.microsoftNames() ? "$tguard" : ".tguard");
    staticGuards_[symbol].guard = guard;
    const Type *byte = types_.get(Kind::UChar);
    current_->module.data.globals.push_back(Global{ guard, guard, byte, std::vector<GlobalPiece>(), false, true, false });
    current_->module.data.globals.back().isThreadLocal = true;
    auto flag = [&]() {
        Var *g = Var::global(guard);
        g->setSymbol(guard);
        tlsVar(g, false, false);
        ExprPtr e(g);
        e->setType(byte);
        return e;
    };
    ExprPtr zero(new Num(0LL));
    zero->setType(byte);
    ExprPtr fresh(new Binary(BinOp::Eq, flag(), std::move(zero)));
    fresh->setType(types_.get(Kind::Bool));
    ExprPtr one(new Num(1LL));
    one->setType(byte);
    ExprPtr set(new Assign(flag(), std::move(one)));
    set->setType(byte);
    body.push_back(Kept(std::move(set)));
    return ifStatement(std::move(fresh), Kept(std::move(body)), Kept());
}

// [stmt.dcl]/4 under the ABI's own guard: __cxa_guard_acquire / _release
// around the construction on Itanium; _Init_thread_header / _footer with the
// guard at -1 on Microsoft, without cl's TLS epoch fast path - CONFORMANCE.md.
Kept Parser::guardOnce(const std::string &symbol, std::vector<Kept> body) {
    guardedStatics_.insert(symbol);
    if (tlsObject_) return guardOnceThread(symbol, std::move(body));
    const bool ms = target_.microsoftNames();
    std::string guard = symbol + (ms ? "$guard" : ".guard");
    // **An inline function's guard is shared as its object is**, under the ABI's name: cl's
    // `?$TSS0@?1??f@@YAHXZ@4HA`, counting up through the function, with the object's block digit;
    // Itanium's `_ZGVZ1fvE1s` (1.28, 2026-10-22, review of 1.25, item 14).
    const bool shared = sharedStaticLocal(symbol);
    if (shared) {
        if (ms) {
            const std::string &owner = currentFunction_.empty() ? functionName_ : currentFunction_;
            guard = "?$TSS" + std::to_string(tssSeq_++) + "@?" +
                    std::to_string(currentBlock() + 1) + "?" + owner + "@4HA";
        } else {
            guard = "_ZGV" + symbol.substr(2);
        }
    }
    staticGuards_[symbol].guard = guard;
    staticGuards_[symbol].aborts = !ms || !inHandlerBody_;
    const Type *guardType = types_.get(ms ? Kind::Int : Kind::LongLong);
    current_->module.data.globals.push_back(Global{ guard, guard, guardType,
                                        std::vector<GlobalPiece>(), false,
                                        !shared, false });
    current_->module.data.globals.back().isInline = shared;
    const Type *guardPtr = types_.pointerTo(guardType);
    auto guardAddr = [&]() {
        Var *g = Var::global(guard);
        g->setSymbol(guard);
        ExprPtr e(g);
        e->setType(guardType);
        return typedAs(make_owned<Unary>('&', std::move(e)), guardPtr);
    };
    auto guardIs = [&](long long value, Kind readAs) {
        Var *g = Var::global(guard);
        g->setSymbol(guard);
        ExprPtr e(g);
        e->setType(types_.get(readAs));
        ExprPtr n(new Num(value));
        n->setType(types_.get(readAs));
        return typedAs(make_owned<Binary>(BinOp::Eq, std::move(e), std::move(n)), types_.get(Kind::Bool));
    };

    // **A throwing initialiser leaves the guard "being built"**; [stmt.dcl]/4 wants the next call to retry, so the
    // construction runs under a cleanup calling `__cxa_guard_abort`/`_Init_thread_abort` before the exception goes
    // on, as cl and clang do (2026-10-21, review of 1.25, fix 3). Not inside a Microsoft handler (see block()).
    auto guarded = [&](const char *abort) {
        std::vector<ExprPtr> a;
        a.push_back(guardAddr());
        Kept onUnwind(runtimeCall(abort, types_.get(Kind::Void), std::move(a)));
        std::vector<Kept> region;
        region.push_back(cleanupRegion(std::move(body), std::move(onUnwind)));
        return region;
    };
    if (!ms) {
        std::vector<ExprPtr> a1;
        a1.push_back(guardAddr());
        ExprPtr acquired = runtimeCall("__cxa_guard_acquire", types_.intType(),
                                       std::move(a1));
        std::vector<ExprPtr> a2;
        a2.push_back(guardAddr());
        std::vector<Kept> built = guarded("__cxa_guard_abort");
        built.push_back(Kept(
            runtimeCall("__cxa_guard_release", types_.get(Kind::Void),
                        std::move(a2))));
        std::vector<Kept> inner;
        inner.push_back(ifStatement(std::move(acquired),
                                       Kept(std::move(built)),
                                       Kept()));
        return ifStatement(guardIs(0, Kind::UChar),
                              Kept(std::move(inner)), Kept());
    }

    std::vector<Kept> whole;
    std::vector<ExprPtr> a1;
    a1.push_back(guardAddr());
    whole.push_back(Kept(
        runtimeCall("_Init_thread_header", types_.get(Kind::Void),
                    std::move(a1))));
    std::vector<ExprPtr> a2;
    a2.push_back(guardAddr());
    std::vector<Kept> built = inHandlerBody_ ? std::move(body) : guarded("_Init_thread_abort");
    built.push_back(Kept(
        runtimeCall("_Init_thread_footer", types_.get(Kind::Void),
                    std::move(a2))));
    whole.push_back(ifStatement(guardIs(-1, Kind::Int),
                                   Kept(std::move(built)),
                                   Kept()));
    return Kept(std::move(whole));
}

// The Microsoft helper for a static local is scoped to its function -
// `??__Floc@?1??f@@YAHXZ@YAXXZ` - with an undecorated owner written ?name@@9.
std::string Parser::staticLocalHelper(const std::string &name) const {
    if (!target_.microsoftNames()) return std::string();
    const std::string owner = !currentFunction_.empty() && currentFunction_[0] == '?' ? currentFunction_ : "?" + currentFunction_ + "@@9";
    return linkage_.atexitHelperName(name + "@?1?" + owner);
}

void Parser::staticLocalWithConstructor(Declared &d,
                                        std::vector<Kept> &inits) {
    const std::string symbol = linkage_.uniqueStaticSymbol(d.name, tlsObject_ ? nullptr : d.type);
    const std::string helper = staticLocalHelper(d.name);
    const bool early = initialiserNames(d.name);
    if (early) declareStaticLocal(d.name, d.type, d.pos, symbol);
    const std::size_t mine = locals_.size() - 1;
    std::vector<Kept> body;
    std::vector<Effect> steps;
    if (d.type->isArray()) body = buildStaticArrayConstruction(d, symbol, helper);
    else steps = buildStaticConstruction(d, symbol, helper);
    appendEffects(steps, body);
    if (!early) declareStaticLocal(d.name, d.type, d.pos, symbol);
    locals_[early ? mine : locals_.size() - 1].isConst = d.type->isConst();
    markThreadLocal(early ? mine : locals_.size() - 1, tlsObject_);
    // Not `isConst`: the constructor writes it, so it cannot live in .rodata.
    current_->module.data.globals.push_back(Global{ symbol, symbol, d.type,
                                        std::vector<GlobalPiece>(), false,
                                        !sharedStaticLocal(symbol), false });
    current_->module.data.globals.back().isInline = sharedStaticLocal(symbol);
    current_->module.data.globals.back().isThreadLocal = tlsObject_;
    inits.push_back(guardOnce(symbol, std::move(body)));
}

// [class.temporary]/5: a static reference's temporary lives as long as it does - an object of its own beside it, built
// where the reference is bound and destroyed at exit as a static object is (the SSA lowering's staticConstruction).
void Parser::staticTemporary(const Declared &d, const std::string &symbol, bool local) {
    const Type *t = d.type->referent();
    if (!(t->isStructOrUnion() && t->isComplete()) && (t->isArray() || t->isStructOrUnion() || t->isVoid()))
        src_.fail(d.pos, "'" + d.name + "' is a reference with static storage duration, and binding it to a temporary of type '" +
                         t->describe() + "' is not supported yet");
    StaticGuard &g = staticGuards_[symbol];
    std::string helper;
    g.temporary = linkage_.referenceTemporary(d.name, symbol, t, local, helper);
    const bool shared = local && sharedStaticLocal(symbol);
    current_->module.data.globals.push_back(Global{ g.temporary, g.temporary, t->unqualified(), std::vector<GlobalPiece>(), false, !shared, false });
    current_->module.data.globals.back().isInline = shared;
    current_->module.data.globals.back().isThreadLocal = tlsObject_;
    if (!t->isStructOrUnion() || destructorOf(t->unqualified()) == nullptr) return;
    if (!target_.microsoftNames()) {
        markUsed(destructorOf(t->unqualified()));
        current_->module.data.usesDsoHandle = true;
        return;
    }
    Declared o = d;
    o.type = t->unqualified();
    std::vector<Effect> unused;    // the registration the lowering makes; only the helper is wanted here
    registerDestruction(o, g.temporary, helper, unused);
    staticGuards_[symbol].temporaryHelper = helper;
}

// A reference with static storage duration: `&global` goes into the image,
// anything else is bound where `into` says - the init function, or a static
// local's guarded statement. A temporary gets static storage of its own (staticTemporary).
void Parser::bindStaticReference(const Declared &d, const std::string &symbol,
                                 std::vector<GlobalPiece> &pieces, bool &hasInit,
                                 std::vector<Kept> *into, bool local) {
    if (!peek().is("="))
        src_.fail(d.pos, "'" + d.name + "' is a reference and has to be "
                         "initialised here - there is no later assignment "
                         "that would bind it, only one that writes through it");
    at_++;
    ExprPtr init;
    { OverloadTarget hold(*this, d.type); init = assign(); }
    // A class temporary is a dereference of its slot marked prvalue; a function is bound by its address, no temporary.
    const Type *referent = d.type->referent();
    const bool temporary = !referent->isFunction() && (!isGlvalue(*init) || init->declCategory() == Expr::Category::Prvalue);
    if (temporary) staticTemporary(d, symbol, local);
    // A scalar temporary is staticTemporary's object, not a frame slot (a thread_local's is not yet).
    const bool scalar = temporary && !referent->isStructOrUnion() && !tlsObject_;
    ExprPtr addr = bindReference(d.type, std::move(init), d.pos, "'" + d.name + "'",
                                 scalar ? staticGuards_[symbol].temporary : std::string());
    const Type *slot = types_.pointerTo(d.type->referent());
    if (const Unary *u = dynamic_cast<const Unary *>(addr.get()))
        if (u->op() == '&')
            if (const Var *v = dynamic_cast<const Var *>(&u->operand()))
                if (!v->isLocal()) {
                    GlobalPiece p;
                    p.offset = 0;
                    p.size = slot->size(target_);
                    p.value = 0;
                    p.symbol = v->symbol();
                    pieces.push_back(p);
                    hasInit = true;
                    return;
                }
    Var *target = Var::global(d.name);
    target->setSymbol(symbol);
    if (tlsObject_) tlsVar(target, false, false);
    ExprPtr t(target);
    t->setType(slot);
    ExprPtr bind(new Assign(std::move(t), std::move(addr)));
    bind->setType(slot);
    into->push_back(Kept(std::move(bind)));
    flushTemporaries(*into);
}

// ---- cx-m87w: a static data member of a class, built from its pattern's read --------

// A number's node, its token kept beside it.
ExprPtr Parser::noteNumber(ExprPtr n, const Token &t) {
    std::string text = !t.spelling.empty() ? t.spelling : std::to_string(t.value);
    if (t.spelling.empty() && t.isFloat) {
        char buf[40];
        std::snprintf(buf, sizeof buf, "%.17g", static_cast<double>(t.dvalue));
        text = buf;
    }
    const syntax::Kind kind = t.isFloat ? syntax::Kind::FloatLit : t.isChar ? syntax::Kind::CharLit : syntax::Kind::IntLit;
    n = note(std::move(n), kind, text, t.pos);
    literalTokens_[n->syntax().v] = LiteralRead{ t, true };
    return n;
}

ExprPtr Parser::madeNumber(const Token &t) {
    ExprPtr n;
    if (t.isFloat) n = make_owned<Num>(t.dvalue);
    else n = make_owned<Num>(t.value);
    n->setType(literalType(t));
    return noteNumber(std::move(n), t);
}

// `X(1, 2)` as primary reads and notes it: the call over its callee's name and its arguments.
ExprPtr Parser::madeTemporary(const MadeBuild &b) {
    std::vector<ExprPtr> args;
    for (const Token &t : b.written.args) args.push_back(madeNumber(t));
    std::vector<syntax::NodeId> call(1);
    for (const ExprPtr &a : args) call.push_back(syn(a));
    ExprPtr r = classTemporaryOf(b.temporary, std::move(args), b.written.at);
    call[0] = syntaxTree_.add(syntax::Kind::Name, b.written.named, b.written.at);
    noteCallee(call[0], r.get());
    return note(std::move(r), syntax::Kind::Call, "", b.written.open, call);
}

void Parser::madeConstructorArguments(MadeBuild &b, CtorInit &ci) {
    ci.copyInit = b.written.copied;
    if (b.temporary != nullptr) ci.args.push_back(madeTemporary(b));
    else for (const Token &t : b.written.args) ci.args.push_back(madeNumber(t));
    for (const ExprPtr &a : ci.args) b.parts.push_back(syn(a));
}

// The definition through defineStaticMember's own path, whose checks and records are the replay's, in the frame topLevel
// opens; then the `var` node a replay's declarator leaves (VarNote), which the init function is lowered from.
void Parser::defineBuilt(Declared &d, Program &program, MadeBuild &b) {
    struct BuildBack { Parser *p; MadeBuild *was; ~BuildBack() { p->madeBuild_ = was; } } back = { this, madeBuild_ };
    frameSize_ = 0;
    freeSlots_.clear();
    const std::size_t inits = dynInits_.size();
    if (hasConstructors(d.type->unqualified()->tag())) {
        madeBuild_ = &b;
        defineStaticMember(d, program, false, nullptr, false);
    } else {
        Init in;
        in.pos = b.written.at;
        in.value = madeTemporary(b);
        b.parts.push_back(syn(in.value));
        defineStaticMember(d, program, false, &in, false);
    }
    const syntax::NodeId var = syntaxTree_.add(syntax::Kind::Var, d.type->describe() + " " + d.name, d.pos, b.parts);
    declaredTypes_[var.v] = d.type;
    if (b.written.written) varForms_[var.v] = 1;
    if (b.written.written && !b.written.copied) varParens_.insert(var.v);
    if (dynInits_.size() == inits + 1) dynInits_.back().var = var;
}
