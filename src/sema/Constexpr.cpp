// sema::Constexpr - see Constexpr.h.

#include "Constexpr.h"
#include "ConstArith.h"
#include "Typing.h"
#include "../parser/Parser.h"
#include "../parser/ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <algorithm>
#include <cfloat>
#include <climits>
#include <cmath>
#include <cstring>

namespace sema {

// The arithmetic of a binary operator (ConstArith.h); `&&` and `||` are the fold's own, and come back as Add, unused.
static Arith arithOf(BinOp op) {
    switch (op) {
    case BinOp::Add: return Arith::Add;
    case BinOp::Sub: return Arith::Sub;
    case BinOp::Mul: return Arith::Mul;
    case BinOp::Div: return Arith::Div;
    case BinOp::Mod: return Arith::Mod;
    case BinOp::Shl: return Arith::Shl;
    case BinOp::Shr: return Arith::Shr;
    case BinOp::BitAnd: return Arith::And;
    case BinOp::BitOr: return Arith::Or;
    case BinOp::BitXor: return Arith::Xor;
    case BinOp::Eq: return Arith::Eq;
    case BinOp::Ne: return Arith::Ne;
    case BinOp::Lt: return Arith::Lt;
    case BinOp::Le: return Arith::Le;
    case BinOp::Gt: return Arith::Gt;
    case BinOp::Ge: return Arith::Ge;
    case BinOp::LAnd: case BinOp::LOr: break;
    }
    return Arith::Add;
}

// The frame an object fold outside any call stands in, so a temporary it builds has a slot to live in.
static const int kScratchFrame = INT_MIN;

static long double inType(const Type *t, const Target &target, long double v) {
    if (t->kind() == Kind::Float) return static_cast<float>(v);
    if (t->kind() == Kind::Double ||
        (t->kind() == Kind::LongDouble && !t->isX87(target)))
        return static_cast<double>(v);
    return v;
}

static void numberDouble(const Type *t, const Target &target, long double d, long long i, long double *out, bool *past53);
static void castDouble(const Type *ct, const Target &target, long double *out);
static bool binaryDouble(Arith op, const Type *type, const Target &target, long double l, long double r, long double *out,
                         bool *past53, bool *x87Rounded);

const ConstexprSlot *Constexpr::constexprSlot(const Var &v) const {
    if (constexprFrames_.empty()) return nullptr;
    const std::vector<ConstexprSlot> &frame = constexprFrames_.back();
    for (std::size_t i = 0; i < frame.size(); i++) {
        if (frame[i].offset == kScratchFrame) continue;
        if (v.isLocal() ? frame[i].global.empty() && frame[i].offset == v.offset()
                        : frame[i].global == v.symbol() || frame[i].global == v.name()) return &frame[i];
    }
    return nullptr;
}

bool Constexpr::enterConstexprCall(const Call &c, const ConstexprFn **out,
                                std::size_t pos) const {
    auto it = constexprFns_.find(c.symbol());
    if (it == constexprFns_.end() && instantiateForConstant(c.symbol(), false)) it = constexprFns_.find(c.symbol());
    if (it == constexprFns_.end()) return false;
    const ConstexprFn &fn = it->second;
    if ((fn.value == nullptr && !fn.madeNode.valid()) || c.args().size() != fn.slots.size())
        return false;

    // A recursion that does not end is a compiler that does not either.
    // The standard lets an implementation set a limit and say so; this is
    // that limit, and it is said where it is reached.
    if (constexprFrames_.size() >= 256)
        p_.src_.fail(pos, "this constant expression is more than 256 calls "
                       "deep - a 'constexpr' function that never stops "
                           "recursing cannot be worked out while compiling");

    std::vector<ConstexprSlot> frame;
    for (std::size_t i = 0; i < c.args().size(); i++) {
        ConstexprSlot slot;
        slot.offset = fn.slots[i];
        const Expr &a = *c.args()[i];
        // **Folded outside the new frame, in the caller's.** An argument is an
        // expression where the call is written, so `fact(n - 1)` reads the
        // caller's n; folding it after the push would read the callee's slot.
        if (!foldArgument(a, &slot, pos)) return false;
        frame.push_back(slot);
    }
    constexprFrames_.push_back(frame);
    *out = &fn;
    return true;
}

// The operand of `e` where `e` is the unary operator `op`, null where it is anything else.
static const Expr *operandOf(const Expr &e, char op) {
    const Unary *u = dynamic_cast<const Unary *>(&e);
    return u != nullptr && u->op() == op ? &u->operand() : nullptr;
}

// **An address built on a constant pointer is a constant**, `(size_t)&((S *)0)->m` - offsetof,
// [support.types]/4: a cast of an integer to a pointer, `*` of it, members of that, and `&`.
bool Constexpr::foldPointerConstant(const Expr &e, long long *out, std::size_t pos) const {
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) {
        if (c->value().type() != nullptr && c->value().type()->isPointer())
            return foldPointerConstant(c->value(), out, pos);
        return c->value().type() != nullptr && c->value().type()->isInteger() && fold(c->value(), out, pos);
    }
    const Expr *at = operandOf(e, '&');
    if (at == nullptr) return false;
    long long offset = 0;
    while (const MemberAccess *m = dynamic_cast<const MemberAccess *>(at)) {
        if (m->isBitField()) return false;
        offset += m->offset();
        at = &m->object();
    }
    at = operandOf(*at, '*');
    if (at == nullptr || !foldPointerConstant(*at, out, pos)) return false;
    *out += offset;
    return true;
}

bool Constexpr::fold(const Expr &e, long long *out, std::size_t pos) const {
    // -check=fold: an ask from outside the fold is folded again from its expression typed on demand, and the two held.
    if (checkFold_ && foldDepth_ == 0) {
        foldDepth_++;
        const bool ok = fold(e, out, pos);
        foldDepth_--;
        checkFold(e.syntax(), ok, ok ? *out : 0, e.type());
        return ok;
    }
    // A template's read takes no constant from a value-dependent name (M8rev L2).
    if (!standIn_ && p_.patternBody_ && e.syntax().valid() && (p_.syntaxTree_.node(e.syntax()).marks & syntax::ValueDependent) != 0) return false;
    // **A name, when it names a constant.**
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        // **Inside a constexpr call, a local name is a parameter.** The body being
        // folded belongs to another function, so its Vars name slots in a frame that
        // does not exist; what they are worth is on the top of this stack.
        if (const ConstexprSlot *slot = constexprSlot(*v)) {
            if (slot->floating || slot->obj != nullptr) return false;   // Cast/Binary fold it as floating
            *out = slot->i;
            return true;
        }
        if (v->isLocal()) {
            if (const Local *l = p_.lookup_.findLocal(v->name()))
                if (l->isConstantValue) { *out = l->constantValue; return true; }
            return false;
        }
        if (const GlobalSym *g = p_.lookup_.findGlobal(v->name()))
            if (g->isConstantValue) { *out = g->constantValue; return true; }
        // A static member is not in globals_ - it is kept apart from the
        // member list so nothing walking a layout has to skip it - so the
        // read-back asks the table keyed by its symbol.
        if (const Parser::StaticConst *sc = p_.findStaticConst(v->symbol()))
            if (sc->known) { *out = sc->value; return true; }
        return false;
    }
    // **A call to a constexpr function.** C++11 lets its body be one return statement,
    // so running it is folding that expression with the parameters standing for the
    // arguments. A call to anything else simply does not fold, which is the answer.
    if (const Call *c = dynamic_cast<const Call *>(&e)) {
        const ConstexprFn *fn = nullptr;
        if (!enterConstexprCall(*c, &fn, pos)) return false;
        long long result = 0;
        const bool ok = fn->value == nullptr ? p_.tmpl_.madeCall(*fn, constexprFrames_.back(), &result, nullptr) : fold(*fn->value, &result, pos);
        constexprFrames_.pop_back();
        if (!ok) return false;
        *out = result;
        return true;
    }
    if (const Num *n = dynamic_cast<const Num *>(&e)) {
        if (n->type()->isFloating()) return false;
        *out = n->value();
        return true;
    }
    // [expr.comma]: the right operand is the value; the left is a constant too or an effect a
    // constexpr body is allowed, so `int a[(1, 3)]` has 3 elements (1.27, 2026-10-21, review of
    // 1.25, item 3 - it was "not an integer constant expression").
    if (const Comma *c = dynamic_cast<const Comma *>(&e)) {
        long long dropped = 0;
        if (!fold(c->left(), &dropped, pos) && !runConstexprEffect(c->left(), pos)) return false;
        return fold(c->right(), out, pos);
    }
    // **A member of a constant object**, or what a pointer into one reaches.
    if (dynamic_cast<const MemberAccess *>(&e) != nullptr || operandOf(e, '*') != nullptr) {
        ConstLeaf leaf;
        if (!foldLeaf(e, &leaf, pos) || leaf.type->isFloating()) return false;
        *out = leaf.i;
        return true;
    }

    // **[expr.const] has a floating lane, and this fold answers in integers**,
    // so a floating operand goes to foldDouble where an integer comes out of
    // it - a cast, a comparison, `!` - and a floating result stays its own.
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) {
        long long v;
        if (!e.type()->isInteger()) return false;
        if (c->value().type() != nullptr && c->value().type()->isFloating()) {
            long double d = 0;
            if (!foldFloating(c->value(), &d)) return false;
            v = e.type()->isBool() ? d != 0
              : e.type()->isSigned(p_.target_)
              ? static_cast<long long>(d)
              : static_cast<long long>(static_cast<unsigned long long>(d));
        } else if (c->value().type() != nullptr && c->value().type()->isPointer()) {
            if (!foldPointerConstant(c->value(), &v, pos)) return false;
        } else if (!fold(c->value(), &v, pos)) {
            return false;
        }
        *out = narrowTo(v, e.type());
        return true;
    }

    if (const Unary *u = dynamic_cast<const Unary *>(&e)) {
        long long v;
        if (u->op() == '!' && u->operand().type() != nullptr &&
            u->operand().type()->isFloating()) {
            long double d = 0;
            if (!foldFloating(u->operand(), &d)) return false;
            *out = d == 0;
            return true;
        }
        if (!fold(u->operand(), &v, pos)) return false;
        switch (u->op()) {
        case '-':
            if (integerArith(Arith::Neg, v, 0, false, out) != ArithFault::None ||
                (signedType(u->type()) && signedOverflow(Arith::Neg, v, 0, *out, u->type()->size(p_.target_)))) return false;
            *out = narrowTo(*out, u->type());
            return true;
        case '+': *out = v; return true;
        case '!': *out = !v; return true;
        case '~': *out = narrowTo(~v, u->type()); return true;
        default: return false;
        }
    }

    if (const Conditional *c = dynamic_cast<const Conditional *>(&e)) {
        long long t;
        if (!fold(c->cond(), &t, pos)) return false;
        return fold(t ? c->thenArm() : c->elseArm(), out, pos);
    }

    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        long long l = 0, r = 0;
        const Type *lt = b->lhs().type();
        const Type *rt = b->rhs().type();
        if (b->op() == BinOp::LAnd || b->op() == BinOp::LOr) {
            long double d = 0;
            const bool lf = lt != nullptr && lt->isFloating(), rf = rt != nullptr && rt->isFloating();
            if (lf ? !foldFloating(b->lhs(), &d) : !fold(b->lhs(), &l, pos)) return false;
            const bool left = lf ? d != 0 : l != 0;
            if ((b->op() == BinOp::LAnd) != left) { *out = left; return true; }
            if (rf ? !foldFloating(b->rhs(), &d) : !fold(b->rhs(), &r, pos)) return false;
            *out = rf ? d != 0 : r != 0;
            return true;
        }
        if ((lt != nullptr && lt->isFloating()) ||
            (rt != nullptr && rt->isFloating())) {
            long double dl = 0, dr = 0;
            if (!foldFloating(b->lhs(), &dl) || !foldFloating(b->rhs(), &dr))
                return false;
            return floatingCompare(arithOf(b->op()), dl, dr, out);
        }
        if (!fold(b->lhs(), &l, pos) || !fold(b->rhs(), &r, pos)) return false;

        const Type *t = b->lhs().type();
        const bool uns = t->isInteger() && !t->isSigned(p_.target_);
        switch (integerArith(arithOf(b->op()), l, r, uns, out)) {
        case ArithFault::None:
            if (uns) *out = narrowTo(*out, b->type());
            return !(signedType(b->type()) && signedOverflow(arithOf(b->op()), l, r, *out, b->type()->size(p_.target_)));
        case ArithFault::DivZero:
        case ArithFault::Shift:
            if (faultsRun_) return false;
            // cx-m87ck: a read's stand-in as the operand (`16 / N`, `1 << (N - 1)`): a stand-in too, the binding's value the one asked
            if (standIn_ && p_.patternBody_) return *out = 1, true;
            p_.src_.fail(pos, integerArith(arithOf(b->op()), l, r, uns, out) == ArithFault::DivZero ? "division by zero in a constant expression"
                                                                                                 : "shift count out of range in a constant expression");
        case ArithFault::NotArith: break;
        }
        return false;
    }

    return false;
}

static bool integral(const Type *t) { return t != nullptr && t->isInteger(); }

bool Constexpr::signedType(const Type *t) const { return t != nullptr && t->isInteger() && t->isSigned(p_.target_) && !t->isBool(); }

// **fold(TypedId)** (M6d S6, C2): fold(const Expr &)'s cases over the typed tree. Where the Ast has a conversion the typed
// tree has none, so an operand is narrowed to the type the parser converted it to - its type unless the operator's differs.
bool Constexpr::fold(const TypedTree &t, TypedId id, long long *out, const char **why) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const TypedNode &n = t.node(id);
    const syntax::Kind kind = st.node(n.syntax).kind;
    const std::string &op = st.text(n.syntax);
    const Type *type = n.type;
    if (type == nullptr) { *why = "untyped"; return false; }
    if (typedFrame_ == nullptr && !constexprFrames_.empty()) { *why = "inside a constexpr call"; return false; }
    const bool shape = typedFrame_ != nullptr && typedFrame_->slots == nullptr;
    if (typedFrame_ != nullptr && type->isEnumeration()) typedFrame_->enums = true;
    const Type *a = n.count > 0 ? t.node(t.child(id, 0)).type : nullptr;
    const Type *b = n.count > 1 ? t.node(t.child(id, 1)).type : nullptr;
    long long l = 0, r = 0;
    switch (kind) {
    case syntax::Kind::Paren:
        return n.count == 1 && fold(t, t.child(id, 0), out, why);
    case syntax::Kind::IntLit: case syntax::Kind::CharLit: case syntax::Kind::WordLit: case syntax::Kind::Sizeof:
        if (!n.folded.has) { *why = "a value not recorded"; return false; }
        *out = n.folded.value;
        return true;
    case syntax::Kind::FloatLit:
        return false;
    case syntax::Kind::Name: case syntax::Kind::Member: {
        if (n.folded.has) { *out = n.folded.value; return true; }     // R3 3R-d: another class's static, its value under a binding
        const Resolution &res = t.resolution(id);
        if (res.what == Resolution::Enumerator) { *out = res.value; return true; }
        ConstLeaf held;
        if (framed(t, id, false, &held, why)) { *out = held.i; return true; }
        if (*why != nullptr) return false;
        if (res.what == Resolution::Local) {
            const Local *loc = p_.lookup_.findLocal(op);
            if (loc == nullptr || !loc->isConstantValue) return false;
            *out = loc->constantValue;
            return true;
        }
        if (res.what == Resolution::Global) {
            const GlobalSym *g = p_.lookup_.findGlobal(res.name.empty() ? op : res.name);
            if (g == nullptr || !g->isConstantValue) return false;
            *out = g->constantValue;
            return true;
        }
        if (res.what == Resolution::StaticMember && res.serial == 1) { *out = res.value; return true; }   // the parser's Num
        if (res.what == Resolution::StaticMember) {
            const Parser::StaticConst *sc = p_.findStaticConst(res.symbol);
            if (sc == nullptr || !sc->known) return false;
            *out = sc->value;
            return true;
        }
        *why = kind == syntax::Kind::Member ? "member" : "a name with no constant record";
        return false;
    }
    case syntax::Kind::Comma:
        if (!fold(t, t.child(id, 0), &l, why)) { if (*why == nullptr) *why = "a comma's effect"; return false; }
        return fold(t, t.child(id, 1), out, why);
    case syntax::Kind::Conditional: {
        if (!fold(t, t.child(id, 0), &l, why)) return false;
        if (shape && (!fold(t, t.child(id, 1), &r, why) || !fold(t, t.child(id, 2), &r, why))) return false;
        const TypedId arm = t.child(id, l ? 1 : 2);
        if (!fold(t, arm, out, why)) return false;
        if (t.node(arm).type != type && integral(type)) *out = narrowTo(*out, type);
        return true;
    }
    case syntax::Kind::Cast:
        if (!type->isInteger()) return false;
        a = n.count == 0 ? nullptr : t.node(t.child(id, n.count - 1)).type;
        if (a == nullptr || a->isPointer()) { *why = "a cast of a pointer value"; return false; }
        if (a->isFloating()) {     // [expr.const]: `static_cast<int>(T(3.5))`, as the Ast's cast folds it
            long double d = 0;
            bool past53 = false, x87 = false;
            if (!foldFloating(t, t.child(id, n.count - 1), &d, &past53, &x87, why)) return false;
            l = type->isBool() ? d != 0 : type->isSigned(p_.target_) ? static_cast<long long>(d) : static_cast<long long>(static_cast<unsigned long long>(d));
            *out = narrowTo(l, type);
            return true;
        }
        if (!fold(t, t.child(id, n.count - 1), &l, why)) return false;
        *out = narrowTo(l, type);
        return true;
    case syntax::Kind::Unary:
        if (op == "*" || op == "&") { *why = "an object or an address"; return false; }
        if (a == nullptr || a->isFloating()) { *why = "a floating operand"; return false; }
        if (!fold(t, t.child(id, 0), &l, why)) return false;
        if (op == "-") {
            if (integerArith(Arith::Neg, l, 0, false, out) != ArithFault::None) return false;
            if (!signedType(type) || !signedOverflow(Arith::Neg, l, 0, *out, type->size(p_.target_))) return *out = narrowTo(*out, type), true;
            *why = "a signed overflow";
            return false;
        }
        if (op == "+") { *out = l; return true; }
        if (op == "!") { *out = !l; return true; }
        if (op == "~") { *out = narrowTo(~l, type); return true; }
        return false;
    case syntax::Kind::Binary: {
        if (!integral(a) || !integral(b)) { *why = "an operand not of integer type"; return false; }
        if (op == "&&" || op == "||") {
            if (!fold(t, t.child(id, 0), &l, why)) return false;
            if (!shape && (op == "&&") != (l != 0)) { *out = l != 0; return true; }
            if (!fold(t, t.child(id, 1), &r, why)) return false;
            *out = r != 0;
            return true;
        }
        if (!fold(t, t.child(id, 0), &l, why) || !fold(t, t.child(id, 1), &r, why)) return false;
        static const char *const ops[] = { "+", "-", "*", "/", "%", "<<", ">>", "&", "|", "^", "==", "!=", "<", "<=", ">", ">=" };
        static const Arith ariths[] = { Arith::Add, Arith::Sub, Arith::Mul, Arith::Div, Arith::Mod, Arith::Shl, Arith::Shr,
                                        Arith::And, Arith::Or, Arith::Xor, Arith::Eq, Arith::Ne, Arith::Lt, Arith::Le, Arith::Gt, Arith::Ge };
        std::size_t k = 0;
        while (k < sizeof ops / sizeof ops[0] && op != ops[k]) k++;
        if (k == sizeof ops / sizeof ops[0]) { *why = "an operator outside the fold"; return false; }
        const bool shift = ariths[k] == Arith::Shl || ariths[k] == Arith::Shr;
        const Type *lc = shift ? p_.promote(a) : p_.usualArithmetic(a, b), *rc = shift ? p_.promote(b) : lc;
        if (lc != a) l = narrowTo(l, lc);
        if (rc != b) r = narrowTo(r, rc);
        if (integerArith(ariths[k], l, r, !lc->isSigned(p_.target_), out) == ArithFault::None) {
            if (!lc->isSigned(p_.target_)) *out = narrowTo(*out, type);
            if (!signedType(lc) || !signedOverflow(ariths[k], l, r, *out, lc->size(p_.target_))) return true;
            *why = "a signed overflow";
            return false;
        }
        *why = "a fault the Ast fold reports";
        return false;
    }
    default:
        *why = syntax::kindName(kind);
        return false;
    }
}

bool Constexpr::foldOver(const TypedTree &t, TypedId id, long long *out, const char **why, TypedFrame *frame) const {
    struct Held { TypedFrame *&at, *was; ~Held() { at = was; } } held = { typedFrame_, typedFrame_ };
    typedFrame_ = frame;
    return fold(t, id, out, why);
}

// The floating twin: the value converted to `as`, the member or the return it initialises, as the Ast's cast converts it;
// the host-precision flags folded away, as foldFloating(const Expr &) folds them.
bool Constexpr::foldFloatingOver(const TypedTree &t, TypedId id, const Type *as, long double *out, const char **why, TypedFrame *frame) const {
    struct Held { TypedFrame *&at, *was; ~Held() { at = was; } } held = { typedFrame_, typedFrame_ };
    bool past53 = false, x87 = false;
    typedFrame_ = frame;
    if (!foldFloating(t, id, out, &past53, &x87, why)) return false;
    castDouble(as, p_.target_, out);
    return true;
}

// cx-m87aa: under a typed frame, a made member's parameter by value or its own data member, `k` or `this->k` - the slot of
// the call's frame, or the leaf of the object its `this`, the first slot, points into, as foldLeaf reads one; the shape's is
// worth 1. False with *why null: neither. A bit-field, a union's member, a reference or a leaf no constant set is no constant.
bool Constexpr::framed(const TypedTree &t, TypedId id, bool floating, ConstLeaf *out, const char **why) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const TypedNode &n = t.node(id);
    const Resolution &res = t.resolution(id);
    const Type *written = p_.types_.type(res.type), *type = n.type;
    const bool own = res.what == Resolution::Member &&
                     (st.node(n.syntax).kind == syntax::Kind::Name || (n.count == 1 && st.node(t.node(t.child(id, 0)).syntax).kind == syntax::Kind::This));
    *why = nullptr;
    if (typedFrame_ == nullptr || (!own && res.what != Resolution::Local)) return false;
    typedFrame_->named = true;
    *why = "a parameter by value or a member that is no leaf of the call's frame at its type";
    if ((floating ? !type->isFloating() : !type->isInteger()) || (written != nullptr ? written->isReference() : own)) return false;
    const std::string &op = st.text(n.syntax);
    const std::size_t from = op.find_first_not_of(".->");
    const Type *cls = typedFrame_->self == nullptr ? nullptr : typedFrame_->self->unqualified();
    const ::Member *m = !own || cls == nullptr || from == std::string::npos ? nullptr : cls->findMember(op.substr(from));
    if (own && (m == nullptr || m->isBitField() || m->isVolatile || m->anonUnion != nullptr || m->inVirtualBase != nullptr || m->offset != res.serial ||
                cls->kind() != Kind::Struct)) return false;
    out->i = 1, out->d = 1;
    if (typedFrame_->slots == nullptr) return true;
    const std::vector<ConstexprSlot> &slots = *typedFrame_->slots;
    const std::map<int, int>::const_iterator k = typedFrame_->params->find(res.serial);
    if (own) {
        if (slots.empty() || !slots.front().pointer || slots.front().obj == nullptr) return false;
        const ConstObject::const_iterator leaf = slots.front().obj->find(static_cast<int>(slots.front().i) + res.serial);
        if (leaf == slots.front().obj->end() || leaf->second.type->isFloating() != floating || leaf->second.type->size(p_.target_) != type->size(p_.target_)) return false;
        *out = leaf->second;
        return true;
    }
    if (k == typedFrame_->params->end() || static_cast<std::size_t>(k->second) >= slots.size()) return false;
    const ConstexprSlot &slot = slots[static_cast<std::size_t>(k->second)];
    if (slot.floating != floating || slot.pointer || slot.obj != nullptr) return false;
    out->i = slot.i, out->d = slot.d;
    return true;
}

void Constexpr::checkFold(syntax::NodeId s, bool ok, long long value, const Type *asked) const {
    if (!s.valid()) { foldNotReached_["no syntax node"]++; return; }
    // A template's read at its declaration: what depends on a parameter is the parser's stand-in there (M8rev L2).
    if (p_.patternBody_ && p_.syntaxTree_.holds(s, syntax::ValueDependent)) { foldNotReached_["a value-dependent name in a template's read"]++; return; }
    if (p_.patternBody_ || p_.readLayout_) { foldNotReached_["a template's read"]++; return; }
    Typer typer(p_);
    const TypedId id = typer.typeExpression(s);
    long long typed = 0;
    const char *why = nullptr;
    bool tok = fold(typer.tree(), id, &typed, &why);
    if (why != nullptr) { foldNotReached_[why]++; return; }
    if (tok && integral(asked) && typer.tree().node(id).type != asked) typed = narrowTo(typed, asked);
    if (tok == ok && (!ok || typed == value)) { foldAgreed_++; return; }
    foldDiffer_++;
    foldDiffers_ += "-check=fold differ: " + p_.src_.where(p_.syntaxTree_.node(s).loc) + ": '" + p_.syntaxTree_.text(s) + "' Ast " +
                    (ok ? std::to_string(value) : std::string("none")) + ", typed " + (tok ? std::to_string(typed) : std::string("none")) + "\n";
}

std::string Constexpr::foldReport(int *differ) const {
    int skipped = 0;
    std::string why;
    for (std::map<std::string, int>::const_iterator i = foldNotReached_.begin(); i != foldNotReached_.end(); ++i) {
        skipped += i->second;
        why += " " + i->first + " " + std::to_string(i->second) + ";";
    }
    *differ = foldDiffer_;
    return foldDiffers_ + "-check=fold compared " + std::to_string(foldAgreed_ + foldDiffer_ + skipped) + ", agreed " + std::to_string(foldAgreed_) +
           ", differ " + std::to_string(foldDiffer_) + ", not reached " + std::to_string(skipped) + (why.empty() ? std::string() : ":" + why) + "\n";
}

// [dcl.constexpr]/3 asked of the body's syntax: one `return`, beside it only null statements, typedefs and aliases
// defining no type, static_assert and using-directives; the operand is the one its builder took plainly.
const Expr *Constexpr::singleReturnValue(syntax::NodeId body, std::string *why) const {
    const syntax::Tree &st = p_.syntaxTree_;
    if (!body.valid()) return nullptr;
    syntax::NodeId ret;
    for (std::uint32_t i = 0; i < st.node(body).count; i++) {
        const syntax::NodeId c = st.child(body, i);
        const syntax::Node &n = st.node(c);
        if (n.kind == syntax::Kind::Return) { if (ret.valid()) return nullptr; ret = c; continue; }
        if (n.kind == syntax::Kind::Null || n.kind == syntax::Kind::Typedef) continue;
        if (n.kind == syntax::Kind::DeclStmt && (st.text(c) == "static_assert" || st.text(c) == "using")) continue;
        const bool var = n.kind == syntax::Kind::DeclStmt && n.count > 0 && st.node(st.child(c, 0)).kind == syntax::Kind::Var;
        *why = var ? "variable declaration in a constexpr function is a C++14 extension"
                   : "use of this statement in a constexpr function is a C++14 extension";
        return nullptr;
    }
    if (!ret.valid() || p_.plainReturn_.node != ret.v) return nullptr;
    return p_.plainReturn_.operand;
}

// **[expr.const]/3: a named integral constant is a constant expression**, which is the
// rule that lets C++ write `const int n = 4; int a[n];`. Only integral, because that
// is what fold() answers in.
bool Constexpr::constantInitialiser(const Type *t, const Init &in,
                                 long long *out) const {
    if (t == nullptr || !t->isConst() || !t->isInteger()) return false;
    if (in.isList || in.value == nullptr) return false;
    if (!fold(*in.value, out, in.pos)) return false;
    *out = narrowTo(*out, t);
    return true;
}

// The floating twin: a const floating object with a foldable initialiser is
// read back by foldDouble, an integer one being widened on the way in.
bool Constexpr::constantFloatingInitialiser(const Type *t, const Init &in,
                                         long double *out) const {
    if (t == nullptr || !t->isConst() || !t->isFloating()) return false;
    if (in.isList || in.value == nullptr) return false;
    return foldFloating(*in.value, out);
}

// foldDouble with its two host-precision flags folded away: an answer is an
// answer here, as it is for the integer lane.
bool Constexpr::foldFloating(const Expr &e, long double *out) const {
    bool past53 = false, x87 = false;
    return foldDouble(e, p_.target_, out, &past53, &x87);
}

long long Constexpr::narrowTo(long long v, const Type *t) const {
    if (t->isBool()) return v != 0;     // [conv.bool]
    int bits = t->size(p_.target_) * 8;
    if (bits >= 64) return v;
    unsigned long long mask = (1ULL << bits) - 1;
    unsigned long long kept = static_cast<unsigned long long>(v) & mask;
    if (t->isSigned(p_.target_) && (kept & (1ULL << (bits - 1)))) kept |= ~mask;
    return static_cast<long long>(kept);
}

// The leaves of `from` in [at, at + size), moved to start at 0 - a member or a base taken whole.
ConstObject Constexpr::subObject(const ConstObject &from, int at, int size) {
    ConstObject out;
    for (ConstObject::const_iterator it = from.lower_bound(at);
         it != from.end() && it->first < at + size; ++it)
        out[it->first - at] = it->second;
    return out;
}

void Constexpr::storeSubObject(ConstObject &into, int at, int size, const ConstObject &what) {
    into.erase(into.lower_bound(at), into.lower_bound(at + size));
    for (const auto &leaf : what) into[at + leaf.first] = leaf.second;
}

std::string Constexpr::constObjectKey(const Var &v) const {
    return v.isLocal() ? p_.currentFunction_ + "@" + std::to_string(v.offset()) : v.symbol();
}

// What a call's argument is worth: a number, an object of class type, or a pointer into one.
bool Constexpr::foldArgument(const Expr &a, ConstexprSlot *slot, std::size_t pos) const {
    const Type *t = a.type();
    if (t != nullptr && t->unqualified()->isStructOrUnion()) {
        slot->obj = std::make_shared<ConstObject>();
        return foldObject(a, slot->obj.get(), pos);
    }
    if (t != nullptr && t->isPointer() && t->pointee()->unqualified()->isStructOrUnion()) {
        int at = 0;
        if (!foldObjectPointer(a, &slot->obj, &at, pos)) return false;
        slot->pointer = true;
        slot->i = at;
        return true;
    }
    slot->floating = t != nullptr && t->isFloating();
    return slot->floating ? foldFloating(a, &slot->d) : fold(a, &slot->i, pos);
}

// **Where an lvalue of a constant object lies**: a named one, a slot of the frame, a member of one,
// or what a pointer into one reaches.
bool Constexpr::objectAddress(const Expr &e, ConstObjectPtr *obj, int *at, std::size_t pos) const {
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (const ConstexprSlot *slot = constexprSlot(*v)) {
            if (slot->obj == nullptr || slot->pointer) return false;
            *obj = slot->obj;
            *at = 0;
            return true;
        }
        // A named object outside any call: inside one, every name is a parameter or a temporary.
        if (!constexprFrames_.empty() && (constexprFrames_.back().empty() ||
                                          constexprFrames_.back()[0].offset != kScratchFrame))
            return false;
        std::map<std::string, ConstObject>::const_iterator it = constObjects_.find(constObjectKey(*v));
        if (it == constObjects_.end() && !v->isLocal()) it = constObjects_.find(v->name());
        if (it == constObjects_.end()) return false;
        *obj = std::make_shared<ConstObject>(it->second);
        *at = 0;
        return true;
    }
    if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        if (m->isBitField() || !objectAddress(m->object(), obj, at, pos)) return false;
        *at += m->offset();
        return true;
    }
    if (const Expr *pointer = operandOf(e, '*')) return foldObjectPointer(*pointer, obj, at, pos);
    return false;
}

// **A pointer into a constant object**, as the lowering computes one: `&x`, `this`, a cast, the
// arithmetic a base's address is reached by, and the comma that builds a temporary first.
bool Constexpr::foldObjectPointer(const Expr &e, ConstObjectPtr *obj, int *at, std::size_t pos) const {
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        const ConstexprSlot *slot = constexprSlot(*v);
        if (slot == nullptr || !slot->pointer) return false;
        *obj = slot->obj;
        *at = static_cast<int>(slot->i);
        return true;
    }
    if (const Expr *named = operandOf(e, '&')) {
        if (objectAddress(*named, obj, at, pos)) return true;
        // The address of a value - `make().get()` calls get on the object make returned.
        ConstObject value;
        if (!foldObject(*named, &value, pos)) return false;
        *obj = std::make_shared<ConstObject>(std::move(value));
        *at = 0;
        return true;
    }
    if (const Cast *c = dynamic_cast<const Cast *>(&e))
        return c->value().type() != nullptr && c->value().type()->isPointer() &&
               foldObjectPointer(c->value(), obj, at, pos);
    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        long long n = 0;
        const Type *pt = b->lhs().type();
        if ((b->op() != BinOp::Add && b->op() != BinOp::Sub) || pt == nullptr || !pt->isPointer() ||
            !foldObjectPointer(b->lhs(), obj, at, pos) || !fold(b->rhs(), &n, pos))
            return false;
        const long long step = pt->pointee()->isVoid() ? 1 : pt->pointee()->size(p_.target_);
        *at += static_cast<int>((b->op() == BinOp::Add ? n : -n) * step);
        return true;
    }
    // `p ? p + k : 0` - a base's address, null-checked; an object here is never null.
    if (const Conditional *c = dynamic_cast<const Conditional *>(&e)) {
        ConstObjectPtr tested;
        int where = 0;
        long long t = 0;
        if (c->cond().type() != nullptr && c->cond().type()->isPointer()) {
            if (!foldObjectPointer(c->cond(), &tested, &where, pos)) return false;
            t = 1;
        } else if (!fold(c->cond(), &t, pos)) {
            return false;
        }
        return foldObjectPointer(t ? c->thenArm() : c->elseArm(), obj, at, pos);
    }
    if (const Comma *c = dynamic_cast<const Comma *>(&e))
        return runConstexprEffect(c->left(), pos) && foldObjectPointer(c->right(), obj, at, pos);
    return false;
}

// **A class template's constexpr member is compiled where a constant needs it**, not after the
// file as instantiatePending would: that one body is replayed now, its parameters bound.
bool Constexpr::instantiateForConstant(const std::string &symbol, bool constructor) const {
    Parser &self = p_;
    std::string complete = symbol;
    const std::size_t c2 = complete.find("C2E");
    if (c2 != std::string::npos) complete.replace(c2, 3, "C1E");
    for (std::size_t i = 0; i < p_.tmpl_.specializations_.size(); i++) {
        if (!p_.tmpl_.specializations_[i].isClass) continue;
        std::vector<Parser::PendingBody> &bodies = self.tmpl_.specializations_[i].bodies;
        for (std::size_t b = 0; b < bodies.size(); b++) {
            if (bodies[b].which >= p_.lookup_.functions_.size() || p_.lookup_.functions_[bodies[b].which].symbol != complete) continue;
            const Parser::PendingBody body = bodies[b];
            // Asked from a pattern's read, it would be replayed into the unit, which the read's layer cannot take back:
            // the read's tree is dead to every reader, so the fold is left to the replay, which asks again.
            if (p_.patternUses_) return false;
            const Parser::ReplayUses replayed(&self);
            bodies.erase(bodies.begin() + static_cast<std::ptrdiff_t>(b));
            self.lookup_.functions_[body.which].used = true;
            const Parser::Specialization sp = p_.tmpl_.specializations_[i];
            self.tmpl_.aheadShaped(sp, body);     // R5 (m8r5k8): typed as its batch would, so madeMember may make it
            std::vector<Shadow> undo;
            const Templates::DoorAt ahead(&self.tmpl_, "constexpr-ahead");
            self.tmpl_.bindTemplateParameters(sp.params, sp.binding, sp.values, sp.packs, &undo);
            std::vector<std::vector<ConstexprSlot> > frames;
            frames.swap(constexprFrames_);
            const std::string wasKey = p_.instantiationKey_, wasOf = p_.instantiationOf_, wasDisplay = p_.instantiationDisplay_;
            self.instantiationKey_.clear();
            self.instantiationOf_.clear();
            self.instantiationDisplay_.clear();
            const bool wasInline = p_.replayingInline_;
            const std::size_t resume = p_.at_;
            std::vector<FrameEvent> *const wasLog = p_.frameLog_;     // its frame is its own: the caller's log takes none of it
            self.frameLog_ = nullptr;
            // R5 (m8r5e72): read in its class template's namespace, as instantiatePending does (m8r5e53) - not an unnamed caller's
            const std::vector<std::string> wasStack = p_.namespaceStack_;
            const std::map<std::string, TemplateDecl>::const_iterator own = p_.tmpl_.templates_.find(sp.name);
            self.namespaceStack_ = Parser::namespacePathStack(own != p_.tmpl_.templates_.end() ? own->second.ns : std::string());
            self.replayInlineBodies(std::vector<Parser::PendingBody>(1, body));
            self.namespaceStack_ = wasStack;
            self.tmpl_.countAhead(body.tag, constructor, p_.tmpl_.unreplayed_.count(complete) != 0);
            self.frameLog_ = wasLog;
            self.at_ = resume;
            self.replayingInline_ = wasInline;
            self.instantiationKey_ = wasKey;
            self.instantiationOf_ = wasOf;
            self.instantiationDisplay_ = wasDisplay;
            frames.swap(constexprFrames_);
            self.tmpl_.unbindTemplateParameters(undo);
            return true;
        }
    }
    return false;
}

// **The value of an expression of class type.**
bool Constexpr::foldObject(const Expr &e, ConstObject *out, std::size_t pos) const {
    const Type *t = e.type();
    if (t == nullptr || !t->unqualified()->isStructOrUnion()) return false;
    const bool scratch = constexprFrames_.empty();
    if (scratch) constexprFrames_.push_back(std::vector<ConstexprSlot>(1, ConstexprSlot()));
    if (scratch) constexprFrames_.back()[0].offset = kScratchFrame;
    bool ok = false;
    ConstObjectPtr obj;
    int at = 0;
    if (const Call *c = dynamic_cast<const Call *>(&e)) {
        const ConstexprFn *fn = nullptr;
        if (enterConstexprCall(*c, &fn, pos)) {
            ok = fn->value != nullptr && foldObject(*fn->value, out, pos);
            constexprFrames_.pop_back();
        }
    } else if (const Cast *c = dynamic_cast<const Cast *>(&e)) {
        ok = c->value().type() != nullptr && c->value().type()->unqualified() == t->unqualified() &&
             foldObject(c->value(), out, pos);
    } else if (objectAddress(e, &obj, &at, pos)) {
        *out = subObject(*obj, at, t->size(p_.target_));
        ok = true;
    } else if (const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e)) {
        // A member of an object that is itself a value - `make().inner`.
        ConstObject whole;
        ok = !m->isBitField() && foldObject(m->object(), &whole, pos);
        if (ok) *out = subObject(whole, m->offset(), t->size(p_.target_));
    }
    if (scratch) constexprFrames_.pop_back();
    return ok;
}

// **One scalar of a constant object**, the type the read asks for and the leaf agreeing on it.
bool Constexpr::foldLeaf(const Expr &e, ConstLeaf *out, std::size_t pos) const {
    const Type *t = e.type();
    if (t == nullptr || !t->isArithmetic()) return false;
    // [expr.cond]/4: `c ? a : b` over two lvalues is built `*(c ? &a : &b)`, and is the arm it names where `c` folds: a
    // parameter's slot has a value and no address (`a > b ? a : b`).
    const Conditional *c = dynamic_cast<const Conditional *>(operandOf(e, '*'));
    long long which = 0;
    if (c != nullptr && fold(c->cond(), &which, pos)) {
        const Expr *arm = operandOf(which != 0 ? c->thenArm() : c->elseArm(), '&');
        out->type = t;
        if (arm != nullptr) return t->isFloating() ? foldFloating(*arm, &out->d) : fold(*arm, &out->i, pos);
    }
    const MemberAccess *m = dynamic_cast<const MemberAccess *>(&e);
    if (m != nullptr && m->isBitField()) return false;
    const bool scratch = constexprFrames_.empty();
    if (scratch) constexprFrames_.push_back(std::vector<ConstexprSlot>(1, ConstexprSlot()));
    if (scratch) constexprFrames_.back()[0].offset = kScratchFrame;
    ConstObjectPtr obj;
    int at = 0;
    bool ok = objectAddress(e, &obj, &at, pos);
    if (!ok && m != nullptr) {
        ConstObject whole;
        ok = foldObject(m->object(), &whole, pos);
        if (ok) { obj = std::make_shared<ConstObject>(std::move(whole)); at = m->offset(); }
    }
    if (scratch) constexprFrames_.pop_back();
    if (!ok) return false;
    ConstObject::const_iterator it = obj->find(at);
    if (it == obj->end() || it->second.type->isFloating() != t->isFloating() ||
        it->second.type->size(p_.target_) != t->size(p_.target_))
        return false;
    *out = it->second;
    return true;
}

// **A constexpr constructor run on the object its first argument points at.**
bool Constexpr::constructConst(const Call &c, std::size_t pos) const {
    std::map<std::string, ConstexprCtor>::const_iterator it = constexprCtors_.find(c.symbol());
    if (it == constexprCtors_.end() && instantiateForConstant(c.symbol(), true)) it = constexprCtors_.find(c.symbol());
    if (it == constexprCtors_.end() || c.args().empty()) return false;
    const ConstexprCtor &ctor = it->second;
    if (ctor.slots.size() + 1 != c.args().size()) return false;
    if (constexprFrames_.size() >= 256)
        p_.src_.fail(pos, "this constant expression is more than 256 calls deep - a 'constexpr' "
                       "function that never stops recursing cannot be worked out while compiling");
    // A temporary the comma around this call reads back is made here, in the caller's frame.
    ConstexprSlot self;
    self.offset = ctor.thisSlot;
    self.pointer = true;
    int at = 0;
    if (!foldObjectPointer(*c.args()[0], &self.obj, &at, pos)) {
        const Var *v = dynamic_cast<const Var *>(operandOf(*c.args()[0], '&'));
        if (v == nullptr || !v->isLocal() || constexprFrames_.empty()) return false;
        ConstexprSlot made;
        made.offset = v->offset();
        made.obj = std::make_shared<ConstObject>();
        constexprFrames_.back().push_back(made);
        self.obj = made.obj;
        at = 0;
    }
    self.i = at;
    std::vector<ConstexprSlot> args;
    for (std::size_t i = 1; i < c.args().size(); i++) {
        args.push_back(ConstexprSlot());
        args.back().offset = ctor.slots[i - 1];
        if (!foldArgument(*c.args()[i], &args.back(), pos)) return false;
    }
    return runConstructor(c.symbol(), ctor, self, args, pos);
}

// constructConst's running, either reader's: the steps over `self` and the arguments, each slot at its parameter's offset.
bool Constexpr::runConstructor(const std::string &symbol, const ConstexprCtor &ctor, const ConstexprSlot &self, const std::vector<ConstexprSlot> &args,
                               std::size_t pos) const {
    std::vector<ConstexprSlot> frame(1, self);
    for (std::size_t i = 0; i < args.size(); i++) frame.push_back(args[i]), frame.back().offset = ctor.slots[i];
    constexprFrames_.push_back(frame);
    bool ok = p_.tmpl_.madeConstructs(symbol, constexprFrames_.back());     // a made constructor's steps are its read's
    for (std::size_t i = 0; ok && i < ctor.steps.size(); i++)
        ok = ctor.steps[i] != nullptr && runConstexprEffect(*ctor.steps[i], pos);
    constexprFrames_.pop_back();
    return ok;
}

// The object a typed `T(a, b)` builds (3R-d, ninth lane): T's constructor ranked over the operands' types as a bound member
// call's are (Templates::boundMemberCall), each operand folded at its parameter's own type, then run as constructConst runs it.
bool Constexpr::foldObject(const TypedTree &t, TypedId id, ConstObject *out, const char **why) const {
    const syntax::Tree &st = p_.syntaxTree_;
    while (st.node(t.node(id).syntax).kind == syntax::Kind::Paren && t.node(id).count == 1) id = t.child(id, 0);
    const TypedNode &n = t.node(id);
    const Type *cls = n.type != nullptr ? n.type->unqualified() : nullptr;
    if (st.node(n.syntax).kind != syntax::Kind::Cast || cls == nullptr || !cls->isStructOrUnion() || n.count == 0)
        return *why = "an object's initialiser other than a functional cast to its class", false;
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(Parser::constructorKey(cls->tag()));
    if (set == nullptr || !constexprFrames_.empty()) return *why = "a class with no constructor to rank, or inside a constexpr call", false;
    std::vector<const Type *> given;
    for (std::uint32_t k = 0; k < n.count; k++) {
        const Type *a = t.node(t.child(id, k)).type;
        if (a == nullptr || !(a->isReference() ? a->referent() : a)->isArithmetic()) return *why = "a constructor's operand not typed arithmetic", false;
        given.push_back((a->isReference() ? a->referent() : a)->unqualified());
    }
    std::vector<std::size_t> viable;
    std::vector<std::vector<Rank> > ranks;
    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &f = p_.lookup_.functions_[(*set)[k]];
        if (!f.variadic && (p_.overload_.leastArguments(f) > given.size() || f.params.size() < given.size())) continue;
        bool scalars = !f.variadic && !f.deleted && f.params.size() == given.size();
        for (std::size_t q = 0; scalars && q < f.params.size(); q++) scalars = f.params[q]->isArithmetic();
        if (!scalars) return *why = "a constructor beside a candidate over a class, a default or variadic arguments", false;
        std::vector<Rank> rank;
        for (std::size_t q = 0; q < given.size() && (rank.empty() || rank.back() != Rank::None); q++) {
            RankedArgument a;
            a.type = given[q]->id();
            rank.push_back(p_.overload_.rankArgument(a, f.params[q]));
        }
        if (rank.back() != Rank::None) viable.push_back((*set)[k]), ranks.push_back(rank);
    }
    const int best = viable.empty() ? -1 : p_.overload_.bestViable(viable, ranks, given, false);
    if (best < 0) return *why = "a constructor with no best candidate", false;
    const Signature &f = p_.lookup_.functions_[viable[static_cast<std::size_t>(best)]];
    std::map<std::string, ConstexprCtor>::const_iterator c = constexprCtors_.find(f.symbol);
    if (c == constexprCtors_.end() && instantiateForConstant(f.symbol, true)) c = constexprCtors_.find(f.symbol);
    if (f.access != Access::Public || c == constexprCtors_.end() || c->second.slots.size() != given.size())
        return *why = "a constructor not public, or not constexpr", false;
    std::vector<ConstexprSlot> args(given.size());
    for (std::size_t q = 0; q < given.size(); q++) {
        const Type *p = f.params[q]->unqualified();
        bool past53 = false, x87 = false;
        if (p != given[q]) return *why = "a constructor's operand converted to its parameter", false;
        args[q].floating = p->isFloating();
        if (args[q].floating ? !foldFloating(t, t.child(id, static_cast<std::uint32_t>(q)), &args[q].d, &past53, &x87, why) || past53 || x87
                             : !fold(t, t.child(id, static_cast<std::uint32_t>(q)), &args[q].i, why))
            return false;
    }
    ConstexprSlot self;
    self.offset = c->second.thisSlot, self.pointer = true, self.obj = std::make_shared<ConstObject>();
    constexprFrames_.push_back(std::vector<ConstexprSlot>(1, ConstexprSlot()));     // foldDeclaredObject's scratch slot
    constexprFrames_.back()[0].offset = kScratchFrame;
    const bool ok = runConstructor(f.symbol, c->second, self, args, 0);
    constexprFrames_.pop_back();
    if (!ok) return *why = "a constructor's steps the evaluator does not run", false;
    *out = *self.obj;
    return true;
}

// A step under a guard, a loop or a `$vb` test is not one a constant expression takes.
bool Constexpr::runConstexpr(const Effect &e, std::size_t pos) const {
    return e.guard == 0 && e.loop < 0 && e.when < 0 && runConstexprEffect(*e.expr, pos);
}

// [dcl.init]/6: every scalar of the object at `at` zero, a union's by its first member. A pointer to a member, whose null
// is no zero, is left unset, and the object refused.
static void zeroLeavesAt(const Type *t, int at, const Target &target, ConstObject *o) {
    t = t->unqualified();
    if (t->isArray()) {
        for (long long i = 0; i < t->length(); i++) zeroLeavesAt(t->pointee(), at + static_cast<int>(i) * t->pointee()->size(target), target, o);
    } else if (t->isStructOrUnion()) {
        for (const Member &m : t->members()) {
            if (!m.name.empty()) zeroLeavesAt(m.type, at + m.offset, target, o);
            if (t->kind() == Kind::Union) return;
        }
    } else if (!t->isMemberPointer()) {
        (*o)[at] = ConstLeaf();
        (*o)[at].type = t;
    }
}

bool Constexpr::runConstexprEffect(const Expr &e, std::size_t pos) const {
    if (const Comma *c = dynamic_cast<const Comma *>(&e))
        return runConstexprEffect(c->left(), pos) && runConstexprEffect(c->right(), pos);
    if (const Call *c = dynamic_cast<const Call *>(&e)) {
        // A function returning an object into a slot of the frame - the slot holds its value from here.
        if (c->resultSlot() != 0 && c->type() != nullptr && c->type()->unqualified()->isStructOrUnion() &&
            !constexprFrames_.empty()) {
            ConstexprSlot made;
            made.offset = c->resultSlot();
            made.obj = std::make_shared<ConstObject>();
            if (!foldObject(*c, made.obj.get(), pos)) return false;
            constexprFrames_.back().push_back(made);
            return true;
        }
        return constructConst(*c, pos);
    }
    const Assign *a = dynamic_cast<const Assign *>(&e);
    if (a == nullptr || a->type() == nullptr) return false;
    const Type *t = a->target().type()->unqualified();
    // A pointer the lowering keeps in a temporary of its own - a base's address on its way.
    if (t->isPointer()) {
        const Var *v = dynamic_cast<const Var *>(&a->target());
        if (v == nullptr || !v->isLocal() || constexprFrames_.empty()) return false;
        ConstexprSlot slot;
        slot.offset = v->offset();
        int at = 0;
        if (!foldObjectPointer(a->value(), &slot.obj, &at, pos)) return false;
        slot.pointer = true;
        slot.i = at;
        std::vector<ConstexprSlot> &frame = constexprFrames_.back();
        for (std::size_t i = 0; i < frame.size(); i++)
            if (frame[i].offset == slot.offset && frame[i].global.empty()) { frame[i] = slot; return true; }
        frame.push_back(slot);
        return true;
    }
    ConstObjectPtr obj;
    int at = 0;
    if (!objectAddress(a->target(), &obj, &at, pos)) return false;
    if (t->isStructOrUnion()) {
        // `: B()`, zeroed: the number 0 of the class's own type
        if (dynamic_cast<const Num *>(&a->value()) != nullptr) { zeroLeavesAt(t, at, p_.target_, obj.get()); return true; }
        ConstObject value;
        if (!foldObject(a->value(), &value, pos)) return false;
        storeSubObject(*obj, at, t->size(p_.target_), value);
        return true;
    }
    if (!t->isArithmetic()) return false;
    ConstLeaf leaf;
    leaf.type = t;
    if (t->isFloating()) {
        if (!foldFloating(a->value(), &leaf.d)) return false;
    } else {
        if (!fold(a->value(), &leaf.i, pos)) return false;
        leaf.i = narrowTo(leaf.i, t);
    }
    storeSubObject(*obj, at, t->size(p_.target_), ConstObject());
    (*obj)[at] = leaf;
    return true;
}

// **The object a declaration builds**, from the steps it was lowered to.
bool Constexpr::foldDeclaredObject(const std::vector<Effect> &init, const Var &target, ConstObject *out,
                                std::size_t pos) {
    ConstexprSlot self;
    self.offset = target.isLocal() ? target.offset() : 0;
    if (!target.isLocal()) self.global = target.symbol();
    self.obj = std::make_shared<ConstObject>();
    ConstexprSlot scratch;
    scratch.offset = kScratchFrame;
    std::vector<ConstexprSlot> frame;
    frame.push_back(scratch);
    frame.push_back(self);
    constexprFrames_.push_back(frame);
    bool ok = true;
    for (const Effect &e : init) ok = ok && runConstexpr(e, pos);
    constexprFrames_.pop_back();
    ok = ok && everyLeafSet(target.type(), 0, *self.obj);
    if (ok) *out = *self.obj;
    return ok;
}

// [dcl.constexpr]/9: no scalar of the object is left uninitialised, as a class template's constexpr constructor may leave
// one ([dcl.constexpr]/6). A union says nothing of its members, so it is not asked.
bool Constexpr::everyLeafSet(const Type *t, int at, const ConstObject &o) const {
    t = t->unqualified();
    if (t->isArray()) {
        const int w = t->pointee()->size(p_.target_);
        for (long long i = 0; i < t->length(); i++)
            if (!everyLeafSet(t->pointee(), at + static_cast<int>(i) * w, o)) return false;
        return true;
    }
    if (!t->isStructOrUnion()) return o.count(at) != 0;
    if (t->kind() == Kind::Union) return true;
    for (const Member &m : t->members()) {
        if (m.anonUnion != nullptr || m.inVirtualBase != nullptr || m.name.empty()) continue;
        if (!everyLeafSet(m.type, at + m.offset, o)) return false;
    }
    return true;
}

// An aggregate's braced list, leaf by leaf, as flattenInit lays it down.
bool Constexpr::constObjectFromInit(const Type *t, const Init &in, int base, ConstObject *out) const {
    t = t->unqualified();
    if (in.isList) {
        if (t->isArray()) {
            const int w = t->pointee()->size(p_.target_);
            for (std::size_t i = 0; i < in.items.size(); i++)
                if (!constObjectFromInit(t->pointee(), in.items[i], base + static_cast<int>(i) * w, out))
                    return false;
            for (long long i = static_cast<long long>(in.items.size()); i < t->length(); i++)
                if (!constObjectFromInit(t->pointee(), Init(), base + static_cast<int>(i) * w, out)) return false;
            return true;
        }
        if (!t->isStructOrUnion() || t->kind() == Kind::Union) return false;
        static const Init none;
        std::size_t k = 0;
        for (const Member &m : t->members()) {
            if (m.declaredIn != nullptr || m.isBitField()) return false;
            if (!constObjectFromInit(m.type, k < in.items.size() ? in.items[k] : none, base + m.offset, out))
                return false;
            k++;
        }
        return k >= in.items.size();
    }
    if (t->isArray() || t->isStructOrUnion()) {
        if (in.value != nullptr) {
            ConstObject whole;
            if (!foldObject(*in.value, &whole, in.pos)) return false;
            storeSubObject(*out, base, t->size(p_.target_), whole);
            return true;
        }
        // Left out of the list: zero, leaf by leaf.
        if (t->isArray()) {
            for (long long i = 0; i < t->length(); i++)
                if (!constObjectFromInit(t->pointee(), Init(), base + static_cast<int>(i * t->pointee()->size(p_.target_)), out))
                    return false;
            return true;
        }
        for (const Member &m : t->members())
            if (m.declaredIn == nullptr && !constObjectFromInit(m.type, Init(), base + m.offset, out)) return false;
        return true;
    }
    if (!t->isArithmetic()) return false;
    ConstLeaf leaf;
    leaf.type = t;
    if (in.value != nullptr && (t->isFloating() ? !foldFloating(*in.value, &leaf.d) : !fold(*in.value, &leaf.i, in.pos)))
        return false;
    if (!t->isFloating()) leaf.i = narrowTo(leaf.i, t);
    (*out)[base] = leaf;
    return true;
}

// The bytes a constant object is laid down as, each leaf the way flattenInit writes a scalar.
void Constexpr::constObjectPieces(const ConstObject &o, std::vector<GlobalPiece> &out) {
    for (const auto &leaf : o) {
        Init in;
        Num *n = leaf.second.type->isFloating() ? new Num(leaf.second.d) : new Num(leaf.second.i);
        n->setType(leaf.second.type);
        in.value.reset(n);
        p_.flattenScalar(leaf.second.type, in, leaf.first, out);
    }
}

// **The one answer when it does not fold**: [dcl.constexpr]/9 wants a constant, and what this
// compiler can fold of a class is a constexpr constructor's member initialisers and an aggregate's list.
void Constexpr::refuseConstexprClassObject(const std::string &name, std::size_t pos) const {
    p_.src_.fail(pos, "'" + name + "' is 'constexpr', and its value could not be worked out while compiling - "
                   "either its initialiser is not a constant expression, or it needs what folding an object "
                   "of class type does not support yet: a pointer, reference, union or bit-field member, an "
                   "array of class objects, or a constructor that is not 'constexpr'");
}

// **Every value below is carried as a `double`, exactly, or the fold says so.**
// A host `long double` is 64 bits of significand on the Linux box and 53 on the
// Mac, so the fold works in double and flags `past53` and `x87Rounded`.
bool Constexpr::foldDouble(const Expr &e, const Target &target, long double *out,
                        bool *past53, bool *x87Rounded) const {
    // **An operand of integer type is the integer fold's, at that type, and then converted** ([expr.arith.conv],
    // [conv.fpint]): only an operator of floating type is folded below.
    if (e.type() != nullptr && e.type()->isInteger()) {
        const StandIn standIn(*this, true);
        const FaultsRun faults(*this);
        long long i = 0;
        if (!fold(e, &i, e.syntax().valid() ? p_.syntaxTree_.node(e.syntax()).loc : 0)) return false;
        numberDouble(e.type(), target, 0, narrowTo(i, e.type()), out, past53);
        return true;
    }
    // **A const floating object read back**, the twin of the integral read-back fold() already
    // makes: `const double b = (1 - f) * a;` is dynamic initialisation by the letter of
    // [basic.start.init], and folding it is what every compiler does instead.
    if (const Var *v = dynamic_cast<const Var *>(&e)) {
        if (const ConstexprSlot *slot = constexprSlot(*v)) {
            if (slot->obj != nullptr || !slot->floating) return false;
            *out = slot->d;
            return true;
        }
        if (v->isLocal()) {
            if (const Local *l = p_.lookup_.findLocal(v->name()))
                if (l->isConstantDouble) { *out = l->constantDouble; return true; }
            return false;
        }
        if (const GlobalSym *g = p_.lookup_.findGlobal(v->name()))
            if (g->isConstantDouble) { *out = g->constantDouble; return true; }
        // As in fold(): a static member lives under its symbol, not in globals_.
        if (const Parser::StaticConst *sc = p_.findStaticConst(v->symbol()))
            if (sc->dknown) { *out = sc->dvalue; return true; }
        return false;
    }
    // A member of a constant object, as fold() reads one.
    if (dynamic_cast<const MemberAccess *>(&e) != nullptr || operandOf(e, '*') != nullptr) {
        ConstLeaf leaf;
        if (!foldLeaf(e, &leaf, 0) || !leaf.type->isFloating()) return false;
        *out = leaf.d;
        return true;
    }
    if (const Num *n = dynamic_cast<const Num *>(&e)) {
        numberDouble(n->type(), target, n->dvalue(), n->value(), out, past53);
        return true;
    }
    if (const Cast *c = dynamic_cast<const Cast *>(&e)) {
        if (!c->type()->isFloating()) return false;
        if (!foldDouble(c->value(), target, out, past53, x87Rounded))
            return false;
        castDouble(c->type(), target, out);
        return true;
    }
    // **A call to a constexpr function, as fold() runs one** (A11).
    if (const Call *c = dynamic_cast<const Call *>(&e)) {
        // No expression carries a position, so the depth limit is reported at
        // the constexpr function's own definition.
        auto it = constexprFns_.find(c->symbol());
        const ConstexprFn *fn = nullptr;
        if (!enterConstexprCall(*c, &fn, it == constexprFns_.end() ? 0 : it->second.pos))
            return false;
        long long whole = 0;
        const bool ok = fn->value == nullptr ? p_.tmpl_.madeCall(*fn, constexprFrames_.back(), &whole, out)
                                             : foldDouble(*fn->value, target, out, past53, x87Rounded);
        constexprFrames_.pop_back();
        return ok;
    }
    if (const Conditional *c = dynamic_cast<const Conditional *>(&e)) {
        long long t;
        if (!fold(c->cond(), &t, 0)) return false;
        return foldDouble(t ? c->thenArm() : c->elseArm(), target, out, past53, x87Rounded);
    }
    if (const Expr *negated = operandOf(e, '-')) {
        if (!foldDouble(*negated, target, out, past53, x87Rounded)) return false;
        *out = -*out;
        return true;
    }

    if (const Binary *b = dynamic_cast<const Binary *>(&e)) {
        long double l, r;
        if (!foldDouble(b->lhs(), target, &l, past53, x87Rounded) ||
            !foldDouble(b->rhs(), target, &r, past53, x87Rounded))
            return false;
        if (b->op() == BinOp::LAnd || b->op() == BinOp::LOr) return false;
        return binaryDouble(arithOf(b->op()), b->type(), target, l, r, out, past53, x87Rounded);
    }
    return false;
}

// foldDouble's arithmetic, shared by its two readers - the Ast's above and the typed tree's below (3R-d, eighth lane).
static void numberDouble(const Type *t, const Target &target, long double d, long long i, long double *out, bool *past53) {
    if (t->isFloating()) {
        *out = inType(t, target, d);
        return;
    }
    const bool negative = i < 0 && t->isSigned(target);
    unsigned long long a = negative ? 0ULL - static_cast<unsigned long long>(i) : static_cast<unsigned long long>(i);
    while (a != 0 && (a & 1) == 0) a >>= 1;
    if (a >= (1ULL << 53)) *past53 = true;
    *out = negative ? static_cast<double>(i) : static_cast<double>(static_cast<unsigned long long>(i));
}

static void castDouble(const Type *ct, const Target &target, long double *out) {
    if (ct->kind() == Kind::Float)       *out = static_cast<float>(*out);
    else if (ct->kind() == Kind::Double) *out = static_cast<double>(*out);
    else if (ct->kind() == Kind::LongDouble && !ct->isX87(target))
                                         *out = static_cast<double>(*out);
}

static bool binaryDouble(Arith op, const Type *type, const Target &target, long double l, long double r, long double *out,
                         bool *past53, bool *x87Rounded) {
    {
        Kind bk = type->kind();
        bool asDouble = bk == Kind::Double ||
                        (bk == Kind::LongDouble && !type->isX87(target));
        if (bk == Kind::Float) {
            float v = 0;
            if (!floatingArith(op, static_cast<float>(l), static_cast<float>(r), &v)) return false;
            *out = v;
            return true;
        }
        if (asDouble) {
            double v = 0;
            if (!floatingArith(op, static_cast<double>(l), static_cast<double>(r), &v)) return false;
            *out = v;
            return true;
        }
        // The x87 lane. The operands are exact doubles by construction, so the
        // one question is whether this result still fits one - unless an integer
        // past 53 bits fed in, where the only honest answer is the flag.
        if (*past53) *x87Rounded = true;
        const double dl = static_cast<double>(l);
        const double dr = static_cast<double>(r);
        double sum;
        bool fits;
        switch (op) {
        case Arith::Add: {
            sum = dl + dr;
            const double bb = sum - dl;
            fits = (dl - (sum - bb)) + (dr - bb) == 0.0;
            break;
        }
        case Arith::Sub: {
            sum = dl - dr;
            const double bb = sum - dl;
            fits = (dl - (sum - bb)) + (-dr - bb) == 0.0;
            break;
        }
        case Arith::Mul:
            sum = dl * dr;
            fits = std::fma(dl, dr, -sum) == 0.0;
            break;
        case Arith::Div:
            if (dr == 0) return false;
            sum = dl / dr;
            fits = std::fma(sum, dr, -dl) == 0.0;
            break;
        default: return false;
        }
        if (sum != 0.0 && sum > -2.2250738585072014e-308 &&
                          sum <  2.2250738585072014e-308)
            fits = false;
        if (!fits) *x87Rounded = true;
        *out = sum;
        return true;
    }
}

// foldDouble's cases over a typed expression.
bool Constexpr::foldFloating(const TypedTree &t, TypedId id, long double *out, bool *past53, bool *x87Rounded, const char **why) const {
    const syntax::Tree &st = p_.syntaxTree_;
    const TypedNode &n = t.node(id);
    const syntax::Kind kind = st.node(n.syntax).kind;
    const std::string &op = st.text(n.syntax);
    const Type *type = n.type;
    if (type == nullptr) { *why = "untyped"; return false; }
    if (typedFrame_ == nullptr && !constexprFrames_.empty()) { *why = "inside a constexpr call"; return false; }
    long double l = 0, r = 0;
    long long i = 0;
    if (type->isInteger()) {     // as the Ast's: the integer fold's at its type, then converted
        if (!fold(t, id, &i, why)) return false;
        numberDouble(type, p_.target_, 0, narrowTo(i, type), out, past53);
        return true;
    }
    switch (kind) {
    case syntax::Kind::Paren:
        return n.count == 1 && foldFloating(t, t.child(id, 0), out, past53, x87Rounded, why);
    case syntax::Kind::FloatLit:
        if (n.literal == 0 || !type->isFloating()) { *why = "a floating literal not recorded"; return false; }
        numberDouble(type, p_.target_, t.literal(id).dvalue, 0, out, past53);
        return true;
    case syntax::Kind::Name: case syntax::Kind::Member: {
        const Resolution &res = t.resolution(id);
        ConstLeaf held;     // a made member's parameter or its own member, as fold reads one
        if (framed(t, id, true, &held, why)) { *out = held.d; return true; }
        if (*why != nullptr) return false;
        const Parser::StaticConst *sc = res.what == Resolution::StaticMember ? p_.findStaticConst(res.symbol) : nullptr;
        const GlobalSym *g = res.what == Resolution::Global ? p_.lookup_.findGlobal(res.name.empty() ? op : res.name) : nullptr;
        if (type->isFloating() && sc != nullptr && sc->dknown) { *out = sc->dvalue; return true; }
        if (type->isFloating() && g != nullptr && g->isConstantDouble) { *out = g->constantDouble; return true; }
        *why = "a name with no floating constant";
        return false;
    }
    case syntax::Kind::Conditional: {
        if (!fold(t, t.child(id, 0), &i, why)) return false;
        return foldFloating(t, t.child(id, i ? 1 : 2), out, past53, x87Rounded, why);
    }
    case syntax::Kind::Cast:
        if (n.count == 0 || !type->isFloating()) { *why = "a cast to no floating type"; return false; }
        if (!foldFloating(t, t.child(id, n.count - 1), out, past53, x87Rounded, why)) return false;
        castDouble(type, p_.target_, out);
        return true;
    case syntax::Kind::Unary:
        if (op != "-" || !type->isFloating()) { *why = "a floating unary operator outside the fold"; return false; }
        if (!foldFloating(t, t.child(id, 0), out, past53, x87Rounded, why)) return false;
        *out = -*out;
        return true;
    case syntax::Kind::Binary: {
        static const char *const ops[] = { "+", "-", "*", "/" };
        static const Arith ariths[] = { Arith::Add, Arith::Sub, Arith::Mul, Arith::Div };
        std::size_t k = 0;
        while (k < 4 && op != ops[k]) k++;
        if (k == 4 || !type->isFloating()) { *why = "a floating operator outside the fold"; return false; }
        if (!foldFloating(t, t.child(id, 0), &l, past53, x87Rounded, why) || !foldFloating(t, t.child(id, 1), &r, past53, x87Rounded, why))
            return false;
        if (binaryDouble(ariths[k], type, p_.target_, l, r, out, past53, x87Rounded)) return true;
        *why = "a floating fault";
        return false;
    }
    default:
        *why = syntax::kindName(kind);
        return false;
    }
}

}   // namespace sema
