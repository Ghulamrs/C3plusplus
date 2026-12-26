// The parser: expressions, up to the operator ladder. Pointer arithmetic and the
// usual conversions, the named casts, the primary expression and the names it
// looks up, `decltype`, reference binding, and the postfix and unary levels.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Operator.h"
#include "../Source.h"

#include <climits>
#include <cstdio>
#include <cstring>

// The pointer-width integer an offset is computed in: `long` where it is as wide as a pointer, else
// `long long` (x86_64-windows), so an index is scaled once at pointer width - and never wider, which on
// the C6000's four-byte pointer would make every index 64-bit arithmetic.
const Type *Parser::ptrdiffType() {
    const Type *l = types_.get(Kind::Long);
    return target_.sizeOf(Kind::Long) == target_.sizeOf(Kind::Pointer) ? l : types_.get(Kind::LongLong);
}

ExprPtr Parser::pointerAdd(ExprPtr p, ExprPtr n) {
    const Type *pt = p->type();
    long long stride = slotless(pt->pointee()) ? 1 : pt->pointee()->size(target_);   // a read's dependent stride is substitution's
    const Type *pd = ptrdiffType();

    ExprPtr size(new Num(stride));
    size->setType(pd);
    ExprPtr scaled(new Binary(BinOp::Mul, convert(std::move(n), pd), std::move(size)));
    scaled->setType(pd);

    ExprPtr sum(new Binary(BinOp::Add, std::move(p), std::move(scaled)));
    sum->setType(pt);
    return sum;
}

// [expr.add]/6: the pointees are cv-qualified or not versions of one type, so `char *` minus
// `const char *` is a difference; the qualifiers are compared away, the types are not.
ExprPtr Parser::pointerSub(ExprPtr l, ExprPtr r, std::size_t pos) {
    if (l->type()->pointee()->unqualified() != r->type()->pointee()->unqualified())
        src_.fail(pos, "'" + l->type()->describe() + "' minus '" +
                       r->type()->describe() + "' needs the same pointee type");
    long long stride = l->type()->pointee()->size(target_);

    const Type *pd = ptrdiffType();
    ExprPtr diff(new Binary(BinOp::Sub, std::move(l), std::move(r)));
    diff->setType(pd);
    ExprPtr size(new Num(stride));
    size->setType(pd);
    ExprPtr n(new Binary(BinOp::Div, std::move(diff), std::move(size)));
    n->setType(pd);
    return n;
}

// What a BinOp is written as, which is what `operator` is followed by when
// somebody overloads it. The backends spell these too, for their own output;
// this is the source spelling and belongs to the front end.
const char *binOpSpelling(BinOp op) {
    switch (op) {
    case BinOp::Add:    return "+";
    case BinOp::Sub:    return "-";
    case BinOp::Mul:    return "*";
    case BinOp::Div:    return "/";
    case BinOp::Mod:    return "%";
    case BinOp::Shl:    return "<<";
    case BinOp::Shr:    return ">>";
    case BinOp::BitAnd: return "&";
    case BinOp::BitOr:  return "|";
    case BinOp::BitXor: return "^";
    case BinOp::Eq:     return "==";
    case BinOp::Ne:     return "!=";
    case BinOp::Lt:     return "<";
    case BinOp::Le:     return "<=";
    case BinOp::Gt:     return ">";
    case BinOp::Ge:     return ">=";
    case BinOp::LAnd:   return "&&";
    case BinOp::LOr:    return "||";
    }
    return "";
}

// [over.match.oper]: where an operand has class type, `a @ b` is a *call* and not
// the built-in operation. Null when neither operand is a class. **A member is
// looked for on the left operand only, and the two halves are ranked together.**
ExprPtr Parser::overloadedBinary(BinOp op, ExprPtr &lhs, ExprPtr &rhs,
                                 std::size_t pos) {
    if (dependentOperand(lhs->type()) || dependentOperand(rhs->type())) return zeroOf(dependentResult());
    const Type *lt = lhs->type();
    const Type *rt = rhs->type();
    // **An enumeration operand asks for an operator too** - [over.match.oper]/1 names class *or enumeration* type,
    // and /3 finds `N::operator|(Flag, Flag)` by ADL (1.27, review of 1.25, item 3); else the built-in goes
    // on. A pointer to a member function is a struct here, no class: `mf == nullptr` is built-in, [expr.eq]/2.
    const bool leftIsClass = lt->unqualified()->isStructOrUnion() &&
                             !lt->unqualified()->isMemberFunctionPointer();
    const bool rightIsClass = rt->unqualified()->isStructOrUnion() &&
                              !rt->unqualified()->isMemberFunctionPointer();
    if (!leftIsClass && !rightIsClass &&
        !lt->unqualified()->isEnumeration() && !rt->unqualified()->isEnumeration())
        return nullptr;

    const char *spelling = binOpSpelling(op);
    const std::string name = std::string("operator") + spelling;

    // The member and non-member candidates are ranked *together*, which is what
    // [over.match.oper] asks for and what asking the two questions in order got
    // wrong: taking the member first accepts an ambiguity clang refuses.
    switch (overload_.resolveOperator(name, *lhs, rhs.get(), pos)) {
    case OperatorChoice::Member: {
        std::vector<ExprPtr> args;
        args.push_back(std::move(rhs));
        return memberCallWith(std::move(lhs), lt, name, pos, std::move(args));
    }
    case OperatorChoice::NonMember: {
        std::vector<ExprPtr> args;
        args.push_back(std::move(lhs));
        args.push_back(std::move(rhs));
        const Signature &sig = resolveOverloadBraced(name, args, pos);
        return completeCall(name, sig.symbol, nullptr, sig.returns, sig.params,
                            sig.variadic, pos, std::move(args),
                            !sig.owner.empty());
    }
    case OperatorChoice::None:
        break;
    }
    // Two enumerations (or one and a number) with no operator of their own: the built-in's.
    if (!leftIsClass && !rightIsClass) return nullptr;

    // **No operator took them, so the built-in one is offered a class that can
    // become a number.**
    {
        ExprPtr l = std::move(lhs);
        ExprPtr r = std::move(rhs);
        bool moved = false;
        if (leftIsClass && soleNumericConversion(lt) != nullptr) {
            const Type *object = l->type();
            const syntax::NodeId operand = l->syntax();
            std::vector<ExprPtr> none;
            l = memberCallWith(std::move(l), object,
                               soleNumericConversion(lt)->name, pos,
                               std::move(none));
            noteConversionCall(operand, *l);
            moved = true;
        }
        if (rightIsClass && soleNumericConversion(rt) != nullptr) {
            const Type *object = r->type();
            const syntax::NodeId operand = r->syntax();
            std::vector<ExprPtr> none;
            r = memberCallWith(std::move(r), object,
                               soleNumericConversion(rt)->name, pos,
                               std::move(none));
            noteConversionCall(operand, *r);
            moved = true;
        }
        // The built-in operator of that kind: a comparison is bool ([expr.rel]/1), a shift its left operand's type.
        if (moved && !l->type()->unqualified()->isStructOrUnion() &&
            !r->type()->unqualified()->isStructOrUnion())
            return op >= BinOp::Eq && op <= BinOp::Ge ? comparison(op, std::move(l), std::move(r), pos)
                 : op == BinOp::Shl || op == BinOp::Shr ? shiftOf(op, std::move(l), std::move(r), pos)
                 : arithmetic(op, std::move(l), std::move(r), pos);
        lhs = std::move(l);
        rhs = std::move(r);
    }

    src_.fail(pos, "'" + lt->describe() + "' and '" + rt->describe() +
                   "' cannot be combined with '" + spelling + "' - one of them "
                   "is a class, and no '" + name + "' is declared that takes "
                   "them");
}

// `-v`, `!v`, `~v`, `*v`, `&v` and the two increments - the same merged candidate
// set as a binary operator, with one operand. **Null means "carry on with the
// built-in", not "there is a problem"**: a class with no `operator&` has an address.
ExprPtr Parser::overloadedUnary(const char *spelling, ExprPtr &operand,
                                std::size_t pos) {
    if (dependentOperand(operand->type(), false)) return zeroOf(dependentResult());
    if (!operand->type()->unqualified()->isStructOrUnion()) return nullptr;

    // Read before the operand is moved from: memberCallWith wants the type
    // with its constness still on it, to rank the implicit object parameter.
    const Type *self = operand->type();
    const std::string name = std::string("operator") + spelling;
    switch (overload_.resolveOperator(name, *operand, nullptr, pos)) {
    case OperatorChoice::Member: {
        std::vector<ExprPtr> args;
        return memberCallWith(std::move(operand), self, name, pos,
                              std::move(args));
    }
    case OperatorChoice::NonMember: {
        std::vector<ExprPtr> args;
        args.push_back(std::move(operand));
        const Signature &sig = resolveOverloadBraced(name, args, pos);
        return completeCall(name, sig.symbol, nullptr, sig.returns, sig.params,
                            sig.variadic, pos, std::move(args),
                            !sig.owner.empty());
    }
    case OperatorChoice::None:
        break;
    }
    return nullptr;
}

ExprPtr Parser::arithmetic(BinOp op, ExprPtr lhs, ExprPtr rhs, std::size_t pos) {
    // Before decay, because decay is a rule about built-in operands and a
    // class is not one.
    if (ExprPtr call = overloadedBinary(op, lhs, rhs, pos)) return call;
    lhs = decay(std::move(lhs));
    rhs = decay(std::move(rhs));
    refuseScopedOperand(lhs->type(), rhs->type(), binOpSpelling(op), pos);

    if (op == BinOp::Add) {
        if (lhs->type()->isPointer() && rhs->type()->isInteger())
            return pointerAdd(std::move(lhs), std::move(rhs));
        if (lhs->type()->isInteger() && rhs->type()->isPointer())
            return pointerAdd(std::move(rhs), std::move(lhs));
    }
    if (op == BinOp::Sub && lhs->type()->isPointer()) {
        if (rhs->type()->isInteger()) {
            const Type *lt = promote(rhs->type());
            ExprPtr neg(new Unary('-', convert(std::move(rhs), lt)));
            neg->setType(lt);
            return pointerAdd(std::move(lhs), std::move(neg));
        }
        if (rhs->type()->isPointer())
            return pointerSub(std::move(lhs), std::move(rhs), pos);
    }

    if (!lhs->type()->isArithmetic() || !rhs->type()->isArithmetic())
        src_.fail(pos, "'" + lhs->type()->describe() + "' and '" +
                       rhs->type()->describe() + "' cannot be combined like that");
    if (op == BinOp::Mod && (lhs->type()->isFloating() || rhs->type()->isFloating()))
        src_.fail(pos, "'%' needs integers, not floating point");

    const Type *common = usualArithmetic(lhs->type(), rhs->type());
    ExprPtr n(new Binary(op, convert(std::move(lhs), common),
                             convert(std::move(rhs), common)));
    n->setType(common);
    return n;
}

ExprPtr Parser::comparison(BinOp op, ExprPtr lhs, ExprPtr rhs, std::size_t pos) {
    if (ExprPtr call = overloadedBinary(op, lhs, rhs, pos)) return call;
    lhs = decay(std::move(lhs));
    rhs = decay(std::move(rhs));
    ExprPtr n;
    // **`nullptr` may be compared for equality and for nothing else.** [expr.rel]
    // wants two pointers and std::nullptr_t is not one, so `p < nullptr` is a
    // diagnostic; two nullptrs are always equal, the type having one value.
    const bool null = lhs->type()->isNullPtr() || rhs->type()->isNullPtr();
    if (null && op != BinOp::Eq && op != BinOp::Ne)
        src_.fail(pos, "'std::nullptr_t' has one value, so there is nothing to "
                       "order - only '==' and '!=' are written with 'nullptr'");
    // A pointer to a member function compares as a pointer to a member does, [expr.eq]/2 (1.27,
    // 2026-10-21, review of 1.25, item 3: `mf == nullptr` was refused as mismatched types).
    if (null || lhs->type()->isPointer() || rhs->type()->isPointer() ||
        lhs->type()->pointsToMember() || rhs->type()->pointsToMember()) {
        // **A pointer beside an integer: only a null pointer constant** -
        // [expr.eq], [expr.rel]; `p == 1` was accepted (cl C2446, review A26).
        for (int side = 0; side < 2; side++) {
            const Expr &ptr = side == 0 ? *lhs : *rhs;
            const Expr &other = side == 0 ? *rhs : *lhs;
            if ((ptr.type()->isPointer() || ptr.type()->pointsToMember()) &&
                other.type()->isArithmetic() && !isNullConstant(other))
                src_.fail(pos, "'" + ptr.type()->describe() + "' is compared with '" +
                               other.type()->describe() + "' - a pointer compares with "
                               "a pointer, or with 0; a cast says you meant the integer");
        }
        // The null a data member pointer holds is -1, so nullptr - or the constant 0 - becomes that first.
        auto nullish = [](const Expr &e) { return e.type()->isNullPtr() || (e.type()->isInteger() && isNullConstant(e)); };
        if (nullish(*lhs) && rhs->type()->pointsToMember()) lhs = convert(std::move(lhs), rhs->type());
        if (nullish(*rhs) && lhs->type()->pointsToMember()) rhs = convert(std::move(rhs), lhs->type());
        // Two pointers to member functions are equal when they name one function: the code word of
        // each pair is compared, and a null one has none (1.27, 2026-10-21, review of 1.25, item 3).
        if (lhs->type()->isMemberFunctionPointer() && rhs->type()->isMemberFunctionPointer()) {
            auto codeWord = [&](ExprPtr e) {
                const Member *fn = e->type()->unqualified()->findMember("$fn");
                ExprPtr word(new MemberAccess(std::move(e), "$fn", fn->offset, 0, 0));
                word->setType(fn->type);
                return word;
            };
            lhs = codeWord(std::move(lhs));
            rhs = codeWord(std::move(rhs));
        }
        n = ExprPtr(new Binary(op, std::move(lhs), std::move(rhs)));
    } else {
        const Type *common = usualArithmetic(lhs->type(), rhs->type());
        n = ExprPtr(new Binary(op, convert(std::move(lhs), common),
                                   convert(std::move(rhs), common)));
    }
    // **[expr.rel]/1 and [expr.eq]/1: the result is `bool`.** It had been `int`,
    // which is C's answer, and the difference shows in `sizeof(a == b)`, in
    // overloading bool against int, and in `auto`. In C90 it is int (6.3.8).
    n->setType(rules().truthType());
    return n;
}

// A named cast's `<type-id>`. What it reads as an expression - `decltype(e)`'s operand, an array's bound - is
// no part of the cast or of what is around it, as castExpr has it.
const Type *Parser::namedCastType(const char *word, std::size_t pos) {
    const std::size_t mark = syntaxTree_.size();
    expect("<");
    StorageClass sc;
    const Type *to = specifiers(&sc);
    to = declarator(to, true).type;
    if (!atClosingAngle())
        src_.fail(peek().pos, "expected '>' to close '" + std::string(word) + "<'");
    syntaxTree_.drop(mark, pos, peek().pos);
    takeClosingAngle();
    return to;
}

// `static_cast<T>(e)`, parsed here because [expr.post] makes it a postfix-expression
// - `static_cast<B &>(d).f()`. **The reference case is what it was written for**:
// `static_cast<T &&>` is what std::move is. Every other type goes to convert().
ExprPtr Parser::staticCast(std::size_t pos) {
    const Type *to = namedCastType("static_cast", pos);
    expect("(");
    ExprPtr v;
    { OverloadTarget hold(*this, to); v = expr(); }
    expect(")");
    if (patternBody_ && (dependentType(to) || dependentOperand(v->type()))) {
        if (to->isPointer() && v->type() != nullptr && v->type()->isPointer())     // downcastPointer's slot, if bound to one
            logFrame('C', to, 0, frameSize_, 0, nullptr, false, 0, v->type());
        auto z = zeroOf(to);
        // `static_cast<const int>(t)`: its written type, as the replay converts to; `static_cast<void>(t)` discards, converting nothing.
        if (!dependentType(to) && (to->isArithmetic() || to->isVoid())) z->setType(to);
        return z;
    }

    if (to->isReference()) {
        const Type *referent = to->referent();
        v = useReference(std::move(v));
        if (!isGlvalue(*v))
            src_.fail(pos, "'static_cast<" + to->describe() + ">' needs an "
                           "object to cast, and this is a value with no "
                           "address of its own - it is already the kind of "
                           "thing a '" + to->describe() + "' binds to");
        // **[expr.static.cast]/2: a base lvalue cast to a reference to a derived class** -
        // `&v` walked back by the base's offset and dereferenced, the const kept.
        if (v->type()->unqualified() != referent->unqualified() &&
            v->type()->unqualified()->isStructOrUnion() && referent->unqualified()->isStructOrUnion()) {
            bool viaVirtual = false;
            const int off = downcastOffset(referent, v->type(), &viaVirtual);
            if (off >= 0 || viaVirtual) {
                if (viaVirtual)
                    src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" + v->type()->describe() +
                                   "' - the base is a virtual base, whose offset is not a constant; "
                                   "'dynamic_cast' is the cast that asks the object");
                if (v->type()->isConst() && !referent->isConst())
                    src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" +
                                   v->type()->describe() + "' - a cast does not take const off");
                const Type *dst = referent->isConst() ? types_.withConst(referent->unqualified()) : referent->unqualified();
                const Type *srcPtr = types_.pointerTo(v->type());
                ExprPtr addr(new Unary('&', std::move(v)));
                addr->setType(srcPtr);
                ExprPtr moved = downcastPointer(std::move(addr), types_.pointerTo(dst), off);
                ExprPtr obj(new Unary('*', std::move(moved)));
                obj->setType(dst);
                if (to->isRValueReference()) obj->setXvalue();
                return obj;
            }
        }
        // **And a derived lvalue to a reference to its base** - [expr.static.cast]/4's implicit conversion,
        // the base subobject named; `static_cast<B &>(*this) = o` in an operator= (M1 L8d).
        if (v->type()->unqualified() != referent->unqualified() &&
            v->type()->unqualified()->isStructOrUnion() && referent->unqualified()->isStructOrUnion() &&
            accessibleBaseOffset(v->type()->unqualified(), referent->unqualified()) >= 0) {
            if (v->type()->isConst() && !referent->isConst())
                src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" +
                               v->type()->describe() + "' - a cast does not take const off");
            ExprPtr sub = baseSubobject(std::move(v), referent->unqualified());
            if (referent->isConst()) sub->setType(types_.withConst(sub->type()));
            if (to->isRValueReference()) sub->setXvalue();
            return sub;
        }
        if (v->type()->unqualified() != referent->unqualified())
            src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" +
                           v->type()->describe() + "' - casting a reference "
                           "to a different type is not supported yet, and "
                           "this one names '" + referent->describe() + "'");
        if (v->type()->isConst() && !referent->isConst())
            src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" +
                           v->type()->describe() + "' - a cast does not take "
                           "const off; 'const_cast' is what does, and the two "
                           "are written separately on purpose");
        // An lvalue reference cast leaves an lvalue, `const` where the cast adds it: `static_cast<const D &>(d).f()`
        // is the const `f`. An rvalue reference cast is the whole point of this function.
        if (referent->isConst()) v->setType(types_.withConst(v->type()));
        if (to->isRValueReference()) v->setXvalue();
        v->setDeclCategory(Expr::Category::Natural);   // a reference cast names the object
        return v;
    }

    // A cast to a non-reference type is a prvalue, whatever node the conversion hands back.
    ExprPtr r = [&]() -> ExprPtr {
        v = decay(std::move(v));
        if (to->isVoid()) {
            ExprPtr c(new Cast(to, std::move(v)));
            return c;
        }
        // **[expr.static.cast]/11: `B *` to `D *` where B is a base of D** - the inverse of the
        // conversion `convert` makes the other way, refused through a virtual base.
        if (to->isPointer() && v->type()->isPointer() && to->pointee()->unqualified()->isStructOrUnion() &&
            v->type()->pointee()->unqualified()->isStructOrUnion() &&
            to->pointee()->unqualified() != v->type()->pointee()->unqualified()) {
            bool viaVirtual = false;
            const int off = downcastOffset(to->pointee(), v->type()->pointee(), &viaVirtual);
            if (viaVirtual)
                src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" + v->type()->describe() +
                               "' - the base is a virtual base, whose offset is not a constant; "
                               "'dynamic_cast' is the cast that asks the object");
            if (off >= 0) {
                if (v->type()->pointee()->isConst() && !to->pointee()->isConst())
                    src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" +
                                   v->type()->describe() + "' - a cast does not take const off");
                return downcastPointer(std::move(v), to, off);
            }
            refuseHiddenDowncast(to, v->type(), pos);
        }
        refuseUnrelatedClassCast(*v, to, pos, "'static_cast'");
        // [expr.static.cast]: between object pointers only `void *` either way or a base-derived line above;
        // `static_cast<int *>(&someDouble)` is a type pun for reinterpret_cast, and must be refused (1.28,
        // 2026-10-22, review of 1.25, neg38: it was accepted).
        if (to->isPointer() && v->type()->isPointer()) {
            const Type *tp = to->pointee()->unqualified(), *vp = v->type()->pointee()->unqualified();
            if (tp != vp && !tp->isVoid() && !vp->isVoid() && !tp->isFunction() && !vp->isFunction() &&
                !(tp->isStructOrUnion() && vp->isStructOrUnion()))
                src_.fail(pos, "'static_cast<" + to->describe() + ">' of a '" + v->type()->describe() +
                               "' - the pointees are unrelated types, and static_cast converts a "
                               "pointer only to or from 'void *' or along a base-derived line; "
                               "reinterpret_cast is the cast that reads the bytes as another type");
        }
        // [expr.static.cast]/12: a derived class's data member pointer back to a base's - the offset shrunk, null kept.
        const int back = to->unqualified()->isMemberPointer() && !to->unqualified()->isMemberFunctionPointer()
                             ? memberPointerToDerived(to, v->type()) : -1;
        if (back > 0) {
            const syntax::NodeId written = v->syntax();
            ExprPtr shrunk = convertMemberPointer(std::move(v), to->unqualified(), -back);
            if (!shrunk->syntax().valid()) shrunk->setSyntax(written);
            return shrunk;
        }
        return convert(std::move(v), to, true);
    }();
    r->setDeclCategory(Expr::Category::Prvalue);
    return r;
}

// [class.access]: a destructor named, or run by a `delete`, from outside what may name it.
void Parser::checkDestructorAccess(const Type *cls, const Signature &dtor, std::size_t pos) const {
    if (dtor.access == Access::Public || insideAccessOf(cls, dtor.access) || isFriendOf(cls)) return;
    const char *how = dtor.access == Access::Private ? "private" : "protected";
    src_.fail(pos, "the destructor of '" + cls->describe() + "' is " + how + ", and this is outside the class");
}

// [class.dtor]/11: an object of static storage, or an array of them, is destroyed after main, so its destructor is used there.
void Parser::staticDestructorAccess(const Type *t, std::size_t pos) const {
    const Type *cls = t->innermostElement()->unqualified();
    if (!cls->isStructOrUnion() || dependentType(cls)) return;
    if (const Signature *dtor = destructorOf(cls)) checkDestructorAccess(cls, *dtor, pos);
}

int Parser::downcastOffset(const Type *derived, const Type *base, bool *viaVirtual) const {
    if (derived == nullptr || base == nullptr) return -1;
    const Type *d = derived->unqualified();
    if (d == base->unqualified()) return 0;
    const std::vector<Type::BaseSpec> &bases = d->bases();
    for (std::size_t i = 0; i < bases.size(); i++) {
        if (!baseStepAccessible(d, bases[i].access)) continue;
        const int deeper = downcastOffset(bases[i].type, base, viaVirtual);
        if (deeper < 0) continue;
        if (bases[i].isVirtual) { *viaVirtual = true; return -1; }
        return bases[i].offset + deeper;
    }
    return -1;
}

// At offset 0 only the type changes; otherwise the pointer is held, tested and moved back -
// `(char *)0 - 4` is not null, so the test is the rule and not caution.
ExprPtr Parser::downcastPointer(ExprPtr p, const Type *to, int off) {
    if (off == 0) {
        ExprPtr c(new Cast(to, std::move(p)));
        c->setType(to);
        return c;
    }
    const Type *chars = types_.pointerTo(types_.get(Kind::Char));
    ExprPtr asChars(new Cast(chars, std::move(p)));
    asChars->setType(chars);
    const int slot = allocateFrameSlot(chars);
    const std::string temp = ".dp" + std::to_string(refTemps_++);
    ExprPtr held(Var::local(temp, slot));
    held->setType(chars);
    ExprPtr save(new Assign(std::move(held), std::move(asChars)));
    save->setType(chars);
    ExprPtr test(Var::local(temp, slot));
    test->setType(chars);
    ExprPtr shift(Var::local(temp, slot));
    shift->setType(chars);
    ExprPtr by(new Num(static_cast<long long>(off)));
    by->setType(types_.intType());
    ExprPtr moved(new Binary(BinOp::Sub, std::move(shift), std::move(by)));
    moved->setType(chars);
    ExprPtr zero(new Num(0LL));
    zero->setType(chars);
    ExprPtr pick(new Conditional(std::move(test), std::move(moved), std::move(zero)));
    pick->setType(chars);
    ExprPtr both(new Comma(std::move(save), std::move(pick)));
    both->setType(chars);
    ExprPtr out(new Cast(to, std::move(both)));
    out->setType(to);
    return out;
}


// **Two types that differ only in cv-qualifiers, at every level** - what
// [expr.const.cast] calls "similar": strip the pointers in lockstep and the two must
// arrive at the same type. Only `const` is a qualifier this compiler has.
static bool differOnlyInQualifiers(const Type *a, const Type *b) {
    for (;;) {
        a = a->unqualified();
        b = b->unqualified();
        if (a == b) return true;
        if (!a->isPointer() || !b->isPointer()) return false;
        a = a->pointee();
        b = b->pointee();
    }
}

// `const_cast<T>(e)` - the only cast that may take const off, and the only thing it
// may do. It generates nothing: the value is unchanged and what moves is the type,
// which is why C++ made it a cast of its own rather than letting the C one do it.
ExprPtr Parser::constCast(std::size_t pos) {
    const Type *to = namedCastType("const_cast", pos);
    expect("(");
    ExprPtr v = expr();
    expect(")");

    if (to->isReference()) {
        v = useReference(std::move(v));
        if (!isGlvalue(*v))
            src_.fail(pos, "'const_cast<" + to->describe() + ">' needs an "
                           "object, and this is a value with no address of its "
                           "own - there is no const on it to take off");
        if (!differOnlyInQualifiers(v->type(), to->referent()))
            src_.fail(pos, "'const_cast<" + to->describe() + ">' of a '" +
                           v->type()->describe() + "' - const_cast changes "
                           "const and volatile and nothing else, and these two "
                           "are different types");
        v->setType(to->referent());
        return v;
    }

    v = decay(std::move(v));
    if (!to->isPointer())
        src_.fail(pos, "'const_cast<" + to->describe() + ">' - const_cast is "
                       "written on a pointer or a reference, which are the "
                       "things that carry a const somebody might want off. A "
                       "value is copied, so its own const never stood in the "
                       "way");
    if (!v->type()->isPointer())
        src_.fail(pos, "'const_cast<" + to->describe() + ">' of a '" +
                       v->type()->describe() + "', which is not a pointer");
    if (!differOnlyInQualifiers(v->type(), to))
        src_.fail(pos, "'const_cast<" + to->describe() + ">' of a '" +
                       v->type()->describe() + "' - const_cast changes const "
                       "and volatile and nothing else, and these two point at "
                       "different types");

    ExprPtr c(new Cast(to, std::move(v)));
    c->setType(to);
    return c;
}

// `reinterpret_cast<T>(e)` - "read these bits as something else", generating nothing
// on any target here, every conversion it allows being between things of one size.
// **It may not take const off**, which is the line between it and const_cast.
ExprPtr Parser::reinterpretCast(std::size_t pos) {
    const Type *to = namedCastType("reinterpret_cast", pos);
    expect("(");
    ExprPtr v = expr();
    expect(")");

    // [expr.const.cast]/8 from the pointee down: no shared level drops a const, and one
    // that adds a const has const at every level above it, as a qualification conversion
    // would. A pointer's own top level is its value's and is never asked about.
    auto castsAwayConst = [&](const Type *from, const Type *want) -> const char * {
        for (bool constAbove = true;;) {
            if (from->isConst() && !want->isConst())
                return "would take the const off - 'const_cast' is what does that, and the "
                       "two are written separately on purpose";
            if (want->isConst() && !from->isConst() && !constAbove)
                return "adds a const beneath a level with none, which is a way to take one "
                       "off - it is refused for the reason 'char **' does not become "
                       "'const char **'";
            constAbove = constAbove && want->isConst();
            from = from->unqualified();
            want = want->unqualified();
            if (!from->isPointer() || !want->isPointer()) return nullptr;
            from = from->pointee();
            want = want->pointee();
        }
    };
    auto refuseIf = [&](const Type *was, const char *why) {
        if (why)
            src_.fail(pos, "'reinterpret_cast<" + to->describe() + ">' of a '" +
                           was->describe() + "' " + why);
    };

    // A reference reinterpretation is the same bits under another name - the
    // object is not moved and its address is not changed, so the operand comes
    // back with a new type and nothing else.
    if (to->isReference()) {
        v = useReference(std::move(v));
        if (!isGlvalue(*v))
            src_.fail(pos, "'reinterpret_cast<" + to->describe() + ">' needs "
                           "an object to reinterpret, and this is a value with "
                           "no address of its own");
        refuseIf(v->type(), castsAwayConst(v->type(), to->referent()));
        v->setType(to->referent());
        return v;
    }

    v = decay(std::move(v));
    const Type *from = v->type();

    const bool fromPointer = from->isPointer() || from->isNullPtr();
    if (to->isPointer() && fromPointer) {
        if (from->isPointer())
            refuseIf(from, castsAwayConst(from->unqualified()->pointee(),
                                          to->unqualified()->pointee()));
    } else if (to->isInteger() && fromPointer) {
        // Measured: clang refuses a cast to an integer too small to hold the
        // pointer rather than truncating it quietly.
        if (to->size(target_) < from->size(target_))
            src_.fail(pos, "'reinterpret_cast<" + to->describe() + ">' of a '" +
                           from->describe() + "' loses part of the address - "
                           "the type has to be wide enough to hold it");
    } else if (to->isPointer() && from->isInteger()) {
        // An integer becoming an address.
    } else if (to->unqualified() == from->unqualified()) {
        // `reinterpret_cast<int>(n)` where n is already an int. Legal, and
        // does nothing, which is what it should do.
        return v;
    } else {
        src_.fail(pos, "'reinterpret_cast<" + to->describe() + ">' of a '" +
                       from->describe() + "' - reinterpret_cast reads one set "
                       "of bits as another kind of pointer or as an integer "
                       "wide enough to hold an address. A class and a floating "
                       "point value are not either, and converting between "
                       "numbers is 'static_cast'");
    }

    ExprPtr c(new Cast(to, std::move(v)));
    c->setType(to);
    return c;
}

// The type one keyword names, for [expr.type.conv], which takes exactly one
// simple-type-specifier: `unsigned(x)` is a cast and `unsigned long(x)` is
// ill-formed. Nothing is consumed; nullptr says the token is not one of these.
const Type *Parser::simpleTypeKeyword() const {
    static const struct { const char *word; Kind kind; } t[] = {
        { "void", Kind::Void },     { "bool", Kind::Bool },
        { "char", Kind::Char },     { "short", Kind::Short },
        { "int", Kind::Int },       { "long", Kind::Long },
        { "signed", Kind::Int },    { "unsigned", Kind::UInt },
        { "float", Kind::Float },   { "double", Kind::Double },
    };
    for (const auto &k : t)
        if (peek().is(k.word)) return types_.get(k.kind);
    if (peek().is("wchar_t")) return types_.get(Kind::WChar);
    if (peek().is("char16_t")) return types_.get(Kind::Char16);
    if (peek().is("char32_t")) return types_.get(Kind::Char32);
    return nullptr;
}

// `T{...}` for any T, the '{' still ahead - [expr.type.conv]/2, list-initialisation.
ExprPtr Parser::bracedValueInit(const Type *to, std::size_t pos) {
    const bool pattern = patternBody_ && dependentType(to);
    if (!to->isScalar() && !pattern) return listTemporary(to, pos);
    // A scalar's `T{}` or `T{x}` is noted as the cast `T()` or `T(x)` is: a zero, or its one value converted; a pattern's too.
    Init in = parseInitialiser();
    const bool one = in.items.size() == 1 && !in.items[0].isList && in.items[0].value;
    const syntax::NodeId operand = one ? syn(in.items[0].value) : syntax::NodeId();
    ExprPtr r = listTemporaryFrom(to, in, false, pos);
    r->setDeclCategory(Expr::Category::Prvalue);
    if (!in.items.empty() && !operand.valid()) return r;
    ExprPtr made = noteCast(std::move(r), types_.withoutConst(to->unqualified()), to->describe(), pos, operand);
    if (in.items.empty() && !pattern && made && made->syntax().valid()) keywordValues_[made->syntax().v] = std::make_pair(0LL, types_.withoutConst(to->unqualified()));
    return made;
}

ExprPtr Parser::functionalCast(const Type *to, std::size_t pos) {
    // `T(x)` is a prvalue ([expr.type.conv]/2), whatever node the conversion hands back; C writes `(T)x`.
    if (dialect() == Dialect::C90) rules().refuseCxxOnly(src_, pos, "a functional cast");
    syntax::NodeId operand;
    std::vector<syntax::NodeId> more;
    bool empty = false;
    ExprPtr r = [&]() -> ExprPtr {
        if (listWaits(to) && peek().is("{")) {     // a read's `C<T>{a, b}` (templateCall), noted as `C<T>(a, b)`
            Init in = parseInitialiser();
            const auto values = bracedInitArguments(to, in, pos);
            for (std::size_t i = 1; i < values.size(); i++) more.push_back(syn(values[i]));
            operand = syn(values[0]);
            return zeroOf(to);
        }
        expect("(");
        if (consume(")")) {
            empty = true;
            if (!to->isVoid()) return convert(zeroOf(to), types_.withoutConst(to), true);
        }
        ExprPtr v = empty ? zeroOf(types_.intType()) : decay(assign());     // `void()` is `void(0)`, no value ([expr.type.conv]/2)
        if (!empty) operand = syn(v);
        // A read's `T(a, b)` over its parameter is a constructor's call if `T` is a class: substitution's to say, from every operand.
        while (!empty && patternBody_ && dependentType(to) && consume(",")) more.push_back(syn(decay(assign())));
        if (!empty && peek().is(","))
            src_.fail(peek().pos, "'" + to->describe() + "(a, b)' would need a "
                                  "constructor, and '" + to->describe() +
                                  "' is not a class");
        if (!empty) expect(")");
        if (to->isVoid()) {
            ExprPtr c(new Cast(to, std::move(v)));
            c->setType(to);
            return c;
        }
        return convert(std::move(v), types_.withoutConst(to), true);
    }();
    r->setDeclCategory(Expr::Category::Prvalue);
    ExprPtr made = noteCast(std::move(r), to->isVoid() ? to : types_.withoutConst(to), to->describe(), pos, operand, more);
    if (patternBody_ && dependentType(to) && made && made->syntax().valid())
        logFrame('P', nullptr, 0, frameSize_, static_cast<int>(made->syntax().v));     // `To(x)` or `To()`: the replay's temporary, if bound to a class
    // `T()` of a scalar is a zero ([dcl.init]/8), recorded as folded so the typed tree tells it from an operand unnoted.
    if (empty && made && made->syntax().valid() && to->isScalar()) keywordValues_[made->syntax().v] = std::make_pair(0LL, types_.withoutConst(to));
    return made;
}

// **A function's address, from its key.**
const Parser::Signature *Parser::pickByTarget(const std::vector<std::size_t> &set, const Type *cls,
                                              const Type *target) const {
    const Type *t = target == nullptr ? nullptr : target->unqualified();
    if (t == nullptr) return nullptr;
    // A plain function and a static member want a pointer or reference to a function, `const &` to one
    // included; a non-static member wants a pointer to a member of `cls`.
    const Type *plain = t->isReference() ? t->referent()->unqualified() : t;
    plain = plain->isFunction() ? plain : plain->isFunctionPointer() ? plain->pointee() : nullptr;
    const Type *member = cls != nullptr && t->isMemberFunctionPointer() &&
                         t->enclosing() == cls->unqualified() ? t->pointee() : nullptr;
    const Signature *found = nullptr;
    for (std::size_t i : set) {
        const Signature &f = lookup_.functions_[i];
        const Type *fn = !f.owner.empty() && !f.isStaticMember ? member : plain;
        if (fn == nullptr ||
            types_.functionType(f.returns, f.params, f.variadic, f.refThis, fn == member && f.constThis) != fn)
            continue;
        if (found != nullptr) return nullptr;
        found = &f;
    }
    return found;
}

ExprPtr Parser::functionAsValue(const std::string &key, std::size_t pos) {
    const Signature *sig = nullptr;
    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key)) {
        if (set->size() > 1) sig = pickByTarget(*set, nullptr, overloadTarget_);
        if (set->size() > 1 && sig == nullptr && overloadArgument_)
            return overloadPlaceholder(*set, key, nullptr, pos);
        if (set->size() > 1 && sig == nullptr)
            src_.fail(pos, "'" + key + "' names " +
                           std::to_string(set->size()) + " functions, and "
                           "which one this is cannot be told from the use "
                           "alone - choosing one by a type this place asks for is "
                           "not supported yet here; initialise a pointer of the "
                           "type wanted and use that");
    }
    if (sig == nullptr) sig = lookup_.findFunction(key);
    if (sig == nullptr) return nullptr;
    markUsed(sig);      // its address is an odr-use: a class template's member is instantiated for it
    return functionAddress(*sig, key);
}

ExprPtr Parser::functionAddress(const Signature &sig, const std::string &key) {
    Var *v = Var::global(key);
    v->setSymbol(sig.symbol);
    ExprPtr target(v);
    const Type *fn = types_.functionType(sig.returns, sig.params, sig.variadic);
    target->setType(fn);
    ExprPtr n(new Unary('&', std::move(target)));
    n->setType(types_.pointerTo(fn));
    Resolved r = resolvedAs(Resolved::Function, fn, sig.symbol, -1, 0, sig.owner.empty() ? nullptr : lookup_.findTypedef(sig.owner));
    r.name = key;
    return resolve(std::move(n), r);
}

// `&S::f` for a member function: the ABI's pair, built in a slot of this frame the way a class temporary is.
ExprPtr Parser::memberFunctionAddress(const Type *cls, const Signature &f, const std::string &key,
                                      std::size_t pos) {
    // [expr.unary.op]/3: a static member function's address is an ordinary pointer.
    if (f.isStaticMember) return functionAddress(f, key);
    // **A virtual one holds the slot, not the function.**
    // Itanium: 1 + the slot's byte offset, tested at the
    // call; Microsoft: the address of a vcall thunk.
    if (f.isVirtual) {
        const int index = classes_.slotOf(cls, f);
        if (index < 0)
            src_.fail(pos, "'" + key + "' is virtual but has "
                           "no slot in '" + cls->describe() +
                           "'s own vtable - a function of a "
                           "base after the first is not "
                           "supported here yet");
        if (target_.microsoftNames())
            return boundMemberPointer(cls, f, pos, 0,
                                      classes_.synthesizeVcallThunk(cls, f, index, pos));
        return boundMemberPointer(cls, f, pos,
                                  1 + static_cast<long long>(index) * pointerBytes());
    }
    return boundMemberPointer(cls, f, pos);
}

bool Parser::atBareFunctionArgument() const {
    std::size_t k = 0, open = 0;
    for (; peekAt(k).is("&") || peekAt(k).is("("); k++) open += peekAt(k).is("(") ? 1 : 0;
    if (peekAt(k).is("::")) k++;
    if (peekAt(k).kind != TokenKind::Ident) return false;
    while (peekAt(k + 1).is("::") && peekAt(k + 2).kind == TokenKind::Ident) k += 2;
    for (; open > 0; open--, k++)
        if (!peekAt(k + 1).is(")")) return false;
    return peekAt(k + 1).is(",") || peekAt(k + 1).is(")");
}

// [basic.lookup.unqual]/8: a member function named bare in a member is the class's before the namespace's.
ExprPtr Parser::memberFunctionByName(const std::string &name, std::size_t pos) {
    if (boundValueParams_.count(name) != 0) return nullptr;
    const Type *roots[3] = { currentClass_ != nullptr ? currentClass_
                                                      : classStack_.empty() ? nullptr
                                                                            : classStack_.back(),
                             lambdaScope(), localOuterClass_ };
    for (const Type *root : roots)
        for (const Type *c = root; c != nullptr; c = c->base()) {
            const std::vector<std::size_t> *set =
                name == localOf(c->tag()) ? nullptr : lookup_.overloadsOf(c->tag() + "::" + name);
            if (set == nullptr) continue;
            bool anyStatic = false;
            for (std::size_t i : *set) anyStatic = anyStatic || lookup_.functions_[i].isStaticMember;
            if (!anyStatic)
                src_.fail(pos, "'" + name + "' names a non-static member function, which must be "
                               "called - write '&" + localOf(c->tag()) + "::" + name + "' for its "
                               "pointer to member");
            return functionAsValue(c->tag() + "::" + name, pos);
        }
    return nullptr;
}

// The placeholder is a `void` constant like a braced list's, told apart by its serial.
ExprPtr Parser::overloadPlaceholder(const std::vector<std::size_t> &set, const std::string &key,
                                    const Type *cls, std::size_t pos) {
    ExprPtr mark(new Num(++overloadSerial_));
    mark->setType(types_.get(Kind::Void));
    overloadArgs_.push_back(OverloadArg{ mark.get(), overloadSerial_, set, key, cls, pos });
    return mark;
}

const Parser::OverloadArg *Parser::overloadArgOf(const Expr &e) const {
    const Num *n = dynamic_cast<const Num *>(&e);
    if (n == nullptr || e.type() == nullptr || !e.type()->isVoid()) return nullptr;
    for (std::size_t i = 0; i < overloadArgs_.size(); i++)
        if (overloadArgs_[i].placeholder == &e && overloadArgs_[i].serial == n->value())
            return &overloadArgs_[i];
    return nullptr;
}

ExprPtr Parser::overloadArgumentFor(const Type *param, const OverloadArg &oa) {
    const Signature *f = pickByTarget(oa.set, oa.cls, param);
    if (f == nullptr) return nullptr;
    const OverloadArg mine = oa;
    for (std::size_t i = 0; i < overloadArgs_.size(); i++)
        if (overloadArgs_[i].placeholder == mine.placeholder) {
            overloadArgs_.erase(overloadArgs_.begin() + static_cast<long>(i));
            break;
        }
    ExprPtr made = mine.cls != nullptr ? memberFunctionAddress(mine.cls, *f, mine.key, mine.pos)
                                       : functionAddress(*f, mine.key);
    noteResolved(mine.placeholder->syntax(), made.get());     // the name was noted before the parameter chose
    return made;
}

void Parser::refuseOverloadArguments(const std::vector<ExprPtr> &args,
                                     const std::string &callee) const {
    for (std::size_t i = 0; i < args.size(); i++)
        if (const OverloadArg *oa = overloadArgOf(*args[i]))
            src_.fail(oa->pos, "'" + oa->key + "' names " + std::to_string(oa->set.size()) +
                               " functions, and choosing one by the parameter of '" + callee +
                               "' it is passed to is not supported yet on this road - initialise "
                               "a pointer of the type wanted and pass that");
}

// **The injected class name of a base**, which is how a derived class
// usually spells it: `Base::f(...)` for a `cc::Base`.
struct FindBase {
    static const Type *named(const Type *cls, const std::string &name) {
        if (cls == nullptr) return nullptr;
        const std::vector<Type::BaseSpec> &bs = cls->unqualified()->bases();
        for (std::size_t i = 0; i < bs.size(); i++) {
            if (bs[i].type->localName() == name ||
                bs[i].type->tag() == name) return bs[i].type;
            if (const Type *deeper = named(bs[i].type, name)) return deeper;
        }
        return nullptr;
    }
};

bool Parser::atUserDefinedLiteral() const {
    if (peek().kind == TokenKind::Num) return !peek().udSuffix.empty();
    for (std::size_t k = 0; peekAt(k).kind == TokenKind::Str; k++)
        if (!peekAt(k).udSuffix.empty()) return true;
    return false;
}

// A string literal's code units: bytes, UTF-16 units for `u`, code points for U and L.
static long long codeUnits(const std::string &text, char prefix, bool wide) {
    if (prefix != 'u' && prefix != 'U' && !wide) return static_cast<long long>(text.size());
    long long n = 0;
    for (std::size_t i = 0; i < text.size(); ) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        const int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
        n += prefix == 'u' && extra == 3 ? 2 : 1;
        i += extra + 1;
    }
    return n;
}

// **The literal is rewritten as the call [lex.ext] says it is**, into tokens past the end and read
// by `primary` - so the call is looked up, resolved and folded as one written out would be. Which
// call a number makes is [lex.ext]/3-4's: the cooked form, else the raw one or the template.
ExprPtr Parser::userDefinedLiteral(Program *program) {
    const Token lit = peek();
    const std::size_t pos = lit.pos;
    std::string suffix = lit.udSuffix;
    Token value = lit;
    value.udSuffix.clear();
    at_++;
    // [lex.ext]/8: adjacent strings are one literal, the suffix any of them carries the whole's.
    if (lit.kind == TokenKind::Str) {
        while (peek().kind == TokenKind::Str) {
            if (!peek().udSuffix.empty() && !suffix.empty() && peek().udSuffix != suffix)
                src_.fail(peek().pos, "adjacent string literals with different ud-suffixes '" +
                                      suffix + "' and '" + peek().udSuffix + "' - [lex.ext]/8");
            if (!peek().udSuffix.empty()) suffix = peek().udSuffix;
            if (peek().prefix != 0 && value.prefix != 0 && peek().prefix != value.prefix)
                src_.fail(peek().pos, "adjacent string literals with different "
                                      "encoding prefixes - [lex.string]/13");
            if (peek().prefix != 0) value.prefix = peek().prefix;
            value.wide = value.wide || peek().wide;
            value.text += peek().text;
            at_++;
        }
    }
    const std::size_t resume = at_;
    const bool number = !lit.spelling.empty();
    const std::size_t suffixPos = number ? pos + lit.spelling.size() : pos;
    const char *what = lit.kind == TokenKind::Str ? "string literal"
                     : !number ? "character constant"
                     : lit.isFloat ? "floating constant" : "integer constant";
    // [usrlit.suffix]/1 reserves a suffix with no `_` first; clang calls one at a literal invalid.
    if (suffix[0] != '_')
        src_.fail(suffixPos, "invalid suffix '" + suffix + "' on " + what + " - a ud-suffix "
                             "that does not begin with '_' is reserved, [usrlit.suffix]");
    const std::string name = "operator\"\" " + suffix;
    const std::string shown = "operator\"\"" + suffix;
    const std::string key = lookup_.qualifyForLookup(name, &sema::Lookup::hasFunctionNamed);
    const std::vector<std::size_t> *set = lookup_.overloadsOf(key);

    std::vector<Token> call;
    auto put = [&](TokenKind kind, const std::string &text) {
        Token t;
        t.kind = kind;
        t.text = text;
        t.pos = pos;
        call.push_back(t);
    };
    auto byName = [&]() {
        put(TokenKind::Keyword, "operator");
        put(TokenKind::Str, std::string());
        put(TokenKind::Ident, suffix);
        put(TokenKind::Punct, "(");
    };
    if (number) {
        bool cooked = false, raw = false;
        if (set != nullptr)
            for (std::size_t k = 0; k < set->size(); k++) {
                const Signature &f = lookup_.functions_[(*set)[k]];
                if (f.fromTemplate || f.params.size() != 1) continue;
                const Type *p = f.params[0]->unqualified();
                if (p->kind() == (lit.isFloat ? Kind::LongDouble : Kind::ULongLong)) cooked = true;
                if (p->isPointer() && p->pointee()->unqualified()->kind() == Kind::Char) raw = true;
            }
        const bool templ = isTemplateName(name);
        if (cooked) {
            // [lex.ext]/3-4: `n ULL` or `f L`, the literal's own value.
            if (lit.tooLarge)
                src_.fail(pos, "integer literal is too large to be represented in any integer "
                               "type - [lex.ext]/3 hands '" + shown + "' an unsigned long long");
            value.suffixU = value.suffixLL = !lit.isFloat;
            value.suffixL = true;
            value.suffixF = false;
            byName();
            call.push_back(value);
        } else if (raw && templ) {
            src_.fail(pos, "'" + shown + "' is both a raw literal operator and a literal "
                           "operator template, and [lex.ext]/3 asks for one of them");
        } else if (raw) {
            byName();
            Token str;
            str.kind = TokenKind::Str;
            str.text = lit.spelling;
            str.pos = pos;
            call.push_back(str);
        } else if (templ) {
            // `operator"" _t<'1', '2'>()`, its characters the literal's as written.
            put(TokenKind::Ident, name);
            put(TokenKind::Punct, "<");
            for (std::size_t k = 0; k < lit.spelling.size(); k++) {
                if (k > 0) put(TokenKind::Punct, ",");
                Token c;
                c.kind = TokenKind::Num;
                c.value = static_cast<signed char>(lit.spelling[k]);
                c.isChar = true;
                c.pos = pos;
                call.push_back(c);
            }
            put(TokenKind::Punct, ">");
            put(TokenKind::Punct, "(");
        } else {
            src_.fail(suffixPos, "no matching literal operator for call to '" + shown +
                                 "' with argument of type '" +
                                 (lit.isFloat ? "long double" : "unsigned long long") +
                                 "' or 'const char *', and no matching literal operator "
                                 "template - [lex.ext]/3");
        }
    } else {
        if (set == nullptr)
            src_.fail(pos, "no matching literal operator for call to '" + shown + "' with this " +
                           what + " - [lex.ext]/" + (lit.kind == TokenKind::Str ? "5" : "6"));
        byName();
        call.push_back(value);
        // [lex.ext]/5: a string's length in code units, its '\0' not counted, as a size_t.
        if (lit.kind == TokenKind::Str) {
            put(TokenKind::Punct, ",");
            Token len;
            len.kind = TokenKind::Num;
            len.value = codeUnits(value.text, value.prefix, value.wide);
            const Kind size = target_.sizeType();
            len.suffixU = true;
            len.suffixL = size == Kind::ULong || size == Kind::ULongLong;
            len.suffixLL = size == Kind::ULongLong;
            len.pos = pos;
            call.push_back(len);
        }
    }
    put(TokenKind::Punct, ")");
    put(TokenKind::End, std::string());

    const std::size_t start = tokens_.size();
    tokens_.insert(tokens_.end(), call.begin(), call.end());
    at_ = start;
    ExprPtr made = primary(program);
    at_ = resume;
    return made;
}

// [class.mfct.non-static]/3: inside a member function of the class or one derived from it, `PB::v` is
// `(*this).PB::v` - reaching a base's member past one of the same name, and `Base<T>::v` in a class template
// (1.27, 2026-10-21, review of 1.25, item 3: "needs an object here"). Null where no `this` has the member.
ExprPtr Parser::qualifiedMemberThroughThis(const Type *cls, const Member &m,
                                            const std::string &member, std::size_t pos) {
    const Local *self = lookup_.findLocal("this");
    const Type *mine = self != nullptr && self->type->isPointer() ? self->type->pointee() : nullptr;
    if (mine == nullptr || m.inVirtualBase != nullptr || m.ambiguous) return nullptr;
    if (mine->unqualified() != cls && accessibleBaseOffset(mine, cls) < 0) return nullptr;
    ExprPtr me(Var::local("this", self->offset));
    me->setType(self->type);
    ExprPtr obj(new Unary('*', std::move(me)));
    obj->setType(mine);
    if (mine->unqualified() != cls) obj = baseSubobject(std::move(obj), cls);
    checkAccessible(obj->type(), m, pos);
    const Type *objType = obj->type();
    ExprPtr acc(new MemberAccess(std::move(obj), member, m.offset, m.width, m.bitOffset));
    acc->setType(objType->isConst() && !m.type->isReference() && !m.isMutable
                     ? types_.withConst(m.type) : m.type);
    // Its record: the member at its offset in `this`'s class, the base's added, as an unqualified member's is.
    const int at = (mine->unqualified() == cls ? 0 : accessibleBaseOffset(mine, cls)) + m.offset;
    const Type *access = acc->type();
    return resolve(useReference(std::move(acc)), resolvedAs(Resolved::Member, access, member, at, 0, cls));
}

// **The syntax of a primary expression** (M2 step 2): a literal, `this`, or a name - qualified, a destructor's
// or an operator's - taken from the tokens it was read from. A parenthesised one keeps its inner node; a name
// that read an argument list is the callee of a call, `f(x)` being resolved here and not in postfix.
ExprPtr Parser::primary(Program *program) {
    const Token &t = peek();
    const std::size_t start = at_, pos = t.pos;
    const unsigned gen = argGen_;
    const std::size_t mark = syntaxTree_.size();
    // A named cast, typeid or a lambda is a form over what it read, as sizeof is; a va builtin a call of no function over the list.
    static const struct { const char *word; syntax::Kind kind; } kForms[] = {
        { "static_cast", syntax::Kind::Cast }, { "dynamic_cast", syntax::Kind::Cast },
        { "const_cast", syntax::Kind::Cast }, { "reinterpret_cast", syntax::Kind::Cast },
        { "typeid", syntax::Kind::Sizeof }, { "[", syntax::Kind::Lambda },
        { "__builtin_va_start", syntax::Kind::Call }, { "__builtin_va_arg", syntax::Kind::Call },
    };
    for (const auto &w : kForms)
        if (t.is(w.word)) {
            KeywordForm f;
            f.start = start;
            f.mark = syntaxTree_.size();
            f.e = primaryNode(program);
            return noteKeywordForm(w.kind, std::move(f));
        }
    ExprPtr r = primaryNode(program);
    if (!r || r->syntax().valid()) return r;
    const Token &first = tokens_[start];
    if (first.kind == TokenKind::Num) return noteNumber(std::move(r), first);
    if (first.kind == TokenKind::Str) return noteString(std::move(r), first, start + 1 >= tokens_.size() || tokens_[start + 1].kind != TokenKind::Str);
    if (first.is("this")) return note(std::move(r), syntax::Kind::This, "this", pos);
    // `true`, `false` and `nullptr`, the literals spelt as words (M2.12h: an initialiser of one was a `var` with no part).
    if (first.is("true") || first.is("false") || first.is("nullptr"))
        return note(std::move(r), syntax::Kind::WordLit, first.text, pos);
    std::size_t k = start;
    if (tokens_[k].is("typename")) k++;      // `typename X<T>::type(t)`: the hint dropped, as primaryNode drops it (M3b.2)
    std::string name;
    while (k < at_) {
        const Token &w = tokens_[k];
        if (w.kind == TokenKind::Ident || w.is("::") || w.is("~")) { name += tokens_[k++].text; continue; }
        if (w.is("operator")) { name += tokens_[k++].text; k = operatorSpelled(k, name); continue; }
        // A template-id's argument list is part of the name: `Box<int>(n)` and `B::twice<int>(2)` are calls of it.
        const std::size_t past = w.is("<") && !name.empty() && tokens_[k - 1].kind == TokenKind::Ident ? templateArgsEnd(k) : 0;
        if (past == 0) break;
        for (; k < past; k++) name += tokens_[k].text;
    }
    if (name.empty()) return r;     // a lambda, a cast, a keyword's own form: not recorded yet
    // [temp.dep]/1 in a read: a name in a dependent scope - `T::f`, or one templateIdMember found in `B<T>` - and below, an
    // unqualified callee with a type-dependent argument (M8rev M7).
    const std::size_t head = tokens_[start].is("typename") ? start + 1 : start;
    const bool scoped = dependentScopeEnd_ == at_ ||
                        (head + 1 < k && tokens_[head + 1].is("::") && boundTypeParams_.count(tokens_[head].text) != 0);
    if (k < at_ && tokens_[k].is("(") && (argGen_ != gen || dynamic_cast<const Call *>(r.get()) != nullptr)) {
        // A dependent explicit-argument call's written list (noteExplicitArgs), placed where templateCall places what it resolves.
        auto written = explicitAt_.end();
        for (std::size_t j = start; patternBody_ && argGen_ != gen && j < k && written == explicitAt_.end(); j++)
            if (tokens_[j].is("<")) {
                written = explicitAt_.find(j);
                if (written == explicitAt_.end()) break;
            }
        const std::size_t namedAt = written != explicitAt_.end() ? tokens_[written->first - 1].pos : pos;
        std::vector<syntax::NodeId> call(1, syntaxTree_.add(syntax::Kind::Name, name, namedAt));
        if (written != explicitAt_.end()) explicitArgs_[call[0].v] = written->second;
        noteCallee(call[0], r.get());
        const bool unqualified = argGen_ != gen && argsDependent_ && name.find("::") == std::string::npos;
        markReadName(call[0], r ? r->type() : nullptr, tokens_[start].is("typename"), scoped || unqualified);
        if (unqualified && patternBody_) noteDefinitionLookup(call[0], name, head);
        // A member type's slot, if bound to one - a dependent-name callee's, or a dependent type's the read resolved nothing to.
        const bool typeOnly = argGen_ != gen && name.find_first_of(":<") == std::string::npos && resolutions_.count(call[0].v) == 0 &&
                              r && r->type() != nullptr && dependentOperand(r->type());
        const bool qualified = argGen_ != gen && argsDependent_ && name.find("::") != std::string::npos && name.find('<') == std::string::npos;
        // R5 (m8r5e74): `pair<T1, T2>(a, b)`, a class template-id's temporary over the parameters - its class, for the binding.
        const bool classId = patternBody_ && argGen_ != gen && name.find('<') != std::string::npos && name[name.size() - 1] == '>' && r &&
                             r->type() != nullptr && r->type()->isStructOrUnion() && dependentType(r->type()) && isClassTemplate(name.substr(0, name.find('<')));
        if (classId) templateIdCallees_[call[0].v] = r->type();
        const auto waited = patternBody_ && argGen_ != gen ? waitedScope_.find(k - 1) : waitedScope_.end();
        const bool scopedType = waited != waitedScope_.end() && tokens_[start].is("typename");     // cx-m87aq: `typename Tag<It>::type(t)`
        if ((unqualified || typeOnly || qualified || classId || scopedType) && patternBody_) logFrame('T', nullptr, 0, frameSize_, static_cast<int>(call[0].v));
        if (patternBody_ && qualified) noteQualifiedLookup(call[0], name);     // m8r5e54: its 'T' too, `std::f(a, less)`'s copies
        if (waited != waitedScope_.end()) scopedCallees_[call[0].v] = waited->second;
        if (argGen_ != gen) call.insert(call.end(), callArgs_.begin(), callArgs_.end());
        r = note(std::move(r), syntax::Kind::Call, "", written != explicitAt_.end() ? namedAt : tokens_[k].pos, call);
        if (patternBody_ && unqualified) logFrame('I', nullptr, 0, frameSize_, static_cast<int>(syn(r).v));
        return r;
    }
    // `T{a, b}`: a call `{}` of the class, its parts the list's values - only where no value is itself a braced list.
    if (k < at_ && tokens_[k].is("{") && temporaryOf(r.get()).what == Resolved::Temporary && flatBraces(k)) {
        std::vector<syntax::NodeId> call(1, syntaxTree_.add(syntax::Kind::Name, name, pos));
        noteCallee(call[0], r.get());
        const std::vector<syntax::NodeId> values = syntaxTree_.adopt(mark, tokens_[k].pos, tokens_[at_ - 1].pos);
        call.insert(call.end(), values.begin(), values.end());
        return note(std::move(r), syntax::Kind::Call, "{}", tokens_[k].pos, call);
    }
    // `T({a, b})`, the braces the initializer_list constructor's (classTemporary): the call `{}` that `T{a, b}` is.
    if (k + 1 < at_ && tokens_[k].is("(") && tokens_[k + 1].is("{") && tokens_[at_ - 1].is(")") &&
        temporaryOf(r.get()).what == Resolved::Temporary) {
        std::vector<syntax::NodeId> call(1, syntaxTree_.add(syntax::Kind::Name, name, pos));
        noteCallee(call[0], r.get());
        const std::vector<syntax::NodeId> values = syntaxTree_.adopt(mark, tokens_[k + 1].pos, tokens_[at_ - 2].pos);
        call.insert(call.end(), values.begin(), values.end());
        return note(std::move(r), syntax::Kind::Call, "{}", tokens_[k + 1].pos, call);
    }
    r = note(std::move(r), syntax::Kind::Name, name, pos);
    // cx-m87m: `B::k`, `B<N>::k`, `Self::k`: the enumerator found through the class, [temp.dep.constexpr]/2 as the plain name's is
    const auto found = patternBody_ && !pendingConstant_.empty() && name.find("::") != std::string::npos ? resolutions_.find(syn(r).v) : resolutions_.end();
    const bool through = found != resolutions_.end() && found->second.what == Resolved::Enumerator;
    if (through) qualifiedConstants_[syn(r).v] = pendingConstant_;
    pendingConstant_.clear();
    markReadName(syn(r), r ? r->type() : nullptr, tokens_[start].is("typename"), scoped, through || valueDependentName(name));
    if (valueDependentName(name) && lookup_.findLocal(name) == nullptr && lookup_.blockEnum(name) != nullptr) blockConstants_.insert(syn(r).v);
    const EnumConst *const blockOwn = patternBody_ && lookup_.findLocal(name) == nullptr ? lookup_.blockEnum(name) : nullptr;
    if (blockOwn != nullptr && blockOwn->init != 0) blockValues_[syn(r).v] = std::make_pair(blockOwn->init, blockOwn->past);
    if (blockOwn == nullptr && patternBody_ && pendingBlock_.first != 0 && name.find("::") != std::string::npos) blockValues_[syn(r).v] = pendingBlock_;
    pendingBlock_.first = 0;
    // cx-m87cl: in a lambda, its function's `const int k = sizeof(T);` is that initialiser under the binding; one of another type is lost
    const Local *const outer = patternBody_ ? lookup_.findLocal(name) : nullptr;
    if (outer != nullptr && outer->constantOnly && (outer->init != 0 || dependentType(outer->type))) {
        if (outer->type->unqualified() == types_.get(Kind::Int)) blockValues_[syn(r).v] = std::make_pair(outer->init, 0LL);
        else standInLost_ = true;
    }
    if (patternBody_ && dependentScopeEnd_ == at_ && pendingScoped_.first != nullptr && syn(r).valid()) scopedStatics_[syn(r).v] = pendingScoped_;
    const auto waited = patternBody_ && k < tokens_.size() && tokens_[k].is("(") ? waitedScope_.find(k - 1) : waitedScope_.end();
    if (waited != waitedScope_.end() && syn(r).valid()) scopedCallees_[syn(r).v] = waited->second;     // the postfix call's callee
    const auto valued = patternBody_ && waited == waitedScope_.end() && syn(r).valid() && scopedStatics_.count(syn(r).v) == 0 ? waitedScope_.find(k - 1)
                                                                                                                              : waitedScope_.end();
    if (valued != waitedScope_.end() && k - 1 == at_ - 1) scopedStatics_[syn(r).v] = valued->second;     // `T::e` over a type parameter
    pendingScoped_.first = nullptr;
    return r;
}

// [temp.dep.constexpr]/2 in a read: a non-type parameter, or a const local or an enumerator made from one (M8rev L2).
bool Parser::valueDependentName(const std::string &name) const {
    if (!patternBody_) return false;
    if (const Local *l = lookup_.findLocal(name)) return l->valueDependent;
    const EnumConst *e = lookup_.findEnum(name);
    return e != nullptr && e->valueDependent;
}

// M8.1 row 5: a name in a template body read at its declaration whose meaning waits for the arguments is marked so.
void Parser::markReadName(syntax::NodeId id, const Type *t, bool typenameWritten, bool dependentName, bool valueDependent) {
    if (!patternBody_ || !id.valid()) return;
    syntaxTree_.mark(id, static_cast<std::uint8_t>((t != nullptr && dependentOperand(t) ? syntax::TypeDependent : 0) |
                                                   (typenameWritten ? syntax::Typename : 0) |
                                                   (dependentName ? syntax::DependentName : 0) |
                                                   (valueDependent ? syntax::ValueDependent : 0)));
}

// [temp.dep.candidate]: an unqualified dependent-name callee keeps what unqualified lookup finds at the definition - a
// member, or the functions and the template of the name - and ADL from both contexts is the instantiation's (M8rev M7).
void Parser::noteDefinitionLookup(syntax::NodeId callee, const std::string &written, std::size_t at) {
    const std::string name = written.substr(0, written.find('<'));
    const Type *owner = currentClass_ != nullptr ? lookup_.findMemberOwner(currentClass_, name) : nullptr;
    const std::string key = owner != nullptr ? owner->tag() + "::" + name
                                             : lookup_.qualifyForLookup(name, &sema::Lookup::hasFunctionNamed);
    std::vector<std::string> *kept = owner == nullptr && !isTemplateName(name) && name == written ? &definitionFound_[at] : nullptr;
    if (kept != nullptr) kept->clear();
    const std::vector<std::size_t> *set = lookup_.overloadsOf(key);
    if (owner != nullptr && set != nullptr && !set->empty()) syntaxTree_.mark(callee, syntax::FoundMember);     // the read's layer forgets them
    if (set != nullptr)
        for (std::size_t i : *set) {
            const Signature &f = lookup_.functions_[i];
            if (kept != nullptr) kept->push_back(f.symbol);
            if (f.fromTemplate) continue;       // a specialization made earlier: the template is the candidate
            std::string spelling = (owner != nullptr ? "member " + name : f.name) + "(";
            for (std::size_t j = 0; j < f.params.size(); j++) spelling += (j != 0 ? ", " : "") + f.params[j]->describe();
            spelling += f.variadic ? (f.params.empty() ? "...)" : ", ...)") : ")";
            syntaxTree_.noteFound(callee, spelling, f.symbol);
        }
    // cx-m87q: a block's declaration of the name hides the templates ([basic.scope.hiding]): a symbol no table holds, left to the replay
    if (owner == nullptr && isTemplateName(name) && blockFunction(name) != nullptr) syntaxTree_.noteFound(callee, "block " + name, "block " + name);
    if (owner == nullptr && isTemplateName(name)) syntaxTree_.noteFound(callee, "template " + name, std::string());
}

// [basic.lookup.qual]: what a qualified callee names at the definition - no ADL is added at the instantiation ([temp.dep.candidate]).
void Parser::noteQualifiedLookup(syntax::NodeId callee, const std::string &written) {
    const std::string name = written.compare(0, 2, "::") == 0 ? written.substr(2) : written;
    const std::string key = lookup_.qualifyForLookup(name, &sema::Lookup::hasFunctionNamed);
    QualifiedFound &kept = qualifiedFound_[callee.v];
    kept.viaUsing = key != name && (key.size() < name.size() + 2 || key.compare(key.size() - name.size() - 2, std::string::npos, "::" + name) != 0);
    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key)) kept.functions = *set;
}

// The operator a name spells after `operator`, from token k - `+`, `()`, `[]` - added to `name`; the token after it.
std::size_t Parser::operatorSpelled(std::size_t k, std::string &name) const {
    if (k + 1 < at_ && ((tokens_[k].is("(") && tokens_[k + 1].is(")")) || (tokens_[k].is("[") && tokens_[k + 1].is("]")))) {
        name += tokens_[k].text + tokens_[k + 1].text;
        return k + 2;
    }
    // [over.literal]/1: a literal operator, `"" _km` or `""_km`, named as operatorName names it.
    if (k < at_ && tokens_[k].kind == TokenKind::Str) {
        const std::string &suffix = tokens_[k++].udSuffix;
        if (!suffix.empty()) name += "\"\" " + suffix;
        else if (k < at_ && tokens_[k].kind == TokenKind::Ident) name += "\"\" " + tokens_[k++].text;
        return k;
    }
    if (k < at_ && tokens_[k].kind == TokenKind::Punct && !tokens_[k].is("(")) name += tokens_[k++].text;
    return k;
}

// Whether the braced list whose `{` is token k, read to at_, holds no `{` of its own but an empty `{}`: a node a value.
bool Parser::flatBraces(std::size_t k) const {
    if (!tokens_[at_ - 1].is("}")) return false;
    // A `{` inside a value's parentheses, or after the type name of a value `T{..}`, is that value's own; any other nests.
    int depth = 0;
    for (std::size_t i = k + 1; i + 1 < at_; i++) {
        const Token &w = tokens_[i], &before = tokens_[i - 1];
        if (w.is("...")) return false;
        if (w.is("{") && depth == 0 && before.kind != TokenKind::Ident && !before.is(">") && !tokens_[i + 1].is("}")) return false;
        if (w.is("(") || w.is("[") || w.is("{")) depth++;
        else if (w.is(")") || w.is("]") || w.is("}")) depth--;
    }
    return true;
}

// The token after the `>` closing the argument list whose `<` is token k, read before at_; 0 where none closes there.
std::size_t Parser::templateArgsEnd(std::size_t k) const {
    int angles = 0, parens = 0;
    for (; k < at_; k++) {
        const Token &w = tokens_[k];
        if (w.is("(") || w.is("[") || w.is("{")) parens++;
        else if (w.is(")") || w.is("]") || w.is("}")) { if (--parens < 0) return 0; }
        else if (parens == 0 && w.is("<")) angles++;
        else if (parens == 0 && (w.is(">") || w.is(">>"))) {
            angles -= w.is(">>") ? 2 : 1;
            if (angles == 0) return k + 1;
            if (angles < 0) return 0;     // a `>>` split with a list around this one: not this name's alone
        }
    }
    return 0;
}

ExprPtr Parser::primaryNode(Program *program) {
    // **`typename X<T>::type()` makes a temporary** - [temp.res]/3 says the name is a type,
    // and the body replays with T bound, so the hint is dropped here as in a declaration.
    if (peek().is("typename")) {
        const std::size_t pos = peek().pos;
        at_++;
        if (!(peek().kind == TokenKind::Ident || peek().is("::")))
            src_.fail(pos, "'typename' introduces a qualified type name, and this is not one");
    }
    if (peek().is("typeid")) {
        std::size_t pos = peek().pos;
        at_++;
        return typeidExpression(pos);
    }
    if (peek().is("static_cast")) {
        std::size_t pos = peek().pos;
        at_++;
        return staticCast(pos);
    }

    if (peek().is("const_cast")) {
        std::size_t pos = peek().pos;
        at_++;
        return constCast(pos);
    }

    if (peek().is("reinterpret_cast")) {
        std::size_t pos = peek().pos;
        at_++;
        return reinterpretCast(pos);
    }

    // **`dynamic_cast` asks what an object really is**, which the type_info
    // beside its vtable answers - see emitClassTypeInfo.
    if (peek().is("dynamic_cast")) {
        const std::size_t pos = peek().pos;
        at_++;
        return dynamicCast(pos);
    }

    // **`nullptr` is a zero that knows it is not an integer.** At the machine it is
    // a pointer-sized 0 and the backends hear nothing about it; what the type buys
    // is `f(int)` losing to `f(char *)`, and `int n = nullptr;` being refused.
    if (peek().is("nullptr")) {
        at_++;
        ExprPtr n(new Num(static_cast<long long>(0)));
        n->setType(types_.get(Kind::NullPtr));
        return n;
    }

    if (peek().is("true") || peek().is("false")) {
        bool value = peek().is("true");
        at_++;
        ExprPtr n(new Num(static_cast<long long>(value ? 1 : 0)));
        n->setType(types_.get(Kind::Bool));
        return n;
    }

    // `this` is the hidden first parameter, read back. It is a pointer and not
    // a reference, which is C++'s own choice and the reason `->` is written so
    // often inside a member function.
    if (peek().is("this")) {
        std::size_t pos = peek().pos;
        at_++;
        // **Inside a lambda that captured it, `this` is the enclosing
        // object's** - [expr.prim.lambda]. The closure's own `this` is not
        // what the reader wrote and is of no use to them.
        if (ExprPtr held = capturedThisPointer()) {
            const Type *heldType = held->type();
            return resolve(std::move(held), resolvedAs(Resolved::This, heldType));
        }
        if (currentClass_ == nullptr)
            src_.fail(pos, "'this' is only inside a member function, and this "
                           "is not one");
        // [class.static]/1: a static member function has no `this`.
        if (inStaticMember_)
            src_.fail(pos, "'this' is not available in a static member "
                           "function - it is not called on an object, so there "
                           "is none to point at");
        const Local *slot = lookup_.findLocal("this");
        ExprPtr v(Var::local("this", slot != nullptr ? slot->offset : thisOffset_));
        v->setType(slot != nullptr ? slot->type
                                   : types_.pointerTo(currentClass_));
        const Type *selfType = v->type();
        return resolve(std::move(v), resolvedAs(Resolved::This, selfType));
    }

    // **`operator+(a, b)` written out.**
    if (peek().is("[")) return lambdaExpression();

    if (peek().is("operator")) {
        std::size_t opos = peek().pos;
        const std::string name = operatorName();
        if (!consume("("))
            src_.fail(peek().pos, "'" + name + "' is a function here, and a "
                                  "call needs its arguments");
        std::vector<ExprPtr> args;
        parseArguments(args);
        const Signature &sig = resolveOverloadBraced(name, args, opos);
        applyDefaults(sig, args, opos);
        return completeCall(name, sig.symbol, nullptr, sig.returns, sig.params,
                            sig.variadic, opos, std::move(args));
    }

    if (peek().kind == TokenKind::Keyword) {
        if (const char *pending = notYetSupported(peek().text))
            src_.fail(peek().pos, std::string("'") + pending +
                                  "' is not supported yet");
        if (const char *here = implementedElsewhere(peek().text))
            src_.fail(peek().pos, std::string("'") + here + "' is implemented, "
                                  "but it does not begin an expression");
    }

    // A template named in an expression.
    if (peek().kind == TokenKind::Ident && isTemplateName(peek().text)) {
        // **Class scope before namespace scope** - [basic.lookup.unqual]/8, R1's rule for a name, here for a *call*.
        // A data member hides one too - `vector[0]` in a class with a member `vector` - unless a `<` follows.
        // In a lambda the class is the one the lambda was written in, [expr.prim.lambda]/7 (M1, `decay(...)`).
        auto memberOf = [&](const Type *cls) {
            return cls != nullptr &&
                   ((peekAt(1).is("(") &&
                     (lookup_.findMemberOwner(cls, peek().text) != nullptr ||
                      memberTemplateOwner(cls, peek().text) != nullptr)) ||
                    (!peekAt(1).is("<") && (cls->findMember(peek().text) != nullptr ||
                                            cls->findStaticMember(peek().text) != nullptr)));
        };
        const bool memberFirst = memberOf(currentClass_) || memberOf(lambdaScope());
        if (!memberFirst && !(peekAt(1).is("(") &&
                              (blockFunction(peek().text) != nullptr || tmpl_.functionHidesTemplates(peek().text))))
            return templateCall(program);
    }

    if (peek().is("__builtin_va_start")) {
        std::size_t pos = peek().pos;
        at_++;

        if (!variadicBody_)
            src_.fail(pos, "va_start is only allowed in a function declared "
                           "with '...'");
        expect("(");

        ExprPtr list = decay(assign());
        expect(")");
        if (!list->type()->isPointer())
            src_.fail(pos, "va_start needs a va_list");
        ExprPtr n(new VaStart(std::move(list)));
        n->setType(types_.voidType());
        return n;
    }

    if (peek().is("__builtin_va_arg")) {
        std::size_t pos = peek().pos;
        at_++;
        // Any function may read a va_list it was handed - vprintf is that - and only va_start
        // needs the variadic frame (C 7.15.1): every code generator's va_arg reads the list alone.
        expect("(");
        ExprPtr list = decay(assign());
        if (!list->type()->isPointer())
            src_.fail(pos, "va_arg needs a va_list");
        expect(",");
        StorageClass sc;
        const Type *want = specifiers(&sc);
        want = declarator(want, true).type;
        expect(")");

        if (!want->isComplete())
            src_.fail(pos, "va_arg needs a complete type");

        const char *promotes = nullptr;
        switch (want->kind()) {
        case Kind::Char: case Kind::SChar: case Kind::UChar:
        case Kind::Short: case Kind::UShort: case Kind::WChar: promotes = "int"; break;
        case Kind::Char16:                   promotes = "int"; break;
        case Kind::Char32:                   promotes = "unsigned int"; break;
        case Kind::Float:                    promotes = "double"; break;
        default: break;
        }
        if (promotes != nullptr)
            src_.fail(pos, "'" + want->describe() + "' is promoted before it "
                           "reaches a variadic function, so va_arg cannot ask "
                           "for it - ask for '" + promotes + "'");

        if (want->isStructOrUnion() || want->isArray())
            src_.fail(pos, "va_arg of an aggregate is not supported yet");

        ExprPtr n(new VaArg(std::move(list)));
        n->setType(want);
        return n;
    }

    if (peek().is("(")) {
        const Nesting deep(this, peek().pos, "parenthesised expression");
        at_++;
        // Inside parentheses a `>` is an operator again, which is exactly why
        // C++ makes a comparison in a template argument need them.
        const bool wasInArgs = inTemplateArgs_;
        inTemplateArgs_ = false;
        ExprPtr e = expr();
        inTemplateArgs_ = wasInArgs;
        expect(")");
        return e;
    }

    if (atUserDefinedLiteral()) return userDefinedLiteral(program);

    if (peek().kind == TokenKind::Str) {
        std::vector<Token> pieces;
        while (peek().kind == TokenKind::Str) pieces.push_back(tokens_[at_++]);
        return stringLiteral(program, pieces);
    }

    if (peek().kind == TokenKind::Num && peek().isFloat) {
        const Token &t = peek();
        // **A `long double` this compiler cannot spell the same way on every machine
        // is refused.** A constant is carried as a double, and the digits answer
        // whether it is exactly one; approximating per build host is not on offer.
        if (t.suffixL && !t.exactInDouble &&
            target_.sizeOf(Kind::LongDouble) > target_.sizeOf(Kind::Double))
            src_.fail(t.pos, "this 'long double' literal needs more precision "
                             "than a double holds, and a double is what this "
                             "compiler carries a floating constant in, so "
                             "that every build machine reads the same "
                             "number. It is refused rather than "
                             "approximated: write it as a 'double', or as a "
                             "hexadecimal float once those arrive");
        at_++;
        return typedAs(make_owned<Num>(t.dvalue), literalType(t));
    }

    if (peek().kind == TokenKind::Num) {
        const Token &t = peek();
        at_++;
        return typedAs(make_owned<Num>(t.value), literalType(t));
    }

    // The qualified shapes an expression can open with, each told from the next by
    // what the chain reaches: `Counter::total` a static member, `N::f` a namespace,
    // `N::S(4)` a temporary, and `int()` or `int(x)` a fundamental type as one.
    if (const Type *to = simpleTypeKeyword()) {
        const std::size_t tpos = peek().pos;
        const std::string word = peek().text;
        at_++;
        if (simpleTypeKeyword() != nullptr)
            src_.fail(tpos, "'" + word + " " + peek().text + "(...)' is not a "
                            "functional cast - [expr.type.conv] takes one "
                            "type name, so write '(" + word + " " +
                            peek().text + ")x', or a typedef of the type");
        if (peek().is("{")) return bracedValueInit(to, tpos);
        if (!peek().is("("))
            src_.fail(tpos, "'" + word + "' is a type, and in an expression a "
                            "type needs '(' or '{' after it - '" + word + "(x)' "
                            "converts x, '" + word + "()' and '" + word + "{}' "
                            "are its zero");
        return functionalCast(to, tpos);
    }

    // unqualified `S(4)` is caught further down, where the name is already in
    // hand; a qualified one has to be recognised before either '::' branch
    // takes it, since to them it is a name followed by a call.
    if (const std::size_t typeEnd = qualifiedTypeEnd()) {
        if (peekAt(typeEnd).is("<")) {
            std::string q = peek().text;
            for (std::size_t k = 1; k + 1 <= typeEnd - 1; k += 2)
                q += "::" + peekAt(k + 1).text;
            std::map<std::string, TemplateDecl>::const_iterator td =
                findTemplate(q);
            const std::size_t after = qualifiedTypeEndPastArgs();
            if (td != tmpl_.templates_.end() && td->second.isClass && after != 0 &&
                peekAt(after).is("::")) {
                const std::size_t qpos = peek().pos;
                at_ += typeEnd;                      // to the `<`
                const Type *cls = tmpl_.instantiateClass(td->second, qpos);
                if (cls != nullptr && cls->isStructOrUnion() &&
                    peek().is("::")) {
                    at_++;
                    return templateIdMember(cls, qpos);
                }
            }
        }
        // `N::S{1, 2}` - the same temporary, list-initialised.
        if (peekAt(typeEnd).is("{")) {
            const Type *named = qualifiedTypeAt(typeEnd);
            if (named != nullptr) {
                const std::size_t qpos = peek().pos;
                at_ += typeEnd;
                return listTemporary(named, qpos);
            }
        }
        if (peekAt(typeEnd).is("(")) {
            const Type *named = qualifiedTypeAt(typeEnd);
            const std::size_t qpos = peek().pos;
            if (named != nullptr && named->isStructOrUnion()) {
                at_ += typeEnd + 1;                 // the name and the '('
                return classTemporary(named, qpos);
            }
            // **`S::T(3)` - [expr.type.conv] through a member typedef**, as `T(3)` is unqualified.
            if (named != nullptr) {
                at_ += typeEnd;
                return functionalCast(named, qpos);
            }
        }
    }

    // **`::f()`, `::g`, `::n::f()` - looked up from the global namespace**, [namespace.qual]: no enclosing
    // namespace, using-directive, local or argument's namespace is asked. The arguments are read first, so
    // the absolute mode covers the resolution and nothing in them (M1 L11). A class or template is refused.
    if (ExprPtr e = enumeratorThroughEnum()) return e;
    if (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
        const std::size_t qpos = peek().pos;
        std::size_t k = 1;
        std::string scope;
        while (peekAt(k).kind == TokenKind::Ident && peekAt(k + 1).is("::") &&
               lookup_.namespaces_.count(scope.empty() ? peekAt(k).text : scope + "::" + peekAt(k).text)) {
            scope = scope.empty() ? peekAt(k).text : scope + "::" + peekAt(k).text;
            k += 2;
        }
        const Token &last = peekAt(k);
        const std::string full = scope.empty() ? last.text : scope + "::" + last.text;
        const bool plain = last.kind == TokenKind::Ident && !peekAt(k + 1).is("::") &&
                           !peekAt(k + 1).is("<") && !isTemplateName(full, true) &&
                           lookup_.findGlobalTypedef(full) == nullptr;
        if (plain) {
            at_ += k + 1;
            if (consume("(")) {
                std::vector<ExprPtr> args;
                parseArguments(args);
                Signature sig;
                {
                    const bool was = absoluteLookup_;
                    absoluteLookup_ = true;
                    if (lookup_.overloadsOf(full) == nullptr)
                        src_.failLookup(qpos, "'::" + full + "' was not declared in the global namespace", patternBody_);
                    sig = resolveOverloadBraced(full, args, qpos);
                    absoluteLookup_ = was;
                }
                applyDefaults(sig, args, qpos);
                return completeCall(full, sig.symbol, nullptr, sig.returns, sig.params, sig.variadic,
                                    qpos, std::move(args), !sig.owner.empty());
            }
            const bool was = absoluteLookup_;
            absoluteLookup_ = true;
            ExprPtr v = globalRef(full);
            if (v == nullptr)
                if (const EnumConst *e = lookup_.findEnum(full)) v = enumeratorValue(*e);
            if (v == nullptr) v = functionAsValue(full, qpos);
            absoluteLookup_ = was;
            if (v == nullptr) src_.failLookup(qpos, "'::" + full + "' was not declared in the global namespace", patternBody_);
            return v;
        }
        // `::S(x)`, `::S{x}` - a temporary of a class (or a cast to a type) found from the global namespace.
        const Type *named = last.kind == TokenKind::Ident && !peekAt(k + 1).is("::") ? lookup_.findGlobalTypedef(full) : nullptr;
        if (named != nullptr && (peekAt(k + 1).is("(") || peekAt(k + 1).is("{"))) {
            at_ += k + 1;
            if (peek().is("{")) return listTemporary(named, qpos);
            if (named->isStructOrUnion()) { at_++; return classTemporary(named, qpos); }
            return functionalCast(named, qpos);
        }
        // `::S::k` - a static data member of a class found from the global namespace, one level deep.
        const Type *cls = last.kind == TokenKind::Ident && peekAt(k + 1).is("::") && peekAt(k + 2).kind == TokenKind::Ident &&
                          !peekAt(k + 3).is("::") && !peekAt(k + 3).is("(") && !peekAt(k + 3).is("<")
                        ? lookup_.findGlobalTypedef(full) : nullptr;
        if (cls != nullptr && cls->isStructOrUnion())
            if (const Type::StaticMember *m = cls->findStaticMember(peekAt(k + 2).text)) {
                at_ += k + 3;
                return staticMemberRef(cls, *m, cls->tag(), qpos);
            }
    }
    if (peek().is("::"))
        src_.fail(peek().pos, "a class or a template named with '::' alone is not "
                              "supported yet in an expression - a function, a variable "
                              "and an enumerator are, and as a type '::Lexer *p;' works");

    // ...and `N::S::n` is not this: the chain reaches a *class*, and what follows a
    // class is a member, which the branch below already knows how to find. Asked
    // before the namespace is eaten, since eating it loses the start of the name.
    if (peek().kind == TokenKind::Ident && peekAt(1).is("::") &&
        !lookup_.namespaceNamed(peek().text).empty() &&
        // **...unless what follows the type is a `(`**, which makes it a
        // temporary rather than the qualifier of a member: `std::vector<T>()`
        // belongs to this branch, `std::vector<T>::size_type` does not.
        (qualifiedTypeEnd() == 0 ||
         peekAt(qualifiedTypeEndPastArgs()).is("(") ||
         peekAt(qualifiedTypeEndPastArgs()).is("{"))) {
        const std::size_t qpos = peek().pos;
        std::string scope = lookup_.namespaceNamed(peek().text);
        at_ += 2;
        while (peek().kind == TokenKind::Ident && peekAt(1).is("::") &&
               lookup_.namespaces_.find(scope + "::" + peek().text) != lookup_.namespaces_.end()) {
            scope += "::" + peek().text;
            at_ += 2;
        }
        // **`std::copy(a, b, c)` - a function template named qualified.**
        if (peek().kind == TokenKind::Ident && isTemplateName(peek().text, true))
            return templateCall(program, scope);

        std::string full = scope + "::" + expectIdent("a name");
        // **A member of N's unnamed namespace is reached as `N::x`** -
        // [namespace.unnamed]/1 puts a using-directive for it in N, which a
        // qualified lookup honours: what N itself lacks is asked of it.
        {
            const std::string inner = scope + "::_GLOBAL__N_1::" + full.substr(scope.size() + 2);
            if (lookup_.overloadsOf(full) == nullptr && lookup_.findGlobalToUpdate(full) == nullptr &&
                lookup_.findEnum(full) == nullptr && lookup_.namespaces_.count(scope + "::_GLOBAL__N_1") &&
                (lookup_.overloadsOf(inner) != nullptr || lookup_.findGlobalToUpdate(inner) != nullptr ||
                 lookup_.findEnum(inner) != nullptr))
                full = inner;
        }
        if (consume("(")) {
            std::vector<ExprPtr> args;
            parseArguments(args);
            const Signature &sig = resolveOverloadBraced(full, args, qpos);
            applyDefaults(sig, args, qpos);
            return completeCall(full, sig.symbol, nullptr, sig.returns,
                                sig.params, sig.variadic, qpos, std::move(args),
                                !sig.owner.empty());
        }
        if (ExprPtr v = objectRef(full)) return v;
        if (const EnumConst *e = lookup_.findEnum(full)) {
            return enumeratorValue(*e);
        }
        // `take(N::nl)` - the function itself, written qualified and not called.
        if (ExprPtr f = functionAsValue(full, qpos)) return f;
        src_.failLookup(qpos, "'" + full + "' was not declared in '" + scope + "'", patternBody_);
    }

    if (peek().kind == TokenKind::Ident && peekAt(1).is("::") &&
        peekAt(2).kind == TokenKind::Ident) {
        // The longest prefix that names a class and has such a member wins, so
        // that `Outer::Inner::shared` finds Inner's rather than stopping at
        // Outer.
        std::string q = peek().text;
        const Type *owner = nullptr;
        std::string member;
        std::size_t consumed = 0;
        for (std::size_t k = 1; peekAt(k).is("::") &&
                                peekAt(k + 1).kind == TokenKind::Ident; k += 2) {
            const std::string component = peekAt(k + 1).text;
            if (const Type *cls = lookup_.findTypedef(q))
                if (cls->isStructOrUnion() &&
                    cls->findStaticMember(component) != nullptr) {
                    owner = cls;
                    member = component;
                    consumed = k + 2;
                }
            q += "::" + component;
        }
        if (owner != nullptr) {
            const std::size_t qpos = peek().pos;
            at_ += consumed;
            return staticMemberRef(owner, *owner->findStaticMember(member),
                                   owner->tag(), qpos);
        }

        // **`C::StepBase` - an enumerator named through its class**, which is
        // the same walk one step over: the longest prefix that names a class
        // and has an enumerator of that name.
        std::string e = peek().text;
        const EnumConst *found = nullptr;
        std::size_t took = 0;
        for (std::size_t k = 1; peekAt(k).is("::") &&
                                peekAt(k + 1).kind == TokenKind::Ident; k += 2) {
            const std::string component = peekAt(k + 1).text;
            if (const Type *cls = lookup_.findTypedef(e))
                if (cls->isStructOrUnion())
                    if (const EnumConst *c = lookup_.enumInClass(cls, component)) {
                        found = c;
                        took = k + 2;
                    }
            e += "::" + component;
        }
        if (found != nullptr) {
            at_ += took;
            return enumeratorValue(*found);
        }
        if (unevaluated_ > 0)
            if (ExprPtr m = unevaluatedMember()) return m;
    }

    // **`S::f(...)` or `S::f<T>(...)` where f is a member function template**: static, or reached
    // through `*this` from a member of S or of a class derived from it.
    if (peek().kind == TokenKind::Ident && peekAt(1).is("::")) {
        std::string q = peek().text;
        for (std::size_t k = 1; peekAt(k).is("::") && peekAt(k + 1).kind == TokenKind::Ident; k += 2) {
            const std::string component = peekAt(k + 1).text;
            const Type *cls = lookup_.findTypedef(q);
            if (cls != nullptr && cls->isStructOrUnion() &&
                (peekAt(k + 2).is("(") || peekAt(k + 2).is("<")) &&
                memberTemplateOwner(cls, component) != nullptr) {
                const std::size_t qpos = peek().pos;
                at_ += k + 2;                  // the name; memberTemplateCall reads from the '<' or '('
                const Local *self = lookup_.findLocal("this");
                const bool related = self != nullptr && !inStaticMember_ && currentClass_ != nullptr &&
                                     (currentClass_->unqualified() == cls->unqualified() ||
                                      publicBaseOffset(currentClass_, cls->unqualified()) >= 0);
                if (!related) return memberTemplateCall(nullptr, cls, component, qpos);
                // On the qualifier's subobject, so a derived class's own member of the name is not asked.
                ExprPtr obj = thisObject();
                if (obj->type()->unqualified() != cls->unqualified())
                    obj = baseSubobject(std::move(obj), cls->unqualified());
                const Type *objType = obj->type();
                return memberTemplateCall(std::move(obj), objType, component, qpos);
            }
            q += "::" + component;
        }
    }

    // **`S::f(...)` - a static member function, called with no object.** The
    // twin of the static *data* member found just above, and looked up the
    // same way.
    if (peek().kind == TokenKind::Ident && peekAt(1).is("::")) {
        std::string q = peek().text;
        std::string key;
        std::size_t consumed = 0;
        for (std::size_t k = 1; peekAt(k).is("::") &&
                                peekAt(k + 1).kind == TokenKind::Ident; k += 2) {
            const std::string component = peekAt(k + 1).text;
            // **Through findTypedef, as the static *data* member walk above
            // does.**
            std::string candidate = q + "::" + component;
            if (const Type *cls = lookup_.findTypedef(q))
                if (cls->isStructOrUnion()) {
                    candidate = cls->tag() + "::" + component;
                    const std::string inherited = peekAt(k + 2).is("::") ? std::string() : inheritedStaticKey(cls, component, peek().pos);
                    if (!inherited.empty()) candidate = inherited;
                }
            if (peekAt(k + 2).is("(") && hasStaticMemberNamed(candidate)) {
                key = candidate;
                consumed = k + 2;
            }
            // `S::f` not called - a static member function as a value, [expr.prim.general]/9.
            if (!peekAt(k + 2).is("(") && !peekAt(k + 2).is("::") && hasStaticMemberNamed(candidate)) {
                const std::size_t qpos = peek().pos;
                for (std::size_t i : *lookup_.overloadsOf(candidate)) {
                    const Signature &f = lookup_.functions_[i];
                    const Type *ownerType = lookup_.findTypedef(f.owner);
                    if (f.access != Access::Public &&
                        (ownerType == nullptr || (!insideAccessOf(ownerType, f.access) && !isFriendOf(ownerType))))
                        src_.fail(qpos, "'" + candidate + "' is " +
                                        (f.access == Access::Private ? "private" : "protected") +
                                        " in '" + f.owner + "'");
                }
                at_ += k + 2;
                return functionAsValue(candidate, qpos);
            }
            q += "::" + component;
        }
        if (!key.empty()) {
            const std::size_t qpos = peek().pos;
            at_ += consumed;
            expect("(");
            std::vector<ExprPtr> args;
            parseArguments(args);
            const Signature &sig = resolveOverloadBraced(key, args, qpos);
            applyDefaults(sig, args, qpos);
            // A static member obeys access like any other - the check the
            // `.` and `->` paths make in memberCallWith, made here because
            // this call never goes through them.
            if (sig.access != Access::Public) {
                const Type *ownerType = lookup_.findTypedef(sig.owner);
                if (ownerType == nullptr ||
                    (!insideAccessOf(ownerType, sig.access) &&
                     !isFriendOf(ownerType))) {
                    const char *how = sig.access == Access::Private
                                          ? "private" : "protected";
                    src_.fail(qpos, "'" + key + "' is " + how + " in '" +
                                    sig.owner + "' - it can be called only "
                                    "from inside the class");
                }
            }
            if (needsThis(sig))
                src_.fail(qpos, "'" + key + "' is not a static member function, "
                                "so it has to be called on an object - the "
                                "overload chosen here needs a 'this'");
            return completeCall(key, sig.symbol, nullptr, sig.returns,
                                sig.params, sig.variadic, qpos, std::move(args),
                                false);
        }
    }

    // **`Base::operator=(o)` inside a member** - [expr.call]/1 again, the operator named by its
    // qualified name: the base subobject assigned, through the base's own `operator=` or, where that
    // is trivial and so no function here, by its bytes. Any other operator is an ordinary member (M1 L8).
    if (currentClass_ != nullptr && !inStaticMember_ && peek().kind == TokenKind::Ident &&
        peekAt(1).is("::") && peekAt(2).is("operator")) {
        const Type *cls = lookup_.findTypedef(peek().text);
        if (cls == nullptr) cls = FindBase::named(currentClass_, peek().text);
        if (cls != nullptr && cls->isStructOrUnion() &&
            (currentClass_->unqualified() == cls->unqualified() ||
             accessibleBaseOffset(currentClass_, cls->unqualified()) >= 0)) {
            const std::size_t qpos = peek().pos;
            const std::size_t from = at_;
            at_ += 2;
            const std::string op = operatorName();
            if (peek().is("(") &&
                (op == "operator=" || lookup_.overloadsOf(cls->tag() + "::" + op) != nullptr)) {
                at_++;
                std::vector<ExprPtr> args;
                parseArguments(args);
                ExprPtr obj = thisObject();
                const Type *selfType = types_.pointerTo(obj->type());
                if (op == "operator=") {
                    if (args.size() != 1)
                        src_.fail(qpos, "'" + cls->tag() + "::operator=' takes one argument, given " +
                                        std::to_string(args.size()));
                    if (obj->type()->unqualified() != cls->unqualified())
                        obj = baseSubobject(std::move(obj), cls->unqualified());
                    requireAssignable(*obj, qpos, "the left of '='");
                    bool bytes = false;
                    ExprPtr done = assignValue(std::move(obj), decay(std::move(args[0])), qpos, &bytes);
                    if (!bytes) return done;
                    // Bytes moved: what it answers is the base subobject, named again from `this`.
                    ExprPtr whole = thisObject();
                    if (whole->type()->unqualified() != cls->unqualified())
                        whole = baseSubobject(std::move(whole), cls->unqualified());
                    // Recorded as a value of the base's type: the call's node names no function (M3b.2).
                    return resolve(namedAfter(std::move(done), std::move(whole)), resolvedAs(Resolved::Value, cls->unqualified()));
                }
                return memberCallWith(std::move(obj), selfType->pointee(), op, qpos,
                                      std::move(args), cls);
            }
            at_ = from;
        }
    }

    // **`Base::f(...)` inside a member - the version this class replaced.**
    // [expr.call]/1: naming the function with a qualified-id suppresses the
    // dispatch, which is the whole reason an override writes it.
    if (currentClass_ != nullptr && !inStaticMember_ &&
        peek().kind == TokenKind::Ident && peekAt(1).is("::")) {
        std::string q = peek().text;
        const Type *owner = nullptr;
        std::string member;
        std::size_t consumed = 0;
        for (std::size_t k = 1; peekAt(k).is("::") &&
                                peekAt(k + 1).kind == TokenKind::Ident; k += 2) {
            const std::string component = peekAt(k + 1).text;
            if (peekAt(k + 2).is("(")) {
                const Type *cls = lookup_.findTypedef(q);
                if (cls == nullptr) cls = FindBase::named(currentClass_, q);
                if (cls != nullptr && cls->isStructOrUnion() &&
                    lookup_.overloadsOf(cls->tag() + "::" + component) != nullptr) {
                    owner = cls;
                    member = component;
                    consumed = k + 2;
                }
            }
            q += "::" + component;
        }
        // Only a class this one *is* - itself or a base of it. Anything else is
        // some other class's member and has no object here to be called on.
        if (owner != nullptr &&
            currentClass_->unqualified() != owner->unqualified() &&
            publicBaseOffset(currentClass_, owner->unqualified()) < 0)
            owner = nullptr;
        if (owner != nullptr) {
            const std::size_t qpos = peek().pos;
            at_ += consumed;
            expect("(");
            std::vector<ExprPtr> args;
            parseArguments(args);
            ExprPtr obj = thisObject();
            const Type *objType = obj->type();
            return memberCallWith(std::move(obj), objType, member, qpos, std::move(args), owner);
        }
    }

    if (peek().kind == TokenKind::Ident) {
        std::string name = peek().text;
        std::size_t pos = peek().pos;

        const Local *l = lookup_.findLocal(name);
        // A bound non-type template parameter hides a member and a namespace's name alike ([temp.local]/6), and so does a block's enumerator.
        if (l == nullptr && !peekAt(1).is("::"))
            if (const EnumConst *e = boundValueParams_.count(name) != 0 ? lookup_.findEnum(name) : lookup_.blockEnum(name)) {
                at_++;
                return enumeratorValue(*e);
            }
        const GlobalSym *g = l != nullptr ? nullptr : lookup_.findGlobal(name);
        // **Class scope comes before the namespace** - [basic.lookup.unqual]/8: a static member, a
        // member function or an enumerator of the class (or a base) hides a global of the same name.
        if (g != nullptr && lookup_.classScopeDeclares(name)) g = nullptr;
        const Type *held = l != nullptr ? l->type : (g != nullptr ? g->type : nullptr);
        // A name that holds something callable rather than naming a function:
        // a function pointer, or an object whose `(` is [over.call].
        // In a read, one of dependent type too (`F f; f();`): which call it is is substitution's.
        auto callable = [this](const Type *t) {
            if (t != nullptr && t->isReference()) t = t->referent();
            return t != nullptr && (t->isFunctionPointer() || t->isFunction() ||
                                    t->unqualified()->isStructOrUnion() || (patternBody_ && dependentType(t)));
        };
        bool callsThroughObject = callable(held);
        // **A data member holding something callable, called by its bare name**: [class.mfct.non-static]
        // makes `compare_(a, b)` `(*this).compare_(a, b)`, an ordinary call through what it holds, and
        // [basic.lookup.unqual] lets the member hide a namespace-scope function of that name.
        if (!callsThroughObject && l == nullptr && peekAt(1).is("(") && currentClass_ != nullptr) {
            ExprPtr outer = capturedThisPointer();
            const Type *roots[2] = { currentClass_,
                                     outer != nullptr ? outer->type()->pointee() : nullptr };
            for (const Type *root : roots)
                if (root != nullptr && !callsThroughObject)
                    if (const Member *m = root->findMember(name))
                        callsThroughObject = callable(m->type);
        }

        // **An unqualified static member, in a member function, the class's body or a lambda in them** - as an
        // array bound (`static const int n = 8;`): no object needed, a nearer local or global won above. **Then
        // the enclosing classes'** ([basic.lookup.unqual]/7; 1.27, 2026-10-21, review of 1.25, item 3).
        std::vector<const Type *> staticScopes;
        for (const Type *c = currentClass_ != nullptr ? currentClass_
                             : classStack_.empty() ? nullptr : classStack_.back();
             c != nullptr; c = c->enclosing())
            staticScopes.push_back(c);
        staticScopes.push_back(lambdaScope());
        for (const Type *c = localOuterClass_; c != nullptr; c = c->enclosing()) staticScopes.push_back(c);   // then a local class's enclosing class
        for (const Type *staticScope : staticScopes) {
            if (l != nullptr || g != nullptr) break;
            if (staticScope == nullptr) continue;
            const Type::StaticMember *s = staticScope->findStaticMember(name);
            // Called, it is reached here only when it holds what is called.
            if (s != nullptr && peekAt(1).is("(") && !callable(s->type)) break;
            if (s != nullptr) {
                at_++;
                return staticMemberRef(staticScope, *s, staticScope->tag(), pos);
            }
        }

        // **A member function template called by its bare name** is `this->init(...)` too, and it
        // has no declaration to find until it is instantiated, so it is asked for as a template.
        if ((peekAt(1).is("(") || peekAt(1).is("<")) && !callsThroughObject &&
            currentClass_ != nullptr && l == nullptr && g == nullptr) {
            const Type *owner = currentClass_->unqualified();
            const Local *self = lookup_.findLocal("this");
            // Beside an ordinary member of the name, overload resolution below ranks the two.
            // A specialization of the template already made is listed under the name too, and is not one.
            bool alone = peekAt(1).is("<");
            if (!alone) {
                const Type *ordinary = lookup_.findMemberOwner(owner, name);
                alone = true;
                if (ordinary != nullptr)
                    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(ordinary->unqualified()->tag() + "::" + name))
                        for (std::size_t k = 0; k < set->size(); k++)
                            if (!lookup_.functions_[(*set)[k]].fromTemplate) alone = false;
            }
            // A base's, or a static one called from a static member function, where there is no `this`.
            if (memberTemplateOwner(owner, name) != nullptr && alone) {
                at_++;                         // the name; memberTemplateCall reads from the '<' or '('
                if (self == nullptr || inStaticMember_) return memberTemplateCall(nullptr, owner, name, pos);
                ExprPtr me(Var::local("this", self->offset));
                me->setType(self->type);
                ExprPtr obj(new Unary('*', std::move(me)));
                obj->setType(self->type->pointee());
                return memberTemplateCall(std::move(obj), self->type->pointee(), name, pos);
            }
        }

        // [class.mfct.non-static]: `secret()` in a member is `this->secret()`, the class and every base searched before
        // the free-function branch - `: Counter, Pad` reaches Pad's (a read leaves a dependent base out). **A class's
        // own name inside it is not a member function.**
        const Type *memberOwner = lookup_.findMemberOwner(currentClass_, name);
        const bool inherited = memberOwner != nullptr && name != localOf(memberOwner->tag());
        // **A static member called by its bare name, from inside the class.**
        // [class.static]/1 makes it `C::f(...)` and not `this->f(...)`: the
        // object is not merely unused, it is absent, and in the body the class is the one being declared.
        const Type *inClass = currentClass_ != nullptr ? currentClass_ : classStack_.empty() ? nullptr : classStack_.back();
        if (peekAt(1).is("(") && !callsThroughObject && inClass != nullptr &&
            l == nullptr && g == nullptr) {
            std::string key;
            const Type *roots[3] = { inClass, lambdaScope(), localOuterClass_ };
            for (const Type *root : roots)
                for (const Type *c = root; c != nullptr && key.empty(); c = c->base())
                    if (hasStaticMemberNamed(c->tag() + "::" + name))
                        key = c->tag() + "::" + name;
            if (!key.empty()) {
                at_ += 2;
                std::vector<ExprPtr> args;
                parseArguments(args);
                const Signature &sig = resolveOverloadBraced(key, args, pos);
                applyDefaults(sig, args, pos);
                // A static member obeys access like any other - the check the
                // `.` and `->` paths make in memberCallWith, made here because
                // this call never goes through them.
                if (sig.access != Access::Public) {
                    const Type *ownerType = lookup_.findTypedef(sig.owner);
                    if (ownerType == nullptr ||
                        (!insideAccessOf(ownerType, sig.access) &&
                         !isFriendOf(ownerType))) {
                        const char *how = sig.access == Access::Private
                                                      ? "private" : "protected";
                        src_.fail(pos, "'" + key + "' is " + how + " in '" +
                                                sig.owner + "' - it can be called only "
                                                "from inside the class");
                    }
                }
                // One name holding both kinds is legal C++ and is refused here
                // rather than guessed at: the arguments are already read, so
                // there is no honest way back to the call that takes an object.
                if (needsThis(sig))
                    src_.fail(pos, "'" + name + "' names both a static and a "
                                   "non-static member here, and overload "
                                   "resolution chose the non-static one - "
                                   "which is not supported yet; call it on an "
                                   "object, or give the two different names");
                return completeCall(key, sig.symbol, nullptr, sig.returns,
                                    sig.params, sig.variadic, pos,
                                    std::move(args), false);
            }
        }

        if (peekAt(1).is("(") && !callsThroughObject && currentClass_ != nullptr &&
            l == nullptr && g == nullptr && inherited) {
            if (const Local *self = lookup_.findLocal("this")) {
                at_ += 2;
                ExprPtr me(Var::local("this", self->offset));
                me->setType(self->type);
                ExprPtr obj(new Unary('*', std::move(me)));
                obj->setType(self->type->pointee());
                return memberCall(std::move(obj), self->type->pointee(), name, pos);
            }
        }

        // `P(1)` where P names a class: a temporary, not a call to a function
        // nobody declared. Asked before the call branch below, which would
        // look the name up in the function table and report it undeclared.
        if (peekAt(1).is("{") && !callsThroughObject &&
            l == nullptr && g == nullptr) {
            if (const Type *named = lookup_.findTypedef(name)) {
                at_++;
                return bracedValueInit(named, pos);
            }
        }

        if (peekAt(1).is("(") && !callsThroughObject && l == nullptr &&
            g == nullptr && !localHidesType()) {
            const Type *named = lookup_.findTypedef(name);
            if (named != nullptr && named->isStructOrUnion()) {
                at_ += 2;
                return classTemporary(named, pos);
            }
            // A typedef of anything else, or an enumeration: `I()` and
            // `Color(1)` are the fundamental forms above under another name.
            if (named != nullptr) {
                at_++;
                return functionalCast(named, pos);
            }
        }

        // A *member function* of that class, called by its bare name. The branch
        // further up asks `currentClass_`, which inside the call operator is the
        // closure, so it finds nothing and the name is reported undeclared.
        if (peekAt(1).is("(") && l == nullptr && g == nullptr) {
            if (ExprPtr outer = capturedThisPointer()) {
                const Type *of = outer->type()->pointee();
                bool has = false;
                for (const Type *c = of; c != nullptr; c = c->base())
                    if (lookup_.overloadsOf(c->tag() + "::" + name) != nullptr) {
                        has = true;
                        break;
                    }
                if (has) {
                    at_ += 2;                  // the name and its '('
                    ExprPtr obj(new Unary('*', std::move(outer)));
                    obj->setType(of);
                    return memberCall(std::move(obj), of, name, pos);
                }
            }
        }

        if (peekAt(1).is("(") && !callsThroughObject) {
            const std::unordered_map<std::size_t, std::vector<std::string> >::const_iterator seen = definitionFound_.find(at_);
            const std::vector<std::string> *found = patternBody_ || seen == definitionFound_.end() ? nullptr : &seen->second;
            const std::unordered_map<std::size_t, std::string>::const_iterator chose = definitionChosen_.find(at_);
            const std::size_t callee = at_;
            at_ += 2;
            // The arguments first, then the function: with a set to choose
            // from there is nothing to convert them to until one is chosen.
            std::vector<ExprPtr> args;
            parseArguments(args);
            buildBracedArguments(name, args, pos, nullptr);
            definitionCall_ = found;        // [temp.dep.candidate]: resolveOverload takes it
            const bool unnamed = (patternBody_ || definitionWaits_.count(callee) != 0) && namesUnnamedEnum(callee + 2);
            const bool rebound = !patternBody_ && unnamed;
            if (patternBody_ && unnamed) definitionWaits_.insert(callee);
            definitionChoice_ = patternBody_ || rebound || chose == definitionChosen_.end() ? nullptr : &chose->second;
            const Signature &sig = overload_.resolveOverload(name, args, pos);
            bool expands = false;           // `f(Ns...)`: how many arguments is the instantiation's ([temp.variadic]/7)
            for (std::size_t k = callee + 2; k < at_ && !expands; k++) expands = tokens_[k].is("...");
            if (patternBody_ && !expands && sig.owner.empty() && sig.symbol.compare(0, 9, "$pattern$") != 0) definitionChosen_[callee] = sig.symbol;
            applyDefaults(sig, args, pos);
            return completeCall(name, sig.symbol, nullptr, sig.returns, sig.params,
                                sig.variadic, pos, std::move(args),
                                !sig.owner.empty());
        }

        at_++;
        // **[basic.lookup.unqual]/1 and [basic.scope.hiding]/1**.
        if (ExprPtr v = localRef(name)) return v;

        // Class scope.
        if (currentClass_ != nullptr) {
            const Local *self = lookup_.findLocal("this");
            const Member *m = currentClass_->findMember(name);
            if (m != nullptr && m->declaredIn != nullptr && boundPastBase_.count(at_ - 1) != 0) m = nullptr;   // [temp.dep]/3
            if (m != nullptr) {
                if (m->ambiguous) refuseAmbiguousMember(currentClass_, *m, pos);
                // **[class.access]/1 applies however the member is spelled**, and this path checked
                // nothing: `x` inside a derived class reached a private member of its base where
                // `this->x` and `d.x` were both refused.
                checkAccessible(currentClass_, *m, pos);
                if (self == nullptr && unevaluated_ > 0)
                    return memberWithoutObject(currentClass_, *m, pos);
                if (self == nullptr)
                    src_.fail(pos, "'" + name + "' is a member and there is no "
                                   "object here to read it from");
                const Type *held = self->type->pointee();
                ExprPtr acc = thisMember(self->offset, held, *m);
                // **A member of a virtual base is not at a constant offset
                // from `this` either**: the same walk through the vtable the
                // `.` and `->` paths take, from `*this`.
                if (m->inVirtualBase != nullptr) {
                    refuseVirtualBaseMember(held, *m, name, pos);
                    ExprPtr me(Var::local("this", self->offset));
                    me->setType(self->type);
                    ExprPtr obj(new Unary('*', std::move(me)));
                    obj->setType(held);
                    if (ExprPtr viaVb = classes_.virtualBaseMember(std::move(obj), held, *m))
                        acc = std::move(viaVb);
                }
                // The same two rules as the `.` and `->` paths: a const
                // object does not reach through a reference member, and a
                // reference member is read by dereferencing what it holds.
                acc->setType(held->isConst() && !m->type->isReference() &&
                             !m->isMutable
                                 ? types_.withConst(m->type) : m->type);
                const Type *accessType = acc->type();
                return resolve(useReference(std::move(acc)), resolvedAs(Resolved::Member, accessType, name, m->offset, 0, m->declaredIn));
            }

            // **A member of the class the lambda was written in**, reached through
            // the captured pointer. Inside the call operator `currentClass_` is the
            // closure, so the search above looked in the wrong class entirely.
            if (ExprPtr outer = capturedThisPointer()) {
                const Type *of = outer->type()->pointee();
                const Member *om = of->findMember(name);
                if (om != nullptr && om->declaredIn != nullptr && boundPastBase_.count(at_ - 1) != 0) om = nullptr;   // [temp.dep]/3
                if (om != nullptr) {
                    checkAccessible(of, *om, pos);
                    ExprPtr obj(new Unary('*', std::move(outer)));
                    obj->setType(of);
                    ExprPtr acc(new MemberAccess(std::move(obj), name,
                                                 om->offset, om->width,
                                                 om->bitOffset));
                    // The same two rules the three ordinary member paths
                    // follow, which this one did not: a const object reaches
                    // its members as const, a reference or `mutable` apart.
                    acc->setType(of->isConst() && !om->type->isReference() &&
                                 !om->isMutable
                                     ? types_.withConst(om->type) : om->type);
                    const Type *accessType = acc->type();
                    return resolve(useReference(std::move(acc)), resolvedAs(Resolved::Member, accessType, name, om->offset, 0, om->declaredIn));
                }
            }

            if (const EnumConst *e = lookup_.findClassEnum(name)) {
                if (boundPastBase_.count(at_ - 1) == 0) checkScopeName(name, pos);
                return enumeratorValue(*e);
            }
        }

        if (ExprPtr f = memberFunctionByName(name, pos)) return f;
        if (leftOutBase(nullptr)) boundPastBase_.insert(at_ - 1);     // the read binds it past the left-out base

        // Namespace scope, last of the three - and within it the nearer declaration, an enumerator or
        // a variable: `Tag` in `namespace q` is q's variable before the global enumerator.
        {
            const std::string enumKey = lookup_.enclosingNamespaceKey(name, &sema::Lookup::hasEnumNamed);
            const std::string globalKey = lookup_.enclosingNamespaceKey(name, &sema::Lookup::hasGlobalNamed);
            if (globalKey.size() > enumKey.size())
                if (ExprPtr v = globalRef(name)) return v;
        }
        if (const EnumConst *e = lookup_.findEnum(name)) {
            if (boundPastBase_.count(at_ - 1) == 0 && e == lookup_.findClassEnum(name)) checkScopeName(name, pos);
            return enumeratorValue(*e);
        }
        if (ExprPtr v = globalRef(name)) return v;

        // Taking the address of an overloaded name needs a target type to
        // choose by - [over.over] - and there is none here.
        if (ExprPtr f = functionAsValue(
                lookup_.qualifyForLookup(name, &sema::Lookup::hasFunctionNamed), pos))
            return f;
        // `S{...}` with a variable or function S in scope: the name hides the type, [basic.scope.hiding]/2.
        if (peek().is("{") && lookup_.findTypedef(name) != nullptr)
            src_.fail(pos, "'" + name + "' names an object or function here, which hides the type "
                           "of that name, so '" + name + "{...}' is no temporary");
        // `S::x` reached here found no static member, enumerator or function: say which it was.
        // The class is the longest prefix naming one, `n::S::nope` reaching S through n.
        std::size_t k = 0;
        const Type *cls = lookup_.findTypedef(name);
        for (std::string q = name; peekAt(k).is("::") && peekAt(k + 1).kind == TokenKind::Ident &&
                                   peekAt(k + 2).is("::"); k += 2) {
            q += "::" + peekAt(k + 1).text;
            const Type *next = lookup_.findTypedef(q);
            if (next == nullptr && cls != nullptr && cls->isStructOrUnion())
                next = lookup_.lookupInClass(cls, peekAt(k + 1).text);
            if (next == nullptr && cls != nullptr) break;
            cls = next;                        // a namespace leaves it null for the next step
        }
        if (cls != nullptr && peekAt(k).is("::") && peekAt(k + 1).kind == TokenKind::Ident) {
            // In a read, `order::less` over a dependent class and `KeyOf::get` over a type parameter wait for the arguments.
            const bool waits = patternBody_ && dependentType(cls);
            if (cls->isStructOrUnion()) {
                const std::string member = peekAt(k + 1).text;
                if (const Member *m = cls->findMember(member)) {
                    if (ExprPtr mine = qualifiedMemberThroughThis(cls, *m, member, pos)) {
                        at_ += k + 2;
                        return mine;
                    }
                    // cx-m87br: `C::m`, C a base the definition cannot see behind a dependent one: `this`'s once bound (Templates::memberThrough).
                    if (patternBody_ && leftOutBase(nullptr) && lookup_.findLocal("this") != nullptr) {
                        at_ += k + 2;
                        dependentScopeEnd_ = at_, pendingScoped_ = std::make_pair(cls, member);
                        return zeroOf(dependentResult());
                    }
                    src_.fail(peekAt(k + 1).pos, "'" + member + "' is a non-static data member "
                              "of '" + cls->tag() + "' and needs an object here - only "
                              "sizeof and decltype may name it with none");
                }
                if (leftOutBase(cls) || waits) {
                    at_ += k + 2;
                    if (waits) waitedScope_[at_ - 1] = std::make_pair(cls, member);
                    return zeroOf(dependentResult());
                }
                src_.fail(peekAt(k + 1).pos, "'" + cls->tag() + "' has no member called '" +
                                         member + "'");
            }
            if (waits) {
                at_ += k + 2;
                waitedScope_[at_ - 1] = std::make_pair(cls, tokens_[at_ - 1].text);
                return zeroOf(dependentResult());
            }
        }
        // [temp.variadic]/5: a pack is written with the `...` that expands it, never bare.
        if (packs_.count(name) != 0)
            src_.fail(pos, "'" + name + "' is a parameter pack, and here it is written without the "
                           "'...' that expands it");
        // [dcl.fct.def.general]/8: `__func__` inside a function is as if `static const char
        // __func__[] = "name";` opened its body - the unqualified name, `m` for `S::m`, which is
        // cl's spelling too (1.27, 2026-10-21, review of 1.25, item 3: it was "not declared").
        if (name == "__func__" && !currentFunctionName_.empty()) {
            std::string bare = currentFunctionName_;
            const std::size_t cut = bare.rfind("::");
            if (cut != std::string::npos) bare = bare.substr(cut + 2);
            const std::string label = ".L.str." + std::to_string(stringLabel()++);
            program->module.data.strings.push_back(StringLit{ label, bare + '\0', 1 });
            ExprPtr n(new StrLit(label, bare));
            n->setType(types_.arrayOf(types_.withConst(types_.charType()),
                                      static_cast<long long>(bare.size()) + 1));
            return n;
        }
        // [temp.dep]/3: unqualified lookup at the definition looks in no dependent base, so the read's miss is the program's.
        if (leftOutBase(nullptr))
            src_.failLookup(pos, "'" + name + "' was not declared - unqualified lookup looks in no dependent base, so a "
                                 "member of one is written 'this->" + name + "' ([temp.dep]/3)", true);
        src_.failLookup(pos, "'" + name + "' was not declared", patternBody_);
    }

    src_.failProgram(peek().pos, "expected an expression", patternBody_);
}

// `x`, `p.q`, `p->q->r` and nothing else - what [dcl.type.simple] calls an
// id-expression or a class member access, which answers with a declared type. One
// pair of parentheses changes the answer, so this reads tokens and not the tree.
bool Parser::atNamePath() const {
    if (peek().kind != TokenKind::Ident) return false;
    std::size_t k = 1;
    for (;;) {
        // `S::m` and `C<int>::m` are id-expressions too: a class template's arguments are stepped over.
        if (peekAt(k).is("<") && isClassTemplate(peekAt(k - 1).text)) {
            int depth = 0;
            for (;; k++) {
                const Token &t = peekAt(k);
                if (t.kind == TokenKind::End || t.is(";")) return false;
                if (t.is("<")) depth++;
                else if (t.is(">")) { if (--depth == 0) { k++; break; } }
                else if (t.is(">>")) { depth -= 2; if (depth <= 0) { k++; break; } }
            }
            if (!peekAt(k).is("::")) return false;
        }
        if (peekAt(k).is(")")) return true;
        if (!peekAt(k).is(".") && !peekAt(k).is("->") && !peekAt(k).is("::")) return false;
        if (peekAt(k + 1).kind != TokenKind::Ident) return false;
        k += 2;
    }
}

const Type *Parser::decltypeSpecifier() {
    const std::size_t pos = peek().pos;
    at_++;
    expect("(");
    // **`decltype(auto)` is C++14 and `decltype(e)` is C++11**, and the two are told
    // apart by one token. Named here because the C++11 form is built: without it the
    // `auto` reads as the start of an expression and the error is useless.
    if (peek().is("auto"))
        src_.fail(peek().pos, "'decltype(auto)' is C++14, and this compiler is "
                              "C++11 - 'decltype' of an expression works, and "
                              "'auto' on its own deduces from an initialiser");
    // **In a pattern, `decltype` of an expression over the parameters is a type spelled by the
    // expression**: `Dt` for an unparenthesised id-expression or member access, `DT` else -
    // measured, `-> decltype(t.v)` is `Dtdtfp_1vE` and `-> decltype((t))` `DTfp_E`.
    if (patternOnly_ && dependentAhead(false)) {
        const std::size_t from = at_;
        DepExpr tree = *dependentExpression(false, true);
        const std::size_t to = at_;
        expect(")");
        bool wrapped = tokens_[from].is("(");
        for (std::size_t i = from, depth = 0; wrapped && i < to; i++) {
            if (tokens_[i].is("(")) depth++;
            else if (tokens_[i].is(")") && --depth == 0 && i + 1 != to) wrapped = false;
        }
        const DepExpr::Op top = tree.op;
        const bool id = !wrapped && (top == DepExpr::TemplateParam ||
                                     top == DepExpr::FunctionParam ||
                                     top == DepExpr::QualifiedParamName ||
                                     top == DepExpr::Member || top == DepExpr::Arrow);
        tree.text = depText(from, to);
        return types_.dependentExpr(types_.intern(tree), id);
    }
    const bool namePath = atNamePath();

    // **A name on its own is looked up, not evaluated.** A reference variable is the
    // case that needs it: every mention is lowered to a dereference, so `r` has type
    // T, and `decltype(r)` has to answer what the declaration said.
    if (namePath && peekAt(1).is(")")) {
        const std::string name = peek().text;
        const Type *declared = nullptr;
        if (const Local *l = lookup_.findLocal(name)) declared = l->type;
        else if (const GlobalSym *g = lookup_.findGlobal(name)) declared = g->type;
        if (declared != nullptr) {
            at_ += 2;
            return declared;
        }
    }
    // `decltype(S::r)` for a static member answers what the class declared - `int &` for a reference.
    if (namePath && peekAt(1).is("::")) {
        std::string q = peek().text;
        for (std::size_t k = 1; peekAt(k).is("::") && peekAt(k + 1).kind == TokenKind::Ident;
             k += 2) {
            const Type *cls = lookup_.findTypedef(q);
            if (cls != nullptr && cls->isStructOrUnion() && peekAt(k + 2).is(")"))
                if (const Type::StaticMember *sm = cls->findStaticMember(peekAt(k + 1).text)) {
                    at_ += k + 3;
                    return sm->type;
                }
            q += "::" + peekAt(k + 1).text;
        }
    }

    // Unevaluated: [dcl.type.simple]/4. The operand is read for its type and
    // nothing in it happens, so nothing it registered may outlive the read.
    Discarded held(this);
    Unevaluated unevaluated(this);
    const std::size_t from = at_;
    // Inside `decltype(...)` a `>` is an operator again, as inside parentheses: `Same<decltype(a > b),
    // bool>` read its `>` as the template-id's close (1.27, 2026-10-21, review of 1.25, item 3).
    const bool wasInArgs = inTemplateArgs_;
    inTemplateArgs_ = false;
    ExprPtr e = expr();
    inTemplateArgs_ = wasInArgs;
    const std::size_t to = at_;
    expect(")");
    if (patternBody_ && !currentFunction_.empty() && namesUnnamedEnum(from)) standInLost_ = true;     // the read's int, another integer under a binding
    const Type *t = e->type();
    if (t == nullptr)
        src_.fail(pos, "'decltype' needs an expression with a type, and this "
                       "one has none");
    // [dcl.type.simple]/4: `t.x` is the member's declared type - `int` through a `const T &t`, not const with its object.
    const Resolved &rec = resolvedTable_[e->resolved() < resolvedTable_.size() ? e->resolved() : 0];
    const bool arrow = to >= from + 3 && tokens_[to - 2].is("->");
    const Type *cls = rec.what != Resolved::Member || !(arrow || (to >= from + 3 && tokens_[to - 2].is("."))) ? nullptr : rec.owner;
    if (rec.what == Resolved::Member && cls == nullptr && to == from + 3) {     // a member of the object's own class: no owner
        const Local *l = lookup_.findLocal(tokens_[from].text);
        const GlobalSym *g = l == nullptr ? lookup_.findGlobal(tokens_[from].text) : nullptr;
        const Type *o = l != nullptr ? l->type : g != nullptr ? g->type : nullptr;
        if (o != nullptr && o->isReference()) o = o->referent();
        if (o != nullptr && arrow) o = o->unqualified()->isPointer() ? o->unqualified()->pointee() : nullptr;
        cls = o != nullptr && o->unqualified()->isStructOrUnion() ? o->unqualified() : nullptr;
    }
    if (cls != nullptr)
        if (const Member *m = cls->findMember(tokens_[to - 1].text)) t = m->type;
    if (namePath) return t;
    // **An unparenthesised member access answers the member's declared type** whatever its object -
    // `decltype(T().v)` is `double` as `decltype(s.v)` is, though the object is a temporary.
    if (to >= from + 3 && tokens_[to - 1].kind == TokenKind::Ident &&
        (tokens_[to - 2].is(".") || tokens_[to - 2].is("->")) &&
        dynamic_cast<const MemberAccess *>(e.get()) != nullptr)
        return t;
    // [dcl.type.simple]/4: an xvalue answers `T &&`, an lvalue `T &`, a prvalue `T` - without cv where
    // T is not a class or an array, [expr]/6. A temporary is marked an xvalue so it binds to `T &&` and
    // is a prvalue all the same, so the prvalue mark is asked first; the xvalue mark before the lvalue.
    const Type *prvalue = t->isStructOrUnion() || t->isArray() ? t : t->unqualified();
    if (e->declCategory() == Expr::Category::Prvalue) return prvalue;
    if (e->isXvalue()) return types_.rvalueReferenceTo(t);
    if (e->declCategory() == Expr::Category::Lvalue) return types_.referenceTo(t);
    // [lex.string]/8: a string literal is an lvalue, so `decltype("ab")` is `const char (&)[3]` (1.27,
    // 2026-10-21, review of 1.25, item 3 - the array came back without the reference).
    if (dynamic_cast<const StrLit *>(e.get()) != nullptr) return types_.referenceTo(t);
    return isLvalue(*e) ? types_.referenceTo(t) : prvalue;
}

Parser::NoAddress Parser::noAddressOf(const Expr &e, std::string &name) {
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e))
        if (m->isBitField()) { name = m->name(); return NoAddress::BitField; }
    if (const Var *v = dynamic_cast<const Var *>(&e))
        if (v->noAddress()) { name = v->name(); return NoAddress::Register; }
    return NoAddress::None;
}

// A reference is used by going through the address in its slot, and every use does
// it. The parser hands back a dereference, so assignment, address-of and member
// access see an ordinary lvalue - the trade `(bool)x` becoming `x != 0` is.
ExprPtr Parser::useReference(ExprPtr e) {
    if (!e->type()->isReference()) return e;
    const Type *referent = e->type()->referent();
    e->setType(types_.pointerTo(referent));
    ExprPtr deref(new Unary('*', std::move(e)));
    deref->setType(referent);
    return deref;
}

// What is stored in a reference is an address, so binding one is taking the
// address of the initialiser. The rules here are the whole of what makes a
// reference different from a pointer that is always dereferenced.
ExprPtr Parser::bindReference(const Type *ref, ExprPtr init, std::size_t pos,
                              const std::string &what, const std::string &object) {
    const Type *referent = ref->referent();
    const Type *it = init->type();
    // A read's `T &en = f(x);` over a dependent value or referent: what it binds to is substitution's.
    if (patternBody_ && (dependentType(referent) || dependentOperand(it))) return zeroOf(types_.pointerTo(referent));
    refuseHeldClass(referent, it);

    // **A reference to a function holds the function's address** - [dcl.init.ref]/5 binds it to a
    // function lvalue of the same type, and `&f` already is that address.
    if (referent->isFunction()) {
        const Type *fn = functionDesignated(*init);
        // [expr.unary.op]/1: `*p` of a function pointer is the function lvalue, which the parser keeps as p.
        if (fn == nullptr && it->isPointer() && it->pointee()->isFunction() && init->syntax().valid() &&
            syntaxTree_.node(init->syntax()).kind == syntax::Kind::Unary && syntaxTree_.text(init->syntax()) == "*") fn = it->pointee();
        // [expr.cond]/4: `k ? g : h` of two functions of one type is that function lvalue, its value the address chosen.
        if (const Conditional *c = dynamic_cast<const Conditional *>(init.get()))
            if (const Type *a = functionDesignated(c->thenArm()))
                if (a == functionDesignated(c->elseArm()) && it->isPointer() && it->pointee()->unqualified() == a->unqualified()) fn = a;
        if (fn == nullptr || fn->unqualified() != referent->unqualified())
            src_.fail(pos, what + " is '" + ref->describe() + "' and this is '" +
                           it->describe() + "' - a reference to a function binds "
                           "only a function of that type");
        if (it->isFunction()) {
            init.reset(new Unary('&', std::move(init)));
        }
        init->setType(types_.pointerTo(referent));
        return init;
    }

    // **A string literal is an lvalue with storage of its own** ([expr.prim.literal], [lex.string]/8): an
    // array reference binds to it, its address the literal's - no temporary, no copy (M1).
    if (dynamic_cast<const StrLit *>(init.get()) != nullptr && referent->isArray() && it->isArray() &&
        referent->sameArrayShape(it) &&
        referent->innermostElement()->unqualified() == it->innermostElement()->unqualified() &&
        (referent->innermostElement()->isConst() || !it->innermostElement()->isConst())) {
        init = decay(std::move(init));
        init->setType(types_.pointerTo(referent));
        return init;
    }

    // **An assignment and a prefix `++` are lvalues naming their left operand** ([expr.ass]/1): bound
    // as `*(a = b, &a)`, the operand named again - which needs it free of effects to be named twice.
    if (init->declCategory() == Expr::Category::Lvalue)
        if (const Assign *as = dynamic_cast<const Assign *>(init.get()))
            if (ExprPtr again = clonePure(as->target())) {
                it = again->type();
                init = namedAfter(std::move(init), std::move(again));
            }

    // [dcl.init.ref]/5.1.2: a class whose `operator int &()` answers an lvalue of the referent's type binds to that lvalue.
    if (it->unqualified()->isStructOrUnion() && !referent->unqualified()->isStructOrUnion() && !ref->isRValueReference())
        if (const Signature *how = conversionFunction(it, referent, false))
            if (how->returns->isReference() && !how->returns->isRValueReference() &&
                (referent->isConst() || !how->returns->referent()->isConst())) {
                const syntax::NodeId operand = init->syntax();
                std::vector<ExprPtr> none;
                ExprPtr got = memberCallWith(std::move(init), it, how->name, pos, std::move(none));
                noteConversionCall(operand, *got);
                return bindReference(ref, std::move(got), pos, what);
            }

    // Binding takes an address, so the two things that have none cannot be bound to
    // directly. A const reference still may: it copies them into a temporary below,
    // which is what the standard says happens.
    std::string noAddressName;
    const NoAddress unaddressed = noAddressOf(*init, noAddressName);
    const char *noAddressBecause = unaddressed == NoAddress::BitField ? "a bit-field" : unaddressed == NoAddress::Register ? "register" : nullptr;

    // **An rvalue reference takes exactly what an lvalue one will not**: [dcl.init.ref], `T &&` binds to a value
    // with nowhere to live and refuses an object that has somewhere - which is how a move takes an object apart.
    // Only where the two are reference-related, /5.4.1: an int lvalue for an `unsigned char &&` binds a temporary.
    const bool related = it->unqualified() == referent->unqualified() ||
                         (it->unqualified()->isStructOrUnion() && referent->unqualified()->isStructOrUnion() &&
                          accessibleBaseOffset(it, referent) > -1);
    if (ref->isRValueReference() && isLvalue(*init) && related)
        src_.fail(pos, what + " is '" + ref->describe() + "' and this is an "
                       "object with an address of its own - an rvalue "
                       "reference binds only to a value that has none, so "
                       "that taking it apart harms nobody");

    // The direct binding to a base subobject, [dcl.init.ref]/5: an lvalue for `B &`, and an xvalue for `B &&`
    // too - `B::operator=(std::move(d))` moves out of d's own B, where a sliced copy shared its buffers (M1).
    if (isGlvalue(*init) && noAddressBecause == nullptr &&
        it->unqualified() != referent->unqualified() &&
        accessibleBaseOffset(it, referent) > -1) {
        if (it->isConst() && !referent->isConst())
            src_.fail(pos, what + " is '" + ref->describe() + "' and this is '" +
                           it->describe() + "' - a reference that can write "
                           "cannot bind to a const");
        ExprPtr addr(new Unary('&', std::move(init)));
        addr->setType(types_.pointerTo(it->unqualified()));
        return convert(std::move(addr), types_.pointerTo(referent));
    }

    // **A reference to an array binds it directly**, the element gaining const
    // at most - `const double (&)[N]` takes a `double[N]` lvalue.
    const bool arrayBind = it->isArray() && referent->isArray() &&
        it->sameArrayShape(referent) &&
        it->innermostElement()->unqualified() ==
            referent->innermostElement()->unqualified() &&
        (referent->innermostElement()->isConst() ||
         !it->innermostElement()->isConst());

    if (isGlvalue(*init) && noAddressBecause == nullptr &&
        (it->unqualified() == referent->unqualified() || arrayBind)) {
        if (!arrayBind && it->isConst() && !referent->isConst())
            src_.fail(pos, what + " is '" + ref->describe() + "' and this is '" +
                           it->describe() + "' - a reference that can write "
                           "cannot bind to a const");
        ExprPtr addr(new Unary('&', std::move(init)));
        addr->setType(types_.pointerTo(referent));
        return addr;
    }

    // Anything else needs a temporary to bind to, and only a const reference may
    // have one - [dcl.init.ref]/5. The refusals are separate: a type that does not
    // match, and a value with no address. An rvalue reference is allowed one.
    if (!referent->isConst() && !ref->isRValueReference()) {
        if (noAddressBecause != nullptr)
            src_.fail(pos, "'" + noAddressName + "' is " + noAddressBecause +
                           ", and has no address for a reference to hold - a "
                           "'const " + referent->unqualified()->describe() +
                           " &' would take a copy of it instead");
        // **A `?:` whose arms are lvalues of one type is an lvalue and binds**
        // - [expr.cond]/4, and it is lowered to `*(c ? &a : &b)`, which
        // reaches here as a dereference rather than a `Conditional`.
        if (dynamic_cast<const Conditional *>(init.get()) != nullptr)
            src_.fail(pos, "the arms of this '?:' are not both lvalues of one "
                           "type, so [expr.cond] makes it a value rather than "
                           "an object - and a value has no address for a "
                           "reference to bind to");
        if (isLvalue(*init))
            src_.fail(pos, what + " is '" + ref->describe() + "' and this is '" +
                           it->describe() + "' - a reference binds to the type "
                           "it names, and nothing is converted on the way in; a "
                           "'const " + referent->unqualified()->describe() +
                           " &' would take a converted copy");
        src_.fail(pos, what + " is '" + ref->describe() + "', and this is a "
                       "value with no address to bind to - a 'const " +
                       referent->unqualified()->describe() + " &' would take a "
                       "copy of it instead");
    }

    // **A class a call returns is an object already** - in its result slot - so the reference binds there,
    // not a copy made below (review of 1.25, fix 1: `T &&r = make();` copied, and its own object died late).
    // extendTemporary then keeps it, [class.temporary]/5; a derived result bound to a base is converted as below.
    if (it->unqualified()->isStructOrUnion() && referent->unqualified()->isStructOrUnion() &&
        (it->unqualified() == referent->unqualified() || accessibleBaseOffset(it, referent) > -1))
        if (const Call *c = producingCall(init.get()))
            if (c->resultSlot() != 0) {
                const Type *whole = it->unqualified();
                ExprPtr held(Var::local("$ret", c->resultSlot()));
                held->setType(whole);
                ExprPtr addr(new Unary('&', std::move(held)));
                addr->setType(types_.pointerTo(whole));
                ExprPtr at = convert(std::move(addr), types_.pointerTo(referent));
                const Type *atType = at->type();
                ExprPtr both(new Comma(std::move(init), std::move(at)));
                both->setType(atType);
                return both;
            }

    // **A derived class value bound by a const reference to a base**, `f(make())` for `f(const B &)`:
    // [dcl.init.ref]/5 binds the reference to the base subobject of the temporary, so the temporary
    // holds the whole D and the address handed over is its B's.
    if (it->unqualified()->isStructOrUnion() && referent->unqualified()->isStructOrUnion() &&
        it->unqualified() != referent->unqualified() && accessibleBaseOffset(it, referent) > -1) {
        const Type *whole = it->unqualified();
        const int wslot = allocateFrameSlot(whole);
        const std::string wtemp = ".ref" + std::to_string(refTemps_++);
        ExprPtr target(Var::local(wtemp, wslot));
        target->setType(whole);
        ExprPtr keep(new Assign(std::move(target), std::move(init)));
        keep->setType(whole);
        ExprPtr held(Var::local(wtemp, wslot));
        held->setType(whole);
        ExprPtr addr(new Unary('&', std::move(held)));
        addr->setType(types_.pointerTo(whole));
        ExprPtr base = convert(std::move(addr), types_.pointerTo(referent));
        const Type *baseType = base->type();
        ExprPtr both(new Comma(std::move(keep), std::move(base)));
        both->setType(baseType);
        return both;
    }
    // [dcl.init.ref]/5.4.2: the temporary is copy-initialised, so an array decays first - "hi" for `const char *const &`.
    if (it->isArray() && !referent->isArray()) init = decay(std::move(init));
    checkAssignable(*init, referent, pos, what);
    const Type *store = referent->unqualified();
    const Type *addrType = types_.pointerTo(referent);
    // `object` names a static one to copy into, a static reference's temporary (bindStaticReference).
    int slot = object.empty() ? allocateFrameSlot(store) : 0;
    std::string temp = ".ref" + std::to_string(refTemps_++);

    ExprPtr target(object.empty() ? Var::local(temp, slot) : Var::global(object));
    target->setType(store);
    ExprPtr keep(new Assign(std::move(target), convert(std::move(init), store)));
    keep->setType(store);

    ExprPtr held(object.empty() ? Var::local(temp, slot) : Var::global(object));
    held->setType(store);
    ExprPtr addr(new Unary('&', std::move(held)));
    addr->setType(addrType);

    ExprPtr both(new Comma(std::move(keep), std::move(addr)));
    both->setType(addrType);
    // **This copy is not registered for destruction, deliberately.**
    return both;
}

// **Block scope and namespace scope are separate questions**, because [basic.lookup.unqual] puts
// class scope between them: a member hides a global and is hidden by a local. objectRef asks both
// in order for the callers that are not inside a class and have no middle step to take.
ExprPtr Parser::objectRef(const std::string &name) {
    if (ExprPtr v = localRef(name)) return v;
    return globalRef(name);
}

// An ordinary member function of this name, beside which a member template is ranked rather
// than taken ([over.match.best]); a made specialization is not one.
bool Parser::hasOrdinaryMember(const Type *cls, const std::string &name) {
    const Type *ordinary = lookup_.findMemberOwner(cls->unqualified(), name);
    if (ordinary == nullptr) return false;
    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(ordinary->unqualified()->tag() + "::" + name))
        for (std::size_t k = 0; k < set->size(); k++)
            if (!lookup_.functions_[(*set)[k]].fromTemplate) return true;
    return false;
}

ExprPtr Parser::localRef(const std::string &name) {
    if (const Local *l = lookup_.findLocal(name)) {
        // [expr.prim.lambda]/12: a const local of the enclosing function, read in a lambda for its
        // value, is no odr-use and needs no capture - its value stands in (1.27, 2026-10-21, review of
        // 1.25, item 3: `[] { return k + 1; }` found no `k`).
        if (l->constantOnly) {
            ExprPtr n(new Num(l->constantValue));
            n->setType(l->type);
            // Recorded as a constant, as an enumerator is: the lowering reads the value the parser stood in (M3b.2).
            return resolve(std::move(n), resolvedAs(Resolved::Enumerator, l->type, std::string(), -1, l->constantValue));
        }
        Var *v = l->staticName.empty() ? Var::local(name, l->offset)
                                       : Var::global(l->staticName);
        v->setReadOnly(l->isConst);
        v->setNoAddress(l->isRegister);
        // A block-scope thread_local is reached directly; an `extern` one through its wrapper.
        if (l->isThreadLocal) tlsVar(v, l->tlsViaWrapper, l->tlsViaWrapper);
        ExprPtr n(v);
        n->setType(l->type);
        // A member of an anonymous union in a block: the union's type its record's owner, the slot they share (M3b.2).
        const Type *shared = nullptr;
        for (std::size_t k = 0; l->sharesSlot && k < locals_.size(); k++)
            if (!locals_[k].sharesSlot && locals_[k].offset == l->offset && locals_[k].type->isStructOrUnion()) shared = locals_[k].type;
        Resolved r = resolvedAs(Resolved::Local, l->type, l->staticName, l->serial, 0, shared);
        r.isThreadLocal = l->isThreadLocal;
        r.isVolatile = l->isVolatile;
        r.viaWrapper = v->viaWrapper();
        return resolve(useReference(std::move(n)), r);
    }
    return nullptr;
}

// An enumerator as the value it stands for, of its enumeration's type.
ExprPtr Parser::enumeratorValue(const EnumConst &e) {
    const Type *t = e.type != nullptr ? e.type : types_.intType();
    pendingConstant_ = !e.valueDependent ? std::string() : e.owner.empty() ? e.name : "-";
    ExprPtr n(new Num(e.value));
    n->setType(t);
    return resolve(std::move(n), resolvedAs(Resolved::Enumerator, t, std::string(), -1, e.value));
}

// `*this` in the member function being read, of the class `this` points at - its const included.
ExprPtr Parser::thisObject() {
    const Local *held = lookup_.findLocal("this");
    ExprPtr self(Var::local("this", held != nullptr ? held->offset : thisOffset_));
    const Type *selfType = held != nullptr ? held->type : types_.pointerTo(currentClass_);
    self->setType(selfType);
    ExprPtr obj(new Unary('*', std::move(self)));
    obj->setType(selfType->pointee());
    return obj;
}

// `*(effect, &obj)`: the effect, then obj as the lvalue the whole expression names - an assignment
// that answers its left operand, [expr.ass]/1, where obj is free of effects to be named twice.
ExprPtr Parser::namedAfter(ExprPtr effect, ExprPtr obj) {
    const Type *t = obj->type();
    ExprPtr at(new Unary('&', std::move(obj)));
    at->setType(types_.pointerTo(t));
    ExprPtr both(new Comma(std::move(effect), std::move(at)));
    both->setType(types_.pointerTo(t));
    ExprPtr named(new Unary('*', std::move(both)));
    named->setType(t);
    return named;
}

ExprPtr Parser::globalRef(const std::string &name) {
    if (const GlobalSym *g = lookup_.findGlobal(name)) {
        Var *v = Var::global(name);
        v->setSymbol(g->symbol);
        v->setReadOnly(g->isConst);
        if (g->isThreadLocal) tlsVar(v, g->tlsViaWrapper, g->tlsExternal);
        ExprPtr n(v);
        n->setType(g->type);
        // A reference at file scope is a slot holding an address, as a local
        // one is, so a mention of it is a dereference of the slot.
        Resolved r = resolvedAs(Resolved::Global, g->type, g->symbol);
        r.isConst = g->isConst;
        r.isThreadLocal = g->isThreadLocal;
        r.isVolatile = g->isVolatile;
        r.viaWrapper = v->viaWrapper();
        r.name = name;
        return resolve(useReference(std::move(n)), r);
    }
    return nullptr;
}

// A25: the member is in two base subobjects, and cl's C2385 is the answer.
void Parser::refuseAmbiguousMember(const Type *cls, const Member &m,
                                   std::size_t pos) {
    src_.fail(pos, "'" + m.name + "' is ambiguous in '" + cls->describe() +
                   "': more than one of its bases has a member of that name - "
                   "say which, as '" + m.declaredIn->localName() + "::" + m.name + "'");
}

// `c.A::x` and `p->A::get()` (A18): the name read as the member is a class -
// the object's own or a base of it - and the member follows the `::`. Answers
// that class with `name` moved on to the member, or null with nothing read.
const Type *Parser::qualifiedMemberScope(const Type *obj, std::string &name,
                                         std::size_t pos) {
    if (!peek().is("::") || peekAt(1).kind != TokenKind::Ident) return nullptr;
    std::string q = name;
    for (;;) {
        at_++;
        name = peek().text;
        at_++;
        if (!peek().is("::") || peekAt(1).kind != TokenKind::Ident) break;
        q += "::" + name;
    }
    const Type *cls = lookup_.findTypedef(q);
    if (cls == nullptr) cls = FindBase::named(obj, q);
    if (cls == nullptr || !cls->isStructOrUnion())
        src_.fail(pos, "'" + q + "' is not a class, so '" + q + "::" + name +
                       "' names no member of '" + obj->describe() + "'");
    cls = cls->unqualified();
    if (cls != obj->unqualified() && publicBaseOffset(obj, cls) < 0)
        src_.fail(pos, "'" + q + "' is not '" + obj->describe() + "' or a base "
                       "of it, so '" + q + "::" + name + "' is not one of its "
                       "members");
    return cls;
}

// [class.dtor]/14 and [expr.pseudo]: the object is the pointee for `->` and
// the operand itself for `.`; the name after `~` must be the object's type,
// its class, or a base of it - and for a scalar the whole thing is a no-op.
ExprPtr Parser::explicitDestructorCall(ExprPtr &object, std::size_t pos) {
    const bool arrow = peek().is("->");
    std::size_t k = 1;
    while (peekAt(k).kind == TokenKind::Ident && peekAt(k + 1).is("::")) k += 2;
    if (!peekAt(k).is("~") || peekAt(k + 1).kind != TokenKind::Ident) return nullptr;
    if (arrow && object->type()->unqualified()->isStructOrUnion()) return nullptr;
    at_++;
    std::string qualifier;
    while (peek().kind == TokenKind::Ident && peekAt(1).is("::")) {
        if (!qualifier.empty()) qualifier += "::";
        qualifier += peek().text;
        at_ += 2;
    }
    at_++;
    const std::string name = peek().text;
    at_++;
    expect("(");
    expect(")");

    ExprPtr n = std::move(object);
    if (arrow) n = decay(std::move(n));
    if (arrow && !n->type()->isPointer())
        src_.fail(pos, "'->' needs a pointer, not '" + n->type()->describe() + "'");
    const Type *obj = arrow ? n->type()->pointee() : n->type();
    const Type *plain = obj->unqualified();

    // **Which type the name means.** `~T` alone names T; `B::~B` names B,
    // which must be the object's class or a base; a typedef reaches either.
    const Type *named = nullptr;
    if (!qualifier.empty()) {
        named = lookup_.findTypedef(qualifier);
        if (named == nullptr && plain->isStructOrUnion())
            named = FindBase::named(plain, qualifier);
        if (named == nullptr)
            src_.fail(pos, "'" + qualifier + "' names no type, so '" + qualifier +
                           "::~" + name + "' names no destructor");
        const Type *inner = lookup_.findTypedef(name);
        if (name != localOf(named->unqualified()->tag()) &&
            (inner == nullptr || inner->unqualified() != named->unqualified()))
            src_.fail(pos, "'~" + name + "' is not the destructor of '" +
                           named->describe() + "'");
    } else {
        named = lookup_.findTypedef(name);
        if (named == nullptr && plain->isStructOrUnion() &&
            plain->localName() == name)
            named = plain;
        if (named == nullptr)
            src_.fail(pos, "'~" + name + "' names no type this compiler knows, "
                           "so it is not a destructor");
    }
    named = named->unqualified();

    // **[expr.pseudo]: a scalar has nothing to destroy**, and the only effect
    // is that the operand is evaluated - the pointer, or the object's address.
    // A read's `p->~T()` over a parameter: which type the name means is substitution's to hold.
    if (!plain->isStructOrUnion()) {
        if (patternBody_ && (dependentType(named) || dependentType(plain)) && qualifier.empty())
            destructorNames_[static_cast<std::uint32_t>(pos)] = named;     // the type substitution destroys (Templates::substShape)
        if (named != plain && !(patternBody_ && (dependentType(named) || dependentType(plain))))
            src_.fail(pos, "the pseudo-destructor '~" + name + "' does not name "
                           "the type of this object, which is '" +
                           plain->describe() + "'");
        ExprPtr done;
        if (!arrow && clonePure(*n) != nullptr) {
            done.reset(new Num(0LL));
            done->setType(types_.intType());
        } else if (!arrow && isGlvalue(*n)) {
            done.reset(new Unary('&', std::move(n)));
            done->setType(types_.pointerTo(obj));
        } else {
            done = std::move(n);
        }
        ExprPtr c(new Cast(types_.get(Kind::Void), std::move(done)));
        c->setType(types_.get(Kind::Void));
        return c;
    }

    if (named != plain && publicBaseOffset(plain, named) < 0)
        src_.fail(pos, "'" + named->describe() + "' is not '" + plain->describe() +
                       "' or a base of it, so '~" + name + "' cannot destroy this");
    const Type *cls = named;
    const Signature *dtor = destructorOf(cls);
    ExprPtr addr;
    if (arrow) {
        addr = std::move(n);
    } else if (clonePure(*n) != nullptr || isGlvalue(*n)) {
        addr.reset(new Unary('&', std::move(n)));
        addr->setType(types_.pointerTo(obj));
    } else {
        src_.fail(pos, "'.~" + name + "()' needs an object with an address");
    }
    // A class with nothing to run is the scalar case in a class's clothes.
    if (dtor == nullptr) {
        ExprPtr c(new Cast(types_.get(Kind::Void), std::move(addr)));
        c->setType(types_.get(Kind::Void));
        return c;
    }
    checkDestructorAccess(cls, *dtor, pos);
    const Type *thisType = types_.pointerTo(obj->isConst() ? types_.withConst(cls) : cls);
    if (cls != plain) addr = convert(std::move(addr), thisType);
    else addr->setType(thisType);

    // **A qualified call is never dispatched** - [expr.call]/1 - and an
    // unqualified one on a virtual destructor reaches the most derived one.
    if (!dtor->isVirtual || !qualifier.empty())
        return destructorCall(std::move(addr), *dtor, pos);
    const int slot = allocateFrameSlot(thisType);
    const std::string temp = ".dx" + std::to_string(refTemps_++);
    ExprPtr keep(Var::local(temp, slot));
    keep->setType(thisType);
    ExprPtr save(new Assign(std::move(keep), std::move(addr)));
    save->setType(thisType);
    ExprPtr call = virtualDestructorCall(temp, slot, thisType, cls, false, pos);
    const std::uint32_t reached = call->resolved();
    ExprPtr both(new Comma(std::move(save), std::move(call)));
    both->setType(types_.get(Kind::Void));
    both->setResolved(reached);    // the call's record on the node the syntax takes (C2)
    return both;
}

// **The syntax of one postfix step** (M2 step 2): what the token after the operand begins - a call, a subscript, a
// member, a `++` or `--` - taken before the loop's branch reads it, and noted on the result at the top of the next turn.
Parser::PostfixStep Parser::beginPostfix(const ExprPtr &n) const {
    PostfixStep st;
    st.pos = peek().pos;
    st.operand = syn(n);
    st.argGen = argGen_;
    if (peek().is("(")) { st.kind = syntax::Kind::Call; st.active = true; }
    else if (peek().is("[")) { st.kind = syntax::Kind::Subscript; st.active = true; }
    else if (peek().is("++") || peek().is("--")) { st.kind = syntax::Kind::Postfix; st.text = peek().text; st.active = true; }
    else if (peek().is(".") || peek().is("->")) {
        st.kind = syntax::Kind::Member;
        st.active = true;
        std::size_t k = 1;
        if (peekAt(k).is("template")) k++;
        st.text = peek().text;
        std::size_t q = k;
        while (peekAt(q).kind == TokenKind::Ident && peekAt(q + 1).is("::")) q += 2;
        if (q != k && peekAt(q).is("~")) {      // `p->S::~S()`: the qualifier and the destructor's name, all of it
            for (std::size_t i = k; i <= q + 1; i++) st.text += peekAt(i).text;
            st.nameAt = at_ + k;
            return st;
        }
        // `b->B::get()`: a qualified member function called, its whole name the callee's (M3b.2).
        if (q != k && peekAt(q).kind == TokenKind::Ident && (peekAt(q + 1).is("(") || peekAt(q + 1).is("<"))) {
            for (std::size_t i = k; i <= q; i++) st.text += peekAt(i).text;
            st.nameAt = at_ + q;
            return st;
        }
        if (peekAt(k).is("~")) { st.text += "~"; k++; }
        st.text += peekAt(k).text;
        st.nameAt = at_ + k;
    }
    return st;
}

ExprPtr Parser::notePostfix(ExprPtr n, PostfixStep &st) {
    if (!st.active) return n;
    st.active = false;
    std::vector<syntax::NodeId> kids(1, st.operand);
    switch (st.kind) {
        case syntax::Kind::Call: {
            kids.insert(kids.end(), callArgs_.begin(), callArgs_.end());
            n = note(std::move(n), syntax::Kind::Call, "", st.pos, kids);
            // `o.f()` over a dependent `o`: the replay's slot for a class it returns, if bound to one (R5-c, layFrame's 'M').
            if (patternBody_ && st.unlaid && st.operand.valid() && syntaxTree_.node(st.operand).kind == syntax::Kind::Member)
                logFrame('M', nullptr, 0, frameSize_, static_cast<int>(syn(n).v));
            if (patternBody_ && argsDependent_ && argGen_ != st.argGen) logFrame('I', nullptr, 0, frameSize_, static_cast<int>(syn(n).v));
            else if (patternBody_ && argGen_ != st.argGen && st.operand.valid() &&
                     (syntaxTree_.node(st.operand).kind == syntax::Kind::Name ||
                      (syntaxTree_.node(st.operand).kind == syntax::Kind::Unary && syntaxTree_.text(st.operand) == "*")) &&
                     dependentOperand(n->type()))     // `fp(x)`, `(*p)(x)` of a dependent callee: the replay's slots by it
                logFrame('I', nullptr, 0, frameSize_, static_cast<int>(syn(n).v));
            return n;
        }
        case syntax::Kind::Subscript:
            kids.push_back(st.index);
            return note(std::move(n), syntax::Kind::Subscript, "", st.pos, kids);
        case syntax::Kind::Member:
            // `o.f(x)` is read in one turn, so a member that read arguments is the callee of a call - its name past an
            // operator's spelling or a template-id's arguments, `o.operator+(1)` and `p->template pick<2>(1)` (M3b.2).
            if (argGen_ != st.argGen) {
                std::size_t j = st.nameAt + 1;
                std::string spelled;
                if (st.nameAt < at_ && tokens_[st.nameAt].is("operator")) j = operatorSpelled(j, spelled);
                else if (j < at_ && tokens_[j].is("<")) j = templateArgsEnd(j);
                if (j != 0 && j < at_ && tokens_[j].is("(")) {
                    std::vector<syntax::NodeId> call(1, syntaxTree_.add(syntax::Kind::Member, st.text, st.pos, kids));
                    noteCallee(call[0], n.get());
                    call.insert(call.end(), callArgs_.begin(), callArgs_.end());
                    n = note(std::move(n), syntax::Kind::Call, "", tokens_[j].pos, call);
                    if (patternBody_ && argsDependent_) logFrame('I', nullptr, 0, frameSize_, static_cast<int>(syn(n).v));
                    return n;
                }
            }
            return note(std::move(n), syntax::Kind::Member, st.text, st.pos, kids);
        default:
            return note(std::move(n), st.kind, st.text, st.pos, kids);
    }
}

ExprPtr Parser::postfix() {
    ExprPtr n = primary(current_);
    PostfixStep step;
    for (;;) {
        n = notePostfix(std::move(n), step);
        step = beginPostfix(n);
        std::size_t pos = peek().pos;
        if (dependentOperand(n->type()) && dependentPostfix(n->type(), step)) { n = zeroOf(dependentResult()); continue; }
        // A callee of dependent type: its arguments read, and a result of dependent type.
        if (peek().is("(") && dependentOperand(n->type(), false) && !n->type()->isFunction()) {
            at_++;
            n = finishCall("a dependent callee", "$pattern$", std::move(n), dependentResult(), std::vector<const Type *>(), true, pos);
            step.unlaid = true;
            continue;
        }

        // `f(1, 2)` where f is an object. **[over.call]: the call operator has to be
        // a non-static member function** - there is no non-member form of it - so the
        // candidate set is the class's own and memberCall's resolution is it.
        if (peek().is("(") && n->type()->unqualified()->isStructOrUnion()) {
            const Type *self = n->type();
            at_++;
            n = memberCall(std::move(n), self, "operator()", pos);
            continue;
        }

        // **A function lvalue - what a reference to a function reads as - is called through
        // its address**, [conv.func]: `&*slot`, which every backend takes as the slot's value.
        if (peek().is("(") && n->type()->isFunction()) {
            const Type *fp = types_.pointerTo(n->type());
            n.reset(new Unary('&', std::move(n)));
            n->setType(fp);
        }
        if (peek().is("(") && n->type()->isFunctionPointer()) {
            at_++;
            const Type *fn = n->type()->pointee();
            std::string called = n->type()->describe();
            // **A member function pointer's object, picked up here.** `o.*p` left the
            // address behind because no expression holds a pair; this is the one
            // place it is wanted, in front of the arguments as the callee's `this`.
            if (boundThis_ != nullptr && boundFn_ == fn) {
                ExprPtr self = std::move(boundThis_);
                boundFn_ = nullptr;
                std::vector<ExprPtr> args;
                args.push_back(std::move(self));
                std::vector<ExprPtr> written;
                parseArguments(written);
                for (std::size_t i = 0; i < written.size(); i++)
                    args.push_back(std::move(written[i]));
                std::vector<const Type *> full;
                // A const member's `this` points at a const object (M1 L9).
                const Type *voidType = types_.get(Kind::Void);
                full.push_back(types_.pointerTo(fn->isConstThisFn() ? types_.withConst(voidType) : voidType));
                for (std::size_t i = 0; i < fn->params().size(); i++)
                    full.push_back(fn->params()[i]);
                // A call through a member function pointer is a member call, and the
                // Microsoft ABI's answers - `this` first, a hidden return pointer for
                // a class of any size - follow the call and not the spelling.
                n = completeCall(called, std::string(), std::move(n),
                                 fn->returns(), full, fn->isVariadicFn(), pos,
                                 std::move(args), true);
                continue;
            }
            n = finishCall(called, called, std::move(n), fn->returns(),
                           fn->params(), fn->isVariadicFn(), pos);
            continue;
        }

        if (peek().is("[")) {
            at_++;
            ExprPtr index = expr();
            step.index = syn(index);
            expect("]");
            // **A class is subscripted by its own operator, not by pointer arithmetic.**
            const Type *subscripted = n->type()->unqualified();
            // [over.built]/14: `T &operator[](std::ptrdiff_t, T *)` - a class with one conversion to an
            // integer in front of a pointer or an array is the subscript written the other way round,
            // `a[arr]` for `arr[a]` (1.27, 2026-10-21, review of 1.25, item 3).
            if (subscripted->isStructOrUnion() &&
                (index->type()->unqualified()->isPointer() || index->type()->unqualified()->isArray()) &&
                lookup_.findMemberOwner(subscripted, "operator[]") == nullptr) {
                const Signature *asInteger = soleNumericConversion(subscripted);
                if (asInteger != nullptr && asInteger->returns->unqualified()->isInteger()) {
                    n.swap(index);
                    subscripted = n->type()->unqualified();
                }
            }
            if (subscripted->isStructOrUnion()) {
                if (lookup_.findMemberOwner(subscripted, "operator[]") == nullptr)
                    src_.fail(pos, "'" + subscripted->describe() + "' is "
                                   "subscripted here and declares no "
                                   "'operator[]' - a class is not an array, so "
                                   "there is no built-in meaning to fall back "
                                   "on");
                std::vector<ExprPtr> args;
                args.push_back(std::move(index));
                // The index is the call's one argument: a read asks of it, not of the arguments of the call read last.
                argsDependent_ = dependentOperand(args[0]->type());
                // The type is read out first: `n` is moved into the call, and
                // the order the two arguments are evaluated in is not fixed.
                const Type *objectType = n->type();
                n = memberCallWith(std::move(n), objectType, "operator[]", pos,
                                   std::move(args));
                continue;
            }
            ExprPtr sum = arithmetic(BinOp::Add, std::move(n), std::move(index), pos);
            if (!sum->type()->isPointer())
                src_.fail(pos, "subscript needs an array or a pointer");
            const Type *elem = sum->type()->pointee();
            ExprPtr deref(new Unary('*', std::move(sum)));
            deref->setType(elem);
            n = std::move(deref);
            continue;
        }

        // `p->~T()` and `o.~T()` are read before either member path, which
        // want a name where the `~` is.
        if (peek().is("->") || peek().is(".")) {
            if (ExprPtr done = explicitDestructorCall(n, pos)) {
                n = std::move(done);
                continue;
            }
        }

        if (peek().is("->")) {
            at_++;
            // **[over.ref]: a class on the left of `->` is asked for a
            // pointer, and the answer is asked again.**
            const syntax::NodeId asked = syn(n);
            std::vector<std::uint32_t> hopCalls;
            for (int hops = 0; n->type()->unqualified()->isStructOrUnion(); hops++) {
                const Type *held = n->type()->unqualified();
                if (lookup_.findMemberOwner(held, "operator->") == nullptr)
                    src_.fail(pos, "'->' needs a pointer, and '" +
                                   held->describe() + "' is a class that "
                                   "declares no 'operator->' to get one from");
                if (hops == 16)
                    src_.fail(pos, "'operator->' on '" + held->describe() +
                                   "' keeps answering with a class that has "
                                   "one too - [over.ref] applies it again each "
                                   "time, so this never reaches a pointer");
                std::vector<ExprPtr> args;
                argsDependent_ = false;     // no arguments: not the last call's
                const Type *objectType = n->type();
                n = memberCallWith(std::move(n), objectType, "operator->", pos,
                                   std::move(args));
                if (n->resolved() != 0) hopCalls.push_back(n->resolved());
            }
            if (!hopCalls.empty() && asked.valid()) arrowCalls_[asked.v] = hopCalls;
            if (!n->type()->isPointer() || !n->type()->pointee()->isStructOrUnion())
                src_.failProgram(pos, "'->' needs a pointer to a struct or union, not '" + n->type()->describe() + "'",
                                 patternBody_ && !dependentType(n->type()));
            const Type *obj = n->type()->pointee();
            ExprPtr deref(new Unary('*', std::move(n)));
            deref->setType(obj);
            n = std::move(deref);
            // [temp.names]/4: `p->template f<3>()` - the keyword only says a `<` opens arguments, which
            // token replay already knows; it is read and dropped, as `typename` is.
            consume("template");
            std::string name = declaredName("a member name");
            const Type *scope = qualifiedMemberScope(obj, name, pos);
            const int adjust = scope == nullptr || scope == obj->unqualified()
                             ? 0 : publicBaseOffset(obj, scope);
            const Type *in = scope != nullptr ? scope : obj;
            // **A member function template**, `p->head<3>()` - told from `<` as
            // a comparison only because the member is a registered template.
            if ((peek().is("<") || (peek().is("(") && !hasOrdinaryMember(obj, name))) &&
                memberTemplateOwner(obj, name) != nullptr) {
                n = memberTemplateCall(std::move(n), obj, name, pos);
                continue;
            }
            // **A data member that is itself callable**: `p.H(i, j)` reaches H
            // and then applies its operator(), where `p.f(i)` calls a member
            // function f.
            if (lookup_.findMemberOwner(in->unqualified(), name) != nullptr &&
                consume("(")) {
                // A qualified call is never dispatched - [expr.call]/1.
                std::vector<ExprPtr> args;
                parseArguments(args);
                n = memberCallWith(std::move(n), obj, name, pos, std::move(args),
                                   scope);
                continue;
            }
            // **`p->count` where count is static** names the one shared
            // object, and the expression on the left is still evaluated -
            // [expr.ref] says so - which is what the comma is for.
            if (const Type::StaticMember *s = in->findStaticMember(name)) {
                ExprPtr one = staticMemberRef(in, *s, in->tag(), pos);
                // [expr.ref] evaluates the object expression even though what the
                // whole thing names is the one shared object. Where it is pure
                // there is nothing to evaluate, and dropping it leaves an lvalue.
                if (clonePure(*n) == nullptr) {
                    const Type *st = one->type();
                    const std::uint32_t res = one->resolved();
                    ExprPtr both(new Comma(std::move(n), std::move(one)));
                    both->setType(st);
                    both->setResolved(res);
                    one = std::move(both);
                }
                n = std::move(one);
                continue;
            }
            const Member *m = in->findMember(name);
            if (!m && leftOutBase(in)) { n = zeroOf(dependentResult()); continue; }
            if (!m) src_.fail(pos, "'" + in->describe() + "' has no member '" + name + "'");
            if (m->ambiguous) refuseAmbiguousMember(in, *m, pos);
            checkAccessible(obj, *m, pos);
            // A member of a virtual base is not at a constant offset. The test
            // comes first because the call consumes the object: asking
            // unconditionally moved `n` away from every ordinary access too.
            if (m->inVirtualBase != nullptr) {
                refuseVirtualBaseMember(obj, *m, name, pos);
                if (ExprPtr viaVb = classes_.virtualBaseMember(std::move(n), obj, *m)) {
                    const Type *reached = viaVb->type();
                    n = resolve(std::move(viaVb), resolvedAs(Resolved::Member, reached, name, m->offset, 0, m->declaredIn));
                    continue;
                }
            }
            ExprPtr acc(new MemberAccess(std::move(n), name, m->offset + adjust,
                                         m->width, m->bitOffset));
            const Resolved record = memberRecord(obj, *m, name, adjust);
            acc->setType(record.type);
            // A reference member holds an address, so reading one is a
            // dereference - the same `useReference` every mention of a
            // reference local already goes through; the record goes on what is read.
            acc = resolve(useReference(std::move(acc)), record);
            n = std::move(acc);
            continue;
        }

        if (peek().is("++") || peek().is("--")) {
            bool up = peek().is("++");
            at_++;
            n = incDec(std::move(n), up, false, pos);
            continue;
        }

        if (peek().is(".")) {
            at_++;
            if (!n->type()->isStructOrUnion())
                src_.failProgram(pos, "'.' needs a struct or union, not '" + n->type()->describe() + "'",
                                 patternBody_ && !dependentType(n->type()));
            const Type *obj = n->type();
            // [temp.names]/4: `p->template f<3>()` - the keyword only says a `<` opens arguments, which
            // token replay already knows; it is read and dropped, as `typename` is.
            consume("template");
            std::string name = declaredName("a member name");
            const Type *scope = qualifiedMemberScope(obj, name, pos);
            const int adjust = scope == nullptr || scope == obj->unqualified()
                             ? 0 : publicBaseOffset(obj, scope);
            const Type *in = scope != nullptr ? scope : obj;
            // **A member function template**, `v.head<3>()`.
            if ((peek().is("<") || (peek().is("(") && !hasOrdinaryMember(obj, name))) &&
                memberTemplateOwner(obj, name) != nullptr) {
                n = memberTemplateCall(std::move(n), obj, name, pos);
                continue;
            }
            // **A data member that is itself callable**: `p.H(i, j)` reaches H
            // and then applies its operator(), where `p.f(i)` calls a member
            // function f.
            if (lookup_.findMemberOwner(in->unqualified(), name) != nullptr &&
                consume("(")) {
                // A qualified call is never dispatched - [expr.call]/1.
                std::vector<ExprPtr> args;
                parseArguments(args);
                n = memberCallWith(std::move(n), obj, name, pos, std::move(args),
                                   scope);
                continue;
            }
            // **`p->count` where count is static** names the one shared
            // object, and the expression on the left is still evaluated -
            // [expr.ref] says so - which is what the comma is for.
            if (const Type::StaticMember *s = in->findStaticMember(name)) {
                ExprPtr one = staticMemberRef(in, *s, in->tag(), pos);
                // [expr.ref] evaluates the object expression even though what the
                // whole thing names is the one shared object. Where it is pure
                // there is nothing to evaluate, and dropping it leaves an lvalue.
                if (clonePure(*n) == nullptr) {
                    const Type *st = one->type();
                    const std::uint32_t res = one->resolved();
                    ExprPtr both(new Comma(std::move(n), std::move(one)));
                    both->setType(st);
                    both->setResolved(res);
                    one = std::move(both);
                }
                n = std::move(one);
                continue;
            }
            const Member *m = in->findMember(name);
            if (!m && leftOutBase(in)) { n = zeroOf(dependentResult()); continue; }
            if (!m) src_.fail(pos, "'" + in->describe() + "' has no member '" + name + "'");
            if (m->ambiguous) refuseAmbiguousMember(in, *m, pos);
            checkAccessible(obj, *m, pos);
            // A member of a virtual base is not at a constant offset. The test
            // comes first because the call consumes the object: asking
            // unconditionally moved `n` away from every ordinary access too.
            if (m->inVirtualBase != nullptr) {
                refuseVirtualBaseMember(obj, *m, name, pos);
                if (ExprPtr viaVb = classes_.virtualBaseMember(std::move(n), obj, *m)) {
                    const Type *reached = viaVb->type();
                    n = resolve(std::move(viaVb), resolvedAs(Resolved::Member, reached, name, m->offset, 0, m->declaredIn));
                    continue;
                }
            }
            // [expr.ref]/4: a non-reference member of an rvalue object is an xvalue - `std::move(s).s`
            // and `make().s` bind `std::string &&` (1.27, 2026-10-21, review of 1.25, item 3: they
            // were lvalues, and `take(const std::string &)` took them).
            const bool objectIsRvalue = n->isXvalue() || !isLvalue(*n);
            ExprPtr acc(new MemberAccess(std::move(n), name, m->offset + adjust,
                                         m->width, m->bitOffset));
            const Resolved record = memberRecord(obj, *m, name, adjust);
            acc->setType(record.type);
            if (objectIsRvalue && !m->type->isReference()) acc->setXvalue();
            // A reference member holds an address, so reading one is a
            // dereference - the same `useReference` every mention of a
            // reference local already goes through; the record goes on what is read.
            acc = resolve(useReference(std::move(acc)), record);
            n = std::move(acc);
            continue;
        }

        return n;
    }
}

// **The syntax of a prefix operator** (M2 step 2): unaryNode reads the operand and reports its node in unaryOperand_,
// saved round the call because an operand's own operators nest; the result is noted as the operator applied to it.
// A keyword's form - sizeof, new, a named cast - over the expressions it read; with none, its tokens are its text.
Parser::KeywordForm Parser::unaryForm() {
    KeywordForm f;
    f.start = at_;
    f.mark = syntaxTree_.size();
    f.e = unaryNode();
    return f;
}

ExprPtr Parser::noteKeywordForm(syntax::Kind kind, KeywordForm f) {
    const std::size_t pos = tokens_[f.start].pos;
    std::vector<syntax::NodeId> parts = syntaxTree_.adopt(f.mark, pos, at_ > 0 ? tokens_[at_ - 1].pos : pos);
    // The text is the tokens up to the operand - all of them where there is none, the type of a cast where there is.
    // A lambda's text is its whole token span whichever read records it, so a rewound read dedups (M2.15).
    std::size_t end = parts.empty() || kind == syntax::Kind::Lambda ? at_ : f.start + 1;
    if (kind == syntax::Kind::Cast)
        for (int depth = 0; end < at_ && !(depth == 0 && tokens_[end].is("(")); end++)
            depth += tokens_[end].is("<") ? 1 : tokens_[end].is(">") ? -1 : 0;
    if (kind == syntax::Kind::Lambda) {
        for (std::size_t i = 0; i < lambdaBodies_.size(); i++) {
            bool held = false;
            for (std::size_t k = 0; k < parts.size() && !held; k++) held = parts[k].v == lambdaBodies_[i].v;
            if (held) continue;
            syntaxTree_.release(lambdaBodies_[i]);
            parts.push_back(lambdaBodies_[i]);
        }
        lambdaBodies_.clear();
    }
    std::string text = tokens_[f.start].text;
    for (std::size_t k = f.start + 1; k < end; k++) {
        const bool words = tokens_[k].kind != TokenKind::Punct && tokens_[k - 1].kind != TokenKind::Punct;
        text += (words ? " " : "") + tokens_[k].text;
    }
    if (!f.e) { syntaxTree_.add(kind, text, pos, parts); return std::move(f.e); }
    f.e->setSyntax(syntaxTree_.add(kind, text, pos, parts));
    if (kind == syntax::Kind::Sizeof && text.compare(0, 6, "typeid") == 0) {
        noteValue(f.e.get());
        if (pendingTypeidDynamic_ || !pendingTypeid_.empty()) typeidFacts_[f.e->syntax().v] = pendingTypeid_;
        pendingTypeid_.clear();
        pendingTypeidDynamic_ = false;
    }
    if (kind == syntax::Kind::New || kind == syntax::Kind::Delete || kind == syntax::Kind::Throw || kind == syntax::Kind::Lambda || kind == syntax::Kind::Call ||
        (kind == syntax::Kind::Cast && (text.find('&') != std::string::npos || text.compare(0, 12, "dynamic_cast") == 0)))
        noteValue(f.e.get());
    if (kind == syntax::Kind::Cast && text.compare(0, 12, "dynamic_cast") == 0) {
        if (pendingDynCast_.kind != 0) dynCastFacts_[f.e->syntax().v] = pendingDynCast_;
        pendingDynCast_ = DynCastFacts{ std::string(), std::string(), 0 };
        if (pendingDynTo_ != nullptr) {
            dynCastWaits_[f.e->syntax().v] = pendingDynTo_;
            if (frameLog_ != nullptr && !frameLog_->empty() && frameLog_->back().name == ".dyn") frameLog_->back().node = f.e->syntax().v;
        }
        pendingDynTo_ = nullptr;
    }
    if (kind == syntax::Kind::New || kind == syntax::Kind::Delete) {
        if (pendingNew_.guardMark >= 0 && frameLog_ != nullptr && static_cast<std::size_t>(pendingNew_.guardMark) < frameLog_->size())
            (*frameLog_)[static_cast<std::size_t>(pendingNew_.guardMark)].serial = static_cast<int>(f.e->syntax().v);
        newFacts_[f.e->syntax().v] = pendingNew_;
        pendingNew_ = NewFacts();
    }
    if (kind == syntax::Kind::Lambda && pendingLambda_.simple) lambdaFacts_[f.e->syntax().v] = pendingLambda_;
    if (kind == syntax::Kind::Lambda) pendingLambda_ = LambdaFacts();
    if (kind == syntax::Kind::Sizeof)
        if (const Num *folded = dynamic_cast<const Num *>(f.e.get()))
            keywordValues_[f.e->syntax().v] = std::make_pair(folded->value(), folded->type());
    if (kind == syntax::Kind::Sizeof && pendingSizeof_ != nullptr) sizeofTypes_[f.e->syntax().v] = pendingSizeof_;
    if (kind == syntax::Kind::Sizeof && pendingPackSized_) packSized_.insert(f.e->syntax().v);
    if (kind == syntax::Kind::Sizeof) pendingSizeof_ = nullptr, pendingPackSized_ = false;
    if (kind == syntax::Kind::Cast) noteTemporarySlot(f.e.get());    // `static_cast<T>(v)` through T's converting constructor
    // A named cast to a scalar or a class is the conversion it names; one to a reference is a glvalue, left unrecorded.
    // A member pointer's operand is often `&C::m`, so only a reference type-id, `&>`, leaves one unrecorded.
    if (kind == syntax::Kind::Cast && text.compare(0, 12, "dynamic_cast") != 0 && f.e->type() != nullptr &&
        (text.find('&') == std::string::npos || (f.e->type()->isMemberPointer() && text.find("&>") == std::string::npos)) &&
        (f.e->type()->isVoid() || f.e->type()->isScalar() || f.e->type()->isMemberPointer() || f.e->type()->isStructOrUnion() ||
         (patternBody_ && dependentType(f.e->type()))))     // a read's `static_cast<T>`, T as written (Templates::valueCast)
        castTypes_[f.e->syntax().v] = f.e->type();
    // A static_cast, const_cast or reinterpret_cast to a reference names its operand, typed as the cast leaves it (M2.12o);
    // a read's to a dependent `T &&` is a zero of T (staticCast), its category the written `&&` (Templates::castUnder).
    if (kind == syntax::Kind::Cast && text.find("&>") != std::string::npos && f.e->type() != nullptr &&
        (text.compare(0, 12, "static_cast<") == 0 || text.compare(0, 11, "const_cast<") == 0 ||
         text.compare(0, 17, "reinterpret_cast<") == 0))
        refCastTypes_[f.e->syntax().v] = std::make_pair(f.e->type(), f.e->isXvalue() || (patternBody_ && text.compare(text.size() - 3, 3, "&&>") == 0));
    return std::move(f.e);
}

ExprPtr Parser::unary() {
    static const char *const kPrefix[] = { "+", "-", "!", "~", "&", "*", "++", "--" };
    const char *op = nullptr;
    for (const char *k : kPrefix)
        if (peek().is(k)) { op = k; break; }
    if (op == nullptr) {
        static const struct { const char *word; syntax::Kind kind; } kWords[] = {
            { "sizeof", syntax::Kind::Sizeof }, { "alignof", syntax::Kind::Sizeof }, { "noexcept", syntax::Kind::Sizeof },
            { "new", syntax::Kind::New }, { "delete", syntax::Kind::Delete },
        };
        for (const auto &w : kWords)
            if (peek().is(w.word)) return noteKeywordForm(w.kind, unaryForm());
        return unaryNode();
    }
    const std::size_t pos = peek().pos;
    const syntax::NodeId outer = unaryOperand_;
    unaryOperand_ = syntax::NodeId();
    ExprPtr r = unaryNode();
    const syntax::NodeId operand = unaryOperand_;
    unaryOperand_ = outer;
    return note(std::move(r), syntax::Kind::Unary, op, pos, {operand});
}

ExprPtr Parser::unaryNode() {
    std::size_t pos = peek().pos;

    // Unary `+` is a no-op on a built-in operand and is not one on a class, where
    // [over.match.oper] makes it a call to `operator+` with no argument. There is no
    // path to that yet, so the *use* is refused rather than passed through.
    if (consume("+")) {
        ExprPtr v = castExpr();
        unaryOperand_ = syn(v);
        if (ExprPtr call = overloadedUnary("+", v, pos)) return call;
        v = decay(std::move(v));
        v = contextualScalar(std::move(v), pos, "unary '+'");
        // [expr.unary.op]/7: the integral promotion applies, so `+c` is an int.
        if (v->type()->isArithmetic()) {
            const Type *t = promote(v->type());
            if (t != v->type()) v = convert(std::move(v), t);
        }
        v->setDeclCategory(Expr::Category::Prvalue);   // `+t` is a value, not t
        return v;
    }

    if (peek().is("++") || peek().is("--")) {
        bool inc = peek().is("++");
        at_++;
        ExprPtr operand = unary();
        unaryOperand_ = syn(operand);
        const bool scalar = !operand->type()->unqualified()->isStructOrUnion();
        ExprPtr r = incDec(std::move(operand), inc, true, pos);
        if (scalar) r->setDeclCategory(Expr::Category::Lvalue);   // [expr.pre.incr]/1
        return r;
    }
    if (consume("~")) {
        ExprPtr v = castExpr();
        unaryOperand_ = syn(v);
        if (ExprPtr call = overloadedUnary("~", v, pos)) return call;
        v = decay(std::move(v));
        refuseScopedOperand(v->type(), nullptr, "~", pos);
        if (!v->type()->isInteger())
            src_.fail(pos, "'~' needs an integer, not '" + v->type()->describe() + "'");
        const Type *t = promote(v->type());
        ExprPtr ones(new Num(-1LL));
        ones->setType(t);
        ExprPtr n(new Binary(BinOp::BitXor, convert(std::move(v), t), std::move(ones)));
        n->setType(t);
        return n;
    }
    if (consume("!")) {
        ExprPtr v = castExpr();
        unaryOperand_ = syn(v);
        if (unaryOperand_.valid() && dependentOperand(v->type(), false)) scopedChecks_[unaryOperand_.v] = types_.get(Kind::Bool);     // as contextualScalar
        if (ExprPtr call = overloadedUnary("!", v, pos)) return call;
        v = decay(std::move(v));
        v = contextualScalar(std::move(v), pos, "'!'");
        ExprPtr node(new Unary('!', std::move(v)));
        node->setType(rules().truthType());   // [expr.unary.op]/9; int in C90
        return node;
    }
    if (consume("-")) {
        ExprPtr v = castExpr();
        unaryOperand_ = syn(v);
        if (ExprPtr call = overloadedUnary("-", v, pos)) return call;
        v = decay(std::move(v));
        refuseScopedOperand(v->type(), nullptr, "-", pos);
        if (!v->type()->isArithmetic())
            src_.fail(pos, "unary '-' needs a number, not '" + v->type()->describe() + "'");
        const Type *t = promote(v->type());
        ExprPtr n(new Unary('-', convert(std::move(v), t)));
        n->setType(t);
        return n;
    }
    if (consume("&")) {
        // **`&S::x` - a pointer to a member, which is an offset and not an address.**
        // Read here because nothing else would: `primary`'s qualified-name path answers
        // for a *static* member. Every `Name::` but the last is the class (A20, nested).
        std::size_t q = 0;
        std::string qualified;
        while (peekAt(q).kind == TokenKind::Ident && peekAt(q + 1).is("::") &&
               peekAt(q + 2).kind == TokenKind::Ident) {
            qualified += (q == 0 ? "" : "::") + peekAt(q).text;
            q += 2;
        }
        if (q > 0) {
            const std::string memberName = peekAt(q).text;
            if (const Type *cls = lookup_.findTypedef(qualified))
                if (cls->isStructOrUnion()) {
                    if (const Member *m = cls->findMember(memberName)) {
                        checkAccessible(cls, *m, pos);
                        at_ += q + 1;
                        ExprPtr off(new Num(static_cast<long long>(m->offset)));
                        off->setType(types_.memberPointerTo(cls, m->type));
                        // The record carries the offset, which the SSA lowering reads as the value (M3b.2).
                        return resolve(std::move(off), resolvedAs(Resolved::Value, types_.memberPointerTo(cls, m->type), std::string(),
                                                                  -1, static_cast<long long>(m->offset)));
                    }
                    // `&S::f` for a member function: the ABI's pair, built in
                    // a slot of this frame the way a class temporary is.
                    const std::string key = cls->tag() + "::" + memberName;
                    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key)) {
                        const Signature *picked = set->size() > 1 ? pickByTarget(*set, cls, overloadTarget_)
                                                                  : nullptr;
                        if (set->size() > 1 && picked == nullptr && overloadArgument_) {
                            at_ += q + 1;
                            return overloadPlaceholder(*set, key, cls, pos);
                        }
                        if (set->size() > 1 && picked == nullptr)
                            src_.fail(pos, "'" + key + "' names " +
                                           std::to_string(set->size()) +
                                           " functions, and which one this is "
                                           "cannot be told from the use alone");
                        const Signature &f = picked != nullptr ? *picked : lookup_.functions_[(*set)[0]];
                        const std::size_t namePos = peek().pos;
                        at_ += q + 1;
                        ExprPtr made = memberFunctionAddress(cls, f, key, pos);
                        // A static one's operand is its name, the function it resolved to, as `&f` records a free one.
                        if (f.isStaticMember && made && made->resolved() != 0) {
                            unaryOperand_ = syntaxTree_.add(syntax::Kind::Name, key, namePos);
                            resolutions_[unaryOperand_.v] = resolvedTable_[made->resolved()];
                        }
                        return made;
                    }
                    // `&Outer::K` for a static member: the object itself, whose value a plain mention
                    // folds to a constant - [class.static.data]/3 wants its definition for this (1.27,
                    // 2026-10-21, review of 1.25, item 3: the folded constant had no address).
                    if (const Type::StaticMember *s = cls->findStaticMember(memberName))
                        if (!s->isThreadLocal) {
                            if (s->access != Access::Public && !insideAccessOf(cls, s->access) &&
                                !isFriendOf(cls))
                                src_.fail(pos, "'" + cls->tag() + "::" + s->name + "' is " +
                                               (s->access == Access::Private ? "private" : "protected"));
                            const std::size_t namePos = peek().pos;
                            at_ += q + 1;
                            if (unevaluated_ == 0 && !patternUses_) usedStaticMembers_.insert(s->symbol);
                            Var *sv = Var::global(cls->tag() + "::" + s->name);
                            sv->setSymbol(s->symbol);
                            ExprPtr object(sv);
                            object->setType(s->type);
                            // Its operand is the static member's name, recorded as staticMemberRef records one.
                            object = note(resolve(useReference(std::move(object)),
                                                  resolvedAs(Resolved::StaticMember, s->type, s->symbol, -1, 0, cls)),
                                          syntax::Kind::Name, qualified + "::" + memberName, namePos);
                            unaryOperand_ = syn(object);
                            const Type *of = object->type();
                            ExprPtr addr(new Unary('&', std::move(object)));
                            addr->setType(types_.pointerTo(of));
                            return addr;
                        }
                }
        }
        ExprPtr v = castExpr();
        unaryOperand_ = syn(v);
        // `&f` for an overloaded f as an argument is the set itself, still waiting for its parameter.
        if (overloadArgOf(*v) != nullptr) return v;
        // Only when the class declared one.
        if (ExprPtr call = overloadedUnary("&", v, pos)) return call;
        // **`&f` and `f` are the same thing for a function.** [conv.func] has already
        // turned the designator into a pointer, so taking its address again built a
        // pointer to a pointer. `&p` for a variable is an ordinary address-of.
        if (const Unary *decayed = dynamic_cast<const Unary *>(v.get()))
            if (decayed->op() == '&' && v->type()->isPointer() &&
                v->type()->pointee()->isFunction())
                return v;
        std::string unaddressedName;
        const NoAddress unaddressed = noAddressOf(*v, unaddressedName);
        if (unaddressed == NoAddress::BitField)
            src_.fail(pos, "'" + unaddressedName + "' is a bit-field, and a "
                           "bit-field has no address");
        if (unaddressed == NoAddress::Register)
            src_.fail(pos, "'" + unaddressedName + "' is register, and a register "
                           "object has no address - drop the register");
        if (dynamic_cast<const Conditional *>(v.get()) != nullptr)
            src_.fail(pos, "'?:' is not an lvalue, and its address cannot be "
                           "taken - assign it to something first");
        if (dynamic_cast<const Call *>(v.get()) != nullptr)
            src_.fail(pos, "a call is not an lvalue, and its address cannot be "
                           "taken - assign it to something first");
        const Type *of = v->type();
        ExprPtr n(new Unary('&', std::move(v)));
        n->setType(types_.pointerTo(of));
        return n;
    }
    if (consume("*")) {
        ExprPtr v = castExpr();
        unaryOperand_ = syn(v);
        if (ExprPtr call = overloadedUnary("*", v, pos)) return call;
        v = decay(std::move(v));
        if (!v->type()->isPointer())
            src_.fail(pos, "'*' needs a pointer, not '" + v->type()->describe() + "'");

        if (v->type()->pointee()->isFunction()) return v;
        const Type *elem = v->type()->pointee();
        if (elem->isVoid()) src_.fail(pos, "'void *' cannot be dereferenced");
        ExprPtr n(new Unary('*', std::move(v)));
        n->setType(elem);
        return n;
    }
    if (peek().is("new")) {
        std::size_t pos = peek().pos;
        auto made = newExpression((at_++, pos));     // [expr.new]/1: a prvalue, whatever slot holds the pointer
        made->setDeclCategory(Expr::Category::Prvalue); return made;
    }
    if (peek().is("delete")) {
        std::size_t pos = peek().pos;
        at_++;
        return deleteExpression(pos);
    }

    // `sizeof...(Ts)` and `sizeof...(args)` - how many, not how big. Both
    // spellings name the same pack: the parameter and the function parameter
    // made from it are one entry here.
    if (peek().is("sizeof") && peekAt(1).is("...")) {
        const std::size_t spos = peek().pos;
        at_ += 2;
        expect("(");
        if (peek().kind != TokenKind::Ident)
            src_.fail(peek().pos, "'sizeof...' takes the name of a parameter "
                                  "pack");
        packCounted_.insert(at_);
        auto pack = packs_.find(peek().text);
        const Local *own = pack == packs_.end() && patternBody_ ? lookup_.findLocal(peek().text) : nullptr;
        if (own != nullptr && own->type->kind() == Kind::PackExpansion) {    // a read's `sizeof...(args)`: how many is substitution's
            at_++;
            expect(")");
            return zeroOf(dependentResult());
        }
        if (pack == packs_.end())
            src_.fail(peek().pos, "'" + peek().text + "' is not a parameter "
                                  "pack");
        const long long n = static_cast<long long>(pack->second.types.size());
        // A read for one length of the pack counts its members; a pattern's one stand-in is no count.
        pendingPackSized_ = patternBody_;
        for (const Type *m : pack->second.types) pendingPackSized_ = pendingPackSized_ && (TypeTable::isPackMember(m) || !dependentType(m));
        at_++;
        expect(")");
        (void)spos;
        ExprPtr n2(new Num(n));
        n2->setType(types_.get(target_.sizeType()));
        return n2;
    }

    // **`noexcept(e)` - a question about `e`, answered without running it.** The
    // operand is parsed for its meaning and thrown away as `sizeof`'s is; what is
    // kept is whether anything in it could throw, counted by `mayThrow_`.
    if (peek().is("noexcept") && peekAt(1).is("(")) {
        at_ += 2;
        const int outer = mayThrow_;
        mayThrow_ = 0;
        // Unevaluated: what it accumulates goes back. [expr.unary.noexcept]/2
        Discarded held(this);
        Unevaluated unevaluated(this);
        const std::size_t tempsBefore = pendingTemps_.size();
        (void) expr();
        bool quiet = mayThrow_ == 0;
        // [expr.unary.noexcept]/3 with [except.spec]: the operand's temporaries are destroyed in it, so a
        // destructor of theirs that may throw makes it potentially-throwing - `noexcept(Throwing())` for
        // a `~Throwing() noexcept(false)` is false, as cl has it (1.27, 2026-10-21, review of 1.25, item 3).
        for (std::size_t i = tempsBefore; quiet && i < pendingTemps_.size(); i++) {
            const Type *made = pendingTemps_[i].type;
            if (made == nullptr || !made->unqualified()->isStructOrUnion()) continue;
            const Signature *dtor = destructorOf(made->unqualified());
            if (dtor != nullptr && !dtor->isNoexcept) quiet = false;
        }
        mayThrow_ = outer;
        expect(")");
        return typedAs(make_owned<Num>(static_cast<long long>(quiet ? 1 : 0)), types_.get(Kind::Bool));
    }

    // `alignof(T)` - [expr.alignof] takes a type-id and nothing else; the
    // answer is the type's alignment requirement, as sizeof's is its size.
    if (peek().is("alignof")) {
        at_++;
        expect("(");
        StorageClass sc;
        const Type *measured = declarator(specifiers(&sc), true).type;
        expect(")");
        if (measured->isReference()) measured = measured->referent();
        if (patternBody_ && !currentFunction_.empty() && dependentType(measured)) {     // cx-m87am: the binding's, as a `sizeof` is
            while (measured->isArray()) measured = measured->pointee();     // [expr.alignof]/3
            pendingSizeof_ = measured;
            return zeroOf(dependentResult());
        }
        if (!measured->isComplete())
            src_.fail(pos, "alignof needs a complete type");
        return typedAs(make_owned<Num>(static_cast<long long>(measured->align(target_))), types_.get(target_.sizeType()));
    }
    if (peek().is("sizeof")) {
        at_++;
        const Type *measured = nullptr;
        // [expr.sizeof]/1 with [dcl.ambig.res]/2: `sizeof(S::m)` is a type-id only if it can be one.
        struct Here { bool *at, was; ~Here() { *at = was; } } here = { &sizedHere_, sizedHere_ };
        sizedHere_ = patternBody_ && !currentFunction_.empty();     // `T[E]` is a type-id though E's stand-in is 0
        const std::size_t bounds = blockBounds_.size();
        const bool typeId = peek().is("(") && parenHoldsTypeId();
        blockBounds_.resize(bounds);
        if (typeId) {
            at_++;
            StorageClass sc;
            measured = specifiers(&sc);
            measured = declarator(measured, true).type;
            expect(")");
        } else {
            // Unevaluated: [expr.sizeof]/1. A call in here registers a result
            // slot for destruction and no object is ever built in it.
            sizedHere_ = here.was;
            Discarded held(this);
            Unevaluated unevaluated(this);
            ExprPtr operand = unary();
        unaryOperand_ = syn(operand);
            std::string unaddressedName;
            if (noAddressOf(*operand, unaddressedName) == NoAddress::BitField)
                src_.fail(pos, "sizeof cannot be applied to '" + unaddressedName +
                               "', which is a bit-field");
            measured = operand->type();
        }
        // A read's body holds a dependent `sizeof` as a dependent value: its number is substitution's.
        if (patternBody_ && (dependentType(measured) || types_.overBound(measured))) {
            pendingSizeof_ = measured;
            return zeroOf(dependentResult());
        }
        // **A dependent `sizeof` outside a template argument or a `decltype`** - an array bound, a
        // `noexcept` - is the one the expression reader is not reached from.
        if (patternOnly_ && (measured->kind() == Kind::TemplateParam ||
                             measured->kind() == Kind::DependentMember))
            src_.fail(pos, "'sizeof' of a template parameter is not supported yet in this place "
                           "of a signature - in a template argument or a 'decltype' it is read");
        if (!measured->isComplete()) refuseHeldClass(measured);
        if (!measured->isComplete())
            src_.fail(pos, "sizeof needs a complete type");
        return typedAs(make_owned<Num>(static_cast<long long>(measured->size(target_))), types_.get(target_.sizeType()));
    }
    return postfix();
}

// A string literal of `pieces`, "a" "b" one, under a label of its own in `program` ([lex.string]/13).
ExprPtr Parser::stringLiteral(Program *program, const std::vector<Token> &pieces) {
    const bool pattern = &stringLabel() == &patternStrings_;
    std::string label = (pattern ? ".L.pstr." : ".L.str.") + std::to_string(stringLabel()++);
    std::string text;
    bool wide = false;
    char prefix = 0;
    for (const Token &t : pieces) {
        text += t.text;
        wide = wide || t.wide;
        if (t.prefix != 0 && prefix != 0 && t.prefix != prefix)
            src_.fail(t.pos, "adjacent string literals with different encoding prefixes - [lex.string]/13");
        if (t.prefix != 0) prefix = t.prefix;
    }

    const Type *elem = prefix == 'u' ? types_.get(Kind::Char16)
                     : prefix == 'U' ? types_.get(Kind::Char32)
                     : wide          ? rules().wideElement()
                                     : types_.charType();
    int width = elem->size(target_);

    // **A u, U or L literal is UTF-8 in the source and code units in the object**
    // - [lex.string]/8 and /9; a surrogate pair in u for a point past the BMP.
    std::vector<unsigned long long> units;
    if (prefix == 'u' || prefix == 'U' || wide) {
        for (std::size_t i = 0; i < text.size(); ) {
            const unsigned char c = static_cast<unsigned char>(text[i]);
            int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
            unsigned long long cp = extra == 0 ? c : c & (0x3F >> extra);
            i++;
            for (int k = 0; k < extra && i < text.size(); k++, i++)
                cp = (cp << 6) | (static_cast<unsigned char>(text[i]) & 0x3F);
            if (prefix == 'u' && cp >= 0x10000) {
                units.push_back(0xD800 + ((cp - 0x10000) >> 10));
                units.push_back(0xDC00 + ((cp - 0x10000) & 0x3FF));
            } else {
                units.push_back(cp);
            }
        }
    } else {
        for (unsigned char ch : text) units.push_back(ch);
    }
    std::string bytes;
    for (unsigned long long u : units)
        for (int k = 0; k < width; k++) bytes.push_back(static_cast<char>((u >> (8 * k)) & 0xFF));
    for (int k = 0; k < width; k++) bytes.push_back('\0');

    program->module.data.strings.push_back(StringLit{ label, bytes, width });
    if (pattern) patternLiterals_[label] = StringLit{ label, bytes, width };
    ExprPtr n(new StrLit(label, text));
    // const char[N] in C++, char[N] in C: the dialect's.
    n->setType(types_.arrayOf(rules().stringLiteralElement(elem),
                              static_cast<long long>(units.size()) + 1));
    return n;
}

// The node and the facts of the literal just read, or made, from `first`.
ExprPtr Parser::noteString(ExprPtr r, const Token &first, bool alone) {
    r = note(std::move(r), syntax::Kind::StringLit, first.text, first.pos);
    noteValue(r.get());
    literalTokens_[r->syntax().v] = LiteralRead{ first, alone };
    if (const StrLit *lit = dynamic_cast<const StrLit *>(r.get()))
        stringLiterals_[r->syntax().v] = std::make_pair(lit->label(), lit->text());
    return r;
}

// A number's type: [lex.fcon]'s suffix, or the dialect's ladder - C90 6.1.3.2's or [lex.icon] table 6's, 'a' int or char (M7).
const Type *Parser::literalType(const Token &t) const {
    if (t.isFloat) return types_.get(t.suffixF ? Kind::Float : t.suffixL ? Kind::LongDouble : Kind::Double);
    return rules().integerLiteralType(t);
}

const Type *Parser::literalType(syntax::NodeId id) const {
    const std::unordered_map<std::uint32_t, LiteralRead>::const_iterator at = literalTokens_.find(id.v);
    return at != literalTokens_.end() && at->second.token.kind == TokenKind::Num ? literalType(at->second.token) : nullptr;
}

// A pattern's string a made body types (M8.2): a label of the unit's for that body, as its replay's read would give it, the bytes
// put in the program under it once.
const std::string &Parser::madeString(const std::string &label, const std::string &body) {
    const std::map<std::string, std::string>::const_iterator m = madeLabels_.find(body + "|" + label);
    if (m != madeLabels_.end()) return m->second;
    StringLit lit = patternLiterals_.at(label);
    lit.label = ".L.str." + std::to_string(strings_++);
    if (current_ != nullptr) current_->module.data.strings.push_back(lit);
    return madeLabels_[body + "|" + label] = lit.label;
}
