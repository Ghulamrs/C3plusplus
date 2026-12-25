// The parser: calls, and what a call has to do to its arguments. Reading an
// argument list, filling in defaults, copying a by-value class parameter, the
// full expression's temporaries, and the member calls that lower to all of that.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <algorithm>
#include <climits>
#include <cstring>


void Parser::parseArguments(std::vector<ExprPtr> &args) {
    OverloadTarget none(*this, nullptr);
    // `f(f(f(...)))` re-enters the whole expression grammar per call.
    const Nesting deep(this, peek().pos, "argument list");
    const std::size_t first = args.size();
    if (consume(")")) { callArgs_.clear(); argGen_++; argsDependent_ = false; return; }
    for (;;) {
        // **`rest...` - one thing written, one argument per member.** The names
        // were made when the parameter list expanded, so this is a lookup and not
        // a substitution: whatever `rest$0` and `rest$1` are now is what goes.
        if (peek().kind == TokenKind::Ident && peekAt(1).is("...")) {
            packExpanded_.insert(at_);
            auto pk = packs_.find(peek().text);
            if (pk != packs_.end() && !pk->second.names.empty()) {
                const std::size_t namePos = peek().pos;
                at_ += 2;
                for (std::size_t i = 0; i < pk->second.names.size(); i++) {
                    ExprPtr one = objectRef(pk->second.names[i]);
                    if (one == nullptr)
                        src_.fail(peek().pos, "'" + pk->second.names[i] +
                                              "' went missing from this pack");
                    one = note(std::move(one), syntax::Kind::Name, pk->second.names[i], namePos);   // a part per member
                    args.push_back(decay(std::move(one)));
                }
                if (consume(")")) break;
                expect(",");
                continue;
            }
            // A read's `rest...` over its function parameter pack: one argument, as dependent as its pattern.
            const Local *own = pk == packs_.end() && patternBody_ ? lookup_.findLocal(peek().text) : nullptr;
            if (own != nullptr && own->type->kind() == Kind::PackExpansion) {
                const Token named = peek();
                at_ += 2;
                args.push_back(note(objectRef(named.text), syntax::Kind::Name, named.text, named.pos));
                if (consume(")")) break;
                expect(",");
                continue;
            }
            // An empty pack expands to no arguments at all.
            if (pk != packs_.end() && pk->second.types.empty()) {
                at_ += 2;
                if (consume(")")) break;
                expect(",");
                continue;
            }
        }
        // **A braced list as an argument** is kept behind a placeholder until the parameter
        // it copy-list-initialises is known - [dcl.init]/16 cannot be applied before that.
        if (peek().is("{")) {
            const std::size_t mark = syntaxTree_.size(), lo = peek().pos;
            args.push_back(bracedPlaceholder(parseInitialiser()));
            // Its syntax is an `other` holding the elements, so the call keeps one part per argument.
            args.back()->setSyntax(noteParts(syntax::Kind::Other, "{}", lo, mark, lo));
        } else if (atBareFunctionArgument()) {
            OverloadTarget waits(*this, nullptr, true);
            args.push_back(assign());
        } else if (!expandPackPattern(args)) args.push_back(assign());
        // A read's `f(xs)...` over its function parameter pack: one argument, as dependent as its pattern.
        if (patternBody_ && consume("...")) args.back()->setType(dependentResult());
        if (consume(")")) break;
        expect(",");
    }
    // What was read, as syntax, for the call node postfix records (M2 step 2).
    callArgs_.clear();
    argsDependent_ = false;
    for (std::size_t i = first; i < args.size(); i++) {
        callArgs_.push_back(syn(args[i]));
        argsDependent_ = argsDependent_ || (args[i] != nullptr && dependentOperand(args[i]->type()));
    }
    argGen_++;
}

// The placeholder is a `void` constant nothing can rank, so a list that is never
// built fails resolution rather than reaching a backend.
ExprPtr Parser::bracedPlaceholder(Init in) {
    ExprPtr mark(new Num(0LL));
    mark->setType(types_.get(Kind::Void));
    // A dependent call drops its placeholders unbuilt; one at this address is such a dead one.
    for (std::size_t i = bracedArgs_.size(); i > 0; i--)
        if (bracedArgs_[i - 1].placeholder == mark.get()) bracedArgs_.erase(bracedArgs_.begin() + static_cast<long>(i - 1));
    bracedArgs_.push_back(BracedArg{ mark.get(), std::move(in) });
    return mark;
}

// By address, and only a `void` one: a dead placeholder's address may hold an argument now.
bool Parser::isBracedPlaceholder(const Expr &e) const {
    return bracedInitOf(e) != nullptr;
}

// [over.ics.list] in the one shape built here: the parameter's own type decides what the
// braces make, and a reference parameter binds to the temporary so made.
ExprPtr Parser::bracedArgumentFor(const Type *param, Init &in, std::size_t pos) {
    const Type *to = param->isReference() ? param->referent() : param;
    return listTemporaryFrom(to, in, true, pos);
}

const Parser::Init *Parser::bracedInitOf(const Expr &e) const {
    if (e.type() == nullptr || !e.type()->isVoid()) return nullptr;
    for (std::size_t i = 0; i < bracedArgs_.size(); i++)
        if (bracedArgs_[i].placeholder == &e) return &bracedArgs_[i].init;
    return nullptr;
}

// **[over.ics.list], as far as choosing among overloads needs it** (1.25, 2026-10-21): could the list initialise
// a parameter of this type, in listTemporaryFrom's order - scalar, initializer_list, constructor (not explicit),
// aggregate; elements are not ranked. It tells `{1.0, 2.0, 3.0}` for CMatrix's CVector<3> from a `const double *`.
bool Parser::bracedListViable(const Type *param, const Init &in) {
    if (param->isReference() && !param->isRValueReference() && !param->referent()->isConst())
        return false;  // the list makes a temporary, which binds no non-const lvalue reference
    const Type *plain = (param->isReference() ? param->referent() : param)->unqualified();
    const std::size_t n = in.items.size();
    if (plain->isVoid() || plain->isArray()) return false;
    if (!plain->isStructOrUnion()) return n == 0 || (n == 1 && !in.items[0].isList);
    if (isInitializerListType(plain) || plain->tag().empty()) return true;
    if (!hasConstructors(plain->tag()) || onlyImplicitConstructors(plain->tag())) return true;
    const Type *ilType = nullptr;
    if (n != 0 && initializerListConstructor(plain, &ilType, &in) != nullptr) return true;
    // A constructor template's parameters are not known until it is deduced: it may take the list.
    if (n != 0 && tmpl_.memberTemplates_.count(constructorKey(plain->tag())) != 0) return true;
    const std::vector<std::size_t> *set = lookup_.overloadsOf(constructorKey(plain->tag()));
    if (set == nullptr) return n == 0;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &f = lookup_.functions_[(*set)[k]];
        if (f.isExplicit || n < overload_.leastArguments(f) || (!f.variadic && n > f.params.size())) continue;
        return true;
    }
    return false;
}

void Parser::buildBracedArguments(const std::vector<const Type *> &params,
                                  std::vector<ExprPtr> &args, std::size_t pos) {
    for (std::size_t i = 0; i < args.size(); i++) {
        const OverloadArg *oa = overloadArgOf(*args[i]);
        if (oa == nullptr) continue;
        ExprPtr picked = i < params.size() ? overloadArgumentFor(params[i], *oa) : nullptr;
        if (picked == nullptr)
            src_.fail(oa->pos, "'" + oa->key + "' names " + std::to_string(oa->set.size()) +
                               " functions, and none of them is of the type " +
                               (i < params.size() ? "'" + params[i]->describe() + "' that "
                                                  : std::string("no ")) +
                               "parameter " + std::to_string(i + 1) + " of this call takes");
        args[i] = std::move(picked);
    }
    for (std::size_t i = 0; i < args.size(); i++) {
        if (!isBracedPlaceholder(*args[i])) continue;
        if (i >= params.size())
            src_.fail(pos, "a braced list is given where this call has no parameter to take it");
        for (std::size_t k = 0; k < bracedArgs_.size(); k++)
            if (bracedArgs_[k].placeholder == args[i].get()) {
                Init in = std::move(bracedArgs_[k].init);
                bracedArgs_.erase(bracedArgs_.begin() + static_cast<long>(k));
                const syntax::NodeId braces = args[i]->syntax();     // the placeholder's `{}`, which the copy's record goes by
                args[i] = bracedArgumentFor(params[i], in, pos);
                args[i]->setSyntax(braces);
                break;
            }
    }
}

// Before the set is ranked, every candidate is asked what it takes at a braced position:
// where they agree the list is built against that type, where they do not it is refused.
void Parser::buildBracedArguments(const std::string &key, std::vector<ExprPtr> &args,
                                  std::size_t pos, const Type *object) {
    pickOverloadArguments(key, args, object);
    bool any = false;
    for (std::size_t i = 0; i < args.size() && !any; i++) any = isBracedPlaceholder(*args[i]);
    if (!any) return;
    const std::string name = object != nullptr ? key : lookup_.qualifyForLookup(key, &sema::Lookup::hasFunctionNamed);
    const std::vector<std::size_t> *set = lookup_.overloadsOf(name);
    if (set == nullptr)
        src_.fail(pos, "a braced list is given as an argument of '" + key + "', and no function "
                       "of that name is declared to say what it should make");
    // **Only the candidates that could take this call are asked** (1.25): the number of arguments,
    // every written one convertible to its parameter, every braced one a list its parameter can be
    // initialised from (bracedListViable). If none is left, all of them are asked, as before 1.25.
    std::vector<std::size_t> asked;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &f = lookup_.functions_[(*set)[k]];
        if (f.variadic ? args.size() < overload_.leastArguments(f)
                       : (args.size() > f.params.size() || args.size() < overload_.leastArguments(f))) continue;
        bool viable = true;
        for (std::size_t j = 0; j < args.size() && j < f.params.size() && viable; j++) {
            if (const Init *in = bracedInitOf(*args[j])) viable = bracedListViable(f.params[j], *in);
            else if (overloadArgOf(*args[j]) == nullptr) viable = overload_.rankArgument(overload_.ranked(*args[j]), f.params[j]) != Rank::None;
        }
        if (viable) asked.push_back((*set)[k]);
    }
    if (asked.empty()) asked = *set;
    std::vector<const Type *> params;
    for (std::size_t i = 0; i < args.size(); i++) {
        const Type *agreed = nullptr;
        bool disagree = false;
        if (isBracedPlaceholder(*args[i]))
            for (std::size_t k = 0; k < asked.size(); k++) {
                const Signature &f = lookup_.functions_[asked[k]];
                if (i >= f.params.size()) continue;
                const Type *p = f.params[i]->isReference() ? f.params[i]->referent()->unqualified()
                                                           : f.params[i]->unqualified();
                if (agreed == nullptr) agreed = f.params[i];
                else if (p != (agreed->isReference() ? agreed->referent()->unqualified()
                                                     : agreed->unqualified())) disagree = true;
            }
        if (disagree)
            src_.fail(pos, "a braced list is given as argument " + std::to_string(i + 1) + " of '" +
                           key + "', whose overloads take different types there - name the type, "
                           "'T{...}', so the list has one thing to make");
        params.push_back(agreed);
    }
    for (std::size_t i = 0; i < args.size(); i++)
        if (isBracedPlaceholder(*args[i]) && params[i] == nullptr)
            src_.fail(pos, "a braced list is given as argument " + std::to_string(i + 1) + " of '" +
                           key + "', and no overload has a parameter there");
    buildBracedArguments(params, args, pos);
}

// [over.over]/1 with the overload set of the call itself: a candidate whose parameter no
// function of the argument's set fits is not viable for it, and the viable ones must agree.
void Parser::pickOverloadArguments(const std::string &key, std::vector<ExprPtr> &args,
                                   const Type *object) {
    bool any = false;
    for (std::size_t i = 0; i < args.size() && !any; i++) any = overloadArgOf(*args[i]) != nullptr;
    if (!any) return;
    const std::string name = object != nullptr ? key : lookup_.qualifyForLookup(key, &sema::Lookup::hasFunctionNamed);
    const std::vector<std::size_t> *callee = lookup_.overloadsOf(name);
    if (callee == nullptr) return;
    for (std::size_t i = 0; i < args.size(); i++) {
        const OverloadArg *oa = overloadArgOf(*args[i]);
        if (oa == nullptr) continue;
        const Signature *picked = nullptr;
        const Type *param = nullptr;
        bool differ = false;
        for (std::size_t k = 0; k < callee->size(); k++) {
            const Signature &f = lookup_.functions_[(*callee)[k]];
            if (f.variadic ? args.size() < overload_.leastArguments(f)
                           : (args.size() > f.params.size() || args.size() < overload_.leastArguments(f))) continue;
            if (i >= f.params.size()) continue;
            // A candidate another written argument rules out picks nothing, so it cannot disagree.
            bool viable = true;
            for (std::size_t j = 0; j < args.size() && j < f.params.size() && viable; j++)
                if (j != i && overloadArgOf(*args[j]) == nullptr && !isBracedPlaceholder(*args[j]))
                    viable = overload_.rankArgument(overload_.ranked(*args[j]), f.params[j]) != Rank::None;
            if (!viable) continue;
            const Signature *one = pickByTarget(oa->set, oa->cls, f.params[i]);
            if (one == nullptr) continue;
            if (picked != nullptr && one != picked) differ = true;
            picked = one;
            param = f.params[i];
        }
        const std::string head = "'" + oa->key + "' names " + std::to_string(oa->set.size()) +
                                 " functions, and ";
        if (differ)
            src_.fail(oa->pos, head + "the overloads of '" + key + "' take different ones of them as "
                               "argument " + std::to_string(i + 1) + " - initialise a pointer of the "
                               "type wanted and pass that");
        if (picked == nullptr)
            src_.fail(oa->pos, head + "no overload of '" + key + "' has a parameter of the type of "
                               "one of them as argument " + std::to_string(i + 1));
        args[i] = overloadArgumentFor(param, *oa);
    }
}

Parser::Signature Parser::resolveOverloadBraced(const std::string &key, std::vector<ExprPtr> &args,
                                                std::size_t pos, const Type *object,
                                                bool objectLvalue) {
    buildBracedArguments(key, args, pos, object);
    return overload_.resolveOverload(key, args, pos, object, objectLvalue);
}

// **Split from completeCall so that overload resolution can stand between them.**
// Choosing a function needs the arguments and converting them needs the function,
// so the two cannot be one pass. A call through a pointer still comes here.
ExprPtr Parser::finishCall(const std::string &name, const std::string &symbol,
                           ExprPtr callee, const Type *returns,
                           const std::vector<const Type *> &params,
                           bool variadic, std::size_t pos) {
    std::vector<ExprPtr> args;
    parseArguments(args);
    buildBracedArguments(params, args, pos);
    return completeCall(name, symbol, std::move(callee), returns, params,
                        variadic, pos, std::move(args));
}

// The caller's half of passing a class by value - a temporary, the copy run into
// it, its address handed over, all one expression - and below it the end of a full
// expression, where those temporaries are destroyed in the reverse of their order.
void Parser::flushTemporaries(std::vector<Kept> &into) {
    std::vector<Effect> steps;
    temporaryEffects(steps);
    appendEffects(steps, into);
}

void Parser::appendEffects(std::vector<Effect> &made, std::vector<Kept> &into) {
    for (Effect &x : made) into.push_back(effectStatement(std::move(x)));
    made.clear();
}

void Parser::temporaryEffects(std::vector<Effect> &into) {
    if (patternBody_) logFrame('X', nullptr, 0, frameSize_);     // m8r5e85: a read's temporaries flushed here, owing no block's pad
    if (pendingTemps_.empty()) return;
    std::vector<Temporary> mine;
    mine.swap(pendingTemps_);
    for (std::size_t k = mine.size(); k-- > 0; ) {
        ExprPtr gone = temporaryDestruction(mine[k], 0);
        if (gone == nullptr) continue;
        into.push_back(Effect{ std::move(gone), mine[k].flag });
    }
}

// **Under its guard, and cleared with it.**
Kept Parser::effectStatement(Effect x) {
    Kept call(std::move(x.expr));
    if (x.loop >= 0) call = eachElement(x.loop, x.count, std::move(call));
    if (x.when >= 0) {
        ExprPtr n(Var::local("$vb", x.when));
        n->setType(types_.intType());
        ExprPtr above(make_owned<Num>(x.above));
        above->setType(types_.intType());
        ExprPtr built(make_owned<Binary>(BinOp::Gt, std::move(n), std::move(above)));
        built->setType(types_.intType());
        std::vector<Kept> calls;
        calls.push_back(std::move(call));
        call = ifStatement(std::move(built), Kept(std::move(calls)), Kept());
    }
    if (x.guard == 0) return call;
    ExprPtr live(Var::local("$guard", x.guard));
    live->setType(types_.intType());
    std::vector<Kept> both;
    both.push_back(std::move(call));
    both.push_back(Kept(setGuard(x.guard, 0)));
    return ifStatement(std::move(live), Kept(std::move(both)), Kept());
}

ExprPtr Parser::temporaryDestruction(const Temporary &t, std::size_t pos) {
    const Signature *dtor = destructorOf(t.type);
    if (dtor == nullptr) return nullptr;
    ExprPtr what(Var::local("$copy", t.slot));
    what->setType(t.type);
    ExprPtr at(make_owned<Unary>('&', std::move(what)));
    at->setType(types_.pointerTo(t.type));
    if (t.count > 0) {
        ExprPtr n(make_owned<Num>(t.count));
        n->setType(types_.get(target_.sizeType()));
        return callVectorLoop(vectorDestructor(t.type, pos), t.type, std::move(at), std::move(n), pos);
    }
    return destructorCall(std::move(at), *dtor, 0);
}

// **Take one temporary off the pending list**, because something else has
// become responsible for it.
int Parser::guardFlag() {
    const int slot = allocateFrameSlot(types_.intType());
    guardSlots_.push_back(slot);
    return slot;
}

ExprPtr Parser::setGuard(int flag, int value) {
    ExprPtr f(Var::local("$guard", flag));
    f->setType(types_.intType());
    ExprPtr n(new Num(static_cast<long long>(value)));
    n->setType(types_.intType());
    ExprPtr set(new Assign(std::move(f), std::move(n)));
    set->setType(types_.intType());
    return set;
}

bool Parser::releaseTemporary(const Expr &value) {
    const Expr *at = &value;
    for (;;) {
        if (const Comma *c = dynamic_cast<const Comma *>(at)) { at = &c->right(); continue; }
        // Both, and in either order: classTemporary hands back
        // `*(ctor(&tmp), &tmp)`, so the walk passes a dereference, a comma and
        // an address-of before it reaches the slot.
        if (const Unary *u = dynamic_cast<const Unary *>(at))
            if (u->op() == '*' || u->op() == '&') { at = &u->operand(); continue; }
        break;
    }
    // **A call's result is a temporary too, and it is not a `Var`.**
    int slot = -1;
    if (const Var *v = dynamic_cast<const Var *>(at)) {
        if (!v->isLocal()) return false;
        slot = v->offset();
    } else if (const Call *c = dynamic_cast<const Call *>(at)) {
        if (c->resultSlot() == 0) return false;
        slot = c->resultSlot();
    } else {
        return false;
    }
    for (std::size_t i = 0; i < pendingTemps_.size(); i++)
        if (pendingTemps_[i].slot == slot) {
            pendingTemps_.erase(pendingTemps_.begin() + i);
            return true;
        }
    return false;
}

// **The pending temporary a bound address names, if any** - its index in pendingTemps_, or -1. The walk passes
// a comma's right side (`*(ctor(&tmp), &tmp)`; or over a saved base pointer, asked on its store), dereference,
// address-of, cast, and a member access ([class.temporary]/5: `const T &m = Pair().b;` keeps the Pair; fix 2).
int Parser::pendingTemporaryOf(const Expr &e) const {
    if (const Comma *c = dynamic_cast<const Comma *>(&e)) {
        const int right = pendingTemporaryOf(c->right());
        if (right >= 0) return right;
        if (dynamic_cast<const Conditional *>(&c->right()) != nullptr ||
            dynamic_cast<const Cast *>(&c->right()) != nullptr)
            if (const Assign *a = dynamic_cast<const Assign *>(&c->left()))
                return pendingTemporaryOf(a->value());
        return -1;
    }
    if (const Unary *u = dynamic_cast<const Unary *>(&e))
        return u->op() == '*' || u->op() == '&' ? pendingTemporaryOf(u->operand()) : -1;
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) return pendingTemporaryOf(c->value());
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e))
        return pendingTemporaryOf(m->object());
    int slot = 0;
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (!v->isLocal()) return -1;
        slot = v->offset();
    } else if (const Call *c = dynamic_cast<const Call *>(&e)) {
        slot = c->resultSlot();
    } else {
        return -1;
    }
    if (slot == 0) return -1;
    for (std::size_t i = 0; i < pendingTemps_.size(); i++)
        if (pendingTemps_[i].slot == slot) return static_cast<int>(i);
    return -1;
}

// **[class.temporary]/5: a temporary bound to a reference lives as long as the
// reference does**, not to the end of the full expression that made it.
bool Parser::extendTemporary(const Expr &addr, const std::string &name) {
    const int i = pendingTemporaryOf(addr);
    if (i < 0) return false;
    const int slot = pendingTemps_[i].slot;
    const Type *cls = pendingTemps_[i].type;
    pendingTemps_.erase(pendingTemps_.begin() + i);
    // The guard flag goes with the entry.
    if (destructorOf(cls) != nullptr)
        alive_.push_back(Alive{ name, slot, cls });
    return true;
}

ExprPtr Parser::endFullExpression(ExprPtr e) {
    if (patternBody_) logFrame('Y', nullptr, 0, frameSize_);     // m8r5e85: a read's temporaries to statementTemps_, its block's pad
    if (patternBody_ && frameLog_ != nullptr && !frameLog_->empty() && frameLog_->back().kind == 'Y') frameLog_->back().node = syn(e).v;     // its expression
    if (pendingTemps_.empty()) return e;
    const syntax::NodeId full = syn(e);
    std::vector<Temporary> mine;
    mine.swap(pendingTemps_);

    // **Every guard starts clear, in front of the whole expression.** A
    // statement inside a loop runs again, and a flag left set from the turn
    // before would have the pad destroy an object this turn never built.
    for (std::size_t k = 0; k < mine.size(); k++) {
        if (mine[k].flag == 0) continue;
        const Type *et = e->type();
        ExprPtr seq(new Comma(setGuard(mine[k].flag, 0), std::move(e)));
        seq->setType(et);
        e = std::move(seq);
    }

    const Type *t = e->type();
    const bool hasValue = t != nullptr && !t->isVoid() && !t->isFunction();
    int keep = 0;
    if (hasValue) {
        keep = allocateFrameSlot(t);
        if (patternBody_ && dependentType(t) && full.valid() && frameLog_ != nullptr && !frameLog_->empty())
            frameLog_->back().node = full.v;     // a dependent value kept: its expression, for layFrame's binding
        ExprPtr where(Var::local("$full", keep));
        where->setType(t);
        ExprPtr save(new Assign(std::move(where), std::move(e)));
        save->setType(t);
        e = std::move(save);
    }
    for (std::size_t k = mine.size(); k-- > 0; ) {
        ExprPtr gone = temporaryDestruction(mine[k], 0);
        if (gone == nullptr) continue;
        // Clear the guard with the destruction, so that a pad later in the
        // same block does not destroy what this statement already has - and
        // ask it first, for the same reason `flushTemporaries` does.
        if (mine[k].flag != 0) {
            ExprPtr clear(new Comma(std::move(gone), setGuard(mine[k].flag, 0)));
            clear->setType(types_.intType());
            ExprPtr live(Var::local("$guard", mine[k].flag));
            live->setType(types_.intType());
            ExprPtr none(new Num(0LL));
            none->setType(types_.intType());
            ExprPtr asked(new Conditional(std::move(live), std::move(clear),
                                          std::move(none)));
            asked->setType(types_.intType());
            gone = std::move(asked);
        }
        ExprPtr seq(new Comma(std::move(e), std::move(gone)));
        seq->setType(t);
        e = std::move(seq);
    }
    if (hasValue) {
        ExprPtr back(Var::local("$full", keep));
        back->setType(t);
        ExprPtr seq(new Comma(std::move(e), std::move(back)));
        seq->setType(t);
        e = std::move(seq);
    }
    // What this statement made, for whoever opens the cleanup regions.
    for (std::size_t k = 0; k < mine.size(); k++)
        if (mine[k].flag != 0) statementTemps_.push_back(mine[k]);
    return e;
}

// What copied a by-value class argument, for the SSA lowering; two different answers for one key leave neither (M3b.2).
void Parser::noteArgumentCopy(syntax::NodeId node, const Type *cls, const std::string &symbol, const Type *signature, bool elided) {
    if (!node.valid()) return;
    const ArgumentCopy b = { symbol, signature, elided };
    const std::uint64_t keys[2] = { copyKey(node, TypeId()), copyKey(node, TypeTable::id(cls)) };
    for (std::uint64_t key : keys) {
        const std::unordered_map<std::uint64_t, ArgumentCopy>::iterator had = argumentCopies_.find(key);
        if (had == argumentCopies_.end()) argumentCopies_[key] = b;
        else if (had->second.symbol != b.symbol || had->second.signature != b.signature || had->second.elided != b.elided) {
            had->second.symbol.clear();
            had->second.elided = false;
        }
    }
}

ExprPtr Parser::materialiseCopy(const Type *type, ExprPtr arg, std::size_t pos,
                                const std::string &what,
                                std::vector<Temporary> &destroy, syntax::NodeId written) {
    const Type *cls = type->unqualified();
    // The record goes by the argument as written: a converting constructor's temporary stands in for it here.
    const syntax::NodeId argNode = written.valid() ? written : arg->syntax();
    // **A by-value parameter is initialised from the argument, so anything that is
    // not an lvalue moves into it.** This path predates rvalue references and
    // reaches for the copy by name, so the choice is made here instead.
    const Signature *cc = nullptr;
    if (!isLvalue(*arg)) cc = classes_.moveConstructorOf(cls);
    if (cc == nullptr) cc = classes_.copyConstructorOf(cls);

    // **[dcl.init]/17 makes this copy-initialization, so the constructor it picks
    // may not be `explicit`** - the third place that rule bites and the least
    // obvious, nothing at the call site being written with an `=` in it.
    if (cc != nullptr && cc->isExplicit)
        src_.fail(pos, what + " is a '" + cls->describe() + "' passed by "
                       "value, which copy-initialises it from the argument - "
                       "and that may not pick the 'explicit' constructor this "
                       "class copies with. Take it by reference, or make the "
                       "copy constructor not explicit");

    // **A class that declares a move constructor cannot be passed by value from an
    // lvalue**: [class.copy]/7 deletes its implicit copy constructor, and here that
    // deletion is an absence, which the byte path below would answer for.
    if (cc == nullptr) {
        const Signature *mv = classes_.moveConstructorOf(cls);
        if (mv != nullptr && !mv->implicit)
            src_.fail(pos, what + " is a '" + cls->describe() + "' passed by "
                           "value, and this class declares a move constructor "
                           "- so its copy constructor is deleted and an lvalue "
                           "cannot be copied into the parameter. Write "
                           "'static_cast<" + cls->describe() + " &&>(...)' to "
                           "move out of it, or give the class a copy "
                           "constructor");
    }

    // **A class that only has a destructor still goes by address on Itanium**, and
    // the caller's copy is a move of bytes rather than a call, copying it being
    // trivial. What is not trivial is destroying it, which is why it travels so.
    if (cc == nullptr) {
        checkAssignable(*arg, cls, pos, what);
        const int plain = allocateFrameSlot(cls);
        const Type *to = types_.pointerTo(cls);
        int guard = 0;
        if (destructorOf(cls) != nullptr) {
            guard = guardFlag();
            destroy.push_back(Temporary{ plain, cls, guard });
        }

        ExprPtr slot(Var::local("$copy", plain));
        slot->setType(cls);
        ExprPtr store(new Assign(std::move(slot), std::move(arg)));
        store->setType(cls);
        // The copy exists from here, and the pad may run from here on.
        if (guard != 0) {
            ExprPtr mark(new Comma(std::move(store), setGuard(guard, 1)));
            mark->setType(types_.intType());
            store = std::move(mark);
        }

        ExprPtr again(Var::local("$copy", plain));
        again->setType(cls);
        ExprPtr at(new Unary('&', std::move(again)));
        at->setType(to);

        ExprPtr node(new Comma(std::move(store), std::move(at)));
        node->setType(to);
        return node;
    }
    // [over.best.ics]/6: a derived object is copied into a base parameter from its base subobject.
    if (arg->type() != nullptr && arg->type()->unqualified() != cls && isGlvalue(*arg) &&
        arg->type()->unqualified()->isStructOrUnion() && accessibleBaseOffset(arg->type(), cls) >= 0)
        arg = baseSubobject(std::move(arg), cls);
    if (cc->access != Access::Public && !insideAccessOf(cls, cc->access) &&
        !isFriendOf(cls))
        src_.fail(pos, "'" + cls->describe() + "' is passed by value as " + what +
                       ", which copies it, and its copy constructor is " +
                       (cc->access == Access::Private ? "private" : "protected"));
    checkAssignable(*arg, cls, pos, what);

    const int tmp = allocateFrameSlot(cls);
    const Type *ptr = types_.pointerTo(cls);
    int guard = 0;
    if (destructorOf(cls) != nullptr) {
        guard = guardFlag();
        destroy.push_back(Temporary{ tmp, cls, guard });
    }

    // **Elision, where the argument is already one of these coming back through a
    // hidden pointer.** The call builds its result straight into the temporary this
    // argument needs, so no copy constructor runs - as clang does at -O0.
    if (Call *made = producingCall(arg.get())) {
        if (made->type() == cls && abi_.returnsIndirectly(*cls, target_, made->hasThis())) {
            noteArgumentCopy(argNode, cls, std::string(), nullptr, true);
            claimCallResult(*made, tmp);
            ExprPtr built(Var::local("$copy", tmp));
            built->setType(cls);
            ExprPtr at(new Unary('&', std::move(built)));
            at->setType(ptr);
            if (guard != 0) {
                ExprPtr mark(new Comma(std::move(arg), setGuard(guard, 1)));
                mark->setType(types_.intType());
                arg = std::move(mark);
            }
            ExprPtr node(new Comma(std::move(arg), std::move(at)));
            node->setType(ptr);
            return node;
        }
    }

    markUsed(cc);
    {
        std::vector<const Type *> full(1, ptr);
        full.push_back(cc->params[0]);
        noteArgumentCopy(argNode, cls, cc->symbol, types_.functionType(types_.get(Kind::Void), full, false), false);
    }

    ExprPtr slot(Var::local("$copy", tmp));
    slot->setType(cls);
    ExprPtr addr(new Unary('&', std::move(slot)));
    addr->setType(ptr);

    std::vector<ExprPtr> ctorArgs;
    ctorArgs.push_back(std::move(addr));
    ctorArgs.push_back(std::move(arg));
    std::vector<const Type *> ps;
    ps.push_back(ptr);
    ps.push_back(cc->params[0]);
    ExprPtr build = completeCall(cls->tag(), cc->symbol, nullptr,
                                 types_.get(Kind::Void), ps, false, pos,
                                 std::move(ctorArgs));

    if (guard != 0) {
        ExprPtr mark(new Comma(std::move(build), setGuard(guard, 1)));
        mark->setType(types_.intType());
        build = std::move(mark);
    }

    ExprPtr again(Var::local("$copy", tmp));
    again->setType(cls);
    ExprPtr result(new Unary('&', std::move(again)));
    result->setType(ptr);

    ExprPtr node(new Comma(std::move(build), std::move(result)));
    node->setType(ptr);
    return node;
}

ExprPtr Parser::completeCall(const std::string &name, const std::string &symbol,
                             ExprPtr callee, const Type *returns,
                             const std::vector<const Type *> &params,
                             bool variadic, std::size_t pos,
                             std::vector<ExprPtr> args, bool hasThis,
                             int vbInit) {
    // **cl's hidden most-derived flag, added here and nowhere else.**
    if (vbInit >= 0 && !msVbaseCtors_.empty() &&
        msVbaseCtors_.count(symbol) != 0) {
        std::vector<const Type *> withFlag(params);
        withFlag.push_back(types_.intType());
        ExprPtr flag(new Num(static_cast<long long>(vbInit)));
        flag->setType(types_.intType());
        args.push_back(std::move(flag));
        return completeCall(name, symbol, std::move(callee), returns, withFlag,
                            variadic, pos, std::move(args), hasThis, -1);
    }
    if (variadic ? args.size() < params.size() : args.size() != params.size())
        src_.fail(pos, "'" + name + "' takes " + (variadic ? "at least " : "") +
                       std::to_string(params.size()) + " argument(s), given " +
                       std::to_string(args.size()));
    // A list nobody built reaches here from a road that never asked its parameter's type.
    refuseOverloadArguments(args, name);
    for (std::size_t i = 0; i < args.size(); i++)
        if (isBracedPlaceholder(*args[i]))
            src_.fail(pos, "a braced list as argument " + std::to_string(i + 1) + " of '" + name +
                           "' is not supported yet on this road - name the type, 'T{...}'");

    // **A call through a pointer promises nothing.**
    if (callee != nullptr) mayThrow_++;

    // Temporaries this call makes for its by-value class arguments, and which this call therefore has to destroy once it returns.
    std::vector<Temporary> destroy;

    for (std::size_t i = 0; i < args.size(); i++) {
        if (i >= params.size()) {
            args[i] = defaultPromote(decay(std::move(args[i])));
            continue;
        }
        std::string what = "argument " + std::to_string(i + 1) + " of '" + name + "'";
        const syntax::NodeId written = args[i]->syntax();
        // **[over.ics.user]: a converting constructor may be called to make an
        // argument.**
        if (ExprPtr made = userConversion(params[i], args[i], pos))
            args[i] = std::move(made);
        if (params[i]->isReference()) {
            args[i] = bindReference(params[i], std::move(args[i]), pos, what);
        } else if (Abi::passedByAddress(*params[i], target_)) {
            // **A class whose copy is a constructor call is copied by the caller**, into a temporary the caller owns,
            // and the callee receives its address. Measured on all three targets: clang and cl copy at the call site.
            args[i] = materialiseCopy(params[i], std::move(args[i]), pos, what,
                                      destroy, written);
        } else {
            args[i] = decay(std::move(args[i]));
            checkAssignable(*args[i], params[i], pos, what);
            args[i] = convert(std::move(args[i]), params[i]);
        }
        // The converted argument keeps the written syntax, which a default completing the call is matched by (M3b.2).
        if (!args[i]->syntax().valid()) args[i]->setSyntax(written);
    }

    int slot = returns->isStructOrUnion() ? allocateFrameSlot(returns) : 0;
    int named = static_cast<int>(params.size());

    std::vector<int> argSlots(args.size(), 0);
    for (std::size_t i = 0; i < args.size(); i++)
        if (args[i]->type()->isStructOrUnion()) {
            argSlots[i] = allocateFrameSlot(args[i]->type());
            if (patternBody_ && frameLog_ != nullptr && args[i]->syntax().valid())     // by its argument: layFrame drops it for a bound `&`
                frameLog_->back().node = args[i]->syntax().v, frameLog_->back().argument = true;
        }

    const bool indirect = callee != nullptr;     // asked before the callee is moved into the Call (C2)
    Call *call = new Call(name, std::move(callee), std::move(args), variadic,
                          slot, named, std::move(argSlots));
    call->setSymbol(symbol);
    call->setHasThis(hasThis);
    ExprPtr n(call);
    n->setType(returns);

    // **The caller destroys the copies it made** - measured from clang. The
    // Microsoft ABI puts that on the callee; docs/CONFORMANCE.md has the cost.
    // They go to the full expression, which is when the standard destroys them.
    if (!target_.microsoftNames())
        for (std::size_t k = 0; k < destroy.size(); k++)
            pendingTemps_.push_back(destroy[k]);

    // **And the object the call returns is a temporary like any other.**
    if (slot != 0 && destructorOf(returns) != nullptr)
        pendingTemps_.push_back(Temporary{ slot, returns->unqualified(), 0 });

    // A call that returns a reference is a glvalue - useReference wraps the
    // returned address in the dereference the caller named - an lvalue for
    // `T &` and an xvalue for `T &&`, [expr.call]/10: what std::move binds.
    const bool xvalue = n->type()->isReference() && n->type()->isRValueReference();
    ExprPtr made = useReference(std::move(n));
    if (xvalue) made->setXvalue();
    // The function this call reached, by its symbol - a direct call's, an overloaded operator's, a constructor's - or
    // the function type it calls through, with no symbol, for a call through a pointer or a vtable slot.
    if (!symbol.empty() || indirect) {
        Resolved r = resolvedAs(Resolved::Call, types_.functionType(returns, params, variadic), symbol);
        r.hasThis = hasThis;
        r.indirect = indirect;
        made = resolve(std::move(made), r);
    }
    return made;
}

void Parser::claimCallResult(Call &c, int slot) {
    const int had = c.resultSlot();
    if (had != 0)
        for (std::size_t i = 0; i < pendingTemps_.size(); i++)
            if (pendingTemps_[i].slot == had) {
                pendingTemps_.erase(pendingTemps_.begin() +
                                    static_cast<long>(i));
                break;
            }
    c.setResultSlot(slot);
    noteCallSlots(c);
}

// **The class whose scope declares `name`**, a member template counting as a declaration:
// `q * r` for a `Q : V` finds V's `template <int K> operator*`, [class.member.lookup].
const Type *Parser::declaringClassOf(const Type *cls, const std::string &name) const {
    if (cls == nullptr) return nullptr;
    const Type *c = cls->unqualified();
    if (lookup_.overloadsOf(c->tag() + "::" + name) != nullptr || isMemberTemplate(c, name)) return c;
    for (const Type::BaseSpec &b : c->bases())
        if (const Type *found = declaringClassOf(b.type, name)) return found;
    return nullptr;
}

ExprPtr Parser::memberCall(ExprPtr object, const Type *cls,
                           const std::string &name, std::size_t pos) {
    std::vector<ExprPtr> args;
    parseArguments(args);
    return memberCallWith(std::move(object), cls, name, pos, std::move(args));
}

// The same call with its arguments already in hand. **An overloaded operator is
// what split this in two**: `a + b` has parsed its right operand long before it
// knows there is a call here, so the arguments cannot come off the token stream.
ExprPtr Parser::memberCallWith(ExprPtr object, const Type *cls,
                               const std::string &name, std::size_t pos,
                               std::vector<ExprPtr> args,
                               const Type *forceOwner) {
    // A read's member call over a dependent argument is no call yet: which member it means is substitution's.
    if (patternBody_ && argsDependent_) return zeroOf(dependentResult());
    const Type *plain = cls->unqualified();

    // **A member function is looked for up the base chain**, unlike a data
    // member, which the layout copied down: a member lives at an offset and a
    // function under a name.
    const Type *owner = forceOwner != nullptr ? forceOwner->unqualified()
                                              : lookup_.findMemberOwner(plain, name);
    if (owner == nullptr) owner = plain;
    std::string key = owner->tag() + "::" + name;

    // The object's value category is what a ref-qualifier is ranked against, [over.match.funcs]/4.
    const Signature &sig = resolveOverloadBraced(key, args, pos, cls, objectIsLvalue(*object));
    applyDefaults(sig, args, pos);
    const Type *const named = owner;     // the class the name was found in, a using-declaration's own
    // One a using-declaration brought in is the base's, called on the base as if found there (M1 L2).
    if (forceOwner == nullptr && !sig.owner.empty() && sig.owner != owner->tag())
        if (const Type *declared = lookup_.findTypedef(sig.owner))
            if (declared->isStructOrUnion() && accessibleBaseOffset(plain, declared->unqualified()) >= 0) {
                owner = declared->unqualified();
                key = owner->tag() + "::" + name;
            }

    // Now there IS an inside, and this is where it starts to mean something:
    // a private member is reachable from another member of the same class, and not from one of
    // a class derived from it ([class.access]/1): asked of the class that declares it.
    const Type *const through = sig.access == Access::Private ? named : plain;
    if (sig.access != Access::Public && !insideAccessOf(through, sig.access) &&
        !insideAccessOf(owner, sig.access) && !isFriendOf(through) &&
        !isFriendOf(owner)) {
        const char *how = sig.access == Access::Private ? "private" : "protected";
        src_.fail(pos, "'" + name + "' is " + how + " in '" + through->describe() +
                       "' - it can be called only from inside the class");
    }
    // **A static member called through an object.**
    if (sig.isStaticMember) {
        ExprPtr call = completeCall(key, sig.symbol, nullptr, sig.returns,
                                    sig.params, sig.variadic, pos,
                                    std::move(args), false);
        if (clonePure(*object) != nullptr) return call;
        const Type *rt = call->type();
        const std::uint32_t reached = call->resolved();
        ExprPtr both(new Comma(std::move(object), std::move(call)));
        both->setType(rt);
        both->setResolved(reached);    // the call's record on the node the syntax takes (C2)
        return both;
    }

    if (cls->isConst() && !sig.constThis)
        src_.fail(pos, "'" + name + "' is not a const member function, and this "
                       "object is const - calling it could change what the "
                       "const promised not to");

    // `this` inside the base's member function is a Base *, and the base
    // subobject sits at offset 0 - so the derived address IS that pointer and
    // the conversion costs nothing at run time.
    const Type *self = owner;
    const Type *pointee = sig.constThis ? types_.withConst(self) : self;
    const Type *thisType = types_.pointerTo(pointee);

    // **`this` is the base's address, not the object's**, and they differ once a
    // class has a second base: B sits at offset 4 in C, so B's member functions
    // expect &c + 4. convert() moves a pointer to a base, so it is built as one.
    ExprPtr addr(new Unary('&', std::move(object)));
    addr->setType(types_.pointerTo(plain));
    if (owner != plain) addr = convert(std::move(addr), thisType);
    else addr->setType(thisType);

    std::vector<const Type *> full;
    full.push_back(thisType);
    for (std::size_t i = 0; i < sig.params.size(); i++) full.push_back(sig.params[i]);

    // **A virtual call reads the slot rather than naming the function.** The
    // object's first word is the vptr and the slot is at the same index in every
    // class of the chain; below the load it is an ordinary indirect call.
    ExprPtr callee;
    ExprPtr keepAddress;
    int vslot = -1;
    // **A qualified call is never dispatched** - [expr.call]/1 - which is the
    // whole reason an override writes `Base::f(...)` to reach what it replaced.
    if (sig.isVirtual && forceOwner == nullptr) {
        int index = classes_.slotOf(plain, sig);
        // **A function of a base off the primary chain** - a second base, a
        // virtual one - is not in this class's table: `addr` is that base's
        // subobject by now, and its own vptr and slot are what dispatch it.
        if (index < 0 && owner != plain) index = classes_.slotOf(owner, sig);
        if (index < 0)
            src_.fail(pos, "'" + name + "' is virtual but has no vtable slot in "
                           "'" + plain->describe() + "'");
        vslot = index;

        const Type *fnType = types_.functionType(sig.returns, full, sig.variadic);
        const Type *fnPtr = types_.pointerTo(fnType);
        const Type *table = types_.pointerTo(fnPtr);       // what the vptr is

        // **The address is needed twice** - to read the vptr out of the object and
        // as the `this` argument - and an expression is used up when it is moved.
        // So it goes into a slot and both readers name that, as `new` does.
        int slot = allocateFrameSlot(thisType);
        std::string temp = ".vc" + std::to_string(refTemps_++);

        ExprPtr held(Var::local(temp, slot));
        held->setType(thisType);
        keepAddress.reset(new Assign(std::move(held), std::move(addr)));
        keepAddress->setType(thisType);

        ExprPtr again(Var::local(temp, slot));
        again->setType(thisType);
        addr.reset(Var::local(temp, slot));
        addr->setType(thisType);

        ExprPtr forLoad(new Cast(types_.pointerTo(table), std::move(again)));
        forLoad->setType(types_.pointerTo(table));
        ExprPtr vptr(new Unary('*', std::move(forLoad)));
        vptr->setType(table);

        if (index != 0) {
            // Bytes again, and for the same reason as the header skip in the
            // constructor: a hand-built Add is not scaled by the pointee.
            ExprPtr at(new Num(static_cast<long long>(index) * fnPtr->size(target_)));
            at->setType(types_.intType());
            ExprPtr moved(new Binary(BinOp::Add, std::move(vptr), std::move(at)));
            moved->setType(table);
            vptr = std::move(moved);
        }
        ExprPtr entry(new Unary('*', std::move(vptr)));
        entry->setType(fnPtr);
        callee = std::move(entry);
    }

    std::vector<ExprPtr> all;
    all.push_back(std::move(addr));
    for (std::size_t i = 0; i < args.size(); i++) all.push_back(std::move(args[i]));

    // The object's address went in front of the written arguments a few lines up,
    // which is what makes this an ordinary call from here down - and what the
    // Microsoft ABI has to be told, its hidden return pointer following `this`.
    ExprPtr call = completeCall(name, sig.symbol, std::move(callee), sig.returns,
                                full, sig.variadic, pos, std::move(all), true);
    if (vslot >= 0 && call->resolved() != 0) resolvedTable_[call->resolved()].vslot = vslot;   // the slot it reads (M3b.2)
    if (keepAddress == nullptr) return call;

    // The address is saved, then the call reads it - in that order, which the
    // comma operator is exactly for.
    const Type *result = call->type();
    const std::uint32_t reached = call->resolved();
    ExprPtr both(new Comma(std::move(keepAddress), std::move(call)));
    both->setType(result);
    both->setResolved(reached);    // the call's record on the node the syntax takes (C2)
    return both;
}

// [class.access]: a member that is not public may be named only from inside the
// class - and [class.friend], by a function the class granted access to. Those two
// are the only ways past a private member, and are asked in the same breath.
bool Parser::isFriendOf(const Type *cls) const {
    if (isFriendClassOf(cls)) return true;
    if (cls == nullptr) return false;
    std::map<std::string, std::vector<std::string> >::const_iterator it =
        friends_.find(cls->unqualified()->tag());
    if (it == friends_.end()) return false;
    // The function being read, and each function a local class around it was written in, [class.access]/2.
    std::vector<std::string> fns(1, currentFunction_);
    for (const Type *c = currentClass_; c != nullptr;) {
        std::map<std::string, std::string>::const_iterator o = localClassOwner_.find(c->unqualified()->tag());
        if (o == localClassOwner_.end()) break;
        fns.push_back(o->second);
        std::map<std::string, const Type *>::const_iterator in = localClassOuter_.find(c->unqualified()->tag());
        c = in != localClassOuter_.end() ? in->second : nullptr;
    }
    for (std::size_t f = 0, written = fns.size(); f < written; f++)     // a specialization of a befriended template, [temp.friend]/1
        if (specializationOf_.count(fns[f]) != 0) fns.push_back(specializationOf_.find(fns[f])->second);
    if (at_ >= readingFrom_ && at_ < readingTo_) fns.push_back(readingTemplate_);     // the template's own definition, read
    for (std::size_t f = 0; f < fns.size(); f++)
        for (std::size_t i = 0; i < it->second.size(); i++)
            if (!fns[f].empty() && friendIs(it->second[i], fns[f])) return true;
    return false;
}

// **A lambda has the access of the function it was written in** -
// [expr.prim.lambda]/7.
bool derivesFrom(const Type *cls, const Type *want) {
    if (cls == nullptr) return false;
    const std::vector<Type::BaseSpec> &bs = cls->unqualified()->bases();
    for (std::size_t i = 0; i < bs.size(); i++) {
        if (bs[i].type->unqualified() == want) return true;
        if (derivesFrom(bs[i].type, want)) return true;
    }
    return false;
}

bool Parser::explicitDeclaration() const {
    std::size_t k = at_;
    while (k > 0 && !tokens_[k - 1].is(";") && !tokens_[k - 1].is("{") && !tokens_[k - 1].is("}")) k--;
    if (tokens_[k].is("extern")) k++;
    return tokens_[k].is("template") && (!tokens_[k + 1].is("<") || tokens_[k + 2].is(">"));
}

void Parser::checkNestedAccess(const Type *cls, const std::string &member, const Type *found, std::size_t consumed, std::size_t pos) const {
    const Type *const in = found->enclosing();
    if (in == nullptr || found->nestedAccess() == Access::Public || found->localName() != member) return;
    if (in->unqualified() != cls->unqualified()) {     // a base's: named through a type another class of the path declares, it is that class's
        if (lookup_.hasTypeNamed(cls->unqualified()->tag() + "::" + member) || !derivesFrom(cls, in->unqualified())) return;
        for (const Type::BaseSpec &b : cls->unqualified()->bases())
            if (b.type->unqualified() != in->unqualified() && lookup_.hasTypeNamed(b.type->unqualified()->tag() + "::" + member)) return;
    }
    if (insideClass(in) || insideAccessOf(in, found->nestedAccess()) || isFriendOf(in) || definesMemberOf(in, consumed)) return;
    // A signature's class, and the class of the function a local class or a closure is written in.
    std::vector<const Type *> around;
    around.push_back(signatureClass_);
    around.push_back(localOuterClass_);
    around.push_back(lambdaScope());
    if (!inlineOwner_.empty()) around.push_back(lookup_.findTypedef(inlineOwner_));
    // [class.access.nest]/1 of a protected one: a class nested in a derived class.
    for (const Type *c = currentClass_; c != nullptr; c = c->enclosing()) around.push_back(c);
    for (const Type *c : classStack_)
        for (; c != nullptr; c = c->enclosing()) around.push_back(c);
    for (const Type *a : around)
        for (const Type *c = a; c != nullptr; c = c->enclosing())
            if (c->unqualified() == in->unqualified() || (found->nestedAccess() == Access::Protected && derivesFrom(c, in->unqualified()))) return;
    // A member of a class derived from it defined outside: `typename Base<T>::Node *Derived<T>::at()`.
    if (found->nestedAccess() == Access::Protected && definesMemberOf(in, consumed, true)) return;
    if (explicitDeclaration()) return;
    src_.fail(pos, "'" + member + "' is " + (found->nestedAccess() == Access::Private ? "private" : "protected") + " in '" + in->tag() + "'");
}

bool Parser::insideAccessOf(const Type *cls, Access access) const {
    if (cls == nullptr) return false;
    const Type *want = cls->unqualified();
    // The class's own body reaches everything it declares - [class.access]/1.
    for (std::size_t i = 0; i < classStack_.size(); i++)
        if (classStack_[i] == want) return true;
    // **And so does a class nested in it** - [class.access.nest]/1, C++11's rule: a nested class is a
    // member, and a member has the access of any other (1.27, 2026-10-21, review of 1.25, item 3:
    // `Outer::Inner::peek(const Outer &o)` reading `o.secret` found "no member").
    for (std::size_t i = 0; i <= classStack_.size(); i++) {
        const Type *here = i < classStack_.size() ? classStack_[i] : currentClass_;
        for (const Type *e = here != nullptr ? here->enclosing() : nullptr; e != nullptr; e = e->enclosing())
            if (e->unqualified() == want) return true;
    }
    if (currentClass_ == nullptr) return false;
    if (currentClass_ == want) return true;
    if (access == Access::Protected && derivesFrom(currentClass_, want))
        return true;
    // A local class has the access of the member function it is written in, [class.local]/1.
    for (const Type *c = currentClass_;;) {
        std::map<std::string, const Type *>::const_iterator in = localClassOuter_.find(c->unqualified()->tag());
        if (in == localClassOuter_.end()) break;
        c = in->second;
        if (c->unqualified() == want || (access == Access::Protected && derivesFrom(c, want))) return true;
    }
    std::map<std::string, const Type *>::const_iterator outer =
        closureOuter_.find(currentClass_->unqualified()->tag());
    return outer != closureOuter_.end() &&
           outer->second->unqualified() == want;
}

bool Parser::basesDeclaring(const Type *c, const std::string &name, std::vector<const Type *> *out) const {
    // A class made from a template searches, as its template's name, only the bases that depend on no parameter ([temp.dep]/3).
    const std::vector<const Type *> *fixed = nullptr;
    if (c->isSpecialization()) {
        const std::map<std::string, std::vector<const Type *> >::const_iterator plain = tmpl_.plainBases_.find(c->templateName());
        if (plain == tmpl_.plainBases_.end()) return false;
        fixed = &plain->second;
    }
    for (const Type::BaseSpec *b : c->directBases()) {
        const Type *const base = b->type->unqualified();
        if (dependentType(base) || (fixed != nullptr && std::find(fixed->begin(), fixed->end(), base) == fixed->end())) continue;
        if (base->isSpecialization() || !base->isComplete()) return false;
        if (declaresMember(base, name, false)) {
            if (std::find(out->begin(), out->end(), base) == out->end()) out->push_back(base);
        } else if (!basesDeclaring(base, name, out)) {
            return false;
        }
    }
    return true;
}

void Parser::checkScopeName(const std::string &name, std::size_t pos) const {
    if (absoluteLookup_ || boundTypeParams_.count(name) != 0 || boundValueParams_.count(name) != 0) return;
    std::vector<const Type *> roots;
    for (std::size_t i = classStack_.size(); i-- > 0; ) roots.push_back(classStack_[i]);
    roots.push_back(currentClass_);
    roots.push_back(lambdaScope());
    roots.push_back(signatureClass_);
    if (!inlineOwner_.empty()) roots.push_back(lookup_.findTypedef(inlineOwner_));
    roots.push_back(localOuterClass_);
    std::vector<const Type *> scopes;     // each class around the use, nearest first
    for (const Type *r : roots)
        for (const Type *c = r; c != nullptr; c = c->enclosing()) scopes.push_back(c->unqualified());
    std::vector<const Type *> found;
    const Type *in = nullptr;
    for (std::size_t i = 0; i < scopes.size() && found.empty(); i++) {
        in = scopes[i];
        if (!in->isStructOrUnion() || in->localName() == name || in->templateName() == name || declaresMember(in, name, false) ||
            (in->enclosing() != nullptr && in->enclosing()->isSpecialization()) || !basesDeclaring(in, name, &found)) return;
    }
    if (found.empty()) return;
    // What each declares: a type, or a value - an enumerator or a static data member; a function or a data member is asked elsewhere.
    std::size_t types = 0, values = 0;
    for (const Type *b : found) {
        const std::string key = b->tag() + "::" + name;
        const bool type = lookup_.hasTypeNamed(key), value = lookup_.hasEnumNamed(key) || b->findStaticMember(name) != nullptr;
        if (type == value || lookup_.hasFunctionNamed(key) || tmpl_.memberTemplates_.count(key) != 0) return;
        (type ? types : values)++;
    }
    if (found.size() == 1) {
        const Type *const b = found[0];
        const std::map<std::string, Access>::const_iterator own = lookup_.memberAccess_.find(b->tag() + "::" + name);
        if (own == lookup_.memberAccess_.end() || own->second != Access::Private || insideClass(b) || insideAccessOf(b, Access::Private) || isFriendOf(b)) return;
        for (const Type *c : scopes) if (c == b) return;
        // A friend outside the function or class being read, or one a template made, is not told from another here.
        if ((currentClass_ == nullptr || in->isSpecialization() || patternBody_) &&
            (friends_.count(b->tag()) != 0 || friendClasses_.count(b->tag()) != 0)) return;
        src_.fail(pos, "'" + name + "' is private in '" + b->tag() + "', a base of '" + in->tag() + "'");
    }
    if (types != 0 && values != 0) return;
    for (const Type *a : found)
        for (const Type *b : found)
            if (a != b && derivesFrom(a, b)) return;     // one may hide the other through a virtual base ([class.member.lookup]/5)
    const Type *const first = types != 0 ? lookup_.findTypedef(found[0]->tag() + "::" + name) : nullptr;
    bool same = types != 0;     // one type under both names is one entity ([class.member.lookup]/5's note)
    for (const Type *b : found) same = same && lookup_.findTypedef(b->tag() + "::" + name) == first;
    if (!same)
        src_.fail(pos, "'" + name + "' is ambiguous - '" + found[0]->tag() + "' and '" + found[1]->tag() + "', both bases of '" +
                       in->tag() + "', declare it ([class.member.lookup]/7); name one with '" + found[0]->tag() + "::" + name + "'");
}

bool Parser::accessibleFrom(const Type *from, const Type *owner,
                            Access a) const {
    if (a == Access::Public) return true;
    if (from == nullptr || owner == nullptr) return false;
    const Type *want = owner->unqualified();
    if (from->unqualified() == want) return true;
    return a == Access::Protected && derivesFrom(from->unqualified(), want);
}

// [class.access.base]/4: each step down is accessible where its base is public, or the code
// is a member or friend of the class that names it, or - a protected base - a member of a
// class derived from that one. A chain of accessible steps is an accessible base, (d).
bool Parser::baseStepAccessible(const Type *d, Access how) const {
    if (how == Access::Public) return true;
    if (insideAccessOf(d, Access::Private) || isFriendOf(d)) return true;
    return how == Access::Protected && insideAccessOf(d, Access::Protected);
}

int Parser::accessibleBaseOffset(const Type *derived, const Type *base) const {
    if (derived == nullptr || base == nullptr) return -1;
    const Type *d = derived->unqualified();
    if (d == base->unqualified()) return 0;
    const std::vector<Type::BaseSpec> &bases = d->bases();
    for (std::size_t i = 0; i < bases.size(); i++) {
        if (!baseStepAccessible(d, bases[i].access)) continue;
        const int deeper = accessibleBaseOffset(bases[i].type, base);
        if (deeper >= 0) return bases[i].offset + deeper;
    }
    return -1;
}

// The classes of `cls`'s bases that declare `name`, the nearest on each path: one hides those below it ([class.member.lookup]).
void Parser::nearestDeclaring(const Type *cls, const std::string &name, std::vector<const Type *> *out) const {
    for (const Type::BaseSpec &b : cls->unqualified()->bases()) {
        const Type *t = b.type->unqualified();
        if (!declaresMember(t, name, false)) { nearestDeclaring(t, name, out); continue; }
        bool had = false;
        for (std::size_t i = 0; i < out->size(); i++) had = had || (*out)[i] == t;
        if (!had) out->push_back(t);
    }
}

// `D::g` where D declares no g: the key of the static member functions a base of it declares ([class.qual]/1), or empty.
std::string Parser::inheritedStaticKey(const Type *cls, const std::string &name, std::size_t pos) const {
    if (declaresMember(cls->unqualified(), name, false)) return std::string();
    std::vector<const Type *> owners;
    nearestDeclaring(cls, name, &owners);
    if (owners.empty()) return std::string();
    const std::string key = owners[0]->tag() + "::" + name;
    const std::vector<std::size_t> *set = lookup_.overloadsOf(key);
    if (set == nullptr) return std::string();
    for (std::size_t i : *set)
        if (!lookup_.functions_[i].isStaticMember) return std::string();
    if (owners.size() > 1)
        src_.fail(pos, "'" + name + "' is in '" + owners[0]->describe() + "' and in '" + owners[1]->describe() +
                       "', two bases of '" + cls->describe() + "', so naming it here is ambiguous");
    if (accessibleBaseOffset(cls, owners[0]) < 0)
        src_.fail(pos, "'" + name + "' is a member of '" + owners[0]->describe() + "' that '" + cls->describe() +
                       "' reaches through a base not accessible here - [class.access.base]/5");
    return key;
}

// What a member declared in `decl` with `own` access is as a member of `cls` - the
// least restrictive path, a private one going no further; false where it is not one.
static bool accessAsMemberOf(const Type *cls, const Type *decl, Access own, Access *out) {
    if (cls == decl) { *out = own; return true; }
    bool found = false;
    for (const Type::BaseSpec &b : cls->bases()) {
        const Type *bt = b.type->unqualified();
        if (!b.direct || (bt != decl && !derivesFrom(bt, decl))) continue;
        Access inB;
        if (!accessAsMemberOf(bt, decl, own, &inB) || inB == Access::Private) continue;
        const Access here = inB > b.access ? inB : b.access;
        if (!found || here < *out) *out = here;
        found = true;
    }
    return found;
}

// [class.access.base]/5: a member named in `n` is accessible as a member of `n` (a)-(c), or
// through a base of `n` accessible here in which it is accessible, (d).
bool Parser::memberReachable(const Type *n, const Type *decl, Access own) const {
    Access a;
    if (accessAsMemberOf(n, decl, own, &a)) {
        if (a == Access::Public) return true;
        if (insideAccessOf(n, Access::Private) || isFriendOf(n)) return true;
        if (a == Access::Protected && insideAccessOf(n, Access::Protected)) return true;
    }
    for (const Type::BaseSpec &b : n->bases()) {
        const Type *bt = b.type->unqualified();
        if (!b.direct || (bt != decl && !derivesFrom(bt, decl))) continue;
        if (baseStepAccessible(n, b.access) && memberReachable(bt, decl, own)) return true;
    }
    return false;
}

// S8b: a member named through `object` from inside class `ctx` (or null) and function `fn`, asked of them alone -
// the class itself, a class nested in it, a derived class for protected, a friend function; true is checkAccessible's yes.
bool Parser::accessibleIn(const Type *ctx, const std::string &fn, const Type *object, const Member &m) const {
    if (m.access == Access::Public) return true;
    const Type *owner = m.declaredIn != nullptr ? m.declaredIn : object;
    if (owner == nullptr) return false;
    const Type *want = owner->unqualified();
    for (const Type *e = ctx; e != nullptr; e = e->enclosing())
        if (e->unqualified() == want) return true;
    if (ctx != nullptr && m.access == Access::Protected && derivesFrom(ctx, want)) return true;
    std::map<std::string, std::vector<std::string> >::const_iterator it = friends_.find(want->tag());
    const std::map<std::string, std::string>::const_iterator of = specializationOf_.find(fn);
    for (std::size_t i = 0; !fn.empty() && it != friends_.end() && i < it->second.size(); i++)
        if (it->second[i] == fn || (of != specializationOf_.end() && friendIs(it->second[i], of->second))) return true;
    return false;
}

void Parser::checkAccessible(const Type *object, const Member &m,
                             std::size_t pos) const {
    if (accessibleIn(currentClass_, currentFunction_, object, m)) return;     // the parser asks from where it stands
    // **Asked about the class that declared it**, not the one it was reached
    // through: a base's members are copied down, so a private member of `B`
    // read through a `D` was asked about `D` and answered yes from inside `D`.
    const Type *owner = m.declaredIn != nullptr ? m.declaredIn : object;
    if (insideAccessOf(owner, m.access)) return;
    if (isFriendOf(owner)) return;
    // **A member of a non-public base** carries the path's access in `m.access`, which says
    // nothing about the classes on the way; the walk asks [class.access.base]/5 of each.
    const Member *own = nullptr;
    if (m.declaredIn != nullptr)
        for (const Member &o : m.declaredIn->unqualified()->members())
            if (o.name == m.name && o.declaredIn == nullptr) own = &o;
    if (own != nullptr && object != nullptr &&
        memberReachable(object->unqualified(), m.declaredIn->unqualified(), own->access))
        return;
    // [class.access.base]/5, [class.protected]: a friend of a class between the object's and
    // the declaring one names a protected member through that object - never through a base.
    if (m.access == Access::Protected && object != nullptr && owner != object)
        for (const Type *c = object->unqualified(); c != nullptr;) {
            if (c != owner->unqualified() && derivesFrom(c, owner->unqualified()) && isFriendOf(c))
                return;
            const Type *up = nullptr;
            for (const Type::BaseSpec &b : c->bases())
                if (b.type->unqualified() == owner->unqualified() ||
                    derivesFrom(b.type, owner->unqualified()))
                    up = b.type->unqualified();
            c = up;
        }
    // No fallback to the class it was reached *through*.
    if (own != nullptr && own->access < m.access && object != nullptr)
        src_.fail(pos, "'" + m.name + "' is a member of '" + owner->describe() + "' that '" +
                       object->unqualified()->describe() + "' reaches through a base not "
                       "accessible here - [class.access.base]/5");
    const char *how = m.access == Access::Private ? "private" : "protected";
    // Named by the class that declared it: saying it is private in the derived
    // class sends the reader to a class whose source does not mention it.
    src_.fail(pos, "'" + m.name + "' is " + how + " in '" + owner->describe() +
                   "' - it can be named only from inside the class, and this "
                   "is outside it");
}
