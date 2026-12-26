// The parser: templates. Template parameters and the scope they are bound in,
// argument deduction, partial ordering and specialisation, and the token replay
// that turns a pattern into an instantiation. Rung 5.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Operator.h"
#include "../Source.h"

#include <climits>
#include <cstdlib>
#include <cstring>

// ------------------------------------------------------------------ templates
// **Rung 5.1: the table exists and nothing is instantiated.** `f<int>(x)` and
// `a<b>(c)` are the same tokens; only a name in the table opens an argument list.

// A `>` may be the front half of a `>>`. See the note on angleSplit_.
bool Parser::atClosingAngle() const {
    return peek().is(">") || peek().is(">>");
}

void Parser::takeClosingAngle() {
    if (consume(">")) return;
    if (!peek().is(">>"))
        src_.fail(peek().pos, "expected '>' to close this template argument list");
    if (angleSplit_ == at_) {
        angleSplit_ = static_cast<std::size_t>(-1);
        at_++;
        return;
    }
    angleSplit_ = at_;
}

// `template < class T, int N >`. Everything C++11 puts here that this rung
// does not implement is refused by name rather than misread.
void Parser::templateParameters(std::vector<TemplateParam> &params, bool allowUnnamed) {
    expect("<");
    if (atClosingAngle())
        src_.fail(peek().pos, "'template <>' is an explicit specialization, "
                              "and that is not supported yet");
    for (;;) {
        const std::size_t pos = peek().pos;
        TemplateParam p;
        p.pos = pos;
        // **`template <class> class C`** - [temp.param]/1. Its own list may go unnamed; the
        // keyword after it is `class` in C++11, `typename` there being C++17's (P0522's neighbour N4051).
        if (consume("template")) {
            p.isTemplate = true;
            templateParameters(p.inner, true);
            if (peek().is("typename"))
                src_.fail(peek().pos, "'typename' after a template template parameter's list is "
                                      "C++17, and this compiler is C++11 - write 'class' there");
            if (!consume("class"))
                src_.fail(peek().pos, "expected 'class' after a template template parameter's list");
            if (consume("..."))
                src_.fail(pos, "a pack of template template parameters is not supported yet");
            p.namePos = peek().pos;
            if (peek().kind == TokenKind::Ident) { p.name = peek().text; at_++; }
        } else if (consume("class") || consume("typename")) {
            if (consume("...")) p.isPack = true;
            p.namePos = peek().pos;
            if (peek().kind == TokenKind::Ident) { p.name = peek().text; at_++; }
        } else {
            // A non-type parameter is written exactly like a function's, so it is read like one.
            // **`T v` after `class T`**, [temp.param]/4: the earlier type parameters stand for
            // themselves while this one's type is read, as a function template's signature does.
            std::vector<Shadow> undo;
            std::vector<TemplateParam> earlier;
            std::vector<const Type *> stand;
            for (std::size_t k = 0; k < params.size(); k++)
                if (params[k].type == nullptr && !params[k].isPack) {
                    earlier.push_back(params[k]);
                    stand.push_back(types_.templateParam(static_cast<int>(k)));
                }
            tmpl_.bindTemplateParameters(earlier, stand, std::vector<long long>(earlier.size(), 0),
                                   Packs(earlier.size()), &undo);
            struct Unbind {
                Parser *p; std::vector<Shadow> *u;
                ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
            } unbind{ this, &undo };
            StorageClass sc;
            Qualifiers quals;
            const Type *base = specifiers(&sc, &quals);
            if (sc != StorageNone)
                src_.fail(pos, "a template parameter has no storage class");
            // **`int... Ns`** - [temp.param]/15: a pack of values. The `...` follows the type's
            // own specifiers, so a pointer or a reference in front of it is a shape not built.
            if (consume("...")) {
                p.isPack = true;
            } else {
                for (std::size_t k = 0; peekAt(k).kind != TokenKind::End; k++) {
                    if (peekAt(k).is(",") || peekAt(k).is(">") || peekAt(k).is(">>")) break;
                    if (peekAt(k).is("..."))
                        src_.fail(peekAt(k).pos, "a non-type parameter pack of a pointer, reference or "
                                                 "array type is not supported yet - a pack of an "
                                                 "integral or enumeration type, 'int... Ns', is");
                }
            }
            Declared d = declarator(base, true);
            if (p.isPack && !base->isInteger() && base->kind() != Kind::TemplateParam)
                src_.fail(d.pos, "a non-type parameter pack of type '" + base->describe() + "' is not "
                                 "supported yet - it must be an integral or enumeration type");
            p.name = d.name;
            p.type = d.type;
            p.namePos = d.pos;
            if (d.type->kind() == Kind::TemplateParam)
                p.typeOf = static_cast<int>(d.type->length());
            else if ([&] {
                         for (const Type *t = d.type; t != nullptr; ) {
                             if (t->kind() == Kind::TemplateParam) return true;
                             if (t->unqualified() != t) t = t->unqualified();
                             else if (t->isPointer() || t->isReference()) t = t->pointee();
                             else return false;
                         }
                         return false;
                     }())
                src_.fail(pos, "a non-type template parameter whose type is built from an earlier "
                               "parameter, '" + d.type->describe() + "', is not supported yet - "
                               "the earlier parameter itself, 'T v', is");
        }
        // [temp.param]/1 lets a parameter go unnamed: it is bound by its place under a name no source can spell.
        if (p.name.empty()) p.name = "$tp" + std::to_string(params.size());
        // **A default argument, kept as tokens.** [temp.param]/9 lets a
        // parameter carry one, and a use that omits it replays these tokens
        // with the earlier parameters bound - which is how `N = M` sees `M`.
        if (consume("=")) {
            p.defBegin = at_;
            int depth = 0;
            bool names = false, angled = false;     // an earlier parameter named; a `<` (a template-id the read could make)
            bool folds = true, onlyValues = true;   // 4c: literals, names and arithmetic; every name a value parameter before it
            std::string spelled;                    // 4c: a template's name, `A::B`
            for (;;) {
                const Token &t = peek();
                if (t.kind == TokenKind::End) break;
                if (depth == 0 && (t.is(",") || t.is(">") || t.is(">>"))) break;
                if (t.is("<") || t.is("(") || t.is("[")) depth++;
                else if (depth > 0 && (t.is(">") || t.is(")") || t.is("]"))) depth--;
                angled = angled || t.is("<");
                bool param = false;
                for (std::size_t k = 0; t.kind == TokenKind::Ident && k < params.size(); k++)
                    if (params[k].name == t.text) param = true, onlyValues = onlyValues && params[k].type != nullptr && !params[k].isPack;
                names = names || param;
                onlyValues = onlyValues && (t.kind != TokenKind::Ident || param);
                spelled = t.kind == TokenKind::Ident || t.is("::") ? spelled + t.text : std::string("<");
                folds = folds && ((t.kind == TokenKind::Num && !t.isFloat && !t.isChar) || (t.kind == TokenKind::Ident && !peekAt(1).is("(")) ||
                                  t.is("+") || t.is("-") || t.is("*") || t.is("/") || t.is("%") || t.is("(") || t.is(")"));
                // 3R-k: kept, not read - its pack expansions and template-ids are the records' as a read would set them.
                if (t.kind == TokenKind::Ident && peekAt(1).is("...") && packs_.count(t.text) != 0) packExpanded_.insert(at_);
                if (t.kind == TokenKind::Ident && peekAt(1).is("<") && !tokens_[at_ - 1].is("::")) templateNamed_.insert(at_);
                at_++;
            }
            p.defEnd = at_;
            if (p.defEnd == p.defBegin)
                src_.fail(peek().pos, "a default template argument has no value");
            if (tmpl_.substitute_ && p.type == nullptr && !p.isTemplate && !p.isPack)
                p.defPattern = typeDefaultRead(params, p, names || !angled);
            else if (tmpl_.substitute_ && !p.isPack)
                otherDefaultRead(params, p, names, folds && (!names || onlyValues), spelled);
        }
        for (std::size_t i = 0; i < params.size(); i++)
            if (!p.name.empty() && params[i].name == p.name)
                src_.fail(p.pos, "'" + p.name + "' is declared twice in this "
                                 "template parameter list");
        params.push_back(p);
        if (consume(",")) continue;
        break;
    }
    takeClosingAngle();
    // A template template parameter's own list is a class template's: [temp.param]/11's first sentence.
    if (allowUnnamed) refuseAfterPack(params);
}

// The first parameter written after a pack, or npos.
std::size_t Parser::afterPack(const std::vector<TemplateParam> &params) {
    for (std::size_t i = 0; i + 1 < params.size(); i++)
        if (params[i].isPack) return i + 1;
    return static_cast<std::size_t>(-1);
}

// **[temp.param]/11: in a class template a pack is the last parameter.** A pack takes every
// argument that is left, so anything written after one could never be given a value.
void Parser::refuseAfterPack(const std::vector<TemplateParam> &params) {
    const std::size_t i = afterPack(params);
    if (i == static_cast<std::size_t>(-1)) return;
    src_.fail(params[i - 1].namePos, "'" + params[i - 1].name + "' is a parameter pack and takes every "
                                     "argument that is left, so '" + params[i].name + "' after it could "
                                     "never be given one");
}

// The name the template is being given, and nothing else about it. A class
// template's is read straight off the keyword; **a function template's sits behind
// a return type that mentions the parameters**, so `T` denotes a stand-in first.
std::string Parser::templatedName(const std::vector<TemplateParam> &params,
                                  bool *isClass, std::string *qualifier,
                                  bool *construction, const Type **pattern) {
    qualifier->clear();
    if (peek().is("struct") || peek().is("class") || peek().is("union")) {
        if (peekAt(1).kind != TokenKind::Ident)
            src_.fail(peek().pos, "this class template has no name");
        *isClass = true;
        return peekAt(1).text;
    }
    *isClass = false;

    // **Read as a pattern, with the parameters standing for themselves.** The
    // stand-in used to be `int`, which was enough to find a name - but it would
    // instantiate `Box<int>` at a declaration that asks for no class at all.
    TemplateDecl scratch;
    scratch.params = params;
    scratch.afterParams = at_;
    std::vector<const Type *> binding(params.size());
    std::vector<long long> values(params.size(), 1);
    // A non-type parameter stands for itself too, or `enable_if<N == 3, int>` folds N to 1 here.
    for (std::size_t i = 0; i < params.size(); i++)
        binding[i] = types_.templateParam(static_cast<int>(i));
    std::string name;
    patternSignature_ = syntax::NodeId();
    noteSignature_ = true;
    const Type *fn = readTemplateDeclaration(scratch, binding, values, &name, qualifier, nullptr,
                                             construction);
    if (name.empty())
        src_.fail(peek().pos, "this function template has no name");
    if (pattern != nullptr) *pattern = fn;
    return name;
}

const Type *Parser::templateNameTypeOf(const TemplateDecl &decl) const {
    return types_.templateNameType(decl.name, decl.ns, decl.isAlias, decl.classKey);
}

// `$TT3` names template template parameter 3, and nothing a program writes begins with a `$`.
bool ttRefName(const std::string &name, int *index) {
    if (name.compare(0, 3, "$TT") != 0) return false;
    *index = std::atoi(name.c_str() + 3);
    return true;
}

bool Parser::templateParamRef(const std::string &name, int *index) { return ttRefName(name, index); }

// `Box`, `ns::NBox`, an alias template, or a template template parameter of the template around this one.
const Parser::TemplateDecl &Parser::templateTemplateArgument(const TemplateDecl &decl,
                                                              const TemplateParam &p) {
    const std::size_t pos = peek().pos;
    consume("::");
    if (peek().kind != TokenKind::Ident)
        src_.fail(pos, "'" + p.name + "' is a template template parameter of '" + decl.name +
                       "', so its argument is the name of a class template");
    std::string written = peek().text;
    if (pos == peek().pos && !peekAt(1).is("::")) templateNamed_.insert(at_);
    at_++;
    while (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
        written += "::" + peekAt(1).text;
        at_ += 2;
    }
    if (peek().is("<"))
        src_.fail(pos, "'" + written + "' is given arguments here, and '" + p.name + "' is a template "
                       "template parameter, which takes a template's name alone");
    std::map<std::string, TemplateDecl>::const_iterator it = findTemplate(written);
    if (it == tmpl_.templates_.end() || !it->second.isClass)
        src_.fail(pos, "'" + written + "' does not name a class template or an alias template, "
                       "which is what '" + p.name + "' of '" + decl.name + "' takes");
    std::string why;
    std::size_t at = pos;
    if (!tmpl_.templateTemplateMatches(p.inner, it->second.params, &why, &at))
        src_.fail(at, "'" + written + "' cannot be the argument for the template template "
                      "parameter '" + p.name + "' of '" + decl.name + "': " + why);
    return it->second;
}

// cx-m87bd: which parameters of `fn`, the signature last read, were written const at the top; empty where none was.
std::vector<bool> Parser::writtenConst(const Type *fn) const {
    std::vector<bool> out;
    if (fn == nullptr || fn->kind() != Kind::Function || writtenParams_.empty() || writtenFor_ != fn->params()) return out;
    for (std::size_t i = 0; i < writtenParams_.size(); i++) out.push_back(writtenParams_[i] != writtenFor_[i]);
    return out;
}

// The declaration read again with the arguments in force. Nothing is
// registered: this answers what the signature *is*, and the caller decides
// what to do with it.
const Type *Parser::readTemplateDeclaration(const TemplateDecl &decl,
                                            const std::vector<const Type *> &binding,
                                            const std::vector<long long> &values,
                                            std::string *name,
                                            std::string *qualifier,
                                            const Packs *packs,
                                            bool *construction) {
    const std::size_t resume = at_;
    const bool noteSignature = noteSignature_;
    noteSignature_ = false;      // this read's alone: a signature read inside it is another template's
    const KeepCallArgs keepArgs(this);
    // **Put back even if this throws.** Forming a signature is what a trial runs,
    // and a failed one must leave the parameter names unbound for the next
    // candidate - all that stands between a failure and a table still saying int.
    struct Unbind {
        Parser *p;
        std::vector<Shadow> undo;
        ~Unbind() { p->tmpl_.unbindTemplateParameters(undo); }
    } guard{ this, std::vector<Shadow>() };
    // **The caller's locals are not in the template's scope**: `Mx<4,4> M; M * v` read the operator's
    // `CVector<M>` as that object, and the operator was never a candidate.
    const LocalsHidden hidden(this);
    tmpl_.bindTemplateParameters(decl.params, binding, values,
                           packs != nullptr
                               ? *packs
                               : Packs(),
                           &guard.undo);
    const bool wasPattern = patternOnly_;
    for (std::size_t i = 0; i < binding.size(); i++)
        if (binding[i] != nullptr && binding[i]->kind() == Kind::TemplateParam)
            patternOnly_ = true;

    at_ = decl.afterParams;
    // **A constructor template has no type in front of its name**, so it is read the way a
    // held `X(` is: under its owner, which the declarator takes one-shot and clears.
    struct Owner {
        Parser *p; std::string tag, name;
        ~Owner() { p->inlineOwner_ = tag; p->inlineOwnerName_ = name; }
    } owner{ this, inlineOwner_, inlineOwnerName_ };
    if (decl.isConstructor) { inlineOwner_ = decl.ownerTag; inlineOwnerName_ = decl.ownerLocal; }
    // Any other member template's signature names its class's members, its own name included: `Box &set(U)`.
    struct Scope {
        Parser *p; const Type *was;
        ~Scope() { p->signatureClass_ = was; }
    } scope{ this, signatureClass_ };
    if (decl.isMember && !decl.isConstructor) {
        auto own = lookup_.typedefIndex_.find(decl.ownerTag);
        if (own != lookup_.typedefIndex_.end()) signatureClass_ = lookup_.typedefs_[own->second].type;
    }
    // **The signature names things in the namespace the template was declared in**, as its body
    // does when replayed: `template <class T> int adl(T, Tag)` inside NS reads NS's Tag from a call
    // outside NS (1.27, 2026-10-21, review of 1.25, item 3 - "expected a type" at the instantiation).
    struct Where {
        Parser *p; std::vector<std::string> was;
        ~Where() { p->namespaceStack_ = was; }
    } where{ this, namespaceStack_ };
    if (!decl.ns.empty()) namespaceStack_ = namespacePathStack(decl.ns);
    StorageClass sc;
    Qualifiers quals;
    const Type *base = specifiers(&sc, &quals);
    Declared d = declarator(base);
    patternPlain_ = sc == StorageNone && !quals.isConstexpr && !quals.isInline && !quals.isThreadLocal && quals.alignAs == 0, patternAt_ = d.pos;
    // `R C::f(Row)`, `T Box<T>::sum(const Box &)`: past the qualifier the parameters are read in C's scope ([basic.lookup.unqual]/8).
    if (signatureClass_ == nullptr && !d.qualifier.empty())
        if (const Type *c = lookup_.findTypedef(d.qualifier) ? lookup_.findTypedef(d.qualifier) : lookup_.findTypedef(d.qualifier.substr(0, d.qualifier.rfind("::"))))
            if (c->isStructOrUnion()) signatureClass_ = c;

    // **The declarator records where the parameter list is, and does not read it.**
    bool constructs = false;
    // `S K<T>::m(4);` - a static member defined out of line by a construction,
    // told from a parameter list as file scope tells them: a list is empty or
    // begins with a type.
    if (qualifier != nullptr && !d.qualifier.empty() && d.paramsAt == 0 &&
        peek().is("(") && d.type->isStructOrUnion() &&
        !d.type->tag().empty() &&
        hasConstructors(d.type->tag()))
        constructs = atParenInitialiser();
    if (construction != nullptr) *construction = constructs;
    if (!constructs && (d.paramsAt != 0 || peek().is("("))) {
        if (d.paramsAt != 0) at_ = d.paramsAt;
        std::vector<const Type *> params;
        bool variadic = false;
        const std::size_t paramsOpen = at_;
        d.type = constexprReturn(d.type, base, quals);     // as ParserTopLevel's, which its body's definition is read by
        const Type *written = d.type;
        parameterTypes(params, variadic);
        d.type = types_.functionType(d.type, std::move(params), variadic);
        // **A bare `noexcept`/`throw()` is the specialization's too** (std::declval's), read with the pattern's
        // signature so the replay finds the same promise (1.27, review of 1.25, item 3). A `noexcept(e)`
        // with a dependent e is left to the body's reading.
        patternNoexcept_ = false;
        patternQuals_ = PatternQuals();
        {
            std::size_t q = at_;
            while (tokens_[q].is("const") || tokens_[q].is("volatile") || tokens_[q].is("&") ||
                   tokens_[q].is("&&")) {
                patternQuals_.isConst = patternQuals_.isConst || tokens_[q].is("const");
                patternQuals_.other = patternQuals_.other || tokens_[q].is("volatile");
                if (tokens_[q].is("&") || tokens_[q].is("&&")) patternQuals_.ref = tokens_[q].is("&") ? RefQual::LValue : RefQual::RValue;
                q++;
            }
            patternQuals_.other = patternQuals_.other || (tokens_[q].is("noexcept") && tokens_[q + 1].is("(")) || tokens_[q].is("throw");
            if (tokens_[q].is("noexcept") && !tokens_[q + 1].is("(")) patternNoexcept_ = true;
            if (tokens_[q].is("throw") && tokens_[q + 1].is("(") && tokens_[q + 2].is(")"))
                patternNoexcept_ = true;
        }
        // `template <class T> auto f(T) -> T`: the pattern's return type is the trailing one.
        if (tmpl_.mentionsDeduced(written) && tokens_[skipFunctionQualifiers(at_)].is("->")) {
            at_ = skipFunctionQualifiers(at_);
            const std::vector<const Type *> asWritten = writtenParams_, writtenOf = writtenFor_;     // a list the return type reads is its own
            d.type = types_.functionType(readTrailingReturn(paramsOpen), d.type->params(), variadic);
            writtenParams_ = asWritten;
            writtenFor_ = writtenOf;
        }
    } else if (qualifier == nullptr) {
        src_.fail(d.pos, "'" + d.name + "' is a template and not a function, "
                         "and only function templates are supported yet");
    }

    if (noteSignature && d.type->kind() == Kind::Function) {
        std::vector<syntax::NodeId> parts;
        for (std::size_t i = 0; i < d.type->params().size(); i++)
            parts.push_back(syntaxTree_.add(syntax::Kind::Var, d.type->params()[i]->describe(), d.pos));
        patternSignature_ = syntaxTree_.add(syntax::Kind::Function, d.name, d.pos, parts);
        syntaxTree_.markPattern(patternSignature_);
    }
    patternOnly_ = wasPattern;
    at_ = resume;
    *name = d.name;
    if (qualifier != nullptr) *qualifier = d.qualifier;
    return d.type;
}

// From here to the `;` that ends the declaration, or to the `}` that closes
// the body. Nothing inside is looked at - that is what "no instantiation"
// means. Answers whether a body was there.
bool Parser::skipTemplatedDefinition(bool *sawInit, bool *sawParen, std::pair<std::size_t, std::size_t> *held) {
    bool body = false, initialiser = false;
    if (held != nullptr) *held = std::make_pair(std::size_t(0), std::size_t(0));     // 3R-k: its body, from `:` or `{` to past `}`
    int depth = 0, parens = 0;
    if (sawInit != nullptr) *sawInit = false;
    if (sawParen != nullptr) *sawParen = false;
    for (;;) {
        if (peek().kind == TokenKind::End)
            src_.fail(peek().pos, "this template's definition is never closed");
        // **An `=` at depth zero is an initialiser**, so what is being skipped is a definition even
        // though it has no braces - `template <class T> const R C<T>::k = R();` - and a `(` is a
        // parameter list or a construction; neither, and no braces, is `T Tm<T>::st;`, a definition.
        if (depth == 0 && peek().is("(")) parens++;
        if (depth == 0 && peek().is(")")) parens--;
        // ...but not the `=` of `operator=`, a name (M1, std::function's `template <class F> operator=(F)`).
        const bool opName = at_ > 0 && tokens_[at_ - 1].is("operator");
        if (depth == 0 && parens == 0 && peek().is("=") && !opName) initialiser = true;
        if (sawInit != nullptr && depth == 0 && peek().is("=") && !opName) *sawInit = true;
        if (sawParen != nullptr && depth == 0 && peek().is("(")) *sawParen = true;
        if (held != nullptr && held->first == 0 && depth == 0 && parens == 0 && !initialiser && at_ > 0 &&
            (peek().is("{") || peek().is("try") || (peek().is(":") && (tokens_[at_ - 1].is(")") || tokens_[at_ - 1].is("noexcept")))))
            held->first = at_;
        // Braces after that `=` are a list, `C<T>::arr[2] = { 1, 2 };`, and no body.
        if (peek().is("{")) { depth++; body = body || !initialiser; at_++; continue; }
        if (peek().is("}")) {
            at_++;
            // A function try block's handlers follow its braces and are the body too.
            if (--depth == 0 && !(body && peek().is("catch"))) {
                if (held != nullptr && held->first != 0 && body) held->second = at_;
                consume(";");
                return body;
            }
            continue;
        }
        if (peek().is(";") && depth == 0) { at_++; return body; }
        at_++;
    }
}

// Defined below, beside the pattern matching it belongs with.

// An argument compared by identity alone: a parameter or a fundamental type under its cv, pointers and references.
static bool plainArgument(const Type *t) {
    while (t != nullptr && (t->unqualified() != t || t->isPointer() || t->isReference())) t = t->unqualified() != t ? t->unqualified() : t->isPointer() ? t->pointee() : t->referent();
    return t != nullptr && (t->kind() == Kind::TemplateParam || (t->isArithmetic() && !t->isEnumeration()));
}

// [temp.class.spec.mfunc]/1: a member defined for a template-id neither the primary's own nor a partial specialization's.
static std::string noPartial(const std::string &name) {
    return "this defines a member of '" + name + "' for arguments that are neither its own parameters in order nor those of a "
           "partial specialization declared before it";
}

// `template <class T> ...` at file scope. Answers false where the token is
// something else, so topLevel can ask without committing.
bool Parser::templateDeclaration() {
    if (!peek().is("template")) return false;

    TemplateDecl decl;
    decl.start = at_;
    at_++;
    if (!peek().is("<"))
        src_.fail(peek().pos, "explicit instantiation is not supported yet");
    if (peekAt(1).is(">")) return explicitSpecialization();
    templateParameters(decl.params);

    decl.afterParams = at_;
    decl.pos = peek().pos;
    if (peek().is("template")) return outOfLineMemberTemplate(decl);

    // **An alias template is C++11 and begins with `using`** - [temp.alias].
    // It is asked before the scan below, which would see an '=' with no '('
    // in front of it and call a conforming C++11 program C++14.
    if (peek().is("using")) {
        refuseAfterPack(decl.params);
        at_++;
        decl.name = expectIdent("the alias template's name");
        expect("=");
        decl.aliasAt = at_, decl.aliasOf = aliasOfClass(decl);
        decl.isAlias = decl.isClass = decl.defined = true;
        decl.ns = namespacePrefix();
        if (tmpl_.templates_.count(decl.name) != 0)
            src_.fail(decl.pos, "'" + decl.name + "' is already a template");
        int depth = 0;
        while (peek().kind != TokenKind::End && !(depth == 0 && peek().is(";"))) {
            if (peek().is("(") || peek().is("{")) depth++;
            else if (peek().is(")") || peek().is("}")) depth--;
            at_++;
        }
        expect(";");
        tmpl_.templates_[decl.name] = decl;
        tmpl_.readDeclaration(decl, sema::Templates::ReadAlias);
        return true;
    }

    // **A variable template is C++14, and it is told from the two C++11
    // declarations by a token scan**: a class or function reaches '(' or a class
    // key before any '=', and an out-of-line member writes '::' before its own.
    if (!peek().is("struct") && !peek().is("class") && !peek().is("union")) {
        int depth = 0;
        for (std::size_t i = at_; i < tokens_.size(); i++) {
            const Token &t = tokens_[i];
            if (depth == 0) {
                // `operator<` names a function, and its `<` opens nothing.
                if (t.is("(") || t.is("::") || t.is("{") || t.is(";") || t.is("operator")) break;
                if (t.is("="))
                    src_.fail(t.pos, "a variable template is C++14, and this "
                                     "compiler is C++11 - a class template "
                                     "with a static member says the same "
                                     "thing here");
            }
            if (t.is("[") || t.is("<")) depth++;
            else if (t.is("]") || t.is(">")) depth--;
            if (depth < 0) break;
        }
    }

    // **`template <class T> Box<T>::Box(...)`**: from the `Box` after `::` it is shaped as a constructor
    // held inside the class, so it is kept on the class and replayed by that path.
    std::string special, nestedPath;
    if (atOutOfLineSpecial(&special, &nestedPath)) {
        TemplateDecl &owner = tmpl_.templates_[peek().text];
        at_++;
        skipTemplateArguments();
        expect("::");
        std::string local = owner.name;
        while (peek().kind == TokenKind::Ident && peekAt(1).is("::")) {
            local = peek().text;
            at_ += 2;
        }
        TemplateDecl::OutOfLine ool;
        ool.start = at_;
        ool.constructor = special == "constructor";
        ool.destructor = !ool.constructor;
        ool.member = local;
        ool.nested = nestedPath;
        ool.outer = decl.params;     // its own names for the parameters, `Box<X>::Box(X)`, bound where it is replayed (renames)
        // Its class template-id: the primary's parameters in order, or a partial's own list, read where the definition begins.
        std::size_t t = decl.afterParams + 2;
        for (std::size_t k = 0; !ool.ownArguments && k < decl.params.size() && tokens_[t].text == decl.params[k].name; k++, t += 2)
            ool.ownArguments = k + 1 == decl.params.size() && tokens_[t + 1].is(">");
        at_ = decl.afterParams;
        if (!ool.ownArguments && tokens_[at_ + 1].is("<") &&
            (owner.params.back().isPack ? !owner.partials.empty() : listLength(at_ + 1) == owner.params.size())) {
            TemplateDecl::Partial named;
            named.params = decl.params;
            at_++;
            tmpl_.partialArguments(&named, owner.params);
            ool.partial = tmpl_.partialNamed(owner, named);
            ool.ownArguments = ool.partial >= 0;
            bool decided = !ool.ownArguments && !owner.params.back().isPack;
            for (const TemplateDecl::Partial::Arg &a : named.args) decided = decided && !a.isPackExpansion && (!a.isType || plainArgument(a.type));
            if (decided) src_.fail(tokens_[decl.afterParams].pos, noPartial(owner.name));
        }
        skipTemplatedDefinition();
        owner.outOfLine.push_back(ool);
        // One written for a template-id that is neither the primary's nor a partial's own is no read of either.
        if ((owner.defined || ool.partial >= 0) && (ool.ownArguments || owner.partials.empty())) tmpl_.readDeclaration(owner, sema::Templates::ReadOutOfLine, owner.outOfLine.size() - 1);
        return true;
    }

    // **`template <class T> struct Box<T *>` - a partial specialization.** It is
    // told from the primary by the `<` after the name: a class template being
    // *declared* has nothing there, and one already declared is being specialized.
    const std::size_t q = peek().is("struct") || peek().is("class") || peek().is("union")
                        ? namespaceQualifierTokens(1) : 0;
    if ((peek().is("struct") || peek().is("class") || peek().is("union")) &&
        peekAt(1 + q).kind == TokenKind::Ident && peekAt(2 + q).is("<")) {
        auto primary = tmpl_.templates_.find(peekAt(1 + q).text);
        if (primary == tmpl_.templates_.end() || !primary->second.isClass)
            src_.fail(peekAt(1 + q).pos, "'" + peekAt(1 + q).text + "' is not a class "
                                         "template, so there is nothing here to "
                                         "specialize");
        refuseAfterPack(decl.params);
        TemplateDecl::Partial ps;
        ps.params = decl.params;
        ps.pos = decl.pos;
        ps.classKey = peek().is("class");
        at_ += 2 + q;
        tmpl_.partialArguments(&ps, primary->second.params);
        // **`:` as well as `{`.** A specialization may have a base clause and a
        // recursive variadic one always does - `struct A<T, R...> : A<R...>`. The
        // replay goes through structOrUnionSpecifier, which reads both in order.
        if (!peek().is("{") && !peek().is(":"))
            src_.fail(peek().pos, "a partial specialization is a definition, "
                                  "and this one has no body");
        ps.bodyAt = at_;
        for (std::size_t i = 0; i < ps.params.size(); i++) {
            bool mentioned = false;
            for (std::size_t k = 0; k < ps.args.size(); k++)
                if (ps.args[k].isPackExpansion) {
                    // `R...` names its parameter and holds no pattern to
                    // walk, so it is asked about directly rather than through
                    // mentionsParam - whose argument would be null.
                    if (ps.args[k].param == i) mentioned = true;
                } else if (!ps.args[k].isType) {
                    if (ps.args[k].isParam && ps.args[k].param == i) mentioned = true;
                } else if (mentionsParam(ps.args[k].type, i)) {
                    mentioned = true;
                }
            if (!mentioned)
                src_.fail(ps.params[i].pos, "'" + ps.params[i].name + "' is "
                          "never used in this specialization's arguments, so "
                          "nothing could ever work it out");
        }
        // [temp.class.spec]/8: a value given for `T v` may not specialize it while T is still a parameter.
        const std::vector<TemplateParam> &primaryParams = primary->second.params;
        for (std::size_t k = 0; k < ps.args.size() && k < primaryParams.size(); k++) {
            const int of = primaryParams[k].typeOf;
            if (ps.args[k].isType || ps.args[k].isPackExpansion || ps.args[k].isParam || of < 0 ||
                static_cast<std::size_t>(of) >= ps.args.size() || !ps.args[of].isType)
                continue;
            for (std::size_t i = 0; i < ps.params.size(); i++)
                if (mentionsParam(ps.args[of].type, i))
                    src_.fail(ps.pos, "this partial specialization gives '" + primaryParams[k].name +
                                      "' a value while its type '" + primaryParams[of].name + "' is still "
                                      "a parameter - a non-type argument may not specialize a parameter "
                                      "of dependent type");
        }
        at_ = decl.afterParams;
        skipTemplatedDefinition();
        primary->second.partials.push_back(ps);
        tmpl_.readDeclaration(primary->second, sema::Templates::ReadPartial, primary->second.partials.size() - 1);
        return true;
    }

    std::string qualifier;
    decl.classKey = peek().is("class");
    bool constructs = false;
    const Type *fnPattern = nullptr;
    const std::vector<std::size_t> defaultsWere = pendingDefaults_;     // a list with no default leaves it as it was
    pendingDefaults_.clear();
    decl.name = templatedName(decl.params, &decl.isClass, &qualifier, &constructs, &fnPattern);
    if (!decl.isClass) { decl.signature = patternSignature_; decl.pattern = fnPattern; decl.patternDefaults = pendingDefaults_; decl.patternNoexcept = patternNoexcept_; }
    if (!decl.isClass) decl.patternTopConst = writtenConst(fnPattern);
    if (pendingDefaults_.empty()) pendingDefaults_ = defaultsWere;
    if (decl.isClass) refuseAfterPack(decl.params);
    else              tmpl_.requireDeducibleAfterPack(decl, fnPattern);
    if (!decl.isClass && !literalSuffix(decl.name).empty())
        checkLiteralOperatorTemplate(decl, fnPattern);
    // Where it was written, for the manglers - the table's key stays bare.
    decl.ns = namespacePrefix();
    at_ = decl.afterParams;
    bool sawInit = false, sawParen = false;
    const bool defined = skipTemplatedDefinition(&sawInit, &sawParen);

    // [temp.mem]/1: `template <class R> void C::f(R)` defines a member template C declared, C no template.
    const Type *plain = qualifier.empty() ? nullptr : lookup_.findTypedef(qualifier);
    if (plain != nullptr && plain->isStructOrUnion() && !plain->isSpecialization()) {
        auto set = tmpl_.memberTemplates_.find(plain->unqualified()->tag() + "::" + decl.name);
        TemplateDecl *mt = nullptr;
        if (set != tmpl_.memberTemplates_.end())
            for (TemplateDecl &e : set->second)
                if (mt == nullptr && !e.defined && e.params.size() == decl.params.size()) mt = &e;
        if (mt == nullptr || !defined)
            src_.fail(decl.pos, "'" + qualifier + "::" + decl.name + "' is not a member template "
                                "declared in '" + qualifier + "' and defined here");
        mt->params = decl.params;
        mt->afterParams = decl.afterParams;
        mt->pos = decl.pos;
        mt->ns = decl.ns;
        mt->pattern = fnPattern;
        mt->defined = mt->outOfLineBody = true;
        const TemplateDecl copy = *mt;
        tmpl_.definedOutOfLine(copy);
        return true;
    }
    // **A member of a class template defined outside it belongs to the class**, not
    // to a template of its own. The declarator already reads a qualified name; what
    // is new is that the qualifier is a template-id, naming the pattern.
    if (!qualifier.empty()) {
        const Type *of = lookup_.findTypedef(qualifier);
        // A nested class of the pattern, `Tree<T>::It::Deep`: the member belongs to the template whose
        // specialization encloses it, and its path down is kept for the replay to find it by.
        std::string nestedIn;
        while (of != nullptr && !of->isSpecialization() && of->enclosing() != nullptr) {
            nestedIn = of->localName() + (nestedIn.empty() ? "" : "::" + nestedIn);
            of = of->enclosing();
        }
        // A pattern is read shallow, with no nested classes to find, so the qualifier's text is split:
        // the template-id up to its closing '>', then the path down.
        if (of == nullptr) {
            int depth = 0;
            for (std::size_t c = 0; c + 1 < qualifier.size(); c++) {
                if (qualifier[c] == '<') depth++;
                else if (qualifier[c] == '>') depth--;
                else if (depth == 0 && qualifier[c] == ':' && qualifier[c + 1] == ':') {
                    const Type *head = lookup_.findTypedef(qualifier.substr(0, c));
                    if (head != nullptr && head->isSpecialization()) {
                        of = head;
                        nestedIn = qualifier.substr(c + 2);
                    }
                    break;
                }
            }
        }
        if (of == nullptr || !of->isSpecialization())
            src_.fail(decl.pos, "'" + qualifier + "' is not a class template, "
                                "so this defines a member of nothing");
        auto owner = tmpl_.templates_.find(of->templateName());
        if (owner == tmpl_.templates_.end())
            src_.fail(decl.pos, "'" + of->templateName() + "' is not a class "
                                "template");
        // The template's own name, not the qualifier: that is the pattern's
        // internal tag and holds a `$` no reader ever wrote.
        const bool dataNoInit = !defined && !sawInit && !constructs && !sawParen;
        if (!defined && !sawInit && !constructs && !dataNoInit)
            src_.fail(decl.pos, "'" + of->templateName() + "::" + decl.name +
                                "' is declared here and not defined - a member "
                                "is declared inside its class");
        TemplateDecl::OutOfLine ool;
        ool.start = decl.afterParams;
        ool.member = decl.name;
        ool.destructor = !decl.name.empty() && decl.name[0] == '~';
        ool.isData = !defined && (sawInit || constructs || dataNoInit);
        ool.nested = nestedIn;
        ool.hasInit = sawInit || constructs;
        ool.pos = tokens_[decl.afterParams].pos;
        if (ool.isData && sawInit && tmpl_.substitute_) dataInitRead(decl.params, decl.afterParams, at_, &ool);
        if (ool.isData && tmpl_.substitute_) dataBuildRead(decl.params, decl.afterParams, at_, &ool);
        ool.outer = decl.params;
        ool.type = ool.isData && patternPlain_ ? fnPattern : nullptr;
        ool.ownArguments = of->templateArgs().size() == decl.params.size();
        for (std::size_t i = 0; ool.ownArguments && i < decl.params.size(); i++) {
            const TemplateArg &a = of->templateArgs()[i];
            ool.ownArguments = !a.isPack && (a.isType ? a.type == types_.templateParam(static_cast<int>(i))
                                                      : a.isParam && a.paramIndex == static_cast<int>(i));
        }
        if (!ool.ownArguments) ool.partial = tmpl_.partialNamed(owner->second, decl.params, of->templateArgs());
        ool.ownArguments = ool.ownArguments || ool.partial >= 0;
        bool decided = !ool.ownArguments && !owner->second.params.empty() && !owner->second.params.back().isPack;
        for (const TemplateArg &a : of->templateArgs())
            decided = decided && !a.isPack && !a.isTemplate && !a.dependentValue && a.expr == nullptr && (!a.isType || plainArgument(a.type));
        if (decided) src_.fail(ool.pos, noPartial(owner->second.name));
        owner->second.outOfLine.push_back(ool);
        if (!ool.isData && (owner->second.defined || ool.partial >= 0)) tmpl_.readDeclaration(owner->second, sema::Templates::ReadOutOfLine, owner->second.outOfLine.size() - 1);
        return true;
    }

    decl.defined = defined;
    // **Function templates overload; class templates do not.** A function
    // template of a name already seen is another overload, kept beside the
    // first; a call tries each by deduction.
    if (!decl.isClass) {
        if (decl.defined) tmpl_.fnTemplates_[decl.name].push_back(decl);
        const bool readNow = decl.defined;
        auto it = tmpl_.templates_.find(decl.name);
        if (it == tmpl_.templates_.end()) {
            tmpl_.templates_[decl.name] = decl;
        } else if (decl.defined && !it->second.defined && !it->second.isClass) {
            decl.outOfLine = it->second.outOfLine;
            it->second = decl;
        }
        if (readNow) tmpl_.readDeclaration(decl);     // M8.1's read, where the template is declared
        return true;
    }

    // A template may be declared and then defined. The definition is the one
    // worth keeping, since instantiating is replaying its tokens - but any
    // out-of-line members gathered against the declaration come with it.
    auto it = tmpl_.templates_.find(decl.name);
    if (it == tmpl_.templates_.end()) {
        tmpl_.templates_[decl.name] = decl;
    } else if (decl.defined && !it->second.defined) {
        decl.outOfLine = it->second.outOfLine;
        // [temp.param]/10: the defaults are merged - one written on the declaration is the definition's too.
        for (std::size_t i = 0; i < decl.params.size() && i < it->second.params.size(); i++)
            if (decl.params[i].defBegin == 0 && it->second.params[i].defBegin != 0) {
                decl.params[i].defBegin = it->second.params[i].defBegin;
                decl.params[i].defEnd = it->second.params[i].defEnd;
                decl.params[i].defPattern = it->second.params[i].defPattern;
                decl.params[i].defUnread = it->second.params[i].defUnread;
            }
        it->second = decl;
    } else if (decl.defined) {
        src_.fail(decl.pos, "'" + decl.name + "' is already a template, and "
                            "two class templates of one name are not supported "
                            "yet - a specialization is written 'template <> "
                            "struct " + decl.name + "<...>'");
    }
    if (decl.defined) tmpl_.readDeclaration(decl, sema::Templates::ReadClass);
    return true;
}

// **`template <> int twice<int>(int x) { ... }`**, the arguments written or deduced from the
// parameters. It is the specialization the primary would have made - its key and its name, which
// is the primary's pattern plus the arguments - with these tokens as the body the replay reads.
bool Parser::functionExplicitSpecialization(std::size_t pos) {
    const std::size_t declStart = at_;
    std::size_t nameAt = 0, depth = 0;
    for (std::size_t i = declStart; i < tokens_.size() && tokens_[i].kind != TokenKind::End; i++) {
        const Token &t = tokens_[i];
        if (t.is("(") && depth == 0 && nameAt != 0) break;
        if (t.is("(")) depth++;
        else if (t.is(")") && depth > 0) depth--;
        else if (t.kind == TokenKind::Ident && depth == 0 && tmpl_.fnTemplates_.count(t.text) != 0 &&
                 (tokens_[i + 1].is("<") || tokens_[i + 1].is("("))) nameAt = i;
        if (t.is(";") || t.is("{")) break;
    }
    if (nameAt == 0)
        src_.fail(peek().pos, "an explicit specialization of anything but a class template or a "
                              "namespace-scope function template is not supported yet");
    const std::string name = tokens_[nameAt].text;
    if (!skipTemplatedDefinition())
        src_.fail(pos, "an explicit specialization of '" + name + "' declared without its "
                       "definition is not supported yet - give it its body here");
    const std::size_t defEnd = at_;
    std::size_t argsEnd = nameAt + 1;
    if (tokens_[nameAt + 1].is("<")) {
        at_ = nameAt + 1;
        skipTemplateArguments();
        argsEnd = at_;
    }

    // The declaration again without its `<...>`, appended to the stream, as a lambda's body is.
    const std::size_t copy = tokens_.size();
    for (std::size_t i = declStart; i < defEnd; i++)
        if (i <= nameAt || i >= argsEnd) tokens_.push_back(tokens_[i]);
    Token stop;
    stop.kind = TokenKind::End;
    tokens_.push_back(stop);
    TemplateDecl plain;
    plain.afterParams = copy;
    std::string ignored;
    const Type *wanted = readTemplateDeclaration(plain, std::vector<const Type *>(),
                                                 std::vector<long long>(), &ignored);

    struct Match {
        std::size_t which;
        std::vector<const Type *> binding;
        std::vector<long long> values;
        Packs packs;
        std::vector<TemplateArg> args;
        const Type *pattern, *made;
    };
    std::vector<Match> matches, unformed;     // [temp.deduct]/8: an overload with no such signature is none this specializes
    const std::vector<TemplateDecl> overloads = tmpl_.fnTemplates_[name];
    for (std::size_t k = 0; k < overloads.size(); k++) {
        const TemplateDecl &decl = overloads[k];
        Match m;
        m.which = k;
        std::string why, failed;
        const bool listed = argsEnd != nameAt + 1;
        if (!listed) {
            if (!tmpl_.deduceTemplateArguments(decl, wanted->params(), &m.binding, &m.values, &m.packs, &why))
                continue;
            m.args = tmpl_.argumentsFromBinding(decl.params, m.binding, m.values, m.packs);
        }
        at_ = nameAt + 1;
        bool bound = !listed;
        try {
            Trial trial(this);
            if (listed) templateArguments(decl, &m.binding, &m.values, &m.args, &m.packs);
            bound = true;
            m.made = tmpl_.calledSignature(decl, m.binding, m.values, m.packs, pos, &failed);
            if (failed.empty() && (m.made == nullptr || tmpl_.checkBodies_)) {
                tmpl_.readsAgain("an explicit specialization's match, read from the tokens: " + tmpl_.calledWhy_);
                const Type *const read = readTemplateDeclaration(decl, m.binding, m.values, &ignored, nullptr, &m.packs);
                if (m.made != nullptr) tmpl_.calledReport_[m.made->describe() == read->describe() ? "held: formed as the replay read it" : "held: differ: an explicit specialization's match"]++;
                m.made = read;
            }
        } catch (const SubstitutionFailure &f) {
            if (f.unsupported) src_.fail(f.pos, f.why);
            if (bound) unformed.push_back(m);
            continue;
        }
        if (!failed.empty()) {
            unformed.push_back(m);
            continue;
        }
        if (m.made->describe() != wanted->describe()) continue;
        m.pattern = decl.pattern;     // every parameter a reference to itself, as its declaration was read
        if (m.pattern == nullptr) src_.fail(pos, "'" + decl.name + "' has no pattern signature kept at its declaration");
        matches.push_back(m);
    }
    if (matches.empty() && overloads.size() == 1 && unformed.size() == 1)     // the one template's own diagnostic, outside a trial
        readTemplateDeclaration(overloads[0], unformed[0].binding, unformed[0].values, &ignored, nullptr, &unformed[0].packs);
    // [temp.expl.spec]/12 with [temp.func.order]: of the primaries it fits, the most specialized.
    struct Order {
        static bool atLeast(const Parser &p, const Type *a, const Type *b) {
            const std::vector<const Type *> &pa = a->params(), &pb = b->params();
            if (pa.size() != pb.size()) return false;
            std::vector<const Type *> binding(pb.size() + pa.size());
            std::string why;
            for (std::size_t i = 0; i < pa.size(); i++)
                if (!p.tmpl_.matchPattern(pb[i], pa[i], &binding, &why)) return false;
            return true;
        }
    };
    for (std::size_t c = 0; c < matches.size(); c++) {
        bool best = true;
        for (std::size_t o = 0; o < matches.size() && best; o++)
            if (o != c && !(Order::atLeast(*this, matches[c].pattern, matches[o].pattern) &&
                            !Order::atLeast(*this, matches[o].pattern, matches[c].pattern)))
                best = false;
        if (!best) continue;
        const Match &m = matches[c];
        const std::size_t before = lookup_.functions_.size();
        instantiate(overloads[m.which], m.binding, m.values, m.args, pos, m.packs, m.made);
        if (lookup_.functions_.size() == before)
            src_.fail(pos, "'" + tmpl_.specializationKey(name, m.args) + "' has already been used further up, "
                           "so specializing it here is too late - the specialization goes before the first use");
        // Read here, where it is written, as the ordinary function it is: no parameter is left to bind, no body
        // waits for the file's end, and nothing is made. Its key is the name its definition declares.
        Specialization &written = tmpl_.specializations_.back();
        written.start = copy;
        written.emitted = true;
        lookup_.functions_.back().used = true;          // a definition the program wrote, emitted as one
        const std::string wasKey = instantiationKey_, wasOf = instantiationOf_, wasDisplay = instantiationDisplay_;
        instantiationKey_ = written.key, instantiationOf_ = written.name, instantiationDisplay_ = written.display;
        const bool wasInline = replayingInline_;
        const std::vector<std::string> wasStack = namespaceStack_;
        namespaceStack_ = namespacePathStack(overloads[m.which].ns);
        replayingInline_ = true;
        at_ = copy;
        topLevel(*current_);
        namespaceStack_ = wasStack;
        replayingInline_ = wasInline;
        instantiationKey_ = wasKey, instantiationOf_ = wasOf, instantiationDisplay_ = wasDisplay;
        at_ = defEnd;
        return true;
    }
    src_.fail(pos, matches.empty() ? "this explicit specialization matches no declaration of the function "
                                     "template '" + name + "'"
                                   : "this explicit specialization fits more than one declaration of '" +
                                     name + "' and none is more specialized than the rest");
    return false;
}

// `template <> struct Box<int> { ... };` - rung 5.6. A class written out for one
// argument list: the tag is `Box<int>` as the template would have made it, so every
// lookup and mangling is the same. **The list is read against the primary's.**
bool Parser::explicitSpecialization() {
    const std::size_t pos = peek().pos;
    expect("<");
    takeClosingAngle();

    if (!peek().is("struct") && !peek().is("class") && !peek().is("union"))
        return functionExplicitSpecialization(pos);
    const Kind kind = peek().is("union") ? Kind::Union : Kind::Struct;
    const bool isClass = peek().is("class");
    at_++;

    // `template <> struct lib::Box<int>`: a namespace qualifier, an inline one's left out or not.
    at_ += namespaceQualifierTokens(0);
    if (peek().kind != TokenKind::Ident)
        src_.fail(peek().pos, "this specialization names no class");
    const std::string name = peek().text;
    auto primary = tmpl_.templates_.find(name);
    if (primary == tmpl_.templates_.end() || !primary->second.isClass)
        src_.fail(peek().pos, "'" + name + "' is not a class template, so "
                              "there is nothing here to specialize");
    at_++;
    if (!peek().is("<"))
        src_.fail(peek().pos, "'" + name + "' is a class template and a "
                              "specialization of it needs its arguments");

    std::vector<const Type *> binding;
    std::vector<long long> values;
    std::vector<TemplateArg> args;
    templateArguments(primary->second, &binding, &values, &args);

    const std::string tag = tmpl_.specializationKey(name, args);
    // **Too late is an error, not a redefinition.** [temp.expl.spec]: a
    // specialization has to be declared before the first use that would instantiate
    // the template, or two different classes have been given one name.
    if (lookup_.findTypedef(tag) != nullptr)
        src_.fail(pos, "'" + tag + "' has already been used further up, so "
                       "specializing it here is too late - the specialization "
                       "goes before the first use");
    // **A base-clause is a body too.**
    if (!peek().is("{") && !peek().is(":") && !peek().is("final"))
        src_.fail(peek().pos, "an explicit specialization is a definition, and "
                              "this one has no body");

    classInstantiationTag_ = tag;
    classInstantiationOf_ = name;
    instantiatingArgs_ = args;
    instantiatingNamespace_ = primary->second.ns;
    const Type *made = structOrUnionSpecifier(kind, isClass);
    classInstantiationTag_.clear();
    classInstantiationOf_.clear();
    instantiatingParams_.clear();
    instantiatingBinding_.clear();
    instantiatingValues_.clear();
    instantiatingArgs_.clear();

    lookup_.declareTypeName(tag, made);
    expect(";");
    return true;
}

// The tokens read without being consumed. skipTemplateArguments is what walks
// the argument list, so the `>>` split has to be put back too.
bool Parser::atOutOfLineSpecial(std::string *what, std::string *nested) {
    if (peek().kind != TokenKind::Ident) return false;
    auto t = tmpl_.templates_.find(peek().text);
    if (t == tmpl_.templates_.end() || !t->second.isClass || !peekAt(1).is("<"))
        return false;

    const std::string name = peek().text;
    const std::size_t resume = at_;
    const std::size_t wasSplit = angleSplit_;
    at_++;
    skipTemplateArguments();

    bool yes = false;
    if (peek().is("::")) {
        std::size_t n = 1;
        // `Tree<T>::It::It(`: the class whose constructor this is may be nested, a name per `::`.
        std::string path, cls = name;
        while (peekAt(n).kind == TokenKind::Ident && peekAt(n + 1).is("::") &&
               (peekAt(n + 2).kind == TokenKind::Ident || peekAt(n + 2).is("~"))) {
            cls = peekAt(n).text;
            path += (path.empty() ? "" : "::") + cls;
            n += 2;
        }
        if (peekAt(n).is("~")) { n++; *what = "destructor"; }
        else                   { *what = "constructor"; }
        if (peekAt(n).kind == TokenKind::Ident && peekAt(n).text == cls &&
            peekAt(n + 1).is("(")) yes = true;
        if (nested != nullptr) *nested = path;
    }
    at_ = resume;
    angleSplit_ = wasSplit;
    return yes;
}

// The argument list, read only far enough to step over it - and stepping over it is
// what proves the `>>` split, since `Box<Box<int>>` cannot be got past any other
// way. A nested list is recognised by its name being a template.
void Parser::skipTemplateArguments() {
    expect("<");
    for (;;) {
        if (peek().kind == TokenKind::End)
            src_.fail(peek().pos, "this template argument list is never closed");
        if (atClosingAngle()) { takeClosingAngle(); return; }
        // A list of its own, a template's or a named cast's: `f<int, static_cast<int>(N)>(2)` ends at the outer `>`.
        const bool cast = peek().is("static_cast") || peek().is("const_cast") || peek().is("reinterpret_cast") || peek().is("dynamic_cast");
        if ((cast || (peek().kind == TokenKind::Ident && isTemplateName(peek().text))) &&
            peekAt(1).is("<")) {
            at_++;
            skipTemplateArguments();
            continue;
        }
        // A parenthesised argument may hold a `>` that closes nothing.
        if (peek().is("(")) {
            int depth = 0;
            do {
                if (peek().kind == TokenKind::End)
                    src_.fail(peek().pos, "this template argument list is "
                                          "never closed");
                if (peek().is("(")) depth++;
                else if (peek().is(")")) depth--;
                at_++;
            } while (depth > 0);
            continue;
        }
        at_++;
    }
}

// Whether template arguments just read folded a value over the read's parameters that no argument keeps: in the nodes made
// after `mark`, dropped with the list, a value-dependent name or the size of a pack not counted for its length.
bool Parser::argumentsOverValues(std::size_t mark) const {
    if (!patternBody_) return false;
    for (std::size_t i = mark + 1; i <= syntaxTree_.size(); i++) {
        const syntax::NodeId id(static_cast<std::uint32_t>(i));
        if ((syntaxTree_.node(id).marks & syntax::ValueDependent) != 0) return true;
        if (syntaxTree_.node(id).kind == syntax::Kind::Sizeof && syntaxTree_.text(id).compare(0, 9, "sizeof...") == 0 && packSized_.count(id.v) == 0) return true;
    }
    return false;
}

// `<int, 3>` at a use, read against the parameter list it is for. A type parameter
// takes a type-id and a non-type one a constant expression, so which is which is
// decided by the template and never by the shape of what is written.
void Parser::templateArguments(const TemplateDecl &decl,
                               std::vector<const Type *> *binding,
                               std::vector<long long> *values,
                               std::vector<TemplateArg> *args,
                               Packs *packs) {
    if (at_ > 0 && !(at_ > 1 && tokens_[at_ - 2].is("::"))) templateNamed_.insert(at_ - 1);
    expect("<");
    const std::size_t argMark = syntaxTree_.size(), argFrom = tokens_[at_ - 1].pos;
    const bool wasInArgs = inTemplateArgs_;
    inTemplateArgs_ = true;
    if (packs != nullptr) packs->assign(decl.params.size(),
                                        std::vector<const Type *>());
    bool deduceRest = false, standsIn = false;
    // **Defaults are replayed with the earlier parameters bound.**
    std::vector<Shadow> undo;
    struct Unbind {
        Parser *p; std::vector<Shadow> *u;
        ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
    } unbind{ this, &undo };

    for (std::size_t i = 0; i < decl.params.size(); i++) {
        const TemplateParam &p = decl.params[i];
        TemplateArg a;

        // If the arguments have run out, the rest must carry defaults - or, for a function template, be left to the
        // call, whose caller deduces them ([temp.arg.explicit]/3, M1, `duration_cast<To>(d)`). A comma is due only
        // before a real argument, so it is consumed here and not at the closing angle.
        bool defaulted = !p.isPack && atClosingAngle();
        if (!decl.isClass && atClosingAngle() && (p.isPack ? i > 0 : p.defBegin == 0 && p.type == nullptr)) {
            deduceRest = true;
            break;
        }
        if (!defaulted && i > 0 && !(p.isPack && atClosingAngle()) && !consume(","))
            src_.fail(peek().pos, "'" + decl.name + "' takes " +
                                  std::to_string(decl.params.size()) +
                                  " template arguments and this gives " +
                                  std::to_string(i));
        if (defaulted) {
            if (p.defBegin == 0)
                src_.fail(peek().pos, "'" + decl.name + "' takes " +
                                      std::to_string(decl.params.size()) +
                                      " template arguments and this gives " +
                                      std::to_string(i));
            // The first default binds every parameter before it, so its tokens
            // can name them; each default binds itself for the next one.
            if (undo.empty())
                for (std::size_t k = 0; k < i; k++) {
                    std::vector<TemplateParam> one(1, decl.params[k]);
                    std::vector<const Type *> ob(1, (*binding)[k]);
                    std::vector<long long> ov(1, (*values)[k]);
                    Packs op(1, std::vector<const Type *>());
                    tmpl_.bindTemplateParameters(one, ob, ov, op, &undo);
                }
            const std::size_t saved = at_;
            at_ = p.defBegin;
            if (p.isTemplate) {
                const TemplateDecl &named = templateTemplateArgument(decl, p);
                a.isType = a.isTemplate = true;
                a.type = named.ttParam >= 0 ? types_.templateParam(named.ttParam) : templateNameTypeOf(named);
                binding->push_back(a.type); values->push_back(0);
            } else if (p.type == nullptr) {
                StorageClass sc; Qualifiers quals;
                const Type *base = specifiers(&sc, &quals);
                Declared d = declarator(base, true);
                binding->push_back(d.type); values->push_back(0);
                a.isType = true; a.type = d.type;
            } else {
                const Type *pt = paramTypeIn(p, *binding);
                const long long v = constantExpression("a default template argument", nullptr, nullptr, pt);
                binding->push_back(pt); values->push_back(v);
                a.isType = false; a.type = pt; a.value = v;
            }
            at_ = saved;
            args->push_back(a);
            std::vector<TemplateParam> one(1, p);
            std::vector<const Type *> ob(1, binding->back());
            std::vector<long long> ov(1, values->back());
            Packs op(1, std::vector<const Type *>());
            tmpl_.bindTemplateParameters(one, ob, ov, op, &undo);
            continue;
        }
        // **A pack takes everything that is left**, including nothing. It is
        // the last parameter by construction, so there is no ambiguity about
        // where it stops: the closing angle stops it.
        if (p.isPack) {
            a.isPack = true;
            a.isType = true;
            // **A non-type pack takes values of its type** - the written one, or T's binding for `T... Vs`.
            a.packIsValue = p.type != nullptr;
            std::size_t expandedAt = 0;      // where a pattern's `Ns...` was written
            if (a.packIsValue) {
                a.type = paramTypeIn(p, *binding);
                if (!a.type->isInteger() && a.type->kind() != Kind::TemplateParam)
                    src_.fail(p.pos, "a non-type template parameter pack of type '" + a.type->describe() +
                                     "' is not supported yet - it must be an integral or enumeration type");
            }
            // **`first` and not `a.pack.empty()`.** An expansion may contribute
            // nothing - `A<R...>` where R is empty is how a recursion ends - so
            // emptiness cannot say whether a comma is due.
            bool first = true;
            while (!atClosingAngle()) {
                if (!first) expect(",");
                first = false;
                // **`R...` - one pack expanded into another's argument list**,
                // which is what makes a recursive variadic class possible: each
                // step passes on all but the head until the empty case stops it.
                if (peek().kind == TokenKind::Ident && peekAt(1).is("...")) {
                    auto pk = packs_.find(peek().text);
                    if (pk != packs_.end()) {
                        const PackBinding &pb = pk->second;
                        if (pb.isValue != a.packIsValue)
                            src_.fail(peek().pos, "'" + peek().text + "' is a pack of " +
                                                  (pb.isValue ? "values" : "types") + " and '" + p.name +
                                                  "' of '" + decl.name + "' takes " +
                                                  (a.packIsValue ? "values" : "types"));
                        packExpanded_.insert(at_);
                        if (a.packIsValue && tokens_[at_ - 1].is("<") && (tokens_[at_ + 2].is(">") || tokens_[at_ + 2].is(">>"))) valueArgs_[at_] = at_ + 2;
                        at_ += 2;
                        // **In a pattern the pack stands for itself**, and the argument is its expansion -
                        // `JXspT_EE`, `JDpT_E` - which deduction binds from the members it is given.
                        if (pb.standsForItself()) {
                            expandedAt = tokens_[at_ - 2].pos;
                            a.expandsParam = static_cast<int>(pb.types[0]->length());
                            a.pack.push_back(pb.types[0]);
                            if (a.packIsValue) a.packValues.push_back(0);
                            continue;
                        }
                        for (std::size_t k = 0; k < pb.types.size(); k++) {
                            a.pack.push_back(pb.types[k]);
                            if (a.packIsValue) a.packValues.push_back(pb.values[k]);
                        }
                        continue;
                    }
                }
                if (a.packIsValue) {
                    // `List<M>` in a signature, M a non-type parameter: the member is a reference to it, `XT0_E`.
                    if (peek().kind == TokenKind::Ident && nonTypePatternParams_.count(peek().text) != 0 &&
                        (peekAt(1).is(",") || peekAt(1).is(">") || peekAt(1).is(">>"))) {
                        a.pack.push_back(types_.templateParam(nonTypePatternParams_[peek().text]));
                        a.packValues.push_back(0);
                        valueArgs_[at_] = at_ + 1;
                        at_++;
                        continue;
                    }
                    if (expandPackValues(a)) continue;
                    if (patternOnly_ && dependentAhead(true)) {     // 3R-d: a member over the parameters kept as its expression
                        const std::size_t from = at_, mark = syntaxTree_.size();
                        const DepExpr *read = valueOperandsAhead() ? depFromSyntax(syn(conditional())) : nullptr;
                        syntaxTree_.kill(mark);
                        if (read == nullptr) at_ = from;
                        DepExpr tree = read != nullptr ? *read : *dependentExpression(true, false);
                        tree.text = depText(from, at_);
                        valueArgs_[from] = at_;
                        a.packExprs.resize(a.pack.size(), nullptr);
                        a.pack.push_back(a.type), a.packValues.push_back(0), a.packExprs.push_back(types_.intern(tree));
                        continue;
                    }
                    const std::size_t argPos = peek().pos, valueFrom = at_;
                    const long long v = constantExpression("a template argument", nullptr, nullptr, a.type);
                    valueArgs_[valueFrom] = at_;
                    tmpl_.checkNonTypeArgument(a.type, v, argPos);
                    a.pack.push_back(a.type);
                    a.packValues.push_back(v);
                    continue;
                }
                StorageClass sc;
                Qualifiers quals;
                const Type *base = specifiers(&sc, &quals);
                Declared d = declarator(base, true);
                if (!d.name.empty())
                    src_.fail(d.pos, "a template argument is a type here, and "
                                     "this names something");
                a.pack.push_back(d.type);
            }
            // `List<Ns..., 4>` in a signature is `JXspT_ELi4EE`: an expansion beside other arguments, not spelled here; a read spells nothing.
            if (a.expandsParam >= 0 && a.pack.size() != 1 && !patternUses_)
                src_.fail(expandedAt, "a parameter pack expanded beside other arguments in a template's "
                                      "signature, '" + decl.name + "<" + p.name + "..., ...>', is not "
                                      "supported yet - the expansion alone is");
            binding->push_back(nullptr);
            values->push_back(0);
            if (packs != nullptr) { (*packs)[i] = a.pack; (*packs)[i].values = a.packValues; }
            args->push_back(a);
            break;
        }
        // **A template's name, for a template template parameter** - a pattern's `Holder<C, T>`
        // records the parameter itself, as a type argument naming T does.
        if (p.isTemplate) {
            const TemplateDecl &named = templateTemplateArgument(decl, p);
            a.isType = a.isTemplate = true;
            a.type = named.ttParam >= 0 ? types_.templateParam(named.ttParam) : templateNameTypeOf(named);
            binding->push_back(a.type);
            values->push_back(0);
            args->push_back(a);
            continue;
        }
        if (p.type == nullptr) {
            StorageClass sc;
            Qualifiers quals;
            const Type *base = specifiers(&sc, &quals);
            Declared d = declarator(base, true);
            if (!d.name.empty())
                src_.fail(d.pos, "a template argument is a type here, and this "
                                 "names something");
            binding->push_back(d.type);
            values->push_back(0);
            a.isType = true;
            a.type = d.type;
        } else {
            const std::size_t valueFrom = at_;
            const Type *pt = paramTypeIn(p, *binding);
            if (!pt->isInteger() && pt->kind() != Kind::TemplateParam)
                src_.fail(p.pos, "a non-type template parameter of type '" +
                                 pt->describe() + "' is not supported yet - "
                                 "it must be an integer type");
            // **`V<N>` while a signature is read for deduction**: a bare name
            // that is a pattern non-type parameter is a reference to it, not a
            // value to fold. Anything else is an ordinary constant expression.
            if (peek().kind == TokenKind::Ident &&
                nonTypePatternParams_.count(peek().text) != 0 &&
                (peekAt(1).is(",") || peekAt(1).is(">") || peekAt(1).is(">>"))) {
                a.isType = false;
                a.isParam = true;
                a.paramIndex = nonTypePatternParams_[peek().text];
                a.type = pt;
                binding->push_back(pt);
                values->push_back(0);
                at_++;
            } else if (patternOnly_ && dependentAhead(true)) {
                // **An argument that is an expression of the parameters** - `sizeof(T) == 4`,
                // `N + M` - is kept as the tree the Itanium name spells, `X...E`, and folds nothing.
                const std::size_t from = at_, mark = syntaxTree_.size();
                const DepExpr *read = valueOperandsAhead() ? depFromSyntax(syn(conditional())) : nullptr;     // 4g: the parser's path
                syntaxTree_.kill(mark);
                if (read == nullptr) at_ = from;
                DepExpr tree = read != nullptr ? *read : *dependentExpression(true, false);
                tree.text = depText(from, at_);
                a.isType = false;
                a.type = pt;
                a.dependentValue = true;
                a.expr = types_.intern(tree);
                binding->push_back(pt);
                values->push_back(0);
            } else {
                const std::size_t argPos = peek().pos;
                bool namesParam = false;
                if (patternOnly_)
                    for (std::size_t k = 0, depth = 0; peekAt(k).kind != TokenKind::End; k++) {
                        const Token &t = peekAt(k);
                        if (t.is("(") || t.is("[")) depth++;
                        else if ((t.is(")") || t.is("]")) && depth > 0) depth--;
                        else if (depth == 0 && (t.is(",") || t.is(">") || t.is(">>"))) break;
                        else if (t.kind == TokenKind::Ident &&
                                 (nonTypePatternParams_.count(t.text) != 0 || boundTypeParams_.count(t.text) != 0))
                            namesParam = true;
                    }
                syntax::NodeId read;
                const long long v = constantExpression("a template argument", nullptr, decl.isClass || keepingList_ ? &read : nullptr, pt);
                const DepExpr *const kept = decl.isClass || keepingList_ ? argumentKept(read, pt) : nullptr;     // cx-m87o: `Tag<k>`
                if (kept == nullptr) tmpl_.checkNonTypeArgument(pt, v, argPos);
                standsIn = standsIn || (kept == nullptr && (valueWaits(read) || foldedInRead(read)));
                binding->push_back(pt);
                values->push_back(kept != nullptr ? 0 : v);
                a.isType = false;
                a.type = pt;
                a.value = values->back();
                a.expr = kept;
                a.dependentValue = namesParam || kept != nullptr;
            }
            valueArgs_[valueFrom] = at_;
        }
        args->push_back(a);
    }
    if (!atClosingAngle())
        src_.fail(peek().pos, "'" + decl.name + "' takes " +
                              std::to_string(decl.params.size()) +
                              " template arguments and this gives more");
    // A pack took the rest of the list: a pack after it is empty, and anything else is left to deduction.
    while (!deduceRest && binding->size() < decl.params.size() && decl.params[binding->size()].isPack) {
        TemplateArg empty;
        empty.isPack = true;
        empty.packIsValue = decl.params[binding->size()].type != nullptr;
        if (empty.packIsValue) empty.type = paramTypeIn(decl.params[binding->size()], *binding);
        binding->push_back(nullptr);
        values->push_back(0);
        args->push_back(empty);
    }
    if (!deduceRest && binding->size() < decl.params.size())
        src_.fail(peek().pos, "'" + decl.name + "' has a parameter after the pack '" +
                              decl.params[binding->size() - 1].name + "', and deducing it from the "
                              "call once the pack's arguments are written is not supported yet");
    if (standsIn) tmpl_.standInId(*args);
    takeClosingAngle();
    inTemplateArgs_ = wasInArgs;
    if (argumentsOverValues(argMark)) noteValueUse(ValueFolded);
    // The arguments are types and folded constants: their syntax is no part of the expression or declaration around them.
    syntaxTree_.drop(argMark, argFrom, tokens_[at_ - 1].pos);
}

// The specialization these arguments ask for, made if it is new. **The two ABIs are
// handed two different things**: Itanium the pattern, since its name spells `T_`,
// and Microsoft the substituted signature. So the declaration is read twice.
const Parser::Signature &
Parser::instantiate(const TemplateDecl &decl,
                    const std::vector<const Type *> &binding,
                    const std::vector<long long> &values,
                    const std::vector<TemplateArg> &args, std::size_t pos,
                    const Packs &packs, const Type *formed, const char *asker) {
    if (!decl.defined)
        src_.fail(pos, "'" + decl.name + "' is declared but never defined, so "
                       "there is nothing to instantiate");
    // A pattern's body instantiates nothing over its own parameters: that callee is substitution's to bind (M8.2).
    for (std::size_t i = 0; patternBody_ && i < binding.size(); i++)
        if (binding[i] != nullptr && dependentType(binding[i]))
            throw SubstitutionFailure("a call with a dependent argument, which would instantiate its callee");

    const bool own = !dependentArgs(args);     // a read's `f<N>` is bound to N's stand-in value, which its key alone tells from it
    if (formed == nullptr && own)
        if (const Signature *had = tmpl_.signatureKnown(decl, binding, values, packs, pos, asker)) return *had;
    std::string name;     // 4e: `formed` stands for the read, with what it leaves - the pattern's defaults (if any) and bare `noexcept`
    if (formed == nullptr) tmpl_.readsAgain(std::string("a function template's signature, formed from its tokens, for ") + asker);
    const Type *fn = formed != nullptr ? formed : readTemplateDeclaration(decl, binding, values, &name, nullptr, &packs);
    if (formed != nullptr) { if (!decl.patternDefaults.empty()) pendingDefaults_ = decl.patternDefaults; patternNoexcept_ = decl.patternNoexcept; }
    if (formed != nullptr) tmpl_.writtenFormed(decl, formed, binding);
    // The list just read left its own, none for `()`; a formed one has its pattern's, not what an earlier list left.
    const std::vector<std::size_t> defaults = formed != nullptr ? decl.patternDefaults : pendingDefaults_;

    // **Two function-template overloads can share a name and arguments and differ only in
    // signature** - operator*(V<N>, double) and operator*(double, V<N>) both key operator*<3>
    // without the parameter types, so the second was deduped to the first and the wrong one called.
    const std::string display = tmpl_.specializationKey(decl.name, args);
    std::string key = display;
    for (std::size_t i = 0; i < fn->params().size(); i++)
        key += "#" + fn->params()[i]->describe();
    // And which template: two differing only in `decltype(...)` returns were one key, the first.
    key += "@" + std::to_string(decl.afterParams);

    if (own) tmpl_.signatureMade(decl, binding, values, packs, key);     // found by it only while the specialization below stands
    if (const std::vector<std::size_t> *had = lookup_.overloadsOf(key)) {
        const std::size_t first = (*had)[0];
        tmpl_.asked(key, pos);
        return lookup_.functions_[first];
    }

    // **The pattern the Itanium name is spelled from** is the declaration's read (templatedName), the
    // one that wrote `decl.signature`: every parameter a reference to itself, not read again here.
    const Type *patternFn = decl.pattern;
    if (patternFn == nullptr) src_.fail(pos, "'" + decl.name + "' has no pattern signature kept at its declaration");

    // A `static` template has internal linkage, which Itanium writes as an L: `_ZL5near1...`.
    bool internal = false;
    for (std::size_t i = decl.afterParams; i < tokens_.size() && !tokens_[i].is("(") &&
                                            tokens_[i].text != decl.name; i++)
        internal = internal || tokens_[i].is("static");
    std::string symbol, why;
    const bool ok = target_.microsoftNames()
        ? microsoftTemplateFunctionName(decl.ns + decl.name, linkage_.manglingType(fn), args, &symbol, &why)
        : itaniumTemplateFunctionName(decl.ns + decl.name, patternFn, args, internal,
                                      &symbol, &why);
    if (!ok)
        src_.fail(pos, "'" + key + "' cannot be given a name the linker can "
                       "hold: " + why);

    Specialization sp;
    sp.key = key;
    sp.name = decl.name;
    sp.display = decl.ns + display;
    sp.params = decl.params;
    sp.packs = packs;
    sp.symbol = symbol;
    sp.fn = fn;
    sp.binding = binding;
    sp.values = values;
    sp.start = decl.afterParams;
    sp.pos = pos;
    sp.depth = instantiationDepth_ + 1;
    tmpl_.refuseInstantiationDepth(decl.name, sp.depth, pos);
    tmpl_.specializations_.push_back(sp);
    tmpl_.noteMade(key, tmpl_.seatLog_.size());

    // **Under two keys, on purpose.** "twice<int>" is what the replayed definition
    // declares and what a repeat of the same arguments finds; "twice" is what
    // overload resolution must see, a specialization competing with the ordinary.
    const std::size_t at = lookup_.functions_.size();
    lookup_.functionIndex_[key].push_back(at);
    lookup_.functionIndex_[decl.name].push_back(at);
    // And under the template's namespace, where that namespace's ordinary functions of the name
    // are: a template and a non-template there compete as one set, and the non-template wins a tie.
    // Where that namespace is inline, under the enclosing one's as well - `lib::twice(1)`.
    if (!decl.ns.empty()) lookup_.functionIndex_[decl.ns + decl.name].push_back(at);
    else lookup_.functionIndex_["::" + decl.name].push_back(at);   // the global namespace's own
    {
        const std::vector<std::string> alts = lookup_.inlineAliasPrefixes(decl.ns);
        for (std::size_t a = 0; a < alts.size(); a++) lookup_.functionIndex_[alts[a] + decl.name].push_back(at);
    }
    lookup_.functions_.push_back(Signature{ display, symbol, fn->returns(), fn->params(),
                                    fn->isVariadicFn(), false, pos, false,
                                    std::string(), false, Access::Public });
    lookup_.functions_.back().fromTemplate = true;
    specializationOf_[symbol] = friendTemplateKey(decl.ns, decl.name, decl.params, decl.afterParams);
    lookup_.functions_.back().pattern = patternFn;
    lookup_.functions_.back().isNoexcept = patternNoexcept_;   // the pattern's bare `noexcept`, read above (1.27)
    // **The defaults the pattern's parameter list just read.**
    if (!defaults.empty()) {
        defaultArgs_[symbol] = defaults;
        defaultArgNamespace_[symbol] = namespacePathStack(decl.ns);     // [dcl.fct.default]/5: the declaration's, not the call's
    }
    return lookup_.functions_.back();
}

std::string Parser::listedSpecialization(const TemplateDecl &decl, const std::vector<const Type *> &binding, const std::vector<long long> &values,
                                         const std::vector<TemplateArg> &args, std::size_t pos, const Packs &packs, const char *asker, bool words) {
    std::string failed, who = asker;
    const Type *formed = nullptr;
    if (!words && !dependentArgs(args)) {
        formed = tmpl_.calledSignature(decl, binding, values, packs, pos, &failed);
        if (!tmpl_.calledWhy_.empty()) who += ": " + tmpl_.calledWhy_;
    } else if (!words) {
        who += ": an argument over a pattern's own parameters";
    }
    if (!tmpl_.checkBodies_ || words) {
        if (!failed.empty()) throw SubstitutionFailure(failed);     // [temp.deduct]/8, in the caller's trial
        return instantiate(decl, binding, values, args, pos, packs, formed, who.c_str()).symbol;
    }
    try {
        const Signature read = instantiate(decl, binding, values, args, pos, packs, nullptr, who.c_str());
        tmpl_.calledHeld(decl, formed, failed, &read, std::string());
        return read.symbol;
    } catch (const SubstitutionFailure &f) {
        tmpl_.calledHeld(decl, formed, failed, nullptr, f.why);
        throw;
    }
}

// **The initialiser is read twice: once to learn its type, once to build it.** The
// tokens are put back in between, so the ordinary declaration path sees exactly
// what it would have seen with the type written out.
const Type *Parser::deduceAuto(const Type *declared, const std::string &name,
                               std::size_t pos) {
    // `auto x{...}` has an initialiser and is refused for the reason below,
    // not for having none - the braces are what cannot be deduced from,
    // however they were introduced.
    const bool paren = peek().is("(") && atParenInitialiser();
    if (!peek().is("=") && !peek().is("{") && !paren)
        src_.fail(pos, "'" + name + "' is declared 'auto' and has no "
                       "initialiser, so there is nothing to deduce its type "
                       "from");
    // [dcl.spec.auto]/3: in scope there, it has no type until the initialiser gives one.
    if (initialiserNames(name))
        src_.fail(pos, "'" + name + "' is declared 'auto' and names itself in its "
                       "own initialiser - its type is what that initialiser "
                       "decides, so there is none to use");

    const std::size_t resume = at_;
    if (paren) at_++;
    else if (!consume("=") && peek().is("{"))
        src_.fail(peek().pos, "'auto " + name + "{...}' deduces 'std::initializer_list' by "
                              "C++11's words and the element's type by N3922's, which "
                              "compilers apply to C++11 - not supported yet; write '= {...}' "
                              "for the list, or '= ...' for the one value");
    if (peek().is("{")) {
        const Type *il = deduceBracedAuto(name, pos);
        at_ = resume;
        if (declared->kind() != Kind::Deduced &&
            !(declared->unqualified() != declared && declared->unqualified()->kind() == Kind::Deduced))
            src_.fail(pos, "'" + name + "' is declared '" + declared->describe() + "' from a braced "
                           "list - only 'auto' and 'const auto' deduce one here, a reference or a "
                           "pointer to the list is not supported yet");
        return tmpl_.deduceAutoFrom(declared, il, name, pos);
    }
    // **Read for its type and rewound**, so this reading built nothing: the
    // real one happens below, from the same tokens.
    const Type *from = nullptr;
    {
        Discarded held(this);
        ExprPtr init = assign();
        from = tmpl_.deductionArgType(*init);
        // the read's int, another integer under a binding; a closure's type is its own whatever its body names
        const bool closure = from != nullptr && from->isStructOrUnion() && closureConstants_.count(from->tag()) != 0;
        if (patternBody_ && !closure && namesUnnamedEnum(resume)) standInLost_ = true;
    }
    at_ = resume;

    return tmpl_.deduceAutoFrom(declared, from, name, pos);
}

// **What a parameter sees of an argument.** [temp.deduct.call]: an array becomes a
// pointer to its first element, a function a pointer to itself, and the top-level
// qualifier goes - which is also just what passing something does.
const Type *Parser::decayedArgument(const Type *a) const {
    if (a->isReference()) a = a->referent();
    if (a->isArray()) return types_.pointerTo(a->pointee());
    if (a->isFunction()) return types_.pointerTo(a);
    return a->unqualified();
}

// Bit 1 const, bit 2 `&`, bit 4 `&&`; a pack is a known pack name, so nothing else is read as one.
std::size_t Parser::packDeclarator(int *wrap, std::size_t *nameAt) const {
    std::size_t k = 0;
    *wrap = 0;
    if (peekAt(k).is("const")) { *wrap |= 1; k++; }
    if (peekAt(k).kind != TokenKind::Ident || packs_.count(peekAt(k).text) == 0) return 0;
    *nameAt = k++;
    if (peekAt(k).is("&")) { *wrap |= 2; k++; }
    else if (peekAt(k).is("&&")) { *wrap |= 4; k++; }
    if (!peekAt(k).is("...")) return 0;
    return k + 1;
}

// One member as its parameter is written - `A &&` with A bound to `int &` collapses to `int &`.
const Type *Parser::wrapPackMember(const Type *m, int wrap) {
    if ((wrap & 1) && !m->isReference()) m = types_.withConst(m);
    if (wrap & 2) return types_.referenceTo(m->isReference() ? m->referent() : m);
    if (wrap & 4) return m->isReference() ? m : types_.rvalueReferenceTo(m);
    return m;
}

// [temp.variadic]/5: a pattern followed by `...` is one argument per member. Where the pattern ends -
// past its `...`, which the next `,`, `)`, `]`, `}` or (with `angle`) `>` at depth 0 must follow - and
// how many members the packs it names have, which must agree; 0 where the tokens are not that.
std::size_t Parser::packPatternEnd(bool angle, std::size_t *members) const {
    std::size_t end = at_;
    // Each bracket open, true for an angle: a `>` closes the angle open innermost and is an operator inside
    // parentheses ([temp.names]/3), a `>>` closes up to two, and a `)` leaves behind any angle it holds.
    std::vector<bool> open;
    for (; end < tokens_.size() && tokens_[end].kind != TokenKind::End; end++) {
        const Token &t = tokens_[end];
        if (t.is("(") || t.is("[") || t.is("{")) open.push_back(false);
        else if (t.is(")") || t.is("]") || t.is("}")) {
            while (!open.empty() && open.back()) open.pop_back();
            if (open.empty()) break;
            open.pop_back();
        } else if (t.is("<") && end > at_ &&
                 (isTemplateName(tokens_[end - 1].text) || tokens_[end - 1].text.find("_cast") != std::string::npos))
            open.push_back(true);
        else if ((t.is(">") || t.is(">>")) && !open.empty()) {
            for (int closes = t.is(">>") ? 2 : 1; closes > 0 && !open.empty() && open.back(); closes--) open.pop_back();
        } else if ((t.is(">") || t.is(">>")) && angle) break;
        else if (t.is(",") && open.empty()) break;
    }
    if (end < at_ + 2 || !tokens_[end - 1].is("...")) return 0;
    *members = 0;
    bool any = false;
    for (std::size_t i = at_; i + 1 < end; i++) {
        auto pk = tokens_[i].kind == TokenKind::Ident ? packs_.find(tokens_[i].text) : packs_.end();
        if (pk == packs_.end()) continue;
        if (any && pk->second.types.size() != *members)
            src_.fail(tokens_[end - 1].pos, "the packs expanded by this '...' have different lengths");
        *members = pk->second.types.size();
        any = true;
    }
    return any ? end : 0;
}

// The pattern's tokens [from, end - 1) copied to the end of the stream - as a lambda's body is - with
// the function parameter pack renamed to `a$m` and every other pack bound to its m-th member, a type
// as a type name and a value as an enumerator; at_ is left at the copy, which ends in an End token.
void Parser::bindPatternMember(std::size_t from, std::size_t end, std::size_t m, std::vector<Shadow> *undo) {
    std::vector<TemplateParam> bound;
    std::vector<const Type *> types;
    std::vector<long long> values;
    const std::size_t copy = tokens_.size();
    for (std::size_t i = from; i + 1 < end; i++) {
        Token t = tokens_[i];
        auto pk = t.kind == TokenKind::Ident ? packs_.find(t.text) : packs_.end();
        if (pk != packs_.end()) {
            const PackBinding &pb = pk->second;
            if (pb.isValue && m < pb.types.size() && pb.types[m]->kind() == Kind::TemplateParam) noteValueUse(ValueExpanded);
            // **In a pattern the pack stands for itself** and has no m-th member to bind: a pattern over
            // it in a signature is what Itanium spells `XspmlT_Li2EE`, which is not written here. A read
            // reads the pattern once, the pack's name there its own parameter, no longer a pack.
            if (pb.standsForItself() && !patternBody_)
                src_.fail(t.pos, "a pattern over the parameter pack '" + t.text + "' in a template's "
                                 "signature is not supported yet - '" + t.text + "...' alone is");
            if (pb.standsForItself()) {
                Shadow s;
                s.name = t.text; s.isPack = true; s.had = true; s.hadPack = pb;
                undo->push_back(s);
                TemplateParam p;
                p.name = t.text;
                if (pb.isValue) p.type = pb.valueType;
                bound.push_back(p);
                types.push_back(pb.types[0]);
                values.push_back(0);
                packs_.erase(pk);
            } else if (m < pb.names.size() && pb.names[m] == t.text + "$" + std::to_string(m)) {
                t.text = pb.names[m];
            } else {
                TemplateParam p;
                p.name = t.text;
                if (pb.isValue) p.type = pb.valueType;
                bound.push_back(p);
                // A value pack's member in a read for its length (readArity) stands for itself, its value its index.
                const bool standIn = pb.isValue && m < pb.types.size() && TypeTable::isPackMember(pb.types[m]);
                types.push_back(pb.isValue && !standIn ? pb.valueType : pb.types[m]);
                values.push_back(pb.isValue ? pb.values[m] : 0);
            }
        }
        tokens_.push_back(t);
    }
    Token stop;
    stop.kind = TokenKind::End;
    tokens_.push_back(stop);
    tmpl_.bindTemplateParameters(bound, types, values, Packs(bound.size()), undo);
    at_ = copy;
}

// Whether the member just bound is a read's whole pack, standing for itself: the pattern read once is then
// none, one or many, so it is as dependent as `f(xs)...` and the instantiation resolves what it is given to.
bool Parser::countUnknown(const std::vector<Shadow> &bound) const {
    for (const Shadow &s : bound) if (s.isPack && s.hadPack.standsForItself()) return true;
    return false;
}

// `f(g(a)...)`, `std::forward<A>(a)...`, `f(Ns...)`, `f((Ns * 2)...)`: one argument per member.
bool Parser::expandPackPattern(std::vector<ExprPtr> &args) {
    std::size_t members = 0;
    const std::size_t end = packPatternEnd(false, &members);
    if (end == 0) return false;
    const std::size_t from = at_;
    for (std::size_t m = 0; m < members; m++) {
        std::vector<Shadow> undo;
        struct Unbind {
            Parser *p; std::vector<Shadow> *u;
            ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
        } unbind{ this, &undo };
        const std::size_t mark = syntaxTree_.size();
        bindPatternMember(from, end, m, &undo);
        args.push_back(assign());
        syntaxTree_.markMember(mark, m);
        if (peek().kind != TokenKind::End)
            src_.fail(peek().pos, "this pack expansion's pattern is not one expression");
        if (countUnknown(undo)) args.back()->setType(dependentResult());
    }
    at_ = end;
    return true;
}

// `{ 0, Ns... }`, `{ (Ns * 2)... }`: one element per member, each read as an initialiser.
bool Parser::expandPackInitialiser(std::vector<Init> &items) {
    std::size_t members = 0;
    const std::size_t end = packPatternEnd(false, &members);
    if (end == 0) return false;
    const std::size_t from = at_;
    for (std::size_t m = 0; m < members; m++) {
        std::vector<Shadow> undo;
        struct Unbind {
            Parser *p; std::vector<Shadow> *u;
            ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
        } unbind{ this, &undo };
        const std::size_t mark = syntaxTree_.size();
        bindPatternMember(from, end, m, &undo);
        items.push_back(parseInitialiser());
        syntaxTree_.markMember(mark, m);
        if (peek().kind != TokenKind::End)
            src_.fail(peek().pos, "this pack expansion's pattern is not one initialiser");
        if (items.back().value != nullptr && countUnknown(undo)) items.back().value->setType(dependentResult());
    }
    at_ = end;
    return true;
}

// `List<(Ns * 2)...>`: one value per member, each a constant expression of the element type.
bool Parser::expandPackValues(TemplateArg &a) {
    std::size_t members = 0;
    const std::size_t end = packPatternEnd(true, &members);
    if (end == 0) return false;
    const std::size_t from = at_;
    for (std::size_t m = 0; m < members; m++) {
        std::vector<Shadow> undo;
        struct Unbind {
            Parser *p; std::vector<Shadow> *u;
            ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
        } unbind{ this, &undo };
        bindPatternMember(from, end, m, &undo);
        const std::size_t argPos = peek().pos;
        // A value pack's member in a read for its length: kept as its expression, which the binding folds (Templates::argUnder).
        bool standIn = false;
        for (const Shadow &s : undo) standIn = standIn || (s.isParamRef && packMemberNamed(s.name));
        if (standIn) {
            const std::size_t first = at_;
            DepExpr tree = *dependentExpression(true, false);
            tree.text = depText(first, at_);
            if (peek().kind != TokenKind::End)
                src_.fail(peek().pos, "this pack expansion's pattern is not one expression");
            a.packExprs.resize(a.pack.size(), nullptr);
            a.pack.push_back(a.type), a.packValues.push_back(0), a.packExprs.push_back(types_.intern(tree));
            continue;
        }
        const long long v = constantExpression("a template argument", nullptr, nullptr, a.type);
        if (peek().kind != TokenKind::End)
            src_.fail(peek().pos, "this pack expansion's pattern is not one expression");
        tmpl_.checkNonTypeArgument(a.type, v, argPos);
        a.pack.push_back(a.type);
        a.packValues.push_back(v);
    }
    at_ = end;
    return true;
}

static const char *const defaultInClass ="read inside a class or a pattern, its parameters numbered apart";

// R2, slice 4b: type default `p`, just skipped, read once as a pattern - in its template's scope, the earlier parameters (4c:
// values and templates too) standing for themselves, in a layer of its own; null with `p.defUnread` the reason where it is not.
const Type *Parser::typeDefaultRead(const std::vector<TemplateParam> &earlier, TemplateParam &p, bool makesNothing) {
    for (std::size_t k = 0; k < earlier.size() && p.defUnread == nullptr; k++)
        if (earlier[k].isPack) p.defUnread = "a pack before it";
    if (!makesNothing) p.defUnread = "a template-id naming no parameter before it, made where the replay makes it";
    bool made = false;     // a class made from a template, read or replayed: memberDefaultsRead's; a plain class's member template numbers its own from 0
    for (std::size_t k = 0; k < classStack_.size(); k++)
        if (classStack_[k] == nullptr || !classStack_[k]->unqualified()->templateName().empty() || dependentType(classStack_[k])) made = true;
    if (p.defUnread == nullptr && (made || patternOnly_)) p.defUnread = defaultInClass;
    if (p.defUnread != nullptr) return nullptr;
    return defaultReadAs(earlier, p, false, nullptr);
}

// R5: member template `mt`'s type defaults, refused inside the class alone, read once its own parameters stand as `self` does -
// after the class's in a class read (templateUnder substitutes the class layer); a concrete class's replay leaves them to it (m8r5e24).
void Parser::memberDefaultsRead(TemplateDecl &mt, const std::vector<const Type *> &self) {
    if (!tmpl_.substitute_ || !mt.layered) return;
    for (std::size_t i = 0; i < mt.params.size(); i++) {
        TemplateParam &p = mt.params[i];
        if (p.defUnread != defaultInClass || p.type != nullptr || p.isTemplate || p.isPack) continue;
        p.defUnread = nullptr;
        const std::vector<TemplateParam> earlier(mt.params.begin(), mt.params.begin() + static_cast<std::ptrdiff_t>(i));
        p.defPattern = defaultReadAs(earlier, p, false, nullptr, &self);
    }
}

// The read both slices share, at the default in its template's scope, the parameters before it bound to themselves in a layer of
// its own, inside a Trial: a type, or with `value` a value's (`p.type`; into `p` a tree over `names`, else a constant); null where
// it refused or stopped short, `p.defUnread` saying which. `self`: the stand-ins in place of 0, 1, ... (memberDefaultsRead).
const Type *Parser::defaultReadAs(const std::vector<TemplateParam> &earlier, TemplateParam &p, bool names, long long *value,
                                  const std::vector<const Type *> *self, bool typed) {
    std::vector<const Type *> stand;
    for (std::size_t k = 0; k < earlier.size(); k++) stand.push_back(self != nullptr ? (*self)[k] : types_.templateParam(static_cast<int>(k)));
    sema::Lookup::Layer layer = lookup_.pushLayer();
    const sema::Templates::DoorAt reading(&tmpl_, "read");
    const KeepCallArgs keepArgs(this);
    const std::vector<const Type *> classes = classStack_;
    const Type *got = nullptr;
    try {
        Trial trial(this);       // `at_` back past the default, and the pattern mode with it
        std::vector<Shadow> undo;
        struct Unbind {
            Parser *p; std::vector<Shadow> *u;
            ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
        } unbind{ this, &undo };
        tmpl_.bindTemplateParameters(earlier, stand, std::vector<long long>(earlier.size(), 0), Packs(earlier.size()), &undo);
        struct InArgs {
            bool &f; bool was;
            ~InArgs() { f = was; }
        } inArgs{ inTemplateArgs_, inTemplateArgs_ }, inDefault{ defaultRead_, defaultRead_ };
        inTemplateArgs_ = patternOnly_ = defaultRead_ = true;
        at_ = p.defBegin;
        if (value == nullptr) {
            StorageClass sc;
            Qualifiers quals;
            const Type *base = specifiers(&sc, &quals);
            got = declarator(base, true).type;
        } else if (names) {
            const std::size_t from = at_;
            const DepExpr *read = typed ? dependentExpression(false, false) : depFromSyntax(syn(conditional()));     // slice 4g: read once, by the parser's own path; typed: dataInitRead's
            DepExpr e = read != nullptr ? *read : DepExpr();
            e.text = depText(from, at_);
            if (read != nullptr) p.defExpr = types_.intern(e), got = p.type;
            else p.defUnread = "a value past the literals, parameters and operators depFromSyntax carries";
        } else {
            *value = constantExpression("a default template argument", nullptr, nullptr, p.type), got = p.type;
        }
        if (at_ != p.defEnd) got = nullptr, p.defUnread = "the read stopped short of the default's end";
    } catch (const SubstitutionFailure &) {
        got = nullptr, p.defUnread = "the declaration's read refused it";
    }
    classStack_ = classes;     // R5: a refused read leaves a null class in the stack's slot, which Trial only resizes (chrono:61)
    lookup_.popLayer(layer);
    return got;
}

// Whether class `cls` declares a member `name` itself, or with `bases` one of its bases does.
bool Parser::declaresMember(const Type *cls, const std::string &name, bool bases) const {
    const std::string key = cls->tag() + "::" + name;
    bool declared = lookup_.hasEnumNamed(key) || lookup_.hasTypeNamed(key) || lookup_.hasFunctionNamed(key) || tmpl_.memberTemplates_.count(key) != 0;
    for (const Member &m : cls->members()) declared = declared || (m.name == name && m.declaredIn == nullptr);
    for (const Type::StaticMember &m : cls->staticMembers()) declared = declared || m.name == name;
    for (const Type::BaseSpec &b : cls->bases()) declared = declared || (bases && declaresMember(b.type->unqualified(), name, true));
    return declared;
}

// [temp.local]/7, [basic.lookup.unqual]/8: past the declarator-id, a member of `cls` or of a class around it, up to the
// template's, hides a parameter of its name; and /8, a member of a base of the template's class, where the base is not dependent.
void Parser::hideOutside(const Type *cls) {
    const Type *last = cls;
    while (last != nullptr && last->tag() != outsideOf_) last = last->enclosing();
    if (last == nullptr) return;
    std::vector<Shadow> kept, hidden;
    for (const Shadow &s : outsideBound_->undo) {
        bool declared = false;
        for (const Type *c = cls; c != nullptr && !declared; c = c->tag() == outsideOf_ ? nullptr : c->enclosing())
            declared = declaresMember(c, s.name, false);
        for (const Type *b : outsideBases_) declared = declared || declaresMember(b, s.name, true);
        (declared ? hidden : kept).push_back(s);
    }
    tmpl_.unbindTemplateParameters(hidden);
    outsideBound_->undo.swap(kept);
    outsideBound_ = nullptr;
}

// cx-m86q: an out-of-line static data definition's `= v` in [from, end), or cx-m87e its `= { v, ... }`, each v read once by the
// default's path when it is literals, the template's parameters, `T(v)`, `sizeof(T)` and arithmetic alone, or a plain name,
// kept as written for the made class's own constant (Templates::dataFold); else none is kept.
void Parser::dataInitRead(const std::vector<TemplateParam> &params, std::size_t from, std::size_t end, TemplateDecl::OutOfLine *o) {
    std::size_t eq = from;
    while (eq < end && !tokens_[eq].is("=")) eq++;
    if (eq + 2 >= end || !tokens_[end - 1].is(";")) return;
    std::size_t str = eq + 1;
    while (tokens_[str].kind == TokenKind::Str && tokens_[str].udSuffix.empty() && !tokens_[str].wide && tokens_[str].prefix == 0) str++;
    if (str == end - 1) {
        o->text.assign(tokens_.begin() + static_cast<std::ptrdiff_t>(eq + 1), tokens_.begin() + static_cast<std::ptrdiff_t>(str));
        return;
    }
    const bool braced = tokens_[eq + 1].is("{") && tokens_[end - 2].is("}");
    const std::size_t first = eq + (braced ? 2 : 1), last = end - (braced ? 2 : 1);
    std::map<std::string, TemplateDecl::OutOfLine::Outside> outside;
    std::vector<std::pair<std::size_t, std::size_t> > values;     // each value's tokens: up to a comma of its list's own, or the end
    std::string shape;
    std::vector<std::vector<Token> > texts;
    std::size_t from1 = first;     // where the value being read begins
    bool listed = false;     // an inner list or a string among them
    const auto value = [&](std::size_t upTo) { if (from1 < upTo) values.push_back(std::make_pair(from1, upTo)), shape += 'v'; };
    int depth = 0;
    for (std::size_t k = first; k < last; k++) {
        const Token &t = tokens_[k];
        const bool whole = braced && depth == 0 && from1 == k;     // an item begins here, or one that is no expression ended
        const bool ended = k > first && (tokens_[k - 1].is("}") || tokens_[k - 1].kind == TokenKind::Str);
        if (t.is("{") || (t.kind == TokenKind::Str && whole)) {     // cx-m87ck
            if (!whole || ended) return;
            listed = true;
            if (t.is("{")) { shape += '{', from1 = k + 1; continue; }
            std::vector<Token> pieces;
            for (; k < last && tokens_[k].kind == TokenKind::Str && tokens_[k].udSuffix.empty() && !tokens_[k].wide && tokens_[k].prefix == 0; k++) pieces.push_back(tokens_[k]);
            if (pieces.empty() || (k < last && !tokens_[k].is(",") && !tokens_[k].is("}"))) return;
            texts.push_back(pieces), shape += 's', from1 = k--;
            continue;
        }
        if (t.is("}") && braced && depth == 0) {
            value(k), shape += '}', from1 = k + 1;
            continue;
        }
        if (whole && ended && !t.is(",")) return;
        if (t.is("::") || (t.kind == TokenKind::Ident && tokens_[k + 1].is("::"))) {     // cx-m87ag: `B::k`, no type's name (dataQualified)
            const bool rooted = t.is("::");
            std::size_t j = rooted ? k + 1 : k;
            std::string spelled = tokens_[j].text;
            for (std::size_t i = 0; i < params.size(); i++) if (!rooted && params[i].name == spelled) return;
            for (; tokens_[j].kind == TokenKind::Ident && tokens_[j + 1].is("::"); j += 2) spelled += "::" + tokens_[j + 2].text;
            if (tokens_[j].kind != TokenKind::Ident || tokens_[j + 1].is("(") || tokens_[j + 1].is("<") ||
                (rooted ? lookup_.findGlobalTypedef(spelled) : lookup_.findTypedef(spelled)) != nullptr) return;
            k = j;
            continue;
        }
        bool param = false;
        for (std::size_t i = 0; i < params.size(); i++)
            param = param || (t.kind == TokenKind::Ident && params[i].name == t.text &&
                              (params[i].type != nullptr ? params[i].typeOf < 0 : tokens_[k + 1].is("(") || (tokens_[k - 1].is("(") && tokens_[k - 2].is("sizeof"))));
        const char *const ops[] = { "+", "-", "*", "/", "%", "(", ")", "sizeof", ">", "<=", ">=", "==", "!=", "&&", "||", "!", "?", ":",
                                    "<<", ">>", "&", "|", "^", "~", "true", "false" };
        bool op = false;
        for (std::size_t i = 0; i < sizeof ops / sizeof ops[0]; i++) op = op || t.is(ops[i]);
        if (t.is("<")) {     // cx-m87ck: less-than after a number, a value or `)`; after any other name it may open a template's arguments
            op = k > first && (tokens_[k - 1].kind == TokenKind::Num || tokens_[k - 1].is(")"));
            for (std::size_t i = 0; k > first && i < params.size(); i++) op = op || (params[i].type != nullptr && params[i].name == tokens_[k - 1].text);
        }
        if (t.is("&") && (k == first || !(tokens_[k - 1].kind == TokenKind::Num || tokens_[k - 1].kind == TokenKind::Ident || tokens_[k - 1].is(")")))) return;
        depth += t.is("(") ? 1 : t.is(")") ? -1 : 0;
        const bool comma = braced && depth == 0 && t.is(",");
        if (comma) {
            if (whole && !ended) return;     // no item before it
            value(k), from1 = k + 1;
        }
        const bool sized = tokens_[k - 1].is("(") && tokens_[k - 2].is("sizeof") && tokens_[k + 1].is(")");
        bool own = false;     // any parameter's name, a type's or a template's too: no name of the class's
        for (std::size_t i = 0; i < params.size(); i++) own = own || params[i].name == t.text;
        const bool plain = t.kind == TokenKind::Ident && !own && !tokens_[k + 1].is("(");
        const bool cast = tokens_[k - 1].is("(") && tokens_[k + 1].is(")") && (tokens_[k + 2].kind == TokenKind::Num || tokens_[k + 2].kind == TokenKind::Ident);
        // `sizeof X`, X a type or no type as the class says, is no name's value: replayed; `(X)3` is depUnary's.
        if (plain && !sized && !cast && lookup_.findTypedef(t.text) != nullptr) return;
        if (t.is("sizeof") && (!tokens_[k + 1].is("(") || tokens_[k + 2].is("("))) return;
        if (!param && !op && !comma && !plain && t.kind != TokenKind::Num) return;
    }
    for (std::size_t i = 0; i < params.size(); i++)
        if (params[i].isPack) return;
    value(last);
    if (first == last && braced) shape = "e", listed = true;
    if (values.empty() && !listed) return;
    std::vector<const DepExpr *> read;
    for (std::size_t i = 0; i < values.size(); i++) {
        TemplateParam v;
        v.type = types_.intType();
        v.defBegin = values[i].first, v.defEnd = values[i].second;
        long long ignored = 0;
        struct NamesBack { Parser *p; ~NamesBack() { p->dataNames_ = nullptr; } } namesBack{ this };
        dataNames_ = &outside;
        if (defaultReadAs(params, v, true, &ignored, nullptr, true) == nullptr) return;
        read.push_back(v.defExpr);
    }
    o->init = read, o->braced = braced, o->outside = outside;
    if (listed) o->shape = shape, o->texts = texts;
}

// Slice 4c: value or template default `p`, just skipped, read once - a constant folded here, a value over the values before it
// kept as the tree the fold reads at the use, a template by its name; `p.defUnread` the reason where it is left to the replay.
void Parser::otherDefaultRead(const std::vector<TemplateParam> &earlier, TemplateParam &p, bool names, bool folds, const std::string &spelled) {
    for (std::size_t k = 0; k < earlier.size() && p.defUnread == nullptr; k++)
        if (earlier[k].isPack) p.defUnread = "a pack before it";
    if (!classStack_.empty() || patternOnly_) p.defUnread = defaultInClass;
    if (p.isTemplate) {
        std::map<std::string, TemplateDecl>::const_iterator it = tmpl_.templates_.end();
        if (!names && !spelled.empty() && spelled[0] != '<') it = findTemplate(spelled);
        std::string why;
        std::size_t at = 0;
        if (it == tmpl_.templates_.end() || !it->second.isClass || it->second.ttParam >= 0 || !tmpl_.templateTemplateMatches(p.inner, it->second.params, &why, &at))
            p.defUnread = p.defUnread != nullptr ? p.defUnread : "not a class template's name the declaration finds";
        if (p.defUnread == nullptr) p.defPattern = templateNameTypeOf(it->second);
        return;
    }
    if (!folds) p.defUnread = "not literals, names and arithmetic the fold reads";
    if (p.typeOf >= 0 || !p.type->isInteger()) p.defUnread = "a value whose type is not an integer as written";
    if (p.defUnread != nullptr) return;
    long long v = 0;
    const bool got = defaultReadAs(earlier, p, names, &v) != nullptr;
    if (!got) p.defExpr = nullptr;
    p.defValue = v, p.defValued = got && !names;
}

// [temp.param]/9 on the deduced path: a parameter the call could not work out takes its
// default, replayed with every parameter before it bound - `class U = T` reads T's binding.
bool Parser::defaultTemplateArgument(const TemplateDecl &decl, std::size_t i,
                                     std::vector<const Type *> *binding,
                                     std::vector<long long> *values, bool deduced) {
    const TemplateParam &p = decl.params[i];
    if (p.defBegin == 0) return false;
    const KeepCallArgs keepArgs(this);     // a class the default makes reads calls of its own, `sizeof(test(...))`
    tmpl_.defaultMade_ = false;
    const sema::Templates::DoorAt defaultDoor(&tmpl_, "default argument");
    // Under the flag, the kernel's under the binding so far; -check=templates replays it beside and keeps the replay's.
    long long value = 0;
    tmpl_.defaultFailure_.clear();
    const Type *made = tmpl_.substitute_ ? tmpl_.defaultMade(decl, i, *binding, *values, &value) : nullptr;
    if (!deduced) tmpl_.defaultFailure_.clear();     // the class door's list replays it, as before
    if (!tmpl_.defaultFailure_.empty() && !tmpl_.checkBodies_) throw SubstitutionFailure(tmpl_.defaultFailure_);
    if (made != nullptr && !tmpl_.checkBodies_) {
        (*binding)[i] = made;
        if (p.type != nullptr) (*values)[i] = value;
        tmpl_.defaultMade_ = true;
        return true;
    }
    std::vector<Shadow> undo;
    struct Unbind {
        Parser *p; std::vector<Shadow> *u;
        ~Unbind() { p->tmpl_.unbindTemplateParameters(*u); }
    } unbind{ this, &undo };
    const Packs nopacks(1, std::vector<const Type *>());
    for (std::size_t k = 0; k < i; k++) {
        if ((*binding)[k] == nullptr) return false;
        std::vector<TemplateParam> one(1, decl.params[k]);
        std::vector<const Type *> ob(1, (*binding)[k]);
        std::vector<long long> ov(1, (*values)[k]);
        tmpl_.bindTemplateParameters(one, ob, ov, nopacks, &undo);
    }
    const std::size_t saved = at_;
    struct InArgs {
        bool &f; bool was;
        ~InArgs() { f = was; }
    } inArgs{ inTemplateArgs_, inTemplateArgs_ };
    inTemplateArgs_ = true;                    // the `>` after `N = 3` closes the list
    // Read where the signature is: a member template's in its class, any in its namespace (M1, std::thread).
    struct Scopes {
        Parser *p; const Type *cls; std::vector<std::string> ns;
        ~Scopes() { p->signatureClass_ = cls; p->namespaceStack_ = ns; }
    } scopes{ this, signatureClass_, namespaceStack_ };
    if (decl.isMember) {
        auto own = lookup_.typedefIndex_.find(decl.ownerTag);
        if (own != lookup_.typedefIndex_.end()) signatureClass_ = lookup_.typedefs_[own->second].type;
    }
    if (!decl.ns.empty()) namespaceStack_ = namespacePathStack(decl.ns);
    at_ = p.defBegin;
    if (p.isTemplate) {
        const TemplateDecl &named = templateTemplateArgument(decl, p);
        (*binding)[i] = named.ttParam >= 0 ? types_.templateParam(named.ttParam) : templateNameTypeOf(named);
    } else if (p.type == nullptr) {
        StorageClass sc;
        Qualifiers quals;
        const Type *base = specifiers(&sc, &quals);
        (*binding)[i] = declarator(base, true).type;
    } else {
        (*binding)[i] = paramTypeIn(p, *binding);
        (*values)[i] = constantExpression("a default template argument", nullptr, nullptr, (*binding)[i]);
    }
    if (made != nullptr) tmpl_.defaultMade_ = tmpl_.defaultHeld(p, made, (*binding)[i], value, (*values)[i]);
    at_ = saved;
    return true;
}

// Whether parameter `i` appears anywhere in a pattern. One a specialization never
// mentions could not be worked out from any argument list, so it could never be
// chosen - worth refusing where it is written rather than leaving it silent.
bool mentionsParam(const Type *t, std::size_t i) {
    if (t == nullptr) return false;
    if (t->unqualified() != t) return mentionsParam(t->unqualified(), i);
    if (t->kind() == Kind::TemplateParam)
        return static_cast<std::size_t>(t->length()) == i;
    if (t->isArray() && t->boundParam() >= 0 && static_cast<std::size_t>(t->boundParam()) == i) return true;
    if (t->isPointer() || t->isArray()) return mentionsParam(t->pointee(), i);
    if (t->isReference()) return mentionsParam(t->referent(), i);
    if (t->kind() == Kind::PackExpansion) return mentionsParam(t->pointee(), i);
    // `R (*)(A)` and `R(Args...)`: the return and every parameter (M1 L1b).
    if (t->isFunction()) {
        if (mentionsParam(t->returns(), i)) return true;
        for (const Type *p : t->params()) if (mentionsParam(p, i)) return true;
        return false;
    }
    if (t->pointsToMember())
        return mentionsParam(t->pointee(), i) || mentionsParam(t->enclosing(), i);
    if (t->isSpecialization()) {
        int tt;
        if (ttRefName(t->templateName(), &tt) && static_cast<std::size_t>(tt) == i) return true;
        for (std::size_t k = 0; k < t->templateArgs().size(); k++) {
            const TemplateArg &a = t->templateArgs()[k];
            if (a.isPack) {
                if (a.expandsParam == static_cast<int>(i)) return true;
                for (std::size_t m = 0; m < a.pack.size(); m++)
                    if (mentionsParam(a.pack[m], i)) return true;
            } else if (a.isType && mentionsParam(a.type, i)) {
                return true;
            }
        }
        return false;
    }
    return false;
}

Parser::Trial::Trial(Parser *parser)
    : p(parser), at(parser->at_), classes(parser->classStack_.size()),
      pattern(parser->patternOnly_), split(parser->angleSplit_), syntaxMark(parser->syntaxTree_.size()) {
    p->src_.beginTrial();
}

Parser::Trial::~Trial() {
    p->src_.endTrial();
    p->at_ = at;
    p->classStack_.resize(classes);
    p->patternOnly_ = pattern;
    p->angleSplit_ = split;
    p->syntaxTree_.kill(syntaxMark);     // the tokens are read again, and what this read recorded is not the tree's
    p->reviveDefinedBodies(syntaxMark);  // but a body a template instantiated in here is emitted, and stays (M2.15)
}

// `a::b::` as the stack of namespaces it names, which is what namespaceStack_ holds.
std::vector<std::string> Parser::namespacePathStack(const std::string &ns) {
    std::vector<std::string> stack;
    for (std::size_t s = 0, e; s < ns.size(); s = e + 2) {
        e = ns.find("::", s);
        if (e == std::string::npos) e = ns.size();
        if (e > s) stack.push_back(ns.substr(s, e - s));
    }
    return stack;
}

// **In the template's own namespace**, whose ordinary functions of this name are candidates
// beside its specializations - [over.match.best]: an exact non-template beats a template.
// The global namespace's is its ordinary functions and its own specializations, no other's.
std::string Parser::templateCallKey(const std::string &name, std::string named, const TemplateDecl &decl) {
    const std::string bare = name.substr(name.rfind("::") == std::string::npos ? 0 : name.rfind("::") + 2);
    if (named == "::") {
        std::vector<std::size_t> mine;
        if (const std::vector<std::size_t> *all = lookup_.overloadsOf(bare))
            for (std::size_t i : *all) if (!lookup_.functions_[i].fromTemplate) mine.push_back(i);
        if (const std::vector<std::size_t> *own = lookup_.overloadsOf("::" + bare))
            mine.insert(mine.end(), own->begin(), own->end());
        lookup_.functionIndex_["$global:" + bare] = mine;
        named = "$global:";
    }
    return !named.empty() && lookup_.overloadsOf(named + bare) != nullptr ? named + bare
         : !decl.ns.empty() && lookup_.overloadsOf(decl.ns + name) != nullptr ? decl.ns + name : name;
}

// A template named in an expression. 5.2 wants the arguments written out:
// deducing them from the call is 5.3, and a class template is 5.4.
ExprPtr Parser::templateCall(Program *program, const std::string &scope) {
    const std::string name = peek().text;
    const std::size_t pos = peek().pos;
    const TemplateDecl decl = tmpl_.templates_[name];
    if (decl.isClass) {
        // **`vector<int>()` is a temporary, not an instantiation this cannot
        // do.**
        const std::size_t save = at_;
        at_++;
        if (peek().is("<")) {
            const Type *cls = tmpl_.instantiateClass(decl, pos);
            if (cls != nullptr && cls->isStructOrUnion() && peek().is("(")) {
                at_++;
                return classTemporary(cls, pos);
            }
            if (cls != nullptr && peek().is("{") && listWaits(cls)) return functionalCast(cls, pos);     // a read's `C<T>{a}`
            if (cls != nullptr && cls->isStructOrUnion() && peek().is("{"))
                return listTemporary(cls, pos);
            // **`CNeeds<(N == 3)>::check()` - a static member through a
            // template-id.**
            if (cls != nullptr && cls->isStructOrUnion() && peek().is("::")) {
                at_++;
                return templateIdMember(cls, pos);
            }
        }
        // **The injected class name.** Inside V<T>'s own members `V` means
        // this specialization, not the template - [temp.local] - so `V(x)` is
        // a temporary of it and needs no argument list.
        if (peek().is("(")) {
            if (const Type *self = lookup_.findTypedef(name))
                if (self->isStructOrUnion()) {
                    at_++;
                    return classTemporary(self, pos);
                }
        }
        // **And before `::`**: `Tree::next(n)` inside Tree<T>'s members, its nested and derived
        // classes is the road `Tree<T>::next(n)` takes - [temp.local]/1. At file scope nothing
        // answers for the bare name and the refusal below stands.
        if (peek().is("::")) {
            if (const Type *self = lookup_.findTypedef(name))
                if (self->isStructOrUnion() && self->isSpecialization() &&
                    self->templateName() == name) {
                    at_++;
                    return templateIdMember(self, pos);
                }
        }
        at_ = save;
        refuseTemplateId();
    }
    at_++;

    // **No argument list, so they come from the call.** The arguments are parsed
    // before anything can be deduced from them, the other way round from the
    // written case - and the order overload resolution wants.
    if (!peek().is("<")) {
        if (!peek().is("("))
            src_.fail(pos, "'" + name + "' is a function template, and naming "
                           "one without calling it is not supported yet");
        at_++;
        std::vector<ExprPtr> callArgs;
        parseArguments(callArgs);
        if (patternBody_ && argsDependent_) return zeroOf(dependentResult());

        std::vector<const Type *> argTypes;
        for (std::size_t i = 0; i < callArgs.size(); i++)
            argTypes.push_back(tmpl_.deductionArgType(*callArgs[i]));

        // **Every function template the name reaches is a candidate** - one namespace's, the nearest.
        std::string named;
        const std::vector<TemplateDecl> reached = tmpl_.templatesNamed(name, scope, &named);
        sema::DeducedSet own;
        for (const TemplateDecl &t : reached) own.patterns.push_back(t.pattern);
        tmpl_.instantiateViableTemplates(reached, argTypes, pos, nullptr, &own.made);

        // Nothing deduced and no ordinary function - so say why the template
        // failed, which beats "not declared". With more than one overload the
        // first is representative enough for the message.
        if (lookup_.overloadsOf(name) == nullptr) {
            std::vector<const Type *> b;
            std::vector<long long> v;
            Packs p;
            std::string why;
            tmpl_.deduceTemplateArguments(decl, argTypes, &b, &v, &p, &why);
            // Deduction can succeed and the instantiation still fail, and then
            // there is no reason to print - so say that rather than end the
            // sentence on "and".
            if (why.empty())
                why = "no specialization of it could be made for these "
                      "arguments";
            src_.fail(pos, "'" + name + "' is a function template and " + why);
        }

        const std::string key = templateCallKey(name, named, decl);
        deducedSet_ = &own;
        const Signature sig = overload_.resolveOverload(key, callArgs, pos, nullptr, true,
                                                        scope.empty() ? name : std::string());     // ADL: [temp.dep.candidate]
        // **A specialization's defaults, as every ordinary call reads them.**
        applyDefaults(sig, callArgs, pos);
        return completeCall(sig.name, sig.symbol, nullptr, sig.returns,
                            sig.params, sig.variadic, pos, std::move(callArgs));
    }

    // **Every function template of this name is a candidate here too.** The written
    // list is read once per overload - `forward<T>` has one on `type &` and one on
    // `type &&` - and what each makes is ranked against the call's arguments below.
    std::string named;
    std::vector<TemplateDecl> overloads = tmpl_.templatesNamed(name, scope, &named);
    if (overloads.empty()) overloads.push_back(decl);
    // **The call's arguments are read first**, past the list, so a list that leaves parameters to the call
    // ([temp.arg.explicit]/3, `duration_cast<To>(d)`) can deduce them from these.
    const std::size_t listAt = at_;
    const std::vector<TemplateArg> written = patternBody_ ? writtenList(overloads[0], overloads.size() == 1) : std::vector<TemplateArg>();
    if (at_ == listAt) skipTemplateArguments();
    const std::string explicitArgs = spelledTokens(listAt, at_);
    if (!peek().is("("))
        src_.fail(peek().pos, "'" + name + "' is a function template, and "
                              "naming one without calling it is not supported "
                              "yet");
    at_++;
    std::vector<ExprPtr> callArgs;
    parseArguments(callArgs);
    // cx-m87at: `f<T>()`, `f<T>(3)`: a call over its list alone, its arguments of no class, is the binding's to make too ([temp.dep.expr]/3).
    bool overList = patternBody_ && !argsDependent_ && !written.empty() && dependentArgs(written);
    for (std::size_t i = 0; overList && i < callArgs.size(); i++)
        overList = callArgs[i] != nullptr && callArgs[i]->type() != nullptr && callArgs[i]->type()->unqualified()->isArithmetic();
    argsDependent_ = argsDependent_ || overList;
    if (patternBody_ && argsDependent_) {
        if (!written.empty()) explicitAt_[listAt] = written;     // the read's record for the call, made at the instantiation
        return zeroOf(dependentResult());
    }
    const std::size_t afterCall = at_;
    std::vector<const Type *> argTypes;
    for (std::size_t i = 0; i < callArgs.size(); i++) argTypes.push_back(tmpl_.deductionArgType(*callArgs[i]));
    // One overload's list, then what the call deduces of the rest; false with a reason where it cannot.
    bool words = false;     // read for its own diagnostic, outside a trial
    auto specialize = [&](const TemplateDecl &t, std::string *why) -> std::string {
        std::vector<const Type *> binding;
        std::vector<long long> values;
        std::vector<TemplateArg> args;
        Packs packs;
        at_ = listAt;
        templateArguments(t, &binding, &values, &args, &packs);
        const std::size_t listed = binding.size();
        if (binding.size() < t.params.size()) {
            const std::size_t written = binding.size();
            binding.resize(t.params.size(), nullptr);
            values.resize(t.params.size(), 0);
            if (!tmpl_.deduceTemplateArguments(t, argTypes, &binding, &values, &packs, why, written)) return std::string();
            args = tmpl_.argumentsFromBinding(t.params, binding, values, packs);
        }
        return listedSpecialization(t, binding, values, args, pos, packs, words ? "a call nothing answered" :
                                    listed < t.params.size() ? "a call with a list, the rest deduced" : "a call with its whole list", words);
    };
    std::vector<std::size_t> made;
    (void)program;
    const bool wasLost = standInLost_;     // the list read again at the stand-in: `written` holds it for the binding
    for (std::size_t k = 0; k < overloads.size(); k++) {
        const bool wasInArgs = inTemplateArgs_;
        std::string symbol, why;
        try {
            Trial trial(this);
            symbol = specialize(overloads[k], &why);
        } catch (const SubstitutionFailure &f) {
            inTemplateArgs_ = wasInArgs;
            if (f.unsupported) src_.fail(f.pos, f.why);
            continue;
        }
        for (std::size_t i = 0; i < lookup_.functions_.size() && !symbol.empty(); i++)
            if (lookup_.functions_[i].symbol == symbol) { made.push_back(i); break; }
    }
    if (!written.empty()) standInLost_ = wasLost;
    // Nothing applied: read the one template outside the trial, so its own diagnostic is printed.
    if (made.empty()) {
        std::string why;
        words = true;
        if (specialize(decl, &why).empty())
            src_.fail(pos, "'" + name + "' is a function template and " + why);
        src_.fail(pos, "'" + name + "' has no specialization for these template arguments");
    }
    at_ = afterCall;

    // One candidate is the answer; several are ranked under a key of their own, so nothing
    // else of this name joins. **A copy, not a reference**: parsing can move `lookup_.functions_`.
    Signature sig = lookup_.functions_[made[0]];
    if (made.size() > 1) {
        const std::string key = "$explicit:" + name;
        lookup_.functionIndex_[key] = made;
        sig = overload_.resolveOverload(key, callArgs, pos);
        lookup_.functionIndex_.erase(key);
    }
    // Written out rather than deduced, so no ranking chose it and nothing else
    // will mark it - a specialization is defined only where it was chosen.
    for (std::size_t i = 0; i < lookup_.functions_.size(); i++)
        if (lookup_.functions_[i].symbol == sig.symbol) { lookup_.functions_[i].used = !patternUses_ || lookup_.functions_[i].used; break; }
    // The same defaults, on the path where the arguments were written out.
    applyDefaults(sig, callArgs, pos);
    // Its syntax is a call of the name as written, its explicit arguments kept on it (M8rev M7), the arguments after it.
    std::vector<syntax::NodeId> kids(1, syntaxTree_.add(syntax::Kind::Name, (scope.empty() ? name : scope + "::" + name) + explicitArgs,
                                                        pos, std::vector<syntax::NodeId>()));
    kids.insert(kids.end(), callArgs_.begin(), callArgs_.end());
    ExprPtr called = completeCall(sig.name, sig.symbol, nullptr, sig.returns, sig.params, sig.variadic, pos, std::move(callArgs));
    if (!written.empty()) explicitArgs_[kids[0].v] = written;     // `f<N>()`, `f<int>(4)`: no argument dependent, the list read again under a binding
    noteCallee(kids[0], called.get());
    return note(std::move(called), syntax::Kind::Call, "", pos, kids);
}

// The written list at the parser, where every argument is a type or, of a name's one template (`alone`), an integer value, one
// over the parameters kept as its expression; else empty. The parser is left past a list it read and at one it could not.
std::vector<TemplateArg> Parser::writtenList(const TemplateDecl &decl, bool alone) {
    std::vector<const Type *> binding;
    std::vector<long long> values;
    std::vector<TemplateArg> args;
    Packs packs;
    std::size_t end = 0, split = 0;
    struct KeepBack { bool *at, was; ~KeepBack() { *at = was; } } keepBack = { &keepingList_, keepingList_ };
    keepingList_ = alone && !currentFunction_.empty();
    try {
        Trial trial(this);
        templateArguments(decl, &binding, &values, &args, &packs);
        end = at_;
        split = angleSplit_;
    } catch (const SubstitutionFailure &) {
        return std::vector<TemplateArg>();
    }
    at_ = end;
    angleSplit_ = split;
    bool read = !binding.empty() && binding.size() == args.size();
    for (std::size_t i = 0; read && i < args.size(); i++)
        read = !args[i].isPack && binding[i] != nullptr &&
               (args[i].isType || (keepingList_ && args[i].type->isInteger() && !args[i].type->isEnumeration() && args[i].dependentValue == (args[i].expr != nullptr)));
    for (std::size_t i = 0; read && i < args.size(); i++) if (args[i].isType) args[i].type = binding[i];
    return read ? args : std::vector<TemplateArg>();
}

// The arguments written in the list whose `<` is token `t`, counted: one that leaves the primary's defaults out names no partial.
std::size_t Parser::listLength(std::size_t t) const {
    std::size_t commas = 0, depth = 0;
    for (; t < tokens_.size(); t++) {
        const Token &k = tokens_[t];
        if (k.is("<") || k.is("(") || k.is("[")) depth++;
        else if (k.is(")") || k.is("]")) depth--;
        else if (k.is(">") || k.is(">>")) depth -= k.is(">>") && depth > 1 ? 2 : 1;
        else if (k.is(",") && depth == 1) commas++;
        if (depth == 0) break;
    }
    return commas + 1;
}

void Parser::refuseTemplateId() {
    const std::string name = peek().text;
    const std::size_t pos = peek().pos;
    at_++;
    if (peek().is("<")) skipTemplateArguments();
    // **`A<int>::n` is not an instantiation this cannot do.** The type is made
    // perfectly well in a declaration; what is missing is reading a template-id as
    // the qualifier of a name. The typedef it names is the whole workaround.
    if (peek().is("::"))
        src_.fail(pos, "'" + name + "<...>::' - naming a member through a "
                       "class template's argument list is not supported yet; "
                       "the type itself is made, so 'typedef " + name +
                       "<...> Name;' and then 'Name::' reaches the member");
    src_.fail(pos, "'" + name + "' is a " +
                   (tmpl_.templates_[name].isClass ? "class" : "function") +
                   " template, and instantiating one is not supported yet");
}

// A deduced `cv T &` parameter's referent, T's binding unqualified, its const in `*isConst`; null for any other shape.
static const Type *boundReferent(const Type *p, const std::vector<const Type *> &b, bool *isConst) {
    if (p == nullptr || p->kind() != Kind::LValueRef) return nullptr;
    const Type *r = p->pointee(), *u = r->unqualified();
    if (u->kind() != Kind::TemplateParam || u->length() < 0 || u->length() >= static_cast<long long>(b.size())) return nullptr;
    const Type *t = b[static_cast<std::size_t>(u->length())];
    if (t == nullptr) return nullptr;
    *isConst = r->isConst() || t->isConst();
    return t->unqualified();
}


// **A member function template call, v.head<3>().**
ExprPtr Parser::memberTemplateCall(ExprPtr object, const Type *obj,
                                   const std::string &name, std::size_t pos) {
    // The class whose scope declares it - `d.twice(3)` finds B's template through a D.
    const Type *named = obj->unqualified();
    const Type *plain = memberTemplateOwner(named, name);
    if (plain == nullptr) plain = named;
    const std::vector<TemplateDecl> &templates = tmpl_.memberTemplates_[plain->tag() + "::" + name];
    TemplateDecl mt = templates.front();
    // [over.match.funcs]/4: of two templates apart in const alone, `t.f<int>()` names the one its object's const binds best.
    for (std::size_t t = 1; object != nullptr && mt.pattern != nullptr && mt.patternConst != obj->isConst() && t < templates.size(); t++)
        if (templates[t].pattern != nullptr && templates[t].patternConst == obj->isConst() && !templates[t].staticMember && !mt.staticMember &&
            templates[t].params.size() == mt.params.size() && templates[t].pattern->params() == mt.pattern->params())
            mt = templates[t];
    // [class.access.base]/5: the member's own access, and every base on the way from the class it was named in.
    if (!insideAccessOf(plain, mt.memberAccess) && !isFriendOf(plain) &&
        !memberReachable(named, plain, mt.memberAccess))
        src_.fail(pos, "'" + name + "' is a member template of '" + plain->describe() +
                       "' that is not accessible here" +
                       (plain != named ? " through '" + named->describe() + "'" : std::string()));

    std::vector<const Type *> binding;
    std::vector<long long> values;
    std::vector<TemplateArg> args;
    Packs packs;
    std::vector<ExprPtr> deducedArgs;
    bool deduced = false;

    if (peek().is("<")) {
        templateArguments(mt, &binding, &values, &args, &packs);
    } else {
        // **No argument list, so they come from the call** - the same order the
        // free-function path uses: the arguments are parsed first and the
        // parameters worked out from their types, [temp.deduct.call].
        expect("(");
        parseArguments(deducedArgs);
        if (patternBody_ && argsDependent_) return zeroOf(dependentResult());     // as the free path: substitution's to bind
        deduced = true;
        std::vector<const Type *> argTypes;
        for (std::size_t i = 0; i < deducedArgs.size(); i++)
            argTypes.push_back(tmpl_.deductionArgType(*deducedArgs[i]));
        std::string why;
        struct Fit { std::size_t t; std::vector<const Type *> binding; std::vector<long long> values; Packs packs; };
        std::vector<Fit> fits, barred;     // barred: a const object binds no non-const member's implicit object parameter
        for (std::size_t t = 0; t < templates.size(); t++) {
            BoundParams bound(this);
            if (!templates[t].classParams.empty())
                tmpl_.bindTemplateParameters(templates[t].classParams, templates[t].classBinding, templates[t].classValues, templates[t].classPacks,
                                       &bound.undo);
            Fit f;
            f.t = t;
            const bool ok = tmpl_.deduceTemplateArguments(templates[t], argTypes, &f.binding, &f.values, &f.packs, &why);
            bound.unbindNow();
            const bool binds = object == nullptr || !obj->isConst() || templates[t].pattern == nullptr || templates[t].patternConst || templates[t].staticMember;
            if (ok) (binds ? fits : barred).push_back(f);
        }
        if (fits.empty()) fits.swap(barred);     // refused by name below
        if (fits.empty())
            src_.fail(pos, "'" + plain->describe() + "::" + name + "' is a "
                           "member function template and " + why);
        std::vector<Fit> formed;     // [temp.deduct]/8: those whose signature the binding forms; none of them, and the best is refused below
        for (std::size_t x = 0; fits.size() > 1 && x < fits.size(); x++)
            try {
                Trial trial(this);
                if (!tmpl_.fitFails(templates[fits[x].t], fits[x].binding, fits[x].values, fits[x].packs, pos)) formed.push_back(fits[x]);
            } catch (const SubstitutionFailure &f) {
                if (f.unsupported) formed.push_back(fits[x]);     // a fact about the compiler, not about this template
            }
        if (!formed.empty()) fits.swap(formed);
        // [over.match.best]: a fit no worse for every argument and better for one ([over.ics.rank]/3.2.6, the less const
        // reference binding) beats another; level ones by [temp.func.order], as a free call (moreSpecializedFunction).
        std::vector<std::vector<int> > ics(fits.size(), std::vector<int>(fits.size(), 0));     // 1 better, -1 worse, 2 mixed
        for (std::size_t x = 0; x < fits.size(); x++)
            for (std::size_t y = 0; y < fits.size(); y++) {
                const Type *px = templates[fits[x].t].pattern, *py = templates[fits[y].t].pattern;
                if (x == y || px == nullptr || py == nullptr) continue;
                const TemplateDecl &tx = templates[fits[x].t], &ty = templates[fits[y].t];
                const bool objects = object != nullptr && !tx.staticMember && !ty.staticMember && tx.patternConst != ty.patternConst;
                bool better = objects && ty.patternConst, worse = objects && tx.patternConst;     // [over.match.funcs]/4: the object's binding too
                for (std::size_t i = 0; i < argTypes.size() && i < px->params().size() && i < py->params().size(); i++) {
                    bool cx = false, cy = false;
                    const Type *rx = boundReferent(px->params()[i], fits[x].binding, &cx);
                    const Type *ry = boundReferent(py->params()[i], fits[y].binding, &cy);
                    if (rx == nullptr || rx != ry || cx == cy) continue;
                    if (cy) better = true;
                    else worse = true;
                }
                ics[x][y] = better && worse ? 2 : better ? 1 : worse ? -1 : 0;
            }
        struct Beats {
            static bool over(const std::vector<std::vector<int> > &ics, sema::Overload &o, const Type *px, const Type *py,
                             std::size_t x, std::size_t y) {
                return ics[x][y] == 1 || (ics[x][y] == 0 && o.moreSpecializedPattern(px, py));
            }
        };
        std::size_t best = 0;
        for (std::size_t k = 1; k < fits.size(); k++)
            if (Beats::over(ics, overload_, templates[fits[k].t].pattern, templates[fits[best].t].pattern, k, best)) best = k;
        bool beatsAll = true;
        for (std::size_t k = 0; k < fits.size(); k++)
            if (k != best && !Beats::over(ics, overload_, templates[fits[best].t].pattern, templates[fits[k].t].pattern, best, k))
                beatsAll = false;
        if (!beatsAll) best = 0;
        mt = templates[fits[best].t];
        binding = fits[best].binding;
        values = fits[best].values;
        packs = fits[best].packs;
        args = tmpl_.argumentsFromBinding(mt.params, binding, values, packs);
    }

    const Signature *sig = tmpl_.instantiateMemberTemplate(mt, binding, values, args, pos);
    if (sig == nullptr)
        src_.fail(pos, "'" + plain->describe() + "::" + name + "' could not be "
                       "instantiated with these template arguments");

    std::vector<ExprPtr> callArgs;
    if (deduced) {
        callArgs = std::move(deducedArgs);
    } else {
        if (!peek().is("("))
            src_.fail(peek().pos, "'" + name + "' is a member function "
                                  "template, and naming one without calling it "
                                  "is not supported yet");
        at_++;
        parseArguments(callArgs);
    }

    // **Odr-used here**: `s.m<int>(1)` bypasses resolveOverload, so pruning dropped it - a link error (1.28).
    markUsed(sig);
    // A copy, since applyDefaults and completeCall read it while the arguments
    // can grow lookup_.functions_ out from under a reference.
    const Signature chosen = *sig;
    if (callArgs.size() < chosen.params.size()) {     // a default may name the template's own parameters ([temp.inst]/13)
        BoundParams bound(this);
        tmpl_.bindTemplateParameters(mt.params, binding, values, packs, &bound.undo);
        applyDefaults(chosen, callArgs, pos);
    }

    // A static member template takes no `this`; an object it was named through is still evaluated.
    if (chosen.isStaticMember) {
        ExprPtr call = completeCall(name, chosen.symbol, nullptr, chosen.returns, chosen.params,
                                    chosen.variadic, pos, std::move(callArgs), false);
        if (object == nullptr || clonePure(*object) != nullptr) return call;
        const Type *rt = call->type();
        const std::uint32_t reached = call->resolved();
        ExprPtr both(new Comma(std::move(object), std::move(call)));
        both->setType(rt);
        both->setResolved(reached);    // the call's record on the node the syntax takes, as memberCallWith's
        return both;
    }
    if (object == nullptr)
        src_.fail(pos, "'" + plain->describe() + "::" + name + "' is a member function "
                       "template that is not static, so it needs an object to be called on");

    if (obj->isConst() && !chosen.constThis)
        src_.fail(pos, "'" + name + "' is not a const member function, and this "
                       "object is const");
    if (!overload_.refQualifierViable(chosen.refThis, chosen.constThis, objectIsLvalue(*object)))
        src_.fail(pos, overload_.refQualifierRefusal(name, objectIsLvalue(*object)));

    const Type *pointee = chosen.constThis ? types_.withConst(plain) : plain;
    const Type *thisType = types_.pointerTo(pointee);
    // `this` is the declaring base's address, which convert() moves to where that base sits.
    ExprPtr addr(new Unary('&', std::move(object)));
    addr->setType(types_.pointerTo(obj->isConst() ? types_.withConst(named) : named));
    if (plain != named) addr = convert(std::move(addr), thisType);
    addr->setType(thisType);

    std::vector<const Type *> full;
    full.push_back(thisType);
    for (std::size_t i = 0; i < chosen.params.size(); i++)
        full.push_back(chosen.params[i]);

    std::vector<ExprPtr> all;
    all.push_back(std::move(addr));
    for (std::size_t i = 0; i < callArgs.size(); i++)
        all.push_back(std::move(callArgs[i]));

    return completeCall(name, chosen.symbol, nullptr, chosen.returns, full,
                        chosen.variadic, pos, std::move(all), true);
}

// **A static member reached through a class template-id**, `CNeeds<(N==3)>::
// check()` or `std::numeric_limits<int>::max()`.
ExprPtr Parser::templateIdMember(const Type *cls, std::size_t pos) {
    (void)pos;
    std::size_t mpos = peek().pos;
    std::string member = declaredName("a member name");
    // `Tree<int>::It::Deep::twice(2)`: a nested class is a scope of its own, walked a name at a time.
    while (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
        const Type *nested = lookup_.lookupInClass(cls, member);
        const bool waits = nested == nullptr && patternBody_ && dependentType(cls);
        if (waits) nested = types_.dependentMember(cls, member);     // `B<N>::In::own`: the binding's class
        if (nested == nullptr || !(waits || nested->isStructOrUnion())) break;
        at_++;
        cls = nested;
        mpos = peek().pos;
        member = declaredName("a member name");
    }
    if (cls->kind() == Kind::DependentMember) {
        if (peek().is("(") || peek().is("{") || peek().is("<") || peek().is("::")) throw SubstitutionFailure("a call through a dependent class's nested class");
        dependentScopeEnd_ = at_, pendingScoped_ = std::make_pair(cls, member);
        return zeroOf(dependentResult());
    }
    // [class.qual]/2: `Tree::Tree` and `Tree<int>::Tree` name the constructor, not a type.
    if (cls->isSpecialization() && member == cls->templateName())
        src_.fail(mpos, "'" + cls->describe() + "::" + member + "' names the constructor, "
                        "not a type - write '" + member + "(...)'");
    std::string key = cls->tag() + "::" + member;
    // A static member function a base declares ([class.qual]/1); in a read of a dependent class, the binding's to find.
    if (cls->isStructOrUnion() && !(patternBody_ && dependentType(cls))) {
        const std::string inherited = inheritedStaticKey(cls, member, mpos);
        if (!inherited.empty()) key = inherited;
    }
    // **`C<int>::T(3)` and `C<int>::Nested(1)`** - a member type, cast to or built as a temporary.
    if ((peek().is("(") || peek().is("{")) && lookup_.overloadsOf(key) == nullptr)
        if (const Type *named = lookup_.lookupInClass(cls, member)) {
            checkNestedAccess(cls, member, named, 0, mpos);
            if (peek().is("{")) return bracedValueInit(named, mpos);
            if (named->isStructOrUnion()) { at_++; return classTemporary(named, mpos); }
            return functionalCast(named, mpos);
        }
    // **`C<int>::f(x)` or `C<int>::f<T>(x)` where f is a member template**: static, or through `*this`
    // from a member of C<int> or of a class derived from it - `FlowOf<Entry>::build(...)` (M1 L14).
    if ((peek().is("(") || peek().is("<")) && memberTemplateOwner(cls, member) != nullptr) {
        const bool related = lookup_.findLocal("this") != nullptr && !inStaticMember_ && currentClass_ != nullptr &&
                             (currentClass_->unqualified() == cls->unqualified() ||
                              publicBaseOffset(currentClass_, cls->unqualified()) >= 0);
        if (!related) return memberTemplateCall(nullptr, cls, member, mpos);
        // On the qualifier's subobject: the derived class's own member of the name is not asked, [class.qual].
        ExprPtr obj = thisObject();
        if (obj->type()->unqualified() != cls->unqualified()) obj = baseSubobject(std::move(obj), cls->unqualified());
        const Type *objType = obj->type();
        return memberTemplateCall(std::move(obj), objType, member, mpos);
    }
    if (peek().is("(")) {
        const std::size_t named = at_ - 1;     // the member's token, by which the call's callee is recorded (scopedCallees_)
        at_++;
        std::vector<ExprPtr> callArgs;
        parseArguments(callArgs);
        // A read's `V<I>::f(x)`: a member of a dependent class is substitution's to find, [temp.dep.type].
        if (patternBody_ && dependentType(cls)) {
            dependentScopeEnd_ = at_, waitedScope_[named] = std::make_pair(cls, member);
            return zeroOf(dependentResult());
        }
        // **`CVector<I>::operator*(s)` in a member of CVector<4> or of a class derived from it** is
        // `Base::f(...)`: called on `this`, never dispatched, [expr.call]/1 - as for a plain base name.
        const Local *held = lookup_.findLocal("this");
        if (held != nullptr && !inStaticMember_ && currentClass_ != nullptr && lookup_.overloadsOf(key) != nullptr &&
            (currentClass_->unqualified() == cls->unqualified() ||
             publicBaseOffset(currentClass_, cls->unqualified()) >= 0)) {
            bool anyMember = false;
            for (std::size_t i : *lookup_.overloadsOf(key)) anyMember = anyMember || needsThis(lookup_.functions_[i]);
            if (anyMember) {
                ExprPtr obj = thisObject();
                const Type *objType = obj->type();
                return memberCallWith(std::move(obj), objType, member, mpos, std::move(callArgs), cls);
            }
        }
        if (lookup_.overloadsOf(key) == nullptr) refuseHeldClass(cls);
        if (lookup_.overloadsOf(key) == nullptr)
            src_.fail(mpos, "'" + cls->describe() + "' has no static "
                            "member function '" + member + "' - only "
                            "a static member is reachable through a "
                            "template-id with no object");
        const Signature &sig = overload_.resolveOverload(key, callArgs, mpos);
        applyDefaults(sig, callArgs, mpos);
        if (needsThis(sig))
            src_.fail(mpos, "'" + key + "' is not a static member "
                            "function, so it has to be called on an "
                            "object");
        if (sig.access != Access::Public) {
            const Type *ownerType = lookup_.findTypedef(sig.owner);
            if (ownerType == nullptr ||
                (!insideAccessOf(ownerType, sig.access) &&
                 !isFriendOf(ownerType))) {
                const char *how = sig.access == Access::Private
                                      ? "private" : "protected";
                src_.fail(mpos, "'" + key + "' is " + how + " in '" +
                                sig.owner + "'");
            }
        }
        return completeCall(key, sig.symbol, nullptr, sig.returns,
                            sig.params, sig.variadic, mpos,
                            std::move(callArgs), false);
    }
    if (const Type::StaticMember *sm = cls->findStaticMember(member))
        return staticMemberRef(cls, *sm, cls->tag(), mpos);
    // `&C<int>::f`, f a static member function named and not called - a function as a value (M1).
    if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key)) {
        bool allStatic = true;
        for (std::size_t i : *set) allStatic = allStatic && lookup_.functions_[i].isStaticMember;
        if (allStatic)
            if (ExprPtr f = functionAsValue(key, mpos)) return f;
    }
    // **An enumerator of the specialization is reached the same way**, and is
    // a value rather than an object - so there is nothing to take the address
    // of and the number is the whole of it.
    if (const EnumConst *e = lookup_.enumInClass(cls, member)) {
        return enumeratorValue(*e);
    }
    // `Base<T>::v = x` inside a member of a class derived from the specialization: `(*this).Base<T>::v`,
    // [class.mfct.non-static]/3 (1.27, 2026-10-21, review of 1.25, item 3).
    if (const Member *m = cls->findMember(member))
        if (ExprPtr mine = qualifiedMemberThroughThis(cls, *m, member, mpos)) return mine;
    if (unevaluated_ > 0)
        if (const Member *m = cls->findMember(member)) return memberWithoutObject(cls, *m, mpos);
    if (patternBody_ && dependentType(cls)) {    // the instantiation's to find
        dependentScopeEnd_ = at_, pendingScoped_ = std::make_pair(cls, member);
        return zeroOf(dependentResult());
    }
    refuseHeldClass(cls);
    src_.fail(mpos, "'" + cls->describe() + "' has no static member or "
                    "enumerator called '" + member + "'");
}

bool Parser::dependentArgs(const std::vector<TemplateArg> &args) const {
    for (const TemplateArg &a : args) {
        if (a.isParam || a.dependentValue || a.expr != nullptr) return true;
        if (a.isPack) {
            for (const Type *m : a.pack)
                if (dependentType(m)) return true;
            for (const DepExpr *e : a.packExprs)     // a value kept as its expression, `Sum<(Ns * 2)...>`
                if (e != nullptr) return true;
        } else if (a.isType && dependentType(a.type)) {
            return true;
        }
    }
    return false;
}

// A read's own class, closure or enumeration: local to the read function (`$read$f::L`), or nested in the read class (`C<$T0>$read3::D`).
bool Parser::underRead(const std::string &tag) {
    if (tag.compare(0, 6, "$read$") == 0) return true;
    for (std::size_t at = tag.find("$read"); at != std::string::npos; at = tag.find("$read", at + 5))
        if (at + 5 < tag.size() && tag[at + 5] >= '0' && tag[at + 5] <= '9' && tag.find("::", at) != std::string::npos) return true;
    return false;
}

// cx-m87br: `typename Stack<T>::Node *` and `Node *` in a read of Stack: one nested class, named through its class and found in it.
bool Parser::nestedInRead(const Type *a, const Type *b) const {
    while (patternBody_ && a != b) {
        if (a->isConst() != b->isConst()) return false;
        a = a->unqualified(), b = b->unqualified();
        const Type *const named = a->kind() == Kind::DependentMember ? a : b, *const found = named == a ? b : a;
        if (named->kind() == Kind::DependentMember)
            return found->isStructOrUnion() && found->enclosing() != nullptr && found->enclosing() == named->pointee()->unqualified() &&
                   found->localName() == named->tag();
        if (a->isPointer() && b->isPointer()) a = a->pointee(), b = b->pointee();
        else if (a->isReference() && a->kind() == b->kind()) a = a->referent(), b = b->referent();
        else return false;
    }
    return patternBody_;
}

bool Parser::dependentType(const Type *t) const {
    for (int depth = 0; t != nullptr && depth < 64; depth++) {
        if (t->kind() == Kind::TemplateParam || t->kind() == Kind::DependentMember ||
            t->kind() == Kind::DependentExpr)
            return true;
        if (t->unqualified() != t) { t = t->unqualified(); continue; }
        if (t->isStructOrUnion()) {
            int tt;
            // A read's class laid out over a dependent member (a nested `Node` holding a `T`) is as dependent as its member.
            if (t->dependentLayout()) return true;
            // A member of the current instantiation, or the templated function's own local class or closure ([temp.dep.type]/8).
            if (patternBody_ && underRead(t->tag())) return true;
            return t->isSpecialization() &&
                   (ttRefName(t->templateName(), &tt) || dependentArgs(t->templateArgs()));
        }
        if (t->isEnumeration()) return patternBody_ && underRead(t->tag());
        if (t->kind() == Kind::Function) {
            for (const Type *p : t->params())
                if (dependentType(p)) return true;
            t = t->returns();
            continue;
        }
        if (t->boundIsExpression()) return true;     // cx-m87u: a read's local `char a[N + 1]`
        if (t->isPointer() || t->isReference() || t->isArray()) { t = t->pointee(); continue; }
        if (t->isMemberPointer()) { if (dependentType(t->enclosing())) return true; t = t->pointee(); continue; }     // `int C::*`
        // A read's function parameter pack, `Args &&... args`: read in its pattern as its pattern's type.
        if (patternBody_ && t->kind() == Kind::PackExpansion) { t = t->pointee(); continue; }
        return false;
    }
    return false;
}

// 3R-l: an alias's type-id `[::][N::]B<T, U>;` over the alias's own parameters in order, read where the alias is: B as written.
std::string Parser::aliasOfClass(const TemplateDecl &decl) const {
    std::size_t t = at_ + (tokens_[at_].is("::") ? 1 : 0);
    const std::size_t n = decl.params.size();
    while (t + 2 < tokens_.size() && tokens_[t + 1].is("::")) t += 2;
    bool over = t + 2 * n + 2 < tokens_.size() && tokens_[t + 1].is("<") && tokens_[t + 2 * n + 2].is(";");
    for (std::size_t q = 0; over && q < n; q++)
        over = tokens_[t + 2 + 2 * q].text == decl.params[q].name && tokens_[t + 3 + 2 * q].is(q + 1 < n ? "," : ">");
    return over ? tokens_[t].text : std::string();
}

// [temp.mem]/1: `template <class T> template <class U> R S<T>::f(U) { ... }`, a class template's member template defined
// outside it. Kept on the class as its out-of-line members are; a specialization made already is defined from it now.
bool Parser::outOfLineMemberTemplate(const TemplateDecl &outer) {
    TemplateDecl::OutOfLine ool;
    ool.start = at_;
    ool.memberTemplate = true;
    ool.outer = outer.params;
    at_++;
    if (!peek().is("<")) src_.fail(peek().pos, "explicit instantiation is not supported yet");
    templateParameters(ool.own);
    ool.ownAfter = at_;
    // `S < T > :: f (`: the class template's name and the member's, each the last identifier at depth 0 before its token.
    std::string owner;
    int depth = 0;
    std::size_t name = 0;
    for (std::size_t i = at_; i + 1 < tokens_.size(); i++) {
        const Token &t = tokens_[i];
        if (depth == 0 && (t.is("(") || t.is(";") || t.is("{") || t.is("operator"))) break;
        if (t.is("<") || t.is("[")) depth++;
        else if (t.is(">") || t.is("]")) depth--;
        else if (t.is(">>")) depth -= 2;
        else if (depth == 0 && t.kind == TokenKind::Ident) name = i;
    }
    const bool shaped = name > at_ + 2 && tokens_[name - 1].is("::") && tokens_[name - 2].is(">") && tokens_[name + 1].is("(");
    for (std::size_t i = name - 2, open = 0; shaped && i > at_; i--) {     // back to the `<` that opens the class's arguments
        if (tokens_[i].is(">")) open++;
        else if (tokens_[i].is("<") && --open == 0) {
            bool primary = i + 2 * ool.outer.size() == name - 2;     // `S<T, N>` over the parameters in order, no partial's
            for (std::size_t k = 0; primary && k < ool.outer.size(); k++)
                primary = tokens_[i + 1 + 2 * k].text == ool.outer[k].name && tokens_[i + 2 + 2 * k].is(k + 1 < ool.outer.size() ? "," : ">");
            if (primary) owner = tokens_[i - 1].text;
            break;
        }
    }
    const std::map<std::string, TemplateDecl>::iterator it = tmpl_.templates_.find(owner);
    if (owner.empty() || it == tmpl_.templates_.end() || !it->second.isClass || !it->second.defined)
        src_.fail(outer.pos, "a member template defined outside its class is supported as 'C<T>::name(' of a class "
                             "template defined above it, and this one is not written so yet");
    ool.member = tokens_[name].text;
    if (ool.outer.size() != it->second.params.size())
        src_.fail(outer.pos, "'" + owner + "<...>::" + ool.member + "' is defined with another number of class parameters "
                             "than '" + owner + "' has");
    at_ = outer.afterParams;
    if (!skipTemplatedDefinition())
        src_.fail(outer.pos, "'" + owner + "<...>::" + ool.member + "' is declared here and not defined - a member "
                             "is declared inside its class");
    it->second.outOfLine.push_back(ool);
    // A specialization made above declared it and may owe bodies: each is defined now and its owed bodies replayed.
    std::vector<TemplateDecl> now;
    for (std::map<std::string, std::vector<TemplateDecl> >::iterator s = tmpl_.memberTemplates_.begin(); s != tmpl_.memberTemplates_.end(); ++s)
        for (TemplateDecl &e : s->second) {
            const Type *of = lookup_.findTypedef(e.ownerTag);     // a specialization's, or the read's (its tag no type's)
            if (!e.defined && !e.classParams.empty() && (of == nullptr || of->templateName() == owner) && memberTemplateDefined(&e, owner))
                now.push_back(e);
        }
    const std::size_t resume = at_;
    for (const TemplateDecl &e : now) tmpl_.definedOutOfLine(e);
    tmpl_.readDeclaration(it->second, sema::Templates::ReadOutOfLine, it->second.outOfLine.size() - 1);     // bound to the class door's read
    at_ = resume;
    return true;
}

// `mt`, declared in a specialization of class template `name`, defined from the out-of-line record of its name and length.
bool Parser::memberTemplateDefined(TemplateDecl *mt, const std::string &name) const {
    const std::map<std::string, TemplateDecl>::const_iterator it = tmpl_.templates_.find(name);
    if (name.empty() || it == tmpl_.templates_.end() || mt->ownerLocal != name || mt->isConstructor) return false;
    for (const TemplateDecl::OutOfLine &o : it->second.outOfLine) {
        if (!o.memberTemplate || o.member != mt->name || o.own.size() != mt->params.size() ||
            o.outer.size() != mt->classParams.size())
            continue;
        for (std::size_t k = 0; k < o.outer.size(); k++)     // the class layer binds by the class's own names at the replay
            if (o.outer[k].name != mt->classParams[k].name)
                src_.fail(o.outer[k].pos, "'" + name + "<...>::" + o.member + "' names the class's parameter '" + o.outer[k].name +
                                          "' where its class says '" + mt->classParams[k].name + "', which is not supported yet");
        for (std::size_t k = 0; k < o.own.size(); k++) {     // [temp.param]/10: the declaration's defaults are the definition's
            TemplateParam p = o.own[k];
            if (p.defBegin == 0) {
                p.defBegin = mt->params[k].defBegin, p.defEnd = mt->params[k].defEnd;
                p.defPattern = mt->params[k].defPattern, p.defUnread = mt->params[k].defUnread;
            }
            mt->params[k] = p;
        }
        mt->afterParams = o.ownAfter;
        mt->defined = mt->outOfLineBody = true;
        return true;
    }
    return false;
}
