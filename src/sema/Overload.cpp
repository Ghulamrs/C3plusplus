// sema::Overload - see Overload.h.

#include "Overload.h"
#include "../parser/Parser.h"
#include "../parser/ParserInternal.h"
#include "../Source.h"

#include <algorithm>

namespace sema {

// The integral and floating promotions, [conv.prom] and [conv.fpprom], and only those - every other arithmetic pairing is a conversion, which ranks below; it is what makes f(int) beat f(double) for a char argument.
static bool isPromotion(const Type *from, const Type *to) {
    if (from->isScopedEnumeration()) return false;
    // [conv.prom]/3: an enumeration to the type its underlying integer promotes to.
    if (from->isEnumeration() && !to->isEnumeration()) {
        const Kind k = from->kind();
        const bool small = k == Kind::Bool || k == Kind::Char || k == Kind::SChar ||
                           k == Kind::UChar || k == Kind::Short || k == Kind::UShort;
        return to->kind() == (small ? Kind::Int : k);
    }
    if (to->kind() == Kind::Int) {
        switch (from->kind()) {
            case Kind::Bool: case Kind::Char: case Kind::SChar: case Kind::UChar:
            case Kind::Short: case Kind::UShort: case Kind::WChar: case Kind::Char16:
                return true;
            default:
                return false;
        }
    }
    if (to->kind() == Kind::UInt && from->kind() == Kind::Char32) return true;
    return to->kind() == Kind::Double && from->kind() == Kind::Float;
}

std::string Overload::refQualifierMixRefusal(RefQual written, RefQual other) {
    const RefQual with = written != RefQual::None ? written : other;
    const std::string spelt = std::string("with ref-qualifier '") +
                              (with == RefQual::LValue ? "&" : "&&") + "'";
    const std::string none = "without a ref-qualifier";
    return "cannot overload a member function " + (written != RefQual::None ? spelt : none) +
           " with a member function " + (written != RefQual::None ? none : spelt) + " - [over.load]/2";
}


RankedArgument Overload::ranked(const Expr &arg) {
    RankedArgument a;
    a.type = TypeTable::id(arg.type());
    if (arg.type() != nullptr) {
        a.function = TypeTable::id(p_.functionDesignated(arg));
        a.lvalue = markedLvalue(arg);
        a.nullConstant = isNullConstant(arg) && !arg.type()->unqualified()->isEnumeration();     // [conv.ptr]/1: no enumerator
    }
    a.stringLiteral = dynamic_cast<const StrLit *>(&arg) != nullptr;
    a.constructs = [this, &arg](const Type *to) { return p_.convertingConstructor(to, arg) != nullptr; };
    return a;
}

Rank Overload::rankArgument(const RankedArgument &arg, const Type *param) {
    const Type *given = p_.types_.type(arg.type);
    // A read's `resize(n, 0)` against `resize(size_type, C)`: a parameter over the pattern's own takes any argument.
    if (p_.patternBody_ && p_.dependentType(param)) return Rank::Conversion;

    // A reference parameter binds or it does not; there is no conversion to
    // rank.
    if (param->isReference()) {
        const Type *want = param->pointee();

        // **A reference to a function binds a function lvalue of its type** - [dcl.init.ref]/5,
        // an exact match; a name arrives as its address, `&f`, and that is the same function.
        if (want->isFunction()) {
            const Type *fn = p_.types_.type(arg.function);
            return fn != nullptr && fn->unqualified() == want->unqualified() ? Rank::Identity
                                                                             : Rank::None;
        }

        // **A reference to an array binds to an array of the same length**,
        // without the decay a by-value parameter would apply.
        if (want->isArray() && given->isArray() && want->sameArrayShape(given)) {
            const Type *we = want->innermostElement();
            const Type *ge = given->innermostElement();
            if (we->unqualified() == ge->unqualified()) {
                if (!we->isConst() && ge->isConst()) return Rank::None;
                // The category as any reference asks it: `&&` takes no lvalue, a string literal being one (M1).
                const bool lvalue = arg.lvalue || arg.stringLiteral;
                if (param->isRValueReference() ? lvalue : (!lvalue && !we->isConst())) return Rank::None;
                return we->isConst() && !ge->isConst() ? Rank::Qualification
                                                       : Rank::Identity;
            }
        }

        // **A reference to a base binds to a derived object** - [dcl.init.ref], a derived-to-base Conversion,
        // so `f(Base &)` loses to `f(Derived &)` for a Derived; /5 binds a const one to a derived class
        // temporary too, `f(D(3))` for `f(const B &)`, and a `B &&` a derived rvalue, `std::move(e)`.
        if (want->unqualified() != given->unqualified() &&
            p_.accessibleBaseOffset(given, want) > -1 &&
            (param->isRValueReference()
                 ? !arg.lvalue
                 : (arg.lvalue || (want->isConst() && given->unqualified()->isStructOrUnion())))) {
            if (!want->isConst() && given->isConst()) return Rank::None;
            return Rank::Conversion;
        }

        if (want->unqualified() != given->unqualified()) {
            // **A `const T &` takes a temporary, so a conversion** - [over.ics.user]: the converting constructor makes
            // an object and the reference binds to it; an rvalue reference does too, [dcl.init.ref]/5 (M1,
            // `v.push_back(nullptr)`) - not where the two are reference-related, /5.4.1.
            const bool related = given->unqualified()->isStructOrUnion() && want->unqualified()->isStructOrUnion() &&
                                 p_.accessibleBaseOffset(given, want) > -1;
            const bool takesTemporary = want->isConst() || (param->isRValueReference() && !related);
            if (takesTemporary && rankingConversion_ == 0) {
                rankingConversion_++;
                // A class target is reached by its converting constructor or by
                // the argument's conversion function, [over.ics.user]; the second
                // was missing, and `take(const B &)` refused an A with `operator B`.
                const bool usable =
                    want->unqualified()->isStructOrUnion()
                        ? ((arg.constructs && arg.constructs(want)) ||
                           (given->unqualified()->isStructOrUnion() &&
                            p_.conversionFunction(given, want->unqualified()) != nullptr))
                        : (given->unqualified()->isStructOrUnion() &&
                           p_.conversionFunction(given, want) != nullptr);
                rankingConversion_--;
                if (usable) return userDefinedRank(given, want);
            }
            // **And a standard conversion makes that temporary too.**
            if (takesTemporary) {
                const Rank direct = rankArgument(arg, want->unqualified());
                if (direct != Rank::None) return direct;
            }
            return Rank::None;
        }
        if (!want->isConst() && given->isConst()) return Rank::None;

        // **No rvalue reference for an lvalue** - `++x`, `x = 5` and `x += 2` among them (M1 L12).
        if (param->isRValueReference() && arg.lvalue) return Rank::None;
        // `const T &&` for a `T` rvalue adds a qualifier, as `const T &` does below - [over.ics.rank]/3.2.6,
        // so that `fwd(std::move(x))` picks fwd<int> over the fwd<const int> an earlier call made (1.27).
        if (param->isRValueReference())
            return want->isConst() && !given->isConst() ? Rank::Qualification : Rank::Identity;

        // **A value has no lvalue to bind, so `T &` is not viable for one**.
        if (!arg.lvalue) return want->isConst() ? Rank::Qualification : Rank::None;

        return want->isConst() && !given->isConst() ? Rank::Qualification
                                                    : Rank::Identity;
    }

    const Type *from = p_.decayedType(given);
    const Type *to = param;

    if (from == to) return Rank::Identity;
    // Top-level const on the parameter is not part of its type for this purpose.
    if (from->unqualified() == to->unqualified()) return Rank::Identity;

    // Nothing converts to an enumeration implicitly - [conv.integral]/1 starts from one - and a
    // scoped one converts to nothing, [dcl.enum]/10.
    if (from->isArithmetic() && to->unqualified()->isEnumeration() && !p_.rules().integerConvertsToEnumeration())
        return Rank::None;
    if (from->isScopedEnumeration()) return Rank::None;
    if (from->isArithmetic() && to->isArithmetic())
        return isPromotion(from, to) ? Rank::Promotion : Rank::Conversion;

    if (to->isPointer() && from->isPointer()) {
        // A qualification conversion - char * to const char *.
        if (qualificationConvertible(from, to)) return Rank::Qualification;
        // Derived * to Base * is a pointer conversion, which ranks below a
        // promotion - so f(Base *) loses to f(Derived *) for a Derived *,
        // which is what [over.ics.rank] asks for.
        if (from->pointee()->unqualified() != to->pointee()->unqualified() &&
            p_.accessibleBaseOffset(from->pointee(), to->pointee()) >= 0 &&
            (to->pointee()->isConst() || !from->pointee()->isConst()))
            return Rank::Conversion;
        if (to->pointee()->isVoid() && !to->pointee()->isConst() &&
            from->pointee()->isConst())
            return Rank::None;
        // [conv.ptr]/2: any object pointer to void *, and never back without a cast - in C++; C (6.3.16.1) goes both ways.
        if (to->pointee()->isVoid()) return Rank::Conversion;
        if (from->pointee()->isVoid() && p_.rules().voidPointerConvertsToObjectPointer() &&
            (to->pointee()->isConst() || !from->pointee()->isConst()))
            return Rank::Conversion;
        return Rank::None;
    }

    // [conv.mem]/1: the literal 0 is a null pointer to member as well, a pointer conversion.
    if ((to->isPointer() || to->isMemberPointer()) && from->isInteger())
        return arg.nullConstant ? Rank::Conversion : Rank::None;

    // **`nullptr` converts to any pointer and to any pointer to member**, both
    // pointer conversions - so `f(void *)` and `f(char *)` are ambiguous for it, as
    // clang reports. **And not to bool here**: that conversion is direct-init only.
    if (from->isNullPtr() && (to->isPointer() || to->isMemberPointer()))
        return Rank::Conversion;
    if (p_.memberPointerToDerived(from, to) > 0) return Rank::Conversion;

    // And the literal 0 converts *to* std::nullptr_t, at the same rank - which
    // is why `f(0)` against `f(decltype(nullptr))` and `f(char *)` is
    // ambiguous, measured.
    if (to->isNullPtr() && from->isInteger())
        return arg.nullConstant ? Rank::Conversion : Rank::None;

    // [over.best.ics]/6: a derived object passed by value to a base is a derived-to-base Conversion.
    if (to->unqualified()->isStructOrUnion() && from->unqualified()->isStructOrUnion() &&
        to->unqualified() != from->unqualified() && p_.accessibleBaseOffset(from, to->unqualified()) >= 0)
        return Rank::Conversion;

    // **Last of all, a user-defined conversion** - [over.ics.rank]/2 puts one
    // below every standard conversion, so this is asked only where nothing
    // above it answered.
    if (rankingConversion_ == 0) {
        rankingConversion_++;
        const bool usable =
            to->unqualified()->isStructOrUnion()
                ? ((arg.constructs && arg.constructs(to)) ||
                   (from->unqualified()->isStructOrUnion() &&
                    p_.conversionFunction(from, to->unqualified()) != nullptr))
                : (from->unqualified()->isStructOrUnion() &&
                   p_.conversionFunction(from, to) != nullptr);
        rankingConversion_--;
        if (usable) return userDefinedRank(from, to);
    }

    return Rank::None;
}

// [over.ics.rank]/3.3: user-defined sequences through one conversion function are told apart by their second
// standard conversion: `lng(long)` beats `lng(int)` for `operator long()`. One scalar conversion function reaches
// every scalar target, sub-rank its distance from the result; a class target keeps the plain rank (1.27, item 3).
Rank Overload::userDefinedRank(const Type *from, const Type *to) {
    const Type *want = to->unqualified();
    if (want->isStructOrUnion()) return Rank::UserDefined;
    const Signature *via = p_.soleNumericConversion(from);
    if (via == nullptr) return Rank::UserDefined;
    const Type *gives = via->returns->unqualified();
    if (gives == want) return Rank::UserDefined;
    if (gives->isPointer() && want->isPointer() && qualificationConvertible(gives, want))
        return Rank::UserDefined;
    if (gives->isArithmetic() && want->isArithmetic() && isPromotion(gives, want))
        return Rank::UserDefinedPromotion;
    return Rank::UserDefinedConversion;
}

std::string Overload::describeSignature(const Signature &f) {
    std::string out = f.name + "(";
    for (std::size_t i = 0; i < f.params.size(); i++) {
        if (i > 0) out += ", ";
        out += f.params[i]->describe();
    }
    if (f.variadic) out += f.params.empty() ? "..." : ", ...";
    out += ")";
    if (f.constThis) out += " const";
    return out + (f.refThis == RefQual::LValue ? " &" : f.refThis == RefQual::RValue ? " &&" : "");
}

// [over.match.funcs]/4: `X &&` for `&&`, else `X &` - and an rvalue still binds an unqualified
// member's; `const &` binds an rvalue as any const lvalue reference does, [dcl.init.ref]/5.
bool Overload::refQualifierViable(RefQual ref, bool constThis, bool objectLvalue) {
    if (ref == RefQual::None) return true;
    if (ref == RefQual::RValue) return !objectLvalue;
    return objectLvalue || constThis;
}

std::string Overload::refQualifierRefusal(const std::string &name, bool objectLvalue) {
    return "'this' argument to member function '" + name + "' is an " +
           (objectLvalue ? "lvalue, but function has rvalue ref-qualifier"
                         : "rvalue, but function has non-const lvalue ref-qualifier");
}

// The best viable function, or a refusal naming every candidate: F beats G
// when it is no worse on every argument and better on one, and two that each
// win an argument are the ambiguity.
const Type *Overload::rankedParameter(const Signature &f, std::size_t i,
                                    bool ranksObject) {
    if (ranksObject) {
        if (i == 0) return nullptr;
        i--;
    }
    return i < f.params.size() ? f.params[i] : nullptr;
}

// **A by-value parameter and a reference to the same type are the same
// match**, and [over.ics.rank] gives neither a way to beat the other: one
// copies the argument, one binds it, and both are the identity conversion.
bool Overload::sameMatchEitherWay(const Type *pa, const Type *pb) {
    if (pa == nullptr || pb == nullptr) return false;
    const bool ra = pa->isReference(), rb = pb->isReference();
    if (ra == rb) return false;
    const Type *va = ra ? pa->pointee()->unqualified() : pa->unqualified();
    const Type *vb = rb ? pb->pointee()->unqualified() : pb->unqualified();
    return va == vb;
}

// **Two parameters that took one argument at the same rank** (1.27, review item 3), per [over.ics.rank]: /3.2.3 an
// rvalue reference binding an rvalue beats an lvalue one; /3.2.6, /4.3 the less cv-qualified reference or pointer
// target; /4.4 the nearer base (`H *` over `G *` for an `I *`), class over `void *`. /4 needs the argument.
int Overload::closerTarget(const Type *pa, const Type *pb, const Type *given) const {
    if (pa == nullptr || pb == nullptr || given == nullptr) return 0;
    struct Nearer {
        static int derived(const Parser &p, const Type *a, const Type *b, const Type *from) {
            if (from == nullptr || !from->isStructOrUnion()) return 0;
            if (a == b || !a->isStructOrUnion() || !b->isStructOrUnion()) return 0;
            if (p.accessibleBaseOffset(a, b) >= 0) return 1;
            if (p.accessibleBaseOffset(b, a) >= 0) return -1;
            return 0;
        }
    };
    if (pa->isReference() && pb->isReference()) {
        const Type *ta = pa->pointee(), *tb = pb->pointee();
        if (ta->unqualified() == tb->unqualified()) {
            if (ta->isConst() != tb->isConst()) return ta->isConst() ? -1 : 1;
            if (pa->isRValueReference() != pb->isRValueReference())
                return pa->isRValueReference() ? 1 : -1;
            return 0;
        }
        return Nearer::derived(p_, ta->unqualified(), tb->unqualified(), given->unqualified());
    }
    if (pa->isPointer() && pb->isPointer() && (given->isPointer() || given->isArray())) {
        const Type *ta = pa->pointee(), *tb = pb->pointee();
        const Type *object = given->pointee()->unqualified();   // an array decays to its element's
        if (ta->unqualified() == tb->unqualified())
            return ta->isConst() == tb->isConst() ? 0 : ta->isConst() ? -1 : 1;
        if (tb->isVoid() && ta->unqualified()->isStructOrUnion() && object->isStructOrUnion()) return 1;
        if (ta->isVoid() && tb->unqualified()->isStructOrUnion() && object->isStructOrUnion()) return -1;
        return Nearer::derived(p_, ta->unqualified(), tb->unqualified(), object);
    }
    if (!pa->isReference() && !pb->isReference())
        return Nearer::derived(p_, pa->unqualified(), pb->unqualified(), given->unqualified());
    return 0;
}

bool Overload::betterCandidate(const std::vector<Rank> &a,
                             const std::vector<Rank> &b,
                             const Signature &fa, const Signature &fb,
                             bool ranksObjectA, bool ranksObjectB) const {
    bool better = false, worse = false;
    for (std::size_t i = 0; i < a.size() && i < b.size(); i++) {
        const Type *pa = rankedParameter(fa, i, ranksObjectA);
        const Type *pb = rankedParameter(fb, i, ranksObjectB);
        if (a[i] == b[i]) {
            // [over.ics.rank]/3.3 then /3.2.3: one conversion making a temporary for both, `&&` binds it as an rvalue.
            if (a[i] >= Rank::UserDefined && a[i] <= Rank::UserDefinedConversion && pa != nullptr && pb != nullptr &&
                pa->isReference() && pb->isReference() && pa->isRValueReference() != pb->isRValueReference() &&
                pa->referent()->unqualified() == pb->referent()->unqualified()) {
                if (pa->isRValueReference()) better = true;
                else worse = true;
                continue;
            }
            if (a[i] > Rank::Conversion) continue;
            const int closer =
                closerTarget(pa, pb, i < rankingGiven_.size() ? rankingGiven_[i] : nullptr);
            if (closer > 0) better = true;
            if (closer < 0) worse = true;
            continue;
        }
        if (sameMatchEitherWay(pa, pb) &&
            a[i] <= Rank::Qualification && b[i] <= Rank::Qualification)
            continue;
        // [over.ics.rank]/3.3: a user-defined sequence is compared with another only through the
        // same conversion function; a class target was reached by a constructor, so with one on
        // either side the two stay level.
        if (a[i] >= Rank::UserDefined && a[i] <= Rank::UserDefinedConversion &&
            b[i] >= Rank::UserDefined && b[i] <= Rank::UserDefinedConversion) {
            const Type *va = pa != nullptr ? (pa->isReference() ? pa->pointee() : pa) : nullptr;
            const Type *vb = pb != nullptr ? (pb->isReference() ? pb->pointee() : pb) : nullptr;
            if (va == nullptr || vb == nullptr || va->unqualified()->isStructOrUnion() ||
                vb->unqualified()->isStructOrUnion())
                continue;
        }
        if (a[i] < b[i]) better = true;
        if (a[i] > b[i]) worse = true;
    }
    if (better && worse) return false;
    if (better) return true;
    if (worse) return false;
    // [over.ics.rank]/3.2.3: two ref-qualified members both viable means an rvalue object,
    // which `&&` binds as an rvalue reference where `const &` binds an lvalue one.
    if (ranksObjectA && ranksObjectB && fa.refThis != fb.refThis &&
        fa.refThis != RefQual::None && fb.refThis != RefQual::None)
        return fa.refThis == RefQual::RValue;
    if (fa.fromTemplate && fb.fromTemplate && fa.pattern != nullptr &&
        fb.pattern != nullptr)
        return moreSpecializedFunction(fa, fb);
    return !fa.fromTemplate && fb.fromTemplate;
}

bool Overload::moreSpecializedFunction(const Signature &a, const Signature &b) const {
    return moreSpecializedPattern(a.pattern, b.pattern);
}

bool Overload::moreSpecializedPattern(const Type *a, const Type *b) const {
    if (a == nullptr || b == nullptr) return false;
    struct Order {
        static bool atLeast(const Parser &p, const Type *a, const Type *b) {
            const std::vector<const Type *> &pa = a->params(), &pb = b->params();
            if (pa.size() != pb.size()) return false;
            // b's parameters bound afresh; a's stand as the opaque types they are.
            std::vector<const Type *> binding(pb.size() + pa.size());
            std::string why;
            // [temp.deduct.partial]/5-7: a reference is its referent, then top-level cv goes - S(T) and S(const T &) tie.
            const auto bare = [](const Type *t) { return (t->isReference() ? t->referent() : t)->unqualified(); };
            for (std::size_t i = 0; i < pa.size(); i++)
                if (!p.tmpl_.matchPattern(bare(pb[i]), bare(pa[i]), &binding, &why)) return false;
            return true;
        }
    };
    const bool ab = Order::atLeast(p_, a, b), ba = Order::atLeast(p_, b, a);
    if (!ab || !ba) return ab && !ba;
    // [temp.deduct.partial]/9-10, a tie both ways: of two references an lvalue one beats an rvalue one, then the more const
    // referent is the more specialized (`const T &` over `T &`) - for some parameter, and no less for any other.
    bool more = false;
    for (std::size_t i = 0; i < a->params().size(); i++) {
        const Type *x = a->params()[i], *y = b->params()[i];
        if (!x->isReference() || !y->isReference()) continue;
        int s = 0;
        if (x->isRValueReference() != y->isRValueReference()) s = x->isRValueReference() ? -1 : 1;
        else if (x->referent()->isConst() != y->referent()->isConst()) s = x->referent()->isConst() ? 1 : -1;
        if (s < 0) return false;
        if (s > 0) more = true;
    }
    return more;
}


OperatorChoice Overload::resolveOperator(const std::string &name,
                                               const Expr &left,
                                               const Expr *right,
                                               std::size_t pos) {
    // **A non-member operator may be a function template.** Deduce and
    // instantiate every one that applies before ranking, so `a + b` for a
    // class template reaches `template <int N> V<N> operator+(V<N>, V<N>)`.
    {
        std::vector<const Type *> argTypes, operands(1, left.type());
        argTypes.push_back(p_.tmpl_.deductionArgType(left));
        if (right != nullptr) argTypes.push_back(p_.tmpl_.deductionArgType(*right));
        if (right != nullptr) operands.push_back(right->type());
        p_.tmpl_.instantiateViableTemplates(p_.tmpl_.operatorTemplates(name, operands), argTypes, pos);
    }

    // **A member operator may be a template too**, `H * x` where operator* is
    // written `template <int VMAX> V<VMAX> operator*(const V<VMAX> &) const`.
    if (right != nullptr) {
        const Type *lp = left.type()->unqualified();
        if (lp->isStructOrUnion()) {
            std::vector<const Type *> one;
            one.push_back(p_.tmpl_.deductionArgType(*right));
            p_.tmpl_.instantiateViableMemberTemplates(p_.declaringClassOf(lp, name), name, one, pos);
        }
    }
    const RankedArgument r = right != nullptr ? ranked(*right) : RankedArgument();
    std::size_t chosen = 0;
    std::string ambiguous;
    const OperatorChoice choice = chooseOperator(name, ranked(left), objectIsLvalue(left), right != nullptr ? &r : nullptr, &chosen, &ambiguous);
    if (!ambiguous.empty()) p_.src_.fail(pos, ambiguous);
    return choice;
}

OperatorChoice Overload::chooseOperator(const std::string &name, const RankedArgument &left, bool leftObjectLvalue,
                                        const RankedArgument *right, std::size_t *chosen, std::string *ambiguous) {
    // A unary operator is the same question with one operand: a member takes it as
    // its implicit object and writes no parameter, a non-member writes one. One
    // rank each way, so the comparison is the same comparison.
    const std::size_t written = right != nullptr ? 1u : 0u;
    std::vector<std::vector<Rank> > ranks;
    std::vector<std::size_t> which;      // index into functions_
    std::vector<bool> member;

    const Type *lt = p_.types_.type(left.type);
    const Type *rt = right != nullptr ? p_.types_.type(right->type) : nullptr;
    const Type *plain = lt->unqualified();
    if (plain->isStructOrUnion()) {
        const Type *owner = p_.lookup_.findMemberOwner(plain, name);
        if (owner != nullptr) {
            const std::string key = owner->tag() + "::" + name;
            if (const std::vector<std::size_t> *found = p_.lookup_.overloadsOf(key)) {
                // Ranking may declare functions, which moves functions_ and may grow this set.
                const std::vector<std::size_t> set(*found);
                for (std::size_t k = 0; k < set.size(); k++) {
                    const Signature f = p_.lookup_.functions_[set[k]];
                    if (f.params.size() != written) continue;
                    // The object parameter binds like any other reference: exact
                    // where the constness agrees, a qualification conversion for a
                    // const member on a non-const object, no match the other way.
                    if (lt->isConst() && !f.constThis) continue;
                    if (!refQualifierViable(f.refThis, f.constThis, leftObjectLvalue)) continue;
                    std::vector<Rank> r;
                    r.push_back(lt->isConst() == f.constThis ? Rank::Identity
                                                             : Rank::Qualification);
                    if (right != nullptr) {
                        Rank second = rankArgument(*right, f.params[0]);
                        if (second == Rank::None) continue;
                        r.push_back(second);
                    }
                    ranks.push_back(r);
                    which.push_back(set[k]);
                    member.push_back(true);
                }
            }
        }
    }

    const std::vector<std::string> keys =
        p_.lookup_.lookupKeys(name, lt, rt);
    for (std::size_t ki = 0; ki < keys.size(); ki++) {
        const std::vector<std::size_t> *found = p_.lookup_.overloadsOf(keys[ki]);
        if (found == nullptr) continue;
        const std::vector<std::size_t> set(*found);
        for (std::size_t k = 0; k < set.size(); k++) {
            // Two keys may reach one function - the bare name and its namespace's - and it is one candidate.
            if (std::find(which.begin(), which.end(), set[k]) != which.end()) continue;
            const Signature f = p_.lookup_.functions_[set[k]];
            if (f.params.size() != written + 1) continue;
            // [over.match.oper]/3.2: with no operand of class type, a non-member is a candidate only if a
            // parameter takes an operand's enumeration itself - `op == __fn_clone` is no call (M1).
            if (!plain->isStructOrUnion() && (right == nullptr || !rt->unqualified()->isStructOrUnion())) {
                auto takes = [](const Type *param, const Type *operand) {
                    const Type *e = operand->unqualified();
                    const Type *p = param->isReference() ? param->referent() : param;
                    return e->isEnumeration() && p->unqualified() == e;
                };
                if (!takes(f.params[0], lt) && !(right != nullptr && takes(f.params[1], rt))) continue;
            }
            Rank a = rankArgument(left, f.params[0]);
            if (a == Rank::None) continue;
            std::vector<Rank> r;
            r.push_back(a);
            if (right != nullptr) {
                Rank b = rankArgument(*right, f.params[1]);
                if (b == Rank::None) continue;
                r.push_back(b);
            }
            ranks.push_back(r);
            which.push_back(set[k]);
            member.push_back(false);
        }
    }

    if (which.empty()) return OperatorChoice::None;

    rankingGiven_.clear();
    rankingGiven_.push_back(lt);
    if (right != nullptr) rankingGiven_.push_back(rt);
    std::size_t best = 0;
    for (std::size_t k = 1; k < which.size(); k++)
        if (betterCandidate(ranks[k], ranks[best],
                            p_.lookup_.functions_[which[k]], p_.lookup_.functions_[which[best]],
                            member[k], member[best]))
            best = k;
    for (std::size_t k = 0; k < which.size(); k++) {
        if (k == best) continue;
        if (!betterCandidate(ranks[best], ranks[k],
                             p_.lookup_.functions_[which[best]], p_.lookup_.functions_[which[k]],
                             member[best], member[k])) {
            std::string why = "this use of '" + name + "' is ambiguous";
            for (std::size_t j = 0; j < which.size(); j++)
                why += std::string("\n    candidate: ") +
                       (member[j] ? "member " : "") +
                       describeSignature(p_.lookup_.functions_[which[j]]);
            *ambiguous = why;
            break;
        }
    }
    *chosen = which[best];
    return member[best] ? OperatorChoice::Member : OperatorChoice::NonMember;
}

// The fewest arguments a call may give: every parameter that has no default.
// [dcl.fct.default] requires the defaults to be a suffix, so this is a count
// and not a set.
std::size_t Overload::leastArguments(const Signature &f) const {
    std::map<std::string, std::vector<std::size_t> >::const_iterator it =
        p_.defaultArgs_.find(f.symbol);
    if (it == p_.defaultArgs_.end()) return f.params.size();
    std::size_t least = f.params.size();
    while (least > 0 && least <= it->second.size() && it->second[least - 1] != 0)
        least--;
    return least;
}


template <class Args> static std::vector<const Type *> argumentTypes(const Args &args) {
    std::vector<const Type *> types;
    for (std::size_t i = 0; i < args.size(); i++) types.push_back(args[i]->type());
    return types;
}

std::string Overload::lookupName(const std::string &written, const std::vector<const Type *> &types, const Type *object) const {
    // An unqualified name inside a namespace names that namespace's function
    // if it has one - the enclosing scopes are tried from the innermost out,
    // then whatever a `using namespace` has opened.
    std::string name = object != nullptr
                     ? written
                     : p_.lookup_.qualifyForLookup(written, &sema::Lookup::hasFunctionNamed);
    // An argument's own namespace is searched too - `twice(s)` finds
    // `N::twice` when `s` is an `N::S`. Only where nothing else answered, so a
    // name that is in scope is never quietly outranked by a far one.
    if (object == nullptr && p_.lookup_.overloadsOf(name) == nullptr && !types.empty()) {
        const std::vector<std::string> keys = p_.lookup_.lookupKeys(written, types);
        if (!keys.empty()) name = keys.back();
    }
    return name;
}

const std::vector<std::size_t> *Overload::candidateSet(const std::string &name, const std::string &written,
                                                       const std::vector<const Type *> &types, const Type *object,
                                                       std::vector<std::size_t> *merged, const std::string &unqualified) const {
    const std::vector<std::size_t> *set = p_.lookup_.overloadsOf(name);
    // A block's declarations of an unqualified name hide the rest, ADL's included ([basic.scope.hiding]/1, [basic.lookup.argdep]/3).
    const std::string &asked = unqualified.empty() ? written : unqualified;
    const BlockFunction *const block = object == nullptr && !p_.absoluteLookup_ ? p_.blockFunction(asked) : nullptr;
    if (block != nullptr && set != nullptr && asked.compare(0, 8, "operator") != 0) {
        for (std::size_t i : *set)
            for (const BlockFunction &b : p_.blockFunctions_)
                if (b.depth == block->depth && b.name == asked && b.symbol == p_.lookup_.functions_[i].symbol &&
                    std::find(merged->begin(), merged->end(), i) == merged->end()) merged->push_back(i);
        if (!merged->empty()) return merged;
    }
    // **For an operator the candidate set is the union, not the first scope
    // that answers.**
    if (object == nullptr && !types.empty() &&
        written.compare(0, 8, "operator") == 0) {
        const std::vector<std::string> keys =
            p_.lookup_.lookupKeys(written, types[0],
                       types.size() > 1 ? types[1] : nullptr);
        for (std::size_t i = 0; i < keys.size(); i++)
            if (const std::vector<std::size_t> *s = p_.lookup_.overloadsOf(keys[i]))
                for (std::size_t k = 0; k < s->size(); k++) {
                    bool seen = false;
                    for (std::size_t j = 0; j < merged->size() && !seen; j++)
                        seen = (*merged)[j] == (*s)[k];
                    if (!seen) merged->push_back((*s)[k]);
                }
        if (!merged->empty()) set = merged;
    }
    // One set from three places: the scope found, its unnamed namespace seen from outside it ([namespace.unnamed]/1),
    // and the arguments' namespaces, [basic.lookup.argdep]/3 - not after a qualified name or a member.
    if (object == nullptr && set != nullptr && merged->empty() && p_.lookup_.functions_[set->front()].owner.empty()) {
        const std::string tag = "_GLOBAL__N_1::";
        const std::size_t cut = name.rfind("::");
        std::string scope = cut == std::string::npos ? std::string() : name.substr(0, cut + 2);
        if (scope.size() >= tag.size() && scope.compare(scope.size() - tag.size(), tag.size(), tag) == 0)
            scope.erase(scope.size() - tag.size());
        const std::string last = cut == std::string::npos ? name : name.substr(cut + 2);
        std::vector<std::string> keys(1, name);
        if (p_.namespacePrefix().compare(0, scope.size() + tag.size(), scope + tag) != 0) {
            keys.push_back(scope + last);
            keys.push_back(scope + tag + last);
        }
        // The directives' namespaces count as the level the name was found at, [namespace.udir]/2.
        if (asked.find("::") == std::string::npos && cut != std::string::npos) {
            const std::string level = p_.lookup_.levelOf(name.substr(0, cut + 2));
            if (!level.empty()) keys.push_back(level + last);
            for (const OpenedNamespace &u : p_.lookup_.usingNamespaces_)
                if (!level.empty() && p_.lookup_.countsAt(u, level)) keys.push_back(u.name + "::" + last);
        }
        if (asked.find("::") == std::string::npos && !types.empty() && p_.blockFunction(asked) == nullptr) {
            const std::vector<std::string> adl = p_.lookup_.lookupKeys(asked, types);
            for (std::size_t i = 0; i < adl.size(); i++) if (adl[i] != asked) keys.push_back(adl[i]);
        }
        for (std::size_t i = 0; i < keys.size(); i++)
            if (const std::vector<std::size_t> *s = p_.lookup_.overloadsOf(keys[i]))
                for (std::size_t k = 0; k < s->size(); k++)
                    if (std::find(merged->begin(), merged->end(), (*s)[k]) == merged->end())
                        merged->push_back((*s)[k]);
        if (merged->size() > set->size()) set = merged;
    }
    return set;
}

const std::vector<std::size_t> *Overload::withoutStale(const std::vector<std::size_t> *set, const DeducedSet &own,
                                                       std::vector<std::size_t> *kept) const {
    if (set == nullptr) return nullptr;
    std::vector<std::size_t> left;
    for (std::size_t i : *set) {
        const Signature &f = p_.lookup_.functions_[i];
        if (!f.fromTemplate || f.pattern == nullptr || std::find(own.patterns.begin(), own.patterns.end(), f.pattern) == own.patterns.end() ||
            std::find(own.made.begin(), own.made.end(), f.symbol) != own.made.end()) left.push_back(i);
    }
    kept->swap(left);
    return kept;
}

const std::vector<std::size_t> *Overload::definitionAndAdl(const std::vector<std::string> &found, const std::string &written,
                                                           const std::vector<const Type *> &types, const std::vector<std::size_t> &set,
                                                           std::vector<std::size_t> *kept) const {
    const std::vector<std::string> keys = adlKeys(written, types);
    kept->clear();
    for (std::size_t q : set) {
        bool keep = std::find(found.begin(), found.end(), p_.lookup_.functions_[q].symbol) != found.end();
        for (std::size_t k = 0; k < keys.size() && !keep; k++)
            if (const std::vector<std::size_t> *s = p_.lookup_.overloadsOf(keys[k])) keep = std::find(s->begin(), s->end(), q) != s->end();
        if (keep) kept->push_back(q);
    }
    return kept->empty() ? nullptr : kept;
}

std::vector<std::string> Overload::adlKeys(const std::string &written, const std::vector<const Type *> &types) const {
    // [basic.lookup.argdep]/2: a class's or an enumeration's innermost enclosing namespace, the global one included.
    std::vector<std::string> keys;
    std::vector<const Type *> asked(types);
    for (std::size_t i = 0; i < asked.size(); i++) {
        const Type *t = asked[i];
        while (t != nullptr && (t->isPointer() || t->isReference())) t = t->pointee();
        if (t == nullptr || (!t->unqualified()->isStructOrUnion() && !t->unqualified()->isEnumeration())) continue;
        t = t->unqualified();
        if (t->isStructOrUnion() && t->isSpecialization() && asked.size() < 64)
            for (const TemplateArg &a : t->templateArgs())
                if (a.isType && !a.isTemplate && a.type != nullptr) asked.push_back(a.type);
        if (t->isStructOrUnion() && asked.size() < 64)     // a base is an associated class (Lookup::associatedPrefixes)
            for (const Type::BaseSpec &b : t->bases()) asked.push_back(b.type);
        std::string scope = t->tag().substr(0, t->tag().find('<'));
        do {
            const std::size_t cut = scope.rfind("::");
            scope = cut == std::string::npos ? std::string() : scope.substr(0, cut);
        } while (!scope.empty() && p_.lookup_.findTypedef(scope) != nullptr && p_.lookup_.findTypedef(scope)->isStructOrUnion());
        keys.push_back(scope.empty() ? written : scope + "::" + written);
        // cx-m87bi: a specialization's tag is bare, and its namespace is its template's
        if (t->isStructOrUnion() && t->isSpecialization() && !t->templateNamespace().empty()) keys.push_back(t->templateNamespace() + written);
    }
    return keys;
}

Signature Overload::resolveOverload(const std::string &written,
                                          const std::vector<ExprPtr> &args,
                                          std::size_t pos,
                                          const Type *object, bool objectLvalue, const std::string &unqualified) {
    const std::vector<std::string> *definition = p_.definitionCall_;      // set for this call alone (Parser::definitionFound_)
    p_.definitionCall_ = nullptr;
    const std::string *choice = p_.definitionChoice_;
    p_.definitionChoice_ = nullptr;
    const DeducedSet *const own = p_.deducedSet_;
    p_.deducedSet_ = nullptr;
    // A pattern's call with a dependent argument is resolved where it is instantiated: a signature of its own arguments.
    bool dependent = false;
    for (std::size_t i = 0; object == nullptr && i < args.size(); i++) dependent = dependent || p_.dependentOperand(args[i]->type());
    if (dependent) {
        Signature unresolved = Signature();
        unresolved.name = written;
        unresolved.symbol = "$pattern$" + written;
        unresolved.returns = p_.dependentResult();
        for (std::size_t i = 0; i < args.size(); i++) {     // as completeCall's decay() passes it: an array as its pointer
            const Type *t = args[i]->type();
            unresolved.params.push_back(t->isArray() ? p_.types_.pointerTo(t->pointee()) : t);
        }
        unresolved.pos = pos;
        return unresolved;
    }
    p_.refuseOverloadArguments(args, written);
    const std::vector<const Type *> types = argumentTypes(args);
    const std::string name = lookupName(written, types, object);
    // **A constructor template is a candidate too**: every one under this key that
    // deduces from the arguments is instantiated before the set is read.
    if (p_.tmpl_.memberTemplates_.count(name) != 0) {
        std::vector<const Type *> argTypes;
        for (std::size_t i = 0; i < args.size(); i++) argTypes.push_back(p_.tmpl_.deductionArgType(*args[i]));
        p_.tmpl_.instantiateViableMemberTemplatesUnder(name, argTypes, pos);
    }
    std::vector<std::size_t> merged;
    const std::vector<std::size_t> *set = candidateSet(name, written, types, object, &merged, unqualified);
    std::vector<std::size_t> fresh;
    if (own != nullptr) set = withoutStale(set, *own, &fresh);
    // [namespace.memdef]/3: a function a friend declaration alone declared is found through an argument's associated class only.
    std::vector<std::size_t> reached;
    bool friendOnly = false;
    for (std::size_t i = 0; object == nullptr && set != nullptr && !p_.friendOnly_.empty() && i < set->size(); i++)
        friendOnly = friendOnly || p_.friendOnly_.count(p_.lookup_.functions_[(*set)[i]].symbol) != 0;
    if (friendOnly) {
        std::vector<const Type *> asked(types);
        std::vector<std::string> granted;
        bool unsure = false;     // an argument whose associated classes are not read here: nothing is hidden
        const auto grants = [&](const std::string &tag) {
            const std::map<std::string, std::vector<std::string> >::const_iterator g = p_.friends_.find(tag);
            if (g != p_.friends_.end()) granted.insert(granted.end(), g->second.begin(), g->second.end());
        };
        for (std::size_t i = 0; i < asked.size() && !unsure; i++) {
            const Type *t = asked[i];
            while (t != nullptr && !t->isMemberPointer() && (t->isPointer() || t->isReference() || t->isArray())) t = t->pointee();
            if (t == nullptr || asked.size() >= 64) { unsure = true; break; }
            t = t->unqualified();
            if (t->isMemberPointer() || t->isMemberFunctionPointer() || t->isFunction() || p_.dependentType(t)) unsure = true;
            else if (t->isEnumeration() && t->tag().rfind("::") != std::string::npos) grants(t->tag().substr(0, t->tag().rfind("::")));
            else if (t->isStructOrUnion()) {
                for (const Type *c = t; c != nullptr && c->isStructOrUnion(); c = c->enclosing()) grants(c->tag());
                for (const Type::BaseSpec &b : t->bases()) asked.push_back(b.type);
                for (std::size_t a = 0; t->isSpecialization() && a < t->templateArgs().size(); a++) {
                    const TemplateArg &arg = t->templateArgs()[a];
                    if (arg.isType && !arg.isTemplate && arg.type != nullptr) asked.push_back(arg.type);
                    if (arg.isPack && !arg.packIsValue) asked.insert(asked.end(), arg.pack.begin(), arg.pack.end());
                }
            } else if (!t->isArithmetic() && !t->isVoid() && !t->isNullPtr() && !t->isBool()) unsure = true;
        }
        for (std::size_t i = 0; !unsure && i < set->size(); i++) {
            const std::string &symbol = p_.lookup_.functions_[(*set)[i]].symbol;
            if (p_.friendOnly_.count(symbol) == 0 || std::find(granted.begin(), granted.end(), symbol) != granted.end()) reached.push_back((*set)[i]);
        }
        if (!unsure) set = reached.empty() ? nullptr : &reached;
    }
    std::vector<std::size_t> kept;
    if (definition != nullptr && object == nullptr && set != nullptr && definitionAndAdl(*definition, written, types, *set, &kept) == nullptr)
        p_.src_.fail(pos, "call to function '" + written + "' that is neither visible in the template definition nor found by "
                          "argument-dependent lookup ([temp.dep.candidate])");
    if (definition != nullptr && object == nullptr && set != nullptr) set = &kept;
    for (std::size_t i = 0; choice != nullptr && object == nullptr && set != nullptr && i < set->size(); i++)
        if (p_.lookup_.functions_[(*set)[i]].symbol == *choice) {     // [temp.nondep]: the definition's choice, kept
            const std::size_t q = (*set)[i];
            kept.assign(1, q);
            set = &kept;
            break;
        }

    if (set == nullptr) {
        // Only constructor templates, and none of them deduced from these arguments.
        if (p_.tmpl_.memberTemplates_.count(name) != 0)
            p_.src_.fail(pos, "no constructor template of '" + name.substr(0, name.rfind("::")) +
                           "' can be used with these " + std::to_string(args.size()) +
                           " argument(s)");
        // **`C(...)` where C is a class** is a temporary and not a call to a
        // function nobody declared; "no prototype" sends the reader after a
        // declaration never meant to exist. Live now a class is copied by value.
        if (const Type *cls = p_.lookup_.findTypedef(name))
            if (cls->isStructOrUnion())
                p_.src_.fail(pos, "'" + name + "(...)' makes a temporary of type '" +
                               cls->describe() + "', which is not supported yet - "
                               "name a variable of that type and use that");
        p_.src_.failLookup(pos, "'" + name + "' was not declared - a prototype must come first", p_.patternBody_);
    }

    std::vector<std::size_t> viable;
    std::vector<std::vector<Rank> > ranks;
    // Set when only the object's constness stopped a candidate, for the message.
    bool droppedForConst = false;
    bool droppedForRef = false;
    bool countFits = false;     // R4-e: no candidate takes this many - in a read past the dependent return above, the program's

    for (std::size_t k = 0; k < set->size(); k++) {
        const Signature &f = p_.lookup_.functions_[(*set)[k]];
        // A default makes the parameter optional, so the count a call may
        // give is a range rather than one number.
        if (f.variadic ? args.size() < leastArguments(f)
                       : (args.size() > f.params.size() ||
                          args.size() < leastArguments(f))) continue;
        countFits = true;

        // **The implicit object parameter goes first**, and ranking it separates `get()` from `get() const`:
        // exact where the constness agrees, a qualification conversion where a const member takes a non-const
        // object. A static member's matches any object, [over.match.funcs]/4.
        std::vector<Rank> r;
        if (object != nullptr && f.isStaticMember) {
            r.push_back(Rank::Identity);
        } else if (object != nullptr) {
            if (object->isConst() && !f.constThis) { droppedForConst = true; continue; }
            if (!refQualifierViable(f.refThis, f.constThis, objectLvalue)) { droppedForRef = true; continue; }
            r.push_back(object->isConst() == f.constThis ? Rank::Identity
                                                         : Rank::Qualification);
        }

        const std::size_t first = r.size();
        r.resize(first + args.size(), Rank::Ellipsis);
        // Only the arguments written are ranked; the defaults are the same
        // expression for every candidate that has them and cannot separate
        // two of them.
        bool ok = true;
        for (std::size_t i = 0; i < args.size() && ok; i++) {
            if (i >= f.params.size()) continue;      // reached by the ellipsis
            r[first + i] = rankArgument(ranked(*args[i]), f.params[i]);
            if (r[first + i] == Rank::None) ok = false;
        }
        if (!ok) continue;
        viable.push_back((*set)[k]);
        ranks.push_back(r);
    }

    if (viable.empty() && droppedForConst)
        p_.src_.fail(pos, "'" + name + "' is not a const member function, and this "
                       "object is const - calling it could change what the "
                       "const promised not to");
    if (viable.empty() && droppedForRef) p_.src_.fail(pos, refQualifierRefusal(name, objectLvalue));

    if (viable.empty()) {
        std::string why = "no function called '" + name + "' takes these " +
                          std::to_string(args.size()) + " argument(s)";
        for (std::size_t k = 0; k < set->size(); k++)
            why += "\n    candidate: " + describeSignature(p_.lookup_.functions_[(*set)[k]]);
        p_.src_.failProgram(pos, why, p_.patternBody_ && object == nullptr && !countFits);
    }
    if (viable.size() == 1) {
        p_.refuseDeleted(p_.lookup_.functions_[viable[0]], pos);
        p_.noteUsed(viable[0]);
        if (!p_.lookup_.functions_[viable[0]].isNoexcept) p_.mayThrow_++;
        return p_.lookup_.functions_[viable[0]];
    }

    std::vector<const Type *> given;
    if (object != nullptr) given.push_back(object);
    for (std::size_t i = 0; i < args.size(); i++) given.push_back(args[i]->type());
    const int chosen = bestViable(viable, ranks, given, object != nullptr);
    if (chosen < 0) {
        std::string why = "this call to '" + name + "' is ambiguous";
        for (std::size_t j = 0; j < viable.size(); j++)
            why += "\n    candidate: " + describeSignature(p_.lookup_.functions_[viable[j]]);
        p_.src_.fail(pos, why);
    }
    const std::size_t best = static_cast<std::size_t>(chosen);
    // [dcl.fct.def.delete]: a deleted candidate is ranked like any other and refused only where it wins.
    p_.refuseDeleted(p_.lookup_.functions_[viable[best]], pos);
    p_.noteUsed(viable[best]);
    // **Every call is potentially-throwing unless the function promised
    // otherwise**, and this is the one place a call finds out which function it
    // reached. `noexcept(e)` reads the count this leaves behind.
    if (!p_.lookup_.functions_[viable[best]].isNoexcept) p_.mayThrow_++;
    return p_.lookup_.functions_[viable[best]];
}


// [over.match.best] over a ranked viable set: the one better than every other, its position in `viable`, or -1 for none.
int Overload::bestViable(const std::vector<std::size_t> &viable, const std::vector<std::vector<Rank> > &ranks,
                         const std::vector<const Type *> &given, bool ranksObject) {
    rankingGiven_ = given;
    std::size_t best = 0;
    for (std::size_t k = 1; k < viable.size(); k++)
        if (betterCandidate(ranks[k], ranks[best], p_.lookup_.functions_[viable[k]], p_.lookup_.functions_[viable[best]], ranksObject, ranksObject))
            best = k;
    for (std::size_t k = 0; k < viable.size(); k++)
        if (k != best && !betterCandidate(ranks[best], ranks[k], p_.lookup_.functions_[viable[best]], p_.lookup_.functions_[viable[k]],
                                          ranksObject, ranksObject))
            return -1;
    return static_cast<int>(best);
}

}   // namespace sema
