// The parser: types as they are written. Class, struct, union and enum definitions,
// the declaration specifiers in front of a declarator, and the declarator itself -
// the part of C++ grammar that reads inside out, and why this file is not smaller.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Operator.h"
#include "../Source.h"

#include <climits>
#include <cstring>

// `T::type`, `Value<T>::type` - a member type reached through something that is
// already a type. **In a pattern the answer is a dependent member and not a
// lookup**; elsewhere it is looked up, and not finding it is what SFINAE is made of.
const Type *Parser::memberTypeWalk(const Type *t) {
    while (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
        const std::string member = peekAt(1).text;
        if (patternOnly_ && dependentType(t)) {
            at_ += 2;
            // [temp.dep.type]/4: `typename One<X>::type One<X>::get()` names the type the class being read declares, as its declaration does.
            if (currentClass_ == nullptr && classStack_.empty() && tmpl_.readsClass(t) && lookup_.typedefIndex_.count(t->tag() + "::" + member) != 0) {
                t = lookup_.lookupInClass(t, member);
                continue;
            }
            t = types_.dependentMember(t, member);
            continue;
        }
        if (!t->isStructOrUnion()) break;
        const Type *found = lookup_.lookupInClass(t, member);
        if (found == nullptr) refuseHeldClass(t, nullptr);     // cx-m87at: `Sel<int>::type`, Sel<int> made below the read, which is made again
        // A member that exists and is not a type reads differently from a name the class lacks.
        // Inside sizeof or decltype this only tells parenHoldsTypeId the operand is an expression.
        if (found == nullptr && t->findMember(member) != nullptr)
            src_.fail(peekAt(1).pos, "'" + member + "' is a data member of '" + t->tag() +
                                     "', not a type");
        // A static data member reached through a template's argument list,
        // `Box<int>::count`, is the refusal EXCLUSIONS names - not a missing
        // type (the cl review's A23); a typedef for the instantiation reaches it.
        if (found == nullptr && t->isSpecialization() && t->findStaticMember(member) != nullptr &&
            (peekAt(2).is("=") || peekAt(2).is(";")))
            src_.fail(peekAt(1).pos, "'" + t->tag() + "::" + member + "' names a static "
                                     "member through the template's argument list, which "
                                     "is not supported yet - a typedef for '" + t->tag() +
                                     "' reaches it: typedef " + t->tag() + " B; B::" + member);
        if (found == nullptr)
            src_.fail(peekAt(1).pos, "'" + t->tag() + "' has no member type "
                                     "called '" + member + "'");
        checkNestedAccess(t, member, found, 2, peekAt(1).pos);
        at_ += 2;
        t = found;
    }
    return t;
}

// A member function template at `template` in the body of class `tag`: recorded under the binding its class is made under
// (instantiatingParams_), for the replay and for a class made from the read alike (M8.3), the one path both declare it by.
void Parser::memberTemplate(const std::string &tag, const std::string &local, Access access) {
    TemplateDecl mt;
    mt.isMember = true;
    mt.start = at_;
    at_++;
    if (!peek().is("<"))
        src_.fail(peek().pos, "explicit instantiation in a class is not "
                              "supported yet");
    templateParameters(mt.params);
    refuseAfterPack(mt.params);
    mt.afterParams = at_;
    if (logging_ != nullptr) logging_->kind = peek().is("friend") ? MemberRecord::Friend : logging_->kind, logging_->usingWritten = peek().is("using");
    mt.pos = peek().pos;
    if (peek().is("struct") || peek().is("class") || peek().is("union"))
        src_.fail(peek().pos, "a member class template is not supported "
                              "yet - only member function templates are");
    // The member's name: the identifier at depth 0 immediately before
    // the parameter list's '(' - the return type's own '<...>' is nested.
    std::string mname;
    int depth = 0, inner = 0;     // inner: the brackets among them, in which `>` is the operator ([temp.names]/3)
    for (std::size_t i = at_; i + 1 < tokens_.size(); i++) {
        const Token &t = tokens_[i];
        // **An operator's name is not one token**, and it is spelled
        // before the parameter list rather than being an identifier.
        if (depth == 0 && t.is("operator")) {
            if (tokens_[i + 1].is("(") && i + 2 < tokens_.size() &&
                tokens_[i + 2].is(")"))
                mname = "operator()";
            else if (tokens_[i + 1].is("[") && i + 2 < tokens_.size() &&
                     tokens_[i + 2].is("]"))
                mname = "operator[]";
            else
                mname = "operator" + tokens_[i + 1].text;
            break;
        }
        if (depth == 0 && t.is("(")) break;
        if (depth == 0 && t.is(";")) break;
        if (t.is("(") || t.is("[") || t.is(")") || t.is("]")) { const int by = t.is("(") || t.is("[") ? 1 : -1; depth += by; inner += by; }
        else if (inner == 0 && t.kind == TokenKind::Punct) depth += t.is("<") ? 1 : t.is(">") ? -1 : t.is(">>") ? -2 : 0;
        else if (depth == 0 && t.kind == TokenKind::Ident) mname = t.text;
    }
    if (mname.empty())
        src_.fail(mt.pos, "a member function template needs a name");
    // **A constructor template is named by the class's own name** - `template <size_t K>
    // CMatrix<M, N>(const CVector<K> &)` - and keyed with the other constructors.
    if (mname == local) {
        if (tokens_[mt.afterParams].is("explicit")) { mt.isExplicit = true; mt.afterParams++; }   // replayed past
        mt.isConstructor = true;
        mname = localOf(tag);
    }
    mt.name = mname;
    mt.ownerLocal = local;
    mt.memberAccess = access;
    mt.ownerTag = tag;
    if (mt.ns.empty()) mt.ns = namespacePrefix();   // its signature's and defaults' names are read there
    mt.ownerType = nullptr;    // filled at instantiation from the tag
    // A member of a class template: capture the class's own parameters
    // and this instantiation's binding, so both layers bind at replay.
    mt.classParams = instantiatingParams_;
    mt.classBinding = instantiatingBinding_;
    mt.classValues = instantiatingValues_;
    // The class's packs too, bound while its body is read - left out, `Args...` read empty, silently.
    mt.classPacks.assign(mt.classParams.size(), PackMembers());
    for (std::size_t i = 0; i < mt.classParams.size(); i++)
        if (mt.classParams[i].isPack) {
            auto bound = packs_.find(mt.classParams[i].name);
            if (bound != packs_.end()) {
                mt.classPacks[i] = PackMembers(bound->second.types);
                mt.classPacks[i].values = bound->second.values;
            }
        }
    at_ = mt.afterParams;
    std::pair<std::size_t, std::size_t> held;
    mt.defined = skipTemplatedDefinition(nullptr, nullptr, &held);
    if (held.second != 0) logBody(held.first, held.second);
    if (!mt.defined && mt.isConstructor)
        src_.fail(mt.pos, "a constructor template declared inside its class must be defined there too - "
                          "an out-of-line one is not supported yet");
    // Its `static`, which a definition at namespace scope does not repeat.
    for (std::size_t i = mt.afterParams; !tokens_[i].is("(") && !tokens_[i].is(";"); i++)
        if (tokens_[i].is("static")) mt.staticMember = true;
    if (!mt.defined) mt.declaredAt = mt.afterParams;
    // The pattern Itanium spells, read once here under the class's binding: its own parameters stand for themselves (M8.2).
    // R3 3R-h: in a class read's own body its parameters come after the class's, so the class door substitutes the class's alone.
    mt.layered = logging_ != nullptr && !nestedLogging_;
    std::vector<const Type *> self(mt.params.size());
    for (std::size_t i = 0; i < self.size(); i++) self[i] = types_.templateParam(static_cast<int>((mt.layered ? mt.classParams.size() : 0) + i));
    std::string patternName;
    patternQuals_ = PatternQuals();
    mt.pattern = readTemplateDeclaration(mt, self, std::vector<long long>(self.size(), 0), &patternName);
    mt.patternTopConst = writtenConst(mt.pattern);
    mt.patternConst = patternQuals_.isConst;
    mt.patternRef = patternQuals_.ref;
    mt.patternPlain = !patternQuals_.other;     // [temp.mem]/2: no local class has one
    for (std::size_t i = 0; i < pendingDefaults_.size(); i++) mt.patternPlain = mt.patternPlain && pendingDefaults_[i] == 0;
    for (std::size_t i = mt.afterParams; mt.patternPlain && !tokens_[i].is("(") && !tokens_[i].is(";"); i++)
        mt.patternPlain = !tokens_[i].is("constexpr");
    memberDefaultsRead(mt, self);
    if (!mt.defined && !mt.classParams.empty()) memberTemplateDefined(&mt, instantiatingName_);
    tmpl_.memberTemplates_[tag + "::" + mname].push_back(mt);
}


// R3 3R-a: `enum { ... };` or `enum E { ... };` at `at`, after a member's end, its braces holding no brace and ended by `};`.
bool Parser::plainEnum(std::size_t at) const {
    const Token &was = tokens_[at - 1];
    const bool named = tokens_[at + 1].kind == TokenKind::Ident && tokens_[at + 2].is("{");
    std::size_t close = at + (named ? 3 : 2);
    while (close + 1 < tokens_.size() && !tokens_[close].is("}") && !tokens_[close].is("{") && !tokens_[close].is(";")) close++;
    return (was.is(";") || was.is("{") || was.is("}") || was.is(":")) && (named || tokens_[at + 1].is("{")) && tokens_[close].is("}") &&
           tokens_[close + 1].is(";");
}

// R3 3R-b: the static data member just declared, its name before `at_` and any bounds, as staticsFromRead reads it.
void Parser::logStatic(const std::string &name, bool cx) {
    std::size_t at = at_;
    while (at > 0 && tokens_[at - 1].is("]"))
        for (int depth = 0; at > 0; ) {
            at--;
            depth += tokens_[at].is("]") ? 1 : tokens_[at].is("[") ? -1 : 0;
            if (depth == 0) break;
        }
    logging_->placed.push_back(StaticPlace{ name, at_, at > 0 ? tokens_[at - 1].pos : 0, cx, 0, 0, 0 });
}

// R3 3R-b: the `typedef` of the declaration being read, from its record's start, with the two shapes staticsFromRead reads by path.
void Parser::logTypedef() {
    std::size_t t = logging_->start;
    while (t < at_ && !tokens_[t].is("typedef")) t++;
    if (t >= at_) return;
    TypedefPlace p{ t, true, std::string(), std::string(), std::string(), {} };
    std::size_t e = t + 1;
    for (int angles = 0; e < tokens_.size() && !tokens_[e].is(";"); e++) {
        const Token &k = tokens_[e];
        angles += k.is("<") ? 1 : k.is(">") ? -1 : k.is(">>") ? -2 : 0;
        p.one = p.one && !k.is("(") && !k.is("{") && !(angles == 0 && k.is(","));
    }
    if (e < tokens_.size()) p.last = tokens_[e - 1].text;
    if (t + 3 < tokens_.size() && tokens_[t + 2].is("<")) {
        p.head = tokens_[t + 1].text;
        std::size_t a = t + 3;
        for (int angles = 1; a < tokens_.size() && angles > 0 && !tokens_[a].is(";"); a++) {
            angles += tokens_[a].is("<") ? 1 : tokens_[a].is(">") ? -1 : tokens_[a].is(">>") ? -2 : 0;
            p.angled.push_back(tokens_[a].text);
        }
        if (a + 1 < tokens_.size() && tokens_[a + 1].is(";")) p.angledName = tokens_[a].text;
    }
    logging_->typedefsAt.push_back(p);
}

// R3 3R-l step 7: at the body's `}` (`end`), each token Templates' namedLater walks, on the record that holds it; step 9: the
// read's own head from `from` (its start) to its first record on `head`, for classShape's second scan.
void Parser::logOutline(std::vector<MemberRecord> &log, std::size_t end, std::size_t from, ReadHead *head) const {
    for (std::size_t i = head != nullptr ? from : log.empty() ? end : log.front().start, r = 0; i < end && i < tokens_.size(); i++) {
        while (r + 1 < log.size() && log[r + 1].start <= i) r++;
        const Token &w = tokens_[i], &was = tokens_[i - 1];
        const bool body = w.is("{") && (was.is(")") || was.is("const") || was.is("volatile") || was.is("override") || was.is("noexcept"));
        const char what = body ? 'b' : w.is("{") ? '{' : w.is("}") ? '}' : w.is(";") ? ';' : w.is("static") || w.is("typedef") ? 's' :
                          w.kind == TokenKind::Ident ? 'i' : '\0';
        if (what != '\0')
            (log.empty() || i < log.front().start ? head->outline : log[r].outline).push_back(sema::OutlineMark{ i, what,
                what == 'i' && i + 1 < tokens_.size() && tokens_[i + 1].is("<"), what == 'i' ? w.text : std::string(),
                what == 'i' && was.is("[") && i + 1 < tokens_.size() && tokens_[i + 1].is("]") });
    }
    for (MemberRecord &r : log)     // 3R-l step 8: where each static's `= v` or `{...}` ends, as Templates' staticShape asks
        for (StaticPlace &p : r.placed) {
            std::size_t k = p.after;
            for (std::size_t depth = 0; k < tokens_.size() && (tokens_[p.after].is("=") || tokens_[p.after].is("{")); k++) {
                const Token &w = tokens_[k];
                depth += w.is("(") || w.is("{") || w.is("[");
                if ((w.is(")") || w.is("}") || w.is("]")) && depth > 0 && --depth == 0 && w.is("}")) break;
                if (depth == 0 && (w.is(";") || w.is(","))) break;
            }
            p.initTo = k;
        }
}

// R3 3R-c: at the read's `}`, each `struct N { ... };` staticsFromRead reads by path, on the record that holds its key: at any
// access (cx-m87ax: the made one takes the read's), no template in it (cx-m87k: N named anywhere, declareAhead);
// cx-m87bc: a member template after it too, which templatesFromRead declares under the made class as before.
void Parser::logNested(std::vector<MemberRecord> &log, std::size_t start) const {
    std::size_t open = start, end = start;
    while (open < tokens_.size() && !tokens_[open].is("{") && !tokens_[open].is(";")) open++;
    if (!(tokens_[start].is("struct") || tokens_[start].is("class")) || open >= tokens_.size() || !tokens_[open].is("{")) return;
    for (int depth = 0; end < tokens_.size(); end++)
        if ((depth += tokens_[end].is("{") ? 1 : tokens_[end].is("}") ? -1 : 0) == 0 && end > open) break;
    for (std::size_t t = open + 1; t < end; t++) {
        const Token &k = tokens_[t];
        if (k.is("{") || k.is("(") || k.is("[")) {     // a member function's body or an initialiser: not this level
            for (int depth = 0; t < end; t++)
                if ((depth += tokens_[t].is("{") || tokens_[t].is("(") || tokens_[t].is("[") ? 1 :
                              tokens_[t].is("}") || tokens_[t].is(")") || tokens_[t].is("]") ? -1 : 0) == 0) break;
            continue;
        }
        if (!(k.is("struct") || k.is("class")) || tokens_[t + 1].kind != TokenKind::Ident || !tokens_[t + 2].is("{")) continue;
        std::size_t close = t + 2;
        for (int inner = 0; close < end; close++)
            if ((inner += tokens_[close].is("{") ? 1 : tokens_[close].is("}") ? -1 : 0) == 0) break;
        bool plain = close + 1 < end && tokens_[close + 1].is(";");
        // cx-m87cg: `struct N { ... } a, *b, c[2];`, nothing before the key: its data members are the class's own records
        if (!plain && (tokens_[t - 1].is("{") || tokens_[t - 1].is("}") || tokens_[t - 1].is(";") || tokens_[t - 1].is(":"))) {
            std::size_t d = close + 1;
            for (int bound = 0; d < end && (bound != 0 || tokens_[d].kind == TokenKind::Ident || tokens_[d].is("*") || tokens_[d].is(",") || tokens_[d].is("[")); d++)
                bound += tokens_[d].is("[") ? 1 : tokens_[d].is("]") ? -1 : 0;
            plain = d < end && tokens_[d].is(";");
        }
        for (std::size_t i = t + 3; i < close && plain; i++) {
            const Token &n = tokens_[i];
            plain = !(n.is("template") || n.is("friend") || n.is("virtual") || n.is("union") || n.is("using") || n.is("constexpr") ||
                      ((n.is("default") || n.is("delete")) && tokens_[i - 1].is("=")) ||     // no `default:`, no `delete p;` of a body
                      ((n.is("struct") || n.is("class")) && !(tokens_[i + 1].kind == TokenKind::Ident && tokens_[i + 2].is("{"))));
        }
        MemberRecord *on = nullptr;
        for (MemberRecord &r : log) if (r.start <= t) on = &r;
        if (plain && on != nullptr) on->nested.push_back(std::make_pair(t, close)), on->nestedNames.push_back(std::make_pair(tokens_[t + 1].text, tokens_[t].pos));
        t = close;
    }
}

// `#pragma pack(n)` caps an alignment at n; 0 is no pack.
namespace { struct Packed { static int to(int a, int cap) { return cap != 0 && a > cap ? cap : a; } }; }

const Type *Parser::structOrUnionSpecifier(Kind kind, bool isClass) {
    const char *what = isClass ? "class" : (kind == Kind::Struct ? "struct" : "union");
    skipAttributes();
    std::size_t pos = peek().pos;
    // `#pragma pack(n)` in force here caps every alignment the layout reads.
    const int pack = src_.packAt(pos);
    const unsigned alignasFrom = alignasRead_;
    unsigned alignasLaid = 0;     // those of its members the made class lays
    if (pack != 0 && !target_.loadsUnaligned())
        src_.fail(pos, std::string("this ") + what + " is under '#pragma pack(" +
                       std::to_string(pack) + ")', and the C6000 backend loads words "
                       "aligned only - a packed member is not supported for this "
                       "target yet");

    // `struct alignas(16) S` - the class's own alignment, folded into the
    // layout below as if a member had asked for it.
    int classAlign = 0;
    while (peek().is("alignas")) {
        int a = alignasSpecifier();
        if (a > classAlign) classAlign = a;
    }

    // **`struct lib::P *` and `struct lib::Box<char> *`**, [dcl.type.elab]: a qualified name, or a
    // template-id, names a class already declared - read as the type name it is, unless a body follows.
    const Type *outside = nullptr;
    struct ReadIn {
        std::vector<std::string> &stack; std::vector<std::string> saved; bool set;
        ~ReadIn() { if (set) stack = saved; }
    } readIn{ namespaceStack_, namespaceStack_, false };
    // [class]/11: `struct ::n::S {` is the same definition from the global scope, its qualifier absolute.
    std::size_t g = at_ + 1;
    while (peek().is("::") && tokens_[g].kind == TokenKind::Ident && tokens_[g + 1].is("::")) g += 2;
    const bool global = g > at_ + 1 && tokens_[g].kind == TokenKind::Ident &&
                        (tokens_[g + 1].is("{") || tokens_[g + 1].is(":") || tokens_[g + 1].is("final"));
    if (classInstantiationTag_.empty() && (global || (peek().kind == TokenKind::Ident &&
        (peekAt(1).is("::") || (peekAt(1).is("<") && findTemplate(peek().text) != tmpl_.templates_.end()))))) {
        std::size_t i = at_ + 1;
        int depth = 0;
        for (; i < tokens_.size() && tokens_[i].kind != TokenKind::End; i++) {
            const Token &t = tokens_[i];
            if (t.is("<")) depth++;
            else if (t.is(">")) depth--;
            else if (t.is(">>")) depth -= 2;
            else if (depth == 0 && !t.is("::") && t.kind != TokenKind::Ident) break;
            else if (depth == 0 && t.kind == TokenKind::Ident && !tokens_[i - 1].is("::")) break;
        }
        const std::size_t head = tokens_[i].is("final") ? i + 1 : i;
        if (!tokens_[head].is("{") && !tokens_[head].is(":")) {
            StorageClass sc = StorageNone;
            Qualifiers q;
            const Type *named = unqualifiedSpecifiers(&sc, &q);
            if (!named->unqualified()->isStructOrUnion())
                src_.fail(pos, std::string("'") + what + "' names a class, and this is '" +
                               named->describe() + "'");
            return named;
        }
        // **[class.nest]/3: `struct Outer::Held {` defines the class `Outer` declared**, read as if written there.
        bool plain = true;
        std::string owner;
        for (std::size_t k = at_; k + 2 < i; k++) {
            plain = plain && (tokens_[k].is("::") || tokens_[k].kind == TokenKind::Ident);
            owner += tokens_[k].text;
        }
        const Type *cls = !plain ? nullptr : global ? lookup_.findGlobalTypedef(owner.substr(2)) : lookup_.findTypedef(owner);
        if (cls != nullptr) cls = cls->unqualified();
        if (cls != nullptr && cls->isStructOrUnion() && tokens_[i - 2].is("::") && tokens_[i - 1].kind == TokenKind::Ident) {
            const Type *declared = lookup_.lookupInClass(cls, tokens_[i - 1].text);
            if (declared == nullptr || declared->unqualified()->enclosing() != cls)
                src_.fail(pos, std::string("no ") + what + " named '" + tokens_[i - 1].text +
                               "' in '" + cls->tag() + "'");
            outside = cls;
            at_ = i - 1;
        }
        // **[namespace.memdef]/2: `struct n::S {` defines the `S` n declared**, from a namespace enclosing n, read in n.
        const std::string ns = outside != nullptr ? std::string()
                             : plain && classStack_.empty() && currentFunction_.empty() && tokens_[i - 2].is("::") &&
                               tokens_[i - 1].kind == TokenKind::Ident ? resolveNamespaceName(owner) : std::string();
        const std::vector<std::string> into = outside != nullptr ? lookup_.classNamespacePath(outside) : namespacePathStack(ns);
        std::string to;
        for (std::size_t k = 0; k < into.size(); k++) to += into[k] + "::";
        const std::string here = namespacePrefix();
        if (classStack_.empty() && currentFunction_.empty() && (outside != nullptr || !ns.empty()) && to != here) {
            const std::string name = tokens_[i - 1].text;
            if (to.compare(0, here.size(), here) != 0)
                src_.fail(pos, "cannot define or redeclare '" + name + "' here because namespace '" + namespaceStack_.back() +
                               "' does not enclose " + (into.empty() ? std::string("the global namespace") : "namespace '" + into.back() + "'"));
            readIn.set = true;
            namespaceStack_ = into;
        }
        if (!ns.empty()) {
            const std::string name = tokens_[i - 1].text, full = ns + "::" + name;
            const Type *declared = lookup_.findTypedef(tagKey(kind == Kind::Union ? "union" : "struct", full));
            if (declared == nullptr || !declared->unqualified()->isStructOrUnion() || declared->unqualified()->tag() != full)
                src_.fail(pos, std::string("no ") + what + " named '" + name + "' in namespace '" + ns + "'");
            at_ = i - 1;
        }
    }
    std::string tag;
    if (peek().kind == TokenKind::Ident) { tag = peek().text; at_++; }
    // **[class.union]/5: an anonymous union** - nameless, a body, a `;` straight after - its members the scope's own.
    const bool anonProper = kind == Kind::Union && tag.empty() && peek().is("{") && anonymousUnionAhead();

    // **`final` on a class head forbids deriving from it** - [class]/3 - recorded on the type
    // and checked by every later base clause. Contextual: only in front of the body is it the keyword.
    bool classFinal = false;
    if (peek().is("final") && (peekAt(1).is("{") || peekAt(1).is(":"))) { classFinal = true; at_++; }

    // **A class written inside another is named through it**: the tag becomes
    // "Outer::Inner", so it cannot collide with a global, with the single component
    // kept beside it. A *mention* names what is in scope; only a body qualifies.
    const Type *within = outside != nullptr ? outside : classStack_.empty() ? nullptr : classStack_.back();
    std::string local = tag;
    const bool defining = peek().is("{") || peek().is(":");

    // **A specialization is named by its whole argument list**: the tag becomes
    // "Box<int,3>", which nested classes had already made possible - the tag was an
    // arbitrary qualified string before templates ever needed one.
    std::string specializationOf;
    if (!classInstantiationTag_.empty() && defining) {
        // An explicit specialization has already had `Box<int>` read off it,
        // so there is no identifier here and the template's name comes along
        // beside the tag. An implicit one still has its `Box` in hand.
        specializationOf = classInstantiationOf_.empty() ? tag
                                                         : classInstantiationOf_;
        tag = classInstantiationTag_;
        local = specializationOf;
        classInstantiationTag_.clear();
        classInstantiationOf_.clear();
    }

    // [basic.lookup.elab]/2: `struct tm *` finds a visible `tm` first; only `struct X;` or a
    // name found nowhere declares one, and that one in the namespace, never the class.
    const bool forwardOnly = !defining && peek().is(";");
    bool introduced = false;
    const char *const classKey = kind == Kind::Union ? "union" : "struct";
    if (!tag.empty() && !defining && !forwardOnly && specializationOf.empty()) {
        if (const Type *had = lookup_.findTypedef(tagKey(classKey, tag)))
            if (had->isStructOrUnion() && had->localName() == local) return had;
        introduced = true;
    }
    if (within != nullptr && !tag.empty() && !introduced)
        tag = within->tag() + "::" + tag;

    // **[class.local]: a class defined in a function body belongs to that function**,
    // so its tag carries the function's name, with a counter where two overloads
    // write the same one. A specialization is not local even where a function asked.
    bool inNamespace = false;
    if ((within == nullptr || introduced) && !tag.empty() && !namespaceStack_.empty() &&
        currentFunction_.empty() && specializationOf.empty()) {
        local = tag;
        tag = namespacePrefix() + tag;
        inNamespace = true;
    }

    std::string localOwner;
    bool premade = false;     // made already for a made body this replay stands beside
    std::size_t firstAt = at_;     // where a local class is first declared: `struct S;` before its body in the same block
    if (within == nullptr && (defining || forwardOnly) && !tag.empty() &&
        !currentFunction_.empty() && specializationOf.empty()) {
        localOwner = currentFunction_;
        const std::string owner = patternBody_ ? "$read$" + currentFunctionName_ : currentFunctionName_;   // as a read's closure
        const std::map<std::string, const Type *>::const_iterator seen = localTypes_.find(tagKey(classKey, tag));
        if (defining && seen != localTypes_.end() && !seen->second->isComplete()) {
            const std::map<const Type *, std::pair<std::size_t, std::size_t> >::const_iterator f = localForward_.find(seen->second);
            if (f != localForward_.end() && !scopeIds_.empty() && f->second.second == scopeIds_.back()) firstAt = f->second.first;
        }
        std::string qualified = owner + "::" + tag;
        const std::map<std::string, Type *>::const_iterator pre = premadeLocals_.find(localOwner + " " + std::to_string(firstAt));
        if (defining && pre != premadeLocals_.end() && pre->second->localName() == tag) qualified = pre->second->tag(), premade = true;
        // A second class of the name in another block of the same function is another class ([class.local]).
        for (int n = 2; !premade; n++) {
            auto had = localClassOwner_.find(qualified);
            if (had == localClassOwner_.end()) break;
            if (had->second == localOwner && localClassAt_[qualified] == firstAt && !(defining && types_.structType(kind, qualified)->isComplete())) break;     // a read made again: its own
            qualified = owner + "$" + std::to_string(n) + "::" + tag;
        }
        localClassAt_[qualified] = firstAt;
        if (defining && patternBody_ && dataMembersOnly(at_)) plainLocals_.insert(qualified);
        local = tag;
        tag = qualified;
    }

    Type *type = tag.empty() ? types_.anonymousStruct(kind)
                             : types_.structType(kind, tag);
    if (!specializationOf.empty()) {
        type->setLocalName(tag);
        type->setSpecialization(specializationOf, instantiatingArgs_);
        type->setTemplateNamespace(instantiatingNamespace_);
        // **The injected class name.** Inside `Holder`'s own body the word `Holder`
        // means this specialization and not the template, which is what makes
        // `const Holder &` a legal parameter there. Registered as a member type.
        lookup_.declareTypeName(tag + "::" + specializationOf, type);
    }
    // A class in a namespace: the manglers want the name without the
    // namespaces, and there is no enclosing type to point at - a namespace is
    // not a Type, which is the whole reason its scopes ride in the tag.
    if (inNamespace) { type->setLocalName(local); type->setInNamespace(); }
    if (within != nullptr && !introduced && !local.empty()) {
        type->setLocalName(local);
        type->setEnclosing(within);
    }
    // A definition decides this, and a declaration answers when no definition
    // has.
    if (premade) {}
    else if (peek().is("{") || peek().is(":")) { type->setDeclaredClass(isClass); type->setBeingDefined(); }
    else                                  type->noteClassKey(isClass);
    if (classFinal) type->setFinal();
    if (!localOwner.empty()) {
        // The single component is what both ABIs spell inside the wrapper, and the
        // written name is what resolves inside this function - which also shadows a
        // global class of the same name, the local scope being asked first.
        type->setLocalName(local);
        type->setLocalOwner(localOwner);
        std::vector<std::size_t> &named = localClassesNamed_[localOwner + "::" + local];
        std::size_t index = 0;
        while (index < named.size() && named[index] != firstAt) index++;
        if (index == named.size()) named.push_back(firstAt);
        type->setLocalIndex(static_cast<int>(index));
        localClassOwner_[tag] = localOwner;
        if (currentClass_ != nullptr) localClassOuter_[tag] = currentClass_;
        const std::map<std::string, const Type *>::const_iterator was = localTypes_.find(tagKey(classKey, local));
        localTypeUndo_.push_back(LocalTypeUndo{ tagKey(classKey, local), was == localTypes_.end() ? nullptr : was->second });
        localTypes_[tagKey(classKey, local)] = type;
        if (forwardOnly && !scopeIds_.empty()) localForward_[type] = std::make_pair(firstAt, scopeIds_.back());
    }
    if (!tag.empty()) lookup_.declareTypeName(tagKey(classKey, tag), type);
    if (premade) {
        skipBracedBlock();
        return type;
    }

    // `class Derived : public Base {` - the base-clause, which may name more than
    // one. Default access is private for a class and public for a struct. Bases are
    // laid down in the order written, which is the order their constructors run in.
    struct WrittenBase { const Type *type; Access access; bool isVirtual; };
    std::vector<WrittenBase> written;
    bool dependentLaid = false, dependentBase = false;     // a class door's read: a dependent base or member, in no layout
    if (readLayout_) readBases_.erase(type);
    if (peek().is(":")) {
        at_++;
        for (;;) {
            Access how = isClass ? Access::Private : Access::Public;
            // [class.derived]/1 lets `virtual` and the access specifier be
            // written in either order.
            bool isVirtualBase = false;
            if (peek().is("virtual")) { isVirtualBase = true; at_++; }
            if (peek().is("public"))         { how = Access::Public;    at_++; }
            else if (peek().is("protected")) { how = Access::Protected; at_++; }
            else if (peek().is("private"))   { how = Access::Private;   at_++; }
            if (!isVirtualBase && peek().is("virtual")) { isVirtualBase = true; at_++; }

            std::size_t bpos = peek().pos;
            // **Read the base as a type rather than as a name.** A base may be
            // written `A<T>`, which findTypedef cannot answer; specifiers() already
            // knows how to turn one into a type, and a pattern is never parsed.
            std::string baseName = peek().kind == TokenKind::Ident
                                       ? peek().text : std::string();
            const Type *b = nullptr;
            if (atTypeName()) {
                StorageClass bsc;
                Qualifiers bquals;
                b = specifiers(&bsc, &bquals);
                if (b != nullptr) b = b->unqualified();
            } else {
                baseName = expectIdent("a base class name");
            }
            // A read's `struct D : B<T>`, `: T`, or `: C<int>` of a template template parameter: no class yet, so left out.
            if (readLayout_ && b != nullptr && (b->kind() == Kind::TemplateParam || (b->isSpecialization() && !b->isComplete() &&
                (dependentArgs(b->templateArgs()) || b->templateName().compare(0, 3, "$TT") == 0)))) {
                dependentLaid = dependentBase = true;     // M8.3 slice 3j: kept by its type and access, for the class door
                std::vector<BaseToLay> &kept = readBases_[type];
                kept.push_back(BaseToLay{ isVirtualBase ? nullptr : b, how, written.size() + kept.size() });     // 3u: `$TT<i><int>` kept too
                if (!consume(",")) break;
                continue;
            }
            if (b == nullptr || !b->isStructOrUnion())
                src_.fail(bpos, "'" + baseName + "' is not a class, so it "
                                "cannot be a base");
            if (!b->isComplete())
                src_.fail(bpos, "'" + baseName + "' is not defined yet - a base "
                                "class has to be complete, because the derived "
                                "object contains one");
            if (b->isFinal())
                src_.fail(bpos, "'" + baseName + "' is marked 'final' and cannot "
                                "be a base class - [class]/3");
            written.push_back(WrittenBase{ b, how, isVirtualBase });
            if (!consume(",")) break;
        }
    }
    const Type *base = written.empty() ? nullptr : written[0].type;

    if (!peek().is("{")) {
        if (tag.empty()) src_.fail(pos, std::string(what) + " needs a tag or a body");
        return type;
    }
    at_++;

    if (type->isComplete())
        src_.fail(pos, std::string(what) + " " + tag + " is defined twice");

    // From here to the '}' this class is the innermost scope, which is what makes `Inner` inside it mean `Outer::Inner`.
    classStack_.push_back(type);

    std::vector<Member> members;
    int widest = 1;
    long long bitCursor = 0;
    // **The Microsoft ABI allocates bitfields in units of the declared type**, and
    // starts a new unit when the type changes or the unit fills, where Itanium packs
    // them end to end. These two track the open unit; zero means none is open.
    const bool msBits = target_.microsoftNames();
    long long msUnitStart = 0, msUnitBits = 0;
    long long widestBits = 0;
    // [class.union]/4: at most one member of a union has a brace-or-equal-initializer.
    std::size_t unionInits = 0;

    // **The base subobject is laid down first, at offset 0**, its members
    // copied in at the offsets they already have - that is what the layout IS,
    // so `d.b` needs no second search. Access travels through the inheritance.
    const Type *primary = nullptr;
    if (!target_.microsoftNames())
        for (std::size_t bi = 0; bi < written.size() && primary == nullptr; bi++)
            if (!written[bi].isVirtual && written[bi].type->hasVptr())
                primary = written[bi].type;
    type->setPrimaryBase(primary);
    std::vector<std::size_t> layOrder;
    for (std::size_t bi = 0; bi < written.size(); bi++)
        if (!written[bi].isVirtual && written[bi].type == primary)
            layOrder.push_back(bi);
    for (std::size_t bi = 0; bi < written.size(); bi++)
        if (!written[bi].isVirtual && written[bi].type != primary)
            layOrder.push_back(bi);
    // The non-virtual bases in that order, laid by the one path a class door's read takes too (layBases).
    std::vector<BaseToLay> order;
    for (std::size_t li = 0; li < layOrder.size(); li++)
        order.push_back(BaseToLay{ written[layOrder[li]].type, written[layOrder[li]].access, layOrder[li] });
    BasesLaid bases;
    layBases(order, primary, pack, tag, what, pos, &bases);
    std::vector<int> baseAt(written.size(), 0);
    for (std::size_t li = 0; li < layOrder.size(); li++) baseAt[layOrder[li]] = bases.at[li];
    members.swap(bases.members);
    std::vector<Type::EmptyAt> empties;
    empties.swap(bases.empties);
    bitCursor = bases.bitCursor;
    widest = bases.widest;
    long long sizeFloor = bases.sizeFloor;
    bool endsZero = bases.endsZero, leadsZero = bases.leadsZero;
    // Recorded in the order written, whatever order they were laid in: the
    // constructor and the destructor walk this list.
    for (std::size_t bi = 0; bi < written.size(); bi++)
        if (!written[bi].isVirtual)
            type->addBase(written[bi].type, baseAt[bi], written[bi].access,
                          false, true, static_cast<int>(bi));
    const std::size_t nonVirtualBases = type->bases().size();
    // **The virtual bases, one each, and the set is transitive.**
    struct Gather {
        // `Dia : D1, D2` writes no `virtual` yet lays V down, "most derived"
        // being about the object; and the walk is clang's preorder: each
        // direct base as written, a virtual one as met, then those behind it.
        static void of(const Type *t, std::vector<const Type *> &out,
                       std::vector<Access> &how, Access through) {
            const std::vector<const Type::BaseSpec *> bs = t->directBases();
            for (std::size_t i = 0; i < bs.size(); i++) {
                Access a = (bs[i]->access == Access::Private ||
                            through == Access::Private) ? Access::Private
                         : (bs[i]->access == Access::Protected ||
                            through == Access::Protected) ? Access::Protected
                                                          : Access::Public;
                if (bs[i]->isVirtual) {
                    bool seen = false;
                    for (std::size_t k = 0; k < out.size(); k++)
                        if (out[k] == bs[i]->type) seen = true;
                    if (!seen) { out.push_back(bs[i]->type); how.push_back(a); }
                }
                of(bs[i]->type, out, how, a);
            }
        }
    };
    std::vector<const Type *> vbases;
    std::vector<Access> vaccess;
    for (std::size_t bi = 0; bi < written.size(); bi++) {
        if (written[bi].isVirtual) {
            bool seen = false;
            for (std::size_t k = 0; k < vbases.size(); k++)
                if (vbases[k] == written[bi].type) seen = true;
            if (!seen) { vbases.push_back(written[bi].type);
                         vaccess.push_back(written[bi].access); }
        }
        Gather::of(written[bi].type, vbases, vaccess, written[bi].access);
    }
    // The ones this class *wrote* `virtual` for keep the access it wrote and
    // are its direct bases; the rest are laid down here all the same but
    // are not - see BaseSpec::direct.
    std::vector<int> vwritten(vbases.size(), -1);
    for (std::size_t bi = 0; bi < written.size(); bi++)
        if (written[bi].isVirtual)
            for (std::size_t k = 0; k < vbases.size(); k++)
                if (vbases[k] == written[bi].type && vwritten[k] < 0) {
                    vwritten[k] = static_cast<int>(bi);
                    vaccess[k] = written[bi].access;
                }

    // **A polymorphic virtual base is refused for the Microsoft ABI**: cl
    // reaches its functions through vtordisp fields and thunks measured for
    // no class yet, and the Itanium machinery below is not that.
    if (target_.microsoftNames())
        for (std::size_t bi = 0; bi < vbases.size(); bi++)
            if (vbases[bi]->polymorphic())
                src_.fail(pos, "'" + tag + "' has a virtual base '" +
                               vbases[bi]->tag() + "' with virtual functions, "
                               "and the Microsoft ABI dispatches through that "
                               "base with vtordisp fields and thunks of its "
                               "own - not supported for this target yet; the "
                               "Itanium targets and the C6000 compile it");
    // **Recorded now, at no offset yet**, so that a member function declared
    // below is seen to override one of theirs; where each sits is settled
    // once the non-virtual part is measured.
    for (std::size_t bi = 0; bi < vbases.size(); bi++)
        type->addBase(vbases[bi], 0, vaccess[bi], true, vwritten[bi] >= 0,
                      vwritten[bi]);


    // **A vptr sits at offset 0**, so the members start after it - measured.
    const bool inheritsVptr = primary != nullptr;

    // **The Microsoft vbtable pointer goes after the bases**, not in front of them: cl lays `N : A,
    // virtual V { int n; }` as A 0, vbptr 8, n 16, V 24, and `Q : A, virtual V { int q; virtual
    // void h(); }` as vfptr 0, A 8, vbptr 16, q 24.
    int msVbptrAt = -1;
    if (target_.microsoftNames() && kind != Kind::Union) {
        bool wantsVbptr = false, carried = false;
        for (std::size_t bi = 0; bi < written.size(); bi++) {
            if (written[bi].isVirtual) { wantsVbptr = true; continue; }
            if (written[bi].type->hasVirtualBase()) wantsVbptr = true;
            if (written[bi].type->vbptrOffset() >= 0) carried = true;
        }
        if (wantsVbptr && !carried) {
            msVbptrAt = alignTo(static_cast<int>((bitCursor + 7) / 8), 8);
            bitCursor = static_cast<long long>(msVbptrAt + 8) * 8;
            if (widest < 8) widest = 8;
        }
    }

    // **The one difference between the two keywords.**
    Access access = isClass ? Access::Private : Access::Public;

    // **Where this class's own members begin.**
    const std::size_t ownFrom = members.size();

    // R3 3R-a: the read's own body takes `memberLog_` (a base's, made at its head, lies before it); 3R-g: a nested one its own.
    std::vector<MemberRecord> *log = memberLog_ != nullptr && at_ > memberLogFrom_ ? memberLog_ : nullptr;
    std::size_t logFrom = memberLogFrom_;
    const bool nestedLog = log == nullptr && nestedLogs_ != nullptr && logging_ != nullptr && keysWatched_ &&
                           logging_->classKeyAt != static_cast<std::size_t>(-1);
    ReadHead *const ownHead = log != nullptr ? readHead_ : nullptr;    // R3 3R-j: the read's own body
    if (log != nullptr) memberLog_ = nullptr, readHead_ = nullptr;
    else if (nestedLog) logFrom = logging_->classKeyAt, log = &(*nestedLogs_)[logFrom], log->clear();
    struct LogScope { Parser *p; MemberRecord *was; bool watched, nested; ~LogScope() { p->logging_ = was; p->keysWatched_ = watched; p->nestedLogging_ = nested; } }
        logScope = { this, logging_, keysWatched_, nestedLogging_ };
    nestedLogging_ = nestedLog || (nestedLogging_ && log == nullptr);
    logging_ = nullptr;
    keysWatched_ = false;
    const auto logged = [&]() {     // the last record's growth, at the next declaration or the `}`
        if (log == nullptr || log->empty()) return;
        MemberRecord &r = log->back();
        r.members = members.size() - r.members, r.statics = type->staticMembers().size() - r.statics;
        r.enumerators = lookup_.enums_.size() - r.enumerators, r.functions = lookup_.functions_.size() - r.functions;
        r.typedefs = lookup_.typedefs_.size() - r.typedefs;
    };
    std::size_t typesNoted = lookup_.typedefs_.size(), enumsNoted = lookup_.enums_.size();
    const auto noteAccess = [&](const std::string &key) {     // one of this class's own, `tag::name`
        if (tag.empty() || key.compare(0, tag.size() + 2, tag + "::") != 0 || key.find("::", tag.size() + 2) != std::string::npos) return;
        if (access == Access::Public) lookup_.memberAccess_.erase(key);
        else lookup_.memberAccess_[key] = access;
    };
    while (!peek().is("}")) {
        if (peek().kind == TokenKind::End) src_.fail(pos, "unclosed '{'");
        // The declaration just read had the access still in force: a label declares nothing.
        for (; typesNoted < lookup_.typedefs_.size(); typesNoted++) noteAccess(lookup_.typedefs_[typesNoted].name);
        for (; enumsNoted < lookup_.enums_.size(); enumsNoted++) noteAccess(lookup_.enums_[enumsNoted].name);
        if (log != nullptr) {
            logged();
            const std::size_t none = static_cast<std::size_t>(-1);
            log->push_back(MemberRecord{ MemberRecord::Declaration, at_, none, none, false, false, false, members.size(), type->staticMembers().size(),
                                         lookup_.enums_.size(), lookup_.functions_.size(), lookup_.typedefs_.size(), {}, {}, {}, none, std::string(), {}, {}, {}, 0, 0, peek().is("using"), 0, 0, {},
                                         peek().is("static_assert"), {}, Kind::Int });
            logging_ = &log->back();
        }

        // **A member function template.**
        if (peek().is("template")) {
            if (tag.empty())
                src_.fail(peek().pos, "a member template needs a named class");
            if (befriendTemplate(tag, type)) continue;
            if (logging_ != nullptr) logging_->kind = MemberRecord::Template;
            memberTemplate(tag, local, access);
            continue;
        }

        // **A using-declaration in a class is a different rule from one at namespace scope**, which
        // this compiler has: here it redeclares a base member, changing its access or bringing an
        // overload set into the derived class's own, and neither is an alias.
        if (peek().is("using") && tag.empty() && peekAt(2).is("="))
            src_.fail(peek().pos, "an alias declaration needs a class with a name - this one is anonymous");
        if (aliasDeclaration(tag + "::")) continue;
        if (logging_ != nullptr && peek().is("using")) logging_->kind = MemberRecord::Using;
        // **`using B::B;` inherits B's constructors**, [class.inhctor] - recorded here, declared once the class is complete.
        if (peek().is("using") && !tag.empty()) {
            std::size_t e = at_ + 1;
            for (int depth = 0; e < tokens_.size() && !(depth == 0 && tokens_[e].is(";")); e++) {
                if (tokens_[e].is("<")) depth++;
                else if (tokens_[e].is(">")) depth--;
                else if (tokens_[e].kind == TokenKind::End) break;
            }
            const Type *named = nullptr;
            if (e < tokens_.size() && e >= at_ + 4 && tokens_[e - 1].kind == TokenKind::Ident &&
                tokens_[e - 2].is("::")) {
                const std::string ctor = tokens_[e - 1].text;
                for (const Type::BaseSpec *b : type->directBases())
                    if (b->type->localName() == ctor ||
                        (b->type->isSpecialization() && b->type->templateName() == ctor))
                        named = b->type;
            }
            if (named != nullptr) {
                for (const Type::BaseSpec *b : type->directBases())
                    if (b->type == named && b->isVirtual)
                        src_.fail(peek().pos, "inheriting the constructors of a virtual base is not "
                                              "supported yet - the most-derived class would have to be told "
                                              "which of them builds it");
                inheritFrom_[tag].push_back(named);
                at_ = e + 1;
                continue;
            }
        }
        // **`using B::f;` - a base's member functions of that name join this class's set**, [namespace.udecl]/15,
        // those this class declares with the same parameters left out; joined at completion. A data member, or
        // one whose access the declaration would change, is still refused (M1 L2).
        if (peek().is("using") && !tag.empty() && peekAt(1).kind == TokenKind::Ident && peekAt(2).is("::") &&
            peekAt(3).kind == TokenKind::Ident && peekAt(4).is(";")) {
            // The base the declaration names, direct or indirect ([namespace.udecl]/3), by its name or injected name.
            const Type *named = nullptr;
            const Type *typed = lookup_.findTypedef(peekAt(1).text);
            std::vector<const Type *> walk(1, type);
            while (named == nullptr && !walk.empty()) {
                const Type *step = walk.back();
                walk.pop_back();
                for (const Type::BaseSpec &b : step->bases()) {
                    if (b.type->localName() == peekAt(1).text || b.type->tag() == peekAt(1).text ||
                        (typed != nullptr && b.type->unqualified() == typed->unqualified()))
                        named = b.type;
                    walk.push_back(b.type);
                }
            }
            const Type *owner = named != nullptr ? lookup_.findMemberOwner(named, peekAt(3).text) : nullptr;
            bool sameAccess = owner != nullptr;
            if (sameAccess)
                for (std::size_t i : *lookup_.overloadsOf(owner->tag() + "::" + peekAt(3).text))
                    if (lookup_.functions_[i].access != access) sameAccess = false;
            if (sameAccess) {
                usingMembers_[tag].push_back(std::make_pair(owner, peekAt(3).text));
                at_ += 5;
                continue;
            }
        }
        // A read's `using B<T>::B;` over a base it left out: what it names waits for the arguments, as the base does.
        if (peek().is("using") && readLayout_ && (dependentBase || dependentAhead(false))) {
            while (!peek().is(";") && peek().kind != TokenKind::End) at_++;
            expect(";");
            continue;
        }
        if (peek().is("using"))
            src_.fail(peek().pos, "a using-declaration inside a class is not "
                                  "supported yet here - of a base's member functions in "
                                  "the access they have, it works; of a data member, or "
                                  "changing the access, it is not; one at namespace scope works");

        // Where this member's declaration begins.
        std::size_t itemStart = at_;

        // Set when a body was held and stepped over.
        bool heldBody = false;

        // **`explicit`, and the replay must not start at it** - the same rule
        // `virtual` follows a few lines down: a held body is re-read through the
        // out-of-line path, where C++ does not write the keyword.
        bool isExplicit = false;
        const std::size_t explicitAt = peek().pos;
        if (peek().is("explicit")) { isExplicit = true; at_++; itemStart = at_; }

        bool constexprCtorAhead = false;
        // **A `constexpr` constructor makes a literal type** - one whose
        // objects a constant expression may build.
        if (!tag.empty() && peek().is("constexpr") &&
            peekAt(1).kind == TokenKind::Ident && peekAt(1).text == local &&
            peekAt(2).is("(")) {
            // [dcl.constexpr]/3: one may always run at run time, so it is an ordinary constructor here,
            // and its body is kept where it is defined for a constant object to be built by.
            refuseConstexprConstructorBody(2);
            at_++;
            itemStart = at_;
            constexprCtorAhead = true;
        }

        // A constructor has the class's own name and no return type, so it has to be seen
        // before specifiers() is asked for one - the name is a registered type name by now
        // and would be read as the type. `V<N>(` is the same, named with its own arguments.
        const std::size_t namedAt = peek().pos;
        const bool ownId = !tag.empty() && atOwnTemplateId(tag, local);
        if (ownId || (!tag.empty() && peek().kind == TokenKind::Ident &&
                      peek().text == local && peekAt(1).is("("))) {
            std::size_t cpos = namedAt;
            if (!ownId) at_++;
            const std::size_t sigAt = lookup_.functions_.size();
            declareConstructor(tag, cpos, access, isExplicit);
            if (constexprCtorAhead && lookup_.functions_.size() > sigAt) constant_.constexprCtorSymbols_.insert(lookup_.functions_[sigAt].symbol);
            isExplicit = false;
            refuseVirtSpecifiers("a constructor");
            if (peek().is("{") || peek().is(":") || peek().is("try")) {
                pendingBodies_.push_back(PendingBody{
                    tag, itemStart, local, constructorKey(tag),
                    signatureAddedUnder(constructorKey(tag), sigAt) });
                markInlineBody(pendingBodies_.back().which);
                skipHeldBody();
                continue;
            }
            expect(";");
            continue;
        }

        // **`explicit` on a conversion function is C++11**: carried to the member's Signature,
        // where conversionFunction leaves it out of a copy-initialisation (1.28; until then it was
        // read and recorded nowhere, so `bool b = f` took it).
        if (isExplicit && peek().is("operator") &&
            peekAt(1).kind != TokenKind::Punct) {
            pendingExplicitConversion_ = true;
            isExplicit = false;
        }

        // Anything else it was written on: neither a constructor, which the
        // branch above read, nor a conversion function.
        if (isExplicit)
            src_.fail(explicitAt, "'explicit' applies to a constructor or a "
                                  "conversion function, and this declaration "
                                  "is neither");

        // **The replay must not start at `virtual`.** A held body is re-read through
        // the ordinary out-of-line path, where the keyword is not written, so it is
        // stepped over and the replay begins at the return type.
        bool isVirtual = false;
        if (peek().is("virtual")) { isVirtual = true; at_++; itemStart = at_; }

        // `~Point();` - a destructor, recognised the same way and for the same
        // reason as a constructor: it has no return type and its name is the
        // class, so specifiers() must not be asked for one.
        const std::size_t tildeAt = peek().pos;
        bool ownDtor = false;
        if (!tag.empty() && peek().is("~")) {
            at_++;
            ownDtor = atOwnTemplateId(tag, local);   // `~V<N>(`, left at the `(`
            if (!ownDtor) at_--;
        }
        if (ownDtor || (!tag.empty() && peek().is("~") &&
                        peekAt(1).kind == TokenKind::Ident &&
                        peekAt(1).text == local && peekAt(2).is("("))) {
            std::size_t dpos = tildeAt;
            if (!ownDtor) at_ += 2;
            const std::size_t sigAt = lookup_.functions_.size();
            declareDestructor(tag, dpos, access, isVirtual);
            if (peek().is("{") || peek().is("try")) {
                pendingBodies_.push_back(PendingBody{
                    tag, itemStart, local, destructorKey(tag),
                    signatureAddedUnder(destructorKey(tag), sigAt) });
                markInlineBody(pendingBodies_.back().which);
                skipHeldBody();
                continue;
            }
            expect(";");
            continue;
        }

        if (staticAssertion()) continue;

        if ((peek().is("public") || peek().is("private") || peek().is("protected")) &&
            peekAt(1).is(":")) {
            access = peek().is("public")  ? Access::Public
                   : peek().is("private") ? Access::Private
                                          : Access::Protected;
            at_ += 2;
            continue;
        }

        // `friend int peek(const Account &a);` - a declaration written inside a class
        // that declares nothing in it. **[class.friend]: the function belongs to the
        // enclosing namespace, and what the class gives it is access.**
        if (peek().is("friend")) {
            if (logging_ != nullptr) logging_->kind = MemberRecord::Friend;
            const std::size_t fpos = peek().pos;
            at_++;
            // **The replay begins after `friend`, not at it** - the same rule `virtual` follows:
            // the keyword is written on the declaration inside the class and nowhere else, so a
            // body replayed from it would hand `specifiers()` a keyword it has no rule for.
            const std::size_t friendStart = at_;
            if (tag.empty())
                src_.fail(fpos, "an anonymous class has no name to grant "
                                "friendship with");
            const bool keyed = peek().is("class") || peek().is("struct") || peek().is("union");
            // `friend X;` and `friend n::X;` for a class already declared: a name chain and a `;`.
            std::size_t chain = peek().is("::") ? 1 : 0;
            std::string written;
            while (peekAt(chain).kind == TokenKind::Ident) {
                written += (written.empty() ? "" : "::") + peekAt(chain).text;
                if (!peekAt(chain + 1).is("::")) break;
                chain += 2;
            }
            const Type *unkeyed = peekAt(chain).kind == TokenKind::Ident && peekAt(chain + 1).is(";")
                                ? (peek().is("::") ? lookup_.findGlobalTypedef(written) : lookup_.findTypedef(written))
                                : nullptr;
            if (keyed || (unkeyed != nullptr && unkeyed->unqualified()->isStructOrUnion())) {
                befriendClass(tag, keyed);
                continue;
            }
            StorageClass fsc;
            Qualifiers fquals;
            const Type *fbase = specifiers(&fsc, &fquals);
            if (fsc != StorageNone)
                src_.fail(fpos, "a friend declaration takes no storage class - "
                                "the function it names is somebody else's");
            Declared fd = declarator(fbase);
            fd.type = constexprReturn(fd.type, fbase, fquals);
            if (!fd.qualifier.empty())
                src_.fail(fd.pos, "befriending one member function of another "
                                  "class is not supported yet - '" +
                                  fd.qualifier + "::" + fd.name + "' would have "
                                  "to be found before that class is complete");
            if (!peek().is("("))
                src_.fail(fd.pos, "a friend declaration declares a function, "
                                  "and '" + fd.name + "' is not one - a friend "
                                  "gets access, and only something that runs "
                                  "can use it");
            std::vector<const Type *> fparams;
            bool fvariadic = false;
            parameterTypes(fparams, fvariadic);
            if (peek().is("const"))
                src_.fail(peek().pos, "'const' here would say the function has "
                                      "a 'this' to leave alone, and a friend "
                                      "is not a member function");
            const bool friendHasBody = peek().is("{");
            const std::size_t fsigAt = lookup_.functions_.size();
            friendDeclaring_ = true;
            declareFunction(fd.name, fd.type, fparams, fvariadic, false, fd.pos,
                            false);
            friendDeclaring_ = false;
            if (lookup_.functions_.size() > fsigAt && !lookup_.functions_.back().symbol.empty()) friendOnly_.insert(lookup_.functions_.back().symbol);
            // **A friend defined here is held and replayed as a free
            // function.** [class.friend]/6 makes such a definition implicitly
            // inline, which is what a replay produces anyway.
            if (friendHasBody) {
                PendingBody held{ tag, friendStart, std::string(), fd.name,
                                  lookup_.functions_.size() > fsigAt ? lookup_.functions_.size() - 1 : PendingBody::npos() };     // in its namespace
                held.freeFunction = true;
                pendingBodies_.push_back(held);
            }
            // **The grant is to this function, not to its name.** Recording
            // the name would befriend every overload of it, including ones
            // declared later that the class never saw.
            friends_[tag].push_back(
                lookup_.lookupSignature(fd.name, fparams, fvariadic, fd.pos).symbol);
            // A definition ends at its '}' and has no ';' to consume.
            if (friendHasBody) skipHeldBody();
            else expect(";");
            continue;
        }

        StorageClass msc;
        Qualifiers mquals;
        const bool wasEnum = peek().is("enum");
        // **`mutable` is a decl-specifier on a non-static data member**, and
        // read here rather than in `specifiers` because it names no type and
        // nothing outside a class body may write it.
        const bool isMutable = consume("mutable");
        keysWatched_ = logging_ != nullptr;
        const Type *base = specifiers(&msc, &mquals);
        keysWatched_ = false;

        // **A typedef inside a class names a type and declares no member.** It is
        // keyed "S::value", the same qualified key a nested class uses, so it is
        // found from inside the class, from a member's body, and from outside.
        if (msc == StorageTypedef) {
            if (anonProper) {
                const Declared td = declarator(base);
                src_.fail(td.pos, "types cannot be declared in an anonymous union");
            }
            if (tag.empty())
                src_.fail(peek().pos, "a typedef needs a class with a name - "
                                      "this one is anonymous");
            if (logging_ != nullptr) logTypedef();
            do {
                Declared td = declarator(base);
                typedefFunctionSuffix(td);
                if (td.name.empty())
                    src_.fail(td.pos, "this typedef names nothing");
                lookup_.declareTypeName(tag + "::" + td.name, td.type);
                if (td.type->tag().empty()) td.type->nameForLinkage(tag + "::" + td.name, td.name, type, false);
            } while (consume(","));
            expect(";");
            continue;
        }

        if (msc != StorageNone && msc != StorageStatic)
            src_.fail(peek().pos, "'static' is the only storage class a member "
                                  "may have");

        // **`struct Inner { ... };` declares a type and no member.**
        if (peek().is(";")) {
            // [class.union]/5: a type declared in an anonymous union, and clang's column is the name's.
            if (anonProper && (wasEnum || (base->isStructOrUnion() && !base->tag().empty())))
                src_.fail(tokens_[itemStart + 1].pos, "types cannot be declared in an anonymous union");
            // An `enum Kind { ... };` in a class body declares a type, no member.
            if (wasEnum && logging_ != nullptr && logging_->enumAt == itemStart) {
                logging_->enumPlain = plainEnum(itemStart);
                logging_->enumNamed = tokens_[itemStart + 1].kind == TokenKind::Ident;
            }
            if (wasEnum) { at_++; continue; }
            // **An anonymous union's members are members of the class around it** - [class.union]/5 - at one
            // offset, with the access where it is written; an anonymous struct is the GNU extension clang refuses.
            if (base->isStructOrUnion() && base->tag().empty()) {
                if (base->kind() != Kind::Union)
                    src_.fail(tokens_[itemStart].pos, "anonymous structs are a GNU extension");
                if (anonProper)
                    src_.fail(tokens_[itemStart].pos, "anonymous types declared in an anonymous union are an extension");
                if (msc != StorageNone)
                    src_.fail(tokens_[itemStart].pos, "anonymous union at class scope must not have a storage specifier");
                if (base->members().empty())
                    src_.fail(tokens_[itemStart].pos, "declaration does not declare anything");
                const Type *u = base;
                const int a = Packed::to(u->align(target_), pack);
                if (a > widest) widest = a;
                const long long openEnd = (msBits && msUnitBits != 0) ? msUnitStart + msUnitBits : bitCursor;
                const long long byteCursor = ((bitCursor > openEnd ? bitCursor : openEnd) + 7) / 8;
                long long at = (kind == Kind::Union) ? 0 : alignTo(byteCursor, a);
                // The one slot is laid as a member of the union's type would be, the empty-subobject walk included.
                endsZero = u->endsWithZeroSized();
                if (!target_.microsoftNames() && kind != Kind::Union)
                    while (emptyClash(empties, u, static_cast<int>(at))) at += a;
                addEmpties(empties, u, static_cast<int>(at));
                const std::vector<Member> &inner = u->members();
                const std::vector<std::size_t> &where = anonUnionMemberPos_[u];
                for (std::size_t i = 0; i < inner.size(); i++) {
                    const std::size_t mpos = i < where.size() ? where[i] : peek().pos;
                    for (std::size_t j = ownFrom; j < members.size(); j++)
                        if (members[j].name == inner[i].name)
                            src_.fail(mpos, "member of anonymous union redeclares '" + inner[i].name + "'");
                    Member m = inner[i];
                    m.offset += static_cast<int>(at);
                    m.access = access;
                    m.anonUnion = u;
                    members.push_back(m);
                    // Its initialiser was keyed under the nameless tag; it is this class's now.
                    std::map<std::string, std::size_t>::iterator init = memberInit_.find("::" + inner[i].name);
                    if (init != memberInit_.end()) {
                        memberInit_[tag + "::" + inner[i].name] = init->second;
                        memberInit_.erase(init);
                    }
                }
                const long long endBits = (at + u->size(target_)) * 8;
                if (kind == Kind::Union) { if (endBits > widestBits) widestBits = endBits; }
                else bitCursor = endBits;
                msUnitBits = 0;
                at_++;
                continue;
            }
            if (!base->isStructOrUnion())
                src_.fail(peek().pos, "this declares nothing - a member needs a "
                                      "name");
            if (base->enclosing() != nullptr)
                types_.structType(base->kind(), base->tag())
                      ->setNestedAccess(access);
            at_++;
            continue;
        }
        for (;;) {
            if (peek().is(":")) {
                std::size_t cpos = peek().pos;
                at_++;
                long long w = constantExpression("a bit-field width");
                if (!base->isInteger())
                    src_.fail(cpos, "a bit-field must have an integer type, not '" +
                                    base->describe() + "'");
                long long unitBits = base->size(target_) * 8;
                if (w < 0 || w > unitBits)
                    src_.fail(cpos, "a bit-field of " + std::to_string(w) +
                                    " bits does not fit in '" + base->describe() + "'");
                // **A zero-width bitfield does not raise the class's alignment on
                // Itanium**, whatever its type: `{char a; int :0; char b;}` is 5
                // bytes aligned 1 there and 2 aligned 1 on Microsoft.
                int a = Packed::to(base->align(target_), pack);
                if (a > widest && w != 0) widest = a;
                if (w == 0) {
                    // Itanium rounds the cursor to the next unit of this type, which
                    // is what makes the next field start there. **The Microsoft ABI
                    // asks what the `:0` interrupts**: an open unit is charged whole.
                    if (msBits) {
                        if (msUnitBits != 0) {
                            bitCursor = msUnitStart + msUnitBits;
                            msUnitBits = 0;
                            bitCursor = alignTo(bitCursor,
                                                static_cast<long long>(a) * 8);
                            if (a > widest) widest = a;
                        } else {
                            bitCursor = alignTo(bitCursor, 8);
                        }
                    }
                    else bitCursor = alignTo(bitCursor, unitBits);
                } else if (kind != Kind::Union) {
                    if (msBits) {
                        if (msUnitBits != unitBits ||
                            bitCursor - msUnitStart + w > msUnitBits) {
                            const long long full = msUnitBits != 0
                                ? msUnitStart + msUnitBits : bitCursor;
                            const long long byteCursor =
                                ((bitCursor > full ? bitCursor : full) + 7) / 8;
                            msUnitStart = alignTo(byteCursor, a) * 8;
                            msUnitBits = unitBits;
                            bitCursor = msUnitStart;
                        }
                        bitCursor += w;
                    } else {
                        if (bitCursor % unitBits + w > unitBits)
                            bitCursor = alignTo(bitCursor, unitBits);
                        bitCursor += w;
                    }
                }
                if (kind == Kind::Union && w > unitBits) w = unitBits;
                if (kind == Kind::Union && w > widestBits) widestBits = w;
                if (!consume(",")) break;
                continue;
            }

            const std::size_t declFrom = at_;
            Declared d = declarator(base);

            // A reference member has to be bound when the object is made, so it is
            // refused by name rather than laid out as a pointer. **Only where it is a
            // member at all**: `int &get()` is a function and d.type is its return.
            const bool memberIsFunction = peek().is("(") || d.paramsAt != 0 ||
                                          d.type->isFunction();
            if (dialect() == Dialect::C90 && memberIsFunction)
                rules().refuseCxxOnly(src_, d.pos, "a function declared in a struct");

            // [class.union]/5: what an anonymous union may not hold, each refused at the name clang points at;
            // a member whose class has special members of its own is built in a class, refused outside one.
            if (anonProper) {
                if (memberIsFunction)
                    src_.fail(d.pos, "functions cannot be declared in an anonymous union");
                if (msc == StorageStatic)
                    src_.fail(d.pos, "static data member '" + d.name + "' not allowed in anonymous union");
                if (access != Access::Public)
                    src_.fail(d.pos, std::string("anonymous union cannot contain a ") +
                                     (access == Access::Private ? "private" : "protected") + " data member");
                const Type *mc = d.type->unqualified();
                while (mc->isArray()) mc = mc->pointee()->unqualified();
                if (classStack_.size() < 2 && mc->isStructOrUnion() && !mc->tag().empty() &&
                    (hasConstructors(mc->tag()) || destructorOf(mc) != nullptr ||
                     classes_.copyConstructorOf(mc) != nullptr || classes_.moveConstructorOf(mc) != nullptr ||
                     classes_.copyAssignOf(mc) != nullptr || classes_.moveAssignOf(mc) != nullptr))
                    src_.fail(d.pos, "'" + d.name + "' is a member of an anonymous union, and its class "
                                     "'" + mc->tag() + "' has a constructor, destructor or assignment of "
                                     "its own - an anonymous union holding one outside a class is not supported "
                                     "yet: [class.union]/2 would delete the union's own special members");
                anonUnionMemberPos_[type].push_back(d.pos);
            }

            // **[dcl.stc]/9 names what `mutable` may not be applied to**, and
            // each of the four would be a contradiction rather than a gap.
            if (isMutable) {
                if (msc == StorageStatic || memberIsFunction ||
                    d.type->isReference() || d.type->isConst())
                    src_.fail(d.pos, "'mutable' may not be applied to '" +
                                     d.name + "' - [dcl.stc] allows it on a "
                                     "non-static data member that is neither "
                                     "const nor a reference");
            }

            // **`constexpr` on a member function, taken off the return type here as
            // well.** The out-of-line path does the same, and a member declared here
            // is defined through that path - so without this the two disagree.
            if (mquals.isConstexpr && memberIsFunction &&
                !d.type->isFunction())
                d.type = constexprReturn(d.type, base, mquals);

            // [class.union]/2: a union holds no reference, clang's words at the name.
            if (kind == Kind::Union && !memberIsFunction && d.type->isReference())
                src_.fail(d.pos, "union member '" + d.name + "' has reference type '" + d.type->describe() + "'");

            // **A static member is not part of the object**, so it leaves the
            // layout untouched and the cursor where it was.
            if (msc == StorageStatic && !peek().is("(") && d.paramsAt == 0) {
                if (logging_ != nullptr) logStatic(d.name, mquals.isConstexpr);
                declareStaticMember(tag, type, d, access, mquals.isVolatile, mquals.isThreadLocal,
                                    mquals.isConstexpr);
                if (!consume(",")) break;
                continue;
            }
            // [dcl.stc]/4: a static data member may be thread_local; nothing else in a class may.
            refuseThreadLocalHere(mquals.isThreadLocal, d.pos);
            for (std::size_t i = declFrom; logging_ != nullptr && !memberIsFunction && i < at_ && i + 1 < tokens_.size(); i++)
                if (tokens_[i].pos == d.pos && tokens_[i].text == d.name &&     // R3 3R-l: its name before `;`, `,`, `[` or `=`
                    (tokens_[i + 1].is(";") || tokens_[i + 1].is(",") || tokens_[i + 1].is("[") || tokens_[i + 1].is("=")))
                    logging_->dataNames.push_back(std::make_pair(d.name, d.pos));

            if (peek().is(":")) {
                std::size_t cpos = peek().pos;
                at_++;
                long long w = constantExpression("a bit-field width");
                if (!d.type->isInteger())
                    src_.fail(d.pos, "a bit-field must have an integer type, not '" +
                                     d.type->describe() + "'");
                long long unitBits = d.type->size(target_) * 8;
                if (w < 0)
                    src_.fail(cpos, "'" + d.name + "' has a bit-field width of " +
                                    std::to_string(w) + ", which cannot be negative");
                if (w == 0)
                    src_.fail(cpos, "'" + d.name + "' has a bit-field width of 0; "
                                    "only an unnamed bit-field may be zero, and it "
                                    "means 'start the next storage unit'");
                if (w > unitBits)
                    src_.fail(cpos, "'" + d.name + "' is " + std::to_string(w) +
                                    " bits, which does not fit in '" +
                                    d.type->describe() + "'");

                int a = Packed::to(d.type->align(target_), pack);
                if (a > widest) widest = a;

                long long at, bitOff;
                if (kind == Kind::Union) {
                    at = 0;
                    bitOff = 0;
                    if (w > widestBits) widestBits = w;
                } else if (msBits) {
                    // A new unit whenever the declared type is not the one that
                    // opened the current unit, or what is open cannot hold this
                    // field. **And a unit occupies its whole width once opened.**
                    if (msUnitBits != unitBits ||
                        bitCursor - msUnitStart + w > msUnitBits) {
                        const long long full = msUnitBits != 0
                            ? msUnitStart + msUnitBits : bitCursor;
                        const long long byteCursor =
                            ((bitCursor > full ? bitCursor : full) + 7) / 8;
                        msUnitStart = alignTo(byteCursor, a) * 8;
                        msUnitBits = unitBits;
                        bitCursor = msUnitStart;
                    }
                    at = msUnitStart / 8;
                    bitOff = bitCursor - msUnitStart;
                    bitCursor += w;
                } else {
                    if (bitCursor % unitBits + w > unitBits)
                        bitCursor = alignTo(bitCursor, unitBits);
                    at = (bitCursor / unitBits) * d.type->size(target_);
                    bitOff = bitCursor % unitBits;
                    bitCursor += w;
                }
                refuseDuplicateMember(members, ownFrom, d.name, tag, d.pos);
                members.push_back(Member{ d.name, d.type, static_cast<int>(at),
                                          static_cast<int>(w),
                                          static_cast<int>(bitOff), access,
                                          isMutable });
                members.back().isVolatile = mquals.isVolatile;
                if (!consume(",")) break;
                continue;
            }

            // A '(' after the name is a member function and not a member; `int (*f())(int)` holds its own within (paramsAt).
            if (peek().is("(") || d.paramsAt != 0) {
                const std::size_t resumeAt = d.paramsAt != 0 ? at_ : 0;
                if (resumeAt != 0) at_ = d.paramsAt;
                // **[class.ctor]/3: a constructor has no return type**, so a
                // member with the class's own name and one written in front of
                // it is not a declaration this compiler can make sense of.
                if (!tag.empty() && d.name == local)
                    src_.fail(d.pos, "a constructor has no return type - "
                                     "'" + local + "' names the class, so this "
                                     "declares one, and [class.ctor] gives it "
                                     "no type to return. Drop the '" +
                                     d.type->describe() + "' - `void` is a "
                                     "type like any other here, and clang "
                                     "refuses that spelling too");
                // [class.free]/1 and /2: allocation and deallocation
                // functions are static members whether or not they say so.
                const bool memberIsStatic = msc == StorageStatic ||
                    d.name == "operatornew" || d.name == "operatordelete" ||
                    d.name == "operatornew[]" || d.name == "operatordelete[]";
                std::vector<const Type *> mparams;
                bool mvariadic = false;
                const std::size_t paramsOpen = at_;
                const Type *writtenReturn = d.type;
                parameterTypes(mparams, mvariadic);
                skipAttributes();
                d.type = types_.functionType(d.type, std::move(mparams), mvariadic);
                bool constThis = false;
                if (consume("const")) constThis = true;
                // `f() volatile` and `f() const volatile`: the cv on `this` is
                // half of a member function's identity on both ABIs, and this
                // one is not in the type system - so it is refused, not read.
                if (peek().is("volatile"))
                    src_.fail(peek().pos,
                              "a 'volatile' member function is not supported yet "
                              "- the qualifier on 'this' is part of the name on "
                              "both ABIs, and 'volatile' is not in this "
                              "compiler's type system");
                // [dcl.fct]/6: the ref-qualifier, after the cv - `f() &`, `f() const &&`.
                const std::size_t refAt = peek().pos;
                const RefQual refThis = refQualifier();
                if (resumeAt != 0) at_ = resumeAt;
                // [class.static]/1: a static member function has no `this`, so
                // there is nothing for either of these to qualify.
                if (memberIsStatic && constThis)
                    src_.fail(d.pos, "'" + d.name + "' is a static member "
                                     "function and has no 'this', so 'const' "
                                     "has nothing to qualify");
                if (memberIsStatic && refThis != RefQual::None)
                    src_.fail(refAt, "static member function '" + d.name + "' cannot have a "
                                     "ref-qualifier - it has no 'this' for one to qualify");
                if (memberIsStatic && isVirtual)
                    src_.fail(d.pos, "'" + d.name + "' cannot be both 'static' "
                                     "and 'virtual' - one says there is no "
                                     "object and the other dispatches on one");
                pendingNoexcept_ = exceptionSpecification();
                if (tmpl_.mentionsDeduced(writtenReturn) && peek().is("->")) {
                    refuseTrailingBase(writtenReturn, d.pos);
                    d.type = types_.functionType(readTrailingReturn(paramsOpen),
                                                 d.type->params(), mvariadic);
                }
                // [class.virtual]/4: `override` and `final` mark a virtual member function, which a static one is never.
                if (memberIsStatic) refuseVirtSpecifiers("a static member function");
                const VirtSpecifiers virt = takeVirtSpecifiers();
                // **A `constexpr` member function is implicitly const in C++11.**
                if (mquals.isConstexpr) constThis = true;

                // **`= default` is for the copy and move assignment alone here** - [dcl.fct.def.default]/1 -
                // and is the implicit one, so nothing is declared; `= delete` declares and stamps.
                const SpecialDef special = takeSpecialDef();
                if (special == SpecialDef::Defaulted) {
                    const Type *self = tag.empty() ? nullptr : lookup_.findTypedef(tag);
                    const Type *p = d.type->params().size() == 1 ? d.type->params()[0] : nullptr;
                    const bool ofSelf = p != nullptr && p->isReference() && self != nullptr &&
                                        p->referent()->unqualified() == self->unqualified();
                    if (d.name != "operator=" || !ofSelf || memberIsStatic)
                        src_.fail(pendingSpecialAt_, "'" + d.name + "' is not a special member function, "
                                                     "and only one of those may be defaulted - "
                                                     "[dcl.fct.def.default]/1");
                    Defaulted &df = defaulted_[tag];
                    if (p->isRValueReference()) defaultedMember(df.moveAssign, access, d.pos, "the move assignment");
                    else                        defaultedMember(df.copyAssign, access, d.pos, "the copy assignment");
                    if (!consume(",")) break;
                    continue;
                }

                // **`= 0` is the pure-specifier**, and not an initialiser.
                bool isPure = false;
                if (peek().is("=") && peekAt(1).kind == TokenKind::Num &&
                    !peekAt(1).isFloat && peekAt(1).value == 0) {
                    if (memberIsStatic)
                        src_.fail(peek().pos, "'" + d.name + "' cannot be both "
                                              "'static' and pure");
                    at_ += 2;
                    isPure = true;
                }

                // **The body is held, not parsed.** It has to be able to see members
                // declared after it, so nothing in it can be read until the class is
                // closed - which is why this is a delayed parse and not a recursion.
                if (peek().is("{") || peek().is("try")) {
                    if (tag.empty())
                        src_.fail(d.pos, "a member function needs a class with "
                                         "a name - this one is anonymous");
                    const std::size_t sigAt = lookup_.functions_.size();
                    declareMember(tag, d, constThis, refThis, access,
                                  kind == Kind::Union, isVirtual, memberIsStatic,
                                  isPure, virt);
                    pendingBodies_.push_back(PendingBody{
                        tag, itemStart, local, tag + "::" + d.name,
                        signatureAddedUnder(tag + "::" + d.name, sigAt) });
                    markInlineBody(pendingBodies_.back().which);
                    skipHeldBody();
                    heldBody = true;
                    break;
                }
                if (tag.empty())
                    src_.fail(d.pos, "a member function needs a class with a "
                                     "name - this one is anonymous");
                declareMember(tag, d, constThis, refThis, access, kind == Kind::Union,
                              isVirtual, memberIsStatic, isPure, virt);
                if (special == SpecialDef::Deleted) {
                    // A deleted virtual would leave its slot naming a function with no body.
                    if (lookup_.functions_.back().isVirtual)
                        src_.fail(pendingSpecialAt_, "a deleted virtual function is not supported yet: "
                                                     "its vtable slot would name a function that has no body");
                    lookup_.functions_.back().deleted = true;
                }
                if (!consume(",")) break;
                continue;
            }

            if (isVirtual)
                src_.fail(d.pos, "'virtual' describes a function, and '" +
                                 d.name + "' is a data member");

            // A read's `C<T> c;` over a class no pattern has made, or its `int v[N];`, is laid out as nothing, as a dependent base is.
            const bool heldMember = readLayout_ && !d.type->isComplete() && (dependentType(d.type) || d.type->isArray());
            if (!d.type->isComplete() && !heldMember) refuseHeldClass(d.type);
            if (!d.type->isComplete() && !heldMember)
                src_.fail(d.pos, "'" + d.name + "' has an incomplete type");
            checkNotAbstract(d.type, d.pos, "the member '" + d.name + "'");
            // **What a reference member occupies is a pointer**, and asking the type
            // is the wrong question: `sizeof` a reference is its referent's size. The
            // declared type stays the reference, which makes every read dereference.
            const Type *slot = d.type->isReference()
                             ? types_.pointerTo(d.type->referent()) : d.type;
            const Type::DependentLayout laid(readLayout_ || plainLocals_.count(tag) != 0);     // or a read's local class of data members alone
            if (ownHead != nullptr && mquals.alignOver != nullptr)     // laid under the binding (Templates::laidFromRead)
                memberAligned_[tag + "::" + d.name] = mquals.alignOver, alignasLaid += mquals.alignsRead, mquals.alignsRead = 0;
            int a = Packed::to(slot->align(target_), pack);
            refuseWeakAlignas(mquals.alignAs, slot, d.pos);
            if (mquals.alignAs > a) a = mquals.alignAs;
            if (a > widest) widest = a;
            const long long openEnd = (msBits && msUnitBits != 0)
                ? msUnitStart + msUnitBits : bitCursor;
            long long byteCursor =
                ((bitCursor > openEnd ? bitCursor : openEnd) + 7) / 8;
            long long at = (kind == Kind::Union) ? 0 : alignTo(byteCursor, a);
            refuseDuplicateMember(members, ownFrom, d.name, tag, d.pos);
            {
                // A class-typed member, or an array of them, hands its flag on; a
                // scalar leaves the flag as it stood. On Itanium it also steps past
                // any empty subobject of its own type, element by element.
                const Type *element = slot;
                long long count = 1;
                while (element->isArray()) { count *= element->length(); element = element->pointee(); }
                if (element->unqualified()->isStructOrUnion()) {
                    endsZero = element->unqualified()->endsWithZeroSized();
                    const int each = element->size(target_);
                    if (!target_.microsoftNames() && kind != Kind::Union) {
                        bool clash = true;
                        while (clash) {
                            clash = false;
                            for (long long i = 0; i < count && !clash; i++)
                                clash = emptyClash(empties, element, static_cast<int>(at + i * each));
                            if (clash) at += a;
                        }
                    }
                    for (long long i = 0; i < count; i++)
                        addEmpties(empties, element, static_cast<int>(at + i * each));
                }
            }
            members.push_back(Member{ d.name, d.type, static_cast<int>(at), 0, 0,
                                      access, isMutable });
            members.back().isVolatile = mquals.isVolatile;
            // `int x = 5;` - C++11's initialiser on the member itself. The tokens stay
            // where they are and their place is recorded; every constructor that does
            // not name this member in its own list reads them again.
            if (peek().is("=") || peek().is("{")) {
                if (dialect() == Dialect::C90)
                    rules().refuseCxxOnly(src_, peek().pos, "a member initialiser");
                if (kind == Kind::Union && unionInits++ > 0)
                    src_.fail(d.pos, "initializing multiple members of union");
                if (consume("=")) memberInitCopy_.insert(tag + "::" + d.name);
                // `= {}` and `= {0}` zero the member, [dcl.init.list]/3; `{v}` on a scalar is the value, a
                // list on a class or an array of scalars builds it (M1 L4); a reference or an array of classes is refused.
                if (peek().is("{")) {
                    const bool zeroing = peekAt(1).is("}") ||
                        (peekAt(1).kind == TokenKind::Num && !peekAt(1).isFloat && peekAt(1).value == 0 &&
                         peekAt(2).is("}"));
                    const Type *inner = d.type;
                    while (inner->isArray()) inner = inner->pointee();
                    if (!zeroing && (d.type->isReference() ||
                                     (d.type->isArray() && inner->unqualified()->isStructOrUnion())))
                        src_.fail(peek().pos, "a braced member initialiser with "
                                              "values on a reference or an array of a "
                                              "class is not supported yet - '= {}' and "
                                              "'= {0}' zero an array, and a class or an "
                                              "array of scalars takes a list");
                }
                const std::size_t initFrom = memberInit_[tag + "::" + d.name] = at_;
                if (peek().is("{")) memberInitBraced_.insert(initFrom);
                skipMemberInitialiser();
                memberInitTo_[initFrom] = at_;
            }
            long long endBits = (at + slot->size(target_)) * 8;
            if (kind == Kind::Union) { if (endBits > widestBits) widestBits = endBits; }
            else bitCursor = endBits;
            msUnitBits = 0;          // a member that is not a bitfield closes the unit
            dependentLaid = dependentLaid || laid.met() || heldMember;
            if (!consume(",")) break;
        }
        if (!heldBody) expect(";");
    }
    for (; typesNoted < lookup_.typedefs_.size(); typesNoted++) noteAccess(lookup_.typedefs_[typesNoted].name);
    for (; enumsNoted < lookup_.enums_.size(); enumsNoted++) noteAccess(lookup_.enums_[enumsNoted].name);
    logged();
    if (log != nullptr) logOutline(*log, at_, logFrom, ownHead), logNested(*log, logFrom);
    if (ownHead != nullptr) ownHead->pack = pack, ownHead->alignasRead = alignasRead_ != alignasFrom + alignasLaid;
    expect("}");
    classStack_.pop_back();

    // Polymorphism is only knowable now, so the vptr slot is made here.
    const bool anyVirtual = !tag.empty() && !classes_.vtables_[tag].empty();
    // **Polymorphic stays the language's question** - a virtual function,
    // declared or inherited - because `dynamic_cast` and `typeid` hang off it.
    if (anyVirtual || (base != nullptr && base->polymorphic()))
        type->setPolymorphic(true);

    // **A written virtual base earns a vptr as surely as a virtual function
    // does**, and does not thereby make the class polymorphic: the vptr is
    // there to reach the base, not to dispatch.
    bool writesVirtualBase = false;
    for (std::size_t bi = 0; bi < written.size(); bi++)
        if (written[bi].isVirtual) writesVirtualBase = true;
    for (std::size_t bi = 0; bi < written.size() && !writesVirtualBase; bi++)
        if (written[bi].type->hasVirtualBase()) writesVirtualBase = true;

    // **The Microsoft ABI has two pointers where Itanium has one.**
    if (target_.microsoftNames() && kind != Kind::Union) {
        const Type *firstNv = nullptr;
        for (std::size_t bi = 0; bi < written.size(); bi++) {
            if (written[bi].isVirtual) continue;
            if (firstNv == nullptr) firstNv = written[bi].type;
        }
        const bool inheritsVfptr = firstNv != nullptr && firstNv->polymorphic();
        // **The vftable pointer goes in front of everything the class holds**,
        // bases included, and no base supplies one here.
        const int added = anyVirtual && !inheritsVfptr ? 8 : 0;
        if (added != 0) {
            for (std::size_t i = 0; i < members.size(); i++)
                members[i].offset += added;
            type->shiftBaseOffsets(added);
            if (msVbptrAt >= 0) msVbptrAt += added;
            bitCursor += static_cast<long long>(added) * 8;
            if (widest < 8) widest = 8;
        }
        if (msVbptrAt >= 0) {
            type->addVbptr(msVbptrAt, type, nullptr, std::string(), type);
        } else if (writesVirtualBase) {
            // **Inherited, every one a base holds in its non-virtual part** (`D : C`, C : A, B has two), each keeping
            // the name it had there - cl's `??_8D@@7BA@@@` and `??_8D@@7BB@@@`.
            const std::vector<Type::BaseSpec> &laid = type->bases();
            for (std::size_t bi = 0; bi < laid.size(); bi++) {
                if (laid[bi].isVirtual) continue;
                const Type *x = laid[bi].type;
                for (const Type::VbPtr &q : x->vbptrs())
                    if (q.offset < x->nvDataSize())
                        type->addVbptr(laid[bi].offset + q.offset, q.owner, x, q.name,
                                       q.name == x->tag() ? nullptr : x);
            }
        }
    } else if ((anyVirtual || writesVirtualBase) && !inheritsVptr &&
               kind != Kind::Union) {
        // **The same rule on Itanium, and the same correction.** With no
        // primary base to take a vptr from, one goes at offset 0, in front of
        // every base (clang: `Z : A` is vptr 0, A 8, z 12).

        // The vptr is one pointer wide - four on the C6000 - and what follows
        // keeps its own alignment: a double after a four-byte vptr sits at 8,
        // so the shift is the vptr rounded up to the widest alignment so far.
        const int vptr = pointerBytes();
        const int slot = alignTo(vptr, widest);
        for (std::size_t i = 0; i < members.size(); i++)
            members[i].offset += slot;
        type->shiftBaseOffsets(slot);
        bitCursor += static_cast<long long>(slot) * 8;
        if (widest < vptr) widest = vptr;
    }

    // The open unit's full width counts toward the class's size, not just the
    // bits a field used in it.
    const long long lastBits = (msBits && msUnitBits != 0 &&
                                msUnitStart + msUnitBits > bitCursor)
                             ? msUnitStart + msUnitBits : bitCursor;
    long long totalBits = (kind == Kind::Union) ? widestBits : lastBits;
    // Everything above is the non-virtual part; the virtual bases follow it.
    // **Recorded only when there are any.**
    bool anyVirtualBase = false;
    for (std::size_t bi = 0; bi < written.size(); bi++)
        if (written[bi].isVirtual) anyVirtualBase = true;
    for (std::size_t bi = 0; bi < written.size() && !anyVirtualBase; bi++)
        if (written[bi].type->hasVirtualBase()) anyVirtualBase = true;
    // **cl rounds the non-virtual part up to the class's alignment before it
    // appends the virtual bases**, where Itanium packs them into the padding.
    if (target_.microsoftNames() && anyVirtualBase && widest > 0)
        totalBits = alignTo(static_cast<int>((totalBits + 7) / 8), widest) * 8LL;

    if (anyVirtualBase)
        type->setNvDataSize(static_cast<int>((totalBits + 7) / 8));

    for (std::size_t bi = 0; bi < vbases.size(); bi++) {
        const Type *b = vbases[bi];
        const long long byteCursor = (totalBits + 7) / 8;
        const int balign = Packed::to(b->align(target_), pack);
        const int at = static_cast<int>(alignTo(static_cast<int>(byteCursor), balign));
        const std::vector<Member> &inherited = b->members();
        for (std::size_t i = 0; i < inherited.size(); i++) {
            Member m = inherited[i];
            m.offset += at;
            // Its own virtual bases are this class's to lay down, once each:
            // the members it holds past its non-virtual part are theirs.
            if (b->hasVirtualBase() && m.offset >= b->nvDataSize() + at) continue;
            if (m.declaredIn == nullptr) m.declaredIn = b;
            if (m.access == Access::Private) m.access = Access::Private;
            else if (vaccess[bi] == Access::Private) m.access = Access::Private;
            else if (vaccess[bi] == Access::Protected) m.access = Access::Protected;
            if (m.inVirtualBase == nullptr) m.inVirtualBase = b;
            members.push_back(m);
        }
        type->setBaseOffset(nonVirtualBases + bi, at);
        // cl: a virtual base's own vbptr is this class's to store, under the flag, from a table named for it (`??_8D@@7BW@@@`).
        if (target_.microsoftNames() && b->vbptrOffset() >= 0 && !type->vbptrs().empty()) {
            int held = 0;
            for (const Type::VbPtr &q : b->vbptrs()) held += q.offset < b->nvDataSize() ? 1 : 0;
            if (held > 1)
                src_.fail(pos, "a virtual base '" + b->tag() + "' holding two vbptrs is not supported yet for the Microsoft ABI");
            // Named as the direct base that holds it names it, else as b names its own.
            std::string name = b->vbptrs().front().name;
            const Type *from = b;
            for (std::size_t bi2 = 0; bi2 < nonVirtualBases; bi2++) {
                const Type *x = type->bases()[bi2].type;
                for (const Type::VbPtr &q : x->vbptrs())
                    if (q.offset >= x->nvDataSize() && q.owner == b->vbptrOwner()) { name = q.name; from = x; }
            }
            type->addVbptr(at + b->vbptrOffset(), b->vbptrOwner(), b, name,
                           name == from->tag() ? nullptr : from);
        }
        totalBits = static_cast<long long>(at + b->nvDataSize()) * 8;
        if (balign > widest) widest = balign;
    }

    // **Two vbtables of one name are told apart by the class each is named for**, clang's rebucketPaths: only a
    // plain name grows, by one class; a second growth would be a two-class name, refused.
    for (bool grew = true; grew && target_.microsoftNames(); ) {
        grew = false;
        const std::vector<Type::VbPtr> &ptrs = type->vbptrs();
        std::vector<std::size_t> same;
        for (std::size_t i = 0; i < ptrs.size() && same.empty(); i++)
            for (std::size_t j = i + 1; j < ptrs.size(); j++)
                if (ptrs[j].name == ptrs[i].name) { if (same.empty()) same.push_back(i); same.push_back(j); }
        for (std::size_t k = 0; k < same.size(); k++) {
            const Type::VbPtr &q = ptrs[same[k]];
            if (!q.name.empty() || q.next == nullptr)
                src_.fail(pos, "two vbtables of '" + tag + "' would both be named for '" +
                               (q.name.empty() ? tag : q.name) + "': a name of two classes is not supported "
                               "yet for the Microsoft ABI");
            type->nameVbptr(same[k], q.next->tag());
            grew = true;
        }
    }

    // **An empty class is legal in C++ and has size 1**, so that two objects of it
    // have different addresses - and it changes the numbers only: returning here once
    // dropped its held bodies. **A class whose members sum past 2^31 is refused.**
    const long long paddedBytes =
        ((totalBits + 7) / 8 + widest - 1) / widest *
        static_cast<long long>(widest);
    if (paddedBytes > 2147483647LL)
        src_.fail(pos, std::string("this ") + what + " is larger than this "
                       "compiler can lay out: its members need " +
                       std::to_string((totalBits + 7) / 8) + " bytes, past "
                       "the 2147483647 an object here is measured in");
    if (classAlign > widest) widest = classAlign;
    int size = static_cast<int>(alignTo((totalBits + 7) / 8, widest));
    if (sizeFloor > size) size = static_cast<int>(alignTo(static_cast<int>(sizeFloor), widest));
    int align = widest;
    if (members.empty() && totalBits == 0 && sizeFloor == 0) { size = 1; align = 1; }
    if (classAlign > align) { align = classAlign; size = static_cast<int>(alignTo(size, align)); }
    ClassLaidOut laid;
    laid.members.swap(members);
    laid.totalBits = totalBits;
    laid.size = size;
    laid.align = align;
    laid.endsZero = endsZero;
    laid.leadsZero = leadsZero;
    laid.dependentLaid = dependentLaid;
    laid.dependentBase = dependentBase;
    laid.empties.swap(empties);
    return completeClass(type, tag, !specializationOf.empty(), laid, pos);
}

// Itanium's conflict list: an empty subobject of `t` placed at `off` over one of its type `have` holds already.
bool Parser::emptyClash(const std::vector<Type::EmptyAt> &have, const Type *t, int off) {
    const std::vector<Type::EmptyAt> &in = t->unqualified()->emptySubobjects();
    for (std::size_t i = 0; i < in.size(); i++)
        for (std::size_t j = 0; j < have.size(); j++)
            if (have[j].type == in[i].type && have[j].offset == in[i].offset + off) return true;
    return false;
}

void Parser::addEmpties(std::vector<Type::EmptyAt> &have, const Type *t, int off) {
    const std::vector<Type::EmptyAt> &in = t->unqualified()->emptySubobjects();
    for (std::size_t i = 0; i < in.size(); i++) have.push_back(Type::EmptyAt{ in[i].type, in[i].offset + off });
}

// The non-virtual bases in lay order, each where the last one's data ended: the members they hand down, their offsets, the
// empty subobjects and the cursor the class's own members go on from - one path for the body read and a class door's read.
void Parser::layBases(const std::vector<BaseToLay> &order, const Type *primary, int pack, const std::string &tag, const char *what,
                      std::size_t pos, BasesLaid *out) {
    out->at.assign(order.size(), 0);
    // cl's two flags, carried by the last base laid and by the first - see Type::endsWithZeroSized.
    bool leadsKnown = false;
    const Type *prevBase = nullptr;
    std::size_t membersFromBases = 0;
    long long &bitCursor = out->bitCursor;
    int &widest = out->widest;
    std::vector<Member> &members = out->members;
    std::vector<Type::EmptyAt> &empties = out->empties;
    for (std::size_t li = 0; li < order.size(); li++) {
        // A virtual base is not in that order at all: it goes after every
        // non-virtual byte, which is not known until the members have been read.
        const std::size_t bi = order[li].written;
        const Type *b = order[li].type;
        const Access how = order[li].access;
        // **cl lays every base with a vfptr before the rest**, wherever it was
        // written - `struct PX : E1, PV` has PV at 0 - which is not laid here. The
        // vtable code refuses it only when the class adds a virtual of its own.
        if (target_.microsoftNames() && bi != 0 && b->polymorphic())
            src_.fail(pos, "'" + tag + "' has virtual functions in a base "
                           "that is not the first, and the Microsoft ABI "
                           "lays that out differently - the base with the "
                           "vfptr goes first, wherever it was written. Not "
                           "supported yet; it is measured for Itanium only");

        // Each base starts where the last one's data ended, aligned to its own requirement.
        long long byteCursor = (bitCursor + 7) / 8;
        // **On Microsoft a base that leads with a zero-sized subobject goes a byte
        // past one that ends with one** - cl lays `struct A : E1, E2 { int x; }`
        // with E2 at 1 and x at 4, where Itanium puts both empties at 0.
        if (target_.microsoftNames() && prevBase != nullptr &&
            prevBase->endsWithZeroSized() && b->leadsWithZeroSized())
            byteCursor++;
        // **The same refusal the member list gets, one base earlier.** The sum of the
        // bases is measured in `long long` where `at` is an `int`, so a third huge
        // base wrapped it negative and every later number came from the wreck.
        const int balign = Packed::to(b->align(target_), pack);
        const long long basesEnd = (byteCursor + balign - 1) / balign * balign +
                                   b->dataSize();
        if (basesEnd > 2147483647LL)
            src_.fail(pos, std::string("this ") + what + " is larger than this "
                           "compiler can lay out: its bases need " +
                           std::to_string(basesEnd) + " bytes, past the "
                           "2147483647 an object here is measured in");
        int at = static_cast<int>(alignTo(static_cast<int>(byteCursor), balign));
        // **Itanium puts an empty base at 0**, and only where an empty subobject of
        // the same type is there already does it go to the cursor and on, by its
        // alignment, until nothing of its type is under it. It claims no data.
        if (!target_.microsoftNames()) {
            const bool emptyBase = b->dataSize() == 0 && !b->hasVptr();
            if (emptyBase && !emptyClash(empties, b, 0)) at = 0;
            else while (emptyClash(empties, b, at)) at += balign;
            if (emptyBase) {
                if (at + b->size(target_) > out->sizeFloor) out->sizeFloor = at + b->size(target_);
                addEmpties(empties, b, at);
                out->at[li] = at;
                if (balign > widest) widest = balign;
                prevBase = b;
                continue;
            }
        }
        addEmpties(empties, b, at);

        const std::vector<Member> &inherited = b->members();
        for (std::size_t i = 0; i < inherited.size(); i++) {
            Member m = inherited[i];
            m.offset += at;
            // Whose it is, kept through the flattening: a base's private
            // member stays the base's for the access check, however many
            // classes down it is copied.
            if (b->hasVirtualBase() && m.offset >= b->nvDataSize() + at) continue;
            if (m.declaredIn == nullptr) m.declaredIn = b;
            if (m.access == Access::Private) m.access = Access::Private;
            else if (how == Access::Private) m.access = Access::Private;
            else if (how == Access::Protected) m.access = Access::Protected;
            // The same name already copied down from an earlier base: both
            // are ambiguous in this class - [class.member.lookup] - though a
            // member the class writes itself, added after, hides them both.
            for (std::size_t j = 0; j < membersFromBases; j++)
                if (members[j].name == m.name) { members[j].ambiguous = true; m.ambiguous = true; }
            members.push_back(m);
        }
        membersFromBases = members.size();
        out->at[li] = at;
        out->endsZero = b->endsWithZeroSized();
        if (!leadsKnown) { out->leadsZero = b->leadsWithZeroSized(); leadsKnown = true; }
        prevBase = b;

        // The base's DATA size, not its sizeof - see Type::dataSize.
        bitCursor = static_cast<long long>(at + b->nvDataSize()) * 8;
        if (balign > widest) widest = balign;
        // The base at offset 0 hands its slots down in order, and an override
        // in this class replaces one rather than appending - declareMember
        // does that.
        const bool atZero = primary != nullptr ? b == primary : bi == 0;
        if (!tag.empty() && atZero && b->polymorphic()) {
            classes_.vtables_[tag] = classes_.vtables_[b->tag()];
            classes_.ownSlotsFrom_[tag] = classes_.vtables_[tag].size();
        }
    }
}

// The class laid out, completed: its data size, its held bodies, its implicit members, its tables, its bodies replayed.
const Type *Parser::completeClass(Type *type, const std::string &tag, bool specialization, ClassLaidOut &laid, std::size_t pos) {
    const std::vector<Member> &members = laid.members;
    const long long totalBits = laid.totalBits;
    const int size = laid.size;
    std::vector<Type::EmptyAt> &empties = laid.empties;
    // **An empty class has sizeof 1 and a data size of 0**, which is the empty base
    // optimisation Itanium requires and both oracles do. **And tail padding is reused
    // only where the ABI says**: Itanium for a non-POD base, never on Microsoft.
    const long long unpadded = static_cast<long long>((totalBits + 7) / 8);
    const bool noData = members.empty() && totalBits == 0;
    const bool mayReuse = !noData && !target_.microsoftNames() &&
                          !podForLayout(type);
    type->setDataSize(noData ? 0
                      : mayReuse ? static_cast<int>(unpadded) : size);
    // A zero-sized class both ends and leads with one, whatever its bases said.
    type->setZeroSized(noData || laid.endsZero, noData || laid.leadsZero);
    if (noData) empties.push_back(Type::EmptyAt{ type, 0 });
    type->setEmptySubobjects(empties);
    type->complete(members, size, laid.align);
    if (laid.dependentLaid) type->setDependentLayout(laid.dependentBase);
    // Held bodies are read now, class complete, so a body may name a later member; taken out of the vector first,
    // since a body may define a class with held bodies. A specialization also takes its nested classes' bodies,
    // [temp.inst]/2; **so does any class** (1.27, item 3): a nested one waits for the outermost, [class.mem]/2.
    bool nestedInOpen = false;
    for (std::size_t i = 0; i < classStack_.size() && !nestedInOpen; i++)
        for (const Type *e = type->enclosing(); e != nullptr; e = e->enclosing())
            if (e->unqualified() == classStack_[i]->unqualified() && classStack_[i] != type) nestedInOpen = true;
    const bool takesNested = !nestedInOpen;
    auto ownBody = [&](const PendingBody &b) {
        if (nestedInOpen) return false;
        return b.tag == tag || (takesNested && b.tag.compare(0, tag.size() + 2, tag + "::") == 0);
    };
    std::vector<PendingBody> mine;
    for (std::size_t i = 0; i < pendingBodies_.size(); i++)
        if (ownBody(pendingBodies_[i])) mine.push_back(pendingBodies_[i]);
    if (!mine.empty()) {
        std::vector<PendingBody> rest;
        for (std::size_t i = 0; i < pendingBodies_.size(); i++)
            if (!ownBody(pendingBodies_[i])) rest.push_back(pendingBodies_[i]);
        pendingBodies_.swap(rest);
    }

    declareUsingMembers(tag, type);
    classes_.declareImplicitSpecials(tag, type, pos);
    // After them: an inherited constructor is not user-declared, so it leaves the implicit default one.
    classes_.declareInheritingCtors(tag, type, pos);
    // **Who takes cl's hidden flag**, recorded once the class is laid out and
    // its implicit members declared: every constructor of a Microsoft class
    // with a virtual base, by symbol, because the flag is not in the name.
    if (target_.microsoftNames() && type->hasVirtualBase()) {
        msVbaseClasses_.insert(tag);
        if (const std::vector<std::size_t> *set =
                lookup_.overloadsOf(constructorKey(tag)))
            for (std::size_t i = 0; i < set->size(); i++)
                msVbaseCtors_.insert(lookup_.functions_[(*set)[i]].symbol);
    }
    // **Whether copying this is a call decides how it is passed**, and it is settled
    // here because both halves are: a copy constructor exists by now if the class
    // wrote one, or if a base or member made the copy non-trivial.
    if (classes_.copyConstructorOf(type) != nullptr || classes_.moveConstructorOf(type) != nullptr)
        type->setNonTrivialCopy(true);
    if (destructorOf(type) != nullptr) type->setHasDestructor(true);
    // **Abstract is a question about the finished table**, not about what this
    // class declared: a derived class that overrides every pure virtual has
    // replaced those entries and is concrete, and one that leaves any is not.
    if (!tag.empty()) {
        const std::vector<VSlot> &slots = classes_.vtables_[tag];
        for (std::size_t i = 0; i < slots.size(); i++)
            if (slots[i].pure) { type->setAbstract(true); break; }
        // [class.abstract]/2: and a pure virtual a base off the primary chain brought in, whose final overrider
        // here is still the pure one (the Itanium group's own walk; the Microsoft target refuses such a base).
        std::vector<sema::Subobject> all;
        std::set<const Type *> met;
        if (!target_.microsoftNames() && !type->abstract()) classes_.subobjectsOf(type, 0, type, met, all);
        for (std::size_t n = 1; n < all.size() && !type->abstract(); n++) {
            const std::vector<VSlot> &theirs = classes_.vtables_[all[n].cls->tag()];
            const Type *first = all[n].cls->primaryBase();
            for (std::size_t i = first != nullptr ? classes_.vtables_[first->tag()].size() : 0; i < theirs.size(); i++)
                if (theirs[i].pure && theirs[i].name[0] != '~' &&
                    classes_.finalOverrider(type, 0, theirs[i], all[n].cls, all[n].at, type, pos).pure) {
                    type->setAbstract(true);
                    break;
                }
        }
    }
    // A class with a virtual base needs a table though it has no virtual
    // function: the table is where the offset to that base is kept.
    if (target_.microsoftNames()) {
        if (type->polymorphic()) classes_.emitVtable(type, tag, pos);
        classes_.emitVbtable(type, tag, pos);
    } else if (type->hasVptr()) {
        classes_.emitVtable(type, tag, pos);
    }
    // **A specialization's member bodies are not replayed here.** This is in the
    // middle of whatever asked for the class, and a replay goes through topLevel,
    // which clears the locals; they are handed to the pass that defines them.
    bool insideSpecialization = false;
    for (std::size_t i = 0; i < classStack_.size(); i++)
        if (classStack_[i] != type && classStack_[i]->isSpecialization()) insideSpecialization = true;
    if (specialization && deferSpecializationBodies_)
        heldForSpecialization_ = std::move(mine);
    else if (deferSpecializationBodies_ && insideSpecialization)
        // Nested in a specialization being made: compiled where called, with the specialization's own.
        pendingBodies_.insert(pendingBodies_.end(), mine.begin(), mine.end());
    else {
        if (!type->isSpecialization() && !insideSpecialization) tmpl_.readMemberTemplatesOf(tag);     // read before a member body uses one
        replayInlineBodies(std::move(mine));
    }
    return type;
}

// [dcl.align]/5: an alignment weaker than the type's own is ill-formed, not
// ignored - clang refuses it, and a program that asks is mistaken.
void Parser::refuseWeakAlignas(int asked, const Type *t, std::size_t pos) {
    if (asked == 0 || asked >= t->align(target_)) return;
    src_.fail(pos, "'alignas(" + std::to_string(asked) + ")' is weaker than "
                   "the " + std::to_string(t->align(target_)) + " that '" +
                   t->describe() + "' already needs");
}

// `alignas(N)` or `alignas(T)`: the alignment asked for, a power of two.
// [dcl.align]/2 - one weaker than the type's own is ignored, not an error.
int Parser::alignasSpecifier() {
    std::size_t pos = peek().pos;
    alignasRead_++;
    alignasOver_ = nullptr;
    expect("alignas");
    expect("(");
    long long asked;
    if ([this] { std::size_t save = at_; bool t = atTypeName(); at_ = save; return t; }()) {
        StorageClass sc;
        const Type *t = declarator(specifiers(&sc), true).type;
        const Type::DependentLayout laid(readLayout_);     // a read's `alignas(T)`: T's alignment its pattern's, as a member's
        asked = t->align(target_);
        alignasOver_ = t;
    } else {
        asked = constantExpression("an alignment");
    }
    expect(")");
    if (asked < 0 || asked > 4096 || (asked & (asked - 1)) != 0)
        src_.fail(pos, "an alignment must be a power of two up to 4096, and " +
                       std::to_string(asked) + " is not");
    return static_cast<int>(asked);
}

const Type *Parser::enumSpecifier() {
    std::size_t pos = peek().pos;
    MemberRecord *const logged = logging_ != nullptr && at_ > 0 && logging_->enumAt == at_ - 1 ? logging_ : nullptr;     // R3 3R-e

    // **`enum class` is a type of its own** - [dcl.enum]/2: its enumerators stay inside it and
    // it converts to nothing without a cast (refuseScopedConversion, refuseScopedOperand).
    const bool scoped = peek().is("class") || peek().is("struct");
    if (scoped) at_++;
    skipAttributes();

    std::string tag;
    if (peek().kind == TokenKind::Ident) { tag = peek().text; at_++; }
    if (scoped && tag.empty())
        src_.fail(pos, "a scoped enumeration needs a name - its enumerators are reached through "
                       "it, [dcl.enum]/2");

    // **An enum-base fixes the underlying type** - `enum E : unsigned char` -
    // and with it the enumeration's size, signedness and the type of each
    // enumerator; [dcl.enum]/5 wants an integral type that is not bool.
    const Type *underlying = nullptr;
    if (consume(":")) {
        std::size_t upos = peek().pos;
        StorageClass usc;
        underlying = specifiers(&usc)->unqualified();
        if (!underlying->isInteger() || underlying->kind() == Kind::Bool ||
            underlying->isEnumeration())
            src_.fail(upos, "an enum-base must be an integral type other than "
                            "bool, and '" + underlying->describe() + "' is not");
    }
    // [dcl.enum]/5: a scoped enumeration without one is fixed at int.
    if (scoped && underlying == nullptr) underlying = types_.intType();

    // **An enum is named through what encloses it**, the same way a class is:
    // `C::Kind` inside a class and `n::Kind` inside a namespace.
    const Type *within = classStack_.empty() ? nullptr : classStack_.back();
    std::string prefix;
    if (within != nullptr) prefix = within->tag() + "::";
    else if (!namespaceStack_.empty()) prefix = namespacePrefix();

    // [basic.scope.block]: a function's own enumeration is its block's, and another function or specialization has its own.
    const bool localEnum = within == nullptr && !currentFunction_.empty();
    const std::string blockKey = currentFunction_ + "#" + std::to_string(currentBlock());   // the block a local one is its own
    std::string renamed;     // its enumerators' key where not the written tag: `E$2`, a read's `$read$f::E`
    // The tag names a type, as a class tag does: its integer underneath, but an integer
    // reaches it only by a cast (checkAssignable, rankArgument), and it promotes back.
    Type *self = nullptr;
    if (!tag.empty()) {
        const Type *before = lookup_.findTypedef(tagKey("enum", prefix + tag));
        // A read function's own enumeration is its own type (`$read$f::E`), dependent, and not the one its replay defines.
        const bool readLocal = patternBody_ && within == nullptr && !currentFunction_.empty();
        const std::string written = (readLocal ? "$read$" + currentFunctionName_ + "::" : std::string()) + prefix + tag;
        const bool defining = peek().is("{");
        std::string named = written;
        // A block's own `E` hides an outer block's and a namespace's alike ([basic.scope.hiding]/1).
        const bool hides = defining && lookup_.findGlobalTypedef(tagKey("enum", written)) != nullptr;
        for (int n = 2; localEnum; n++) {
            const std::map<std::string, std::string>::const_iterator had = localEnumOwner_.find(named);
            if (had == localEnumOwner_.end() && !(hides && named == written)) { if (!defining) named = written; break; }
            if (had != localEnumOwner_.end() &&
                (defining ? had->second == blockKey : had->second.compare(0, currentFunction_.size() + 1, currentFunction_ + "#") == 0)) break;
            named = written + "$" + std::to_string(n);
        }
        if (localEnum && defining) localEnumOwner_[named] = blockKey;
        self = types_.enumType(named, underlying != nullptr ? underlying->kind() : Kind::Int);
        if (named != written) {
            renamed = named;
            self->setDisplayTag(prefix + tag);
            const std::map<std::string, const Type *>::const_iterator was = localTypes_.find(tagKey("enum", tag));
            localTypeUndo_.push_back(LocalTypeUndo{ tagKey("enum", tag), was == localTypes_.end() ? nullptr : was->second });
            localTypes_[tagKey("enum", tag)] = self;
        }
        else if (readLocal) renamed = named, self->setDisplayTag(prefix + tag);
        // [dcl.enum]/3: a redeclaration says the same thing about scope and base as the first.
        if (before != nullptr && before->unqualified() == self &&
            (self->isScopedEnumeration() != scoped ||
             (underlying != nullptr && self->kind() != underlying->kind())))
            src_.fail(pos, "'" + tag + "' was declared before as a different enumeration - a "
                           "redeclaration repeats 'class' and the enum-base exactly");
        if (scoped) self->setScoped();
        // -g: shown under the class's whole name, `geo::Box<int>::Kind` - the tag has the class's tag alone (1.29).
        if (within != nullptr) self->setDisplayTag(within->displayTag() + "::" + tag);
        // and mangled through the class, a specialization's `?$Box@H@` included (1.29)
        if (within != nullptr) self->setEnumScope(within);
        lookup_.declareTypeName(tagKey("enum", prefix + tag), self);
    }
    // [dcl.enum]/5: an enumerator has its enumeration's type once the enum is complete, so
    // `colour c = RED` is a copy and `colour c = 1` is not. An unnamed one keeps its integer.
    const Type *valueType = self != nullptr ? self : underlying;
    const bool ruled = underlying == nullptr && dialect() != Dialect::C90;
    EnumRule rule(types_, target_, ruled && !target_.microsoftNames());
    bool waits = false;     // one of its values over the parameters: a stand-in's

    // `enum class E;` and `enum E : int;` - an opaque declaration, [dcl.enum]/3; an unscoped one
    // without a base cannot be one, its size waiting on its enumerators.
    if (!peek().is("{")) {
        if (scoped || underlying != nullptr) {
            if (!peek().is(";") && !peek().is(","))
                src_.fail(peek().pos, "an opaque enumeration declaration ends at its name or "
                                      "enum-base - '" + tag + "' is declared, not used, here");
        }
        return valueType != nullptr ? valueType : types_.intType();
    }
    if (self != nullptr && self->enumDefined())
        src_.fail(pos, "'" + tag + "' is defined twice");
    if (self != nullptr) self->setEnumDefined();
    at_++;

    // A scoped enumerator is named `E::a`, and inside the braces by its own name with the
    // underlying type ([dcl.enum]/5) - that unqualified key is taken back at the '}'.
    const std::string within_ = scoped ? (renamed.empty() ? prefix + tag : renamed) + "::" : prefix;
    std::vector<std::pair<std::string, std::size_t> > inBody;
    std::vector<std::size_t> made;
    long long next = 0;
    const std::size_t first = lookup_.enums_.size();
    bool dependent = false;     // a read's `E = N` and those after it: value-dependent, their values the stand-in (M8rev L2)
    std::uint32_t init = 0;     // cx-m87s: EnumConst::init and past
    long long past = 0;
    const bool fitted = localEnum && patternBody_ && underlying != nullptr && !dependentType(underlying);     // blockFits_ takes what waits
    while (!peek().is("}")) {
        std::size_t npos = peek().pos;
        std::string name = expectIdent("an enumerator");
        // Declared twice under this very key - not one an inline namespace's enumerator put here.
        const std::unordered_map<std::string, std::size_t>::const_iterator twice =
            lookup_.enumIndex_.find(within_ + name);
        // A local one's: declared in this very block - an outer block's or a namespace's it hides ([basic.scope.block]).
        if ((twice != lookup_.enumIndex_.end() && lookup_.enums_[twice->second].name == within_ + name &&
             (localEnum ? lookup_.enums_[twice->second].owner == blockKey
                        : lookup_.enums_[twice->second].owner.empty() || lookup_.enums_[twice->second].owner == currentFunction_)) ||
            (!localEnum && !scoped && twice == lookup_.enumIndex_.end() && lookup_.findEnum(prefix + name)))
            src_.fail(npos, "'" + name + "' is declared twice");
        syntax::NodeId node;
        if (consume("=")) {
            dependent = false;
            const Type *typed = nullptr;
            const long long given = constantExpression("a constant", &dependent, &node, nullptr, &typed);
            next = constant_.narrowTo(given, underlying != nullptr ? underlying : rule.given(typed));
            waits = waits || dependent || valueWaits(node);
            // a named one's `= sizeof(T)`: value-dependent too ([temp.dep.constexpr]/2), and no block's `init` folds it; a member's always
            dependent = dependent || (localEnum ? patternBody_ && valueType != nullptr && node.valid() && !tmpl_.plainLabel(node) : valueWaits(node));
            // [dcl.enum]/5: a value the base cannot hold is ill-formed, not wrapped; one that waits is casesUnder's to fit, or the replay's.
            if (!currentFunction_.empty() && underlying != nullptr && !fitted && (valueWaits(node) || dependentType(underlying))) standInLost_ = true;
            if (underlying != nullptr && next != given)
                src_.fail(npos, "'" + name + " = " + std::to_string(given) +
                                "' does not fit the enum-base '" +
                                underlying->describe() + "'");
        } else if (ruled) {
            if (!made.empty() && !rule.step(&next) && !waits && !target_.microsoftNames())
                src_.fail(npos, "'" + name + "', one more than the enumerator before it, is past every integer type, [dcl.enum]/5");
            next = constant_.narrowTo(next, rule.now());
        } else if (underlying != nullptr && !dependent && constant_.narrowTo(next, underlying) != next) {
            // [dcl.enum]/5: one more than the enumerator before it must fit the base, as a written value must.
            src_.fail(npos, "'" + name + "', one more than the enumerator before it, is " + std::to_string(next) +
                            ", which does not fit the enum-base '" + underlying->describe() + "'");
        }
        if (logged != nullptr) logged->listed.push_back(std::make_pair(name, node.v));
        past = node.valid() ? 0 : past + 1;
        if (node.valid()) init = node.v;
        // Each key written, and for a local one what it held, put back as its block closes (Parser::leaveScope).
        const auto put = [&](const std::string &key, bool over) {
            const std::unordered_map<std::string, std::size_t>::const_iterator was = lookup_.enumIndex_.find(key);
            if (!over && was != lookup_.enumIndex_.end()) return;
            if (localEnum) enumUndo_.push_back(EnumUndo{ key, was == lookup_.enumIndex_.end() ? std::string::npos : was->second, scopeIds_.empty() ? 0 : scopeIds_.back() });
            lookup_.enumIndex_[key] = lookup_.enums_.size() - 1;
        };
        rule.took(next);
        lookup_.enums_.push_back(EnumConst{ within_ + name, next, scoped ? underlying :
                                            rule.now()->kind() != Kind::Int ? rule.now() : valueType });
        put(within_ + name, true);
        lookup_.enums_.back().valueDependent = dependent;
        if (localEnum) lookup_.blockEnums_ = true, lookup_.enums_.back().owner = blockKey, lookup_.enums_.back().scope = scopeIds_.empty() ? 0 : scopeIds_.back();
        if (localEnum && patternBody_) {     // its value under a binding, Templates::blockUnder's
            lookup_.enums_.back().init = init, lookup_.enums_.back().past = past;
            if (node.valid()) blockInits_.push_back(node.v);
            // one of no base folds all the same, named or not; over a non-type parameter that is valueShape's to ask
            const bool folds = underlying == nullptr && node.valid() && !syntaxTree_.holds(node, syntax::ValueDependent);
            if ((fitted || folds) && init != 0 && valueWaits(syntax::NodeId(init))) blockFits_.push_back(sema::EnumFit{ init, past, underlying });
        }
        made.push_back(lookup_.enums_.size() - 1);
        // C++11's `E::a` for an unscoped E too, [dcl.enum]/11.
        if (!scoped && !tag.empty()) put((renamed.empty() ? prefix + tag : renamed) + "::" + name, true);
        // And under the enclosing namespace's name where this one is inline.
        {
            const std::vector<std::string> alts = within == nullptr ? lookup_.inlineAliasPrefixes(prefix)
                                                                    : std::vector<std::string>();
            const std::string tail = scoped ? tag + "::" + name : name;
            for (std::size_t a = 0; a < alts.size(); a++) {
                put(alts[a] + tail, false);
                if (!scoped && !tag.empty()) put(alts[a] + tag + "::" + name, false);
            }
        }
        if (scoped) {
            const std::size_t had = lookup_.enumIndex_.count(prefix + name);
            inBody.push_back(std::make_pair(prefix + name,
                                            had ? lookup_.enumIndex_[prefix + name] : lookup_.enums_.size()));
            lookup_.enumIndex_[prefix + name] = lookup_.enums_.size() - 1;
        }
        if (self != nullptr) self->addEnumerator(name, next);
        if (!ruled) next = next + 1;
        if (!consume(",")) break;
    }
    Kind whole = rule.whole();
    if (whole == Kind::Void && !waits)
        src_.fail(pos, "no integer type holds every enumerator of this enumeration, its least and its greatest, [dcl.enum]/6");
    if (whole == Kind::Void) whole = Kind::Int;     // stand-ins', the binding's to choose
    if (logged != nullptr) logged->enumEnd = at_, logged->enumTag = tag, logged->enumKind = whole;
    if (whole != Kind::Int) {
        if (localEnum && waits) standInLost_ = true;     // a binding may choose another type: the replay's
        if (self != nullptr) types_.setEnumKind(self, whole);
        else valueType = types_.get(whole);
    }
    expect("}");
    for (std::size_t i = inBody.size(); i-- > 0; ) {
        if (inBody[i].second >= first) lookup_.enumIndex_.erase(inBody[i].first);
        else                           lookup_.enumIndex_[inBody[i].first] = inBody[i].second;
    }
    for (std::size_t i = 0; i < made.size(); i++) {
        lookup_.enums_[made[i]].type = valueType;
        lookup_.enums_[made[i]].typeWaits = waits && ruled && self == nullptr && !target_.microsoftNames();
    }
    if (lookup_.enums_.empty()) src_.fail(pos, "enum has no enumerators");
    return valueType != nullptr ? valueType : types_.intType();
}

// The longest run of `A::B::` that names an enumeration, then the enumerator: null where there is none.
ExprPtr Parser::enumeratorThroughEnum() {
    if (peek().kind != TokenKind::Ident || !peekAt(1).is("::")) return nullptr;
    std::string q = peek().text;
    const Type *found = nullptr;
    std::size_t took = 0;
    for (std::size_t k = 1; peekAt(k).is("::") && peekAt(k + 1).kind == TokenKind::Ident; k += 2) {
        const Type *t = lookup_.findTypedef(q);
        if (t != nullptr && t->unqualified()->isEnumeration()) { found = t->unqualified(); took = k; }
        q += "::" + peekAt(k + 1).text;
    }
    if (found == nullptr) return nullptr;
    const std::string name = peekAt(took + 1).text;
    const auto it = lookup_.enumIndex_.find(found->enumTag() + "::" + name);
    if (it == lookup_.enumIndex_.end())
        src_.fail(peekAt(took + 1).pos, "'" + name + "' is not an enumerator of '" +
                                        found->enumTag() + "'");
    at_ += took + 2;
    const EnumConst &e = lookup_.enums_[it->second];
    pendingConstant_ = !e.valueDependent ? std::string() : e.owner.empty() ? e.name : "-";
    pendingBlock_ = std::make_pair(e.init, e.past);
    ExprPtr n(new Num(e.value));
    n->setType(found);
    return resolve(std::move(n), resolvedAs(Resolved::Enumerator, found, std::string(), -1, lookup_.enums_[it->second].value));
}

// [dcl.attr.grammar]: any number of `[[...]]` - C++11's two are read and change nothing, `deprecated`
// is C++14 and refused, and every other attribute-token is ignored, /5. True if one was read.
bool Parser::skipAttributes() {
    bool any = false;
    while (peek().is("[") && peekAt(1).is("[")) {
        any = true;
        at_ += 2;
        for (;;) {
            if (peek().is("]") && peekAt(1).is("]")) { at_ += 2; break; }
            if (consume(",")) continue;
            if (peek().kind != TokenKind::Ident && peek().kind != TokenKind::Keyword)
                src_.fail(peek().pos, "expected the name of an attribute, or ']]' to close the list");
            const std::size_t apos = peek().pos;
            const std::string name = peek().text;
            at_++;
            bool scoped = false;
            if (peek().is("::") && (peekAt(1).kind == TokenKind::Ident || peekAt(1).kind == TokenKind::Keyword)) {
                at_ += 2;
                scoped = true;
            }
            const bool args = peek().is("(");
            if (args && !scoped && (name == "noreturn" || name == "carries_dependency"))
                src_.fail(peek().pos, "the attribute '" + name + "' takes no argument list");
            if (args) skipBalanced();
            if (!scoped && name == "deprecated")
                src_.fail(apos, "the attribute '[[deprecated]]' is C++14, and this compiler is C++11 - "
                                "C++11 has '[[noreturn]]' and '[[carries_dependency]]', which are read, "
                                "and an attribute it does not know is ignored");
            consume("...");
            if (!peek().is(",") && !(peek().is("]") && peekAt(1).is("]")))
                src_.fail(peek().pos, "expected ',' or ']]' after the attribute '" + name + "'");
        }
    }
    if (any) lastAttributeEnd_ = at_;
    return any;
}

// `[[x]] int y;` in a block is a declaration with an attribute; `[[x]] return 0;` is a statement
// with one, which only a declaration's reader takes here - so the second is refused by name.
bool Parser::attributedDeclarationAhead() {
    if (!peek().is("[") || !peekAt(1).is("[")) return false;
    const std::size_t save = at_;
    skipAttributes();
    const bool declares = atDeclarationStart();
    at_ = save;
    if (!declares)
        src_.fail(peek().pos, "an attribute on a statement is not supported yet - [dcl.attr.grammar] lets "
                              "one stand before any statement, and this compiler reads them before a "
                              "declaration only");
    return true;
}

// From an opening bracket of any kind to the one that closes it, nesting counted.
void Parser::skipBalanced() {
    const std::size_t pos = peek().pos;
    int depth = 0;
    do {
        if (peek().kind == TokenKind::End) src_.fail(pos, "this bracket never closes");
        if (peek().is("(") || peek().is("[") || peek().is("{")) depth++;
        else if (peek().is(")") || peek().is("]") || peek().is("}")) depth--;
        at_++;
    } while (depth > 0);
}

// The specifiers are read without their qualifiers here, and specifiers() folds the
// const in afterwards. It reads 'const' in two places - before the type name and
// after it - and both must be collected before the type can be built.
const Type *Parser::specifiers(StorageClass *storage, Qualifiers *quals) {
    Qualifiers discard;
    if (quals == nullptr) quals = &discard;
    const Type *t = unqualifiedSpecifiers(storage, quals);
    // [dcl.type]/1: a cv-qualifier may follow the type it qualifies - `L const *p`, `S const &s`.
    for (;;) {
        if (consume("const")) quals->isConst = quals->constWritten = true;
        else if (consume("volatile")) quals->isVolatile = sawVolatile();
        else break;
    }
    if (quals->isVolatile) refuseVolatileUnderADeclarator(*storage);
    if (quals->isConstexpr && !quals->constWritten) quals->withoutConstexpr = tmpl_.mentionsDeduced(t) ? types_.withoutConst(t) : t;
    return quals->isConst ? types_.withConst(t) : t;
}

// [dcl.constexpr]: a constexpr function returns the type its declaration writes, no const added at the base under its `*` and `&`.
const Type *Parser::constexprReturn(const Type *t, const Type *base, const Qualifiers &quals) const {
    if (quals.withoutConstexpr == nullptr || base == quals.withoutConstexpr) return t;
    if (t == base) return quals.withoutConstexpr;
    const bool lowered = t->isPointer() || t->isReference() || t->isArray() || t->isFunction() || t->isMemberPointer();
    const Type *const in = !lowered ? nullptr : t->isReference() ? t->referent() : t->isFunction() ? t->returns() : t->pointee();
    const Type *const to = in == nullptr ? nullptr : constexprReturn(in, base, quals);
    if (to == in) return t;
    const Type *out = t->isRValueReference() ? types_.rvalueReferenceTo(to) : t->isReference() ? types_.referenceTo(to)
                    : t->isArray() ? types_.arrayOf(to, t->length()) : t->isFunction() ? types_.functionType(to, t->params(), t->isVariadicFn())
                    : t->isMemberPointer() ? types_.memberPointerTo(t->enclosing(), to) : types_.pointerTo(to);
    return t->isConst() && !t->isArray() ? types_.withConst(out) : out;
}

// Marks the file as one the optimizer must leave alone, and keeps where the first `volatile` was (the
// token just consumed); always true.
bool Parser::sawVolatile() {
    if (current_ != nullptr) {
        if (!current_->usesVolatile && at_ > 0) current_->volatileAt = src_.where(tokens_[at_ - 1].pos);
        current_->usesVolatile = true;
    }
    return true;
}

// **`volatile` is read and dropped, and this is the line where that stops
// being honest.** There is no volatile in this type system; on an object that
// costs nothing only while the file is not optimised - see Program::usesVolatile.
void Parser::refuseVolatilePointer() {
    src_.fail(peek().pos,
              "a 'volatile' pointer - 'T *volatile' - is not supported yet: cl "
              "writes 'REAH' where a plain pointer is 'PEAH', and 'volatile' is "
              "not in this compiler's type system");
}

// **A variable's name carries its cv on the Microsoft ABI and not on Itanium**, measured: `volatile
// int g;` is `?g@@3HC` on cl where a plain int is `?g@@3HA`, and `_Z`-nothing on both Itanium
// targets, which do not decorate a variable at all.
void Parser::refuseVolatileWithLinkage(bool written, bool internal,
                                       std::size_t pos) {
    // A C name is its own symbol, so there is no decoration to carry the qualifier (M7).
    if (!written || internal || !target_.microsoftNames() || !rules().mangles()) return;
    src_.fail(pos, "a 'volatile' object with external linkage is not supported "
                   "yet for x86_64-windows: cl decorates its name with the "
                   "qualifier - '?g@@3HC' where a plain int is '?g@@3HA' - and "
                   "'volatile' is not in this compiler's type system. The two "
                   "Itanium targets do not decorate a variable's name, so it is "
                   "accepted there");
}

void Parser::refuseVolatileUnderADeclarator(StorageClass storage) {
    // `volatile int (*p)[3]` hides its star behind a parenthesis.
    const bool pointerNext =
        peek().is("*") || peek().is("&") || peek().is("&&") ||
        (peek().is("(") && (peekAt(1).is("*") || peekAt(1).is("&") ||
                            peekAt(1).is("&&")));
    if (pointerNext)
        src_.fail(peek().pos,
                  "a pointer or reference to a 'volatile' type is not supported "
                  "yet - the qualifier is not in this compiler's type system, so "
                  "this would be named 'int *' where clang writes 'PVi' and cl "
                  "writes 'PECH'. A 'volatile' object of its own is read and "
                  "written here as it should be, and is not refused");
    if (storage == StorageTypedef)
        src_.fail(peek().pos,
                  "a typedef of a 'volatile' type is not supported yet - the "
                  "qualifier is not in this compiler's type system, and a name "
                  "for it would carry it past the refusal a written "
                  "'volatile T *' meets");
}

const Type *Parser::unqualifiedSpecifiers(StorageClass *storage, Qualifiers *quals) {
    std::size_t start = peek().pos;
    *storage = StorageNone;

    // **A conversion function's name *is* its return type**, which is the one place in the language where those two are the same thing.
    {
        // **A template-id stands where a class name does**, so the scan has to
        // step over an argument list.
        std::size_t k = 0;
        while (peekAt(k).kind == TokenKind::Ident) {
            std::size_t j = k + 1;
            if (peekAt(j).is("<")) {
                int depth = 0;
                for (;;) {
                    if (peekAt(j).kind == TokenKind::End) break;
                    if (peekAt(j).is("<")) depth++;
                    else if (peekAt(j).is(">>")) depth -= 2;
                    else if (peekAt(j).is(">")) depth--;
                    j++;
                    if (depth <= 0) break;
                }
            }
            if (!peekAt(j).is("::")) break;
            k = j + 1;
        }
        if (peekAt(k).is("operator") && peekAt(k + 1).kind != TokenKind::Punct) {
            const std::size_t resume = at_;
            at_ += k;
            operatorName();
            const Type *to = conversionTarget_;
            conversionTarget_ = nullptr;
            at_ = resume;
            if (to != nullptr) {
                *storage = StorageNone;
                return to;
            }
        }
    }

    lastAttributeEnd_ = static_cast<std::size_t>(-1);
    for (;;) {
        if (peek().is("alignas")) {
            int a = alignasSpecifier();
            if (a > quals->alignAs) quals->alignAs = a;
            quals->alignOver = quals->alignsRead++ == 0 ? alignasOver_ : nullptr;
            continue;
        }
        if (skipAttributes()) continue;
        if (consume("static"))  { *storage = StorageStatic; continue; }
        if (consume("extern"))  { *storage = StorageExtern; continue; }
        // [dcl.stc]/4: `thread_local`, beside `static` or `extern` or alone. The C6000 has no
        // thread storage at all - cl6x 8.2.2 knows no such word - so it is refused there by name; Microsoft's `__declspec(thread)`.
        if (peek().is("thread_local") || atDeclspecThread()) {
            if (!target_.hasThreadStorage())
                src_.fail(peek().pos, "'thread_local' is not supported yet on " + std::string(target_.name()) +
                                      ": TI's cl6x has no thread-local storage, and a program for the "
                                      "C6000 is one thread");
            at_ += peek().is("thread_local") ? 1 : 4;
            quals->isThreadLocal = true;
            continue;
        }
        if (consume("typedef")) { *storage = StorageTypedef; continue; }
        if (consume("const"))    { quals->isConst = quals->constWritten = true; continue; }
        // **`constexpr` on an object is `const` plus a demand.** [dcl.constexpr]
        // makes the object const and the rest of the compiler wants to know nothing
        // else, which is why almost nothing downstream mentions constexpr at all.
        if (consume("constexpr")) {
            quals->isConst = true;
            quals->isConstexpr = true;
            continue;
        }
        if (consume("volatile")) { quals->isVolatile = sawVolatile(); continue; }
        // **`inline` is a hint about linkage, not about the type.** It makes a function's
        // definition mergeable across translation units; nothing else downstream needs it.
        // `inline namespace` at file scope is topLevel's; here it is one in a class or block.
        if (peek().is("inline") && peekAt(1).is("namespace"))
            src_.fail(peek().pos, "a namespace is defined at namespace scope, and this one is "
                                  "inside a class or a function");
        if (consume("inline")) { quals->isInline = true; continue; }
        if (consume("register")) { *storage = StorageRegister; continue; }
        if (consume("auto"))     { *storage = StorageAuto; continue; }
        break;
    }

    // `auto S::f() -> T`: after `auto` a qualified declarator-id, not a type, [dcl.fct]/2.
    if (*storage == StorageAuto && rules().autoDeduces() && autoBeforeQualifiedName()) {
        *storage = StorageNone;
        return quals->isConst ? types_.withConst(types_.deducedType()) : types_.deducedType();
    }
    // wchar_t is a type of its own in C++, not the typedef C makes it.
    if (consume("wchar_t")) return types_.get(Kind::WChar);
    if (consume("char16_t")) return types_.get(Kind::Char16);
    if (consume("char32_t")) return types_.get(Kind::Char32);
    // **`Point::Point(...)` has no type before the name, and the name is a type.**
    if (atUntypedMemberDefinition()) return types_.get(Kind::Void);

    // Replaying an inline constructor or destructor: the tokens are `X(` or
    // `~X(` with no type in front, exactly as they were written in the class.
    if (!inlineOwner_.empty() &&
        ((peek().kind == TokenKind::Ident && peek().text == inlineOwnerName_ &&
          (peekAt(1).is("(") || ownArgsThenParen())) ||
         (peek().is("~") && peekAt(1).kind == TokenKind::Ident &&
          peekAt(1).text == inlineOwnerName_)))
        return types_.get(Kind::Void);

    // **`typename` is a hint this compiler does not need, so it is read and dropped.**
    // It tells a parser that a dependent qualified name is a type, which matters only
    // where a body is parsed before its arguments; this one replays at instantiation.
    bool sawTypename = false;
    if (consume("typename")) {
        sawTypename = true;
        if (peek().kind != TokenKind::Ident)
            src_.fail(peek().pos, "'typename' introduces a qualified type "
                                  "name, and this is not one");
    }
    // **`X::type` with X a template parameter needs the `typename`** - [temp.res]/3, cl's C7510 (A27). A read
    // takes `X::s` as a value wherever it can be one (atTypeName), so what comes here is the program's error (R4-e2).
    if (!sawTypename && peek().kind == TokenKind::Ident && peekAt(1).is("::") &&
        peekAt(2).kind == TokenKind::Ident &&
        boundTypeParams_.find(peek().text) != boundTypeParams_.end())
        src_.failProgram(peek().pos, "'" + peek().text + "::" + peekAt(2).text +
                                     "' names a member of the template parameter '" +
                                     peek().text + "', and whether that is a type "
                                     "depends on the argument - write 'typename " +
                                     peek().text + "::" + peekAt(2).text + "'", patternBody_);

    // A class template with its arguments *is* a type. A function template
    // named where a type was expected is not, and is refused by name.
    if (peek().kind == TokenKind::Ident && isTemplateName(peek().text) &&
        peekAt(1).is("<")) {
        const TemplateDecl decl = findTemplate(peek().text)->second;
        if (!decl.isClass) refuseTemplateId();
        const std::size_t tpos = peek().pos, from = at_;
        at_++;
        const Type *cls = tmpl_.instantiateClass(decl, tpos);
        if (!sawTypename) refuseUntypedMember(decl.name, from);
        return memberTypeWalk(cls);
    }

    if (peek().is("decltype")) return decltypeSpecifier();

    if (peek().is("struct") || peek().is("class") || peek().is("union") || peek().is("enum")) loggedKey(peek().is("enum"));
    if (peek().is("struct")) { at_++; return structOrUnionSpecifier(Kind::Struct); }
    if (peek().is("class"))  { at_++; return structOrUnionSpecifier(Kind::Struct, true); }
    if (peek().is("union"))  { at_++; return structOrUnionSpecifier(Kind::Union); }
    if (peek().is("enum"))   { at_++; return enumSpecifier(); }
    if (peek().kind == TokenKind::Ident) {
        // **`Outer::Inner x;` - a nested class named from outside.** Asked before the
        // plain lookup, which would take only "Outer" and leave "::Inner" for the
        // declarator to read as the name being declared. The longest prefix wins.
        if (peekAt(1).is("::") && peekAt(2).kind == TokenKind::Ident) {
            std::string q = peek().text;
            const Type *found = nullptr;
            std::size_t consumed = 0;
            // **`std::vector<int>` - a class template named qualified.**
            std::string tmpl;
            std::size_t tmplConsumed = 0;
            for (std::size_t k = 1; peekAt(k).is("::") &&
                                    peekAt(k + 1).kind == TokenKind::Ident;
                 k += 2) {
                q += "::" + peekAt(k + 1).text;
                if (const Type *n = lookup_.findTypedef(q)) {
                    found = n;
                    consumed = k + 2;
                }
                if (peekAt(k + 2).is("<") && isClassTemplate(q)) {
                    tmpl = q;
                    tmplConsumed = k + 2;
                }
            }
            if (tmplConsumed > consumed) {
                const std::size_t tpos = peek().pos, from = at_;
                at_ += tmplConsumed;
                const Type *cls = tmpl_.instantiateClass(findTemplate(tmpl)->second,
                                                   tpos);
                if (!sawTypename) refuseUntypedMember(findTemplate(tmpl)->second.name, from);
                return memberTypeWalk(cls);
            }
            if (found != nullptr) {
                // A nested class is a member, and `private:` reaches it - a friend's code and a local class's included.
                if (found->enclosing() != nullptr &&
                    found->nestedAccess() != Access::Public &&
                    !insideClass(found->enclosing()) &&
                    !insideAccessOf(found->enclosing(), found->nestedAccess()) &&
                    !isFriendOf(found->enclosing()) &&
                    !definesMemberOf(found->enclosing(), consumed))
                    src_.fail(peek().pos, "'" + found->localName() + "' is " +
                                          (found->nestedAccess() == Access::Private
                                               ? "private" : "protected") +
                                          " in '" +
                                          found->enclosing()->tag() + "'");
                at_ += consumed;
                // `std::string::size_type`: what the prefix names may be a typedef for a class.
                return memberTypeWalk(found);
            }
        }
        if (const Type *t = lookup_.findTypedef(peek().text)) {
            if (localTypes_.count(peek().text) == 0 && boundPastBase_.count(at_) == 0 && t == lookup_.classScopeType(peek().text)) checkScopeName(peek().text, peek().pos);
            at_++;
            return memberTypeWalk(t);
        }
    }

    // **A leading `::` names the global scope and nothing nearer**, which is what a class writes
    // when a member, a local or a namespace has taken the name it wants - `::Lexer *lexer;` inside
    // a `cc::Parser` that also knows a `Lexer`.
    if (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
        if (const Type *t = lookup_.findGlobalTypedef(peekAt(1).text)) {
            at_ += 2;
            return memberTypeWalk(t);
        }
    }

    int isVoid = 0, isBool = 0, isChar = 0, isShort = 0, isInt = 0, isLong = 0;
    int isSigned = 0, isUnsigned = 0, isFloat = 0, isDouble = 0;

    while (atTypeName()) {
        // atTypeName() is also true for an identifier naming a typedef and nothing
        // below consumes one, so without this the loop spins forever on
        // `typedef long T;`. Inherited from Compiler-C, where it hangs too.
        if (peek().kind == TokenKind::Ident) break;
        if (consume("const"))         { quals->isConst = quals->constWritten = true; continue; }
        if (consume("constexpr")) {
            quals->isConst = true;
            quals->isConstexpr = true;
            continue;
        }
        if (consume("volatile"))      { quals->isVolatile = sawVolatile(); continue; }
        if (consume("float"))         isFloat++;
        else if (consume("double"))   isDouble++;
        else if (consume("void"))     isVoid++;
        else if (consume("bool"))     isBool++;
        else if (consume("char"))     isChar++;
        else if (consume("short"))    isShort++;
        else if (consume("int"))      isInt++;
        else if (consume("long"))     isLong++;
        else if (consume("signed"))   isSigned++;
        else if (consume("unsigned")) isUnsigned++;
    }

    if (isBool && (isVoid || isChar || isShort || isInt || isLong ||
                   isSigned || isUnsigned || isFloat || isDouble))
        src_.fail(start, "'bool' cannot be combined with another specifier");
    if (isSigned && isUnsigned)
        src_.fail(start, "'signed' and 'unsigned' together is not a type");
    if (isVoid && (isChar || isShort || isInt || isLong || isSigned || isUnsigned))
        src_.fail(start, "'void' cannot be combined with another specifier");
    if (isChar && (isShort || isInt || isLong))
        src_.fail(start, "'char' cannot be combined with that");
    if (isShort && isLong) src_.fail(start, "'short long' is not a type");
    if (isLong > 2)        src_.fail(start, "'long long' is not a type");
    if ((isFloat || isDouble) && (isChar || isShort || isInt || isSigned || isUnsigned))
        src_.fail(start, "a floating type cannot be combined with that");
    if (isFloat && isDouble)
        src_.fail(start, "'float double' is not a type");
    if (isDouble && isLong > 1)
        src_.fail(start, "'long long double' is not a type");

    if (isBool)   return types_.get(Kind::Bool);
    if (isFloat)  return types_.get(Kind::Float);
    if (isDouble) return types_.get(isLong ? Kind::LongDouble : Kind::Double);
    if (isVoid)  return types_.get(Kind::Void);
    if (isChar)  return types_.get(isUnsigned ? Kind::UChar
                                  : isSigned ? Kind::SChar : Kind::Char);
    if (isShort) return types_.get(isUnsigned ? Kind::UShort : Kind::Short);
    if (isLong == 2) return types_.get(isUnsigned ? Kind::ULongLong : Kind::LongLong);
    if (isLong)  return types_.get(isUnsigned ? Kind::ULong : Kind::Long);
    if (isInt || isSigned || isUnsigned)
        return types_.get(isUnsigned ? Kind::UInt : Kind::Int);

    // **In C++11 `auto` is a type specifier, not the storage class C90 made it.** This
    // parser still reads it as one, so reaching here having consumed it is exactly
    // where a type was to be deduced: the storage class is dropped, a stand-in given. In C90 it stays a storage class.
    if (*storage == StorageAuto && rules().autoDeduces()) {
        *storage = StorageNone;
        const Type *deduced = types_.deducedType();
        return quals->isConst ? types_.withConst(deduced) : deduced;
    }
    // Same reason as in expectIdent: `friend`, `mutable`, `explicit`, `using`
    // and `static_assert` all begin a member declaration in C++ and none
    // begins one here.
    if (peek().is("operator"))
        src_.fail(peek().pos, "'operator' here names neither an operator this "
                              "compiler can overload nor a type it can convert "
                              "to - a conversion function's name is a type, and "
                              "every operator that can be overloaded is "
                              "punctuation");
    if (peek().is("explicit"))
        src_.fail(peek().pos, "'explicit' is written on a constructor's "
                              "declaration inside its class, and nowhere else "
                              "- not on an out-of-class definition of that "
                              "same constructor, and not on anything that is "
                              "not one");
    // `[[x]];` is an attribute-declaration, [dcl.pre]/1, which declares nothing.
    if (lastAttributeEnd_ == at_ && peek().is(";") && *storage == StorageNone &&
        !quals->isConst && !quals->isVolatile)
        return types_.get(Kind::Void);
    if (const char *pending = notYetSupported(peek().text))
        src_.fail(peek().pos, std::string("'") + pending +
                              "' is not supported yet");
    if (const char *here = implementedElsewhere(peek().text))
        src_.fail(peek().pos, std::string("'") + here + "' is implemented, but "
                              "not where a type was wanted");
    if (*storage != StorageNone || quals->isConst || quals->isVolatile)
        src_.fail(start, "this declaration has no type; write one");
    src_.fail(start, "expected a type");
}

// **[class.mem]/1: a member may not be declared twice in one class.** cxx1 laid both out and read
// whichever `findMember` reached - which is the *last*, since that walk goes backwards so a derived
// member hides a base's - so the first one was a hole in the object nothing could name.
void Parser::refuseDuplicateMember(const std::vector<Member> &members,
                                   std::size_t ownFrom, const std::string &name,
                                   const std::string &tag, std::size_t pos) {
    if (name.empty()) return;               // an anonymous union's own entry
    for (std::size_t i = ownFrom; i < members.size(); i++)
        if (members[i].name == name)
            src_.fail(pos, "'" + name + "' is declared twice in " +
                           (tag.empty() ? std::string("this class")
                                        : "'" + tag + "'") +
                           " - a class has one member of each name, and the "
                           "second would be a second place in the object that "
                           "nothing could name");
}

// At the `{` of a nameless union: is the token after its matching `}` a `;`?
bool Parser::anonymousUnionAhead() const {
    int depth = 0;
    for (std::size_t i = at_; i < tokens_.size(); i++) {
        if (tokens_[i].kind == TokenKind::End) return false;
        if (tokens_[i].is("{")) depth++;
        else if (tokens_[i].is("}") && --depth == 0)
            return i + 1 < tokens_.size() && tokens_[i + 1].is(";");
    }
    return false;
}

// A bit-field has no object to be a field of where the members are names of a scope.
void Parser::refuseAnonymousUnionShape(const Type *u, std::size_t pos) {
    const std::vector<Member> &ms = u->members();
    const std::vector<std::size_t> &where = anonUnionMemberPos_[u];
    for (std::size_t i = 0; i < ms.size(); i++)
        if (ms[i].isBitField())
            src_.fail(i < where.size() ? where[i] : pos,
                      "'" + ms[i].name + "' is a bit-field of an anonymous union outside a class, and "
                      "a bit-field there is not supported yet - it would be a name with no object to "
                      "be a field of; give the union a name");
}

// **[class.union]/6: an anonymous union at namespace scope is `static`**, its members names of that scope
// sharing one object; in a block they are locals sharing one frame slot, or one static object.
void Parser::declareAnonymousUnionObject(const Type *u, StorageClass sc, std::size_t pos, bool local) {
    if (u->members().empty()) src_.fail(pos, "declaration does not declare anything");
    refuseAnonymousUnionShape(u, pos);
    const std::vector<Member> &ms = u->members();
    const std::vector<std::size_t> &where = anonUnionMemberPos_[u];
    anonUnionSeq_++;
    const std::string hidden = "$S" + std::to_string(anonUnionSeq_);
    auto redeclares = [&](std::size_t i) {
        src_.fail(i < where.size() ? where[i] : pos,
                  "member of anonymous union redeclares '" + ms[i].name + "'");
    };
    if (!local) {
        if (sc != StorageStatic && !inUnnamedNamespace_)
            src_.fail(pos, "anonymous unions at namespace or global scope must be declared 'static'");
        const std::string symbol = linkage_.anonymousUnionSymbol(u, pos);
        for (std::size_t i = 0; i < ms.size(); i++) {
            const std::string gname = namespacePrefix() + ms[i].name;
            if (lookup_.findGlobalToUpdate(gname) != nullptr) redeclares(i);
            lookup_.globalIndex_[gname] = lookup_.globals_.size();
            lookup_.globals_.push_back(GlobalSym{ gname, symbol, ms[i].type, ms[i].type->isConst(), true, false, false, 0 });
        }
        current_->module.data.globals.push_back(Global{ hidden, symbol, u, std::vector<GlobalPiece>(), false, true, false });
        return;
    }
    const std::size_t from = scopeStarts_.empty() ? 0 : scopeStarts_.back();
    for (std::size_t i = 0; i < ms.size(); i++)
        for (std::size_t k = from; k < locals_.size(); k++)
            if (locals_[k].name == ms[i].name) redeclares(i);
    if (sc == StorageStatic) {
        const std::string symbol = linkage_.uniqueStaticSymbol(ms.empty() ? hidden : ms[0].name);
        for (std::size_t i = 0; i < ms.size(); i++)
            declareStaticLocal(ms[i].name, ms[i].type, i < where.size() ? where[i] : pos, symbol);
        current_->module.data.globals.push_back(Global{ symbol, symbol, u, std::vector<GlobalPiece>(), false, true, false });
        return;
    }
    if (sc != StorageNone)
        src_.fail(pos, "an anonymous union in a block takes no storage class but 'static'");
    const int offset = declare(hidden, u, pos, 0);
    for (std::size_t i = 0; i < ms.size(); i++) {
        locals_.push_back(Local{ ms[i].name, offset, ms[i].type, false, std::string() });
        locals_.back().sharesSlot = true;
        locals_.back().serial = ++localSerial_, locals_.back().scope = scopeIds_.empty() ? 0 : scopeIds_.back();
        fnVars_.push_back(::Local{ ms[i].name, ms[i].type, offset, false, std::string(), currentBlock() });
        fnVars_.back().align = objectAlign(ms[i].type, target_);
    }
}

// Which anonymous unions of `cls` have a member among `names` - the mem-initialiser list's, or
// what a delegating constructor already built - so the rest of each is left alone.
std::set<const Type *> Parser::unionsNamedBy(const Type *cls, const std::set<std::string> &names) const {
    std::set<const Type *> out;
    const std::vector<Member> &ms = cls->members();
    for (std::size_t i = 0; i < ms.size(); i++)
        if (ms[i].anonUnion != nullptr && ms[i].declaredIn == nullptr && names.count(ms[i].name) != 0)
            out.insert(ms[i].anonUnion);
    return out;
}

bool Parser::podForLayout(const Type *t) const {
    if (t == nullptr) return true;
    const Type *u = t->unqualified();
    while (u->isArray()) u = u->pointee()->unqualified();
    if (!u->isStructOrUnion()) return true;      // a fundamental or a pointer
    // A vptr, a base, a constructor or a destructor each make it not a POD, and any
    // one of them is enough - the standard's list is longer, but the rest of it
    // cannot be written in this language yet.
    if (u->polymorphic()) return false;
    if (!u->bases().empty()) return false;
    if (!u->tag().empty()) {
        if (hasConstructors(u->tag())) return false;
        if (destructorOf(u) != nullptr) return false;
    }
    const std::vector<Member> &ms = u->members();
    for (std::size_t i = 0; i < ms.size(); i++)
        if (!podForLayout(ms[i].type)) return false;
    return true;
}

const Type *Parser::arraySuffix(const Type *base, std::size_t pos) {
    if (base->isReference() && peek().is("["))
        src_.fail(peek().pos, "there is no array of references - an array's "
                              "elements are objects, and a reference is not "
                              "one");
    std::vector<long long> dims;
    // `[[` is an attribute after the bound, [dcl.attr.grammar]/6, and never a bound of its own.
    while (!(peek().is("[") && peekAt(1).is("[")) && consume("[")) {
        if (consume("]")) { dims.push_back(-1); skipAttributes(); continue; }
        std::size_t dpos = peek().pos;
        // cx-m87u: a block declaration's bound over the parameters is kept as its expression, which the binding folds.
        if ((boundsHere_ || (sizedHere_ && !dependentAhead(false))) && !readLayout_ && boundAhead()) {
            const bool over = dependentAhead(false);
            const unsigned use = valueUse_;
            syntax::NodeId node;
            const long long n = constantExpression("an array length", nullptr, &node, types_.intType());
            const DepExpr *const e = depFromSyntax(node, true);
            // cx-m87av: `[sizeof...(Ns) + 1]` in a read for the pack's length is that length's own bound, no stand-in
            const bool counted = e == nullptr && over && n > 0 && patternBody_ && !valueWaits(node);
            if (e == nullptr && over && !counted) throw SubstitutionFailure("an array whose bound depends on a template parameter");
            if (e != nullptr || counted) valueUse_ = use;
            else standInLost_ = true;
            if (e == nullptr && n <= 0)
                src_.fail(dpos, "an array length must be positive, not " + std::to_string(n));
            dims.push_back(e != nullptr ? types_.boundOver(e) : n);
            expect("]");
            skipAttributes();
            continue;
        }
        // **`T (&)[N]` while a signature is read for deduction**: a bare name that
        // is a pattern non-type parameter is a reference to it, as in `V<N>`, and
        // what deduceOne binds from the argument's length.
        if (patternOnly_ && peek().kind == TokenKind::Ident && peekAt(1).is("]") &&
            nonTypePatternParams_.count(peek().text) != 0) {
            dims.push_back(Type::parameterBound(nonTypePatternParams_[peek().text]));
            at_++;
            expect("]");
            skipAttributes();
            continue;
        }
        // A class read's bound over its parameters waits for them: the member is laid out as nothing, as `int v[N];` is.
        bool overEnum = false;     // `char r[X];`, X the class's enumerator `= N + 1`
        for (std::size_t k = at_; readLayout_ && !overEnum && tokens_[k].kind != TokenKind::End && !tokens_[k].is("]"); k++) {
            const EnumConst *const e = tokens_[k].kind == TokenKind::Ident ? lookup_.findEnum(tokens_[k].text) : nullptr;
            overEnum = e != nullptr && e->valueDependent;
        }
        if (readLayout_ && (overEnum || dependentAhead(false))) {     // 3R-i: a data member's only bound, `T a[N + 1];`, kept on its record (3g)
            const std::size_t open = at_ - 1;
            const syntax::NodeId node = syn(decay(conditional()));     // decay keeps the written node
            dims.push_back(-1);
            expect("]");
            // cx-m87ck: or its first bound, those after it over nothing (`T v[N * 2][3]`; one of them over the parameters is refused below)
            bool member = dims.size() == 1 && logging_ != nullptr && (peek().is(";") || peek().is(",") || (peek().is("[") && !peekAt(1).is("["))) &&
                          tokens_[open - 1].kind == TokenKind::Ident;
            for (std::size_t b = open - 1, parens = 0; member && b > 0; b--) {     // inside no `(`, no typedef
                const Token &x = tokens_[b];
                if (x.is(";") || x.is("{") || x.is("}")) break;
                member = !(x.is("typedef") || (x.is("(") && parens == 0));
                parens += x.is(")"), parens -= x.is("(");
            }
            if (member) logging_->bounds.push_back(sema::BoundPlace{ tokens_[open - 1].text, open, at_ - 1, node.v });
            skipAttributes();
            continue;
        }
        // A function read's bound over a parameter is value-dependent ([temp.dep.type]/8): refused by name, never folded with 0.
        if (patternBody_ && !readLayout_ && dependentAhead(false)) throw SubstitutionFailure("an array whose bound depends on a template parameter");
        // `long long`, not `long`: this compiler is built by cl on one of its three
        // machines, where a `long` is 32 bits - so `char a[0x100000001]` silently
        // became `char a[1]` there and kept its full length on the other two.
        long long n = constantExpression("an array length", nullptr, nullptr, types_.intType());
        if (n <= 0)
            src_.fail(dpos, "an array length must be positive, not " +
                            std::to_string(n));
        dims.push_back(n);
        expect("]");
        skipAttributes();
    }
    for (std::size_t i = 1; i < dims.size(); i++)
        if (dims[i] == -1)
            src_.fail(pos, "only the first dimension may be left empty - the "
                           "others decide how far one step moves");

    // **An object this compiler cannot measure is refused where it is written** - every size is a
    // signed 32-bit count, checked by division so the check cannot overflow. **Not in a pattern**,
    // whose `const T` no target can measure: the declaration is read again with its arguments.
    for (std::size_t i = dims.size(); i-- > 0; ) {
        const long long elem = patternOnly_ ? 0 : base->size(target_);
        if (dims[i] > 0 && elem > 0 && dims[i] > 2147483647LL / elem)
            src_.fail(pos, "this array is larger than this compiler can lay "
                           "out: " + std::to_string(dims[i]) + " elements of " +
                           std::to_string(elem) + " bytes is past the "
                           "2147483647 an object here is measured in");
        base = types_.arrayOf(base, dims[i]);
    }
    if ((boundsHere_ || sizedHere_) && types_.overBound(base)) blockBounds_.push_back(base);
    return base;
}

// **The name a conversion function is filed under names a class by its tag
// alone.**
std::string Parser::conversionSpelling(const Type *t) {
    if (t->isConst() && t->unqualified() != t)
        return t->isPointer() ? conversionSpelling(t->unqualified()) + " const"
                              : "const " + conversionSpelling(t->unqualified());
    if (t->isStructOrUnion()) return t->tag();
    if (t->isPointer()) return conversionSpelling(t->pointee()) + " *";
    if (t->isReference())
        return conversionSpelling(t->referent()) +
               (t->isRValueReference() ? " &&" : " &");
    return t->describe();
}

// `operator` and then the operator itself, read where a declarator wants a name. What
// comes back is the whole of it - "operator+" - because that is the name the
// declaration carries on. **Everything this will not take, it refuses by name.**
std::string Parser::operatorName() {
    const std::size_t pos = peek().pos;
    at_++;                                    // `operator`

    // The two that are written as a *pair* of tokens. `operator()` has to be
    // read here rather than left to the parameter list below, which would
    // take the `()` for an empty one and leave the declaration with no name.
    if (peek().is("(")) { at_++; expect(")"); return "operator()"; }
    if (peek().is("[")) { at_++; expect("]"); return "operator[]"; }

    const std::string spelling = peek().text;

    // The array forms: a class's own, which `new T[n]` and `delete[] p` reach
    // by [class.free]/2, or at namespace scope a replacement or the library's.
    if ((spelling == "new" || spelling == "delete") && peekAt(1).is("[")) {
        at_ += 2;
        expect("]");
        return "operator" + spelling + "[]";
    }
    if (spelling == "->*")
        src_.fail(pos, "'operator->*' is not supported yet");
    // **[over.literal]/1: `operator "" _km`**, or `""_km` with the suffix run onto the quotes.
    if (peek().kind == TokenKind::Str) {
        const Token &q = peek();
        if (!q.text.empty() || q.prefix != 0 || q.wide)
            src_.fail(q.pos, "the string after 'operator' must be '\"\"' - [over.literal]/1 "
                             "names a literal operator by an empty string and a suffix");
        std::string suffix = q.udSuffix;
        at_++;
        if (suffix.empty()) {
            if (peek().kind != TokenKind::Ident)
                src_.fail(peek().pos, "a literal operator is named 'operator\"\"' and an "
                                      "identifier, its suffix - [over.literal]/1");
            suffix = peek().text;
            at_++;
        }
        return "operator\"\" " + suffix;
    }
    // **A type after `operator` is a conversion function**, not an operator
    // that happens to be spelled with letters - `new` and `delete` being the
    // two that are.
    if (peek().kind != TokenKind::Punct && spelling != "new" && spelling != "delete") {
        StorageClass csc;
        Qualifiers cq;
        const Type *to = specifiers(&csc, &cq);
        if (cq.isConst) to = types_.withConst(to);
        // **A conversion-declarator is only `*` and `&`** - [class.conv.fct]
        // and the grammar for conversion-type-id, which has no function and no
        // array declarator in it.
        for (;;) {
            if (consume("*")) {
                to = types_.pointerTo(to);
                while (peek().is("const") || peek().is("volatile")) {
                    if (peek().is("volatile")) refuseVolatilePointer();
                    to = types_.withConst(to);
                    at_++;
                }
                continue;
            }
            if (peek().is("&") && !peekAt(1).is("&")) {
                at_++;
                to = types_.referenceTo(to);
                continue;
            }
            break;
        }
        conversionTarget_ = to;
        return "operator " + conversionSpelling(to);
    }
    if (findOperator(spelling) == nullptr)
        src_.fail(peek().pos, "'" + spelling + "' is not an operator, so "
                              "there is nothing here to overload");
    at_++;
    return "operator" + spelling;
}

// An operator this compiler can *name* but cannot yet reach from an expression,
// refused where it is declared. Which dispatch is missing depends on the parameter
// list, so it is asked once that is read. Accepting one leaves an uncallable function.
void Parser::checkOperatorDeclarable(const std::string &name,
                                     const std::vector<const Type *> &params,
                                     bool member, std::size_t pos,
                                     bool internal) {
    if (!literalSuffix(name).empty()) {
        checkLiteralOperator(name, params, member, pos);
        return;
    }
    const std::string spelling = operatorSpelling(name);
    if (spelling.empty() || findOperator(spelling) == nullptr) return;
    // **An allocation function is an operator in name only** - [basic.stc.dynamic]:
    // `operator new` takes a size_t and `operator delete` a `void *`, member or
    // not, and nothing below applies to them.
    if (spelling == "new" || spelling == "delete" ||
        spelling == "new[]" || spelling == "delete[]") {
        if (!member && internal)
            src_.fail(pos, "'" + name + "' at namespace scope cannot be "
                           "static - [basic.stc.dynamic]/2 makes the "
                           "replacement the one the whole program calls");
        const bool sized = spelling == "new" || spelling == "new[]";
        const Type *first = params.empty() ? nullptr : params[0]->unqualified();
        const bool ok = first != nullptr &&
                        (sized ? first == types_.get(target_.sizeType())
                               : (first->isPointer() && first->pointee()->unqualified()->isVoid()));
        if (!ok)
            src_.fail(pos, "'" + name + "' must take " +
                           std::string(sized ? "a size_t" : "a 'void *'") +
                           " first - [basic.stc.dynamic.allocation]");
        // The library's placement pair - `(size_t, void *)`, `(void *, void
        // *)` - may be declared, as <new> declares it; `new (p) T` builds at
        // p without calling it, which is what that pair does.
        if (params.size() == 2 && !member) {
            const Type *second = params[1]->unqualified();
            if (second->isPointer() && second->pointee()->unqualified()->isVoid()) return;
            // And the nothrow pair, `(size_t, const std::nothrow_t &)`, which <new> declares.
            if (second->isReference() && second->pointee()->unqualified()->isStructOrUnion() &&
                second->pointee()->unqualified()->tag() == "std::nothrow_t") return;
        }
        // Any further parameters are placement ones - [expr.new]/14 reaches
        // them from `new (a, b) T`, and a deallocation's from [expr.new]/20.
        return;
    }

    // **[over.oper]/6: a non-member operator needs a class or an enumeration
    // among its parameters**, or a reference to one.
    if (!member && !params.empty()) {
        bool overClass = false;
        for (std::size_t k = 0; k < params.size(); k++) {
            const Type *p = params[k];
            if (p->isReference()) p = p->referent();
            p = p->unqualified();
            if (p->isStructOrUnion() || p->isEnumeration()) overClass = true;
        }
        if (!overClass)
            src_.fail(pos, "'" + name + "' takes no parameter of class or "
                           "enumeration type, and [over.oper] asks every "
                           "operator function for one - an operator over "
                           "built-in types already has its meaning, and this "
                           "declaration could never be called");
    }

    // `this` is the first operand of a member operator and is not in the list.
    const std::size_t operands = params.size() + (member ? 1 : 0);

    static const char *const binary[] = {
        "+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>",
        "==", "!=", "<", "<=", ">", ">="
    };
    if (operands == 2)
        for (const char *k : binary)
            if (spelling == k) return;

    static const char *const unary[] = {
        "+", "-", "*", "&", "!", "~", "++", "--"
    };
    if (operands == 1)
        for (const char *k : unary)
            if (spelling == k) return;

    // **The postfix increment is the one operator whose arity lies.**
    if (operands == 2 && (spelling == "++" || spelling == "--")) return;

    // **The compound assignments, `@=`, member or not.** [over.ass]/1 restricts
    // plain `=` to a member and says nothing about these; [over.binary]/1 lets
    // one be a non-member of two parameters, `operator*=(Q &, const Q &)`.
    static const char *const compound[] = {
        "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="
    };
    if (operands == 2)
        for (const char *k : compound)
            if (spelling == k) return;

    // **[over.sub]: subscripting is a member and takes exactly one argument.**
    if (spelling == "[]" && operands == 2 && member) return;

    // **[over.ass]**.
    if (spelling == "=" && operands == 2 && member) return;

    // **[over.ref]: `operator->` is a member and takes nothing.**
    if (spelling == "->" && operands == 1 && member) return;

    // The call operator has no arity to check: [over.call] lets it take
    // whatever it likes, and it has no non-member form to be confused with.
    if (spelling == "()" && member) return;
    if (spelling == "()")
        src_.fail(pos, "'operator()' has to be a non-static member function - "
                       "[over.call] gives it no non-member form, so there is no "
                       "class here for it to be the call operator of");

    const std::string how = operands == 1 ? "a unary " : "a binary ";
    src_.fail(pos, how + "'operator" + spelling + "' is not supported yet - "
                   "it can be given the name the linker wants, and there is no "
                   "path from an expression to it, so declaring one would make "
                   "a function nothing can call");
}

void Parser::checkLiteralOperator(const std::string &name,
                                  const std::vector<const Type *> &params,
                                  bool member, std::size_t pos) {
    const std::string shown = "operator\"\"" + literalSuffix(name.substr(name.rfind(':') + 1));
    if (member)
        src_.fail(pos, "literal operator '" + shown + "' must be in a namespace or global "
                       "scope - [over.literal]/2");
    if (cLinkage_ > 0)
        src_.fail(pos, "literal operator must have C++ linkage - [over.literal]/6");
    for (std::size_t i = 0; i < pendingDefaults_.size(); i++)
        if (pendingDefaults_[i] != 0)
            src_.fail(pos, "literal operator cannot have a default argument - [over.literal]/8");
    // A template's specialization takes nothing, nor a read of the template: its own list is checked where it is declared.
    if (params.empty() && (!instantiationKey_.empty() || patternUses_)) return;
    auto character = [&](const Type *t) {
        const Kind k = t->unqualified()->kind();
        return k == Kind::Char || k == Kind::WChar || k == Kind::Char16 || k == Kind::Char32;
    };
    bool ok = false;
    if (params.size() == 1) {
        const Type *p = params[0]->unqualified();
        ok = p->kind() == Kind::ULongLong || p->kind() == Kind::LongDouble || character(p) ||
             (p->isPointer() && p->pointee()->isConst() &&
              p->pointee()->unqualified()->kind() == Kind::Char);
    } else if (params.size() == 2) {
        const Type *p = params[0]->unqualified();
        ok = p->isPointer() && p->pointee()->isConst() && character(p->pointee()) &&
             params[1]->unqualified() == types_.get(target_.sizeType());
    }
    if (!ok)
        src_.fail(pos, "invalid literal operator parameter list for '" + shown + "' - "
                       "[over.literal]/3 takes (const char *), (unsigned long long), (long "
                       "double), one character type, or a pointer to const characters and a "
                       "size_t");
}

void Parser::checkLiteralOperatorTemplate(const TemplateDecl &decl, const Type *pattern) {
    const bool chars = decl.params.size() == 1 && decl.params[0].isPack &&
                       decl.params[0].type != nullptr && !decl.params[0].isTemplate &&
                       decl.params[0].type->unqualified()->kind() == Kind::Char;
    if (!chars)
        src_.fail(decl.pos, "template parameter list for literal operator must be 'char...' - "
                            "[over.literal]/5");
    if (pattern != nullptr && !pattern->params().empty())
        src_.fail(decl.pos, "literal operator template cannot have any parameters - "
                            "[over.literal]/5");
}

// `expectIdent` with the operator case in front of it. This stands wherever a
// declarator reads a name, which is three places: the plain one, the one
// after a `::`, and the one after a class template's argument list.
std::string Parser::declaredName(const char *what) {
    if (peek().is("operator")) return operatorName();
    return expectIdent(what);
}

Parser::Declared Parser::declarator(const Type *base, bool nameOptional,
                                    bool insideParens) {
    skipAttributes();

    // The const after a star qualifies the pointer, not what it points at: `char *
    // const p` is a const pointer to a writable char and `const char *p` the other
    // way round. Both are differences of type, so the declarator remembers neither.
    while (consume("*")) {
        base = types_.pointerTo(base);
        for (;;) {
            if (skipAttributes()) continue;
            if (consume("const"))    { base = types_.withConst(base); continue; }
            if (peek().is("volatile")) refuseVolatilePointer();
            break;
        }
    }

    // A reference binds after every star - `int *&r` is a reference to a pointer -
    // and there is nothing on the other side of it, a reference being no object to
    // point at. **`&&` binds like `&`**, differing only in what it will take.
    if (dialect() == Dialect::C90 && (peek().is("&") || peek().is("&&")))
        rules().refuseCxxOnly(src_, peek().pos, "a reference");
    if (consume("&&")) {
        skipAttributes();
        base = base->isReference() ? base : types_.rvalueReferenceTo(base);  // [dcl.ref]/6 collapsing
        if (peek().is("&") || peek().is("&&"))
            src_.fail(peek().pos, "there is no reference to a reference");
        if (peek().is("*"))
            src_.fail(peek().pos, "there is no pointer to a reference");
        return declarator(base, nameOptional, insideParens);
    }
    if (consume("&")) {
        skipAttributes();
        base = types_.referenceTo(base->isReference() ? base->referent() : base);
        if (peek().is("&") || peek().is("&&"))
            src_.fail(peek().pos, "there is no reference to a reference");
        if (peek().is("*"))
            src_.fail(peek().pos, "there is no pointer to a reference - a "
                                  "reference is not an object to point at");
        // [dcl.ref]/1: there is no const reference, only a reference to a
        // const. The distinction is worth keeping because the two are written
        // so nearly the same way.
        if (peek().is("const") || peek().is("volatile"))
            src_.fail(peek().pos, "a reference cannot be const or volatile "
                                  "itself - it never changes what it refers to "
                                  "anyway; 'const " +
                                  base->referent()->unqualified()->describe() +
                                  " &' is what qualifies what it refers to");
    }

    // **`int(char)`, `R(A...)`, `void()` - a function type in a type-id**, [dcl.ambig.res]/2: in an abstract
    // declarator a `(` that begins a parameter list is one, not a parenthesised declarator (M1 L1a).
    if (nameOptional && peek().is("(")) {
        std::size_t q = 1;
        while (peekAt(q).kind == TokenKind::Ident && peekAt(q + 1).is("::")) q += 2;
        if (!(q > 1 && peekAt(q).is("*")) && !atParenInitialiser()) {
            std::vector<const Type *> params;
            bool variadic = false;
            parameterTypes(params, variadic);
            return declarator(types_.functionType(base, std::move(params), variadic), nameOptional, insideParens);
        }
    }

    if (peek().is("(")) {
        std::size_t open = at_;
        const Nesting deep(this, peek().pos, "parenthesised declarator");
        at_++;
        // `int (*p)()` and `int (S::*p)()` are the same shape to this branch: what is
        // inside the parentheses points at something, so what follows them is a parameter
        // list, not an array bound. The class may be nested: `(Nest::In::*m)` (A20).
        std::size_t q = 0;
        while (peekAt(q).kind == TokenKind::Ident && peekAt(q + 1).is("::")) q += 2;
        const bool wrapsMemberPointer = q > 0 && peekAt(q).is("*");
        // `int (&f)(int)` likewise: a reference to a function, its parameter list outside.
        bool wrapsAPointer = peek().is("*") || peek().is("&") || peek().is("&&") ||
                             wrapsMemberPointer;

        // **To the matching ')' by counting brackets**: the declarator inside was read once here and again below,
        // so `int (((x)))` cost 2^N for N parentheses (review of 1.25, fix 5). Balanced in any well-formed
        // declarator; one that never closes is read the old way, so it is refused where and as it was.
        std::size_t close = open;
        int depth = 0;
        for (; close < tokens_.size() && tokens_[close].kind != TokenKind::End; close++) {
            const Token &t = tokens_[close];
            if (t.is("(") || t.is("[") || t.is("{")) depth++;
            else if (t.is(")") || t.is("]") || t.is("}")) { if (--depth == 0) break; }
        }
        if (depth == 0 && close < tokens_.size() && tokens_[close].is(")")) at_ = close;
        else declarator(types_.intType(), true, true);
        expect(")");

        std::size_t posOuter = peek().pos;
        const Type *outer;
        if (peek().is("(") && wrapsAPointer) {
            std::vector<const Type *> params;
            bool variadic = false;
            parameterTypes(params, variadic);
            // `int (S::*f)() const` is a type of its own: the function type carries the const `this` (M1 L9).
            const bool constThis = wrapsMemberPointer && consume("const");
            // `int (S::*)() &` - the ref-qualifier is the function type's, [dcl.fct]/6; a
            // pointer or reference to a non-member function type may not carry one.
            if (!wrapsMemberPointer && (peek().is("&") || peek().is("&&")))
                src_.fail(peek().pos, "a pointer or reference to a function type cannot "
                                      "have a '" + peek().text + "' qualifier - only a "
                                      "non-static member function can, [dcl.fct]/6");
            const RefQual ref = refQualifier();
            outer = types_.functionType(base, std::move(params), variadic, ref, constThis);
        } else {
            outer = arraySuffix(base, posOuter);
        }
        std::size_t after = at_;

        at_ = open + 1;
        Declared inner = declarator(outer, nameOptional, true);
        expect(")");
        at_ = after;
        return inner;
    }

    std::size_t pos = peek().pos;
    std::string name;
    std::string qualifier;

    // Replaying `~X() { ... }` from inside the class: the '~' belongs to the
    // name, and there is no '::' to hang it off.
    bool inlineDtor = false;
    if (!inlineOwner_.empty() && peek().is("~")) { at_++; inlineDtor = true; }

    // The operator test comes before the optional-name one: an abstract
    // declarator never says `operator`, so reaching it here is always a name.
    if (peek().is("operator")) name = operatorName();
    else if (nameOptional && peek().kind != TokenKind::Ident) name.clear();
    else name = expectIdent("a name");

    // **`Box<T, N>::size` - a class template's name where a class name goes.** The
    // name just read is a class template, so what follows it is an argument list and
    // the class it makes is the qualifier. The rest is read by the loop below.
    {
        auto tmpl = findTemplate(name);
        if (!name.empty() && peek().is("<") && tmpl != tmpl_.templates_.end() &&
            tmpl->second.isClass) {
            const std::size_t tpos = pos;
            const Type *cls = tmpl_.instantiateClass(tmpl->second, tpos);
            // A held `V<N>(` or `~V<N>(` replayed: the class's own name, not a qualifier.
            const bool own = !inlineOwner_.empty() && name == inlineOwnerName_ &&
                             cls->unqualified()->tag() == inlineOwner_ && peek().is("(");
            if (!own) {
                if (!peek().is("::"))
                    src_.fail(peek().pos, "'" + cls->tag() + "' is a type here, "
                                          "and a declaration needs a name after "
                                          "it");
                at_++;
                qualifier = cls->tag();
                name = declaredName("a member name");
            }
        }
    }

    if (!inlineOwner_.empty() && !name.empty() && !peek().is("::")) {
        qualifier = inlineOwner_;
        // **A specialization's constructor is written under the template's name and
        // keyed under the tag's.** The source says `Holder(`; the table says
        // "Holder<int>::Holder<int>". Only the name that *is* the class moves.
        if (name == inlineOwnerName_ && inlineOwnerName_ != inlineOwner_)
            name = localOf(inlineOwner_);
        if (inlineDtor) name = "~" + name;
        inlineOwnerName_.clear();
        inlineOwner_.clear();     // one-shot: the body's own declarations are
                                  // ordinary locals, not members
    }

    // `int Point::get()`.
    while (!name.empty() && peek().is("::")) {
        // **`int S::*p` - a pointer to a member of S.** The `::` is not qualifying a
        // name being defined; what follows it is a star. The declarator restarts from
        // that star with the member-pointer type in hand, which covers every shape.
        if (peekAt(1).is("*")) {
            const std::string of = qualifier.empty() ? name
                                                     : qualifier + "::" + name;
            const Type *cls = lookup_.findTypedef(of);
            // `int C::*p`, C a parameter of the template read: deduced from the argument's class, [temp.deduct.type]/8.
            const bool parameter = cls != nullptr && cls->kind() == Kind::TemplateParam && !base->isFunction();
            if (cls == nullptr || (!cls->isStructOrUnion() && !parameter))
                src_.fail(pos, "'" + of + "' is not a class, so '" + of +
                               "::*' names no member of anything");
            at_ += 2;                              // the '::' and the '*'
            // cl sizes a member pointer by the class's inheritance model, and an
            // incomplete class takes the three-field "unspecified" form: refused.
            if (!parameter && target_.microsoftNames() && !cls->isComplete() && cls->microsoftInheritanceModel() == 3)
                src_.fail(pos, "'" + of + "::*' before '" + of + "' is complete - "
                               "the Microsoft ABI sizes a pointer to a member by "
                               "the class's inheritance model, and an incomplete "
                               "class takes the widest form (cl's unspecified "
                               "model, 12 and 24 bytes). Not supported yet; "
                               "define the class first");
            const Type *mp;
            if (base->isFunction()) {
                mp = types_.memberFunctionPointerTo(cls, base, target_);
            } else {
                mp = types_.memberPointerTo(cls, base);
            }
            for (;;) {
                if (consume("const"))    { mp = types_.withConst(mp); continue; }
                if (peek().is("volatile")) refuseVolatilePointer();
                break;
            }
            return declarator(mp, nameOptional, insideParens);
        }
        at_++;
        qualifier = qualifier.empty() ? name : qualifier + "::" + name;
        bool destructor = consume("~");
        name = declaredName("a member name after '::'");
        if (destructor) name = "~" + name;
    }
    // `int b::f()` inside `namespace a`: the qualifier's first name is found innermost first, `a::b`.
    if (!qualifier.empty() && !lookup_.namespaces_.count(qualifier)) {
        const std::size_t cut = qualifier.find("::");
        const std::string head = qualifier.substr(0, cut);
        const std::string ns = lookup_.namespaceNamed(head);
        if (!ns.empty() && ns != head)
            qualifier = ns + (cut == std::string::npos ? std::string() : qualifier.substr(cut));
    }

    skipAttributes();
    // `int D::modes_[Count]`: the bound after a class's declarator-id is in its scope.
    const Type *declaredIn = qualifier.empty() ? nullptr : lookup_.findTypedef(qualifier);
    if (outsideBound_ != nullptr && declaredIn != nullptr) hideOutside(declaredIn);
    const Type *t;
    // cx-m87e: `[3]` or `[N]` asks nothing of the class, and is read here.
    const bool plainBound = peek().is("[") && peekAt(2).is("]") && !peekAt(3).is("[") && (peekAt(1).kind == TokenKind::Num || nonTypePatternParams_.count(peekAt(1).text) != 0);
    if (patternOnly_ && !qualifier.empty() && peek().is("[") && !plainBound) {
        // `C<T>::arr[Count]` read as a pattern: the class has no members to fold the bound from, and only
        // the name is asked - its own definition reads it again.
        while (consume("[")) {
            for (int depth = 1; depth > 0; at_++) {
                if (peek().kind == TokenKind::End) src_.fail(peek().pos, "expected ']'");
                if (peek().is("[")) depth++;
                else if (peek().is("]")) depth--;
            }
        }
        t = types_.arrayOf(base, -1);
    } else {
        const StaticMemberScope scope(this, declaredIn != nullptr && declaredIn->isStructOrUnion() &&
                                            peek().is("[") ? declaredIn : nullptr);
        // `int ns::f(S s)`: what follows the declarator-id is looked up in ns, [basic.lookup.unqual]/8.
        struct Restore {
            std::vector<std::string> &stack; const std::vector<std::string> saved;
            ~Restore() { stack = saved; }
        } restore{ namespaceStack_, namespaceStack_ };
        if (declaredIn == nullptr && !qualifier.empty() && lookup_.namespaces_.count(qualifier)) {
            namespaceStack_.clear();
            for (std::size_t s = 0, e; s <= qualifier.size(); s = e + 2) {
                e = qualifier.find("::", s);
                if (e == std::string::npos) e = qualifier.size();
                namespaceStack_.push_back(qualifier.substr(s, e - s));
            }
        }
        t = arraySuffix(base, pos);
    }
    skipAttributes();
    // [dcl.fct]/5: `int f(int)`, a parameter of function type its list adjusts to a pointer - a name where one is optional is a parameter's.
    if (nameOptional && !insideParens && !name.empty() && qualifier.empty() && t == base && peek().is("(")) {
        std::vector<const Type *> params;
        bool variadic = false;
        parameterTypes(params, variadic);
        t = types_.functionType(base, std::move(params), variadic);
    }

    std::size_t paramsAt = 0;
    if (insideParens && peek().is("(")) {
        paramsAt = at_;
        std::vector<const Type *> ignored;
        bool ignoredVariadic = false;
        parameterTypes(ignored, ignoredVariadic);
        consume("const");     // `int (S::*pm() const)()`: the function's own, read again with its parameters from paramsAt
        refQualifier();
    }

    return Declared{ name, t, pos, paramsAt, qualifier };
}


RefQual Parser::refQualifier() {
    if (consume("&"))  return RefQual::LValue;
    if (consume("&&")) return RefQual::RValue;
    return RefQual::None;
}

// **`V<N>(` and `~V<N>(` in V<N>'s own body name its constructor and destructor**:
// the injected-class-name with its own arguments, [temp.local]/1. C++11 takes it, C++20
// does not. Asked only of a specialization, and its arguments must make this very class.
bool Parser::atOwnTemplateId(const std::string &tag, const std::string &local) {
    if (peek().kind != TokenKind::Ident || peek().text != local || !peekAt(1).is("<") ||
        tag.find('<') == std::string::npos)
        return false;
    auto tmpl = findTemplate(local);
    if (tmpl == tmpl_.templates_.end() || !tmpl->second.isClass) return false;
    const std::size_t save = at_;
    at_++;
    const Type *cls = tmpl_.instantiateClass(tmpl->second, peek().pos);
    if (cls != nullptr && cls->unqualified()->tag() == tag && peek().is("(")) return true;
    at_ = save;
    return false;
}

// `V<...>(` ahead: a name, an argument list whose angles balance, then a parenthesis.
bool Parser::ownArgsThenParen() const {
    if (!peekAt(1).is("<")) return false;
    int depth = 0;
    for (std::size_t i = 1;; i++) {
        const Token &t = peekAt(i);
        if (t.kind == TokenKind::End || t.is(";") || t.is("{")) return false;
        if (t.is("<")) depth++;
        else if (t.is(">")) depth--;
        else if (t.is(">>")) depth -= 2;
        if (depth <= 0) return depth == 0 && peekAt(i + 1).is("(");
    }
}
