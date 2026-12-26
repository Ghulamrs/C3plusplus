// The parser: making and destroying objects in an expression. `new` and `delete`
// and the allocator calls behind them, `throw` and the Microsoft form of it, and
// the temporaries a class-typed expression needs, the value-init zeroing included.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <climits>
#include <cstring>

// `P(1)` - a temporary of class type. **The object goes in a slot of this frame
// and the expression answers with its name**, the constructor sequenced in front;
// it dies at the end of the full expression, which is what `pendingTemps_` is for.
ExprPtr Parser::pathAccess(ExprPtr root, const std::vector<InitStep> &path) {
    ExprPtr e = std::move(root);
    for (const InitStep &s : path) {
        if (s.member != nullptr) {
            const Member *m = s.member;
            ExprPtr acc(new MemberAccess(std::move(e), m->name, m->offset,
                                         m->width, m->bitOffset));
            acc->setType(m->type);
            e = std::move(acc);
        } else {
            const Type *elem = e->type()->pointee();
            ExprPtr index(new Num(s.index));
            index->setType(types_.intType());
            ExprPtr sum = pointerAdd(decay(std::move(e)), std::move(index));
            e = typedAs(make_owned<Unary>('*', std::move(sum)), elem);
        }
    }
    return e;
}

// **Zero every scalar leaf of `type` reachable from `root`**, one store per leaf
// in declaration order. The root is whatever names the object and is copied for
// each leaf with clonePure, so it has to be pure; it used to be a slot number.
void Parser::zeroLeaves(const Expr &root, const Type *type,
                        std::vector<InitStep> &path,
                        std::vector<ExprPtr> &out) {
    if (type->isArray()) {
        const Type *elem = type->pointee();
        for (long long i = 0; i < type->length(); i++) {
            path.push_back(InitStep{ nullptr, i });
            zeroLeaves(root, elem, path, out);
            path.pop_back();
        }
        return;
    }
    if (type->isStructOrUnion()) {
        const std::vector<Member> &members = type->members();
        // A union is zeroed through its first member, which is what
        // [dcl.init]/8 asks for and what initZero already does.
        const std::size_t count = type->kind() == Kind::Union
                                ? (members.empty() ? std::size_t(0) : std::size_t(1))
                                : members.size();
        for (std::size_t i = 0; i < count; i++) {
            if (members[i].name.empty()) continue;
            path.push_back(InitStep{ &members[i], 0 });
            zeroLeaves(root, members[i].type, path, out);
            path.pop_back();
        }
        return;
    }
    ExprPtr z = zeroOf(type);
    ExprPtr again = clonePure(root);
    if (again == nullptr)
        src_.fail(0, "internal: value-initialisation was asked to zero an "
                     "object it cannot name twice");
    ExprPtr target = pathAccess(std::move(again), path);
    ExprPtr store(new Assign(std::move(target), convert(std::move(z), type)));
    store->setType(type);
    out.push_back(std::move(store));
}

// The stores zeroLeaves makes, chained by commas into one expression - or
// nullptr when there is no leaf to set, which is what an empty class is.
ExprPtr Parser::zeroChain(const Expr &root, const Type *type) {
    std::vector<ExprPtr> zeros;
    std::vector<InitStep> path;
    zeroLeaves(root, type->unqualified(), path, zeros);
    if (zeros.empty()) return nullptr;
    ExprPtr chain = std::move(zeros[0]);
    for (std::size_t i = 1; i < zeros.size(); i++) {
        const Type *t = zeros[i]->type();
        chain = typedAs(make_owned<Comma>(std::move(chain), std::move(zeros[i])), t);
    }
    return chain;
}

ExprPtr Parser::classTemporary(const Type *cls, std::size_t pos) {
    const Type *plain = cls->unqualified();
    std::vector<ExprPtr> args;
    bool builtArgs = false;

    // **A braced list as the argument of a temporary**, `Row({1, 2})` -
    // [over.match.list]'s pick, made where only an expression fits.
    if (peek().is("{")) {
        const Type *ilType = nullptr;
        if (initializerListConstructor(plain, &ilType) != nullptr) {
            Init in = parseInitialiser();
            args.push_back(initializerListExpr(ilType, in, pos));
            expect(")");
            builtArgs = true;      // the ')' is consumed above
        }
    }
    if (!builtArgs) parseArguments(args);
    if (patternBody_ && dependentType(cls)) return zeroOf(cls);
    return classTemporaryOf(cls, std::move(args), pos);
}

ExprPtr Parser::classTemporaryOf(const Type *cls, std::vector<ExprPtr> args, std::size_t pos) {
    const Type *plain = cls->unqualified();
    const std::string key = constructorKey(plain->tag());
    buildBracedArguments(key, args, pos);
    if (hasConstructors(plain->tag()))
        convertThroughConversionFunction(args, plain, true, pos);
    const bool trivialCopyable = classes_.copyConstructorOf(plain) == nullptr && classes_.moveConstructorOf(plain) == nullptr;
    // From an object of a class derived from it, `CVector<4>(quat)`, the copy is of the base subobject.
    if (args.size() == 1 && args[0]->type() != nullptr && trivialCopyable && isGlvalue(*args[0]) &&
        args[0]->type()->unqualified() != plain && args[0]->type()->unqualified()->isStructOrUnion() &&
        accessibleBaseOffset(args[0]->type(), plain) >= 0) {
        args[0] = baseSubobject(std::move(args[0]), plain);
    }
    // **`T(t)` for a class whose constructors leave its copy trivial** is a
    // copy of bytes too: no copy constructor was declared, so resolution had
    // nothing to find and `T b = T(T::make())` was refused.
    const bool trivialSameClass =
        args.size() == 1 && args[0]->type() != nullptr &&
        args[0]->type()->unqualified() == plain && trivialCopyable;
    if (!hasConstructors(plain->tag()) || trivialSameClass) {
        // No constructor at all: `P(x)` is then a copy of another P, which is
        // a move of bytes, and `P()` is an object with nothing to set.
        if (args.size() > 1)
            src_.fail(pos, "'" + plain->describe() + "' has no constructor, so "
                           "'" + plain->tag() + "(...)' can only be a copy of "
                           "another one - and this gives " +
                           std::to_string(args.size()) + " arguments");
        const int slot = allocateFrameSlot(plain);
        if (destructorOf(plain) != nullptr)
            pendingTemps_.push_back(Temporary{ slot, plain, 0 });
        ExprPtr obj(Var::local("$tmp", slot));
        obj->setType(plain);
        // Expiring, whichever of the three shapes below answers - the same
        // mark the constructor branch sets, for the same reason.
        obj->setXvalue();
        obj->setDeclCategory(Expr::Category::Prvalue);
        if (args.empty()) {
            // **[dcl.init]/8: `P()` value-initialises, and for a class with no
            // user-provided constructor that means zeroing it.** The slot was
            // handed back as it stood, so `f(P())` read whatever the frame held.
            ExprPtr chain = zeroChain(*obj, plain);
            if (chain == nullptr) return obj;
            // Comma'd with the object's *address* and dereferenced, which is
            // the shape the argument path below already uses: a comma whose
            // value is a class lvalue is not something every backend spells.
            ExprPtr again(Var::local("$tmp", slot));
            again->setType(plain);
            ExprPtr at(new Unary('&', std::move(again)));
            at->setType(types_.pointerTo(plain));
            ExprPtr both(new Comma(std::move(chain), std::move(at)));
            both->setType(types_.pointerTo(plain));
            ExprPtr made(new Unary('*', std::move(both)));
            made->setType(plain);
            made->setXvalue();
            made->setDeclCategory(Expr::Category::Prvalue);
            return made;
        }
        checkAssignable(*args[0], plain, pos, "this temporary");
        ExprPtr store(new Assign(std::move(obj), std::move(args[0])));
        store->setType(plain);
        ExprPtr again(Var::local("$tmp", slot));
        again->setType(plain);
        ExprPtr at(new Unary('&', std::move(again)));
        at->setType(types_.pointerTo(plain));
        ExprPtr both(new Comma(std::move(store), std::move(at)));
        both->setType(types_.pointerTo(plain));
        ExprPtr made(new Unary('*', std::move(both)));
        made->setType(plain);
        made->setXvalue();
        made->setDeclCategory(Expr::Category::Prvalue);
        return made;
    }

    // **Read before the argument list is touched.** [dcl.init]/8's other half: a
    // class whose default constructor nobody wrote is zeroed *and then* built,
    // where a user-provided one gets no zeroing. The same paragraph says both.
    const bool valueInit = args.empty();
    const std::size_t written = args.size();
    const Signature &ctor = overload_.resolveOverload(key, args, pos);
    applyDefaults(ctor, args, pos);
    if (ctor.access != Access::Public &&
        !insideAccessOf(plain, ctor.access) && !isFriendOf(plain))
        src_.fail(pos, "'" + plain->describe() + "' has no public constructor "
                       "taking these arguments - the one that matches is " +
                       (ctor.access == Access::Private ? "private" : "protected"));
    const bool zeroFirst = valueInit && ctor.implicit;
    return constructTemporary(plain, ctor, std::move(args), zeroFirst, pos, written);
}

// The backing array and the list object are effects; an expression carries them
// as a comma chain in front of the list, the shape `Row({1, 2})` already used.
ExprPtr Parser::initializerListExpr(const Type *ilType, Init &in, std::size_t pos) {
    std::vector<Effect> setup;
    const std::size_t aliveFrom = alive_.size();
    ExprPtr list = buildInitializerList(ilType, in, pos, setup, false);
    // **The backing array is a temporary of this full expression**, [dcl.init.list]/6: destroyed at its end
    // under a guard, not at the scope's, where a branch that never built it would destroy it too (M1).
    for (std::size_t a = aliveFrom; a < alive_.size(); a++) {
        Temporary t{ alive_[a].offset, alive_[a].cls, guardFlag() };
        t.count = alive_[a].count;
        pendingTemps_.push_back(t);
        setup.push_back(Effect{ setGuard(t.flag, 1), 0 });
    }
    alive_.resize(aliveFrom);
    ExprPtr chain;
    for (std::size_t i = 0; i < setup.size(); i++) {
        ExprPtr e = std::move(setup[i].expr);      // unguarded: the list is built with flush false
        const Type *t = e->type();
        if (chain == nullptr) { chain = std::move(e); continue; }
        chain = typedAs(make_owned<Comma>(std::move(chain), std::move(e)), t);
    }
    if (chain == nullptr) return list;
    const Type *lt = list->type();
    return typedAs(make_owned<Comma>(std::move(chain), std::move(list)), lt);
}

bool Parser::isInitializerListType(const Type *t) {
    const Type *p = t->unqualified();
    return p->isStructOrUnion() && p->isSpecialization() && p->templateName() == "initializer_list" &&
           (p->templateNamespace() == "std" || p->templateNamespace() == "std::");
}

// The element type is a typedef no program can spell, so any type can be written as one token.
const Type *Parser::initializerListOf(const Type *elem, std::size_t pos) {
    std::map<std::string, TemplateDecl>::const_iterator it = findTemplate("std::initializer_list");
    if (it == tmpl_.templates_.end() || !it->second.isClass ||
        (it->second.ns != "std" && it->second.ns != "std::"))
        src_.fail(pos, "a braced list here makes a 'std::initializer_list', and none is declared - "
                       "include <initializer_list>");
    const std::string name = "$ilelem" + std::to_string(ilElemSeq_++);
    lookup_.declareTypeName(name, elem);
    const std::size_t resume = at_;
    at_ = tokens_.size();
    Token t;
    t.pos = pos;
    t.kind = TokenKind::Punct; t.text = "<";   tokens_.push_back(t);
    t.kind = TokenKind::Ident; t.text = name;  tokens_.push_back(t);
    t.kind = TokenKind::Punct; t.text = ">";   tokens_.push_back(t);
    t.kind = TokenKind::End;   t.text = "";    tokens_.push_back(t);
    const TemplateDecl decl = it->second;
    const Type *made = tmpl_.instantiateClass(decl, pos);
    at_ = resume;
    return made;
}

// [dcl.spec.auto]/6 with [temp.deduct.call]/1: every element deduces E, and they must agree.
const Type *Parser::deduceBracedAuto(const std::string &name, std::size_t pos) {
    const Type *elem = nullptr;
    const std::size_t brace = peek().pos;
    {
        Discarded held(this);
        Init in = parseInitialiser();
        if (in.items.empty())
            src_.fail(pos, "'" + name + "' is declared 'auto' from '{}', which has no element to "
                           "deduce a type from");
        for (std::size_t i = 0; i < in.items.size(); i++) {
            if (in.items[i].isList)
                src_.fail(in.items[i].pos, "'" + name + "' is declared 'auto' from a list holding "
                                           "a braced list, which has no type to deduce");
            const Type *e = decayedType(in.items[i].value->type());
            if (elem != nullptr && e != elem)
                src_.fail(brace, "'" + name + "' is declared 'auto' from a braced list "
                                           "whose elements are '" + elem->describe() + "' and '" +
                                           e->describe() + "' - they must be one type");
            elem = e;
        }
    }
    return initializerListOf(elem, brace);
}

bool Parser::onlyImplicitConstructors(const std::string &tag) const {
    const std::vector<std::size_t> *set = lookup_.overloadsOf(constructorKey(tag));
    if (set == nullptr) return true;
    for (std::size_t i = 0; i < set->size(); i++)
        if (!lookup_.functions_[(*set)[i]].implicit) return false;
    return true;
}

// The elements go in as written. **A nested list waits behind a placeholder** (1.25, 2026-10-21) for the
// constructor whose parameter it initialises, like a braced call argument ([over.match.list]/1, [over.ics.list]):
// each row of `CMatrix<3, 3> X = { {1.0, 2.0, 3.0}, ... }` becomes the CVector<3> it takes. Refused until 1.24.
Parser::Signature Parser::listConstructor(const Type *plain, Init &in,
                                          std::vector<ExprPtr> &args, bool copyList,
                                          std::size_t pos) {
    if (!cxx14Aggregates_ && !in.items.empty() && hasMemberInitialiser(plain->tag()) && onlyImplicitConstructors(plain->tag()))
        src_.fail(pos, "a braced list for '" + plain->describe() + "', whose members write initialisers, is C++14, and this compiler is "
                       "C++11 under -aggregates=c++11 - the default, -aggregates=c++14, takes it as an aggregate");
    std::vector<std::size_t> where;
    bool braced = false;
    for (std::size_t i = 0; i < in.items.size(); i++) {
        const std::size_t at = in.items[i].pos;
        if (in.items[i].isList) {
            args.push_back(bracedPlaceholder(std::move(in.items[i])));
            braced = true;
        } else {
            args.push_back(std::move(in.items[i].value));
        }
        where.push_back(at);
    }
    const std::string key = constructorKey(plain->tag());
    if (braced) buildBracedArguments(key, args, pos, plain);
    convertThroughConversionFunction(args, plain, !copyList, pos);
    Signature ctor = overload_.resolveOverload(key, args, pos);
    // [over.match.list]/1: copy-list-initialisation may not choose an explicit constructor.
    if (copyList && ctor.isExplicit)
        src_.fail(pos, "'" + plain->describe() + "' has a constructor taking these arguments "
                       "and it is 'explicit', so '= {...}' may not choose it - write the braces "
                       "without the '=', which asks for it by name");
    // [dcl.init.list]/7 holds for each element against the parameter it reaches.
    for (std::size_t i = 0; i < args.size() && i < ctor.params.size(); i++)
        checkNarrowing(ctor.params[i], *args[i], where[i], std::string());
    if (ctor.symbol.compare(0, 9, "$pattern$") == 0)     // a read's, no constructor chosen yet: each value against the class's
        for (const ExprPtr &a : args) if (a->syntax().valid()) narrowWaits_[a->syntax().v] = plain;
    return ctor;
}

// `T{}` zeroes the scalar; `T{x}` is x converted, never narrowed; two elements are refused.
ExprPtr Parser::scalarFromList(const Type *to, Init &in, std::size_t pos) {
    if (in.items.size() > 1)
        src_.fail(in.items[1].pos, "'" + to->describe() + "{...}' takes one value, and this "
                                   "list has " + std::to_string(in.items.size()));
    if (in.items.size() == 1 && in.items[0].isList)
        src_.fail(in.items[0].pos, "'" + to->describe() + "{{...}}' - braces inside the braces "
                                   "of a scalar, which has no member to take them");
    if (in.items.empty()) return convert(zeroOf(to), types_.withoutConst(to));
    ExprPtr v = decay(std::move(in.items[0].value));
    checkNarrowing(to, *v, in.items[0].pos, std::string());
    checkAssignable(*v, to, pos, "'" + to->describe() + "{...}'");
    return convert(std::move(v), types_.withoutConst(to));
}

// The object is a hidden local of this frame, built by the effects `emitInit` writes
// for a declaration, chained in front of its address; destroyed with the full expression.
ExprPtr Parser::aggregateTemporary(const Type *plain, Init &in, std::size_t pos) {
    const std::string name = "$list" + std::to_string(listTemps_++);
    const int off = declare(name, plain, pos);
    std::vector<Effect> stmts;
    std::vector<InitStep> path;
    const ListBuilt built = emitRecordedInit(name, path, plain, in, stmts);
    if (built.members || listsAt_.count(static_cast<std::uint32_t>(in.pos)) != 0) noteListBuilt(static_cast<std::uint32_t>(in.pos), built);
    ExprPtr chain;
    for (std::size_t i = 0; i < stmts.size(); i++) {
        ExprPtr e = std::move(stmts[i].expr);      // emitInit's steps are never guarded
        const Type *t = e->type();
        if (chain == nullptr) { chain = std::move(e); continue; }
        chain = typedAs(make_owned<Comma>(std::move(chain), std::move(e)), t);
    }
    if (destructorOf(plain) != nullptr) {
        const int guard = guardFlag();
        pendingTemps_.push_back(Temporary{ off, plain, guard });
        ExprPtr set = setGuard(guard, 1);
        if (chain == nullptr) chain = std::move(set);
        else {
            chain = typedAs(make_owned<Comma>(std::move(chain), std::move(set)), types_.intType());
        }
    }
    ExprPtr obj(Var::local(name, off));
    obj->setType(plain);
    if (chain == nullptr) {
        obj->setXvalue();
        obj->setDeclCategory(Expr::Category::Prvalue);
        return obj;
    }
    ExprPtr at(new Unary('&', std::move(obj)));
    at->setType(types_.pointerTo(plain));
    ExprPtr both(new Comma(std::move(chain), std::move(at)));
    both->setType(types_.pointerTo(plain));
    ExprPtr made(new Unary('*', std::move(both)));
    made->setType(plain);
    made->setXvalue();
    made->setDeclCategory(Expr::Category::Prvalue);
    return made;
}

// [dcl.init.list]/3 in order: an initializer_list constructor, then the other
// constructors, an aggregate by its members, a scalar from one element.
ExprPtr Parser::listTemporaryFrom(const Type *to, Init &in, bool copyList, std::size_t pos) {
    const Type *plain = to->unqualified();
    if (plain->isVoid()) src_.fail(pos, "'void{...}' has no value");
    if (plain->isArray())
        src_.fail(pos, "'" + to->describe() + "{...}' - an array is not a type a temporary "
                       "can have; name a variable for it");
    if (!plain->isStructOrUnion()) return scalarFromList(plain, in, pos);
    if (isInitializerListType(plain)) return initializerListExpr(plain, in, pos);
    // [dcl.init.list]/3: an aggregate is initialised by its members; implicit constructors a class member gives
    // it do not make it less of one - `S{"made", 1}` for an S holding a std::string (1.27, 2026-10-21, review of
    // 1.25, item 3: it asked for a two-argument constructor). An empty list is value-initialisation.
    if (!plain->tag().empty() && hasConstructors(plain->tag()) &&
        !(isAggregateClass(plain) && !in.items.empty())) {
        checkNotAbstract(plain, pos, "the temporary '" + plain->describe() + "{...}' would make");
        const Type *ilType = nullptr;
        if (!in.items.empty() && initializerListConstructor(plain, &ilType, &in) != nullptr) {
            std::vector<ExprPtr> args;
            args.push_back(initializerListExpr(ilType, in, pos));
            const Signature ctor = overload_.resolveOverload(constructorKey(plain->tag()), args, pos);
            noteBracedBuilt(in.pos, plain, ctor, false);
            return constructTemporary(plain, ctor, std::move(args), false, pos);
        }
        if (in.items.empty() || !onlyImplicitConstructors(plain->tag()) ||
            !hasMemberInitialiser(plain->tag())) {
            std::vector<ExprPtr> args;
            Signature ctor = listConstructor(plain, in, args, copyList, pos);
            const std::size_t written = args.size();
            applyDefaults(ctor, args, pos);
            if (ctor.access != Access::Public && !insideAccessOf(plain, ctor.access) &&
                !isFriendOf(plain))
                src_.fail(pos, "'" + plain->describe() + "' has no public constructor taking "
                               "these arguments - the one that matches is " +
                               (ctor.access == Access::Private ? "private" : "protected"));
            noteBracedBuilt(in.pos, plain, ctor, in.items.empty() && ctor.implicit);
            return constructTemporary(plain, ctor, std::move(args), in.items.empty() && ctor.implicit, pos, written);
        }
    }
    return aggregateTemporary(plain, in, pos);
}

// A braced initialiser as the arguments a constructor, or a scalar's or aggregate's initialisation,
// takes - what direct-list-initialisation of a member or base in a mem-initialiser hands on. `chosen` takes the
// std::initializer_list type where the list went to an initializer_list constructor.
std::vector<ExprPtr> Parser::bracedInitArguments(const Type *to, Init &in, std::size_t pos, const Type **chosen) {
    std::vector<ExprPtr> args;
    const Type *plain = to->unqualified();
    if (listWaits(plain)) {     // the binding chooses its constructor and checks each value (Templates::casesUnder)
        for (Init &item : in.items) {
            const bool one = !item.isList && static_cast<bool>(item.value);
            if (one) args.push_back(decay(std::move(item.value)));
            if (!one || !args.back()->syntax().valid()) throw SubstitutionFailure("a braced list in the braces of a class over the parameters");
            narrowWaits_[args.back()->syntax().v] = plain;
        }
        if (args.empty()) throw SubstitutionFailure("empty braces of a class over the parameters");
        return args;
    }
    if (plain->isStructOrUnion() && !plain->tag().empty() && hasConstructors(plain->tag()) &&
        !(isAggregateClass(plain) && !in.items.empty())) {
        const Type *ilType = nullptr;
        if (!in.items.empty() && initializerListConstructor(plain, &ilType, &in) != nullptr) {
            if (chosen != nullptr) *chosen = ilType;
            args.push_back(initializerListExpr(ilType, in, pos));
        } else {
            listConstructor(plain, in, args, false, pos);
        }
        return args;
    }
    if (!plain->isStructOrUnion() && in.items.empty()) return args;      // value-initialised, `: m()`
    args.push_back(listTemporaryFrom(to, in, false, pos));
    return args;
}

// The zero a value-initialisation stores, of a type `convert` carries to `to`: a null pointer constant for a
// pointer, 0.0 for a floating type, the enumeration's own zero for one - a scoped one takes no int (M1 L17).
ExprPtr Parser::zeroOf(const Type *to) {
    const Type *plain = to->unqualified();
    const bool floating = plain->isFloating();
    ExprPtr z(floating ? new Num(0.0L) : new Num(0LL));
    // A pattern's value of dependent type stands as a zero of that type: nothing reads the number.
    if (patternBody_ && dependentType(to)) {
        z->setType(to->isReference() ? to->referent() : to);
        return z;
    }
    z->setType(plain->isPointer() || plain->isNullPtr() ? types_.get(Kind::NullPtr)
               : floating ? types_.doubleType()
               : plain->isEnumeration() ? plain : types_.intType());
    return z;
}

ExprPtr Parser::listTemporary(const Type *to, std::size_t pos) {
    Init in = parseInitialiser();
    return listTemporaryFrom(to, in, false, pos);
}

// **The conversion function on `from` that answers something usable.** The
// mirror of the converting constructor: that one is a constructor of the
// *target*, this one a member of the *source*.
const Parser::Signature *Parser::conversionFunction(const Type *from,
                                                    const Type *to,
                                                    bool allowExplicit) {
    const Type *plain = from->unqualified();
    if (!plain->isStructOrUnion()) return nullptr;

    // **Walked over the signature table and not over a member list**, because there is no member
    // list: the table is keyed by `Class::name`, so a class's conversions cannot be asked for
    // without already knowing what they convert to.
    const Signature *best = nullptr;
    bool exact = false;
    for (const Type *c = plain; c != nullptr; c = c->base()) {
        for (std::size_t k = 0; k < lookup_.functions_.size(); k++) {
            const Signature &f = lookup_.functions_[k];
            if (f.owner != c->tag()) continue;
            if (!isConversionName(f.name) || !f.params.empty()) continue;
            if (f.isExplicit && !allowExplicit) continue;
            // [dcl.init]/17: `operator const int &()` answers the int it names - a reference to a scalar is read.
            const Type *gives = f.returns->isReference() && !f.returns->referent()->unqualified()->isStructOrUnion()
                                    ? f.returns->referent() : f.returns;
            if (to == nullptr) {
                if (!gives->unqualified()->isScalar()) continue;
                if (gives->isBool()) return &f;          // the one asked for
                if (best != nullptr && !exact) return nullptr;
                if (best == nullptr) best = &f;
                continue;
            }
            if (gives->unqualified() == to->unqualified()) {
                if (exact) return nullptr;               // two exact answers
                best = &f;
                exact = true;
                continue;
            }
            if (exact) continue;
            if (!gives->unqualified()->isScalar() || !to->isScalar()) continue;
            // [conv]: no standard conversion takes a pointer to a number other than bool, or a number
            // to a pointer - a lambda's function pointer is no `int` (M1, 2026-10-23).
            const bool givesPointer = gives->unqualified()->isPointer() || gives->unqualified()->isFunctionPointer();
            const bool toPointer = to->unqualified()->isPointer() || to->unqualified()->isFunctionPointer();
            if (givesPointer != toPointer && !to->unqualified()->isBool()) continue;
            if (best != nullptr) return nullptr;
            best = &f;
        }
    }
    return best;
}

// **The one conversion this class has to a number or a pointer**, or null when
// it has none or has more than one.
const Parser::Signature *Parser::soleNumericConversion(const Type *from) {
    const Type *plain = from->unqualified();
    if (!plain->isStructOrUnion()) return nullptr;
    const Signature *only = nullptr;
    for (const Type *c = plain; c != nullptr; c = c->base())
        for (std::size_t k = 0; k < lookup_.functions_.size(); k++) {
            const Signature &f = lookup_.functions_[k];
            if (f.owner != c->tag()) continue;
            if (!isConversionName(f.name) || !f.params.empty()) continue;
            if (!f.returns->unqualified()->isScalar()) continue;
            if (only != nullptr) return nullptr;
            only = &f;
        }
    return only;
}

// **A class where a number or a pointer is wanted**, converted by its own
// conversion function - a condition, `!`, `&&`, `||`, `?:`.
ExprPtr Parser::contextualScalar(ExprPtr e, std::size_t pos, const char *what, syntax::NodeId at) {
    if (dependentOperand(e->type(), false)) {     // a scoped enumeration is no truth value ([dcl.enum]/10): Typer::scopedCheck
        if (e->syntax().valid() && !atSwitchCondition()) scopedChecks_[e->syntax().v] = types_.get(Kind::Bool);
        return e;
    }
    if (e->type() != nullptr && e->type()->unqualified()->isStructOrUnion()) {
        if (const Signature *how = conversionFunction(e->type(), nullptr, true)) {
            const Type *object = e->type();
            const syntax::NodeId operand = at.valid() ? at : e->syntax();     // a condition's declaration: its `decl` node
            std::vector<ExprPtr> none;
            e = memberCallWith(std::move(e), object, how->name, pos,
                               std::move(none));
            noteConversionCall(operand, *e);
        }
    }
    requireScalar(*e, pos, what);
    // [conv.bool]: a member pointer is tested against its null, a data member's -1, which only the conversion to bool knows.
    if (e->type()->pointsToMember()) return convert(std::move(e), types_.get(Kind::Bool));
    return e;
}

// **[over.ics.user]: the constructor that could make `to` out of `from`.**
const Parser::Signature *Parser::convertingConstructor(const Type *to,
                                                       const Expr &from,
                                                       std::size_t pos, bool directInit) {
    const Type *plain = to->unqualified();
    if (!plain->isStructOrUnion()) return nullptr;
    std::vector<const Type *> one(1, from.type());
    tmpl_.instantiateConstructorTemplates(plain, one, pos);
    const std::vector<std::size_t> *set = lookup_.overloadsOf(constructorKey(plain->tag()));
    if (set == nullptr) return nullptr;

    // **Ranked, not counted**: once a constructor template has been instantiated for an int,
    // `W(const int &)` stands beside `W(const double &)` for a 2.5, and [over.match.best] picks.
    const Signature *found = nullptr;
    Rank foundRank = Rank::None;
    bool ambiguous = false;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &c = lookup_.functions_[(*set)[k]];
        // Direct-initialisation - a cast - may take an explicit one, [over.match.ctor].
        // [class.conv.ctor]/1: the parameters past the first may all have defaults.
        if ((c.isExplicit && !directInit) || c.params.empty() || overload_.leastArguments(c) > 1) continue;
        const Type *want = c.params[0];
        const Type *bare = want->isReference() ? want->pointee()->unqualified()
                                               : want->unqualified();
        if (bare == plain) continue;                 // the copy constructor
        const Rank r = overload_.rankArgument(overload_.ranked(from), want);
        if (r == Rank::None) continue;
        if (found == nullptr) { found = &c; foundRank = r; continue; }
        const std::vector<Rank> a(1, r), b(1, foundRank);
        if (overload_.betterCandidate(a, b, c, *found, false, false)) {
            found = &c; foundRank = r; ambiguous = false;
        } else if (!overload_.betterCandidate(b, a, *found, c, false, false)) {
            ambiguous = true;
        }
    }
    return ambiguous ? nullptr : found;
}

// What built a converted temporary of `plain` from node `at`, for the SSA lowering; two answers for one node leave neither (M3b.2).
void Parser::noteConvertedBuilt(syntax::NodeId at, const Type *plain, const Signature &ctor) {
    if (!at.valid()) return;
    std::vector<const Type *> full(1, types_.pointerTo(plain));
    full.insert(full.end(), ctor.params.begin(), ctor.params.end());
    const TemporaryBuilt b = { ctor.symbol, types_.functionType(types_.get(Kind::Void), full, false), false };
    const std::unordered_map<std::uint32_t, TemporaryBuilt>::iterator had = convertedBuilt_.find(at.v);
    if (had == convertedBuilt_.end()) convertedBuilt_[at.v] = b;
    else if (had->second.symbol != b.symbol || had->second.signature != b.signature) had->second.symbol.clear();
}

// **The conversion an argument needs to become the parameter's class**, or
// null where none is needed or possible.
ExprPtr Parser::userConversion(const Type *param, ExprPtr &arg, std::size_t pos) {
    const Type *want = param->isReference() ? param->pointee() : param;
    const Type *plain = want->unqualified();
    if (!plain->isStructOrUnion()) return nullptr;
    // A `const T &` or a `T &&` binds the temporary this makes, [dcl.init.ref]/5; a `T &` binds none.
    if (param->isReference() && !want->isConst() && !param->isRValueReference()) return nullptr;
    if (arg->type() == nullptr) return nullptr;
    if (arg->type()->unqualified() == plain) return nullptr;
    // Reference-related classes bind directly or not at all, [dcl.init.ref]/5 - no temporary for a `T &&`.
    if (param->isRValueReference() && !want->isConst() && arg->type()->unqualified()->isStructOrUnion() &&
        accessibleBaseOffset(arg->type(), plain) > -1)
        return nullptr;

    const Signature *ctor = convertingConstructor(plain, *arg, pos);
    // **The other half of [over.ics.user]: a conversion function on the
    // argument's own class.** `take(const B &)` given an A with `operator B()`
    // was refused as no viable function. Copy-initialisation, so never explicit.
    if (ctor == nullptr) {
        if (!arg->type()->unqualified()->isStructOrUnion()) return nullptr;
        const Signature *how = conversionFunction(arg->type(), plain, false);
        if (how == nullptr) return nullptr;
        const Type *from = arg->type();
        const syntax::NodeId operand = arg->syntax();
        std::vector<ExprPtr> none;
        ExprPtr got = memberCallWith(std::move(arg), from, how->name, pos,
                                     std::move(none));
        noteConversionCall(operand, *got);
        return got;
    }
    markUsed(ctor);
    noteConvertedBuilt(arg->syntax(), plain, *ctor);

    const Signature chosen = *ctor;     // applyDefaults may grow the table under the pointer
    const syntax::NodeId operand = arg->syntax();
    std::vector<ExprPtr> one;
    one.push_back(std::move(arg));
    applyDefaults(chosen, one, pos);
    noteEntryDefaults("$conv:" + std::to_string(operand.v), one, 1);     // by the value's node, for the lowering
    return constructTemporary(plain, chosen, std::move(one), false, pos);
}

// Whether any constructor of `cls` takes these arguments as they stand - the
// count and rank checks resolveOverload makes, without its refusal.
bool Parser::constructorViable(const Type *cls, const std::vector<ExprPtr> &args,
                               std::size_t pos) {
    tmpl_.instantiateConstructorTemplates(cls->unqualified(), args, pos);
    const std::vector<std::size_t> *set =
        lookup_.overloadsOf(constructorKey(cls->unqualified()->tag()));
    for (std::size_t k = 0; set != nullptr && k < set->size(); k++) {
        const Signature &f = lookup_.functions_[(*set)[k]];
        if (f.variadic ? args.size() < overload_.leastArguments(f)
                       : (args.size() > f.params.size() ||
                          args.size() < overload_.leastArguments(f))) continue;
        bool ok = true;
        for (std::size_t i = 0; i < args.size() && ok && i < f.params.size(); i++)
            if (overload_.rankArgument(overload_.ranked(*args[i]), f.params[i]) == Rank::None) ok = false;
        if (ok) return true;
    }
    return false;
}

// **[over.match.copy]/1: direct-initialising a T from one argument of another
// class considers that class's conversion functions to T, the explicit ones
// included** - `CMatrix<3>(v)` reaching `explicit operator CMatrix<3, 3>()`.
bool Parser::convertThroughConversionFunction(std::vector<ExprPtr> &args,
                                              const Type *cls, bool directInit,
                                              std::size_t pos) {
    if (args.size() != 1 || args[0]->type() == nullptr) return false;
    const Type *plain = cls->unqualified();
    const Type *from = args[0]->type();
    if (!from->unqualified()->isStructOrUnion() || from->unqualified() == plain)
        return false;
    if (publicBaseOffset(from, plain) > -1) return false;
    if (constructorViable(plain, args, pos)) return false;
    const Signature *how = conversionFunction(from, plain, directInit);
    if (how == nullptr) return false;
    const syntax::NodeId operand = args[0]->syntax();
    std::vector<ExprPtr> none;
    args[0] = memberCallWith(std::move(args[0]), from, how->name, pos,
                             std::move(none));
    noteConversionCall(operand, *args[0]);
    return true;
}

// **A temporary an arm of a `?:` made belongs to that arm.** The other arm did
// not build it, so nothing may destroy it - and a guard set at the end of the
// arm says so, being reached only if the arm ran.
ExprPtr Parser::markArmTemporaries(ExprPtr arm, std::size_t from,
                                   std::size_t to) {
    for (std::size_t k = from; k < to && k < pendingTemps_.size(); k++) {
        if (pendingTemps_[k].flag != 0) continue;
        if (destructorOf(pendingTemps_[k].type) == nullptr) continue;
        pendingTemps_[k].flag = guardFlag();
        arm = typedAs(make_owned<Comma>(std::move(arm), setGuard(pendingTemps_[k].flag, 1)), types_.intType());
    }
    return arm;
}

// **The right operand of `&&` or `||` may not run at all**, and a temporary it
// would have built must not be destroyed when it did not.
ExprPtr Parser::markSkippableTemporaries(ExprPtr operand, std::size_t from,
                                         std::size_t to) {
    std::vector<std::size_t> needed;
    for (std::size_t k = from; k < to && k < pendingTemps_.size(); k++)
        if (pendingTemps_[k].flag == 0 &&
            destructorOf(pendingTemps_[k].type) != nullptr)
            needed.push_back(k);
    if (needed.empty()) return operand;

    const Type *vt = operand->type();
    const int slot = allocateFrameSlot(vt);
    ExprPtr into(Var::local("$sc", slot));
    into->setType(vt);
    ExprPtr chain(new Assign(std::move(into), std::move(operand)));
    chain->setType(vt);
    for (std::size_t i = 0; i < needed.size(); i++) {
        pendingTemps_[needed[i]].flag = guardFlag();
        chain = typedAs(make_owned<Comma>(std::move(chain), setGuard(pendingTemps_[needed[i]].flag, 1)), types_.intType());
    }
    ExprPtr back(Var::local("$sc", slot));
    back->setType(vt);
    return typedAs(make_owned<Comma>(std::move(chain), std::move(back)), vt);
}

// **Copy-initialise `cls` into a slot the caller owns**, as one expression of
// type int - the copy constructor where there is one, the bytes where the copy
// is trivial, which are the two answers a declaration gives.
ExprPtr Parser::buildInto(const Type *cls, int slot, ExprPtr value, int guard,
                          std::size_t pos, syntax::NodeId arm) {
    const Type *ptr = types_.pointerTo(cls);
    if (ExprPtr made = userConversion(cls, value, pos)) { value = std::move(made); arm = syntax::NodeId(); }

    ExprPtr built;
    const Signature *cc = classes_.copyConstructorOf(cls);
    const Signature *mv = classes_.moveConstructorOf(cls);
    const Signature *use = (!isLvalue(*value) && mv != nullptr) ? mv : cc;
    if (use != nullptr) {
        markUsed(use);
        // The arm's copy into the result, for the SSA lowering: the record a by-value argument's copy has (M3b.5).
        std::vector<const Type *> full(1, ptr);
        full.push_back(use->params[0]);
        noteArgumentCopy(arm, cls, use->symbol, types_.functionType(types_.get(Kind::Void), full, false), false);
        ExprPtr where(Var::local("$cond", slot));
        where->setType(cls);
        ExprPtr at(new Unary('&', std::move(where)));
        at->setType(ptr);
        std::vector<ExprPtr> args;
        args.push_back(std::move(at));
        args.push_back(std::move(value));
        std::vector<const Type *> params;
        params.push_back(ptr);
        params.push_back(use->params[0]);
        built = completeCall(cls->tag(), use->symbol, nullptr,
                             types_.get(Kind::Void), params, false, pos,
                             std::move(args));
    } else {
        ExprPtr where(Var::local("$cond", slot));
        where->setType(cls);
        built.reset(new Assign(std::move(where), std::move(value)));
        built->setType(cls);
    }

    ExprPtr mark;
    if (guard != 0) mark.reset(new Comma(std::move(built), setGuard(guard, 1)));
    else {
        ExprPtr zero(new Num(0LL));
        zero->setType(types_.intType());
        mark.reset(new Comma(std::move(built), std::move(zero)));
    }
    mark->setType(types_.intType());
    return mark;
}

// Whether a temporary of the full expression being read lives at `slot`.
bool Parser::pendingTemporaryAt(int slot) const {
    for (std::size_t i = 0; i < pendingTemps_.size(); i++)
        if (pendingTemps_[i].slot == slot) return true;
    return false;
}

// [class.copy]/31-32: the constructor an elided return would call must be there to call - not deleted, and accessible here.
// `lvalue`: a named local, tried as an rvalue first and then as itself, which alone may take a `Y(Y &)`.
void Parser::checkReturnCopy(const Type *cls, bool fromConst, bool lvalue, std::size_t pos) const {
    const Signature *use = fromConst ? nullptr : classes_.moveConstructorOf(cls);
    bool converts = false;     // `Y(R)` by an `operator R()`, or a constructor template: another way in
    const std::vector<std::size_t> *const set = lookup_.overloadsOf(constructorKey(cls->tag()));
    for (std::size_t i = 0; use == nullptr && set != nullptr && i < set->size(); i++) {
        const Signature &f = lookup_.functions_[(*set)[i]];
        if (f.params.empty() || f.fromTemplate) { converts = converts || f.fromTemplate; continue; }
        const Type *const p = f.params[0];
        if (p->isReference() && !p->isRValueReference() && p->referent()->unqualified() == cls && p->referent()->isConst()) use = &f;
    }
    if (use == nullptr) {
        const Signature *const only = classes_.copyConstructorOf(cls);     // `Y(Y &)`, or none: a class with neither is asked below
        for (const Signature &f : lookup_.functions_) converts = converts || (f.owner == cls->tag() && isConversionName(f.name));
        if (only == nullptr || converts || tmpl_.memberTemplates_.count(constructorKey(cls->tag())) != 0 ||
            tmpl_.memberTemplates_.count(cls->tag() + "::" + localOf(cls->tag())) != 0) return;
        if (!lvalue || fromConst)
            src_.fail(pos, "'" + cls->describe() + "' cannot be returned by value from here - its copy constructor takes a "
                           "'" + only->params[0]->describe() + "', which binds no temporary, and it is asked though the copy is elided");
        use = only;
    }
    if (use->deleted)
        src_.fail(pos, "'" + cls->describe() + "' cannot be returned by value from here - the copy or move constructor "
                       "'return' chooses is deleted, and it is asked though the copy is elided");
    if (use->access != Access::Public && !insideAccessOf(cls, use->access) && !isFriendOf(cls))
        src_.fail(pos, "'" + cls->describe() + "' cannot be returned by value from here - the copy or move constructor "
                       "'return' chooses is " + (use->access == Access::Private ? "private" : "protected"));
}

// **`return value;` for a class with a copy or move constructor of its own**: the caller's object is
// constructed through the hidden pointer from the value, a local or parameter as an rvalue first -
// [class.copy]/32 - and the value is destroyed as any object, its address never having been handed out.
ExprPtr Parser::buildReturned(ExprPtr value, std::size_t pos, bool *named) {
    const Type *cls = returnType_->unqualified();
    const Type *ptr = types_.pointerTo(cls);
    // [class.copy]/31-32: the constructor is selected, rvalue first, and checked though the copy is elided.
    {
        const Signature *mc = classes_.moveConstructorOf(cls);
        const Signature *sel = mc != nullptr ? mc : classes_.copyConstructorOf(cls);
        if (sel != nullptr && sel->isExplicit)
            src_.fail(pos, "'" + returnType_->describe() + "' has an 'explicit' " + (sel == mc ? "move" : "copy") +
                           " constructor, so it cannot be returned by value - 'return' copy-initialises the "
                           "caller's object, and that may not pick an explicit constructor even where the "
                           "copy is elided");
    }
    {
        Expr *operand = value.get();
        bool viaDeref = false;
        if (Unary *u = dynamic_cast<Unary *>(operand))
            if (u->op() == '*') { operand = const_cast<Expr *>(&u->operand()); viaDeref = true; }
        if (const Var *v = dynamic_cast<const Var *>(operand)) {
            // The named return value is in the caller's storage already, and is not destroyed here.
            if (viaDeref && v->isLocal() && v->offset() == sretSlot_) { checkReturnCopy(cls, value->type()->isConst(), true, pos); *named = true; pendingReturnBuilt_.form = 1; return value; }
            if (v->isLocal())
                if (const Local *l = lookup_.findLocal(v->name()))
                    if (viaDeref ? (l->isParameter && l->byValueByAddress) : !l->type->isReference())
                        value->setXvalue();
        }
    }
    // **The object made only to be returned is made where it goes** - [class.copy]/31's elision, as clang takes it.
    // `return f();` hands f this function's own hidden pointer; `return T(...);` points T's constructor at it.
    if (Call *c = producingCall(value.get()))
        if (c->resultSlot() != 0 && c->type()->unqualified() == cls && abi_.returnsIndirectly(*cls, target_, c->hasThis()) &&
            pendingTemporaryAt(c->resultSlot())) {
            checkReturnCopy(cls, false, false, pos);
            claimCallResult(*c, sretSlot_);
            c->setResultIndirect(true);
            noteCallSlots(*c);
            pendingReturnBuilt_.form = 2;
            return value;
        }
    if (Unary *deref = dynamic_cast<Unary *>(value.get()))
        if (deref->op() == '*')
            if (Comma *both = dynamic_cast<Comma *>(deref->operandSlot().get())) {
                const Unary *at = dynamic_cast<const Unary *>(&both->right());
                const Var *tmp = at != nullptr && at->op() == '&' ? dynamic_cast<const Var *>(&at->operand()) : nullptr;
                Temporary made;
                for (std::size_t i = 0; tmp != nullptr && tmp->isLocal() && i < pendingTemps_.size(); i++)
                    if (pendingTemps_[i].slot == tmp->offset()) made = pendingTemps_[i];
                if (made.plain) {
                    checkReturnCopy(cls, false, false, pos);
                    releaseTemporary(*value);
                    pendingReturnBuilt_.form = 3;
                    // `return {}` by a constructor of defaults: they go under "$ret:" for the SSA lowering (M3b.7).
                    const std::unordered_map<int, syntax::NodeId>::const_iterator d = temporaryDefaults_.find(made.slot);
                    if (!pendingReturnEmpty_.empty() && !memberTemplateInst_ && d != temporaryDefaults_.end() && d->second.valid()) {
                        std::vector<syntax::NodeId> parts;
                        for (std::uint32_t i = 0; i < syntaxTree_.node(d->second).count; i++)
                            parts.push_back(syntaxTree_.child(d->second, i));
                        memberDefaults_[currentFunction_ + "|^" + pendingReturnEmpty_] =
                            syntaxTree_.add(syntax::Kind::MemInit, pendingReturnEmpty_, syntaxTree_.node(parts[0]).loc, parts);
                    }
                    if (made.builtBy != 0 && resolvedTable_[made.builtBy].what == Resolved::Call) {
                        pendingReturnBuilt_.symbol = resolvedTable_[made.builtBy].symbol;
                        pendingReturnBuilt_.signature = resolvedTable_[made.builtBy].type;
                    }
                    return value;
                }
                if (tmp != nullptr && lookup_.findLocal(tmp->name()) == nullptr && value->type()->unqualified() == cls)
                    checkReturnCopy(cls, false, false, pos);     // a temporary not pending: its class has no destructor
            }
    // A const one binds no `T &&`, so [class.copy]/32's first try fails and the copy is taken.
    const Signature *mv = classes_.moveConstructorOf(cls);
    const bool movable = !isLvalue(*value) && !value->type()->isConst() && mv != nullptr;
    const Signature *use = movable ? mv : classes_.copyConstructorOf(cls);
    if (use == nullptr || use->deleted)
        src_.fail(pos, "'" + returnType_->describe() + "' cannot be returned by value from here - "
                       "'return' copy-initialises the caller's object, and this one has no usable copy or "
                       "move constructor for it");
    if (use->isExplicit)
        src_.fail(pos, "'" + returnType_->describe() + "' has an 'explicit' " +
                       (use == mv ? "move" : "copy") + " constructor, so it cannot be returned by value - "
                       "'return' copy-initialises the caller's object, and that may not pick an "
                       "explicit constructor even where the copy is elided");
    if (use->access != Access::Public && !insideAccessOf(cls, use->access) && !isFriendOf(cls))
        src_.fail(pos, "'" + cls->describe() + "' cannot be returned by value from here - the copy or move constructor "
                       "'return' chooses is " + (use->access == Access::Private ? "private" : "protected"));
    markUsed(use);
    ExprPtr held(Var::local(".sret", sretSlot_));
    held->setType(ptr);
    std::vector<ExprPtr> args;
    args.push_back(std::move(held));
    args.push_back(std::move(value));
    std::vector<const Type *> params;
    params.push_back(ptr);
    params.push_back(use->params[0]);
    ExprPtr built = completeCall(cls->tag(), use->symbol, nullptr, types_.get(Kind::Void), params,
                                 false, pos, std::move(args), true);
    if (built->resolved() != 0 && resolvedTable_[built->resolved()].what == Resolved::Call) {
        pendingReturnBuilt_.form = 4;
        pendingReturnBuilt_.symbol = use->symbol;
        pendingReturnBuilt_.signature = resolvedTable_[built->resolved()].type;
    }
    ExprPtr again(Var::local(".sret", sretSlot_));
    again->setType(ptr);
    ExprPtr both(make_owned<Comma>(std::move(built), std::move(again)));
    both->setType(ptr);
    ExprPtr at(make_owned<Unary>('*', std::move(both)));
    at->setType(returnType_);
    return at;
}

// **A temporary of `plain`, built by `ctor`, from arguments already parsed.**
ExprPtr Parser::constructTemporary(const Type *plain, const Signature &ctor,
                                   std::vector<ExprPtr> args, bool zeroFirst,
                                   std::size_t pos, std::size_t written) {
    applyDefaults(ctor, args, pos);
    const int slot = allocateFrameSlot(plain);
    // [dcl.fct.default]/9: the arguments past `written` are defaults - their syntax kept for the temporary's node.
    temporaryDefaults_[slot] = syntax::NodeId();
    if (written < args.size() && !memberTemplateInst_) {
        const std::vector<syntax::NodeId> made = defaultNodes(args, written);
        if (!made.empty()) temporaryDefaults_[slot] = syntaxTree_.add(syntax::Kind::MemInit, "$tmp", syntaxTree_.node(made[0]).loc, made);
    }
    int guard = 0;
    if (destructorOf(plain) != nullptr) {
        guard = guardFlag();
        pendingTemps_.push_back(Temporary{ slot, plain, guard });
    }

    const Type *ptr = types_.pointerTo(plain);
    ExprPtr obj(Var::local("$tmp", slot));
    obj->setType(plain);
    ExprPtr addr(new Unary('&', std::move(obj)));
    addr->setType(ptr);

    std::vector<ExprPtr> all;
    all.push_back(std::move(addr));
    for (std::size_t i = 0; i < args.size(); i++) all.push_back(std::move(args[i]));
    std::vector<const Type *> full;
    full.push_back(ptr);
    for (std::size_t i = 0; i < ctor.params.size(); i++) full.push_back(ctor.params[i]);

    ExprPtr call = completeCall(plain->tag(), ctor.symbol, nullptr,
                                types_.get(Kind::Void), full, false, pos,
                                std::move(all));
    const std::uint32_t builtBy = call->resolved();
    bool zeroed = false;
    if (zeroFirst) {
        ExprPtr fresh(Var::local("$tmp", slot));
        fresh->setType(plain);
        if (ExprPtr chain = zeroChain(*fresh, plain)) {
            call = typedAs(make_owned<Comma>(std::move(chain), std::move(call)), types_.get(Kind::Void));
            zeroed = true;
        }
    }
    for (std::size_t i = 0; i < pendingTemps_.size(); i++)
        if (pendingTemps_[i].slot == slot) { pendingTemps_[i].builtBy = builtBy; pendingTemps_[i].plain = !zeroed; }

    // The object exists from the moment its constructor returns, and a cleanup
    // pad may run at any point after that - so the flag is set here rather
    // than the pad assuming the whole statement built everything it will.
    if (guard != 0) {
        call = typedAs(make_owned<Comma>(std::move(call), setGuard(guard, 1)), types_.intType());
    }

    // **A dereference of a pointer, not the object beside a comma.** `isGlvalue`
    // gives a comma its right operand's value category, so the parser would let
    // anyone take its address and no backend can. `*(ctor(&tmp), &tmp)` they know.
    ExprPtr again(Var::local("$tmp", slot));
    again->setType(plain);
    ExprPtr at(new Unary('&', std::move(again)));
    at->setType(ptr);
    ExprPtr both(new Comma(std::move(call), std::move(at)));
    both->setType(ptr);
    ExprPtr made(new Unary('*', std::move(both)));
    made->setType(plain);
    // **What `T(...)` makes is about to expire, and the marker is how the rest of
    // the compiler is told.** The lowering reads as an ordinary lvalue, so without
    // it a temporary passed by value reached for the copy constructor.
    made->setXvalue();
    made->setDeclCategory(Expr::Category::Prvalue);
    return made;
}

// R5: the "$tmp" group of the defaults a made body's `T()` leaves to `ctor`, and in `slots` the temporaries constructTemporary lays.
syntax::NodeId Parser::temporaryDefaultsRead(const Type *cls, const Signature &ctor, std::size_t pos, std::vector<const Type *> *slots) {
    // A program of their own, as a pattern's read has: a string's label is each made body's own (Parser::madeString).
    Program own;
    Program *const into = current_, *const unit = unit_;
    if (into != nullptr) own.module.data.dialect = into->module.data.dialect;
    if (unit_ == nullptr) unit_ = into;
    current_ = &own;
    const FrameSave frame = openFrame();
    std::vector<FrameEvent> steps, *const outerLog = frameLog_;
    frameLog_ = &steps;
    std::vector<Temporary> temps;
    temps.swap(pendingTemps_);
    const std::size_t guards = guardSlots_.size(), alive = alive_.size();
    const int align = frameAlign_;
    const bool pattern = patternBody_, inst = memberTemplateInst_;
    patternBody_ = memberTemplateInst_ = false;
    const Type *plain = cls->unqualified();
    constructTemporary(plain, ctor, {}, false, pos, 0);
    const FrameEvent *tmp = nullptr;
    for (const FrameEvent &e : steps) if (e.kind == 'a' && e.type == plain) tmp = &e;
    const std::unordered_map<int, syntax::NodeId>::const_iterator d = tmp != nullptr ? temporaryDefaults_.find(tmp->offset) : temporaryDefaults_.end();
    const syntax::NodeId group = d != temporaryDefaults_.end() ? d->second : syntax::NodeId();
    if (group.valid())
        for (std::uint32_t i = syntaxTree_.node(group).count; i-- > 0;) defaultGroups_.erase(syntaxTree_.child(group, i).v);
    for (const FrameEvent &e : steps) if (e.kind == 'a') slots->push_back(e.type);
    patternBody_ = pattern, memberTemplateInst_ = inst;
    frameAlign_ = align;
    alive_.erase(alive_.begin() + static_cast<std::ptrdiff_t>(alive), alive_.end());
    guardSlots_.resize(guards);
    pendingTemps_.swap(temps);
    frameLog_ = outerLog;
    closeFrame(frame);
    current_ = into, unit_ = unit;
    return group;
}

// ---------------------------------------------------------------- new and delete
// **The four operator functions are called by name**, measured at -O0.
ExprPtr Parser::dynamicCastToVoid(ExprPtr v, const Type *to) {
    pendingDynCast_ = DynCastFacts{ std::string(), std::string(), 3 };
    // **The Microsoft ABI keeps no offset-to-top, and does not do this
    // inline.**
    if (target_.microsoftNames()) {
        const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
        const int msSlot = allocateFrameSlot(voidPtr);
        const std::string msTemp = ".dyv" + std::to_string(newTemps_++);
        ExprPtr keep(Var::local(msTemp, msSlot));
        keep->setType(voidPtr);
        ExprPtr asVoid(new Cast(voidPtr, std::move(v)));
        asVoid->setType(voidPtr);
        ExprPtr store(new Assign(std::move(keep), std::move(asVoid)));
        store->setType(voidPtr);

        std::vector<ExprPtr> args;
        ExprPtr object(Var::local(msTemp, msSlot));
        object->setType(voidPtr);
        args.push_back(std::move(object));
        ExprPtr asked = runtimeCall("__RTCastToVoid", to, std::move(args));

        // The same null guard the pointer form uses. The runtime is documented
        // to answer null for null, but that is the half of this that clang did
        // not have to tell us, so it is not leaned on.
        ExprPtr noneMs(new Num(0LL));
        noneMs->setType(to);
        ExprPtr testMs(Var::local(msTemp, msSlot));
        testMs->setType(voidPtr);
        ExprPtr pickMs(new Conditional(std::move(testMs), std::move(asked),
                                       std::move(noneMs)));
        pickMs->setType(to);
        ExprPtr allMs(new Comma(std::move(store), std::move(pickMs)));
        allMs->setType(to);
        return allMs;
    }

    const Type *charPtr = types_.pointerTo(types_.get(Kind::Char));
    const Type *offsetType = ptrdiffType();
    const long long word = charPtr->size(target_);

    // The operand is read three times - tested, dereferenced for its vptr, and
    // added to - and it is any expression, so it goes into a slot first.
    const int slot = allocateFrameSlot(charPtr);
    const std::string temp = ".dyv" + std::to_string(newTemps_++);
    ExprPtr held(Var::local(temp, slot));
    held->setType(charPtr);
    ExprPtr asChar(new Cast(charPtr, std::move(v)));
    asChar->setType(charPtr);
    ExprPtr save(new Assign(std::move(held), std::move(asChar)));
    save->setType(charPtr);

    // `*(char **)p` - the vtable pointer.
    ExprPtr obj(Var::local(temp, slot));
    obj->setType(charPtr);
    ExprPtr asTable(new Cast(types_.pointerTo(charPtr), std::move(obj)));
    asTable->setType(types_.pointerTo(charPtr));
    ExprPtr vptr(new Unary('*', std::move(asTable)));
    vptr->setType(charPtr);

    // Two words in front of it, read as a signed offset. A raw `Binary` on a
    // pointer adds bytes - `pointerAdd` is what scales, and it is not used here
    // for exactly that reason.
    ExprPtr back(new Num(-2 * word));
    back->setType(offsetType);
    ExprPtr at(new Binary(BinOp::Add, std::move(vptr), std::move(back)));
    at->setType(charPtr);
    ExprPtr asOffset(new Cast(types_.pointerTo(offsetType), std::move(at)));
    asOffset->setType(types_.pointerTo(offsetType));
    ExprPtr offset(new Unary('*', std::move(asOffset)));
    offset->setType(offsetType);

    ExprPtr base(Var::local(temp, slot));
    base->setType(charPtr);
    ExprPtr moved(new Binary(BinOp::Add, std::move(base), std::move(offset)));
    moved->setType(charPtr);
    ExprPtr complete(new Cast(to, std::move(moved)));
    complete->setType(to);

    ExprPtr none(new Num(0LL));
    none->setType(to);
    ExprPtr test(Var::local(temp, slot));
    test->setType(charPtr);
    ExprPtr chosen(new Conditional(std::move(test), std::move(complete),
                                   std::move(none)));
    chosen->setType(to);
    ExprPtr whole(new Comma(std::move(save), std::move(chosen)));
    whole->setType(to);
    return whole;
}

ExprPtr Parser::dynamicCast(std::size_t pos) {
    const Type *to = namedCastType("dynamic_cast", pos);
    expect("(");
    ExprPtr v = expr();
    expect(")");

    if (patternBody_ && to->isPointer() && (dependentType(to) || dependentOperand(v->type()))) {
        const std::string held = ".dyn";
        logFrame('a', types_.pointerTo(types_.get(Kind::Void)), 0, frameSize_, 0, &held);     // the slot below, where the binding asks the runtime
        pendingDynTo_ = to;
        v = zeroOf(to);
        v->setType(to);
        return v;
    }
    if (to->isReference()) return dynamicCastReference(std::move(v), to, pos);
    return dynamicCastFrom(std::move(v), to, pos);
}

// [expr.dynamic.cast]/9: the pointer form on the operand's address, a null answer
// being `__cxa_bad_cast()` - the ABI's routine that throws std::bad_cast, as clang calls.
ExprPtr Parser::dynamicCastReference(ExprPtr v, const Type *to, std::size_t pos) {
    if (to->isRValueReference())
        src_.fail(pos, "'dynamic_cast' to an rvalue reference is not supported yet - the "
                       "lvalue reference form works");
    if (target_.microsoftNames())
        src_.fail(pos, "'dynamic_cast' to a reference is not supported yet on x86_64-windows - "
                       "a failed one throws 'std::bad_cast', a class this target does not throw "
                       "or catch yet; the pointer form works and answers with a null");
    const Type *referent = to->referent();
    if (!isGlvalue(*v) || !v->type()->unqualified()->isStructOrUnion())
        src_.fail(pos, "'dynamic_cast<" + to->describe() + ">' needs an object of a class to "
                       "ask about, and this is '" + v->type()->describe() + "'");
    const Type *ptr = types_.pointerTo(referent);
    const Type *object = v->type();
    ExprPtr addr(new Unary('&', std::move(v)));
    addr->setType(types_.pointerTo(object));
    ExprPtr answer = dynamicCastFrom(std::move(addr), ptr, pos);
    const int slot = allocateFrameSlot(ptr);
    const std::string temp = ".dynref" + std::to_string(newTemps_++);
    ExprPtr held(Var::local(temp, slot));
    held->setType(ptr);
    ExprPtr save(new Assign(std::move(held), std::move(answer)));
    save->setType(ptr);
    ExprPtr test(Var::local(temp, slot));
    test->setType(ptr);
    ExprPtr one(new Num(1LL));
    one->setType(types_.intType());
    ExprPtr fail = runtimeCall("__cxa_bad_cast", types_.get(Kind::Void), std::vector<ExprPtr>());
    ExprPtr alsoOne(new Num(1LL));
    alsoOne->setType(types_.intType());
    ExprPtr failed(new Comma(std::move(fail), std::move(alsoOne)));
    failed->setType(types_.intType());
    ExprPtr check(new Conditional(std::move(test), std::move(one), std::move(failed)));
    check->setType(types_.intType());
    ExprPtr first(new Comma(std::move(save), std::move(check)));
    first->setType(types_.intType());
    ExprPtr again(Var::local(temp, slot));
    again->setType(ptr);
    ExprPtr both(new Comma(std::move(first), std::move(again)));
    both->setType(ptr);
    ExprPtr obj(new Unary('*', std::move(both)));
    obj->setType(referent);
    return obj;
}

std::string Parser::classInfoSymbol(const Type *cls, std::size_t pos) {
    if (!target_.microsoftNames()) return classes_.emitClassTypeInfo(cls, cls->tag(), pos);
    MicrosoftRtti names;
    std::string why;
    return cls->bases().size() <= 1 && microsoftClassRttiNames(cls, &names, &why) ? names.descriptor : std::string();
}

ExprPtr Parser::dynamicCastFrom(ExprPtr v, const Type *to, std::size_t pos) {
    // **[expr.dynamic.cast]/7: `void *` is the other target, and it asks a different question.**
    const bool toVoid = to->isPointer() && to->pointee()->unqualified()->isVoid();

    if (!toVoid &&
        (!to->isPointer() || !to->pointee()->unqualified()->isStructOrUnion()))
        src_.fail(pos, "'dynamic_cast' casts to a pointer to a class or to "
                       "'void *', and '" + to->describe() + "' is neither");

    const Type *from = v->type();
    if (!from->isPointer() || !from->pointee()->unqualified()->isStructOrUnion())
        src_.fail(pos, "'dynamic_cast' needs a pointer to a class to ask about, "
                       "and this is '" + from->describe() + "'");

    const Type *source = from->pointee()->unqualified();
    // **[expr.dynamic.cast]/5: an upcast is not a question**, and asks no polymorphism.
    if (!toVoid && publicBaseOffset(source, to->pointee()->unqualified()) >= 0) {
        pendingDynCast_ = DynCastFacts{ std::string(), std::string(), 2 };
        return convert(std::move(v), to);
    }
    // [expr.dynamic.cast]/6: otherwise the operand's class must be polymorphic, because
    // the answer is read out of the vtable and a class without one has nothing
    // to read.
    if (!source->polymorphic())
        src_.fail(pos, "'" + source->describe() + "' has no virtual function, "
                       "so an object of it carries nothing that says what it "
                       "really is - 'dynamic_cast' has nothing to ask");
    if (toVoid) return dynamicCastToVoid(std::move(v), to);

    const Type *target = to->pointee()->unqualified();

    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));

    // The operand is wanted twice - once to test against null and once to hand
    // to the runtime - and it is any expression, so it goes into a slot and
    // both readers use that.
    const int slot = allocateFrameSlot(voidPtr);
    const std::string temp = ".dyn" + std::to_string(newTemps_++);
    ExprPtr held(Var::local(temp, slot));
    held->setType(voidPtr);
    ExprPtr save(new Assign(std::move(held), std::move(v)));
    save->setType(voidPtr);

    const bool ms = target_.microsoftNames();

    // **The name of the object that describes a class, on whichever ABI.**
    auto describe = [&](const Type *cls) {
        const std::string sym = classInfoSymbol(cls, pos);
        // Itanium writes __vmi_class_type_info for any class; Microsoft's hierarchy is one base deep here.
        if (sym.empty())
            src_.fail(pos, "'dynamic_cast' with '" + cls->describe() + "', which has more than "
                           "one base, is not supported yet on x86_64-windows - its RTTI hierarchy "
                           "would carry every base's displacement and the multiple-inheritance "
                           "flag; a single base works there, and every shape on the other targets");
        return sym;
    };

    auto typeInfoAddress = [&](const std::string &sym) {
        Var *ti = Var::global(sym);
        ti->setSymbol(sym);
        ExprPtr ref(ti);
        ref->setType(types_.get(Kind::Char));
        return typedAs(make_owned<Unary>('&', std::move(ref)), voidPtr);
    };

    const std::string sourceName = describe(source);
    const std::string targetName = describe(target);
    pendingDynCast_ = DynCastFacts{ sourceName, targetName, 1 };

    std::vector<ExprPtr> args;
    ExprPtr object(Var::local(temp, slot));
    object->setType(voidPtr);
    args.push_back(std::move(object));

    // **The two runtimes take their arguments in a different order and a
    // different number**, which is the whole of the difference at the call.
    if (ms) {
        args.push_back(typedAs(make_owned<Num>(0LL), types_.get(Kind::Int)));
    }
    args.push_back(typeInfoAddress(sourceName));
    args.push_back(typeInfoAddress(targetName));
    if (ms) {
        args.push_back(typedAs(make_owned<Num>(0LL), types_.get(Kind::Int)));
    } else {
        args.push_back(typedAs(make_owned<Num>(-1LL), types_.get(Kind::LongLong)));
    }

    ExprPtr asked = runtimeCall(ms ? "__RTDynamicCast" : "__dynamic_cast",
                                to, std::move(args));

    ExprPtr none(new Num(0LL));
    none->setType(to);
    ExprPtr test(Var::local(temp, slot));
    test->setType(voidPtr);
    ExprPtr chosen(new Conditional(std::move(test), std::move(asked),
                                   std::move(none)));
    chosen->setType(to);

    return typedAs(make_owned<Comma>(std::move(save), std::move(chosen)), to);
}

ExprPtr Parser::runtimeCall(const char *symbol, const Type *returns,
                            std::vector<ExprPtr> args) {
    std::vector<int> argSlots(args.size(), 0);
    const int named = static_cast<int>(argSlots.size());    // read before the move: cl builds the last argument first
    Call *call = new Call(symbol, nullptr, std::move(args), false, 0, named,
                          std::move(argSlots));
    call->setSymbol(symbol);
    ExprPtr n(call);
    n->setType(returns);
    return n;
}

// `throw;` - the runtime knows the exception the handler holds. Itanium asks __cxa_rethrow; Microsoft calls
// _CxxThrowException with two null pointers from inside the handler's funclet, measured on cl (M1).
ExprPtr Parser::rethrowCall() {
    if (!target_.microsoftNames())
        return runtimeCall("__cxa_rethrow", types_.get(Kind::Void), std::vector<ExprPtr>());
    std::vector<ExprPtr> args;
    for (int i = 0; i < 2; i++) {
        ExprPtr z(make_owned<Num>(0LL));
        z->setType(types_.pointerTo(types_.get(Kind::Void)));
        args.push_back(std::move(z));
    }
    return runtimeCall("_CxxThrowException", types_.get(Kind::Void), std::move(args));
}

// **The Microsoft ABI throws from the stack, not from the heap**: `T tmp = x;` and
// then `_CxxThrowException(&tmp, &_TI1<letter>)`, where Itanium asks the runtime
// for memory. Identity is the ThrowInfo chain, four objects the backend emits.
void Parser::finishMicrosoftThrow(MicrosoftThrow &names, bool thrown) {
    names.thrown = thrown;
    for (std::size_t i = 0; i < names.catchables.size(); i++) {
        MicrosoftThrow::Catchable &c = names.catchables[i];
        if (c.cls == nullptr) continue;
        if (c.size == 0) c.size = c.cls->unqualified()->size(target_);
        // The runtime copies the caught object with this, so it is a use.
        if (const Signature *cc = classes_.copyConstructorOf(c.cls->unqualified())) {
            markUsed(cc);
            c.copyCtor = cc->symbol;
        }
    }
    if (!names.catchables.empty() && names.catchables[0].cls != nullptr)
        if (const Signature *d = destructorOf(names.catchables[0].cls->unqualified())) {
            markUsed(d);
            names.destructor = d->symbol;
        }
    microsoftThrowFinish(&names);
    for (std::size_t i = 0; i < current_->module.data.msThrows.size(); i++)
        if (current_->module.data.msThrows[i].info == names.info) {
            current_->module.data.msThrows[i].thrown |= thrown;
            return;
        }
    current_->module.data.msThrows.push_back(names);
}

// **[expr.throw]: `throw e` is an expression of type void** - an assignment-expression, so an arm of `?:`
// (`b ? 7 : throw 1`) and the operand of `noexcept` (1.27, 2026-10-21, review of 1.25, item 3). Lowered as the
// statement is, chained; a rethrow where it has one; [except.spec]/9's terminate where it puts it.
ExprPtr Parser::throwExpression() {
    const std::size_t tpos = peek().pos;
    expect("throw");
    throwsSeen_++;
    mayThrow_++;
    if (peek().is(";") || peek().is(")") || peek().is(",") || peek().is(":") ||
        peek().is("]") || peek().is("}")) {
        return rethrowCall();
    }
    ExprPtr value = decay(assign());
    if (inNoexceptFunction_ && !inTryBody_ && !inHandlerBody_) {
        return typedAs(make_owned<Comma>(std::move(value), runtimeCall("abort", types_.get(Kind::Void), std::vector<ExprPtr>())), types_.get(Kind::Void));
    }
    std::vector<Effect> steps = throwEffects(std::move(value), tpos);
    ExprPtr chain;
    for (Effect &x : steps) {
        if (x.guard != 0)
            src_.fail(tpos, "this 'throw' builds a statement an expression cannot carry - write it "
                            "as a statement of its own");
        if (chain == nullptr) { chain = std::move(x.expr); continue; }
        ExprPtr both(make_owned<Comma>(std::move(chain), std::move(x.expr)));
        both->setType(types_.get(Kind::Void));
        chain = std::move(both);
    }
    chain->setType(types_.get(Kind::Void));
    return chain;
}

std::vector<Parser::Effect> Parser::microsoftThrow(ExprPtr value, std::size_t pos) {
    value = decay(std::move(value));
    const Type *thrown = value->type()->unqualified();
    MicrosoftThrow names;
    std::string why;
    if (!microsoftThrowNames(thrown, thrown->size(target_), &names, &why))
        src_.fail(pos, "'throw' cannot name the type of this: " + why);
    finishMicrosoftThrow(names, true);

    const int slot = allocateFrameSlot(thrown);
    const std::string temp = ".ex" + std::to_string(refTemps_++);
    ExprPtr held(Var::local(temp, slot));
    held->setType(thrown);
    // **[except.throw]/3 copy-initialises the exception object**: the copy
    // constructor where there is one, the bytes where there is not.
    ExprPtr store;
    const Signature *cc = thrown->isStructOrUnion() ? classes_.copyConstructorOf(thrown) : nullptr;
    if (cc != nullptr) {
        const Type *thrownPtr = types_.pointerTo(thrown);
        ExprPtr at(new Unary('&', std::move(held)));
        at->setType(thrownPtr);
        std::vector<ExprPtr> ctorArgs;
        ctorArgs.push_back(std::move(at));
        ctorArgs.push_back(convert(std::move(value), thrown));
        std::vector<const Type *> ps;
        ps.push_back(thrownPtr);
        ps.push_back(cc->params[0]);
        noteThrowCopy(cc, thrownPtr, pos);
        store = completeCall(thrown->tag(), cc->symbol, nullptr,
                             types_.get(Kind::Void), ps, false, pos,
                             std::move(ctorArgs));
    } else {
        store.reset(new Assign(std::move(held), convert(std::move(value), thrown)));
        store->setType(thrown);
    }

    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
    std::vector<ExprPtr> args;
    ExprPtr object(Var::local(temp, slot));
    object->setType(thrown);
    args.push_back(typedAs(make_owned<Unary>('&', std::move(object)), voidPtr));

    Var *ti = Var::global(names.info);
    ti->setSymbol(names.info);
    ExprPtr tiRef(ti);
    tiRef->setType(types_.get(Kind::Char));
    args.push_back(typedAs(make_owned<Unary>('&', std::move(tiRef)), voidPtr));

    ExprPtr thrower = runtimeCall("_CxxThrowException", types_.get(Kind::Void),
                                  std::move(args));
    // The object is made, the operand's temporaries go, and then the throw -
    // [except.throw]/3's order, as the Itanium path keeps it.
    std::vector<Effect> steps;
    steps.push_back(Effect{ std::move(store), 0 });
    temporaryEffects(steps);
    steps.push_back(Effect{ std::move(thrower), 0 });
    return steps;
}

// **`throw x;` is three calls and a store, and no new machinery**:
// __cxa_allocate_exception, the store, __cxa_throw with the type that identifies
// it. That type_info pointer is the work - fundamental types, the rest refused.
Kept Parser::throwStatement(ExprPtr value, std::size_t pos) {
    std::vector<Effect> made = throwEffects(std::move(value), pos);
    std::vector<Kept> steps;
    for (Effect &x : made) steps.push_back(effectStatement(std::move(x)));
    Kept b(std::move(steps));
    return Kept(std::move(b));
}

std::vector<Parser::Effect> Parser::throwEffects(ExprPtr value, std::size_t pos) {
    if (patternBody_ && dependentOperand(value->type())) {     // a read's: the made body forms the throw under its binding (Templates::substShape)
        std::vector<Effect> waitingThrow;
        waitingThrow.push_back(Effect{ typedAs(make_owned<Cast>(types_.get(Kind::Void), std::move(value)), types_.get(Kind::Void)), 0 });
        temporaryEffects(waitingThrow);
        return waitingThrow;
    }
    const Type *thrown = value->type()->unqualified();
    if (target_.microsoftNames()) return microsoftThrow(std::move(value), pos);

    std::string why;
    const std::string info = classes_.typeInfoSymbolFor(thrown, pos, &why);
    if (info.empty())
        src_.fail(pos, "'throw' cannot name the type of this: " + why);

    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
    const int slot = allocateFrameSlot(voidPtr);
    const std::string temp = ".ex" + std::to_string(refTemps_++);

    std::vector<ExprPtr> sizeArg;
    ExprPtr howBig(new Num(static_cast<long long>(thrown->size(target_))));
    howBig->setType(types_.get(target_.sizeType()));
    sizeArg.push_back(std::move(howBig));
    ExprPtr got = runtimeCall("__cxa_allocate_exception", voidPtr,
                              std::move(sizeArg));

    ExprPtr held(Var::local(temp, slot));
    held->setType(voidPtr);
    ExprPtr save(new Assign(std::move(held), std::move(got)));
    save->setType(voidPtr);

    const Type *thrownPtr = types_.pointerTo(thrown);
    ExprPtr asT(Var::local(temp, slot));
    asT->setType(voidPtr);
    ExprPtr cast(new Cast(thrownPtr, std::move(asT)));
    cast->setType(thrownPtr);

    // **[except.throw]/3 copy-initialises the exception object**, and that
    // means the copy constructor where there is one.
    ExprPtr store;
    const Signature *cc = classes_.copyConstructorOf(thrown);
    if (cc != nullptr) {
        markUsed(cc);
        std::vector<ExprPtr> ctorArgs;
        ctorArgs.push_back(std::move(cast));
        ctorArgs.push_back(convert(std::move(value), thrown));
        std::vector<const Type *> ps;
        ps.push_back(thrownPtr);
        ps.push_back(cc->params[0]);
        noteThrowCopy(cc, thrownPtr, pos);
        store = completeCall(thrown->tag(), cc->symbol, nullptr,
                             types_.get(Kind::Void), ps, false, pos,
                             std::move(ctorArgs));
    } else {
        // No copy constructor is a trivially copyable class - or a fundamental
        // type - and the bytes are the copy, which is what this always did.
        ExprPtr into(new Unary('*', std::move(cast)));
        into->setType(thrown);
        store.reset(new Assign(std::move(into), convert(std::move(value), thrown)));
        store->setType(thrown);
    }

    // The exception object, the type that identifies it, and the destructor
    // it does not have. A fundamental type needs none, so the third argument
    // is the null the ABI asks for there.
    std::vector<ExprPtr> throwArgs;
    ExprPtr object(Var::local(temp, slot));
    object->setType(voidPtr);
    throwArgs.push_back(std::move(object));

    Var *ti = Var::global(info);
    ti->setSymbol(info);
    ExprPtr tiRef(ti);
    tiRef->setType(types_.get(Kind::Char));
    throwArgs.push_back(typedAs(make_owned<Unary>('&', std::move(tiRef)), voidPtr));

    // **The third argument is the destructor the runtime runs on the exception
    // object**, and it was a null written when only fundamental types could be
    // thrown.
    const Signature *dtor = destructorOf(thrown);
    if (dtor != nullptr) {
        markUsed(dtor);
        Var *dv = Var::global(dtor->symbol);
        dv->setSymbol(dtor->symbol);
        ExprPtr dref(dv);
        dref->setType(types_.get(Kind::Char));
        throwArgs.push_back(typedAs(make_owned<Unary>('&', std::move(dref)), voidPtr));
    } else {
        throwArgs.push_back(typedAs(make_owned<Num>(0LL), voidPtr));
    }

    ExprPtr thrower = runtimeCall("__cxa_throw", types_.get(Kind::Void),
                                  std::move(throwArgs));

    // **Three statements, because something happens between them.** The
    // exception object is initialised, *then* the operand's temporaries are
    // destroyed - [except.throw]/3 - and only then does the throw leave.
    std::vector<Effect> steps;
    const bool copyMayThrow = cc != nullptr && !cc->isNoexcept;
    int storageGuard = 0;
    if (copyMayThrow) {
        storageGuard = guardFlag();
        Temporary storage{ slot, voidPtr, storageGuard };
        storage.exceptionStorage = true;
        statementTemps_.push_back(storage);
    }
    ExprPtr first(new Comma(std::move(save), std::move(store)));
    first->setType(types_.get(Kind::Void));
    if (copyMayThrow) steps.push_back(Effect{ setGuard(storageGuard, 1), 0 });
    steps.push_back(Effect{ std::move(first), 0 });
    if (copyMayThrow) steps.push_back(Effect{ setGuard(storageGuard, 0), 0 });
    temporaryEffects(steps);
    steps.push_back(Effect{ std::move(thrower), 0 });
    return steps;
}

ExprPtr Parser::callAllocator(const char *itanium, const char *microsoft,
                              const Type *returns, ExprPtr arg,
                              std::size_t pos) {
    (void)pos;
    std::vector<ExprPtr> args;
    args.push_back(std::move(arg));
    std::vector<int> argSlots(args.size(), 0);

    Call *call = new Call(target_.microsoftNames() ? microsoft : itanium,
                          nullptr, std::move(args), false, 0, 1,
                          std::move(argSlots));
    call->setSymbol(target_.microsoftNames() ? microsoft : itanium);
    ExprPtr n(call);
    n->setType(returns);
    return n;
}

// `operator new(size_t, const std::nothrow_t &)` and its array twin, by the
// names clang and cl agree on: _ZnwmRKSt9nothrow_t, ??2@YAPEAX_KAEBUnothrow_t@std@@@Z.
// The library's nothrow allocation or deallocation function, [new.delete.single]/5 and /15 - measured on both ABIs.
static std::string nothrowFunction(const Target &target, bool array, bool release) {
    if (target.microsoftNames())
        return release ? (array ? "??_V@YAXPEAXAEBUnothrow_t@std@@@Z" : "??3@YAXPEAXAEBUnothrow_t@std@@@Z")
                       : (array ? "??_U@YAPEAX_KAEBUnothrow_t@std@@@Z" : "??2@YAPEAX_KAEBUnothrow_t@std@@@Z");
    if (release) return array ? "_ZdaPvRKSt9nothrow_t" : "_ZdlPvRKSt9nothrow_t";
    return std::string(array ? "_Zna" : "_Znw") + itaniumBuiltinCode(target.sizeType()) + "RKSt9nothrow_t";
}

ExprPtr Parser::callNothrowAllocator(bool array, ExprPtr bytes, ExprPtr tag,
                                     std::size_t pos) {
    (void)pos;
    const Type *tagType = tag->type();
    ExprPtr addr(new Unary('&', std::move(tag)));
    addr->setType(types_.pointerTo(tagType));
    std::vector<ExprPtr> args;
    args.push_back(std::move(bytes));
    args.push_back(std::move(addr));
    std::vector<int> argSlots(args.size(), 0);
    const std::string name = nothrowFunction(target_, array, false);
    Call *call = new Call(name, nullptr, std::move(args), false, 0, 2, std::move(argSlots));
    call->setSymbol(name);
    ExprPtr n(call);
    n->setType(types_.pointerTo(types_.get(Kind::Void)));
    return n;
}

ExprPtr Parser::newExpression(std::size_t pos) {
    // **`new (p) T` builds T where p points** - [expr.new]/15 with the
    // library's placement `operator new(size_t, void *)`, which returns its
    // argument, so the address is used as it stands; one pointer argument.
    ExprPtr placement;
    std::vector<ExprPtr> userPlacement;
    bool nothrow = false;
    if (peek().is("(")) {
        const std::size_t ppos = peek().pos;
        at_++;
        if ([this] { std::size_t save = at_; bool t = atTypeName(); at_ = save; return t; }())
            src_.fail(ppos, "a parenthesised type after 'new' is read as a "
                            "placement here, so write 'new int' rather than "
                            "'new (int)'");
        placement = decay(assign());
        while (consume(",")) userPlacement.push_back(decay(assign()));
        expect(")");
        // **`new (std::nothrow) T`** - [support.dynamic]: the library's
        // nothrow allocator, which answers null where the plain one throws.
        const Type *pt = placement->type()->unqualified();
        nothrow = userPlacement.empty() && pt->isStructOrUnion() &&
                  pt->tag() == "std::nothrow_t";
        // **Anything else reaches a user-declared `operator new`** - [expr.new]/14:
        // a second argument, or a first that is not a pointer, is a placement
        // argument the class's or the global allocation functions are asked to take.
        if (!nothrow && (!userPlacement.empty() || !pt->isPointer())) {
            userPlacement.insert(userPlacement.begin(), std::move(placement));
            placement = nullptr;
        }
        (void)ppos;
    }
    const bool userAlloc = !userPlacement.empty();

    StorageClass sc = StorageNone;
    const Type *made = specifiers(&sc);
    if (sc != StorageNone)
        src_.fail(pos, "a storage class has no meaning in a new-expression");

    // The pointer part of the new-type-id, by hand: `declarator` reads an array
    // bound with constantExpression, and the whole point of `new T[n]` is that
    // n need not be one.
    for (;;) {
        if (consume("*")) {
            made = types_.pointerTo(made);
            while (peek().is("const")) { at_++; made = types_.withConst(made); }
            continue;
        }
        break;
    }

    ExprPtr count;
    bool array = false;
    if (consume("[")) {
        array = true;
        count = expr();
        expect("]");
        if (peek().is("["))
            src_.fail(peek().pos, "an array of arrays from 'new' is not "
                                  "supported yet - only the first dimension "
                                  "may be given here");
    }

    std::vector<ExprPtr> ctorArgs;
    // A read's `new __tree_node<V>(v)` over a class no pattern has made: its operands read, its value a zero.
    if (patternBody_ && !made->isComplete() && dependentType(made)) {
        const bool braced = peek().is("{");
        if (braced) parseInitialiser();
        else if (consume("(")) parseArguments(ctorArgs);
        // `new T(v)`, one value and the global allocation function: the facts and the pointer's slot the instance's
        // newExpression lays, for Templates::boundClassNew to make under the binding (its constructor chosen there).
        if (!braced && !array && placement == nullptr && !nothrow && !userAlloc && ctorArgs.size() == 1 && made->isStructOrUnion()) {
            pendingNew_ = NewFacts();
            pendingNew_.made = made;
            pendingNew_.init = 2;
            pendingNew_.symbol = target_.microsoftNames() ? "??2@YAPEAX_K@Z" : std::string("_Znw") + itaniumBuiltinCode(target_.sizeType());
            allocateFrameSlot(types_.pointerTo(made));
            if (frameLog_ != nullptr) {     // guardFlag's int where the bound constructor may throw (layFrame's 'G', its block's 'H')
                pendingNew_.guardMark = static_cast<int>(frameLog_->size());
                logFrame('G', types_.intType(), 0, frameSize_, 0, nullptr, false, placedGroup_);
                if (!target_.microsoftNames()) placedHere_ = true;     // wrapMsCleanups lays no exception pointer for it
            }
        }
        return zeroOf(types_.pointerTo(made));
    }
    if (!made->isComplete())
        src_.fail(pos, "'new' needs a complete type, and '" + made->describe() +
                       "' is not one here");
    if (made->isReference())
        src_.fail(pos, "'new' cannot make a reference - a reference is a name "
                       "for something that already exists");

    // The initialiser, and only the forms that need no constructor; anything else
    // is refused by name rather than half-built. A class with constructors is
    // built by calling one, here as much as on the stack.
    checkNotAbstract(made, pos, "the object 'new' would make");
    const bool constructed = made->isStructOrUnion() && !made->tag().empty() &&
                             hasConstructors(made->tag());
    const Type *unsetIn = nullptr;
    const Member *unset = array && !peek().is("(") && !peek().is("{") ? unsetWithin(made, &unsetIn) : nullptr;     // [class.ctor]/5
    if (unset != nullptr)
        src_.fail(pos, "'new' of an array of '" + made->describe() + "' has no default constructor to call: member '" + unset->name + "' of '" +
                       unsetIn->describe() + "' is " + (unset->type->isReference() ? "a reference" : "const") + " and has no initialiser");
    bool hasInit = false;
    ExprPtr init;
    // **`new T{}` is `new T()`**, [dcl.init]/11; `new T{...}` list-initialises the object,
    // [expr.new]/15 - a constructor's arguments, or an aggregate or scalar made as `T{...}`.
    const bool braces = peek().is("{");
    const bool bracedList = braces && !peekAt(1).is("}");
    ListBuilt list;
    if (bracedList) {
        if (array)
            src_.fail(peek().pos, "'new " + made->describe() + "[n]{...}' - a braced list for "
                                  "the elements of 'new[]' is not supported yet; the empty "
                                  "pair value-initialises them");
        Init in = parseInitialiser();
        if (constructed && !isAggregateClass(made)) listConstructor(made, in, ctorArgs, false, pos);
        else init = listTemporaryFrom(made, in, false, pos);
        const std::map<std::uint32_t, ListBuilt>::const_iterator rec = listsAt_.find(static_cast<std::uint32_t>(in.pos));
        if (rec != listsAt_.end()) list = rec->second;
        hasInit = true;
    } else if (braces) {
        at_ += 2;
        hasInit = true;
    } else if (peek().is("(")) {
        at_++;
        hasInit = true;
        if (array) {
            // **`new T[n]()` value-initialises every element** - [expr.new]/17
            // allows exactly the empty pair there and nothing inside it, so
            // `new int[n](5)` is refused the way clang refuses it.
            if (!consume(")"))
                src_.fail(peek().pos, "'new T[n](x)' cannot initialise an "
                                      "array - only the empty '()' is allowed "
                                      "there, and it zeroes every element");
        } else if (constructed) {
            if (!peek().is(")")) parseArguments(ctorArgs);
            else at_++;
        } else if (!consume(")")) {
            // An argument list, so a pack expansion may give it none or one: `new T(std::forward<A>(a)...)` (M1).
            const std::size_t first = peek().pos;
            std::vector<ExprPtr> vals;
            parseArguments(vals);
            // A read's `new T(a, b)` over a type parameter: a constructor's arguments under a class binding (Templates::boundClassNew).
            if (vals.size() > 1 && !(patternBody_ && dependentType(made)))
                src_.fail(first, "more than one value in a new-expression "
                                 "needs a constructor, which is not "
                                 "supported yet");
            if (!vals.empty()) init = std::move(vals[0]);
        }
    }
    // What the SSA lowering is told of this `new` (M3b.2); the nested ones in its operands have taken theirs.
    pendingNew_ = NewFacts();
    pendingNew_.made = made;
    pendingNew_.array = array;
    pendingNew_.init = bracedList ? 3 : !hasInit ? 0 : init ? 2 : 1;
    if (!nothrow && !userAlloc && placement == nullptr) {     // and the one that gives the storage back, [expr.new]/20
        checkAllocatorAccess(made, array ? "operatornew[]" : "operatornew", pos);
        checkAllocatorAccess(made, array ? "operatordelete[]" : "operatordelete", pos);
    }
    pendingNew_.list = list;
    if (nothrow) {      // the tag the first part, as a placement's address is
        pendingNew_.nothrow = true;
        pendingNew_.symbol = nothrowFunction(target_, array, false);
        pendingNew_.release = nothrowFunction(target_, array, true);
    }
    else if (userAlloc) pendingNew_.why = "a placement 'new' of an allocation function of the program's";
    else if (const Signature *own = classAllocator(made, array ? "operatornew[]" : "operatornew")) {
        // [class.free]/2: the class's own, called as the platform's is where it takes the size alone.
        // [expr.new]/20: a constructor that throws gives the storage back by the class's own deallocation function.
        const Signature *back = classAllocator(made, array ? "operatordelete[]" : "operatordelete");
        if (own->params.size() == 1 && (back == nullptr || back->params.size() == 1)) {
            pendingNew_.symbol = own->symbol;
            if (back != nullptr) pendingNew_.release = back->symbol;
        } else {
            pendingNew_.why = "a class's own operator new";
        }
    }
    else if (placement != nullptr) { pendingNew_.placed = true; pendingNew_.symbol = "$placed"; }   // [new.delete.placement]
    else if (target_.microsoftNames()) pendingNew_.symbol = array ? "??_U@YAPEAX_K@Z" : "??2@YAPEAX_K@Z";
    else pendingNew_.symbol = std::string(array ? "_Zna" : "_Znw") + itaniumBuiltinCode(target_.sizeType());
    const Type *sizeT = types_.get(target_.sizeType());
    // A read's `new T`: the size is the instance's.
    ExprPtr bytes(new Num(patternBody_ && dependentType(made) ? 0LL : static_cast<long long>(made->size(target_))));
    bytes->setType(sizeT);
    // **An array of a class**: the count is wanted by the cookie, the
    // constructor loop and the allocator, so it goes into a slot. [expr.new]/12:
    // the reserved placement form adds no cookie - measured on both ABIs.
    const int cookie = array && (placement == nullptr || nothrow)
                     ? arrayCookie(made) : 0;
    pendingNew_.cookie = cookie;
    int countSlot = 0;
    std::string countTemp;
    if (array) {
        ExprPtr n = convert(decay(std::move(count)), sizeT);
        if (constructed || cookie != 0) {
            countSlot = allocateFrameSlot(sizeT);
            countTemp = ".newc" + std::to_string(newTemps_++);
            ExprPtr held(Var::local(countTemp, countSlot));
            held->setType(sizeT);
            n = typedAs(make_owned<Assign>(std::move(held), std::move(n)), sizeT);
        }
        bytes = typedAs(make_owned<Binary>(BinOp::Mul, std::move(n), std::move(bytes)), sizeT);
        if (cookie != 0) {
            ExprPtr extra(new Num(static_cast<long long>(cookie)));
            extra->setType(sizeT);
            ExprPtr sum(new Binary(BinOp::Add, std::move(bytes), std::move(extra)));
            sum->setType(sizeT);
            bytes = std::move(sum);
        }
    }
    // The byte count is wanted twice for `new T[n]()` - once by the allocator
    // and once by the zeroing - and n is any expression, so it is computed
    // once into a slot and the allocator reads the assignment's value.
    int bytesSlot = 0;
    std::string bytesTemp;
    if (array && hasInit) {
        bytesSlot = allocateFrameSlot(sizeT);
        bytesTemp = ".newn" + std::to_string(newTemps_);
        ExprPtr held(Var::local(bytesTemp, bytesSlot));
        held->setType(sizeT);
        bytes = typedAs(make_owned<Assign>(std::move(held), std::move(bytes)), sizeT);
    }

    const Type *pointer = types_.pointerTo(made);
    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
    ExprPtr raw;
    if (nothrow) {
        raw = callNothrowAllocator(array, std::move(bytes), std::move(placement), pos);
    } else if (placement != nullptr) {
        raw.reset(new Cast(voidPtr, std::move(placement)));
        raw->setType(voidPtr);
        // The count's slot is written inside `bytes`, which nothing allocates with here.
        if (array) {
            raw = typedAs(make_owned<Comma>(std::move(bytes), std::move(raw)), voidPtr);
        }
    } else if (userAlloc) {
        raw = userPlacementAllocation(made, array, std::move(bytes), userPlacement, pos);
    } else if (const Signature *own = classAllocator(made, array ? "operatornew[]" : "operatornew")) {
        // [class.free]/2: a class's own `operator new` allocates its objects.
        markUsed(own);
        std::vector<ExprPtr> args;
        args.push_back(std::move(bytes));
        raw = completeCall(own->name, own->symbol, nullptr, own->returns,
                           own->params, false, pos, std::move(args));
    } else {
        // operator new takes a size_t, and its name says which type that is:
        // `m` on the LP64 targets, `y` on Windows, `j` on the C6000 (_Znwj).
        const std::string alloc = std::string(array ? "_Zna" : "_Znw") +
                                  itaniumBuiltinCode(target_.sizeType());
        raw = callAllocator(alloc.c_str(),
                            array ? "??_U@YAPEAX_K@Z" : "??2@YAPEAX_K@Z",
                            voidPtr, std::move(bytes), pos);
        // [new.delete.single]/3: the library's allocator throws bad_alloc, so `noexcept(new int)` is
        // false, as cl has it (1.27, 2026-10-21, review of 1.25, item 3). The nothrow one above does not.
        mayThrow_++;
    }
    // The cookie: the allocation held, the count written into its last
    // size_t, and the array beginning after it.
    if (cookie != 0) {
        const Type *chars = types_.pointerTo(types_.get(Kind::Char));
        const int rawSlot = allocateFrameSlot(voidPtr);
        const std::string rawTemp = ".newr" + std::to_string(newTemps_++);
        auto rawVar = [&]() { ExprPtr e(Var::local(rawTemp, rawSlot)); e->setType(voidPtr); return e; };
        ExprPtr keep(new Assign(rawVar(), std::move(raw)));
        keep->setType(voidPtr);
        ExprPtr asChars(new Cast(chars, rawVar()));
        asChars->setType(chars);
        ExprPtr countAt(new Num(static_cast<long long>(cookie - sizeT->size(target_))));
        countAt->setType(types_.intType());
        ExprPtr countAddr(new Binary(BinOp::Add, std::move(asChars), std::move(countAt)));
        countAddr->setType(chars);
        ExprPtr countPtr(new Cast(types_.pointerTo(sizeT), std::move(countAddr)));
        countPtr->setType(types_.pointerTo(sizeT));
        ExprPtr countCell(new Unary('*', std::move(countPtr)));
        countCell->setType(sizeT);
        ExprPtr countVal(Var::local(countTemp, countSlot));
        countVal->setType(sizeT);
        ExprPtr write(new Assign(std::move(countCell), std::move(countVal)));
        write->setType(sizeT);
        // The ARM cookie's first word is the element size, in front of the count.
        if (target_.armArrayCookie()) {
            ExprPtr asChars3(new Cast(chars, rawVar()));
            asChars3->setType(chars);
            ExprPtr sizeAt(new Num(static_cast<long long>(cookie - 2 * sizeT->size(target_))));
            sizeAt->setType(types_.intType());
            ExprPtr sizeAddr(new Binary(BinOp::Add, std::move(asChars3), std::move(sizeAt)));
            sizeAddr->setType(chars);
            ExprPtr sizePtr(new Cast(types_.pointerTo(sizeT), std::move(sizeAddr)));
            sizePtr->setType(types_.pointerTo(sizeT));
            ExprPtr sizeCell(new Unary('*', std::move(sizePtr)));
            sizeCell->setType(sizeT);
            ExprPtr elemSize(new Num(static_cast<long long>(made->size(target_))));
            elemSize->setType(sizeT);
            ExprPtr writeSize(new Assign(std::move(sizeCell), std::move(elemSize)));
            writeSize->setType(sizeT);
            ExprPtr both(new Comma(std::move(writeSize), std::move(write)));
            both->setType(sizeT);
            write = std::move(both);
        }
        ExprPtr asChars2(new Cast(chars, rawVar()));
        asChars2->setType(chars);
        ExprPtr skip(new Num(static_cast<long long>(cookie)));
        skip->setType(types_.intType());
        ExprPtr start(new Binary(BinOp::Add, std::move(asChars2), std::move(skip)));
        start->setType(chars);
        ExprPtr seq1(new Comma(std::move(keep), std::move(write)));
        seq1->setType(sizeT);
        ExprPtr seq2(new Comma(std::move(seq1), std::move(start)));
        seq2->setType(chars);
        raw.reset(new Cast(voidPtr, std::move(seq2)));
        raw->setType(voidPtr);
    }
    ExprPtr typed(new Cast(pointer, std::move(raw)));
    typed->setType(pointer);

    // **`new T[n]` of a class runs the default constructor once per element**
    // - [expr.new]/17 - by the class's loop, given the array and the count.
    if (constructed && array) {
        const NewFacts facts = pendingNew_;      // the loop's defaults are parsed: a `new` in one would take these
        const std::string loop = vectorConstructor(made, pos);
        pendingNew_ = facts;
        if (pendingNew_.why.empty()) pendingNew_.vectorLoop = loop;
        const int baseSlot = allocateFrameSlot(pointer);
        const std::string baseTemp = ".newb" + std::to_string(newTemps_++);
        ExprPtr held(Var::local(baseTemp, baseSlot));
        held->setType(pointer);
        ExprPtr keep(new Assign(std::move(held), std::move(typed)));
        keep->setType(pointer);
        ExprPtr again(Var::local(baseTemp, baseSlot));
        again->setType(pointer);
        ExprPtr n(Var::local(countTemp, countSlot));
        n->setType(sizeT);
        ExprPtr built = callVectorLoop(loop, made, std::move(again), std::move(n), pos);
        // [expr.new]/13: a null from the nothrow allocator initialises nothing.
        if (nothrow) built = guardAgainstNull(baseTemp, baseSlot, pointer, std::move(built));
        // [expr.new]/20: an element constructor that throws gives the storage back.
        if ((placement == nullptr && !userAlloc) || nothrow) {
            const int g = guardFlag();
            Temporary t{ baseSlot, made, g };
            t.newStorage = true; t.newArray = true; t.newNothrow = nothrow; t.newCookie = cookie;
            statementTemps_.push_back(t);
            keep = typedAs(make_owned<Comma>(std::move(keep), setGuard(g, 1)), types_.intType());
            built = typedAs(make_owned<Comma>(std::move(built), setGuard(g, 0)), types_.intType());
        }
        ExprPtr seq(new Comma(std::move(keep), std::move(built)));
        seq->setType(types_.get(Kind::Void));
        ExprPtr result(Var::local(baseTemp, baseSlot));
        result->setType(pointer);
        return typedAs(make_owned<Comma>(std::move(seq), std::move(result)), pointer);
    }

    if (!hasInit && !constructed) return typed;

    // `new int(5)` is an allocation and a store where an expression yields one
    // value, so the pointer is kept in a temporary and the comma sequences them,
    // as bindReference does. A constructed object puts a call where the store is.
    int slot = allocateFrameSlot(pointer);
    std::string temp = ".new" + std::to_string(newTemps_++);
    // A read's `new (p) T(x)` (over a dependent `p`, the program's allocation function): where a bound constructor not noexcept
    // arms the guard and its block lays the pad's slot (Templates::layFrame's 'G' and 'H').
    // And a read's `new T(v)` or `new T()` of a type parameter by the global allocation function, as the class read's own (bound a class).
    const bool global = !pendingNew_.placed && pendingNew_.userArgs == 0 && pendingNew_.why.empty() && !pendingNew_.nothrow &&
                        (pendingNew_.init == 2 || pendingNew_.init == 1) && dependentType(made) && !made->isStructOrUnion();
    if (patternBody_ && frameLog_ != nullptr && !array && (pendingNew_.placed || pendingNew_.userArgs == 1 || global)) {
        pendingNew_.guardMark = static_cast<int>(frameLog_->size());
        logFrame('G', types_.intType(), 0, frameSize_, 0, nullptr, false, placedGroup_);
        if (!global || !target_.microsoftNames()) placedHere_ = true;     // wrapMsCleanups lays no exception pointer for it
    }

    ExprPtr held(Var::local(temp, slot));
    held->setType(pointer);
    ExprPtr keep(new Assign(std::move(held), std::move(typed)));
    keep->setType(pointer);

    if (array) {
        // **n elements zeroed by the platform's `memset`**, as the storage came
        // from its `operator new[]`: n is a run-time value and this expression
        // language has no loop. It is also what clang emits for the same line.
        const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
        std::vector<ExprPtr> args;
        ExprPtr at(Var::local(temp, slot));
        at->setType(pointer);
        ExprPtr asVoid(new Cast(voidPtr, std::move(at)));
        asVoid->setType(voidPtr);
        args.push_back(std::move(asVoid));
        args.push_back(typedAs(make_owned<Num>(0LL), types_.intType()));
        ExprPtr n(Var::local(bytesTemp, bytesSlot));
        n->setType(sizeT);
        args.push_back(std::move(n));
        std::vector<int> argSlots(args.size(), 0);
        Call *fill = new Call("memset", nullptr, std::move(args), false, 0, -1,
                              std::move(argSlots));
        fill->setSymbol("memset");
        ExprPtr filled(fill);
        filled->setType(voidPtr);
        if (nothrow) filled = guardAgainstNull(temp, slot, pointer, std::move(filled));

        ExprPtr result(Var::local(temp, slot));
        result->setType(pointer);
        ExprPtr both(new Comma(std::move(keep), std::move(filled)));
        both->setType(voidPtr);
        ExprPtr all(new Comma(std::move(both), std::move(result)));
        all->setType(pointer);
        return all;
    }

    if (constructed) {
        buildBracedArguments(constructorKey(made->tag()), ctorArgs, pos);
        convertThroughConversionFunction(ctorArgs, made, true, pos);
        // A class whose copy is trivial has no copy constructor to resolve: [class.copy]/12 makes
        // `new (p) T(t)` a copy of the bytes, the store a declaration `T u(t);` already makes.
        if (ctorArgs.size() == 1 && classes_.copyConstructorOf(made) == nullptr && classes_.moveConstructorOf(made) == nullptr &&
            ctorArgs[0]->type()->unqualified() == made) {
            if (pendingNew_.why.empty()) pendingNew_.bytesCopied = true;
            ExprPtr base(Var::local(temp, slot));
            base->setType(pointer);
            ExprPtr target(new Unary('*', std::move(base)));
            target->setType(made);
            ExprPtr store(new Assign(std::move(target), std::move(ctorArgs[0])));
            store->setType(made);
            if (nothrow) store = guardAgainstNull(temp, slot, pointer, std::move(store));
            ExprPtr made2(new Comma(std::move(keep), std::move(store)));
            made2->setType(made);
            ExprPtr answer(Var::local(temp, slot));
            answer->setType(pointer);
            return typedAs(make_owned<Comma>(std::move(made2), std::move(answer)), pointer);
        }
        const Signature &ctor = overload_.resolveOverload(constructorKey(made->tag()),
                                                ctorArgs, pos);
        // **[class.access]/1 applies to a constructor a new-expression
        // calls**, as it does to every other way of building one.
        if (!accessibleFrom(currentClass_, made, ctor.access) &&
            !isFriendOf(made))
            src_.fail(pos, "'" + made->describe() + "' is built here and the "
                           "constructor that matches is " +
                           (ctor.access == Access::Private ? "private"
                                                           : "protected"));
        // `new V()` and not `new V`, for a class whose default constructor nobody wrote.
        const bool zeroFirst = hasInit && ctorArgs.empty() && ctor.implicit;
        // **The defaults, as every other constructor call reads them.** This call
        // is built by hand, one argument per parameter, and `new M` of an
        // `M(int a = 5)` was refused after resolution had already accepted it.
        const std::size_t written = ctorArgs.size();
        const NewFacts facts = pendingNew_;      // a `new` in a default argument would take these as its own
        applyDefaults(ctor, ctorArgs, pos);
        pendingNew_ = facts;
        noteEntryDefaults("$new:" + std::to_string(pos), ctorArgs, written);     // the `new` node's position, for the lowering
        std::vector<ExprPtr> all;
        ExprPtr self(Var::local(temp, slot));
        self->setType(pointer);
        all.push_back(std::move(self));
        for (std::size_t i = 0; i < ctorArgs.size(); i++)
            all.push_back(std::move(ctorArgs[i]));

        std::vector<const Type *> full;
        full.push_back(pointer);
        for (std::size_t i = 0; i < ctor.params.size(); i++)
            full.push_back(ctor.params[i]);
        pendingNew_.ctor = ctor.symbol;
        pendingNew_.ctorSig = types_.functionType(types_.get(Kind::Void), full, false);
        pendingNew_.ctorZero = zeroFirst;
        pendingNew_.ctorDefaulted = ctorArgs.size() != written;

        ExprPtr build = completeCall(made->tag(), ctor.symbol, nullptr,
                                     types_.get(Kind::Void), full, false, pos,
                                     std::move(all));
        if (zeroFirst) {
            ExprPtr p(Var::local(temp, slot));
            p->setType(pointer);
            ExprPtr obj(new Unary('*', std::move(p)));
            obj->setType(made);
            if (ExprPtr chain = zeroChain(*obj, made)) {
                build = typedAs(make_owned<Comma>(std::move(chain), std::move(build)), types_.get(Kind::Void));
            }
        }
        if (nothrow) build = guardAgainstNull(temp, slot, pointer, std::move(build));
        // [expr.new]/20: a constructor that throws gives the storage back.
        if (!ctor.isNoexcept && ((placement == nullptr && !userAlloc) || nothrow)) {
            const int g = guardFlag();
            Temporary t{ slot, made, g };
            t.newStorage = true; t.newNothrow = nothrow;
            statementTemps_.push_back(t);
            keep = typedAs(make_owned<Comma>(std::move(keep), setGuard(g, 1)), types_.intType());
            build = typedAs(make_owned<Comma>(std::move(build), setGuard(g, 0)), types_.intType());
        }
        ExprPtr made2(new Comma(std::move(keep), std::move(build)));
        made2->setType(types_.get(Kind::Void));

        ExprPtr answer(Var::local(temp, slot));
        answer->setType(pointer);
        return typedAs(make_owned<Comma>(std::move(made2), std::move(answer)), pointer);
    }

    ExprPtr base(Var::local(temp, slot));
    base->setType(pointer);
    ExprPtr where(new Unary('*', std::move(base)));
    where->setType(made);

    // **`new P()` for a class with no constructor is value-initialisation too**,
    // which [dcl.init]/8 makes a zeroing. The scalar branch converted its 0 to the
    // class type, so `new P()` read address 0; the stores go through the pointer.
    if (!init && made->isStructOrUnion()) {
        ExprPtr result0(Var::local(temp, slot));
        result0->setType(pointer);
        ExprPtr chain = zeroChain(*where, made);
        if (chain == nullptr) {
            // An empty class: nothing observable to set, the allocation is
            // the whole of the work.
            return typedAs(make_owned<Comma>(std::move(keep), std::move(result0)), pointer);
        }
        if (nothrow) chain = guardAgainstNull(temp, slot, pointer, std::move(chain));
        const Type *ct = chain->type();
        ExprPtr both(new Comma(std::move(keep), std::move(chain)));
        both->setType(ct);
        ExprPtr all(new Comma(std::move(both), std::move(result0)));
        all->setType(pointer);
        return all;
    }

    // `new int()` is value-initialisation, which for these types is a zero.
    ExprPtr value;
    if (init) {
        checkAssignable(*init, made, pos, "the value in a new-expression");
        const syntax::NodeId written = init->syntax();
        value = convert(decay(std::move(init)), made);
        if (written.valid()) scopedNewValues_.insert(written.v);     // checked under the binding where T is no class (Typer::scopedCheck)
    } else {
        value = convert(zeroOf(made), made);
    }
    ExprPtr store(new Assign(std::move(where), std::move(value)));
    store->setType(made);
    if (nothrow) store = guardAgainstNull(temp, slot, pointer, std::move(store));
    const Type *storeType = store->type();

    ExprPtr result(Var::local(temp, slot));
    result->setType(pointer);

    ExprPtr both(new Comma(std::move(keep), std::move(store)));
    both->setType(storeType);
    ExprPtr all(new Comma(std::move(both), std::move(result)));
    all->setType(pointer);
    return all;
}

ExprPtr Parser::deleteExpression(std::size_t pos) {
    bool array = false;
    if (consume("[")) { expect("]"); array = true; }

    ExprPtr what = decay(unary());
    const Type *t = what->type();
    if (patternBody_ && !t->isPointer() && dependentType(t)) {     // a read's `delete at.n_`, over a held local
        if (!array && what->syntax().valid()) logFrame('D', nullptr, 0, frameSize_, static_cast<int>(what->syntax().v));     // heldDelete's slot
        what->setType(types_.get(Kind::Void));
        return what;
    }
    if (!t->isPointer())
        src_.fail(pos, "'delete' needs a pointer, and this is '" +
                       t->describe() + "'");
    if (t->pointee()->isVoid())
        src_.fail(pos, "'delete' of a 'void *' does not know what it is "
                       "freeing - give it the pointer's real type");

    checkAllocatorAccess(t->pointee(), array ? "operatordelete[]" : "operatordelete", pos);
    // **The destructor runs before the memory goes back**, as clang emits it.
    const Signature *dtor = destructorOf(t->pointee());
    if (patternBody_ && dependentType(t->pointee())) logFrame('D', t, 0, frameSize_);     // the slot below, if bound to one
    pendingNew_ = NewFacts();
    pendingNew_.made = t->pointee();
    pendingNew_.array = array;
    if (dtor != nullptr) pendingNew_.why = "a 'delete' of a class with a destructor";
    else if (const Signature *own = classAllocator(t->pointee(), array ? "operatordelete[]" : "operatordelete")) {
        if (own->params.size() == 1) pendingNew_.symbol = own->symbol; else pendingNew_.why = "a class's own operator delete";
    }
    else if (target_.microsoftNames()) pendingNew_.symbol = array ? "??_V@YAXPEAX@Z" : "??3@YAXPEAX@Z";
    else pendingNew_.symbol = array ? "_ZdaPv" : "_ZdlPv";

    // **A virtual destructor is reached through the vtable**, the static type
    // not being the one to destroy; the slot's deleting form frees as well.
    // `delete[]` takes the static type - [expr.delete]/3 - and goes below.
    if (dtor != nullptr && dtor->isVirtual && !array) {
        const Type *cls = t->pointee()->unqualified();
        checkDestructorAccess(cls, *dtor, pos);
        int slot = allocateFrameSlot(t);
        std::string temp = ".dv" + std::to_string(refTemps_++);
        ExprPtr keep(Var::local(temp, slot));
        keep->setType(t);
        ExprPtr save(new Assign(std::move(keep), std::move(what)));
        save->setType(t);
        ExprPtr call = virtualDestructorCall(temp, slot, t, cls, true, pos);
        noteDeleteDestroys(*call);
        return typedAs(make_owned<Comma>(std::move(save), guardAgainstNull(temp, slot, t, std::move(call))), types_.get(Kind::Void));
    }

    // **`delete[] p` of a class with a destructor**: the count from the
    // cookie in front of the array, the elements destroyed last first by
    // the class's loop, and the allocation freed from where it began.
    if (dtor != nullptr && array) {
        checkDestructorAccess(t->pointee()->unqualified(), *dtor, pos);
        const Type *sizeT = types_.get(target_.sizeType());
        const Type *chars = types_.pointerTo(types_.get(Kind::Char));
        const int cookie = arrayCookie(t->pointee());
        const int slot = allocateFrameSlot(t);
        const std::string temp = ".del" + std::to_string(refTemps_++);
        auto held = [&]() { ExprPtr e(Var::local(temp, slot)); e->setType(t); return e; };
        ExprPtr save(new Assign(held(), std::move(what)));
        save->setType(t);

        ExprPtr asChars(new Cast(chars, held()));
        asChars->setType(chars);
        ExprPtr back(new Num(static_cast<long long>(-sizeT->size(target_))));
        back->setType(types_.intType());
        ExprPtr countAddr(new Binary(BinOp::Add, std::move(asChars), std::move(back)));
        countAddr->setType(chars);
        ExprPtr countPtr(new Cast(types_.pointerTo(sizeT), std::move(countAddr)));
        countPtr->setType(types_.pointerTo(sizeT));
        ExprPtr n(new Unary('*', std::move(countPtr)));
        n->setType(sizeT);
        const NewFacts facts = pendingNew_;
        const std::string loop = vectorDestructor(t->pointee()->unqualified(), pos);
        pendingNew_ = facts;
        const Type *elements = types_.pointerTo(t->pointee()->unqualified());     // [expr.delete]/3: `const T *` as well
        ExprPtr first = held();
        if (t->pointee()->isConst()) {
            first.reset(new Cast(elements, held()));
            first->setType(elements);
        }
        ExprPtr run = callVectorLoop(loop, t->pointee()->unqualified(), std::move(first), std::move(n), pos);
        // For the SSA lowering: the count read from the cookie, the loop, and the deallocation function given its start.
        const Signature *own = classAllocator(t->pointee(), "operatordelete[]");
        if (own == nullptr || own->params.size() == 1) {
            pendingNew_.why.clear();
            pendingNew_.vectorLoop = loop;
            pendingNew_.cookie = cookie;
            pendingNew_.symbol = own != nullptr ? own->symbol : target_.microsoftNames() ? "??_V@YAXPEAX@Z" : "_ZdaPv";
        }

        ExprPtr asChars2(new Cast(chars, held()));
        asChars2->setType(chars);
        ExprPtr toStart(new Num(static_cast<long long>(-cookie)));
        toStart->setType(types_.intType());
        ExprPtr start(new Binary(BinOp::Add, std::move(asChars2), std::move(toStart)));
        start->setType(chars);
        const Type *vp = types_.pointerTo(types_.get(Kind::Void));
        ExprPtr freed(new Cast(vp, std::move(start)));
        freed->setType(vp);
        ExprPtr release = deallocateArray(t->pointee(), std::move(freed), pos);
        ExprPtr both(new Comma(std::move(run), std::move(release)));
        both->setType(types_.get(Kind::Void));
        return typedAs(make_owned<Comma>(std::move(save), guardAgainstNull(temp, slot, t, std::move(both))), types_.get(Kind::Void));
    }

    if (dtor != nullptr) {
        int slot = allocateFrameSlot(t);
        std::string temp = ".del" + std::to_string(refTemps_++);

        ExprPtr keep(Var::local(temp, slot));
        keep->setType(t);
        ExprPtr save(new Assign(std::move(keep), std::move(what)));
        save->setType(t);

        ExprPtr held(Var::local(temp, slot));
        held->setType(t);
        ExprPtr run = destructorCall(std::move(held), *dtor, pos);
        const Signature *own = classAllocator(t->pointee(), "operatordelete");
        if (own == nullptr || own->params.size() == 1) {      // deallocate() calls the class's own with the pointer alone
            pendingNew_.symbol = own != nullptr ? own->symbol : target_.microsoftNames() ? "??3@YAXPEAX@Z" : "_ZdlPv";
            noteDeleteDestroys(*run);
        }

        ExprPtr both(new Comma(std::move(save),
                               guardAgainstNull(temp, slot, t, std::move(run))));
        both->setType(types_.get(Kind::Void));

        ExprPtr again(Var::local(temp, slot));
        again->setType(t);
        const Type *vp = types_.pointerTo(types_.get(Kind::Void));
        ExprPtr freed(new Cast(vp, std::move(again)));
        freed->setType(vp);
        ExprPtr release = deallocate(t->pointee(), std::move(freed), pos);
        return typedAs(make_owned<Comma>(std::move(both), std::move(release)), types_.get(Kind::Void));
    }

    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
    ExprPtr raw(new Cast(voidPtr, std::move(what)));
    raw->setType(voidPtr);

    if (array) return deallocateArray(t->pointee(), std::move(raw), pos);
    return deallocate(t->pointee(), std::move(raw), pos);
}

// What a `delete` of a class with a destructor runs, for the SSA lowering (M3b.2): the destructor's call record, its
// symbol or the deleting slot it reads, and its function type.
void Parser::noteDeleteDestroys(const Expr &run) {
    if (run.resolved() == 0) return;
    const Resolved &r = resolvedTable_[run.resolved()];
    pendingNew_.dtor = r.symbol;
    pendingNew_.dtorSig = r.type;
    pendingNew_.dslot = r.vslot;
    if (!r.symbol.empty() || r.vslot >= 0) pendingNew_.why.clear();
}

// **The deleting slot frees; the complete-object slot does not.** Itanium
// keeps the two side by side, D1 then D0; Microsoft keeps one `??_G` and a
// flag whose low bit says whether to free - measured from cl, and 0 is safe.
ExprPtr Parser::virtualDestructorCall(const std::string &temp, int slot,
                                      const Type *t, const Type *cls,
                                      bool deleting, std::size_t pos) {
    const bool ms = target_.microsoftNames();
    const std::vector<VSlot> &slots = classes_.vtables_[cls->tag()];
    int index = -1;
    const char *want = ms || !deleting ? "~" : "~$deleting";
    for (std::size_t i = 0; i < slots.size(); i++)
        if (slots[i].name == want) { index = static_cast<int>(i); break; }
    if (index < 0)
        src_.fail(pos, "'" + cls->describe() + "' has a virtual destructor "
                       "with no slot for it");

    std::vector<const Type *> full;
    full.push_back(t);
    const Type *flagType = types_.get(Kind::UInt);
    if (ms) full.push_back(flagType);
    const Type *ret = ms ? types_.pointerTo(types_.get(Kind::Void))
                         : types_.get(Kind::Void);
    const Type *fnType = types_.functionType(ret, full, false);
    const Type *fnPtr = types_.pointerTo(fnType);
    const Type *table = types_.pointerTo(fnPtr);

    ExprPtr load(Var::local(temp, slot));
    load->setType(t);
    ExprPtr asTable(new Cast(types_.pointerTo(table), std::move(load)));
    asTable->setType(types_.pointerTo(table));
    ExprPtr vptr(new Unary('*', std::move(asTable)));
    vptr->setType(table);
    if (index != 0) {
        // Bytes, not entries: a hand-built Add is not scaled by the pointee.
        ExprPtr at(new Num(static_cast<long long>(index) * fnPtr->size(target_)));
        at->setType(types_.intType());
        ExprPtr moved(new Binary(BinOp::Add, std::move(vptr), std::move(at)));
        moved->setType(table);
        vptr = std::move(moved);
    }
    ExprPtr entry(new Unary('*', std::move(vptr)));
    entry->setType(fnPtr);

    std::vector<ExprPtr> args;
    ExprPtr self(Var::local(temp, slot));
    self->setType(t);
    args.push_back(std::move(self));
    if (ms) {
        args.push_back(typedAs(make_owned<Num>(deleting ? 1LL : 0LL), flagType));
    }
    ExprPtr call = completeCall("~", std::string(), std::move(entry), ret, full, false,
                                pos, std::move(args));
    if (call->resolved() != 0) resolvedTable_[call->resolved()].vslot = index;   // the slot it reads (M3b.2)
    return call;
}

// A class's own `operator new` or `operator delete`, else null - looked up
// in the class and then its bases, as [class.free] finds them.
const Parser::Signature *Parser::classAllocator(const Type *made,
                                                const char *which) {
    const Type *cls = made->unqualified();
    while (cls != nullptr && cls->isStructOrUnion() && !cls->tag().empty()) {
        if (const std::vector<std::size_t> *set = lookup_.overloadsOf(cls->tag() + "::" + which))
            return &lookup_.functions_[(*set)[0]];
        const std::vector<Type::BaseSpec> &bs = cls->bases();
        cls = bs.empty() ? nullptr : bs[0].type->unqualified();
    }
    return nullptr;
}

void Parser::checkAllocatorAccess(const Type *made, const char *which, std::size_t pos) {
    const Signature *const own = classAllocator(made, which);
    if (own == nullptr || own->access == Access::Public || (patternBody_ && dependentType(made))) return;
    const std::vector<std::size_t> *const set = lookup_.overloadsOf(own->owner + "::" + which);
    const Type *const in = lookup_.findTypedef(own->owner), *const named = made->unqualified();
    if (set == nullptr || set->size() != 1 || in == nullptr) return;
    const bool derived = own->access == Access::Protected && (insideAccessOf(named, own->access) || isFriendOf(named));     // [class.access.base]/5
    if (derived || insideAccessOf(in, own->access) || isFriendOf(in)) return;
    const std::string spelt = which;
    src_.fail(pos, "'operator " + spelt.substr(8) + "' is " + (own->access == Access::Private ? "private" : "protected") + " in '" +
                   in->describe() + "', and this is outside the class");
}

// What `delete p` frees with: the class's own `operator delete` where it
// declared one, else the platform's.
ExprPtr Parser::deallocate(const Type *pointee, ExprPtr raw, std::size_t pos) {
    if (const Signature *own = classAllocator(pointee, "operatordelete")) {
        markUsed(own);
        std::vector<ExprPtr> args;
        args.push_back(std::move(raw));
        return completeCall(own->name, own->symbol, nullptr, own->returns,
                            own->params, false, pos, std::move(args));
    }
    return callAllocator("_ZdlPv", "??3@YAXPEAX@Z", types_.get(Kind::Void),
                         std::move(raw), pos);
}

// What `delete[] p` frees with, by the same rule - [class.free]/2 for the array form.
ExprPtr Parser::deallocateArray(const Type *pointee, ExprPtr raw, std::size_t pos) {
    if (const Signature *own = classAllocator(pointee, "operatordelete[]")) {
        markUsed(own);
        std::vector<ExprPtr> args;
        args.push_back(std::move(raw));
        return completeCall(own->name, own->symbol, nullptr, own->returns,
                            own->params, false, pos, std::move(args));
    }
    return callAllocator("_ZdaPv", "??_V@YAXPEAX@Z", types_.get(Kind::Void),
                         std::move(raw), pos);
}

// **`new (a, b) T` asks for `operator new(size_t, A, B)`** - [expr.new]/14, and
// [class.free]/2 asks the class first: a class that declares any `operator new`
// hides the global ones, as clang refuses `new (1, 2.0) S` for such an S.
ExprPtr Parser::userPlacementAllocation(const Type *made, bool array, ExprPtr bytes,
                                        std::vector<ExprPtr> &extra, std::size_t pos) {
    const char *which = array ? "operatornew[]" : "operatornew";
    std::string key = which;
    for (const Type *cls = made->unqualified();
         cls != nullptr && cls->isStructOrUnion() && !cls->tag().empty();
         cls = cls->bases().empty() ? nullptr : cls->bases()[0].type->unqualified())
        if (lookup_.overloadsOf(cls->tag() + "::" + which) != nullptr) { key = cls->tag() + "::" + which; break; }
    if (lookup_.overloadsOf(key) == nullptr)
        src_.fail(pos, "'new' with placement arguments needs an 'operator " +
                       std::string(array ? "new[]" : "new") + "' declared to "
                       "take them, and none is declared");
    std::vector<ExprPtr> args;
    args.push_back(std::move(bytes));
    for (std::size_t i = 0; i < extra.size(); i++) args.push_back(std::move(extra[i]));
    const Signature sig = overload_.resolveOverload(key, args, pos);
    for (std::size_t i = 1; i < args.size() && i < sig.params.size(); i++)
        if (!sig.params[i]->isReference()) args[i] = convert(std::move(args[i]), sig.params[i]);
    // What the SSA lowering calls: this allocation function, the placement arguments the new-expression's first parts.
    if (!sig.variadic && sig.params.size() == args.size()) {
        pendingNew_.why.clear();
        pendingNew_.symbol = sig.symbol;
        pendingNew_.allocSig = types_.functionType(sig.returns, sig.params, false);
        pendingNew_.userArgs = static_cast<int>(extra.size());
    }
    return completeCall(sig.name, sig.symbol, nullptr, sig.returns, sig.params,
                        false, pos, std::move(args));
}

// `operator delete(void *, const std::nothrow_t &)` and its array twin, for the
// storage a nothrow allocation made - [expr.new]/20 pairs it with the allocator.
ExprPtr Parser::callNothrowDeallocator(bool array, ExprPtr raw) {
    const char *tag = target_.microsoftNames() ? "?nothrow@std@@3Unothrow_t@1@B" : "_ZSt7nothrow";
    Var *tv = Var::global(tag);
    tv->setSymbol(tag);
    ExprPtr tref(tv);
    tref->setType(types_.get(Kind::Char));
    ExprPtr taddr(new Unary('&', std::move(tref)));
    taddr->setType(types_.pointerTo(types_.get(Kind::Char)));
    std::vector<ExprPtr> args;
    args.push_back(std::move(raw));
    args.push_back(std::move(taddr));
    std::vector<int> argSlots(args.size(), 0);
    const std::string name = nothrowFunction(target_, array, true);
    Call *call = new Call(name, nullptr, std::move(args), false, 0, 2, std::move(argSlots));
    call->setSymbol(name);
    ExprPtr n(call);
    n->setType(types_.get(Kind::Void));
    return n;
}

// **[expr.delete]/2: deleting a null pointer has no effect**, and running the
// destructor on one is how `delete p;` crashed. Written `p != 0 ? (call, 1) : 0`
// rather than with void arms, an int each side being a shape every backend emits.
ExprPtr Parser::guardAgainstNull(const std::string &temp, int slot,
                                 const Type *ptr, ExprPtr body) {
    ExprPtr probe(Var::local(temp, slot));
    probe->setType(ptr);
    ExprPtr n(new Num(static_cast<long long>(0)));
    n->setType(types_.intType());
    ExprPtr test(new Binary(BinOp::Ne, std::move(probe), convert(std::move(n), ptr)));
    test->setType(types_.intType());

    ExprPtr one(new Num(static_cast<long long>(1)));
    one->setType(types_.intType());
    ExprPtr ran(new Comma(std::move(body), std::move(one)));
    ran->setType(types_.intType());

    ExprPtr skipped(new Num(static_cast<long long>(0)));
    skipped->setType(types_.intType());

    return typedAs(make_owned<Conditional>(std::move(test), std::move(ran), std::move(skipped)), types_.intType());
}

// **`typeid` names a type_info object** - [expr.typeid]: the static type's
// for a type-id or a non-polymorphic operand, unevaluated; read through the
// vptr for a polymorphic glvalue, a word before the vtable's address point.
ExprPtr Parser::typeidExpression(std::size_t pos) {
    const bool microsoft = target_.microsoftNames();
    const Type *info = lookup_.findTypedef("std::type_info");
    if (info == nullptr || !info->isStructOrUnion())
        src_.fail(pos, "'typeid' needs std::type_info, so include <typeinfo>");
    const Type *infoPtr = types_.pointerTo(types_.withConst(info));
    expect("(");

    const Type *named = nullptr;
    ExprPtr operand;
    // The temporaries an operand makes are kept only when it is evaluated -
    // the polymorphic glvalue below; the static form is unevaluated and
    // hands them back the way sizeof does.
    const std::vector<Temporary> savedTemps = pendingTemps_;
    const std::vector<Alive> savedAlive = alive_;
    if ([this] { std::size_t save = at_; bool t = atTypeName(); at_ = save; return t; }()) {
        StorageClass sc;
        named = declarator(specifiers(&sc), true).type;
    } else {
        operand = expr();
    }
    expect(")");

    ExprPtr address;
    const Type *subject = named != nullptr ? named : operand->type();
    if (subject->isReference()) subject = subject->referent();
    subject = subject->unqualified();
    const bool glvalue = operand != nullptr &&
        (operand->type()->isReference() ||
         dynamic_cast<const MemberAccess *>(operand.get()) != nullptr ||
         (dynamic_cast<const Unary *>(operand.get()) != nullptr &&
          static_cast<const Unary *>(operand.get())->op() == '*') ||
         (dynamic_cast<const Var *>(operand.get()) != nullptr &&
          !static_cast<const Var *>(operand.get())->noAddress()));
    if (!(glvalue && subject->isStructOrUnion() && subject->polymorphic())) {
        pendingTemps_ = savedTemps;
        alive_ = savedAlive;
    }
    pendingTypeid_.clear();
    pendingTypeidDynamic_ = glvalue && subject->isStructOrUnion() && subject->polymorphic();
    if (glvalue && subject->isStructOrUnion() && subject->polymorphic() && microsoft) {
        // **The Microsoft runtime reads it**: `__RTtypeid(p)` walks the vftable's
        // locator to the descriptor, and throws bad_typeid for a null - measured from
        // clang -target x86_64-pc-windows-msvc, one argument.
        const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
        ExprPtr at(new Unary('&', std::move(operand)));
        at->setType(types_.pointerTo(subject));
        std::vector<ExprPtr> args;
        args.push_back(convert(std::move(at), voidPtr));
        ExprPtr got = runtimeCall("__RTtypeid", voidPtr, std::move(args));
        address.reset(new Cast(infoPtr, std::move(got)));
        address->setType(infoPtr);
    } else if (microsoft) {
        // The descriptor, emitted beside the throw records; a class with a
        // vftable already has one and the emitter writes it once.
        MicrosoftThrow names;
        std::string why;
        if (!microsoftTypeidNames(subject, &names, &why))
            src_.fail(pos, "'typeid' cannot name the type of this: " + why);
        finishMicrosoftThrow(names, false);
        pendingTypeid_ = names.descriptor;
        Var *ti = Var::global(names.descriptor);
        ti->setSymbol(names.descriptor);
        ExprPtr ref(ti);
        ref->setType(types_.get(Kind::Char));
        ExprPtr addr(new Unary('&', std::move(ref)));
        addr->setType(types_.pointerTo(types_.get(Kind::Char)));
        address.reset(new Cast(infoPtr, std::move(addr)));
        address->setType(infoPtr);
    } else if (glvalue && subject->isStructOrUnion() && subject->polymorphic()) {
        // The object's first word is the vptr; the type_info pointer sits
        // one word below the address point it holds.
        const Type *chars = types_.pointerTo(types_.get(Kind::Char));
        ExprPtr at(new Unary('&', std::move(operand)));
        at->setType(types_.pointerTo(subject));
        ExprPtr vptrAt(new Cast(types_.pointerTo(chars), std::move(at)));
        vptrAt->setType(types_.pointerTo(chars));
        ExprPtr vptr(new Unary('*', std::move(vptrAt)));
        vptr->setType(chars);
        ExprPtr back(new Num(static_cast<long long>(-pointerBytes())));
        back->setType(types_.intType());
        ExprPtr slot(new Binary(BinOp::Add, std::move(vptr), std::move(back)));
        slot->setType(chars);
        ExprPtr slotPtr(new Cast(types_.pointerTo(infoPtr), std::move(slot)));
        slotPtr->setType(types_.pointerTo(infoPtr));
        address.reset(new Unary('*', std::move(slotPtr)));
        address->setType(infoPtr);
    } else {
        std::string why;
        const std::string sym = classes_.typeInfoSymbolFor(subject, pos, &why);
        if (sym.empty())
            src_.fail(pos, "'typeid' cannot name the type of this: " + why);
        pendingTypeid_ = sym;
        Var *ti = Var::global(sym);
        ti->setSymbol(sym);
        ExprPtr ref(ti);
        ref->setType(types_.get(Kind::Char));
        ExprPtr addr(new Unary('&', std::move(ref)));
        addr->setType(types_.pointerTo(types_.get(Kind::Char)));
        address.reset(new Cast(infoPtr, std::move(addr)));
        address->setType(infoPtr);
    }
    ExprPtr object(new Unary('*', std::move(address)));
    object->setType(types_.withConst(info));
    return object;
}
