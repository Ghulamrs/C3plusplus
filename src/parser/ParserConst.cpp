// The parser: what is evaluated where it is written.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <climits>
#include <cstring>

// [dcl.typedef]/2: `using X = T;` names T as `typedef T X;` would, in whichever scope it stands -
// `prefix` is what the key takes there (a namespace's, a class's tag and "::", or nothing in a block).
bool Parser::aliasDeclaration(const std::string &prefix) {
    if (!peek().is("using")) return false;
    if (peekAt(1).kind != TokenKind::Ident || !(peekAt(2).is("=") || peekAt(2).is("["))) return false;
    at_++;
    const std::size_t pos = peek().pos;
    const std::string name = peek().text;
    at_++;
    skipAttributes();
    expect("=");
    const std::size_t typeAt = peek().pos;
    StorageClass sc;
    const Type *t = specifiers(&sc);
    if (sc != StorageNone)
        src_.fail(typeAt, "an alias declaration names a type, and a storage class is not part of one");
    if (t->unqualified()->kind() == Kind::Deduced)
        src_.fail(typeAt, "an alias declaration names a type, and 'auto' deduces one from an "
                          "initialiser it does not have");
    // `using F = int(int);` - a function type, whose parameter list no declarator reads.
    Declared d{ "", t, typeAt, 0, "" };
    if (peek().is("(") && !atParenInitialiser()) typedefFunctionSuffix(d);
    else d = declarator(t, true);
    if (!d.name.empty())
        src_.fail(d.pos, "an alias declaration names a type, and '" + d.name + "' would declare something "
                         "of that type - write 'using " + name + " = T;' with T a type alone");
    expect(";");
    const std::string key = prefix + name;
    std::unordered_map<std::string, std::size_t>::const_iterator had = lookup_.typedefIndex_.find(key);
    if (had != lookup_.typedefIndex_.end() && lookup_.typedefs_[had->second].type != d.type &&
        lookup_.typedefs_[had->second].name == key)
        src_.fail(pos, "'" + name + "' is declared twice, and not as the same type: it was '" +
                       lookup_.typedefs_[had->second].type->describe() + "' and is now '" + d.type->describe() + "'");
    lookup_.typedefIndex_[key] = lookup_.typedefs_.size();
    lookup_.typedefs_.push_back(TypedefName{ key, d.type });
    return true;
}

// [temp.explicit]/2: `extern template` promises a definition elsewhere, and every specialization here is
// mergeable (weak, COMDAT), so the one it would suppress folds with that one - read and dropped.
bool Parser::externTemplateDeclaration() {
    if (!peek().is("extern") || !peekAt(1).is("template")) return false;
    const std::size_t pos = peek().pos;
    at_ += 2;
    int depth = 0;
    for (;; at_++) {
        if (peek().kind == TokenKind::End) src_.fail(pos, "this 'extern template' declaration never ends");
        if (peek().is("(") || peek().is("[") || peek().is("{")) depth++;
        else if (peek().is(")") || peek().is("]") || peek().is("}")) depth--;
        else if (depth == 0 && peek().is(";")) break;
    }
    at_++;
    return true;
}

// **`= default` and `= delete` sit exactly where `= 0` does**, after the virt-specifiers, and every
// declare* that follows reads which one was written. Outside a class only `= delete` has a meaning.
void Parser::readDefaultedOrDeleted() {
    pendingSpecial_ = SpecialDef::None;
    if (!peek().is("=")) return;
    const bool def = peekAt(1).is("default");
    if (!def && !peekAt(1).is("delete")) return;
    pendingSpecialAt_ = peek().pos;
    pendingSpecial_ = def ? SpecialDef::Defaulted : SpecialDef::Deleted;
    at_ += 2;
    if (def && classStack_.empty())
        src_.fail(pendingSpecialAt_, "'= default' outside the class is not supported yet: a special "
                                     "member defaulted on a later declaration is user-provided, where "
                                     "one defaulted inside its class is the implicit one - write it there");
}

// [dcl.fct.def.delete]/2: a deleted function may not be used, and this is said where the use is.
void Parser::refuseDeleted(const Signature &f, std::size_t pos) const {
    if (!f.deleted) return;
    const std::string name = f.owner.empty() ? f.name : f.owner + "::" + f.name;
    if (f.implicit)
        src_.fail(pos, "'" + name + "' is deleted - the compiler would write it, and [class.copy] or [class.union] "
                       "deletes it: a move written '= default', a base or member whose own is deleted, or a "
                       "union member whose class has its own");
    src_.fail(pos, "'" + name + "' is deleted - it was declared '= delete', and a deleted function "
                   "cannot be called, copied from or taken the address of");
}

// [dcl.fct.def.default]/1: only a special member may be defaulted, and once per class.
void Parser::defaultedMember(DefaultedMember &m, Access access, std::size_t pos, const std::string &what) {
    if (m.is) src_.fail(pos, what + " is defaulted twice");
    m.is = true;
    m.access = access;
}

// What the class wrote `= default` on, or nothing.
Parser::Defaulted Parser::defaultedFor(const std::string &tag) const {
    std::map<std::string, Defaulted>::const_iterator it = defaulted_.find(tag);
    return it != defaulted_.end() ? it->second : Defaulted();
}

// [dcl.constexpr]/4: a C++11 constexpr constructor's body is empty; statements in it are C++14.
void Parser::refuseConstexprConstructorBody(std::size_t parenAt) const {
    std::size_t k = parenAt;
    int depth = 0;
    for (;; k++) {
        const Token &t = peekAt(k);
        if (t.kind == TokenKind::End || (depth == 0 && t.is(";"))) return;
        if (t.is("(") || t.is("[")) depth++;
        else if (t.is(")") || t.is("]")) depth--;
        else if (t.is("{")) {
            const Token &before = peekAt(k - 1);
            if (depth == 0 && before.kind != TokenKind::Ident && !before.is(">")) break;
            depth++;
        } else if (t.is("}")) depth--;
    }
    if (!peekAt(k + 1).is("}")) refuseConstexprConstructorStatement(peekAt(k + 1).pos);
}

// The same rule read off an out-of-line definition's block, where `;`, a typedef, static_assert and `using` are C++11's.
void Parser::refuseConstexprConstructorStatement(std::size_t pos) const {
    src_.fail(pos, "a 'constexpr' constructor with statements in its body is C++14, "
                   "and this compiler is C++11 - [dcl.constexpr]/4 asks for an empty "
                   "body and the work in the initialiser list");
}


// `friend class X;`, or `friend X;` for a class already declared - [class.friend]/2: every member of X reaches
// what `owner` keeps private. An unqualified X not yet declared is declared in the namespace around `owner`,
// [namespace.memdef]/3; a qualified one, `friend class n::X;`, names a class already declared ([class.friend]/3).
void Parser::befriendClass(const std::string &owner, bool keyed) {
    if (keyed) at_++;
    const bool global = peek().is("::") && peekAt(1).kind == TokenKind::Ident;
    if (global) at_++;
    std::size_t namePos = peek().pos;
    std::string name = expectIdent("the class to befriend");
    std::string scope;
    while (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
        at_++;
        scope = name;
        namePos = peek().pos;
        name += "::" + expectIdent("the class to befriend");
    }
    std::string key = name;
    const Type *t = global ? lookup_.findGlobalTypedef(name) : lookup_.findTypedef(name);
    if (t != nullptr) key = t->unqualified()->tag();
    else if (global || !scope.empty())
        src_.fail(namePos, "no class named '" + name.substr(scope.size() + (scope.empty() ? 0 : 2)) +
                           "' in " + (scope.empty() ? std::string("the global namespace")
                                          : (lookup_.findTypedef(scope) != nullptr ? "class '" : "namespace '") + scope + "'") +
                           " - a qualified friend names a class declared before it");
    else if (!namespaceStack_.empty()) key = namespacePrefix() + name;
    friendClasses_[owner].push_back(key);
    expect(";");
}

// `template <class U> friend class Peer;` and `template <class U> friend int peek(Q<U> &);` at `template`: false when not a friend.
bool Parser::befriendTemplate(const std::string &owner, const Type *type) {
    std::size_t k = at_ + 1;
    if (!tokens_[k].is("<")) return false;
    const std::size_t first = at_ + 2;
    for (int angles = 0; k < tokens_.size() && tokens_[k].kind != TokenKind::End; k++) {
        angles += tokens_[k].is("<") ? 1 : tokens_[k].is(">") ? -1 : tokens_[k].is(">>") ? -2 : 0;
        if (angles <= 0) break;
    }
    if (k + 1 >= tokens_.size() || !tokens_[k + 1].is("friend")) return false;
    if (logging_ != nullptr) logging_->kind = MemberRecord::Friend;
    const std::string ns = type != nullptr && type->isSpecialization() ? type->templateNamespace() : namespacePrefix();
    at_ = k + 2;
    const std::size_t fpos = peek().pos;
    if (peek().is("class") || peek().is("struct") || peek().is("union")) {
        at_++;
        const std::string name = expectIdent("the class template to befriend");
        if (!peek().is(";"))
            src_.fail(fpos, "a friend class template named with a qualifier or with arguments is not supported yet");
        friendClasses_[owner].push_back("template " + ns + name);
        at_++;
        return true;
    }
    std::string name;
    for (int round = 0; !peek().is(";"); at_++) {
        if (peek().kind == TokenKind::End) src_.fail(fpos, "this friend declaration has no end");
        if (round == 0 && (peek().is("{") || peek().is("operator") || peek().is("::")))
            src_.fail(fpos, "a friend function template that is defined in its class, an operator or named with a qualifier is not supported yet");
        if (round == 0 && name.empty() && peek().is("(") && tokens_[at_ - 1].kind == TokenKind::Ident) name = tokens_[at_ - 1].text;
        round += peek().is("(") ? 1 : peek().is(")") ? -1 : 0;
    }
    if (name.empty()) src_.fail(fpos, "a friend template declares a class or a function, and this names neither");
    // The friend is the template of this signature, [temp.over.link]/6: its own parameters' names, from `<` to `>`.
    std::vector<std::string> names;
    int angles = 0;
    for (std::size_t j = first, item = first; j <= k; j++) {
        const Token &t = tokens_[j];
        if (j == k || (angles == 0 && t.is(","))) {
            std::size_t e = item;
            while (e < j && !tokens_[e].is("=")) e++;
            std::string own;
            if (e > item + 1 && tokens_[e - 1].kind == TokenKind::Ident) own = tokens_[e - 1].text;
            names.push_back(own);
            item = j + 1;
            continue;
        }
        angles += t.is("<") ? 1 : t.is(">") ? -1 : t.is(">>") ? -2 : 0;
    }
    friends_[owner].push_back("template " + ns + name + " " + templateSignature(names, k + 2));
    at_++;
    return true;
}

// The key befriendTemplate keeps, of a declared function template: every specialization of it maps to this.
std::string Parser::friendTemplateKey(const std::string &ns, const std::string &name, const std::vector<TemplateParam> &params,
                                      std::size_t from) const {
    std::vector<std::string> names;
    for (std::size_t i = 0; i < params.size(); i++) names.push_back(params[i].name);
    return "template " + ns + name + " " + templateSignature(names, from);
}

// Whether the function `key` names is the friend `entry`: the same text, or a template's key with the friend's signature -
// or of the friend's name where no defined template is spelled as the friend is: the spelling only chooses, a doubt grants.
bool Parser::friendIs(const std::string &entry, const std::string &key) const {
    if (entry == key) return true;
    const std::size_t cut = entry.compare(0, 9, "template ") == 0 ? entry.find(' ', 9) : std::string::npos;
    if (cut == std::string::npos || key.compare(0, cut + 1, entry.substr(0, cut + 1)) != 0) return false;
    const std::string full = entry.substr(9, cut - 9);
    const std::size_t colons = full.rfind("::");
    const std::string plain = colons == std::string::npos ? full : full.substr(colons + 2);
    const std::map<std::string, std::vector<TemplateDecl> >::const_iterator set = tmpl_.fnTemplates_.find(plain);
    for (std::size_t i = 0; set != tmpl_.fnTemplates_.end() && i < set->second.size(); i++) {
        const TemplateDecl &d = set->second[i];
        if (d.ns + d.name == full && friendTemplateKey(d.ns, d.name, d.params, d.afterParams) == entry) return false;
    }
    return true;
}

// A read enters that template's definition at `from`: its grant holds to the body's closing brace, and nowhere else.
void Parser::readingFriend(const std::string &key, std::size_t from) {
    readingTemplate_ = key;
    readingFrom_ = readingTo_ = from;
    std::size_t k = from;
    while (k < tokens_.size() && tokens_[k].kind != TokenKind::End && !tokens_[k].is("{") && !tokens_[k].is(";")) k++;
    if (k >= tokens_.size() || !tokens_[k].is("{")) return;
    for (int braces = 0; k < tokens_.size() && tokens_[k].kind != TokenKind::End; k++) {
        braces += tokens_[k].is("{") ? 1 : tokens_[k].is("}") ? -1 : 0;
        if (braces == 0) break;
    }
    readingTo_ = k;
}

// A function template's parameter list as [temp.over.link]/5 compares it: names and qualifiers dropped, each template
// parameter by its place; a parameter holding ( or [ is "?", not compared further. `from` is the declaration's start.
std::string Parser::templateSignature(const std::vector<std::string> &names, std::size_t from) const {
    std::size_t k = from;
    while (k < tokens_.size() && tokens_[k].kind != TokenKind::End && !tokens_[k].is(";") && !tokens_[k].is("{") &&
           !(tokens_[k].is("(") && k > 0 && tokens_[k - 1].kind == TokenKind::Ident)) k++;
    if (k >= tokens_.size() || !tokens_[k].is("(")) return "?";
    std::string sig = std::to_string(names.size()) + "(";
    std::vector<std::size_t> one;
    int depth = 0;
    for (k++; k < tokens_.size() && tokens_[k].kind != TokenKind::End; k++) {
        const Token &t = tokens_[k];
        if (depth == 0 && (t.is(")") || t.is(","))) {
            sig += signatureParameter(names, one) + ",";
            one.clear();
            if (t.is(")")) break;
            continue;
        }
        depth += t.is("(") || t.is("[") || t.is("{") || t.is("<") ? 1 : t.is(")") || t.is("]") || t.is("}") || t.is(">") ? -1 : t.is(">>") ? -2 : 0;
        one.push_back(k);
    }
    return sig;
}

// Which template parameter `text` names, by its place; names.size() when none.
static std::size_t signaturePlace(const std::vector<std::string> &names, const std::string &text) {
    std::size_t i = 0;
    while (i < names.size() && names[i] != text) i++;
    return i;
}

// One parameter of it, the tokens at `one`: its default and its name left out, `void` alone and nothing the same.
std::string Parser::signatureParameter(const std::vector<std::string> &names, const std::vector<std::size_t> &one) const {
    std::size_t n = 0;
    while (n < one.size() && !tokens_[one[n]].is("=")) n++;
    if (n == 0 || (n == 1 && tokens_[one[0]].is("void"))) return std::string();
    bool typed = false;     // a type's name stands before the last token, so an identifier there is the parameter's name
    for (std::size_t i = 0; i < n; i++) {
        const Token &t = tokens_[one[i]];
        if (t.is("(") || t.is("[")) return "?";
        const bool key = t.is("const") || t.is("volatile") || t.is("typename") || t.is("class") || t.is("struct") ||
                         t.is("enum") || t.is("union");
        if (i + 1 < n && (t.kind == TokenKind::Ident || (t.kind == TokenKind::Keyword && !key))) typed = true;
    }
    const Token &last = tokens_[one[n - 1]];
    if (typed && last.kind == TokenKind::Ident && signaturePlace(names, last.text) == names.size()) {
        const Token &p = tokens_[one[n - 2]];
        if (!p.is("::") && !p.is("typename") && !p.is("class") && !p.is("struct") && !p.is("enum") && !p.is("union")) n--;
    }
    std::string out;
    for (std::size_t i = 0; i < n; i++) {
        const Token &t = tokens_[one[i]];
        if (t.is("::") || t.is("typename") || t.is("class") || t.is("struct") || t.is("enum") || t.is("union")) continue;
        if (t.kind == TokenKind::Ident && i + 1 < n && tokens_[one[i + 1]].is("::")) continue;
        const std::size_t place = signaturePlace(names, t.text);
        if (t.kind == TokenKind::Ident && place != names.size()) out += "$" + std::to_string(place);
        else out += t.text;
        out += " ";
    }
    return out;
}

// Is the code being read inside a member of a class `cls` befriended - or of a class nested in one?
bool Parser::isFriendClassOf(const Type *cls) const {
    if (cls == nullptr) return false;
    std::map<std::string, std::vector<std::string> >::const_iterator it =
        friendClasses_.find(cls->unqualified()->tag());
    if (it == friendClasses_.end()) return false;
    const Type *here[3] = { currentClass_, classStack_.empty() ? nullptr : classStack_.back(), lambdaScope() };
    for (const Type *h : here)
        // A local class has its member function's access, [class.access]/2, so its outer class counts too.
        for (const Type *l = h; l != nullptr;) {
            for (const Type *c = l; c != nullptr; c = c->enclosing())
                for (std::size_t i = 0; i < it->second.size(); i++)
                    if (c->unqualified()->tag() == it->second[i] ||
                        (c->isSpecialization() && "template " + c->templateNamespace() + c->templateName() == it->second[i])) return true;
            std::map<std::string, const Type *>::const_iterator in = localClassOuter_.find(l->unqualified()->tag());
            l = in != localClassOuter_.end() ? in->second : nullptr;
        }
    return false;
}

// The implicit member a `= default` stands for was declared public; it takes the access it was written under.
void Parser::applyDefaultedAccess(const std::string &tag, const Type *type) {
    std::map<std::string, Defaulted>::const_iterator it = defaulted_.find(tag);
    if (it == defaulted_.end()) return;
    const Defaulted &df = it->second;
    if (const Signature *f = classes_.defaultConstructorOf(type))
        if (df.defaultCtor.is) lookup_.functions_[lookup_.functions_.indexOf(f)].access = df.defaultCtor.access;
    if (const Signature *f = classes_.copyConstructorOf(type))
        if (df.copyCtor.is) lookup_.functions_[lookup_.functions_.indexOf(f)].access = df.copyCtor.access;
    if (const Signature *f = classes_.moveConstructorOf(type))
        if (df.moveCtor.is) lookup_.functions_[lookup_.functions_.indexOf(f)].access = df.moveCtor.access;
    if (const Signature *f = classes_.copyAssignOf(type))
        if (df.copyAssign.is) lookup_.functions_[lookup_.functions_.indexOf(f)].access = df.copyAssign.access;
    if (const Signature *f = destructorOf(type))
        if (df.dtor.is) lookup_.functions_[lookup_.functions_.indexOf(f)].access = df.dtor.access;
}

// cx-m87s: whether a read's `id` names a constant a binding may give another value: a class's folded static, a local enumerator.
bool Parser::foldedInRead(syntax::NodeId id) const {
    if (!patternBody_ || !id.valid()) return false;
    const std::unordered_map<std::uint32_t, Resolved>::const_iterator r = resolutions_.find(id.v);
    const std::unordered_map<std::uint32_t, std::pair<std::uint32_t, long long> >::const_iterator own = blockValues_.find(id.v);
    bool found = r != resolutions_.end() && r->second.what == Resolved::StaticMember;
    if (own != blockValues_.end()) found = valueWaits(syntax::NodeId(own->second.first)) || foldedInRead(syntax::NodeId(own->second.first));
    for (std::uint32_t c = 0; !found && c < syntaxTree_.node(id).count; c++) found = foldedInRead(syntaxTree_.child(id, c));
    return found;
}

bool Parser::staticAssertion() {
    if (!peek().is("static_assert")) return false;
    const std::size_t pos = peek().pos, at = at_;
    at_++;
    expect("(");

    const std::size_t condAt = peek().pos;
    // A pattern's condition over its parameters is kept, not folded: instantiation's to assert.
    const bool kept = patternBody_ && dependentAhead(false);
    ExprPtr cond = decay(conditional());
    const syntax::NodeId node = syn(cond);     // R3 3R-i: a class body's, its `,` and node on its record (3k); decay keeps it
    if (logging_ != nullptr && logging_->start == at && peek().is(",")) logging_->assertComma = at_, logging_->assertCond = node.v;
    long long value = 1;
    // A condition over a waiting value (a local enumerator over sizeof(T)) is the binding's to fold: assertWaits_ below.
    const bool waits = !kept && !currentFunction_.empty() && valueWaits(node);
    if (!kept && !waits && !constant_.fold(*cond, &value, condAt))
        src_.fail(condAt, "the condition of a 'static_assert' has to be a "
                          "constant the compiler can work out here, and this "
                          "is not one");

    if (peek().is(")"))
        src_.fail(peek().pos, "a 'static_assert' with no message is C++17 - "
                              "write the message this one would have printed, "
                              "'static_assert(cond, \"why\")'");
    expect(",");

    if (peek().kind != TokenKind::Str)
        src_.fail(peek().pos, "the message of a 'static_assert' has to be "
                              "written out as a string literal - it is printed "
                              "by the compiler, so there is no program running "
                              "to read a variable");
    std::string message = peek().text;
    at_++;
    while (peek().kind == TokenKind::Str) {   // "a" "b" is one literal
        message += peek().text;
        at_++;
    }

    expect(")");
    expect(";");

    if (!kept && value == 0) src_.fail(pos, "static assertion failed: " + message);
    // cx-m87aj: a body's condition that waits is kept by its node, asserted under each binding by Templates::casesUnder.
    const bool bound = !currentFunction_.empty() && node.valid() && (kept || waits);
    if (bound) assertWaits_.insert(node.v);
    else if (!kept && !currentFunction_.empty() && foldedInRead(node)) standInLost_ = true;     // the binding's value to assert, by the replay
    return true;
}

// **The exception specification, and the one thing it does not touch.** In C++11 it is
// *not* part of the function's type - measured, both spellings mangle alike - so what
// it buys is `noexcept(e)`, or `throw(T...)`'s list, kept in pendingSpec_ for the definition.
bool Parser::exceptionSpecification() {
    skipAttributes();
    pendingSpec_ = DynamicSpec();
    bool noexc = false;
    if (consume("noexcept")) {
        noexc = true;
        if (consume("(")) {
            const long long value = constantExpression("a constant in 'noexcept('");
            expect(")");
            noexc = value != 0;
        }
    } else if (peek().is("throw") && peekAt(1).is("(")) {
        const std::size_t at = peek().pos;
        at_ += 2;
        if (consume(")")) {
            noexc = true;
        } else {
            pendingSpec_.written = true;
            pendingSpec_.pos = at;
            do {
                const std::size_t tpos = peek().pos;
                StorageClass sc;
                const Type *t = declarator(specifiers(&sc), true).type;
                if (peek().is("..."))
                    src_.fail(peek().pos, "a pack expansion in a dynamic exception specification is not "
                                          "supported yet - write the types out");
                pendingSpec_.types.push_back(adjustedSpecType(t, tpos));
            } while (consume(","));
            expect(")");
        }
    }
    readVirtSpecifiers();
    readDefaultedOrDeleted();
    return noexc;
}

// [except.spec]/2: a reference names its referent, an array or a function decays, and the
// top-level qualifiers go - what is left must be complete, or point at a complete type or void.
const Type *Parser::adjustedSpecType(const Type *t, std::size_t pos) {
    if (t->isRValueReference())
        src_.fail(pos, "an rvalue reference type is not allowed in an exception specification - [except.spec]/2");
    if (t->isReference()) t = t->referent();
    if (t->isArray()) t = types_.pointerTo(t->pointee());
    else if (t->isFunction()) t = types_.pointerTo(t);
    t = t->unqualified();
    if (patternOnly_) return t;
    const Type *named = (t->isPointer() ? t->pointee() : t)->unqualified();
    if (named->kind() == Kind::TemplateParam || named->kind() == Kind::DependentMember) return t;
    if (!named->isVoid() && !named->isComplete())
        src_.fail(pos, "'" + named->describe() + "' is incomplete, and an exception specification may "
                       "only name a complete type, or a pointer or reference to one - [except.spec]/2");
    return t;
}

// **`override` and `final` are contextual and follow the exception specification** - [class.mem]. Inside a
// class body they are recorded for the declaration being read; a held body's replay has already checked
// them and steps over; anywhere else - a free function, an out-of-line definition - they are ill-formed.
void Parser::readVirtSpecifiers() {
    pendingVirt_ = VirtSpecifiers();
    while (peek().is("override") || peek().is("final")) {
        const bool ov = peek().is("override");
        VirtSpecifiers &v = pendingVirt_;
        if ((ov && v.isOverride) || (!ov && v.isFinal))
            src_.fail(peek().pos, std::string("'") + peek().text + "' is written twice");
        if (ov) { v.isOverride = true; v.overrideAt = peek().pos; }
        else    { v.isFinal = true;    v.finalAt = peek().pos; }
        if (classStack_.empty() && !replayingInline_)
            src_.fail(peek().pos, std::string("'") + peek().text + "' can only be written on a "
                                  "member function's declaration inside its class - "
                                  "[class.mem] - and this declaration is outside one");
        at_++;
    }
    if (!classStack_.empty()) return;
    pendingVirt_ = VirtSpecifiers();
}

// A constructor, a static member or a data member may carry neither word.
void Parser::refuseVirtSpecifiers(const char *what) {
    const VirtSpecifiers v = takeVirtSpecifiers();
    if (v.isOverride)
        src_.fail(v.overrideAt, std::string("'override' marks a virtual member function, and ") + what +
                                " cannot be virtual");
    if (v.isFinal)
        src_.fail(v.finalAt, std::string("'final' marks a virtual member function, and ") + what +
                             " cannot be virtual");
}

void Parser::refuseConvertedConstant(const Type *given, const Type *to, std::size_t pos) const {
    if (given == nullptr || to == nullptr || rules().integerConvertsToEnumeration() || dependentType(to)) return;
    const Type *from = given->unqualified(), *want = to->unqualified();
    if (from == want) return;
    if (from->isScopedEnumeration() && !want->isEnumeration()) refuseScopedConversion(from, want, pos);
    if (patternBody_ && dependentType(from)) return;
    auto shown = [](const Type *t) {
        return t->isScopedEnumeration() ? "enum class " + t->enumTag() : t->isEnumeration() ? "enum " + t->enumTag() : t->describe();
    };
    if (want->isEnumeration() && from->isArithmetic())
        src_.fail(pos, "'" + shown(from) + "' does not convert to '" + shown(want) + "' implicitly - only a cast makes a value of an "
                       "enumeration from a number or another enumeration, [dcl.enum]/10");
    if (want->isPointer() && from->isEnumeration())
        src_.fail(pos, "'" + shown(from) + "' does not convert to '" + shown(want) + "' - an enumerator is no null pointer constant, "
                       "which is an integer's 0 or 'nullptr', [conv.ptr]/1");
}

// `to` null: no conversion is asked about, only that the expression is a constant.
long long Parser::constantExpression(const char *what, bool *dependent, syntax::NodeId *node, const Type *to, const Type **typed) {
    std::size_t pos = peek().pos;
    ExprPtr e = decay(conditional());
    if (node != nullptr) *node = syn(e);
    if (typed != nullptr && e) *typed = e->type();
    if (e) refuseConvertedConstant(e->type(), to, pos);
    long long v;
    const bool standIn = valueDependentRead(syn(e));
    if (standIn) noteValueUse(ValueFolded);
    if (dependent == nullptr && node == nullptr && !currentFunction_.empty() && valueWaits(syn(e))) standInLost_ = true;
    // [temp.dep.constexpr]/2: a type-dependent one (`sizeof(T) * 2`, the read's zero of a dependent type) is value-dependent too.
    if (dependent != nullptr) *dependent = standIn || (patternBody_ && e && dependentType(e->type()));
    const sema::Constexpr::StandIn hold(constant_, standIn);
    if (!constant_.fold(*e, &v, pos))
        src_.fail(pos, std::string("expected ") + what + ", and this is not an integer constant expression");
    return v;
}

// A read that must have a constant to go on takes a value-dependent one at the binding's stand-in, marked (M8rev L2).
bool Parser::valueDependentRead(syntax::NodeId id) const {
    return patternBody_ && syntaxTree_.holds(id, syntax::ValueDependent);
}

// [temp.dep.expr]/3: whether the tokens from `from` to here name an unnamed enumeration over the parameters, in a read, or, under
// a binding, one of another integer than int, the read's.
bool Parser::namesUnnamedEnum(std::size_t from) const {
    for (; from < at_; from++) {
        const EnumConst *const e = tokens_[from].kind == TokenKind::Ident ? lookup_.findEnum(tokens_[from].text) : nullptr;
        if (e != nullptr && (patternBody_ ? e->typeWaits : e->type != nullptr && !e->type->isEnumeration() && e->type->kind() != Kind::Int)) return true;
    }
    return false;
}

// cx-mend10: value-dependent whole, as [temp.dep.constexpr] has it: by a mark, or by a dependent `sizeof` or cast, a `sizeof...`
// counted by no length, or a const local made from one, which carry none; the read's fold of it is a stand-in.
bool Parser::valueWaits(syntax::NodeId id) const {
    if (!patternBody_ || !id.valid()) return false;
    const syntax::Node n = syntaxTree_.node(id);
    if ((n.marks & (syntax::ValueDependent | syntax::TypeDependent | syntax::DependentName)) != 0) return true;
    if (n.kind == syntax::Kind::Sizeof)
        return sizeofTypes_.count(id.v) != 0 || (syntaxTree_.text(id).compare(0, 9, "sizeof...") == 0 && packSized_.count(id.v) == 0);
    const Local *const l = n.kind == syntax::Kind::Name ? lookup_.findLocal(syntaxTree_.text(id)) : nullptr;
    const std::unordered_map<std::uint32_t, const Type *>::const_iterator to = castTypes_.find(id.v);
    bool waits = (l != nullptr && l->waits) || (to != castTypes_.end() && dependentType(to->second));
    const std::unordered_map<std::uint32_t, std::pair<std::uint32_t, long long> >::const_iterator own = blockValues_.find(id.v);
    waits = waits || (own != blockValues_.end() && valueWaits(syntax::NodeId(own->second.first)));     // a local enumerator's `= e`
    for (std::uint32_t c = 0; !waits && c < n.count; c++) waits = valueWaits(syntaxTree_.child(id, c));
    return waits;
}

// cx-m87ck: whether an enumerator's value takes sizeof's type: a `sizeof` in it, or one of `wide`, its enumeration's own of that type.
bool Parser::sizedOver(syntax::NodeId id, const std::set<std::string> &wide) const {
    const syntax::Node n = syntaxTree_.node(id);
    bool sized = n.kind == syntax::Kind::Sizeof || (n.kind == syntax::Kind::Name && wide.count(syntaxTree_.text(id)) != 0);
    for (std::uint32_t c = 0; !sized && c < n.count; c++) sized = sizedOver(syntaxTree_.child(id, c), wide);
    return sized;
}

// And an operator in it that an unsigned operand makes another value than an int's.
bool Parser::mayWrap(syntax::NodeId id) const {
    const syntax::Node n = syntaxTree_.node(id);
    const std::string &text = syntaxTree_.text(id);
    bool wraps = (n.kind == syntax::Kind::Unary || n.kind == syntax::Kind::Binary) && (text == "-" || text == "~");
    for (std::uint32_t c = 0; !wraps && c < n.count; c++) wraps = mayWrap(syntaxTree_.child(id, c));
    return wraps;
}

// The same types, in any order and however often each is written.
bool sema::DynamicSpec::sameSet(const DynamicSpec &o) const {
    auto within = [](const std::vector<const Type *> &a, const std::vector<const Type *> &b) {
        for (const Type *t : a) {
            bool found = false;
            for (const Type *u : b) found = found || t == u || t->describe() == u->describe();
            if (!found) return false;
        }
        return true;
    };
    return within(types, o.types) && within(o.types, types);
}

// ---------------------------------------------------------------- constant objects
// **[expr.const]/2 lets a literal class's object be worked out while compiling**: a constexpr
// constructor's lowered body runs over its scalar leaves, a pointer being object and offset. A
// bit-field, an address, a union read through another member: none folds, and the need is refused.
