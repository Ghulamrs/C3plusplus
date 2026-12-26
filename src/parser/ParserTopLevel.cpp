// The parser: the top level, and what a translation unit holds.
#include "Parser.h"
#include "ParserInternal.h"
#include "../Mangle.h"
#include "../Source.h"

#include <algorithm>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

bool Parser::linkageSpecification() {
    if (!peek().is("extern") || peekAt(1).kind != TokenKind::Str) return false;
    at_++;
    std::size_t pos = peek().pos;
    std::string language = peek().text;
    at_++;

    if (language != "C" && language != "C++")
        src_.fail(pos, "'" + language + "' is not a linkage this compiler "
                       "knows - the standard fixes only \"C\" and \"C++\", "
                       "and every other spelling is the implementation's own");

    bool c = language == "C";
    if (c) cLinkage_++;

    if (consume("{")) {
        while (!peek().is("}")) {
            if (peek().kind == TokenKind::End)
                src_.fail(pos, "this 'extern \"" + language + "\"' block is "
                               "never closed");
            topLevelRecovering(*current_);
        }
        at_++;
    } else {
        directLinkage_ = true;
        topLevel(*current_);
        directLinkage_ = false;
    }

    if (c) cLinkage_--;
    return true;
}

void Parser::topLevel(Program &program) {
    // `namespace N { ... }` - a scope that qualifies what is declared in it, and nothing else.
    // Everything inside is read by this same function, so a namespace nests, may be reopened,
    // and may hold anything a file may hold. `inline namespace N { }` is [namespace.def]/8.
    const bool inlineNs = peek().is("inline") && peekAt(1).is("namespace");
    if (inlineNs) at_++;
    if (peek().is("namespace")) {
        const std::size_t pos = peek().pos;
        at_++;
        if (inlineNs && peekAt(1).is("="))
            src_.fail(pos, "'inline' goes on a namespace definition, and this is an alias");
        // **An unnamed namespace, opened under the name the ABI gives it.** An `inline` one
        // is that with the mark: its using-directive already makes every member visible.
        if (peek().is("{")) {
            at_++;
            const std::string tag = "_GLOBAL__N_1";
            const bool outer = inUnnamedNamespace_;
            namespaceStack_.push_back(tag);
            lookup_.namespaces_.insert(namespacePrefix().substr(
                                   0, namespacePrefix().size() - 2));
            if (inlineNs) lookup_.inlineNamespaces_.insert(namespacePrefix().substr(0, namespacePrefix().size() - 2));
            inUnnamedNamespace_ = true;
            while (!peek().is("}")) {
                if (peek().kind == TokenKind::End)
                    src_.fail(pos, "this namespace never closes");
                topLevelRecovering(program);
            }
            at_++;                              // the '}'
            const std::string opened = namespacePrefix().substr(
                                           0, namespacePrefix().size() - 2);
            namespaceStack_.pop_back();
            inUnnamedNamespace_ = outer;
            // The directive is not undone at the closing brace: an unnamed
            // namespace's names answer an unqualified lookup for the rest of
            // the file, which is the whole of what it is for.
            lookup_.openNamespace(opened);
            return;
        }
        const std::size_t namePos = peek().pos;
        std::string name = expectIdent("a namespace name");
        // `namespace N::M { }` is C++17; nesting is written out here.
        if (peek().is("::"))
            src_.fail(peek().pos, "a nested namespace written 'N::M' is C++17 "
                                  "- open them one at a time");
        if (consume("=")) { namespaceAlias(name, pos); return; }
        expect("{");
        namespaceStack_.push_back(name);
        const std::string path = namespacePrefix().substr(0, namespacePrefix().size() - 2);
        // The first definition decides: reopened later with or without `inline` it stays
        // what it was, and a plain one reopened `inline` is refused as clang refuses it.
        if (inlineNs && lookup_.namespaces_.count(path) && !lookup_.inlineNamespaces_.count(path))
            src_.fail(namePos, "non-inline namespace cannot be reopened as inline");
        if (inlineNs) lookup_.inlineNamespaces_.insert(path);
        lookup_.namespaces_.insert(path);
        // Nested in an inline one it is the enclosing namespace's too: `lib::inner` for `lib::v2::inner`.
        {
            const std::vector<std::string> alts = lookup_.inlineAliasPrefixes(namespacePrefix());
            for (std::size_t a = 0; a < alts.size(); a++)
                lookup_.namespaces_.insert(alts[a].substr(0, alts[a].size() - 2));
        }
        const bool aliased = !lookup_.inlineAliasPrefixes(namespacePrefix()).empty();
        while (!peek().is("}")) {
            if (peek().kind == TokenKind::End)
                src_.fail(pos, "this namespace never closes");
            const TableSizes before = lookup_.tableSizes();
            topLevelRecovering(program);
            if (aliased) lookup_.aliasInlineMembers(before);
        }
        at_++;                                  // the '}'
        namespaceStack_.pop_back();
        return;
    }

    if (staticAssertion()) return;

    // `using namespace N;` - the names in N answer an unqualified lookup from
    // here on. A using-*declaration*, `using N::f;`, names one thing and is a
    // different rule; it is refused by name.
    if (peek().is("using")) {
        if (aliasDeclaration(namespacePrefix())) return;
        const std::size_t pos = peek().pos;
        at_++;
        // **`using N::f;` names one thing, and what it leaves behind is an
        // alias.**
        if (!peek().is("namespace")) {
            const bool fromGlobal = consume("::");
            std::string target = expectIdent("a name after 'using'");
            while (peek().is("::")) {
                at_++;
                target += "::" + expectIdent("a name after '::'");
            }
            expect(";");
            const std::string::size_type cut = target.rfind("::");
            if (!fromGlobal && cut == std::string::npos)
                src_.fail(pos, "a using-declaration names something declared "
                               "elsewhere, so it takes a qualified name: "
                               "'using N::f;', or 'using ::f;' for one at "
                               "global scope");
            const std::string written = target;
            // [basic.lookup.qual]/1: the qualifier's first name is found innermost first, so
            // `using s::Sy;` inside `namespace a` names `a::s::Sy`.
            if (!fromGlobal && cut != std::string::npos) {
                const std::string::size_type first = target.find("::");
                const std::string scope = lookup_.namespaceNamed(target.substr(0, first));
                if (!scope.empty()) target = scope + target.substr(first);
            }
            // What another using-declaration put there: `using std::scanf;` over <cstdio>'s `using ::scanf;`.
            target = lookup_.followUsingDeclaration(target);
            // **Refused by name if it names nothing**, rather than recorded and
            // found missing at the use - the position of the declaration is the
            // one that says which name was meant.
            if (!lookup_.hasTypeNamed(target) && !lookup_.hasFunctionNamed(target) &&
                !lookup_.hasGlobalNamed(target) &&
                lookup_.namespaces_.find(target) == lookup_.namespaces_.end())
                src_.fail(pos, "'" + written + "' is not declared, so there is "
                               "nothing here for this using-declaration to "
                               "name");
            const std::string shortName =
                cut == std::string::npos ? written : written.substr(cut + 2);
            const std::string declared = namespacePrefix() + shortName;
            if (declared != target) usingDeclarations_[declared] = target;
            return;
        }
        at_++;
        std::string opened = expectIdent("a namespace name");
        while (peek().is("::")) {
            at_++;
            opened += "::" + expectIdent("a namespace name");
        }
        expect(";");
        // The directive names the namespace an alias stands for, [namespace.alias]/2.
        const std::string resolved = resolveNamespaceName(opened);
        lookup_.openNamespace(resolved.empty() ? opened : resolved);
        return;
    }

    // Taken before anything nested can read it: `extern "C" extern "C" int x;` sets it again.
    const bool direct = directLinkage_;
    directLinkage_ = false;
    if (linkageSpecification()) return;
    if (externTemplateDeclaration()) return;
    if (templateDeclaration()) return;

    StorageClass sc;
    Qualifiers quals;
    std::size_t scPos = peek().pos;
    const std::size_t specStart = at_;
    const Type *base = specifiers(&sc, &quals);
    // [dcl.link]/7: linkage, and whether this defines, are what `extern` would give - so
    // `extern "C" int u;` declares and `extern "C" const int k = 5;` is external. No storage class.
    if (direct) {
        if (sc == StorageStatic || sc == StorageExtern)
            src_.fail(scPos, std::string("a declaration written straight after 'extern \"C\"' takes no storage "
                             "class - [dcl.link]/7 already makes it '") + (sc == StorageStatic ? "extern', and 'static' contradicts it"
                             : "extern', and saying it twice is refused"));
        if (sc == StorageNone) sc = StorageExtern;
    }

    if (peek().is(";")) {
        // [class.union]/6: a nameless union declares its members here; a nameless struct is clang's refusal.
        if (base->isStructOrUnion() && base->tag().empty()) {
            std::size_t key = specStart;
            while (key + 1 < at_ && !tokens_[key].is("union") && !tokens_[key].is("struct") && !tokens_[key].is("class")) key++;
            if (base->kind() != Kind::Union)
                src_.fail(tokens_[key].pos, "anonymous structs are a GNU extension");
            declareAnonymousUnionObject(base, sc, tokens_[key].pos, false);
        }
        at_++;
        return;
    }

    if (sc == StorageRegister)
        src_.fail(scPos, "'register' is a storage class for a local or a "
                         "parameter, and this is file scope");
    if (sc == StorageAuto)
        src_.fail(scPos, "'auto' is a storage class for a local, and this is "
                         "file scope - every object here has static duration");

    if (sc == StorageTypedef) {
        do {
            Declared td = declarator(base);
            refuseThreadLocalHere(quals.isThreadLocal, td.pos);
            typedefFunctionSuffix(td);
            // **A typedef at namespace scope is keyed by its qualified name**, the way a class's tag is.
            const std::string key = namespacePrefix() + td.name;
            // [dcl.typedef]/2 lets this scope's own be redeclared to the same type ("typedef struct S S;"),
            // and a namespace's `typedef short T;` hides a global `T` rather than redeclaring it.
            if (const Type *had = lookup_.findGlobalTypedef(key))
                if (had != td.type && lookup_.typedefs_[lookup_.typedefIndex_.find(key)->second].name == key)
                    src_.fail(td.pos, "'" + td.name + "' is typedefed twice, "
                                      "and not to the same type: it was '" +
                                      had->describe() + "' and is now '" +
                                      td.type->describe() + "'");
            lookup_.typedefIndex_[key] = lookup_.typedefs_.size();
            lookup_.typedefs_.push_back(TypedefName{ key, td.type });
            if (td.type->tag().empty()) td.type->nameForLinkage(key, td.name, nullptr, key != td.name);
        } while (consume(","));
        expect(";");
        return;
    }

    locals_.clear();
    fnVars_.clear();
    scopeStarts_.clear();
    closeBlockFunctions();
    blocks_.clear();
    blockStack_.clear();
    blockAt_.clear();
    blocks_.push_back(0);
    blockStack_.push_back(0);
    enterScope();
    frameSize_ = 0;
    freeSlots_.clear();
    logFrame('z', nullptr, frameAlign_, 0);     // as aligned as the last frame left it: only a nested function resets it
    // The guards this frame makes start here, a constructor's mem-initialisers' among them (M1).
    const std::size_t frameGuards = guardSlots_.size();
    const std::size_t declMark = syntaxTree_.size(), declLo = peek().pos;
    Declared d = declarator(base);
    VarNote global(*this, declMark, declLo);     // after d, so that it is destroyed - and reads d - first
    // A variable at namespace scope is a `var` node over its initialiser; a function records its own definition.
    if (d.type != nullptr && !d.name.empty()) {
        global.d = &d;
        global.ahead();
        global.function = (peek().is("(") && !atParenInitialiser()) || d.paramsAt != 0 || d.type->isFunction();
    }
    // A closure's `operator()` reads the enclosing function's const locals for their values,
    // [expr.prim.lambda]/12 - declared first, so that a parameter or a local of the body hides one (1.27).
    {
        std::map<std::string, std::vector<Local> >::const_iterator cc = closureConstants_.find(d.qualifier);
        if (cc != closureConstants_.end()) locals_ = cc->second;
    }

    // **A `constexpr` function was refused by name until 7.5b**: accepting it as an
    // ordinary function would compile and then quietly fail to be constant where the
    // keyword was written for. The '(' still ahead tells a function from an object.
    const bool constexprFunction =
        quals.isConstexpr &&
        ((peek().is("(") && !atParenInitialiser()) || d.paramsAt != 0 || d.type->isFunction());

    // **`inline` is a function specifier here**, marking the definition mergeable across units - weak or
    // COMDAT, as a template specialization is; [dcl.constexpr]/2 makes a `constexpr` function inline too.
    const bool inlineFunction =
        (quals.isInline && (peek().is("(") || d.paramsAt != 0 || d.type->isFunction())) ||
        constexprFunction;
    if (quals.isInline && !inlineFunction)
        src_.fail(d.pos, "'inline' on a variable is a C++17 feature, and this "
                         "compiler is C++11 - 'inline' marks a function's "
                         "definition mergeable across translation units");

    // **`constexpr` does not make the return type const**, and it is measured rather
    // than reasoned: cl and clang both spell `constexpr int sq(int)` as ?sq@@YAHH@Z.
    // The keyword sets isConst because on an *object* that is exactly what it means.
    if (constexprFunction && !d.type->isFunction())
        d.type = constexprReturn(d.type, base, quals);

    // **`int ns::f(int)` defines the `f` declared in namespace `ns`**: a
    // qualifier that names a namespace is folded into the name, which is how
    // a function in a namespace is keyed throughout (the review's A17).
    std::vector<std::string> definedIn;
    std::string absoluteName;
    if (!d.qualifier.empty() && lookup_.namespaces_.find(d.qualifier) != lookup_.namespaces_.end() &&
        lookup_.findTypedef(d.qualifier) == nullptr) {
        // [basic.lookup.unqual]/6: its body looks names up in that namespace, as if written there.
        for (std::size_t s = 0, e; s <= d.qualifier.size(); s = e + 2) {
            e = d.qualifier.find("::", s);
            if (e == std::string::npos) e = d.qualifier.size();
            definedIn.push_back(d.qualifier.substr(s, e - s));
        }
        // Relative to the namespace it is written in, which every key below puts back on;
        // lookupSignature takes a qualified name as absolute, so it is handed the whole one.
        absoluteName = d.qualifier + "::" + d.name;
        const std::string prefix = namespacePrefix();
        const bool within = !prefix.empty() && d.qualifier.compare(0, prefix.size(), prefix) == 0;
        d.name = within ? absoluteName.substr(prefix.size()) : absoluteName;
        d.qualifier.clear();
    } else if (!d.qualifier.empty()) {
        // A member of a class in a namespace: its body, parameters and initialiser read there too.
        const Type *owner = lookup_.findTypedef(d.qualifier);
        if (owner != nullptr && owner->isStructOrUnion()) definedIn = lookup_.classNamespacePath(owner);
    }
    struct DefinitionNamespace {
        std::vector<std::string> &slot; std::vector<std::string> saved;
        ~DefinitionNamespace() { slot = saved; }
    } definitionScope{ definitionNamespace_, definitionNamespace_ };
    if (!definedIn.empty()) definitionNamespace_ = definedIn;
    struct NamespaceSwap {
        std::vector<std::string> &stack; std::vector<std::string> saved; bool on;
        void enter(const std::vector<std::string> &to) { if (to.empty()) return; saved = stack; stack = to; on = true; }
        void leave() { if (on) stack = saved; on = false; }
        ~NamespaceSwap() { leave(); }
    } inNamespace{ namespaceStack_, {}, false };

    // **`S g(1);` at file scope is a construction, not a prototype**: a
    // parameter list begins with a type name or is empty, the local path's own
    // question, and `S g();` is the function C++ says it is.
    bool scalarInitAhead = false;
    if (peek().is("(") && d.paramsAt == 0 && d.qualifier.empty() &&
        !d.type->isStructOrUnion() && !d.type->isArray() &&
        !d.type->isReference() && !d.type->isFunction() &&
        (sc != StorageExtern || direct) && !constexprFunction && !inlineFunction) {
        inNamespace.enter(definedIn);
        scalarInitAhead = atParenInitialiser();
        inNamespace.leave();
    }

    bool constructionAhead = scalarInitAhead;
    if (peek().is("(") && d.paramsAt == 0 && d.type->isStructOrUnion() &&
        !d.type->tag().empty() &&
        hasConstructors(d.type->tag())) {
        if (!d.qualifier.empty()) {
            // Qualified, the class answers: `S H::m(4)` defines a static member
            // only where H declares one - a member function's parameters may be
            // class-scope typedefs the scan cannot see (`string::substr` was).
            const Type *owner = lookup_.findTypedef(d.qualifier);
            constructionAhead = owner != nullptr && owner->isStructOrUnion() &&
                                owner->findStaticMember(d.name) != nullptr;
        } else {
            constructionAhead = atParenInitialiser();
        }
    }

    // `int Counter::total = 0;` - a static member's definition. A member *function*'s
    // is spelled the same way up to here and told apart by the '(' that follows, which
    // is the same question the class body asks about a member.
    if (!d.qualifier.empty() && (!peek().is("(") || constructionAhead) &&
        d.paramsAt == 0 && !d.type->isFunction()) {
        // **`static` belongs to the declaration inside the class, not to this
        // definition** - [class.static.data]/2.
        if (sc == StorageStatic)
            src_.fail(scPos, "'static' can only be written on the declaration "
                             "inside '" + d.qualifier + "' - the definition of "
                             "'" + d.qualifier + "::" + d.name + "' is written "
                             "without it");
        inNamespace.enter(definedIn);
        if (quals.isConstexpr) d.type = constexprObject(d.type);
        defineStaticMember(d, program, quals.isThreadLocal);
        return;
    }

    if (d.type->isFunction() && d.paramsAt == 0 && !peek().is("(")) {
        std::vector<const Type *> ps(d.type->params());
        declareFunction(d.name, d.type->returns(), ps,
                        d.type->isVariadicFn(), false, d.pos,
                        sc == StorageStatic);
        if (peek().is("{"))
            src_.fail(d.pos, "'" + d.name + "' cannot be *defined* through a "
                             "typedef - the body has no names for the "
                             "parameters; write the parameter list out");
        expect(";");
        return;
    }

    if ((!peek().is("(") || constructionAhead) && d.paramsAt == 0) {
        // `int a::b::v = k;` is read as if written in a::b, its initialiser too - [basic.lookup.unqual]/13.
        if (!absoluteName.empty()) {
            inNamespace.enter(definedIn);
            d.name = absoluteName.substr(absoluteName.rfind("::") + 2);
        }
        const Type *deducedSoFar = nullptr;
        for (;;) {
            if (quals.isConstexpr) d.type = constexprObject(d.type);
            if (tmpl_.mentionsDeduced(d.type)) {
                d.type = deduceAuto(d.type, d.name, d.pos);
                checkOneDeducedType(deducedSoFar, lastDeducedAuto_, d.name,
                                    d.pos);
            }
            if (d.type->isVoid()) src_.fail(d.pos, "'" + d.name + "' cannot have type void");
            // **A reference at file scope** holds a pointer, so its storage is
            // one; bound in the image where the initialiser is a global's
            // address and in the init function otherwise.
            if (d.type->isReference()) {
                const std::string gname =
                    (namespaceStack_.empty() || cLinkage_ > 0)
                        ? d.name : namespacePrefix() + d.name;
                GlobalSym *prev = lookup_.findGlobalToUpdate(gname);
                if (prev != nullptr && prev->type != d.type)
                    src_.fail(d.pos, "'" + d.name + "' was already declared as '" +
                                     prev->type->describe() + "', not '" +
                                     d.type->describe() + "'");
                const bool internal = internalLinkage(sc);
                refuseVolatileWithLinkage(quals.isVolatile, internal, d.pos);
                const std::string symbol = prev != nullptr
                    ? prev->symbol : linkage_.dataSymbol(gname, d.type, internal, d.pos);
                const bool defines = !(sc == StorageExtern && !peek().is("="));
                std::vector<GlobalPiece> pieces;
                bool hasInit = false;
                const ThreadLocalObject tlo(this, quals.isThreadLocal);
                if (defines) {
                    if (prev != nullptr && prev->emitted)
                        src_.fail(d.pos, "'" + d.name + "' is defined twice");
                    const FunctionState outer = enterInitFunction();
                    bindStaticReference(d, symbol, pieces, hasInit, &initSink());
                    leaveInitFunction(outer, symbol);
                }
                if (prev != nullptr) {
                    if (defines) { prev->emitted = true; prev->hasInit = true; }
                } else {
                    lookup_.globalIndex_[gname] = lookup_.globals_.size();
                    lookup_.globals_.push_back(GlobalSym{ gname, symbol, d.type, false,
                                                  defines, defines, false, 0 });
                }
                // A thread_local reference bound in __tls_init is reached through the wrapper, one
                // bound in the image directly; what another unit defines, through the wrapper.
                noteThreadLocal(prev != nullptr ? *prev : lookup_.globals_.back(), prev != nullptr, quals.isThreadLocal,
                                d.name, defines ? !hasInit : true, !internal, defines, d.pos);
                if (defines)
                    program.module.data.globals.push_back(Global{ gname, symbol,
                                                      types_.pointerTo(d.type->referent()),
                                                      std::move(pieces), hasInit,
                                                      internal, false });
                if (defines) program.module.data.globals.back().isThreadLocal = quals.isThreadLocal;
                if (!consume(",")) break;
                inNamespace.leave();   // a second declarator is read where the first was written
                d = declarator(base);
                continue;
            }

            // **An array of a class with a constructor** at file scope goes
            // the way one object does: built before main by the class's loop,
            // destroyed at exit by a helper - buildStaticArrayConstruction.
            const Type *arrayClass = nullptr;
            {
                const Type *elem = d.type;
                while (elem->isArray()) elem = elem->pointee();
                const Type *plain = elem->unqualified();
                if (d.type->isArray() && plain->isStructOrUnion() &&
                    !plain->tag().empty() &&
                    (hasConstructors(plain->tag()) ||
                     destructorOf(plain) != nullptr))
                    arrayClass = plain;
            }

            // **A class with a constructor, at file scope.** This path had no test at
            // all, so the object was laid out as bytes and the constructor never ran.
            if (arrayClass != nullptr ||
                (d.type->isStructOrUnion() && !d.type->tag().empty())) {
                // **Built before main**, [basic.start.init]/2, in the init function and in declaration
                // order; destroyed at exit in reverse. `extern S s;` alone builds nothing, and an aggregate
                // from a list is filled member by member below, one with a destructor and no constructor registered too.
                const Type *each = arrayClass != nullptr ? arrayClass : d.type;
                const bool aggregate = isAggregateClass(each) && (destructorOf(each) == nullptr || !hasConstructors(each->tag())) &&
                                       bracedInitialiserAhead();
                if ((arrayClass != nullptr ||
                     hasConstructors(d.type->tag())) &&
                    sc != StorageExtern && !aggregate) {
                    const std::string gname =
                        (namespaceStack_.empty() || cLinkage_ > 0)
                            ? d.name : namespacePrefix() + d.name;
                    GlobalSym *prev = lookup_.findGlobalToUpdate(gname);
                    if (prev != nullptr &&
                        prev->type->unqualified() != d.type->unqualified())
                        src_.fail(d.pos, "'" + d.name + "' was already declared "
                                         "as '" + prev->type->describe() +
                                         "', not '" + d.type->describe() + "'");
                    if (prev != nullptr && prev->emitted)
                        src_.fail(d.pos, "'" + d.name + "' is defined twice");
                    const bool internal = internalLinkage(sc) || (d.type->isConst() && rules().constObjectHasInternalLinkage());
                    refuseVolatileWithLinkage(quals.isVolatile, internal, d.pos);
                    const std::string symbol = prev != nullptr
                        ? prev->symbol
                        : linkage_.dataSymbol(gname, d.type, internal, d.pos);
                    // In scope in its own initialiser - `S s(&s);` - [basic.scope.pdecl]/1.
                    const bool early = prev == nullptr && initialiserNames(d.name);
                    if (early) {
                        lookup_.globalIndex_[gname] = lookup_.globals_.size();
                        lookup_.globals_.push_back(GlobalSym{ gname, symbol, d.type,
                                                      d.type->isConst(), true,
                                                      true, false, 0 });
                        noteThreadLocal(lookup_.globals_.back(), false, quals.isThreadLocal, d.name, true, !internal, true, d.pos);
                    }
                    const ThreadLocalObject tlo(this, quals.isThreadLocal);
                    if (quals.isThreadLocal) tlsDefining(symbol, !internal);
                    std::vector<GlobalPiece> folded;
                    dynamicInitialise(d, symbol, fileScopeHelper(gname), false, quals.isConstexpr ? &folded : nullptr);
                    if (quals.isConstexpr) constant_.constObjects_[gname] = constant_.constObjects_[symbol];
                    if (prev != nullptr) {
                        prev->emitted = true;
                        prev->hasInit = true;
                    } else if (!early) {
                        lookup_.globalIndex_[gname] = lookup_.globals_.size();
                        lookup_.globals_.push_back(GlobalSym{ gname, symbol, d.type,
                                                      d.type->isConst(), true,
                                                      true, false, 0 });
                    }
                    if (!early)
                        noteThreadLocal(prev != nullptr ? *prev : lookup_.globals_.back(), prev != nullptr, quals.isThreadLocal,
                                        d.name, true, !internal, true, d.pos);
                    // Not isConst: the constructor writes it, so it cannot
                    // be laid down read-only - unless it was folded, and no constructor runs.
                    program.module.data.globals.push_back(Global{ gname, symbol, d.type, folded,
                                                      quals.isConstexpr, internal, quals.isConstexpr });
                    program.module.data.globals.back().align = quals.alignAs;
                    program.module.data.globals.back().isThreadLocal = quals.isThreadLocal;
                    if (quals.isVolatile) lookup_.globals_[lookup_.globalIndex_[gname]].isVolatile = true;
                    if (!consume(",")) break;
                    inNamespace.leave();   // a second declarator is read where the first was written
                d = declarator(base);
                    continue;
                }
            }

            std::vector<GlobalPiece> pieces;
            bool hasInit = false;
            // Read while the initialiser tree is still in scope - `in` does
            // not outlive the branch, and flattenInit answers in bytes rather
            // than in the value this wants.
            bool constantKnown = false;
            long long constantValue = 0;
            // The floating twin of the same read-back: a `const double` keeps
            // what it is worth so one defined from it can fold.
            bool constantDoubleKnown = false;
            long double constantDoubleValue = 0;
            Init dynamicScalar;
            // **[basic.scope.pdecl]/1: the name is declared before its initialiser** -
            // `void *p = &p;` - so a first declaration naming itself registers here.
            const std::string selfKey = (namespaceStack_.empty() || cLinkage_ > 0)
                                      ? d.name : namespacePrefix() + d.name;
            bool registered = false;
            std::size_t early = 0;
            if (d.type->isComplete() && lookup_.findGlobalToUpdate(selfKey) == nullptr &&
                initialiserNames(d.name)) {
                const bool c = d.type->isConst() && rules().constObjectHasInternalLinkage();
                const bool hidden = internalLinkage(sc) || (c && sc != StorageExtern);
                early = lookup_.globals_.size();
                registered = true;
                lookup_.globalIndex_[selfKey] = early;
                lookup_.globals_.push_back(GlobalSym{ selfKey, linkage_.dataSymbol(selfKey, d.type, hidden, d.pos),
                                              d.type, c, false, false, false, 0 });
            }
            if (scalarInitAhead || consume("=") || atBracedInitialiser(d.name)) {
                OverloadTarget hold(*this, d.type);
                Init in = scalarInitAhead ? parenthesisedInitialiser(d)
                                          : parseInitialiser();
                scalarInitAhead = false;
                if (d.type->isArray() && d.type->length() < 0)
                    d.type = types_.arrayOf(d.type->pointee(),
                                            inferredLength(in, d.type->pointee(), d.pos));
                constantKnown = constant_.constantInitialiser(d.type, in, &constantValue);
                if (quals.isConst && d.type->isFloating() && !in.isList &&
                    in.value != nullptr) {
                    bool p53 = false, x87 = false;
                    long double dv = 0;
                    if (constant_.foldDouble(*in.value, target_, &dv, &p53, &x87)) {
                        constantDoubleValue = dv;
                        constantDoubleKnown = true;
                    }
                }
                // An aggregate's list, folded leaf by leaf for a constant expression to read.
                if (quals.isConstexpr && d.type->innermostElement()->unqualified()->isStructOrUnion()) {
                    ConstObject value;
                    if (d.type->isArray() || !constant_.constObjectFromInit(d.type, in, 0, &value))
                        constant_.refuseConstexprClassObject(d.name, d.pos);
                    constant_.constObjects_[selfKey] = value;
                }
                if (quals.isConstexpr && !constantKnown && addressConstant(d.type, in)) {
                    std::string sym;
                    long long off = 0;
                    if (foldAddress(*in.value, &sym, &off)) constAddresses_[selfKey] = std::make_pair(sym, off);
                    constantKnown = true;
                }
                if (!constantKnown && !constantDoubleKnown && quals.isConstexpr &&
                    !d.type->innermostElement()->unqualified()->isStructOrUnion())
                    src_.fail(d.pos, "'" + d.name + "' is 'constexpr', so its "
                                     "value has to be known while this is "
                                     "compiled, and this initialiser is not a "
                                     "constant expression");
                // **Dynamic initialisation of a scalar or a trivial class** (A12,
                // A13): `int gA = init(1);` and `P g = P();` are stored before main
                // in declaration order, as a constructor runs there; the object is .bss.
                if (staticallyInitialisable(d.type, in)) {
                    flattenInit(d.type, in, 0, pieces);
                    hasInit = true;
                } else {
                    dynamicScalar = std::move(in);   // a list too, where a member has a constructor
                }
            } else if (quals.isConstexpr && sc != StorageExtern) {
                src_.fail(d.pos, "'" + d.name + "' is 'constexpr' and has no "
                                 "initialiser - there is nothing for it to be");
            } else if (d.type->isConst() && sc != StorageExtern) {
                // The same [dcl.init]/7 the local path asks about. `extern` is
                // exempt because it declares rather than defines: the definition
                // is somewhere else and is where the initialiser has to be.
                requireConstInitialised(d.type, d.name, d.pos);
            } else if (d.type->isArray() && d.type->length() < 0 &&
                       sc != StorageExtern) {
                src_.fail(d.pos, "'" + d.name + "' has no length and no initialiser "
                                 "to take one from");
            }
            if (sc != StorageExtern) staticDestructorAccess(d.type, d.pos);

            // **Redeclaration is asked about under the key the definition will
            // use.**
            const std::string gname =
                (namespaceStack_.empty() || cLinkage_ > 0)
                    ? d.name : namespacePrefix() + d.name;
            GlobalSym *prev = registered ? nullptr : lookup_.findGlobalToUpdate(gname);
            if (prev != nullptr) {
                const Type *both = composite(prev->type, d.type);
                if (both == nullptr)
                    src_.fail(d.pos, "'" + d.name + "' was already declared as '" +
                                     prev->type->describe() + "', not '" +
                                     d.type->describe() + "'");

                prev->type = both;
                d.type = both;
                // [basic.def.odr]/1: `int v;` already defines - C++ has no tentative definition; C (6.7.2) has, and
                // `int v; int v = 5;` is one object whose definition carries the initialiser.
                const bool defines = sc != StorageExtern || hasInit || (dynamicScalar.value != nullptr || dynamicScalar.isList);
                if (defines && prev->emitted && !rules().tentativeDefinitions())
                    src_.fail(d.pos, "'" + d.name + "' is defined twice");
                if ((hasInit || (dynamicScalar.value != nullptr || dynamicScalar.isList)) && prev->hasInit)
                    src_.fail(d.pos, "'" + d.name + "' is given an initialiser twice");
                if (hasInit || (dynamicScalar.value != nullptr || dynamicScalar.isList)) prev->hasInit = true;
                const ThreadLocalObject tlo(this, quals.isThreadLocal);
                const bool stored = dynamicScalar.value != nullptr || dynamicScalar.isList;     // before main, so no read-only object
                const bool registers = defines && memberHasDestructor(d.type);     // nor is one its destructor writes at exit
                const Declared object(gname, d.type, d.pos);
                if (stored) dynamicInitialiseScalar(object, prev->symbol, fileScopeHelper(gname), dynamicScalar);
                else if (registers) registerLaidDown(object, prev->symbol, fileScopeHelper(gname), false);
                noteThreadLocal(*prev, true, quals.isThreadLocal, d.name, stored || registers || !defines,
                                !internalLinkage(sc), defines, d.pos);

                // `extern` with an initialiser defines - [dcl.stc]/6 - and
                // keeps external linkage a const object would otherwise lose.
                if (sc != StorageExtern || hasInit || (dynamicScalar.value != nullptr || dynamicScalar.isList)) {
                    if (!prev->emitted) {
                        prev->emitted = true;
                        program.module.data.globals.push_back(Global{ d.name, prev->symbol,
                                                          d.type, pieces, hasInit,
                                                          internalLinkage(sc),
                                                          prev->isConst && !stored && !registers });
                        program.module.data.globals.back().isThreadLocal = quals.isThreadLocal;
                    } else {
                        for (Global &g : program.module.data.globals)
                            if (g.name == d.name) {
                                g.type = TypeTable::id(both);
                                if (hasInit) { g.init = pieces; g.hasInit = true; }
                                break;
                            }
                    }
                }
                if (quals.isVolatile) prev->isVolatile = true;
                if (!consume(",")) break;
                inNamespace.leave();   // a second declarator is read where the first was written
                d = declarator(base);
                continue;
            }

            // A variable declared in a namespace is keyed and mangled by its qualified
            // name, the same as a function. `extern "C"` does not reach into one, so a
            // name with C linkage keeps what it was written with - `gname` above.
            lookup_.globalIndex_[gname] = registered ? early : lookup_.globals_.size();
            bool objectIsConst = d.type->isConst();
            // A const object at namespace scope has internal linkage of its own -
            // [basic.link]/3 - which is why a header may define one and C, where it
            // is external (6.1.2.2), may not. Nothing outside can name it.
            bool internal = internalLinkage(sc) ||
                            (objectIsConst && sc != StorageExtern && rules().constObjectHasInternalLinkage());
            refuseVolatileWithLinkage(quals.isVolatile, internal, d.pos);
            std::string symbol = linkage_.dataSymbol(gname, d.type, internal, d.pos);
            const bool dynamic = (dynamicScalar.value != nullptr || dynamicScalar.isList);
            GlobalSym made{ gname, symbol, d.type, objectIsConst,
                            sc != StorageExtern || hasInit || dynamic,
                            hasInit || dynamic, constantKnown && !quals.isVolatile, constantValue };
            made.isConstantDouble = constantDoubleKnown && !quals.isVolatile;
            made.constantDouble = constantDoubleValue;
            made.isVolatile = quals.isVolatile;
            if (registered) lookup_.globals_[early] = made;
            else lookup_.globals_.push_back(made);
            const bool definesHere = sc != StorageExtern || hasInit || dynamic;
            const bool registers = definesHere && memberHasDestructor(d.type);
            noteThreadLocal(registered ? lookup_.globals_[early] : lookup_.globals_.back(), false, quals.isThreadLocal, d.name,
                            dynamic || registers || !definesHere, !internal, definesHere, d.pos);
            const ThreadLocalObject tlo(this, quals.isThreadLocal);
            const Declared object(gname, d.type, d.pos);
            if (dynamic) dynamicInitialiseScalar(object, symbol, fileScopeHelper(gname), dynamicScalar);
            else if (registers) registerLaidDown(object, symbol, fileScopeHelper(gname), false);
            if (definesHere) {
                program.module.data.globals.push_back(Global{ gname, symbol, d.type,
                                                  std::move(pieces), hasInit,
                                                  internal, objectIsConst && !dynamic && !registers });
                program.module.data.globals.back().align = quals.alignAs;
                program.module.data.globals.back().isThreadLocal = quals.isThreadLocal;
                refuseWeakAlignas(quals.alignAs, d.type, d.pos);
            }
            if (!consume(",")) break;
            inNamespace.leave();   // a second declarator is read where the first was written
                d = declarator(base);
        }
        expect(";");
        return;
    }

    refuseThreadLocalHere(quals.isThreadLocal, d.pos);
    // `auto f(int a) -> decltype(a)`, C++11: the return type is read after the parameters,
    // which are in scope for it by then, [dcl.fct]/2 and [basic.scope.param].
    const bool trailingArrow = trailingArrowAhead();
    const bool trailing = trailingArrow && tmpl_.mentionsDeduced(d.type);
    if (trailing) refuseTrailingBase(d.type, d.pos);
    if (tmpl_.mentionsDeduced(d.type) && !trailing)
        src_.fail(d.pos, "a function's return type cannot be deduced - `auto` "
                         "there is C++14, and this compiler is C++11");

    std::size_t resumeAt = 0;
    if (d.paramsAt != 0) {
        resumeAt = at_;
        at_ = d.paramsAt;
    }

    inNamespace.enter(definedIn);   // the parameters, as the body
    expect("(");
    std::vector<const Type *> params;
    std::vector<const Type *> written;
    std::vector<Param> paramSlots;
    bool variadic = false;
    std::size_t aliveParams = 0;

    // **`this` is parameter zero, and it is declared before any written one so that it
    // takes the first slot.** That is the whole of how a member function differs at the
    // machine. It is not in `params`, which is the declared signature.
    const Type *memberOf = nullptr;
    if (!d.qualifier.empty()) {
        memberOf = lookup_.findTypedef(d.qualifier);
        if (memberOf == nullptr || !memberOf->isStructOrUnion())
            src_.fail(d.pos, "'" + d.qualifier + "' is not a class");
        // `void S::f()` written inside `namespace N` defines `N::S::f`, and every table
        // downstream is keyed by the qualified tag. Take the name the class was found
        // under rather than the one that was written.
        d.qualifier = memberOf->tag();
        currentClass_ = memberOf;
    }

    std::vector<std::size_t> defaults;
    if (!consume(")")) {
        if (peek().is("void") && peekAt(1).is(")")) {
            at_ += 2;
        } else {
            for (;;) {
                if (consume("...")) { variadic = true; expect(")"); break; }

                // `Ts... rest` in a definition: as many parameters as the
                // pack has members, each with a name of its own, and those
                // names are what `rest...` expands to at a call.
                {
                    std::vector<const Type *> packTypes;
                    std::vector<std::string> packNames;
                    if (packParameter(&packTypes, &packNames)) {
                        for (std::size_t k = 0; k < packTypes.size(); k++) {
                            const bool byAddress = Abi::passedByAddress(*packTypes[k], target_);     // as a written parameter's
                            const Type *pt = byAddress ? types_.referenceTo(packTypes[k]) : packTypes[k];
                            inParams_ = true;
                            int poff = declare(packNames[k], pt, peek().pos);
                            inParams_ = false;
                            locals_.back().byValueByAddress = byAddress;
                            if (Abi::calleeDestroys(*packTypes[k], target_)) {
                                alive_.push_back(Alive{ packNames[k], poff, packTypes[k]->unqualified(), byAddress });
                                aliveParams++;
                            }
                            noteDeclaredVar(packNames[k], packTypes[k], tokens_[at_ - 1].pos);   // a node for each one made
                            params.push_back(types_.withoutConst(packTypes[k]));
                            paramSlots.push_back(Param{ pt->isReference() ? types_.pointerTo(pt->referent()) : pt, poff });     // a reference arrives as its address
                        }
                        if (consume(")")) break;
                        expect(",");
                        continue;
                    }
                }

                std::size_t pscPos = peek().pos;
                StorageClass psc;
                Qualifiers pquals;
                const Type *pt = specifiers(&psc, &pquals);
                if (psc != StorageNone && psc != StorageRegister)
                    src_.fail(pscPos, "'register' is the only storage class a "
                                      "parameter may have");
                Declared pd = declarator(pt, true);
                if (tmpl_.mentionsDeduced(pd.type))
                    src_.fail(pd.pos, "a parameter's type cannot be deduced - "
                                      "`auto` there is C++14, and this "
                                      "compiler is C++11");
                const Type *declared = pd.type;
                if (pd.type->isArray())
                    pd.type = types_.pointerTo(pd.type->pointee());
                if (pd.type->isFunction()) pd.type = types_.pointerTo(pd.type);   // [dcl.fct]/5
                VarNote param(*this, syntaxTree_.size(), pd.pos);   // a parameter, as the body's names will want it
                param.d = &pd;
                param.isVolatile = pquals.isVolatile;

                // **A class whose copy is a constructor call arrives by address**, on
                // both ABIs and whatever its size. The parameter is lowered to a
                // reference; the declared type is untouched, and the caller owns it.
                const bool byAddress = Abi::passedByAddress(*pd.type, target_);
                const Type *held = byAddress ? types_.referenceTo(pd.type)
                                             : pd.type;
                int off;
                {
                    // **A definition may leave a parameter unnamed** - C++ does not require one
                    // where C did, and `operator++(int)` is written that way by everybody: the
                    // parameter exists only to tell the postfix form from the prefix one.
                    if (pd.name.empty()) {
                        if (pd.type->isVoid())
                            src_.fail(pd.pos,
                                      "'void' is only a parameter list on its own");
                        pd.name = "$unnamed" + std::to_string(params.size());
                    }
                    inParams_ = true;
                    off = declare(pd.name, held, pd.pos);
                    inParams_ = false;
                    locals_.back().isConst = pd.type->isConst();
                    locals_.back().isRegister = (psc == StorageRegister);
                    locals_.back().byValueByAddress = byAddress;

                    // **On Microsoft the callee destroys its by-value class
                    // parameter**, in a register or by address alike - measured with
                    // cl. Itanium puts it on the caller, where the temporary is made.
                    if (Abi::calleeDestroys(*pd.type, target_)) {
                        alive_.push_back(Alive{ pd.name, off,
                                                pd.type->unqualified(),
                                                byAddress });
                        aliveParams++;
                    }
                }
                params.push_back(types_.withoutConst(pd.type));
                written.push_back(linkage_.parameterAsWritten(declared, params.back()));
                paramSlots.push_back(Param{ held->isReference()
                                            ? types_.pointerTo(held->referent())
                                            : held, off });
                // A default written on the *definition*. The parameter list here is
                // read by this loop and not by parameterTypes, so the same recording
                // happens twice, and the same way: a place in the token stream.
                defaults.resize(params.size(), 0);
                if (consume("=")) {
                    if (dialect() == Dialect::C90) rules().refuseCxxOnly(src_, peek().pos, "a default argument");
                    defaults.back() = at_;
                    skipDefaultArgument();
                }
                if (consume(")")) break;
                expect(",");
            }
        }
    }
    inNamespace.leave();
    const bool constWithin = resumeAt != 0 && memberOf != nullptr && consume("const");     // paramsAt's: `int (S::*pm() const)()`
    const RefQual refWithin = resumeAt != 0 ? refQualifier() : RefQual::None;
    if (resumeAt != 0) {
        if (!peek().is(")")) src_.fail(peek().pos, "expected ')' after this function's parameters");
        at_ = resumeAt;
    }

    // Hand what this parameter list collected to whichever declare() runs below, the
    // same way parameterTypes hands over its own. **Before the prototype branch and
    // not after it**: that branch returns as soon as it has declared the function.
    writtenParams_.clear();
    writtenFor_.clear();
    if (written.size() == params.size() && written != params) {
        writtenParams_ = written;
        writtenFor_ = params;
    }
    bool sawDefault = false;
    for (std::size_t i = 0; i < defaults.size(); i++)
        if (defaults[i] != 0) sawDefault = true;
    if (sawDefault) {
        requireDefaultsAreASuffix(defaults, d.pos);
        pendingDefaults_ = defaults;
    }


    if (peek().is("(") || (peek().is("[") && !peekAt(1).is("["))) {
        bool fn = peek().is("(");
        src_.fail(peek().pos,
                  std::string("a function cannot return ") +
                  (fn ? "a function" : "an array") +
                  " - it may return a pointer to one, written '" +
                  (fn ? "int (*f(void))(void)" : "int (*f(void))[3]") + "'");
    }

    // A member function's constness is written after the parameter list, and
    // it is part of which member this is - Point::get() const and
    // Point::get() are two functions.
    bool constThis = constWithin;
    if (resumeAt == 0 && memberOf != nullptr && consume("const")) constThis = true;
    // The same C++11 rule the class body applies, to every member function but a constructor - and
    // a static one, which has no `this` to be const: the lookup below lets that one match without.
    const bool impliedConst = memberOf != nullptr && constexprFunction && !constThis && sc != StorageStatic &&
                              d.name != localOf(d.qualifier);
    if (impliedConst) constThis = true;
    // [dcl.fct]/6: a ref-qualifier is a non-static member's, so `int f() &` at namespace scope is ill-formed.
    const std::size_t refAt = peek().pos;
    const RefQual refThis = resumeAt == 0 ? refQualifier() : refWithin;
    if (refThis != RefQual::None && memberOf == nullptr)
        src_.fail(refAt, "non-member function '" + d.name + "' cannot have a ref-qualifier - "
                         "[dcl.fct]/6 allows one on a non-static member function alone");

    // The exception specification comes after the constness, which is the order C++ writes them in.
    pendingNoexcept_ = exceptionSpecification();
    skipAttributes();  // [dcl.fct]/1: the function type's own, after the exception specification
    // **Captured here because declareFunction consumes it.**
    const bool declaredNoexcept = pendingNoexcept_;
    const DynamicSpec declaredSpec = pendingSpec_;
    if (trailing) d.type = readTrailingReturn(0);

    // A member template's specialization declared from its declaration alone goes on to be registered.
    const bool declOnly = memberTemplateDeclOnly_ && memberTemplateInst_ && d.name == memberTemplateOf_;
    if (!declOnly && consume(";")) {
        if (memberOf != nullptr)
            src_.fail(d.pos, "'" + d.qualifier + "::" + d.name + "' is declared "
                             "inside the class - this says it again outside, "
                             "which declares nothing new");
        definingQualified_ = !absoluteName.empty();
        declareFunction(d.name, d.type, params, variadic, false, d.pos,
                        sc == StorageStatic);
        definingQualified_ = false;
        // A prototype's by-value parameters were registered alive above, and
        // there is no body to destroy them: pop them, or the next definition does.
        alive_.resize(alive_.size() - aliveParams);
        return;
    }
    const Signature *member = nullptr;
    std::string definedSymbol;
    if (memberOf != nullptr) {
        std::string key = d.qualifier + "::" + d.name;   // "Point::~Point" too
        // **A member function template specialization declares itself here.**
        if (memberTemplateInst_ && d.name == memberTemplateOf_) {
            key = d.qualifier + "::" + memberTemplateName_;
            // Declared unless one with these parameters is: two templates of a name meet at K = 3.
            // Only another specialization counts - `unique_ptr<R>`'s converting constructor at U = R
            // is not its move constructor, which [over.match.best] prefers over it.
            bool declared = false;
            if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key))
                for (std::size_t k = 0; k < set->size(); k++)
                    if (lookup_.functions_[(*set)[k]].fromTemplate &&
                        lookup_.functions_[(*set)[k]].constThis == constThis &&
                        lookup_.functions_[(*set)[k]].refThis == refThis &&
                        classes_.sameParameters(lookup_.functions_[(*set)[k]].params, params))
                        declared = true;
            if (!declared)
                declareMemberSpecialization(d.qualifier, memberOf, d.name, d.type, params, variadic, constThis, refThis,
                                            sc == StorageStatic || memberTemplateStatic_, d.pos);
        }
        if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key)) {
            for (std::size_t k = 0; k < set->size() && member == nullptr; k++) {
                const Signature &f = lookup_.functions_[(*set)[k]];
                if (memberTemplateInst_ && d.name == memberTemplateOf_ && !f.fromTemplate) continue;
                if ((f.constThis == constThis || (impliedConst && f.isStaticMember)) &&
                    f.refThis == refThis && classes_.sameParameters(f.params, params))
                    member = &f;
            }
        }
        if (member == nullptr)
            src_.fail(d.pos, "'" + d.qualifier + "' declares no member '" +
                             d.name + "' with these parameters and qualifiers");
        if (member->returns != d.type && nestedInRead(member->returns, d.type)) d.type = member->returns;
        if (member->returns != d.type)
            src_.fail(d.pos, "'" + key + "' was declared to return '" +
                             member->returns->describe() + "' and this says '" +
                             d.type->describe() + "'");
        if (declOnly) {    // its body is replayed when the definition is reached
            expect(";");
            alive_.resize(alive_.size() - aliveParams);
            return;
        }
        if (member->defined)
            src_.fail(d.pos, "'" + key + "' is defined twice");
        // **This used to write `member->pos` into the *first* overload's entry.**
        const_cast<Signature *>(member)->defined = true;
        // From here a failure is the body's, and a trial around this instantiation reports it.
        if (memberTemplateInst_) memberTemplateBody_ = true;

        // **A static member's body gets no `this` slot**, which is the whole
        // of what makes it static once the name is settled.
        inStaticMember_ = member->isStaticMember;
        msVbInitSlot_ = -1;
        if (!member->isStaticMember) {
            // `this` takes the first slot, and its type carries the constness the member
            // was declared with - so a const member function cannot write through it, by
            // the ordinary rule that a const object's members are const.
            const Type *pointee = constThis ? types_.withConst(memberOf) : memberOf;
            const Type *thisType = types_.pointerTo(pointee);
            inParams_ = true;
            thisOffset_ = declare("this", thisType, d.pos);
            inParams_ = false;
            paramSlots.insert(paramSlots.begin(), Param{ thisType, thisOffset_ });
            // **Itanium's VTT, second**: a C2 or D2 of a class with virtual
            // bases is handed the tables its vptrs come from - [2.6.2].
            vttSlot_ = -1;
            if (takesVtt(memberOf) && (d.name == localOf(d.qualifier) ||
                                       d.name == "~" + localOf(d.qualifier))) {
                inParams_ = true;
                vttSlot_ = declare(".vtt", vttType(), d.pos);
                inParams_ = false;
                paramSlots.insert(paramSlots.begin() + 1,
                                  Param{ vttType(), vttSlot_ });
            }
            // **cl's hidden most-derived flag, last of all.**
            msVbInitSlot_ = -1;
            if (target_.microsoftNames() && memberOf->hasVirtualBase() &&
                d.name == localOf(d.qualifier)) {
                inParams_ = true;
                msVbInitSlot_ = declare(".initVBases", types_.intType(), d.pos);
                inParams_ = false;
                paramSlots.push_back(Param{ types_.intType(), msVbInitSlot_ });
            }
        }
    } else {
        inStaticMember_ = false;
        msVbInitSlot_ = -1;
        vttSlot_ = -1;
        definingQualified_ = !absoluteName.empty();
        declareFunction(d.name, d.type, params, variadic, true, d.pos,
                        sc == StorageStatic);
        definingQualified_ = false;
        // Which function's body is about to be read, so that an access check inside it
        // can ask whether a class befriended *this* function. A member's is left empty:
        // the qualified form that would befriend a member is refused where written.
        const bool own = patternBody_ && absoluteName.empty() && cLinkage_ == 0 && !namespaceStack_.empty();   // a read's std::remove, by its own key
        currentFunction_ = lookup_.lookupSignature(own ? namespacePrefix() + d.name
                                                       : absoluteName.empty() ? d.name : absoluteName, params, variadic,
                                           d.pos).symbol;
        if (own) definedSymbol = currentFunction_;
    }
    // Set for a member's body too, unlike the friend question above, because a local
    // class inside a member function is spelled by wrapping that function's name.
    // **Taken by value**: `member` points into a vector any declaration can move.
    if (member != nullptr) {
        definedSymbol = member->symbol;
        currentFunction_ = definedSymbol;
    }
    currentFunctionName_ = d.name;
    // **A static local of an inline function is one object for the program** ([basic.def.odr]/6, [dcl.inline]/4):
    // uniqueStaticSymbol and guardOnce name it as the ABI does and the backends put it in a COMDAT - an inline,
    // in-class or template function's, not internal linkage (1.28, 2026-10-22, review of 1.25, item 14).
    currentFunctionInline_ = (replayingInline_ || inlineFunction) &&
                             !(memberOf != nullptr ? unnamedHere() : internalLinkage(sc));
    tssSeq_ = 0;
    // A local class's held bodies replay inside its function and name it and its neighbours as written (1.27).
    if (!replayingInline_) localTypes_.clear();
    // Closures are numbered within the function that writes them, which is what clang does.
    lambdaCount_ = 0;
    mayThrow_ = 0;      // [except.spec]/9 asks of this definition alone, never of what was read before it
    // The mem-initializer list, [class.base.init], parsed here because `this` and the parameters are in scope and the body has not begun.
    std::vector<MemberStep> memberInits;
    auto addStep = [&](Effect e) { memberInits.emplace_back(); memberInits.back().effects.push_back(std::move(e)); };
    // For each of those steps, the member it finishes building, or -1 - [except.ctor]/3 needs it.
    std::vector<int> memberDone;
    // Which members this constructor's own list covers. Kept out here because
    // the initialisers the class wrote are applied to the rest, below, and the
    // list itself is scoped to the block that reads it.
    std::set<std::string> namedInInit;
    std::map<std::string, std::vector<ExprPtr> > baseArgs;
    std::map<std::string, std::vector<ExprPtr> > memberExprs;
    // A member's own temporaries, kept apart until it is built: the list is read whole before the members are
    // built in declaration order, and the first flush destroyed what later entries had not made yet (M1).
    std::map<std::string, std::vector<Temporary> > memberTemps;
    std::map<std::string, std::size_t> where;
    // The members written `: m()`, and for one with a constructor the index of the one
    // to run; npos says there is none (the table's size would name the instance a later entry lays). Out here with the other two: the
    // declaration-order walk below reads all three from outside that block.
    std::map<std::string, std::size_t> valueInit;
    const bool isCtor = memberOf != nullptr && d.name == localOf(d.qualifier);
    // [class.base.init]/6: `: S(args)` names the class itself - the target constructor
    // does everything a list would, so the entry is the list's only one.
    bool delegates = false;
    std::vector<ExprPtr> delegateArgs;
    std::size_t delegatePos = 0;
    std::size_t entries = 0;
    // **A constructor's function try block opens before its mem-initialisers**, which it covers; a
    // destructor's covers the members and bases it destroys after its body.
    const bool ctorTry = memberOf != nullptr && peek().is("try") &&
                         (isCtor || d.name == "~" + localOf(d.qualifier));
    const std::size_t ctorTryAt = peek().pos;
    if (ctorTry && memberOf->hasVirtualBase())
        src_.fail(ctorTryAt, "a function try block on a constructor or destructor of a class with a virtual "
                             "base is not supported yet - the complete object's one deals with those, outside this one");
    if (ctorTry) at_++;
    // **`throw(T...)` on the hosts is a filter around the whole body**, mem-initialisers included, whose
    // pads hand over the way a function try block's do; TI's table states the list, and cl ignores it.
    const bool specFilter = declaredSpec.written && !target_.microsoftNames() && !target_.specInTable();
    const bool specialHandsOver = ctorTry || (specFilter && memberOf != nullptr &&
                                              (isCtor || d.name == "~" + localOf(d.qualifier)));
    if (specialHandsOver && !ctorTry && memberOf->hasVirtualBase())
        src_.fail(declaredSpec.pos, "a 'throw(...)' list on a constructor or destructor of a class with a virtual "
                                    "base is not supported yet - the complete object's one deals with those");
    if (memberOf != nullptr && peek().is(":")) {
        if (!isCtor)
            src_.fail(peek().pos, "an initialiser list belongs to a "
                                  "constructor, and '" + d.name + "' is not one");
        at_++;
        for (;;) {
            std::size_t epos = peek().pos;
            // **A base written as a template-id - `: P<int>(x)` - is read as a
            // type**, the way the base-clause reads it; expectIdent stopped at
            // the `<` with "expected '('". A member is never spelt with one.
            const Type *templateBase = nullptr;
            std::string entry;
            {
                std::size_t k = 0;
                while (peekAt(k).kind == TokenKind::Ident && peekAt(k + 1).is("::"))
                    k += 2;
                if (peekAt(k).kind == TokenKind::Ident && peekAt(k + 1).is("<") &&
                    atTypeName()) {
                    StorageClass bsc;
                    Qualifiers bquals;
                    templateBase = specifiers(&bsc, &bquals);
                    if (templateBase != nullptr) templateBase = templateBase->unqualified();
                    entry = templateBase != nullptr ? templateBase->tag()
                                                    : peekAt(k).text;
                }
            }
            if (templateBase == nullptr && peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
                // [class.base.init]/2: `: ::X(a)` names the global scope's class, whatever nearer X there is.
                at_++;
                std::string full = expectIdent("a name after '::'");
                while (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
                    at_++;
                    full += "::" + expectIdent("a name after '::'");
                }
                templateBase = lookup_.findGlobalTypedef(full);
                if (templateBase == nullptr || !templateBase->unqualified()->isStructOrUnion())
                    src_.fail(epos, "no class named '" + full + "' in the global namespace");
                templateBase = templateBase->unqualified();
                entry = templateBase->tag();
            }
            if (templateBase == nullptr) {
                entry = expectIdent("a member or base to initialise");
                // **A base may be named with its namespace** - `:
                // cc::Lowering(...)` is how a class writes it when the base is not
                // in scope unqualified.
                while (peek().is("::") && peekAt(1).kind == TokenKind::Ident) {
                    at_++;
                    entry += "::" + expectIdent("a name after '::'");
                }
            }
            const int frameBeforeArgs = frameSize_;
            const std::size_t tempsBeforeArgs = pendingTemps_.size();
            const std::size_t initMark = syntaxTree_.size();
            std::vector<ExprPtr> args;
            if (peek().is("{")) {
                // [class.base.init]/1: `j{3}`, `v{1, 2}`, `Base{...}` - direct-list-initialisation (M1 L15).
                const Type *named = templateBase != nullptr ? templateBase : lookup_.findTypedef(entry);
                const Type *target = nullptr;
                if (entry == d.qualifier || entry == localOf(d.qualifier) ||
                    (named != nullptr && named->unqualified() == memberOf->unqualified()))
                    target = memberOf;
                for (const Type::BaseSpec &b : memberOf->bases())
                    if (target == nullptr && (b.type->tag() == entry || b.type->localName() == entry ||
                                              (named != nullptr && named->unqualified() == b.type->unqualified())))
                        target = b.type;
                if (target == nullptr)
                    if (const Member *m = memberOf->findMember(entry)) target = m->type;
                if (target == nullptr && leftOutBase(memberOf) && templateBase != nullptr && listWaits(templateBase) && !peekAt(1).is("}"))
                    target = templateBase;      // kept on its entry, as `: B<T>(x)` is
                if (target == nullptr && leftOutBase(memberOf)) {      // a read's `: B<T>{x}`, its base left out
                    parseInitialiser();
                    if (!consume(",")) break;
                    continue;
                }
                if (target == nullptr)
                    src_.fail(epos, "'" + entry + "' is neither a member of '" + d.qualifier +
                                    "' nor a direct base of it");
                Init in = parseInitialiser();
                // [dcl.init.list]/5 for a member: the entry's elements, the mem-initialiser's parts, are its list's (M3b.2).
                bool flat = memberOf->findMember(entry) != nullptr;
                for (std::size_t i = 0; flat && i < in.items.size(); i++) flat = !in.items[i].isList;
                const Type *ilType = nullptr;
                // [dcl.init.string]/1: `tag{"ab"}` is the literal itself, as `tag("ab")` is.
                if (in.items.size() == 1 && stringInitialiser(in.items[0], target) != nullptr)
                    args.push_back(std::move(in.items[0].value));
                else
                    args = bracedInitArguments(target, in, epos, &ilType);
                if (flat && ilType != nullptr)
                    memberLists_[currentFunction_ + "|" + entry + "|" + std::to_string(static_cast<std::uint32_t>(epos))] =
                        std::make_pair(ilType, in.items.size());
            } else {
                expect("(");
                parseArguments(args);
            }
            std::string noted = entry;   // a base named by a typedef is noted by its tag, which the lowering asks for
            if (const Type *nb = memberOf->findMember(entry) != nullptr ? nullptr : templateBase != nullptr ? templateBase : lookup_.findTypedef(entry))
                for (const Type::BaseSpec &b : memberOf->bases())
                    if (nb->unqualified() == b.type->unqualified()) noted = b.type->tag();
            noteParts(syntax::Kind::MemInit, noted, epos, initMark, epos);   // what the entry names, over its arguments (M3b.2)
            entries++;
            {
                const Type *named = templateBase != nullptr ? templateBase : lookup_.findTypedef(entry);
                if (entry == d.qualifier || entry == localOf(d.qualifier) ||
                    (named != nullptr && named->unqualified() == memberOf->unqualified())) {
                    delegates = true;
                    delegateArgs = std::move(args);
                    delegatePos = epos;
                    if (!consume(",")) break;
                    continue;
                }
            }

            // **The name written is not always the base's tag.** A class in a
            // namespace has a qualified tag - `n::Base` - and the list names
            // it the way the source can see it, `Base`.
            bool isBase = false;
            bool wasVirtualBase = false;
            std::string baseKey = entry;
            const Type *namedBase = templateBase != nullptr ? templateBase
                                                            : lookup_.findTypedef(entry);
            const std::vector<Type::BaseSpec> &bs = memberOf->bases();
            for (std::size_t i = 0; i < bs.size(); i++)
                // **And the injected class name**: inside a derived class the base is `Base`,
                // whatever namespace it was declared in, so `: Base(v)` for a `cc::Base` is the
                // ordinary spelling and was refused as neither a member nor a base.
                if (bs[i].type->tag() == entry ||
                    bs[i].type->localName() == entry ||
                    (namedBase != nullptr &&
                     namedBase->unqualified() == bs[i].type->unqualified())) {
                    isBase = true;
                    baseKey = bs[i].type->tag();
                    wasVirtualBase = bs[i].isVirtual;
                    break;
                }

            // A read's `: B<T>(x)` names the base its class left out: the arguments read, the entry dropped.
            if (!isBase && memberOf->findMember(entry) == nullptr && leftOutBase(memberOf)) {
                if (!consume(",")) break;
                continue;
            }
            if (isBase) {
                if (baseArgs.count(baseKey))
                    src_.fail(epos, "'" + entry + "' is initialised twice");
                // **A virtual base is built in C1, not here**, so its
                // arguments are emitted into a body with a frame of its own.
                if (wasVirtualBase && frameSize_ != frameBeforeArgs)
                    src_.fail(epos, "'" + entry + "(...)' initialises a virtual "
                                    "base with an argument that needs a "
                                    "temporary of its own, and that is not "
                                    "supported yet - a virtual base is built by "
                                    "the most-derived constructor, in a body "
                                    "whose frame this temporary is not in. An "
                                    "argument made of the parameters and "
                                    "constants works");
                baseArgs[baseKey] = std::move(args);
            } else if (const Member *m = memberOf->findMember(entry)) {
                if (m->declaredIn != nullptr)
                    src_.fail(epos, "member initialiser '" + entry + "' names a member of a "
                                    "base of '" + d.qualifier + "' - the base's constructor "
                                    "initialises it, and a list may name only this class's "
                                    "own members and its direct bases");
                if (memberExprs.count(entry))
                    src_.fail(epos, "'" + entry + "' is initialised twice");
                // **`: m()` value-initialises the member** - [class.base.init] hands
                // the empty pair to [dcl.init]/8: a scalar zeroes, a class with no
                // constructor zeroes leaf by leaf, a user-provided one runs alone.
                if (args.empty()) {
                    if (m->type->isReference())
                        src_.fail(epos, "'" + entry + "()' would leave a "
                                        "reference member bound to nothing - "
                                        "give it what it refers to");
                    const Type *mt = m->type->unqualified();
                    const Type *mc = mt;
                    while (mc->isArray()) mc = mc->pointee();
                    mc = mc->isStructOrUnion() ? mc->unqualified() : nullptr;
                    std::size_t ctorIndex = std::string::npos;
                    if (mc != nullptr && !mc->tag().empty() &&
                        hasConstructors(mc->tag())) {
                        if (mt->isArray())
                            src_.fail(epos, "'" + entry + "()' would run '" +
                                            mc->describe() + "''s constructor "
                                            "once per element, which an "
                                            "initialiser list cannot say yet");
                        const Signature *ctor = classes_.defaultConstructorOf(mc);
                        if (ctor == nullptr)
                            src_.fail(epos, "'" + entry + "()' needs a "
                                            "constructor of '" + mc->describe() +
                                            "' taking nothing, and it has none");
                        if (ctor->access != Access::Public &&
                            !insideAccessOf(mc, ctor->access) &&
                            !isFriendOf(mc))
                            src_.fail(epos, "'" + entry + "()' would call a " +
                                            std::string(ctor->access == Access::Private
                                                        ? "private" : "protected") +
                                            " constructor of '" + mc->describe() +
                                            "'");
                        ctorIndex = lookup_.functions_.indexOf(ctor);
                        if (!patternUses_) lookup_.functions_[ctorIndex].used = true;
                    }
                    valueInit[entry] = ctorIndex;
                }
                // **How many values are too many is not a question this loop can
                // answer any more.** A class-typed member takes as many as one of its
                // constructors does, so the check moved down with the construction.
                memberExprs[entry] = std::move(args);
                memberTemps[entry].assign(pendingTemps_.begin() + static_cast<long>(tempsBeforeArgs),
                                          pendingTemps_.end());
                pendingTemps_.resize(tempsBeforeArgs);
                namedInInit.insert(entry);
                where[entry] = epos;
            } else {
                src_.fail(epos, "'" + entry + "' is neither a member of '" +
                                d.qualifier + "' nor a direct base of it");
            }
            if (!consume(",")) break;
        }

    }

    Effect delegateCall;
    if (delegates) delegateCall = delegatingCall(d, memberOf, std::move(delegateArgs),
                                                 delegatePos, entries);

    // **Every member, in declaration order, by the first of three rules that applies to
    // it** - [class.base.init]/8, /9 and /11: named in the list, its own initialiser, or
    // a class with constructors default-constructed. A union's members are not built.
    std::string unsetMember;     // the first member or base left uninitialised, which a constexpr constructor may not do
    if (memberOf != nullptr && isCtor && !delegates) {
        const std::vector<Member> &all = memberOf->members();
        // [class.base.init]/8: the list names at most one member of a union, named or anonymous, and
        // the others of that union are then left alone - no initialiser of their own, no default.
        std::set<const Type *> namedUnions;
        std::size_t unionEntries = 0;
        for (std::size_t i = 0; i < all.size(); i++) {
            if (all[i].declaredIn != nullptr || memberExprs.find(all[i].name) == memberExprs.end()) continue;
            if (memberOf->kind() == Kind::Union && unionEntries++ > 0)
                src_.fail(where[all[i].name], "initializing multiple members of union");
            if (all[i].anonUnion != nullptr && !namedUnions.insert(all[i].anonUnion).second)
                src_.fail(where[all[i].name], "initializing multiple members of union");
        }
        // The statements the member before this one added, and which member that was.
        std::size_t doneFrom = memberInits.size();
        int doneMember = -1;
        bool ownTempsPending = false;
        auto settle = [&]() {
            std::vector<Effect> gone;
            if (ownTempsPending) temporaryEffects(gone);
            for (Effect &x : gone) addStep(std::move(x));
            ownTempsPending = false;
            memberDone.resize(memberInits.size(), -1);
            if (doneMember >= 0 && memberInits.size() > doneFrom) memberDone.back() = doneMember;
        };
        for (std::size_t i = 0; i < all.size(); i++) {
            settle();
            doneFrom = memberInits.size();
            doneMember = static_cast<int>(i);
            const Member *m = &all[i];
            // A base's members are in this class's list too, and its constructor built
            // them; a list entry never names one ([class.base.init]/2), even by the name
            // this class's own member hides it with.
            if (m->declaredIn != nullptr) continue;
            std::map<std::string, std::vector<ExprPtr> >::iterator found =
                memberExprs.find(m->name);
            if (found == memberExprs.end()) {
                if (m->anonUnion != nullptr && namedUnions.count(m->anonUnion) != 0) continue;
                memberDefaultFor_ = currentFunction_;
                MemberStep step;
                bool one = memberInitialiser(d.qualifier, memberOf, *m, thisOffset_, d.pos, step.effects);
                memberDefaultFor_.clear();
                const bool variant = m->anonUnion != nullptr || memberOf->kind() == Kind::Union;
                if (one && variant) namedUnions.insert(m->anonUnion);     // by its own initialiser
                if (!one && !variant && unsetMember.empty() && !classes_.constDefaultInitialisable(m->type)) unsetMember = m->name;
                std::vector<ExprPtr> none;
                if (!one && memberOf->kind() != Kind::Union && m->anonUnion == nullptr) {
                    Effect built = constructMember(d.qualifier, memberOf, *m, thisOffset_, none, d.pos, false);
                    one = built.expr != nullptr;
                    if (built.loop >= 0) step.statement = memberLoop(std::move(built), memberOf, *m, thisOffset_, d.pos);
                    else if (one) step.effects.push_back(std::move(built));
                }
                // [class.base.init]/8: a const or reference member the list leaves out
                // is ill-formed, since nothing after this can give it a value.
                if (!one && memberOf->kind() != Kind::Union &&
                    (m->type->isReference() ||
                     (m->type->isConst() && !classes_.constDefaultInitialisable(m->type))))
                    src_.fail(d.pos, "this constructor of '" + d.qualifier +
                                     "' does not initialise its " +
                                     (m->type->isReference() ? "reference" : "const") +
                                     " member '" + m->name + "', and nothing after "
                                     "it can - name it in the initialiser list");
                // [class.ctor]/5: nor a member, or an array, of a class no constructor builds whose own member stays unset.
                const Type *held = nullptr;
                const Member *part = one || variant || m->type->isReference() ? nullptr : unsetWithin(m->type, &held);
                if (part != nullptr)
                    src_.fail(d.pos, "this constructor of '" + d.qualifier + "' leaves '" + m->name + "' to a default constructor '" +
                                     held->describe() + "' has not: its member '" + part->name + "' is " +
                                     (part->type->isReference() ? "a reference" : "const") + " and has no initialiser");
                if (one) memberInits.push_back(std::move(step));
                continue;
            }
            std::size_t epos = where[m->name];
            // This member's temporaries are back, and destroyed once it is built - by `settle` below.
            const std::vector<Temporary> &own = memberTemps[m->name];
            pendingTemps_.insert(pendingTemps_.end(), own.begin(), own.end());
            ownTempsPending = true;

            // **An empty pair belongs to value-initialisation, and only to it.**
            const bool valueInitialised = valueInit.count(m->name) != 0;

            if (!m->type->isReference() && !valueInitialised) {
                Effect built = constructMember(d.qualifier, memberOf, *m,
                                               thisOffset_, found->second,
                                               epos, false);
                if (built.expr != nullptr) {
                    addStep(std::move(built));
                    continue;
                }
            }
            // A read's member of a dependent class keeps its arguments on the entry; the instance chooses the constructor.
            if (!valueInitialised && found->second.size() > 1 && patternBody_ && dependentType(m->type)) continue;
            // Anything else neither constructed nor value-initialised takes one value and assigns it, or binds it.
            if (!valueInitialised && found->second.size() != 1)
                src_.fail(epos, "'" + m->name + "' takes one value here, "
                                "given " + std::to_string(found->second.size()));

            // [dcl.init.string]/1: `: tag("ab")` lays the literal down as a local's `= "ab"` does.
            if (!valueInitialised && m->type->isArray()) {
                Init in;
                in.pos = epos;
                in.value = std::move(found->second[0]);
                if (const StrLit *str = stringInitialiser(in, m->type)) {
                    const MemberRoot root = { thisOffset_, memberOf, m };
                    const MemberRoot *was = memberRoot_;
                    memberRoot_ = &root;
                    std::vector<InitStep> path;
                    std::vector<Effect> laid;
                    emitString(std::string(), path, m->type, str, epos, laid);
                    memberRoot_ = was;
                    memberInits.emplace_back();
                    memberInits.back().effects.swap(laid);
                    continue;
                }
                found->second[0] = std::move(in.value);
            }
            ExprPtr field = thisMember(thisOffset_, memberOf, *m);

            // **A reference member is bound, not assigned**, and this is the one place
            // it can be. What the slot holds is an address, so the member is typed as
            // the pointer it really is and `bindReference` supplies that address.
            if (m->type->isReference()) {
                const Type *held = types_.pointerTo(m->type->referent());
                field->setType(held);
                ExprPtr addr = bindReference(m->type, std::move(found->second[0]),
                                             epos, "'" + m->name + "'");
                ExprPtr bind(new Assign(std::move(field), std::move(addr)));
                bind->setType(held);
                addStep(Effect(std::move(bind)));
                continue;
            }
            field->setType(m->type);

            std::map<std::string, std::size_t>::const_iterator vi =
                valueInit.find(m->name);
            if (vi != valueInit.end()) {
                const Type *mt = m->type->unqualified();
                if (patternBody_ && dependentType(mt)) logFrame('Q', mt, 0, 0, 0, &m->name);
                const bool hasCtor = vi->second != std::string::npos;
                // The zeroing first, cloned from the member's own access so
                // every store lands on the member; then the constructor, on
                // the member's address, when there is one to run.
                if (!hasCtor || lookup_.functions_[vi->second].implicit)
                    if (ExprPtr chain = zeroChain(*field, mt))
                        addStep(Effect(std::move(chain)));
                if (hasCtor) {
                    const Type *ptr = types_.pointerTo(mt);
                    // [dcl.fct.default]/4: `A(int = 7)` is the default constructor, called with its defaults; held by value.
                    const Signature ctor = lookup_.functions_[vi->second];
                    std::vector<ExprPtr> defaults;
                    applyDefaults(ctor, defaults, epos);
                    noteEntryDefaults("." + m->name, defaults, 0);
                    std::vector<const Type *> ps(1, ptr);
                    for (std::size_t k = 0; k < defaults.size(); k++) ps.push_back(ctor.params[k]);
                    // Recorded as an unnamed member's default construction is, the zeroing beside it (M3b.2).
                    const std::string bkey = currentFunction_ + "|" + m->name + "|0";
                    const MemberBuilt b = { ctor.symbol, types_.functionType(types_.get(Kind::Void), ps, false), !defaults.empty(), ctor.implicit };
                    memberBuilt_[bkey] = b;
                    ExprPtr addr(new Unary('&', std::move(field)));
                    addr->setType(ptr);
                    std::vector<ExprPtr> one;
                    one.push_back(std::move(addr));
                    for (std::size_t k = 0; k < defaults.size(); k++) one.push_back(std::move(defaults[k]));
                    addStep(Effect(completeCall(mt->tag(), ctor.symbol, nullptr, types_.get(Kind::Void), ps, false,
                                                epos, std::move(one))));
                }
                continue;
            }

            ExprPtr value = decay(std::move(found->second[0]));
            checkAssignable(*value, m->type, epos, "'" + m->name + "'");
            value = convert(std::move(value), m->type);
            ExprPtr assign(new Assign(std::move(field), std::move(value)));
            assign->setType(m->type);
            addStep(Effect(std::move(assign)));
        }
        settle();
        for (const Member &left : all)     // an anonymous union, or the union itself, none of whose members is given a value
            if (unsetMember.empty() && left.declaredIn == nullptr && namedUnions.count(left.anonUnion) == 0 &&
                (left.anonUnion != nullptr || (memberOf->kind() == Kind::Union && unionEntries == 0))) unsetMember = left.name;
        for (const Type::BaseSpec &under : memberOf->bases())
            if (unsetMember.empty() && under.direct && baseArgs.count(under.type->tag()) == 0 && !classes_.constDefaultInitialisable(under.type))
                unsetMember = under.type->tag();
    }

    returnType_ = d.type;
    functionName_ = d.name;
    linkage_.staticSymbols_.clear();

    // A member function is the second argument: on the Microsoft ABI the
    // hidden pointer serves every class a *non-static* member returns,
    // whatever its size.
    const bool returnsAsMember = memberOf != nullptr && !inStaticMember_;
    int sretSlot = 0;
    // A read's member returning its dependent class by value: how it comes back is the instance's to say (layFrame's 'R') -
    // `typename X::iterator` too, which the read cannot call a class and the binding may (R5-c: Map::begin's sret slot).
    if (patternBody_ && dependentType(d.type) && !d.type->isPointer() && !d.type->isReference())
        logFrame('R', d.type, returnsAsMember ? 1 : 0, 0);
    else if (d.type->isStructOrUnion() && !(patternBody_ && dependentType(d.type)) &&
        abi_.returnsIndirectly(*d.type, target_, returnsAsMember)) {
        frameSize_ += 8;
        frameSize_ = alignTo(frameSize_, 8);
        sretSlot = frameSize_;
        logFrame('S', nullptr, 0, sretSlot);
    }
    sretSlot_ = sretSlot;

    int regSaveSlot = 0;
    if (variadic) {
        frameSize_ = alignTo(frameSize_, 16);
        frameSize_ += 176;
        regSaveSlot = frameSize_;
        logFrame('V', nullptr, 0, regSaveSlot);
    }
    variadicBody_ = variadic;

    // Anything already alive belongs to an enclosing function.
    const std::size_t paramsFrom = alive_.size() - aliveParams;

    // A function try block is a body that is one `try` statement, [dcl.fct.def.general]/1; in C90 `try` is a name.
    const bool functionTry = peek().is("try");
    if (dialect() == Dialect::C90 && peek().keywordAsName && peek().text == "try")
        rules().refuseCxxOnly(src_, peek().pos, "a function try block");
    bool noexceptWrapped = false;

    atFunctionBody_ = true;
    // [except.spec]/9 needs this inside the body, and the declarator read it a
    // few hundred lines up.
    inNoexceptFunction_ = declaredNoexcept;
    bodyCleanupFrom_ = paramsFrom;
    // A class can be defined inside a function and its members defined from
    // there, so what this function allocates is what it added to the list - from its frame's start, so a guard
    // a mem-initialiser made is cleared here and not left to the function this one was instantiated inside.
    const std::size_t guardsFrom = frameGuards;
    Kept body;
    // A constexpr constructor's steps, in the order the body runs them; `bodyWrapped` when wrapUp put more round the block.
    ConstexprCtor ctorSteps;
    bool bodyWrapped = false;
    auto ahead = [&](const Effect &e) {
        ctorSteps.steps.insert(ctorSteps.steps.begin(), e.guard == 0 && e.loop < 0 && e.when < 0 ? e.expr.get() : nullptr);
    };
    // What every function does once its body is read - in a constructor's function try block, after its handlers.
    auto wrapUp = [&]() {
        // **Every guard this function made is cleared at its entry.**
        if (guardSlots_.size() > guardsFrom) {
            bodyWrapped = true;
            std::vector<Kept> withClears;
            for (std::size_t i = guardsFrom; i < guardSlots_.size(); i++)
                withClears.push_back(Kept(
                    setGuard(guardSlots_[i], 0)));
            withClears.push_back(std::move(body));
            body = Kept(std::move(withClears));
            guardSlots_.resize(guardsFrom);
        }
        // **[except.spec]/9 over the whole body**, for an exception this function
        // did not throw itself.
        if (inNoexceptFunction_ && mayThrow_ > 0 && !functionHasPads_ &&
            !target_.microsoftNames()) {
            noexceptWrapped = bodyWrapped = true;
            const Type *voidPtr = types_.pointerTo(types_.get(Kind::Void));
            const int pointerSlot = allocateFrameSlot(voidPtr);
            functionHasPads_ = true;

            typeIndexFor(std::string());     // `catch (...)`, the empty type string, takes its selector index here

            // `__cxa_begin_catch` first, as clang's `__clang_call_terminate` does:
            // the exception is being handled, and the runtime is told so before
            // the process ends.
            std::vector<ExprPtr> beginArgs;
            ExprPtr held(Var::local(".ex.ptr", pointerSlot));
            held->setType(voidPtr);
            beginArgs.push_back(std::move(held));
            std::vector<Kept> padSteps;
            padSteps.push_back(Kept(
                runtimeCall("__cxa_begin_catch", voidPtr, std::move(beginArgs))));
            padSteps.push_back(Kept(
                runtimeCall("abort", types_.get(Kind::Void),
                            std::vector<ExprPtr>())));
            std::vector<Kept> guarded;
            guarded.push_back(std::move(body));
            body = tryRegion(std::move(guarded), Kept(std::move(padSteps)));
        }

        resolveGotos();
        variadicBody_ = false;

        // **The by-value parameters Microsoft makes this function destroy.** A `return`
        // already unwinds everything the function owes, parameters included, so these are
        // appended for the one path that does not go through one: falling off the end.
        if (aliveParams != 0) {
            bodyWrapped = true;
            std::vector<Kept> withParams;
            withParams.push_back(std::move(body));
            emitDestructors(withParams, paramsFrom, d.pos);
            body = Kept(std::move(withParams));
            alive_.resize(paramsFrom);
        }
    };
    // A constructor's own: its members, bases and vptrs in front of the body, each guarding the rest.
    auto assemble = [&]() {
        memberDone.resize(memberInits.size(), -1);
        // Members go in front of the body last first, each guarding the rest, [except.ctor]/3 - and in a
        // function try block every pad hands over to the handlers, so each owes all built before it.
        std::vector<Alive> built;
        for (std::size_t bn = 0; specialHandsOver && bn < memberOf->bases().size(); bn++)
            if (!memberOf->bases()[bn].isVirtual && destructorOf(memberOf->bases()[bn].type) != nullptr) {
                built.push_back(Alive{ "this", thisOffset_, memberOf });
                built.back().owner = memberOf;
                built.back().base = static_cast<int>(bn);
            }
        for (std::size_t i = 0; specialHandsOver && i < memberInits.size(); i++)
            if (memberDone[i] >= 0 && memberHasDestructor(memberOf->members()[memberDone[i]].type)) {
                built.push_back(Alive{ "this", thisOffset_, memberOf });
                built.back().owner = memberOf;
                built.back().member = memberDone[i];
            }
        auto builtBefore = [&](const Alive &a) {
            std::vector<Alive> before;
            for (const Alive &b : built) {
                if (b.base == a.base && b.member == a.member) break;
                before.push_back(b);
            }
            return before;
        };
        for (std::size_t i = memberInits.size(); i-- > 0; ) {
            if (memberDone[i] >= 0) {
                Alive member{ "this", thisOffset_, memberOf };
                member.owner = memberOf;
                member.member = memberDone[i];
                if (memberHasDestructor(memberOf->members()[memberDone[i]].type)) {
                    body = guardSubobject(std::move(body), member, d.pos, builtBefore(member));
                    ahead(Effect());
                }
            }
            std::vector<Kept> withInit;
            std::vector<Effect> &steps = memberInits[i].effects;
            if (memberInits[i].statement) {
                ahead(Effect());
                withInit.push_back(std::move(memberInits[i].statement));
            } else {
                for (std::size_t k = steps.size(); k-- > 0; ) ahead(steps[k]);
                std::vector<Kept> made;
                appendEffects(steps, made);
                withInit.push_back(oneStatement(std::move(made)));
            }
            withInit.push_back(std::move(body));
            body = Kept(std::move(withInit));
        }

        if (delegateCall.expr != nullptr) {
            // [except.ctor]/2: once the target returns the object is complete, so the body's exception destroys it.
            if (destructorOf(memberOf) != nullptr) {
                Alive whole{ "this", thisOffset_, memberOf };
                whole.owner = memberOf;
                body = guardSubobject(std::move(body), whole, d.pos);
                ahead(Effect());
            }
            ahead(delegateCall);
            std::vector<Kept> withTarget;
            withTarget.push_back(effectStatement(std::move(delegateCall)));
            withTarget.push_back(std::move(body));
            body = Kept(std::move(withTarget));
        }

        // **And in front of all of it, on Microsoft, the most-derived guard.**
        if (memberOf != nullptr && memberOf->hasVptr() && !delegates &&
            (d.name == localOf(d.qualifier) ||
             d.name == "~" + localOf(d.qualifier))) {
            std::vector<sema::VptrStore> &stores = vptrStores_[currentFunction_];
            stores.clear();
            std::vector<Effect> vp = classes_.storeVptrs(d.qualifier, memberOf, thisOffset_, &stores);
            for (std::size_t k = vp.size(); k-- > 0; ) ahead(vp[k]);
            std::vector<Kept> withVptr;
            appendEffects(vp, withVptr);
            withVptr.push_back(std::move(body));
            body = Kept(std::move(withVptr));
        }

        // **[class.dtor]/8: a written destructor destroys the class's members
        // too**, after its body and before its bases.
        if (memberOf != nullptr && d.name == "~" + localOf(d.qualifier)) {
            std::vector<Kept> withMembers;
            withMembers.push_back(std::move(body));
            // A `return` in the body comes here, so the members and bases are destroyed on that way out too.
            if (dtorExitTaken_) withMembers.push_back(labelStatement(dtorExit_, Kept(std::vector<Kept>())));
            std::vector<Effect> mine = classes_.memberDestructors(d.qualifier, memberOf, thisOffset_, d.pos);
            appendEffects(mine, withMembers);
            body = Kept(std::move(withMembers));
        }

        // **A constructor runs the base's first and a destructor runs it last**, which is
        // the order the standard fixes and clang emits. The base's C2 and D2 are what is
        // called, and on Windows there is one name for each, called directly.
        for (std::size_t bn = 0;
             memberOf != nullptr && !delegates && bn < memberOf->bases().size() &&
             (d.name == localOf(d.qualifier) ||
              d.name == "~" + localOf(d.qualifier)); bn++) {
            const bool building = d.name == localOf(d.qualifier);
            // Bases are built in the order they were written and destroyed in the reverse.
            // **Both walk the list backwards**, because a constructor's call is prepended
            // to the body and a destructor's is appended; forwards put B before A.
            const std::size_t which = memberOf->bases().size() - 1 - bn;
            const Type *base = memberOf->bases()[which].type;
            const int baseAt = memberOf->bases()[which].offset;
            // **A virtual base is not built here.**
            if (memberOf->bases()[which].isVirtual) continue;
            bool valued = building && !patternBody_ && baseArgs.count(base->tag()) != 0 && baseArgs[base->tag()].empty();
            const std::string key = building ? constructorKey(base->tag())
                                             : destructorKey(base->tag());

            if (const std::vector<std::size_t> *set = lookup_.overloadsOf(key)) {
                // The initialiser list's arguments for this base, or none - in
                // which case the default constructor is what runs, and a base
                // without one is refused where the reader can fix it.
                std::vector<ExprPtr> chosenArgs;
                std::map<std::string, std::vector<ExprPtr> >::iterator named =
                    baseArgs.find(base->tag());
                // **Held by value, like everything else that comes out of
                // overload resolution.** A pointer into `lookup_.functions_` is a pointer
                // into a vector that anything parsed after this can move.
                Signature chosen;
                bool found = false;
                // [class.copy]/12: a trivially copyable base copied by name, `: B(b)`, has no copy constructor
                // to call - its copy is the bytes, as `B c(b);` makes it.
                bool copyBytes = false;
                if (building && named != baseArgs.end()) {
                    chosenArgs.swap(named->second);
                    const Type *from = chosenArgs.size() == 1 && chosenArgs[0]->type() != nullptr
                                           ? chosenArgs[0]->type()->unqualified() : nullptr;
                    copyBytes = from != nullptr && from->isStructOrUnion() && isGlvalue(*chosenArgs[0]) &&
                                (from == base->unqualified() || accessibleBaseOffset(from, base) >= 0) &&
                                classes_.copyConstructorOf(base) == nullptr && classes_.moveConstructorOf(base) == nullptr &&
                                !base->nonTrivialCopy();
                    if (!copyBytes) chosen = overload_.resolveOverload(key, chosenArgs, d.pos);
                    found = true;
                } else if (building) {
                    // No entry names this base, so its default constructor runs.
                    if (const Signature *dc = classes_.defaultConstructorOf(base)) {
                        // **Marked used, because a copy is what is kept.**
                        markUsed(dc);
                        chosen = *dc;
                        found = true;
                    }
                } else {
                    for (std::size_t k = 0; k < set->size(); k++)
                        if (lookup_.functions_[(*set)[k]].params.empty()) {
                            markUsed(&lookup_.functions_[(*set)[k]]);
                            chosen = lookup_.functions_[(*set)[k]];
                            found = true;
                        }
                }
                if (!found)
                    src_.fail(d.pos, "'" + base->tag() + "' has no constructor "
                                     "taking nothing - name one in the initialiser "
                                     "list, ': " + base->tag() + "(...)'");
                // **The defaults the entry left out are read here, as every other call reads them.**
                const std::size_t baseWritten = chosenArgs.size();
                if (building && !copyBytes) applyDefaults(chosen, chosenArgs, d.pos);
                if (building) noteEntryDefaults(base->tag(), chosenArgs, baseWritten);

                std::string symbol = chosen.symbol;
                if (!target_.microsoftNames() && !copyBytes) {
                    std::string sub;
                    if (building) {
                        sub = linkage_.baseConstructorSymbol(chosen, base);
                    } else {
                        itaniumDestructorName(base->tag(), base, false, &sub);
                    }
                    symbol = sub;
                }

                const Type *basePtr = types_.pointerTo(base);
                ExprPtr me(Var::local("this", thisOffset_));
                if (baseAt == 0) {
                    me->setType(basePtr);      // the first base is the object
                } else if (memberOf->bases()[which].isVirtual) {
                    // **A virtual base is reached by a constant here**, where
                    // everywhere else it is reached through the vtable.
                    const Type *chars = types_.pointerTo(types_.get(Kind::Char));
                    me->setType(types_.pointerTo(memberOf));
                    ExprPtr asChars(new Cast(chars, std::move(me)));
                    asChars->setType(chars);
                    ExprPtr step(new Num(static_cast<long long>(baseAt)));
                    step->setType(types_.get(Kind::LongLong));
                    ExprPtr moved(new Binary(BinOp::Add, std::move(asChars),
                                             std::move(step)));
                    moved->setType(chars);
                    me = ExprPtr(new Cast(basePtr, std::move(moved)));
                    me->setType(basePtr);
                } else {
                    me->setType(types_.pointerTo(memberOf));
                    me = convert(std::move(me), basePtr);
                }
                if (copyBytes) {
                    ExprPtr src = std::move(chosenArgs[0]);
                    const Type *from = src->type()->unqualified();
                    ExprPtr at(new Unary('&', std::move(src)));
                    at->setType(types_.pointerTo(from));
                    if (from != base->unqualified()) at = convert(std::move(at), basePtr);
                    ExprPtr value(new Unary('*', std::move(at)));
                    value->setType(base);
                    ExprPtr there(new Unary('*', std::move(me)));
                    there->setType(base);
                    Effect copy(make_owned<Assign>(std::move(there), std::move(value)));
                    copy.expr->setType(base);
                    if (destructorOf(base) != nullptr) {
                        Alive one{ "this", thisOffset_, memberOf };
                        one.owner = memberOf;
                        one.base = static_cast<int>(which);
                        body = guardSubobject(std::move(body), one, d.pos, builtBefore(one));
                        ahead(Effect());
                    }
                    ahead(copy);
                    std::vector<Kept> wrapped;
                    wrapped.push_back(effectStatement(std::move(copy)));
                    wrapped.push_back(std::move(body));
                    body = Kept(std::move(wrapped));
                    continue;
                }
                std::vector<ExprPtr> args;
                args.push_back(std::move(me));
                std::vector<const Type *> params2;
                params2.push_back(basePtr);
                // A base with virtual bases takes its sub-VTT out of this one's.
                if (takesVtt(base)) {
                    args.push_back(classes_.vttForBase(memberOf, base));
                    params2.push_back(vttType());
                }
                for (std::size_t i = 0; i < chosen.params.size(); i++) {
                    args.push_back(std::move(chosenArgs[i]));
                    params2.push_back(chosen.params[i]);
                }
                // What builds or destroys this base, for the SSA lowering (M3b.2): keyed as a member is, "^B" or "~B".
                const MemberBuilt b = { symbol, types_.functionType(types_.get(Kind::Void), params2, false),
                                        building && chosenArgs.size() != baseWritten, false };
                memberBuilt_[currentFunction_ + "|" + (building ? "^" : "~") + base->tag() + "|0"] = b;
                // A base handed a VTT: its sub-VTT's entry in this function's, which vttForBase just found.
                if (takesVtt(base)) baseVtt_[currentFunction_ + "|" + base->tag()] = vtts_.find(memberOf->tag())->second.subVtt.find(base)->second;
                // And in a constructor what destroys it when a later part throws: baseDestructorCall's.
                if (building && destructorOf(base) != nullptr) {
                    std::string dtor = destructorOf(base)->symbol;
                    if (!target_.microsoftNames()) itaniumDestructorName(base->tag(), base, false, &dtor);
                    std::vector<const Type *> self(1, basePtr);
                    if (takesVtt(base)) self.push_back(vttType());
                    const MemberBuilt u = { dtor, types_.functionType(types_.get(Kind::Void), self, false), false, false };
                    memberBuilt_[currentFunction_ + "|~" + base->tag() + "|0"] = u;
                }
                Effect call(completeCall(base->tag(), symbol, nullptr,
                                         types_.get(Kind::Void), params2, false,
                                         d.pos, std::move(args), false, 0));

                std::vector<Kept> wrapped;
                if (building) {
                    // [except.ctor]/3: everything after this base's construction destroys it on unwind.
                    if (destructorOf(base) != nullptr) {
                        Alive one{ "this", thisOffset_, memberOf };
                        one.owner = memberOf;
                        one.base = static_cast<int>(which);
                        body = guardSubobject(std::move(body), one, d.pos, builtBefore(one));
                        ahead(Effect());
                    }
                    ahead(call);
                    wrapped.push_back(effectStatement(std::move(call)));
                    wrapped.push_back(std::move(body));
                } else {
                    wrapped.push_back(std::move(body));
                    wrapped.push_back(effectStatement(std::move(call)));
                }
                body = Kept(std::move(wrapped));
                if (valued && !chosen.implicit) valued = false;
            }
            if (valued) {
                // [dcl.init]/7: `: B()` of a class with no constructor of its own zeroes it first, which a constexpr object's fold runs here.
                ExprPtr me(Var::local("this", thisOffset_));
                me->setType(types_.pointerTo(baseAt == 0 ? base : memberOf));
                if (baseAt != 0) me = convert(std::move(me), types_.pointerTo(base));
                ExprPtr there(new Unary('*', std::move(me)));
                there->setType(base);
                ExprPtr zeros(new Num(0LL));     // the class's zero bytes, as runConstexprEffect reads a 0 of its type
                zeros->setType(base);
                Effect zero(make_owned<Assign>(std::move(there), std::move(zeros)));
                zero.expr->setType(base);
                ahead(zero);
                std::vector<Kept> wrapped;
                wrapped.push_back(effectStatement(std::move(zero)));
                wrapped.push_back(std::move(body));
                body = Kept(std::move(wrapped));
            }
        }

        // **The most-derived guard goes outside the base calls**, because a
        // virtual base is built before every non-virtual one: cl's `R::R` stores
        // the vbtable pointer and calls `V::V` and only then `D1::D1`.
        if (msVbInitSlot_ >= 0 && memberOf != nullptr &&
            d.name == localOf(d.qualifier)) {
            std::vector<Alive> vbs;
            std::vector<Kept> guarded =
                guardedVirtualBaseInit(memberOf, d.qualifier, thisOffset_,
                                       msVbInitSlot_, d.pos, -1, false, &baseArgs, &vbs, true);
            if (!guarded.empty()) ctorSteps.steps.assign(1, nullptr);
            body = withVirtualBases(std::move(guarded), vbs, std::move(body), d.pos);
        }
    };
    inNamespace.enter(definedIn);
    std::vector<std::string> specSymbols;
    for (const Type *t : declaredSpec.types) {
        std::string why;
        specSymbols.push_back(target_.microsoftNames() ? std::string() : classes_.typeInfoSymbolFor(t, declaredSpec.pos, &why));
        if (!target_.microsoftNames() && specSymbols.back().empty())
            src_.fail(declaredSpec.pos, "a 'throw(...)' list cannot name '" + t->describe() + "': " + why);
    }
    std::string spec = "$spec";
    for (const std::string &sym : specSymbols) spec += "," + sym;
    nrvoName_ = nrvoCandidate();
    dtorExit_ = memberOf != nullptr && !ctorTry && d.name == "~" + localOf(d.qualifier) ? "$dtorexit" : "";
    dtorExitTaken_ = false;
    if (specFilter) {
        const std::size_t bodyAt = peek().pos;
        body = tryStatement(bodyAt, [&]() {
            body = ctorTry ? tryStatement(ctorTryAt, [&]() { body = block(); assemble(); return std::move(body); }, true)
                           : block(functionTry);
            if (!ctorTry) assemble();
            return std::move(body);
        }, false, spec);
        inNamespace.leave();
        wrapUp();
    } else if (ctorTry) {
        body = tryStatement(ctorTryAt, [&]() { body = block(); assemble(); return std::move(body); }, true);
        inNamespace.leave();
        wrapUp();
    } else {
        body = block(functionTry);
        inNamespace.leave();
        wrapUp();
        assemble();
    }

    int frame = alignTo(frameSize_, 16);
    logFrame('e', nullptr, 0, frame);
    const Type *emittedReturn = d.type->isReference()
                              ? types_.pointerTo(d.type->referent()) : d.type;
    if (definedSymbol.empty())
        definedSymbol = lookup_.lookupSignature(absoluteName.empty() ? d.name : absoluteName, params,
                                        variadic, d.pos).symbol;
    // A body the parser wrapped in a `try` of its own - a throw(...) list, a function try block - the adapter leaves.
    if (specFilter || ctorTry || functionTry || noexceptWrapped) wrappedBodies_.insert(definedSymbol);
    // An ordinary function's try block and nothing else: its body is that `try`, as the syntax tree holds it (M3b.2).
    if (functionTry && !specFilter && !noexceptWrapped) plainFunctionTries_.insert(definedSymbol);
    // A throw(...) list's filter over an ordinary function's or a constructor's body, as its row names it (M3b.2).
    if (specFilter && (!specialHandsOver || isCtor) && !noexceptWrapped) specFilters_[definedSymbol] = spec;
    if (noexceptWrapped) noexceptWraps_.insert(definedSymbol);
    if (ctorTry && (isCtor || !specFilter) && !noexceptWrapped) ctorTries_.insert(definedSymbol);

    const bool constexprCtor = isCtor && body &&
                               (constexprFunction || constant_.constexprCtorSymbols_.count(definedSymbol));
    // [dcl.constexpr]/4; an instantiation's is only no constant constructor (/6), which everyLeafSet asks of its objects.
    if (constexprCtor && !unsetMember.empty() && !patternBody_ && instantiatingParams_.empty() && boundTypeParams_.empty() &&
        boundValueParams_.empty() && packs_.empty())
        src_.fail(d.pos, "a constexpr constructor that does not initialise '" + unsetMember + "' - in C++11 it initialises every "
                         "member and base of '" + memberOf->describe() + "'");
    const int ctorThis = thisOffset_;
    const bool constexprBody = constexprFunction && body && !isCtor;
    currentClass_ = nullptr;
    currentFunction_.clear();
    currentFunctionName_.clear();
    currentFunctionInline_ = false;
    localTypes_.clear();
    // **`static` on a member says which member, not which linkage.**
    const bool internal = memberOf != nullptr ? unnamedHere()
                                              : internalLinkage(sc);
    const syntax::NodeId fnSyntax = noteParts(syntax::Kind::Function, d.name, d.pos, declMark, declLo);   // as syntax
    // A name not local to it is found through a class, a namespace or a template's bindings: typing's subset stops there.
    const int scope = (memberOf != nullptr ? 1 : 0) | (!namespaceStack_.empty() ? 2 : 0) | (d.name.find("::") != std::string::npos ? 4 : 0) |
                      (!instantiatingParams_.empty() || !boundTypeParams_.empty() || !boundValueParams_.empty() ? 8 : 0);
    if (scope != 0) scopedFunctions_[fnSyntax.v] = scope;
    if (isCtor) constructorNodes_.insert(fnSyntax.v);
    declaredReturns_[fnSyntax.v] = returnType_;
    // A constexpr constructor is kept as its steps, also under the C2 name a derived class calls it by; a statement in
    // its block is refused (C++14's), and a body the parser wrapped is a step no constant takes - as is a `try` round all.
    if (constexprCtor) {
        std::uint32_t n = syntaxTree_.node(fnSyntax).count;
        while (n > 0 && syntaxTree_.node(syntaxTree_.child(fnSyntax, n - 1)).kind != syntax::Kind::Block) n--;
        const syntax::NodeId ctorBlock = n == 0 ? syntax::NodeId() : syntaxTree_.child(fnSyntax, n - 1);
        for (std::uint32_t si = 0; ctorBlock.valid() && si < syntaxTree_.node(ctorBlock).count; si++) {
            const syntax::NodeId stmtId = syntaxTree_.child(ctorBlock, si);
            const syntax::Node stmtNode = syntaxTree_.node(stmtId);
            const bool declares = stmtNode.kind == syntax::Kind::DeclStmt && (syntaxTree_.text(stmtId) == "static_assert" || syntaxTree_.text(stmtId) == "using");
            if (!stmtNode.dead && !declares && stmtNode.kind != syntax::Kind::Null && stmtNode.kind != syntax::Kind::Typedef) refuseConstexprConstructorStatement(stmtNode.loc);
        }
        if (bodyWrapped || n == 0) ctorSteps.steps.push_back(nullptr);
        if (specFilter || ctorTry) ctorSteps.steps.assign(1, nullptr);
        ctorSteps.thisSlot = ctorThis;
        for (const Param &p : paramSlots)
            if (p.offset != ctorThis) ctorSteps.slots.push_back(p.offset);
        constant_.constexprCtors_[definedSymbol] = ctorSteps;
        const std::size_t c1 = definedSymbol.find("C1E");
        if (c1 != std::string::npos) constant_.constexprCtors_[std::string(definedSymbol).replace(c1, 3, "C2E")] = ctorSteps;
    }
    if (constexprBody) {
        // The body is the definition's block; one the parser wrapped for a throw(...) list or a function try block is no one return.
        std::uint32_t n = syntaxTree_.node(fnSyntax).count;
        while (n > 0 && syntaxTree_.node(syntaxTree_.child(fnSyntax, n - 1)).kind != syntax::Kind::Block) n--;
        std::string why;
        const Expr *value = specFilter || ctorTry || functionTry || n == 0 ? nullptr
                          : constant_.singleReturnValue(syntaxTree_.child(fnSyntax, n - 1), &why);
        if (value == nullptr)
            src_.fail(d.pos, "'" + d.name + "' is 'constexpr', so in C++11 its "
                             "body has to be a single return statement and "
                             "nothing else - that restriction is what lets its "
                             "value be worked out while compiling" + (why.empty() ? "" : " (" + why + ")"));
        ConstexprFn fn;
        fn.value = value;
        fn.pos = d.pos;
        for (std::size_t i = 0; i < paramSlots.size(); i++)
            fn.slots.push_back(paramSlots[i].offset);
        constant_.constexprFns_[definedSymbol] = fn;
    }
    global.d = nullptr;                                                     // the definition is the node
    program.functions.push_back(Function(d.name, emittedReturn, std::move(paramSlots),
                                         std::move(body), frame,
                                         internal, sretSlot,
                                         variadic, regSaveSlot, d.pos,
                                         std::move(fnVars_)));
    program.functions.back().setSymbol(definedSymbol);
    // **-g: the name a debugger shows, as cl's PDB has it** (1.29): a specialization with its arguments, `ns::biggest<int>`, and a member
    // under its class's whole name, `geo::Box<int>::count`, `Counter::head<3>` - Type::displayTag, which the backend cannot read back out
    // of the symbol. GRIDE's step filter `*!std::*` relies on the prefix.
    if (!instantiationDisplay_.empty() && d.name == instantiationOf_)
        program.functions.back().setDisplayName(Type::displaySpelling(instantiationDisplay_));
    else if (memberOf != nullptr)
        program.functions.back().setDisplayName(Type::displaySpelling(
            memberOf->displayTag() + "::" +
            (memberTemplateInst_ && d.name == memberTemplateOf_ ? memberTemplateName_ : d.name)));
    // The definition side of the same question: a member's first parameter is
    // its `this`, and on the Microsoft ABI that is what the hidden return
    // pointer has to come *after*.
    program.functions.back().setHasThis(!d.qualifier.empty() && !inStaticMember_);
    program.functions.back().setHasLandingPads(functionHasPads_);
    program.functions.back().setNoexcept(inNoexceptFunction_);
    if (declaredSpec.written && target_.specInTable()) program.functions.back().setExceptionSpec(specSymbols);
    lastDefinedSpec_ = declaredSpec.written;
    // Everything replayed from inside a class body - and every member of a
    // template specialization, which is replayed the same way - is implicitly
    // inline, so its definition may appear in several translation units.
    program.functions.back().setInline((replayingInline_ || inlineFunction) &&
                                        !internal);
    // **[basic.def.odr]/3: an inline function need be defined only where it is odr-used**; a template's
    // members have a gate of their own, so only what the program wrote out is held for pruning.
    const std::size_t definedAt = program.functions.size() - 1;
    const bool discardable = (replayingInline_ || inlineFunction) &&
        (memberOf == nullptr || !memberOf->unqualified()->isSpecialization());
    functionHasPads_ = false;
    functionTypes_.clear();
    functionHasTry_ = false;
    // A constructor is emitted under both of Itanium's names: C1 for a
    // complete object, C2 for a base subobject, the second as a label in front
    // of the first. The Microsoft ABI has one name and wants no alias.
    const bool splitForVirtualBase = memberOf != nullptr &&
                                     !target_.microsoftNames() &&
                                     memberOf->hasVirtualBase();
    std::string splitC1, splitC2, splitD1, splitD2;
    if (memberOf != nullptr && d.name == localOf(d.qualifier) &&
        !target_.microsoftNames()) {
        const Type *fnType = types_.functionType(types_.get(Kind::Void), params, false);
        std::string c2, why;
        const std::map<std::string, std::string>::const_iterator tc2 =
            constructorC2_.find(program.functions.back().symbol());
        if (tc2 != constructorC2_.end()) c2 = tc2->second;
        if (!c2.empty() ||
            itaniumConstructorName(d.qualifier, lookup_.findTypedef(d.qualifier),
                                   fnType, false, &c2, &why)) {
            if (splitForVirtualBase) {
                splitC1 = program.functions.back().symbol();
                splitC2 = c2;
                program.functions.back().setSymbol(c2);
                vttSplit_[c2] = splitC1;
            } else {
                program.functions.back().setAlias(c2);
            }
        }
    }
    // **The Microsoft split is the destructor's alone.**
    if (memberOf != nullptr && d.name == "~" + localOf(d.qualifier) &&
        target_.microsoftNames() && memberOf->hasVirtualBase()) {
        splitD1 = vbaseDestructorSymbol(d.qualifier);
        splitD2 = program.functions.back().symbol();
    }
    if (memberOf != nullptr && d.name == "~" + localOf(d.qualifier) &&
        !target_.microsoftNames()) {
        std::string d2;
        itaniumDestructorName(d.qualifier, memberOf, false, &d2);
        if (splitForVirtualBase) {
            splitD1 = program.functions.back().symbol();
            splitD2 = d2;
            program.functions.back().setSymbol(d2);
            vttSplit_[d2] = splitD1;
        } else {
            program.functions.back().setAlias(d2);
        }
    }
    // The body's node and the symbol it was emitted under, once that is final - a virtual base's split renamed it.
    syntaxFunctions_[fnSyntax.v] = program.functions.back().symbol();
    definedBodies_.push_back(fnSyntax);
    program.functions.back().setBlocks(std::move(blocks_), std::move(blockAt_));
    // The deleting form is emitted beside the destructor that was just
    // defined, because that is where its body comes from.
    if (memberOf != nullptr && d.name == "~" + localOf(d.qualifier) &&
        member != nullptr &&
        member->isVirtual)
        classes_.synthesizeDeleting(d.qualifier, memberOf, member->access, d.pos);
    // C1 and D1 beside the C2 and D2 just emitted. Last of all, because each
    // pushes a function of its own and every line above wants
    // `functions.back()` to still be the one being defined.
    if (!splitC1.empty())
        classes_.synthesizeCompleteCtor(memberOf, params, splitC1, splitC2,
                               program.functions.back().isInline(), d.pos,
                               -1, false, &baseArgs);
    if (!splitD1.empty())
        classes_.synthesizeCompleteDtor(memberOf, splitD1, splitD2,
                               program.functions.back().isInline(), d.pos);
    for (std::size_t i = definedAt; discardable && i < program.functions.size(); i++)
        discardableInline_.insert(program.functions[i].symbol());
}

Parser::DeclarationSnapshot Parser::snapshotDeclaration() const {
    DeclarationSnapshot s;
    s.fn = captureFunctionState();
    s.classes = classStack_.size();
    s.namespaces = namespaceStack_.size();
    s.split = angleSplit_;
    s.instArgs = instantiatingArgs_.size();
    s.instParams = instantiatingParams_.size();
    s.instBinding = instantiatingBinding_.size();
    s.instValues = instantiatingValues_.size();
    s.unnamedNamespace = inUnnamedNamespace_;
    s.pattern = patternOnly_;
    s.memberTemplateInst = memberTemplateInst_;
    s.definingQualified = definingQualified_;
    s.directLinkage = directLinkage_;
    s.templateArgs = inTemplateArgs_;
    s.replaying = replayingInline_;
    s.memberTemplateBody = memberTemplateBody_;
    s.deferBodies = deferSpecializationBodies_;
    s.overloadArgument = overloadArgument_;
    s.pendingNoexcept = pendingNoexcept_;
    s.pendingExplicit = pendingExplicitConversion_;
    s.tlsObject = tlsObject_;
    s.instantiationDepth = instantiationDepth_;
    s.nesting = nesting_;
    s.overloadTarget = overloadTarget_;
    s.cLinkage = cLinkage_;
    s.inlineOwner = inlineOwner_;
    s.boundTypes = boundTypeParams_;
    s.boundValues = boundValueParams_;
    return s;
}

void Parser::restoreDeclaration(const DeclarationSnapshot &s) {
    restoreFunctionState(s.fn);
    classStack_.erase(classStack_.begin() + static_cast<std::ptrdiff_t>(
                          std::min(s.classes, classStack_.size())), classStack_.end());
    namespaceStack_.erase(namespaceStack_.begin() + static_cast<std::ptrdiff_t>(
                              std::min(s.namespaces, namespaceStack_.size())), namespaceStack_.end());
    instantiatingArgs_.erase(instantiatingArgs_.begin() + static_cast<std::ptrdiff_t>(
                                 std::min(s.instArgs, instantiatingArgs_.size())), instantiatingArgs_.end());
    instantiatingParams_.erase(instantiatingParams_.begin() + static_cast<std::ptrdiff_t>(
                                   std::min(s.instParams, instantiatingParams_.size())), instantiatingParams_.end());
    instantiatingBinding_.erase(instantiatingBinding_.begin() + static_cast<std::ptrdiff_t>(
                                    std::min(s.instBinding, instantiatingBinding_.size())), instantiatingBinding_.end());
    instantiatingValues_.erase(instantiatingValues_.begin() + static_cast<std::ptrdiff_t>(
                                   std::min(s.instValues, instantiatingValues_.size())), instantiatingValues_.end());
    angleSplit_ = s.split;
    inUnnamedNamespace_ = s.unnamedNamespace;
    patternOnly_ = s.pattern;
    memberTemplateInst_ = s.memberTemplateInst;
    definingQualified_ = s.definingQualified;
    directLinkage_ = s.directLinkage;
    inTemplateArgs_ = s.templateArgs;
    replayingInline_ = s.replaying;
    memberTemplateBody_ = s.memberTemplateBody;
    deferSpecializationBodies_ = s.deferBodies;
    overloadArgument_ = s.overloadArgument;
    pendingNoexcept_ = s.pendingNoexcept;
    pendingExplicitConversion_ = s.pendingExplicit;
    tlsObject_ = s.tlsObject;
    instantiationDepth_ = s.instantiationDepth;
    nesting_ = s.nesting;
    overloadTarget_ = s.overloadTarget;
    cLinkage_ = s.cLinkage;
    inlineOwner_ = s.inlineOwner;
    boundTypeParams_ = s.boundTypes;
    boundValueParams_ = s.boundValues;
}

// A class head or an `=` before the first brace makes it a body or a list that declarators follow, so the
// end is the `;`; a function's body ends at its `}` - unless a `,`, `{` or `catch` says a mem-initialiser
// braced `b{2}` or a function try block goes on.
std::size_t Parser::declarationEnd(std::size_t from) const {
    int depth = 0;
    bool aggregate = false;
    std::size_t classKeyAt = 0;
    bool classKey = false;
    for (std::size_t i = from; i < tokens_.size(); i++) {
        const Token &t = tokens_[i];
        if (t.kind == TokenKind::End) return i > from ? i : from + 1;
        if (depth == 0 && t.is("{") && classKey) {
            bool call = false;
            for (std::size_t k = classKeyAt; k < i; k++) call = call || tokens_[k].is("(");
            if (!call) aggregate = true;
        }
        if (t.is("(") || t.is("[") || t.is("{")) { depth++; continue; }
        if (t.is(")") || t.is("]")) { if (depth > 0) depth--; continue; }
        if (t.is("}")) {
            if (depth == 0) return i > from ? i : from + 1;      // the enclosing scope's own brace
            if (--depth > 0) continue;
            const Token &next = tokens_[i + 1 < tokens_.size() ? i + 1 : i];
            if (next.is(";")) return i + 2;
            if (aggregate || next.is(",") || next.is("{") || next.is("catch")) continue;
            return i + 1;
        }
        if (depth == 0 && t.is(";")) return i + 1;
        if (depth == 0 && t.is("=")) aggregate = true;
        if (depth == 0 && (t.is("struct") || t.is("class") || t.is("union") || t.is("enum"))) {
            classKey = true;
            classKeyAt = i;
        }
    }
    return tokens_.size();
}

// A member template's specialization registered under `memberTemplateName_`: by its replayed definition, or (R5 step 3)
// by a formed trial from its substituted signature, its body owed.
void Parser::declareMemberSpecialization(const std::string &qualifier, const Type *memberOf, const std::string &name,
                                         const Type *returns, const std::vector<const Type *> &params, bool variadic,
                                         bool constThis, RefQual refThis, bool staticTemplate, std::size_t pos) {
    const std::string key = qualifier + "::" + memberTemplateName_;
    const Type *fnType = types_.functionType(returns, params, variadic);
    // Itanium spells the pattern (`RK1VIXT_EE`, T_), Microsoft the substituted signature, as a free function template does.
    const Type *patternFn = memberTemplatePattern_ != nullptr ? memberTemplatePattern_ : fnType;
    // `template <class T> static T f(T)`: no `this`, and cl spells it S, K or C.
    const char code = memberTemplateAccess_ == Access::Public ? (staticTemplate ? 'S' : 'Q')
                    : memberTemplateAccess_ == Access::Protected ? (staticTemplate ? 'K' : 'I')
                                                                 : (staticTemplate ? 'C' : 'A');
    const bool ctor = name == localOf(qualifier);
    std::string sym, why, c2;
    bool ok;
    if (ctor && target_.microsoftNames())
        ok = microsoftConstructorTemplateName(qualifier, memberOf, linkage_.manglingType(fnType),
                                              memberTemplateArgs_, code, &sym, &why);
    else if (ctor)
        ok = itaniumConstructorTemplateName(qualifier, memberOf, patternFn, memberTemplateArgs_, true, &sym, &why) &&
             itaniumConstructorTemplateName(qualifier, memberOf, patternFn, memberTemplateArgs_, false, &c2, &why);
    else if (target_.microsoftNames())
        ok = microsoftMemberTemplateName(qualifier, memberOf, name, linkage_.manglingType(fnType), memberTemplateArgs_, code, constThis, refThis, &sym, &why);
    else
        ok = itaniumMemberTemplateName(qualifier, memberOf, name, patternFn, memberTemplateArgs_, constThis, refThis, &sym, &why);
    if (!ok && patternBody_) sym = sema::Linkage::patternSymbol(key, fnType, constThis, refThis);      // read, never emitted
    else if (!ok)
        src_.fail(pos, "'" + key + "' cannot be given a name the linker can hold: " + why);
    if (!c2.empty()) constructorC2_[sym] = c2;
    // **Under two keys, as a free specialization is.**
    lookup_.functionIndex_[qualifier + "::" + name].push_back(lookup_.functions_.size());
    // One key when they meet: `Box<M>`'s constructor template at U = M is `Box<M>::Box<M>`.
    if (key != qualifier + "::" + name) lookup_.functionIndex_[key].push_back(lookup_.functions_.size());
    lookup_.functions_.push_back(Signature{
        memberTemplateName_, sym, returns, params, variadic, false,
        pos, false, qualifier, constThis,
        memberTemplateAccess_, false });
    lookup_.functions_.back().fromTemplate = true;
    lookup_.functions_.back().pattern = memberTemplatePattern_;     // [temp.func.order] orders two of these by it
    lookup_.functions_.back().isStaticMember = staticTemplate;
    lookup_.functions_.back().refThis = refThis;
    // **The defaults its parameter list just read.**
    if (!pendingDefaults_.empty()) {
        defaultArgs_[sym] = pendingDefaults_;
        defaultArgNamespace_[sym] = definitionNamespace_.empty() ? namespaceStack_ : definitionNamespace_;
    }
}

void Parser::topLevelRecovering(Program &program) {
    if (src_.keepGoing() == 0) { topLevel(program); return; }
    const std::size_t start = at_;
    const DeclarationSnapshot before = snapshotDeclaration();
    try {
        topLevel(program);
    } catch (const CompileFailed &) {
        if (src_.errors() >= src_.keepGoing()) {
            std::lock_guard<std::mutex> hold(diagnosticLock());
            std::fprintf(stderr, "%s: %d errors - stopping here, the limit -keep-going=%d sets\n",
                         src_.files().empty() ? "" : src_.files()[0].c_str(), src_.errors(), src_.keepGoing());
            throw;
        }
        restoreDeclaration(before);
        at_ = std::min(declarationEnd(start), tokens_.size() - 1);
    }
}

Program Parser::parse() {
    microsoftForgetLocalOwners();   // the store holds this unit's Types, and a unit before it had others
    Program program;
    current_ = &program;
    while (peek().kind != TokenKind::End)
        topLevelRecovering(program);
    // **Under -keep-going the file still fails**: what was skipped would leave the rest half-built.
    if (src_.errors() > 0) {
        {
            std::lock_guard<std::mutex> hold(diagnosticLock());
            std::fprintf(stderr, "%s: %d error%s\n", src_.files().empty() ? "" : src_.files()[0].c_str(),
                         src_.errors(), src_.errors() == 1 ? "" : "s");
        }
        compileFailed();
    }
    // **Each of these two can give the other more to do, so they alternate.**
    for (int pass = 0; pass < 64; pass++) {
        const std::size_t had = program.functions.size();
        tmpl_.instantiatePending();
        tmpl_.replayOwedMembers();
        classes_.defineImplicitFunctions();
        if (program.functions.size() == had) break;
    }
    tmpl_.holdDeclarations();         // -check=templates alone: each declaration's tree against its first replay
    if (std::getenv("CXX1_TEMPLATE_CENSUS") != nullptr) src_.say(tmpl_.censusLine() + "\n");
    classes_.pruneExternalVtables(program);
    pruneUnchosenCandidates(program);
    finishDynamicInit(program);
    finishTlsInit(program);
    for (Function &f : program.functions) {
        const std::map<std::string, int>::const_iterator a = frameAligns_.find(f.symbol());
        if (a != frameAligns_.end()) f.setFrameAlign(a->second);
    }
    recordHeld(program);
    program.module.data.dialect = dialect();
    return program;
}

// A written namespace name - relative to the enclosing namespaces, or an alias at any
// component - as the qualified name of the namespace it means; empty where it means none.
std::string Parser::resolveNamespaceName(const std::string &written) const {
    std::vector<std::string> parts;
    std::string rest = written;
    const bool global = rest.compare(0, 2, "::") == 0;
    if (global) rest = rest.substr(2);
    for (std::string::size_type cut; (cut = rest.find("::")) != std::string::npos;
         rest = rest.substr(cut + 2))
        parts.push_back(rest.substr(0, cut));
    parts.push_back(rest);
    for (std::size_t i = namespaceStack_.size() + 1; i-- > 0; ) {
        if (global && i != 0) continue;
        std::string level;
        for (std::size_t k = 0; k < i; k++) level += namespaceStack_[k] + "::";
        std::vector<std::string> bases(1, level);
        for (const sema::OpenedNamespace &u : lookup_.usingNamespaces_)
            if (lookup_.countsAt(u, level)) bases.push_back(u.name + "::");
        for (const std::string &base : bases) {
            std::string cur = base;
            bool ok = true;
            for (std::size_t p = 0; p < parts.size() && ok; p++) {
                cur += parts[p];
                std::map<std::string, std::string>::const_iterator a = namespaceAliases_.find(cur);
                if (a != namespaceAliases_.end()) cur = a->second;
                else if (lookup_.namespaces_.find(cur) == lookup_.namespaces_.end()) ok = false;
                if (p + 1 < parts.size()) cur += "::";
            }
            if (ok) return cur;
        }
    }
    return "";
}

// `namespace A = N;`, the `=` consumed. [namespace.alias]: A names N from here to the end of
// the enclosing namespace. Every later `A::` in that reach is rewritten to N's name in place -
// one token's text, never a token added - so the string-keyed lookups meet N and never A.
void Parser::namespaceAlias(const std::string &name, std::size_t pos) {
    std::string written = consume("::") ? "::" : "";
    written += expectIdent("a namespace name after '='");
    while (peek().is("::")) {
        at_++;
        written += "::" + expectIdent("a namespace name after '::'");
    }
    expect(";");
    const std::string target = resolveNamespaceName(written);
    if (target.empty())
        src_.fail(pos, "'" + written + "' is not a namespace, so there is nothing for "
                       "'namespace " + name + "' to be an alias of");
    if (lookup_.findTypedef(namespacePrefix() + name) != nullptr ||
        lookup_.namespaces_.count(namespacePrefix() + name))
        src_.fail(pos, "'" + name + "' is already declared here, and a namespace alias "
                       "cannot reuse the name");
    namespaceAliases_[namespacePrefix() + name] = target;

    // Inside the enclosing block an unqualified `A ::` means the alias; past its closing
    // brace `N :: A ::` does, for a target within N. A name after `::`, `.` or `->` is not it.
    auto plainAt = [&](std::size_t i) {
        if (tokens_[i].kind != TokenKind::Ident || tokens_[i].text != name) return false;
        if (i + 1 >= tokens_.size() || !tokens_[i + 1].is("::")) return false;
        return i == 0 || !(tokens_[i - 1].is("::") || tokens_[i - 1].is(".") ||
                           tokens_[i - 1].is("->") || tokens_[i - 1].is("namespace"));
    };
    int depth = 0;
    std::size_t i = at_;
    for (; i < tokens_.size() && tokens_[i].kind != TokenKind::End; i++) {
        if (tokens_[i].is("{")) depth++;
        else if (tokens_[i].is("}") && --depth < 0) break;
        else if (plainAt(i)) tokens_[i].text = target;
    }
    if (namespaceStack_.empty()) return;
    const std::string prefix = namespacePrefix();
    if (target.compare(0, prefix.size(), prefix) != 0) return;
    const std::string tail = target.substr(prefix.size());
    for (; i < tokens_.size() && tokens_[i].kind != TokenKind::End; i++) {
        if (tokens_[i].kind != TokenKind::Ident || tokens_[i].text != name ||
            i + 1 >= tokens_.size() || !tokens_[i + 1].is("::") || i < 2 ||
            !tokens_[i - 1].is("::"))
            continue;
        std::size_t j = i - 1;
        bool spelled = true;
        for (std::size_t k = namespaceStack_.size(); spelled && k-- > 0; ) {
            spelled = j >= 1 && tokens_[j].is("::") &&
                      tokens_[j - 1].kind == TokenKind::Ident &&
                      tokens_[j - 1].text == namespaceStack_[k];
            if (spelled) j = j >= 2 ? j - 2 : 0;
        }
        if (spelled && !tokens_[j].is("::")) tokens_[i].text = tail;
    }
}

// [dcl.fct]/2: a declarator with a trailing return type has plain `auto` in front of it;
// `auto *f() -> int` and `const auto f() -> int` are ill-formed, as clang says.
void Parser::refuseTrailingBase(const Type *declared, std::size_t pos) {
    if (declared->kind() != Kind::Deduced)
        src_.fail(pos, "a function with a trailing return type is written with plain 'auto' "
                       "in front, and this one says '" + declared->describe() + "'");
}

// `-> T` after a parameter list, at_ on the arrow. With `paramsOpen` 0 the parameters are
// declared already; otherwise the list from that `(` is read again into a scope of its own,
// names and types only - an operand there is unevaluated, so no slot is taken.
const Type *Parser::readTrailingReturn(std::size_t paramsOpen) {
    const std::size_t arrow = peek().pos;
    expect("->");
    const std::size_t typeAt = at_;
    std::vector<std::pair<std::string, PackBinding> > heldPacks;
    if (paramsOpen != 0) {
        enterScope();
        at_ = paramsOpen + 1;
        int index = 0;
        while (!consume(")")) {
            if (consume("...")) continue;
            // `A &&... a`: a parameter for each member, each after the one before; a pattern's stands for itself, and an
            // operand naming it is refused by name (depPrimary).
            std::vector<const Type *> members;
            std::vector<std::string> names;
            if (packParameter(&members, &names)) {
                for (std::size_t k = 0; k < members.size(); k++, index++) {
                    if (members[k]->kind() == Kind::PackExpansion) {
                        const auto had = packs_.find(names[k]);
                        heldPacks.push_back(std::make_pair(names[k], had != packs_.end() ? had->second : PackBinding()));
                        packs_[names[k]].types.assign(1, members[k]->pointee());
                        continue;
                    }
                    locals_.push_back(Local{ names[k], 0, members[k], false, std::string() });
                    locals_.back().isParameter = true;
                    locals_.back().trailingParam = index;
                }
                consume(",");
                continue;
            }
            StorageClass psc;
            const Type *pt = specifiers(&psc);
            Declared pd = declarator(pt, true);
            if (!pd.name.empty() && !pd.type->isVoid()) {
                if (pd.type->isArray()) pd.type = types_.pointerTo(pd.type->pointee());
                if (pd.type->isFunction()) pd.type = types_.pointerTo(pd.type);
                locals_.push_back(Local{ pd.name, 0, pd.type, false, std::string() });
                locals_.back().isParameter = true;
                locals_.back().trailingParam = index;
            }
            if (!pd.type->isVoid()) index++;
            if (consume("=")) {
                if (dialect() == Dialect::C90) rules().refuseCxxOnly(src_, peek().pos, "a default argument");
                skipDefaultArgument();
            }
            consume(",");
        }
        at_ = typeAt;
    }
    StorageClass rsc;
    const Type *returns = declarator(specifiers(&rsc), true).type;
    if (paramsOpen != 0) {
        locals_.resize(scopeStarts_.back());
        scopeStarts_.pop_back();
        scopeIds_.pop_back();
        closeBlockFunctions();
        for (std::size_t i = heldPacks.size(); i-- > 0; ) {
            if (heldPacks[i].second.types.empty()) packs_.erase(heldPacks[i].first);
            else packs_[heldPacks[i].first] = heldPacks[i].second;
        }
    }
    if (tmpl_.mentionsDeduced(returns))
        src_.fail(arrow, "a trailing return type cannot itself be deduced - 'auto' there "
                         "is C++14, and this compiler is C++11");
    return returns;
}

// Past the cv, ref-qualifier and exception specification a function declarator may carry
// after its `)`, from token i: where a trailing `->` would stand.
std::size_t Parser::skipFunctionQualifiers(std::size_t i) const {
    for (;;) {
        if (i >= tokens_.size() - 1) return tokens_.size() - 1;
        const Token &t = tokens_[i];
        if (t.is("const") || t.is("volatile") || t.is("&") || t.is("&&")) { i++; continue; }
        if (!t.is("noexcept") && !t.is("throw")) return i;
        i++;
        if (!tokens_[i].is("(")) continue;
        for (int depth = 0; i < tokens_.size() - 1; i++) {
            if (tokens_[i].is("(")) depth++;
            else if (tokens_[i].is(")") && --depth == 0) { i++; break; }
        }
    }
}

// `auto` followed by `S::f(`, `S::~S(`, `Box<T>::get(` or `S::operator+(`: a qualified name
// a parameter list follows, which is a declarator-id and not the start of a type.
bool Parser::autoBeforeQualifiedName() const {
    std::size_t i = at_;
    bool qualified = false;
    while (i + 1 < tokens_.size() && tokens_[i].kind == TokenKind::Ident) {
        i++;
        if (tokens_[i].is("<")) {
            for (int depth = 0; i + 1 < tokens_.size(); i++) {
                if (tokens_[i].is("<")) depth++;
                else if (tokens_[i].is(">") && --depth == 0) { i++; break; }
                else if (tokens_[i].is(">>") && (depth -= 2) <= 0) { i++; break; }
                else if (tokens_[i].is(";") || tokens_[i].is("{")) return false;
            }
        }
        if (!tokens_[i].is("::")) return qualified && tokens_[i].is("(");
        qualified = true;
        i++;
        if (tokens_[i].is("~")) i++;
        if (tokens_[i].is("operator")) return true;
    }
    return false;
}

// At a parameter list's `(`: whether a trailing `->` follows its `)` and qualifiers.
bool Parser::trailingArrowAhead() const {
    if (!peek().is("(")) return false;
    int depth = 0;
    for (std::size_t i = at_; i < tokens_.size() - 1; i++) {
        if (tokens_[i].is("(")) depth++;
        else if (tokens_[i].is(")") && --depth == 0)
            return tokens_[skipFunctionQualifiers(i + 1)].is("->");
    }
    return false;
}

// The defaults applyDefaults appended past `written`, as nodes, their group taken; none where one has no syntax (M3b.2).
std::vector<syntax::NodeId> Parser::defaultNodes(const std::vector<ExprPtr> &args, std::size_t written) {
    std::vector<syntax::NodeId> made;
    for (std::size_t i = written; i < args.size(); i++) made.push_back(syn(args[i]));
    for (std::size_t i = 0; i < made.size(); i++) if (!made[i].valid()) return std::vector<syntax::NodeId>();
    if (!made.empty()) defaultGroups_.erase(made.back().v);
    return made;
}

// The defaults applyDefaults appended to a base's, a delegation's or a member's (".m") entry past `written` - or to a
// hand-built call's, named "$list:", "$elem:", "$new:" and its position - under a mem-initialiser of their own keyed
// "function|^name" and typed as a member's own initialiser is (M3b.2); none where one has no syntax.
void Parser::noteEntryDefaults(const std::string &name, const std::vector<ExprPtr> &args, std::size_t written) {
    if (args.size() == written || memberTemplateInst_) return;
    const std::vector<syntax::NodeId> made = defaultNodes(args, written);
    if (made.empty()) return;
    // Placed where the defaults were written, so the constructor's own node does not adopt it.
    memberDefaults_[currentFunction_ + "|^" + name] = syntaxTree_.add(syntax::Kind::MemInit, name, syntaxTree_.node(made[0]).loc, made);
}

// The call a delegating constructor makes - [class.base.init]/6 - to the target chosen by
// overload resolution, on `this`, before the body; its C1 on Itanium, as clang calls.
Parser::Effect Parser::delegatingCall(const Declared &d, const Type *cls, std::vector<ExprPtr> args,
                                      std::size_t pos, std::size_t entries) {
    if (entries != 1)
        src_.fail(pos, "a delegating constructor's initialiser list names '" +
                       localOf(d.qualifier) + "' and nothing else - the constructor it "
                       "delegates to builds the bases and members, [class.base.init]/6");
    if (cls->hasVirtualBase())
        src_.fail(pos, "a delegating constructor of a class with a virtual base is not "
                       "supported yet - the target would have to be told whether this "
                       "object is the most derived one");
    const std::string key = constructorKey(cls->tag());
    Signature chosen = overload_.resolveOverload(key, args, pos);
    const std::size_t written = args.size();
    applyDefaults(chosen, args, pos);
    noteEntryDefaults(cls->tag(), args, written);
    const Type *self = types_.pointerTo(cls);
    std::vector<ExprPtr> all;
    ExprPtr me(Var::local("this", thisOffset_));
    me->setType(self);
    all.push_back(std::move(me));
    std::vector<const Type *> params;
    params.push_back(self);
    for (std::size_t i = 0; i < chosen.params.size(); i++) {
        all.push_back(std::move(args[i]));
        params.push_back(chosen.params[i]);
    }
    // For the SSA lowering (M3b.2), keyed as a base is: the target as "^C", and as "~C" what destroys the whole
    // object if the body throws ([except.ctor]/2) - selfDestructorCall's.
    if (!memberTemplateInst_) {
        const MemberBuilt b = { chosen.symbol, types_.functionType(types_.get(Kind::Void), params, false), args.size() != written, false };
        memberBuilt_[currentFunction_ + "|^" + cls->tag() + "|0"] = b;
        if (const Signature *dtor = destructorOf(cls)) {
            std::string symbol = dtor->symbol;
            if (!target_.microsoftNames()) itaniumDestructorName(cls->tag(), cls, false, &symbol);
            const MemberBuilt u = { symbol, types_.functionType(types_.get(Kind::Void), std::vector<const Type *>(1, self), false), false, false };
            memberBuilt_[currentFunction_ + "|~" + cls->tag() + "|0"] = u;
        }
    }
    return Effect(completeCall(cls->tag(), chosen.symbol, nullptr,
                               types_.get(Kind::Void), params, false, pos,
                               std::move(all), false, 0));
}

// **The local a body returns from every `return` in its scope** ([class.copy]/31's named return value), read
// off the tokens as clang decides it: one declaration after a type name, and every `return` from it to its
// block's `}` names it. Anything less certain - another spelling of a declaration, a lambda's - names nothing.
std::string Parser::nrvoCandidate() const {
    if (sretSlot_ == 0 || returnType_ == nullptr || !returnType_->isStructOrUnion() ||
        !returnType_->unqualified()->nonTrivialCopy())
        return std::string();
    return nrvoNamed(at_);
}

// nrvoCandidate's choice off the tokens of the body opened at `open`, its return type not asked.
std::string Parser::nrvoNamed(std::size_t open) const {
    if (open >= tokens_.size() || !tokens_[open].is("{")) return std::string();
    std::size_t end = open;
    for (int depth = 0; end < tokens_.size(); end++) {
        if (tokens_[end].is("{")) depth++;
        else if (tokens_[end].is("}") && --depth == 0) break;
    }
    std::vector<std::size_t> returns;
    for (std::size_t i = open; i < end; i++)
        if (tokens_[i].is("return")) returns.push_back(i);
    std::string found;
    for (std::size_t r = 0; r < returns.size(); r++) {
        const std::size_t at = returns[r];
        if (tokens_[at + 1].kind != TokenKind::Ident || !tokens_[at + 2].is(";")) continue;
        const std::string &name = tokens_[at + 1].text;
        if (name == found) continue;
        int maybeDeclared = 0, afterType = 0;
        std::size_t declaredAt = 0;
        for (std::size_t i = open + 1; i < end; i++) {
            if (tokens_[i].kind != TokenKind::Ident || tokens_[i].text != name) continue;
            const Token &prev = tokens_[i - 1];
            if (prev.is("return")) continue;
            if (prev.kind == TokenKind::Ident || prev.kind == TokenKind::Keyword || prev.is("*") ||
                prev.is("&") || prev.is("&&") || prev.is(">")) maybeDeclared++;
            if (prev.kind == TokenKind::Ident) { afterType++; declaredAt = i; }
        }
        if (maybeDeclared != 1 || afterType != 1) continue;
        std::size_t scopeEnd = declaredAt;
        for (int depth = 0; scopeEnd < end; scopeEnd++) {
            if (tokens_[scopeEnd].is("{")) depth++;
            else if (tokens_[scopeEnd].is("}") && --depth < 0) break;
        }
        bool every = true;
        for (std::size_t k = 0; k < returns.size(); k++)
            if (returns[k] > declaredAt && returns[k] < scopeEnd &&
                !(tokens_[returns[k] + 1].text == name && tokens_[returns[k] + 2].is(";")))
                every = false;
        if (!every) continue;
        if (!found.empty()) return std::string();
        found = name;
    }
    return found;
}
