// The parser: the operator ladder. One function per precedence level, from the
// cast expression up to the comma in the order [expr] gives them, plus the
// compound assignments and the increments written in terms of them.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <climits>
#include <cstring>

// Whether a token can begin the operand of a cast: a name, a literal, a prefix
// operator or a bracket. `.`, `->`, a binary-only operator or a closer cannot.
static bool beginsOperand(const Token &t) {
    if (t.kind != TokenKind::Punct) return true;
    static const char *const starts[] = { "(", "+", "-", "!", "~", "*", "&", "++", "--", "::", "[" };
    for (const char *s : starts)
        if (t.is(s)) return true;
    return false;
}

// Whether the type-id just read ended `T()` - a function type, which the declarator
// answers as T. `int (*)()` ends with its own `)` before the `()` and is not one.
bool Parser::endsInEmptyCall() const {
    return at_ >= 3 && tokens_[at_ - 1].is(")") && tokens_[at_ - 2].is("(") &&
           !tokens_[at_ - 3].is(")");
}

// Answers with at_ where it was. A refusal that names a feature is an answer and is
// reported; any other failure only says this parenthesis does not hold a type-id.
bool Parser::parenHoldsTypeId(bool sized) {
    const std::size_t save = at_;
    // cx-m87ap: read again after, so what a body's read notes of a bound here is put back; a `sizeof`'s bound over a parameter is one.
    struct Noted { Parser *p; bool here, lost; unsigned use; std::size_t bounds;
                   ~Noted() { p->boundsHere_ = here, p->standInLost_ = lost, p->valueUse_ = use, p->blockBounds_.resize(bounds); } }
        noted = { this, boundsHere_, standInLost_, valueUse_, blockBounds_.size() };
    boundsHere_ = sized && patternBody_ && !currentFunction_.empty() && !readLayout_;
    at_++;
    bool typeId = false;
    if (atTypeName()) {
        try {
            Trial trial(this);
            StorageClass psc;
            const Type *pt = specifiers(&psc);
            const Declared d = declarator(pt, true);
            const Type *dt = d.type;
            // **`(T())` is a type-id only where a cast could follow** - [dcl.ambig.res]/2 as clang
            // reads it: `(S()).k` is a temporary, `(int()) + 1` an ill-formed cast, the tokens saying
            // `T()` was a function type; and a type-id names nothing, so `(T(x))` is a temporary.
            typeId = peek().is(")") && d.name.empty() &&
                     (!(dt->isFunction() || endsInEmptyCall()) || beginsOperand(peekAt(1)));
        } catch (const SubstitutionFailure &f) {
            if (f.unsupported) src_.fail(f.pos, f.why);
            typeId = false;
        }
    }
    at_ = save;
    return typeId;
}

ExprPtr Parser::castExpr() {
    // **`(T(2.5) == ...)` is not a cast to a function type**, and `(S::m) + 1` no cast at all.
    if (peek().is("(") && parenHoldsTypeId()) {
        const std::size_t openPos = peek().pos, typeMark = syntaxTree_.size();
        at_++;
        StorageClass sc;
        const Type *to = specifiers(&sc);
        to = declarator(to, true).type;
        if (to->isFunction() || endsInEmptyCall())
            src_.fail(openPos, "a cast to a function type is ill-formed - [expr.cast]/4 has "
                               "no conversion to one; cast to a pointer to function");
        expect(")");
        // The type-id's bounds are folded constants, `(int (*)[4])p`: no part of the expression or declaration around it.
        syntaxTree_.drop(typeMark, openPos, tokens_[at_ - 1].pos);
        ExprPtr v;
        { OverloadTarget hold(*this, to); v = decay(castExpr()); }
        const syntax::NodeId vs = syn(v);
        const std::string written = to->describe();
        if (to->isVoid()) return noteCast(ExprPtr(new Cast(to, std::move(v))), to, written, openPos, vs);
        refuseUnrelatedClassCast(*v, to, openPos, "a cast");
        // [expr.cast]/4: a cast that can be a static_cast is one, so a base pointer cast to its class steps back.
        auto pointerCast = [&](ExprPtr from, const Type *toPtr) -> ExprPtr {
            const Type *have = from->type();
            if (toPtr->isPointer() && have->isPointer() && toPtr->pointee()->unqualified()->isStructOrUnion() &&
                have->pointee()->unqualified()->isStructOrUnion() &&
                toPtr->pointee()->unqualified() != have->pointee()->unqualified()) {
                bool viaVirtual = false;
                const int off = downcastOffset(toPtr->pointee(), have->pointee(), &viaVirtual);
                if (off > 0) return downcastPointer(std::move(from), toPtr, off);
            }
            return convert(std::move(from), toPtr, true);
        };
        // **`(const V &)q` and `(int &)k` name an lvalue of the referent**, [expr.cast]/4 - built on
        // addresses, which carries a base's offset, so the result is an operand, not a reference-typed value.
        if (to->isReference() && !to->isRValueReference() && v->type() != nullptr &&
            !v->type()->isFunction() && !to->pointee()->isFunction() && isGlvalue(*v) &&
            to->pointee()->isStructOrUnion() == v->type()->unqualified()->isStructOrUnion()) {
            const Type *ref = to->pointee();
            const Type *from = v->type();
            ExprPtr at(new Unary('&', std::move(v)));
            at->setType(types_.pointerTo(from));
            at = pointerCast(std::move(at), types_.pointerTo(ref));
            ExprPtr r(new Unary('*', std::move(at)));
            r->setType(ref);
            return noteCast(std::move(r), to, written, openPos, vs);
        }
        ExprPtr r = pointerCast(std::move(v), to);   // a cast allows explicit
        if (!to->isReference()) r->setDeclCategory(Expr::Category::Prvalue);
        return noteCast(std::move(r), to, written, openPos, vs);
    }
    return unary();
}

// `&S::f` - the pair the ABI keeps, built into a slot of this frame: the
// function's address, and on Itanium a `this` adjustment which is zero for every
// case here. Shaped as classTemporary's is, a dereference of a comma.
ExprPtr Parser::boundMemberPointer(const Type *cls, const Signature &f,
                                   std::size_t pos, long long vtableCode,
                                   const std::string &code) {
    const Type *fn = types_.functionType(f.returns, f.params, f.variadic, f.refThis, f.constThis);
    const Type *mp = types_.memberFunctionPointerTo(cls, fn, target_);
    const int slot = allocateFrameSlot(mp);
    const Type *word = types_.pointerTo(types_.get(Kind::Void));

    ExprPtr asWord;
    if (vtableCode != 0) {
        // The slot's offset with the low bit set, which is what the call
        // tests for; no function is named at all.
        asWord.reset(new Num(vtableCode));
        asWord->setType(ptrdiffType());
        ExprPtr made(new Cast(word, std::move(asWord)));
        made->setType(word);
        asWord = std::move(made);
    } else {
        Var *fnVar = Var::global(f.name);
        fnVar->setSymbol(code.empty() ? f.symbol : code);
        ExprPtr target(fnVar);
        target->setType(fn);
        ExprPtr addr(new Unary('&', std::move(target)));
        addr->setType(types_.pointerTo(fn));
        asWord.reset(new Cast(word, std::move(addr)));
        asWord->setType(word);
    }

    ExprPtr obj(Var::local("$mfp", slot));
    obj->setType(mp);
    const Member *fnSlot = mp->findMember("$fn");
    ExprPtr dst(new MemberAccess(std::move(obj), "$fn", fnSlot->offset, 0, 0));
    dst->setType(word);
    ExprPtr store(new Assign(std::move(dst), std::move(asWord)));
    store->setType(word);

    ExprPtr chain = std::move(store);
    // The adjustment, and Microsoft's vbtable index: zero, for a member of
    // the class itself, which is every `&S::f` this reads.
    static const char *const zeroed[] = { "$adj", "$vbi" };
    for (std::size_t zi = 0; zi < 2; zi++) {
        const Member *adj = mp->findMember(zeroed[zi]);
        if (adj == nullptr) continue;
        ExprPtr self(Var::local("$mfp", slot));
        self->setType(mp);
        ExprPtr zeroAt(new MemberAccess(std::move(self), zeroed[zi], adj->offset,
                                        0, 0));
        zeroAt->setType(adj->type);
        ExprPtr zero(new Num(0LL));
        zero->setType(adj->type);
        ExprPtr put(new Assign(std::move(zeroAt), std::move(zero)));
        put->setType(adj->type);
        ExprPtr both(new Comma(std::move(chain), std::move(put)));
        both->setType(adj->type);
        chain = std::move(both);
    }

    ExprPtr whole(Var::local("$mfp", slot));
    whole->setType(mp);
    ExprPtr at(new Unary('&', std::move(whole)));
    at->setType(types_.pointerTo(mp));
    ExprPtr seq(new Comma(std::move(chain), std::move(at)));
    seq->setType(types_.pointerTo(mp));
    ExprPtr made(new Unary('*', std::move(seq)));
    made->setType(mp);
    (void)pos;
    // What the pair holds, for the `&` node's record (M3b.2): the code word's symbol, or Itanium's 1 + slot offset.
    return resolve(std::move(made), resolvedAs(Resolved::Value, mp, vtableCode != 0 ? std::string() : code.empty() ? f.symbol : code,
                                               -1, vtableCode));
}

// **The null pointer to a member function**: the same pair, every word zero - which both ABIs read
// as null - built as `&S::f` is, so that `nullptr` and the constant 0 reach a `void (S::*)()` by
// [conv.mem]/1 (1.27, 2026-10-21, review of 1.25, item 3: the declaration was refused).
ExprPtr Parser::nullMemberFunctionPointer(const Type *mp) {
    const int slot = allocateFrameSlot(mp);
    ExprPtr chain;
    static const char *const words[] = { "$fn", "$adj", "$vbi" };
    for (std::size_t wi = 0; wi < 3; wi++) {
        const Member *m = mp->findMember(words[wi]);
        if (m == nullptr) continue;
        ExprPtr self(Var::local("$mfp", slot));
        self->setType(mp);
        ExprPtr at(new MemberAccess(std::move(self), words[wi], m->offset, 0, 0));
        at->setType(m->type);
        ExprPtr zero(new Num(0LL));
        zero->setType(m->type);
        ExprPtr put(new Assign(std::move(at), std::move(zero)));
        put->setType(m->type);
        if (chain == nullptr) { chain = std::move(put); continue; }
        ExprPtr both(new Comma(std::move(chain), std::move(put)));
        both->setType(m->type);
        chain = std::move(both);
    }
    ExprPtr whole(Var::local("$mfp", slot));
    whole->setType(mp);
    ExprPtr at(new Unary('&', std::move(whole)));
    at->setType(types_.pointerTo(mp));
    ExprPtr seq(new Comma(std::move(chain), std::move(at)));
    seq->setType(types_.pointerTo(mp));
    ExprPtr made(new Unary('*', std::move(seq)));
    made->setType(mp);
    return made;
}

// [expr.mptr.oper]/6: a pointer to a `&` member is called on an lvalue alone, a `&&` one on an rvalue.
void Parser::refuseMemberPointerCategory(const Expr &mp, bool lvalue, std::size_t pos) const {
    const Type *t = mp.type()->unqualified();
    if (!t->isMemberFunctionPointer()) return;
    const RefQual ref = t->pointee()->refQualifier();
    if (ref == RefQual::None || (ref == RefQual::LValue) == lvalue) return;
    src_.fail(pos, "pointer-to-member function type '" + t->describe() + "' can only be called "
                   "on an " + (ref == RefQual::LValue ? "lvalue" : "rvalue"));
}

ExprPtr Parser::applyMemberPointer(ExprPtr addr, ExprPtr mp, std::size_t pos,
                                   bool constObject) {
    const Type *mpt = mp->type()->unqualified();
    // **[expr.mptr.oper]/3: the object is converted to the member pointer's
    // class first** - a `&B2::f` applied to a D whose B2 is not at 0 moves
    // `this` to that base before anything the pair or the offset says.
    if ((mpt->isMemberFunctionPointer() || mpt->isMemberPointer()) &&
        mpt->enclosing() != nullptr && addr->type()->isPointer()) {
        const Type *owner = mpt->enclosing()->unqualified();
        const Type *have = addr->type()->pointee();
        if (have->unqualified() != owner) {
            const Type *to = have->isConst() ? types_.withConst(owner) : owner;
            addr = convert(std::move(addr), types_.pointerTo(to));
        }
    }
    // A pointer to a member *function*: read the code pointer out of it, the object's address left for the call.
    if (mpt->isMemberFunctionPointer()) {
        // A const object calls only through a pointer to a const member, [expr.mptr.oper]/6.
        if (constObject && !mpt->pointee()->isConstThisFn())
            src_.fail(pos, "'this' argument to member function call has type 'const " +
                           mpt->enclosing()->describe() + "', but the pointer's function '" + mpt->describe() +
                           "' is not marked const");
        const Member *slot = mpt->findMember("$fn");
        const Type *fnPtr = types_.pointerTo(mpt->pointee());
        boundFn_ = mpt->pointee();
        boundAt_ = pos;
        if (target_.microsoftNames() && mpt->findMember("$adj") == nullptr) {
            // One code pointer, a vcall thunk standing in for a virtual one.
            ExprPtr held(new MemberAccess(std::move(mp), "$fn", slot->offset, 0, 0));
            held->setType(fnPtr);
            boundThis_ = std::move(addr);
            return held;
        }
        if (target_.microsoftNames()) {
            // cl's multiple and virtual forms carry a `this` adjustment after the
            // code pointer, and a cl caller may hand one that is not zero: the
            // pair is copied to a slot and the object moved by it, as Itanium's is.
            const Type *thisType = addr->type();
            const Type *chars = types_.pointerTo(types_.get(Kind::Char));
            const Member *adjSlot = mpt->findMember("$adj");
            const int pairSlot = allocateFrameSlot(mpt);
            const std::string pairName = ".mp" + std::to_string(refTemps_++);
            auto pair = [&]() { ExprPtr e(Var::local(pairName, pairSlot)); e->setType(mpt); return e; };
            ExprPtr keepPair(new Assign(pair(), std::move(mp)));
            keepPair->setType(mpt);
            ExprPtr adjRead(new MemberAccess(pair(), "$adj", adjSlot->offset, 0, 0));
            adjRead->setType(adjSlot->type);
            ExprPtr asChars(new Cast(chars, std::move(addr)));
            asChars->setType(chars);
            ExprPtr moved(new Binary(BinOp::Add, std::move(asChars), std::move(adjRead)));
            moved->setType(chars);
            ExprPtr self(new Cast(thisType, std::move(moved)));
            self->setType(thisType);
            ExprPtr code(new MemberAccess(pair(), "$fn", slot->offset, 0, 0));
            code->setType(fnPtr);
            ExprPtr callee(new Comma(std::move(keepPair), std::move(code)));
            callee->setType(fnPtr);
            boundThis_ = std::move(self);
            return callee;
        }
        // **Itanium decides at the call**: the pair copied to a slot, the
        // object moved by its adjustment, and a set low bit in the code word
        // means "vtable offset + 1", read through the vptr; clear, an address.
        const Type *thisType = addr->type();
        const Type *chars = types_.pointerTo(types_.get(Kind::Char));
        const Type *diff = ptrdiffType();
        const Member *adjSlot = mpt->findMember("$adj");
        const int pairSlot = allocateFrameSlot(mpt);
        const int thisSlot = allocateFrameSlot(chars);
        const std::string pairName = ".mp" + std::to_string(refTemps_++);
        const std::string thisName = ".mt" + std::to_string(refTemps_++);
        auto pair = [&]() { ExprPtr e(Var::local(pairName, pairSlot)); e->setType(mpt); return e; };
        auto pairField = [&](const Member *m) {
            ExprPtr e(new MemberAccess(pair(), m->name, m->offset, 0, 0));
            e->setType(m->type); return e;
        };
        auto movedThis = [&]() { ExprPtr e(Var::local(thisName, thisSlot)); e->setType(chars); return e; };

        ExprPtr keepPair(new Assign(pair(), std::move(mp)));
        keepPair->setType(mpt);
        ExprPtr asChars(new Cast(chars, std::move(addr)));
        asChars->setType(chars);
        ExprPtr moved(new Binary(BinOp::Add, std::move(asChars), pairField(adjSlot)));
        moved->setType(chars);
        ExprPtr keepThis(new Assign(movedThis(), std::move(moved)));
        keepThis->setType(chars);

        ExprPtr codeWord(new Cast(diff, pairField(slot)));
        codeWord->setType(diff);
        ExprPtr one(new Num(1LL));
        one->setType(diff);
        ExprPtr low(new Binary(BinOp::BitAnd, std::move(codeWord), std::move(one)));
        low->setType(diff);

        ExprPtr vptrAt(new Cast(types_.pointerTo(chars), movedThis()));
        vptrAt->setType(types_.pointerTo(chars));
        ExprPtr vptr(new Unary('*', std::move(vptrAt)));
        vptr->setType(chars);
        ExprPtr codeAgain(new Cast(diff, pairField(slot)));
        codeAgain->setType(diff);
        ExprPtr minusOne(new Num(-1LL));
        minusOne->setType(diff);
        ExprPtr offset(new Binary(BinOp::Add, std::move(codeAgain), std::move(minusOne)));
        offset->setType(diff);
        ExprPtr entryAt(new Binary(BinOp::Add, std::move(vptr), std::move(offset)));
        entryAt->setType(chars);
        ExprPtr entryPtr(new Cast(types_.pointerTo(fnPtr), std::move(entryAt)));
        entryPtr->setType(types_.pointerTo(fnPtr));
        ExprPtr fromTable(new Unary('*', std::move(entryPtr)));
        fromTable->setType(fnPtr);
        ExprPtr direct(new Cast(fnPtr, pairField(slot)));
        direct->setType(fnPtr);
        ExprPtr chosen(new Conditional(std::move(low), std::move(fromTable), std::move(direct)));
        chosen->setType(fnPtr);

        ExprPtr seq(new Comma(std::move(keepPair), std::move(keepThis)));
        seq->setType(chars);
        ExprPtr callee(new Comma(std::move(seq), std::move(chosen)));
        callee->setType(fnPtr);
        ExprPtr self(new Cast(thisType, movedThis()));
        self->setType(thisType);
        boundThis_ = std::move(self);
        return callee;
    }
    if (!mpt->isMemberPointer())
        src_.fail(pos, "the right of '.*' has to be a pointer to a member, and "
                       "this is '" + mp->type()->describe() + "'");
    const Type *member = mpt->pointee();
    const Type *bytes = types_.pointerTo(types_.get(Kind::Char));

    ExprPtr asBytes(new Cast(bytes, std::move(addr)));
    asBytes->setType(bytes);
    ExprPtr sum(new Binary(BinOp::Add, std::move(asBytes), std::move(mp)));
    sum->setType(bytes);
    const Type *to = types_.pointerTo(member);
    ExprPtr at(new Cast(to, std::move(sum)));
    at->setType(to);
    ExprPtr read(new Unary('*', std::move(at)));
    // **[expr.mptr.oper]/6: the result is const where the object is.** cxx1 handed back the
    // member's own type, so `(s.*p) = 3;` wrote through a `const S` with no diagnostic - the same
    // hole V-09 was on the ordinary member path, one operator over.
    read->setType(constObject && !member->isReference()
                      ? types_.withConst(member) : member);
    return read;
}

// `o.*p` and `q->*p` as syntax: a binary node over the two operands, the type the parser gave it kept for typing to
// fall back on - a data member's lvalue, or the code pointer a member function's call takes (M3b.2).
ExprPtr Parser::noteMemberPointer(ExprPtr e, const char *op, std::size_t pos, syntax::NodeId l, syntax::NodeId r) {
    if (!l.valid() || !r.valid()) return e;
    e = note(std::move(e), syntax::Kind::Binary, op, pos, {l, r});
    noteValue(e.get());
    return e;
}

// [expr.mptr.oper]: `.*` and `->*` bind tighter than a multiplication and
// looser than a cast, which is the level this sits at.
ExprPtr Parser::memberPointerExpr() {
    ExprPtr n = castExpr();
    for (;;) {
        std::size_t pos = peek().pos;
        if (consume(".*")) {
            const Type *of = n->type();
            if (dependentOperand(of)) {     // a read's: no type until substitution
                const syntax::NodeId l = syn(n);
                n = note(zeroOf(dependentResult()), syntax::Kind::Binary, ".*", pos, {l, syn(memberPointerExpr())});
                markReadName(syn(n), n->type(), false, false, false);
                continue;
            }
            if (!of->unqualified()->isStructOrUnion())
                src_.fail(pos, "the left of '.*' has to be an object of class "
                               "type, and this is '" + of->describe() + "'");
            const bool constObject = of->isConst();
            const bool lvalue = objectIsLvalue(*n);
            const syntax::NodeId l = syn(n);
            ExprPtr addr(new Unary('&', std::move(n)));
            addr->setType(types_.pointerTo(of->unqualified()));
            ExprPtr mp = memberPointerExpr();
            const syntax::NodeId rs = syn(mp);
            if (dependentOperand(mp->type())) {
                n = note(zeroOf(dependentResult()), syntax::Kind::Binary, ".*", pos, {l, rs});
                markReadName(syn(n), n->type(), false, false, false);
                continue;
            }
            refuseMemberPointerCategory(*mp, lvalue, pos);
            n = noteMemberPointer(applyMemberPointer(std::move(addr), std::move(mp), pos, constObject), ".*", pos, l, rs);
            continue;
        }
        if (consume("->*")) {
            const Type *of = n->type();
            if (dependentOperand(of)) {
                const syntax::NodeId l = syn(n);
                n = note(zeroOf(dependentResult()), syntax::Kind::Binary, "->*", pos, {l, syn(memberPointerExpr())});
                markReadName(syn(n), n->type(), false, false, false);
                continue;
            }
            if (!of->isPointer() ||
                !of->pointee()->unqualified()->isStructOrUnion())
                src_.fail(pos, "the left of '->*' has to be a pointer to a "
                               "class, and this is '" + of->describe() + "'");
            const bool constPointee = of->pointee()->isConst();
            const syntax::NodeId l = syn(n);
            ExprPtr mp = memberPointerExpr();
            const syntax::NodeId rs = syn(mp);
            if (dependentOperand(mp->type())) {
                n = note(zeroOf(dependentResult()), syntax::Kind::Binary, "->*", pos, {l, rs});
                markReadName(syn(n), n->type(), false, false, false);
                continue;
            }
            n = noteMemberPointer(applyMemberPointer(decay(std::move(n)), std::move(mp), pos, constPointee), "->*", pos, l, rs);
            continue;
        }
        return n;
    }
}

ExprPtr Parser::mul() {
    ExprPtr n = memberPointerExpr();
    for (;;) {
        std::size_t pos = peek().pos;
        BinOp op;
        if (consume("*"))      op = BinOp::Mul;
        else if (consume("/")) op = BinOp::Div;
        else if (consume("%")) op = BinOp::Mod;
        else return n;
        const syntax::NodeId l = syn(n);
        ExprPtr r = memberPointerExpr();
        const syntax::NodeId rs = syn(r);
        n = note(arithmetic(op, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(op), pos, {l, rs});
    }
}

ExprPtr Parser::add() {
    ExprPtr n = mul();
    for (;;) {
        std::size_t pos = peek().pos;
        BinOp op;
        if (consume("+"))      op = BinOp::Add;
        else if (consume("-")) op = BinOp::Sub;
        else return n;
        const syntax::NodeId l = syn(n);
        ExprPtr r = mul();
        const syntax::NodeId rs = syn(r);
        n = note(arithmetic(op, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(op), pos, {l, rs});
    }
}

ExprPtr Parser::shift() {
    ExprPtr n = add();
    for (;;) {
        BinOp op;
        if (inTemplateArgs_ && peek().is(">>")) return n;
        std::size_t pos = peek().pos;
        if (consume("<<"))      op = BinOp::Shl;
        else if (consume(">>")) op = BinOp::Shr;
        else return n;

        const syntax::NodeId l = syn(n);
        ExprPtr r = add();
        const syntax::NodeId rs = syn(r);
        n = note(shiftOf(op, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(op), pos, {l, rs});
    }
}

ExprPtr Parser::relational() {
    ExprPtr n = shift();
    for (;;) {
        // [temp.names]: a `>` inside a template argument list closes it. This
        // is the whole reason C++ makes `f<(a > b)>` need its parentheses,
        // and the parentheses are where the flag is cleared.
        if (inTemplateArgs_ && (peek().is(">") || peek().is(">>"))) return n;
        std::size_t pos = peek().pos;
        BinOp op;
        if (consume("<"))       op = BinOp::Lt;
        else if (consume("<=")) op = BinOp::Le;
        else if (consume(">"))  op = BinOp::Gt;
        else if (consume(">=")) op = BinOp::Ge;
        else return n;
        const syntax::NodeId l = syn(n);
        ExprPtr r = shift();
        const syntax::NodeId rs = syn(r);
        n = note(comparison(op, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(op), pos, {l, rs});
    }
}

ExprPtr Parser::equality() {
    ExprPtr n = relational();
    for (;;) {
        std::size_t pos = peek().pos;
        BinOp op;
        if (consume("=="))      op = BinOp::Eq;
        else if (consume("!=")) op = BinOp::Ne;
        else return n;
        const syntax::NodeId l = syn(n);
        ExprPtr r = relational();
        const syntax::NodeId rs = syn(r);
        n = note(comparison(op, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(op), pos, {l, rs});
    }
}

ExprPtr Parser::bitAnd() {
    ExprPtr n = equality();
    while (peek().is("&")) {
        std::size_t pos = peek().pos; at_++;
        const syntax::NodeId l = syn(n);
        ExprPtr r = equality();
        const syntax::NodeId rs = syn(r);
        n = note(arithmetic(BinOp::BitAnd, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(BinOp::BitAnd), pos, {l, rs});
    }
    return n;
}

ExprPtr Parser::bitXor() {
    ExprPtr n = bitAnd();
    while (peek().is("^")) {
        std::size_t pos = peek().pos; at_++;
        const syntax::NodeId l = syn(n);
        ExprPtr r = bitAnd();
        const syntax::NodeId rs = syn(r);
        n = note(arithmetic(BinOp::BitXor, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(BinOp::BitXor), pos, {l, rs});
    }
    return n;
}

ExprPtr Parser::bitOr() {
    ExprPtr n = bitXor();
    while (peek().is("|")) {
        std::size_t pos = peek().pos; at_++;
        const syntax::NodeId l = syn(n);
        ExprPtr r = bitXor();
        const syntax::NodeId rs = syn(r);
        n = note(arithmetic(BinOp::BitOr, std::move(n), std::move(r), pos), syntax::Kind::Binary, binOpSpelling(BinOp::BitOr), pos, {l, rs});
    }
    return n;
}

ExprPtr Parser::logicalAnd() {
    ExprPtr n = bitOr();
    while (peek().is("&&")) {
        std::size_t pos = peek().pos;
        at_++;
        const std::size_t before = pendingTemps_.size();
        const syntax::NodeId l = syn(n);
        ExprPtr r = decay(bitOr());
        const syntax::NodeId rs = syn(r);
        n = decay(std::move(n));
        n = contextualScalar(std::move(n), pos, "'&&'");
        r = contextualScalar(std::move(r), pos, "'&&'");
        r = markSkippableTemporaries(std::move(r), before,
                                     pendingTemps_.size());
        ExprPtr node(new Binary(BinOp::LAnd, std::move(n), std::move(r)));
        node = note(std::move(node), syntax::Kind::Binary, "&&", pos, {l, rs});
        node->setType(rules().truthType());   // [expr.log.and]/1; int in C90
        n = std::move(node);
    }
    return n;
}

ExprPtr Parser::logicalOr() {
    ExprPtr n = logicalAnd();
    while (peek().is("||")) {
        std::size_t pos = peek().pos;
        at_++;
        const std::size_t before = pendingTemps_.size();
        const syntax::NodeId l = syn(n);
        ExprPtr r = decay(logicalAnd());
        const syntax::NodeId rs = syn(r);
        n = decay(std::move(n));
        n = contextualScalar(std::move(n), pos, "'||'");
        r = contextualScalar(std::move(r), pos, "'||'");
        r = markSkippableTemporaries(std::move(r), before,
                                     pendingTemps_.size());
        ExprPtr node(new Binary(BinOp::LOr, std::move(n), std::move(r)));
        node = note(std::move(node), syntax::Kind::Binary, "||", pos, {l, rs});
        node->setType(rules().truthType());   // [expr.log.or]/1; int in C90
        n = std::move(node);
    }
    return n;
}

ExprPtr Parser::clonePure(const Expr &e) {
    if (const Num *n = dynamic_cast<const Num *>(&e)) {

        ExprPtr c(n->type() && n->type()->isFloating() ? new Num(n->dvalue())
                                                      : new Num(n->value()));
        c->setType(n->type());
        return c;
    }
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        Var *raw = v->isLocal() ? Var::local(v->name(), v->offset())
                                : Var::global(v->name());
        // **The copy carries the linker's name too.** A global's `name()` is what
        // the programmer wrote and `symbol()` what the object file says; the clone
        // kept only the first, so `++n` linked against a symbol nothing defines.
        raw->setSymbol(v->symbol());
        raw->setReadOnly(v->readOnly());
        raw->setNoAddress(v->noAddress());
        // And how it is reached: a thread_local's clone read the template, not the thread's copy.
        raw->setThreadLocal(v->isThreadLocal());
        raw->setViaWrapper(v->viaWrapper());
        ExprPtr c(raw);
        c->setType(v->type());
        return c;
    }
    if (const StrLit *s = dynamic_cast<const StrLit *>(&e)) {
        ExprPtr c(new StrLit(s->label(), s->text()));
        c->setType(s->type());
        return c;
    }
    if (const Cast *k = dynamic_cast<const Cast *>(&e)) {

        ExprPtr inner = clonePure(k->value());
        if (!inner) return nullptr;
        return ExprPtr(new Cast(k->type(), std::move(inner)));
    }
    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        ExprPtr inner = clonePure(u->operand());
        if (!inner) return nullptr;
        ExprPtr c(new Unary(u->op(), std::move(inner)));
        c->setType(u->type());
        return c;
    }
    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        ExprPtr l = clonePure(b->lhs());
        if (!l) return nullptr;
        ExprPtr r = clonePure(b->rhs());
        if (!r) return nullptr;
        ExprPtr c(new Binary(b->op(), std::move(l), std::move(r)));
        c->setType(b->type());
        return c;
    }
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        ExprPtr obj = clonePure(m->object());
        if (!obj) return nullptr;
        ExprPtr c(new MemberAccess(std::move(obj), m->name(), m->offset(),
                                   m->width(), m->bitOffset()));
        c->setType(m->type());
        return c;
    }
    return nullptr;
}

ExprPtr Parser::cloneLvalue(const Expr &e, std::size_t pos) {
    if (ExprPtr copy = clonePure(e)) return copy;
    src_.fail(pos, "the left of a compound assignment is read and then written, "
                   "so it is evaluated twice, and this one has an effect that "
                   "cannot happen twice - give the subscript or the call a name "
                   "first, or write it out as 'x = x op e'");
}

ExprPtr Parser::shiftOf(BinOp op, ExprPtr lhs, ExprPtr rhs, std::size_t pos) {
    if (ExprPtr call = overloadedBinary(op, lhs, rhs, pos)) return call;
    refuseScopedOperand(lhs->type(), rhs->type(), binOpSpelling(op), pos);
    const Type *lt = promote(lhs->type());
    const Type *rt = promote(rhs->type());
    ExprPtr n(new Binary(op, convert(std::move(lhs), lt),
                             convert(std::move(rhs), rt)));
    n->setType(lt);
    return n;
}

void Parser::requireAssignable(const Expr &e, std::size_t pos, const char *what) {
    if (dependentOperand(e.type())) return;
    if (!isLvalue(e))
        src_.fail(pos, std::string(what) + " is not something that can be assigned to");
    if (e.type()->isArray())
        src_.fail(pos, "an array cannot be assigned to");
    if (const Var *v = dynamic_cast<const Var *>(&e))
        if (v->readOnly())
            src_.fail(pos, "'" + v->name() + "' is const and cannot be assigned to");
    // Reaching a const through a pointer or a member is the case the
    // read-only flag on the object cannot see: nothing here is a named
    // object, and the only record that it may not be written is its type.
    if (e.type()->isConst())
        src_.fail(pos, std::string(what) + " is '" + e.type()->describe() +
                       "', and a const cannot be assigned to");
}

ExprPtr Parser::compound(BinOp op, ExprPtr target, ExprPtr value, std::size_t pos, bool *bytes) {
    if (dependentOperand(target->type()) || dependentOperand(value->type())) return zeroOf(dependentResult());
    requireAssignable(*target, pos, "the left of a compound assignment");
    const Type *to = target->type();

    // **`a += b` is not `a = a + b` when a is a class.** The rewrite below is
    // for a built-in operand; [over.match.oper] gives a class `operator+=`
    // alone, member or non-member, ranked as one set the way `a + b`'s are.
    const bool leftClass = to->unqualified()->isStructOrUnion();
    const bool rightClass = value->type()->unqualified()->isStructOrUnion();
    if (leftClass || rightClass) {
        const std::string name = std::string("operator") + binOpSpelling(op) + "=";
        switch (overload_.resolveOperator(name, *target, value.get(), pos)) {
        case OperatorChoice::Member: {
            std::vector<ExprPtr> args;
            args.push_back(std::move(value));
            const Type *objectType = target->type();
            return memberCallWith(std::move(target), objectType, name, pos,
                                  std::move(args));
        }
        case OperatorChoice::NonMember: {
            std::vector<ExprPtr> args;
            args.push_back(std::move(target));
            args.push_back(std::move(value));
            const Signature &sig = overload_.resolveOverload(name, args, pos);
            return completeCall(name, sig.symbol, nullptr, sig.returns,
                                sig.params, sig.variadic, pos, std::move(args),
                                !sig.owner.empty());
        }
        case OperatorChoice::None:
            break;
        }
        // A class on the left has nowhere else to go: the built-in `@=` wants
        // an arithmetic lvalue, and a class is never one.
        if (leftClass)
            src_.fail(pos, "'" + to->unqualified()->describe() + "' declares no "
                           "'" + name + "' that takes this, and no non-member "
                           "one takes it either - a compound assignment on a "
                           "class is that operator alone: it is not rewritten "
                           "into '" + binOpSpelling(op) + "' and an assignment "
                           "the way it is for a built-in type");
        // **A class on the right reaches the built-in `@=` through its
        // conversion function**, [over.match.oper]/9 with [over.built]. Converted
        // here, so the rewrite below never goes looking for an `operator+`.
        const Type *rt = value->type();
        const Signature *conv = soleNumericConversion(rt);
        if (conv == nullptr)
            src_.fail(pos, "'" + to->describe() + "' cannot take '" +
                           rt->describe() + "' with '" + binOpSpelling(op) +
                           "=' - no '" + name + "' is declared for the pair, and "
                           "the built-in one would need the class to convert to "
                           "a number, which it does not");
        std::vector<ExprPtr> none;
        const syntax::NodeId operand = value->syntax();
        value = memberCallWith(std::move(value), rt, conv->name, pos,
                               std::move(none));
        noteConversionCall(operand, *value);
    }

    if (ExprPtr readBack = clonePure(*target)) {
        ExprPtr combined = (op == BinOp::Shl || op == BinOp::Shr)
            ? shiftOf(op, std::move(readBack), std::move(value), pos)
            : arithmetic(op, std::move(readBack), std::move(value), pos);
        ExprPtr node(new Assign(std::move(target), convert(std::move(combined), to)));
        node->setType(to);
        if (bytes != nullptr) *bytes = true;
        return node;
    }

    std::string unaddressedName;
    if (noAddressOf(*target, unaddressedName) == NoAddress::BitField)
        src_.fail(pos, "'" + unaddressedName + "' is a bit-field, so it has no "
                       "address to take - and the object it is reached "
                       "through has an effect that cannot happen twice; "
                       "give that object a name first");

    const Type *ptr = types_.pointerTo(to);
    int slot = allocateFrameSlot(ptr);

    const std::string hidden = "$compound";

    ExprPtr addr(new Unary('&', std::move(target)));
    addr->setType(ptr);
    ExprPtr slotVar(Var::local(hidden, slot));
    slotVar->setType(ptr);
    ExprPtr save(new Assign(std::move(slotVar), std::move(addr)));
    save->setType(ptr);

    ExprPtr through[2];
    for (int k = 0; k < 2; k++) {
        ExprPtr v(Var::local(hidden, slot));
        v->setType(ptr);
        ExprPtr d(new Unary('*', std::move(v)));
        d->setType(to);
        through[k] = std::move(d);
    }

    ExprPtr combined = (op == BinOp::Shl || op == BinOp::Shr)
        ? shiftOf(op, std::move(through[0]), std::move(value), pos)
        : arithmetic(op, std::move(through[0]), std::move(value), pos);
    ExprPtr store(new Assign(std::move(through[1]), convert(std::move(combined), to)));
    store->setType(to);

    ExprPtr node(new Comma(std::move(save), std::move(store)));
    node->setType(to);
    return node;
}

ExprPtr Parser::incDec(ExprPtr target, bool increment, bool prefix, std::size_t pos) {
    if (dependentOperand(target->type())) return zeroOf(dependentResult());
    // **The dummy `int` is how the standard tells the two apart**, and it is a
    // real parameter: [over.inc] gives the postfix form an extra int and passes 0
    // in it, so postfix is the ordinary two-operand resolution and prefix the one.
    if (target->type()->unqualified()->isStructOrUnion()) {
        const char *spelling = increment ? "++" : "--";
        const std::string name = std::string("operator") + spelling;
        const Type *self = target->type();

        ExprPtr dummy;
        if (!prefix) {
            dummy.reset(new Num(0LL));
            dummy->setType(types_.intType());
        }
        switch (overload_.resolveOperator(name, *target, dummy.get(), pos)) {
        case OperatorChoice::Member: {
            std::vector<ExprPtr> args;
            if (!prefix) args.push_back(std::move(dummy));
            return memberCallWith(std::move(target), self, name, pos,
                                  std::move(args));
        }
        case OperatorChoice::NonMember: {
            std::vector<ExprPtr> args;
            args.push_back(std::move(target));
            if (!prefix) args.push_back(std::move(dummy));
            const Signature &sig = overload_.resolveOverload(name, args, pos);
            applyDefaults(sig, args, pos);
            return completeCall(name, sig.symbol, nullptr, sig.returns,
                                sig.params, sig.variadic, pos, std::move(args),
                                !sig.owner.empty());
        }
        case OperatorChoice::None:
            src_.fail(pos, std::string("'") + spelling + "' needs a '" + name +
                           "' for '" + self->describe() + "', and there is none");
        }
    }

    // [expr.pre.incr]/2 and [expr.post.incr]/2: a bool may be incremented (deprecated) and never
    // decremented - `--b` was accepted (1.28, 2026-10-22, review of 1.25, neg75).
    if (!increment && target->type() != nullptr && target->type()->unqualified()->isBool())
        src_.fail(pos, std::string("'") + (prefix ? "--b" : "b--") + "' on a bool is ill-formed - "
                       "[expr.pre.incr]/2: a bool has no value below false to step to; assign "
                       "'false' instead");

    if (prefix) {
        ExprPtr one(new Num(1LL));
        one->setType(types_.intType());
        return compound(increment ? BinOp::Add : BinOp::Sub, std::move(target),
                        std::move(one), pos);
    }

    const char *what = increment ? "the operand of postfix '++'"
                                 : "the operand of postfix '--'";
    requireAssignable(*target, pos, what);
    const Type *t = target->type();
    refuseScopedOperand(t, nullptr, increment ? "++" : "--", pos);
    // std::nullptr_t is a scalar and is still not something to step: it has
    // one value, so there is no next one.
    if (!t->isScalar() || t->isNullPtr())
        src_.fail(pos, std::string(what) + " needs a number or a pointer, not '" +
                       t->describe() + "'");
    std::string unaddressedName;
    if (noAddressOf(*target, unaddressedName) == NoAddress::BitField)
        src_.fail(pos, "postfix '++' and '--' on a bit-field are not supported "
                       "yet - the prefix form works, and so does 'f.a = f.a + 1'");
    if (t->isPointer() && !t->pointee()->isComplete())
        src_.fail(pos, std::string(what) + " is '" + t->describe() +
                       "', and there is no size to step by");

    long long step = t->isPointer() ? t->pointee()->size(target_) : 1;
    ExprPtr n(new Postfix(std::move(target), increment, step));
    n->setType(t);
    return n;
}

// **[expr]/13: the composite pointer type of two pointers**, or null where there is
// none - a void pointer beside an object pointer, a base beside a derived class,
// and otherwise the similar type with each level's const the union of both.
const Type *Parser::compositePointer(const Type *a, const Type *b) {
    a = a->unqualified();
    b = b->unqualified();
    if (!a->isPointer() || !b->isPointer()) return nullptr;
    const Type *pa = a->pointee(), *pb = b->pointee();
    const bool anyConst = pa->isConst() || pb->isConst();
    const Type *ua = pa->unqualified(), *ub = pb->unqualified();
    if (ua->isVoid() != ub->isVoid()) {
        const Type *other = ua->isVoid() ? ub : ua;
        if (other->isFunction()) return nullptr;
        const Type *v = ua->isVoid() ? ua : ub;
        return types_.pointerTo(anyConst ? types_.withConst(v) : v);
    }
    if (ua != ub && ua->isStructOrUnion() && ub->isStructOrUnion()) {
        const Type *base = publicBaseOffset(ua, ub) >= 0 ? ub
                         : publicBaseOffset(ub, ua) >= 0 ? ua : nullptr;
        if (base == nullptr) return nullptr;
        return types_.pointerTo(anyConst ? types_.withConst(base) : base);
    }
    // Similar types: walk the levels below the top in lockstep, recording const.
    std::vector<bool> ca, cb;
    const Type *x = a, *y = b;
    while (x->isPointer() && y->isPointer()) {
        x = x->pointee();
        y = y->pointee();
        ca.push_back(x->isConst());
        cb.push_back(y->isConst());
        x = x->unqualified();
        y = y->unqualified();
    }
    if (x != y) return nullptr;
    // Const added at a level is added at every level above it, the top excepted.
    std::vector<bool> c(ca.size());
    for (std::size_t i = 0; i < c.size(); i++) {
        c[i] = ca[i] || cb[i];
        if (c[i] != ca[i] || c[i] != cb[i])
            for (std::size_t k = 0; k < i; k++) c[k] = true;
    }
    const Type *t = x;
    for (std::size_t i = c.size(); i-- > 0;) {
        if (c[i]) t = types_.withConst(t);
        t = types_.pointerTo(t);
    }
    return t;
}

// **The syntax of `c ? a : b`** (M2 step 2): conditionalNode reports its three operands in condParts_, saved round
// the call as unaryOperand_ is, and a condition with no `?` is no conditional and records nothing.
ExprPtr Parser::conditional() {
    const CondParts outer = condParts_;
    condParts_ = CondParts();
    ExprPtr r = conditionalNode();
    const CondParts mine = condParts_;
    condParts_ = outer;
    if (!mine.seen) return r;
    r = note(std::move(r), syntax::Kind::Conditional, "?:", mine.pos, {mine.parts[0], mine.parts[1], mine.parts[2]});
    noteValue(r.get());
    return r;
}

ExprPtr Parser::conditionalNode() {
    ExprPtr cond = logicalOr();
    if (!peek().is("?")) return cond;

    std::size_t pos = peek().pos;
    at_++;
    condParts_.seen = true;
    condParts_.pos = pos;
    condParts_.parts[0] = syn(cond);
    cond = decay(std::move(cond));
    cond = contextualScalar(std::move(cond), pos, "the condition of '?:'");

    // **What each arm builds, only that arm may destroy.** The entries each
    // one adds are noted so the class path below can guard them.
    const std::size_t tempsBeforeA = pendingTemps_.size();
    const int throwsBeforeA = throwsSeen_;
    ExprPtr a = decay(expr());
    condParts_.parts[1] = syn(a);
    const std::size_t tempsAfterA = pendingTemps_.size();
    const int throwsAfterA = throwsSeen_;
    expect(":");
    // [expr.cond]/1: the third operand is an assignment-expression - `c ? x : y = 1` assigns to y, and
    // `c ? x : throw e` throws (1.27; it was read one level down, as C reads it).
    ExprPtr b = decay(assign());
    condParts_.parts[2] = syn(b);
    const std::size_t tempsAfterB = pendingTemps_.size();

    const Type *ta = a->type();
    const Type *tb = b->type();
    // A read's `?:` with a dependent arm has no type until substitution: held, as a dependent operator is.
    if (dependentOperand(ta) || dependentOperand(tb)) return zeroOf(dependentResult());
    const Type *result = nullptr;

    // **[expr.cond]/2: a throw-expression arm takes the other arm's type** - `b ? 7 : throw 1` is an int (1.27,
    // 2026-10-21, review of 1.25, item 3: "expected an expression"). A class-typed other arm would need its
    // temporary built by the arm, which this does not do yet.
    {
        const bool aThrows = ta->isVoid() && throwsAfterA > throwsBeforeA;
        const bool bThrows = tb->isVoid() && throwsSeen_ > throwsAfterA;
        if (aThrows != bThrows) {
            const Type *other = (aThrows ? tb : ta)->unqualified();
            if (!other->isVoid()) {
                if (other->isStructOrUnion())
                    src_.fail(pos, "'?:' with a 'throw' arm and an arm of class type '" + other->describe() +
                                   "' is not supported yet - throw in a statement of its own, or give the "
                                   "class arm to a variable first");
                ExprPtr zero(new Num(0LL));
                zero->setType(other->isFloating() ? types_.doubleType() : types_.intType());
                if (other->isFloating()) zero.reset(new Num(0.0L)), zero->setType(types_.doubleType());
                zero = convert(std::move(zero), other);
                ExprPtr &thrower = aThrows ? a : b;
                ExprPtr never(new Comma(std::move(thrower), std::move(zero)));
                never->setType(other);
                thrower = std::move(never);
                ta = a->type();
                tb = b->type();
            }
        }
    }

    // [expr.cond]/6 with [conv.mem]/1: a null pointer constant beside a pointer to a member, `k ? &S::h : 0`, is its null.
    for (int side = 0; side < 2; side++) {
        const Type *mp = (side == 0 ? ta : tb)->unqualified();
        ExprPtr &null = side == 0 ? b : a;
        if (!mp->pointsToMember() || !isNullConstant(*null)) continue;
        null = convert(std::move(null), mp);
        null->setDeclCategory(Expr::Category::Prvalue);
        ta = a->type();
        tb = b->type();
        break;
    }

    // **[expr.cond]/3 with one class arm and one that is not**: the class converts through its conversion function
    // to the other arm's type, which is the answer - `t ? f : 1.0` for an F with `operator double()` (1.27,
    // 2026-10-21, review of 1.25, item 3: only the class-to-class question had been asked).
    if (ta->unqualified()->isStructOrUnion() != tb->unqualified()->isStructOrUnion()) {
        const bool classIsA = ta->unqualified()->isStructOrUnion();
        const Type *cls = classIsA ? ta : tb;
        const Type *other = (classIsA ? tb : ta)->unqualified();
        if (!other->isVoid() && conversionFunction(cls, other) != nullptr) {
            if (classIsA) a = convert(std::move(a), other); else b = convert(std::move(b), other);
            ta = a->type();
            tb = b->type();
        }
    }

    // **[expr.cond]/3: two lvalues differing only in const** - `c ? x : cx` - the plain one converts to a
    // reference to the const one, so the `?:` is an lvalue of the const type, `decltype` of it `const int &`;
    // a class's too, so it picks f(const T &) and the copy assignment, never f(T &&) or the move (w46fix).
    if (ta != tb && ta->unqualified() == tb->unqualified() &&
        ta->isConst() != tb->isConst() && isLvalue(*a) && isLvalue(*b)) {
        const Type *constOne = ta->isConst() ? ta : tb;
        if (ta->isConst()) b->setType(constOne); else a->setType(constOne);
        ta = tb = constOne;
    }

    // **[expr.cond]/4: both arms glvalues of one type, and the `?:` is one
    // too.**
    if (ta == tb && isLvalue(*a) && isLvalue(*b)) {
        const Type *ptr = types_.pointerTo(ta);
        ExprPtr at(new Unary('&', std::move(a)));
        at->setType(ptr);
        ExprPtr bt(new Unary('&', std::move(b)));
        bt->setType(ptr);
        at = markSkippableTemporaries(std::move(at), tempsBeforeA, tempsAfterA);
        bt = markSkippableTemporaries(std::move(bt), tempsAfterA, tempsAfterB);
        ExprPtr which(new Conditional(std::move(cond), std::move(at),
                                      std::move(bt)));
        which->setType(ptr);
        ExprPtr n(new Unary('*', std::move(which)));
        n->setType(ta);
        return n;
    }

    if (ta->isArithmetic() && tb->isArithmetic()) {
        // [expr.cond]/6: two arms of one type give that type, not its promotion - `c ? ch : 'c'` is a char;
        // C90's 6.3.15 promotes them, an enumeration aside.
        const bool oneType = ta->unqualified() == tb->unqualified() &&
                             (ta->unqualified()->isEnumeration() || dialect() != Dialect::C90);
        result = oneType ? ta->unqualified() : usualArithmetic(ta, tb);
        a = convert(std::move(a), result);
        b = convert(std::move(b), result);
    } else if (ta->unqualified()->isStructOrUnion() ||
               tb->unqualified()->isStructOrUnion()) {
        // **[expr.cond]/3: each arm is tried as the target for the other**, and
        // exactly one must convert - asked before anything is built, because
        // both directions have to be known before either is taken.
        const Type *pa = ta->unqualified();
        const Type *pb = tb->unqualified();
        const Type *want = nullptr;
        bool constAnswer = false;
        if (pa == pb) {
            // One class, two qualifications, an arm a prvalue: [expr.cond]/3.3 converts the plain arm to the const
            // one, and a class prvalue keeps its const - `c ? cv : make()` binds `const V &`, never `V &&`.
            want = pa;
            constAnswer = !pa->isMemberFunctionPointer() && (ta->isConst() || tb->isConst()) && !(isLvalue(*a) && isLvalue(*b));
        } else {
            const bool aToB = pb->isStructOrUnion() &&
                              convertingConstructor(pb, *a) != nullptr;
            const bool bToA = pa->isStructOrUnion() &&
                              convertingConstructor(pa, *b) != nullptr;
            if (aToB && !bToA) want = pb;
            else if (bToA && !aToB) want = pa;
            else
                src_.fail(pos, std::string("the arms of '?:' are '") +
                               ta->describe() + "' and '" + tb->describe() +
                               (aToB ? "', and each converts to the other, so "
                                       "neither is the answer"
                                     : "', and neither converts to the other"));
        }

        // **The answer needs storage of its own**, which is the whole of why
        // this was refused: a `Conditional` yields a value the backends move
        // as a scalar and a class has nowhere to be moved to.
        const int slot = allocateFrameSlot(want);
        int guard = 0;
        if (destructorOf(want) != nullptr) {
            guard = guardFlag();
            pendingTemps_.push_back(Temporary{ slot, want, guard });
        }
        ExprPtr armA = buildInto(want, slot, std::move(a), guard, pos, condParts_.parts[1]);
        armA = markArmTemporaries(std::move(armA), tempsBeforeA, tempsAfterA);
        ExprPtr armB = buildInto(want, slot, std::move(b), guard, pos, condParts_.parts[2]);
        armB = markArmTemporaries(std::move(armB), tempsAfterA, tempsAfterB);
        ExprPtr chosen(new Conditional(std::move(cond), std::move(armA),
                                       std::move(armB)));
        chosen->setType(types_.intType());

        ExprPtr again(Var::local("$cond", slot));
        again->setType(want);
        ExprPtr at(new Unary('&', std::move(again)));
        at->setType(types_.pointerTo(want));
        ExprPtr both(new Comma(std::move(chosen), std::move(at)));
        both->setType(types_.pointerTo(want));
        ExprPtr made(new Unary('*', std::move(both)));
        made->setType(constAnswer ? types_.withConst(want) : want);
        // About to expire, like any other temporary: without the mark, passing
        // one by value would reach for the copy constructor.
        made->setXvalue();
        made->setDeclCategory(Expr::Category::Prvalue);
        return made;
    } else if (ta == tb) {
        result = ta;
    } else if (ta->unqualified() == tb->unqualified()) {
        // [expr.cond]/6: a prvalue of a non-class type carries no cv - `const char
        // *const` beside `const char *` is `const char *`.
        result = ta->unqualified();
    } else if (ta->isPointer() && isNullConstant(*b)) {
        result = ta;
        b = convert(std::move(b), result);
    } else if (tb->isPointer() && isNullConstant(*a)) {
        result = tb;
        a = convert(std::move(a), result);
    } else if (const Type *both = compositePointer(ta, tb)) {
        // [expr.cond]/6: two pointers meet at their composite pointer type.
        result = both;
        a = convert(std::move(a), result);
        b = convert(std::move(b), result);
    } else {
        src_.fail(pos, "the arms of '?:' have incompatible types '" +
                       ta->describe() + "' and '" + tb->describe() + "'");
    }

    // **An arm's temporaries are that arm's on this path too** - `c ? f(T(1)) : g(T(2))` made one T, and
    // the other arm's was destroyed unbuilt (found self-hosting: `c ? name(a + b) : name2(a + b)`).
    if (result->isVoid()) {
        a = markArmTemporaries(std::move(a), tempsBeforeA, tempsAfterA);
        b = markArmTemporaries(std::move(b), tempsAfterA, tempsAfterB);
    } else {
        a = markSkippableTemporaries(std::move(a), tempsBeforeA, tempsAfterA);
        b = markSkippableTemporaries(std::move(b), tempsAfterA, tempsAfterB);
    }
    ExprPtr n(new Conditional(std::move(cond), std::move(a), std::move(b)));
    n->setType(result);
    return n;
}

ExprPtr Parser::assign() {
    // [expr.ass]/1: a throw-expression is an assignment-expression (1.27).
    if (peek().is("throw")) {
        KeywordForm f;
        f.start = at_;
        f.mark = syntaxTree_.size();
        f.e = throwExpression();
        return noteKeywordForm(syntax::Kind::Throw, std::move(f));
    }
    ExprPtr n = conditional();

    static const struct { const char *tok; BinOp op; } kCompound[] = {
        { "+=", BinOp::Add }, { "-=", BinOp::Sub }, { "*=", BinOp::Mul },
        { "/=", BinOp::Div }, { "%=", BinOp::Mod }, { "&=", BinOp::BitAnd },
        { "|=", BinOp::BitOr }, { "^=", BinOp::BitXor },
        { "<<=", BinOp::Shl }, { ">>=", BinOp::Shr },
    };
    for (const auto &c : kCompound) {
        if (peek().is(c.tok)) {
            std::size_t pos = peek().pos; at_++;
            const syntax::NodeId l = syn(n);
            ExprPtr value = decay(assign());
            const syntax::NodeId vs = syn(value);
            bool bytes = false;
            ExprPtr r = compound(c.op, std::move(n), std::move(value), pos, &bytes);
            if (bytes) r->setDeclCategory(Expr::Category::Lvalue);
            return note(std::move(r), syntax::Kind::Assign, c.tok, pos, {l, vs});
        }
    }

    if (!peek().is("=")) return n;
    std::size_t pos = peek().pos;
    at_++;

    requireAssignable(*n, pos, "the left of '='");
    const syntax::NodeId l = syn(n);

    const Type *to = n->type();
    ExprPtr value;
    // [expr.ass]/9: `x = {...}` - a scalar takes the one value, narrowing checked; a class its
    // `operator=` taking an initializer_list, or else a `T{...}` made by copy-list rules (M1 L18).
    if (peek().is("{")) {
        const std::size_t mark = syntaxTree_.size(), lo = peek().pos;
        Init in = parseInitialiser();
        const syntax::NodeId list = noteParts(syntax::Kind::Other, "{}", lo, mark, lo);     // the right, `{}` over its values
        const Type *plain = to->unqualified();
        if (plain->isStructOrUnion()) {
            if (const std::vector<std::size_t> *set = lookup_.overloadsOf(assignmentKey(plain->tag())))
                for (std::size_t i : *set) {
                    const Signature &f = lookup_.functions_[i];
                    if (f.params.size() != 1 || !isInitializerListType(f.params[0]->unqualified())) continue;
                    std::vector<ExprPtr> args;
                    args.push_back(initializerListExpr(f.params[0]->unqualified(), in, pos));
                    return note(memberCallWith(std::move(n), to, "operator=", pos, std::move(args)),
                                syntax::Kind::Assign, "=", pos, {l, list});
                }
        }
        return note(assignValue(std::move(n), listTemporaryFrom(plain, in, true, pos), pos),
                    syntax::Kind::Assign, "=", pos, {l, list});
    }
    { OverloadTarget hold(*this, to); value = decay(assign()); }
    const syntax::NodeId vs = syn(value);
    return note(assignValue(std::move(n), std::move(value), pos), syntax::Kind::Assign, "=", pos, {l, vs});
}

// [class.copy]/18: the copy or move assignment `a = v` calls on a class with one of its own, by v's category; null for its bytes.
const Parser::Signature *Parser::copyAssignFor(const Type *cls, bool wantMove) const {
    const Signature *op = classes_.copyAssignOf(cls);
    const std::vector<std::size_t> *set = op != nullptr ? lookup_.overloadsOf(assignmentKey(cls->tag())) : nullptr;
    for (std::size_t i = 0; set != nullptr && i < set->size(); i++) {
        const Signature &cand = lookup_.functions_[(*set)[i]];
        if (!cand.params.empty() && cand.params[0]->isReference() && cand.params[0]->isRValueReference() == wantMove) return &cand;
    }
    return op;
}

// The function type `a = v`'s call of `op` records (assignCalls_): `cls *` returned, and taken before op's parameter.
const Type *Parser::assignCallType(const Type *cls, const Signature &op) {
    std::vector<const Type *> ps(1, types_.pointerTo(cls));
    ps.push_back(op.params[0]);
    return types_.functionType(ps[0], ps, false);
}

// `n = value` once both are read - by the class's `operator=` where it has one, else by bytes. Also
// what `Base::operator=(o)` in a member of a derived class is, on the base subobject (M1 L8).
ExprPtr Parser::assignValue(ExprPtr n, ExprPtr value, std::size_t pos, bool *bytes) {
    if (dependentOperand(n->type()) || dependentOperand(value->type())) {     // `d = 2` with d a scoped enumeration: Typer::scopedCheck
        if (value->syntax().valid() && n->type() != nullptr && !n->type()->isReference()) scopedChecks_[value->syntax().v] = n->type()->unqualified();
        return zeroOf(dependentResult());
    }
    const Type *to = n->type();
    // **`t = 5` where the class declares an `operator=` that takes an int.**
    if (to->unqualified()->isStructOrUnion() && value->type() != nullptr &&
        value->type()->unqualified() != to->unqualified() &&
        overload_.resolveOperator("operator=", *n, value.get(), pos) ==
            OperatorChoice::Member) {
        std::vector<ExprPtr> args;
        args.push_back(std::move(value));
        const Type *objectType = n->type();
        return memberCallWith(std::move(n), objectType, "operator=", pos,
                              std::move(args));
    }

    // The implicit copy assignment takes its operand through a converting constructor, [over.ics.user].
    if (to->unqualified()->isStructOrUnion() && value->type() != nullptr &&
        value->type()->unqualified() != to->unqualified() &&
        !(value->type()->unqualified()->isStructOrUnion() &&
          accessibleBaseOffset(value->type()->unqualified(), to->unqualified()) >= 0))
        if (ExprPtr made = userConversion(to->unqualified(), value, pos)) value = std::move(made);
    checkAssignable(*value, to, pos, "the left of '='");

    // A class with an assignment operator of its own is assigned by calling it: `const T &` for an lvalue, else `T &&` (review A22).
    if (const Signature *op = copyAssignFor(to->unqualified(), !isLvalue(*value) && !value->type()->isConst())) {     // a const prvalue is copied
        // [class.access]/4: the operator= the assignment chose is checked where the assignment stands.
        if (op->access != Access::Public && !insideAccessOf(to->unqualified(), op->access) && !isFriendOf(to->unqualified()))
            src_.fail(pos, "'" + to->unqualified()->describe() + "' cannot be assigned from here - the assignment operator '=' chooses is " +
                           (op->access == Access::Private ? "private" : "protected"));
        markUsed(op);
        const Type *selfPtr = types_.pointerTo(to->unqualified());
        ExprPtr addr(new Unary('&', std::move(n)));
        addr->setType(selfPtr);
        std::vector<ExprPtr> args;
        args.push_back(std::move(addr));
        args.push_back(std::move(value));
        std::vector<const Type *> ps;
        ps.push_back(selfPtr);
        ps.push_back(op->params[0]);
        if (args[1]->syntax().valid())
            assignCalls_[args[1]->syntax().v] = LocalBuilt{ op->symbol, assignCallType(to->unqualified(), *op), false, false,
                                                                  std::vector<syntax::NodeId>(), nullptr, 0, 0 };
        ExprPtr call = completeCall(to->unqualified()->tag() + "::operator=",
                                    op->symbol, nullptr, selfPtr, ps, false, pos,
                                    std::move(args));
        // It answers `X &`, which is a pointer below the parser - so what the
        // expression yields is that pointer read back, and `(a = b).m` goes on
        // working the way it does for a written assignment.
        ExprPtr result(new Unary('*', std::move(call)));
        result->setType(to->unqualified());
        return result;
    }

    // **A class that declares a move constructor has no bytewise assignment to
    // fall back on**: [class.copy]/23 deletes the implicit copy assignment, and
    // the deletion is unconditional. An implicit move constructor deletes nothing.
    if (to->unqualified()->isStructOrUnion()) {
        const Signature *mv = classes_.moveConstructorOf(to->unqualified());
        if (mv != nullptr && !mv->implicit)
            src_.fail(pos, "'" + to->unqualified()->describe() + "' declares "
                           "a move constructor, so its copy assignment is "
                           "deleted and '=' cannot copy one - assign the "
                           "members themselves, or give the class a copy "
                           "assignment operator");
        if (classes_.assignDeleted(to->unqualified()))
            src_.fail(pos, "'" + to->unqualified()->describe() + "' cannot be assigned: a const or reference "
                           "member deletes its copy assignment - [class.copy]/23");
    }
    ExprPtr node(new Assign(std::move(n), convert(std::move(value), to)));
    node->setType(to);
    node->setDeclCategory(Expr::Category::Lvalue);
    if (bytes != nullptr) *bytes = true;
    return node;
}

ExprPtr Parser::expr() {
    ExprPtr n = assign();
    while (peek().is(",")) {
        const std::size_t pos = peek().pos;
        at_++;
        const syntax::NodeId l = syn(n);
        ExprPtr right = decay(assign());
        const syntax::NodeId rs = syn(right);
        // [temp.dep.expr]/1: a dependent left operand may find an `operator,` for its type, so the whole waits.
        const Type *t = dependentOperand(n->type()) ? dependentResult() : right->type();
        ExprPtr c(new Comma(std::move(n), std::move(right)));
        c->setType(t);
        n = note(std::move(c), syntax::Kind::Comma, ",", pos, {l, rs});
    }
    return n;
}

