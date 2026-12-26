// The parser: statements. Declarations as statements, every control-flow
// statement including try and the range-based for, and the goto labels
// resolved at a function's end.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <algorithm>
#include <climits>
#include <cstring>

// **The initialiser inside `(...)` of a direct-initialised scalar.**
// [dcl.constexpr]/9: a local object of class type is folded from the steps that build it at run time.
void Parser::foldLocalObject(const Declared &d, int off, const std::vector<Effect> &steps) {
    const std::unique_ptr<Var> self(Var::local(d.name, off));
    self->setType(d.type);
    ConstObject value;
    if (!constant_.foldDeclaredObject(steps, *self, &value, d.pos)) constant_.refuseConstexprClassObject(d.name, d.pos);
    constant_.constObjects_[constant_.constObjectKey(*self)] = value;
}

Parser::Init Parser::parenthesisedInitialiser(const Declared &d) {
    expect("(");
    Init in;
    in.pos = peek().pos;
    in.value = assign();
    if (peek().is(","))
        src_.fail(peek().pos, "'" + d.name + "' has type '" +
                              d.type->describe() + "', which takes one "
                              "initialiser - a list in parentheses is for a "
                              "class with a constructor that takes them");
    expect(")");
    // [conv.bool]/1: `bool b(nullptr)` is false, a conversion direct-initialisation alone allows
    // (1.27, 2026-10-21, review of 1.25, item 3); `= nullptr` stays refused, as [dcl.init] has it.
    if (d.type->unqualified()->isBool() && in.value != nullptr && in.value->type() != nullptr &&
        in.value->type()->isNullPtr()) {
        in.value.reset(new Num(0LL));
        in.value->setType(types_.get(Kind::Bool));
    }
    // [over.match.conv]: direct-initialising a scalar from a class considers its `explicit` conversion functions
    // too - `bool c(f)` with `explicit operator bool`, unlike `bool b = f` - so the call is made here, before
    // the copy's rules see the value (1.28, 2026-10-22, review of 1.25, neg07: both forms passed).
    if (!d.type->isReference() && !d.type->unqualified()->isStructOrUnion() && in.value != nullptr &&
        in.value->type() != nullptr && in.value->type()->unqualified()->isStructOrUnion()) {
        if (const Signature *how = conversionFunction(in.value->type(), d.type->unqualified(), true)) {
            const Type *object = in.value->type();
            std::vector<ExprPtr> none;
            in.value = memberCallWith(std::move(in.value), object, how->name, in.pos, std::move(none));
        }
    }
    return in;
}

// **Is the `(` ahead an initialiser or a parameter list?**
bool Parser::atParenInitialiser() {
    const std::size_t save = at_;
    at_++;                                    // the '('
    int wrap = 0;
    std::size_t nameAt = 0;
    const bool pack = (peek().kind == TokenKind::Ident && peekAt(1).is("...")) || packDeclarator(&wrap, &nameAt) != 0;
    at_ = save;
    return !pack && !parametersFit(0);
}

void Parser::checkOneDeducedType(const Type *&first, const Type *now,
                                 const std::string &name, std::size_t pos) {
    if (first == nullptr) { first = now; return; }
    if (first == now) return;
    src_.fail(pos, "'auto' deduces '" + now->describe() + "' for '" + name +
                   "' where the declarator before it in this declaration "
                   "deduced '" + first->describe() +
                   "' - [dcl.spec.auto] gives one 'auto' one type, however "
                   "many names are written after it. Split them into two "
                   "declarations");
}

Kept Parser::declaration(syntax::NodeId *noted) {
    std::size_t pos = peek().pos;
    const std::size_t mark = syntaxTree_.size();
    attributedDeclarationAhead();  // `[[x]] n = 2;` reaches here, atDeclarationStart taking any `[[`
    Kept s = declarationBody();
    const syntax::Kind kind = typedefDeclared_ ? syntax::Kind::Typedef : syntax::Kind::DeclStmt;
    typedefDeclared_ = false;
    const syntax::NodeId id = noteParts(kind, "", pos, mark, pos);
    if (noted != nullptr) *noted = id;
    return s;
}

Kept Parser::declarationBody() {
    StorageClass sc;
    Qualifiers quals;
    const std::size_t specStart = at_;
    const Type *base = specifiers(&sc, &quals);
    // [dcl.stc]/4: a block-scope thread_local has static storage whether or not `static` is written.
    if (quals.isThreadLocal && sc == StorageNone) sc = StorageStatic;
    const ThreadLocalObject tlo(this, quals.isThreadLocal);

    if (peek().is(";")) {
        // [class.union]/5: a nameless union's members are locals sharing one slot; a nameless struct is refused.
        if (base->isStructOrUnion() && base->tag().empty()) {
            std::size_t key = specStart;
            while (key + 1 < at_ && !tokens_[key].is("union") && !tokens_[key].is("struct") && !tokens_[key].is("class")) key++;
            if (base->kind() != Kind::Union)
                src_.fail(tokens_[key].pos, "anonymous structs are a GNU extension");
            declareAnonymousUnionObject(base, sc, tokens_[key].pos, true);
        }
        at_++;
        return Kept(std::vector<Kept>());
    }

    if (sc == StorageTypedef) {
        typedefDeclared_ = !definesType(specStart);
        do {
            Declared td = blockDeclarator(base, true);
            refuseThreadLocalHere(quals.isThreadLocal, td.pos);
            typedefFunctionSuffix(td);
            // [dcl.typedef]/2 lets a typedef-name be redeclared to the same type - the C idiom "typedef struct S S;" -
            // and only a different type is an error; only this block's own declaration of the name is one to agree
            // with, an outer one being hidden.
            const std::size_t from = localTypeUndoStarts_.empty() ? 0 : localTypeUndoStarts_.back();
            for (std::size_t i = from; i < localTypeUndo_.size(); i++)
                if (localTypeUndo_[i].name == td.name && localTypes_[td.name] != td.type)
                    src_.fail(td.pos, "'" + td.name + "' is typedefed twice, "
                                      "and not to the same type: it was '" +
                                      localTypes_[td.name]->describe() + "' and is now '" +
                                      td.type->describe() + "'");
            auto was = localTypes_.find(td.name);
            localTypeUndo_.push_back(LocalTypeUndo{ td.name, was == localTypes_.end() ? nullptr : was->second });
            localTypes_[td.name] = td.type;
        } while (consume(","));
        expect(";");
        return Kept(std::vector<Kept>());
    }

    if (sc == StorageExtern) {
        do {
            Declared d = declarator(base);
            if (peek().is("(")) { blockFunctionDeclaration(d); continue; }
            if (peek().is("="))
                src_.fail(d.pos, "'" + d.name + "' is extern, and an extern "
                                 "declaration cannot have an initialiser - the "
                                 "definition it names belongs at file scope");
            if (const GlobalSym *g = lookup_.findGlobal(d.name))
                if (g->type != d.type)
                    src_.fail(d.pos, "'" + d.name + "' is declared '" +
                                     d.type->describe() + "' here and '" +
                                     g->type->describe() + "' at file scope");
            const GlobalSym *seen = lookup_.findGlobal(d.name);
            declareStaticLocal(d.name, d.type, d.pos,
                               seen != nullptr ? seen->symbol
                                               : linkage_.dataSymbol(d.name, d.type, false, d.pos));
            // `extern thread_local int t;` in a block: reached through its wrapper, as at file scope.
            if (seen != nullptr && seen->isThreadLocal != quals.isThreadLocal)
                src_.fail(d.pos, std::string(quals.isThreadLocal ? "thread-local" : "non-thread-local") +
                                 " declaration of '" + d.name + "' follows " +
                                 (quals.isThreadLocal ? "non-thread-local" : "thread-local") + " declaration");
            locals_.back().isThreadLocal = quals.isThreadLocal;
            locals_.back().tlsViaWrapper = quals.isThreadLocal;
            if (quals.isThreadLocal) fnVars_.pop_back();
        } while (consume(","));
        expect(";");
        return Kept(std::vector<Kept>());
    }

    std::vector<Kept> inits;
    // What the first declarator of an `auto` declaration deduced - see
    // checkOneDeducedType. Null while there has been none.
    const Type *deducedSoFar = nullptr;
    do {
        const std::size_t varMark = syntaxTree_.size(), varLo = peek().pos;
        Declared d = blockDeclarator(base, true);     // cc2: a static array's bound too, its bytes the binding's (staticsMade)
        if (!d.qualifier.empty()) src_.fail(d.pos, "a name declared inside a function is written without its scope, [dcl.meaning]/1");
        VarNote var(*this, varMark, varLo);     // after d, so that it is destroyed - and reads d - first
        var.d = &d;
        var.isVolatile = quals.isVolatile;
        var.ahead();
        if (quals.isConstexpr) d.type = constexprObject(d.type);
        // **A condition declares one name and must initialise it**, and both
        // are settled here: the loop below leaves by more than one path, so
        // asking at the end would mean asking in several places.
        if (conditionDecl_) {
            conditionName_ = d.name;
            if (peek().is(")"))
                src_.fail(d.pos, "'" + d.name + "' is declared in a condition "
                                 "and has no initialiser - there would be "
                                 "nothing to test");
        }
        // `auto f(int) -> int;` in a block declares a function, its return type after the list.
        if (tmpl_.mentionsDeduced(d.type) && trailingArrowAhead()) {
            refuseTrailingBase(d.type, d.pos);
            std::vector<const Type *> params;
            bool variadic = false;
            const std::size_t open = at_;
            parameterTypes(params, variadic);
            pendingNoexcept_ = exceptionSpecification();
            const Type *returns = readTrailingReturn(open);
            declareFunction(d.name, returns, params, variadic, false, d.pos);
            var.function = true;
            continue;
        }
        if (tmpl_.mentionsDeduced(d.type)) {
            d.type = deduceAuto(d.type, d.name, d.pos);
            checkOneDeducedType(deducedSoFar, lastDeducedAuto_, d.name, d.pos);
        }
        // cx-m87u: `char a[N + 1]`: of a class's objects or constexpr, the replay's.
        const bool overValue = patternBody_ && types_.overBound(d.type);
        if (overValue && (quals.isConstexpr || d.type->innermostElement()->unqualified()->isStructOrUnion()))
            throw SubstitutionFailure("an array whose bound depends on a template parameter");

        // **A const object has to be initialised where it is declared**, and
        // this is asked before the branch below rather than after it.
        if (d.type->isConst() && !peek().is("=") && !peek().is("(") &&
            !peek().is("{"))
            requireConstInitialised(d.type, d.name, d.pos);

        // An object of a class with constructors is built by calling one, asked before
        // the branch below - `Point p(1)` and a function declaration look alike until
        // the type is known. **And an array of one**, which used to fall through.
        {
            const Type *elem = d.type;
            while (elem != nullptr && elem->isArray()) elem = elem->pointee();
            const Type *plain = elem == nullptr ? nullptr : elem->unqualified();
            const bool arrayCtor = d.type->isArray() && plain != nullptr &&
                plain->isStructOrUnion() && !plain->tag().empty() &&
                hasConstructors(plain->tag());
            const bool arrayDtor = d.type->isArray() && plain != nullptr &&
                plain->isStructOrUnion() && !plain->tag().empty() &&
                destructorOf(plain) != nullptr;
            // An array of aggregates from a list is filled member by member, [dcl.init.aggr].
            // A static one with a destructor and no constructor is laid down below, and registered under its guard.
            const bool aggregates = (arrayCtor ? !arrayDtor : sc == StorageStatic) && isAggregateClass(plain) && bracedInitialiserAhead();
            if ((arrayCtor || arrayDtor) && !aggregates) {
                // [stmt.dcl]/4: a static one is built once, under a guard,
                // and its elements destroyed at exit - as one object is.
                if (sc == StorageStatic) {
                    staticLocalWithConstructor(d, inits);
                    continue;
                }
                // [dcl.init]/17: an array takes a braced list, `= { ... }` or `{ ... }`.
                if (peek().is("("))
                    src_.fail(d.pos, "an array is initialised from a braced list - "
                                     "write '" + d.name + "[...] = { ... }'");
                const bool listed = peek().is("{") || (peek().is("=") && peekAt(1).is("{"));
                if (peek().is("=") && !listed)
                    src_.fail(d.pos, "an array of '" + plain->describe() + "' is "
                                     "initialised from a braced list, '= { ... }'");
                if (listed && !arrayCtor)
                    src_.fail(d.pos, "a braced list for an array of '" + plain->describe() +
                                     "', a class with a destructor and no constructor, is "
                                     "not supported yet");
                if (d.type->length() < 0 && !listed)
                    src_.fail(d.pos, "'" + d.name + "' has no length and no initialiser "
                                     "to take one from");
                const auto declareIt = [&]() {
                    const int at = declare(d.name, d.type, d.pos, quals.alignAs);
                    locals_.back().guardsJump = true;
                    return at;
                };
                // An array of no length is declared once its list has given it one.
                const bool late = d.type->length() < 0;
                int off = late ? 0 : declareIt();
                if (listed) {
                    consume("=");
                    Kept built = constructLocalArrayFromList(d, off, declareIt);
                    if (late) off = lookup_.findLocal(d.name)->offset;
                    inits.push_back(std::move(built));
                } else if (arrayCtor) {
                    int indexSlot = allocateFrameSlot(types_.intType());
                    inits.push_back(constructLocalArray(d, off, indexSlot));
                }
                // **Destroyed last first when the scope ends** - [class.dtor]
                // - as one entry carrying the count, by the class's loop.
                if (destructorOf(plain) != nullptr) {
                    long long count = 1;
                    for (const Type *t = d.type; t->isArray(); t = t->pointee())
                        count *= t->length();
                    Alive whole{ d.name, off, plain };
                    whole.count = count;
                    alive_.push_back(whole);
                }
                // **The comma belongs to the loop condition.**
                continue;
            }
        }

        // `T t(int(k));` and `T t();` declare a function whatever T is ([dcl.ambig.res]/1, [dcl.init]/10), below.
        if (d.type->isStructOrUnion() && !d.type->tag().empty() && hasConstructors(d.type->tag()) &&
            !(peek().is("(") && !atParenInitialiser()) && !(isAggregateClass(d.type) && bracedInitialiserAhead())) {
            // [stmt.dcl]/4: a static one is built the first time control
            // passes through, under a guard, and destroyed at exit.
            if (sc == StorageStatic) {
                staticLocalWithConstructor(d, inits);
                continue;
            }
            const bool early = initialiserNames(d.name);
            int off = early ? declare(d.name, d.type, d.pos, quals.alignAs) : 0;
            const std::size_t mine = locals_.size() - 1;
            CtorInit ci = readConstructorInitialiser(d);
            if (!early) off = declare(d.name, d.type, d.pos, quals.alignAs);
            locals_[early ? mine : locals_.size() - 1].guardsJump = true;
            // **The named return value is built in the caller's storage** - nrvoCandidate chose it - and from
            // here reads as `*sret`, the way a by-value parameter that arrived by address reads.
            const bool nrvo = !early && !nrvoName_.empty() && d.name == nrvoName_ && !ci.trivialCopy &&
                              !quals.isConstexpr &&
                              d.type->unqualified() == returnType_->unqualified();
            if (nrvo) {
                Local &l = locals_.back();
                l.offset = sretSlot_;
                l.type = types_.referenceTo(d.type);
                l.byValueByAddress = true;
                off = sretSlot_;
            }

            // The backing array and the list object, before the constructor
            // that reads them - a list-init only.
            appendEffects(ci.ilSetup, inits);
            std::vector<Effect> step(1);

            // **Copy elision, in the one case worth having it**: where the initialiser is a call
            // already returning through a hidden pointer, the object is built straight into this
            // variable. clang does it at -O0, cl does not; both may.
            Call *made = ci.args.size() == 1 &&
                         (d.type->nonTrivialCopy() ||
                          destructorOf(d.type) != nullptr)
                       ? producingCall(ci.args[0].get()) : nullptr;

            // A closure the declaration names is the object itself, built in its own slot: `auto f = [=]...`.
            const int lam = ci.args.size() == 1 && !early && !nrvo ? closureSlotOf(ci.args[0].get()) : -1;
            if (lam >= 0 && ci.args[0]->type()->unqualified() == d.type->unqualified()) {
                for (std::size_t t = 0; t < pendingTemps_.size(); t++)
                    if (pendingTemps_[t].slot == lam) { pendingTemps_.erase(pendingTemps_.begin() + static_cast<long>(t)); break; }
                locals_.back().offset = lam;
                off = lam;
                step[0] = Effect(std::move(ci.args[0]));
            } else if (made != nullptr && made->type()->unqualified() == d.type->unqualified() &&
                abi_.returnsIndirectly(*d.type, target_, made->hasThis())) {
                claimCallResult(*made, off);
                if (nrvo) made->setResultIndirect(true);
                noteCallSlots(*made);
                step[0] = Effect(std::move(ci.args[0]));
            } else if (ci.trivialCopy) {
                ExprPtr target(Var::local(d.name, off));
                target->setType(d.type);
                ExprPtr store(new Assign(std::move(target), std::move(ci.args[0])));
                store->setType(d.type);
                step[0] = Effect(std::move(store));
            } else {
                step[0] = constructLocal(d, off, std::move(ci.args), ci.copyInit, ci.valueInit);
                // [dcl.init.list]/5: the braces' elements, the `var` node's parts, are the list's backing array (M3b.2).
                const Local *built = ci.ilType != nullptr ? lookup_.findLocal(d.name) : nullptr;
                std::map<int, LocalBuilt>::iterator c = built != nullptr ? ctorBySerial_.find(built->serial) : ctorBySerial_.end();
                if (c != ctorBySerial_.end()) { c->second.listOf = ci.ilType; c->second.listCount = ci.ilCount; c->second.listPos = ci.ilPos; }
            }
            if (quals.isConstexpr) foldLocalObject(d, off, step);
            appendEffects(step, inits);
            flushTemporaries(inits);
            if (destructorOf(d.type) != nullptr)
                alive_.push_back(Alive{ d.name, off, d.type->unqualified(), nrvo });
            // **The comma belongs to the loop condition.**
            continue;
        }

        // **`X q(p);` where X has no constructor at all.** Its copy is trivial, so what
        // the standard asks for is the bytes - the struct assignment the backends
        // already emit. A parameter list begins with a type name and this does not.
        if (peek().is("(") && d.type->isStructOrUnion() && sc != StorageStatic) {
            if (atParenInitialiser()) {
                const bool early = initialiserNames(d.name);
                int off = early ? declare(d.name, d.type, d.pos, quals.alignAs) : 0;
                const std::size_t mine = locals_.size() - 1;
                at_++;                        // the '('
                std::vector<ExprPtr> args;
                parseArguments(args);
                // A read's class held incomplete has no constructors yet: made where the read stands, and the read made again;
                // one value of its own type is its copy, and any other a constructor's (`unique_ptr<B> g(new D())`).
                refuseHeldClass(d.type, args.size() == 1 ? args[0]->type() : nullptr);
                if (args.size() != 1 && !(patternBody_ && dependentType(d.type) && !args.empty()))
                    src_.fail(d.pos, "'" + d.type->describe() + "' has no "
                                     "constructor, so '" + d.name + "(...)' can "
                                     "only be a copy of another '" +
                                     d.type->describe() + "' - and this gives " +
                                     std::to_string(args.size()) + " arguments");
                checkAssignable(*args[0], d.type, d.pos, "'" + d.name + "'");
                if (!early) off = declare(d.name, d.type, d.pos, quals.alignAs);
                locals_[early ? mine : locals_.size() - 1].guardsJump = true;
                ExprPtr target(Var::local(d.name, off));
                target->setType(d.type);
                ExprPtr store(new Assign(std::move(target), std::move(args[0])));
                store->setType(d.type);
                inits.push_back(Kept(std::move(store)));
                if (destructorOf(d.type) != nullptr)
                    alive_.push_back(Alive{ d.name, off, d.type->unqualified() });
                // **The comma belongs to the loop condition.**
                continue;
            }
        }

        // **`int z(5);` is direct-initialisation, not a function.**
        const bool parenInit = peek().is("(") && !d.type->isStructOrUnion() &&
                               !d.type->isArray() && !d.type->isReference() &&
                               atParenInitialiser();
        // **Not in a condition**, which takes `= expr` or braces and nothing
        // else - [stmt.select]/1 spells the grammar out, and clang says so by
        // name.
        if (parenInit && conditionDecl_)
            src_.fail(peek().pos, "a declaration in a condition is initialised "
                                  "with '=' or with braces, not with "
                                  "parentheses - [stmt.select] gives the "
                                  "condition its own grammar, and this one "
                                  "would read like a call");

        if (peek().is("(") && !parenInit) {
            if (sc == StorageStatic)
                src_.fail(d.pos, "'" + d.name + "' is a function declared inside a "
                                 "block, and such a declaration is always extern - "
                                 "drop the 'static' or move it to file scope");
            var.function = d.type->isStructOrUnion();     // no object of the class it returns is built here
            blockFunctionDeclaration(d);
            continue;
        }
        if (d.type->isReference()) {
            // [stmt.dcl]/4 again: bound once, statically where the initialiser
            // is a global's address and under a guard otherwise.
            if (sc == StorageStatic) {
                const std::string symbol = linkage_.uniqueStaticSymbol(d.name, quals.isThreadLocal ? nullptr : d.type);
                std::vector<GlobalPiece> pieces;
                bool hasInit = false;
                std::vector<Kept> body;
                const bool early = initialiserNames(d.name);
                if (early) declareStaticLocal(d.name, d.type, d.pos, symbol);
                const std::size_t mine = locals_.size() - 1;
                bindStaticReference(d, symbol, pieces, hasInit, &body, true);
                if (!early) declareStaticLocal(d.name, d.type, d.pos, symbol);
                markThreadLocal(early ? mine : locals_.size() - 1, quals.isThreadLocal);
                current_->module.data.globals.push_back(Global{ symbol, symbol,
                                                    types_.pointerTo(d.type->referent()),
                                                    std::move(pieces), hasInit,
                                                    !sharedStaticLocal(symbol), false });
                current_->module.data.globals.back().isInline = sharedStaticLocal(symbol);
                current_->module.data.globals.back().isThreadLocal = quals.isThreadLocal;
                if (!body.empty())
                    inits.push_back(guardOnce(symbol, std::move(body)));
                continue;
            }
            if (!peek().is("=") && !peek().is("{"))
                src_.fail(d.pos, "'" + d.name + "' is a reference and has to be "
                                 "initialised here - there is no later "
                                 "assignment that would bind it, only one that "
                                 "writes through it");
            const bool early = initialiserNames(d.name);
            int off = early ? declare(d.name, d.type, d.pos, quals.alignAs) : 0;
            const std::size_t mine = locals_.size() - 1;
            ExprPtr init;
            if (peek().is("{")) {
                // [dcl.init.list]/3: `const int &r{9};` binds the reference to the list's one element
                // (1.27, 2026-10-21, review of 1.25, item 3: only `=` was read here).
                const std::size_t bpos = peek().pos;
                OverloadTarget hold(*this, d.type);
                Init in = parseInitialiser();
                if (in.items.size() != 1 || in.items[0].isList)
                    src_.fail(bpos, "'" + d.name + "' is a reference, and a braced initialiser binds it "
                                    "to one value - this list has " + std::to_string(in.items.size()));
                init = std::move(in.items[0].value);
            } else {
                at_++;
                OverloadTarget hold(*this, d.type);
                init = assign();
            }
            if (patternBody_ && !early && dependentType(d.type->referent()) && init->syntax().valid() &&
                syntaxTree_.node(init->syntax()).kind == syntax::Kind::Cast && syntaxTree_.node(init->syntax()).count == 0)
                logFrame('B', init->type(), 0, frameSize_);     // `const V &r = V();`: the temporary the replay binds it to
            if (!early) off = declare(d.name, d.type, d.pos, quals.alignAs);
            locals_[early ? mine : locals_.size() - 1].guardsJump = true;
            const Type *slot = types_.pointerTo(d.type->referent());
            ExprPtr addr = bindReference(d.type, std::move(init), d.pos,
                                         "'" + d.name + "'");
            ExprPtr target(Var::local(d.name, off));
            target->setType(slot);
            // **The temporary this reference binds to, if it made one**, is
            // extended to the scope rather than destroyed at the semicolon -
            // [class.temporary]/5.
            extendTemporary(*addr, d.name + "$held");
            ExprPtr bind(new Assign(std::move(target), std::move(addr)));
            bind->setType(slot);
            inits.push_back(Kept(std::move(bind)));
            // And anything else the initialiser built - `const T &r = f(T(1));` makes T(1) too, and it dies here,
            // as does `pass(make())`'s by-reference argument ([class.temporary]/5). Flushed even when nothing was
            // extended (review of 1.25, fixes 1 and 2): before, such a declaration ended no full-expression.
            flushTemporaries(inits);
            continue;
        }

        // `int arr[] = {1, 2, 3}` and, [dcl.init.list], `int arr[]{1, 2, 3}` (1.27, 2026-10-21, review of
        // 1.25, item 3: the braces without the '=' left the array "incomplete").
        const bool openBound = d.type->isArray() && d.type->length() == -1 && !base->unqualified()->isArray();     // `[]` written here
        bool sizedByInitialiser = d.type->isArray() && d.type->length() < 0 && !d.type->boundIsExpression() &&
                                  (peek().is("=") || atBracedInitialiser(d.name));
        // A read's `const_iterator i` over a class no pattern has made is held as its operands are.
        const bool heldLocal = patternBody_ && !d.type->isComplete() && dependentType(d.type);
        if (!d.type->isComplete() && !sizedByInitialiser && !heldLocal) refuseHeldClass(d.type);
        if (!d.type->isComplete() && !sizedByInitialiser && !heldLocal)
            src_.fail(d.pos, "'" + d.name + "' has an incomplete type");
        checkNotAbstract(d.type, d.pos, "'" + d.name + "'");

        if (sc == StorageStatic) {
            const std::string symbol = linkage_.uniqueStaticSymbol(d.name, quals.isThreadLocal ? nullptr : d.type);
            std::vector<GlobalPiece> pieces;
            bool hasInit = false;
            // In scope in its own initialiser, as an automatic one is.
            const bool early = d.type->isComplete() && initialiserNames(d.name);
            if (early) declareStaticLocal(d.name, d.type, d.pos, symbol);
            const std::size_t mine = locals_.size() - 1;
            Init dynamic;
            bool dependentInit = false, stoodIn = false, waitsInit = false;
            // cx-m87br: `static T v = T();`: its bytes are the binding's (Templates::staticsMade); a const one's value is the replay's.
            const bool waitsType = patternBody_ && (overValue || dependentType(d.type));
            bool leftToBinding = false;
            if (parenInit || consume("=") || atBracedInitialiser(d.name)) {
                OverloadTarget hold(*this, d.type);
                Init in = parenInit ? parenthesisedInitialiser(d)
                                    : parseInitialiser();
                if (d.type->isArray() && d.type->length() < 0)
                    d.type = types_.arrayOf(d.type->pointee(),
                                            inferredLength(in, d.type->pointee(), d.pos));
                stoodIn = valueDependentRead(syn(in.value)), waitsInit = valueWaits(syn(in.value));
                dependentInit = d.type->isConst() && stoodIn;
                const sema::Constexpr::StandIn standIn(constant_, dependentInit || (patternBody_ && stoodIn));
                // [stmt.dcl]/4: one that is not a constant expression is initialised the
                // first time control passes, under the guard a constructor gets; a constant
                // stays data, and `constexpr` keeps its demand for one.
                if (waitsType) {
                    if (d.type->isConst() || quals.isConstexpr) throw SubstitutionFailure("a static constant of a dependent type");
                    hasInit = true, leftToBinding = in.isList || d.type->isArray();
                } else if (quals.isConstexpr || staticallyInitialisable(d.type, in)) {
                    flattenInit(d.type, in, 0, pieces);
                    hasInit = true;
                } else {
                    dynamic = std::move(in);
                }
            } else if (d.type->isArray() && d.type->length() < 0 && !d.type->boundIsExpression()) {
                src_.fail(d.pos, "'" + d.name + "' has no length and no initialiser "
                                 "to take one from");
            }
            // [stmt.dcl]/4: its destructor is registered where control first passes, and writes even a const object.
            const bool stored = dynamic.value != nullptr || dynamic.isList, registers = memberHasDestructor(d.type);
            const std::size_t at = early ? mine : locals_.size();
            if (!early) declareStaticLocal(d.name, d.type, d.pos, symbol);
            locals_[at].isConst = d.type->isConst();
            locals_[at].valueDependent = dependentInit;
            locals_[at].waits = d.type->isConst() && waitsInit;
            markThreadLocal(at, quals.isThreadLocal);
            // Not `isConst` where the guarded store writes it: it cannot live in .rodata.
            // An inline function's static local is one object for the program: external, in a
            // COMDAT, under the ABI's name (1.28, 2026-10-22, review of 1.25, item 14).
            current_->module.data.globals.push_back(Global{ symbol, symbol, d.type,
                                                std::move(pieces), hasInit,
                                                !sharedStaticLocal(symbol),
                                                locals_[at].isConst && !stored && !registers });
            current_->module.data.globals.back().isInline = sharedStaticLocal(symbol);
            current_->module.data.globals.back().align = quals.alignAs;
            current_->module.data.globals.back().isThreadLocal = quals.isThreadLocal;
            if (patternBody_ && !stored && !registers && !quals.isThreadLocal && !leftToBinding)     // its data, which each made body lays under its own name
                locals_[at].staticRead = tmpl_.keepStatic(current_->module.data.globals.back(), d.name, currentBlock());
            if (stored || registers) {
                std::vector<Kept> body;
                if (stored) {
                    std::vector<InitStep> path;
                    std::vector<Effect> laid;
                    emitInit(d.name, path, d.type, dynamic, laid);
                    appendEffects(laid, body);
                    flushTemporaries(body);
                }
                staticGuards_[symbol].laid = !stored;
                registerAtExit(d, symbol, staticLocalHelper(d.name), body);
                inits.push_back(guardOnce(symbol, std::move(body)));
            }
            continue;
        }

        bool hasInit = parenInit || peek().is("=") || atBracedInitialiser(d.name);
        // **[basic.scope.pdecl]/1: the name is declared before its initialiser**,
        // so `void *q = &q;` takes its own address - and an outer `q` is hidden.
        const bool early = hasInit && d.type->isComplete() && initialiserNames(d.name);
        int off = early ? declare(d.name, d.type, d.pos, quals.alignAs) : 0;
        std::size_t mine = locals_.size() - 1;
        Init in;
        const Type *bracesAs = d.type;     // the type the initialiser is laid in
        std::vector<long long> fewest;
        if (hasInit) {
            OverloadTarget hold(*this, d.type);
            if (parenInit) {
                in = parenthesisedInitialiser(d);
            } else {
            consume("=");
            in = parseInitialiser();
            if (overValue) {
                bracesAs = bracesLaid(in, d.type, 0, &fewest);
                if (bracesAs == nullptr || (openBound && fewest[0] == 0))
                    throw SubstitutionFailure("an array whose bound depends on a template parameter");
                if (openBound) d.type = types_.arrayOf(d.type->pointee(), fewest[0]);
            } else if (d.type->isArray() && d.type->length() < 0) {
                d.type = types_.arrayOf(d.type->pointee(),
                                        inferredLength(in, d.type->pointee(), d.pos));
            }
            }
        } else if (d.type->isArray() && d.type->length() < 0 && !d.type->boundIsExpression()) {
            src_.fail(d.pos, "'" + d.name + "' has no length and no initialiser "
                             "to take one from");
        }

        if (!hasInit) refuseDeletedDefaultInit(d.type, d.name, d.pos);
        if (!early) {
            off = declare(d.name, d.type, d.pos, quals.alignAs);
            mine = locals_.size() - 1;
        }
        locals_[mine].isConst = d.type->isConst();
        locals_[mine].isRegister = (sc == StorageRegister);
        locals_[mine].sizedByInit = !sizedByInitialiser ? 0 : openBound ? 1 : 2;
        locals_[mine].leastBounds = fewest;
        if (patternBody_ && hasInit && locals_[mine].isConst && !quals.isVolatile && d.type->unqualified() == types_.get(Kind::Int))
            locals_[mine].worth = depFromSyntax(syn(in.value), true);
        if (locals_[mine].worth != nullptr && (in.value->type() == nullptr || in.value->type()->unqualified() != types_.get(Kind::Int))) {
            DepExpr as;     // cx-m87am: `const int k = sizeof(T)` is an int, where `k - 5 < 0` may be true
            as.op = DepExpr::StaticCast, as.type = types_.get(Kind::Int), as.kids.push_back(locals_[mine].worth);
            locals_[mine].worth = depNode(as);
        }
        // A const local of a read initialised from a value-dependent name is one too: its constant is the stand-in (M8rev L2).
        locals_[mine].valueDependent = hasInit && locals_[mine].isConst && valueDependentRead(syn(in.value));
        const syntax::NodeId given = in.isList && in.items.size() == 1 ? syn(in.items[0].value) : syn(in.value);     // `const int k{sizeof(T)};` too
        locals_[mine].waits = hasInit && locals_[mine].isConst && valueWaits(given);
        if (patternBody_ && hasInit && locals_[mine].isConst && (locals_[mine].waits || foldedInRead(given))) locals_[mine].init = given.v;
        // An initialiser to skip, or a destructor that would run on what was
        // never built: either makes this a declaration no jump may land past.
        locals_[mine].guardsJump = hasInit || destructorOf(d.type) != nullptr;
        if (hasInit) {
            long long value = 0;
            long double dvalue = 0;
            const sema::Constexpr::StandIn standIn(constant_, locals_[mine].valueDependent);     // the read's stand-in, under the mark
            if (constant_.constantInitialiser(d.type, in, &value)) {
                locals_[mine].isConstantValue = !quals.isVolatile;     // [expr.const]/2: a volatile object's value is read, never folded
                locals_[mine].constantValue = value;
            } else if (constant_.constantFloatingInitialiser(d.type, in, &dvalue)) {
                // A const floating local reads back the same way a global does.
                locals_[mine].isConstantDouble = !quals.isVolatile;
                locals_[mine].constantDouble = dvalue;
            } else if (quals.isConstexpr && d.type->innermostElement()->unqualified()->isStructOrUnion()) {
                if (d.type->isArray()) constant_.refuseConstexprClassObject(d.name, d.pos);
            } else if (quals.isConstexpr && !addressConstant(d.type, in)) {
                src_.fail(d.pos, "'" + d.name + "' is 'constexpr', so its value "
                                 "has to be known while this is compiled, and "
                                 "this initialiser is not a constant expression");
            }
        } else if (quals.isConstexpr) {
            src_.fail(d.pos, "'" + d.name + "' is 'constexpr' and has no "
                             "initialiser - there is nothing for it to be");
        }

        // **An object with a destructor is alive from here**, whether or not it had a
        // constructor to run. Before implicit destructors existed only the constructor
        // path added to this list, so such a class was destroyed by nobody.
        if (destructorOf(d.type) != nullptr)
            alive_.push_back(Alive{ d.name, off, d.type->unqualified() });

        // cx-m87by: a read's braces over a class its binding makes are bound to that class's members there (Templates::ownedLocal).
        const bool heldList = patternBody_ && hasInit && in.isList && !parenInit && d.type->unqualified()->isStructOrUnion() &&
                              dependentType(d.type) && d.type->unqualified()->members().empty() && !quals.isConstexpr;
        if (hasInit && !heldList) {
            std::vector<InitStep> path;
            // An aggregate whose members' classes have constructors: what built each, for the SSA lowering (M3b.2).
            const bool outerZero = blockZero_;
            blockZero_ = !quals.isConstexpr;
            std::vector<Effect> laid;
            const ListBuilt made = emitRecordedInit(d.name, path, overValue ? bracesAs : d.type, in, laid);
            blockZero_ = outerZero;
            const Local *rl = lookup_.findLocal(d.name);
            if (made.members && rl != nullptr && listBySerial_.count(rl->serial) == 0) listBySerial_[rl->serial] = made;
            if (quals.isConstexpr && d.type->unqualified()->isStructOrUnion()) foldLocalObject(d, off, laid);
            appendEffects(laid, inits);
        }
        flushTemporaries(inits);
    } while (!conditionDecl_ && consume(","));

    // A condition ends at the caller's `)` rather than at a `;`, and it
    // declares one name - [stmt.select]/2 allows a single declarator.
    if (conditionDecl_) {
        if (peek().is(","))
            src_.fail(peek().pos, "a condition declares one name - "
                                  "[stmt.select] allows a single declarator "
                                  "here");
        return Kept(std::move(inits));
    }
    expect(";");
    return Kept(std::move(inits));
}

// **A declaration followed by `:` rather than `;`.** Telling that from
// `for (int x = a ? b : c; ...)` is the whole difficulty: a `?` claims the next `:`,
// so they are counted. `::` is one token from the lexer and cannot be mistaken.
bool Parser::atRangeFor() const {
    int depth = 0;
    int question = 0;
    for (std::size_t k = 0; ; k++) {
        const Token &t = peekAt(k);
        if (t.kind == TokenKind::End) return false;
        if (t.is("(") || t.is("[")) { depth++; continue; }
        if (t.is(")") || t.is("]")) {
            if (depth == 0) return false;
            depth--;
            continue;
        }
        if (depth != 0) continue;
        if (t.is(";")) return false;
        if (t.is("?")) { question++; continue; }
        if (t.is(":")) {
            if (question > 0) { question--; continue; }
            return true;
        }
    }
}

// **[stmt.ranged] is a rewrite, and this does the rewrite.** The standard says
// what `for (T x : a)` means by writing another loop, and every node that loop
// needs was already here.
const Type *Parser::classRangeEnds(ExprPtr range, std::size_t rpos,
                                   std::vector<Kept> &setup,
                                   int *bSlot, int *eSlot,
                                   std::string *bName, std::string *eName) {
    const Type *rangeType = range->type();
    const Type *cls = rangeType->unqualified();
    refuseHeldClass(cls);

    // A temporary range is what `auto &&__range` binds and keeps alive to the loop's end,
    // [class.temporary]/5: here it is built into a slot of its own, destroyed after the loop.
    pendingRangeCalls_ = RangeCalls();
    if (isGlvalue(*range)) {
        extendTemporary(*range, ".rt" + std::to_string(refTemps_++));
    } else {
        const std::string tName = ".rt" + std::to_string(refTemps_++);
        const int tSlot = declare(tName, cls, rpos);
        setup.push_back(initRangeLocal(tName, cls, tSlot, std::move(range), rpos));
        rangeBuilt_.push_back(std::make_pair(setup.size(), alive_.size()));
        range.reset(Var::local(tName, tSlot));
        range->setType(cls);
        rangeType = cls;
    }

    // [stmt.ranged]/1: members if the class has either, else `begin(r)` and `end(r)`
    // found by argument-dependent lookup.
    const bool members = lookup_.findMemberOwner(cls, "begin") != nullptr ||
                         lookup_.findMemberOwner(cls, "end") != nullptr;
    // Lookup by the argument alone: the class's own namespace, or the global one.
    const std::string::size_type cut = cls->tag().rfind("::");
    const std::string scope = cls->inNamespace() && cut != std::string::npos
                            ? cls->tag().substr(0, cut + 2) : std::string();
    if (!members && (!lookup_.hasFunctionNamed(scope + "begin") || !lookup_.hasFunctionNamed(scope + "end")))
        src_.fail(rpos, "'" + cls->describe() + "' has no 'begin' and 'end', as "
                        "members or as functions found by argument-dependent lookup, "
                        "so a range-based 'for' has nothing to walk");

    // `R *__r = &range;`
    const Type *rangePtr = types_.pointerTo(rangeType);
    const std::string rName = ".rr" + std::to_string(refTemps_++);
    const int rSlot = declare(rName, rangePtr, rpos);
    ExprPtr held(Var::local(rName, rSlot));
    held->setType(rangePtr);
    ExprPtr addr(new Unary('&', std::move(range)));
    addr->setType(rangePtr);
    ExprPtr keep(new Assign(std::move(held), std::move(addr)));
    keep->setType(rangePtr);
    setup.push_back(Kept(std::move(keep)));
    rangeBuilt_.push_back(std::make_pair(setup.size(), alive_.size()));

    // `*__r`, rebuilt for each call: an ExprPtr is used up by the one that takes it.
    auto object = [&]() {
        ExprPtr p(Var::local(rName, rSlot));
        p->setType(rangePtr);
        ExprPtr o(new Unary('*', std::move(p)));
        o->setType(rangeType);
        return o;
    };
    auto end = [&](const char *which) -> ExprPtr {
        argsDependent_ = false;     // no arguments: not the last call's
        if (members)
            return memberCallWith(object(), rangeType, which, rpos, std::vector<ExprPtr>());
        std::vector<ExprPtr> args;
        args.push_back(object());
        const Signature sig = overload_.resolveOverload(scope + which, args, rpos);
        return completeCall(scope + which, sig.symbol, nullptr, sig.returns, sig.params,
                            sig.variadic, rpos, std::move(args), false);
    };

    ExprPtr first = end("begin");
    pendingRangeCalls_.begin = first->resolved();
    const Type *iter = first->type()->unqualified();
    if (!iter->isPointer() && !iter->isStructOrUnion())
        src_.fail(rpos, "'begin' of '" + cls->describe() + "' returns '" +
                        iter->describe() + "', which is neither a pointer nor a "
                        "class an iterator can be");
    *bName = ".rb" + std::to_string(refTemps_++);
    *bSlot = declare(*bName, iter, rpos);
    setup.push_back(initRangeLocal(*bName, iter, *bSlot, std::move(first), rpos));
    rangeBuilt_.push_back(std::make_pair(setup.size(), alive_.size()));

    ExprPtr last = end("end");
    pendingRangeCalls_.end = last->resolved();
    if (last->type()->unqualified() != iter)
        src_.fail(rpos, "'begin' and 'end' of '" + cls->describe() + "' return "
                        "different types, '" + iter->describe() + "' and '" +
                        last->type()->describe() + "' - C++11's range-based 'for' "
                        "wants one type for both; C++17 relaxed that");
    *eName = ".re" + std::to_string(refTemps_++);
    *eSlot = declare(*eName, iter, rpos);
    setup.push_back(initRangeLocal(*eName, iter, *eSlot, std::move(last), rpos));
    rangeBuilt_.push_back(std::make_pair(setup.size(), alive_.size()));
    return iter;
}

// R5: a read's range over a dependent object - the replay's `.rr`, `.rb` and `.re`, the ends by the range's node for layFrame
// to type under the binding (Templates::rangeEnds) - then its variable and body; no begin or end is chosen here.
Kept Parser::dependentRangeFor(const Declared &written, const Qualifiers &quals, const Type *range, syntax::NodeId node, std::size_t rpos) {
    Declared d = written;
    const bool deduced = tmpl_.mentionsDeduced(d.type);     // `auto`, waiting as the element does; `auto &&` binds the lvalue `*it`
    if (deduced) {
        d.type = tmpl_.substituteDeduced(d.type, dependentResult());
        if (d.type->isReference()) d.type = types_.referenceTo(d.type->referent());
    }
    const Type *held = types_.pointerTo(range->isReference() ? range->referent() : range);
    refTemps_++;
    for (int k = 0; k < 3; k++) {
        declare(std::string(k == 0 ? ".rr" : k == 1 ? ".rb" : ".re") + std::to_string(refTemps_++), held, rpos);
        if (k != 0 && frameLog_ != nullptr) frameLog_->back().node = node.v;
    }
    enterScope();
    enterBlock();
    declare(d.name, d.type, d.pos, quals.alignAs);
    const syntax::NodeId loopVar = noteParts(syntax::Kind::Var, d.type->describe() + " " + d.name, d.pos, syntaxTree_.size(), d.pos);
    declaredTypes_[loopVar.v] = d.type;
    if (deduced) rangeVars_[loopVar.v] = node.v;
    noteDeclaredLocal(loopVar, d.name);
    std::vector<Kept> body;
    loopDepth_++;
    loopMarks_.push_back(alive_.size());
    breakMarks_.push_back(alive_.size());
    body.push_back(statement());
    breakMarks_.pop_back();
    loopMarks_.pop_back();
    loopDepth_--;
    leaveBlock();
    leaveScope();
    pendingRangeCalls_ = RangeCalls();
    leaveBlock();
    leaveScope();
    builtForParts_ = -1;
    return Kept(std::move(body));
}

// One of the range-for's own variables initialised from `init`: a pointer stored, a class
// built as `T v = init;` would be - by the call itself where it returns through a slot -
// and alive from here so the loop's end destroys it, and so does a `return` inside.
Kept Parser::initRangeLocal(const std::string &name, const Type *t, int off,
                               ExprPtr init, std::size_t pos) {
    std::vector<Kept> out;
    Call *made = producingCall(init.get());
    const bool owns = t->isStructOrUnion() &&
                      (t->nonTrivialCopy() || destructorOf(t) != nullptr);
    if (made != nullptr && owns && made->type()->unqualified() == t &&
        abi_.returnsIndirectly(*t, target_, made->hasThis())) {
        claimCallResult(*made, off);
        out.push_back(Kept(std::move(init)));
    } else if (owns && hasConstructors(t->tag())) {
        std::vector<ExprPtr> args;
        args.push_back(std::move(init));
        out.push_back(effectStatement(constructLocal(Declared{ name, t, pos, 0, std::string() }, off,
                                                     std::move(args), true)));
    } else {
        ExprPtr target(Var::local(name, off));
        target->setType(t);
        ExprPtr store(new Assign(std::move(target), convert(std::move(init), t)));
        store->setType(t);
        out.push_back(Kept(std::move(store)));
    }
    flushTemporaries(out);
    if (t->isStructOrUnion() && destructorOf(t) != nullptr)
        alive_.push_back(Alive{ name, off, t });
    return Kept(std::move(out));
}

Kept Parser::rangeForStatement() {
    StorageClass sc;
    Qualifiers quals;
    const Type *base = specifiers(&sc, &quals);
    Declared d = declarator(base);
    expect(":");

    const std::size_t rpos = peek().pos;
    // **A braced list as the range is an `initializer_list`** - [stmt.ranged] binds the range
    // to `auto &&`, which for braces deduces one; it is then walked as any class range is (F27d).
    const std::size_t aliveBefore = alive_.size();
    std::vector<Effect> listSetup;
    ExprPtr range;
    const bool braced = peek().is("{");
    pendingRangeCalls_ = RangeCalls();
    if (braced) {
        const std::size_t braces = at_;
        const std::size_t deduced = syntaxTree_.size();
        const Type *il = deduceBracedAuto("the range", rpos);
        at_ = braces;
        syntaxTree_.kill(deduced);      // the deduction's reading of the braces, read again below - a body it defined kept
        reviveDefinedBodies(deduced);
        const std::size_t mark = syntaxTree_.size(), lo = peek().pos;
        Init in = parseInitialiser();
        noteParts(syntax::Kind::Other, "{}", lo, mark, lo);     // the range one part, `{}` over its values
        range = buildInitializerList(il, in, rpos, listSetup);
    } else {
        range = expr();
    }
    expect(")");

    const Type *rt = range->type();
    if (patternBody_ && types_.overBound(rt)) throw SubstitutionFailure("an array whose bound depends on a template parameter");
    const syntax::NodeId rs = range->syntax();     // `r.v`, `p->v` over a dependent object: a named object's member, an lvalue
    const bool namedMember = rs.valid() && syntaxTree_.node(rs).kind == syntax::Kind::Member && syntaxTree_.node(rs).count > 0 &&
                             (syntaxTree_.text(rs) == "->" || syntaxTree_.node(syntaxTree_.child(rs, 0)).kind == syntax::Kind::Name);
    if (patternBody_ && !braced && dependentType(rt) && !rt->isArray() && (isGlvalue(*range) || namedMember) &&
        (!tmpl_.mentionsDeduced(d.type) || (d.type->isReference() ? d.type->referent() : d.type)->unqualified()->kind() == Kind::Deduced))
        return dependentRangeFor(d, quals, rt, range->syntax(), rpos);
    // `auto &&` deduces `T &` from the lvalue `*__b`; a `T &&` written out cannot bind one.
    if (d.type->kind() == Kind::RValueRef && !tmpl_.mentionsDeduced(d.type))
        src_.fail(d.pos, "'" + d.name + "' is '" + d.type->describe() + "', and each element "
                         "is an lvalue - an rvalue reference cannot bind to one");

    // **The two ends of the loop, and the only thing the two kinds of range
    // disagree about.**
    const Type *elemPtr = nullptr;
    std::vector<Kept> setup;
    appendEffects(listSetup, setup);                  // a braced range's backing array and list
    int bSlot = 0, eSlot = 0;
    std::string bName, eName;
    const std::size_t aliveMark = aliveBefore;
    rangeBuilt_.clear();

    if (rt->unqualified()->isStructOrUnion()) {
        elemPtr = classRangeEnds(std::move(range), rpos, setup,
                                 &bSlot, &eSlot, &bName, &eName);
    } else {
        if (!rt->isArray())
            src_.fail(rpos, "a range-based 'for' needs an array or a class "
                            "with 'begin' and 'end', and this is '" +
                            rt->describe() + "'");
        if (rt->length() < 0)
            src_.fail(rpos, "this array has no length, so there is nothing to "
                            "stop at");

        elemPtr = types_.pointerTo(rt->pointee());

        // `T *__b = a;` - the array decayed, evaluated here and nowhere else.
        bSlot = declare(".rb" + std::to_string(refTemps_), elemPtr, rpos);
        bName = ".rb" + std::to_string(refTemps_++);
        ExprPtr b(Var::local(bName, bSlot));
        b->setType(elemPtr);
        ExprPtr startAt(new Assign(std::move(b), decay(std::move(range))));
        startAt->setType(elemPtr);
        setup.push_back(Kept(std::move(startAt)));

        // `T *__e = __b + N;`
        eSlot = declare(".re" + std::to_string(refTemps_), elemPtr, rpos);
        eName = ".re" + std::to_string(refTemps_++);
        ExprPtr from(Var::local(bName, bSlot));
        from->setType(elemPtr);
        ExprPtr count(new Num(rt->length()));
        count->setType(types_.get(target_.sizeType()));
        // **Through `arithmetic`, not a bare Binary.** `p + 1` on an `int *` advances four
        // bytes, and that scaling lives in the helper the ordinary expression path uses.
        // Built by hand it produced a loop that read the array one byte at a time.
        ExprPtr past = arithmetic(BinOp::Add, std::move(from), std::move(count),
                                  rpos);
        ExprPtr e(Var::local(eName, eSlot));
        e->setType(elemPtr);
        ExprPtr stopAt(new Assign(std::move(e), std::move(past)));
        stopAt->setType(elemPtr);
        setup.push_back(Kept(std::move(stopAt)));
    }

    const std::vector<std::pair<std::size_t, std::size_t> > ownBuilt = rangeBuilt_;
    RangeCalls calls = pendingRangeCalls_;     // the body's own range-fors record theirs before this one's
    // A class iterator is walked by its own `!=`, `++` and `*`, [stmt.ranged]/1;
    // a pointer by the built-in ones.
    const bool classIter = elemPtr->isStructOrUnion();
    auto iterVar = [&](const std::string &n, int slot) {
        ExprPtr v(Var::local(n, slot));
        v->setType(elemPtr);
        return v;
    };
    ExprPtr deref;
    if (classIter) {
        ExprPtr it = iterVar(bName, bSlot);
        deref = overloadedUnary("*", it, rpos);
        if (deref == nullptr)
            src_.fail(rpos, "the iterator '" + elemPtr->describe() + "' has no "
                            "'operator*', which a range-based 'for' reads each element with");
        calls.deref = deref->resolved();
    } else {
        deref.reset(new Unary('*', iterVar(bName, bSlot)));
        deref->setType(elemPtr->pointee());
    }
    const Type *elem = deref->type();
    if (tmpl_.mentionsDeduced(d.type))
        d.type = tmpl_.deduceAutoFrom(d.type, types_.referenceTo(elem), d.name, d.pos);   // `*__b` is an lvalue

    // `__b != __e`
    ExprPtr cond = comparison(BinOp::Ne, iterVar(bName, bSlot), iterVar(eName, eSlot), rpos);
    if (classIter) calls.ne = cond->resolved();

    // `++__b`, or `__b = __b + 1` for a pointer
    ExprPtr step;
    if (classIter) {
        ExprPtr it = iterVar(bName, bSlot);
        step = overloadedUnary("++", it, rpos);
        if (step == nullptr)
            src_.fail(rpos, "the iterator '" + elemPtr->describe() + "' has no "
                            "prefix 'operator++', which a range-based 'for' steps with");
        calls.inc = step->resolved();
    } else {
        ExprPtr one(new Num(1LL));
        one->setType(types_.get(target_.sizeType()));
        ExprPtr next = arithmetic(BinOp::Add, iterVar(bName, bSlot), std::move(one), rpos);
        step.reset(new Assign(iterVar(bName, bSlot), std::move(next)));
        step->setType(elemPtr);
    }

    // The body, with the loop variable built from `*__b` in front of it.
    enterScope();
    enterBlock();
    const int vSlot = declare(d.name, d.type, d.pos, quals.alignAs);
    // The loop variable's `var` node, over nothing: its range was recorded before it, and its body comes after.
    const syntax::NodeId loopVar = noteParts(syntax::Kind::Var, d.type->describe() + " " + d.name, d.pos, syntaxTree_.size(), d.pos);
    declaredTypes_[loopVar.v] = d.type;
    noteDeclaredLocal(loopVar, d.name);
    ExprPtr take;
    if (d.type->isReference()) {
        // **`T &x : a` binds x to the element** - [stmt.ranged]/1 - so the
        // slot holds the element's address, read through as every reference is.
        const Type *slotType = types_.pointerTo(d.type->referent());
        ExprPtr var(Var::local(d.name, vSlot));
        var->setType(slotType);
        ExprPtr where = classIter
            ? bindReference(d.type, std::move(deref), d.pos, "'" + d.name + "'")
            : convert(iterVar(bName, bSlot), slotType);
        take.reset(new Assign(std::move(var), std::move(where)));
        take->setType(slotType);
    } else {
        ExprPtr at = std::move(deref);
        // A class variable made from another class's element by a converting constructor: which, under the `var` (M3b.2).
        if (d.type->unqualified()->isStructOrUnion() && elem->unqualified() != d.type->unqualified())
            if (const Signature *ctor = convertingConstructor(d.type, *at, d.pos))
                noteConvertedBuilt(loopVar, d.type->unqualified(), *ctor);
        ExprPtr var(Var::local(d.name, vSlot));
        var->setType(d.type);
        take.reset(new Assign(std::move(var), convert(std::move(at), d.type)));
        take->setType(d.type);
    }

    std::vector<Kept> body;
    body.push_back(Kept(std::move(take)));
    loopDepth_++;
    loopMarks_.push_back(alive_.size());
    breakMarks_.push_back(alive_.size());
    body.push_back(statement());
    breakMarks_.pop_back();
    loopMarks_.pop_back();
    loopDepth_--;
    leaveBlock();
    leaveScope();
    Kept inside(std::move(body));

    setup.push_back(loopStatement(Kept(), std::move(cond), std::move(step), std::move(inside)));
    const bool classCalls = (!classIter || (calls.ne != 0 && calls.deref != 0 && calls.inc != 0)) && !rt->isArray();
    pendingRangeCalls_ = classCalls ? calls : RangeCalls();
    // The range temporary and the iterators die after the loop, in the reverse order,
    // and on the way out of an exception too - a cleanup region from where each was built.
    if (alive_.size() != aliveMark) {
        if (target_.microsoftNames() && inHandlerBody_)
            src_.fail(rpos, "a range-based 'for' whose range or iterator has a destructor, "
                            "inside a 'catch' handler, is not supported yet for "
                            "x86_64-windows - a cleanup there is a funclet, and the "
                            "handler is one already");
        std::vector<std::pair<std::size_t, std::size_t> > built;
        for (std::size_t i = 0; i < ownBuilt.size(); i++)
            if (ownBuilt[i].second > aliveMark &&
                (built.empty() || built.back().second != ownBuilt[i].second))
                built.push_back(ownBuilt[i]);
        emitDestructors(setup, aliveMark, rpos);
        setup = target_.microsoftNames()
                    ? wrapMsCleanups(std::move(setup), built, aliveMark, rpos)
                    : wrapCleanups(std::move(setup), built, aliveMark, rpos);
        alive_.resize(aliveMark);
    }

    leaveBlock();
    leaveScope();
    Kept whole(std::move(setup));
    builtForParts_ = -1;
    return whole;
}

namespace {
// The flag has to come back off however the declaration ends, because a
// diagnostic raised inside a Trial is a substitution failure and unwinds.
struct ConditionFlag {
    bool &f;
    explicit ConditionFlag(bool &b) : f(b) { f = true; }
    ~ConditionFlag() { f = false; }
};
}

// **[stmt.select]/2: an `if` may declare a name in its condition**, and that
// name is in scope in both arms.
ExprPtr Parser::ifConditionDeclaration(std::vector<Kept> &setup, syntax::NodeId *decl) {
    std::string name;
    {
        ConditionFlag guard(conditionDecl_);
        conditionName_.clear();
        setup.push_back(declaration(decl));
        name = conditionName_;
    }
    ExprPtr v = objectRef(name);
    if (v == nullptr)
        src_.fail(peek().pos, "'" + name + "' was declared in this condition "
                              "and cannot be read back");
    return v;
}

// **[stmt.iter]/2 creates and destroys the variable on every turn**, which is
// the whole difference from the `if` form: hoisting the initialiser out would
// evaluate it once and then loop for ever on the value it got.
ExprPtr Parser::whileConditionDeclaration() {
    StorageClass sc;
    Qualifiers quals;
    const Type *base = specifiers(&sc, &quals);
    if (sc != StorageNone)
        src_.fail(peek().pos, "a condition declares an ordinary object, so it "
                              "may not have a storage class");
    Declared d = declarator(base);
    if (d.name.empty())
        src_.fail(d.pos, "a condition declares a name and this declares none");
    if (!consume("="))
        src_.fail(peek().pos, "'" + d.name + "' is declared in a condition and "
                              "has no initialiser - there would be nothing "
                              "to test");
    const std::size_t mark = syntaxTree_.size();
    ExprPtr init = decay(assign());
    if (tmpl_.mentionsDeduced(d.type))
        d.type = tmpl_.deduceAutoFrom(d.type, tmpl_.deductionArgType(*init), d.name, d.pos);
    // A class would have to be constructed and destroyed once per turn, and the construction is
    // written where the test is - so it is refused here and not in an `if`, where the object is
    // built once and the ordinary declaration path does all of it.
    if (d.type->isStructOrUnion() || d.type->isReference() || d.type->isArray())
        src_.fail(d.pos, "a '" + d.type->describe() + "' declared in the "
                         "condition of a loop is not supported yet - "
                         "[stmt.iter] builds it afresh on every turn, and only "
                         "a scalar can be written where the test is");
    const int slot = declare(d.name, d.type, d.pos, quals.alignAs);
    locals_.back().isConst = d.type->isConst();
    // The condition's `decl` over its `var` over the initialiser, as an `if`'s declaration is noted (M3b.2).
    const syntax::NodeId var = noteParts(syntax::Kind::Var, d.type->describe() + " " + d.name, d.pos, mark, d.pos);
    declaredTypes_[var.v] = d.type;
    noteDeclaredLocal(var, d.name);
    noteParts(syntax::Kind::DeclStmt, "", d.pos, mark, d.pos);
    ExprPtr x(Var::local(d.name, slot));
    x->setType(d.type);
    ExprPtr set(new Assign(std::move(x), convert(std::move(init), d.type)));
    set->setType(d.type);
    return set;
}

Kept Parser::forStatement() {
    const std::size_t pos = peek().pos;
    expect("for");
    expect("(");
    enterScope();
    enterBlock(pos);
    // What the init-statement builds lives to the end of the for statement and no further.
    const std::size_t aliveAtEntry = alive_.size();

    builtForParts_ = -1;
    if (atRangeFor()) return rangeForStatement();

    Kept init;
    if (!consume(";")) {
        if (atDeclarationStart()) init = declaration();
        else { ExprPtr e = endFullExpression(expr()); expect(";"); init = Kept(std::move(e)); }
    }

    // [stmt.for]/1 converts the condition contextually, as `while` does: `for (; getline(in, l);)` (M1).
    ExprPtr cond;
    if (!peek().is(";")) {
        const std::size_t cpos = peek().pos;
        // [stmt.for]/1 takes a condition's declaration as `while` does: made afresh each turn, in the for's scope.
        ExprPtr c = atConditionDeclaration() ? whileConditionDeclaration() : decay(expr());
        cond = contextualScalar(endFullExpression(std::move(c)), cpos, "this condition");
    }
    expect(";");

    ExprPtr step;
    if (!peek().is(")")) step = endFullExpression(decay(expr()));
    expect(")");

    // The mark is taken after the init-statement: `for (S s; ...)` builds s
    // once for the whole loop, and a break must not destroy it.
    loopDepth_++;
    loopMarks_.push_back(alive_.size());
    breakMarks_.push_back(alive_.size());
    Kept body = statement();
    breakMarks_.pop_back();
    loopMarks_.pop_back();
    loopDepth_--;

    leaveBlock();
    leaveScope();
    if (alive_.size() == aliveAtEntry) {
        builtForParts_ = (init ? 1 : 0) | (cond != nullptr ? 2 : 0) | (step != nullptr ? 4 : 0);
        return loopStatement(std::move(init), std::move(cond), std::move(step), std::move(body));
    }

    // **`for (S s; ...)` destroys s when the loop is done**, the way a block destroys what it built
    // at its '}' - and on the way out of an exception, so the init stands in front of the loop, in
    // the statement's scope, and the loop is a cleanup region from there, as an `if`'s condition is.
    std::vector<Kept> steps;
    const int partsAfterInit = (cond != nullptr ? 2 : 0) | (step != nullptr ? 4 : 0);
    steps.push_back(std::move(init));
    steps.push_back(loopStatement(Kept(), std::move(cond), std::move(step), std::move(body)));
    const std::vector<std::pair<std::size_t, std::size_t> > built(1, std::make_pair(std::size_t(1), alive_.size()));
    emitDestructors(steps, aliveAtEntry, pos);
    steps = target_.microsoftNames() ? wrapMsCleanups(std::move(steps), built, aliveAtEntry, pos)
                                     : wrapCleanups(std::move(steps), built, aliveAtEntry, pos);
    alive_.resize(aliveAtEntry);
    hoistedForParts_ = 1 | partsAfterInit;
    builtForParts_ = -1;
    return Kept(std::move(steps));
}

// **`static_assert(cond, "message");` - a declaration that declares nothing and emits
// nothing.** The message is required in C++11, so the one-argument form is refused by
// name; the condition must be an integral constant expression, narrower than the rule.

Kept Parser::switchStatement() {
    std::size_t pos = peek().pos;
    expect("switch");
    expect("(");
    // [stmt.select]/2: a declaration here is in scope to the switch's end, so the switch goes in a block of its own.
    const bool declares = atConditionDeclaration();
    std::vector<Kept> setup;
    ExprPtr cond;
    if (declares) {
        enterScope();
        enterBlock();
        const std::size_t aliveAtEntry = alive_.size();
        cond = ifConditionDeclaration(setup);
        if (alive_.size() != aliveAtEntry || !cond->type()->isInteger())
            src_.fail(pos, "a switch's condition declaring a '" + cond->type()->describe() +
                           "' is not supported yet - only an integer or an enumeration is");
    } else {
        cond = contextualScalar(endFullExpression(decay(expr())), pos, "this condition");
    }
    if (!cond->type()->isInteger())
        src_.fail(pos, "a switch needs an integer, not '" +
                       cond->type()->describe() + "'");
    const Type *governing = promote(cond->type());
    cond = convert(std::move(cond), governing);
    expect(")");

    switches_.push_back(SwitchCtx{ {}, false, governing, jumpGuards() });
    switchDepth_++;
    breakMarks_.push_back(alive_.size());
    Kept body = statement();
    breakMarks_.pop_back();
    switchDepth_--;

    switches_.pop_back();
    // The switch is lowered from its syntax; its parts are kept here, where nothing reads them.
    std::vector<Kept> parts;
    parts.push_back(std::move(body));
    parts.push_back(effectStatement(Effect(std::move(cond))));
    Kept made(std::move(parts));
    if (!declares) return made;
    leaveBlock();
    leaveScope();
    setup.push_back(std::move(made));
    Kept b(std::move(setup));
    return Kept(std::move(b));
}

Kept Parser::caseLabel() {
    std::size_t pos = peek().pos;
    bool isDefault = consume("default");
    if (!isDefault) expect("case");

    if (switches_.empty())
        src_.fail(pos, isDefault ? "'default' is not inside a switch"
                                 : "'case' is not inside a switch");

    long long value = 0;
    bool standsIn = false;     // a read's label over the parameters: its value is the binding's, held twice by Templates::casesUnder
    if (isDefault) {
        if (switches_.back().deflt)
            src_.fail(pos, "a switch has only one 'default'");
    } else {
        // [stmt.switch]/2: a converted constant expression, and a scoped enumeration converts to and from nothing.
        const Type *governing = switches_.back().governing;
        const std::size_t at = peek().pos;
        ExprPtr e = decay(conditional());
        const Type *et = e->type()->unqualified();
        if ((governing->isScopedEnumeration() || et->isScopedEnumeration()) &&
            et != governing->unqualified())
            src_.fail(at, "value of type '" + et->describe() + "' is not implicitly "
                          "convertible to '" + governing->describe() + "'");
        long long folded;
        const sema::Constexpr::StandIn standIn(constant_, valueDependentRead(syn(e)));
        if (!constant_.fold(*e, &folded, at))
            src_.fail(at, "expected a case value, and this is not an integer constant expression");
        value = constant_.narrowTo(folded, governing);
        standsIn = valueWaits(syn(e));
        for (long long v : switches_.back().values)
            if (v == value && !standsIn)
                src_.fail(pos, "duplicate case value " + std::to_string(value));
    }
    expect(":");

    // **Every case label is a jump from the `switch`**, so what is in scope
    // here and was not there has been jumped past. [stmt.dcl]/3 names the
    // switch alongside goto, and clang refuses it the same way.
    checkJump(switches_.back().guards, jumpGuards(), pos,
              isDefault ? std::string("'default:'")
                        : "'case " + std::to_string(value) + ":'",
              "the 'switch'");

    // A declaration is a statement in C++, so a label may stand before one;
    // the rule that it may not was C's (the cl review's A10).
    if (peek().is("}"))
        src_.fail(peek().pos, "a label must be followed by a statement");

    Kept body = atDeclarationStart() ? declaration() : statement();

    builtCase_ = CaseFacts{ value, isDefault, caseIds_++ };
    SwitchCtx &sw = switches_.back();
    if (isDefault) sw.deflt = true;
    else if (!standsIn) sw.values.push_back(value);
    return labelStatement(std::string(), std::move(body));
}

Kept Parser::gotoLabel() {
    std::size_t pos = peek().pos;
    std::string name = expectIdent("a label");
    expect(":");

    for (const LabelDef &l : labels_)
        if (l.name == name)
            src_.fail(pos, "label '" + name + "' is defined twice in this function");
    labels_.push_back(LabelDef{ name, pos, jumpGuards(), alive_, nullptr, true, std::string() });

    // A declaration is a statement in C++, so a label may stand before one;
    // the rule that it may not was C's (the cl review's A10).
    if (peek().is("}"))
        src_.fail(peek().pos, "a label must be followed by a statement");

    return labelStatement(name, atDeclarationStart() ? declaration() : statement());
}

// **[stmt.dcl]/3: a jump may not enter the scope of an initialised object.** All three
// jumps this compiler has fall under it, and clang refuses each. The test is set
// membership: refused when the label's live list holds one the origin's does not.
std::vector<Parser::JumpGuard> Parser::jumpGuards() const {
    std::vector<JumpGuard> out;
    for (const Local &l : locals_)
        if (l.guardsJump) out.push_back(JumpGuard{ l.name, l.serial, 0 });
    // An open `try` block or handler, keyed by where it begins: no local's serial is negative.
    for (std::size_t p : tryFrom_) out.push_back(JumpGuard{ "", -2 * static_cast<int>(p) - 1, 1 });
    for (std::size_t p : handlerFrom_) out.push_back(JumpGuard{ "", -2 * static_cast<int>(p) - 2, 2 });
    return out;
}

// A jump that leaves a scope destroys what the scope built, innermost first, before it goes.
void Parser::endCatches(std::vector<Kept> &into, int count) {
    // **Nothing to call on the Microsoft ABI**: a handler there is a funclet
    // and the runtime ends the catch when it returns, so the counts this asks
    // for are used only to refuse the jumps that would leave one early.
    if (target_.microsoftNames()) return;
    for (int i = 0; i < count; i++)
        into.push_back(Kept(
            runtimeCall("__cxa_end_catch", types_.get(Kind::Void),
                        std::vector<ExprPtr>())));
}

// **Where an exception leaving this point goes, in this frame.**
std::string Parser::unwindTarget(int *ptrSlot, int *selSlot) const {
    if (!handlerResumeLabel_.empty()) {
        *ptrSlot = handlerResumePtr_;
        *selSlot = handlerResumeSel_;
        handlerResumeUsed_ = true;
        return handlerResumeLabel_;
    }
    if (!tryChainLabel_.empty()) {
        *ptrSlot = tryChainPointerSlot_;
        *selSlot = tryChainSelectorSlot_;
        return tryChainLabel_;
    }
    return std::string();
}

// **A `break` leaves a handler exactly when the loop or switch it breaks out
// of was entered before that handler was.**
int Parser::handlersLeftByBreak() const {
    int left = 0;
    for (std::size_t i = handlerLoopDepth_.size(); i-- > 0; ) {
        if (loopDepth_ != handlerLoopDepth_[i] ||
            switchDepth_ != handlerSwitchDepth_[i]) break;
        left++;
    }
    return left;
}

int Parser::handlersLeftByContinue() const {
    int left = 0;
    for (std::size_t i = handlerLoopDepth_.size(); i-- > 0; ) {
        if (loopDepth_ != handlerLoopDepth_[i]) break;
        left++;
    }
    return left;
}

std::string Parser::msExitLabel(std::string &label, const char *kind) {
    if (label.empty()) label = std::string("$ms") + kind + std::to_string(refTemps_++);
    return label;
}

Kept Parser::jumpLeaving(Kept jump, std::size_t mark, std::size_t pos,
                            int endsCatches) {
    std::vector<Kept> steps;
    emitDestructors(steps, mark, pos);
    endCatches(steps, endsCatches);
    if (steps.empty()) return jump;
    steps.push_back(std::move(jump));
    Kept b(std::move(steps));
    return b;
}

void Parser::checkJump(const std::vector<JumpGuard> &from,
                       const std::vector<JumpGuard> &to, std::size_t pos,
                       const std::string &jump, const std::string &origin) const {
    // C90 (6.6.6.4) lets a jump pass an initialisation: the object is then indeterminate, and nothing is destroyed.
    if (rules().jumpMayPassInitialisation()) return;
    for (const JumpGuard &g : to) {
        bool inScopeAtOrigin = false;
        for (const JumpGuard &f : from)
            if (f.serial == g.serial) { inScopeAtOrigin = true; break; }
        if (inScopeAtOrigin) continue;
        if (g.region != 0)
            src_.fail(pos, jump + " enters a " + (g.region == 1 ? "'try' block" : "'catch' handler") +
                           " from outside it - [except.handle]/2 lets a jump leave one and never "
                           "enter it; put the label outside it");
        src_.fail(pos, jump + " jumps past the initialisation of '" + g.name +
                       "', which is in scope at the label and not at " +
                       origin + " - a jump may not enter the scope of a "
                       "variable that has an initialiser, a constructor or a "
                       "destructor, because the object would be used and "
                       "destroyed without ever having been built. Declare '" +
                       g.name + "' before " + origin + ", or put it in a "
                       "block that ends before the label");
    }
}

// **The jump destroys what it leaves, and cannot yet know what that is**: a forward label has not
// been read, so the goto is an empty block resolveGotos() fills, destructors and jump alike.
Kept Parser::gotoStatement(const std::string &name, std::size_t pos, bool destroys) {
    Kept cleanups = Kept(std::vector<Kept>());
    LabelDef g{ name, pos, jumpGuards(), alive_, cleanups.held(), destroys, std::string() };
    // Inside a Microsoft handler the jump may leave the funclet, by an exit its `try` places after it.
    if (inMsHandler_ && msExit_ != nullptr) {
        std::string exit;
        g.msExit = msExitLabel(exit, "goto");
        msExit_->gotos.push_back(std::make_pair(g.msExit, name));
    }
    gotos_.push_back(g);
    return cleanups;
}

void Parser::resolveGotos() {
    for (const LabelDef &g : gotos_) {
        const LabelDef *target = nullptr;
        for (const LabelDef &l : labels_)
            if (l.name == g.name) { target = &l; break; }
        if (target == nullptr)
            src_.fail(g.pos, "no label '" + g.name + "' in this function");
        checkJump(g.guards, target->guards, g.pos, "'goto " + g.name + "'",
                  "the goto");

        // **A goto out of a scope destroys what it leaves**, innermost first, in the
        // block left in front of the Goto for them: alive at the goto and not at the
        // label is left behind, alive at both is stayed inside. Never twice.
        for (std::size_t i = g.destroys ? g.alive.size() : 0; i > 0; i--) {
            const Alive &a = g.alive[i - 1];
            bool atLabel = false;
            for (const Alive &b : target->alive)
                if (b.offset == a.offset) { atLabel = true; break; }
            if (atLabel) continue;
            std::vector<Effect> made;
            std::vector<Kept> call;
            destroyObject(made, a, g.pos);
            appendEffects(made, call);
            for (std::size_t k = 0; k < call.size(); k++)
                g.cleanups->append(std::move(call[k]));
        }
        // **And it ends the handling of each handler it leaves**, [except.handle]/16: a call each on
        // Itanium; a Microsoft funclet is left for the exit its parent jumps on from.
        int leaves = 0;
        for (const JumpGuard &f : g.guards) {
            bool kept = f.region != 2;
            for (const JumpGuard &t : target->guards) kept = kept || t.serial == f.serial;
            leaves += kept ? 0 : 1;
        }
        if (leaves > 0 && !g.msExit.empty()) {
            g.cleanups->append(jumpStatement(g.msExit));
            continue;
        }
        std::vector<Kept> ends;
        endCatches(ends, leaves);
        for (std::size_t k = 0; k < ends.size(); k++) g.cleanups->append(std::move(ends[k]));
        g.cleanups->append(jumpStatement(g.name));
    }
    labels_.clear();
    gotos_.clear();
}

Kept Parser::block(bool functionTry) {
    std::size_t pos = peek().pos;
    const Nesting deep(this, pos, "block");
    const std::size_t mark = syntaxTree_.size();
    if (!functionTry) expect("{");
    enterScope();
    // A `using namespace` written inside this block reaches the '}' and no
    // further - [namespace.udir]/2 - so the list is cut back to what it held
    // on the way in.
    const std::size_t usingAtEntry = lookup_.usingNamespaces_.size();
    const std::size_t aliveAtEntry = alive_.size();
    const int serialAtEntry = localSerial_;     // R5-e: the locals this block declares are past it (layFrame's 'W')
    bool isBody = atFunctionBody_;
    atFunctionBody_ = false;
    // The regions of a function body reach back to its by-value parameters
    // on the target whose callee destroys them; every other block's start at
    // what was alive when it opened.
    const std::size_t regionFrom = isBody && bodyCleanupFrom_ < aliveAtEntry
                                 ? bodyCleanupFrom_ : aliveAtEntry;
    if (!isBody) enterBlock(pos);
    // **Where each object became alive**, as a statement index and how many were alive
    // after it. A cleanup region runs from one of these to the next and destroys
    // exactly what was built by then, so an exception cannot destroy what is not.
    std::vector<std::pair<std::size_t, std::size_t> > built;
    std::vector<std::size_t> tryAt;
    std::vector<Kept> body;
    // **What this block's statements made and destroyed within themselves.**
    std::vector<Temporary> temps;
    std::vector<Temporary> outer;
    outer.swap(statementTemps_);
    const int groupOuter = placedGroup_;
    const bool placedOuter = placedHere_;
    placedGroup_ = ++placedGroups_, placedHere_ = false;
    while (functionTry ? body.empty() : !peek().is("}")) {
        if (peek().kind == TokenKind::End)
            src_.fail(peek().pos, "unclosed '{'");
        const std::size_t aliveBefore = alive_.size();
        blockOwesFrom_ = regionFrom;
        blockStatementAt_ = at_;
        bool madeTry = false;
        body.push_back(atDeclarationStart() ? declaration() : statement(&madeTry));
        // **A `try` is not covered by a cleanup region, it answers for
        // itself.**
        if (madeTry) tryAt.push_back(body.size() - 1);
        for (std::size_t k = 0; k < statementTemps_.size(); k++)
            temps.push_back(statementTemps_[k]);
        statementTemps_.clear();
        if (alive_.size() > aliveBefore)
            built.push_back(std::make_pair(body.size(), alive_.size()));
    }
    statementTemps_.swap(outer);
    // A region has to cover the statements that made them, and the first may
    // be before anything was alive - so the regions start at the top of the
    // block rather than at the first construction.
    if ((!temps.empty() || regionFrom != aliveAtEntry) &&
        (built.empty() || built[0].first != 0))
        built.insert(built.begin(), std::make_pair(std::size_t(0), aliveAtEntry));

    // Everything this block constructed is destroyed here, last first.
    emitDestructors(body, aliveAtEntry, peek().pos);
    // A read's block of `new (p) T(x)` and no cleanup: the slot wrapCleanups lays where one binds to a guard (layFrame's 'H').
    if (patternBody_ && placedHere_ && built.empty() && handlerResumeLabel_.empty() && tryChainLabel_.empty())
        logFrame('H', types_.pointerTo(types_.get(Kind::Void)), 0, frameSize_, placedGroup_);
    // R5-e: a block end with no cleanup, where a local of a dependent class may be destructible: wrapCleanups' slot, if so
    if (built.empty() && handlerResumeLabel_.empty() && tryChainLabel_.empty())
        logFrame('W', types_.pointerTo(types_.get(Kind::Void)), 0, frameSize_, serialAtEntry);
    placedGroup_ = groupOuter, placedHere_ = placedOuter;

    if (!built.empty()) {
        // **A `try` among these statements is split around, not refused.** It
        // is a row of its own and its pad destroys what it found alive.
        // A cleanup inside a handler is a funclet the handler's opens, its state under the handler's - cl's shape.
        body = target_.microsoftNames()
                   ? wrapMsCleanups(std::move(body), built, regionFrom, pos,
                                    temps)
                   : wrapCleanups(std::move(body), built, regionFrom, pos,
                                  temps, tryAt);
    }
    alive_.resize(aliveAtEntry);
    lookup_.usingNamespaces_.erase(lookup_.usingNamespaces_.begin() + static_cast<long>(usingAtEntry), lookup_.usingNamespaces_.end());

    if (!functionTry) expect("}");
    if (!isBody) leaveBlock();
    leaveScope();
    noteParts(syntax::Kind::Block, "", pos, mark, pos);
    return Kept(std::move(body));
}

// [dcl.constexpr]/3's "do not define classes or enumerations": a brace among the tokens read since `from`.
bool Parser::definesType(std::size_t from) const {
    for (std::size_t i = from; i < at_; i++)
        if (tokens_[i].is("{")) return true;
    return false;
}

// **The syntax of a statement** (M2 step 2): its kind is what its first tokens say, its parts what its parse recorded.
syntax::Kind Parser::statementKindAhead(std::string *text) const {
    static const struct { const char *word; syntax::Kind kind; } kWords[] = {
        { "if", syntax::Kind::If }, { "while", syntax::Kind::While }, { "do", syntax::Kind::Do },
        { "for", syntax::Kind::For }, { "switch", syntax::Kind::Switch }, { "case", syntax::Kind::Case },
        { "default", syntax::Kind::Default }, { "break", syntax::Kind::Break },
        { "continue", syntax::Kind::Continue }, { "return", syntax::Kind::Return },
        { "goto", syntax::Kind::Goto }, { "try", syntax::Kind::Try }, { ";", syntax::Kind::Null },
        { "static_assert", syntax::Kind::DeclStmt }, { "using", syntax::Kind::DeclStmt },
        { "namespace", syntax::Kind::DeclStmt }, { "{", syntax::Kind::Other },
    };
    if (peek().is("goto")) *text = peekAt(1).text;
    for (const auto &w : kWords)
        if (peek().is(w.word)) { if (w.kind == syntax::Kind::DeclStmt) *text = w.word; return w.kind; }
    if (peek().kind == TokenKind::Ident && peekAt(1).is(":")) { *text = peek().text; return syntax::Kind::Label; }
    return syntax::Kind::ExprStmt;
}

Kept Parser::statement(bool *madeTry) {
    if (madeTry != nullptr) *madeTry = false;
    std::size_t pos = peek().pos;
    // An `else if` chain is one statement under another, each arm a level.
    const Nesting deep(this, pos, "statement");
    const std::size_t mark = syntaxTree_.size();
    std::string text;
    syntax::Kind kind = statementKindAhead(&text);
    const bool throws = peek().is("throw");
    Kept s = statementBody();
    if (typedefDeclared_) kind = syntax::Kind::Typedef;
    typedefDeclared_ = false;
    if (madeTry != nullptr) *madeTry = kind == syntax::Kind::Try && builtTry_;
    const int builtFor = kind == syntax::Kind::For ? builtForParts_ : -1;
    const bool builtCase = (kind == syntax::Kind::Case || kind == syntax::Kind::Default) && builtCase_.id >= 0;
    if (kind == syntax::Kind::Other) return s;
    // `throw e;` is an expression statement whose expression is the throw.
    if (throws) noteParts(syntax::Kind::Throw, "", pos, mark, pos);
    const syntax::NodeId noted = noteParts(kind, text, pos, mark, pos);
    if (kind == syntax::Kind::Return && pendingReturnBuilt_.form != 0) returnBuilt_[noted.v] = pendingReturnBuilt_;
    if (kind == syntax::Kind::Return) plainReturn_ = PlainReturn{ noted.v, pendingPlainReturn_ };
    pendingPlainReturn_ = nullptr;
    pendingReturnBuilt_ = ReturnBuilt();
    // [stmt.return]/2: the constructor `return { ... };` reached, the braces' record, under the return's own node.
    const std::map<std::uint32_t, TemporaryBuilt>::const_iterator braced =
        kind == syntax::Kind::Return && pendingReturnBraces_ != 0 ? bracedBuilt_.find(static_cast<std::uint32_t>(pendingReturnBraces_)) : bracedBuilt_.end();
    if (braced != bracedBuilt_.end()) temporaryBuilt_[noted.v] = braced->second;
    // An aggregate's braces built member by member, its record under the return's node too, for the SSA lowering (M3b.7).
    if (kind == syntax::Kind::Return && pendingReturnBraces_ != 0 && listsAt_.count(static_cast<std::uint32_t>(pendingReturnBraces_)))
        listBuilt_[noted.v] = listsAt_[static_cast<std::uint32_t>(pendingReturnBraces_)];
    pendingReturnBraces_ = 0;
    pendingReturnEmpty_.clear();
    if (builtFor >= 0) forParts_[noted.v] = builtFor;
    // The init hoisted in front of the loop, which is no longer the statement the parser returned: its parts as written.
    if (kind == syntax::Kind::For && hoistedForParts_ != 0) forParts_[noted.v] = hoistedForParts_;
    hoistedForParts_ = 0;
    if (kind == syntax::Kind::For && pendingRangeCalls_.begin != 0 && pendingRangeCalls_.end != 0)
        rangeCalls_[noted.v] = pendingRangeCalls_;
    pendingRangeCalls_ = RangeCalls();
    if (builtCase) caseFacts_[noted.v] = builtCase_;
    return s;
}

// **`try` is a block, a landing pad, and no new statement machinery.**
Kept Parser::tryStatement(std::size_t pos, const std::function<Kept()> &bodyFn, bool rethrows,
                             const std::string &spec) {
    // What is alive when the `try` is reached, and from where it is this `try`'s to destroy: the block it is a
    // statement of splits its region around it, and every block outside that one still covers it.
    const std::size_t aliveOutside = alive_.size();
    const std::size_t owesFrom = bodyFn ? bodyCleanupFrom_
                                        : std::max(bodyCleanupFrom_, std::min(blockOwesFrom_, aliveOutside));
    // **The two ABIs disagree about who picks the handler**, so this reads one grammar
    // and builds two shapes: Itanium's if/else chain on a selector, and Microsoft's
    // handlers kept whole for the runtime to call.
    const bool microsoft = target_.microsoftNames();
    functionHasTry_ = true;
    // Inside a handler is inside a funclet: its handlers are funclets the handler's opens, nested (M1).

    const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
    // **A nested `try` shares the slots of the one it sits in.**
    const bool nested = !microsoft && !tryChainLabel_.empty();
    const int pointerSlot = nested ? tryChainPointerSlot_
                                   : allocateFrameSlot(voidPtr);
    const int selectorSlot = nested ? tryChainSelectorSlot_
                                    : allocateFrameSlot(types_.intType());
    functionHasPads_ = true;

    // **The chain the body's cleanup rows hand over to.**
    const std::string chainLabel = "$chain" + std::to_string(refTemps_++);
    // **The chain of the `try` this one sits inside**, captured before this
    // statement overwrites it. A nested `try` that matches nothing must reach
    // the enclosing handlers rather than leave the frame.
    const std::string enclosingChain = tryChainLabel_;
    const std::string wasChain = tryChainLabel_;
    const int wasPtr = tryChainPointerSlot_, wasSel = tryChainSelectorSlot_;
    const std::size_t wasAliveFrom = tryChainAliveFrom_;
    // **Inside this body the innermost answer is this `try`'s own chain**, not
    // the pad of a handler this `try` happens to sit in - that one is reached
    // from the end of this chain, a step further out.
    const std::string wasHandlerLabel = handlerResumeLabel_;
    const int wasHandlerPtr = handlerResumePtr_, wasHandlerSel = handlerResumeSel_;
    if (!microsoft) {
        tryChainLabel_ = chainLabel;
        tryChainPointerSlot_ = pointerSlot;
        tryChainSelectorSlot_ = selectorSlot;
        tryChainAliveFrom_ = aliveOutside;
        handlerResumeLabel_.clear();
    }

    const bool wasInTry = inTryBody_;
    inTryBody_ = true;
    if (!bodyFn && !peek().is("{"))
        src_.fail(peek().pos, "'try' takes a block");
    tryFrom_.push_back(peek().pos);
    Kept body = bodyFn ? bodyFn() : block();
    tryFrom_.pop_back();
    inTryBody_ = wasInTry;
    handlerResumeLabel_ = wasHandlerLabel;
    handlerResumePtr_ = wasHandlerPtr;
    handlerResumeSel_ = wasHandlerSel;

    // Off before the handlers: a handler's block is not inside this row.
    tryChainLabel_ = wasChain;
    tryChainPointerSlot_ = wasPtr;
    tryChainSelectorSlot_ = wasSel;
    tryChainAliveFrom_ = wasAliveFrom;

    if (spec.empty() && !peek().is("catch"))
        src_.fail(peek().pos, "a 'try' needs at least one 'catch'");

    // Read the handlers innermost-last, so the chain can be built from the
    // bottom: what nothing matches is _Unwind_Resume, and each handler wraps
    // what came before it as its else.
    struct Handler {
        std::string type;         // the _ZTI symbol, empty for catch (...)
        Kept stmt;
    };
    std::vector<Handler> handlers;
    std::vector<Kept> msHeld;   // a Microsoft handler's statements, kept with its try: resolveGotos fills a goto's cleanups late
    MsExit msExit;
    std::vector<int> indices;
    bool sawCatchAll = false;

    // **A `throw(T...)` list is a handler of no type of its own**: the table's filter, the selector negative.
    if (!spec.empty()) {
        indices.push_back(-1);
    }
    while (spec.empty() && peek().is("catch")) {
        const std::size_t cpos = peek().pos;
        at_++;
        expect("(");
        const std::size_t handlerMark = syntaxTree_.size();
        if (sawCatchAll)
            src_.fail(cpos, "'catch (...)' matches everything, so a handler "
                            "after it could never run");

        Handler h;
        // Where `alive_` stood before the caught object, if it turns out to be
        // one: everything from here is this handler's to destroy, and nothing
        // outside it may see the entry.
        const std::size_t aliveBeforeCaught = alive_.size();
        std::string caughtName;
        const Type *caught = nullptr;      // what the type_info names
        const Type *declaredType = nullptr; // what the handler's own name is
        bool byRef = false;
        if (consume("...")) {
            sawCatchAll = true;
        } else {
            StorageClass sc;
            Qualifiers quals;
            const Type *base = specifiers(&sc, &quals);
            Declared d = declarator(base, true);
            // [except.handle]/1: the exception object belongs to the runtime and
            // outlives the handler, so there is nothing here to take apart.
            if (d.type->isRValueReference())
                src_.fail(d.pos, "a handler cannot catch by rvalue reference - "
                                 "the exception object is the runtime's, so "
                                 "catch by value or by 'const &'");
            // **A handler of type `cv T &` matches exactly what `T` matches** - [except.handle]/3 -
            // so the type_info names the referent with its qualifiers off, and the reference is a
            // slot holding the pointer the runtime already has.
            byRef = d.type->isReference();
            declaredType = byRef ? d.type : d.type->unqualified();
            caught = byRef ? d.type->referent()->unqualified()
                           : d.type->unqualified();
            // A reference to a pointer would bind to what the runtime hands
            // back for a pointer - the value, not the object - so it is refused.
            if (byRef && caught->isPointer())
                src_.fail(d.pos, "catching a pointer by reference - '" +
                                 d.type->describe() + "' - is not supported "
                                 "yet: the runtime hands a handler the pointer "
                                 "itself, so catch it by value");
            // The Itanium type_info is emitted by asking for it, so the Microsoft
            // ABI - which names a type descriptor instead - must not ask.
            std::string why;
            if (!microsoft) {
                h.type = classes_.typeInfoSymbolFor(caught, cpos, &why);
                if (h.type.empty())
                    src_.fail(cpos, "'catch' cannot name this type: " + why);
            }
            caughtName = d.name;
        }
        expect(")");
        indices.push_back(typeIndexFor(h.type));

        // The handler's own scope, holding the caught object if it was named.
        enterScope();
        enterBlock();
        std::vector<Kept> steps;

        // **The Microsoft handler is the block and nothing else.** The runtime has
        // chosen it, made the caught object in the slot the table names, and ends the
        // catch when the funclet returns - so the three Itanium calls are not here.
        if (microsoft) {
            MsHandler mh;
            mh.pos = cpos;
            if (caught != nullptr) {
                MicrosoftThrow names;
                std::string why;
                if (!microsoftThrowNames(caught, caught->size(target_),
                                         &names, &why))
                    src_.fail(cpos, "'catch' cannot name this type: " + why);
                // A type only ever caught still needs its descriptor emitted.
                finishMicrosoftThrow(names, false);
                mh.descriptor = names.descriptor;
                mh.objectSize = caught->size(target_);
                mh.byReference = byRef;
                mh.constPointer = names.isConst;
                if (!caughtName.empty()) {
                    mh.objectSlot = declare(caughtName, declaredType, cpos);
                    noteDeclaredVar(caughtName, declaredType, cpos);
                    // **Caught by value, the runtime built the copy and the handler
                    // destroys it** on every way out - cl's funclet does before returning.
                    if (!byRef && destructorOf(caught->unqualified()) != nullptr)
                        alive_.push_back(Alive{ caughtName, mh.objectSlot, caught->unqualified() });
                }
            }
            if (!peek().is("{")) src_.fail(peek().pos, "'catch' takes a block");
            const bool wasInHandler = inMsHandler_;
            const bool wasBody = inHandlerBody_;
            MsExit *const wasExit = msExit_;
            msExit_ = &msExit;
            inMsHandler_ = true;
            inHandlerBody_ = true;
            // **The same bookkeeping, for the opposite purpose.**
            handlerDepth_++;
            handlerLoopDepth_.push_back(loopDepth_);
            handlerSwitchDepth_.push_back(switchDepth_);
            handlerFrom_.push_back(peek().pos);
            const bool wasCtorHandler = inCtorTryHandler_;
            inCtorTryHandler_ = rethrows;
            msHeld.push_back(block());
            inCtorTryHandler_ = wasCtorHandler;
            // [except.handle]/15: a constructor's or destructor's handler that falls off its end rethrows.
            if (rethrows) {
                mayThrow_++;
                std::vector<Kept> then;
                then.push_back(std::move(msHeld.back()));
                then.push_back(Kept(rethrowCall()));
                msHeld.back() = Kept(std::move(then));
            }
            // Falling off the end destroys the caught object; a jump out did for itself; an exception out of
            // the handler finds it under a cleanup state of the handler's, cl's dtor funclet (M1).
            if (alive_.size() > aliveBeforeCaught) {
                std::vector<Kept> one;
                one.push_back(std::move(msHeld.back()));
                std::vector<std::pair<std::size_t, std::size_t> > built(1, std::make_pair(std::size_t(0), alive_.size()));
                std::vector<Kept> both = wrapMsCleanups(std::move(one), built, aliveBeforeCaught, cpos,
                                                           std::vector<Temporary>());
                emitDestructors(both, aliveBeforeCaught, cpos);
                alive_.resize(aliveBeforeCaught);
                msHeld.back() = Kept(std::move(both));
            }
            msExit_ = wasExit;
            handlerFrom_.pop_back();
            handlerSwitchDepth_.pop_back();
            handlerLoopDepth_.pop_back();
            handlerDepth_--;
            inMsHandler_ = wasInHandler;
            inHandlerBody_ = wasBody;
            leaveScope();
            noteMsCatch(caught != nullptr, caughtName.empty(), mh, cpos, handlerMark);
            continue;
        }

        std::vector<ExprPtr> beginArgs;
        ExprPtr ptr(Var::local(".ex.ptr", pointerSlot));
        ptr->setType(voidPtr);
        beginArgs.push_back(std::move(ptr));
        ExprPtr began = runtimeCall("__cxa_begin_catch", voidPtr,
                                    std::move(beginArgs));

        const Signature *caughtCopy = nullptr;     // a class caught by value, copied by its copy constructor
        if (caught != nullptr && !caughtName.empty()) {
            const int slot = declare(caughtName, declaredType, cpos);
            noteDeclaredVar(caughtName, declaredType, cpos);
            // **A reference holds what __cxa_begin_catch handed back.**
            const Type *slotType = byRef
                ? types_.pointerTo(declaredType->referent())
                : types_.pointerTo(caught);
            ExprPtr cast;
            if (byRef) {
                cast.reset(new Cast(slotType, std::move(began)));
                cast->setType(slotType);
            }
            if (byRef) {
                ExprPtr to(Var::local(caughtName, slot));
                to->setType(slotType);
                ExprPtr bind(new Assign(std::move(to), std::move(cast)));
                bind->setType(slotType);
                steps.push_back(Kept(std::move(bind)));
            } else {
                // **Caught by value, which is a copy-initialisation and was a
                // block copy**.
                const Signature *cc = classes_.copyConstructorOf(caught->unqualified());
                ExprPtr fromPtr;
                // **With no `__cxa_get_exception_ptr`** the copy is made from what `__cxa_begin_catch` returns, as cl6x does.
                const bool copyAfterBegin = cc != nullptr && !target_.hasGetExceptionPtr();
                if (cc != nullptr && !copyAfterBegin) {
                    std::vector<ExprPtr> ptrArgs;
                    ExprPtr raw(Var::local(".ex.ptr", pointerSlot));
                    raw->setType(voidPtr);
                    ptrArgs.push_back(std::move(raw));
                    ExprPtr adjusted =
                        runtimeCall("__cxa_get_exception_ptr", voidPtr,
                                    std::move(ptrArgs));
                    fromPtr.reset(new Cast(slotType, std::move(adjusted)));
                } else {
                    fromPtr.reset(new Cast(slotType, std::move(began)));
                }
                fromPtr->setType(slotType);

                if (cc != nullptr) {
                    markUsed(cc);
                    caughtCopy = cc;
                    ExprPtr self(Var::local(caughtName, slot));
                    self->setType(caught);
                    ExprPtr at(new Unary('&', std::move(self)));
                    at->setType(types_.pointerTo(caught));
                    ExprPtr source(new Unary('*', std::move(fromPtr)));
                    source->setType(caught);
                    std::vector<ExprPtr> ctorArgs;
                    ctorArgs.push_back(std::move(at));
                    ctorArgs.push_back(std::move(source));
                    std::vector<const Type *> ps;
                    ps.push_back(types_.pointerTo(caught));
                    ps.push_back(cc->params[0]);
                    // **[except.handle]/3: a copy that throws terminates** -
                    // the handler is never entered and nothing propagates.
                    // The block is the terminate scope an unwinding pad gets.
                    std::vector<Kept> copying;
                    copying.push_back(Kept(
                        completeCall(caught->unqualified()->tag(), cc->symbol,
                                     nullptr, types_.get(Kind::Void), ps,
                                     false, cpos, std::move(ctorArgs))));
                    steps.push_back(Kept(std::move(copying)));
                } else if (caught->unqualified()->isPointer()) {
                    // **A pointer caught is the pointer __cxa_begin_catch hands back** on the Itanium
                    // runtimes - the value, adjusted to the base; TI's returns the exception object's
                    // address, where the adjusted value lies, so there it is read once more (C1).
                    ExprPtr from;
                    if (target_.beginCatchReturnsObject()) {
                        ExprPtr asObj(new Cast(types_.pointerTo(caught), std::move(fromPtr)));
                        asObj->setType(types_.pointerTo(caught));
                        from.reset(new Unary('*', std::move(asObj)));
                    } else {
                        from.reset(new Cast(caught, std::move(fromPtr)));
                    }
                    from->setType(caught);
                    ExprPtr to(Var::local(caughtName, slot));
                    to->setType(caught);
                    ExprPtr copy(new Assign(std::move(to), std::move(from)));
                    copy->setType(caught);
                    steps.push_back(Kept(std::move(copy)));
                } else {
                    // No copy constructor is a trivially copyable class, or a
                    // fundamental type, and the bytes are the copy.
                    ExprPtr from(new Unary('*', std::move(fromPtr)));
                    from->setType(caught);
                    ExprPtr to(Var::local(caughtName, slot));
                    to->setType(caught);
                    ExprPtr copy(new Assign(std::move(to), std::move(from)));
                    copy->setType(caught);
                    steps.push_back(Kept(std::move(copy)));
                }
                // **The catch is entered after the copy** where a constructor
                // ran, which is the order the two calls exist to make
                // possible.
                if (cc != nullptr && !copyAfterBegin)
                    steps.push_back(Kept(std::move(began)));
                // **An object of this scope from here on.**
                if (destructorOf(caught->unqualified()) != nullptr)
                    alive_.push_back(Alive{ caughtName, slot,
                                            caught->unqualified() });
            }
        } else {
            steps.push_back(Kept(std::move(began)));
        }

        if (!peek().is("{")) src_.fail(peek().pos, "'catch' takes a block");
        const bool wasBody = inHandlerBody_;
        inHandlerBody_ = true;
        // **What a jump out of this handler has to end**, and where the loops
        // around it stood when it was entered - see endCatches().
        handlerDepth_++;
        handlerLoopDepth_.push_back(loopDepth_);
        handlerSwitchDepth_.push_back(switchDepth_);
        handlerFrom_.push_back(peek().pos);
        // **Whether anything in this handler could throw**, as noexcept counts.
        const int throwsBefore = mayThrow_;
        const bool wasResumeUsed = handlerResumeUsed_;
        handlerResumeUsed_ = false;
        // **Named before the block is read**, because a region inside it hands
        // over to this pad and has to know where that is. The `$` keeps it out
        // of reach of any label a program can write, the way `$chain` does.
        const std::string endCatchLabel =
            "$endcatch" + std::to_string(refTemps_++);
        int padPtr = 0, padSel = 0;
        const std::string beyond = unwindTarget(&padPtr, &padSel);
        if (beyond.empty()) {
            padPtr = allocateFrameSlot(voidPtr);
            padSel = allocateFrameSlot(types_.intType());
        }
        const std::string wasHandlerLabel2 = handlerResumeLabel_;
        const int wasHandlerPtr2 = handlerResumePtr_;
        const int wasHandlerSel2 = handlerResumeSel_;
        if (!microsoft) {
            handlerResumeLabel_ = endCatchLabel;
            handlerResumePtr_ = padPtr;
            handlerResumeSel_ = padSel;
        }
        const bool wasCtorHandler = inCtorTryHandler_;
        inCtorTryHandler_ = rethrows;
        Kept handlerBody = block();
        inCtorTryHandler_ = wasCtorHandler;
        // [except.handle]/15: flowing off the end of a constructor's function-try handler rethrows.
        if (rethrows) {
            mayThrow_++;
            std::vector<Kept> then;
            then.push_back(std::move(handlerBody));
            then.push_back(Kept(runtimeCall("__cxa_rethrow", types_.get(Kind::Void),
                                                            std::vector<ExprPtr>())));
            handlerBody = Kept(std::move(then));
        }
        handlerResumeLabel_ = wasHandlerLabel2;
        handlerResumePtr_ = wasHandlerPtr2;
        handlerResumeSel_ = wasHandlerSel2;
        // A try inside the handler that hands over to the pad needs it written even if nothing here throws.
        const bool canThrow = mayThrow_ > throwsBefore || handlerResumeUsed_;
        handlerResumeUsed_ = wasResumeUsed;
        handlerFrom_.pop_back();
        handlerSwitchDepth_.pop_back();
        handlerLoopDepth_.pop_back();
        handlerDepth_--;
        inHandlerBody_ = wasBody;

        // **An exception leaving the handler has to end the catch too**, and
        // it is the one way out no jump can be written for: the unwinder takes
        // it.
        if (canThrow && !microsoft) {
            std::vector<Kept> guarded;
            guarded.push_back(std::move(handlerBody));
            std::vector<Kept> padSteps;
            // **The by-value parameter goes first**, being an object of the
            // handler's own scope: [except.handle]/16 destroys those and then
            // ends the handling, whichever way the handler is left.
            emitDestructors(padSteps, aliveBeforeCaught, cpos);
            padSteps.push_back(Kept(
                runtimeCall("__cxa_end_catch", types_.get(Kind::Void),
                            std::vector<ExprPtr>())));
            // **And the objects outside the `try`, where this pad is the last
            // one in the frame.**
            if (aliveOutside > owesFrom && beyond.empty())
                emitDestructors(padSteps, owesFrom, pos, -1, aliveOutside);
            // **Handed to the enclosing `try`'s chain**, past the rows between:
            // what its body built before this `try` is destroyed here first.
            if (!beyond.empty() && beyond == wasChain && aliveOutside > wasAliveFrom)
                emitDestructors(padSteps, wasAliveFrom, pos, -1, aliveOutside);
            if (!beyond.empty()) {
                padSteps.push_back(jumpStatement(beyond));
            } else {
                padSteps.push_back(resumeUnwinding(padPtr));
            }
            // Behind the label a region inside this handler jumps to.
            Kept padLabelled(labelStatement(endCatchLabel, unwindPad(std::move(padSteps))));
            steps.push_back(tryRegion(std::move(guarded), std::move(padLabelled)));
        } else {
            steps.push_back(std::move(handlerBody));
        }

        // Falling off the end of the block, which is the way out that always
        // reached this call; every other way out makes it for itself now.
        emitDestructors(steps, aliveBeforeCaught, cpos);
        ExprPtr ended = runtimeCall("__cxa_end_catch", types_.get(Kind::Void),
                                    std::vector<ExprPtr>());
        steps.push_back(Kept(std::move(ended)));
        // **And it is gone from here on.** Left in `alive_` it would be
        // destroyed again by the block around the `try`, and every jump past
        // this point would carry it too.
        alive_.resize(aliveBeforeCaught);
        leaveScope();
        const syntax::NodeId catchNode = noteParts(syntax::Kind::Catch, caught == nullptr ? "..." : "", cpos, handlerMark, cpos);
        if (caught != nullptr && caughtName.empty()) unnamedCaught_[catchNode.v] = h.type;
        if (caughtCopy != nullptr)
            caughtCopy_[catchNode.v] = MemberBuilt{ caughtCopy->symbol, types_.functionType(types_.get(Kind::Void),
                std::vector<const Type *>{ types_.pointerTo(caught->unqualified()), caughtCopy->params[0] }, false), false, false };
        Kept b(std::move(steps));
        h.stmt = std::move(b);
        handlers.push_back(std::move(h));
    }

    // Microsoft: no chain to build, because nothing in this frame chooses.
    if (microsoft) {
        std::vector<Kept> guardedMs;
        guardedMs.push_back(std::move(body));
        for (std::size_t k = 0; k < msHeld.size(); k++) guardedMs.push_back(std::move(msHeld[k]));
        Kept t = tryRegion(std::move(guardedMs), Kept());
        std::vector<std::pair<std::string, std::string> > gotoExits;
        // A goto to a label inside this `try` statement never leaves its funclet, so it needs no exit.
        for (const std::pair<std::string, std::string> &e : msExit.gotos) {
            bool inside = false;
            for (const LabelDef &l : labels_) inside = inside || (l.name == e.second && l.pos >= pos);
            if (!inside) gotoExits.push_back(e);
        }
        builtTry_ = msExit.ret.empty() && msExit.brk.empty() && msExit.cont.empty() && gotoExits.empty();
        if (builtTry_) return t;
        // **Where a handler's early exit carries on**: the funclet handed back one
        // of these labels, and the parent does here what the handler could not.
        std::vector<Kept> after;
        after.push_back(std::move(t));
        std::string skip;
        after.push_back(jumpStatement(msExitLabel(skip, "skip")));
        // **Inside an enclosing handler these labels are in its funclet**, so an exit that leaves it too
        // leaves it the same way: the value handed on, and the enclosing handler's own exit asked for (M1).
        MsExit *const outer = inMsHandler_ ? msExit_ : nullptr;
        if (!msExit.ret.empty()) {
            ExprPtr give;
            if (msExit.retSlot != 0) {
                give.reset(Var::local(msExit.retTemp, msExit.retSlot));
                give->setType(returnType_);
            }
            if (outer != nullptr) {
                std::vector<Kept> on;
                if (give != nullptr) {
                    if (outer->retSlot == 0) {
                        outer->retSlot = allocateFrameSlot(returnType_);
                        outer->retTemp = ".ret" + std::to_string(refTemps_++);
                    }
                    ExprPtr keep(Var::local(outer->retTemp, outer->retSlot));
                    keep->setType(returnType_);
                    ExprPtr copy(make_owned<Assign>(std::move(keep), std::move(give)));
                    copy->setType(returnType_);
                    on.push_back(Kept(std::move(copy)));
                }
                on.push_back(jumpStatement(msExitLabel(outer->ret, "ret")));
                after.push_back(labelStatement(msExit.ret, Kept(std::move(on))));
            } else {
                after.push_back(labelStatement(msExit.ret, returnStatement(std::move(give))));
            }
        }
        if (!msExit.brk.empty())
            after.push_back(labelStatement(msExit.brk, outer != nullptr && handlersLeftByBreak() > 0
                ? jumpStatement(msExitLabel(outer->brk, "brk")) : Kept(std::vector<Kept>())));
        if (!msExit.cont.empty())
            after.push_back(labelStatement(msExit.cont, outer != nullptr && handlersLeftByContinue() > 0
                ? jumpStatement(msExitLabel(outer->cont, "cont")) : Kept(std::vector<Kept>())));
        // The funclet destroyed what the jump left, so the parent's half only jumps on.
        for (const std::pair<std::string, std::string> &e : gotoExits)
            after.push_back(labelStatement(e.first, gotoStatement(e.second, pos, false)));
        after.push_back(labelStatement(skip, Kept(std::vector<Kept>())));
        Kept b(std::move(after));
        return b;
    }

    // **Nothing matched, so this frame unwinds like any other.**
    std::vector<Kept> resume;
    // **A nested `try` hands over instead of resuming.**
    int outPtr = 0, outSel = 0;
    const std::string beyondTry = unwindTarget(&outPtr, &outSel);
    // Landed on whenever anything outside is alive - an enclosing region's objects are destroyed after the resume.
    const bool unwindsHere = aliveOutside > bodyCleanupFrom_ && beyondTry.empty();
    if (unwindsHere && aliveOutside > owesFrom) emitDestructors(resume, owesFrom, pos, -1, aliveOutside);
    // **Handing to the enclosing `try`'s chain skips the rows between**, so
    // what its body built before this `try` is destroyed here first.
    if (!beyondTry.empty() && beyondTry == wasChain && aliveOutside > wasAliveFrom)
        emitDestructors(resume, wasAliveFrom, pos, -1, aliveOutside);
    if (beyondTry.empty()) resume.push_back(resumeUnwinding(pointerSlot));
    else                   resume.push_back(jumpStatement(beyondTry));
    Kept chain = unwindPad(std::move(resume));
    // [except.unexpected]: an exception the list does not allow, once this frame is unwound.
    if (!spec.empty()) {
        std::vector<ExprPtr> args;
        ExprPtr ptr(Var::local(".ex.ptr", pointerSlot));
        ptr->setType(voidPtr);
        args.push_back(std::move(ptr));
        Kept unexpected(runtimeCall("__cxa_call_unexpected", types_.get(Kind::Void), std::move(args)));
        ExprPtr sel(Var::local(".ex.sel", selectorSlot));
        sel->setType(types_.intType());
        ExprPtr zero(new Num(0LL));
        zero->setType(types_.intType());
        ExprPtr test(new Binary(BinOp::Lt, std::move(sel), std::move(zero)));
        test->setType(types_.intType());
        chain = ifStatement(std::move(test), std::move(unexpected), std::move(chain));
    }

    for (std::size_t i = handlers.size(); i-- > 0; ) {
        if (handlers[i].type.empty()) {          // catch (...) matches always
            chain = std::move(handlers[i].stmt);
            continue;
        }
        ExprPtr sel(Var::local(".ex.sel", selectorSlot));
        sel->setType(types_.intType());
        ExprPtr want(new Num(static_cast<long long>(indices[i])));
        want->setType(types_.intType());
        ExprPtr test(new Binary(BinOp::Eq, std::move(sel), std::move(want)));
        test->setType(types_.intType());
        chain = ifStatement(std::move(test), std::move(handlers[i].stmt),
                               std::move(chain));
    }

    // The one chain, behind the label those segments jump to.
    Kept labelled(labelStatement(chainLabel, std::move(chain)));

    std::vector<Kept> guarded;
    guarded.push_back(std::move(body));
    builtTry_ = true;
    return tryRegion(std::move(guarded), std::move(labelled));
}

Kept Parser::statementBody() {
    // A static_assert declares nothing, so the statement it becomes is empty.
    if (staticAssertion()) return Kept(std::vector<Kept>());
    if (attributedDeclarationAhead()) return declaration();

    // **`using namespace N;` inside a block**, the same directive as the one at file
    // scope, differing only in when it stops applying: at the end of this block, which
    // `block()` undoes by truncating the list. It becomes the empty statement.
    if (peek().is("using") && peekAt(1).is("namespace")) {
        at_ += 2;
        std::string opened = expectIdent("a namespace name");
        while (peek().is("::")) {
            at_++;
            opened += "::" + expectIdent("a namespace name");
        }
        expect(";");
        // The alias's own name is what a namespace alias stands for, [namespace.alias]/2.
        const std::string resolved = resolveNamespaceName(opened);
        if (resolved.empty())
            src_.fail(peek().pos, "'" + opened + "' is not a namespace");
        lookup_.openNamespace(resolved);
        return Kept(std::vector<Kept>());
    }
    // [namespace.alias] allows one in a block; the rewrite behind it reaches a namespace's
    // close and not a block's, so it is refused here by name.
    if (peek().is("namespace") && peekAt(1).kind == TokenKind::Ident && peekAt(2).is("="))
        src_.fail(peek().pos, "a namespace alias inside a block is not supported yet - "
                              "write it at namespace scope, where it works");

    // **The using-*declaration* is refused inside a block**, where the one at namespace scope is
    // not: a name declared here lasts to the end of the block and takes part in overload resolution
    // against the locals beside it, and neither is what the alias at namespace scope does.
    const std::size_t aliasAt = at_;
    if (aliasDeclaration("")) { typedefDeclared_ = !definesType(aliasAt); return Kept(std::vector<Kept>()); }
    if (peek().is("using"))
        src_.fail(peek().pos, "a using-declaration inside a block is not "
                              "supported yet - it declares a name for the rest "
                              "of this block rather than naming one; at "
                              "namespace scope it works, and 'using namespace "
                              "N;' works here");

    if (peek().is("try")) {
        const std::size_t tpos = peek().pos;
        // A `try` that is not a block's own statement - `if (c) try ...` - is covered by that block's region.
        if (at_ != blockStatementAt_) blockOwesFrom_ = alive_.size();
        at_++;
        return tryStatement(tpos);
    }

    if (peek().is("throw")) {
        const std::size_t tpos = peek().pos;
        at_++;
        // **A rethrow hands back the exception the handler is holding**, and
        // the runtime is the one that knows which - so there is nothing to
        // name and nothing to allocate.
        if (peek().is(";")) {
            at_++;
            // [except.throw]/8: with no exception being handled this calls
            // std::terminate, which is what __cxa_rethrow does by itself -
            // so it is well-formed here, as clang has it, and needs no check.
            mayThrow_++;
            return Kept(rethrowCall());
        }
        mayThrow_++;
        ExprPtr value = decay(expr());
        // **A thrown expression's temporary is destroyed by the throw itself.**
        expect(";");
        // **[except.spec]/9: an exception that escapes a `noexcept` function
        // calls std::terminate.**
        if (inNoexceptFunction_ && !inTryBody_ && !inHandlerBody_) {
            std::vector<Kept> both;
            both.push_back(Kept(std::move(value)));
            both.push_back(Kept(
                runtimeCall("abort", types_.get(Kind::Void),
                            std::vector<ExprPtr>())));
            return Kept(std::move(both));
        }
        return throwStatement(std::move(value), tpos);
    }

    // **A `return` inside a Microsoft handler leaves the funclet**, the value
    // saved in the parent's frame and the parent returning it at the label.
    const bool leavesFunclet = inMsHandler_ && msExit_ != nullptr &&
                               deducingReturn_ == nullptr;
    if (peek().is("return") && inCtorTryHandler_)
        src_.fail(peek().pos, "a handler of a constructor's function try block cannot 'return' - "
                              "[except.handle]/13; it ends by rethrowing, or by a 'throw' of its own");
    if (consume("return")) {
        std::size_t pos = peek().pos;
        // A written destructor's `return` jumps past its body, [class.dtor]/8; any other leaves the function.
        auto leaveVoid = [&]() -> Kept {
            if (dtorExit_.empty()) return returnStatement(nullptr);
            dtorExitTaken_ = true;
            return jumpStatement(dtorExit_);
        };
        // **A lambda's body, read to find what it returns**: the operand's
        // type is the answer, the first `return` deciding, and the statement
        // built here is thrown away with the rest of that reading.
        if (deducingReturn_ != nullptr) {
            const Type *found = types_.get(Kind::Void);
            if (!consume(";")) {
                ExprPtr value = decay(expr());
                if (value != nullptr && value->type() != nullptr)
                    found = decayedType(value->type());
                expect(";");
            }
            if (*deducingReturn_ == nullptr) *deducingReturn_ = found;
            return returnStatement(nullptr);
        }
        if (consume(";")) {
            if (!returnType_->isVoid())
                src_.fail(pos, "this function returns '" + returnType_->describe() +
                               "', so 'return' needs a value - a bare 'return' is "
                               "only for a function returning 'void'");
            if (!alive_.empty() || handlerDepth_ > 0) {
                std::vector<Kept> unwind;
                emitDestructors(unwind, 0, pos);
                endCatches(unwind, handlerDepth_);
                if (leavesFunclet)
                    unwind.push_back(jumpStatement(msExitLabel(msExit_->ret, "ret")));
                else
                    unwind.push_back(leaveVoid());
                return Kept(std::move(unwind));
            }
            return leaveVoid();
        }
        ExprPtr returned;
        {
            OverloadTarget hold(*this, returnType_);
            // [stmt.return]/2: `return {4, 5};` copy-list-initialises the returned object from the
            // braces, [dcl.init.list] (1.27, 2026-10-21, review of 1.25, item 3 - "expected an
            // expression").
            if (peek().is("{") && !returnType_->isReference() && !returnType_->isVoid()) {
                const std::size_t braces = peek().pos;
                if (peekAt(1).is("}")) pendingReturnEmpty_ = "$ret:" + std::to_string(tokens_[at_ - 1].pos);
                returned = listTemporary(returnType_, pos);
                pendingReturnBraces_ = braces;      // set after the list: a lambda's return inside it clears its own
            } else
                returned = returnType_->isReference() ? expr() : decay(expr());
        }
        // **The temporary that *is* the returned value must not be destroyed
        // here.**
        if (!returnType_->isReference())
            if (ExprPtr made = userConversion(returnType_, returned, pos))
                returned = std::move(made);
        // **A class with a copy or move constructor of its own is built where the caller asked**, through the
        // hidden pointer, and its source destroyed as any object: moving its bytes out of this frame broke one
        // that points into itself - a returned std::map named its dead sentinel (M1, stage 1 on Windows).
        const bool builtInPlace = !returnType_->isReference() && returnType_->isStructOrUnion() &&
                                  sretSlot_ != 0 && returned->type() != nullptr &&
                                  returnType_->unqualified()->nonTrivialCopy() &&
                                  returned->type()->unqualified() == returnType_->unqualified();
        bool namedReturn = false;
        if (builtInPlace) returned = buildReturned(std::move(returned), pos, &namedReturn);
        bool ownedTemporary = false;
        if (!returnType_->isReference() && returnType_->isStructOrUnion() && !builtInPlace)
            ownedTemporary = releaseTemporary(*returned);
        // A reference is bound before the full expression ends: the address is what is kept past its
        // temporaries' destruction - kept as a value it named a copy in this frame (M1, unordered_map's []).
        if (returnType_->isReference() && !dependentOperand(returned->type())) {
            const bool glvalue = isGlvalue(*returned);   // only a value takes a temporary; a glvalue binds in place
            returned = bindReference(returnType_, std::move(returned), pos, "this function's return type");
            if (!glvalue && dynamic_cast<const Comma *>(returned.get()) != nullptr)
                src_.fail(pos, "this returns a reference to a temporary of "
                               "this function, which is gone by the time the "
                               "caller could read it");
        }
        ExprPtr value = endFullExpression(std::move(returned));
        bool returnedParameter = false;
        if (!returnType_->isReference()) {
            // [stmt.return]/2 copy-initialises the returned object, converting.
            checkAssignable(*value, returnType_, pos, "this function's return type");
            // Does the operand name a by-value parameter of this function? One that
            // arrived by address was lowered to a reference and reads back as `*slot`;
            // `byValueByAddress` is what tells it from a genuine `T &t` or `*p`.
            {
                const Expr *named = value.get();
                bool viaDeref = false;
                if (const Unary *u = dynamic_cast<const Unary *>(named))
                    if (u->op() == '*') { named = &u->operand(); viaDeref = true; }
                if (const Var *v = dynamic_cast<const Var *>(named))
                    if (v->isLocal())
                        if (const Local *l = lookup_.findLocal(v->name()))
                            if (l->isParameter)
                                returnedParameter = viaDeref
                                                  ? l->byValueByAddress
                                                  : !l->type->isReference();
            }
            // **[class.copy]/31 again: returning by value copy-initializes the caller's
            // object**, so its copy constructor is selected and checked though the copy
            // is elided below. An explicit one makes the function ill-formed alone.
            if (returnType_->isStructOrUnion() && value->type() != nullptr && !builtInPlace &&
                value->type()->unqualified() == returnType_->unqualified()) {
                // **Which constructor `return` selects is decided rvalue-first for an
                // automatic object** - [class.copy]/32: resolution runs first as if the
                // operand were an rvalue, and only then as the lvalue it is.
                bool asRvalue = !isGlvalue(*value) || value->isXvalue() ||
                                returnedParameter;
                if (const Var *v = dynamic_cast<const Var *>(value.get()))
                    if (v->isLocal()) asRvalue = true;
                const Signature *mc = classes_.moveConstructorOf(returnType_->unqualified());
                const Signature *sel = asRvalue && mc != nullptr
                                     ? mc
                                     : classes_.copyConstructorOf(returnType_->unqualified());
                if (sel != nullptr && sel->isExplicit)
                    src_.fail(pos, "'" + returnType_->describe() + "' has an "
                                   "'explicit' " +
                                   (sel == mc ? "move" : "copy") +
                                   " constructor, so it "
                                   "cannot be returned by value - 'return' "
                                   "copy-initialises the caller's object, "
                                   "and that may not pick an explicit "
                                   "constructor even where the copy is "
                                   "elided");
            }
            value = convert(std::move(value), returnType_);
        }
        expect(";");

        // **A return runs every destructor the function still owes, and the value is
        // computed first**, into a slot of its own. **What is returned is not destroyed
        // here** - that is elision, and [class.copy]/31 excludes a parameter from it.
        bool elidable = false;
        if (const Var *v = dynamic_cast<const Var *>(value.get()))
            if (v->isLocal()) {
                const Local *l = lookup_.findLocal(v->name());
                elidable = l == nullptr || !l->isParameter;
            }

        // **A `return` of a glvalue this function does not own has to call the copy
        // constructor**, and nothing did: the byte move let the destructor's elision
        // stand in. The copy is built into a slot of this frame, and that is elided.
        std::vector<Kept> before;
        if (returnType_->isStructOrUnion() && !elidable && !ownedTemporary && !builtInPlace &&
            value->type() != nullptr &&
            value->type()->unqualified() == returnType_->unqualified() &&
            isGlvalue(*value) &&
            (classes_.copyConstructorOf(returnType_->unqualified()) != nullptr ||
             classes_.moveConstructorOf(returnType_->unqualified()) != nullptr)) {
            Declared rv;
            rv.name = ".rv" + std::to_string(refTemps_++);
            rv.type = returnType_;
            rv.pos = pos;
            const int slot = declare(rv.name, rv.type, pos);
            // **A returned parameter moves.** [class.copy]/32 again, on the copy that
            // is actually built: the operand is designated an rvalue first, so a
            // move-only class can be returned by value at all, as C++11 promises.
            if (returnedParameter &&
                classes_.moveConstructorOf(returnType_->unqualified()) != nullptr)
                value->setXvalue();
            std::vector<ExprPtr> one;
            one.push_back(std::move(value));
            before.push_back(effectStatement(constructLocal(rv, slot, std::move(one), true)));
            ExprPtr built(Var::local(rv.name, slot));
            built->setType(returnType_);
            value = std::move(built);
            elidable = true;
        }

        int elided = namedReturn ? sretSlot_ : -1;
        if (returnType_->isStructOrUnion() &&
            destructorOf(returnType_) != nullptr && elidable)
            if (const Var *v = dynamic_cast<const Var *>(value.get()))
                if (v->isLocal()) elided = v->offset();

        // R5-e: a return where a local of a dependent class may be destructible under the binding - the slot below, if so (a read's)
        if (alive_.empty() && handlerDepth_ == 0 && !returnType_->isVoid()) logFrame('K', returnType_, 0, frameSize_);
        if (!alive_.empty() || handlerDepth_ > 0) {
            std::vector<Kept> unwind;
            for (std::size_t i = 0; i < before.size(); i++)
                unwind.push_back(std::move(before[i]));
            // **A void function returning a void expression has nothing to
            // save**, and asking for a frame slot of `void` is the wrong
            // question. It only arrives here at all because a handler is open.
            if (returnType_->isVoid()) {
                unwind.push_back(Kept(std::move(value)));
                emitDestructors(unwind, 0, pos, elided);
                endCatches(unwind, handlerDepth_);
                if (leavesFunclet)
                    unwind.push_back(jumpStatement(msExitLabel(msExit_->ret, "ret")));
                else
                    unwind.push_back(leaveVoid());
                return Kept(std::move(unwind));
            }
            // **The value is computed into a slot before the catch ends**, and
            // that is not only tidiness: `return e.v;` reads the caught object,
            // which `__cxa_end_catch` destroys.
            int slot;
            std::string temp;
            if (leavesFunclet) {
                // One slot per `try`, since one label in the parent reads it.
                if (msExit_->retSlot == 0) {
                    msExit_->retSlot = allocateFrameSlot(returnType_);
                    msExit_->retTemp = ".ret" + std::to_string(refTemps_++);
                }
                slot = msExit_->retSlot;
                temp = msExit_->retTemp;
            } else {
                slot = allocateFrameSlot(returnType_);
                temp = ".ret" + std::to_string(refTemps_++);
            }

            ExprPtr keep(Var::local(temp, slot));
            keep->setType(returnType_);
            ExprPtr save(new Assign(std::move(keep), std::move(value)));
            save->setType(returnType_);
            unwind.push_back(Kept(std::move(save)));

            emitDestructors(unwind, 0, pos, elided);
            endCatches(unwind, handlerDepth_);

            if (leavesFunclet) {
                unwind.push_back(jumpStatement(msExitLabel(msExit_->ret, "ret")));
                return Kept(std::move(unwind));
            }
            ExprPtr give(Var::local(temp, slot));
            give->setType(returnType_);
            unwind.push_back(returnStatement(std::move(give)));
            return Kept(std::move(unwind));
        }
        if (!before.empty()) {
            before.push_back(returnStatement(std::move(value)));
            return Kept(std::move(before));
        }
        pendingPlainReturn_ = value.get();
        return returnStatement(std::move(value));
    }
    if (peek().is("if")) {
        const std::size_t pos = peek().pos;
        at_++;
        expect("(");
        // **A declaration here is a scope that wraps both arms**, so the whole
        // statement goes inside a block of its own rather than the condition
        // being a bigger expression.
        const bool declares = atConditionDeclaration();
        std::vector<Kept> setup;
        std::size_t aliveAtEntry = alive_.size();
        if (declares) {
            enterScope();
            enterBlock();
            aliveAtEntry = alive_.size();
        }
        ExprPtr cond;
        if (declares) {
            syntax::NodeId decl;
            ExprPtr declared = ifConditionDeclaration(setup, &decl);     // read first: its `decl` node keys the conversion
            cond = contextualScalar(std::move(declared), peek().pos, "this condition", decl);
        } else {
            cond = contextualScalar(endFullExpression(decay(expr())), peek().pos, "this condition");
        }
        // **Where the condition's object became alive**, in the shape a
        // cleanup region wants: a statement index and how many were alive
        // after it.
        std::vector<std::pair<std::size_t, std::size_t> > built;
        if (declares && alive_.size() != aliveAtEntry)
            built.push_back(std::make_pair(setup.size(), alive_.size()));
        expect(")");
        Kept thenArm = statement();
        Kept elseArm;
        if (consume("else")) elseArm = statement();
        Kept made(ifStatement(std::move(cond), std::move(thenArm),
                            std::move(elseArm)));
        if (!declares) return made;
        leaveBlock();
        leaveScope();
        setup.push_back(std::move(made));
        // What the condition built is destroyed at the end of the statement,
        // the way a block destroys what it built at its '}'.
        if (alive_.size() != aliveAtEntry) {
            emitDestructors(setup, aliveAtEntry, pos);
            setup = target_.microsoftNames()
                        ? wrapMsCleanups(std::move(setup), built,
                                         aliveAtEntry, pos)
                        : wrapCleanups(std::move(setup), built,
                                       aliveAtEntry, pos);
            alive_.resize(aliveAtEntry);
        }
        Kept b(std::move(setup));
        return b;
    }
    if (peek().is("while")) {
        at_++;
        expect("(");
        // The declared object is one slot for the whole loop and is written
        // afresh each turn - see whileConditionDeclaration. It still needs a
        // scope of its own, or the name would outlive the loop.
        const bool declares = atConditionDeclaration();
        if (declares) { enterScope(); enterBlock(); }
        ExprPtr cond = declares
            ? contextualScalar(endFullExpression(whileConditionDeclaration()),
                               peek().pos, "this condition")
            : contextualScalar(endFullExpression(decay(expr())), peek().pos,
                               "this condition");
        expect(")");
        loopDepth_++;
        loopMarks_.push_back(alive_.size());
        breakMarks_.push_back(alive_.size());
        Kept body = statement();
        breakMarks_.pop_back();
        loopMarks_.pop_back();
        loopDepth_--;
        Kept made(loopStatement(Kept(), std::move(cond), Effect(), std::move(body)));
        if (!declares) return made;
        leaveBlock();
        leaveScope();
        std::vector<Kept> wrap;
        wrap.push_back(std::move(made));
        Kept b(std::move(wrap));
        return b;
    }

    if (peek().is("for")) return forStatement();

    if (consume("do")) {
        loopDepth_++;
        loopMarks_.push_back(alive_.size());
        breakMarks_.push_back(alive_.size());
        Kept body = statement();
        breakMarks_.pop_back();
        loopMarks_.pop_back();
        loopDepth_--;
        expect("while");
        expect("(");
        ExprPtr cond = contextualScalar(endFullExpression(decay(expr())), peek().pos,
                                   "this condition");
        expect(")");
        expect(";");
        // The loop is lowered from its syntax; its parts are kept here, where nothing reads them.
        std::vector<Kept> parts;
        parts.push_back(std::move(body));
        parts.push_back(effectStatement(Effect(std::move(cond))));
        return Kept(std::move(parts));
    }

    if (peek().is("switch")) return switchStatement();
    if (peek().is("case") || peek().is("default")) return caseLabel();

    if (consume("goto")) {
        std::size_t pos = peek().pos;
        std::string name = expectIdent("a label to jump to");
        expect(";");
        return gotoStatement(name, pos, true);
    }

    if (peek().kind == TokenKind::Ident && peekAt(1).is(":")) return gotoLabel();

    // A jump can leave a scope without falling off its end, and this compiler runs
    // destructors at the end - so each of these destroys what was built since its loop
    // or switch was entered, the way `return` destroys what the function owes.
    if (peek().is("break")) {
        const std::size_t pos = peek().pos;
        at_++;
        if (loopDepth_ == 0 && switchDepth_ == 0)
            src_.failProgram(pos, "'break' is not inside a loop or a switch", patternBody_);
        expect(";");
        // **Out of a Microsoft handler it leaves the funclet**, and the parent
        // breaks at the label - a `Break` there, inside the loop the try is in.
        if (target_.microsoftNames() && handlersLeftByBreak() > 0 && msExit_ != nullptr)
            return jumpLeaving(jumpStatement(msExitLabel(msExit_->brk, "brk")),
                               breakMarks_.back(), pos, handlersLeftByBreak());
        return jumpLeaving(Kept(std::vector<Kept>()), breakMarks_.back(), pos,
                           handlersLeftByBreak());
    }

    if (peek().is("continue")) {
        const std::size_t pos = peek().pos;
        at_++;
        if (loopDepth_ == 0)
            src_.failProgram(pos, "'continue' is not inside a loop", patternBody_);
        expect(";");
        if (target_.microsoftNames() && handlersLeftByContinue() > 0 && msExit_ != nullptr)
            return jumpLeaving(jumpStatement(msExitLabel(msExit_->cont, "cont")),
                               loopMarks_.back(), pos, handlersLeftByContinue());
        return jumpLeaving(Kept(std::vector<Kept>()), loopMarks_.back(), pos,
                           handlersLeftByContinue());
    }
    if (peek().is("{")) return block();
    if (consume(";")) return Kept(std::vector<Kept>());

    ExprPtr e = endFullExpression(expr());
    expect(";");
    return Kept(std::move(e));
}

// extern "C" - [dcl.link]. Two forms: one declaration, or a brace-enclosed
// list of them. The list is not a scope: what it holds is declared where the
// specification is, and only the linkage of the names changes.

// **One number per type, however many call-site rows name it.**
int Parser::typeIndexFor(const std::string &symbol) {
    for (std::size_t i = 0; i < functionTypes_.size(); i++)
        if (functionTypes_[i] == symbol) return static_cast<int>(i) + 1;
    functionTypes_.push_back(symbol);
    return static_cast<int>(functionTypes_.size());
}
