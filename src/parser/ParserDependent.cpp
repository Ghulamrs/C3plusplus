// Expression SFINAE: an expression over a template's parameters, read as a tree in a pattern.
// docs/mend-1.14/expression-sfinae-design.md is the design, every production measured with clang.

#include "Parser.h"
#include "../Source.h"

#include <climits>
#include <cstring>

// **Whether the operand ahead mentions a parameter of the pattern being read**, scanning to the
// first `,` `>` `>>` (with `angle`) or unbalanced `)` at depth 0: clang's "instantiation-dependent".
bool Parser::dependentAhead(bool angle) const {
    std::size_t lists = 0;     // the template argument lists open here: the ',' of `Same<int, U>::value` ends no argument around it
    std::string named;
    for (std::size_t k = 0, depth = 0; peekAt(k).kind != TokenKind::End; k++) {
        const Token &t = peekAt(k);
        if (angle && depth == 0 && t.is("<") && (lists > 0 || findTemplate(named) != tmpl_.templates_.end() || isClassTemplate(named))) {
            lists++;
            named.clear();
            continue;
        }
        if (depth == 0 && ((lists > 0 && t.is(">")) || (lists > 1 && t.is(">>")))) {
            lists -= t.is(">") ? 1 : 2;
            continue;
        }
        if (t.kind == TokenKind::Ident) named = k > 1 && !named.empty() ? named + "::" + t.text : t.text;
        else if (!t.is("::")) named.clear();
        if (t.is("(") || t.is("[") || t.is("{")) depth++;
        else if (t.is(")") || t.is("]") || t.is("}")) {
            if (depth == 0) return false;
            depth--;
        } else if (depth == 0 && (t.is(";") || (lists == 1 && t.is(">>")) || (angle && lists == 0 && (t.is(",") || t.is(">") || t.is(">>")))))
            return false;
        else if (t.kind == TokenKind::Ident) {
            if (k > 0 && (peekAt(k - 1).is(".") || peekAt(k - 1).is("->"))) continue;
            if (nonTypePatternParams_.count(t.text) != 0 || packs_.count(t.text) != 0) return true;
            if (boundTypeParams_.count(t.text) != 0) {
                const Type *bound = lookup_.findTypedef(t.text);
                if (bound != nullptr && dependentType(bound)) return true;
            }
            if (const Local *l = lookup_.findLocal(t.text))
                if (l->trailingParam >= 0 && dependentType(l->type)) return true;
            if (angle && (readStatic(k) || readTypedef(k))) return true;
        }
    }
    return false;
}

// 3R-f: the name `k` tokens ahead is a static data member of the class a layout read is reading - its value is the made class's.
bool Parser::readStatic(std::size_t k) const {
    const Token &t = peekAt(k);
    const Type *c = classStack_.empty() ? nullptr : classStack_.back();
    return readLayout_ && patternOnly_ && t.kind == TokenKind::Ident && c != nullptr && c->isStructOrUnion() && !peekAt(k + 1).is("::") &&
           !peekAt(k + 1).is("(") && lookup_.findLocal(t.text) == nullptr && lookup_.blockEnum(t.text) == nullptr &&
           c->findStaticMember(t.text) != nullptr;
}

// 3R-f: the name `k` tokens ahead is a typedef of a dependent type in a layout read's `X<U>::v` - decay's `IsPtr<U>::value`.
bool Parser::readTypedef(std::size_t k) const {
    const Token &t = peekAt(k);
    if (!readLayout_ || !patternOnly_ || t.kind != TokenKind::Ident || k < 2 || !peekAt(k - 1).is("<") || peekAt(k + 1).is("::")) return false;
    const Type *d = lookup_.findLocal(t.text) == nullptr ? lookup_.findTypedef(t.text) : nullptr;
    return d != nullptr && dependentType(d) && readMemberAhead(k - 2);
}

// A layout read's `X<...>::name` at `k` tokens ahead, X a class template (`named`: the caller found it) and name no template, scope or call.
bool Parser::readMemberAhead(std::size_t k, bool named, bool chain) const {
    if (peekAt(k).kind != TokenKind::Ident || !peekAt(k + 1).is("<") || (!named && findTemplate(peekAt(k).text) == tmpl_.templates_.end())) return false;
    std::size_t j = k + 2;
    for (std::size_t depth = 1; depth > 0 && peekAt(j).kind != TokenKind::End; j++) {
        if (peekAt(j).is("<")) depth++;
        else if (peekAt(j).is(">")) depth--;
        else if (peekAt(j).is(">>") || peekAt(j).is(";")) return false;
    }
    while (chain && peekAt(j).is("::") && peekAt(j + 1).kind == TokenKind::Ident && peekAt(j + 2).is("::")) j += 2;
    return peekAt(j).is("::") && peekAt(j + 1).kind == TokenKind::Ident && !peekAt(j + 2).is("<") && !peekAt(j + 2).is("::") &&
           !peekAt(j + 2).is("(");
}

// Slice 4g: whether the argument ahead is integer literals, non-type parameters and operators alone - what depFromSyntax carries.
bool Parser::valueOperandsAhead() const {
    static const char *const binary[] = { "+", "-", "*", "&", "|", "^", "&&", "||", "==", "!=" };
    static const char *const inner[] = { "<", ">", "<=", ">=", "<<", ">>", "?", ":" };
    std::size_t depth = 0;
    for (std::size_t k = 0;; k++) {
        const Token &t = peekAt(k);
        const bool operand = k > 0 && (peekAt(k - 1).kind == TokenKind::Num || peekAt(k - 1).kind == TokenKind::Ident ||
                                       peekAt(k - 1).is(")"));
        if (depth == 0 && (t.is(",") || t.is(">") || t.is(">>"))) return operand;
        if (t.kind == TokenKind::Num) {
            if (operand || t.isFloat || t.isChar || t.suffixU || t.suffixL || t.suffixLL) return false;
        } else if (t.kind == TokenKind::Ident) {
            if (operand || packs_.count(t.text) != 0 || peekAt(k + 1).is("(") || peekAt(k + 1).is("::") || peekAt(k + 1).is("<") ||
                (nonTypePatternParams_.count(t.text) == 0 && boundValueParams_.count(t.text) == 0))
                return false;
        } else if (t.is("(")) {
            if (operand) return false;
            depth++;
        } else if (t.is(")")) {
            if (depth == 0 || !operand) return false;
            depth--;
        } else {
            bool ok = !operand && (t.is("-") || t.is("+") || t.is("!") || t.is("~"));
            for (const char *b : binary) ok = ok || (operand && t.is(b));
            for (const char *b : inner) ok = ok || (operand && depth > 0 && t.is(b));
            if (!ok) return false;
        }
    }
}

const DepExpr *Parser::depNode(DepExpr e) { return types_.intern(std::move(e)); }

void Parser::depRefuse(std::size_t pos, const std::string &what) {
    src_.fail(pos, what + " is not supported yet in an expression over a template's parameters in "
                          "a signature - the Itanium name would have to spell it, and that form was "
                          "not measured");
}

// expression := assignment [, assignment]... - the comma only where `comma` lets it in.
const DepExpr *Parser::dependentExpression(bool angle, bool comma) {
    const DepExpr *e = depAssignment(angle);
    while (comma && peek().is(",")) {
        at_++;
        DepExpr n;
        n.op = DepExpr::Operator;
        n.code = "cm";
        n.kids = { e, depAssignment(angle) };
        e = depNode(n);
    }
    return e;
}

const DepExpr *Parser::depAssignment(bool angle) {
    const DepExpr *lhs = depBinary(1, angle);
    if (peek().is("?")) {
        at_++;
        const DepExpr *a = dependentExpression(false, true);
        expect(":");
        DepExpr n;
        n.op = DepExpr::Operator;
        n.code = "qu";
        n.kids = { lhs, a, depAssignment(angle) };
        return depNode(n);
    }
    if (peek().is("=")) {
        at_++;
        DepExpr n;
        n.op = DepExpr::Operator;
        n.code = "aS";
        n.kids = { lhs, depAssignment(angle) };
        return depNode(n);
    }
    static const char *const compound[] = { "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
                                            "<<=", ">>=" };
    for (const char *c : compound)
        if (peek().is(c)) depRefuse(peek().pos, "a compound assignment '" + std::string(c) + "'");
    return lhs;
}

// The Itanium codes of the binary and prefix operators, which the reader and depFromSyntax both spell.
namespace {
struct Op { const char *token; const char *code; int prec; };
const Op ops[] = {
    { "||", "oo", 1 }, { "&&", "aa", 2 }, { "|", "or", 3 }, { "^", "eo", 4 },
    { "&", "an", 5 }, { "==", "eq", 6 }, { "!=", "ne", 6 }, { "<", "lt", 7 },
    { ">", "gt", 7 }, { "<=", "le", 7 }, { ">=", "ge", 7 }, { "<<", "ls", 8 },
    { ">>", "rs", 8 }, { "+", "pl", 9 }, { "-", "mi", 9 }, { "*", "ml", 10 },
    { "/", "dv", 10 }, { "%", "rm", 10 },
};
const char *const prefix[][2] = { { "-", "ng" }, { "!", "nt" }, { "~", "co" }, { "&", "ad" },
                                  { "*", "de" }, { "+", "ps" }, { "++", "pp" }, { "--", "mm" } };
}   // namespace

// Left-associative, the tree clang builds: `sizeof(T) - 1 - 2` is `mimistT_Li1ELi2E`.
const DepExpr *Parser::depBinary(int least, bool angle) {
    const DepExpr *lhs = depUnary(angle);
    for (;;) {
        const Op *found = nullptr;
        for (const Op &o : ops)
            if (peek().is(o.token)) { found = &o; break; }
        if (found == nullptr || found->prec < least) return lhs;
        if (angle && (std::strcmp(found->token, ">") == 0 || std::strcmp(found->token, ">>") == 0))
            return lhs;                           // the argument list's own `>`
        at_++;
        DepExpr n;
        n.op = DepExpr::Operator;
        n.code = found->code;
        n.kids = { lhs, depBinary(found->prec + 1, angle) };
        lhs = depNode(n);
    }
}

// cx-m87o: a member body's `k` or `B::k`, an unnamed enumeration's enumerator over the parameters, of the read class or one
// around it: a QualifiedParamName of type int, `code` its whole name, which Templates::enumeratorMade finds in the made class; else null.
const DepExpr *Parser::enumeratorKept(syntax::NodeId id) {
    const std::unordered_map<std::uint32_t, Resolved>::const_iterator r = resolutions_.find(id.v);
    if (!patternBody_ || blockConstants_.count(id.v) != 0 || r == resolutions_.end() || r->second.what != Resolved::Enumerator) return nullptr;
    const std::string &text = syntaxTree_.text(id);
    const std::unordered_map<std::uint32_t, std::string>::const_iterator q = qualifiedConstants_.find(id.v);
    const bool through = q != qualifiedConstants_.end();
    if (!through && text.find("::") != std::string::npos) return nullptr;
    const EnumConst *e = lookup_.findEnum(through ? q->second : text);
    if (e == nullptr || !e->valueDependent || e->type != nullptr || !e->owner.empty() || (through && e->name != q->second)) return nullptr;
    for (const Type *c = currentClass_; c != nullptr; c = c->enclosing()) {
        const std::size_t past = c->tag().size() + 2;
        if (e->name.compare(0, past, c->tag() + "::") != 0 || e->name.find("::", past) != std::string::npos) continue;
        DepExpr n;     // `$from` for `$read`, which underRead would take for a class of the read's own
        n.op = DepExpr::QualifiedParamName, n.type = types_.get(Kind::Int), n.name = e->name.substr(past), n.code = e->name;
        for (std::size_t at = n.code.find("$read"); at != std::string::npos; at = n.code.find("$read", at)) n.code.replace(at, 5, "$from");
        return depNode(n);
    }
    return nullptr;
}

// cx-m87o: a class template's value argument the read folded at a stand-in, as its expression; null, the body's read marked,
// where depFromSyntax does not carry it.
const DepExpr *Parser::argumentKept(syntax::NodeId id, const Type *pt) {
    const bool waits = valueWaits(id);     // or names the read class's own folded static (cx-m87at), `Tag<size>::v`
    if ((!waits && !foldedInRead(id)) || currentFunction_.empty()) return nullptr;
    const DepExpr *const e = pt->isInteger() && !pt->isEnumeration() ? depFromSyntax(id, true) : nullptr;     // a bound's leaves too
    if (e == nullptr && waits) standInLost_ = true;
    return e;
}

// cx-m87u: whether the bound ahead names what a binding may change: a parameter, a constant made from one, a read class's static.
bool Parser::boundAhead() const {
    if (dependentAhead(false)) return true;
    for (std::size_t k = 0, depth = 0; peekAt(k).kind != TokenKind::End; k++) {
        const Token &t = peekAt(k);
        if (t.is("(") || t.is("[") || t.is("{")) depth++;
        else if ((t.is(")") || t.is("]") || t.is("}")) && depth-- == 0) return false;
        if (t.kind != TokenKind::Ident || (k > 0 && (peekAt(k - 1).is(".") || peekAt(k - 1).is("->")))) continue;
        const Local *const l = lookup_.findLocal(t.text);
        if (valueDependentName(t.text) || (patternBody_ && l != nullptr && l->waits)) return true;
        const EnumConst *const own = patternBody_ && l == nullptr ? lookup_.blockEnum(t.text) : nullptr;     // cx-m87cl: `= sizeof(T)`
        if (own != nullptr && own->init != 0 && valueWaits(syntax::NodeId(own->init))) return true;
        const Type::StaticMember *const m = currentClass_ != nullptr && currentClass_->tag().find("$read") != std::string::npos &&
            lookup_.findLocal(t.text) == nullptr && lookup_.blockEnum(t.text) == nullptr ? currentClass_->findStaticMember(t.text) : nullptr;
        if (m != nullptr && m->folded) return true;
    }
    return false;
}

// A bound's leaf depFromSyntax alone does not carry: a const int local (its initialiser's), a read class's folded static by its
// name as enumeratorKept spells one, and a dependent `sizeof`; else null.
const DepExpr *Parser::boundLeaf(syntax::NodeId id) {
    DepExpr n;
    if (syntaxTree_.node(id).kind == syntax::Kind::Sizeof) {
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator z = sizeofTypes_.find(id.v);
        if (z == sizeofTypes_.end() || z->second->kind() == Kind::DependentExpr || syntaxTree_.text(id).compare(0, 6, "sizeof") != 0) return nullptr;
        n.op = DepExpr::SizeofType, n.type = z->second;
        return depNode(n);
    }
    // cx-m87am: a local enumerator, its `= e` and those after it as the int it promotes to; `C<T>::v`, by its class and name.
    const std::unordered_map<std::uint32_t, std::pair<std::uint32_t, long long> >::const_iterator own = blockValues_.find(id.v);
    if (own != blockValues_.end()) {
        const std::unordered_map<std::uint32_t, Resolved>::const_iterator e = resolutions_.find(id.v);
        const DepExpr *const init = depFromSyntax(syntax::NodeId(own->second.first), true);
        if (init == nullptr || e == resolutions_.end() || e->second.type == nullptr || promote(e->second.type) != types_.get(Kind::Int)) return nullptr;
        DepExpr after, sum;
        after.type = types_.get(Kind::Int), after.value = own->second.second;
        sum.op = DepExpr::Operator, sum.code = "pl", sum.kids = { init, depNode(after) };
        n.op = DepExpr::StaticCast, n.type = types_.get(Kind::Int), n.kids = { own->second.second == 0 ? init : depNode(sum) };
        return depNode(n);
    }
    const std::unordered_map<std::uint32_t, std::pair<const Type *, std::string> >::const_iterator scoped = scopedStatics_.find(id.v);
    if (scoped != scopedStatics_.end()) {
        if (scoped->second.first == nullptr) return nullptr;
        n.op = DepExpr::QualifiedParamName, n.type = scoped->second.first, n.name = scoped->second.second, n.index = 0;     // a body's (TrialLeaf)
        return depNode(n);
    }
    const Resolved &r = resolutions_.at(id.v);
    const std::string &text = syntaxTree_.text(id);
    if (r.what == Resolved::Local) {
        const Local *const l = lookup_.findLocal(text);
        return l != nullptr ? l->worth : nullptr;
    }
    const Type *const owner = r.owner != nullptr ? r.owner->unqualified() : currentClass_;
    const std::string name = text.rfind("::") == std::string::npos ? text : text.substr(text.rfind("::") + 2);
    if (r.serial != 1 || owner == nullptr || owner->tag().find("$read") == std::string::npos || owner->findStaticMember(name) == nullptr) return nullptr;
    n.op = DepExpr::QualifiedParamName, n.type = types_.get(Kind::Int), n.name = name, n.code = owner->tag() + "::" + name;
    for (std::size_t at = n.code.find("$read"); at != std::string::npos; at = n.code.find("$read", at)) n.code.replace(at, 5, "$from");
    return depNode(n);
}

// cx-m87u: a block declaration's declarator, its array bounds kept as expressions where `kept`; a static object's are the replay's.
Parser::Declared Parser::blockDeclarator(const Type *base, bool kept) {
    struct Here { bool *at, was; ~Here() { *at = was; } } here = { &boundsHere_, boundsHere_ };
    boundsHere_ = kept && patternBody_;
    Declared d = declarator(base);
    d.type = boundsKept(d.type, kept);
    return d;
}

// An array a class's typedef made with a parameter for its bound, `typedef char Text[N];`, as one whose bound is an expression.
const Type *Parser::boundsKept(const Type *t, bool kept) {
    if (!patternBody_ || t == nullptr || !t->isArray()) return t;
    if (!kept && types_.overBound(t)) throw SubstitutionFailure("an array whose bound depends on a template parameter");
    std::vector<long long> lengths;
    bool any = false;
    const Type *leaf = t;
    for (; leaf->isArray(); leaf = leaf->pointee()) {
        lengths.push_back(leaf->length());
        if (leaf->boundParam() < 0) continue;
        DepExpr n;
        n.op = DepExpr::TemplateParam, n.index = leaf->boundParam();
        lengths.back() = types_.boundOver(depNode(n)), any = true;
    }
    if (!kept || !any) return t;
    for (std::size_t k = lengths.size(); k-- > 0; ) leaf = types_.arrayOf(leaf, lengths[k]);
    blockBounds_.push_back(leaf);
    return leaf;
}

// cx-m87u: the array the braces of `t`, a bound of it over an expression, are laid in by the read: each such extent as long as
// its widest list, kept in `least` for the binding to hold. Null for elements other than a plain scalar, or braces left out.
const Type *Parser::bracesLaid(const Init &in, const Type *t, std::size_t level, std::vector<long long> *least) {
    if (!in.isList) return nullptr;
    const Type *const of = t->pointee(), *const elem = of->unqualified();
    if (least->size() <= level) least->resize(level + 1, 0);
    if ((*least)[level] < static_cast<long long>(in.items.size())) (*least)[level] = static_cast<long long>(in.items.size());
    const bool own = elem->kind() == Kind::TemplateParam;     // cx-m87at: `const T a[sizeof(T) + 1] = { T(1), T(2) }`, each a T as it is
    if (!of->isArray() && !own && (!elem->isScalar() || dependentType(elem))) return nullptr;
    for (const Init &item : in.items) {
        if (of->isArray()) {
            if (bracesLaid(item, of, level + 1, least) == nullptr) return nullptr;
            continue;
        }
        const Type *const given = item.isList || !item.value ? nullptr : item.value->type();
        if (own && given != nullptr && given->unqualified() == elem) continue;
        if (own || given == nullptr || dependentType(given) || (given->isArray() && !elem->isPointer())) return nullptr;
        if (valueDependentRead(syn(item.value)) && given->unqualified() != elem) return nullptr;     // the binding's value may narrow
    }
    if (level != 0) return t;
    std::vector<long long> lengths;
    const Type *laid = t;
    for (; laid->isArray(); laid = laid->pointee()) {
        const std::size_t k = lengths.size();
        lengths.push_back(laid->length() >= 0 ? laid->length() : k < least->size() && (*least)[k] > 0 ? (*least)[k] : 1);
    }
    for (std::size_t k = lengths.size(); k-- > 0; ) laid = types_.arrayOf(laid, lengths[k]);
    return laid;
}

// A literal of type int or bool, a pattern's non-type parameter, a bound one's value, and the operators: what the reader made.
const DepExpr *Parser::depFromSyntax(syntax::NodeId id, bool bound) {
    if (!id.valid()) return nullptr;
    const syntax::Node s = syntaxTree_.node(id);
    const std::string &text = syntaxTree_.text(id);
    DepExpr n;
    std::vector<const DepExpr *> kids;
    if (bound && s.kind == syntax::Kind::Sizeof) return boundLeaf(id);
    if (bound && s.kind == syntax::Kind::Name) {
        const Local *const outer = lookup_.findLocal(text);     // in a lambda, its function's constant
        if (outer != nullptr && outer->constantOnly && outer->init != 0) return outer->worth;
        if (blockValues_.count(id.v) != 0 || scopedStatics_.count(id.v) != 0) return boundLeaf(id);
        const std::unordered_map<std::uint32_t, Resolved>::const_iterator r = resolutions_.find(id.v);
        if (r == resolutions_.end()) return nullptr;
        if (r->second.what == Resolved::Local || r->second.what == Resolved::StaticMember) return boundLeaf(id);
    }
    for (std::uint32_t c = 0; c < s.count; c++) {
        kids.push_back(depFromSyntax(syntaxTree_.child(id, c), bound));
        if (kids.back() == nullptr) return nullptr;
    }
    switch (s.kind) {
    case syntax::Kind::IntLit: {
        const std::unordered_map<std::uint32_t, LiteralRead>::const_iterator lit = literalTokens_.find(id.v);
        if (lit == literalTokens_.end()) return nullptr;
        const Token &t = lit->second.token;
        if (t.isFloat || t.isChar || t.suffixU || t.suffixL || t.suffixLL || t.value < 0 || t.value > 2147483647LL) return nullptr;
        n.type = types_.get(Kind::Int), n.value = t.value;
        return depNode(n);
    }
    case syntax::Kind::WordLit:
        if (text != "true" && text != "false") return nullptr;
        n.type = types_.get(Kind::Bool), n.value = text == "true";
        return depNode(n);
    case syntax::Kind::Name: {
        const std::map<std::string, int>::const_iterator np = nonTypePatternParams_.find(text);
        if (np != nonTypePatternParams_.end()) {
            n.op = DepExpr::TemplateParam, n.index = np->second;
            return depNode(n);
        }
        if (const DepExpr *const kept = enumeratorKept(id)) return kept;
        const EnumConst *e = boundValueParams_.count(text) != 0 ? lookup_.findEnum(text) : nullptr;
        if (e == nullptr || e->paramType == nullptr || !e->paramType->isInteger()) return nullptr;
        n.type = e->paramType, n.value = e->value;
        return depNode(n);
    }
    case syntax::Kind::Paren:
        return s.count == 1 ? kids[0] : nullptr;
    case syntax::Kind::Unary:
        for (const auto &p : prefix)
            if (text == p[0] && s.count == 1) n.code = p[1];
        break;
    case syntax::Kind::Binary:
        for (const Op &o : ops)
            if (text == o.token && s.count == 2) n.code = o.code;
        break;
    case syntax::Kind::Conditional:
        if (s.count == 3) n.code = "qu";
        break;
    case syntax::Kind::Cast: {     // cx-m87am: to an integer type or a parameter, which the binding makes one
        const std::unordered_map<std::uint32_t, const Type *>::const_iterator to = castTypes_.find(id.v);
        if (!bound || s.count != 1 || to == castTypes_.end() || refCastTypes_.count(id.v) != 0) return nullptr;
        const Type *const t = to->second->unqualified();
        if (t->kind() != Kind::TemplateParam && (!t->isInteger() || t->isEnumeration())) return nullptr;
        n.op = DepExpr::StaticCast, n.type = t, n.kids = kids;
        return depNode(n);
    }
    default:
        break;
    }
    if (n.code.empty()) return nullptr;
    n.op = DepExpr::Operator, n.kids = kids;
    return depNode(n);
}

// cx-m87p: a plain name of a static data definition's initialiser, by name; and what it means where the definition is written, a
// complete type or an enumerator, kept for a class that declares none (Templates::dataNamed).
void Parser::noteOutside(const std::string &name, std::map<std::string, TemplateDecl::OutOfLine::Outside> *into) {
    const Type *const t = lookup_.findTypedef(name);
    const EnumConst *const e = lookup_.findEnum(name);
    const bool other = lookup_.findGlobal(name) != nullptr || findTemplate(name) != tmpl_.templates_.end() || tmpl_.fnTemplates_.count(name) != 0 ||
                       lookup_.overloadsOf(lookup_.qualifyForLookup(name, &sema::Lookup::hasFunctionNamed)) != nullptr;
    const bool type = t != nullptr && !dependentType(t) && t->isComplete() && !t->isFunction();
    const bool value = e != nullptr && !e->valueDependent && (e->type != nullptr || (e->value >= INT_MIN && e->value <= INT_MAX));
    if (!other && type && e == nullptr) (*into)[name] = TemplateDecl::OutOfLine::Outside{ true, t, 0 };
    if (!other && value && t == nullptr)
        (*into)[name] = TemplateDecl::OutOfLine::Outside{ false, e->type != nullptr ? e->type->unqualified() : types_.get(Kind::Int), e->value };
}

// cx-m87w: how the static data member defined in [from, end) is initialised, kept where defineBuilt can build a class's with no
// token - `(1, 2)`, `= 1`, `= X()`, `= X(1)` or nothing, each argument a number - and an array's bound where it is one name.
void Parser::dataBuildRead(const std::vector<TemplateParam> &params, std::size_t from, std::size_t end, TemplateDecl::OutOfLine *o) {
    std::size_t k = from + 1;
    while (k + 1 < end && !(tokens_[k].text == o->member && tokens_[k - 1].is("::") &&
                            (tokens_[k + 1].is("=") || tokens_[k + 1].is("(") || tokens_[k + 1].is(";") || tokens_[k + 1].is("[")))) k++;
    if (k + 1 >= end || !tokens_[end - 1].is(";")) return;
    int param = -1;
    const auto parameter = [&](const std::string &name) {
        param = -1;
        for (std::size_t i = 0; i < params.size(); i++) if (params[i].name == name) param = static_cast<int>(i);
        return param >= 0;
    };
    if (tokens_[k + 1].is("[")) {
        const Token &bound = tokens_[k + 2];
        std::vector<Token> bounds;
        std::size_t j = k + 1;
        for (; tokens_[j].is("[") && (tokens_[j + 1].kind == TokenKind::Num || tokens_[j + 1].kind == TokenKind::Ident) && tokens_[j + 2].is("]"); j += 3)
            bounds.push_back(tokens_[j + 1]);
        if (bounds.size() > 1 && !tokens_[j].is("[")) {
            o->bounds = bounds;
            for (const Token &b : bounds) if (b.kind == TokenKind::Ident && !parameter(b.text)) noteOutside(b.text, &o->outside);
            return;
        }
        if (bound.kind != TokenKind::Ident || !tokens_[k + 3].is("]") || tokens_[k + 4].is("[") || parameter(bound.text)) return;
        o->boundNamed = bound.text;
        noteOutside(bound.text, &o->outside);
        return;
    }
    TemplateDecl::OutOfLine::Build b;
    b.pos = patternAt_;
    b.copied = tokens_[k + 1].is("=");
    b.written = b.copied || tokens_[k + 1].is("(");
    std::size_t at = k + 2;
    if (b.copied && tokens_[at].kind == TokenKind::Ident) {
        if (!tokens_[at + 1].is("(")) return;
        b.named = tokens_[at].text, b.at = tokens_[at].pos, b.open = tokens_[at + 1].pos;
        if (parameter(b.named) && (params[static_cast<std::size_t>(param)].type != nullptr || params[static_cast<std::size_t>(param)].isTemplate ||
                                   params[static_cast<std::size_t>(param)].isPack)) return;
        b.param = param;
        if (param < 0) noteOutside(b.named, &o->outside);
        at += 2;
    }
    const bool closed = b.written && (!b.copied || !b.named.empty());
    for (bool more = b.written && !(!b.named.empty() && tokens_[at].is(")")); more; ) {
        const Token &t = tokens_[at++];
        if (t.kind != TokenKind::Num || !t.udSuffix.empty() || t.tooLarge || (t.isFloat && t.suffixL)) return;
        b.args.push_back(t);
        more = closed && tokens_[at].is(",");
        if (more) at++;
    }
    if (closed && !tokens_[at++].is(")")) return;
    if (b.written && at + 1 != end) return;
    b.read = true;
    o->build = b;
}

const DepExpr *Parser::dataName(const std::string &name) {
    noteOutside(name, dataNames_);
    at_++;
    DepExpr n;
    n.op = DepExpr::UnresolvedName;
    n.name = n.text = name;
    return depNode(n);
}

// cx-m87ag: `::k`, `B::k`, `n::k` there, B a class and n a namespace over no parameter: the public constant it names, by its whole
// spelling, and what its first name means outside, which the made class may hide (Templates::dataNamed); any other is refused.
const DepExpr *Parser::dataQualified() {
    const std::size_t pos = peek().pos;
    const bool rooted = consume("::");
    const std::string first = peek().text;
    std::string in, last = first;
    for (at_++; consume("::"); at_++) in += (in.empty() ? "" : "::") + last, last = peek().text;
    const std::string space = rooted || in.empty() ? in : lookup_.namespaceNamed(first) + in.substr(first.size());
    const Type *cls = in.empty() ? nullptr : rooted ? lookup_.findGlobalTypedef(in) : lookup_.findTypedef(in);
    const std::string key = in.empty() ? last : space + "::" + last;
    TemplateDecl::OutOfLine::Outside is = { false, nullptr, 0 };
    if (cls != nullptr) {
        cls = cls->unqualified();
        const std::size_t cut = space.rfind("::");
        bool open = (in.find("::") == std::string::npos || (cut != std::string::npos && lookup_.namespaces_.count(space.substr(0, cut)) != 0)) &&
                    cls->isStructOrUnion() && cls->isComplete() && !dependentType(cls) && !cls->isSpecialization() &&
                    lookup_.memberAccess_.count(cls->tag() + "::" + last) == 0;
        for (const Type::StaticMember &m : cls->staticMembers()) open = open && (m.name != last || m.access == Access::Public);
        sema::Templates::DataName named;
        if (open && tmpl_.dataMember(cls, last, &named) && named.v.type != nullptr) is.type = named.v.type, is.value = named.v.v;
    } else if ((in.empty() || lookup_.namespaces_.count(space) != 0) && lookup_.hasEnumNamed(key) && !lookup_.hasTypeNamed(key) &&
               !lookup_.hasGlobalNamed(key) && !lookup_.hasFunctionNamed(key) && tmpl_.fnTemplates_.count(key) == 0) {
        absoluteLookup_ = true;     // as primaryNode's; the read's Trial puts it back past a refusal
        const EnumConst *const e = lookup_.findEnum(key);
        absoluteLookup_ = false;
        if (e != nullptr && !e->valueDependent && (e->type != nullptr || (e->value >= INT_MIN && e->value <= INT_MAX)))
            is.type = e->type != nullptr ? e->type->unqualified() : types_.get(Kind::Int), is.value = e->value;
    }
    if (is.type == nullptr) depRefuse(pos, "a qualified name");
    if (!rooted) noteOutside(first, dataNames_);
    DepExpr n;
    n.op = DepExpr::UnresolvedName;
    n.name = n.text = (rooted ? "::" : "") + (in.empty() ? last : in + "::" + last);
    (*dataNames_)[n.name] = is;
    return depNode(n);
}

const DepExpr *Parser::depUnary(bool angle) {
    const std::size_t pos = peek().pos;
    for (const auto &p : prefix)
        if (peek().is(p[0])) {
            at_++;
            DepExpr n;
            n.op = DepExpr::Operator;
            n.code = p[1];
            n.kids = { depUnary(angle) };
            return depNode(n);
        }
    if (peek().is("sizeof")) {
        at_++;
        if (peek().is("...")) depRefuse(pos, "'sizeof...'");
        DepExpr n;
        const std::string &named = peekAt(1).text;
        if (dataNames_ != nullptr && peek().is("(") && peekAt(1).kind == TokenKind::Ident && peekAt(2).is(")") &&
            boundTypeParams_.count(named) == 0 && nonTypePatternParams_.count(named) == 0) {     // `sizeof(X)`, X a type or not as the class says
            at_++;
            n.op = DepExpr::SizeofExpr;
            n.kids = { dataName(peek().text) };
            expect(")");
            return depNode(n);
        }
        if (peek().is("(") && parenHoldsTypeId()) {
            at_++;
            StorageClass sc;
            const Type *t = declarator(specifiers(&sc), true).type;
            expect(")");
            // [mangle]: an operand that depends on nothing is spelled as the size it has.
            if (!dependentType(t)) {
                if (!t->isComplete()) src_.fail(pos, "sizeof needs a complete type");
                n.op = DepExpr::Literal;
                n.type = types_.get(target_.sizeType());
                n.value = t->size(target_);
                return depNode(n);
            }
            n.op = DepExpr::SizeofType;
            n.type = t;
            return depNode(n);
        }
        n.op = DepExpr::SizeofExpr;
        n.kids = { depUnary(angle) };
        return depNode(n);
    }
    if (peek().is("alignof") || peek().is("noexcept") || peek().is("new") ||
        peek().is("delete") || peek().is("throw"))
        depRefuse(pos, "'" + peek().text + "'");
    // cx-m87ag: `(X)3` in a data initialiser, X a type as the made class says: its name beside the operand.
    if (dataNames_ != nullptr && peek().is("(") && peekAt(1).kind == TokenKind::Ident && peekAt(2).is(")") &&
        (peekAt(3).kind == TokenKind::Num || peekAt(3).kind == TokenKind::Ident) && nonTypePatternParams_.count(peekAt(1).text) == 0) {
        at_++;
        DepExpr n;
        n.op = DepExpr::Cast;
        n.kids = { dataName(peek().text) };
        expect(")");
        n.kids.push_back(depUnary(angle));
        return depNode(n);
    }
    // A C-style cast is spelled as a one-argument functional cast: `(int)t` is `cvifp_`.
    if (peek().is("(") && parenHoldsTypeId()) {
        at_++;
        StorageClass sc;
        const Type *t = declarator(specifiers(&sc), true).type;
        expect(")");
        DepExpr n;
        n.op = DepExpr::Cast;
        n.type = t;
        n.kids = { depUnary(angle) };
        return depNode(n);
    }
    return depPostfix(angle);
}

const DepExpr *Parser::depPostfix(bool angle) {
    const DepExpr *e = depPrimary(angle);
    for (;;) {
        const std::size_t pos = peek().pos;
        if (peek().is(".") || peek().is("->")) {
            const bool arrow = peek().is("->");
            at_++;
            if (peek().kind != TokenKind::Ident)
                depRefuse(pos, "a member named by '" + peek().text + "'");
            if (peekAt(1).is("::")) depRefuse(pos, "a qualified member name");
            if (peekAt(1).is("<")) depRefuse(pos, "a member template named with arguments");
            DepExpr n;
            n.op = arrow ? DepExpr::Arrow : DepExpr::Member;
            n.name = peek().text;
            n.kids = { e };
            at_++;
            e = depNode(n);
        } else if (peek().is("(")) {
            at_++;
            DepExpr n;
            n.op = DepExpr::Call;
            n.kids = { e };
            while (!consume(")")) {
                n.kids.push_back(dependentExpression(false, false));
                if (!peek().is(")")) expect(",");
            }
            e = depNode(n);
        } else if (peek().is("[")) {
            at_++;
            DepExpr n;
            n.op = DepExpr::Operator;
            n.code = "ix";
            n.kids = { e, dependentExpression(false, true) };
            expect("]");
            e = depNode(n);
        } else if (peek().is("++") || peek().is("--")) {
            depRefuse(pos, "a postfix '" + peek().text + "'");
        } else if (peek().is(".*") || peek().is("->*")) {
            depRefuse(pos, "'" + peek().text + "'");
        } else {
            return e;
        }
    }
}

// `T(x)` and `T(1, 2)` and `T()`: `cv <type> <e>` for one argument, `cv <type> _ <e>... E` else.
const DepExpr *Parser::depCast(const Type *to) {
    const std::size_t pos = peek().pos;
    if (peek().is("{")) depRefuse(pos, "a braced functional cast");
    expect("(");
    DepExpr n;
    n.type = to;
    while (!consume(")")) {
        n.kids.push_back(dependentExpression(false, false));
        if (!peek().is(")")) expect(",");
    }
    n.op = n.kids.size() == 1 ? DepExpr::Cast : DepExpr::CastList;
    return depNode(n);
}

// `name` stands for one member of a value pack, bound by bindPatternMember in a read for the pack's length.
bool Parser::packMemberNamed(const std::string &name) const {
    const std::map<std::string, int>::const_iterator np = nonTypePatternParams_.find(name);
    return np != nonTypePatternParams_.end() && np->second >= TypeTable::packMemberBase;
}

const DepExpr *Parser::depPrimary(bool angle) {
    (void)angle;
    const Token &tok = peek();
    const std::size_t pos = tok.pos;
    DepExpr n;
    if (tok.kind == TokenKind::Num || tok.is("true") || tok.is("false")) {
        Discarded held(this);
        Unevaluated unevaluated(this);
        ExprPtr lit = primary(current_);
        const Num *num = dynamic_cast<const Num *>(lit.get());
        if (num == nullptr || lit->type() == nullptr) depRefuse(pos, "this literal");
        n.op = DepExpr::Literal;
        n.type = lit->type();
        if (n.type->kind() == Kind::Float || n.type->kind() == Kind::Double) {
            n.floating = true;
            if (n.type->kind() == Kind::Float) {
                const float f = static_cast<float>(num->dvalue());
                unsigned int bits;
                std::memcpy(&bits, &f, sizeof bits);
                n.value = static_cast<long long>(bits);
            } else {
                const double d = static_cast<double>(num->dvalue());
                unsigned long long bits;
                std::memcpy(&bits, &d, sizeof bits);
                n.value = static_cast<long long>(bits);
            }
        } else if (n.type->isFloating()) {
            depRefuse(pos, "a 'long double' literal");
        } else {
            n.value = num->value();
        }
        return depNode(n);
    }
    if (tok.kind == TokenKind::Str) depRefuse(pos, "a string literal");
    if (dataNames_ != nullptr && (tok.is("::") || (tok.kind == TokenKind::Ident && peekAt(1).is("::")))) return dataQualified();
    if (tok.is("(")) {
        at_++;
        const DepExpr *e = dependentExpression(false, true);
        expect(")");
        return e;
    }
    if (tok.is("static_cast")) {
        at_++;
        expect("<");
        const bool wasArgs = inTemplateArgs_;
        inTemplateArgs_ = true;
        StorageClass sc;
        const Type *t = declarator(specifiers(&sc), true).type;
        inTemplateArgs_ = wasArgs;
        takeClosingAngle();
        expect("(");
        n.op = DepExpr::StaticCast;
        n.type = t;
        n.kids = { dependentExpression(false, true) };
        expect(")");
        return depNode(n);
    }
    if (tok.is("this") || tok.is("dynamic_cast") || tok.is("reinterpret_cast") ||
        tok.is("const_cast") || tok.is("typeid") || tok.is("[") || tok.is("::") ||
        tok.is("nullptr") || tok.is("operator"))
        depRefuse(pos, "'" + tok.text + "'");
    if (tok.is("typename")) {
        StorageClass sc;
        return depCast(specifiers(&sc));
    }
    if (tok.kind == TokenKind::Ident) {
        const std::string &name = tok.text;
        if (packs_.count(name) != 0 && !packMemberNamed(name)) depRefuse(pos, "a parameter pack");
        // A type parameter: `T(x)` is a cast, `T::count` the unresolved `sr T_ 5count`.
        if (boundTypeParams_.count(name) != 0) {
            const Type *t = lookup_.findTypedef(name);
            if (t != nullptr && t->kind() == Kind::TemplateParam) {
                if (peekAt(1).is("::")) {
                    // `T::num < x` is less-than: with no `template` before it, `num` names no template ([temp.names]/4).
                    if (peekAt(2).kind != TokenKind::Ident || peekAt(3).is("::"))
                        depRefuse(pos, "a qualified name other than 'T::name'");
                    n.op = DepExpr::QualifiedParamName;
                    n.type = t;
                    n.name = peekAt(2).text;
                    at_ += 3;
                    return depNode(n);
                }
                at_++;
                return depCast(t);
            }
        }
        auto np = nonTypePatternParams_.find(name);
        if (np != nonTypePatternParams_.end()) {
            at_++;
            n.op = DepExpr::TemplateParam;
            n.index = np->second;
            return depNode(n);
        }
        // An enclosing template's non-type parameter is bound to its value here, and clang spells
        // that value: `V<N + K>` in `V<3>` is `XplLm3ET_E`, measured.
        if (boundValueParams_.count(name) != 0) {
            const EnumConst *e = lookup_.findEnum(name);
            if (e != nullptr && e->paramType != nullptr && e->paramType->isInteger()) {
                at_++;
                n.op = DepExpr::Literal;
                n.type = e->paramType;
                n.value = e->value;
                return depNode(n);
            }
        }
        if (const Local *l = lookup_.findLocal(name)) {
            if (l->trailingParam < 0 && patternBody_) {      // a read's `A<n>` over a local: held by name, never spelt
                at_++;
                n.op = DepExpr::UnresolvedName;
                n.name = n.text = name;
                return depNode(n);
            }
            if (l->trailingParam < 0) depRefuse(pos, "a local name");
            at_++;
            n.op = DepExpr::FunctionParam;
            n.index = l->trailingParam;
            return depNode(n);
        }
        if (readStatic(0)) {     // 3R-f: `ratio<num, den>` in ratio's read - `num` the read class's, folded under the binding
            at_++;
            n.op = DepExpr::QualifiedParamName;
            n.type = classStack_.back();
            n.name = name;
            return depNode(n);
        }
    }
    std::size_t q = 0;     // R5: or vector's `std::is_integral<It>::value`, the class template named with its namespace
    std::string qn = tok.text;
    for (; tok.kind == TokenKind::Ident && peekAt(q + 1).is("::") && peekAt(q + 2).kind == TokenKind::Ident; q += 2) qn += "::" + peekAt(q + 2).text;
    // 3R-f: decay's `IsPtr<U>::value`, folded under the binding; and a signature's `enable_if<IsPtr<T>::value, int>`, spelled by its name.
    const bool signature = !readLayout_ && !defaultRead_ && !patternBody_;
    const bool chain = defaultRead_ || signature;
    if (patternOnly_ && (!signature || inTemplateArgs_) && (readLayout_ || chain) &&
        (q == 0 ? readMemberAhead(0, false, chain) : isClassTemplate(qn) && readMemberAhead(q, true, chain))) {
        const std::size_t from = at_;
        at_ += q + 1;
        const Type *cls = tmpl_.instantiateClass(findTemplate(qn)->second, pos);
        if (cls != nullptr && cls->isStructOrUnion() && dependentType(cls) && peek().is("::")) {
            for (; peekAt(2).is("::"); at_ += 2) cls = types_.dependentMember(cls, peekAt(1).text);     // `ratio_divide<P2, P>::type::den` (chrono:52)
            n.op = DepExpr::QualifiedParamName;
            n.type = cls;
            n.name = peekAt(1).text;
            at_ += 2;
            return depNode(n);
        }
        at_ = from;
    }
    // A read's `is_integral<T>::value`, `ns::Same<A, B>::value`, `IsPtr<T>::type::value`: a dependent class's member
    // named as a value, held as an unresolved name.
    if (patternBody_ && tok.kind == TokenKind::Ident && peekAt(q + 1).is("<") &&
        (q == 0 ? findTemplate(tok.text) != tmpl_.templates_.end() : isClassTemplate(qn))) {
        const std::size_t from = at_, split = angleSplit_;
        at_ += q + 1;
        skipTemplateArguments();
        while (angleSplit_ == split && peek().is("::") && peekAt(1).kind == TokenKind::Ident && peekAt(2).is("::")) at_ += 2;
        if (angleSplit_ == split && peek().is("::") && peekAt(1).kind == TokenKind::Ident &&
            !peekAt(2).is("<") && !peekAt(2).is("::") && !peekAt(2).is("(")) {
            at_ += 2;
            n.op = DepExpr::UnresolvedName;
            n.name = n.text = depText(from, at_);
            return depNode(n);
        }
        at_ = from;
        angleSplit_ = split;
    }
    if (atTypeName()) {
        StorageClass sc;
        return depCast(specifiers(&sc));
    }
    if (tok.kind == TokenKind::Ident) {
        if (dataNames_ != nullptr && !peekAt(1).is("(") && !peekAt(1).is("::") && !peekAt(1).is("<")) return dataName(tok.text);
        if (peekAt(1).is("<") && findTemplate(tok.text) != tmpl_.templates_.end())
            depRefuse(pos, "a template-id");
        if (peekAt(1).is("::")) depRefuse(pos, "a qualified name");
        if (peekAt(1).is("(")) {
            at_++;
            n.op = DepExpr::UnresolvedName;
            n.name = tok.text;
            return depNode(n);
        }
        depRefuse(pos, "a name declared outside the template ('" + tok.text + "')");
    }
    depRefuse(pos, "'" + tok.text + "'");
    return nullptr;
}

// The tokens of [from, to), as a diagnostic shows the expression.
std::string Parser::depText(std::size_t from, std::size_t to) const {
    std::string text;
    for (std::size_t i = from; i < to; i++) {
        if (!text.empty()) text += ' ';
        text += tokens_[i].text;
    }
    return text;
}

// Tokens as written, a space only between two words: `Sel<(N>3)>`, `cv<unsigned int>`.
std::string Parser::spelledTokens(std::size_t from, std::size_t to) const {
    std::string text;
    for (std::size_t i = from; i < to; i++) {
        const Token &t = tokens_[i];
        if (i > from && t.kind != TokenKind::Punct && tokens_[i - 1].kind != TokenKind::Punct) text += ' ';
        text += t.kind == TokenKind::Num && t.text.empty() ? std::to_string(t.value) : t.text;
    }
    return text;
}

// **A pattern's body reads an operand of dependent type as any other and gives it no meaning**: the
// ordinary productions note their syntax, and what they hand on is a zero of a dependent type (M8.1).
bool Parser::dependentOperand(const Type *t, bool pointers) const {
    if (!patternBody_ || t == nullptr || !dependentType(t)) return false;
    return pointers || !(t->unqualified()->isPointer() || t->unqualified()->isArray());
}

const Type *Parser::dependentResult() {
    DepExpr n;
    n.op = DepExpr::UnresolvedName;
    n.name = n.text = "a dependent expression";
    return types_.dependentExpr(depNode(n), false);
}

// A read's class whose base was left out (`struct D : B<T>`), or one around the body read: a name not found may be the base's.
bool Parser::leftOutBase(const Type *cls) const {
    if (!patternBody_) return false;
    if (cls != nullptr) return cls->unqualified()->dependentBase();
    if (currentClass_ != nullptr && currentClass_->unqualified()->dependentBase()) return true;
    for (std::size_t i = 0; i < classStack_.size(); i++)
        if (classStack_[i] != nullptr && classStack_[i]->unqualified()->dependentBase()) return true;
    return false;
}

// [temp.res]/3: `X<N>::type` over a bound parameter is a dependent name, a type only after `typename`, as `T::type`
// (M8rev M6); `from` is the template's name, at_ past its `>`. A member of the current instantiation needs none.
void Parser::refuseUntypedMember(const std::string &name, std::size_t from) {
    if (!peek().is("::") || peekAt(1).kind != TokenKind::Ident) return;
    if (currentClass_ != nullptr && currentClass_->unqualified()->templateName() == name) return;
    for (std::size_t i = 0; i < classStack_.size(); i++)
        if (classStack_[i] != nullptr && classStack_[i]->unqualified()->templateName() == name) return;
    for (std::size_t i = from; i < at_; i++) {
        const Token &t = tokens_[i];
        if (t.kind != TokenKind::Ident || (boundTypeParams_.count(t.text) == 0 && boundValueParams_.count(t.text) == 0 &&
                                           nonTypePatternParams_.count(t.text) == 0))
            continue;
        const std::string spelled = spelledTokens(from, at_) + "::" + peekAt(1).text;
        src_.fail(tokens_[from].pos, "'" + spelled + "' names a member of a class whose arguments depend on '" + t.text +
                                     "', and whether that is a type depends on them - write 'typename " + spelled + "'");
    }
}

// One postfix step on an object of dependent type, its tokens alone: a subscript, a member's name, `++`.
bool Parser::dependentPostfix(const Type *object, PostfixStep &step) {
    const bool plain = dependentOperand(object, false);
    if (consume("[")) {
        step.index = syn(expr());
        expect("]");
        return true;
    }
    if ((peek().is(".") && plain) || (peek().is("->") && (plain || object->unqualified()->isPointer()))) {
        std::size_t k = 1;
        const bool written = peekAt(k).is("template");
        if (written) k++;
        while (peekAt(k).kind == TokenKind::Ident && peekAt(k + 1).is("::")) k += 2;
        if (peekAt(k).kind != TokenKind::Ident) return false;      // `~T`, an operator's name: the ordinary reader's refusal
        const std::string op = peek().text;
        at_ += k + 1;
        if (!written) return true;
        // [temp.names]/4: after `template` the name is a template's, and `<` opens its arguments - both kept (M8rev M2).
        step.text = op + "template " + step.text.substr(op.size());
        const std::size_t from = at_;
        if (peek().is("<")) skipTemplateArguments();
        step.text += spelledTokens(from, at_);
        return true;
    }
    return consume("++") || consume("--");
}
