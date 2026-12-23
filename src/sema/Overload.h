#pragma once

// **sema::Overload, out of the parser in place** - M2 step 1, doc-cxx3/M2-PLAN.md. Its functions moved here
// whole; they still read the parser's state through p_, and the state follows in a later commit.

#include "Entities.h"
#include "../Ast.h"
#include "../Lexer.h"
#include "../Type.h"

#include <cstddef>
#include <functional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

class Parser;

namespace sema {

// **An argument as overload ranking reads it** (M8.2 2d): its type, value category and null-constant fact, from an Ast node or
// the typed tree; `constructs` says whether a converting constructor makes that class of it, null where none may be asked.
struct RankedArgument {
    TypeId type, function;          // `function`: the function it designates as an lvalue, a name arriving as `&f`
    bool lvalue, stringLiteral, nullConstant;
    std::function<bool(const Type *)> constructs;
    RankedArgument() : lvalue(false), stringLiteral(false), nullConstant(false) {}
};

class Overload {
public:
    explicit Overload(Parser &p) : p_(p) {}

    // UserDefined rank for class `from` to scalar `to` through its one conversion function; plain for a class.
    Rank userDefinedRank(const Type *from, const Type *to);
    // For `given` at one rank, [over.ics.rank]/3.2 and /4: +1 if pa's target is nearer, -1 if pb's, 0 if neither.
    int closerTarget(const Type *pa, const Type *pb, const Type *given) const;
    // `ranksObjectA`/`B` say whether that candidate's rank vector opens with an implicit object
    // parameter, which is how a rank position is mapped back to the parameter it came from - a
    // member and a non-member operator are ranked side by side and do not open the same way.
    bool betterCandidate(const std::vector<Rank> &a, const std::vector<Rank> &b,
                         const Signature &fa, const Signature &fb,
                         bool ranksObjectA, bool ranksObjectB) const;
    // [temp.func.order]: a's template beats b's when b's patterns match a's, not the reverse.
    bool moreSpecializedFunction(const Signature &a, const Signature &b) const;
    bool moreSpecializedPattern(const Type *a, const Type *b) const;     // the same, by the two function patterns
    // [over.match.best]: the viable candidate better than every other, by its position, or -1; `given` the arguments' types.
    int bestViable(const std::vector<std::size_t> &viable, const std::vector<std::vector<Rank> > &ranks,
                   const std::vector<const Type *> &given, bool ranksObject);
    // The parameter a rank position came from, or null for an implicit object
    // parameter and for anything the ellipsis swallowed.
    static const Type *rankedParameter(const Signature &f, std::size_t i,
                                       bool ranksObject);
    // Whether two parameters are the same match either way round.
    static bool sameMatchEitherWay(const Type *pa, const Type *pb);
    static std::string describeSignature(const Signature &f);
    RankedArgument ranked(const Expr &arg);     // the node as ranking reads it: rankArgument(ranked(e), param)
    Rank rankArgument(const RankedArgument &arg, const Type *param);
    // `object` is the type the call is made on for a member function and null for a free
    // one: **the implicit object parameter is ranked like any other**, which is what
    // tells `get()` from `get() const`. **By value** - `functions_` can move under you.
    Signature resolveOverload(const std::string &name,
                                     const std::vector<ExprPtr> &args,
                                     std::size_t pos,
                                     const Type *object = nullptr,
                                     bool objectLvalue = true, const std::string &unqualified = std::string());
    // resolveOverload's lookup over the arguments' types: the key it starts from, then the candidate set (in `merged`
    // or the index) - the enclosing scopes', the unnamed namespace's and the arguments' namespaces' ([basic.lookup.argdep]).
    // `unqualified`: the name ADL asks where the key is not it, a template's call door's (Parser::templateCallKey).
    std::string lookupName(const std::string &written, const std::vector<const Type *> &types, const Type *object) const;
    const std::vector<std::size_t> *candidateSet(const std::string &name, const std::string &written, const std::vector<const Type *> &types,
                                                 const Type *object, std::vector<std::size_t> *merged,
                                                 const std::string &unqualified = std::string()) const;
    // `set` without the specializations of `own`'s templates that its call did not make; in `kept` where one is left out.
    const std::vector<std::size_t> *withoutStale(const std::vector<std::size_t> *set, const DeducedSet &own,
                                                 std::vector<std::size_t> *kept) const;
    // [temp.dep.candidate]: of a dependent call's set, the definition's functions and what ADL reaches; null if none.
    const std::vector<std::size_t> *definitionAndAdl(const std::vector<std::string> &found, const std::string &written,
                                                     const std::vector<const Type *> &types, const std::vector<std::size_t> &set,
                                                     std::vector<std::size_t> *kept) const;
    // The keys definitionAndAdl asks: each class or enumeration argument's innermost enclosing namespace's `written`.
    std::vector<std::string> adlKeys(const std::string &written, const std::vector<const Type *> &types) const;
    // [over.match.funcs]/4: whether a member with this ref-qualifier and const takes the object.
    static bool refQualifierViable(RefQual ref, bool constThis, bool objectLvalue);
    static std::string refQualifierRefusal(const std::string &name, bool objectLvalue);
    static std::string refQualifierMixRefusal(RefQual written, RefQual other);
    // The lowest number of arguments a call may give this function.
    std::size_t leastArguments(const Signature &f) const;
    // `right` is null for a unary operator, where the operand is `left` and
    // a member candidate writes no parameter at all.
    OperatorChoice resolveOperator(const std::string &name, const Expr &left,
                                   const Expr *right, std::size_t pos);
    // resolveOperator's ranking once its templates are instantiated: the function in `chosen`, `ambiguous` the refusal if none is best.
    OperatorChoice chooseOperator(const std::string &name, const RankedArgument &left, bool leftObjectLvalue,
                                  const RankedArgument *right, std::size_t *chosen, std::string *ambiguous);

private:
    Parser &p_;
    // **Only one user-defined conversion may appear in a sequence**.
    int rankingConversion_ = 0;
    // The arguments being ranked, by position - the object first, then operands - for closerTarget (1.27).
    std::vector<const Type *> rankingGiven_;
};

}   // namespace sema
